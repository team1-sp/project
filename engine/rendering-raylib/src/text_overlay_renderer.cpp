#include "engine/rendering_raylib/text_overlay_renderer.hpp"

#include <algorithm>
#include <utility>

#include <raylib.h>

namespace engine::rendering_raylib {

TextOverlayRenderer::TextOverlayRenderer(LineSource lines)
    : lines_(std::move(lines)) {
}

void TextOverlayRenderer::renderFrame() {
    constexpr int margin = 8;
    constexpr int pad = 6;
    constexpr int fontSize = 16;
    constexpr int lineHeight = 20;

    const std::vector<std::string> lines = lines_();
    if (lines.empty()) {
        return;
    }
    int width = 0;
    for (const std::string& line : lines) {
        width = std::max(width, MeasureText(line.c_str(), fontSize));
    }
    const int height = static_cast<int>(lines.size()) * lineHeight;
    DrawRectangle(margin, margin, width + 2 * pad, height + 2 * pad, Color{0, 0, 0, 0xB0});
    int y = margin + pad;
    for (const std::string& line : lines) {
        DrawText(line.c_str(), margin + pad, y, fontSize, Color{0xE0, 0xE0, 0xE0, 0xFF});
        y += lineHeight;
    }
}

} // namespace engine::rendering_raylib
