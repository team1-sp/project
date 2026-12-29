// Children follow their ancestors in physics and dynamic bodies stay (US-3.12; srs.fr.3.50 to
// 3.52).
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "engine/core/tick_phase.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/world_transform.hpp"
#include "physics_game.hpp"

namespace {

using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyType;
using engine::SystemContext;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;
using engine::WorldTransform;
using engine::physics_sync::testing::Game;

// Runs a function in the GameplayRules phase of every tick.
class Rules final : public engine::ISystem {
public:
    Rules(std::string name, std::function<void(SystemContext&)> run)
        : name_(std::move(name))
        , run_(std::move(run)) {}
    void describe(engine::SystemDescription& d) const override {
        d.name(name_)
            .purpose("Runs a test's function.")
            .phase(TickPhase::GameplayRules)
            .writes<PositionComponent>();
    }
    void update(SystemContext& ctx) override { run_(ctx); }

private:
    std::string name_;
    std::function<void(SystemContext&)> run_;
};

Entity child(Game& game, Entity parent, PositionComponent local,
             std::optional<RigidBodyType> type) {
    const Entity e = game.body({0, 0}, type);
    game.world.get<PositionComponent>(e) = local;
    game.world.setParent(e, parent);
    return e;
}

void expectNear(const WorldTransform& actual, Vec2 position, float rotation) {
    EXPECT_NEAR(actual.position.x, position.x, 1e-4f);
    EXPECT_NEAR(actual.position.y, position.y, 1e-4f);
    EXPECT_NEAR(actual.rotationRadians, rotation, 1e-4f);
}

} // namespace

TEST(AncestorMoves, DynamicChildOfAWrittenAncestor_StaysAtOnceWithoutAPendingWrite) {
    Game game{0.0f};
    const Entity root = game.world.createEntity();
    game.world.add(root, PositionComponent{});
    const Entity middle = game.world.createEntity(); // no Position of its own
    game.world.setParent(middle, root);
    const Entity crate = child(game, middle, {2, 1, 0.5f, 1, 1}, RigidBodyType::Dynamic);
    WorldTransform seen;
    bool pending = true;
    game.world.systems().add([&] {
        return std::make_unique<Rules>("Mover", [&](SystemContext& ctx) {
            ctx.get<PositionComponent>(root) = PositionComponent{10, -3, 1.2f, -2, 0.5f};
        });
    });
    game.world.systems().add([&] {
        return std::make_unique<Rules>("Reader", [&](SystemContext& ctx) {
            seen = engine::worldTransformOf(game.world, crate);
            pending = ctx.hasPendingWrite<PositionComponent>(crate);
        });
    });
    game.tick();

    expectNear(seen, {2, 1}, 0.5f); // already for the next system of the phase
    EXPECT_EQ(seen.scale, (Vec2{-2, 0.5f}));
    EXPECT_FALSE(pending);
    game.tick(5);
    expectNear(engine::worldTransformOf(game.world, crate), {2, 1}, 0.5f);
    EXPECT_NEAR(game.bodyState(crate).positionMeters.x, 2.0f, 1e-4f);
}

TEST(AncestorMoves, DynamicChildWithAPendingWrite_KeepsTheWrittenLocalPosition) {
    Game game{0.0f};
    const Entity root = game.world.createEntity();
    game.world.add(root, PositionComponent{});
    const Entity crate = child(game, root, {2, 0, 0, 1, 1}, RigidBodyType::Dynamic);
    bool write = true;
    game.world.systems().add([&] {
        return std::make_unique<Rules>("Mover", [&](SystemContext& ctx) {
            if (std::exchange(write, false)) {
                ctx.get<PositionComponent>(crate).yMeters = 4.0f;
                ctx.get<PositionComponent>(root).xMeters = 10.0f;
            }
        });
    });
    game.tick();
    EXPECT_EQ(game.position(crate).xMeters, 2.0f);
    game.tick();
    EXPECT_NEAR(game.bodyState(crate).positionMeters.x, 12.0f, 1e-4f);
    EXPECT_NEAR(game.bodyState(crate).positionMeters.y, 4.0f, 1e-4f);
}

TEST(AncestorMoves, ChildrenOfAMovingPlatform_FollowExceptDynamicOnes) {
    Game game{0.0f};
    // The children get the lower ids, so an ascending pass would meet them before their parent.
    const Entity rider = game.body({0, 3}, RigidBodyType::Kinematic);
    const Entity sign = game.body({0, -3}, std::nullopt);
    const Entity crate = game.body({5, 20}, RigidBodyType::Dynamic);
    const Entity platform = game.body({0, 0}, RigidBodyType::Kinematic);
    game.world.get<VelocityComponent>(platform).xMetersPerSecond = 6.0f;
    game.world.get<VelocityComponent>(rider).yMetersPerSecond = 3.0f; // on top of the platform's
    for (const Entity e : {rider, sign, crate}) {
        game.world.setParent(e, platform);
    }
    game.tick(60);

    EXPECT_NEAR(game.position(platform).xMeters, 6.0f, 1e-3f);
    expectNear(engine::worldTransformOf(game.world, rider), {6, 6}, 0);
    EXPECT_EQ(game.position(sign).xMeters, 0.0f);
    expectNear(engine::worldTransformOf(game.world, crate), {5, 20}, 0);
    game.world.get<VelocityComponent>(platform).xMetersPerSecond = 0.0f;
    game.world.markWritten<VelocityComponent>(platform);
    game.tick();
    // The bodies are in step again one synchronization-in after the last move.
    EXPECT_NEAR(game.bodyState(rider).positionMeters.x, 6.0f, 1e-3f);
    EXPECT_NEAR(game.bodyState(sign).positionMeters.x, 6.0f, 1e-3f);
}

TEST(AncestorMoves, StillKinematicChildOfATurningParent_NeverDrifts) {
    Game game{0.0f};
    const Entity root = game.world.createEntity();
    game.world.add(root, PositionComponent{});
    const PositionComponent local{2, 1, 0.8f, 1, 1};
    const Entity arm = child(game, root, local, RigidBodyType::Kinematic);
    game.world.systems().add([&] {
        return std::make_unique<Rules>("Turner", [&](SystemContext& ctx) {
            ctx.get<PositionComponent>(root).rotationRadians += 0.01f;
        });
    });
    game.tick(600);

    EXPECT_EQ(game.position(arm).xMeters, local.xMeters);
    EXPECT_EQ(game.position(arm).yMeters, local.yMeters);
    EXPECT_EQ(game.position(arm).rotationRadians, local.rotationRadians);
}

TEST(AncestorMoves, DynamicChildOfAFallingDynamicParent_IsPlacedAfterItsParent) {
    Game game; // gravity on
    const Entity inner = game.body({3, 0}, RigidBodyType::Dynamic);
    const Entity outer = game.body({0, 0}, RigidBodyType::Dynamic);
    game.world.setParent(inner, outer);
    game.tick(30);

    for (const Entity e : {inner, outer}) {
        const WorldTransform world = engine::worldTransformOf(game.world, e);
        EXPECT_NEAR(world.position.x, game.bodyState(e).positionMeters.x, 1e-4f);
        EXPECT_NEAR(world.position.y, game.bodyState(e).positionMeters.y, 1e-4f);
    }
    EXPECT_NEAR(game.position(inner).yMeters, 0.0f, 1e-4f); // both fell the same way
}
