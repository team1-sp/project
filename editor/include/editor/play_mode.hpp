#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "editor/scene_state.hpp"
#include "editor/status_bar.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/ecs_simulation.hpp"

namespace engine {
class World;
}
namespace engine::physics_sync {
class PhysicsRuntime;
}

namespace editor {

class ConsoleModel;
class SceneWorkspace;
class ToastQueue;

// What Play mode needs from the game loop: engine::Application's pause, resume and step
// (srs.fr.1.16 to 1.18). Tests use a fake.
class IGameLoopControl {
public:
    virtual ~IGameLoopControl() = default;
    virtual bool requestPause() = 0;
    virtual bool resume() = 0;
    virtual bool requestStep() = 0;
};

// Play, Pause and Step in the Editor (US-17.2, srs.fr.17.9 to 17.16, DEC-85.1). It is the game
// loop's simulation: in Edit mode a tick does nothing; in Play mode it runs the World's systems
// with its own tick counter, which starts at 0 for every Play. Play saves a snapshot of the
// loaded scene and Stop restores it, so every change made during play is discarded. The World,
// scenes, loop, status, Console and toasts must outlive it.
class PlayMode final : public engine::ISimulation {
public:
    // True when the Console shows compile errors (srs.fr.17.10). US-2.7 builds the project
    // scripts, but refusing Play on their errors stays in its own story (DEC-200.6), so the
    // default has none.
    using HasCompileErrors = std::function<bool()>;

    // `physics` (optional) is the World's physics (US-3.21): its PhysicsSync must already
    // observe the World and its systems be added (addGameSystems). Play creates its physics
    // world, every Play mode tick steps it, and Stop destroys it before the snapshot is
    // restored. It must outlive the Play mode.
    PlayMode(engine::World& world, SceneWorkspace& scenes, IGameLoopControl& loop,
             EditorStatus& status, ConsoleModel& console, ToastQueue& toasts,
             HasCompileErrors hasCompileErrors = {},
             engine::physics_sync::PhysicsRuntime* physics = nullptr);

    void runPhase(engine::TickPhase phase, const engine::TickContext& context) override;

    [[nodiscard]] bool isPlaying() const { return playing_; }
    [[nodiscard]] bool isPaused() const { return playing_ && paused_; }

    // Play is possible with a scene loaded (and so a project open).
    [[nodiscard]] bool canPlay() const;
    // The Play button and Ctrl+P: starts Play mode (srs.fr.17.9) or, during it, stops it
    // (srs.fr.17.11). Returns true when Play mode started.
    bool togglePlay();
    // Stops Play mode if it runs; for actions that replace the scene or close the Editor
    // (srs.fr.15.25).
    void stop();
    // The Pause button and Ctrl+Shift+P (srs.fr.17.12, 17.13).
    void togglePause();
    // The Step button and Ctrl+Alt+P, while paused (srs.fr.17.14).
    [[nodiscard]] bool canStep() const { return isPaused(); }
    void step();

    // Ticks run in this Play mode.
    [[nodiscard]] engine::Tick ticksExecuted() const { return executed_; }
    // The Stats overlay's physics step time (srs.fr.20.7): the real time, in milliseconds, the
    // last tick of Play mode spent in its physics phases, PhysicsSyncIn to PhysicsSyncOut; 0
    // before the first one. Measured only for display; no system sees it (R-6).
    [[nodiscard]] double physicsStepMilliseconds() const { return physicsMilliseconds_; }
    // Replaces the steady clock that measures it; tests use it to script time.
    using Clock = std::function<std::chrono::steady_clock::time_point()>;
    void setClock(Clock clock) { clock_ = std::move(clock); }
    // The toolbar's counter (srs.fr.17.15): "Tick 1 239 · 1 240 executed · 20.67 s", or
    // "Tick — · 0 executed · 0.00 s" before the first tick.
    [[nodiscard]] std::string counterText() const;

private:
    void start();
    void destroyRuntimeEntities();

    engine::World& world_;
    SceneWorkspace& scenes_;
    IGameLoopControl& loop_;
    EditorStatus& status_;
    ConsoleModel& console_;
    ToastQueue& toasts_;
    HasCompileErrors hasCompileErrors_;
    engine::physics_sync::PhysicsRuntime* physics_ = nullptr;
    engine::EcsSimulation simulation_;

    bool playing_ = false;
    bool paused_ = false;
    engine::Tick executed_ = 0;
    std::optional<SceneState> snapshot_;
    Clock clock_ = [] { return std::chrono::steady_clock::now(); };
    std::chrono::steady_clock::time_point physicsStart_{};
    double physicsMilliseconds_ = 0.0;
};

} // namespace editor
