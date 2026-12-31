// The Editor's undo history (US-16.1; srs.fr.16.1 to 16.5, with the Save As remap of
// srs.fr.16.21).
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_session.hpp"
#include "editor/editor_types.hpp"
#include "editor/inspector.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/undo_history.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"

namespace {

class FakeDialogs final : public editor::ISceneFileDialogs {
public:
    std::optional<std::filesystem::path> saveAnswer;
    std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& /*folder*/) override {
        return std::nullopt;
    }
    std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& /*folder*/,
                      const std::string& /*defaultName*/) override {
        return saveAnswer;
    }
};

class UndoHistoryTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-undo-history-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_ / "Assets");
        paths_.emplace(root_);
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject("Game");
        scenes_.emplace(world_, ids_, *paths_, dialogs_, *recent_, session_, toasts_);
        history_.emplace(world_, *scenes_);
        scenes_->onSceneReplaced([this](const std::vector<engine::EntityIdChange>& remap) {
            history_->sceneReplaced(remap);
        });
        scenes_->newScene();
    }

    void TearDown() override {
        history_.reset();
        scenes_.reset();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    engine::Entity camera() { return scenes_->sceneEntities().at(0); }

    std::vector<std::string> names() {
        std::vector<std::string> result;
        for (const engine::Entity e : scenes_->sceneEntities()) {
            result.emplace_back(world_.get<engine::NameComponent>(e).name.view());
        }
        return result;
    }

    // A user action that creates a child of the Camera.
    void addChild(const char* name) {
        history_->perform(std::string("Create ") + name, [&] {
            const engine::Entity e = world_.createEntity(ids_.next().id);
            (void)world_.get<engine::NameComponent>(e).name.assign(name);
            world_.get<engine::EntityInfoComponent>(e).sourceScene = scenes_->sceneId();
            world_.setParent(e, camera());
        });
    }

    std::filesystem::path root_;
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    engine::EditorIdAllocator ids_;
    std::optional<editor::ProjectPaths> paths_;
    std::optional<editor::RecentScenes> recent_;
    editor::EditorSession session_;
    editor::ToastQueue toasts_;
    FakeDialogs dialogs_;
    std::optional<editor::SceneWorkspace> scenes_;
    std::optional<editor::UndoHistory> history_;
};

TEST_F(UndoHistoryTest, NewHistory_IsEmptyWithPlainLabels) {
    EXPECT_FALSE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->undoLabel(), "Undo");
    EXPECT_EQ(history_->redoLabel(), "Redo");
}

TEST_F(UndoHistoryTest, Perform_FieldChange_UndoRevertsAndRedoReapplies) {
    history_->perform("Move Camera",
                      [&] { world_.get<engine::PositionComponent>(camera()).xMeters = 5.0f; });
    EXPECT_EQ(history_->undoLabel(), "Undo Move Camera");

    history_->undo();
    EXPECT_EQ(world_.get<engine::PositionComponent>(camera()).xMeters, 0.0f);
    EXPECT_EQ(history_->redoLabel(), "Redo Move Camera");
    EXPECT_FALSE(history_->canUndo());

    history_->redo();
    EXPECT_EQ(world_.get<engine::PositionComponent>(camera()).xMeters, 5.0f);
    EXPECT_TRUE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
}

TEST_F(UndoHistoryTest, Undo_CreatedEntity_RemovesItAndRedoBringsItBackWithItsId) {
    addChild("Door");
    const engine::EntityId doorId = world_.idOf(scenes_->sceneEntities().at(1));

    history_->undo();
    EXPECT_EQ(names(), std::vector<std::string>{"Camera"});

    history_->redo();
    ASSERT_EQ(names(), (std::vector<std::string>{"Camera", "Door"}));
    const engine::Entity door = scenes_->sceneEntities().at(1);
    EXPECT_EQ(world_.idOf(door), doorId);
    EXPECT_EQ(world_.get<engine::HierarchyComponent>(door).parent, world_.idOf(camera()));
}

// srs.fr.2.106, 2.107: undoing a deletion brings back the same entity with its ID, references and
// scene; undoing a creation doesn't give its ID to the next entity.
TEST_F(UndoHistoryTest, UndoDeletion_RestoresTheIdentityAndNoIdIsUsedTwice) {
    addChild("Door");
    const engine::EntityId cameraId = world_.idOf(camera());
    const engine::EntityId doorId = world_.idOf(scenes_->sceneEntities().at(1));
    history_->perform("Delete Camera", [&] { world_.destroyEntity(camera()); });
    ASSERT_TRUE(scenes_->sceneEntities().empty());

    history_->undo();
    ASSERT_TRUE(world_.find(cameraId).has_value());
    ASSERT_TRUE(world_.find(doorId).has_value());
    const engine::Entity door = *world_.find(doorId);
    EXPECT_EQ(world_.get<engine::HierarchyComponent>(door).parent, cameraId);
    EXPECT_EQ(world_.get<engine::EntityInfoComponent>(door).sourceScene, scenes_->sceneId());
    EXPECT_EQ(ids_.watermark(), doorId);

    history_->undo(); // the creation of Door
    EXPECT_FALSE(world_.find(doorId).has_value());
    addChild("Key");
    EXPECT_GT(world_.idOf(scenes_->sceneEntities().at(1)), doorId);
}

TEST_F(UndoHistoryTest, Undo_KeepsSiblingOrderAndEnabledFlags) {
    addChild("B");
    addChild("A"); // a higher ID but the second child
    history_->perform("Disable B",
                      [&] { world_.setEnabled(scenes_->sceneEntities().at(1), false); });
    history_->undo();

    const engine::Entity cameraEntity = camera();
    const auto& hierarchy = world_.get<engine::HierarchyComponent>(cameraEntity);
    const engine::Entity first = *world_.find(hierarchy.firstChild);
    EXPECT_EQ(world_.get<engine::NameComponent>(first).name.view(), "B");
    EXPECT_TRUE(world_.isEnabled(first));
    history_->redo();
    EXPECT_FALSE(world_.isEnabled(
        *world_.find(world_.get<engine::HierarchyComponent>(camera()).firstChild)));
}

TEST_F(UndoHistoryTest, Perform_AfterUndo_ClearsRedo) {
    addChild("Door");
    history_->undo();
    addChild("Key");
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->undoCount(), 1U);
}

TEST_F(UndoHistoryTest, Undo_MarksTheSceneChanged) {
    dialogs_.saveAnswer = root_ / "Assets" / "Level1.scene";
    addChild("Door");
    ASSERT_TRUE(scenes_->save());
    EXPECT_FALSE(scenes_->hasUnsavedChanges());

    history_->undo();
    EXPECT_TRUE(scenes_->hasUnsavedChanges());
    // The first save gave the scene its asset ID; undone entities still belong to it.
    EXPECT_EQ(names(), std::vector<std::string>{"Camera"});
}

TEST_F(UndoHistoryTest, NewScene_ClearsTheHistory) {
    addChild("Door");
    dialogs_.saveAnswer = root_ / "Assets" / "Level1.scene";
    ASSERT_TRUE(scenes_->save());
    scenes_->newScene();
    EXPECT_FALSE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
}

TEST_F(UndoHistoryTest, SaveAs_RemapsTheHistoryToTheNewIds) {
    dialogs_.saveAnswer = root_ / "Assets" / "Level1.scene";
    ASSERT_TRUE(scenes_->save());
    addChild("Door");
    dialogs_.saveAnswer = root_ / "Assets" / "Copy.scene";
    scenes_->saveAs();
    ASSERT_EQ(scenes_->sceneName(), "Copy");
    const engine::EntityId newCamera = world_.idOf(camera());
    ASSERT_TRUE(history_->canUndo());

    history_->undo();
    EXPECT_EQ(names(), std::vector<std::string>{"Camera"});
    EXPECT_EQ(world_.idOf(camera()), newCamera);

    history_->redo();
    ASSERT_EQ(names(), (std::vector<std::string>{"Camera", "Door"}));
    EXPECT_EQ(world_.get<engine::HierarchyComponent>(scenes_->sceneEntities().at(1)).parent,
              newCamera);
}

} // namespace

// DEC-89.1: undo and redo bring the roots back in their order.
TEST_F(UndoHistoryTest, UndoRedo_KeepTheRootOrder) {
    const std::optional<engine::EntityId> a =
        scenes_->createEntity(editor::NewEntityKind::Empty, {});
    const std::optional<engine::EntityId> b =
        scenes_->createEntity(editor::NewEntityKind::Empty, {});
    ASSERT_TRUE(a && b);
    const engine::EntityId cameraId = world_.idOf(camera());
    const auto rootIds = [this] {
        std::vector<engine::EntityId> ids;
        for (const engine::Entity root : world_.roots()) {
            ids.push_back(world_.idOf(root));
        }
        return ids;
    };
    history_->perform("Move Entity",
                      [&] { world_.setParent(*world_.find(*b), engine::nullEntity, camera()); });
    const std::vector<engine::EntityId> moved{*b, cameraId, *a};
    ASSERT_EQ(rootIds(), moved);

    history_->undo();
    EXPECT_EQ(rootIds(), (std::vector<engine::EntityId>{cameraId, *a, *b}));
    history_->redo();
    EXPECT_EQ(rootIds(), moved);
}

// srs.fr.22.16: Move Up is one undo step, and undo brings the old component order back.
TEST_F(UndoHistoryTest, Undo_MovedComponent_RestoresTheComponentOrder) {
    const std::vector<engine::TypeId> before = world_.componentOrder(camera());
    ASSERT_GE(before.size(), 2u);
    history_->perform("Move Up", [&] {
        (void)editor::moveComponent(world_, {world_.idOf(camera())}, before.back(), -1);
    });
    EXPECT_NE(world_.componentOrder(camera()), before);

    history_->undo();
    EXPECT_EQ(world_.componentOrder(camera()), before);
    history_->redo();
    EXPECT_EQ(world_.componentOrder(camera()).at(before.size() - 2), before.back());
}
