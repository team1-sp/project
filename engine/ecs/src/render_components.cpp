#include "engine/ecs/render_components.hpp"

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/type_registry.hpp"

namespace engine {

void registerRenderComponents(TypeRegistry& types) {
    types.component<SpriteComponent>()
        .describe("How the entity is drawn: its sprite, tint, draw order and flips.")
        .field("sprite", &SpriteComponent::sprite, Unit::None, "The sprite asset drawn")
        .assetKind(AssetKind::Sprite)
        .field("tint", &SpriteComponent::tint, Unit::None,
               "RGBA colour multiplied into the sprite; white leaves it unchanged")
        .rgbaColor()
        .field("orderInLayer", &SpriteComponent::orderInLayer, Unit::None,
               "Lower values are drawn first, so higher ones appear on top")
        .field("flipX", &SpriteComponent::flipX, Unit::None, "Mirrors the sprite left to right")
        .field("flipY", &SpriteComponent::flipY, Unit::None, "Mirrors the sprite top to bottom")
        .field("lockedStateSprite", &SpriteComponent::lockedStateSprite, Unit::None,
               "Sprite for the Locked state of an Unlockable entity")
        .assetKind(AssetKind::Sprite)
        .field("unlockedStateSprite", &SpriteComponent::unlockedStateSprite, Unit::None,
               "Sprite for the Unlocked state of an Unlockable entity")
        .assetKind(AssetKind::Sprite);

    types.component<UnlockableComponent>()
        .describe("An entity the player unlocks with an item, such as a door.")
        .needs<PositionComponent>()
        .field("requiredItem", &UnlockableComponent::requiredItem, Unit::None,
               "The item that unlocks it")
        .assetKind(AssetKind::Item)
        .field("interactionRange", &UnlockableComponent::interactionRangeMeters, Unit::Meters,
               "How close the player must be to interact")
        .field("isUnlocked", &UnlockableComponent::isUnlocked, Unit::None, "Whether it is unlocked")
        .field("lockedSprite", &UnlockableComponent::lockedSprite, Unit::None,
               "Sprite while locked; empty uses the Sprite's state sprite")
        .assetKind(AssetKind::Sprite)
        .field("unlockedSprite", &UnlockableComponent::unlockedSprite, Unit::None,
               "Sprite while unlocked; empty uses the Sprite's state sprite")
        .assetKind(AssetKind::Sprite);

    types.component<CameraComponent>()
        .describe("What part of the scene is shown: the view starts at the entity's position.")
        .field("zoom", &CameraComponent::zoom, Unit::None,
               "Magnification; 2 shows everything twice as large")
        .field("followTarget", &CameraComponent::followTarget, Unit::None,
               "The entity the view follows; empty for none")
        .field("hasBounds", &CameraComponent::hasBounds, Unit::None,
               "Keeps the view inside the bounds rectangle")
        .field("boundsMin", &CameraComponent::boundsMin, Unit::Meters,
               "Lower-left corner of the bounds")
        .field("boundsMax", &CameraComponent::boundsMax, Unit::Meters,
               "Upper-right corner of the bounds");
}

} // namespace engine
