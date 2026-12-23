// The order in which synchronization-in applies the changes of one tick (US-3.17; srs.fr.3.58,
// 3.59).
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "physics_game.hpp"
#include "recording_adapter.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::Vec2;
using engine::VelocityComponent;
using engine::physics_sync::testing::RecordedGame;
using engine::physics_sync::testing::RecordingAdapter;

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
