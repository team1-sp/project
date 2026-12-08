#pragma once

#include <span>

namespace engine {

// Where a window sits on the desktop and how large it is, in the desktop's pixels. x and y are
// the top-left corner of the window's drawing area, as the windowing system reports it.
struct WindowRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    friend bool operator==(const WindowRect&, const WindowRect&) = default;
};

// The state a window opens in: its normal (not maximized) rectangle and whether it is maximized
// on top of that (DEC-201.4).
struct WindowPlacement {
    WindowRect normal;
    bool maximized = false;

    friend bool operator==(const WindowPlacement&, const WindowPlacement&) = default;
};

// A monitor's area on the desktop, in the same pixels as WindowRect.
using MonitorArea = WindowRect;

// Moves and shrinks `wanted` so that the window opens where the user can reach it (DEC-201.4):
// - its size is at most that of the monitor it goes on and at least the minimum size;
// - when less than `minVisiblePixels` of its top edge lies on any monitor (a monitor was unplugged,
//   or the resolution changed), it is centred on the monitor it overlaps most, or the first one.
// With no monitor known it returns `wanted` unchanged.
[[nodiscard]] WindowRect fitOnMonitors(WindowRect wanted, std::span<const MonitorArea> monitors,
                                       int minWidth = 0, int minHeight = 0,
                                       int minVisiblePixels = 64);

} // namespace engine
