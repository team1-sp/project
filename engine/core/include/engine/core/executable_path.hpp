#pragma once

#include <filesystem>

namespace engine {

// The full path of the running program's executable file, or an empty path when the operating
// system does not tell. The Editor finds the Aegis player next to itself with it, and the player
// finds its game's Data folder (DEC-109.1).
[[nodiscard]] std::filesystem::path currentExecutablePath();

} // namespace engine
