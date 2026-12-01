#pragma once

#include <cstdint>
#include <string_view>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"

namespace engine {

class TypeRegistry;

// The components the renderer reads (design/ecs-design.md §2, US-4.1). Plain data (R-8): the
// renderer only reads them (srs.fr.4.5), and gameplay systems write Unlockable (srs.fr.6.2).

// Opaque white: the tint that leaves a sprite's colours unchanged.
inline constexpr std::uint32_t whiteTint = 0xFFFFFFFFu;

// How the entity looks (srs.fr.22.36). The state sprites are the list of srs.fr.22.36 as one field
// per state, Locked and Unlocked, so the list can never hold two entries for one state; an empty
// field (noAsset) is a missing entry. The renderer uses them only for an entity with an enabled
// Unlockable (srs.fr.4.4).
struct SpriteComponent {
    static constexpr std::string_view typeName = "Sprite";
    AssetId sprite{};
    std::uint32_t tint = whiteTint; // RGBA, red in the highest byte
    std::int32_t orderInLayer = 0;  // drawn in ascending order (srs.fr.4.2)
    bool flipX = false;
    bool flipY = false;
    AssetId lockedStateSprite{};
    AssetId unlockedStateSprite{};
};

// An entity that the player can unlock with an item (srs.fr.22.44), such as a door. US-12.2 adds
// the gameplay system that sets isUnlocked; the renderer picks the sprite for it (srs.fr.4.4).
struct UnlockableComponent {
    static constexpr std::string_view typeName = "Unlockable";
    AssetId requiredItem{};
    float interactionRangeMeters = 1.0f;
    bool isUnlocked = false;
    AssetId lockedSprite{};
    AssetId unlockedSprite{};
};

// What part of the scene a render frame shows (srs.fr.22.46, US-4.2). The camera entity's Position
// is the authored start point of the view; the renderer computes the view transform from it each
// render frame and keeps it outside the ECS (srs.fr.4.25). Bounds are a rectangle in world units;
// `hasBounds` off means no bounds, as the ECS has no optional field type yet.
struct CameraComponent {
    static constexpr std::string_view typeName = "Camera";
    float zoom = 1.0f;                // 2 shows everything twice as large
    EntityId followTarget = noEntity; // noEntity: no follow (srs.fr.4.7)
    bool hasBounds = false;
    Vec2 boundsMin{};
    Vec2 boundsMax{};
};

// Registers Sprite, Unlockable and Camera with their descriptions.
void registerRenderComponents(TypeRegistry& types);

} // namespace engine
