#include "engine/core/seed.hpp"

#include <charconv>
#include <system_error>

namespace engine {

std::optional<std::uint32_t> parseSeed(std::string_view text) {
    std::uint32_t seed = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result parsed = std::from_chars(text.data(), end, seed);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != end) {
        return std::nullopt;
    }
    return seed;
}

} // namespace engine
