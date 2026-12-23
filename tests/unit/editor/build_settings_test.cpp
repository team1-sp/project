// The Build Settings list and where it is kept (US-28.1; srs.fr.28.1 to 28.3, 28.7; DEC-109.1).
#include <string>

#include <gtest/gtest.h>

#include "build_test_support.hpp"
#include "editor/build_settings.hpp"
#include <nlohmann/json.hpp>

namespace {

using editor::BuildScene;
using editor::BuildSettings;

BuildSettings threeScenes() {
    BuildSettings settings;
    settings.scenes = {
        {"Assets/A.scene", true}, {"Assets/B.scene", false}, {"Assets/C.scene", true}};
    return settings;
}

TEST(BuildSettingsTest, IncludedScenes_AreTheTickedOnesInOrder) {
    EXPECT_EQ(editor::includedScenes(threeScenes()),
              (std::vector<std::string>{"Assets/A.scene", "Assets/C.scene"}));
}

TEST(BuildSettingsTest, CanBuild_NeedsATickedSceneAndAnOutputFolder) {
    BuildSettings settings = threeScenes();
    EXPECT_FALSE(editor::canBuild(settings)); // srs.fr.28.7: no output folder
    settings.outputFolder = "D:/Builds";
    EXPECT_TRUE(editor::canBuild(settings));
    for (BuildScene& scene : settings.scenes) {
        scene.included = false;
    }
    EXPECT_FALSE(editor::canBuild(settings)); // no ticked scene
}

TEST(BuildSettingsTest, AddBuildScene_NewScene_IsAddedTickedAtTheEnd) {
    BuildSettings settings = threeScenes();
    EXPECT_TRUE(editor::addBuildScene(settings, "Assets/D.scene"));
    EXPECT_EQ(settings.scenes.back(), (BuildScene{"Assets/D.scene", true}));
}

TEST(BuildSettingsTest, AddBuildScene_ListedScene_ChangesNothing) {
    BuildSettings settings = threeScenes();
    EXPECT_FALSE(editor::addBuildScene(settings, "Assets/B.scene"));
    EXPECT_EQ(settings, threeScenes()); // B stays unticked and in its place
}

TEST(BuildSettingsTest, MoveBuildScene_Down_PutsItAtTheTargetIndex) {
    BuildSettings settings = threeScenes();
    editor::moveBuildScene(settings, 0, 2);
    EXPECT_EQ(settings.scenes[0].assetName, "Assets/B.scene");
    EXPECT_EQ(settings.scenes[1].assetName, "Assets/C.scene");
    EXPECT_EQ(settings.scenes[2].assetName, "Assets/A.scene");
}

TEST(BuildSettingsTest, MoveBuildScene_Up_ChangesTheStartScene) {
    BuildSettings settings = threeScenes();
    editor::moveBuildScene(settings, 2, 0);
    // srs.fr.28.2: the first ticked scene is the one the game loads at start.
    EXPECT_EQ(editor::includedScenes(settings).front(), "Assets/C.scene");
}

TEST(BuildSettingsTest, MoveBuildScene_IndexOutsideTheList_ChangesNothing) {
    BuildSettings settings = threeScenes();
    editor::moveBuildScene(settings, 0, 3);
    editor::moveBuildScene(settings, 5, 0);
    EXPECT_EQ(settings, threeScenes());
}

class BuildSettingsFileTest : public build_test::BuildFixture {};

TEST_F(BuildSettingsFileTest, ReadBuildSettings_NothingWritten_GivesDefaults) {
    EXPECT_EQ(editor::readBuildSettings(*paths_), BuildSettings{});
}

TEST_F(BuildSettingsFileTest, WriteThenRead_GivesTheSameSettings) {
    BuildSettings settings = threeScenes();
    settings.development = true;
    settings.outputFolder = output_.string();

    ASSERT_EQ(editor::writeBuildSettings(*paths_, settings), "");

    EXPECT_EQ(editor::readBuildSettings(*paths_), settings);
}

TEST_F(BuildSettingsFileTest, Write_KeepsTheProjectFileAndPutsTheOutputFolderInTheUserArea) {
    BuildSettings settings = threeScenes();
    settings.outputFolder = output_.string();
    ASSERT_EQ(editor::writeBuildSettings(*paths_, settings), "");

    // The project file still opens, and the scene list is shared through it (DEC-109.1).
    const editor::ProjectMetadataResult reread = editor::readProjectMetadata(paths_->projectFile());
    ASSERT_TRUE(reread.succeeded()) << reread.error;
    EXPECT_EQ(reread.metadata.id, metadata_.id);
    const nlohmann::json project =
        nlohmann::json::parse(build_test::readText(paths_->projectFile()));
    EXPECT_EQ(project["build"]["scenes"].size(), 3U);
    EXPECT_FALSE(project["build"].contains("outputFolder"));
    // The output folder is a path on this computer, kept in the per-user area.
    const nlohmann::json user =
        nlohmann::json::parse(build_test::readText(paths_->userLocalArea() / "build.json"));
    EXPECT_EQ(user["outputFolder"], output_.string());
}

TEST_F(BuildSettingsFileTest, ProjectMetadataWrite_KeepsTheBuildMember) {
    ASSERT_EQ(editor::writeBuildSettings(*paths_, threeScenes()), "");
    editor::ProjectMetadata metadata = metadata_;
    metadata.editorIdWatermark = engine::EntityId{42};
    ASSERT_EQ(editor::writeProjectMetadata(paths_->projectFile(), metadata), "");

    EXPECT_EQ(editor::readBuildSettings(*paths_).scenes, threeScenes().scenes);
}

TEST_F(BuildSettingsFileTest, Read_DamagedBuildMember_GivesDefaults) {
    nlohmann::json project = nlohmann::json::parse(build_test::readText(paths_->projectFile()));
    project["build"] = {{"scenes", "not a list"}, {"development", 3}};
    build_test::writeText(paths_->projectFile(), project.dump());

    EXPECT_EQ(editor::readBuildSettings(*paths_), BuildSettings{});
}

} // namespace
