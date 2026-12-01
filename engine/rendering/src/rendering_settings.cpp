#include "engine/rendering/rendering_settings.hpp"

#include "engine/core/window.hpp"

namespace engine::rendering {

bool isValidTargetFramesPerSecond(int framesPerSecond) {
    return framesPerSecond == 0 || (framesPerSecond >= 30 && framesPerSecond <= 240);
}

TextureFilter filterFor(AssetTextureFilter asset, const RenderingSettings& project) {
    switch (asset) {
    case AssetTextureFilter::Point:
        return TextureFilter::Point;
    case AssetTextureFilter::Bilinear:
        return TextureFilter::Bilinear;
    case AssetTextureFilter::ProjectDefault:
        break;
    }
    return project.textureFilter;
}

void applyFrameRate(const RenderingSettings& settings, WindowConfig& window) {
    window.vsync = settings.vsync;
    window.targetFramesPerSecond = settings.vsync ? 0 : settings.targetFramesPerSecond;
}

const char* textureFilterName(TextureFilter filter) {
    return filter == TextureFilter::Bilinear ? "Bilinear" : "Point";
}

std::optional<TextureFilter> textureFilterFromName(std::string_view name) {
    if (name == "Point") {
        return TextureFilter::Point;
    }
    if (name == "Bilinear") {
        return TextureFilter::Bilinear;
    }
    return std::nullopt;
}

} // namespace engine::rendering
