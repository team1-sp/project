// A built game's Data/game.json (US-28.1, DEC-109.1).
#include <filesystem>
#include <string>

#include <gtest/gtest.h>

#include "engine/game/game_manifest.hpp"
#include "engine/game/standard_types.hpp"

namespace {

using engine::game::GameManifest;

TEST(GameManifestTest, TextThenParse_GivesTheSameManifest) {
    GameManifest manifest;
    manifest.name = "My Game";
    manifest.scenes = {"Assets/Level1.scene", "Assets/Level2.scene"};
    manifest.development = true;
    manifest.rendering.clearColor = 0x203040FFu;
    manifest.rendering.vsync = false;
    manifest.rendering.targetFramesPerSecond = 144;

    const engine::game::GameManifestResult parsed =
        engine::game::parseGameManifest(engine::game::gameManifestText(manifest));

    ASSERT_TRUE(parsed.succeeded()) << parsed.error;
    EXPECT_EQ(parsed.manifest, manifest);
}

// US-2.7, DEC-200.4: the scripts library's file name goes with the manifest.
TEST(GameManifestTest, Scripts_TextThenParse_KeepsTheLibraryName) {
    GameManifest manifest;
    manifest.name = "My Game";
    manifest.scenes = {"Assets/Level1.scene"};
    manifest.scripts = "aegis_scripts.dll";
    const engine::game::GameManifestResult parsed =
        engine::game::parseGameManifest(engine::game::gameManifestText(manifest));
    ASSERT_TRUE(parsed.succeeded()) << parsed.error;
    EXPECT_EQ(parsed.manifest.scripts, "aegis_scripts.dll");
}

TEST(GameManifestTest, Scripts_NoScripts_WritesNoMember) {
    GameManifest manifest;
    manifest.name = "My Game";
    manifest.scenes = {"Assets/Level1.scene"};
    EXPECT_EQ(engine::game::gameManifestText(manifest).find("scripts"), std::string::npos);
}

TEST(GameManifestTest, Scripts_PathLeavingTheGameFolder_IsRefused) {
    const engine::game::GameManifestResult parsed = engine::game::parseGameManifest(
        R"({"format": "aegis-game", "version": 1, "name": "G", "scenes": ["a.scene"],
            "scripts": "../evil.dll"})");
    EXPECT_FALSE(parsed.succeeded());
    EXPECT_NE(parsed.error.find("scripts library"), std::string::npos);
}

TEST(GameManifestTest, Parse_NotJson_IsRefused) {
    EXPECT_FALSE(engine::game::parseGameManifest("{ nope").succeeded());
}

TEST(GameManifestTest, Parse_AnotherFormat_IsRefused) {
    EXPECT_FALSE(engine::game::parseGameManifest(
                     R"({"format":"aegis-project","version":1,"name":"G","scenes":["a.scene"]})")
                     .succeeded());
}

TEST(GameManifestTest, Parse_NewerVersion_IsRefused) {
    EXPECT_FALSE(engine::game::parseGameManifest(
                     R"({"format":"aegis-game","version":2,"name":"G","scenes":["a.scene"]})")
                     .succeeded());
}

TEST(GameManifestTest, Parse_NoScene_IsRefused) {
    const engine::game::GameManifestResult parsed = engine::game::parseGameManifest(
        R"({"format":"aegis-game","version":1,"name":"G","scenes":[]})");
    EXPECT_FALSE(parsed.succeeded());
    EXPECT_EQ(parsed.error, "game.json lists no scene");
}

TEST(GameManifestTest, Parse_NoDevelopmentOrRendering_GivesDefaults) {
    const engine::game::GameManifestResult parsed = engine::game::parseGameManifest(
        R"({"format":"aegis-game","version":1,"name":"G","scenes":["a.scene"]})");
    ASSERT_TRUE(parsed.succeeded());
    EXPECT_FALSE(parsed.manifest.development);
    EXPECT_EQ(parsed.manifest.rendering, engine::rendering::RenderingSettings{});
}

TEST(GameManifestTest, SceneFileInData_AssetName_IsInsideTheDataFolder) {
    EXPECT_EQ(engine::game::sceneFileInData("Data", "Assets/Level1.scene"),
              std::filesystem::path("Data") / "Assets" / "Level1.scene");
}

TEST(GameManifestTest, SceneFileInData_NameLeavingTheFolder_IsEmpty) {
    EXPECT_TRUE(engine::game::sceneFileInData("Data", "../secret.scene").empty());
    EXPECT_TRUE(engine::game::sceneFileInData("Data", "Assets/../../x.scene").empty());
    EXPECT_TRUE(engine::game::sceneFileInData("Data", "").empty());
}

TEST(StandardTypesTest, MakeStandardTypes_IsFinalized) {
    const engine::TypeRegistry types = engine::makeStandardTypes();
    EXPECT_TRUE(types.isFinalized());
}

} // namespace
