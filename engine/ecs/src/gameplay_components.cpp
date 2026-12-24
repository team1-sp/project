#include "engine/ecs/gameplay_components.hpp"

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/type_registry.hpp"

namespace engine {

void registerGameplayComponents(TypeRegistry& types) {
    types.component<InventoryComponent>()
        .describe("Items the entity has collected and still holds.")
        .field("items", &InventoryComponent::items, Unit::None, "The held items")
        .assetKind(AssetKind::Item);
    types.component<CollectibleComponent>()
        .describe("An item the player collects by touching it, such as a key.")
        .needs<PositionComponent>()
        .field("itemId", &CollectibleComponent::itemId, Unit::None,
               "The item added to the player's inventory")
        .assetKind(AssetKind::Item);
    types.component<ObjectiveComponent>()
        .describe("A goal the player must reach.")
        .needs<PositionComponent>();
}

} // namespace engine
