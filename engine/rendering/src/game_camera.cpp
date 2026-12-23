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

ActiveView GameCamera::frame(const World& world, const SceneOrder& sceneOrder, Vec2 viewportPixels,
                             CameraFollow follow) {
    const std::vector<Entity> cameras = eligibleCameras(world, sceneOrder);
    if (follow == CameraFollow::Off) { // Edit mode: no run
        return cameras.empty() ? ActiveView{}
                               : ActiveView{cameraView(world, cameras.front(), viewportPixels,
                                                       CameraFollow::Off),
                                            cameras.front()};
    }
    if (run_ != world.runCount()) {
        run_ = world.runCount();
        lastFollowed_.clear();
        reportedUnused_ = false;
        reportedNoCamera_ = false;
        reportedLostTarget_.clear();
    }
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
    const bool lost = hasLostFollowTarget(world, active);
    if (lost && reportedLostTarget_.insert(id).second) {
        write(LogSeverity::Warning,
              "The follow target of camera " + quotedName(world, active) +
                  " is disabled or gone; the view stays where it is",
              id);
    }
    const auto retained = lastFollowed_.find(id);
    const ViewTransform view = cameraView(
        world, active, viewportPixels, follow,
        retained == lastFollowed_.end() ? std::nullopt : std::optional(retained->second));
    if (!lost && world.get<CameraComponent>(active).followTarget != noEntity) {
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
