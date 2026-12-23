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
                               const rendering::SceneOrder& sceneOrder, ILogSink* log,
                               SpriteRendererOptions options)
    : world_(world)
    , assets_(assets)
    , sceneOrder_(sceneOrder)
    , log_(log)
    , options_(options)
    , textures_(std::make_unique<Textures>()) {
}

SpriteRenderer::~SpriteRenderer() = default;

void SpriteRenderer::renderFrame() {
    (void)drawWorld(
        Vec2{static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())},
        options_.follow);
}

int SpriteRenderer::drawWorld(Vec2 screen, rendering::CameraFollow follow) {
    ClearBackground(colorOf(options_.settings.clearColor)); // srs.fr.4.9
    const rendering::ActiveView active = rendering::activeView(world_, sceneOrder_, screen, follow);
    if (!active.camera && !warnedNoCamera_ && log_ != nullptr) {
        warnedNoCamera_ = true; // once per run (srs.fr.4.15)
        log_->write(LogEntry{LogSeverity::Warning, "No active camera", {}, {}, {}, {}});
    }
    return drawSprites(screen, active.view);
}

std::optional<Vec2> SpriteRenderer::imagePixels(AssetId sprite) const {
    const auto found = textures_->byAsset.find(sprite);
    if (found == textures_->byAsset.end() || !found->second) {
        return std::nullopt;
    }
    return Vec2{static_cast<float>(found->second->width),
                static_cast<float>(found->second->height)};
}

int SpriteRenderer::drawSprites(Vec2 screen, const rendering::ViewTransform& view) {
    int drawn = 0;
    for (const rendering::SpriteDraw& draw : rendering::buildSpriteDrawList(world_, sceneOrder_)) {
        auto [it, isNew] = textures_->byAsset.try_emplace(draw.sprite);
        if (isNew) {
            const std::optional<std::string> path = assets_.imagePathOf(draw.sprite);
            if (path) {
                const Texture2D texture = LoadTexture(path->c_str());
                if (IsTextureValid(texture)) {
                    const rendering::TextureFilter filter = rendering::filterFor(
                        assets_.filterOf(draw.sprite), options_.settings); // srs.fr.4.11
                    SetTextureFilter(texture, filter == rendering::TextureFilter::Bilinear
                                                  ? TEXTURE_FILTER_BILINEAR
                                                  : TEXTURE_FILTER_POINT);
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
            const rendering::ScreenSprite s = rendering::toScreen(draw, image, screen, view);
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
            const rendering::ScreenSprite s =
                rendering::toScreen(draw, Vec2{side, side}, screen, view);
            DrawRectanglePro(
                Rectangle{s.centerPixels.x, s.centerPixels.y, s.sizePixels.x, s.sizePixels.y},
                Vector2{s.sizePixels.x / 2.0f, s.sizePixels.y / 2.0f}, s.rotationDegrees, tint);
        }
        ++drawn;
    }
    return drawn;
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
