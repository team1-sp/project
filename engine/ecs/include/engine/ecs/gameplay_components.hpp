#pragma once

#include <string_view>

#include "engine/ecs/asset_id.hpp"

namespace engine {

class TypeRegistry;

// Gameplay roles of the demo's reference scenario (design/ecs-design.md §2), data only (R-8). The
// Editor's Entity ▸ Demo items create them (US-21.1); US-12.2 adds the systems that collect items
// and reach objectives. Unlockable is in render_components.hpp (US-4.1); Inventory, which needs
// an array field, comes with US-12.2.

// An item the player picks up by touching it (srs.fr.22.43).
struct CollectibleComponent {
    static constexpr std::string_view typeName = "Collectible";
    AssetId itemId{};
};

// What the player must reach (srs.fr.22.45). No fields.
struct ObjectiveComponent {
    static constexpr std::string_view typeName = "Objective";
};

// Registers Collectible and Objective with their descriptions.
void registerGameplayComponents(TypeRegistry& types);

} // namespace engine
