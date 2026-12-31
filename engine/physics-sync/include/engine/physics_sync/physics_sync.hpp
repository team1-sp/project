#pragma once

#include <array>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/world_observer.hpp"
#include "engine/physics/physics_adapter.hpp"

namespace engine {
class EcsSimulation;
class World;
} // namespace engine

namespace engine::physics_sync {

// The collider kinds (engine::ColliderKind) are added in that order, one shape per kind.
using engine::ColliderKind;
using engine::colliderKindCount;

// What one World's physics bodies are, as PhysicsSyncIn last built them, and the entities
// destroyed since. One per World, next to its adapter (physics-adapter-design.md section 7).
// It is the World's observer and must outlive the World's systems. It never calls the adapter
// itself; only the two systems do (DEC-041, srs.fr.3.63).
class PhysicsSync final : public IWorldObserver {
public:
    // `log` (optional) gets the Info messages of dropped writes and commands (srs.fr.3.59).
    explicit PhysicsSync(physics::IPhysicsAdapter& adapter, ILogSink* log = nullptr)
        : adapter_(&adapter)
        , log_(log) {}
    // A PhysicsSync with no physics world yet (US-3.21): its systems do nothing and it ignores
    // destroyed entities until attach() gives it one.
    explicit PhysicsSync(ILogSink* log = nullptr)
        : log_(log) {}

    // Gives it a new, empty physics world (srs.fr.3.64): the next synchronization-in creates
    // the bodies and shapes of every entity again. Forgets everything about the previous one.
    void attach(physics::IPhysicsAdapter& adapter);
    // Forgets the physics world before it is destroyed (srs.fr.3.66): every body, every
    // destroyed entity and every queued push. The systems do nothing until the next attach().
    void detach();
    [[nodiscard]] bool isAttached() const { return adapter_ != nullptr; }

    // srs.fr.2.117, 3.58: the body is destroyed in the next synchronization-in.
    void onEntityDestroyed(Entity e, EntityId id) override;

    // srs.fr.3.51: keeps the entities with a dynamic body below `ancestor` where they are, by
    // computing their Position again without marking it written. One with a pending Position write
    // keeps the written value.
    void onAncestorMoved(World& world, Entity ancestor) override;

    // The body PhysicsSyncIn made for an entity, if any (srs.fr.3.10).
    [[nodiscard]] std::optional<physics::BodyId> bodyOf(EntityId entity) const;

private:
    friend class PhysicsSyncInSystem;
    friend class PhysicsSyncOutSystem;
    friend class PhysicsCommands;

    // A force or impulse a gameplay system issued, applied in the next synchronization-in in the
    // order issued (srs.fr.3.21).
    struct Command {
        EntityId entity;
        bool impulse;
        Vec2 value;
    };

    struct Tracked {
        physics::BodyId body;
        physics::BodyType type;
        physics::BodyDesc properties; // mass, gravity scale, damping and fixed rotation
        std::array<std::optional<physics::ShapeId>, colliderKindCount> shapes;
        std::array<physics::ShapeDesc, colliderKindCount>
            shapeDescs;      // as last given to the adapter
        bool enabled = true; // as last given to the adapter
        // Where the body is: the ECS world transform when it was last brought in step.
        Vec2 positionMeters{};
        float angleRadians = 0.0f;
    };

    // srs.fr.3.59: one Info message per entity per run for a dropped write or command.
    void dropped(EntityId entity, const char* what);

    void clear();

    physics::IPhysicsAdapter* adapter_ = nullptr;
    ILogSink* log_ = nullptr;
    std::map<EntityId, Tracked> bodies_; // ascending EntityId (srs.fr.3.26)
    std::vector<EntityId> destroyed_;
    std::vector<Command> commands_;
    std::set<EntityId> droppedOnce_;
};

// The PhysicsSyncIn system (TickPhase::PhysicsSyncIn, srs.fr.3.63). It runs after the other
// systems of its phase, their events' handlers and the command playback (srs.fr.3.47), in the
// order of srs.fr.3.58:
// (1) destroys the bodies of destroyed entities and disables those of entities disabled since the
//     last synchronization-in, so they take part in no later step (srs.fr.2.117), and those whose
//     colliders are all disabled (srs.fr.3.30);
// (2) creates a body for each entity with a collider and no body, in ascending EntityId, typed by
//     its RigidBody or static without one, at the entity's world transform, with its Velocity
//     and one shape per collider (srs.fr.3.2);
// (3, 4) adds, removes and resizes shapes as colliders come and go or are enabled and disabled,
// destroys
//     the body with the last collider, makes it static when the RigidBody is removed (srs.fr.3.8)
//     and while it is disabled (srs.fr.3.31);
// (5) gives shapes a new friction, restitution and layer (srs.fr.3.61), (6, 7) bodies a new gravity
// scale, linear
//     damping, fixed rotation and mass (srs.fr.3.57), disabled bodies too;
// (8) enables the bodies of entities and colliders enabled again;
// (9 to 11) applies pending writes and pushes (srs.fr.3.11, 3.22): a Position write moves the body
// to the entity's new world transform and a Velocity write sets the velocity of a kinematic or
// dynamic body; both marks are cleared. Static and kinematic bodies of child entities follow their
// parent's world transform (srs.fr.3.39). Physics never moves a static body (srs.fr.3.18).
class PhysicsSyncInSystem final : public ISystem {
public:
    explicit PhysicsSyncInSystem(PhysicsSync& sync)
        : sync_(sync) {}

    void describe(SystemDescription& d) const override;
    void update(SystemContext& ctx) override;

private:
    PhysicsSync& sync_;
};

// The PhysicsSyncOut system (TickPhase::PhysicsSyncOut, srs.fr.3.63) runs before the other systems
// of its phase (srs.fr.3.47): writes the world position
// and rotation of each kinematic and dynamic body to its entity's Position, converted to the
// entity's local transform (srs.fr.3.12, 3.37), and each dynamic body's linear velocity to its
// Velocity (srs.fr.3.13), without pending-write marks; it skips a component that has a pending
// write (srs.fr.3.48). Then it publishes one Collision event per entity pair that started or
// stopped touching in the step (srs.fr.3.15, 3.16, 3.53), in the adapter's sorted order, except
// for entities destroyed since (srs.fr.2.115).
class PhysicsSyncOutSystem final : public ISystem {
public:
    explicit PhysicsSyncOutSystem(PhysicsSync& sync)
        : sync_(sync) {}

    void describe(SystemDescription& d) const override;
    void update(SystemContext& ctx) override;

private:
    PhysicsSync& sync_;
};

// Read-only physics queries for gameplay systems (DEC-55.1): a system that casts rays takes one
// in its constructor, the way PhysicsSyncIn takes its PhysicsSync. It cannot change the physics
// world, so only PhysicsSyncIn and PhysicsSyncOut still change it (DEC-041).
class PhysicsQueries {
public:
    explicit PhysicsQueries(const physics::IPhysicsAdapter& adapter)
        : adapter_(adapter) {}

    // srs.fr.3.17: the nearest collider hit from `startMeters` along `direction`, up to
    // `maxDistanceMeters`, on the given layers (bit n = layer n; all when omitted), counting
    // sensors only when asked. Equal distances go to the lower EntityId; a start inside a
    // collider is a hit at distance 0. A zero direction or a maximum distance that is not a
    // finite number above 0 logs an error and returns nothing.
    [[nodiscard]] std::optional<physics::RaycastHit>
    raycast(Vec2 startMeters, Vec2 direction, float maxDistanceMeters,
            physics::LayerMask layers = physics::allLayers, bool includeSensors = false) const {
        return adapter_.raycast(startMeters, direction, maxDistanceMeters, layers, includeSensors);
    }

private:
    const physics::IPhysicsAdapter& adapter_;
};

// Forces and impulses for gameplay systems (srs.fr.3.21, DEC-56.1): a system that pushes bodies
// takes one in its constructor, like PhysicsQueries. The pushes are queued and PhysicsSyncIn
// applies them after the pending writes, in the order issued; forces and impulses on the same
// body add up. Only dynamic bodies respond: a push on a static or kinematic body, or on an
// entity without a body, is dropped with one Info message per entity per run (srs.fr.3.59).
class PhysicsCommands {
public:
    explicit PhysicsCommands(PhysicsSync& sync)
        : sync_(sync) {}

    // A push for the next step, in newtons, through the body's centre of mass.
    void applyForce(EntityId entity, Vec2 forceNewtons) {
        sync_.commands_.push_back(PhysicsSync::Command{entity, false, forceNewtons});
    }
    // An instant change of momentum, in newton-seconds (a jump), through the centre of mass.
    void applyImpulse(EntityId entity, Vec2 impulseNewtonSeconds) {
        sync_.commands_.push_back(PhysicsSync::Command{entity, true, impulseNewtonSeconds});
    }

private:
    PhysicsSync& sync_;
};

// Connects one World to its Physics Adapter: registers `sync` as the World's observer, adds
// PhysicsSyncIn and PhysicsSyncOut, and makes the PhysicsStep phase step the adapter by exactly
// 1/60 s (srs.fr.3.23). `sync` and `adapter` must outlive the World and the simulation.
void connectPhysics(World& world, EcsSimulation& simulation, PhysicsSync& sync,
                    physics::IPhysicsAdapter& adapter);

} // namespace engine::physics_sync
