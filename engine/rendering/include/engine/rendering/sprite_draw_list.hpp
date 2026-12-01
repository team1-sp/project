#pragma once

#include <cstdint>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {

class World;
struct SpriteComponent;
struct UnlockableComponent;

} // namespace engine

namespace engine::rendering {

// The loaded scenes in the order srs.fr.4.2 draws them: the active scene, then the persistent
// entities, then the other loaded scenes in the order they were loaded. The host that loads scenes
// fills it; an entity whose source scene is not listed is drawn after all of them.
struct SceneOrder {
    // The active scene first, then the other loaded scenes in load order.
    std::vector<AssetId> scenes;
    // Roots marked persistent (srs.fr.2.60); they and their descendants form the second slot.
    std::vector<EntityId> persistentRoots;
};

// One sprite to draw: what, where and how, in world units (meters, radians, y up; DEC-036).
struct SpriteDraw {
    EntityId entity = noEntity;
    AssetId sprite{};
    WorldTransform transform{};
    std::uint32_t tint = 0;
    std::int32_t orderInLayer = 0;
    bool flipX = false;
    bool flipY = false;
};

// srs.fr.4.4: the sprite asset to draw for a Sprite, given the entity's Unlockable component if it
// has an enabled one (nullptr otherwise).
[[nodiscard]] AssetId spriteToDraw(const SpriteComponent& sprite,
                                   const UnlockableComponent* unlockable);

// The sprites of one render frame in draw order (srs.fr.4.1, 4.2): every enabled entity with a
// Position and an enabled Sprite, at its world transform composed through its parents
// (srs.fr.3.37); sorted by order in layer, then scene order, then Hierarchy order (roots in
// ascending ID, each followed by its subtree in sibling order). An entity without a Position
// passes its parent's transform on to its children unchanged. Reads the World only (srs.fr.4.5).
[[nodiscard]] std::vector<SpriteDraw> buildSpriteDrawList(const World& world,
                                                          const SceneOrder& sceneOrder);

} // namespace engine::rendering
