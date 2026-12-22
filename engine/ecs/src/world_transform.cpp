#include "engine/ecs/world_transform.hpp"

#include <optional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

WorldTransform worldTransformOf(const World& world, Entity e) {
    EntityId parent = world.get<HierarchyComponent>(e).parent;
    if (parent == noEntity) {
        // The common case, without the path below: telemetry asks this for every entity.
        const PositionComponent* position = world.tryGet<PositionComponent>(e);
        return position != nullptr ? compose(worldOrigin, *position) : worldOrigin;
    }
    std::vector<Entity> path{e};
    while (parent != noEntity) {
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

} // namespace engine
