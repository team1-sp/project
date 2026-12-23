#include "engine/physics_sync/physics_sync.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/core/tick.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/world.hpp"

namespace engine::physics_sync {

using physics::BodyDesc;
using physics::BodyType;
using physics::ShapeDesc;
using physics::ShapeType;

namespace {

BodyType toBodyType(RigidBodyType type) {
    switch (type) {
    case RigidBodyType::Static:
        return BodyType::Static;
    case RigidBodyType::Kinematic:
        return BodyType::Kinematic;
    case RigidBodyType::Dynamic:
        return BodyType::Dynamic;
    }
    return BodyType::Static;
}

// srs.fr.3.2: the RigidBody sets the body; without one the body is static. Box2D gets world
// transforms (srs.fr.3.39).
BodyDesc bodyDescOf(const WorldTransform& world, const RigidBodyComponent* rigidBody) {
    BodyDesc desc;
    desc.positionMeters = world.position;
    desc.angleRadians = world.rotationRadians;
    if (rigidBody != nullptr) {
        desc.type = toBodyType(rigidBody->bodyType);
        desc.massKilograms = rigidBody->massKilograms;
        desc.gravityScale = rigidBody->gravityScale;
        desc.linearDamping = rigidBody->linearDamping;
        desc.fixedRotation = rigidBody->fixedRotation;
    }
    return desc;
}

// The entity's parent, if it has one.
std::optional<Entity> parentOf(SystemContext& ctx, Entity e) {
    const EntityId parent = ctx.get<const HierarchyComponent>(e).parent;
    return parent == noEntity ? std::nullopt : ctx.find(parent);
}

// srs.fr.3.37, 3.49: the parent's world transform combined with the local one, from the root
// down. An entity without a Position counts as one at the parent's origin.
WorldTransform worldTransformOf(SystemContext& ctx, std::optional<Entity> e) {
    std::vector<Entity> chain;
    for (; e; e = parentOf(ctx, *e)) {
        chain.push_back(*e);
    }
    WorldTransform world = worldOrigin;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (const auto* position = ctx.tryGet<const PositionComponent>(*it)) {
            world = compose(world, *position);
        }
    }
    return world;
}

Vec2 scaled(Vec2 v, Vec2 scale) {
    return Vec2{v.x * scale.x, v.y * scale.y};
}

// srs.fr.3.40: `scale` is the entity's world scale. Sizes follow its absolute value; offsets and
// polygon vertices follow it with its sign, so a negative scale mirrors them. The adapter's hull
// puts mirrored vertices in counter-clockwise order again.
template <typename C>
ShapeDesc commonShapeDesc(ShapeType type, const C& collider, Vec2 scale) {
    ShapeDesc desc;
    desc.type = type;
    desc.offsetMeters = scaled(Vec2{collider.offsetXMeters, collider.offsetYMeters}, scale);
    desc.friction = collider.friction;
    desc.restitution = collider.restitution;
    desc.isSensor = collider.isSensor;
    return desc;
}

ShapeDesc shapeDescOf(const BoxColliderComponent& box, Vec2 scale) {
    ShapeDesc desc = commonShapeDesc(ShapeType::Box, box, scale);
    desc.boxSizeMeters =
        Vec2{box.widthMeters * std::abs(scale.x), box.heightMeters * std::abs(scale.y)};
    return desc;
}

ShapeDesc shapeDescOf(const CircleColliderComponent& circle, Vec2 scale) {
    ShapeDesc desc = commonShapeDesc(ShapeType::Circle, circle, scale);
    desc.circleRadiusMeters = circle.radiusMeters * std::max(std::abs(scale.x), std::abs(scale.y));
    return desc;
}

ShapeDesc shapeDescOf(const PolygonColliderComponent& polygon, Vec2 scale) {
    ShapeDesc desc = commonShapeDesc(ShapeType::Polygon, polygon, scale);
    desc.polygonVerticesMeters = {polygon.vertex0, polygon.vertex1, polygon.vertex2,
                                  polygon.vertex3, polygon.vertex4, polygon.vertex5,
                                  polygon.vertex6, polygon.vertex7};
    for (Vec2& vertex : desc.polygonVerticesMeters) {
        vertex = scaled(vertex, scale);
    }
    desc.polygonVertexCount = polygon.vertexCount; // the adapter refuses fewer than 3 or above 8
    return desc;
}

// The collider of kind `kind` on the entity as a shape, if it has one.
std::optional<ShapeDesc> colliderShapeOfKind(SystemContext& ctx, Entity e, ColliderKind kind,
                                             Vec2 scale) {
    switch (kind) {
    case ColliderKind::Box:
        if (const auto* box = ctx.tryGet<const BoxColliderComponent>(e)) {
            return shapeDescOf(*box, scale);
        }
        break;
    case ColliderKind::Circle:
        if (const auto* circle = ctx.tryGet<const CircleColliderComponent>(e)) {
            return shapeDescOf(*circle, scale);
        }
        break;
    case ColliderKind::Polygon:
        if (const auto* polygon = ctx.tryGet<const PolygonColliderComponent>(e)) {
            return shapeDescOf(*polygon, scale);
        }
        break;
    }
    return std::nullopt;
}

// The collider of kind `kind` on the entity as a shape, tagged with its kind and the entity's
// layer (srs.fr.3.17, 3.54), in the entity's world scale.
std::optional<ShapeDesc> colliderShape(SystemContext& ctx, Entity e, ColliderKind kind,
                                       Vec2 scale) {
    std::optional<ShapeDesc> shape = colliderShapeOfKind(ctx, e, kind, scale);
    if (shape) {
        shape->colliderKind = static_cast<std::uint8_t>(kind);
        shape->layer = ctx.get<const EntityInfoComponent>(e).layer;
    }
    return shape;
}

constexpr std::array<ColliderKind, colliderKindCount> colliderKinds{
    ColliderKind::Box, ColliderKind::Circle, ColliderKind::Polygon};

} // namespace

void PhysicsSync::dropped(EntityId entity, const char* what) {
    if (log_ != nullptr && droppedOnce_.insert(entity).second) {
        log_->write(LogEntry{LogSeverity::Info,
                             std::string("Physics: dropped ") + what + " (shown once per entity)",
                             {},
                             {},
                             {},
                             entity});
    }
}

void PhysicsSync::attach(physics::IPhysicsAdapter& adapter) {
    clear();
    adapter_ = &adapter;
}

void PhysicsSync::detach() {
    clear();
    adapter_ = nullptr;
}

void PhysicsSync::clear() {
    bodies_.clear();
    destroyed_.clear();
    commands_.clear();
    droppedOnce_.clear();
}

void PhysicsSync::onEntityDestroyed(Entity /*e*/, EntityId id) {
    if (adapter_ != nullptr) { // without a physics world there is no body to destroy
        destroyed_.push_back(id);
    }
}

std::optional<physics::BodyId> PhysicsSync::bodyOf(EntityId entity) const {
    const auto it = bodies_.find(entity);
    if (it == bodies_.end()) {
        return std::nullopt;
    }
    return it->second.body;
}

void PhysicsSyncInSystem::describe(SystemDescription& d) const {
    d.name("PhysicsSyncIn")
        .purpose("Creates, changes and destroys physics bodies and shapes to match the "
                 "entities' RigidBody and collider components.")
        .phase(TickPhase::PhysicsSyncIn)
        .reads<HierarchyComponent, EntityInfoComponent, PositionComponent, VelocityComponent,
               RigidBodyComponent, BoxColliderComponent, CircleColliderComponent,
               PolygonColliderComponent>();
}

void PhysicsSyncInSystem::update(SystemContext& ctx) {
    if (sync_.adapter_ == nullptr) {
        sync_.commands_.clear(); // no physics world: nothing to synchronize (US-3.21)
        return;
    }
    physics::IPhysicsAdapter& adapter = *sync_.adapter_;
    auto& bodies = sync_.bodies_;

    // (1) Bodies of destroyed and disabled entities (srs.fr.2.117, 3.8; 3.58 step 1).
    std::sort(sync_.destroyed_.begin(), sync_.destroyed_.end());
    for (const EntityId id : sync_.destroyed_) {
        if (const auto it = bodies.find(id); it != bodies.end()) {
            adapter.destroyBody(it->second.body);
            bodies.erase(it);
        }
    }
    sync_.destroyed_.clear();
    for (auto& [id, tracked] : bodies) {
        if (tracked.enabled && !ctx.isEnabled(*ctx.find(id))) {
            adapter.setBodyEnabled(tracked.body, false);
            tracked.enabled = false;
        }
    }

    // (2) New entities with a collider, ascending EntityId (srs.fr.3.2, 3.26; 3.58 step 2).
    std::set<EntityId> candidates;
    const auto collect = [&](Entity e, const auto&) {
        if (!bodies.contains(ctx.idOf(e))) {
            candidates.insert(ctx.idOf(e));
        }
    };
    ctx.each<const BoxColliderComponent>(collect);
    ctx.each<const CircleColliderComponent>(collect);
    ctx.each<const PolygonColliderComponent>(collect);
    for (const EntityId id : candidates) {
        const Entity e = *ctx.find(id);
        const WorldTransform transform = worldTransformOf(ctx, e);
        const BodyDesc desc = bodyDescOf(transform, ctx.tryGet<const RigidBodyComponent>(e));
        const physics::BodyId body = adapter.createBody(id, desc);
        if (body == physics::noBody) {
            continue; // the adapter logged why
        }
        if (const auto* velocity = ctx.tryGet<const VelocityComponent>(e);
            velocity != nullptr && desc.type != BodyType::Static) {
            adapter.setLinearVelocity(body,
                                      Vec2{velocity->xMetersPerSecond, velocity->yMetersPerSecond});
        }
        PhysicsSync::Tracked tracked{body, desc.type, {}, {}, ctx.has<const RigidBodyComponent>(e),
                                     true};
        for (const ColliderKind kind : colliderKinds) {
            if (const std::optional<ShapeDesc> shape =
                    colliderShape(ctx, e, kind, transform.scale)) {
                const auto slot = static_cast<std::size_t>(kind);
                tracked.shapes[slot] = adapter.addShape(body, *shape);
                tracked.shapeDescs[slot] = *shape;
            }
        }
        bodies.emplace(id, tracked);
    }

    // (3) Colliders and RigidBodies added or removed on entities that already had a body
    // (srs.fr.3.8; 3.58 steps 3 and 4).
    for (auto it = bodies.begin(); it != bodies.end();) {
        const EntityId id = it->first;
        PhysicsSync::Tracked& tracked = it->second;
        const std::optional<Entity> e = ctx.find(id);
        if (!e || candidates.contains(id)) {
            ++it; // destroyed entities were handled in (1); new bodies are up to date
            continue;
        }
        const Vec2 scale = worldTransformOf(ctx, *e).scale;
        bool anyCollider = false;
        for (const ColliderKind kind : colliderKinds) {
            const auto slot = static_cast<std::size_t>(kind);
            auto& shapeId = tracked.shapes[slot];
            ShapeDesc& applied = tracked.shapeDescs[slot];
            const std::optional<ShapeDesc> shape = colliderShape(ctx, *e, kind, scale);
            anyCollider = anyCollider || shape.has_value();
            if (shape && !shapeId) {
                shapeId = adapter.addShape(tracked.body, *shape);
                applied = *shape;
            } else if (!shape && shapeId) {
                adapter.removeShape(*shapeId);
                shapeId.reset();
            } else if (shape && shapeId && *shape != applied) {
                // srs.fr.3.25: same kind and is-sensor value: update in place; otherwise
                // recreate (the adapter drops the old pairs silently, srs.fr.3.56).
                if (shape->isSensor == applied.isSensor && shape->layer == applied.layer) {
                    adapter.updateShape(*shapeId, *shape);
                } else {
                    adapter.removeShape(*shapeId);
                    shapeId = adapter.addShape(tracked.body, *shape);
                }
                applied = *shape;
            }
        }
        if (!anyCollider) {
            adapter.destroyBody(tracked.body); // the last collider was removed
            it = bodies.erase(it);
            continue;
        }
        const RigidBodyComponent* rigidBody = ctx.tryGet<const RigidBodyComponent>(*e);
        if (tracked.hasRigidBody != (rigidBody != nullptr)) {
            tracked.type =
                rigidBody != nullptr ? toBodyType(rigidBody->bodyType) : BodyType::Static;
            adapter.setBodyType(tracked.body, tracked.type);
            tracked.hasRigidBody = rigidBody != nullptr;
        }
        ++it;
    }

    // (8) Bodies of entities enabled again.
    for (auto& [id, tracked] : bodies) {
        if (!tracked.enabled && ctx.isEnabled(*ctx.find(id))) {
            adapter.setBodyEnabled(tracked.body, true);
            tracked.enabled = true;
        }
    }

    // Pending writes (srs.fr.3.11, 3.22, 3.55), then marks cleared; children's static and
    // kinematic bodies follow their parent (srs.fr.3.39). Only entities with a body.
    for (const auto& [id, tracked] : bodies) {
        const Entity e = *ctx.find(id);
        const bool positionWritten = ctx.hasPendingWrite<PositionComponent>(e);
        const bool followsParent =
            tracked.type != BodyType::Dynamic && parentOf(ctx, e).has_value();
        if (positionWritten || followsParent) {
            const WorldTransform world = worldTransformOf(ctx, e);
            const physics::BodyState body = adapter.bodyState(tracked.body);
            if (positionWritten || body.positionMeters != world.position ||
                std::abs(body.angleRadians - world.rotationRadians) > 1e-4f) {
                adapter.setTransform(tracked.body, world.position, world.rotationRadians);
            }
            ctx.clearPendingWrite<PositionComponent>(e);
        }
        if (ctx.hasPendingWrite<VelocityComponent>(e)) {
            if (!tracked.enabled) { // srs.fr.3.59
                sync_.dropped(id, "a Velocity write to a disabled body");
            } else if (tracked.type != BodyType::Static) {
                const VelocityComponent& velocity = ctx.get<const VelocityComponent>(e);
                adapter.setLinearVelocity(
                    tracked.body, Vec2{velocity.xMetersPerSecond, velocity.yMetersPerSecond});
            } else { // srs.fr.3.18, 3.59: a static body ignores Velocity
                sync_.dropped(id, "a Velocity write to a static body");
            }
            ctx.clearPendingWrite<VelocityComponent>(e);
        }
    }

    // Forces and impulses, in the order gameplay issued them; they add up (srs.fr.3.21).
    for (const PhysicsSync::Command& command : sync_.commands_) {
        const auto it = bodies.find(command.entity);
        if (it == bodies.end()) {
            sync_.dropped(command.entity, "a force or impulse on an entity without a body");
        } else if (!it->second.enabled) {
            sync_.dropped(command.entity, "a force or impulse on a disabled body");
        } else if (it->second.type != BodyType::Dynamic) {
            sync_.dropped(command.entity, "a force or impulse on a static or kinematic body");
        } else if (command.impulse) {
            adapter.applyImpulse(it->second.body, command.value);
        } else {
            adapter.applyForce(it->second.body, command.value);
        }
    }
    sync_.commands_.clear();
}

void PhysicsSyncOutSystem::describe(SystemDescription& d) const {
    d.name("PhysicsSyncOut")
        .purpose("Writes the positions and velocities physics computed back to the entities.")
        .phase(TickPhase::PhysicsSyncOut)
        .reads<HierarchyComponent>()
        .writesUntracked<PositionComponent, VelocityComponent>()
        .publishes<CollisionEvent>();
}

void PhysicsSyncOutSystem::update(SystemContext& ctx) {
    if (sync_.adapter_ == nullptr) {
        return; // no physics world (US-3.21)
    }
    physics::IPhysicsAdapter& adapter = *sync_.adapter_;
    for (const auto& [id, tracked] : sync_.bodies_) {
        if (tracked.type == BodyType::Static || !tracked.enabled) {
            continue; // physics never moves a static or disabled body (srs.fr.2.117, 3.18)
        }
        const std::optional<Entity> e = ctx.find(id);
        if (!e) {
            continue; // destroyed this tick; its body goes in the next synchronization-in
        }
        const physics::BodyState body = adapter.bodyState(tracked.body);
        const auto* position = ctx.tryGet<const PositionComponent>(*e);
        if (position != nullptr && !ctx.hasPendingWrite<PositionComponent>(*e)) {
            ctx.writeUntracked(*e, localFromWorld(worldTransformOf(ctx, parentOf(ctx, *e)),
                                                  body.positionMeters, body.angleRadians,
                                                  Vec2{position->scaleX, position->scaleY}));
        }
        // srs.fr.3.13: a kinematic body's Velocity is the ECS's own (srs.fr.3.19).
        if (tracked.type == BodyType::Dynamic && ctx.has<const VelocityComponent>(*e) &&
            !ctx.hasPendingWrite<VelocityComponent>(*e)) {
            ctx.writeUntracked(*e, VelocityComponent{body.linearVelocityMetersPerSecond.x,
                                                     body.linearVelocityMetersPerSecond.y});
        }
    }

    // srs.fr.3.15, 3.16, 3.53: the adapter already turned the step's notifications into one event
    // per entity pair, sorted. Destroyed entities get none (srs.fr.2.115).
    for (const physics::CollisionEvent& event : adapter.collisionEvents()) {
        if (!ctx.find(event.entityA) || !ctx.find(event.entityB)) {
            continue;
        }
        ctx.publish(CollisionEvent{event.entityA, event.entityB,
                                   event.phase == physics::ContactPhase::Begin
                                       ? CollisionPhase::Begin
                                       : CollisionPhase::End,
                                   event.sensor, event.colliderPairs});
    }
}

void connectPhysics(World& world, EcsSimulation& simulation, PhysicsSync& sync,
                    physics::IPhysicsAdapter& adapter) {
    world.addObserver(sync);
    world.systems().add([&sync] { return std::make_unique<PhysicsSyncInSystem>(sync); });
    world.systems().add([&sync] { return std::make_unique<PhysicsSyncOutSystem>(sync); });
    simulation.setPhysicsStep(
        [&adapter](const TickContext&) { adapter.step(static_cast<float>(fixedDeltaSeconds)); });
}

} // namespace engine::physics_sync
