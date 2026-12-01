// The Game view's controls and keyboard capture (US-20.1; srs.fr.20.2 to 20.8).
#include <optional>

#include <gtest/gtest.h>

#include "editor/game_view.hpp"
#include "engine/core/keys.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace {

using editor::GameResolution;
using editor::GameViewModel;
using editor::PixelRect;
using editor::PixelSize;

} // namespace

// srs.fr.20.2: Free Aspect is the panel's size; the fixed choices are their own size.
TEST(GameViewModel, RenderSize_FollowsTheResolutionChoice) {
    GameViewModel model;
    EXPECT_EQ(model.resolution(), GameResolution::FreeAspect);
    EXPECT_EQ(model.renderSize({800, 450}), (PixelSize{800, 450}));
    EXPECT_EQ(model.renderSize({0, 0}), (PixelSize{1, 1}));

    model.pickResolution(GameResolution::Hd720);
    EXPECT_EQ(model.renderSize({800, 450}), (PixelSize{1280, 720}));
    model.pickResolution(GameResolution::Hd1080);
    EXPECT_EQ(model.renderSize({800, 450}), (PixelSize{1920, 1080}));
}

// srs.fr.20.3: Custom… accepts 320 to 7 680 by 240 to 4 320 and names the reason otherwise.
TEST(GameViewModel, Custom_AcceptsOnlyTheWindowSizeRange) {
    EXPECT_FALSE(editor::customWidthProblem("320").has_value());
    EXPECT_FALSE(editor::customWidthProblem("7680").has_value());
    EXPECT_EQ(editor::customWidthProblem("319"), "Enter a whole number from 320 to 7 680");
    EXPECT_TRUE(editor::customWidthProblem("7681").has_value());
    EXPECT_TRUE(editor::customWidthProblem("12.5").has_value());
    EXPECT_TRUE(editor::customWidthProblem("").has_value());
    EXPECT_FALSE(editor::customHeightProblem("240").has_value());
    EXPECT_FALSE(editor::customHeightProblem("4320").has_value());
    EXPECT_EQ(editor::customHeightProblem("239"), "Enter a whole number from 240 to 4 320");

    GameViewModel model;
    EXPECT_FALSE(model.applyCustom("640", "100"));
    EXPECT_EQ(model.resolution(), GameResolution::FreeAspect);
    EXPECT_TRUE(model.applyCustom("640", "480"));
    EXPECT_EQ(model.resolution(), GameResolution::Custom);
    EXPECT_EQ(model.renderSize({800, 450}), (PixelSize{640, 480}));
}

// srs.fr.20.2: the image keeps its aspect ratio and is centred with bars on the long side.
TEST(GameViewModel, Letterbox_FitsAndCentresTheImage) {
    EXPECT_EQ(editor::letterbox({1280, 720}, {800, 600}), (PixelRect{0.0F, 75.0F, 800.0F, 450.0F}));
    EXPECT_EQ(editor::letterbox({640, 480}, {1000, 480}),
              (PixelRect{180.0F, 0.0F, 640.0F, 480.0F}));
    EXPECT_EQ(editor::letterbox({0, 0}, {800, 600}), PixelRect{});
}

// srs.fr.20.4: the scale magnifies about the panel's centre; 1× shows the whole image.
TEST(GameViewModel, Scale_MagnifiesAboutThePanelCentre) {
    const PixelRect fitted{0.0F, 75.0F, 800.0F, 450.0F};
    EXPECT_EQ(editor::magnify(fitted, {800, 600}, 1.0F), fitted);
    EXPECT_EQ(editor::magnify(fitted, {800, 600}, 2.0F),
              (PixelRect{-400.0F, -150.0F, 1600.0F, 900.0F}));

    GameViewModel model;
    model.setScale(9.0F);
    EXPECT_EQ(model.scale(), 4.0F);
    model.setScale(0.5F);
    EXPECT_EQ(model.scale(), 1.0F);
}

// srs.fr.20.5, 20.6.
TEST(GameViewModel, MaximizeOnPlayAndMute) {
    GameViewModel model;
    model.setMaximizeOnPlay(true);
    EXPECT_FALSE(model.fillsMainWindow(false));
    EXPECT_TRUE(model.fillsMainWindow(true));

    EXPECT_EQ(model.gameVolume(), 1.0F);
    model.setMuted(true);
    EXPECT_EQ(model.gameVolume(), 0.0F);
    model.setMuted(false);
    EXPECT_EQ(model.gameVolume(), 1.0F);
}

// srs.fr.20.8: a click during Play mode captures the keyboard until Esc; Esc itself does not reach
// the game, and releases still do, so a held action ends.
TEST(GameViewModel, KeyboardCapture_StartsWithAClickInPlayModeAndEndsWithEsc) {
    GameViewModel model;
    const engine::KeyEvent wDown{engine::Key::W, true};
    const engine::KeyEvent wUp{engine::Key::W, false};
    const engine::KeyEvent escDown{engine::Key::Escape, true};

    EXPECT_FALSE(model.acceptKey(wDown));
    EXPECT_TRUE(model.acceptKey(wUp));
    model.clicked(false); // Edit mode: nothing to capture for
    EXPECT_FALSE(model.keyboardCaptured());

    model.clicked(true);
    EXPECT_TRUE(model.keyboardCaptured());
    EXPECT_TRUE(model.acceptKey(wDown));
    EXPECT_FALSE(model.acceptKey(escDown));
    EXPECT_FALSE(model.keyboardCaptured());
    EXPECT_TRUE(model.acceptKey(wUp));
    EXPECT_FALSE(model.acceptKey(wDown));

    model.clicked(true);
    model.playStopped();
    EXPECT_FALSE(model.keyboardCaptured());
}

// srs.fr.20.7: FPS and frame time are averages over half a second.
TEST(GameViewStats, AveragesOverHalfASecond) {
    editor::GameViewStats stats;
    EXPECT_EQ(stats.framesPerSecond(), 0.0);
    stats.frameRendered(0.02);
    EXPECT_DOUBLE_EQ(stats.framesPerSecond(), 50.0);
    for (int i = 0; i < 45; ++i) {
        stats.frameRendered(1.0 / 60.0);
    }
    EXPECT_NEAR(stats.framesPerSecond(), 60.0, 0.01);
    EXPECT_NEAR(stats.frameMilliseconds(), 16.667, 0.01);
}

// srs.fr.20.7, 4.18: the target rate is Target FPS with VSync off, the monitor's rate with VSync
// on and provided, and nothing with Target FPS 0 or VSync not provided.
TEST(GameViewStats, TargetRate_FollowsVSyncAndTargetFps) {
    engine::rendering::RenderingSettings settings;
    settings.vsync = false;
    settings.targetFramesPerSecond = 60;
    EXPECT_EQ(editor::targetFrameRate(settings, false, 144), 60.0);
    settings.targetFramesPerSecond = 0;
    EXPECT_EQ(editor::targetFrameRate(settings, false, 144), std::nullopt);

    settings.vsync = true;
    EXPECT_EQ(editor::targetFrameRate(settings, true, 144), 144.0);
    EXPECT_EQ(editor::targetFrameRate(settings, false, 144), std::nullopt);
    EXPECT_EQ(editor::targetFrameRate(settings, true, 0), std::nullopt);

    EXPECT_TRUE(editor::isBelowTargetRate(50.0, 60.0));
    EXPECT_FALSE(editor::isBelowTargetRate(59.6, 60.0));
    EXPECT_FALSE(editor::isBelowTargetRate(10.0, std::nullopt));
}
