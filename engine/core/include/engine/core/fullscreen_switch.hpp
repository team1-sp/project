#pragma once

namespace engine {

// The steps the window takes when borderless fullscreen is switched on or off (srs.fr.14.43), in
// this order: restore a maximized window to its normal size, switch borderless fullscreen, and
// maximize the window again.
struct FullscreenSwitchSteps {
    // Leave the maximized state first, so the size the window returns to is its normal size and
    // the operating system does not keep the window marked as maximized while it is fullscreen.
    bool restoreFirst = false;
    // Switch borderless fullscreen on or off; true on every switch.
    bool switchBorderless = true;
    // Maximize the window again after leaving fullscreen, because it was maximized before.
    bool maximizeAfter = false;
};

// Remembers whether the window is in borderless fullscreen and whether it was maximized before,
// so that switching again returns it to the state it had (srs.fr.14.43). It knows no window:
// the window asks it for the steps and carries them out.
class FullscreenSwitch {
public:
    // The steps of one switch. `maximizedNow` says whether the window is maximized at this moment;
    // it matters only when switching fullscreen on.
    [[nodiscard]] FullscreenSwitchSteps toggle(bool maximizedNow);
    // True after a switch to fullscreen until the switch back.
    [[nodiscard]] bool fullscreen() const { return fullscreen_; }
    // While fullscreen: whether the window is maximized again when fullscreen ends.
    [[nodiscard]] bool returnsMaximized() const { return fullscreen_ && wasMaximized_; }

private:
    bool fullscreen_ = false;
    bool wasMaximized_ = false;
};

} // namespace engine
