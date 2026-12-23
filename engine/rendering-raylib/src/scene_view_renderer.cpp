#include "engine/rendering_raylib/scene_view_renderer.hpp"

#include <algorithm>
#include <optional>

#include <imgui.h>
#include <raylib.h>

#include "engine/rendering/sprite_view.hpp"

namespace engine::rendering_raylib {

struct SceneViewRenderer::Target {
    std::optional<RenderTexture2D> image;
};

namespace {

// RGBA with red in the highest byte as a raylib colour.
Color colorOf(std::uint32_t rgba) {
    return Color{static_cast<unsigned char>(rgba >> 24), static_cast<unsigned char>(rgba >> 16),
                 static_cast<unsigned char>(rgba >> 8), static_cast<unsigned char>(rgba)};
}

void drawLines(std::span<const rendering::WorldLine> lines, Vec2 screen,
               const rendering::ViewTransform& view) {
    for (const rendering::WorldLine& line : lines) {
        const Vec2 a = rendering::worldToScreen(line.fromMeters, screen, view);
        const Vec2 b = rendering::worldToScreen(line.toMeters, screen, view);
        DrawLineV(Vector2{a.x, a.y}, Vector2{b.x, b.y}, colorOf(line.rgba));
    }
}

} // namespace

SceneViewRenderer::SceneViewRenderer(const World& world, const rendering::ISpriteAssets& assets,
                                     const rendering::SceneOrder& sceneOrder, ILogSink* log,
                                     SpriteRendererOptions options)
    : sprites_(world, assets, sceneOrder, log, options)
    , clearColor_(options.settings.clearColor)
    , target_(std::make_unique<Target>()) {
}

SceneViewRenderer::~SceneViewRenderer() = default;

void SceneViewRenderer::render(int widthPixels, int heightPixels,
                               const rendering::ViewTransform& view,
                               std::span<const rendering::WorldLine> under,
                               std::span<const rendering::WorldLine> over,
                               const std::function<bool(EntityId)>& shown) {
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
            return;
        }
        image = created;
    }
    const Vec2 screen{static_cast<float>(width), static_cast<float>(height)};
    BeginTextureMode(*image);
    ClearBackground(colorOf(clearColor_));
    drawLines(under, screen, view);
    (void)sprites_.drawSprites(screen, view, shown);
    drawLines(over, screen, view);
    EndTextureMode();
}

void SceneViewRenderer::drawImage(float x0, float y0, float x1, float y1) const {
    if (!target_->image) {
        return;
    }
    // A render texture is stored upside down, so the image is drawn with its rows flipped.
    ImGui::GetWindowDrawList()->AddImage(ImTextureID(target_->image->texture.id), ImVec2(x0, y0),
                                         ImVec2(x1, y1), ImVec2(0.0F, 1.0F), ImVec2(1.0F, 0.0F));
}

void SceneViewRenderer::releaseGraphics() {
    if (target_->image) {
        UnloadRenderTexture(*target_->image);
        target_->image.reset();
    }
    sprites_.releaseGraphics();
}

} // namespace engine::rendering_raylib
