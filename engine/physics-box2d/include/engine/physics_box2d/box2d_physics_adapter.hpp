#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/vec2.hpp"
#include "engine/physics/physics_adapter.hpp"

namespace engine::physics_box2d {

// Settings for one Box2D world. Gravity and the sub-step count come from the project's Physics
// settings once those exist (srs.fr.3.9, srs.fr.3.23); these defaults match DEC-036 and the
// Box2D recommendation.
struct Box2DPhysicsConfig {
    Vec2 gravityMetersPerSecondSquared{0.0f, -10.0f};
    int subStepCount = 4; // 1 to 8 (srs.fr.27.8)
    // srs.fr.2.56, 3.24: bit b of entry a says whether layers a and b collide; a pair collides
    // only when both entries allow it. Every pair collides by default (srs.fr.27.43).
    std::array<physics::LayerMask, 32> layerCollisions = [] {
        std::array<physics::LayerMask, 32> all{};
        all.fill(physics::allLayers);
        return all;
    }();
};

// The Physics Adapter implemented with the Box2D v3.1.1 C API (srs.fr.3.1, DEC-014, DEC-020).
// This header has no Box2D type: the world and its ids stay in the .cpp file (R-3).
//
// One instance owns one Box2D world for one ECS World (physics-adapter-design.md section 7).
// Errors are logged to `log` (when given) and the call is ignored; see IPhysicsAdapter.
class Box2DPhysicsAdapter final : public physics::IPhysicsAdapter {
public:
    explicit Box2DPhysicsAdapter(Box2DPhysicsConfig config = {}, ILogSink* log = nullptr);
    ~Box2DPhysicsAdapter() override;

    physics::BodyId createBody(EntityId entity, const physics::BodyDesc& desc) override;
    void destroyBody(physics::BodyId body) override;
    std::optional<physics::BodyId> findBody(EntityId entity) const override;
    void setBodyType(physics::BodyId body, physics::BodyType type) override;
    void setBodyProperties(physics::BodyId body, const physics::BodyDesc& desc) override;
    void setBodyEnabled(physics::BodyId body, bool enabled) override;

    physics::ShapeId addShape(physics::BodyId body, const physics::ShapeDesc& desc) override;
    void removeShape(physics::ShapeId shape) override;
    void updateShape(physics::ShapeId shape, const physics::ShapeDesc& desc) override;
    void setShapeMaterial(physics::ShapeId shape, float friction, float restitution) override;
    void setShapeLayer(physics::ShapeId shape, std::uint8_t layer) override;

    void setTransform(physics::BodyId body, Vec2 positionMeters, float angleRadians) override;
    void setLinearVelocity(physics::BodyId body, Vec2 velocityMetersPerSecond) override;
    void applyForce(physics::BodyId body, Vec2 forceNewtons) override;
    void applyImpulse(physics::BodyId body, Vec2 impulseNewtonSeconds) override;

    void step(float dtSeconds) override;

    physics::BodyState bodyState(physics::BodyId body) const override;
    std::span<const physics::CollisionEvent> collisionEvents() const override;

    std::optional<physics::RaycastHit> raycast(Vec2 originMeters, Vec2 direction,
                                               float maxDistanceMeters,
                                               physics::LayerMask layers = physics::allLayers,
                                               bool includeSensors = false) const override;

    // The mass data Box2D uses for a body now, for tests and diagnostics (srs.fr.3.46): its mass,
    // its rotational inertia about its centre of mass (kg m^2) and that centre in body space.
    float bodyMassKilograms(physics::BodyId body) const;
    float bodyInertiaKilogramMetersSquared(physics::BodyId body) const;
    Vec2 bodyCentreOfMassMeters(physics::BodyId body) const;

private:
    struct World;
    std::unique_ptr<World> world_;
};

} // namespace engine::physics_box2d
