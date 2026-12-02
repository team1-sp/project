#pragma once

#include <string>

namespace player {

// On Windows the player has no console window (DEC-109.1); a development build opens one for its
// log output (srs.fr.28.5). Elsewhere it does nothing, as the log goes to the terminal.
void openLogConsole();

// Tells the player's user why the game cannot start: a message box on Windows, where there is no
// console, and the standard error output elsewhere.
void reportStartError(const std::string& message);

} // namespace player
