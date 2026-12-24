// Creating, opening and saving scenes in the Editor (US-15.1; srs.fr.15.1 to 15.10, with the
// unsaved-changes check of srs.fr.15.22 and the save results of srs.fr.15.23).
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_session.hpp"
#include "editor/editor_types.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scene/scene_file.hpp"

namespace {

using editor::SceneWorkspace;
using editor::Toast;
using editor::ToastKind;
using editor::UnsavedChoice;

class FakeDialogs final : public editor::ISceneFileDialogs {
public:
    std::optional<std::filesystem::path> openAnswer;
    std::optional<std::filesystem::path> saveAnswer;
    int openCalls = 0;
    int saveCalls = 0;
    std::string lastDefaultName;

    std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& /*folder*/) override {
        ++openCalls;
        return openAnswer;
    }
    std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& /*folder*/,
                      const std::string& defaultName) override {
        ++saveCalls;
        lastDefaultName = defaultName;
        return saveAnswer;
    }
};

std::string readText(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

class SceneWorkspaceTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-scene-workspace-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_ / "Assets");
        paths_.emplace(root_);
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject("Game");
        workspace_.emplace(world_, ids_, *paths_, dialogs_, *recent_, session_, toasts_);
        workspace_->onSceneReplaced([this](const std::vector<engine::EntityIdChange>& remap) {
            ++replacedCount_;
            lastRemap_ = remap;
        });
    }

    void TearDown() override {
        workspace_.reset();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    std::filesystem::path asset(const char* name) const { return root_ / "Assets" / name; }

    // A saved scene with a Camera, open and clean.
    void saveNewSceneAs(const char* name) {
        workspace_->newScene();
        dialogs_.saveAnswer = asset(name);
        ASSERT_TRUE(workspace_->save());
        (void)toasts_.takePending();
    }

    engine::Entity entityNamed(const char* name) {
        for (const engine::Entity e : workspace_->sceneEntities()) {
            if (world_.get<engine::NameComponent>(e).name.view() == name) {
                return e;
            }
        }
        ADD_FAILURE() << "no entity " << name;
        return engine::Entity{};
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
    std::optional<SceneWorkspace> workspace_;
    int replacedCount_ = 0;
    std::vector<engine::EntityIdChange> lastRemap_;
};

TEST_F(SceneWorkspaceTest, NewScene_NothingLoaded_CreatesUnsavedSceneWithOneCamera) {
    workspace_->newScene();

    ASSERT_TRUE(workspace_->hasScene());
    EXPECT_EQ(workspace_->sceneName(), "Untitled");
    EXPECT_TRUE(workspace_->hasUnsavedChanges());
    const std::vector<engine::Entity> entities = workspace_->sceneEntities();
    ASSERT_EQ(entities.size(), 1U);
    EXPECT_EQ(world_.get<engine::NameComponent>(entities[0]).name.view(), "Camera");
    EXPECT_EQ(world_.idOf(entities[0]), engine::EntityId{1});
    // US-4.2: the Camera entity has a Camera component, whose view starts at its Position.
    EXPECT_TRUE(world_.has<engine::PositionComponent>(entities[0]));
    EXPECT_TRUE(world_.has<engine::CameraComponent>(entities[0]));
    EXPECT_EQ(session_.mainWindowTitle().substr(session_.mainWindowTitle().size() - 9),
              "Untitled*");
    EXPECT_EQ(replacedCount_, 1);
}

TEST_F(SceneWorkspaceTest, Save_NeverSavedScene_AsksForFileNameAndWrites) {
    workspace_->newScene();
    dialogs_.saveAnswer = asset("Level1"); // the extension is added

    EXPECT_TRUE(workspace_->save());

    EXPECT_EQ(dialogs_.saveCalls, 1);
    EXPECT_EQ(dialogs_.lastDefaultName, "Untitled.scene");
    EXPECT_TRUE(std::filesystem::exists(asset("Level1.scene")));
    EXPECT_EQ(workspace_->sceneName(), "Level1");
    EXPECT_FALSE(workspace_->hasUnsavedChanges());
    EXPECT_FALSE(session_.hasUnsavedChanges());
    EXPECT_EQ(toasts_.takePending(), (std::vector<Toast>{{ToastKind::Info, "Saved", {}}}));
    EXPECT_EQ(workspace_->recentScenes(), std::vector<std::string>{"Assets/Level1.scene"});
}

TEST_F(SceneWorkspaceTest, Save_UserCancelsFileName_StaysUnsavedAndReportsNotSaved) {
    workspace_->newScene();

    EXPECT_FALSE(workspace_->save());

    EXPECT_TRUE(workspace_->hasUnsavedChanges());
    const std::vector<Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 1U);
    EXPECT_EQ(toasts[0].kind, ToastKind::Error);
    EXPECT_EQ(toasts[0].text, "Saved 0 of 1 \xC2\xB7 1 not saved");
    EXPECT_EQ(toasts[0].details, std::vector<std::string>{"Untitled"});
}

TEST_F(SceneWorkspaceTest, Save_SavedSceneWithChanges_WritesToItsFileWithoutAsking) {
    saveNewSceneAs("Level1.scene");
    const engine::Entity camera = entityNamed("Camera");
    world_.get<engine::PositionComponent>(camera).xMeters = 3.0f;
    workspace_->markChanged();
    EXPECT_TRUE(session_.hasUnsavedChanges());

    EXPECT_TRUE(workspace_->save());

    EXPECT_EQ(dialogs_.saveCalls, 1); // only the first save asked
    EXPECT_NE(readText(asset("Level1.scene")).find("3.0"), std::string::npos);
    EXPECT_FALSE(session_.hasUnsavedChanges());
}

TEST_F(SceneWorkspaceTest, Save_WriteFails_ShowsReasonAndStaysUnsaved) {
    saveNewSceneAs("Level1.scene");
    workspace_->markChanged();
    // A folder where the file should go makes the write fail.
    std::filesystem::remove(asset("Level1.scene"));
    std::filesystem::create_directories(asset("Level1.scene") / "blocker");

    EXPECT_FALSE(workspace_->save());

    EXPECT_TRUE(workspace_->hasUnsavedChanges());
    const std::vector<Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 2U);
    EXPECT_EQ(toasts[0].kind, ToastKind::Error);
    EXPECT_EQ(toasts[0].text, "Could not save Level1.scene");
    EXPECT_FALSE(toasts[0].details.empty());
    EXPECT_EQ(toasts[1].text, "Saved 0 of 1 \xC2\xB7 1 not saved");
}

TEST_F(SceneWorkspaceTest, OpenScene_PickedFile_LoadsItInPlaceOfTheOldScene) {
    saveNewSceneAs("Level1.scene");
    saveNewSceneAs("Level2.scene");
    replacedCount_ = 0;
    dialogs_.openAnswer = asset("Level1.scene");

    workspace_->openScene();

    EXPECT_EQ(workspace_->sceneName(), "Level1");
    EXPECT_EQ(workspace_->sceneEntities().size(), 1U);
    EXPECT_EQ(world_.entityCount(), 1U); // Level2's camera is gone
    EXPECT_FALSE(workspace_->hasUnsavedChanges());
    EXPECT_EQ(replacedCount_, 1);
    EXPECT_EQ(workspace_->recentScenes(),
              (std::vector<std::string>{"Assets/Level1.scene", "Assets/Level2.scene"}));
}

TEST_F(SceneWorkspaceTest, OpenScene_UserCancelsPicker_ChangesNothing) {
    workspace_->newScene();
    workspace_->openScene();
    EXPECT_EQ(dialogs_.openCalls, 1);
    EXPECT_FALSE(workspace_->unsavedPrompt().has_value());
    EXPECT_EQ(workspace_->sceneName(), "Untitled");
}

TEST_F(SceneWorkspaceTest, OpenScene_DamagedFile_KeepsLoadedSceneAndShowsReason) {
    saveNewSceneAs("Level1.scene");
    std::ofstream(asset("Broken.scene")) << "{ not json";
    dialogs_.openAnswer = asset("Broken.scene");

    workspace_->openScene();

    EXPECT_EQ(workspace_->sceneName(), "Level1");
    EXPECT_EQ(workspace_->sceneEntities().size(), 1U);
    const std::vector<Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 1U);
    EXPECT_EQ(toasts[0].text, "Could not open Broken.scene");
}

TEST_F(SceneWorkspaceTest, NewScene_UnsavedChanges_AsksFirstAndCancelKeepsScene) {
    workspace_->newScene();
    const engine::EntityId firstCamera = world_.idOf(workspace_->sceneEntities()[0]);

    workspace_->newScene();
    ASSERT_TRUE(workspace_->unsavedPrompt().has_value());
    EXPECT_EQ(*workspace_->unsavedPrompt(), std::vector<std::string>{"Untitled"});
    workspace_->answerUnsavedPrompt(UnsavedChoice::Cancel);

    EXPECT_FALSE(workspace_->unsavedPrompt().has_value());
    EXPECT_EQ(world_.idOf(workspace_->sceneEntities()[0]), firstCamera);
}

TEST_F(SceneWorkspaceTest, NewScene_DontSave_DiscardsAndCreatesTheNewScene) {
    workspace_->newScene();
    workspace_->newScene();
    workspace_->answerUnsavedPrompt(UnsavedChoice::DontSave);

    ASSERT_EQ(workspace_->sceneEntities().size(), 1U);
    EXPECT_EQ(world_.entityCount(), 1U);
    // IDs are never reused, also for discarded content (srs.fr.2.107).
    EXPECT_EQ(world_.idOf(workspace_->sceneEntities()[0]), engine::EntityId{2});
}

TEST_F(SceneWorkspaceTest, NewScene_SaveChosenButCancelled_DoesNotReplaceScene) {
    workspace_->newScene();
    workspace_->newScene();
    workspace_->answerUnsavedPrompt(UnsavedChoice::Save); // the save dialog is cancelled

    EXPECT_EQ(world_.idOf(workspace_->sceneEntities()[0]), engine::EntityId{1});
    EXPECT_TRUE(workspace_->hasUnsavedChanges());
}

TEST_F(SceneWorkspaceTest, NewScene_SaveChosen_SavesThenCreates) {
    workspace_->newScene();
    workspace_->newScene();
    dialogs_.saveAnswer = asset("Kept.scene");
    workspace_->answerUnsavedPrompt(UnsavedChoice::Save);

    EXPECT_TRUE(std::filesystem::exists(asset("Kept.scene")));
    EXPECT_EQ(workspace_->sceneName(), "Untitled");
    EXPECT_EQ(world_.idOf(workspace_->sceneEntities()[0]), engine::EntityId{2});
}

TEST_F(SceneWorkspaceTest, OpenRecent_MissingFile_ShowsSceneNotFoundAndRemovesEntry) {
    saveNewSceneAs("Level1.scene");
    std::filesystem::remove(asset("Level1.scene"));

    workspace_->openRecent("Assets/Level1.scene");

    EXPECT_TRUE(workspace_->recentScenes().empty());
    const std::vector<Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 1U);
    EXPECT_EQ(toasts[0].kind, ToastKind::Error);
    EXPECT_EQ(toasts[0].text, "Scene not found");
}

TEST_F(SceneWorkspaceTest, OpenRecent_ExistingFile_LoadsIt) {
    saveNewSceneAs("Level1.scene");
    saveNewSceneAs("Level2.scene");
    workspace_->openRecent("Assets/Level1.scene");
    EXPECT_EQ(workspace_->sceneName(), "Level1");
}

TEST_F(SceneWorkspaceTest, SaveAs_SavedScene_WritesNewFileWithNewIdsAndLoadsIt) {
    saveNewSceneAs("Level1.scene");
    const engine::EntityId oldId = world_.idOf(entityNamed("Camera"));
    dialogs_.saveAnswer = asset("Copy.scene");

    workspace_->saveAs();

    EXPECT_EQ(workspace_->sceneName(), "Copy");
    EXPECT_FALSE(workspace_->hasUnsavedChanges());
    ASSERT_EQ(workspace_->sceneEntities().size(), 1U);
    EXPECT_EQ(world_.entityCount(), 1U);
    const engine::EntityId newId = world_.idOf(entityNamed("Camera"));
    EXPECT_NE(newId, oldId);
    ASSERT_EQ(lastRemap_.size(), 1U);
    EXPECT_EQ(lastRemap_[0], (engine::EntityIdChange{oldId, newId}));
    // Both files exist and can be loaded together (srs.fr.2.85).
    engine::World both(types_);
    EXPECT_FALSE(engine::loadSceneFile(both, asset("Level1.scene"), engine::AssetId{1}).problem);
    const engine::SceneLoadResult copy =
        engine::loadSceneFile(both, asset("Copy.scene"), engine::AssetId{2});
    EXPECT_FALSE(copy.problem);
    EXPECT_TRUE(copy.changedIds.empty());
}

// srs.fr.2.87: the Editor cannot edit Map Bounds yet (US-36.11), and must not lose them.
TEST_F(SceneWorkspaceTest, MapBounds_AreKeptByEverySave_AndNotGivenToANewScene) {
    std::ofstream(asset("Level1.scene"))
        << R"({"format":"aegis-scene","version":1,"highestId":1,)"
        << R"("mapBounds":{"min":[-4,-3],"max":[4,3]},"entities":[{"id":1,"name":"Wall"}]})";
    const auto savedBounds = [&](const char* name) {
        engine::World world(types_);
        return engine::loadSceneFile(world, asset(name), engine::AssetId{1}).mapBounds;
    };
    const engine::MapBounds bounds{{-4.0F, -3.0F}, {4.0F, 3.0F}};
    dialogs_.openAnswer = asset("Level1.scene");
    workspace_->openScene();

    ASSERT_TRUE(workspace_->reloadTypes(types_, [&] { world_.reset(types_); }).applied);
    ASSERT_TRUE(workspace_->createEntity(editor::NewEntityKind::Empty, {}));
    ASSERT_TRUE(workspace_->save());
    EXPECT_EQ(savedBounds("Level1.scene"), bounds);

    dialogs_.saveAnswer = asset("Copy.scene");
    workspace_->saveAs();
    EXPECT_EQ(savedBounds("Copy.scene"), bounds);
    ASSERT_TRUE(workspace_->createEntity(editor::NewEntityKind::Empty, {}));
    ASSERT_TRUE(workspace_->save());
    EXPECT_EQ(savedBounds("Copy.scene"), bounds);

    saveNewSceneAs("New.scene");
    EXPECT_FALSE(savedBounds("New.scene"));
}

TEST_F(SceneWorkspaceTest, SaveAs_Cancelled_ChangesNothing) {
    saveNewSceneAs("Level1.scene");
    dialogs_.saveAnswer.reset();
    workspace_->saveAs();
    EXPECT_EQ(workspace_->sceneName(), "Level1");
    EXPECT_TRUE(toasts_.takePending().empty());
}

TEST_F(SceneWorkspaceTest, RecentScenes_MoreThanTen_KeepsTheTenNewestAndPersists) {
    editor::RecentScenes recent(root_ / "recent.json");
    for (int i = 0; i < 12; ++i) {
        recent.add("Assets/S" + std::to_string(i) + ".scene");
    }
    recent.add("Assets/S5.scene");
    ASSERT_EQ(recent.entries().size(), editor::RecentScenes::capacity);
    EXPECT_EQ(recent.entries().front(), "Assets/S5.scene");
    EXPECT_EQ(recent.entries()[1], "Assets/S11.scene");

    const editor::RecentScenes reread(root_ / "recent.json");
    EXPECT_EQ(reread.entries(), recent.entries());
}

TEST_F(SceneWorkspaceTest, HighestSceneIdIn_ProjectWithScenes_ReturnsHighestRecordedId) {
    saveNewSceneAs("Level1.scene");
    std::filesystem::create_directories(root_ / "Assets" / "Deep");
    std::ofstream(root_ / "Assets" / "Deep" / "Far.scene")
        << R"({"format":"aegis-scene","version":1,"highestId":77,"entities":[]})";
    EXPECT_EQ(editor::highestSceneIdIn(root_), engine::EntityId{77});
}

} // namespace

// US-21.1: a new entity gets the next Editor ID, belongs to the loaded scene and makes it unsaved.
TEST_F(SceneWorkspaceTest, CreateEntity_AddsSceneEntityWithNextEditorId) {
    saveNewSceneAs("Level.scene");

    const std::optional<engine::EntityId> id =
        workspace_->createEntity(editor::NewEntityKind::Box, {engine::noEntity, {2.0f, 1.0f}});

    ASSERT_TRUE(id.has_value());
    EXPECT_EQ(*id, engine::EntityId{2});
    EXPECT_TRUE(workspace_->hasUnsavedChanges());
    const engine::Entity box = entityNamed("Box");
    EXPECT_EQ(world_.get<engine::EntityInfoComponent>(box).sourceScene, workspace_->sceneId());
    EXPECT_EQ(world_.get<engine::PositionComponent>(box).xMeters, 2.0f);
    // It is saved with the scene and comes back when the scene opens again.
    ASSERT_TRUE(workspace_->save());
    dialogs_.openAnswer = asset("Level.scene");
    workspace_->openScene();
    EXPECT_TRUE(world_.has<engine::BoxColliderComponent>(entityNamed("Box")));
}

TEST_F(SceneWorkspaceTest, CreateEntity_NoScene_CreatesNothing) {
    EXPECT_FALSE(workspace_->createEntity(editor::NewEntityKind::Empty, {}).has_value());
    EXPECT_EQ(world_.entityCount(), 0U);
}
