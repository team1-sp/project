// Runs of the Playtest Agent in a real game with physics (US-9.1; srs.fr.9.1, 9.3, 9.42).
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "../unit/ecs/ecs_test_helpers.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/playtest/playtest_session.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

using engine::EntityId;
using engine::Vec2;
using engine::playtest::AgentStrategy;
using engine::playtest::PlaytestRun;

// The demo's mechanics report the reached Objective.
const engine::scripting::GameTypes& types() {
    static const engine::scripting::GameTypes::LoadResult loaded =
        engine::scripting::GameTypes::load(AEGIS_TEST_SCRIPTS_DEMO_MECHANICS);
    if (!loaded.types) {
        throw std::runtime_error(loaded.problem);
    }
    return *loaded.types;
}

// A walled room, 10 m x 8 m, with a wall across it that leaves a gap of two player widths at the
// top, and the Objective behind the wall.
class Room final : public engine::playtest::PlaytestGame {
public:
    explicit Room(std::uint32_t seed, bool withPlayer = true) {
        world_.beginRun(seed);
        engine::addInputSystems(world_.systems());
        types().addSystems(world_.systems());
        body(1, {-3.0F, -2.0F}, {1.0F, 1.0F}, engine::RigidBodyType::Dynamic);
        if (withPlayer) {
            world_.add(*world_.find(EntityId{1}), engine::PlayerInputComponent{});
        }
        body(2, {0.0F, 4.5F}, {12.0F, 1.0F});
        body(3, {0.0F, -4.5F}, {12.0F, 1.0F});
        body(4, {-5.5F, 0.0F}, {1.0F, 8.0F});
        body(5, {5.5F, 0.0F}, {1.0F, 8.0F});
        body(6, {0.0F, -1.0F}, {1.0F, 6.0F});
        const engine::Entity goal = world_.createEntity(EntityId{7});
        world_.add(goal, engine::PositionComponent{3.0F, -2.0F});
        engine::BoxColliderComponent sensor;
        sensor.isSensor = true;
        world_.add(goal, sensor);
        world_.add(goal, engine::ObjectiveComponent{});
        physics_.connect(world_, simulation_);
        physics_.start();
    }
    ~Room() override { physics_.stop(); }
    Room(const Room&) = delete;
    Room& operator=(const Room&) = delete;

    [[nodiscard]] engine::World& world() override { return world_; }
    [[nodiscard]] engine::ISimulation& simulation() override { return simulation_; }
    [[nodiscard]] std::vector<engine::bridge::ObservedBounds> mapBounds() const override {
        return {{{-5.0F, -4.0F}, {5.0F, 4.0F}}};
    }

private:
    void body(std::uint64_t id, Vec2 at, Vec2 size,
              engine::RigidBodyType type = engine::RigidBodyType::Static) {
        const engine::Entity e = world_.createEntity(EntityId{id});
        world_.add(e, engine::PositionComponent{at.x, at.y});
        world_.add(e, engine::VelocityComponent{});
        engine::BoxColliderComponent collider;
        collider.widthMeters = size.x;
        collider.heightMeters = size.y;
        world_.add(e, collider);
        engine::RigidBodyComponent rigidBody;
        rigidBody.bodyType = type;
        rigidBody.gravityScale = 0.0F;
        rigidBody.fixedRotation = true;
        world_.add(e, rigidBody);
    }

    engine::physics_sync::PhysicsRuntime physics_{
        []() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(
                engine::physics_box2d::Box2DPhysicsConfig{});
        }};
    engine::World world_{types().types()};
    engine::EcsSimulation simulation_{world_};
};

} // namespace

TEST(PlaytestSession, ObjectiveSeekingAgent_ReachesTheObjectiveBehindTheWall) {
    engine::playtest::PlaytestSessionConfig config;
    config.strategy = AgentStrategy::ObjectiveSeeking;
    config.maxTicks = 400;

    const std::vector<PlaytestRun> runs = engine::playtest::runPlaytestSession(
        config, [](std::uint32_t seed) { return std::make_unique<Room>(seed); });

    ASSERT_EQ(runs.size(), 1U);
    EXPECT_EQ(runs[0].outcome, engine::RunOutcome::MaxTicks);
    EXPECT_EQ(runs[0].reachedObjectives, std::vector<EntityId>{EntityId{7}});
}

// srs.fr.9.3: run k has the seed (base + k) modulo 2^32, a new game and its own input.
TEST(PlaytestSession, EveryRun_HasItsSeedAndAFreshGame_AndCanBeRepeated) {
    engine::playtest::PlaytestSessionConfig config;
    config.baseSeed = 4'294'967'294U;
    config.runs = 4;
    config.maxTicks = 300;
    std::vector<std::uint32_t> seeds;
    std::vector<Vec2> ends;
    std::vector<PlaytestRun> heard;
    const auto play = [&] {
        seeds.clear();
        ends.clear();
        heard.clear();
        // The session owns the game, so a system watches the player.
        const auto runs = engine::playtest::runPlaytestSession(
            config,
            [&](std::uint32_t seed) {
                seeds.push_back(seed);
                ends.emplace_back();
                auto room = std::make_unique<Room>(seed);
                room->world().systems().add(ecs_test::testSystem(
                    [](engine::SystemDescription& d) {
                        ecs_test::named("Watch", engine::TickPhase::GameplayRules)(d);
                        d.reads<engine::PlayerInputComponent, engine::PositionComponent>();
                    },
                    [&ends](engine::SystemContext& ctx) {
                        ctx.each<const engine::PlayerInputComponent,
                                 const engine::PositionComponent>(
                            [&ends](const engine::PlayerInputComponent&,
                                    const engine::PositionComponent& at) {
                                ends.back() = {at.xMeters, at.yMeters};
                            });
                    }));
                return room;
            },
            [&](const PlaytestRun& run) { heard.push_back(run); });
        EXPECT_EQ(runs, heard);
        return ends;
    };

    const std::vector<Vec2> first = play();

    EXPECT_EQ(seeds, (std::vector<std::uint32_t>{4'294'967'294U, 4'294'967'295U, 0U, 1U}));
    ASSERT_EQ(heard.size(), 4U);
    EXPECT_EQ(heard[3].index, 3U);
    EXPECT_EQ(heard[3].seed, 1U);
    EXPECT_EQ(heard[3].ticksExecuted, 300U);
    EXPECT_NE(first[0], first[1]);
    EXPECT_EQ(play(), first);
}

// srs.fr.9.31, 9.39.
TEST(PlaytestSession, RunThatEndsWithError_EndsTheSession) {
    ecs_test::RecordingLogSink log;
    engine::playtest::PlaytestSessionConfig config;
    config.runs = 3;
    config.maxTicks = 50;
    config.logSink = &log;

    const std::vector<PlaytestRun> runs = engine::playtest::runPlaytestSession(
        config, [](std::uint32_t seed) { return std::make_unique<Room>(seed, seed == 0); });

    ASSERT_EQ(runs.size(), 2U);
    EXPECT_EQ(runs[0].outcome, engine::RunOutcome::MaxTicks);
    EXPECT_EQ(runs[1].outcome, engine::RunOutcome::Error);
    EXPECT_EQ(runs[1].ticksExecuted, 0U);
    ASSERT_FALSE(log.entries.empty());
    EXPECT_NE(log.entries.back().message.find("No player"), std::string::npos);
}

TEST(PlaytestSession, RunName_CountsFromOne) {
    EXPECT_EQ(engine::playtest::playtestRunName(0, 3), "run 1 of 3");
}
