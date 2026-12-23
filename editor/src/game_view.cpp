#include "editor/game_view.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <system_error>

namespace editor {

namespace {

constexpr int minCustomWidth = 320;
constexpr int maxCustomWidth = 7680;
constexpr int minCustomHeight = 240;
constexpr int maxCustomHeight = 4320;

// The value of `text` when it is a whole number from `low` to `high` (spaces around it allowed).
std::optional<int> wholeNumberIn(std::string_view text, int low, int high) {
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ') {
        text.remove_suffix(1);
    }
    int value = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result parsed = std::from_chars(text.data(), end, value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != end || value < low ||
        value > high) {
        return std::nullopt;
    }
    return value;
}

} // namespace

const char* gameResolutionLabel(GameResolution resolution) {
    switch (resolution) {
    case GameResolution::FreeAspect:
        return "Free Aspect";
    case GameResolution::Hd720:
        return "1280\xC3\x97"
               "720";
    case GameResolution::Hd1080:
        return "1920\xC3\x97"
               "1080";
    case GameResolution::Custom:
        return "Custom\xE2\x80\xA6";
    }
    return "";
}

std::optional<std::string> customWidthProblem(std::string_view text) {
    if (wholeNumberIn(text, minCustomWidth, maxCustomWidth)) {
        return std::nullopt;
    }
    return "Enter a whole number from 320 to 7 680";
}

std::optional<std::string> customHeightProblem(std::string_view text) {
    if (wholeNumberIn(text, minCustomHeight, maxCustomHeight)) {
        return std::nullopt;
    }
    return "Enter a whole number from 240 to 4 320";
}

PixelRect letterbox(PixelSize image, PixelSize panel) {
    if (image.width <= 0 || image.height <= 0 || panel.width <= 0 || panel.height <= 0) {
        return {};
    }
    const float fit = std::min(static_cast<float>(panel.width) / static_cast<float>(image.width),
                               static_cast<float>(panel.height) / static_cast<float>(image.height));
    const float width = static_cast<float>(image.width) * fit;
    const float height = static_cast<float>(image.height) * fit;
    return PixelRect{(static_cast<float>(panel.width) - width) / 2.0F,
                     (static_cast<float>(panel.height) - height) / 2.0F, width, height};
}

PixelRect magnify(const PixelRect& fitted, PixelSize panel, float scale) {
    const float centreX = static_cast<float>(panel.width) / 2.0F;
    const float centreY = static_cast<float>(panel.height) / 2.0F;
    return PixelRect{centreX + (fitted.x - centreX) * scale, centreY + (fitted.y - centreY) * scale,
                     fitted.width * scale, fitted.height * scale};
}

void GameViewStats::frameRendered(double seconds) {
    if (seconds <= 0.0) {
        return;
    }
    windowSeconds_ += seconds;
    ++windowFrames_;
    // The first frame gives a value at once; then the numbers change every half second.
    if (windowSeconds_ >= window || framesPerSecond_ == 0.0) {
        framesPerSecond_ = static_cast<double>(windowFrames_) / windowSeconds_;
        frameMilliseconds_ = windowSeconds_ * 1000.0 / static_cast<double>(windowFrames_);
        windowSeconds_ = 0.0;
        windowFrames_ = 0;
    }
}

std::optional<double> targetFrameRate(const engine::rendering::RenderingSettings& settings,
                                      bool vsyncProvided, int monitorRefreshHertz) {
    if (settings.vsync) {
        if (vsyncProvided && monitorRefreshHertz > 0) {
            return static_cast<double>(monitorRefreshHertz);
        }
        return std::nullopt; // srs.fr.4.18: no rate is guaranteed
    }
    if (settings.targetFramesPerSecond > 0) {
        return static_cast<double>(settings.targetFramesPerSecond);
    }
    return std::nullopt; // Target FPS 0: no limit, so no target
}

bool isBelowTargetRate(double framesPerSecond, std::optional<double> target) {
    return target.has_value() && std::round(framesPerSecond) < *target;
}

void GameViewModel::pickResolution(GameResolution resolution) {
    if (resolution != GameResolution::Custom) {
        resolution_ = resolution;
    }
}

bool GameViewModel::applyCustom(std::string_view width, std::string_view height) {
    const std::optional<int> w = wholeNumberIn(width, minCustomWidth, maxCustomWidth);
    const std::optional<int> h = wholeNumberIn(height, minCustomHeight, maxCustomHeight);
    if (!w || !h) {
        return false;
    }
    custom_ = PixelSize{*w, *h};
    resolution_ = GameResolution::Custom;
    return true;
}

PixelSize GameViewModel::renderSize(PixelSize panel) const {
    switch (resolution_) {
    case GameResolution::FreeAspect:
        return PixelSize{std::max(panel.width, 1), std::max(panel.height, 1)};
    case GameResolution::Hd720:
        return PixelSize{1280, 720};
    case GameResolution::Hd1080:
        return PixelSize{1920, 1080};
    case GameResolution::Custom:
        return custom_;
    }
    return custom_;
}

void GameViewModel::setScale(float scale) {
    scale_ = std::clamp(scale, minScale, maxScale);
}

void GameViewModel::clicked(bool playing) {
    if (playing) {
        captured_ = true;
    }
}

bool GameViewModel::acceptKey(const engine::KeyEvent& event) {
    if (!captured_) {
        return !event.down;
    }
    if (event.key == engine::Key::Escape && event.down) {
        captured_ = false; // srs.fr.20.8: Esc gives the keyboard back to the Editor
        return false;
    }
    return true;
}

} // namespace editor
