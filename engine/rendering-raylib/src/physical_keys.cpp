#include "physical_keys.hpp"

// Apart from raylib_window.cpp, because the operating systems' headers and raylib.h use the same
// names.
#define GLFW_INCLUDE_NONE
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#define GLFW_EXPOSE_NATIVE_X11
#endif
#include <GLFW/glfw3.h>
#if defined(__linux__)
#include <array>
#include <cstddef>

#include <GLFW/glfw3native.h>
#endif

namespace engine::rendering_raylib {

bool isPhysicallyDown(int glfwKey) {
    const int scancode = glfwGetKeyScancode(glfwKey);
    if (scancode <= 0) {
        return false; // the keyboard layout has no such key
    }
#if defined(_WIN32)
    // GLFW marks an extended key with bit 8; Windows expects the prefix E0.
    const UINT code = (static_cast<UINT>(scancode) & 0xFFu) | (scancode > 0xFF ? 0xE000u : 0u);
    const UINT virtualKey = MapVirtualKeyW(code, MAPVK_VSC_TO_VK_EX);
    return virtualKey != 0 && (GetAsyncKeyState(static_cast<int>(virtualKey)) & 0x8000) != 0;
#elif defined(__linux__)
    // One bit per X11 key code, which is what GLFW gives as the scancode.
    std::array<char, 32> keys{};
    XQueryKeymap(glfwGetX11Display(), keys.data());
    const auto byte = static_cast<unsigned char>(keys.at(static_cast<std::size_t>(scancode) / 8));
    return ((byte >> (scancode % 8)) & 1) != 0;
#else
    return false;
#endif
}

} // namespace engine::rendering_raylib
