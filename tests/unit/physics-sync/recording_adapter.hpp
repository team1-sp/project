#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/core/input_actions.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "physics_game.hpp"

// Physics on an adapter that writes down what it is told, for the tests of who calls it and when.
namespace engine::physics_sync::testing {

using physics::BodyDesc;
using physics::BodyId;
using physics::BodyState;
using physics::BodyType;
using physics::CollisionEvent;
using physics::LayerMask;
using physics::RaycastHit;
using physics::ShapeDesc;
using physics::ShapeId;

// Passes every call on to Box2D and writes down the changes, "<step> <entity id>".
class RecordingAdapter final : public physics::IPhysicsAdapter {
public:
    std::vector<std::string> calls;
    std::vector<float> steps; // the time each step was given, in seconds
    mutable int reads = 0;    // of body states and collision events

    BodyId createBody(EntityId entity, const BodyDesc& desc) override {
        const BodyId body = box2d_.createBody(entity, desc);
        entities_[body] = entity;
        note("create", body);
        return body;
    }
    void destroyBody(BodyId body) override {
        note("destroy", body);
        box2d_.destroyBody(body);
    }
    std::optional<BodyId> findBody(EntityId entity) const override {
        return box2d_.findBody(entity);
    }
    void setBodyType(BodyId body, BodyType type) override {
        note("type", body);
        box2d_.setBodyType(body, type);
    }
    void setBodyProperties(BodyId body, const BodyDesc& desc) override {
        note("properties", body);
        box2d_.setBodyProperties(body, desc);
    }
    void setBodyEnabled(BodyId body, bool enabled) override {
        note(enabled ? "enable" : "disable", body);
        box2d_.setBodyEnabled(body, enabled);
    }
    ShapeId addShape(BodyId body, const ShapeDesc& desc) override {
        note("add shape", body);
        const ShapeId shape = box2d_.addShape(body, desc);
        bodies_[shape] = body;
        return shape;
    }
    void removeShape(ShapeId shape) override {
        note("remove shape", bodies_.at(shape));
        box2d_.removeShape(shape);
    }
    void updateShape(ShapeId shape, const ShapeDesc& desc) override {
        note("resize", bodies_.at(shape));
        box2d_.updateShape(shape, desc);
    }
    void setShapeMaterial(ShapeId shape, float friction, float restitution) override {
        note("material", bodies_.at(shape));
        box2d_.setShapeMaterial(shape, friction, restitution);
    }
    void setShapeLayer(ShapeId shape, std::uint8_t layer) override {
        note("layer", bodies_.at(shape));
        box2d_.setShapeLayer(shape, layer);
    }
    void setTransform(BodyId body, Vec2 position, float angle) override {
        note("move", body);
        box2d_.setTransform(body, position, angle);
    }
    void setLinearVelocity(BodyId body, Vec2 velocity) override {
        note("velocity", body);
        box2d_.setLinearVelocity(body, velocity);
    }
    void applyForce(BodyId body, Vec2 force) override {
        note("force", body);
        box2d_.applyForce(body, force);
    }
    void applyImpulse(BodyId body, Vec2 impulse) override {
        note("impulse", body);
        box2d_.applyImpulse(body, impulse);
    }
    void step(float dt) override {
        steps.push_back(dt);
        box2d_.step(dt);
    }
    BodyState bodyState(BodyId body) const override {
        ++reads;
        return box2d_.bodyState(body);
    }
    std::span<const CollisionEvent> collisionEvents() const override {
        ++reads;
        return box2d_.collisionEvents();
    }
    std::optional<RaycastHit> raycast(Vec2 origin, Vec2 direction, float distance, LayerMask layers,
                                      bool sensors) const override {
        return box2d_.raycast(origin, direction, distance, layers, sensors);
    }

private:
    void note(const char* step, BodyId body) {
        const auto id = static_cast<std::uint64_t>(entities_.at(body)) -
                        static_cast<std::uint64_t>(firstRuntimeEntityId);
        calls.push_back(std::string(step) + " " + std::to_string(id));
    }

    physics_box2d::Box2DPhysicsAdapter box2d_;
    std::map<BodyId, EntityId> entities_;
    std::map<ShapeId, BodyId> bodies_;
};

// The game of physics_game.hpp on a recording adapter. Entities get the ids 0, 1, 2 and so on.
struct RecordedGame {
    RecordedGame() { sync.attach(adapter); }

    void tick() {
        const InputActionState input;
        for (const TickPhase phase : tickPhases) {
            game.simulation.runPhase(phase, TickContext{game.tickNumber, input});
        }
        ++game.tickNumber;
    }

    RecordingAdapter adapter;
    Game game{0.0f};
    PhysicsSync& sync = game.sync;
};

} // namespace engine::physics_sync::testing
