#include "engine/rendering/sprite_draw_list.hpp"

#include <algorithm>
#include <cstddef>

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
    forEachInHierarchyOrder(world, sceneOrder, [&](const OrderedEntity& visit) {
        const Entity e = visit.entity;
        const SpriteComponent* sprite = world.tryGet<SpriteComponent>(e);
        if (!visit.hasPosition || sprite == nullptr || !world.isEnabled(e) ||
            !world.isComponentEnabled<SpriteComponent>(e)) {
            return;
        }
        const UnlockableComponent* unlockable = world.tryGet<UnlockableComponent>(e);
        if (unlockable != nullptr && !world.isComponentEnabled<UnlockableComponent>(e)) {
            unlockable = nullptr;
        }
        const SpriteDraw draw{world.idOf(e),        spriteToDraw(*sprite, unlockable),
                              visit.transform,      sprite->tint,
                              sprite->orderInLayer, sprite->flipX,
                              sprite->flipY};
        keyed.push_back(Keyed{draw, visit.sceneSlot, visit.hierarchyIndex});
    });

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
