// Physics in the Editor's Play mode (US-3.21; srs.fr.3.64 to 3.66, 3.68): Play creates the
// physics world, every Play mode tick steps it, and Stop destroys it before the snapshot is
// restored.
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

#include <gtest/gtest.h>

#include "editor/console_model.hpp"
#include "editor/editor_session.hpp"
#include "editor/editor_types.hpp"
#include "editor/entity_creation.hpp"
#include "editor/play_mode.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/status_bar.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/scene/editor_ids.hpp"

namespace {

class FakeLoop final : public editor::IGameLoopControl {
public:
    bool requestPause() override { return true; }
    bool resume() override { return true; }
    bool requestStep() override { return true; }
};

class NoDialogs final : public editor::ISceneFileDialogs {
public:
    std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& /*folder*/) override {
        return std::nullopt;
    }
    std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& /*folder*/,
                      const std::string& /*defaultName*/) override {
        return std::nullopt;
    }
};

class PlayModePhysicsTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-play-mode-physics-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_ / "Assets");
        paths_.emplace(root_);
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject("Game");
        scenes_.emplace(world_, ids_, *paths_, dialogs_, *recent_, session_, toasts_);
        // As the Editor does it: the PhysicsSync observes the World and its systems are added.
        physics_.observe(world_);
        physics_.addSystems(world_.systems());
        play_.emplace(world_, *scenes_, loop_, status_, console_, toasts_,
                      editor::PlayMode::HasCompileErrors{}, &physics_);
        scenes_->newScene();
    }

    void TearDown() override {
        play_.reset();
        scenes_.reset();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    // One game loop tick through every phase.
    void tick(int count = 1) {
        const engine::InputActionState input;
        for (int i = 0; i < count; ++i) {
            for (const engine::TickPhase phase : engine::tickPhases) {
                play_->runPhase(phase, engine::TickContext{999, input});
            }
        }
    }

    // Entity ▸ Demo ▸ Player at `x`, moving right at `speed` m/s, and Obstacle at `obstacleX`.
    void addPlayerAndObstacle(float x, float speed, float obstacleX) {
        player_ = *scenes_->createEntity(editor::NewEntityKind::DemoPlayer,
                                         {engine::noEntity, {x, 0.0f}});
        obstacle_ = *scenes_->createEntity(editor::NewEntityKind::DemoObstacle,
                                           {engine::noEntity, {obstacleX, 0.0f}});
        world_.get<engine::VelocityComponent>(*world_.find(player_)).xMetersPerSecond = speed;
    }

    float playerX() { return world_.get<engine::PositionComponent>(*world_.find(player_)).xMeters; }

    std::filesystem::path root_;
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    int worldsMade_ = 0;
    engine::physics_sync::PhysicsRuntime physics_{
        [this]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            ++worldsMade_;
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>();
        }};
    engine::World world_{types_};
    engine::EditorIdAllocator ids_;
    std::optional<editor::ProjectPaths> paths_;
    std::optional<editor::RecentScenes> recent_;
    editor::EditorSession session_;
    editor::EditorStatus status_;
    editor::ConsoleModel console_{status_};
    editor::ToastQueue toasts_;
    NoDialogs dialogs_;
    FakeLoop loop_;
    std::optional<editor::SceneWorkspace> scenes_;
    std::optional<editor::PlayMode> play_;
    engine::EntityId player_ = engine::noEntity;
    engine::EntityId obstacle_ = engine::noEntity;
};

TEST_F(PlayModePhysicsTest, EditMode_HasNoPhysicsWorld) {
    addPlayerAndObstacle(0.0f, 5.0f, 3.0f);
    tick(10);
    EXPECT_FALSE(physics_.isRunning());
    EXPECT_EQ(worldsMade_, 0);
    EXPECT_EQ(playerX(), 0.0f);
}

TEST_F(PlayModePhysicsTest, Play_CreatesThePhysicsWorldAndTheBodiesOfTheScene) {
    addPlayerAndObstacle(0.0f, 5.0f, 3.0f);

    ASSERT_TRUE(play_->togglePlay());
    EXPECT_TRUE(physics_.isRunning());
    EXPECT_EQ(worldsMade_, 1);
    tick();

    // srs.fr.3.64: the first synchronization-in creates every collider's body.
    EXPECT_TRUE(physics_.sync().bodyOf(player_));
    EXPECT_TRUE(physics_.sync().bodyOf(obstacle_));
    // srs.fr.3.65: one physics step of 1/60 s in the tick.
    EXPECT_NEAR(playerX(), 5.0f / 60.0f, 1e-4f);
}

TEST_F(PlayModePhysicsTest, Player_StopsAtTheObstacleAndStopRestoresItsPosition) {
    addPlayerAndObstacle(0.0f, 5.0f, 3.0f);
    play_->togglePlay();

    tick(120); // 2 s: without the obstacle the player would reach 10 m

    // srs.fr.3.68: the 1 m player rests against the 1 m obstacle's left side at 2.5 m.
    EXPECT_NEAR(playerX(), 2.0f, 0.02f);
    EXPECT_LE(playerX(), 2.0f + 0.01f);

    play_->togglePlay(); // Stop
    EXPECT_EQ(playerX(), 0.0f);
}

TEST_F(PlayModePhysicsTest, Stop_DestroysThePhysicsWorldAndPlayBuildsANewOne) {
    addPlayerAndObstacle(0.0f, 5.0f, 3.0f);
    play_->togglePlay();
    tick(30);

    play_->togglePlay(); // Stop

    // srs.fr.3.66: no body, velocity or contact is kept.
    EXPECT_FALSE(physics_.isRunning());
    EXPECT_FALSE(physics_.sync().bodyOf(player_));
    tick(10);
    EXPECT_EQ(playerX(), 0.0f);

    play_->togglePlay();
    EXPECT_EQ(worldsMade_, 2);
    tick();
    EXPECT_NEAR(playerX(), 5.0f / 60.0f, 1e-4f); // from the Edit mode Position and Velocity
}

TEST_F(PlayModePhysicsTest, StepWhilePaused_RunsOnePhysicsStep) {
    addPlayerAndObstacle(0.0f, 6.0f, 30.0f);
    play_->togglePlay();
    tick();
    play_->togglePause();
    // While paused the game loop runs no tick, so no physics step runs (srs.fr.1.16, 3.65);
    // Step runs exactly one tick (srs.fr.1.18, 17.14), with its physics step.
    const float before = playerX();
    play_->step();
    tick();
    EXPECT_NEAR(playerX() - before, 6.0f / 60.0f, 1e-4f);
}

TEST_F(PlayModePhysicsTest, StopWithRuntimeEntities_DestroysThemAfterThePhysicsWorld) {
    addPlayerAndObstacle(0.0f, 5.0f, 3.0f);
    play_->togglePlay();
    const engine::Entity spawned = world_.createEntity(world_.allocateRuntimeId());
    world_.add(spawned, engine::PositionComponent{});
    world_.add(spawned, engine::BoxColliderComponent{});
    tick();
    ASSERT_TRUE(physics_.sync().bodyOf(world_.idOf(spawned)));

    play_->togglePlay(); // Stop

    EXPECT_EQ(scenes_->sceneEntities().size(), 3U); // Camera, Player, Obstacle
    play_->togglePlay();
    tick();
    EXPECT_TRUE(physics_.sync().bodyOf(player_));
}

} // namespace
