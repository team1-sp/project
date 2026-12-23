#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "editor/scripts_build.hpp"
#include "engine/core/logging.hpp"
#include "engine/scripting/script_library.hpp"

namespace engine {
class World;
}
namespace engine::physics_sync {
class PhysicsRuntime;
}

namespace editor {

class SceneWorkspace;

// The systems of the Editor's World and a built game's: the engine's input systems, the project
// scripts' gameplay systems, then, when given, PhysicsSyncIn and PhysicsSyncOut (US-3.21).
void addGameSystems(engine::World& world, const engine::scripting::GameTypes& types,
                    engine::physics_sync::PhysicsRuntime* physics = nullptr);

// The Editor's ScriptHost::ApplyTypes: gives `world` the types and systems of `types`, keeping
// the loaded scene of `scenes` (srs.fr.2.41, 2.42), and logs the values that were lost.
bool applyScriptTypes(engine::World& world, SceneWorkspace& scenes,
                      const engine::scripting::GameTypes& types, engine::ILogSink& log,
                      engine::physics_sync::PhysicsRuntime* physics = nullptr);

// The open project's scripts in the Editor (US-2.7, srs.fr.2.37 to 2.42; DEC-200.1, 200.2):
// builds Scripts/ into the scripts library when the project opens and again whenever a script
// file is saved, with no button of its own, and loads the new library's types without a restart.
// A reload waits while Play mode runs and happens when it stops (srs.fr.2.41). Builds run on a
// thread of their own; poll() does everything else on the Editor's thread. Results go to the
// log (the Console); the full build output goes to the layout's build log.
class ScriptHost {
public:
    using Clock = std::chrono::steady_clock;
    // Puts `types` into the Editor's World, keeping the open scene (srs.fr.2.41, 2.42). Returns
    // false, logging why, when the World was left as it was.
    using ApplyTypes = std::function<bool(const engine::scripting::GameTypes& types)>;
    using IsPlaying = std::function<bool()>;

    // `sdk` is the Editor's scripts SDK, or nothing with `sdkProblem` saying why: then the
    // scripts are not built, and a project with scripts gets a warning.
    ScriptHost(ScriptsLayout layout, std::optional<ScriptsSdk> sdk, std::string sdkProblem,
               ICommandRunner& runner, engine::ILogSink& log);
    ScriptHost(const ScriptHost&) = delete;
    ScriptHost& operator=(const ScriptHost&) = delete;
    // Waits for a running build.
    ~ScriptHost();

    // When the project opens, before its World exists: loads the last built library if it is
    // not older than the engine libraries it was built against, so the scene loads with its
    // script components; otherwise the standard types, until the first build finishes.
    void loadLastBuild();
    // The types the Editor's World uses now.
    [[nodiscard]] const engine::scripting::GameTypes& current() const { return *current_; }

    void setApplyTypes(ApplyTypes apply) { apply_ = std::move(apply); }
    void setIsPlaying(IsPlaying isPlaying) { isPlaying_ = std::move(isPlaying); }

    // Starts a build now; when one runs, another follows it. Nothing without an SDK.
    void requestBuild();
    // Once per render frame: notices a saved script file (checked every `checkInterval`),
    // finishes a build, and applies a waiting reload unless Play mode runs.
    void poll(Clock::time_point now);

    [[nodiscard]] bool isBuilding() const;
    [[nodiscard]] bool hasPendingReload() const { return pending_ != nullptr; }
    // Blocks until the running build, if any, has finished (tests and shutdown).
    void waitForBuild();

    static constexpr std::chrono::milliseconds checkInterval{750};

private:
    struct BuildOutcome {
        bool succeeded = false;
        bool noSources = false;
        std::string output;
        std::string problem;
    };

    void startBuild();
    [[nodiscard]] BuildOutcome runBuild() const;
    void finishBuild(const BuildOutcome& outcome);
    // Loads a copy of the built library as the waiting reload.
    void prepareReload();
    void applyPending();
    void log(engine::LogSeverity severity, std::string message) const;

    ScriptsLayout layout_;
    std::optional<ScriptsSdk> sdk_;
    std::string sdkProblem_;
    ICommandRunner& runner_;
    engine::ILogSink& log_;
    ApplyTypes apply_;
    IsPlaying isPlaying_;

    std::unique_ptr<engine::scripting::GameTypes> current_;
    std::unique_ptr<engine::scripting::GameTypes> pending_;
    // The built library's write time when it was last loaded, to skip a build that changed
    // nothing.
    std::optional<std::filesystem::file_time_type> loadedWriteTime_;
    unsigned int loadCount_ = 0;

    ScriptsSnapshot snapshot_;
    bool snapshotTaken_ = false;
    std::optional<Clock::time_point> nextCheck_;
    bool sdkWarned_ = false;

    mutable std::mutex mutex_;
    std::thread worker_;
    bool running_ = false;             // guarded by mutex_
    std::optional<BuildOutcome> done_; // guarded by mutex_
    bool buildAgain_ = false;
};

} // namespace editor
