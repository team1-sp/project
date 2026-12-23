#include "editor/script_host.hpp"

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "editor/scene_workspace.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_sync/physics_runtime.hpp"

namespace editor {

namespace {

// The text of `file`, or empty when it cannot be read.
std::string readFile(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())
              : std::string();
}

bool writeFile(const std::filesystem::path& file, const std::string& text) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
    return static_cast<bool>(out);
}

std::string joined(const std::vector<std::string>& names) {
    std::string text;
    for (const std::string& name : names) {
        text += (text.empty() ? "" : ", ") + name;
    }
    return text;
}

} // namespace

void addGameSystems(engine::World& world, const engine::scripting::GameTypes& types,
                    engine::physics_sync::PhysicsRuntime* physics) {
    engine::addInputSystems(world.systems());
    types.addSystems(world.systems());
    if (physics != nullptr) {
        physics->addSystems(world.systems());
    }
}

bool applyScriptTypes(engine::World& world, SceneWorkspace& scenes,
                      const engine::scripting::GameTypes& types, engine::ILogSink& log,
                      engine::physics_sync::PhysicsRuntime* physics) {
    const auto write = [&log](engine::LogSeverity severity, std::string message) {
        engine::LogEntry entry;
        entry.severity = severity;
        entry.message = std::move(message);
        log.write(std::move(entry));
    };
    const SceneWorkspace::TypesReload reload =
        scenes.reloadTypes(types.types(), [&world, &types, physics] {
            world.reset(types.types());
            addGameSystems(world, types, physics);
        });
    for (const std::string& warning : reload.warnings) {
        write(engine::LogSeverity::Warning, "Scripts: " + warning);
    }
    if (!reload.problem.empty()) {
        write(engine::LogSeverity::Error, "Scripts: " + reload.problem);
    }
    return reload.applied;
}

ScriptHost::ScriptHost(ScriptsLayout layout, std::optional<ScriptsSdk> sdk, std::string sdkProblem,
                       ICommandRunner& runner, engine::ILogSink& log)
    : layout_(std::move(layout))
    , sdk_(std::move(sdk))
    , sdkProblem_(std::move(sdkProblem))
    , runner_(runner)
    , log_(log)
    , current_(engine::scripting::GameTypes::standard()) {
}

ScriptHost::~ScriptHost() {
    waitForBuild();
}

void ScriptHost::log(engine::LogSeverity severity, std::string message) const {
    engine::LogEntry entry;
    entry.severity = severity;
    entry.message = std::move(message);
    log_.write(std::move(entry));
}

void ScriptHost::loadLastBuild() {
    // Copies left by an earlier session; a copy still loaded elsewhere stays.
    std::error_code error;
    std::filesystem::remove_all(layout_.loadedFolder, error);
    if (!std::filesystem::is_regular_file(layout_.library, error)) {
        return;
    }
    const auto built = std::filesystem::last_write_time(layout_.library, error);
    if (error) {
        return;
    }
    if (sdk_) {
        for (const std::filesystem::path& library : sdk_->libraries) {
            std::error_code libraryError;
            const auto engineWritten = std::filesystem::last_write_time(library, libraryError);
            if (!libraryError && engineWritten > built) {
                log(engine::LogSeverity::Info,
                    "Scripts: the last scripts build is older than the engine; the scripts load "
                    "after this rebuild.");
                return;
            }
        }
    }
    prepareReload();
    if (pending_) {
        current_ = std::move(pending_);
    }
}

void ScriptHost::requestBuild() {
    if (!sdk_) {
        if (!sdkWarned_ && hasCompiledSources(snapshotScripts(layout_.sources))) {
            sdkWarned_ = true;
            log(engine::LogSeverity::Warning,
                "Scripts: the project has scripts, but this Editor cannot build them: " +
                    sdkProblem_);
        }
        return;
    }
    if (isBuilding()) {
        buildAgain_ = true;
        return;
    }
    startBuild();
}

bool ScriptHost::isBuilding() const {
    const std::lock_guard lock(mutex_);
    return running_;
}

void ScriptHost::waitForBuild() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

void ScriptHost::startBuild() {
    waitForBuild();
    {
        const std::lock_guard lock(mutex_);
        running_ = true;
        done_.reset();
    }
    log(engine::LogSeverity::Info, "Scripts: building...");
    worker_ = std::thread([this] {
        BuildOutcome outcome = runBuild();
        const std::lock_guard lock(mutex_);
        done_ = std::move(outcome);
        running_ = false;
    });
}

ScriptHost::BuildOutcome ScriptHost::runBuild() const {
    BuildOutcome outcome;
    if (!hasCompiledSources(snapshotScripts(layout_.sources))) {
        outcome.noSources = true;
        outcome.succeeded = true;
        return outcome;
    }
    // The build tree belongs to one generated CMakeLists.txt: a different one (another SDK or
    // Editor build) starts the tree again, because CMake cannot change its generator.
    const std::string lists = scriptsCMakeLists(*sdk_, layout_);
    const std::filesystem::path listsFile = layout_.folder / "CMakeLists.txt";
    std::error_code error;
    if (readFile(listsFile) != lists) {
        std::filesystem::remove_all(layout_.buildTree, error);
        if (!writeFile(listsFile, lists)) {
            outcome.problem = "cannot write " + listsFile.string();
            return outcome;
        }
    }
    if (!std::filesystem::exists(layout_.buildTree / "CMakeCache.txt", error)) {
        const CommandResult configured = runner_.run(scriptsConfigureCommand(*sdk_, layout_));
        outcome.output += configured.output;
        if (configured.exitCode != 0) {
            // A failed configure leaves a cache that would hide the next attempt's problem.
            std::filesystem::remove(layout_.buildTree / "CMakeCache.txt", error);
            outcome.problem = "configuring the scripts build failed";
            (void)writeFile(layout_.buildLog, outcome.output);
            return outcome;
        }
    }
    const CommandResult built = runner_.run(scriptsBuildCommand(*sdk_, layout_));
    outcome.output += built.output;
    (void)writeFile(layout_.buildLog, outcome.output);
    if (built.exitCode != 0) {
        outcome.problem = "the scripts did not compile";
        return outcome;
    }
    outcome.succeeded = true;
    return outcome;
}

void ScriptHost::poll(Clock::time_point now) {
    // A saved script file starts a build (DEC-200.2).
    if (!nextCheck_ || now >= *nextCheck_) {
        nextCheck_ = now + checkInterval;
        ScriptsSnapshot snapshot = snapshotScripts(layout_.sources);
        if (snapshotTaken_ && snapshot != snapshot_) {
            requestBuild();
        }
        snapshot_ = std::move(snapshot);
        snapshotTaken_ = true;
    }

    std::optional<BuildOutcome> outcome;
    {
        const std::lock_guard lock(mutex_);
        if (!running_ && done_) {
            outcome = std::move(done_);
            done_.reset();
        }
    }
    if (outcome) {
        waitForBuild();
        finishBuild(*outcome);
        if (buildAgain_) {
            buildAgain_ = false;
            startBuild();
        }
    }

    if (pending_ && !(isPlaying_ && isPlaying_())) {
        applyPending();
    }
}

void ScriptHost::finishBuild(const BuildOutcome& outcome) {
    if (!outcome.succeeded) {
        for (const std::string& line : buildErrorLines(outcome.output)) {
            log(engine::LogSeverity::Error, line);
        }
        log(engine::LogSeverity::Error, "Scripts: " + outcome.problem +
                                            "; the Editor keeps the last loaded scripts. Full "
                                            "output: " +
                                            layout_.buildLog.string());
        return;
    }
    if (outcome.noSources) {
        // Every script was removed: back to the standard types.
        if (!current_->libraryPath().empty()) {
            pending_ = engine::scripting::GameTypes::standard();
            loadedWriteTime_.reset();
        }
        log(engine::LogSeverity::Info, "Scripts: Scripts/ has no .cpp file; nothing to build.");
        return;
    }
    std::error_code error;
    const auto written = std::filesystem::last_write_time(layout_.library, error);
    if (!error && loadedWriteTime_ && written == *loadedWriteTime_ && !pending_) {
        log(engine::LogSeverity::Info, "Scripts: built; nothing changed.");
        return;
    }
    log(engine::LogSeverity::Info, "Scripts: built.");
    prepareReload();
}

void ScriptHost::prepareReload() {
    std::error_code error;
    const auto written = std::filesystem::last_write_time(layout_.library, error);
    if (error) {
        log(engine::LogSeverity::Error,
            "Scripts: the built library is missing: " + layout_.library.string());
        return;
    }
    // Windows keeps a loaded library's file locked, and the next build must replace it, so the
    // Editor loads a copy with a name of its own.
    std::filesystem::create_directories(layout_.loadedFolder, error);
    const std::filesystem::path copy =
        layout_.loadedFolder /
        (layout_.library.stem().string() + "-" + std::to_string(++loadCount_) +
         layout_.library.extension().string());
    std::filesystem::copy_file(layout_.library, copy,
                               std::filesystem::copy_options::overwrite_existing, error);
    if (error) {
        log(engine::LogSeverity::Error,
            "Scripts: cannot copy the built library to " + copy.string() + ": " + error.message());
        return;
    }
    engine::scripting::GameTypes::LoadResult loaded = engine::scripting::GameTypes::load(copy);
    if (!loaded.types) {
        std::filesystem::remove(copy, error);
        log(engine::LogSeverity::Error,
            "Scripts: " + loaded.problem + " The Editor keeps the last loaded scripts.");
        return;
    }
    pending_ = std::move(loaded.types);
    loadedWriteTime_ = written;
    if (isPlaying_ && isPlaying_()) {
        log(engine::LogSeverity::Info, "Scripts: the new scripts load when Play mode stops.");
    }
}

void ScriptHost::applyPending() {
    if (apply_ && !apply_(*pending_)) {
        // The World still uses the current types; this library is dropped.
        const std::filesystem::path dropped = pending_->libraryPath();
        pending_.reset();
        std::error_code error;
        std::filesystem::remove(dropped, error);
        return;
    }
    std::unique_ptr<engine::scripting::GameTypes> old = std::move(current_);
    current_ = std::move(pending_);
    const std::filesystem::path oldFile = old->libraryPath();
    old.reset(); // unloads the old library: no World uses its types any more
    if (!oldFile.empty()) {
        std::error_code error;
        std::filesystem::remove(oldFile, error);
    }
    const std::vector<std::string>& components = current_->scriptComponents();
    log(engine::LogSeverity::Info, "Scripts: reloaded; " + std::to_string(components.size()) +
                                       " component type" + (components.size() == 1 ? "" : "s") +
                                       (components.empty() ? "" : " (" + joined(components) + ")") +
                                       " and " + std::to_string(current_->scriptSystemCount()) +
                                       " system" + (current_->scriptSystemCount() == 1 ? "" : "s") +
                                       ".");
}

} // namespace editor
