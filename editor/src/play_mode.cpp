#include "editor/play_mode.hpp"

#include <chrono>
#include <cstdio>
#include <optional>
#include <utility>
#include <vector>

#include "editor/console_model.hpp"
#include "editor/scene_workspace.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/tick.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_sync/physics_runtime.hpp"

namespace editor {

namespace {

// 1239 -> "1 239" (srs.fr.17.15).
std::string grouped(engine::Tick value) {
    std::string digits = std::to_string(value);
    for (std::ptrdiff_t at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3) {
        digits.insert(static_cast<std::size_t>(at), " ");
    }
    return digits;
}

} // namespace

PlayMode::PlayMode(engine::World& world, SceneWorkspace& scenes, IGameLoopControl& loop,
                   EditorStatus& status, ConsoleModel& console, ToastQueue& toasts,
                   HasCompileErrors hasCompileErrors, engine::physics_sync::PhysicsRuntime* physics)
    : world_(world)
    , scenes_(scenes)
    , loop_(loop)
    , status_(status)
    , console_(console)
    , toasts_(toasts)
    , hasCompileErrors_(std::move(hasCompileErrors))
    , physics_(physics)
    , simulation_(world) {
    if (physics_ != nullptr) {
        // srs.fr.3.65: tick phase 4 steps the physics world of the current Play.
        physics_->driveStep(simulation_);
    }
}

void PlayMode::runPhase(engine::TickPhase phase, const engine::TickContext& context) {
    if (!playing_) {
        return; // Edit mode: the game does not run.
    }
    // Systems see Play mode's own tick number, which starts at 0 with every Play.
    const engine::TickContext playContext{executed_, context.input};
    if (phase == engine::TickPhase::PhysicsSyncIn) {
        physicsStart_ = clock_();
    }
    simulation_.runPhase(phase, playContext);
    if (phase == engine::TickPhase::PhysicsSyncOut) {
        // srs.fr.20.7: shown in the Stats overlay only.
        physicsMilliseconds_ =
            std::chrono::duration<double, std::milli>(clock_() - physicsStart_).count();
    }
    if (phase == engine::tickPhases.back()) {
        ++executed_;
    }
}

bool PlayMode::canPlay() const {
    return playing_ || scenes_.hasScene();
}

bool PlayMode::togglePlay() {
    if (playing_) {
        stop();
        return false;
    }
    if (!scenes_.hasScene()) {
        return false;
    }
    if (hasCompileErrors_ && hasCompileErrors_()) {
        toasts_.push({ToastKind::Error, "Fix errors in Console first", {}}); // srs.fr.17.10
        return false;
    }
    start();
    return true;
}

void PlayMode::start() {
    // srs.fr.17.24: the snapshot Stop restores.
    snapshot_ = captureScene(world_, scenes_);
    destroyRuntimeEntities();
    world_.beginRun();
    if (physics_ != nullptr) {
        // srs.fr.3.64: a new physics world; the first tick's synchronization-in creates the
        // bodies and shapes of the loaded scene's entities.
        physics_->start();
    }
    (void)loop_.resume();
    executed_ = 0;
    physicsMilliseconds_ = 0.0;
    paused_ = false;
    playing_ = true;
    status_.mode = EditorMode::Play;
    console_.onPlayStarted();
}

void PlayMode::stop() {
    if (!playing_) {
        return;
    }
    playing_ = false;
    paused_ = false;
    (void)loop_.resume();
    if (physics_ != nullptr) {
        // srs.fr.3.66: the physics world goes, with every body and shape, before the snapshot
        // is restored, so the next Play keeps no body, velocity or contact from this one.
        physics_->stop();
    }
    // srs.fr.17.11, 17.25: discard every change made during play.
    destroyRuntimeEntities();
    if (snapshot_) {
        restoreScene(world_, scenes_, *snapshot_);
        snapshot_.reset();
    }
    status_.mode = EditorMode::Edit;
    console_.onPlayStopped();
}

void PlayMode::togglePause() {
    if (!playing_) {
        return;
    }
    if (paused_) {
        (void)loop_.resume(); // srs.fr.17.13
        paused_ = false;
        status_.mode = EditorMode::Play;
    } else {
        (void)loop_.requestPause(); // srs.fr.17.12
        paused_ = true;
        status_.mode = EditorMode::Paused;
    }
}

void PlayMode::step() {
    if (isPaused()) {
        (void)loop_.requestStep(); // srs.fr.17.14
    }
}

std::string PlayMode::counterText() const {
    char seconds[32];
    std::snprintf(seconds, sizeof seconds, "%.2f", engine::simulatedSeconds(executed_));
    const std::optional<engine::Tick> lastTick = engine::lastTickNumber(executed_);
    const std::string last = lastTick ? grouped(*lastTick) : std::string(engine::noTickText);
    return "Tick " + last + " \xC2\xB7 " + grouped(executed_) + " executed \xC2\xB7 " + seconds +
           " s";
}

void PlayMode::destroyRuntimeEntities() {
    std::vector<engine::Entity> runtime;
    const auto& infos = world_.pool<engine::EntityInfoComponent>();
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        if (infos.idAt(pos) >= engine::firstRuntimeEntityId) {
            runtime.push_back(infos.entityAt(pos));
        }
    }
    for (const engine::Entity e : runtime) {
        if (world_.isAlive(e)) {
            world_.destroyEntity(e);
        }
    }
}

} // namespace editor
