#include "engine/rendering_raylib/sprite_renderer.hpp"

#include <optional>
#include <string>
#include <unordered_map>

#include <raylib.h>

#include "engine/core/logging.hpp"
#include "engine/rendering/sprite_assets.hpp"
#include "engine/rendering/sprite_draw_list.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace engine::rendering_raylib {

struct SpriteRenderer::Textures {
    // A loaded image, or nothing for an asset that has no image to load.
    std::unordered_map<AssetId, std::optional<Texture2D>> byAsset;
};

namespace {

// RGBA with red in the highest byte (SpriteComponent::tint) as a raylib colour.
Color colorOf(std::uint32_t rgba) {
    return Color{static_cast<unsigned char>(rgba >> 24), static_cast<unsigned char>(rgba >> 16),
                 static_cast<unsigned char>(rgba >> 8), static_cast<unsigned char>(rgba)};
}

} // namespace

SpriteRenderer::SpriteRenderer(const World& world, const rendering::ISpriteAssets& assets,
                               const rendering::SceneOrder& sceneOrder, ILogSink* log)
    : world_(world)
    , assets_(assets)
    , sceneOrder_(sceneOrder)
    , log_(log)
    , textures_(std::make_unique<Textures>()) {
}

SpriteRenderer::~SpriteRenderer() = default;

void SpriteRenderer::renderFrame() {
    const Vec2 screen{static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())};
    for (const rendering::SpriteDraw& draw : rendering::buildSpriteDrawList(world_, sceneOrder_)) {
        auto [it, isNew] = textures_->byAsset.try_emplace(draw.sprite);
        if (isNew) {
            const std::optional<std::string> path = assets_.imagePathOf(draw.sprite);
            if (path) {
                const Texture2D texture = LoadTexture(path->c_str());
                if (IsTextureValid(texture)) {
                    it->second = texture;
                }
            }
            // Each asset is looked up once, so this warns once per asset.
            if (!it->second && log_ != nullptr) {
                log_->write(LogEntry{LogSeverity::Warning,
                                     path ? "Sprite image could not be loaded: " + *path
                                          : "Sprite asset is unknown; drawing a placeholder",
                                     {},
                                     {},
                                     {},
                                     draw.entity});
            }
        }

        const Color tint = colorOf(draw.tint);
        if (const std::optional<Texture2D>& texture = it->second) {
            const Vec2 image{static_cast<float>(texture->width),
                             static_cast<float>(texture->height)};
            const rendering::ScreenSprite s = rendering::toScreen(draw, image, screen);
            // A negative source size mirrors the image (srs.fr.4.3).
            const Rectangle source{0.0f, 0.0f, s.flipX ? -image.x : image.x,
                                   s.flipY ? -image.y : image.y};
            const Rectangle dest{s.centerPixels.x, s.centerPixels.y, s.sizePixels.x,
                                 s.sizePixels.y};
            DrawTexturePro(*texture, source, dest,
                           Vector2{s.sizePixels.x / 2.0f, s.sizePixels.y / 2.0f}, s.rotationDegrees,
                           tint);
        } else {
            constexpr float side = rendering::pixelsPerMeter; // 1 m
            const rendering::ScreenSprite s = rendering::toScreen(draw, Vec2{side, side}, screen);
            DrawRectanglePro(
                Rectangle{s.centerPixels.x, s.centerPixels.y, s.sizePixels.x, s.sizePixels.y},
                Vector2{s.sizePixels.x / 2.0f, s.sizePixels.y / 2.0f}, s.rotationDegrees, tint);
        }
    }
}

void SpriteRenderer::releaseGraphics() {
    for (auto& [asset, texture] : textures_->byAsset) {
        if (texture) {
            UnloadTexture(*texture);
        }
    }
    textures_->byAsset.clear();
}

} // namespace engine::rendering_raylib
