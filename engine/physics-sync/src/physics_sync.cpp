#include "engine/physics_sync/physics_sync.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/tick.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"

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

// The component when the entity has it and it is enabled. The entity's own flag doesn't count.
template <typename C>
const C* enabledComponent(SystemContext& ctx, Entity e) {
    const C* component = ctx.tryGet<const C>(e);
    return component != nullptr && ctx.isComponentEnabled<const C>(e) ? component : nullptr;
}

// How the entity's body moves: as its RigidBody says, or static without one (srs.fr.3.2) and
// while it is disabled (srs.fr.3.31).
BodyType bodyTypeOf(SystemContext& ctx, Entity e) {
    const auto* rigidBody = enabledComponent<RigidBodyComponent>(ctx, e);
    return rigidBody != nullptr ? toBodyType(rigidBody->bodyType) : BodyType::Static;
}

// The body of an entity. Box2D gets world transforms (srs.fr.3.39). A disabled RigidBody still
// gives its mass and other properties, for when it is enabled again.
BodyDesc bodyDescOf(SystemContext& ctx, Entity e, const WorldTransform& world) {
    BodyDesc desc;
    desc.positionMeters = world.position;
    desc.angleRadians = world.rotationRadians;
    desc.type = bodyTypeOf(ctx, e);
    if (const auto* rigidBody = ctx.tryGet<const RigidBodyComponent>(e)) {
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

bool sameProperties(const BodyDesc& a, const BodyDesc& b) {
    return a.massKilograms == b.massKilograms && a.gravityScale == b.gravityScale &&
           a.linearDamping == b.linearDamping && a.fixedRotation == b.fixedRotation;
}

// The collider of kind `kind` on the entity as a shape, if it has an enabled one: a disabled
// collider has no shape (srs.fr.3.30).
std::optional<ShapeDesc> colliderShapeOfKind(SystemContext& ctx, Entity e, ColliderKind kind,
                                             Vec2 scale) {
    switch (kind) {
    case ColliderKind::Box:
        if (const auto* box = enabledComponent<BoxColliderComponent>(ctx, e)) {
            return shapeDescOf(*box, scale);
        }
        break;
    case ColliderKind::Circle:
        if (const auto* circle = enabledComponent<CircleColliderComponent>(ctx, e)) {
            return shapeDescOf(*circle, scale);
        }
        break;
    case ColliderKind::Polygon:
        if (const auto* polygon = enabledComponent<PolygonColliderComponent>(ctx, e)) {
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
        // srs.fr.12.8: every collider of an unlocked entity is a sensor, whatever its own field.
        const auto* unlockable = ctx.tryGet<const UnlockableComponent>(e);
        shape->isSensor = shape->isSensor || (unlockable != nullptr && unlockable->isUnlocked);
    }
    return shape;
}

bool hasCollider(SystemContext& ctx, Entity e) {
    return ctx.has<const BoxColliderComponent>(e) || ctx.has<const CircleColliderComponent>(e) ||
           ctx.has<const PolygonColliderComponent>(e);
}

// srs.fr.3.29, 3.30: a body takes part in physics while its entity and at least one of its
// colliders are enabled.
bool takesPart(SystemContext& ctx, Entity e) {
    return ctx.isEnabled(e) && (enabledComponent<BoxColliderComponent>(ctx, e) != nullptr ||
                                enabledComponent<CircleColliderComponent>(ctx, e) != nullptr ||
                                enabledComponent<PolygonColliderComponent>(ctx, e) != nullptr);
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

void PhysicsSync::onAncestorMoved(World& world, Entity ancestor) {
    if (bodies_.empty()) {
        return;
    }
    struct Visit {
        Entity entity;
        WorldTransform parent;
    };
    std::vector<Visit> pending;
    const auto addChildren = [&](Entity e, const WorldTransform& transform) {
        for (EntityId child = std::as_const(world).get<HierarchyComponent>(e).firstChild;
             child != noEntity;) {
            const std::optional<Entity> found = world.find(child);
            if (!found) {
                break;
            }
            pending.push_back(Visit{*found, transform});
            child = std::as_const(world).get<HierarchyComponent>(*found).nextSibling;
        }
    };
    addChildren(ancestor, engine::worldTransformOf(world, ancestor));
    while (!pending.empty()) {
        const Visit visit = pending.back();
        pending.pop_back();
        WorldTransform transform = visit.parent;
        if (auto* position = world.tryGet<PositionComponent>(visit.entity)) {
            transform = compose(visit.parent, *position);
            const auto it = bodies_.find(world.idOf(visit.entity));
            if (it != bodies_.end() && it->second.type == BodyType::Dynamic &&
                !world.hasPendingWrite<PositionComponent>(visit.entity) &&
                (transform.position != it->second.positionMeters ||
                 transform.rotationRadians != it->second.angleRadians)) {
                *position =
                    localFromWorld(visit.parent, it->second.positionMeters, it->second.angleRadians,
                                   Vec2{position->scaleX, position->scaleY});
                transform.position = it->second.positionMeters;
                transform.rotationRadians = it->second.angleRadians;
            }
        }
        addChildren(visit.entity, transform);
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
        .place(PhasePlace::AfterDispatch)
        .reads<HierarchyComponent, EntityInfoComponent, PositionComponent, VelocityComponent,
               RigidBodyComponent, BoxColliderComponent, CircleColliderComponent,
               PolygonColliderComponent, UnlockableComponent>();
}

void PhysicsSyncInSystem::update(SystemContext& ctx) {
    if (sync_.adapter_ == nullptr) {
        sync_.commands_.clear(); // no physics world: nothing to synchronize (US-3.21)
        return;
    }
    physics::IPhysicsAdapter& adapter = *sync_.adapter_;
    auto& bodies = sync_.bodies_;

    // (1) Bodies of destroyed and disabled entities (srs.fr.2.117, 3.8; 3.58 step 1). A body
    // whose colliders are all disabled goes here too, before (3) takes its shapes and with them
    // its centre of mass, so that it keeps its velocity (srs.fr.3.30).
    std::sort(sync_.destroyed_.begin(), sync_.destroyed_.end());
    for (const EntityId id : sync_.destroyed_) {
        if (const auto it = bodies.find(id); it != bodies.end()) {
            adapter.destroyBody(it->second.body);
            bodies.erase(it);
        }
    }
    sync_.destroyed_.clear();
    for (auto& [id, tracked] : bodies) {
        if (tracked.enabled && !takesPart(ctx, *ctx.find(id))) {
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
        const BodyDesc desc = bodyDescOf(ctx, e, transform);
        const physics::BodyId body = adapter.createBody(id, desc);
        if (body == physics::noBody) {
            continue; // the adapter logged why
        }
        if (const auto* velocity = ctx.tryGet<const VelocityComponent>(e);
            velocity != nullptr && desc.type != BodyType::Static) {
            adapter.setLinearVelocity(body,
                                      Vec2{velocity->xMetersPerSecond, velocity->yMetersPerSecond});
        }
        PhysicsSync::Tracked tracked{
            body, desc.type, desc, {}, {}, true, transform.position, transform.rotationRadians};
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

    // The bodies that were there before (2), still with a collider, for steps 3 to 7. New bodies
    // are up to date.
    struct Existing {
        Entity entity;
        PhysicsSync::Tracked* tracked;
    };
    std::vector<Existing> existing;

    // (3) Colliders added, removed, enabled, disabled, resized or recreated (srs.fr.3.8, 3.25,
    // 3.30, 3.60).
    for (auto it = bodies.begin(); it != bodies.end();) {
        const EntityId id = it->first;
        PhysicsSync::Tracked& tracked = it->second;
        const std::optional<Entity> e = ctx.find(id);
        if (!e || candidates.contains(id)) {
            ++it; // destroyed entities were handled in (1); new bodies are up to date
            continue;
        }
        if (!hasCollider(ctx, *e)) {
            adapter.destroyBody(tracked.body); // the last collider was removed
            it = bodies.erase(it);
            continue;
        }
        const Vec2 scale = worldTransformOf(ctx, *e).scale;
        for (const ColliderKind kind : colliderKinds) {
            const auto slot = static_cast<std::size_t>(kind);
            auto& shapeId = tracked.shapes[slot];
            ShapeDesc& applied = tracked.shapeDescs[slot];
            std::optional<ShapeDesc> shape = colliderShape(ctx, *e, kind, scale);
            if (shape && !shapeId) {
                shapeId = adapter.addShape(tracked.body, *shape);
                applied = *shape;
            } else if (!shape && shapeId) {
                adapter.removeShape(*shapeId);
                shapeId.reset();
            } else if (shape && shapeId && shape->isSensor != applied.isSensor) {
                // srs.fr.3.25: recreate (the adapter drops the old pairs silently, srs.fr.3.56).
                adapter.removeShape(*shapeId);
                shapeId = adapter.addShape(tracked.body, *shape);
                applied = *shape;
            } else if (shape && shapeId) {
                shape->friction = applied.friction; // these three wait for (5)
                shape->restitution = applied.restitution;
                shape->layer = applied.layer;
                if (*shape != applied) {
                    adapter.updateShape(*shapeId, *shape);
                    applied = *shape;
                }
            }
        }
        existing.push_back(Existing{*e, &tracked});
        ++it;
    }

    // (4) Body types, also of a RigidBody added, removed, enabled or disabled (srs.fr.3.8, 3.31).
    for (const auto& [e, body] : existing) {
        PhysicsSync::Tracked& tracked = *body;
        if (const BodyType type = bodyTypeOf(ctx, e); type != tracked.type) {
            adapter.setBodyType(tracked.body, type);
            tracked.type = type;
            // srs.fr.3.19, 3.28: a kinematic body moves at its Velocity, also after it was static.
            if (const auto* velocity = ctx.tryGet<const VelocityComponent>(e);
                velocity != nullptr && type == BodyType::Kinematic) {
                adapter.setLinearVelocity(
                    tracked.body, Vec2{velocity->xMetersPerSecond, velocity->yMetersPerSecond});
            }
        }
    }

    // (5) Friction, restitution (srs.fr.3.57) and layer (srs.fr.3.61); a shape made in (3) has
    // them already.
    for (const auto& [e, tracked] : existing) {
        for (const ColliderKind kind : colliderKinds) {
            const auto slot = static_cast<std::size_t>(kind);
            ShapeDesc& applied = tracked->shapeDescs[slot];
            const std::optional<ShapeDesc> shape = colliderShape(ctx, e, kind, Vec2{1, 1});
            if (!shape || !tracked->shapes[slot]) {
                continue;
            }
            if (shape->friction != applied.friction || shape->restitution != applied.restitution) {
                adapter.setShapeMaterial(*tracked->shapes[slot], shape->friction,
                                         shape->restitution);
                applied.friction = shape->friction;
                applied.restitution = shape->restitution;
            }
            if (shape->layer != applied.layer) {
                adapter.setShapeLayer(*tracked->shapes[slot], shape->layer);
                applied.layer = shape->layer;
            }
        }
    }

    // (6, 7) Gravity scale, linear damping, fixed rotation and mass (srs.fr.3.57). The adapter
    // sets the mass data of a dynamic body again here and in every step above that changes them
    // (srs.fr.3.46).
    for (const auto& [e, tracked] : existing) {
        const BodyDesc desc = bodyDescOf(ctx, e, worldOrigin);
        if (!sameProperties(desc, tracked->properties)) {
            adapter.setBodyProperties(tracked->body, desc);
            tracked->properties = desc;
        }
    }

    // (8) Bodies of entities and colliders enabled again.
    for (auto& [id, tracked] : bodies) {
        if (!tracked.enabled && takesPart(ctx, *ctx.find(id))) {
            adapter.setBodyEnabled(tracked.body, true);
            tracked.enabled = true;
        }
    }

    // (9) Pending Position writes, and static and kinematic bodies that follow their parent
    // (srs.fr.3.11, 3.22, 3.39, 3.55). Only entities with a body.
    for (auto& [id, tracked] : bodies) {
        const Entity e = *ctx.find(id);
        const bool positionWritten = ctx.hasPendingWrite<PositionComponent>(e);
        const bool followsParent =
            tracked.type != BodyType::Dynamic && parentOf(ctx, e).has_value();
        if (positionWritten || followsParent) {
            const WorldTransform world = worldTransformOf(ctx, e);
            if (positionWritten || tracked.positionMeters != world.position ||
                tracked.angleRadians != world.rotationRadians) {
                adapter.setTransform(tracked.body, world.position, world.rotationRadians);
                tracked.positionMeters = world.position;
                tracked.angleRadians = world.rotationRadians;
            }
            ctx.clearPendingWrite<PositionComponent>(e);
        }
    }

    // (10) Pending Velocity writes.
    for (const auto& [id, tracked] : bodies) {
        const Entity e = *ctx.find(id);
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

    // (11) Forces and impulses, in the order gameplay issued them; they add up (srs.fr.3.21).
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
        .place(PhasePlace::First)
        .reads<HierarchyComponent>()
        .writesUntracked<PositionComponent, VelocityComponent>()
        .publishes<CollisionEvent>();
}

void PhysicsSyncOutSystem::update(SystemContext& ctx) {
    if (sync_.adapter_ == nullptr) {
        return; // no physics world (US-3.21)
    }
    physics::IPhysicsAdapter& adapter = *sync_.adapter_;
    // The bodies that physics may have moved: never a static or a disabled one (srs.fr.2.117,
    // 3.18). A destroyed entity's body goes in the next synchronization-in.
    struct Moved {
        Entity entity;
        PhysicsSync::Tracked* tracked;
        physics::BodyState body;
        WorldTransform parent; // before anything is written
        int depth;             // 0 for a root
    };
    std::vector<Moved> moved;
    for (auto& [id, tracked] : sync_.bodies_) {
        const std::optional<Entity> e = ctx.find(id);
        if (tracked.type == BodyType::Static || !tracked.enabled || !e) {
            continue;
        }
        const std::optional<Entity> parent = parentOf(ctx, *e);
        int depth = 0;
        for (std::optional<Entity> above = parent; above; above = parentOf(ctx, *above)) {
            ++depth;
        }
        moved.push_back(Moved{*e, &tracked, adapter.bodyState(tracked.body),
                              worldTransformOf(ctx, parent), depth});
    }
    const auto writePosition = [&ctx](const Moved& m, const WorldTransform& parent) {
        // A kinematic body that stands still keeps its Position to the last bit.
        if (m.tracked->type == BodyType::Kinematic &&
            m.body.linearVelocityMetersPerSecond == Vec2{} &&
            m.body.angularVelocityRadiansPerSecond == 0.0f) {
            return;
        }
        m.tracked->positionMeters = m.body.positionMeters;
        m.tracked->angleRadians = m.body.angleRadians;
        const auto* position = ctx.tryGet<const PositionComponent>(m.entity);
        if (position != nullptr && !ctx.hasPendingWrite<PositionComponent>(m.entity)) {
            ctx.writeUntracked(m.entity,
                               localFromWorld(parent, m.body.positionMeters, m.body.angleRadians,
                                              Vec2{position->scaleX, position->scaleY}));
        }
    };
    // Kinematic bodies first, each relative to where its parent was during the step: then the
    // entity goes along when its parent moves too, and the next synchronization-in brings its body
    // after it (srs.fr.3.22, 3.39, 3.50).
    for (const Moved& m : moved) {
        if (m.tracked->type == BodyType::Kinematic) {
            writePosition(m, m.parent); // its Velocity is the ECS's own (srs.fr.3.13, 3.19)
        }
    }
    // Then the dynamic ones, each after its ancestors: they don't follow them (srs.fr.3.51).
    std::stable_sort(moved.begin(), moved.end(),
                     [](const Moved& a, const Moved& b) { return a.depth < b.depth; });
    for (const Moved& m : moved) {
        if (m.tracked->type != BodyType::Dynamic) {
            continue;
        }
        writePosition(m,
                      m.depth == 0 ? worldOrigin : worldTransformOf(ctx, parentOf(ctx, m.entity)));
        if (ctx.has<const VelocityComponent>(m.entity) &&
            !ctx.hasPendingWrite<VelocityComponent>(m.entity)) {
            ctx.writeUntracked(m.entity, VelocityComponent{m.body.linearVelocityMetersPerSecond.x,
                                                           m.body.linearVelocityMetersPerSecond.y});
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
