#include "platform.hpp"

#include <cstdio>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace player {

void openLogConsole() {
#ifdef _WIN32
    if (AllocConsole() != 0) {
        FILE* stream = nullptr;
        (void)freopen_s(&stream, "CONOUT$", "w", stdout);
        (void)freopen_s(&stream, "CONOUT$", "w", stderr);
    }
#endif
}

void reportStartError(const std::string& message) {
    std::fprintf(stderr, "error: %s\n", message.c_str());
#ifdef _WIN32
    (void)MessageBoxA(nullptr, message.c_str(), "The game cannot start", MB_OK | MB_ICONERROR);
#endif
}

} // namespace player
