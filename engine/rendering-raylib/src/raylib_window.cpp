#include "engine/rendering_raylib/raylib_window.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <raylib.h>

#include "physical_keys.hpp"
#include <GLFW/glfw3.h>

namespace engine::rendering_raylib {

namespace {

// raylib's key code of each engine::Key, in the order of the enum.
constexpr auto raylibKeys = std::to_array<int>({
    KEY_A,
    KEY_B,
    KEY_C,
    KEY_D,
    KEY_E,
    KEY_F,
    KEY_G,
    KEY_H,
    KEY_I,
    KEY_J,
    KEY_K,
    KEY_L,
    KEY_M,
    KEY_N,
    KEY_O,
    KEY_P,
    KEY_Q,
    KEY_R,
    KEY_S,
    KEY_T,
    KEY_U,
    KEY_V,
    KEY_W,
    KEY_X,
    KEY_Y,
    KEY_Z,
    KEY_ZERO,
    KEY_ONE,
    KEY_TWO,
    KEY_THREE,
    KEY_FOUR,
    KEY_FIVE,
    KEY_SIX,
    KEY_SEVEN,
    KEY_EIGHT,
    KEY_NINE,
    KEY_SPACE,
    KEY_ENTER,
    KEY_TAB,
    KEY_BACKSPACE,
    KEY_ESCAPE,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_LEFT_SHIFT,
    KEY_RIGHT_SHIFT,
    KEY_LEFT_CONTROL,
    KEY_RIGHT_CONTROL,
    KEY_LEFT_ALT,
    KEY_RIGHT_ALT,
});
static_assert(raylibKeys.size() == keyCount, "one entry per engine::Key");

} // namespace

std::unique_ptr<IWindow> RaylibWindow::open(const WindowConfig& config) {
    if (IsWindowReady()) {
        return nullptr;
    }

    // Configuration flags are read by InitWindow only, so they are set right before it.
    if (config.fullscreen) {
        SetConfigFlags(FLAG_FULLSCREEN_MODE);
    }
    if (config.vsync) {
        SetConfigFlags(FLAG_VSYNC_HINT);
    }
    if (config.resizable) {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    }
#if defined(__APPLE__)
    // Without this flag macOS draws the window at its size in points and stretches the image to
    // the pixels of a Retina display, so everything looks blurred. Only macOS needs it: there,
    // window sizes and the mouse stay in points, so saved placements keep their meaning.
    SetConfigFlags(FLAG_WINDOW_HIGHDPI);
#endif
    // A window with a saved placement opens hidden, so it does not flash at the centre of the
    // primary monitor before it moves (DEC-201.4).
    const bool placed = config.placement.has_value() && !config.fullscreen;
    if (placed) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
    }
    const int openWidth = placed ? config.placement->normal.width : config.widthPixels;
    const int openHeight = placed ? config.placement->normal.height : config.heightPixels;
    InitWindow(openWidth, openHeight, config.title.c_str());
    // InitWindow reports a failure only through this flag. CloseWindow must not run for a window
    // that never became ready, so the object is created only after the check.
    if (!IsWindowReady()) {
        return nullptr;
    }
    if (!config.escapeClosesWindow) {
        SetExitKey(KEY_NULL);
    }
    if (config.resizable && (config.minWidthPixels > 0 || config.minHeightPixels > 0)) {
        SetWindowMinSize(config.minWidthPixels, config.minHeightPixels);
    }
    if (placed) {
        place(*config.placement, config.minWidthPixels, config.minHeightPixels);
    }

    // With VSync the swap waits for the monitor, so Target FPS is ignored (srs.fr.4.10).
    const double targetFrameSeconds = !config.vsync && config.targetFramesPerSecond > 0
                                          ? 1.0 / config.targetFramesPerSecond
                                          : 0.0;
    // Not make_unique: the constructor is private.
    return std::unique_ptr<IWindow>(new RaylibWindow(targetFrameSeconds));
}

RaylibWindow::RaylibWindow(double targetFrameSeconds)
    : targetFrameSeconds_(targetFrameSeconds)
    , lastPresentSeconds_(GetTime()) {
    // raylib's window is the current context's; raylib leaves its user pointer free.
    GLFWwindow* window = glfwGetCurrentContext();
    glfwSetWindowUserPointer(window, this);
    raylibKeyCallback_ = glfwSetKeyCallback(window, &RaylibWindow::onKey);
    raylibFocusCallback_ = glfwSetWindowFocusCallback(window, &RaylibWindow::onFocus);
}

void RaylibWindow::onFocus(GLFWwindow* window, int focused) {
    auto& self = *static_cast<RaylibWindow*>(glfwGetWindowUserPointer(window));
    self.heldSinceFocus_.clear();
    if (focused == GLFW_TRUE) {
        for (std::size_t i = 0; i < keyCount; ++i) {
            if (isPhysicallyDown(raylibKeys[i])) {
                self.heldSinceFocus_.push_back(static_cast<Key>(i));
                self.keyEvents_.push_back(KeyEvent{static_cast<Key>(i), true});
            }
        }
        self.keyEvents_.push_back(KeyEvent{Key::A, false, KeyEventKind::FocusReturned});
    } else {
        // GLFW reports every key it knows to be down as going up right after this.
        self.keyEvents_.push_back(KeyEvent{Key::A, false, KeyEventKind::FocusLost});
    }
    if (self.raylibFocusCallback_ != nullptr) {
        self.raylibFocusCallback_(window, focused);
    }
}

void RaylibWindow::releaseKeysHeldSinceFocus() {
    std::erase_if(heldSinceFocus_, [this](Key key) {
        if (isPhysicallyDown(raylibKeys[static_cast<std::size_t>(key)])) {
            return false;
        }
        keyEvents_.push_back(KeyEvent{key, false});
        return true;
    });
}

void RaylibWindow::onKey(GLFWwindow* window, int key, int scancode, int action, int mods) {
    auto& self = *static_cast<RaylibWindow*>(glfwGetWindowUserPointer(window));
    // raylib's key codes are GLFW's.
    const auto* const known = std::find(raylibKeys.begin(), raylibKeys.end(), key);
    if (known != raylibKeys.end() && action != GLFW_REPEAT) {
        self.keyEvents_.push_back(
            KeyEvent{static_cast<Key>(known - raylibKeys.begin()), action == GLFW_PRESS});
    }
    if (self.raylibKeyCallback_ != nullptr) {
        self.raylibKeyCallback_(window, key, scancode, action, mods);
    }
}

RaylibWindow::~RaylibWindow() {
    CloseWindow();
}

bool RaylibWindow::shouldClose() const {
    return WindowShouldClose();
}

void RaylibWindow::setTitle(const std::string& title) {
    SetWindowTitle(title.c_str());
}

bool RaylibWindow::toggleBorderlessFullscreen() {
    const FullscreenSwitchSteps steps = fullscreen_.toggle(IsWindowMaximized());
    // RestoreWindow() and MaximizeWindow() act only on a resizable window; on another one the
    // switch still works, from and back to the window's size.
    if (steps.restoreFirst) {
        RestoreWindow();
    }
    if (steps.switchBorderless) {
        ToggleBorderlessWindowed();
    }
    if (steps.maximizeAfter) {
        MaximizeWindow();
    }
    return true;
}

std::optional<WindowState> RaylibWindow::state() const {
    WindowState state;
    const Vector2 position = GetWindowPosition();
    state.current = WindowRect{static_cast<int>(position.x), static_cast<int>(position.y),
                               GetScreenWidth(), GetScreenHeight()};
    state.fullscreen = fullscreen_.fullscreen();
    state.maximized = state.fullscreen ? fullscreen_.returnsMaximized() : IsWindowMaximized();
    state.minimized = IsWindowMinimized();
    return state;
}

void RaylibWindow::place(const WindowPlacement& placement, int minWidth, int minHeight) {
    std::vector<MonitorArea> monitors;
    const int count = GetMonitorCount();
    for (int i = 0; i < count; ++i) {
        const Vector2 position = GetMonitorPosition(i);
        monitors.push_back(MonitorArea{static_cast<int>(position.x), static_cast<int>(position.y),
                                       GetMonitorWidth(i), GetMonitorHeight(i)});
    }
    const WindowRect rect = fitOnMonitors(placement.normal, monitors, minWidth, minHeight);
    SetWindowSize(rect.width, rect.height);
    SetWindowPosition(rect.x, rect.y);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    // After showing it: the window keeps `rect` as the size the Restore button returns to.
    if (placement.maximized) {
        MaximizeWindow();
    }
}

void RaylibWindow::collectInput() {
    // raylib is built with SUPPORT_CUSTOM_FRAME_CONTROL (DEC-051), so EndDrawing() polls nothing
    // and this is the only place input is collected.
    keyEvents_.clear();
    PollInputEvents(); // calls onKey() and onFocus()
    releaseKeysHeldSinceFocus();
}

void RaylibWindow::beginFrame() {
    BeginDrawing();
    ClearBackground(RAYWHITE);
}

void RaylibWindow::presentFrame() {
    // With custom frame control EndDrawing() only draws what is batched; presenting and the
    // frame-rate cap are done here, as EndDrawing() would do them without it.
    EndDrawing();
    SwapScreenBuffer();

    if (targetFrameSeconds_ > 0.0) {
        const double frameSeconds = GetTime() - lastPresentSeconds_;
        if (frameSeconds < targetFrameSeconds_) {
            WaitTime(targetFrameSeconds_ - frameSeconds);
        }
    }
    lastPresentSeconds_ = GetTime();
}

} // namespace engine::rendering_raylib
