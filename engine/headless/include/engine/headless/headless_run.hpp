#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/logging.hpp"
#include "engine/core/tick.hpp"
#include "engine/headless/bug_checks.hpp"
#include "engine/headless/run_report.hpp"

namespace engine {
class Application;
class IInputSource;
class ISimulation;
class World;
} // namespace engine

namespace engine::headless {

// The log of a run: passes every entry on and remembers the errors, for Stop on failure
// (srs.fr.7.9) and the report. The host also gives it to the World and the physics, or their
// errors do not stop the run. Used on the run's thread only.
class RunLog final : public ILogSink {
public:
    // Without a sink to pass them on to, warnings and errors go to the standard error output.
    explicit RunLog(ILogSink* next = nullptr)
        : next_(next) {}

    void write(LogEntry entry) override;

    [[nodiscard]] std::uint64_t errors() const { return errors_; }
    [[nodiscard]] const std::optional<LogEntry>& lastError() const { return lastError_; }

private:
    ILogSink* next_;
    std::uint64_t errors_ = 0;
    std::optional<LogEntry> lastError_;
};

// How far a run is (srs.fr.7.13).
struct RunProgress {
    Tick ticksExecuted = 0;
    Tick maxTicks = 0;
    double ticksPerSecond = 0.0; // since the previous progress
};

struct HeadlessRunConfig {
    RunSettings settings;
    // The run's input; not owned. nullptr: None.
    IInputSource* inputSource = nullptr;
    std::vector<std::string> warnings; // for the report: playbackWarnings()
    // The bugs to look for; nothing: none (srs.fr.7.19). A new one is a failure (srs.fr.7.9).
    std::optional<BugChecks> bugChecks;
    // Asked when the run has ended: what its input source adds to RunReport::notes.
    std::function<std::vector<std::string>()> notes;
    // The project's Runs folder, for the run's number, its report and, with the agent, its input
    // recording (srs.fr.5.4, 7.12). Empty: the run gets none of them.
    std::filesystem::path runsFolder;
    RunLog* log = nullptr; // not owned; nullptr: the run has its own
    // Called on the run's thread between two ticks, 5 times a second while ticks are short.
    std::function<void(const RunProgress&)> onProgress;
    // Measures the duration and the progress; tests replace it. No system ever sees it (R-6).
    std::function<std::chrono::steady_clock::time_point()> clock = std::chrono::steady_clock::now;
};

struct HeadlessRunResult {
    RunReport report;
    // Why the run could not start (the outcome is NotRun) or its report could not be saved.
    std::optional<std::string> problem;
};

// One headless run of a World that is in its start state (US-7.2): plays it until an end condition
// is met and reports how it ended.
class HeadlessRun {
public:
    HeadlessRun(World& world, ISimulation& simulation)
        : world_(world)
        , simulation_(simulation) {}
    HeadlessRun(const HeadlessRun&) = delete;
    HeadlessRun& operator=(const HeadlessRun&) = delete;

    // Called once.
    [[nodiscard]] HeadlessRunResult run(const HeadlessRunConfig& config);

    // Ends the run after the current tick with the outcome Stopped (srs.fr.7.10). From any thread;
    // a request before the run has started ends it after its first tick.
    void requestStop();

private:
    World& world_;
    ISimulation& simulation_;
    std::atomic<bool> stopRequested_ = false;
    std::mutex appMutex_;
    Application* app_ = nullptr; // guarded by appMutex_; set while the run is going
};

} // namespace engine::headless
