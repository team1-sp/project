#include "editor/editor_preferences.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>
#include <utility>

#include "editor/ai_privacy_settings.hpp"
#include <nlohmann/json.hpp>

namespace editor {

namespace {

constexpr int fileVersion = 1;

// A window smaller than this, or with an absurd size, is not restored.
constexpr int smallestSavedSide = 100;
constexpr int largestSavedSide = 100'000;

std::optional<int> readInt(const nlohmann::json& object, const char* key) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_number_integer()) {
        return std::nullopt;
    }
    const auto value = found->get<long long>();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}

std::optional<bool> readBool(const nlohmann::json& object, const char* key) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_boolean()) {
        return std::nullopt;
    }
    return found->get<bool>();
}

std::optional<engine::WindowPlacement> readWindow(const nlohmann::json& object) {
    const auto found = object.find("window");
    if (found == object.end() || !found->is_object()) {
        return std::nullopt;
    }
    const std::optional<int> x = readInt(*found, "x");
    const std::optional<int> y = readInt(*found, "y");
    const std::optional<int> width = readInt(*found, "width");
    const std::optional<int> height = readInt(*found, "height");
    if (!x || !y || !width || !height) {
        return std::nullopt;
    }
    const auto sensible = [](int side) {
        return side >= smallestSavedSide && side <= largestSavedSide;
    };
    if (!sensible(*width) || !sensible(*height)) {
        return std::nullopt;
    }
    engine::WindowPlacement placement;
    placement.normal = engine::WindowRect{*x, *y, *width, *height};
    placement.maximized = readBool(*found, "maximized").value_or(false);
    return placement;
}

} // namespace

std::string preferencesToJson(const EditorPreferences& preferences) {
    nlohmann::ordered_json json;
    json["version"] = fileVersion;
    json["uiScalePercent"] = preferences.uiScalePercent;
    json["autoScaleWithWindow"] = preferences.autoScaleWithWindow;
    if (preferences.window) {
        const engine::WindowRect& rect = preferences.window->normal;
        json["window"] = {
            {"x", rect.x},
            {"y", rect.y},
            {"width", rect.width},
            {"height", rect.height},
            {"maximized", preferences.window->maximized},
        };
    }
    json["collapsedComponents"] = preferences.collapsedComponents;
    json["defaultAiServiceAddress"] = preferences.defaultAiServiceAddress;
    return json.dump(2) + "\n";
}

EditorPreferences preferencesFromJson(std::string_view text) {
    EditorPreferences preferences;
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        return preferences;
    }
    if (const std::optional<int> percent = readInt(json, "uiScalePercent")) {
        preferences.uiScalePercent = nearestUiScalePreset(*percent);
    }
    if (const std::optional<bool> autoScale = readBool(json, "autoScaleWithWindow")) {
        preferences.autoScaleWithWindow = *autoScale;
    }
    preferences.window = readWindow(json);
    if (const auto found = json.find("collapsedComponents");
        found != json.end() && found->is_array()) {
        for (const nlohmann::json& name : *found) {
            if (name.is_string()) {
                preferences.collapsedComponents.push_back(name.get<std::string>());
            }
        }
        std::sort(preferences.collapsedComponents.begin(), preferences.collapsedComponents.end());
        preferences.collapsedComponents.erase(std::unique(preferences.collapsedComponents.begin(),
                                                          preferences.collapsedComponents.end()),
                                              preferences.collapsedComponents.end());
    }
    if (const auto found = json.find("defaultAiServiceAddress");
        found != json.end() && found->is_string() &&
        isValidServiceAddress(found->get<std::string>())) {
        preferences.defaultAiServiceAddress = found->get<std::string>();
    }
    return preferences;
}

int nearestUiScalePreset(int percent) {
    int nearest = defaultUiScalePercent;
    long long bestDistance = std::numeric_limits<long long>::max();
    for (const int preset : uiScalePresetsPercent) {
        const long long distance = std::llabs(static_cast<long long>(percent) - preset);
        if (distance < bestDistance) {
            bestDistance = distance;
            nearest = preset;
        }
    }
    return nearest;
}

float windowScaleFactor(float logicalHeight) {
    if (!(logicalHeight > windowScaleReferenceHeight)) {
        return 1.0F;
    }
    const float grown = std::sqrt(logicalHeight / windowScaleReferenceHeight);
    // A small allowance keeps 1.15 from becoming 1.1 through rounding of the step.
    const float stepped = std::floor((grown / windowScaleStep) + 1.0e-4F) * windowScaleStep;
    return std::clamp(stepped, 1.0F, windowScaleMax);
}

float uiScaleFor(const EditorPreferences& preferences, float logicalHeight) {
    constexpr float percent = 100.0F;
    const float chosen = static_cast<float>(preferences.uiScalePercent) / percent;
    return preferences.autoScaleWithWindow ? chosen * windowScaleFactor(logicalHeight) : chosen;
}

EnvironmentLookup processEnvironment() {
    return [](const char* name) -> std::optional<std::string> {
#if defined(_WIN32)
        // MSVC deprecates std::getenv; _dupenv_s gives the value as a copy.
        char* raw = nullptr;
        std::size_t size = 0;
        std::optional<std::string> value;
        if (_dupenv_s(&raw, &size, name) == 0 && raw != nullptr && *raw != '\0') {
            value = std::string(raw);
        }
        std::free(raw);
        return value;
#else
        const char* raw = std::getenv(name);
        if (raw == nullptr || *raw == '\0') {
            return std::nullopt;
        }
        return std::string(raw);
#endif
    };
}

SettingsPlatform currentSettingsPlatform() {
#if defined(_WIN32)
    return SettingsPlatform::Windows;
#elif defined(__APPLE__)
    return SettingsPlatform::MacOS;
#else
    return SettingsPlatform::Linux;
#endif
}

std::optional<std::filesystem::path> editorSettingsFile(SettingsPlatform platform,
                                                        const EnvironmentLookup& environment) {
    constexpr const char* fileName = "editor-settings.json";
    switch (platform) {
    case SettingsPlatform::Windows:
        if (const std::optional<std::string> appData = environment("APPDATA")) {
            return std::filesystem::path(*appData) / "Aegis" / fileName;
        }
        return std::nullopt;
    case SettingsPlatform::MacOS:
        if (const std::optional<std::string> home = environment("HOME")) {
            return std::filesystem::path(*home) / "Library" / "Application Support" / "Aegis" /
                   fileName;
        }
        return std::nullopt;
    case SettingsPlatform::Linux:
        if (const std::optional<std::string> config = environment("XDG_CONFIG_HOME")) {
            return std::filesystem::path(*config) / "aegis" / fileName;
        }
        if (const std::optional<std::string> home = environment("HOME")) {
            return std::filesystem::path(*home) / ".config" / "aegis" / fileName;
        }
        return std::nullopt;
    }
    return std::nullopt;
}

EditorPreferencesStore::EditorPreferencesStore(std::optional<std::filesystem::path> file)
    : file_(std::move(file)) {
}

bool EditorPreferencesStore::load() {
    if (!file_) {
        return true;
    }
    std::error_code error;
    if (!std::filesystem::exists(*file_, error)) {
        return !error;
    }
    std::ifstream input(*file_, std::ios::binary);
    if (!input) {
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    preferences_ = preferencesFromJson(text);
    dirty_ = false;
    return true;
}

void EditorPreferencesStore::setUiScalePercent(int percent, double nowSeconds) {
    const int preset = nearestUiScalePreset(percent);
    if (preset != preferences_.uiScalePercent) {
        preferences_.uiScalePercent = preset;
        changed(nowSeconds);
    }
}

void EditorPreferencesStore::setAutoScaleWithWindow(bool on, double nowSeconds) {
    if (on != preferences_.autoScaleWithWindow) {
        preferences_.autoScaleWithWindow = on;
        changed(nowSeconds);
    }
}

bool EditorPreferencesStore::isComponentCollapsed(std::string_view typeName) const {
    return std::binary_search(preferences_.collapsedComponents.begin(),
                              preferences_.collapsedComponents.end(), typeName);
}

void EditorPreferencesStore::setComponentCollapsed(std::string_view typeName, bool collapsed,
                                                   double nowSeconds) {
    std::vector<std::string>& names = preferences_.collapsedComponents;
    const auto at = std::lower_bound(names.begin(), names.end(), typeName);
    const bool found = at != names.end() && *at == typeName;
    if (collapsed && !found) {
        names.insert(at, std::string(typeName));
        changed(nowSeconds);
    } else if (!collapsed && found) {
        names.erase(at);
        changed(nowSeconds);
    }
}

void EditorPreferencesStore::resetToDefaults(double nowSeconds) {
    const EditorPreferences defaults;
    setUiScalePercent(defaults.uiScalePercent, nowSeconds);
    setAutoScaleWithWindow(defaults.autoScaleWithWindow, nowSeconds);
}

void EditorPreferencesStore::observeWindow(const engine::WindowState& state, double nowSeconds) {
    if (state.minimized) {
        return;
    }
    engine::WindowPlacement placement = preferences_.window.value_or(engine::WindowPlacement{});
    if (!state.maximized && !state.fullscreen) {
        placement.normal = state.current;
    } else if (!preferences_.window) {
        // Opened maximized with nothing saved: its current size is the best guess for "normal".
        placement.normal = state.current;
    }
    placement.maximized = state.maximized;
    if (placement.normal.width < smallestSavedSide || placement.normal.height < smallestSavedSide) {
        return;
    }
    if (preferences_.window != placement) {
        preferences_.window = placement;
        changed(nowSeconds);
    }
}

bool EditorPreferencesStore::saveIfDue(double nowSeconds) {
    if (!dirty_ || nowSeconds - lastChangeSeconds_ < saveDelaySeconds) {
        return false;
    }
    return saveNow();
}

bool EditorPreferencesStore::saveNow() {
    if (!dirty_) {
        return true;
    }
    if (!file_) {
        dirty_ = false;
        return true;
    }
    // Written beside the file and renamed over it, so a crash never leaves half a file.
    std::error_code error;
    std::filesystem::create_directories(file_->parent_path(), error);
    const std::filesystem::path temporary = file_->string() + ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << preferencesToJson(preferences_);
        if (!output) {
            lastError_ = "Could not write " + temporary.string();
            // Not dirty any more: a failing disk is reported once, not every second.
            dirty_ = false;
            return false;
        }
    }
    std::filesystem::rename(temporary, *file_, error);
    if (error) {
        std::filesystem::remove(*file_, error);
        std::filesystem::rename(temporary, *file_, error);
    }
    dirty_ = false;
    if (error) {
        lastError_ = "Could not replace " + file_->string() + ": " + error.message();
        return false;
    }
    lastError_.clear();
    return true;
}

void EditorPreferencesStore::changed(double nowSeconds) {
    dirty_ = true;
    lastChangeSeconds_ = nowSeconds;
}

} // namespace editor
