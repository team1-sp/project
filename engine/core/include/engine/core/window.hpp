#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "engine/core/keys.hpp"
#include "engine/core/window_placement.hpp"

namespace engine {

// Size, fullscreen state, title and frame-rate cap of the application window (srs.fr.1.9). A
// standalone game takes the size and the fullscreen state from the project's Rendering settings
// (srs.fr.27.23) once they exist. Pixels are a rendering unit; the simulation works in meters
// (DEC-036).
struct WindowConfig {
    int widthPixels = 800;
    int heightPixels = 450;
    // Fullscreen at widthPixels x heightPixels instead of a window on the desktop.
    bool fullscreen = false;
    std::string title = "Aegis";
    // Render frames per second the window waits for; 0 means no cap. Ignored with vsync on.
    int targetFramesPerSecond = 60;
    // Ask for presentation synchronised with the monitor's refresh rate (srs.fr.4.10). A driver
    // may not provide it; the window then runs at the rate it achieves (srs.fr.4.18).
    bool vsync = false;
    // Pressing Escape asks to close the window, as the close button does. The Editor turns this
    // off: Escape has other uses there (srs.fr.14.3).
    bool escapeClosesWindow = true;
    // The user can change the window's size: the title bar's Maximize button, a double-click on
    // the title bar and dragging the edges work (srs.fr.14.42). Off for a game's window.
    bool resizable = false;
    // The smallest size the user can drag a resizable window to; 0 means no limit.
    int minWidthPixels = 0;
    int minHeightPixels = 0;
    // Where a resizable window opens, in place of widthPixels x heightPixels centred on the
    // primary monitor: the Editor reopens where it was closed (DEC-201.4). The window moves it
    // onto a monitor first (fitOnMonitors), so it never opens out of reach.
    std::optional<WindowPlacement> placement;
};

// What the window looks like at the moment (DEC-201.4). `current` is its rectangle now, also
// while it is maximized or fullscreen.
struct WindowState {
    WindowRect current;
    bool maximized = false;
    bool minimized = false;
    // Borderless fullscreen (srs.fr.14.43). `maximized` then says whether the window returns to
    // the maximized state when fullscreen ends.
    bool fullscreen = false;
};

// The application window of windowed mode (srs.fr.1.7). engine/core knows only this interface;
// the implementation is in engine/rendering-raylib, the one target that may use the graphics
// framework (R-4). An IWindow object is an open window: destroying it closes the window.
// Use it only from the thread that opened it.
//
// The game loop calls the three frame steps in the order of srs.fr.1.1, once per render frame:
// collectInput(), then the ticks, then beginFrame(), the drawing and presentFrame().
class IWindow {
public:
    virtual ~IWindow() = default;

    // True when the user asked to close the window during the last collectInput(). The request
    // is not kept: when the application decides not to close, the next collectInput() clears it.
    [[nodiscard]] virtual bool shouldClose() const = 0;
    // Step 1 of a render frame: collects the keyboard input and window events the operating
    // system has queued since the previous call (srs.fr.1.1, 5.1).
    virtual void collectInput() = 0;
    // The key changes the last collectInput() found, in order: a key that went down or up since
    // the previous call. Key repeat is not a change (srs.fr.5.24). The game loop turns them into
    // input actions with the run's Input Map (srs.fr.5.1).
    [[nodiscard]] virtual std::span<const KeyEvent> keyEvents() const { return {}; }
    // Starts drawing a render frame with a cleared image. Drawing is valid until presentFrame().
    virtual void beginFrame() = 0;
    // Step 4 of a render frame: presents the image, then waits for the frame-rate cap. It
    // collects no input.
    virtual void presentFrame() = 0;
    // Changes the title shown in the window's title bar (srs.fr.14.2).
    virtual void setTitle(const std::string& title) = 0;
    // Switches between borderless fullscreen on the monitor the window is on and the windowed or
    // maximized state the window had before (srs.fr.14.43). Returns false, changing nothing, when
    // the window cannot do it.
    virtual bool toggleBorderlessFullscreen() { return false; }
    // The window's size, position and state now; nullopt when the window cannot tell.
    [[nodiscard]] virtual std::optional<WindowState> state() const { return std::nullopt; }
};

// Opens a window, or returns nullptr when it cannot be created. Application calls it once in
// windowed mode and never in headless mode.
using WindowFactory = std::function<std::unique_ptr<IWindow>(const WindowConfig&)>;

} // namespace engine
