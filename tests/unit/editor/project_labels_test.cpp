// Deleting tags and layers of a project (US-2.10; srs.fr.2.54 to 2.58).
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "build_test_support.hpp"
#include "editor/console_model.hpp"
#include "editor/editor_types.hpp"
#include "editor/play_mode.hpp"
#include "editor/project_labels.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/status_bar.hpp"
#include "editor/undo_history.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/layer_collisions.hpp"

namespace {

using engine::EntityInfoComponent;
using engine::TagId;

constexpr TagId player{2};
constexpr TagId enemy{3};
constexpr TagId coin{4};

// A component of a project's scripts with a field that holds a tag.
struct SeekerComponent {
    static constexpr std::string_view typeName = "Seeker";
    TagId seeks = engine::untaggedTag;
};

engine::TypeRegistry typesWithSeeker() {
    engine::TypeRegistry types;
    engine::registerCoreComponents(types);
    engine::registerRenderComponents(types);
    types.component<SeekerComponent>()
        .describe("Seeks a tag.")
        .field("seeks", &SeekerComponent::seeks, engine::Unit::None, "The tag it seeks");
    types.finalize();
    return types;
}

class FakeLoop final : public editor::IGameLoopControl {
public:
    bool requestPause() override { return true; }
    bool resume() override { return true; }
    bool requestStep() override { return true; }
};

// A project with the tags Untagged, Obstacle, Player, Enemy and Coin.
class ProjectLabelsTest : public build_test::BuildFixture {
protected:
    void SetUp() override {
        BuildFixture::SetUp();
        scenes_.emplace(seekerWorld_, ids_, *paths_, sceneDialogs_, *recent_, session_, toasts_);
        history_.emplace(seekerWorld_, *scenes_);
        scenes_->onSceneReplaced([this](const auto& remap) { history_->sceneReplaced(remap); });
        play_.emplace(seekerWorld_, *scenes_, loop_, status_, console_, toasts_);
        for (const char* name : {"Enemy", "Coin"}) {
            ASSERT_EQ(editor::addProjectTag(paths_->projectFile(), metadata_, name).error, "");
        }
        metadata_.tagsAndLayers.layers.at(5) = "Water";
        labels_.emplace(*paths_, metadata_, *scenes_, *history_, *play_);
    }

    void TearDown() override {
        labels_.reset();
        play_.reset();
        history_.reset();
        BuildFixture::TearDown();
    }

    // The loaded scene's first entity, which a new scene has: the Camera.
    engine::Entity first() { return scenes_->sceneEntities().at(0); }
    EntityInfoComponent& info() { return seekerWorld_.get<EntityInfoComponent>(first()); }
    SeekerComponent& seeker() { return seekerWorld_.get<SeekerComponent>(first()); }

    // A saved scene whose entity has `tag`, `layer` and a Seeker for `seeks`; it stays open.
    void saveSceneWith(const char* name, TagId tag, std::uint8_t layer, TagId seeks) {
        scenes_->newScene();
        info().tag = tag;
        info().layer = layer;
        seekerWorld_.add(first(), SeekerComponent{seeks});
        sceneDialogs_.saveAnswer = asset(name);
        ASSERT_TRUE(scenes_->save());
    }
    void open(const char* name) {
        scenes_->openRecent(std::string("Assets/") + name);
        ASSERT_EQ(scenes_->scenePath(), asset(name));
    }

    engine::TypeRegistry seekerTypes_ = typesWithSeeker();
    engine::World seekerWorld_{seekerTypes_};
    std::optional<editor::UndoHistory> history_;
    FakeLoop loop_;
    editor::EditorStatus status_;
    editor::ConsoleModel console_{status_};
    std::optional<editor::PlayMode> play_;
    std::optional<editor::ProjectLabels> labels_;
};

// srs.fr.2.58: entities with the deleted tag become Untagged, and the later tags move down in
// every scene file, the loaded scene and the fields that hold a tag.
TEST_F(ProjectLabelsTest, DeleteTag_ClosesTheGapInEverySceneOfTheProject) {
    saveSceneWith("Level1.scene", enemy, 0, coin);
    saveSceneWith("Level2.scene", player, 0, enemy);
    const std::string untouched = build_test::readText(asset("Level2.scene"));
    saveSceneWith("Level3.scene", coin, 0, player);
    info().tag = enemy; // an unsaved change

    const editor::LabelDeletion deleted = labels_->deleteTag(enemy);

    ASSERT_TRUE(deleted.succeeded()) << deleted.error;
    EXPECT_EQ(deleted.scenesChanged, 3u);
    EXPECT_TRUE(deleted.warnings.empty());
    const std::vector<std::string> tags{"Untagged", "Obstacle", "Player", "Coin"};
    EXPECT_EQ(metadata_.tagsAndLayers.tags, tags);
    EXPECT_EQ(editor::readProjectMetadata(paths_->projectFile()).metadata.tagsAndLayers.tags, tags);
    EXPECT_EQ(info().tag, engine::untaggedTag); // Level3, still open
    EXPECT_EQ(seeker().seeks, player);
    open("Level1.scene");
    EXPECT_EQ(info().tag, engine::untaggedTag);
    EXPECT_EQ(seeker().seeks, enemy); // Coin is now number 3
    open("Level2.scene");
    EXPECT_EQ(info().tag, player);
    EXPECT_EQ(seeker().seeks, engine::untaggedTag);
    open("Level3.scene");
    EXPECT_EQ(info().tag, enemy); // Coin
    EXPECT_NE(build_test::readText(asset("Level2.scene")), untouched);
}

TEST_F(ProjectLabelsTest, DeleteTag_SceneThatDoesNotUseItOrALaterOne_IsNotWritten) {
    saveSceneWith("Level1.scene", player, 0, player);
    const std::string before = build_test::readText(asset("Level1.scene"));

    const editor::LabelDeletion deleted = labels_->deleteTag(coin);

    ASSERT_TRUE(deleted.succeeded()) << deleted.error;
    EXPECT_EQ(deleted.scenesChanged, 0u);
    EXPECT_EQ(build_test::readText(asset("Level1.scene")), before);
}

TEST_F(ProjectLabelsTest, DeleteTag_UndoSteps_UseTheNewNumbers) {
    saveSceneWith("Level1.scene", coin, 0, coin);
    history_->perform("Set Tag", [this] { info().tag = enemy; });

    ASSERT_TRUE(labels_->deleteTag(enemy).succeeded());
    EXPECT_EQ(info().tag, engine::untaggedTag);
    history_->undo();
    EXPECT_EQ(info().tag, enemy); // Coin
    EXPECT_EQ(seeker().seeks, enemy);
    history_->redo();
    EXPECT_EQ(info().tag, engine::untaggedTag);
}

// Nothing may change when a scene would keep old tag numbers.
TEST_F(ProjectLabelsTest, DeleteTag_SceneThatCannotBeRead_ChangesNothing) {
    saveSceneWith("Level1.scene", coin, 0, coin);
    const std::string before = build_test::readText(asset("Level1.scene"));
    build_test::writeText(asset("Conflict.scene"), "<<<<<<< HEAD");
    const editor::TagsAndLayers labels = metadata_.tagsAndLayers;

    const editor::LabelDeletion deleted = labels_->deleteTag(enemy);

    EXPECT_NE(deleted.error.find("Assets/Conflict.scene"), std::string::npos) << deleted.error;
    EXPECT_EQ(metadata_.tagsAndLayers, labels);
    EXPECT_EQ(info().tag, coin);
    EXPECT_EQ(build_test::readText(asset("Level1.scene")), before);
}

// The project file cannot be written: the scenes already written get their old text back.
TEST_F(ProjectLabelsTest, DeleteTag_ProjectFileCannotBeWritten_PutsTheScenesBack) {
    saveSceneWith("Level1.scene", coin, 0, coin);
    const std::string before = build_test::readText(asset("Level1.scene"));
    std::filesystem::path temporary = paths_->projectFile(); // written first, then renamed
    temporary += ".tmp";
    std::filesystem::create_directory(temporary);

    const editor::LabelDeletion deleted = labels_->deleteTag(enemy);

    EXPECT_FALSE(deleted.succeeded());
    EXPECT_EQ(deleted.scenesChanged, 0u);
    EXPECT_EQ(info().tag, coin);
    EXPECT_EQ(build_test::readText(asset("Level1.scene")), before);
}

TEST_F(ProjectLabelsTest, DeleteTag_BuiltGameInsideTheProject_KeepsItsScenes) {
    saveSceneWith("Level1.scene", coin, 0, coin);
    const std::string before = build_test::readText(asset("Level1.scene"));
    const std::filesystem::path data = paths_->root() / "Builds" / "Data";
    build_test::writeText(data / "game.json", "{}");
    build_test::writeText(data / "Assets" / "Level1.scene", before);

    ASSERT_TRUE(labels_->deleteTag(enemy).succeeded());

    EXPECT_EQ(build_test::readText(data / "Assets" / "Level1.scene"), before);
    EXPECT_NE(build_test::readText(asset("Level1.scene")), before);
}

// The scripts are not built, so what their components hold is not known (srs.fr.2.22).
TEST_F(ProjectLabelsTest, DeleteTag_ComponentOfAnUnknownType_IsKeptWithAWarning) {
    saveSceneWith("Level1.scene", coin, 0, coin);
    std::string text = build_test::readText(asset("Level1.scene"));
    text.replace(text.find("Seeker"), 6, "Hunter");
    build_test::writeText(asset("Level1.scene"), text);

    const editor::LabelDeletion deleted = labels_->deleteTag(enemy);

    ASSERT_TRUE(deleted.succeeded()) << deleted.error;
    ASSERT_EQ(deleted.warnings.size(), 1u);
    EXPECT_NE(deleted.warnings.front().find("Hunter"), std::string::npos);
    EXPECT_NE(build_test::readText(asset("Level1.scene")).find("\"seeks\": 4"), std::string::npos);
}

// srs.fr.2.81: Player is an ordinary tag; Untagged and Obstacle stay in every project.
TEST_F(ProjectLabelsTest, DeleteTag_UntaggedObstacleOrNotInTheList_IsRefused) {
    EXPECT_NE(labels_->deleteTag(engine::untaggedTag).error.find("Untagged"), std::string::npos);
    EXPECT_NE(labels_->deleteTag(engine::obstacleTag).error.find("Obstacle"), std::string::npos);
    EXPECT_FALSE(labels_->deleteTag(TagId{5}).succeeded());
    EXPECT_EQ(metadata_.tagsAndLayers.tags.size(), 5u);
}

TEST_F(ProjectLabelsTest, Delete_DuringPlayMode_IsRefused) {
    saveSceneWith("Level1.scene", coin, 5, coin);
    play_->togglePlay();
    ASSERT_TRUE(play_->isPlaying());
    EXPECT_FALSE(labels_->deleteTag(enemy).succeeded());
    EXPECT_FALSE(labels_->deleteLayer(5).succeeded());
    play_->togglePlay();
    EXPECT_TRUE(labels_->deleteTag(enemy).succeeded());
}

// srs.fr.2.58: entities on a deleted layer move to Default; other layers keep their slots.
TEST_F(ProjectLabelsTest, DeleteLayer_MovesItsEntitiesToDefault) {
    metadata_.tagsAndLayers.layers.at(6) = "Air";
    engine::physics::setLayersCollide(metadata_.tagsAndLayers.collisions, 5, 6, false);
    saveSceneWith("Level1.scene", player, 5, coin);
    saveSceneWith("Level2.scene", player, 6, coin);

    const editor::LabelDeletion deleted = labels_->deleteLayer(5);

    ASSERT_TRUE(deleted.succeeded()) << deleted.error;
    EXPECT_EQ(deleted.scenesChanged, 1u);
    const editor::ProjectMetadata saved =
        editor::readProjectMetadata(paths_->projectFile()).metadata;
    EXPECT_EQ(saved.tagsAndLayers, metadata_.tagsAndLayers);
    EXPECT_EQ(saved.tagsAndLayers.layers.at(5), "");
    EXPECT_EQ(saved.tagsAndLayers.layers.at(6), "Air");
    EXPECT_TRUE(engine::physics::layersCollide(saved.tagsAndLayers.collisions, 5, 6));
    EXPECT_EQ(info().layer, 6); // Level2, still open
    EXPECT_EQ(info().tag, player);
    open("Level1.scene");
    EXPECT_EQ(info().layer, 0);
    EXPECT_EQ(info().tag, player);
}

TEST_F(ProjectLabelsTest, DeleteLayer_DefaultOrUnnamedSlot_IsRefused) {
    EXPECT_FALSE(labels_->deleteLayer(0).succeeded());
    EXPECT_FALSE(labels_->deleteLayer(9).succeeded());
    EXPECT_FALSE(labels_->deleteLayer(32).succeeded());
}

TEST_F(ProjectLabelsTest, DeleteTag_Player_IsAllowed) {
    ASSERT_TRUE(labels_->deleteTag(player).succeeded());
    EXPECT_EQ(metadata_.tagsAndLayers.tags,
              (std::vector<std::string>{"Untagged", "Obstacle", "Enemy", "Coin"}));
}

// srs.fr.2.81: Default cannot be renamed; the other slots take any free name.
TEST(LayerNameTest, DefaultAndUnusableNames_AreRefused) {
    editor::TagsAndLayers labels;
    labels.layers.at(5) = "Water";
    EXPECT_NE(editor::layerNameProblem(labels, 0, "Ground"), "");
    EXPECT_NE(editor::layerNameProblem(labels, 32, "Ground"), "");
    EXPECT_NE(editor::layerNameProblem(labels, 6, ""), "");
    EXPECT_NE(editor::layerNameProblem(labels, 6, "default"), "");
    EXPECT_NE(editor::layerNameProblem(labels, 6, "WATER"), "");
    EXPECT_EQ(editor::layerNameProblem(labels, 6, "Ground"), "");
    EXPECT_EQ(editor::layerNameProblem(labels, 5, "water"), "");
}

// srs.fr.2.81: checks that rely on tags find Untagged and Obstacle at the same place in every
// project, so a list without them is not one the Editor wrote.
TEST(TagListTest, ProjectFileWithoutObstacle_GetsTheNewProjectTags) {
    const std::filesystem::path file =
        std::filesystem::temp_directory_path() / "aegis-tag-list-test" / "aegis.project";
    const auto tagsOf = [&file](const std::string& tags) {
        build_test::writeText(file, R"({"format": "aegis-project", "version": 1, "id": "a",
            "name": "G", "tags": )" + tags +
                                        "}");
        return editor::readProjectMetadata(file).metadata.tagsAndLayers.tags;
    };
    const std::vector<std::string> newProject{"Untagged", "Obstacle", "Player"};
    EXPECT_EQ(tagsOf(R"(["Untagged", "Enemy"])"), newProject);
    EXPECT_EQ(tagsOf(R"(["Untagged"])"), newProject);
    EXPECT_EQ(tagsOf(R"(["Untagged", "Obstacle"])").size(), 2u);
    std::filesystem::remove_all(file.parent_path());
}

// srs.fr.2.56: the matrix is kept in aegis.project.
TEST_F(ProjectLabelsTest, LayerCollisions_AreKeptInTheProjectFile) {
    engine::physics::setLayersCollide(metadata_.tagsAndLayers.collisions, 0, 5, false);
    ASSERT_EQ(editor::writeProjectMetadata(paths_->projectFile(), metadata_), "");
    const editor::ProjectMetadataResult read = editor::readProjectMetadata(paths_->projectFile());
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_FALSE(engine::physics::layersCollide(read.metadata.tagsAndLayers.collisions, 5, 0));
    EXPECT_EQ(read.metadata.tagsAndLayers, metadata_.tagsAndLayers);
}

} // namespace
