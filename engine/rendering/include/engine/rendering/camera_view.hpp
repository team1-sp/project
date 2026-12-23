#pragma once

#include <optional>
#include <vector>

#include "engine/core/vec2.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/rendering/scene_order.hpp"

namespace engine {

class World;

} // namespace engine

namespace engine::rendering {

// The view transform of srs.fr.4.25: the world point at the centre of the screen and the zoom.
// The renderer keeps it outside the ECS; the default is the view of srs.fr.4.15, centred on world
// position (0, 0) at zoom 1.
struct ViewTransform {
    Vec2 centerMeters{};
    float zoom = 1.0f;

    friend bool operator==(const ViewTransform&, const ViewTransform&) = default;
};

// Whether the active camera follows its target. Runs follow (srs.fr.4.7); the Game view in Edit
// mode shows the authored view with bounds and without follow (srs.fr.4.26).
enum class CameraFollow { On, Off };

// srs.fr.4.12: the first enabled Camera component on an enabled entity, searching the active
// scene, then the persistent entities, then the other loaded scenes in load order, each in
// Hierarchy order. Nothing when no camera is eligible (srs.fr.4.15). Called every render frame,
// so a disabled or destroyed camera is replaced in the next frame (srs.fr.4.14).
[[nodiscard]] std::optional<Entity> findActiveCamera(const World& world,
                                                     const SceneOrder& sceneOrder);
// Every eligible camera in that order: the active camera first, then those that are not used
// (srs.fr.4.13).
[[nodiscard]] std::vector<Entity> eligibleCameras(const World& world, const SceneOrder& sceneOrder);

// The world size a screen of `viewportPixels` shows at `zoom` (32 px/m at zoom 1, DEC-036).
[[nodiscard]] Vec2 visibleSizeMeters(Vec2 viewportPixels, float zoom);

// srs.fr.4.8: `center` moved so that an area of `visibleMeters` around it stays inside the
// rectangle from `boundsMin` to `boundsMax`; along an axis where the area is larger than the
// bounds, the view is centred on the bounds.
[[nodiscard]] Vec2 clampToBounds(Vec2 center, Vec2 visibleMeters, Vec2 boundsMin, Vec2 boundsMax);

// Whether `camera` (an entity with a Camera component) names a follow target that is disabled or
// not in the World (srs.fr.4.16).
[[nodiscard]] bool hasLostFollowTarget(const World& world, Entity camera);

// srs.fr.4.25: the view of `camera` (an entity with a Camera component) on a screen of
// `viewportPixels`. It starts at the camera entity's world position, moves to the follow target's
// world position when `follow` is On and the target is an enabled entity (srs.fr.4.7), then is
// clamped to the bounds (srs.fr.4.8). A zoom that is not above 0 counts as 1. While the follow
// target is lost, the view starts at `lastFollowed`, or at the camera's position without one
// (srs.fr.4.16); GameCamera retains that position.
[[nodiscard]] ViewTransform cameraView(const World& world, Entity camera, Vec2 viewportPixels,
                                       CameraFollow follow,
                                       std::optional<Vec2> lastFollowed = std::nullopt);

} // namespace engine::rendering
