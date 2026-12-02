#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace engine {

struct WindowConfig;

} // namespace engine

namespace engine::rendering {

// How a texture is sampled (srs.fr.27.22): Point keeps pixel art sharp, Bilinear smooths it.
enum class TextureFilter : std::uint8_t { Point, Bilinear };

// An image asset's own filter (srs.fr.23.37): the project's, or one of its own.
enum class AssetTextureFilter : std::uint8_t { ProjectDefault, Point, Bilinear };

// The project's Rendering settings that a render frame uses (US-4.2), with the factory defaults
// of srs.fr.27.45. Project Settings > Rendering (EP-27) edits them later; the window size and
// fullscreen state of srs.fr.27.23 stay in WindowConfig.
struct RenderingSettings {
    std::uint32_t clearColor = 0x000000FFu; // RGBA, red in the highest byte: opaque #000000
    bool vsync = true;
    // Render frames per second while VSync is off: 0 (no limit) or 30 to 240 (srs.fr.27.42).
    int targetFramesPerSecond = 60;
    TextureFilter textureFilter = TextureFilter::Point;

    friend bool operator==(const RenderingSettings&, const RenderingSettings&) = default;
};

// srs.fr.27.42: 0 or a whole number from 30 to 240.
[[nodiscard]] bool isValidTargetFramesPerSecond(int framesPerSecond);

// srs.fr.4.11: the asset's own filter, or the project's when the asset's is Project default.
[[nodiscard]] TextureFilter filterFor(AssetTextureFilter asset, const RenderingSettings& project);

// srs.fr.4.10: the render frame rate of a windowed run. With VSync on, the window asks for
// presentation synchronised with the monitor and ignores Target FPS; with VSync off, it waits for
// Target FPS, where 0 means no limit. The tick length never changes (srs.fr.1.3).
void applyFrameRate(const RenderingSettings& settings, WindowConfig& window);

// "Point" and "Bilinear", as the project file and the settings window name them.
[[nodiscard]] const char* textureFilterName(TextureFilter filter);
[[nodiscard]] std::optional<TextureFilter> textureFilterFromName(std::string_view name);

} // namespace engine::rendering
