// The order in which synchronization-in applies the changes of one tick (US-3.17; srs.fr.3.58,
// 3.59).
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "physics_game.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::Entity;
using engine::EntityId;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::Vec2;
using engine::VelocityComponent;
using namespace engine::physics;

// Passes every call on to Box2D and writes down the changes, "<step> <entity id>".
class RecordingAdapter final : public IPhysicsAdapter {
public:
    std::vector<std::string> calls;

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
    void step(float dt) override { box2d_.step(dt); }
    BodyState bodyState(BodyId body) const override { return box2d_.bodyState(body); }
    std::span<const CollisionEvent> collisionEvents() const override {
        return box2d_.collisionEvents();
    }
    std::optional<RaycastHit> raycast(Vec2 origin, Vec2 direction, float distance, LayerMask layers,
                                      bool sensors) const override {
        return box2d_.raycast(origin, direction, distance, layers, sensors);
    }

private:
    void note(const char* step, BodyId body) {
        const auto id = static_cast<std::uint64_t>(entities_.at(body)) -
                        static_cast<std::uint64_t>(engine::firstRuntimeEntityId);
        calls.push_back(std::string(step) + " " + std::to_string(id));
    }

    engine::physics_box2d::Box2DPhysicsAdapter box2d_;
    std::map<BodyId, EntityId> entities_;
    std::map<ShapeId, BodyId> bodies_;
};

// The game of physics_game.hpp on a recording adapter. Entities get the ids 0, 1, 2 and so on.
struct RecordedGame {
    RecordedGame() { sync.attach(adapter); }

    void tick() {
        const engine::InputActionState input;
        for (const engine::TickPhase phase : engine::tickPhases) {
            game.simulation.runPhase(phase, engine::TickContext{game.tickNumber, input});
        }
        ++game.tickNumber;
    }

    RecordingAdapter adapter;
    engine::physics_sync::testing::Game game{0.0f};
    engine::physics_sync::PhysicsSync& sync = game.sync;
};

} // namespace

TEST(SyncInOrder, EveryChangeOfATick_AppliesStepByStepOverAllBodies) {
    RecordedGame recorded;
    auto& game = recorded.game;
    auto& world = game.world;
    std::vector<Entity> e;
    for (int i = 0; i < 6; ++i) {
        e.push_back(game.body({10.0f * static_cast<float>(i), 0}, RigidBodyType::Dynamic));
    }
    world.setEnabled(e[5], false);
    recorded.tick(); // 0 to 4 have a body
    world.setEnabled(e[5], true);
    world.setEnabled(e[4], false);
    recorded.tick(); // 5 too, and the body of 4 is disabled
    recorded.adapter.calls.clear();

    // Issued in an order of its own, higher ids first.
    game.commands.applyImpulse(world.idOf(e[1]), Vec2{1, 0});
    game.commands.applyForce(world.idOf(e[0]), Vec2{1, 0});
    for (const int i : {1, 0}) {
        world.get<VelocityComponent>(e[static_cast<std::size_t>(i)]).yMetersPerSecond = 1.0f;
        world.markWritten<VelocityComponent>(e[static_cast<std::size_t>(i)]);
        world.get<PositionComponent>(e[static_cast<std::size_t>(i)]).yMeters = 5.0f;
        world.markWritten<PositionComponent>(e[static_cast<std::size_t>(i)]);
        world.get<RigidBodyComponent>(e[static_cast<std::size_t>(i)]).massKilograms = 2.0f;
        world.get<BoxColliderComponent>(e[static_cast<std::size_t>(i)]).friction = 0.1f;
        world.get<BoxColliderComponent>(e[static_cast<std::size_t>(i)]).widthMeters = 2.0f;
    }
    world.add(e[1], CircleColliderComponent{});
    world.get<engine::EntityInfoComponent>(e[2]).layer = 4;
    world.setEnabled(e[4], true);
    world.setComponentEnabled<RigidBodyComponent>(e[2], false);
    const Entity late = game.body({100, 0}, std::nullopt);
    world.get<VelocityComponent>(late) = {};
    world.setEnabled(e[5], false);
    world.destroyEntity(e[3]);
    recorded.tick();

    EXPECT_EQ(recorded.adapter.calls, (std::vector<std::string>{
                                          "destroy 3",    "disable 5",                   // (1)
                                          "create 6",     "add shape 6",                 // (2)
                                          "resize 0",     "resize 1",     "add shape 1", // (3)
                                          "type 2",                                      // (4)
                                          "material 0",   "material 1",   "layer 2",     // (5)
                                          "properties 0", "properties 1",                // (6, 7)
                                          "enable 4",                                    // (8)
                                          "move 0",       "move 1",                      // (9)
                                          "velocity 0",   "velocity 1",                  // (10)
                                          "impulse 1",    "force 0", // (11), as issued
                                      }));
    EXPECT_TRUE(game.log.entries.empty());
}

TEST(SyncInOrder, NothingChanged_CallsNothing) {
    RecordedGame recorded;
    const Entity parent = recorded.game.body({0, 0}, std::nullopt);
    const Entity turned = recorded.game.body({3, 1}, std::nullopt);
    recorded.game.world.get<PositionComponent>(parent).rotationRadians = 4.0f; // above half a turn
    recorded.game.world.setParent(turned, parent);
    recorded.game.body({9, 0}, RigidBodyType::Kinematic);
    recorded.tick();
    recorded.adapter.calls.clear();
    recorded.tick();
    recorded.tick();
    EXPECT_TRUE(recorded.adapter.calls.empty());
}

// srs.fr.3.59: what counts is the body after steps 1 to 8 of the same tick.
TEST(SyncInOrder, WriteOnABodyThatChangesInTheSameTick_FollowsItsNewState) {
    RecordedGame recorded;
    auto& game = recorded.game;
    const Entity frozen = game.body({0, 0}, RigidBodyType::Dynamic);
    const Entity freed = game.body({9, 0}, RigidBodyType::Static);
    recorded.tick();
    recorded.adapter.calls.clear();

    game.world.get<RigidBodyComponent>(frozen).bodyType = RigidBodyType::Static;
    game.world.get<RigidBodyComponent>(freed).bodyType = RigidBodyType::Dynamic;
    for (const Entity e : {frozen, freed}) {
        game.world.get<VelocityComponent>(e).xMetersPerSecond = 2.0f;
        game.world.markWritten<VelocityComponent>(e);
        game.commands.applyImpulse(game.world.idOf(e), Vec2{1, 0});
    }
    recorded.tick();
    EXPECT_EQ(recorded.adapter.calls,
              (std::vector<std::string>{"type 0", "type 1", "velocity 1", "impulse 1"}));
    EXPECT_FALSE(game.world.hasPendingWrite<VelocityComponent>(frozen));
    ASSERT_EQ(game.log.entries.size(), 1u); // the write and the push of one entity
    EXPECT_EQ(game.log.entries[0].severity, engine::LogSeverity::Info);
    EXPECT_EQ(game.log.entries[0].entity, game.world.idOf(frozen));

    // Again in the same run: no second message. In a new run: one more.
    game.commands.applyImpulse(game.world.idOf(frozen), Vec2{1, 0});
    recorded.tick();
    EXPECT_EQ(game.log.entries.size(), 1u);
    RecordingAdapter nextRun;
    recorded.sync.attach(nextRun);
    game.commands.applyImpulse(game.world.idOf(frozen), Vec2{1, 0});
    game.simulation.runPhase(engine::TickPhase::PhysicsSyncIn,
                             engine::TickContext{game.tickNumber, {}});
    EXPECT_EQ(game.log.entries.size(), 2u);
    recorded.sync.detach();
}
