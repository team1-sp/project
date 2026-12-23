// Borderless fullscreen switch tests (US-14.7, srs.fr.14.43): the steps that return the main
// window to the state it had before fullscreen, without a window.
#include <gtest/gtest.h>

#include "engine/core/fullscreen_switch.hpp"

TEST(FullscreenSwitch, StartsWindowed) {
    const engine::FullscreenSwitch fullscreen;

    EXPECT_FALSE(fullscreen.fullscreen());
}

TEST(FullscreenSwitch, FromWindowed_SwitchesOnAndBackWithoutMaximizing) {
    engine::FullscreenSwitch fullscreen;

    const engine::FullscreenSwitchSteps on = fullscreen.toggle(false);
    EXPECT_FALSE(on.restoreFirst);
    EXPECT_TRUE(on.switchBorderless);
    EXPECT_FALSE(on.maximizeAfter);
    EXPECT_TRUE(fullscreen.fullscreen());

    const engine::FullscreenSwitchSteps off = fullscreen.toggle(false);
    EXPECT_FALSE(off.restoreFirst);
    EXPECT_TRUE(off.switchBorderless);
    EXPECT_FALSE(off.maximizeAfter);
    EXPECT_FALSE(fullscreen.fullscreen());
}

TEST(FullscreenSwitch, FromMaximized_RestoresFirstAndMaximizesAgainAfterwards) {
    engine::FullscreenSwitch fullscreen;

    const engine::FullscreenSwitchSteps on = fullscreen.toggle(true);
    EXPECT_TRUE(on.restoreFirst);
    EXPECT_TRUE(on.switchBorderless);
    EXPECT_FALSE(on.maximizeAfter);

    // A borderless fullscreen window may report itself maximized; the state before counts.
    const engine::FullscreenSwitchSteps off = fullscreen.toggle(false);
    EXPECT_FALSE(off.restoreFirst);
    EXPECT_TRUE(off.switchBorderless);
    EXPECT_TRUE(off.maximizeAfter);
    EXPECT_FALSE(fullscreen.fullscreen());
}

TEST(FullscreenSwitch, MaximizedStateIsForgottenAfterSwitchingBack) {
    engine::FullscreenSwitch fullscreen;
    (void)fullscreen.toggle(true);
    (void)fullscreen.toggle(false);

    // The user restored the window in between; the next round trip ends windowed.
    (void)fullscreen.toggle(false);
    const engine::FullscreenSwitchSteps off = fullscreen.toggle(false);

    EXPECT_FALSE(off.maximizeAfter);
}

TEST(FullscreenSwitch, InFullscreen_MaximizedNowDoesNotChangeTheWayBack) {
    engine::FullscreenSwitch fullscreen;
    (void)fullscreen.toggle(false);

    const engine::FullscreenSwitchSteps off = fullscreen.toggle(true);

    EXPECT_FALSE(off.restoreFirst);
    EXPECT_FALSE(off.maximizeAfter);
}

// DEC-201.4: while fullscreen, the state it returns to is what the Editor saves.
TEST(FullscreenSwitch, ReturnsMaximized_OnlyWhileFullscreenFromMaximized) {
    engine::FullscreenSwitch fullscreen;
    EXPECT_FALSE(fullscreen.returnsMaximized());

    (void)fullscreen.toggle(true);
    EXPECT_TRUE(fullscreen.returnsMaximized());

    (void)fullscreen.toggle(false);
    EXPECT_FALSE(fullscreen.returnsMaximized());
}
