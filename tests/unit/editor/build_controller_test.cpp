// The Build Settings dialog and Build, without a window (US-28.1; srs.fr.28.1 to 28.9).
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "build_test_support.hpp"
#include "editor/build_controller.hpp"
#include "editor/game_build.hpp"

namespace {

using editor::BuildController;
using editor::BuildUnsavedChoice;

class BuildControllerTest : public build_test::BuildFixture {
protected:
    void SetUp() override {
        BuildFixture::SetUp();
        makeController();
    }

    void makeController() {
        controller_.emplace(*paths_, metadata_, player_, *scenes_, session_, folders_, launcher_,
                            toasts_);
    }

    // Level1 saved and in the list, the output folder set: ready to build.
    void readyToBuild() {
        saveScene("Level1.scene");
        controller_->addOpenScene();
        folders_.answer = output_;
        controller_->browseOutputFolder();
        ASSERT_TRUE(controller_->canBuild());
        (void)toasts_.takePending();
    }

    // Waits for the build thread and finishes the build, as the next render frame would.
    void finishBuild() {
        controller_->waitForBuild();
        controller_->poll();
    }

    std::filesystem::path builtExe() const {
        return output_ / editor::gameExecutableName(metadata_.name);
    }

    build_test::FakeFolderDialog folders_;
    build_test::FakeLauncher launcher_;
    std::optional<BuildController> controller_;
};

TEST_F(BuildControllerTest, AddOpenScene_SavedScene_IsAddedTicked) {
    saveScene("Level1.scene");

    controller_->addOpenScene();

    ASSERT_EQ(controller_->settings().scenes.size(), 1U);
    EXPECT_EQ(controller_->settings().scenes[0], (editor::BuildScene{"Assets/Level1.scene", true}));
}

TEST_F(BuildControllerTest, AddOpenScene_Twice_ListsItOnce) {
    saveScene("Level1.scene");
    controller_->addOpenScene();
    controller_->addOpenScene();
    EXPECT_EQ(controller_->settings().scenes.size(), 1U);
}

TEST_F(BuildControllerTest, AddOpenScene_NoSceneLoaded_IsUnavailable) {
    EXPECT_FALSE(controller_->canAddOpenScene());
}

TEST_F(BuildControllerTest, AddOpenScene_NeverSavedScene_SavesFirstThenAdds) {
    scenes_->newScene();
    sceneDialogs_.saveAnswer = asset("Fresh.scene");

    controller_->addOpenScene();

    EXPECT_EQ(sceneDialogs_.saveCalls, 1); // asks for a file name as Save As... does
    EXPECT_TRUE(std::filesystem::exists(asset("Fresh.scene")));
    ASSERT_EQ(controller_->settings().scenes.size(), 1U);
    EXPECT_EQ(controller_->settings().scenes[0].assetName, "Assets/Fresh.scene");
}

TEST_F(BuildControllerTest, AddOpenScene_SaveCancelled_LeavesTheListUnchanged) {
    scenes_->newScene();
    sceneDialogs_.saveAnswer.reset();

    controller_->addOpenScene();

    EXPECT_TRUE(controller_->settings().scenes.empty());
}

TEST_F(BuildControllerTest, Changes_AreKeptForTheNextEditorSession) {
    saveScene("Level1.scene");
    saveScene("Level2.scene");
    controller_->addOpenScene();
    scenes_->openRecent("Assets/Level1.scene");
    controller_->addOpenScene();
    controller_->moveScene(1, 0);
    controller_->setIncluded(1, false);
    controller_->setDevelopment(true);
    folders_.answer = output_;
    controller_->browseOutputFolder();

    makeController();

    const editor::BuildSettings& settings = controller_->settings();
    ASSERT_EQ(settings.scenes.size(), 2U);
    EXPECT_EQ(settings.scenes[0], (editor::BuildScene{"Assets/Level1.scene", true}));
    EXPECT_EQ(settings.scenes[1], (editor::BuildScene{"Assets/Level2.scene", false}));
    EXPECT_TRUE(settings.development);
    EXPECT_EQ(settings.outputFolder, output_.string());
}

TEST_F(BuildControllerTest, BrowseOutputFolder_Cancelled_KeepsTheFolder) {
    folders_.answer = output_;
    controller_->browseOutputFolder();
    folders_.answer.reset();

    controller_->browseOutputFolder();

    EXPECT_EQ(controller_->settings().outputFolder, output_.string());
    EXPECT_EQ(folders_.lastStart, output_); // the picker starts at the current folder
}

TEST_F(BuildControllerTest, CanBuild_NeedsATickedSceneAndAnOutputFolder) {
    saveScene("Level1.scene");
    controller_->addOpenScene();
    EXPECT_FALSE(controller_->canBuild());
    folders_.answer = output_;
    controller_->browseOutputFolder();
    EXPECT_TRUE(controller_->canBuild());
    controller_->setIncluded(0, false);
    EXPECT_FALSE(controller_->canBuild());
}

TEST_F(BuildControllerTest, Build_NothingUnsaved_BuildsWithoutStartingTheGame) {
    readyToBuild();

    controller_->build();
    finishBuild();

    ASSERT_TRUE(controller_->lastResult());
    EXPECT_TRUE(controller_->lastResult()->succeeded);
    EXPECT_TRUE(std::filesystem::exists(builtExe()));
    EXPECT_TRUE(launcher_.started.empty());
}

TEST_F(BuildControllerTest, BuildAndRun_Success_StartsTheBuiltGame) {
    readyToBuild();

    controller_->buildAndRun();
    finishBuild();

    EXPECT_EQ(launcher_.started, (std::vector<std::filesystem::path>{builtExe()}));
}

TEST_F(BuildControllerTest, BuildAndRun_Failure_DoesNotStartTheGame) {
    readyToBuild();
    std::filesystem::remove(asset("Level1.scene"));

    controller_->buildAndRun();
    finishBuild();

    ASSERT_TRUE(controller_->lastResult());
    EXPECT_FALSE(controller_->lastResult()->succeeded);
    EXPECT_TRUE(launcher_.started.empty());
}

TEST_F(BuildControllerTest, Build_UnsavedChanges_AsksFirstAndBuildsNothing) {
    readyToBuild();
    (void)scenes_->createEntity(editor::NewEntityKind::Empty, editor::Placement{});

    controller_->build();
    finishBuild();

    ASSERT_TRUE(controller_->unsavedPrompt());
    EXPECT_EQ(*controller_->unsavedPrompt(), session_.unsavedItems());
    EXPECT_FALSE(controller_->lastResult());
}

TEST_F(BuildControllerTest, SaveAndBuild_SavesThenBuildsTheNewFile) {
    readyToBuild();
    (void)scenes_->createEntity(editor::NewEntityKind::Empty, editor::Placement{});
    controller_->buildAndRun();
    finishBuild();

    controller_->answerUnsavedPrompt(BuildUnsavedChoice::SaveAndBuild);
    finishBuild();

    EXPECT_FALSE(controller_->unsavedPrompt());
    EXPECT_FALSE(scenes_->hasUnsavedChanges());
    EXPECT_EQ(build_test::readText(output_ / "Data" / "Assets" / "Level1.scene"),
              build_test::readText(asset("Level1.scene")));
    EXPECT_EQ(launcher_.started.size(), 1U); // Build and Run still runs after saving
}

TEST_F(BuildControllerTest, SaveAndBuild_SaveCancelled_KeepsAskingAndBuildsNothing) {
    readyToBuild();
    scenes_->newScene(); // never saved; Level1 stays in the list
    sceneDialogs_.saveAnswer.reset();
    controller_->build();
    finishBuild();
    ASSERT_TRUE(controller_->unsavedPrompt());

    controller_->answerUnsavedPrompt(BuildUnsavedChoice::SaveAndBuild);
    finishBuild();

    EXPECT_TRUE(controller_->unsavedPrompt());
    EXPECT_FALSE(controller_->lastResult());
}

TEST_F(BuildControllerTest, BuildSavedVersion_BuildsAndKeepsTheUnsavedChanges) {
    readyToBuild();
    const std::string saved = build_test::readText(asset("Level1.scene"));
    (void)scenes_->createEntity(editor::NewEntityKind::Empty, editor::Placement{});
    controller_->build();
    finishBuild();

    controller_->answerUnsavedPrompt(BuildUnsavedChoice::BuildSavedVersion);
    finishBuild();

    EXPECT_TRUE(scenes_->hasUnsavedChanges());
    ASSERT_TRUE(controller_->lastResult());
    EXPECT_TRUE(controller_->lastResult()->succeeded);
    EXPECT_EQ(build_test::readText(output_ / "Data" / "Assets" / "Level1.scene"), saved);
}

TEST_F(BuildControllerTest, Cancel_ChangesNothing) {
    readyToBuild();
    (void)scenes_->createEntity(editor::NewEntityKind::Empty, editor::Placement{});
    controller_->build();
    finishBuild();

    controller_->answerUnsavedPrompt(BuildUnsavedChoice::Cancel);
    finishBuild();

    EXPECT_FALSE(controller_->unsavedPrompt());
    EXPECT_TRUE(scenes_->hasUnsavedChanges());
    EXPECT_FALSE(controller_->lastResult());
    EXPECT_FALSE(std::filesystem::exists(output_));
}

} // namespace

// US-15.2: File > Build and Run (srs.fr.15.14).
namespace {

using BuildFromMenuTest = BuildControllerTest;

TEST_F(BuildFromMenuTest, HasSceneInBuild_NeedsATickedScene) {
    EXPECT_FALSE(controller_->hasSceneInBuild());
    saveScene("Level1.scene");
    controller_->addOpenScene();
    EXPECT_TRUE(controller_->hasSceneInBuild());
    controller_->setIncluded(0, false);
    EXPECT_FALSE(controller_->hasSceneInBuild());
}

TEST_F(BuildFromMenuTest, BuildAndRunFromMenu_BuildsWithTheLastSettingsAndStartsTheGame) {
    readyToBuild();
    makeController(); // a later Editor session: the last settings are read back

    controller_->buildAndRunFromMenu();
    finishBuild();

    EXPECT_FALSE(controller_->isDialogOpen());
    EXPECT_EQ(launcher_.started, (std::vector<std::filesystem::path>{builtExe()}));
}

TEST_F(BuildFromMenuTest, BuildAndRunFromMenu_NoOutputFolder_OpensBuildSettings) {
    saveScene("Level1.scene");
    controller_->addOpenScene();

    controller_->buildAndRunFromMenu();
    finishBuild();

    EXPECT_TRUE(controller_->isDialogOpen());
    EXPECT_FALSE(controller_->lastResult());
}

} // namespace

// US-28.2: the build progress and result dialog (srs.fr.28.10 to 28.16).
namespace {

using BuildProgressTest = BuildControllerTest;

TEST_F(BuildProgressTest, Build_OpensTheProgressDialogWithItsLog) {
    readyToBuild();

    controller_->build();
    EXPECT_TRUE(controller_->isProgressDialogOpen()); // srs.fr.28.8: F-12
    finishBuild();

    const editor::BuildStatus status = controller_->buildStatus();
    EXPECT_EQ(status.state, editor::BuildState::Succeeded);
    EXPECT_FLOAT_EQ(status.progress, 1.0F);
    ASSERT_FALSE(status.log.empty());
    EXPECT_EQ(status.log.front(), "Checking the scenes of the build");
    EXPECT_NE(status.log.back().find("Build succeeded"), std::string::npos);
}

TEST_F(BuildProgressTest, CloseProgressDialog_AfterTheBuild_ClosesIt) {
    readyToBuild();
    controller_->build();
    finishBuild();

    controller_->closeProgressDialog();

    EXPECT_FALSE(controller_->isProgressDialogOpen());
}

TEST_F(BuildProgressTest, OpenFolderAndRun_AfterSuccess_UseTheOutputFolderAndTheGame) {
    readyToBuild();
    controller_->build();
    finishBuild();

    controller_->openOutputFolder(); // srs.fr.28.13
    controller_->runBuiltGame();     // srs.fr.28.14

    EXPECT_EQ(launcher_.opened, (std::vector<std::filesystem::path>{output_}));
    EXPECT_EQ(launcher_.started, (std::vector<std::filesystem::path>{builtExe()}));
}

TEST_F(BuildProgressTest, ShowErrors_AfterFailure_SendsEachErrorToTheSink) {
    readyToBuild();
    std::filesystem::remove(asset("Level1.scene"));
    std::vector<std::string> sent;
    controller_->setErrorSink([&sent](const std::vector<std::string>& errors) { sent = errors; });
    controller_->build();
    finishBuild();
    ASSERT_EQ(controller_->buildStatus().state, editor::BuildState::Failed);
    EXPECT_EQ(controller_->buildStatus().result.errors.size(), 1U); // srs.fr.28.15

    controller_->showErrors();

    EXPECT_EQ(sent, (std::vector<std::string>{"Scene file not found: Assets/Level1.scene"}));
}

// srs.fr.35.9, 35.12: a finished build says so in a toast whose link opens the folder.
TEST_F(BuildProgressTest, Success_ShowsAToastWithOpenFolder) {
    readyToBuild();
    controller_->build();
    finishBuild();

    const std::vector<editor::Toast> toasts = toasts_.takePending();
    ASSERT_EQ(toasts.size(), 1U);
    EXPECT_EQ(toasts[0].text, "Build done");
    ASSERT_TRUE(toasts[0].action);
    EXPECT_EQ(toasts[0].action->label, "Open Folder");
    toasts[0].action->run();
    EXPECT_EQ(launcher_.opened.size(), 1U);
}

TEST_F(BuildProgressTest, OpenFolderAndRun_AfterFailure_DoNothing) {
    readyToBuild();
    std::filesystem::remove(asset("Level1.scene"));
    controller_->build();
    finishBuild();

    controller_->openOutputFolder();
    controller_->runBuiltGame();

    EXPECT_TRUE(launcher_.opened.empty());
    EXPECT_TRUE(launcher_.started.empty());
}

// A progress that cancels when the build reaches its `at`th step.
class CancelAtStep final : public editor::IBuildProgress {
public:
    explicit CancelAtStep(std::size_t at)
        : at_(at) {}
    void log(std::string line) override { lines.push_back(std::move(line)); }
    void progress(std::size_t done, std::size_t /*total*/) override { done_ = done; }
    [[nodiscard]] bool cancelRequested() const override { return done_ >= at_; }
    [[nodiscard]] bool endCancelling() override {
        ++endedCancelling;
        return !cancelRequested();
    }

    std::vector<std::string> lines;
    int endedCancelling = 0;

private:
    std::size_t at_;
    std::size_t done_ = 0;
};

class BuildCancelTest : public build_test::BuildFixture {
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

TEST_F(BuildCancelTest, CancelWhileStaging_DeletesTheStagingFolderAndLeavesTheOutput) {
    saveScene("Level1.scene");
    build_test::writeText(output_ / "keep.txt", "previous build");
    CancelAtStep progress(1);

    const editor::GameBuildResult result = editor::runGameBuild(*paths_, request(), progress);

    EXPECT_TRUE(result.cancelled);
    EXPECT_FALSE(result.succeeded);
    EXPECT_FALSE(std::filesystem::exists(editor::buildStagingFolder(*paths_)));
    EXPECT_EQ(build_test::readText(output_ / "keep.txt"), "previous build");
    EXPECT_FALSE(std::filesystem::exists(output_ / "Data")); // nothing reached the output folder
    EXPECT_EQ(progress.lines.back(), "Build cancelled");
}

TEST_F(BuildCancelTest, Success_StagesInTheProjectTempFolderAndCleansUp) {
    saveScene("Level1.scene");
    CancelAtStep never(1000);

    const editor::GameBuildResult result = editor::runGameBuild(*paths_, request(), never);

    ASSERT_TRUE(result.succeeded);
    EXPECT_EQ(never.endedCancelling, 1); // the copy into the output folder cannot be cancelled
    const std::filesystem::path staging = editor::buildStagingFolder(*paths_);
    EXPECT_EQ(staging.parent_path().parent_path(), paths_->tempFolder());
    EXPECT_FALSE(std::filesystem::exists(staging));
}

} // namespace
