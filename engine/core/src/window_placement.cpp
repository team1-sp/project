#include "engine/core/window_placement.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace engine {

namespace {

// The length of the overlap of [aStart, aStart + aLength) and [bStart, bStart + bLength).
std::int64_t overlap(int aStart, int aLength, int bStart, int bLength) {
    const std::int64_t start = std::max<std::int64_t>(aStart, bStart);
    const std::int64_t end = std::min<std::int64_t>(static_cast<std::int64_t>(aStart) + aLength,
                                                    static_cast<std::int64_t>(bStart) + bLength);
    return std::max<std::int64_t>(0, end - start);
}

std::int64_t overlapArea(const WindowRect& a, const MonitorArea& b) {
    return overlap(a.x, a.width, b.x, b.width) * overlap(a.y, a.height, b.y, b.height);
}

// How much of the window's top edge, where the title bar is, lies on `monitor`.
std::int64_t topEdgeOnMonitor(const WindowRect& window, const MonitorArea& monitor) {
    const bool topInside =
        window.y >= monitor.y &&
        static_cast<std::int64_t>(window.y) < static_cast<std::int64_t>(monitor.y) + monitor.height;
    return topInside ? overlap(window.x, window.width, monitor.x, monitor.width) : 0;
}

} // namespace

WindowRect fitOnMonitors(WindowRect wanted, std::span<const MonitorArea> monitors, int minWidth,
                         int minHeight, int minVisiblePixels) {
    if (monitors.empty()) {
        return wanted;
    }

    std::size_t target = 0;
    std::int64_t bestArea = -1;
    bool reachable = false;
    for (std::size_t i = 0; i < monitors.size(); ++i) {
        const std::int64_t area = overlapArea(wanted, monitors[i]);
        if (area > bestArea) {
            bestArea = area;
            target = i;
        }
        if (topEdgeOnMonitor(wanted, monitors[i]) >= minVisiblePixels) {
            reachable = true;
        }
    }
    if (bestArea <= 0) {
        target = 0;
    }
    const MonitorArea& monitor = monitors[target];

    WindowRect placed = wanted;
    placed.width = std::max(std::min(placed.width, monitor.width), minWidth);
    placed.height = std::max(std::min(placed.height, monitor.height), minHeight);
    if (!reachable) {
        placed.x = monitor.x + (monitor.width - placed.width) / 2;
        placed.y = monitor.y + (monitor.height - placed.height) / 2;
    }
    return placed;
}

} // namespace engine
