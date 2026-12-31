#include "engine/rendering_raylib/game_view_renderer.hpp"

#include <algorithm>
#include <optional>

#include <imgui.h>
#include <raylib.h>

namespace engine::rendering_raylib {

struct GameViewRenderer::Target {
    std::optional<RenderTexture2D> image;
};

GameViewRenderer::GameViewRenderer(const World& world, const rendering::ISpriteAssets& assets,
                                   const rendering::SceneOrder& sceneOrder, ILogSink* log,
                                   SpriteRendererOptions options)
    : sprites_(world, assets, sceneOrder, log, options)
    , target_(std::make_unique<Target>()) {
}

GameViewRenderer::~GameViewRenderer() = default;

void GameViewRenderer::observe(World& world) {
    sprites_.observe(world);
}

int GameViewRenderer::render(int widthPixels, int heightPixels, rendering::CameraFollow follow) {
    const int width = std::max(widthPixels, 1);
    const int height = std::max(heightPixels, 1);
    std::optional<RenderTexture2D>& image = target_->image;
    if (image && (image->texture.width != width || image->texture.height != height)) {
        UnloadRenderTexture(*image);
        image.reset();
    }
    if (!image) {
        const RenderTexture2D created = LoadRenderTexture(width, height);
        if (!IsRenderTextureValid(created)) {
            return 0;
        }
        image = created;
    }
    BeginTextureMode(*image);
    const int drawn =
        sprites_.drawWorld(Vec2{static_cast<float>(width), static_cast<float>(height)}, follow);
    EndTextureMode();
    return drawn;
}

void GameViewRenderer::drawImage(float x0, float y0, float x1, float y1) const {
    if (!target_->image) {
        return;
    }
    // A render texture is stored upside down, so the image is drawn with its rows flipped.
    ImGui::GetWindowDrawList()->AddImage(ImTextureID(target_->image->texture.id), ImVec2(x0, y0),
                                         ImVec2(x1, y1), ImVec2(0.0F, 1.0F), ImVec2(1.0F, 0.0F));
}

void GameViewRenderer::releaseGraphics() {
    if (target_->image) {
        UnloadRenderTexture(*target_->image);
        target_->image.reset();
    }
    sprites_.releaseGraphics();
}

DisplayInfo displayInfo() {
    if (!IsWindowReady()) {
        return {};
    }
    return DisplayInfo{GetMonitorRefreshRate(GetCurrentMonitor()), IsWindowState(FLAG_VSYNC_HINT)};
}

} // namespace engine::rendering_raylib
