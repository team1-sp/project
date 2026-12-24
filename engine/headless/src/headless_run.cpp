#include "engine/headless/headless_run.hpp"

#include <cstdio>
#include <utility>
#include <variant>

#include "engine/core/application.hpp"
#include "engine/core/input_recording.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/headless/run_files.hpp"

namespace engine::headless {
namespace {

using Clock = std::chrono::steady_clock;

// srs.fr.7.13 asks for at least 4 a second.
constexpr std::chrono::milliseconds progressInterval{200};

// Hears about each ObjectiveReached event when it is created (srs.fr.7.8). The event is the
// game's own, so its name identifies it (DEC-301.1).
class ObjectiveWatch final : public IEventObserver {
public:
    explicit ObjectiveWatch(World& world)
        : world_(world) {
        world_.events().addObserver(*this);
    }
    ~ObjectiveWatch() override { world_.events().removeObserver(*this); }
    ObjectiveWatch(const ObjectiveWatch&) = delete;
    ObjectiveWatch& operator=(const ObjectiveWatch&) = delete;

    void onPublished(const EventInfo& info, const void* payload) override {
        const EventTypeInfo* type = world_.types().findEvent(info.type);
        if (type == nullptr || type->name != "ObjectiveReached") {
            return;
        }
        reached_ = true;
        for (const FieldInfo& field : type->fields) {
            if (field.name == "objective" && field.type == FieldType::EntityRef) {
                objectives_.push_back(std::get<EntityId>(readField(field, payload)));
            }
        }
    }
    void onDispatched(const EventInfo& /*info*/, Tick /*tick*/) override {}
    void onDropped(const EventInfo& /*info*/, DropReason /*reason*/) override {}

    // Whether one was created since the last call.
    [[nodiscard]] bool take() { return std::exchange(reached_, false); }
    [[nodiscard]] const std::vector<EntityId>& objectives() const { return objectives_; }

private:
    World& world_;
    bool reached_ = false;
    std::vector<EntityId> objectives_;
};

double secondsBetween(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double>(to - from).count();
}

std::string utcNow() {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto day = std::chrono::floor<std::chrono::days>(now);
    const std::chrono::year_month_day date(day);
    const std::chrono::hh_mm_ss time(now - day);
    char text[64];
    std::snprintf(text, sizeof(text), "%04d-%02u-%02uT%02d:%02d:%02dZ",
                  static_cast<int>(date.year()), static_cast<unsigned>(date.month()),
                  static_cast<unsigned>(date.day()), static_cast<int>(time.hours().count()),
                  static_cast<int>(time.minutes().count()),
                  static_cast<int>(time.seconds().count()));
    return text;
}

} // namespace

void RunLog::write(LogEntry entry) {
    if (entry.severity == LogSeverity::Error) {
        ++errors_;
        lastError_ = entry;
    }
    if (next_ != nullptr) {
        next_->write(std::move(entry));
    } else if (entry.severity != LogSeverity::Info) {
        const std::string tick = entry.tick ? "tick " + std::to_string(*entry.tick) + ": " : "";
        std::fprintf(stderr, "%s: %s%s\n", logSeverityName(entry.severity), tick.c_str(),
                     entry.message.c_str());
    }
}

void HeadlessRun::requestStop() {
    stopRequested_ = true;
    const std::scoped_lock lock(appMutex_);
    if (app_ != nullptr) {
        (void)app_->requestStop(); // false before its first tick: asked again after it
    }
}

HeadlessRunResult HeadlessRun::run(const HeadlessRunConfig& config) {
    HeadlessRunResult result;
    RunReport& report = result.report;
    report.settings = config.settings;
    report.warnings = config.warnings;
    report.startedAt = utcNow();
    RunLog ownLog;
    RunLog& log = config.log != nullptr ? *config.log : ownLog;
    std::uint64_t errorsBefore = log.errors();

    InputRecorder recorder;
    if (!config.runsFolder.empty()) {
        RunNumber number = allocateRunNumber(config.runsFolder);
        if (number.problem) {
            result.problem = std::move(number.problem);
            return result;
        }
        report.runNumber = number.number;
        if (config.settings.input == RunInput::Agent) { // srs.fr.5.4
            InputRecordingHeader header;
            header.scene = config.settings.scene;
            header.seed = config.settings.seed;
            header.source = "agent";
            if (const std::optional<std::string> problem =
                    recorder.open(inputRecordingPath(config.runsFolder, number.number), header)) {
                log.write({LogSeverity::Error, *problem, {}, {}, {}, {}}); // srs.fr.5.21
            }
        }
    }

    Application app(simulation_);
    ObjectiveWatch objective(world_);
    std::optional<BugDetector> bugs;
    bool newBug = false; // since the last tick ended
    if (config.bugChecks) {
        report.checkedBugClasses = config.bugChecks->classes();
        bugs.emplace(world_, *config.bugChecks);
        newBug = bugs->check(0); // srs.fr.9.4
    }
    const Clock::time_point start = config.clock();
    Clock::time_point lastProgress = start;
    Tick lastProgressTicks = 0;

    ApplicationConfig appConfig;
    appConfig.headless = true;
    appConfig.maxTicks = config.settings.maxTicks;
    appConfig.inputSource = config.inputSource;
    appConfig.inputRecorder = recorder.isOpen() ? &recorder : nullptr;
    appConfig.logSink = &log;
    appConfig.afterHeadlessTick = [&] {
        RunEndConditions met;
        met.objectiveReached = objective.take() && config.settings.stopOnObjective;
        newBug = (bugs && bugs->check(app.ticksExecuted() - 1)) || newBug;
        const bool newError = std::exchange(errorsBefore, log.errors()) != log.errors();
        met.failure = (std::exchange(newBug, false) || newError) && config.settings.stopOnFailure;
        if (stopRequested_) {
            (void)app.requestStop();
        }
        if (config.onProgress) {
            const Clock::time_point now = config.clock();
            if (now - lastProgress >= progressInterval) {
                const Tick ticks = app.ticksExecuted();
                config.onProgress({ticks, config.settings.maxTicks,
                                   static_cast<double>(ticks - lastProgressTicks) /
                                       secondsBetween(lastProgress, now)});
                lastProgress = now;
                lastProgressTicks = ticks;
            }
        }
        return met;
    };
    if (!app.init(appConfig)) {
        result.problem = log.lastError() ? log.lastError()->message : "the run cannot start";
        return result;
    }
    {
        const std::scoped_lock lock(appMutex_);
        app_ = &app;
    }
    (void)app.run(); // the outcome says the same
    {
        const std::scoped_lock lock(appMutex_);
        app_ = nullptr;
    }

    report.wallClockSeconds = secondsBetween(start, config.clock());
    report.outcome = app.outcome();
    report.secondaryOutcomes = app.secondaryOutcomes();
    report.ticksExecuted = app.ticksExecuted();
    report.reachedObjectives = objective.objectives();
    if (report.outcome == RunOutcome::Error) {
        report.error = app.runError();
        report.errorTick = app.ticksExecuted(); // the tick that failed is not counted
    }
    if (bugs) {
        report.bugs = bugs->bugs();
    }
    if (config.notes) {
        report.notes = config.notes();
    }
    if (report.runNumber != 0) {
        result.problem =
            replaceFile(runReportPath(config.runsFolder, report.runNumber), runReportText(report));
    }
    return result;
}

} // namespace engine::headless
