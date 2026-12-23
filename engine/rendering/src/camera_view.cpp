#include "engine/rendering/camera_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace engine::rendering {

namespace {

float usableZoom(float zoom) {
    return std::isfinite(zoom) && zoom > 0.0f ? zoom : 1.0f;
}

// One axis of clampToBounds().
float clampAxis(float center, float visible, float low, float high) {
    if (high < low) {
        std::swap(low, high);
    }
    if (visible >= high - low) {
        return (low + high) / 2.0f;
    }
    return std::clamp(center, low + visible / 2.0f, high - visible / 2.0f);
}

} // namespace

std::vector<Entity> eligibleCameras(const World& world, const SceneOrder& sceneOrder) {
    std::vector<OrderedEntity> cameras;
    forEachInHierarchyOrder(world, sceneOrder, [&](const OrderedEntity& visit) {
        if (world.has<CameraComponent>(visit.entity) && world.isEnabled(visit.entity) &&
            world.isComponentEnabled<CameraComponent>(visit.entity)) {
            cameras.push_back(visit);
        }
    });
    std::sort(cameras.begin(), cameras.end(), [](const OrderedEntity& a, const OrderedEntity& b) {
        return std::pair(a.sceneSlot, a.hierarchyIndex) < std::pair(b.sceneSlot, b.hierarchyIndex);
    });
    std::vector<Entity> entities;
    entities.reserve(cameras.size());
    for (const OrderedEntity& camera : cameras) {
        entities.push_back(camera.entity);
    }
    return entities;
}

std::optional<Entity> findActiveCamera(const World& world, const SceneOrder& sceneOrder) {
    const std::vector<Entity> cameras = eligibleCameras(world, sceneOrder);
    return cameras.empty() ? std::nullopt : std::optional(cameras.front());
}

Vec2 visibleSizeMeters(Vec2 viewportPixels, float zoom) {
    const float pixelsPerVisibleMeter = pixelsPerMeter * usableZoom(zoom);
    return Vec2{viewportPixels.x / pixelsPerVisibleMeter, viewportPixels.y / pixelsPerVisibleMeter};
}

Vec2 clampToBounds(Vec2 center, Vec2 visibleMeters, Vec2 boundsMin, Vec2 boundsMax) {
    return Vec2{clampAxis(center.x, visibleMeters.x, boundsMin.x, boundsMax.x),
                clampAxis(center.y, visibleMeters.y, boundsMin.y, boundsMax.y)};
}

bool hasLostFollowTarget(const World& world, Entity camera) {
    const EntityId wanted = world.get<CameraComponent>(camera).followTarget;
    if (wanted == noEntity) {
        return false;
    }
    const std::optional<Entity> target = world.find(wanted);
    return !target || !world.isEnabled(*target);
}

ViewTransform cameraView(const World& world, Entity camera, Vec2 viewportPixels,
                         CameraFollow follow, std::optional<Vec2> lastFollowed) {
    const CameraComponent& settings = world.get<CameraComponent>(camera);
    ViewTransform view{worldTransformOf(world, camera).position, usableZoom(settings.zoom)};
    if (follow == CameraFollow::On && settings.followTarget != noEntity) {
        if (!hasLostFollowTarget(world, camera)) {
            view.centerMeters =
                worldTransformOf(world, *world.find(settings.followTarget)).position;
        } else if (lastFollowed) {
            view.centerMeters = *lastFollowed;
        }
    }
    if (settings.hasBounds) {
        view.centerMeters =
            clampToBounds(view.centerMeters, visibleSizeMeters(viewportPixels, view.zoom),
                          settings.boundsMin, settings.boundsMax);
    }
    return view;
}

} // namespace engine::rendering
