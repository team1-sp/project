#pragma once

#include <optional>
#include <span>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/physics/body_desc.hpp"
#include "engine/physics/physics_types.hpp"

namespace engine::physics {

// The only way the engine talks to physics (R-3, DEC-003). No physics library type appears
// here, so the library behind it can be replaced. Each body belongs to one entity; the
// implementation keeps the entity <-> body mapping in both directions (ip.fr.3.4).
//
// Units: meters, kilograms, seconds, radians, y up (DEC-036).
// Errors: no exceptions cross this interface. Misuse (a destroyed BodyId or ShapeId, a second
// body for the same entity, an invalid polygon) is a programming or data error: the
// implementation logs it as an error and ignores the call, or returns noBody / noShape.
// Threading: single-threaded; only PhysicsSyncIn, the game loop's PhysicsStep and
// PhysicsSyncOut call it (DEC-041).
class IPhysicsAdapter {
public:
    virtual ~IPhysicsAdapter() = default;

    // Bodies. A new body has no shapes; add one per collider component (srs.fr.3.2).
    virtual BodyId createBody(EntityId entity, const BodyDesc& desc) = 0;
    // Destroys the body and its shapes. Must be called when the entity is destroyed (E-001).
    virtual void destroyBody(BodyId body) = 0;
    virtual std::optional<BodyId> findBody(EntityId entity) const = 0;
    // Changes how the body moves; a dynamic body gets its mass set again (srs.fr.3.8, 3.46).
    virtual void setBodyType(BodyId body, BodyType type) = 0;
    // srs.fr.3.57: a new mass, gravity scale, linear damping and fixed rotation from `desc`, whose
    // other fields are ignored. The mass data of a dynamic body is set again (srs.fr.3.46).
    virtual void setBodyProperties(BodyId body, const BodyDesc& desc) = 0;
    // srs.fr.2.117, 3.32: a disabled body keeps its shapes, position and velocity, but takes part
    // in no step and no query until it is enabled again. Its touching pairs go at once, without an
    // End event (srs.fr.3.56). Changes made while it is disabled show when it is enabled again;
    // forces and impulses on it are ignored. A new body is enabled.
    virtual void setBodyEnabled(BodyId body, bool enabled) = 0;

    // Shapes. After a shape of a dynamic body is added or removed, the body keeps the mass of
    // its BodyDesc (srs.fr.3.33, srs.fr.3.46).
    virtual ShapeId addShape(BodyId body, const ShapeDesc& desc) = 0;
    virtual void removeShape(ShapeId shape) = 0;
    // srs.fr.3.25: a new size, offset, friction or restitution for a shape of the same type and
    // is-sensor value; a type or is-sensor change needs removeShape and addShape instead.
    virtual void updateShape(ShapeId shape, const ShapeDesc& desc) = 0;
    // srs.fr.3.57: a new friction and restitution alone; the shape keeps its contacts.
    virtual void setShapeMaterial(ShapeId shape, float friction, float restitution) = 0;
    // srs.fr.3.61: the shape collides by the rules of another layer from the next step. Its
    // touching pairs that the new layer doesn't allow go at once, without an End event
    // (srs.fr.3.56).
    virtual void setShapeLayer(ShapeId shape, std::uint8_t layer) = 0;

    // Changes from the ECS, applied before the next step
    // Wakes the body and the bodies that touch it, so that none sleeps on in the air.
    virtual void setTransform(BodyId body, Vec2 positionMeters, float angleRadians) = 0;
    virtual void setLinearVelocity(BodyId body, Vec2 velocityMetersPerSecond) = 0;
    virtual void applyForce(BodyId body, Vec2 forceNewtons) = 0;           // for this step
    virtual void applyImpulse(BodyId body, Vec2 impulseNewtonSeconds) = 0; // instant

    // Simulation: always called with the fixed 1/60 s (R-5)
    virtual void step(float dtSeconds) = 0;

    // Results of the last step
    virtual BodyState bodyState(BodyId body) const = 0;
    // Sorted by (entityA, entityB, sensor, phase) so the order is the same every run. Valid until
    // the next step.
    virtual std::span<const CollisionEvent> collisionEvents() const = 0;

    // Queries
    // srs.fr.3.17: the hit nearest to the start among the colliders on `layers` (sensors only
    // when `includeSensors`); equal distances go to the lower EntityId; a start inside a collider
    // is a hit at distance 0. A zero direction or a maximum distance that is not a finite number
    // above 0 logs an error and returns nothing.
    virtual std::optional<RaycastHit> raycast(Vec2 originMeters, Vec2 direction,
                                              float maxDistanceMeters, LayerMask layers = allLayers,
                                              bool includeSensors = false) const = 0;

protected:
    IPhysicsAdapter() = default;
    IPhysicsAdapter(const IPhysicsAdapter&) = delete;
    IPhysicsAdapter& operator=(const IPhysicsAdapter&) = delete;
};

} // namespace engine::physics
