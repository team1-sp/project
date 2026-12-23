#include "engine/rendering/game_camera.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"

namespace engine::rendering {

namespace {

std::string quotedName(const World& world, Entity e) {
    return '"' + std::string(world.get<NameComponent>(e).name.view()) + '"';
}

} // namespace

GameCamera::~GameCamera() {
    if (observed_ != nullptr) {
        observed_->removeObserver(*this);
    }
}

void GameCamera::observe(World& world) {
    world.addObserver(*this);
    observed_ = &world;
}

void GameCamera::onReferenceCleared(Entity holder, TypeId type, std::size_t /*offset*/,
                                    EntityId /*was*/) {
    // The follow target is the Camera's only reference.
    if (type == typeIdOf<CameraComponent>()) {
        followRun(*observed_);
        clearedTarget_.insert(observed_->idOf(holder));
    }
}

void GameCamera::followRun(const World& world) {
    if (run_ == world.runCount()) {
        return;
    }
    run_ = world.runCount();
    lastFollowed_.clear();
    clearedTarget_.clear();
    reportedUnused_ = false;
    reportedNoCamera_ = false;
    reportedLostTarget_.clear();
}

ActiveView GameCamera::frame(const World& world, const SceneOrder& sceneOrder, Vec2 viewportPixels,
                             CameraFollow follow) {
    const std::vector<Entity> cameras = eligibleCameras(world, sceneOrder);
    if (follow == CameraFollow::Off) { // Edit mode: no run
        return cameras.empty() ? ActiveView{}
                               : ActiveView{cameraView(world, cameras.front(), viewportPixels,
                                                       CameraFollow::Off),
                                            cameras.front()};
    }
    followRun(world);
    if (cameras.empty()) {
        if (!std::exchange(reportedNoCamera_, true)) {
            write(LogSeverity::Warning, "No active camera", {});
        }
        return {};
    }
    const Entity active = cameras.front();
    const EntityId id = world.idOf(active);
    if (cameras.size() > 1 && !std::exchange(reportedUnused_, true)) {
        std::string message =
            "Several cameras are enabled. Using " + quotedName(world, active) + "; not used: ";
        for (std::size_t i = 1; i < cameras.size(); ++i) {
            message += (i > 1 ? ", " : "") + quotedName(world, cameras[i]);
        }
        write(LogSeverity::Info, std::move(message), id);
    }
    const bool hasTarget = world.get<CameraComponent>(active).followTarget != noEntity;
    if (hasTarget) {
        clearedTarget_.erase(id); // set again since
    }
    const bool lost = clearedTarget_.contains(id) || hasLostFollowTarget(world, active);
    if (lost && reportedLostTarget_.insert(id).second) {
        write(LogSeverity::Warning,
              "The follow target of camera " + quotedName(world, active) +
                  " is disabled or gone; the view stays where it is",
              id);
    }
    std::optional<Vec2> start;
    if (const auto retained = lastFollowed_.find(id); lost && retained != lastFollowed_.end()) {
        start = retained->second;
    }
    const ViewTransform view = cameraView(world, active, viewportPixels, follow, start);
    if (hasTarget && !lost) {
        lastFollowed_.insert_or_assign(id, view.centerMeters);
    }
    return ActiveView{view, active};
}

void GameCamera::write(LogSeverity severity, std::string message, std::optional<EntityId> entity) {
    if (log_ != nullptr) {
        log_->write(LogEntry{severity, std::move(message), {}, {}, {}, entity});
    }
}

} // namespace engine::rendering
