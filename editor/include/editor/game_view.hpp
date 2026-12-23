#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "engine/core/keys.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace editor {

// A size in whole pixels.
struct PixelSize {
    int width = 0;
    int height = 0;

    friend bool operator==(const PixelSize&, const PixelSize&) = default;
};

// A rectangle in the panel's pixels: x to the right, y down, from the panel's top-left corner.
struct PixelRect {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    friend bool operator==(const PixelRect&, const PixelRect&) = default;
};

// The choices of Resolution ▾ (srs.fr.20.2, 20.3).
enum class GameResolution { FreeAspect, Hd720, Hd1080, Custom };

// The Resolution ▾ label of `resolution`: "Free Aspect", "1280×720", "1920×1080", "Custom…".
[[nodiscard]] const char* gameResolutionLabel(GameResolution resolution);

// srs.fr.20.3, srs.fr.22.58: the reason a Custom… width or height is refused, or nothing when it
// is accepted. Width: a whole number from 320 to 7 680; height: from 240 to 4 320.
[[nodiscard]] std::optional<std::string> customWidthProblem(std::string_view text);
[[nodiscard]] std::optional<std::string> customHeightProblem(std::string_view text);

// srs.fr.20.2: the largest rectangle with the aspect ratio of `image` that fits in `panel`,
// centred in it (letterbox or pillarbox). Empty when either size is empty.
[[nodiscard]] PixelRect letterbox(PixelSize image, PixelSize panel);

// srs.fr.20.4: `fitted` magnified by `scale` about the centre of `panel`; the caller clips what
// leaves the panel. 1 returns `fitted` unchanged.
[[nodiscard]] PixelRect magnify(const PixelRect& fitted, PixelSize panel, float scale);

// The render frame statistics of the Stats overlay (srs.fr.20.7). The Editor reports each render
// frame's length; the FPS and the frame time are averages over the last half second, so the
// numbers stay readable.
class GameViewStats {
public:
    // Adds one render frame that took `seconds`.
    void frameRendered(double seconds);

    // Render frames per second over the last half second; 0 before the first frame.
    [[nodiscard]] double framesPerSecond() const { return framesPerSecond_; }
    // Average render frame time, in milliseconds, over the same frames.
    [[nodiscard]] double frameMilliseconds() const { return frameMilliseconds_; }

private:
    static constexpr double window = 0.5;
    double windowSeconds_ = 0.0;
    int windowFrames_ = 0;
    double framesPerSecond_ = 0.0;
    double frameMilliseconds_ = 0.0;
};

// srs.fr.20.7: the render frame rate below which the FPS is shown in red, or nothing when there is
// no target. With VSync off it is Target FPS, unless that is 0. With VSync on it is the refresh
// rate of the monitor showing the Game view, when the driver provides VSync and the rate is known
// (above 0); when VSync is requested but not provided there is no target (srs.fr.4.18).
[[nodiscard]] std::optional<double>
targetFrameRate(const engine::rendering::RenderingSettings& settings, bool vsyncProvided,
                int monitorRefreshHertz);

// True when the FPS is shown in red: below the target rate, when there is one. The FPS is
// rounded to a whole number first, as the overlay shows it, so 59.6 against 60 is not red.
[[nodiscard]] bool isBelowTargetRate(double framesPerSecond, std::optional<double> target);

// The Game view's controls and keyboard capture (US-20.1, srs.fr.20.2 to 20.8), without a window:
// the panel draws them with Dear ImGui and the game loop asks acceptKey() for every key change.
class GameViewModel {
public:
    static constexpr float minScale = 1.0F;
    static constexpr float maxScale = 4.0F;

    [[nodiscard]] GameResolution resolution() const { return resolution_; }
    // Picks Free Aspect, 1280×720 or 1920×1080 (srs.fr.20.2). Custom sizes go through
    // applyCustom().
    void pickResolution(GameResolution resolution);
    // srs.fr.20.3: uses `width` × `height` as the Custom size when both are accepted (see
    // customWidthProblem and customHeightProblem) and returns true; otherwise changes nothing.
    bool applyCustom(std::string_view width, std::string_view height);
    // The last accepted Custom size; 1280×720 until one is accepted.
    [[nodiscard]] PixelSize customSize() const { return custom_; }

    // srs.fr.20.2, 20.3: the size the game is rendered at in a panel of `panel` physical pixels.
    // Free Aspect is the panel's size, at least 1×1.
    [[nodiscard]] PixelSize renderSize(PixelSize panel) const;

    // srs.fr.20.4: 1× to 4×.
    [[nodiscard]] float scale() const { return scale_; }
    void setScale(float scale);

    // srs.fr.20.5.
    [[nodiscard]] bool maximizeOnPlay() const { return maximizeOnPlay_; }
    void setMaximizeOnPlay(bool on) { maximizeOnPlay_ = on; }
    // True when the Game view fills the main window now: Maximize on Play is on and Play mode is.
    [[nodiscard]] bool fillsMainWindow(bool playing) const { return maximizeOnPlay_ && playing; }

    // srs.fr.20.6: the game's audio volume factor: 0 while muted, otherwise 1. Mute changes only
    // the volume; nothing stops playing. The audio system (EP-35's sounds) multiplies by it.
    [[nodiscard]] bool muted() const { return muted_; }
    void setMuted(bool on) { muted_ = on; }
    [[nodiscard]] float gameVolume() const { return muted_ ? 0.0F : 1.0F; }

    // srs.fr.20.7.
    [[nodiscard]] bool statsShown() const { return stats_; }
    void setStatsShown(bool on) { stats_ = on; }

    // srs.fr.20.8: a click inside the Game view during Play mode gives the keyboard to the game.
    void clicked(bool playing);
    // Play mode stopped: the keyboard returns to the Editor.
    void playStopped() { captured_ = false; }
    [[nodiscard]] bool keyboardCaptured() const { return captured_; }
    // Asked for every key change before the game sees it (engine::ApplicationConfig::acceptKey).
    // While the keyboard is captured, every change goes to the game except Esc going down, which
    // ends the capture. While it is not, presses are kept from the game and releases still reach
    // it, so an action held when the capture ended is released.
    [[nodiscard]] bool acceptKey(const engine::KeyEvent& event);

private:
    GameResolution resolution_ = GameResolution::FreeAspect;
    PixelSize custom_{1280, 720};
    float scale_ = minScale;
    bool maximizeOnPlay_ = false;
    bool muted_ = false;
    bool stats_ = false;
    bool captured_ = false;
};

} // namespace editor
