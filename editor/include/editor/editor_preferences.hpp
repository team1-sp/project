#pragma once

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/window.hpp"

namespace editor {

// The UI scale values Preferences offers, in percent (srs.fr.14.48); 100 is the default
// (srs.fr.27.43). They scale the text and the sizes of the controls together.
inline constexpr std::array<int, 4> uiScalePresetsPercent{90, 100, 125, 150};
inline constexpr int defaultUiScalePercent = 100;

// The Editor's own preferences for the current user on this computer, not for a project
// (srs.fr.14.47, DEC-201.5). They live in one JSON file, editorSettingsFile().
struct EditorPreferences {
    // One of uiScalePresetsPercent.
    int uiScalePercent = defaultUiScalePercent;
    // Text and controls grow a little with the main window (windowScaleFactor(), DEC-201.3).
    bool autoScaleWithWindow = true;
    // Where the main window was when the Editor last closed; nullopt until it has been saved once,
    // and the window then opens at its default size (DEC-201.4).
    std::optional<engine::WindowPlacement> window;
    // The component types whose Inspector foldout the user collapsed, by type name, sorted
    // (srs.fr.22.10). Every other foldout opens expanded.
    std::vector<std::string> collapsedComponents;
    // The AI service address a project starts with when this user first opens it (srs.fr.13.62,
    // 33.57); empty, the factory default (srs.fr.13.84), or a valid address. The Hub's settings
    // page will edit it.
    std::string defaultAiServiceAddress;

    friend bool operator==(const EditorPreferences&, const EditorPreferences&) = default;
};

// The file's text. Every field is written, so the file shows every setting.
[[nodiscard]] std::string preferencesToJson(const EditorPreferences& preferences);
// Reads the file's text. A field that is missing or not valid keeps its default, and text that
// is not a JSON object gives the defaults: a damaged file never stops the Editor from starting.
[[nodiscard]] EditorPreferences preferencesFromJson(std::string_view text);

// The UI scale preset nearest to `percent`.
[[nodiscard]] int nearestUiScalePreset(int percent);

// How much larger text and controls are drawn in a main window `logicalHeight` pixels high, at
// 100 % display scaling (DEC-201.3): 1 up to the default window's 720 px, then growing with the
// square root of the height, so a maximized window on a 1080p monitor gets about 1.15 and a large
// one at most 1.3. It moves in steps of 0.05, so resizing re-renders the text only now and then.
[[nodiscard]] float windowScaleFactor(float logicalHeight);
inline constexpr float windowScaleReferenceHeight = 720.0F;
inline constexpr float windowScaleMax = 1.3F;
inline constexpr float windowScaleStep = 0.05F;

// The factor the Editor multiplies the design's text and control sizes by, on top of the
// display's own scaling: the UI scale times windowScaleFactor() when auto-scaling is on.
[[nodiscard]] float uiScaleFor(const EditorPreferences& preferences, float logicalHeight);

// Looks up an environment variable; nullopt when it is not set or empty.
using EnvironmentLookup = std::function<std::optional<std::string>(const char* name)>;
[[nodiscard]] EnvironmentLookup processEnvironment();

enum class SettingsPlatform { Windows, MacOS, Linux };
[[nodiscard]] SettingsPlatform currentSettingsPlatform();

// The per-user settings file (DEC-201.5): %APPDATA%\Aegis\editor-settings.json on Windows,
// ~/Library/Application Support/Aegis/editor-settings.json on macOS and
// $XDG_CONFIG_HOME/aegis/editor-settings.json (default ~/.config) on Linux. nullopt when the
// variables it needs are not set; the Editor then keeps its preferences for the session only.
[[nodiscard]] std::optional<std::filesystem::path>
editorSettingsFile(SettingsPlatform platform, const EnvironmentLookup& environment);

// Holds the preferences while the Editor runs, follows the main window and writes the file a
// short time after the last change, so dragging a slider or the window writes once (DEC-201.5).
// Times are seconds on any steady clock.
class EditorPreferencesStore {
public:
    // Seconds without a change before saveIfDue() writes.
    static constexpr double saveDelaySeconds = 1.0;

    // `file` nullopt: nothing is read or written.
    explicit EditorPreferencesStore(std::optional<std::filesystem::path> file);

    // Reads the file. A missing or unreadable file leaves the defaults; returns false only when a
    // file exists and cannot be read.
    bool load();
    [[nodiscard]] const EditorPreferences& preferences() const { return preferences_; }

    // Apply at once (srs.fr.14.47). The value snaps to the nearest preset.
    void setUiScalePercent(int percent, double nowSeconds);
    void setAutoScaleWithWindow(bool on, double nowSeconds);
    // srs.fr.22.10: remembers whether a component type's foldout is collapsed.
    [[nodiscard]] bool isComponentCollapsed(std::string_view typeName) const;
    void setComponentCollapsed(std::string_view typeName, bool collapsed, double nowSeconds);
    // Preferences' Reset to Defaults: the UI scale and auto-scaling go back to their defaults;
    // where the window is stays.
    void resetToDefaults(double nowSeconds);

    // Follows the main window. Its rectangle counts only while it is neither maximized,
    // minimized nor fullscreen, so the saved size is the one the Restore button returns to; the
    // maximized state counts unless it is minimized; fullscreen itself is never saved
    // (srs.fr.14.45).
    void observeWindow(const engine::WindowState& state, double nowSeconds);

    // Writes the file when something changed at least saveDelaySeconds ago. Returns true when it
    // wrote.
    bool saveIfDue(double nowSeconds);
    // Writes the file now when something changed, as on exit. Returns false when writing failed.
    bool saveNow();
    // The reason the last write failed, or empty.
    [[nodiscard]] const std::string& lastError() const { return lastError_; }
    [[nodiscard]] const std::optional<std::filesystem::path>& file() const { return file_; }

private:
    void changed(double nowSeconds);

    std::optional<std::filesystem::path> file_;
    EditorPreferences preferences_;
    bool dirty_ = false;
    double lastChangeSeconds_ = 0.0;
    std::string lastError_;
};

} // namespace editor
