#pragma once

#include <cstdint>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

// The Entity menu's commands on a selected entity (D-04, US-21.2). Each returns whether it changed
// the World; the caller makes it an undo step.

// srs.fr.18.31, 21.9: the active camera follows `id` from now on. False when no enabled camera
// exists or it already does.
bool setCameraTarget(engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
                     engine::EntityId id);

// srs.fr.21.10, 21.11: `id`'s Sprite is drawn over or under every other of the scene `scene`: its
// order in layer becomes one more than the highest there, or one less than the lowest. Its own
// order counts too, as does a disabled entity's. False without a Sprite, and when the new order
// would leave the range of the field.
enum class SpriteEnd { Front, Back };
bool moveSpriteTo(engine::World& world, engine::AssetId scene, engine::EntityId id, SpriteEnd end);

} // namespace editor
