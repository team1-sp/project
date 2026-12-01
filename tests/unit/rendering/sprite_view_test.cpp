// Where a sprite appears on the screen (US-4.1; srs.fr.4.1, 4.3; DEC-036).
#include <numbers>

#include <gtest/gtest.h>

#include "engine/rendering/sprite_view.hpp"

namespace {

using engine::Vec2;
using engine::rendering::ScreenSprite;
using engine::rendering::SpriteDraw;
using engine::rendering::toScreen;

const Vec2 screen{800.0f, 600.0f};
const Vec2 image{32.0f, 16.0f};

SpriteDraw at(Vec2 position, float rotationRadians = 0.0f, Vec2 scale = {1.0f, 1.0f}) {
    SpriteDraw draw;
    draw.transform = engine::WorldTransform{position, rotationRadians, scale};
    return draw;
}

} // namespace

// DEC-036: 32 pixels per meter, y up in the world; the world origin is the screen centre.
TEST(SpriteView, ToScreen_WorldMeters_GivesPixelsWithYDownAroundTheCentre) {
    const ScreenSprite s = toScreen(at(Vec2{2.0f, 1.0f}), image, screen);

    EXPECT_FLOAT_EQ(s.centerPixels.x, 400.0f + 64.0f);
    EXPECT_FLOAT_EQ(s.centerPixels.y, 300.0f - 32.0f);
    EXPECT_FLOAT_EQ(s.sizePixels.x, 32.0f);
    EXPECT_FLOAT_EQ(s.sizePixels.y, 16.0f);
}

// srs.fr.4.1: rotation counter-clockwise in the world is clockwise-negative degrees on screen.
TEST(SpriteView, ToScreen_CounterClockwiseRadians_GivesNegativeDegrees) {
    const ScreenSprite s = toScreen(at(Vec2{}, std::numbers::pi_v<float> / 2.0f), image, screen);

    EXPECT_NEAR(s.rotationDegrees, -90.0f, 1e-4f);
}

// srs.fr.4.1, 4.3: scale sizes the image; a negative scale mirrors it on top of the flips.
TEST(SpriteView, ToScreen_NegativeScale_MirrorsOnTopOfTheFlips) {
    SpriteDraw draw = at(Vec2{}, 0.0f, Vec2{-2.0f, 3.0f});
    draw.flipY = true;

    const ScreenSprite s = toScreen(draw, image, screen);

    EXPECT_FLOAT_EQ(s.sizePixels.x, 64.0f);
    EXPECT_FLOAT_EQ(s.sizePixels.y, 48.0f);
    EXPECT_TRUE(s.flipX);
    EXPECT_TRUE(s.flipY);

    draw.flipX = true; // flip and negative scale cancel out
    EXPECT_FALSE(toScreen(draw, image, screen).flipX);
}
