// The Seed field of the run dialogs (US-7.12; srs.fr.7.32, 29.7, 31.6).
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>

#include <gtest/gtest.h>

#include "editor/project_paths.hpp"
#include "editor/seed_field.hpp"

namespace {

using editor::lastSeed;
using editor::rememberSeed;
using editor::SeedDialog;
using editor::seedProblem;

class SeedFieldTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        base_ = std::filesystem::temp_directory_path() / "aegis-seed-field-tests" / info->name();
        std::error_code error;
        std::filesystem::remove_all(base_, error);
        paths_ = openProject("Game");
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(base_, error);
    }

    editor::ProjectPaths openProject(const char* name) const {
        const editor::OpenedProject opened = editor::openProjectFolder(base_ / name);
        EXPECT_TRUE(opened.paths) << opened.error;
        return opened.paths.value_or(editor::ProjectPaths(base_ / name));
    }

    void writeSeedsFile(const std::string& text) const {
        std::ofstream(paths_->userLocalArea() / "seeds.json", std::ios::binary) << text;
    }

    std::filesystem::path base_;
    std::optional<editor::ProjectPaths> paths_;
};

TEST_F(SeedFieldTest, InvalidSeed_ShowsTheReason) {
    const std::optional<std::string> reason = "Seed must be a whole number from 0 to 4294967295";
    EXPECT_EQ(seedProblem("4294967296"), reason);
    EXPECT_EQ(seedProblem("-1"), reason);
    EXPECT_EQ(seedProblem("1.5"), reason);
    EXPECT_EQ(seedProblem(""), reason);
    EXPECT_EQ(seedProblem("0"), std::nullopt);
    EXPECT_EQ(seedProblem("4294967295"), std::nullopt);
}

TEST_F(SeedFieldTest, FirstTimeInAProject_IsZero) {
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::HeadlessRun), 0U);
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::PlaytestAgent), 0U);
}

TEST_F(SeedFieldTest, UsedSeed_IsTheNextDefaultOfThatDialogOnly) {
    ASSERT_EQ(rememberSeed(*paths_, SeedDialog::HeadlessRun, 4'294'967'295U), "");
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::HeadlessRun), 4'294'967'295U);
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::PlaytestAgent), 0U);

    ASSERT_EQ(rememberSeed(*paths_, SeedDialog::PlaytestAgent, 7), "");
    ASSERT_EQ(rememberSeed(*paths_, SeedDialog::HeadlessRun, 0), "");
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::HeadlessRun), 0U);
    EXPECT_EQ(lastSeed(*paths_, SeedDialog::PlaytestAgent), 7U);
}

TEST_F(SeedFieldTest, AnotherProject_StartsAtZero) {
    ASSERT_EQ(rememberSeed(*paths_, SeedDialog::HeadlessRun, 42), "");

    EXPECT_EQ(lastSeed(openProject("Other"), SeedDialog::HeadlessRun), 0U);
}

TEST_F(SeedFieldTest, DamagedFile_CountsAsTheFirstTimeAndCanBeWrittenAgain) {
    for (const char* text : {"not json", "[1]", R"({"headlessRun": -1})",
                             R"({"headlessRun": 4294967296})", R"({"headlessRun": "5"})"}) {
        writeSeedsFile(text);
        EXPECT_EQ(lastSeed(*paths_, SeedDialog::HeadlessRun), 0U) << text;
    }
    writeSeedsFile("not json");

    ASSERT_EQ(rememberSeed(*paths_, SeedDialog::HeadlessRun, 5), "");

    EXPECT_EQ(lastSeed(*paths_, SeedDialog::HeadlessRun), 5U);
}

} // namespace
