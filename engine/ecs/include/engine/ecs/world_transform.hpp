#pragma once

#include "engine/ecs/entity.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {

class World;

// The world transform of `e`, composed through its parents (srs.fr.3.37); worldOrigin for an
// entity without a Position anywhere on its path. An ancestor without a Position counts as one at
// its parent's origin.
[[nodiscard]] WorldTransform worldTransformOf(const World& world, Entity e);

} // namespace engine
