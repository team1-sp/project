#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {

class World;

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

// One entity as forEachInHierarchyOrder() visits it.
struct OrderedEntity {
    Entity entity;
    // Composed through its parents (srs.fr.3.37). An entity without a Position has its parent's.
    WorldTransform transform{};
    bool hasPosition = false;
    // 0 the active scene, 1 the persistent entities, then the other loaded scenes; scenes that
    // are not listed come last (srs.fr.4.2, 4.12).
    std::size_t sceneSlot = 0;
    // Its place in Hierarchy order: roots in ascending ID, each followed by its subtree depth
    // first in sibling order (scene-file-format.md).
    std::size_t hierarchyIndex = 0;
};

// Visits every entity of the World, enabled or not, in Hierarchy order, each parent before its
// children (DEC-58.1 item 5). The sprite draw list (srs.fr.4.2) and the active camera
// (srs.fr.4.12) both sort what it gives by scene slot, then Hierarchy index. Reads only.
void forEachInHierarchyOrder(const World& world, const SceneOrder& sceneOrder,
                             const std::function<void(const OrderedEntity&)>& visit);

// The world transform of `e`, composed through its parents (srs.fr.3.37); worldOrigin for an
// entity without a Position anywhere on its path.
[[nodiscard]] WorldTransform worldTransformOf(const World& world, Entity e);

} // namespace engine::rendering
