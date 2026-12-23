#pragma once

#include "engine/physics/layer_collisions.hpp"
#include <nlohmann/json.hpp>

namespace engine::game {

// The project's layer collision matrix (srs.fr.2.56) as the `nonCollidingLayers` member of
// aegis.project and of a built game's game.json: the pairs of layers that do not collide, each
// once and in ascending order, such as [[0, 3], [4, 4]]. Every other pair collides, so a missing
// member gives the new-project matrix; an entry that is not a pair of layers is ignored.
[[nodiscard]] physics::LayerCollisions layerCollisionsFromJson(const nlohmann::json& json);
[[nodiscard]] nlohmann::json layerCollisionsToJson(const physics::LayerCollisions& matrix);

} // namespace engine::game
