// Runs of the Playtest Agent in a real game with physics (US-9.1; srs.fr.9.1, 9.3, 9.42).
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "../unit/ecs/ecs_test_helpers.hpp"
#include "engine/core/input_playback.hpp"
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
using engine::playtest::PlaytestSession;
using engine::playtest::PlaytestSessionReport;
using engine::playtest::SessionOutcome;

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
    [[nodiscard]] engine::playtest::RunMapBounds mapBounds() const override { return bounds; }

    engine::playtest::RunMapBounds bounds{{{{-5.0F, -4.0F}, {5.0F, 4.0F}}}, false};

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
    config.runs = 2;

    const PlaytestSessionReport session = PlaytestSession(config, [](std::uint32_t seed) {
                                              return std::make_unique<Room>(seed);
                                          }).run();

    EXPECT_EQ(session.outcome, SessionOutcome::Completed);
    EXPECT_EQ(session.runsCompleted, 2U);
    ASSERT_EQ(session.runs.size(), 2U);
    // srs.fr.9.42: the run stops there.
    EXPECT_EQ(session.runs[0].report.outcome, engine::RunOutcome::ObjectiveReached);
    EXPECT_LT(session.runs[0].report.ticksExecuted, 300U);
    EXPECT_EQ(session.runs[0].report.settings.agentStrategy, "Objective-seeking");
    EXPECT_EQ(session.runs[0].report.reachedObjectives, std::vector<EntityId>{EntityId{7}});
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
        PlaytestSession session(config, [&](std::uint32_t seed) {
            seeds.push_back(seed);
            ends.emplace_back();
            auto room = std::make_unique<Room>(seed);
            room->world().systems().add(ecs_test::testSystem(
                [](engine::SystemDescription& d) {
                    ecs_test::named("Watch", engine::TickPhase::GameplayRules)(d);
                    d.reads<engine::PlayerInputComponent, engine::PositionComponent>();
                },
                [&ends](engine::SystemContext& ctx) {
                    ctx.each<const engine::PlayerInputComponent, const engine::PositionComponent>(
                        [&ends](const engine::PlayerInputComponent&,
                                const engine::PositionComponent& at) {
                            ends.back() = {at.xMeters, at.yMeters};
                        });
                }));
            return room;
        });
        EXPECT_EQ(session.run([&](const PlaytestRun& run) { heard.push_back(run); }).runs, heard);
        return ends;
    };

    const std::vector<Vec2> first = play();

    EXPECT_EQ(seeds, (std::vector<std::uint32_t>{4'294'967'294U, 4'294'967'295U, 0U, 1U}));
    ASSERT_EQ(heard.size(), 4U);
    EXPECT_EQ(heard[3].index, 3U);
    EXPECT_EQ(heard[3].report.settings.seed, 1U);
    EXPECT_EQ(heard[3].report.ticksExecuted, 300U);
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

    const PlaytestSessionReport session = PlaytestSession(config, [](std::uint32_t seed) {
                                              return std::make_unique<Room>(seed, seed == 0);
                                          }).run();

    EXPECT_EQ(session.outcome, SessionOutcome::Error);
    EXPECT_EQ(session.runsRequested, 3U);
    EXPECT_EQ(session.runsCompleted, 1U);
    ASSERT_EQ(session.runs.size(), 2U);
    EXPECT_EQ(session.runs[0].report.outcome, engine::RunOutcome::MaxTicks);
    EXPECT_EQ(session.runs[1].report.outcome, engine::RunOutcome::Error);
    EXPECT_EQ(session.runs[1].report.ticksExecuted, 0U);
    EXPECT_NE(session.runs[1].report.error.find("No player"), std::string::npos);
    ASSERT_FALSE(log.entries.empty());
    EXPECT_NE(log.entries.back().message.find("No player"), std::string::npos);
}

// srs.fr.9.19, 9.26, 9.48: the report says what the agent's plan rests on.
TEST(PlaytestSession, Notes_StateTheModelAndInferredBounds) {
    engine::playtest::PlaytestSessionConfig config;
    config.maxTicks = 1;
    const auto notesOf = [&config](AgentStrategy strategy,
                                   const engine::playtest::RunMapBounds& bounds) {
        config.strategy = strategy;
        return PlaytestSession(config,
                               [&bounds](std::uint32_t seed) {
                                   auto room = std::make_unique<Room>(seed);
                                   room->bounds = bounds;
                                   return room;
                               })
            .run()
            .runs.at(0)
            .report.notes;
    };
    const engine::playtest::RunMapBounds given{{{{-5.0F, -4.0F}, {5.0F, 4.0F}}}, false};
    engine::playtest::RunMapBounds inferred = given;
    inferred.inferred = true;
    using Notes = std::vector<std::string>;
    const std::string model = "The agent plans with bounding boxes and a fixed player footprint.";
    const std::string obstacles = "No scene has Map Bounds: the map bounds are inferred from the "
                                  "entities tagged Obstacle.";
    EXPECT_EQ(notesOf(AgentStrategy::ObjectiveSeeking, given), Notes{model});
    EXPECT_EQ(notesOf(AgentStrategy::ObjectiveSeeking, inferred), (Notes{model, obstacles}));
    EXPECT_EQ(notesOf(AgentStrategy::ObjectiveSeeking, {}),
              (Notes{model,
                     "The agent's planning area is inferred from the "
                     "colliders other than the player's.",
                     "No map bounds"}));
    EXPECT_EQ(notesOf(AgentStrategy::RandomExploration, given), Notes{});
}

// srs.fr.9.9, 9.20: the player starts outside the map; each run looks for the ticked classes.
TEST(PlaytestSession, Runs_ReportTheBugsTheyLookFor) {
    using engine::headless::BugClass;
    using engine::headless::DetectedBug;
    engine::playtest::PlaytestSessionConfig config;
    config.maxTicks = 5;
    config.runs = 2;
    const auto play = [&config] {
        return PlaytestSession(config,
                               [](std::uint32_t seed) {
                                   auto room = std::make_unique<Room>(seed);
                                   room->bounds = {{{{0.0F, 0.0F}, {1.0F, 1.0F}}}, false};
                                   return room;
                               })
            .run();
    };
    const PlaytestSessionReport session = play();
    EXPECT_EQ(session.outcome, SessionOutcome::Completed); // Stop on failure is off
    ASSERT_EQ(session.runs.size(), 2U);
    const std::vector expected{DetectedBug{BugClass::OutOfBounds, 0, {EntityId{1}}}};
    EXPECT_EQ(session.runs[0].report.bugs, expected);
    EXPECT_EQ(session.runs[1].report.bugs, expected);

    config.checkOutOfBounds = false;
    const PlaytestSessionReport fewer = play();
    EXPECT_TRUE(fewer.runs.at(0).report.bugs.empty());
    EXPECT_EQ(fewer.runs.at(0).report.checkedBugClasses, std::vector{BugClass::MissingCollider});
}

// srs.fr.9.30: the saved scene is checked before a run starts.
TEST(PlaytestSession, StartProblem_IsThatOfTheAgent) {
    engine::playtest::PlaytestSessionConfig config;
    Room playable(0);
    EXPECT_FALSE(sessionStartProblem(config, playable));
    Room empty(0, false);
    EXPECT_EQ(sessionStartProblem(config, empty),
              "No player: add an enabled Player Input to an enabled entity");
    config.inputMap = engine::InputMap{};
    EXPECT_EQ(sessionStartProblem(config, playable), "The Input Map has no movement actions");
}

TEST(PlaytestSession, IncompleteText_CountsTheCompletedRuns) { // srs.fr.9.40
    PlaytestSessionReport report;
    report.runsRequested = 3;
    report.runsCompleted = 3;
    EXPECT_FALSE(sessionIncompleteText(report));
    report.runsCompleted = 1;
    report.outcome = SessionOutcome::Stopped;
    EXPECT_EQ(sessionIncompleteText(report), "Session incomplete: 1 of 3 runs completed");
    report.outcome = SessionOutcome::Error;
    EXPECT_EQ(sessionIncompleteText(report), "Session incomplete: 1 of 3 runs completed");
}

// srs.fr.9.39: Stop ends the running run and starts no further one.
TEST(PlaytestSession, Stop_EndsTheSession) {
    engine::playtest::PlaytestSessionConfig config;
    config.runs = 3;
    config.maxTicks = 100;
    PlaytestSession* running = nullptr;
    PlaytestSession session(config, [&running](std::uint32_t seed) {
        auto room = std::make_unique<Room>(seed);
        room->world().systems().add(
            ecs_test::testSystem(ecs_test::named("Stopper", engine::TickPhase::GameplayRules),
                                 [&running, seed](engine::SystemContext& ctx) {
                                     if (seed == 1 && ctx.tick() == 20) {
                                         running->requestStop();
                                     }
                                 }));
        return room;
    });
    running = &session;

    const PlaytestSessionReport report = session.run();

    EXPECT_EQ(report.outcome, SessionOutcome::Stopped);
    EXPECT_EQ(report.runsCompleted, 1U);
    ASSERT_EQ(report.runs.size(), 2U);
    EXPECT_EQ(report.runs[1].report.outcome, engine::RunOutcome::Stopped);
    EXPECT_EQ(report.runs[1].report.ticksExecuted, 21U);
}

// srs.fr.5.4, 7.11, 7.12: each run leaves a report and an input recording, and playing the
// recording gives the same run.
TEST(PlaytestSession, RunsFolder_GetsReportsAndRecordings_ThatRepeatTheRun) {
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / "aegis-playtest-session-runs";
    std::filesystem::remove_all(folder);
    engine::playtest::PlaytestSessionConfig config;
    config.strategy = AgentStrategy::ObjectiveSeeking;
    config.scene = "Room.scene";
    config.runs = 2;
    config.runsFolder = folder;
    const PlaytestSessionReport session = PlaytestSession(config, [](std::uint32_t seed) {
                                              return std::make_unique<Room>(seed);
                                          }).run();
    EXPECT_FALSE(session.problem) << *session.problem;
    ASSERT_EQ(session.runs.size(), 2U);
    EXPECT_EQ(session.runs[1].report.runNumber, 2U);
    EXPECT_TRUE(std::filesystem::exists(folder / "run-1.json"));
    EXPECT_TRUE(std::filesystem::exists(folder / "run-2.json"));

    const engine::InputRecordingResult read = engine::readInputRecording(folder / "run-2.input");
    ASSERT_TRUE(read.recording) << read.problem;
    EXPECT_EQ(read.recording->header.source, "agent");
    EXPECT_EQ(read.recording->header.seed, 1U);
    engine::RecordedInputSource source(*read.recording);
    Room room(1);
    engine::headless::HeadlessRunConfig replay;
    replay.settings.input = engine::headless::RunInput::Recording;
    replay.settings.stopOnObjective = true;
    replay.inputSource = &source;
    const engine::headless::RunReport replayed =
        engine::headless::HeadlessRun(room.world(), room.simulation()).run(replay).report;
    EXPECT_EQ(replayed.outcome, engine::RunOutcome::ObjectiveReached);
    EXPECT_EQ(replayed.ticksExecuted, session.runs[1].report.ticksExecuted);
    std::filesystem::remove_all(folder);
}

TEST(PlaytestSession, RunName_CountsFromOne) {
    EXPECT_EQ(engine::playtest::playtestRunName(0, 3), "run 1 of 3");
}
