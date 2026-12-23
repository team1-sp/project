#include "engine/rendering/game_camera.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "engine/ecs/built_in_components.hpp"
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
    ActiveView result;
    if (!cameras.empty()) {
        result = {cameraView(world, cameras.front(), viewportPixels, follow), cameras.front()};
    }
    if (follow == CameraFollow::Off) {
        return result; // Edit mode: no run
    }
    if (run_ != world.runCount()) {
        run_ = world.runCount();
        reportedUnused_ = false;
        reportedNoCamera_ = false;
        reportedLostTarget_.clear();
    }
    if (cameras.empty()) {
        if (!std::exchange(reportedNoCamera_, true)) {
            write(LogSeverity::Warning, "No active camera", {});
        }
        return result;
    }
    const Entity active = cameras.front();
    if (cameras.size() > 1 && !std::exchange(reportedUnused_, true)) {
        std::string message =
            "Several cameras are enabled. Using " + quotedName(world, active) + "; not used: ";
        for (std::size_t i = 1; i < cameras.size(); ++i) {
            message += (i > 1 ? ", " : "") + quotedName(world, cameras[i]);
        }
        write(LogSeverity::Info, std::move(message), world.idOf(active));
    }
    if (hasLostFollowTarget(world, active) &&
        reportedLostTarget_.insert(world.idOf(active)).second) {
        write(LogSeverity::Warning,
              "The follow target of camera " + quotedName(world, active) +
                  " is disabled or gone; the view stays where it is",
              world.idOf(active));
    }
    return result;
}

void GameCamera::write(LogSeverity severity, std::string message, std::optional<EntityId> entity) {
    if (log_ != nullptr) {
        log_->write(LogEntry{severity, std::move(message), {}, {}, {}, entity});
    }
}

} // namespace engine::rendering
