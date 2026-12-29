#pragma once

#include "engine/ecs/entity.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {

class World;

// The world transform of `e`, composed through its parents (srs.fr.3.37); worldOrigin for an
// entity without a Position anywhere on its path. An ancestor without a Position counts as one at
// its parent's origin.
[[nodiscard]] WorldTransform worldTransformOf(const World& world, Entity e);

// srs.fr.3.43: whether the world shape of `e` is only approximated, because the transform model has
// no shear: its parent's world scale differs between the axes by more than 1 part in 10^6 and its
// own rotation is not a multiple of 180 degrees (within float rounding).
[[nodiscard]] bool isShapeApproximated(const World& world, Entity e);

// srs.fr.3.45: whether `child` can move under `parent` (nullEntity: to the roots) and keep its
// world scale: its new local scale must not be below minScale on an axis.
[[nodiscard]] bool canKeepScaleUnder(const World& world, Entity child, Entity parent);

} // namespace engine
