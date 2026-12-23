#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>

#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/world_line.hpp"
#include "engine/rendering_raylib/sprite_renderer.hpp"

namespace engine::rendering_raylib {

// Draws the World into an offscreen image through a view that the caller gives, not the active
// camera's, with helper lines under and over the sprites: the Editor's Scene view (US-19.1,
// srs.fr.19.1). Sprites are drawn by a SpriteRenderer, so they look as in the Game view. raylib
// stays inside this target (R-4); the Editor uses only these functions and imgui.h.
//
// Use it like GameViewRenderer: render() inside the Dear ImGui frame of an ImGuiRenderer, then
// drawImage() into the current window. releaseGraphics() must run before the window closes.
class SceneViewRenderer {
public:
    SceneViewRenderer(const World& world, const rendering::ISpriteAssets& assets,
                      const rendering::SceneOrder& sceneOrder, ILogSink* log = nullptr,
                      SpriteRendererOptions options = {});
    ~SceneViewRenderer();
    SceneViewRenderer(const SceneViewRenderer&) = delete;
    SceneViewRenderer& operator=(const SceneViewRenderer&) = delete;

    // Clears an image of `widthPixels` × `heightPixels` (each at least 1) with the clear colour,
    // draws `under`, the World's sprites through `view`, then `over`, each line one pixel wide.
    // Sprites of entities that `shown` refuses are left out; empty draws all.
    // The image is recreated when the size changes.
    void render(int widthPixels, int heightPixels, const rendering::ViewTransform& view,
                std::span<const rendering::WorldLine> under,
                std::span<const rendering::WorldLine> over,
                const std::function<bool(EntityId)>& shown = {});

    // Adds the last rendered image to the current Dear ImGui window's draw list, stretched over
    // the screen rectangle from (x0, y0) to (x1, y1). Nothing is drawn before the first render().
    void drawImage(float x0, float y0, float x1, float y1) const;

    // The size in pixels of `sprite`'s image as drawn, for picking (SpriteRenderer::imagePixels).
    [[nodiscard]] std::optional<Vec2> imagePixels(AssetId sprite) const {
        return sprites_.imagePixels(sprite);
    }

    void releaseGraphics();

private:
    struct Target; // raylib types stay in the .cpp file

    SpriteRenderer sprites_;
    std::uint32_t clearColor_;
    std::unique_ptr<Target> target_;
};

} // namespace engine::rendering_raylib
