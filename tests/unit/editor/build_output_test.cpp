// The build manifest and the copy into the output folder (US-28.3; srs.fr.28.17; DEC-111.1).
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "build_test_support.hpp"
#include "editor/build_output.hpp"
#include "editor/game_build.hpp"

namespace {

using build_test::readText;
using build_test::writeText;
namespace fs = std::filesystem;

class BuildOutputTest : public build_test::BuildFixture {
protected:
    void SetUp() override {
        BuildFixture::SetUp();
        staging_ = base_ / "Staging";
    }

    // Stages `file` with `text`.
    void stage(const fs::path& file, const std::string& text) { writeText(staging_ / file, text); }

    editor::PublishFolders folders() const { return {staging_, base_ / "Backup", output_}; }

    fs::path staging_;
};

TEST(BuildManifestTest, Text_RoundTrips) {
    const fs::path folder = fs::temp_directory_path() / "aegis-build-tests" / "manifest-roundtrip";
    fs::remove_all(folder);
    editor::BuildManifest manifest;
    manifest.files = {"My Game.exe", "Data/game.json", "Data/Assets/Level1.scene"};
    build_test::writeText(folder / editor::buildManifestFileName,
                          editor::buildManifestText(manifest));

    const editor::BuildManifestRead read = editor::readBuildManifest(folder);

    EXPECT_TRUE(read.problem.empty()) << read.problem;
    ASSERT_TRUE(read.manifest.has_value());
    EXPECT_EQ(read.manifest->files, manifest.files);
}

TEST(BuildManifestTest, NoManifest_IsNoValueAndNoProblem) {
    const fs::path folder = fs::temp_directory_path() / "aegis-build-tests" / "manifest-none";
    fs::remove_all(folder);

    const editor::BuildManifestRead read = editor::readBuildManifest(folder);

    EXPECT_FALSE(read.manifest.has_value());
    EXPECT_TRUE(read.problem.empty());
}

TEST(BuildManifestTest, EntryLeavingTheFolder_IsAProblem) {
    const fs::path folder = fs::temp_directory_path() / "aegis-build-tests" / "manifest-escape";
    fs::remove_all(folder);
    build_test::writeText(folder / editor::buildManifestFileName,
                          R"({"format":"aegis-build","version":1,"files":["../Other/file.txt"]})");

    const editor::BuildManifestRead read = editor::readBuildManifest(folder);

    EXPECT_FALSE(read.manifest.has_value());
    EXPECT_NE(read.problem.find("Build manifest cannot be read"), std::string::npos);
}

TEST(BuildManifestTest, DamagedManifest_IsAProblem) {
    const fs::path folder = fs::temp_directory_path() / "aegis-build-tests" / "manifest-damaged";
    fs::remove_all(folder);
    build_test::writeText(folder / editor::buildManifestFileName, "{ not json");

    EXPECT_FALSE(editor::readBuildManifest(folder).problem.empty());
}

TEST_F(BuildOutputTest, FirstPublish_CopiesTheFilesAndWritesTheManifest) {
    stage("Game", "PLAYER");
    stage("Data/game.json", "{}");

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), {"Game", "Data/game.json"});

    ASSERT_TRUE(errors.empty()) << errors.front();
    EXPECT_EQ(readText(output_ / "Game"), "PLAYER");
    const editor::BuildManifestRead read = editor::readBuildManifest(output_);
    ASSERT_TRUE(read.manifest.has_value());
    EXPECT_EQ(read.manifest->files, (std::vector<fs::path>{"Game", "Data/game.json"}));
}

TEST_F(BuildOutputTest, OtherFilesInTheOutputFolder_AreLeftUnchanged) {
    writeText(output_ / "notes.txt", "mine");
    writeText(output_ / "Data" / "extra.png", "picture");
    stage("Game", "PLAYER");
    stage("Data/game.json", "{}");

    ASSERT_TRUE(editor::publishBuild(folders(), {"Game", "Data/game.json"}).empty());
    stage("Game", "PLAYER 2");
    ASSERT_TRUE(editor::publishBuild(folders(), {"Game", "Data/game.json"}).empty());

    EXPECT_EQ(readText(output_ / "Game"), "PLAYER 2");
    EXPECT_EQ(readText(output_ / "notes.txt"), "mine");
    EXPECT_EQ(readText(output_ / "Data" / "extra.png"), "picture");
}

TEST_F(BuildOutputTest, FileNotWrittenByTheLastBuild_FailsBeforeChangingAnything) {
    writeText(output_ / "Game", "SOMEONE ELSE'S");
    writeText(output_ / "Data" / "game.json", "theirs");
    stage("Game", "PLAYER");
    stage("Data/game.json", "{}");

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), {"Game", "Data/game.json"});

    ASSERT_EQ(errors.size(), 2U);
    EXPECT_EQ(errors[0],
              "The build would overwrite a file it did not write: " + (output_ / "Game").string());
    EXPECT_EQ(readText(output_ / "Game"), "SOMEONE ELSE'S");
    EXPECT_EQ(readText(output_ / "Data" / "game.json"), "theirs");
    EXPECT_FALSE(fs::exists(output_ / editor::buildManifestFileName));
}

TEST_F(BuildOutputTest, FileOfTheLastBuildNoLongerBuilt_IsDeleted) {
    stage("Game", "PLAYER");
    stage("Data/Assets/Level2.scene", "{}");
    ASSERT_TRUE(editor::publishBuild(folders(), {"Game", "Data/Assets/Level2.scene"}).empty());

    ASSERT_TRUE(editor::publishBuild(folders(), {"Game"}).empty());

    EXPECT_FALSE(fs::exists(output_ / "Data" / "Assets" / "Level2.scene"));
    EXPECT_FALSE(fs::exists(output_ / "Data")); // left empty, so removed
    EXPECT_TRUE(fs::exists(output_ / "Game"));
}

TEST_F(BuildOutputTest, DamagedManifest_FailsBeforeChangingAnything) {
    writeText(output_ / editor::buildManifestFileName, "{ not json");
    stage("Game", "PLAYER");

    const std::vector<std::string> errors = editor::publishBuild(folders(), {"Game"});

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("Build manifest cannot be read"), std::string::npos);
    EXPECT_FALSE(fs::exists(output_ / "Game"));
}

class BuildOutputGameTest : public build_test::BuildFixture {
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

TEST_F(BuildOutputGameTest, BuildIntoAFolderWithAnUnlistedGameFile_FailsNamingIt) {
    saveScene("Level1.scene");
    const fs::path exe = output_ / editor::gameExecutableName("My Game");
    writeText(exe, "OLD GAME");

    const editor::GameBuildResult result = editor::buildGame(*paths_, request());

    EXPECT_FALSE(result.succeeded);
    ASSERT_EQ(result.errors.size(), 1U);
    EXPECT_NE(result.errors[0].find(exe.string()), std::string::npos);
    EXPECT_EQ(readText(exe), "OLD GAME");
    EXPECT_FALSE(fs::exists(editor::buildStagingFolder(*paths_)));
}

TEST_F(BuildOutputGameTest, Build_WritesTheManifestListingEveryFile) {
    saveScene("Level1.scene");

    ASSERT_TRUE(editor::buildGame(*paths_, request()).succeeded);

    const editor::BuildManifestRead read = editor::readBuildManifest(output_);
    ASSERT_TRUE(read.manifest.has_value());
    EXPECT_EQ(read.manifest->files,
              (std::vector<fs::path>{editor::gameExecutableName("My Game"),
                                     "Data/Assets/Level1.scene", "Data/game.json"}));
}

} // namespace

namespace {

// The real file system, except that the chosen operations fail (US-28.4).
class FailingFiles final : public editor::IOutputFiles {
public:
    // The `nth` copy (1 = the first) whose target has this file name fails; empty for none.
    std::string failCopyTo;
    int nth = 1;
    // A copy back from this backup folder to a file with this name fails.
    fs::path backupFolder;
    std::string failPutBackOf;

    std::error_code createFolders(const fs::path& folder) override {
        return real_.createFolders(folder);
    }
    std::error_code copy(const fs::path& from, const fs::path& to) override {
        if (!backupFolder.empty() && from.string().rfind(backupFolder.string(), 0) == 0 &&
            to.filename() == failPutBackOf) {
            return std::make_error_code(std::errc::permission_denied);
        }
        if (!failCopyTo.empty() && to.filename() == failCopyTo && ++seen_ == nth) {
            return std::make_error_code(std::errc::no_space_on_device);
        }
        return real_.copy(from, to);
    }
    std::error_code remove(const fs::path& file) override { return real_.remove(file); }
    std::string writeText(const fs::path& file, const std::string& text) override {
        return real_.writeText(file, text);
    }

private:
    editor::SystemOutputFiles real_;
    int seen_ = 0;
};

class PublishRollbackTest : public BuildOutputTest {
protected:
    // A first build: Game, Data/game.json and Data/Assets/Old.scene, with its manifest.
    void SetUp() override {
        BuildOutputTest::SetUp();
        stage("Game", "PLAYER 1");
        stage("Data/game.json", "GAME 1");
        stage("Data/Assets/Old.scene", "OLD");
        ASSERT_TRUE(
            editor::publishBuild(folders(), {"Game", "Data/game.json", "Data/Assets/Old.scene"})
                .empty());
        firstManifest_ = readText(output_ / editor::buildManifestFileName);
        fs::remove_all(staging_);
        // The second build: a new player and game.json, Old.scene dropped, New.scene added.
        stage("Game", "PLAYER 2");
        stage("Data/game.json", "GAME 2");
        stage("Data/Assets/New.scene", "NEW");
    }

    std::vector<fs::path> secondBuild() const {
        return {"Game", "Data/Assets/New.scene", "Data/game.json"};
    }

    void expectFirstBuild() const {
        EXPECT_EQ(readText(output_ / "Game"), "PLAYER 1");
        EXPECT_EQ(readText(output_ / "Data" / "game.json"), "GAME 1");
        EXPECT_EQ(readText(output_ / "Data" / "Assets" / "Old.scene"), "OLD");
        EXPECT_FALSE(fs::exists(output_ / "Data" / "Assets" / "New.scene"));
        EXPECT_EQ(readText(output_ / editor::buildManifestFileName), firstManifest_);
    }

    std::string firstManifest_;
};

TEST_F(PublishRollbackTest, CopyFailsPartWay_PutsThePreviousBuildBack) {
    FailingFiles files;
    files.failCopyTo = "game.json"; // after Game and New.scene were copied
    // The backup copies game.json first; fail the second copy, into the output folder.
    files.nth = 2;

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), secondBuild(), {}, files);

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_EQ(errors[0], "Cannot write " + (output_ / "Data" / "game.json").string() + ": " +
                             std::make_error_code(std::errc::no_space_on_device).message());
    expectFirstBuild();
    EXPECT_FALSE(fs::exists(base_ / "Backup"));
}

TEST_F(PublishRollbackTest, FirstCopyFails_PutsTheDroppedFileBack) {
    FailingFiles files;
    files.failCopyTo = "Game";
    files.nth = 2; // the first copy named Game is its backup

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), secondBuild(), {}, files);

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("Cannot write " + (output_ / "Game").string()), std::string::npos);
    expectFirstBuild();
}

TEST_F(PublishRollbackTest, BackupFails_ChangesNothing) {
    FailingFiles files;
    files.failCopyTo = "Game";

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), secondBuild(), {}, files);

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("Cannot back up " + (output_ / "Game").string()), std::string::npos);
    expectFirstBuild();
}

TEST_F(PublishRollbackTest, PutBackFails_DeletesTheManifestAndSaysIncomplete) {
    FailingFiles files;
    files.failCopyTo = "game.json";
    files.nth = 2;
    files.backupFolder = base_ / "Backup";
    files.failPutBackOf = "Game";

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), secondBuild(), {}, files);

    // game.json was never changed; Game was replaced and cannot be put back.
    ASSERT_EQ(errors.size(), 2U);
    EXPECT_EQ(errors.front(), "Build output is incomplete: " + (output_ / "Game").string());
    EXPECT_NE(errors.back().find("Cannot write " + (output_ / "Data" / "game.json").string()),
              std::string::npos);
    EXPECT_FALSE(fs::exists(output_ / editor::buildManifestFileName));
    // A file that did not exist before is still removed.
    EXPECT_FALSE(fs::exists(output_ / "Data" / "Assets" / "New.scene"));
}

TEST_F(PublishRollbackTest, LockedExecutable_FailsAndKeepsThePreviousBuild) {
    // A game that is still running: its executable cannot be replaced, and is never changed.
    FailingFiles files;
    files.failCopyTo = "Game";
    files.nth = 2;
    files.backupFolder = base_ / "Backup";
    files.failPutBackOf = "Game";

    const std::vector<std::string> errors =
        editor::publishBuild(folders(), secondBuild(), {}, files);

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("Cannot write " + (output_ / "Game").string()), std::string::npos);
    expectFirstBuild();
}

} // namespace
