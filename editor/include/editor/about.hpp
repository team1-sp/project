#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "engine/core/version.hpp"

namespace editor {

// A third-party library or font inside the Editor, for the About dialog (srs.fr.34.5).
struct ThirdPartyLicence {
    std::string library; // with its version, where it has one
    std::string licence; // its name, such as "MIT License"
    std::string_view text;
};

// The About dialog's version lines: Aegis with its build configuration, raylib, Box2D, the
// compiler and the operating system, so that a bug report can name the whole setup.
[[nodiscard]] std::vector<std::string> aboutLines(engine::Version aegis, engine::Version raylib,
                                                  engine::Version box2d);

} // namespace editor
