#include "engine/rendering/sprite_view.hpp"

#include <cmath>
#include <numbers>

namespace engine::rendering {

ScreenSprite toScreen(const SpriteDraw& draw, Vec2 imagePixels, Vec2 screenPixels) {
    const WorldTransform& t = draw.transform;
    ScreenSprite screen;
    // y up in the world, y down on the screen.
    screen.centerPixels = Vec2{screenPixels.x / 2.0f + t.position.x * pixelsPerMeter,
                               screenPixels.y / 2.0f - t.position.y * pixelsPerMeter};
    screen.sizePixels =
        Vec2{imagePixels.x * std::fabs(t.scale.x), imagePixels.y * std::fabs(t.scale.y)};
    // Counter-clockwise radians in the world; raylib turns clockwise for positive degrees.
    screen.rotationDegrees = -t.rotationRadians * 180.0f / std::numbers::pi_v<float>;
    screen.flipX = draw.flipX != (t.scale.x < 0.0f);
    screen.flipY = draw.flipY != (t.scale.y < 0.0f);
    return screen;
}

} // namespace engine::rendering
