// What a build writes (US-28.1; srs.fr.28.2, 28.5, 28.8; DEC-109.1).
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "build_test_support.hpp"
#include "editor/game_build.hpp"
#include "engine/game/game_manifest.hpp"

namespace {

using build_test::readText;

class GameBuildTest : public build_test::BuildFixture {
protected:
    editor::GameBuildRequest request() const {
        editor::GameBuildRequest built;
        built.projectName = metadata_.name;
        built.player = player_;
        built.settings.outputFolder = output_.string();
        built.settings.scenes = {{"Assets/Level1.scene", true}};
        return built;
    }
};

TEST(GameExecutableNameTest, ProjectName_IsTheExecutableName) {
#ifdef _WIN32
    EXPECT_EQ(editor::gameExecutableName("My Game"), "My Game.exe");
#else
    EXPECT_EQ(editor::gameExecutableName("My Game"), "My Game");
#endif
}

TEST(GameExecutableNameTest, CharactersWindowsRefuses_AreReplaced) {
    const std::string name = editor::gameExecutableName("a<b>c:d\"e/f\\g|h?i*j. ");
    EXPECT_EQ(name.substr(0, 19), "a_b_c_d_e_f_g_h_i_j");
}

TEST(GameExecutableNameTest, NothingLeft_IsGame) {
    EXPECT_EQ(editor::gameExecutableName("...").substr(0, 4), "Game");
}

TEST_F(GameBuildTest, BuildGame_WritesThePlayerTheScenesAndTheManifest) {
    saveScene("Level1.scene");
    saveScene("Level2.scene");
    editor::GameBuildRequest built = request();
    built.settings.scenes = {{"Assets/Level2.scene", true},
                             {"Assets/Level1.scene", true},
                             {"Assets/Unticked.scene", false}};
    built.settings.development = true;
    built.rendering.clearColor = 0x112233FFu;

    const editor::GameBuildResult result = editor::buildGame(*paths_, built);

    ASSERT_TRUE(result.succeeded) << (result.errors.empty() ? "" : result.errors.front());
    const std::filesystem::path exe = output_ / editor::gameExecutableName("My Game");
    EXPECT_EQ(result.executable, exe);
    EXPECT_EQ(readText(exe), "PLAYER");
    EXPECT_EQ(readText(output_ / "Data" / "Assets" / "Level1.scene"),
              readText(asset("Level1.scene")));
    EXPECT_TRUE(std::filesystem::exists(output_ / "Data" / "Assets" / "Level2.scene"));
    EXPECT_FALSE(std::filesystem::exists(output_ / "Data" / "Assets" / "Unticked.scene"));

    const engine::game::GameManifestResult manifest =
        engine::game::readGameManifest(output_ / "Data" / "game.json");
    ASSERT_TRUE(manifest.succeeded()) << manifest.error;
    EXPECT_EQ(manifest.manifest.name, "My Game");
    // srs.fr.28.2: the first ticked scene is the start scene.
    EXPECT_EQ(manifest.manifest.scenes,
              (std::vector<std::string>{"Assets/Level2.scene", "Assets/Level1.scene"}));
    EXPECT_TRUE(manifest.manifest.development); // srs.fr.28.5
    EXPECT_EQ(manifest.manifest.rendering.clearColor, 0x112233FFu);
}

TEST_F(GameBuildTest, BuildGame_UsesTheSavedFile_NotTheUnsavedChanges) {
    saveScene("Level1.scene");
    const std::string saved = readText(asset("Level1.scene"));
    (void)scenes_->createEntity(editor::NewEntityKind::Empty, editor::Placement{});
    ASSERT_TRUE(scenes_->hasUnsavedChanges());

    ASSERT_TRUE(editor::buildGame(*paths_, request()).succeeded);

    EXPECT_EQ(readText(output_ / "Data" / "Assets" / "Level1.scene"), saved); // srs.fr.28.8
}

TEST_F(GameBuildTest, PlanGameBuild_MissingPlayer_IsAnError) {
    saveScene("Level1.scene");
    editor::GameBuildRequest built = request();
    built.player = base_ / "nowhere" / "aegis_player";

    const editor::BuildPlan plan = editor::planGameBuild(*paths_, built);

    ASSERT_EQ(plan.errors.size(), 1U);
    EXPECT_NE(plan.errors[0].find("The Aegis player was not found"), std::string::npos);
}

// US-2.7, DEC-200.4: the scripts library goes next to the executable and into game.json.
TEST_F(GameBuildTest, BuildGame_WithScripts_CopiesTheLibraryNextToTheExecutable) {
    saveScene("Level1.scene");
    const std::filesystem::path library = base_ / "aegis_scripts.dll";
    std::ofstream(library) << "SCRIPTS";
    editor::GameBuildRequest built = request();
    built.scriptsLibrary = library;

    const editor::GameBuildResult result = editor::buildGame(*paths_, built);

    ASSERT_TRUE(result.succeeded) << (result.errors.empty() ? "" : result.errors.front());
    EXPECT_EQ(readText(output_ / "aegis_scripts.dll"), "SCRIPTS");
    const engine::game::GameManifestResult manifest =
        engine::game::readGameManifest(output_ / "Data" / "game.json");
    ASSERT_TRUE(manifest.succeeded()) << manifest.error;
    EXPECT_EQ(manifest.manifest.scripts, "aegis_scripts.dll");
}

TEST_F(GameBuildTest, PlanGameBuild_ScriptsNotBuilt_IsAnError) {
    saveScene("Level1.scene");
    editor::GameBuildRequest built = request();
    built.scriptsLibrary = base_ / "nowhere" / "aegis_scripts.dll";

    const editor::BuildPlan plan = editor::planGameBuild(*paths_, built);

    ASSERT_EQ(plan.errors.size(), 1U);
    EXPECT_NE(plan.errors[0].find("The project scripts are not built yet"), std::string::npos);
}

TEST_F(GameBuildTest, BuildGame_MissingScene_FailsNamingItAndWritesNothing) {
    const editor::GameBuildResult result = editor::buildGame(*paths_, request());

    EXPECT_FALSE(result.succeeded);
    ASSERT_EQ(result.errors.size(), 1U);
    EXPECT_EQ(result.errors[0], "Scene file not found: Assets/Level1.scene");
    EXPECT_FALSE(std::filesystem::exists(output_));
}

TEST_F(GameBuildTest, BuildGame_DamagedScene_FailsNamingIt) {
    build_test::writeText(asset("Level1.scene"), "{ not json");

    const editor::GameBuildResult result = editor::buildGame(*paths_, request());

    ASSERT_FALSE(result.succeeded);
    EXPECT_NE(result.errors[0].find("Scene cannot be loaded: Assets/Level1.scene"),
              std::string::npos);
}

TEST_F(GameBuildTest, BuildGame_SecondBuild_ReplacesTheFiles) {
    saveScene("Level1.scene");
    ASSERT_TRUE(editor::buildGame(*paths_, request()).succeeded);
    build_test::writeText(player_, "PLAYER 2");

    ASSERT_TRUE(editor::buildGame(*paths_, request()).succeeded);

    EXPECT_EQ(readText(output_ / editor::gameExecutableName("My Game")), "PLAYER 2");
}

} // namespace
