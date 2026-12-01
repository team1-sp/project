#include "engine/rendering/sprite_draw_list.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"

namespace engine::rendering {

namespace {

// A sprite with the keys that order it (srs.fr.4.2).
struct Keyed {
    SpriteDraw draw;
    std::size_t sceneSlot = 0;
    std::size_t hierarchyIndex = 0;
};

// One entity still to visit, with what it inherits from its parent.
struct Visit {
    Entity entity;
    WorldTransform parent;
    bool persistent = false;
};

// The entity's slot in the scene order: 0 the active scene, 1 the persistent entities, then the
// other loaded scenes; scenes that are not listed come last.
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

AssetId spriteToDraw(const SpriteComponent& sprite, const UnlockableComponent* unlockable) {
    if (unlockable == nullptr) {
        return sprite.sprite; // state sprites are ignored (srs.fr.4.4)
    }
    const AssetId own =
        unlockable->isUnlocked ? unlockable->unlockedSprite : unlockable->lockedSprite;
    if (own != noAsset) {
        return own;
    }
    const AssetId state =
        unlockable->isUnlocked ? sprite.unlockedStateSprite : sprite.lockedStateSprite;
    return state != noAsset ? state : sprite.sprite;
}

std::vector<SpriteDraw> buildSpriteDrawList(const World& world, const SceneOrder& sceneOrder) {
    std::vector<Keyed> keyed;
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
            const Visit visit = pending.back();
            pending.pop_back();
            const Entity e = visit.entity;
            const PositionComponent* position = world.tryGet<PositionComponent>(e);
            const WorldTransform transform =
                position != nullptr ? compose(visit.parent, *position) : visit.parent;
            const std::size_t index = hierarchyIndex++;

            const SpriteComponent* sprite = world.tryGet<SpriteComponent>(e);
            if (position != nullptr && sprite != nullptr && world.isEnabled(e) &&
                world.isComponentEnabled<SpriteComponent>(e)) {
                const UnlockableComponent* unlockable = world.tryGet<UnlockableComponent>(e);
                if (unlockable != nullptr && !world.isComponentEnabled<UnlockableComponent>(e)) {
                    unlockable = nullptr;
                }
                SpriteDraw draw{world.idOf(e),
                                spriteToDraw(*sprite, unlockable),
                                transform,
                                sprite->tint,
                                sprite->orderInLayer,
                                sprite->flipX,
                                sprite->flipY};
                keyed.push_back(
                    Keyed{draw,
                          sceneSlotOf(sceneOrder, world.get<EntityInfoComponent>(e).sourceScene,
                                      visit.persistent),
                          index});
            }

            const std::size_t firstChild = pending.size();
            for (EntityId child = world.get<HierarchyComponent>(e).firstChild; child != noEntity;) {
                const std::optional<Entity> found = world.find(child);
                if (!found) {
                    break;
                }
                pending.push_back(Visit{*found, transform, visit.persistent});
                child = world.get<HierarchyComponent>(*found).nextSibling;
            }
            // The stack pops the last pushed first, so reverse to visit children in order.
            std::reverse(pending.begin() + static_cast<std::ptrdiff_t>(firstChild), pending.end());
        }
    }

    std::sort(keyed.begin(), keyed.end(), [](const Keyed& a, const Keyed& b) {
        if (a.draw.orderInLayer != b.draw.orderInLayer) {
            return a.draw.orderInLayer < b.draw.orderInLayer;
        }
        if (a.sceneSlot != b.sceneSlot) {
            return a.sceneSlot < b.sceneSlot;
        }
        return a.hierarchyIndex < b.hierarchyIndex;
    });
    std::vector<SpriteDraw> draws;
    draws.reserve(keyed.size());
    for (const Keyed& k : keyed) {
        draws.push_back(k.draw);
    }
    return draws;
}

} // namespace engine::rendering
