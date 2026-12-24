// A headless run played by an agent through the AgentBridge, and its input recording played back
// (US-9.18; srs.fr.7.6, 9.51).
#include <filesystem>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/bridge/in_process_agent_bridge.hpp"
#include "engine/core/application.hpp"
#include "engine/core/input_playback.hpp"
#include "engine/core/input_recording.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/standard_types.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/playtest/bridged_agent.hpp"
#include "engine/telemetry/recorder.hpp"

namespace {

using engine::EntityId;
using engine::bridge::ActionTransition;
using engine::bridge::Observation;

constexpr EntityId player{1};
constexpr EntityId wall{2};
constexpr engine::Tick runTicks = 200;

// Walks right until it bumps into the wall, then walks up: its answers depend on what it sees.
class WallFollower {
public:
    std::vector<ActionTransition> operator()(const Observation& observation) {
        if (observation.sequence == 0) {
            return {{"MoveRight", true}};
        }
        if (!turned_ && !observation.events.empty()) {
            turned_ = true;
            return {{"MoveRight", false}, {"MoveUp", true}};
        }
        return {};
    }

private:
    bool turned_ = false;
};

// Player, wall and physics, with positions, velocities and events of every tick as text.
struct Game {
    Game() {
        world.beginRun(3);
        engine::addInputSystems(world.systems());
        world.systems().add<engine::playtest::AgentObservationSystem>();
        body(player, 0.0F, engine::RigidBodyType::Dynamic);
        world.add(*world.find(player), engine::PlayerInputComponent{});
        body(wall, 4.0F, engine::RigidBodyType::Static);
        physics.connect(world, simulation);
        physics.start();
    }
    ~Game() { physics.stop(); }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    std::string play(engine::IInputSource& source, engine::InputRecorder* recorder = nullptr) {
        engine::telemetry::TelemetryRecorder telemetry(world, simulation, {});
        engine::Application app(simulation);
        engine::ApplicationConfig config;
        config.headless = true;
        config.maxTicks = runTicks;
        config.inputSource = &source;
        config.inputRecorder = recorder;
        EXPECT_TRUE(app.init(config));
        EXPECT_EQ(app.run(), 0);
        telemetry.finish();

        std::ostringstream out;
        out << std::hexfloat;
        for (const auto& sample : telemetry.recording().samples()) {
            for (const auto& at : sample.transforms) {
                out << sample.tick << ' ' << at.positionMeters.x << ' ' << at.positionMeters.y
                    << '\n';
            }
            for (const auto& velocity : sample.velocities) {
                out << velocity.metersPerSecond.x << ' ' << velocity.metersPerSecond.y << '\n';
            }
        }
        for (const auto& event : telemetry.recording().events()) {
            out << event.tick << ' ' << telemetry.recording().eventType(event).name << '\n';
        }
        return out.str();
    }

    engine::physics_sync::PhysicsRuntime physics{
        []() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(
                engine::physics_box2d::Box2DPhysicsConfig{});
        }};
    engine::World world{engineTypes()};
    engine::EcsSimulation simulation{world};

private:
    static const engine::TypeRegistry& engineTypes() {
        static const engine::TypeRegistry registry = engine::makeStandardTypes();
        return registry;
    }
    void body(EntityId id, float x, engine::RigidBodyType type) {
        const engine::Entity e = world.createEntity(id);
        world.add(e, engine::PositionComponent{x, 0.0F});
        world.add(e, engine::VelocityComponent{});
        world.add(e, engine::BoxColliderComponent{});
        engine::RigidBodyComponent rigidBody;
        rigidBody.bodyType = type;
        rigidBody.gravityScale = 0.0F;
        world.add(e, rigidBody);
    }
};

} // namespace

TEST(AgentRun, ReplaysExactlyFromItsInputRecording) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-agent-run-replay.input";
    std::string played;
    {
        Game game;
        engine::bridge::InProcessAgentBridge bridge{WallFollower{}};
        engine::playtest::BridgedAgent agent(game.world, bridge);
        engine::InputRecorder recorder;
        ASSERT_FALSE(recorder.open(path, {"test build", "test", 3, "agent"}));
        played = game.play(agent.inputSource(), &recorder);

        const auto& at = game.world.get<engine::PositionComponent>(*game.world.find(player));
        EXPECT_NEAR(at.xMeters, 3.0F, 0.05F); // stopped by the wall
        EXPECT_GT(at.yMeters, 2.0F);          // then saw the collision and turned
    }
    engine::InputRecordingResult read = engine::readInputRecording(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(read.recording) << read.problem;

    Game game;
    engine::RecordedInputSource source(std::move(*read.recording));
    EXPECT_EQ(game.play(source), played);
}
