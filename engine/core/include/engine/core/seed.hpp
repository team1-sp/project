#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace engine {

// srs.fr.7.32: a run's seed is a whole number from 0 to 2^32 - 1.
inline constexpr std::uint32_t largestSeed = std::numeric_limits<std::uint32_t>::max();

// The seed written in `text`, or nothing when it is not one: only decimal digits are accepted, so
// no sign, space, separator or fraction. The command line and the Editor's Seed fields share this.
[[nodiscard]] std::optional<std::uint32_t> parseSeed(std::string_view text);

} // namespace engine
