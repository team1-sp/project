#pragma once

#include <string_view>

#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/fixed_array.hpp"

namespace engine {

class TypeRegistry;

// Gameplay roles of the demo's reference scenario (design/ecs-design.md §2), data only (R-8). The
// Editor's Entity ▸ Demo items create them (US-21.1); the game's own scripts collect items and
// reach objectives (DEC-301.1). Unlockable is in render_components.hpp (US-4.1).

// An item the player picks up by touching it (srs.fr.22.43).
struct CollectibleComponent {
    static constexpr std::string_view typeName = "Collectible";
    AssetId itemId{};
};

// What the player collected and still holds (srs.fr.22.42).
struct InventoryComponent {
    static constexpr std::string_view typeName = "Inventory";
    FixedArray<AssetId, 8> items; // in the order they were collected
};

// What the player must reach (srs.fr.22.45). No fields.
struct ObjectiveComponent {
    static constexpr std::string_view typeName = "Objective";
};

// Registers Inventory, Collectible and Objective with their descriptions.
void registerGameplayComponents(TypeRegistry& types);

} // namespace engine
