// Editor preferences tests (US-14.7; srs.fr.14.47, 27.31; DEC-201.3 to DEC-201.5): the UI scale,
// the window-size scaling, the settings file and the main window's saved place, without a window.
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "editor/editor_preferences.hpp"

namespace {

using editor::EditorPreferences;
using editor::EditorPreferencesStore;
using editor::SettingsPlatform;

editor::EnvironmentLookup environmentOf(std::map<std::string, std::string> values) {
    return [values](const char* name) -> std::optional<std::string> {
        const auto found = values.find(name);
        if (found == values.end()) {
            return std::nullopt;
        }
        return found->second;
    };
}

engine::WindowState windowed(int x, int y, int width, int height) {
    engine::WindowState state;
    state.current = engine::WindowRect{x, y, width, height};
    return state;
}

class PreferencesFileTest : public ::testing::Test {
protected:
    void SetUp() override {
        folder_ = std::filesystem::temp_directory_path() /
                  ("aegis-preferences-" +
                   std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(folder_);
        file_ = folder_ / "Aegis" / "editor-settings.json";
    }
    void TearDown() override { std::filesystem::remove_all(folder_); }

    std::filesystem::path folder_;
    std::filesystem::path file_;
};

// srs.fr.13.62, 13.84
TEST(EditorPreferences, DefaultAiServiceAddress_RoundTripsAndIgnoresAnInvalidOne) {
    EXPECT_EQ(EditorPreferences{}.defaultAiServiceAddress, "");
    EditorPreferences preferences;
    preferences.defaultAiServiceAddress = "ai.example:50051";
    EXPECT_EQ(editor::preferencesFromJson(editor::preferencesToJson(preferences)), preferences);
    EXPECT_EQ(editor::preferencesFromJson(R"({"defaultAiServiceAddress": "no port"})"),
              EditorPreferences{});
    EXPECT_EQ(editor::preferencesFromJson(R"({"defaultAiServiceAddress": 5})"),
              EditorPreferences{});
}

} // namespace

// srs.fr.27.43: UI scale 100 %; DEC-201.3: auto-scaling on; no saved window.
TEST(EditorPreferences, Defaults) {
    const EditorPreferences preferences;

    EXPECT_EQ(preferences.uiScalePercent, 100);
    EXPECT_TRUE(preferences.autoScaleWithWindow);
    EXPECT_FALSE(preferences.window.has_value());
}

TEST(EditorPreferences, NearestPreset_SnapsToTheOfferedValues) {
    EXPECT_EQ(editor::nearestUiScalePreset(90), 90);
    EXPECT_EQ(editor::nearestUiScalePreset(50), 90);
    EXPECT_EQ(editor::nearestUiScalePreset(110), 100);
    EXPECT_EQ(editor::nearestUiScalePreset(120), 125);
    EXPECT_EQ(editor::nearestUiScalePreset(400), 150);
}

// DEC-201.3: no growth up to the default window's height, gentle growth above, at most 1.3.
TEST(WindowScale, GrowsGentlyWithTheWindowHeightInSteps) {
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(0.0F), 1.0F);
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(540.0F), 1.0F);
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(720.0F), 1.0F);
    // A maximized window on a 1080p monitor, under the title bar and the taskbar.
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(1000.0F), 1.15F);
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(1080.0F), 1.2F);
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(1440.0F), 1.3F);
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(4000.0F), 1.3F);
}

TEST(WindowScale, SmallResizes_KeepTheSameStep) {
    EXPECT_FLOAT_EQ(editor::windowScaleFactor(1000.0F), editor::windowScaleFactor(1010.0F));
}

TEST(WindowScale, UiScaleMultipliesTheWindowFactorUnlessAutoScalingIsOff) {
    EditorPreferences preferences;
    preferences.uiScalePercent = 125;

    EXPECT_FLOAT_EQ(editor::uiScaleFor(preferences, 720.0F), 1.25F);
    EXPECT_FLOAT_EQ(editor::uiScaleFor(preferences, 1080.0F), 1.25F * 1.2F);

    preferences.autoScaleWithWindow = false;
    EXPECT_FLOAT_EQ(editor::uiScaleFor(preferences, 1080.0F), 1.25F);
}

TEST(EditorPreferences, Json_RoundTripsEveryField) {
    EditorPreferences preferences;
    preferences.uiScalePercent = 150;
    preferences.autoScaleWithWindow = false;
    preferences.window = engine::WindowPlacement{engine::WindowRect{-1800, 40, 1600, 900}, true};

    EXPECT_EQ(editor::preferencesFromJson(editor::preferencesToJson(preferences)), preferences);
}

TEST(EditorPreferences, DamagedOrStrangeFile_GivesDefaultsFieldByField) {
    EXPECT_EQ(editor::preferencesFromJson("not json"), EditorPreferences{});
    EXPECT_EQ(editor::preferencesFromJson("[1, 2]"), EditorPreferences{});

    const EditorPreferences mixed = editor::preferencesFromJson(
        R"({"uiScalePercent": 120, "autoScaleWithWindow": "yes",
            "window": {"x": 10, "y": 20, "width": 5, "height": 600}})");
    EXPECT_EQ(mixed.uiScalePercent, 125);
    EXPECT_TRUE(mixed.autoScaleWithWindow);
    EXPECT_FALSE(mixed.window.has_value());
}

TEST(EditorPreferences, SettingsFile_IsPerUserOnEachPlatform) {
    EXPECT_EQ(
        editor::editorSettingsFile(SettingsPlatform::Windows,
                                   environmentOf({{"APPDATA", "C:/Users/a/AppData/Roaming"}})),
        std::filesystem::path("C:/Users/a/AppData/Roaming") / "Aegis" / "editor-settings.json");
    EXPECT_EQ(
        editor::editorSettingsFile(SettingsPlatform::MacOS, environmentOf({{"HOME", "/Users/a"}})),
        std::filesystem::path("/Users/a/Library/Application Support/Aegis") /
            "editor-settings.json");
    EXPECT_EQ(editor::editorSettingsFile(
                  SettingsPlatform::Linux,
                  environmentOf({{"XDG_CONFIG_HOME", "/cfg"}, {"HOME", "/home/a"}})),
              std::filesystem::path("/cfg/aegis/editor-settings.json"));
    EXPECT_EQ(
        editor::editorSettingsFile(SettingsPlatform::Linux, environmentOf({{"HOME", "/home/a"}})),
        std::filesystem::path("/home/a/.config/aegis/editor-settings.json"));
    EXPECT_FALSE(editor::editorSettingsFile(SettingsPlatform::Windows, environmentOf({})));
}

// DEC-201.4: the saved size is the one Restore returns to; fullscreen is never saved.
TEST(EditorPreferencesStore, Window_SavesTheNormalRectangleAndTheMaximizedState) {
    EditorPreferencesStore store(std::nullopt);
    store.observeWindow(windowed(100, 50, 1400, 800), 0.0);

    engine::WindowState maximized = windowed(0, 0, 1920, 1040);
    maximized.maximized = true;
    store.observeWindow(maximized, 1.0);
    ASSERT_TRUE(store.preferences().window.has_value());
    EXPECT_EQ(store.preferences().window->normal, (engine::WindowRect{100, 50, 1400, 800}));
    EXPECT_TRUE(store.preferences().window->maximized);

    // Fullscreen from maximized: the window returns maximized, so that is what is kept.
    engine::WindowState fullscreen = windowed(0, 0, 1920, 1080);
    fullscreen.fullscreen = true;
    fullscreen.maximized = true;
    store.observeWindow(fullscreen, 2.0);
    EXPECT_EQ(store.preferences().window->normal, (engine::WindowRect{100, 50, 1400, 800}));
    EXPECT_TRUE(store.preferences().window->maximized);

    engine::WindowState minimized = windowed(-32000, -32000, 160, 28);
    minimized.minimized = true;
    store.observeWindow(minimized, 3.0);
    EXPECT_EQ(store.preferences().window->normal, (engine::WindowRect{100, 50, 1400, 800}));
}

TEST_F(PreferencesFileTest, Save_WaitsForASecondWithoutChangesThenWritesOnce) {
    EditorPreferencesStore store(file_);
    store.setUiScalePercent(125, 10.0);
    store.observeWindow(windowed(10, 20, 1300, 750), 10.5);

    EXPECT_FALSE(store.saveIfDue(11.0));
    EXPECT_FALSE(std::filesystem::exists(file_));
    EXPECT_TRUE(store.saveIfDue(11.6));
    EXPECT_TRUE(std::filesystem::exists(file_));
    EXPECT_FALSE(store.saveIfDue(20.0));

    EditorPreferencesStore reopened(file_);
    ASSERT_TRUE(reopened.load());
    EXPECT_EQ(reopened.preferences(), store.preferences());
}

TEST_F(PreferencesFileTest, SaveNow_WritesPendingChangesAtOnce) {
    EditorPreferencesStore store(file_);
    store.setAutoScaleWithWindow(false, 0.0);

    ASSERT_TRUE(store.saveNow());

    EditorPreferencesStore reopened(file_);
    ASSERT_TRUE(reopened.load());
    EXPECT_FALSE(reopened.preferences().autoScaleWithWindow);
}

TEST_F(PreferencesFileTest, MissingFile_GivesDefaults) {
    EditorPreferencesStore store(file_);

    EXPECT_TRUE(store.load());
    EXPECT_EQ(store.preferences(), EditorPreferences{});
}

TEST(EditorPreferencesStore, ResetToDefaults_KeepsTheWindow) {
    EditorPreferencesStore store(std::nullopt);
    store.setUiScalePercent(150, 0.0);
    store.setAutoScaleWithWindow(false, 0.0);
    store.observeWindow(windowed(10, 20, 1300, 750), 0.0);

    store.resetToDefaults(1.0);

    EXPECT_EQ(store.preferences().uiScalePercent, 100);
    EXPECT_TRUE(store.preferences().autoScaleWithWindow);
    EXPECT_TRUE(store.preferences().window.has_value());
}

// srs.fr.22.10: a collapsed foldout stays collapsed for its component type.
TEST(EditorPreferences, CollapsedComponents_AreRememberedByTypeAndSaved) {
    editor::EditorPreferencesStore store(std::nullopt);
    EXPECT_FALSE(store.isComponentCollapsed("BoxCollider"));
    store.setComponentCollapsed("BoxCollider", true, 0.0);
    store.setComponentCollapsed("Camera", true, 0.0);
    EXPECT_TRUE(store.isComponentCollapsed("BoxCollider"));
    store.setComponentCollapsed("Camera", false, 0.0);

    const EditorPreferences read =
        editor::preferencesFromJson(editor::preferencesToJson(store.preferences()));
    EXPECT_EQ(read.collapsedComponents, (std::vector<std::string>{"BoxCollider"}));
}
