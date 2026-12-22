#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace engine {

// A simulation tick number, or a number of ticks (srs.fr.1.5, 1.19). Tick numbers start at 0:
// a run that has executed N ticks completed ticks 0 to N - 1. Name a variable for what it holds:
// `tick` or `...Tick` for a tick number, `ticks...` for a count, and turn a count into a tick
// number only with lastTickNumber().
using Tick = std::uint64_t;

// The simulation advances only in ticks of exactly 1/60 s of simulated time (srs.fr.1.2, R-5).
inline constexpr int ticksPerSecond = 60;
inline constexpr double fixedDeltaSeconds = 1.0 / ticksPerSecond;

// Simulated time of a run that has executed `ticksExecuted` ticks (srs.fr.1.6).
[[nodiscard]] constexpr double simulatedSeconds(Tick ticksExecuted) {
    return static_cast<double>(ticksExecuted) / ticksPerSecond;
}

// The number of the last tick a run completed, from the ticks it executed (srs.fr.1.19): N - 1
// after N ticks, and nothing for a run that ended before tick 0 completed (srs.fr.1.20).
[[nodiscard]] constexpr std::optional<Tick> lastTickNumber(Tick ticksExecuted) {
    if (ticksExecuted == 0) {
        return std::nullopt;
    }
    return ticksExecuted - 1;
}

// What stands for a tick number that does not exist (srs.fr.1.20): "—", in UTF-8.
inline constexpr const char* noTickText = "\xE2\x80\x94";

// A tick number as reports and logs write it: its digits, or noTickText when there is none.
[[nodiscard]] std::string tickNumberText(std::optional<Tick> tick);

} // namespace engine
