#include "engine/rendering/camera_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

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

std::optional<Entity> findActiveCamera(const World& world, const SceneOrder& sceneOrder) {
    std::optional<Entity> best;
    std::size_t bestSlot = std::numeric_limits<std::size_t>::max();
    std::size_t bestIndex = std::numeric_limits<std::size_t>::max();
    forEachInHierarchyOrder(world, sceneOrder, [&](const OrderedEntity& visit) {
        const Entity e = visit.entity;
        if (!world.has<CameraComponent>(e) || !world.isEnabled(e) ||
            !world.isComponentEnabled<CameraComponent>(e)) {
            return;
        }
        if (visit.sceneSlot < bestSlot ||
            (visit.sceneSlot == bestSlot && visit.hierarchyIndex < bestIndex)) {
            best = e;
            bestSlot = visit.sceneSlot;
            bestIndex = visit.hierarchyIndex;
        }
    });
    return best;
}

Vec2 visibleSizeMeters(Vec2 viewportPixels, float zoom) {
    const float pixelsPerVisibleMeter = pixelsPerMeter * usableZoom(zoom);
    return Vec2{viewportPixels.x / pixelsPerVisibleMeter, viewportPixels.y / pixelsPerVisibleMeter};
}

Vec2 clampToBounds(Vec2 center, Vec2 visibleMeters, Vec2 boundsMin, Vec2 boundsMax) {
    return Vec2{clampAxis(center.x, visibleMeters.x, boundsMin.x, boundsMax.x),
                clampAxis(center.y, visibleMeters.y, boundsMin.y, boundsMax.y)};
}

ViewTransform cameraView(const World& world, Entity camera, Vec2 viewportPixels,
                         CameraFollow follow) {
    const CameraComponent& settings = world.get<CameraComponent>(camera);
    ViewTransform view{worldTransformOf(world, camera).position, usableZoom(settings.zoom)};
    if (follow == CameraFollow::On && settings.followTarget != noEntity) {
        const std::optional<Entity> target = world.find(settings.followTarget);
        if (target && world.isEnabled(*target)) {
            view.centerMeters = worldTransformOf(world, *target).position;
        }
    }
    if (settings.hasBounds) {
        view.centerMeters =
            clampToBounds(view.centerMeters, visibleSizeMeters(viewportPixels, view.zoom),
                          settings.boundsMin, settings.boundsMax);
    }
    return view;
}

ActiveView activeView(const World& world, const SceneOrder& sceneOrder, Vec2 viewportPixels,
                      CameraFollow follow) {
    const std::optional<Entity> camera = findActiveCamera(world, sceneOrder);
    if (!camera) {
        return ActiveView{};
    }
    return ActiveView{cameraView(world, *camera, viewportPixels, follow), camera};
}

} // namespace engine::rendering
