#pragma once

#include "engine/core/vec2.hpp"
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

// Where `draw` appears on a screen of `screenPixels`, with the world origin at the screen's centre
// (the camera comes with US-4.2). The image is drawn at its own size in pixels times the world
// scale, so a 32-pixel image is 1 m wide at scale 1. A negative scale mirrors the image, on top of
// the Sprite's flips (srs.fr.4.3).
[[nodiscard]] ScreenSprite toScreen(const SpriteDraw& draw, Vec2 imagePixels, Vec2 screenPixels);

} // namespace engine::rendering
