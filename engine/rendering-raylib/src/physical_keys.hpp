#pragma once

namespace engine::rendering_raylib {

// True when the operating system says the key with this GLFW key code is down now, whichever
// window it was pressed in. GLFW knows only the keys pressed in its own window, so a key held
// while the window gets focus back looks up to it (srs.fr.5.9). Always false on macOS.
[[nodiscard]] bool isPhysicallyDown(int glfwKey);

} // namespace engine::rendering_raylib
