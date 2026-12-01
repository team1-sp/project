#include "engine/ecs/gameplay_components.hpp"

#include "engine/ecs/type_registry.hpp"

namespace engine {

void registerGameplayComponents(TypeRegistry& types) {
    types.component<CollectibleComponent>()
        .describe("An item the player collects by touching it, such as a key.")
        .field("itemId", &CollectibleComponent::itemId, Unit::None,
               "The item added to the player's inventory");
    types.component<ObjectiveComponent>().describe("A goal the player must reach.");
}

} // namespace engine
