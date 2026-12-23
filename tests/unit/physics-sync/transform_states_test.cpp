// The ECS transform, a pending write and the body transform, and which one wins (US-3.14;
// srs.fr.3.55).
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/world_transform.hpp"
#include "physics_game.hpp"

namespace {

using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyType;
using engine::TickPhase;
using engine::physics_sync::testing::Game;

void run(Game& game, TickPhase phase) {
    const engine::InputActionState input;
    game.simulation.runPhase(phase, engine::TickContext{game.tickNumber, input});
}

float worldX(const Game& game, Entity e) {
    return engine::worldTransformOf(game.world, e).position.x;
}

float bodyX(const Game& game, Entity e) {
    return game.bodyState(e).positionMeters.x;
}

void moveTo(Game& game, Entity e, float x) {
    game.world.get<PositionComponent>(e).xMeters = x;
    game.world.markWritten<PositionComponent>(e);
}

} // namespace

// An ancestor that moves after synchronization-in: the ECS world transform changes now, the bodies
// in the next synchronization-in.
TEST(TransformStates, AncestorMovedAfterSyncIn_BodiesFollowInTheNextOne) {
    for (const auto type : {std::optional<RigidBodyType>{}, std::optional{RigidBodyType::Static},
                            std::optional{RigidBodyType::Kinematic}}) {
        Game game;
        const Entity root = game.world.createEntity();
        game.world.add(root, PositionComponent{});
        const Entity child = game.body({1, 0}, type);
        game.world.setParent(child, root);
        game.tick();

        moveTo(game, root, 10.0f);
        run(game, TickPhase::GameplayRules);
        EXPECT_EQ(worldX(game, child), 11.0f);
        EXPECT_EQ(bodyX(game, child), 1.0f);
        EXPECT_FALSE(game.world.hasPendingWrite<PositionComponent>(child));

        run(game, TickPhase::PhysicsSyncIn);
        EXPECT_EQ(bodyX(game, child), 11.0f);
        EXPECT_FALSE(game.world.hasPendingWrite<PositionComponent>(root) &&
                     game.sync.bodyOf(game.world.idOf(root)).has_value());
    }
}

// Both at once: the written value counts, in the ancestor's new world transform.
TEST(TransformStates, PendingWrite_WinsOverTheAncestorChange) {
    for (const RigidBodyType type :
         {RigidBodyType::Static, RigidBodyType::Kinematic, RigidBodyType::Dynamic}) {
        Game game{0.0f};
        const Entity root = game.world.createEntity();
        game.world.add(root, PositionComponent{});
        const Entity child = game.body({1, 0}, type);
        game.world.setParent(child, root);
        game.tick();

        moveTo(game, child, 3.0f);
        moveTo(game, root, 10.0f);
        run(game, TickPhase::GameplayRules);
        EXPECT_EQ(game.position(child).xMeters, 3.0f);
        EXPECT_EQ(bodyX(game, child), 1.0f);

        game.tick();
        EXPECT_NEAR(bodyX(game, child), 13.0f, 1e-5f);
        EXPECT_NEAR(worldX(game, child), 13.0f, 1e-5f);
        EXPECT_FALSE(game.world.hasPendingWrite<PositionComponent>(child));
    }
}

// Without either, the states agree after every tick, whatever moves the body.
TEST(TransformStates, WithoutChanges_EcsAndBodyAgreeAfterEveryTick) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    const Entity platform = game.body({5, 0}, RigidBodyType::Kinematic);
    game.world.get<engine::VelocityComponent>(platform).xMetersPerSecond = 1.5f;
    for (int i = 0; i < 60; ++i) {
        game.tick();
        for (const Entity e : {crate, platform}) {
            const auto world = engine::worldTransformOf(game.world, e);
            EXPECT_EQ(world.position, game.bodyState(e).positionMeters);
            EXPECT_EQ(world.rotationRadians, game.bodyState(e).angleRadians);
        }
    }
}

// A floor taken away by a Position write or by its parent also lets go of a body that sleeps on it.
TEST(TransformStates, FloorMovedAwayUnderASleepingCrate_TheCrateFalls) {
    for (const bool byParent : {false, true}) {
        Game game;
        const Entity root = game.world.createEntity();
        game.world.add(root, PositionComponent{});
        const Entity floor = game.body({0, 0}, std::nullopt);
        game.world.setParent(floor, root);
        const Entity crate = game.body({0, 1}, RigidBodyType::Dynamic);
        game.tick(300); // long asleep
        ASSERT_NEAR(game.position(crate).yMeters, 1.0f, 0.02f);

        moveTo(game, byParent ? root : floor, 50.0f);
        game.tick(30);
        EXPECT_LT(game.position(crate).yMeters, 0.5f) << byParent;
    }
}

// The same for the sleeping body itself: lifted by a Position write, it falls again.
TEST(TransformStates, SleepingCrateLifted_FallsAgain) {
    Game game;
    game.body({0, 0}, std::nullopt);
    const Entity crate = game.body({0, 1}, RigidBodyType::Dynamic);
    game.tick(300); // long asleep
    moveTo(game, crate, 30.0f);
    game.tick(30);
    EXPECT_LT(game.position(crate).yMeters, 0.5f);
}
