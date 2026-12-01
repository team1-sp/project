#include "engine/rendering/scene_order.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/world.hpp"

namespace engine::rendering {

namespace {

// One entity still to visit, with what it inherits from its parent.
struct Visit {
    Entity entity;
    WorldTransform parent;
    bool persistent = false;
};

std::size_t sceneSlotOf(const SceneOrder& order, AssetId scene, bool persistent) {
    if (persistent) {
        return 1;
    }
    const auto it = std::find(order.scenes.begin(), order.scenes.end(), scene);
    if (it == order.scenes.end()) {
        return order.scenes.size() + 1;
    }
    const auto index = static_cast<std::size_t>(it - order.scenes.begin());
    return index == 0 ? 0 : index + 1;
}

} // namespace

void forEachInHierarchyOrder(const World& world, const SceneOrder& sceneOrder,
                             const std::function<void(const OrderedEntity&)>& visit) {
    // Every entity has EntityInfo, and its pool is sorted by ID (D-3): the roots in ascending ID.
    const ComponentPool<EntityInfoComponent>& infos = world.pool<EntityInfoComponent>();
    std::size_t hierarchyIndex = 0;
    std::vector<Visit> pending;
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        const Entity root = infos.entityAt(pos);
        if (world.get<HierarchyComponent>(root).parent != noEntity) {
            continue;
        }
        const EntityId rootId = infos.idAt(pos);
        const bool persistent =
            std::find(sceneOrder.persistentRoots.begin(), sceneOrder.persistentRoots.end(),
                      rootId) != sceneOrder.persistentRoots.end();
        pending.push_back(Visit{root, worldOrigin, persistent});
        // Depth first, each parent before its children, children in sibling order.
        while (!pending.empty()) {
            const Visit current = pending.back();
            pending.pop_back();
            const Entity e = current.entity;
            const PositionComponent* position = world.tryGet<PositionComponent>(e);
            const WorldTransform transform =
                position != nullptr ? compose(current.parent, *position) : current.parent;
            visit(
                OrderedEntity{e, transform, position != nullptr,
                              sceneSlotOf(sceneOrder, world.get<EntityInfoComponent>(e).sourceScene,
                                          current.persistent),
                              hierarchyIndex++});

            const std::size_t firstChild = pending.size();
            for (EntityId child = world.get<HierarchyComponent>(e).firstChild; child != noEntity;) {
                const std::optional<Entity> found = world.find(child);
                if (!found) {
                    break;
                }
                pending.push_back(Visit{*found, transform, current.persistent});
                child = world.get<HierarchyComponent>(*found).nextSibling;
            }
            // The stack pops the last pushed first, so reverse to visit children in order.
            std::reverse(pending.begin() + static_cast<std::ptrdiff_t>(firstChild), pending.end());
        }
    }
}

WorldTransform worldTransformOf(const World& world, Entity e) {
    std::vector<Entity> path{e};
    for (EntityId parent = world.get<HierarchyComponent>(e).parent; parent != noEntity;) {
        const std::optional<Entity> found = world.find(parent);
        if (!found) {
            break;
        }
        path.push_back(*found);
        parent = world.get<HierarchyComponent>(*found).parent;
    }
    WorldTransform transform = worldOrigin;
    for (auto it = path.rbegin(); it != path.rend(); ++it) {
        if (const PositionComponent* position = world.tryGet<PositionComponent>(*it)) {
            transform = compose(transform, *position);
        }
    }
    return transform;
}

} // namespace engine::rendering
