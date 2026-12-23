// Play, Pause and Step in the Editor (US-17.2; srs.fr.17.9 to 17.15).
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/console_model.hpp"
#include "editor/editor_session.hpp"
#include "editor/editor_types.hpp"
#include "editor/play_mode.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/status_bar.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"

namespace {

class FakeLoop final : public editor::IGameLoopControl {
public:
    bool requestPause() override {
        calls.push_back("pause");
        return true;
    }
    bool resume() override {
        calls.push_back("resume");
        return true;
    }
    bool requestStep() override {
        calls.push_back("step");
        return true;
    }
    std::vector<std::string> calls;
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

// A gameplay system that moves every Position right by one metre per tick.
class MoveRightSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override {
        d.name("MoveRight").purpose("Moves every position right.").group("Rules");
        d.writes<engine::PositionComponent>();
    }
    void update(engine::SystemContext& ctx) override {
        ctx.each<engine::PositionComponent>(
            [](engine::PositionComponent& position) { position.xMeters += 1.0f; });
    }
};

class PlayModeTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-play-mode-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_ / "Assets");
        paths_.emplace(root_);
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject("Game");
        scenes_.emplace(world_, ids_, *paths_, dialogs_, *recent_, session_, toasts_);
        world_.systems().defineGroup("Rules", engine::TickPhase::GameplayRules, "Test rules.");
        world_.systems().addGameplay<MoveRightSystem>();
        play_.emplace(world_, *scenes_, loop_, status_, console_, toasts_,
                      [this] { return compileErrors_; });
    }

    void TearDown() override {
        play_.reset();
        scenes_.reset();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    // One game loop tick through every phase.
    void tick() {
        const engine::InputActionState input;
        for (const engine::TickPhase phase : engine::tickPhases) {
            play_->runPhase(phase, engine::TickContext{999, input});
        }
    }

    float cameraX() {
        return world_.get<engine::PositionComponent>(scenes_->sceneEntities().at(0)).xMeters;
    }

    std::filesystem::path root_;
    engine::TypeRegistry types_ = editor::makeEditorTypes();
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
    bool compileErrors_ = false;
    std::optional<editor::SceneWorkspace> scenes_;
    std::optional<editor::PlayMode> play_;
};

TEST_F(PlayModeTest, NoScene_CannotPlay) {
    EXPECT_FALSE(play_->canPlay());
    EXPECT_FALSE(play_->togglePlay());
    EXPECT_FALSE(play_->isPlaying());
}

TEST_F(PlayModeTest, EditMode_TicksRunNoSystems) {
    scenes_->newScene();
    tick();
    EXPECT_EQ(cameraX(), 0.0f);
    EXPECT_EQ(play_->ticksExecuted(), 0U);
}

TEST_F(PlayModeTest, Play_RunsSystemsAndCountsItsOwnTicks) {
    scenes_->newScene();
    ASSERT_TRUE(play_->togglePlay());
    EXPECT_TRUE(play_->isPlaying());
    EXPECT_EQ(status_.mode, editor::EditorMode::Play);
    EXPECT_EQ(play_->counterText(), "Tick \xE2\x80\x94 \xC2\xB7 0 executed \xC2\xB7 0.00 s");

    tick();
    tick();
    EXPECT_EQ(cameraX(), 2.0f);
    EXPECT_EQ(play_->ticksExecuted(), 2U);
    EXPECT_EQ(play_->counterText(), "Tick 1 \xC2\xB7 2 executed \xC2\xB7 0.03 s");
}

TEST_F(PlayModeTest, Stop_RestoresTheSnapshotAndKeepsUnsavedState) {
    scenes_->newScene();
    const bool unsavedBefore = scenes_->hasUnsavedChanges();
    play_->togglePlay();
    tick();
    world_.createEntity(world_.allocateRuntimeId()); // spawned during play

    EXPECT_FALSE(play_->togglePlay());

    EXPECT_FALSE(play_->isPlaying());
    EXPECT_EQ(status_.mode, editor::EditorMode::Edit);
    EXPECT_EQ(cameraX(), 0.0f);
    EXPECT_EQ(world_.entityCount(), 1U);
    EXPECT_EQ(scenes_->hasUnsavedChanges(), unsavedBefore);
}

// srs.fr.2.106, 2.107: Stop brings back the same entities with their IDs, references and scene,
// and lowers no watermark; runtime IDs start again in the next run.
TEST_F(PlayModeTest, Stop_KeepsIdentitiesAndTheWatermark) {
    scenes_->newScene();
    const engine::Entity camera = scenes_->sceneEntities().at(0);
    const engine::EntityId cameraId = world_.idOf(camera);
    const auto childId = scenes_->createEntity(editor::NewEntityKind::Empty, {});
    ASSERT_TRUE(childId.has_value());
    world_.setParent(*world_.find(*childId), camera);
    const engine::AssetId scene = scenes_->sceneId();

    play_->togglePlay();
    world_.destroyEntity(camera); // and its child
    const auto madeInPlay = scenes_->createEntity(editor::NewEntityKind::Empty, {});
    ASSERT_TRUE(madeInPlay.has_value());
    const engine::EntityId spawned = world_.allocateRuntimeId();
    EXPECT_EQ(spawned, engine::firstRuntimeEntityId);
    world_.createEntity(spawned);
    play_->togglePlay();

    ASSERT_EQ(world_.entityCount(), 2U);
    ASSERT_TRUE(world_.find(cameraId).has_value());
    ASSERT_TRUE(world_.find(*childId).has_value());
    const engine::Entity child = *world_.find(*childId);
    EXPECT_EQ(world_.get<engine::HierarchyComponent>(child).parent, cameraId);
    EXPECT_EQ(world_.get<engine::EntityInfoComponent>(child).sourceScene, scene);
    EXPECT_EQ(ids_.watermark(), *madeInPlay);
    const auto next = scenes_->createEntity(editor::NewEntityKind::Empty, {});
    ASSERT_TRUE(next.has_value());
    EXPECT_GT(*next, *madeInPlay);

    play_->togglePlay();
    EXPECT_EQ(world_.allocateRuntimeId(), engine::firstRuntimeEntityId);
}

TEST_F(PlayModeTest, PlayAgain_StartsTheCounterAtZero) {
    scenes_->newScene();
    play_->togglePlay();
    tick();
    play_->togglePlay();
    play_->togglePlay();
    EXPECT_EQ(play_->ticksExecuted(), 0U);
    tick();
    EXPECT_EQ(cameraX(), 1.0f);
}

TEST_F(PlayModeTest, PauseAndStep_UseTheGameLoop) {
    scenes_->newScene();
    play_->togglePlay();
    EXPECT_FALSE(play_->canStep());
    loop_.calls.clear();

    play_->togglePause();
    EXPECT_TRUE(play_->isPaused());
    EXPECT_EQ(status_.mode, editor::EditorMode::Paused);
    EXPECT_TRUE(play_->canStep());
    play_->step();
    play_->togglePause();

    EXPECT_FALSE(play_->isPaused());
    EXPECT_EQ(status_.mode, editor::EditorMode::Play);
    EXPECT_EQ(loop_.calls, (std::vector<std::string>{"pause", "step", "resume"}));
}

TEST_F(PlayModeTest, PauseInEditMode_DoesNothing) {
    scenes_->newScene();
    play_->togglePause();
    play_->step();
    EXPECT_TRUE(loop_.calls.empty());
}

TEST_F(PlayModeTest, CompileErrors_RefusePlayWithToast) {
    scenes_->newScene();
    compileErrors_ = true;
    EXPECT_FALSE(play_->togglePlay());
    const std::vector<editor::Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 1U);
    EXPECT_EQ(toasts[0].text, "Fix errors in Console first");
}

TEST_F(PlayModeTest, CounterText_GroupsThousands) {
    scenes_->newScene();
    play_->togglePlay();
    for (int i = 0; i < 1240; ++i) {
        tick();
    }
    EXPECT_EQ(play_->counterText(), "Tick 1 239 \xC2\xB7 1 240 executed \xC2\xB7 20.67 s");
}

} // namespace

// srs.fr.20.7: the Stats overlay's physics step time is the real time of the last tick's physics
// phases, PhysicsSyncIn to PhysicsSyncOut, and starts at 0 with every Play.
TEST_F(PlayModeTest, PhysicsStepTime_MeasuresThePhysicsPhasesOfTheLastTick) {
    using namespace std::chrono_literals;
    std::chrono::steady_clock::time_point now{};
    play_->setClock([&now] {
        const std::chrono::steady_clock::time_point read = now;
        now += 2ms; // every reading is 2 ms after the one before
        return read;
    });
    scenes_->newScene();
    ASSERT_TRUE(play_->togglePlay());
    EXPECT_EQ(play_->physicsStepMilliseconds(), 0.0);

    tick();
    EXPECT_DOUBLE_EQ(play_->physicsStepMilliseconds(), 2.0);

    play_->stop();
    ASSERT_TRUE(play_->togglePlay());
    EXPECT_EQ(play_->physicsStepMilliseconds(), 0.0);
}
