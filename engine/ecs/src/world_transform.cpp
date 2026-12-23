#include "engine/ecs/world_transform.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

namespace {

// The entity's Position; none either in a World whose registry has no Position type.
const PositionComponent* positionOf(const World& world, Entity e) {
    return world.types().find(typeIdOf<PositionComponent>()) == nullptr
               ? nullptr
               : world.tryGet<PositionComponent>(e);
}

} // namespace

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

bool isShapeApproximated(const World& world, Entity e) {
    const EntityId parent = world.get<HierarchyComponent>(e).parent;
    const PositionComponent* position = positionOf(world, e);
    const std::optional<Entity> above = parent == noEntity ? std::nullopt : world.find(parent);
    if (position == nullptr || !above) {
        return false;
    }
    // 180 degrees has no exact float value, so a half turn may be off by its rounding.
    constexpr float sameAngle = 1e-5f;
    if (std::abs(std::remainder(position->rotationRadians, std::numbers::pi_v<float>)) <=
        sameAngle) {
        return false;
    }
    const Vec2 scale = worldTransformOf(world, *above).scale;
    const double x = std::abs(static_cast<double>(scale.x));
    const double y = std::abs(static_cast<double>(scale.y));
    return std::abs(x - y) > 1e-6 * std::max(x, y);
}

bool canKeepScaleUnder(const World& world, Entity child, Entity parent) {
    if (positionOf(world, child) == nullptr) {
        return true;
    }
    const Vec2 above =
        parent == nullEntity ? worldOrigin.scale : worldTransformOf(world, parent).scale;
    const Vec2 kept = worldTransformOf(world, child).scale;
    return isValidScale(kept.x / above.x) && isValidScale(kept.y / above.y);
}

} // namespace engine
