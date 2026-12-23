#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "engine/core/entity_id.hpp"
#include "engine/core/frame_renderer.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/game_camera.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace engine {

class ILogSink;
class World;

} // namespace engine

namespace engine::rendering {

class ISpriteAssets;
struct SceneOrder;

} // namespace engine::rendering

namespace engine::rendering_raylib {

// How a SpriteRenderer draws (US-4.2): the project's Rendering settings and whether the camera
// follows its target (on in runs, off in the Game view in Edit mode, srs.fr.4.26).
struct SpriteRendererOptions {
    rendering::RenderingSettings settings{};
    rendering::CameraFollow follow = rendering::CameraFollow::On;
};

// Draws the World's sprites each render frame (US-4.1, srs.fr.4.1 to 4.5): the draw list of
// engine::rendering, placed by rendering::toScreen and drawn with raylib. Each image is loaded on
// first use, sampled with its filter (srs.fr.4.11) and kept until releaseGraphics(). A sprite whose
// asset is unknown or whose image cannot be loaded is drawn as a 1 m square in its tint, and logged
// once per asset (DEC-58.1). Each frame is cleared with the clear colour (srs.fr.4.9) and drawn
// through the active camera's view (srs.fr.4.6 to 4.8, US-4.2); without a camera it uses the
// default view (srs.fr.4.15). GameCamera logs what a run must know about its cameras. It only reads
// the World (srs.fr.4.5). The World, assets, scene order and log sink are not owned and must
// outlive it.
class SpriteRenderer final : public IFrameRenderer {
public:
    SpriteRenderer(const World& world, const rendering::ISpriteAssets& assets,
                   const rendering::SceneOrder& sceneOrder, ILogSink* log = nullptr,
                   SpriteRendererOptions options = {});
    ~SpriteRenderer() override;
    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;

    // Lets the game's camera tell a follow target that was destroyed from none (srs.fr.4.28);
    // `world` is the World it draws. Call once.
    void observe(World& world);

    // Clears and draws the World on the whole window.
    void renderFrame() override;
    void releaseGraphics() override;

    // Clears and draws the World on a target of `targetPixels` (the window, or the offscreen image
    // of a GameViewRenderer that is being drawn into), with `follow`. Returns the sprites drawn,
    // the draw calls of the Stats overlay (srs.fr.20.7).
    int drawWorld(Vec2 targetPixels, rendering::CameraFollow follow);

    // Draws the World's sprites on a target of `targetPixels` through `view`, without clearing it
    // and without looking for the active camera: a view with its own camera, such as the Editor's
    // Scene view (US-19.1), clears and adds its helpers itself. Sprites of entities that `shown`
    // refuses are left out; empty draws all. Returns the sprites drawn.
    int drawSprites(Vec2 targetPixels, const rendering::ViewTransform& view,
                    const std::function<bool(EntityId)>& shown = {});

    // The size in pixels of `sprite`'s image once it has been loaded for drawing; nothing before
    // that, or when it cannot be loaded and is drawn as the 1 m placeholder. Picking in the
    // Editor's Scene view uses it (US-19.2).
    [[nodiscard]] std::optional<Vec2> imagePixels(AssetId sprite) const;

private:
    struct Textures; // raylib types stay in the .cpp file

    const World& world_;
    const rendering::ISpriteAssets& assets_;
    const rendering::SceneOrder& sceneOrder_;
    ILogSink* log_;
    rendering::GameCamera camera_;
    SpriteRendererOptions options_;
    std::unique_ptr<Textures> textures_;
};

} // namespace engine::rendering_raylib
