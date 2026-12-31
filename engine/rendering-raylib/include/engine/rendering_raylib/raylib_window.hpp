#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/core/fullscreen_switch.hpp"
#include "engine/core/window.hpp"

struct GLFWwindow;

namespace engine::rendering_raylib {

// The application window (PB-011.1). It wraps raylib's InitWindow, WindowShouldClose,
// PollInputEvents, SwapScreenBuffer, SetWindowTitle, the window state functions and CloseWindow;
// nothing else in the engine calls them. raylib
// keeps one global window, so at most one RaylibWindow exists at a time.
class RaylibWindow final : public IWindow {
public:
    // Opens the window. Returns nullptr when a window is already open or raylib cannot create
    // the window and its graphics context. Usable as an engine::WindowFactory.
    [[nodiscard]] static std::unique_ptr<IWindow> open(const WindowConfig& config);

    // Closes the window. Everything loaded through raylib must be unloaded before this.
    ~RaylibWindow() override;

    RaylibWindow(const RaylibWindow&) = delete;
    RaylibWindow& operator=(const RaylibWindow&) = delete;

    // True when, during the last collectInput(), the user clicked the close button or pressed
    // Escape (raylib's exit key, unless WindowConfig::escapeClosesWindow is off). raylib clears
    // the request at the next poll, so a request the application does not confirm is dropped.
    [[nodiscard]] bool shouldClose() const override;
    // Polls the operating system's events. The only input poll of a render frame (DEC-051).
    // Every change of a key the Input Map can bind becomes a key event, in the order the
    // operating system reports them, also when a key goes down and up again within one poll
    // (srs.fr.5.5). Key repeat gives none (srs.fr.5.24). Losing and getting back keyboard focus are
    // events too; the keys already down when it comes back are given as down just before it, so
    // that the game loop knows to ignore them (srs.fr.5.8, 5.9).
    void collectInput() override;
    [[nodiscard]] std::span<const KeyEvent> keyEvents() const override { return keyEvents_; }
    void beginFrame() override;
    // Swaps the buffers, then waits until 1 / targetFramesPerSecond has passed since the
    // previous presentFrame().
    void presentFrame() override;
    void setTitle(const std::string& title) override;
    // raylib's ToggleBorderlessWindowed(), which keeps the window's size and position to return
    // to. A maximized window is restored first and maximized again afterwards, so that it comes
    // back maximized and its normal size is kept (FullscreenSwitch).
    bool toggleBorderlessFullscreen() override;
    [[nodiscard]] std::optional<WindowState> state() const override;

private:
    // Moves the window, opened hidden, to `placement` fitted onto the monitors, shows it and
    // maximizes it when the placement says so (DEC-201.4).
    static void place(const WindowPlacement& placement, int minWidth, int minHeight);

    using KeyCallback = void (*)(GLFWwindow*, int, int, int, int);
    // Called by the GLFW inside raylib for every key change of a poll; passes it on to raylib.
    static void onKey(GLFWwindow* window, int key, int scancode, int action, int mods);

    // Called when the window loses or gets back keyboard focus; passes it on to raylib.
    static void onFocus(GLFWwindow* window, int focused);
    // Gives the up events GLFW leaves out: those of keys already down when focus came back.
    void releaseKeysHeldSinceFocus();

    // Only open() constructs one, after raylib reports that the window is ready.
    explicit RaylibWindow(double targetFrameSeconds);

    // 0 means no frame-rate cap.
    double targetFrameSeconds_;
    // raylib time, in seconds, at the end of the previous presentFrame().
    double lastPresentSeconds_;
    FullscreenSwitch fullscreen_;
    std::vector<KeyEvent> keyEvents_;
    std::vector<Key> heldSinceFocus_; // down when focus came back, and not seen going up yet
    KeyCallback raylibKeyCallback_ = nullptr;
    void (*raylibFocusCallback_)(GLFWwindow*, int) = nullptr;
};

} // namespace engine::rendering_raylib
