#pragma once

#include <memory>

#include "engine/core/frame_renderer.hpp"

namespace engine {

class ILogSink;
class World;

} // namespace engine

namespace engine::rendering {

class ISpriteAssets;
struct SceneOrder;

} // namespace engine::rendering

namespace engine::rendering_raylib {

// Draws the World's sprites each render frame (US-4.1, srs.fr.4.1 to 4.5): the draw list of
// engine::rendering, placed by rendering::toScreen and drawn with raylib. Each image is loaded on
// first use and kept until releaseGraphics(). A sprite whose asset is unknown or whose image
// cannot be loaded is drawn as a 1 m square in its tint, and logged once per asset (DEC-58.1).
// It only reads the World (srs.fr.4.5). The World, assets, scene order and log sink are not owned
// and must outlive it.
class SpriteRenderer final : public IFrameRenderer {
public:
    SpriteRenderer(const World& world, const rendering::ISpriteAssets& assets,
                   const rendering::SceneOrder& sceneOrder, ILogSink* log = nullptr);
    ~SpriteRenderer() override;
    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;

    void renderFrame() override;
    void releaseGraphics() override;

private:
    struct Textures; // raylib types stay in the .cpp file

    const World& world_;
    const rendering::ISpriteAssets& assets_;
    const rendering::SceneOrder& sceneOrder_;
    ILogSink* log_;
    std::unique_ptr<Textures> textures_;
};

} // namespace engine::rendering_raylib
