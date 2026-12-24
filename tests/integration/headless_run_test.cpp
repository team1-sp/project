// The complete simulation (recorded input, ECS, physics, gameplay, telemetry) run headless and
// windowed through the game loop (US-7.1; srs.fr.7.1 to 7.6). No raylib or window is linked here.
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "../unit/ecs/ecs_test_helpers.hpp"
#include "engine/core/application.hpp"
#include "engine/core/frame_renderer.hpp"
#include "engine/core/input_playback.hpp"
#include "engine/core/window.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/standard_types.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/telemetry/recorder.hpp"
#include "engine/telemetry/recording.hpp"

namespace {

using engine::Entity;
using engine::EntityId;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::Vec2;
using engine::VelocityComponent;

constexpr Tick runTicks = 240;
constexpr EntityId player{1};
constexpr EntityId wall{2};
constexpr EntityId drifter{3};

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = engine::makeStandardTypes();
    return registry;
}

// The player walks right into the wall, lets go and walks up.
constexpr const char* recordingText = "aegis-input-recording 1\n"
                                      "build test\n"
                                      "scene test\n"
                                      "seed 0\n"
                                      "source hand-written\n"
                                      "length 240\n"
                                      "complete yes\n"
                                      "entries\n"
                                      "5 +MoveRight\n"
                                      "130 -MoveRight +MoveUp\n"
                                      "executed 240\n";

enum class Input { None, Recording };

// Counts what must not happen in a headless run.
struct GraphicsUse {
    int windowsOpened = 0;
    int framesRendered = 0;
};

class CountingRenderer final : public engine::IFrameRenderer {
public:
    explicit CountingRenderer(GraphicsUse& use)
        : use_(use) {}
    void renderFrame() override { ++use_.framesRendered; }

private:
    GraphicsUse& use_;
};

// A window whose render frames take unequal times, so some run no tick and some several.
class UnevenWindow final : public engine::IWindow {
public:
    explicit UnevenWindow(std::chrono::nanoseconds& realTime)
        : realTime_(realTime) {}
    [[nodiscard]] bool shouldClose() const override { return false; }
    void collectInput() override {}
    void beginFrame() override {}
    void presentFrame() override {
        realTime_ += std::chrono::milliseconds(5 + (frame_++ * 17) % 50);
    }
    void setTitle(const std::string& /*title*/) override {}

private:
    std::chrono::nanoseconds& realTime_;
    int frame_ = 0;
};

// One run of a small game: a player with input, a wall, and a body that the gameplay random
// number generator pushes about. Everything the run did, tick by tick, is in `log`.
struct GameRun {
    GameRun(bool headless, Input input, std::uint32_t seed) {
        world.beginRun(seed);
        engine::addInputSystems(world.systems());
        world.systems().add(ecs_test::testSystem(
            [](SystemDescription& d) {
                ecs_test::named("Drift", engine::TickPhase::GameplayRules)(d);
                d.writes<VelocityComponent>();
                d.usesRandom();
            },
            [](SystemContext& ctx) {
                VelocityComponent& velocity = ctx.get<VelocityComponent>(*ctx.find(drifter));
                velocity.xMetersPerSecond = ctx.random().nextFloat() * 4.0F - 2.0F;
            }));
        body(player, {0.0F, 0.0F}, RigidBodyType::Dynamic);
        world.add(*world.find(player), engine::PlayerInputComponent{});
        world.add(*world.find(player), engine::InputStateComponent{});
        body(wall, {4.0F, 0.0F}, RigidBodyType::Static);
        body(drifter, {0.0F, 20.0F}, RigidBodyType::Dynamic);
        physics.connect(world, simulation);
        physics.start();
        engine::telemetry::TelemetryRecorder recorder(world, simulation, {});

        std::chrono::nanoseconds realTime{0};
        CountingRenderer renderer(graphics);
        engine::Application app(
            simulation, renderer,
            [&](const engine::WindowConfig&) -> std::unique_ptr<engine::IWindow> {
                ++graphics.windowsOpened;
                return std::make_unique<UnevenWindow>(realTime);
            },
            [&realTime] { return realTime; });
        std::optional<engine::RecordedInputSource> recorded;
        engine::ApplicationConfig config;
        config.headless = headless;
        config.maxTicks = runTicks;
        if (input == Input::Recording) {
            engine::InputRecordingResult read = engine::parseInputRecording(recordingText);
            EXPECT_TRUE(read.recording) << read.problem;
            recorded.emplace(std::move(*read.recording));
            config.inputSource = &*recorded;
        }
        EXPECT_TRUE(app.init(config));
        EXPECT_EQ(app.run(), 0);
        EXPECT_EQ(app.ticksExecuted(), runTicks);
        app.shutdown();
        recorder.finish();
        log = describe(recorder.recording());
        collisions = recorder.recording().events().size();
        playerAt = world.get<PositionComponent>(*world.find(player));
        physics.stop();
    }

    engine::physics_sync::PhysicsRuntime physics{
        []() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            engine::physics_box2d::Box2DPhysicsConfig config;
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(config);
        }};
    engine::World world{types()};
    engine::EcsSimulation simulation{world};
    GraphicsUse graphics;
    std::string log;
    std::size_t collisions = 0;
    PositionComponent playerAt;

private:
    void body(EntityId id, Vec2 at, RigidBodyType type) {
        const Entity e = world.createEntity(id);
        world.add(e, PositionComponent{at.x, at.y});
        world.add(e, VelocityComponent{});
        world.add(e, engine::BoxColliderComponent{});
        RigidBodyComponent rigidBody;
        rigidBody.bodyType = type;
        rigidBody.gravityScale = 0.0F;
        world.add(e, rigidBody);
    }

    // Positions, velocities and events at every tick number (srs.fr.7.6), exact to the last bit.
    static std::string describe(const engine::telemetry::TelemetryRecording& recording) {
        std::ostringstream out;
        out << std::hexfloat;
        for (const engine::telemetry::TickSample& sample : recording.samples()) {
            out << "tick " << sample.tick << '\n';
            for (const auto& t : sample.transforms) {
                out << static_cast<std::uint64_t>(t.entity) << " at " << t.positionMeters.x << ' '
                    << t.positionMeters.y << ' ' << t.rotationRadians << '\n';
            }
            for (const auto& v : sample.velocities) {
                out << static_cast<std::uint64_t>(v.entity) << " moves " << v.metersPerSecond.x
                    << ' ' << v.metersPerSecond.y << '\n';
            }
        }
        for (const engine::telemetry::EventRecord& event : recording.events()) {
            out << "event " << event.tick << ' ' << recording.eventType(event).name << ' '
                << recording.name(event.publisher) << ' ' << event.dispatchedTick.value_or(0);
            for (const EntityId id : recording.entities(event)) {
                out << ' ' << static_cast<std::uint64_t>(id);
            }
            out << '\n';
        }
        return out.str();
    }
};

} // namespace

// srs.fr.7.1, 7.2, 7.4: input, ECS, physics, gameplay and telemetry run; no window, no rendering.
TEST(HeadlessRun, RunsTheCompleteSimulationWithoutGraphics) {
    const GameRun run(true, Input::Recording, 7);
    EXPECT_EQ(run.graphics.windowsOpened, 0);
    EXPECT_EQ(run.graphics.framesRendered, 0);
    // The recorded input moved the player, the wall stopped it, and the collision was recorded.
    EXPECT_NEAR(run.playerAt.xMeters, 3.0F, 0.05F);
    EXPECT_GT(run.playerAt.yMeters, 5.0F);
    EXPECT_GE(run.collisions, 1U);
}

// srs.fr.7.3: without a source the run's input is None.
TEST(HeadlessRun, WithoutARecording_GetsNoInput) {
    const GameRun run(true, Input::None, 7);
    EXPECT_EQ(run.playerAt.xMeters, 0.0F);
    EXPECT_EQ(run.playerAt.yMeters, 0.0F);
}

// srs.fr.7.6: whether headless or windowed, and whatever the render frames take.
TEST(HeadlessRun, GivesTheSameStatesAndEventsAsAWindowedRun) {
    const GameRun headless(true, Input::Recording, 7);
    const GameRun again(true, Input::Recording, 7);
    const GameRun windowed(false, Input::Recording, 7);
    EXPECT_GT(windowed.graphics.framesRendered, 0);
    EXPECT_FALSE(headless.log.empty());
    EXPECT_TRUE(headless.log == again.log);
    EXPECT_TRUE(headless.log == windowed.log);
}

// srs.fr.7.5: the seed decides the gameplay random numbers.
TEST(HeadlessRun, AnotherSeed_GivesAnotherRun) {
    EXPECT_FALSE(GameRun(true, Input::Recording, 7).log == GameRun(true, Input::Recording, 8).log);
}
