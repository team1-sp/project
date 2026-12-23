#pragma once

#include "engine/core/vec2.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/sprite_draw_list.hpp"

namespace engine::rendering {

// DEC-036: 32 pixels per meter; the conversion from world to screen happens only in rendering.
inline constexpr float pixelsPerMeter = 32.0f;

// A sprite placed on the screen: raylib's pixels, y down, origin at the top-left.
struct ScreenSprite {
    Vec2 centerPixels{};
    Vec2 sizePixels{};            // never negative; mirroring is in the flips
    float rotationDegrees = 0.0f; // clockwise on screen
    bool flipX = false;
    bool flipY = false;
};

// Where `draw` appears on a screen of `screenPixels` seen through `view` (srs.fr.4.6): the view's
// centre is at the screen's centre, and everything is magnified by its zoom. The image is drawn at
// its own size in pixels times the world scale and the zoom, so a 32-pixel image is 1 m wide at
// scale 1 and zoom 1. A negative scale mirrors the image, on top of the Sprite's flips
// (srs.fr.4.3). The default view has the world origin at the screen's centre (srs.fr.4.15).
[[nodiscard]] ScreenSprite toScreen(const SpriteDraw& draw, Vec2 imagePixels, Vec2 screenPixels,
                                    const ViewTransform& view = {});

// Where the world point `worldMeters` appears on that screen; the inverse is screenToWorld().
[[nodiscard]] Vec2 worldToScreen(Vec2 worldMeters, Vec2 screenPixels, const ViewTransform& view);
[[nodiscard]] Vec2 screenToWorld(Vec2 screenPixelsPoint, Vec2 screenPixels,
                                 const ViewTransform& view);

} // namespace engine::rendering
