#include "editor/about.hpp"

namespace editor {

namespace {

// "3.1.1", and "6.2" for a library that writes its versions that way.
std::string libraryVersion(engine::Version version) {
    std::string text = std::to_string(version.major) + "." + std::to_string(version.minor);
    if (version.patch != 0) {
        text += "." + std::to_string(version.patch);
    }
    return text;
}

std::string compiler() {
#if defined(__clang__)
    return "Clang " + std::to_string(__clang_major__) + "." + std::to_string(__clang_minor__);
#elif defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_VER / 100) + "." + std::to_string(_MSC_VER % 100);
#elif defined(__GNUC__)
    return "GCC " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#else
    return "unknown";
#endif
}

const char* operatingSystem() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

const char* processor() {
#if defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    return "x64";
#else
    return "unknown processor";
#endif
}

} // namespace

std::vector<std::string> aboutLines(engine::Version aegis, engine::Version raylib,
                                    engine::Version box2d) {
#ifdef NDEBUG
    const char* const configuration = "Release";
#else
    const char* const configuration = "Debug";
#endif
    return {
        "Aegis " + std::to_string(aegis.major) + "." + std::to_string(aegis.minor) + "." +
            std::to_string(aegis.patch) + " (" + configuration + ")",
        "raylib " + libraryVersion(raylib),
        "Box2D " + libraryVersion(box2d),
        "Compiler " + compiler() + ", C++20",
        std::string("OS ") + operatingSystem() + " " + processor(),
    };
}

} // namespace editor
