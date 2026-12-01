// The project's Rendering settings a render frame uses (US-4.2; srs.fr.4.9 to 4.11, 27.42, 27.45).
#include <gtest/gtest.h>

#include "engine/core/window.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "engine/rendering/sprite_assets.hpp"

namespace {

using engine::rendering::AssetTextureFilter;
using engine::rendering::RenderingSettings;
using engine::rendering::TextureFilter;

} // namespace

// srs.fr.27.45: Clear colour #000000, VSync on, Target FPS 60, Texture filter Point.
TEST(RenderingSettings, Defaults_AreTheFactoryDefaults) {
    const RenderingSettings settings;
    EXPECT_EQ(settings.clearColor, 0x000000FFu);
    EXPECT_TRUE(settings.vsync);
    EXPECT_EQ(settings.targetFramesPerSecond, 60);
    EXPECT_EQ(settings.textureFilter, TextureFilter::Point);
}

// srs.fr.4.10: VSync on asks the window for VSync and ignores Target FPS; VSync off waits for
// Target FPS, where 0 means no limit.
TEST(RenderingSettings, ApplyFrameRate_VsyncOnOrOff_SetsTheWindowsFrameRate) {
    RenderingSettings settings;
    settings.targetFramesPerSecond = 144;
    engine::WindowConfig window;

    applyFrameRate(settings, window);
    EXPECT_TRUE(window.vsync);
    EXPECT_EQ(window.targetFramesPerSecond, 0);

    settings.vsync = false;
    applyFrameRate(settings, window);
    EXPECT_FALSE(window.vsync);
    EXPECT_EQ(window.targetFramesPerSecond, 144);

    settings.targetFramesPerSecond = 0;
    applyFrameRate(settings, window);
    EXPECT_EQ(window.targetFramesPerSecond, 0);
}

// srs.fr.27.42: 0 or 30 to 240.
TEST(RenderingSettings, IsValidTargetFramesPerSecond_AcceptsZeroAnd30To240) {
    EXPECT_TRUE(engine::rendering::isValidTargetFramesPerSecond(0));
    EXPECT_TRUE(engine::rendering::isValidTargetFramesPerSecond(30));
    EXPECT_TRUE(engine::rendering::isValidTargetFramesPerSecond(240));
    EXPECT_FALSE(engine::rendering::isValidTargetFramesPerSecond(29));
    EXPECT_FALSE(engine::rendering::isValidTargetFramesPerSecond(241));
    EXPECT_FALSE(engine::rendering::isValidTargetFramesPerSecond(-1));
}

// srs.fr.4.11: the asset's own filter wins; Project default uses the project's Texture filter.
TEST(RenderingSettings, FilterFor_AssetFilter_WinsOverTheProjectsUnlessProjectDefault) {
    RenderingSettings project;
    project.textureFilter = TextureFilter::Bilinear;
    EXPECT_EQ(filterFor(AssetTextureFilter::ProjectDefault, project), TextureFilter::Bilinear);
    EXPECT_EQ(filterFor(AssetTextureFilter::Point, project), TextureFilter::Point);
    project.textureFilter = TextureFilter::Point;
    EXPECT_EQ(filterFor(AssetTextureFilter::Bilinear, project), TextureFilter::Bilinear);
}

// srs.fr.4.11: a registered sprite keeps its own filter; others are Project default.
TEST(RenderingSettings, MapSpriteAssets_FilterOf_GivesTheRegisteredFilter) {
    engine::rendering::MapSpriteAssets assets;
    const engine::AssetId smooth = assets.add("smooth", "smooth.png", AssetTextureFilter::Bilinear);
    const engine::AssetId plain = assets.add("plain", "plain.png");

    EXPECT_EQ(assets.filterOf(smooth), AssetTextureFilter::Bilinear);
    EXPECT_EQ(assets.filterOf(plain), AssetTextureFilter::ProjectDefault);
    EXPECT_EQ(assets.filterOf(engine::assetIdFromName("unknown")),
              AssetTextureFilter::ProjectDefault);
}
