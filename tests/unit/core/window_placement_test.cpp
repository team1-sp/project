// Window placement tests (US-14.7, DEC-201.4): a restored main window always opens where the user
// can reach it, without a window.
#include <array>
#include <span>

#include <gtest/gtest.h>

#include "engine/core/window_placement.hpp"

namespace {

using engine::MonitorArea;
using engine::WindowRect;

constexpr std::array<MonitorArea, 1> fullHd{MonitorArea{0, 0, 1920, 1080}};
// A second monitor to the left of the primary one.
constexpr std::array<MonitorArea, 2> twoMonitors{MonitorArea{0, 0, 1920, 1080},
                                                 MonitorArea{-2560, 0, 2560, 1440}};

} // namespace

TEST(WindowPlacement, NoMonitorKnown_KeepsTheWantedRectangle) {
    const WindowRect wanted{-5000, -5000, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, std::span<const MonitorArea>{}), wanted);
}

TEST(WindowPlacement, OnAMonitor_StaysWhereItWas) {
    const WindowRect wanted{200, 100, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, fullHd), wanted);
}

TEST(WindowPlacement, PartlyOffTheRightEdge_StaysWhileItsTopEdgeCanBeReached) {
    const WindowRect wanted{1700, 300, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, fullHd), wanted);
}

TEST(WindowPlacement, OnAMonitorThatIsGone_IsCentredOnTheRemainingOne) {
    // Saved on the left monitor, which is unplugged now.
    const WindowRect wanted{-2000, 200, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, fullHd), (WindowRect{320, 180, 1280, 720}));
}

TEST(WindowPlacement, OnTheSecondMonitor_StaysThere) {
    const WindowRect wanted{-2000, 200, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, twoMonitors), wanted);
}

TEST(WindowPlacement, TitleBarAboveTheMonitor_IsCentredOnTheMonitorItOverlapsMost) {
    // Only the bottom of the window is on the left monitor; its title bar is above all monitors.
    const WindowRect wanted{-2400, -600, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, twoMonitors), (WindowRect{-1920, 360, 1280, 720}));
}

TEST(WindowPlacement, LargerThanTheMonitor_ShrinksToItButNotBelowTheMinimum) {
    const std::array<MonitorArea, 1> small{MonitorArea{0, 0, 1366, 768}};

    EXPECT_EQ(engine::fitOnMonitors(WindowRect{0, 0, 2560, 1400}, small),
              (WindowRect{0, 0, 1366, 768}));
    EXPECT_EQ(engine::fitOnMonitors(WindowRect{0, 0, 2560, 1400}, small, 1400, 800),
              (WindowRect{0, 0, 1400, 800}));
}

TEST(WindowPlacement, OnlyASliverOfTheTopEdgeVisible_IsCentred) {
    // 40 px of the top edge on the monitor is less than the 64 px needed to drag it.
    const WindowRect wanted{1880, 100, 1280, 720};

    EXPECT_EQ(engine::fitOnMonitors(wanted, fullHd), (WindowRect{320, 180, 1280, 720}));
}
