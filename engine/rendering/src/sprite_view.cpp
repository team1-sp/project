#include "engine/rendering/sprite_view.hpp"

#include <cmath>
#include <numbers>

namespace engine::rendering {

Vec2 worldToScreen(Vec2 worldMeters, Vec2 screenPixels, const ViewTransform& view) {
    const float scale = pixelsPerMeter * view.zoom;
    // y up in the world, y down on the screen.
    return Vec2{screenPixels.x / 2.0f + (worldMeters.x - view.centerMeters.x) * scale,
                screenPixels.y / 2.0f - (worldMeters.y - view.centerMeters.y) * scale};
}

Vec2 screenToWorld(Vec2 screenPixelsPoint, Vec2 screenPixels, const ViewTransform& view) {
    const float scale = pixelsPerMeter * view.zoom;
    return Vec2{view.centerMeters.x + (screenPixelsPoint.x - screenPixels.x / 2.0f) / scale,
                view.centerMeters.y - (screenPixelsPoint.y - screenPixels.y / 2.0f) / scale};
}

ScreenSprite toScreen(const SpriteDraw& draw, Vec2 imagePixels, Vec2 screenPixels,
                      const ViewTransform& view) {
    const WorldTransform& t = draw.transform;
    ScreenSprite screen;
    screen.centerPixels = worldToScreen(t.position, screenPixels, view);
    screen.sizePixels = Vec2{imagePixels.x * std::fabs(t.scale.x) * view.zoom,
                             imagePixels.y * std::fabs(t.scale.y) * view.zoom};
    // Counter-clockwise radians in the world; raylib turns clockwise for positive degrees.
    screen.rotationDegrees = -t.rotationRadians * 180.0f / std::numbers::pi_v<float>;
    screen.flipX = draw.flipX != (t.scale.x < 0.0f);
    screen.flipY = draw.flipY != (t.scale.y < 0.0f);
    return screen;
}

} // namespace engine::rendering
