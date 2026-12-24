#include "engine/playtest/agent_observation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "engine/core/input_actions.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"

namespace engine::playtest {
namespace {

using bridge::ObservedBodyType;
using bridge::ObservedBounds;
using bridge::ObservedCollider;
using bridge::ObservedColliderKind;
using bridge::ObservedEntity;

// The box around points given relative to the entity, already in its world scale.
ObservedBounds boundsOf(std::span<const Vec2> points, const WorldTransform& world) {
    ObservedBounds bounds;
    bool first = true;
    for (const Vec2 point : points) {
        const Vec2 turned = rotate(world.rotationRadians, point);
        const Vec2 at{world.position.x + turned.x, world.position.y + turned.y};
        bounds.min = first ? at : Vec2{std::min(bounds.min.x, at.x), std::min(bounds.min.y, at.y)};
        bounds.max = first ? at : Vec2{std::max(bounds.max.x, at.x), std::max(bounds.max.y, at.y)};
        first = false;
    }
    return bounds;
}

// The world scale acts on a shape as in PhysicsSyncIn (srs.fr.3.40): sizes follow its absolute
// value, a circle the larger axis; offsets and vertices follow its sign too.
ObservedBounds worldBounds(const BoxColliderComponent& box, const WorldTransform& world) {
    const Vec2 centre{box.offsetXMeters * world.scale.x, box.offsetYMeters * world.scale.y};
    const float halfWidth = box.widthMeters * std::abs(world.scale.x) / 2.0F;
    const float halfHeight = box.heightMeters * std::abs(world.scale.y) / 2.0F;
    const std::array corners{Vec2{centre.x - halfWidth, centre.y - halfHeight},
                             Vec2{centre.x + halfWidth, centre.y - halfHeight},
                             Vec2{centre.x + halfWidth, centre.y + halfHeight},
                             Vec2{centre.x - halfWidth, centre.y + halfHeight}};
    return boundsOf(corners, world);
}

ObservedBounds worldBounds(const CircleColliderComponent& circle, const WorldTransform& world) {
    const float radius =
        circle.radiusMeters * std::max(std::abs(world.scale.x), std::abs(world.scale.y));
    const std::array centre{
        Vec2{circle.offsetXMeters * world.scale.x, circle.offsetYMeters * world.scale.y}};
    const Vec2 at = boundsOf(centre, world).min;
    return {{at.x - radius, at.y - radius}, {at.x + radius, at.y + radius}};
}

ObservedBounds worldBounds(const PolygonColliderComponent& polygon, const WorldTransform& world) {
    std::array vertices{polygon.vertex0, polygon.vertex1, polygon.vertex2, polygon.vertex3,
                        polygon.vertex4, polygon.vertex5, polygon.vertex6, polygon.vertex7};
    for (Vec2& vertex : vertices) {
        vertex = Vec2{(vertex.x + polygon.offsetXMeters) * world.scale.x,
                      (vertex.y + polygon.offsetYMeters) * world.scale.y};
    }
    const std::size_t count = std::min<std::size_t>(polygon.vertexCount, vertices.size());
    return boundsOf(std::span(vertices).first(count), world);
}

// How the entity's body moves: static without a RigidBody (srs.fr.3.2) and while it is disabled
// (srs.fr.3.31).
ObservedBodyType bodyTypeOf(const World& world, Entity e) {
    const auto* body = world.tryGet<RigidBodyComponent>(e);
    if (body == nullptr || !world.isComponentEnabled<RigidBodyComponent>(e)) {
        return ObservedBodyType::Static;
    }
    switch (body->bodyType) {
    case RigidBodyType::Static:
        return ObservedBodyType::Static;
    case RigidBodyType::Kinematic:
        return ObservedBodyType::Kinematic;
    case RigidBodyType::Dynamic:
        return ObservedBodyType::Dynamic;
    }
    return ObservedBodyType::Static;
}

template <typename C>
void observeCollider(const World& world, Entity e, ObservedColliderKind kind,
                     const WorldTransform& transform, bool unlocked, ObservedEntity& seen) {
    if (const C* collider = world.tryGet<C>(e)) {
        seen.colliders.push_back(ObservedCollider{
            kind, worldBounds(*collider, transform), collider->isSensor || unlocked,
            world.isComponentEnabled<C>(e), bodyTypeOf(world, e)});
    }
}

void observeRoles(const World& world, Entity e, ObservedEntity& seen) {
    if (const auto* player = world.tryGet<PlayerInputComponent>(e)) {
        seen.playerInput = bridge::ObservedPlayerInput{
            world.isComponentEnabled<PlayerInputComponent>(e), player->speedMetersPerSecond};
    }
    if (const auto* inventory = world.tryGet<InventoryComponent>(e)) {
        seen.inventory =
            bridge::ObservedInventory{world.isComponentEnabled<InventoryComponent>(e), {}};
        for (const AssetId item : inventory->items.view()) {
            seen.inventory->itemIds.push_back(static_cast<std::uint64_t>(item));
        }
    }
    if (const auto* collectible = world.tryGet<CollectibleComponent>(e)) {
        seen.collectible =
            bridge::ObservedCollectible{world.isComponentEnabled<CollectibleComponent>(e),
                                        static_cast<std::uint64_t>(collectible->itemId)};
    }
    if (const auto* unlockable = world.tryGet<UnlockableComponent>(e)) {
        seen.unlockable =
            bridge::ObservedUnlockable{world.isComponentEnabled<UnlockableComponent>(e),
                                       static_cast<std::uint64_t>(unlockable->requiredItem),
                                       unlockable->interactionRangeMeters, unlockable->isUnlocked};
    }
    if (world.has<ObjectiveComponent>(e)) {
        seen.objective = bridge::ObservedObjective{world.isComponentEnabled<ObjectiveComponent>(e)};
    }
}

ObservedEntity observeEntity(const World& world, Entity e, EntityId id) {
    ObservedEntity seen;
    seen.id = id;
    seen.enabled = world.isEnabled(e);
    seen.tag = static_cast<std::uint32_t>(world.get<EntityInfoComponent>(e).tag);
    const WorldTransform transform = worldTransformOf(world, e);
    if (world.has<PositionComponent>(e)) {
        seen.positionMeters = transform.position;
    }
    observeRoles(world, e, seen);
    const bool unlocked = seen.unlockable && seen.unlockable->unlocked; // srs.fr.12.8
    // Reserved exactly: GCC 13 also warns (stringop-overflow) about growth it inlines here.
    seen.colliders.reserve(std::size_t{world.has<BoxColliderComponent>(e)} +
                           std::size_t{world.has<CircleColliderComponent>(e)} +
                           std::size_t{world.has<PolygonColliderComponent>(e)});
    observeCollider<BoxColliderComponent>(world, e, ObservedColliderKind::Box, transform, unlocked,
                                          seen);
    observeCollider<CircleColliderComponent>(world, e, ObservedColliderKind::Circle, transform,
                                             unlocked, seen);
    observeCollider<PolygonColliderComponent>(world, e, ObservedColliderKind::Polygon, transform,
                                              unlocked, seen);
    return seen;
}

bridge::ObservedValue observedValue(const TypeRegistry& types, const FieldInfo& field,
                                    const void* payload) {
    const FieldValue value = readField(field, payload);
    if (field.type == FieldType::Enum) {
        const auto number = std::get<std::int64_t>(value);
        if (const EnumInfo* info = types.findEnum(field.enumType)) {
            for (const EnumValueInfo& known : info->values) {
                if (known.value == number) {
                    return known.name;
                }
            }
        }
        return number;
    }
    return std::visit(
        [](const auto& v) -> bridge::ObservedValue {
            using V = std::remove_cvref_t<decltype(v)>;
            if constexpr (std::is_same_v<V, std::int32_t>) {
                return static_cast<std::int64_t>(v);
            } else if constexpr (std::is_same_v<V, std::uint32_t> || std::is_same_v<V, EntityId> ||
                                 std::is_same_v<V, AssetId> || std::is_same_v<V, TagId>) {
                return static_cast<std::uint64_t>(v);
            } else if constexpr (std::is_same_v<V, float>) {
                return static_cast<double>(v);
            } else if constexpr (std::is_same_v<V, std::vector<AssetId>>) {
                std::vector<std::uint64_t> ids;
                for (const AssetId id : v) {
                    ids.push_back(static_cast<std::uint64_t>(id));
                }
                return ids;
            } else {
                return v;
            }
        },
        value);
}

} // namespace

std::vector<ObservedEntity> observeEntities(const World& world) {
    // Every entity has a Name, and a pool is in ascending EntityId between ticks.
    const ComponentPool<NameComponent>& all = world.pool<NameComponent>();
    std::vector<ObservedEntity> seen;
    seen.reserve(all.size());
    for (std::size_t pos = 0; pos < all.size(); ++pos) {
        seen.push_back(observeEntity(world, all.entityAt(pos), all.idAt(pos)));
    }
    return seen;
}

bridge::Observation observeState(const World& world, const InputMap& inputMap,
                                 std::vector<ObservedBounds> mapBounds) {
    bridge::Observation seen;
    seen.entities = observeEntities(world);
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        if (inputMap.hasAction(action)) {
            seen.inputActions.emplace_back(inputActionName(action));
        }
    }
    seen.mapBounds = std::move(mapBounds);
    return seen;
}

bridge::ObservedEvent observeEvent(const TypeRegistry& types, const EventInfo& info,
                                   const void* payload) {
    const EventTypeInfo& type = *types.findEvent(info.type); // published, so registered
    bridge::ObservedEvent event;
    event.sequence = static_cast<std::uint64_t>(info.seq);
    event.type = type.name;
    event.fields.reserve(type.fields.size());
    for (const FieldInfo& field : type.fields) {
        event.fields.push_back({field.name, observedValue(types, field, payload)});
    }
    return event;
}

RunMapBounds findMapBounds(const World& world, std::span<const MapBounds> scenes) {
    RunMapBounds found;
    for (const MapBounds& scene : scenes) {
        found.rectangles.push_back({scene.min, scene.max});
    }
    if (!found.rectangles.empty()) {
        return found;
    }
    std::vector<Vec2> corners;
    for (const ObservedEntity& entity : observeEntities(world)) {
        if (entity.tag != static_cast<std::uint32_t>(obstacleTag)) {
            continue;
        }
        found.uselessObstacles = true;
        if (!entity.enabled) {
            continue;
        }
        for (const ObservedCollider& collider : entity.colliders) {
            const ObservedBounds& box = collider.bounds;
            if (collider.enabled && box.min.x < box.max.x && box.min.y < box.max.y) {
                corners.push_back(box.min);
                corners.push_back(box.max);
            }
        }
    }
    if (!corners.empty()) {
        found.rectangles.push_back(boundsOf(corners, WorldTransform{}));
        found.inferred = true;
        found.uselessObstacles = false;
    }
    return found;
}

void AgentObservationSystem::describe(SystemDescription& d) const {
    d.name("AgentObservation")
        .purpose("Declares what the Playtest Agent sees of the state after every tick.")
        .phase(TickPhase::TelemetryRecording)
        .reads<NameComponent, EntityInfoComponent, HierarchyComponent, PositionComponent,
               RigidBodyComponent, BoxColliderComponent, CircleColliderComponent,
               PolygonColliderComponent, PlayerInputComponent, InventoryComponent,
               CollectibleComponent, UnlockableComponent, ObjectiveComponent>();
}

} // namespace engine::playtest
