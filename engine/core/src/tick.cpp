#include "engine/core/tick.hpp"

namespace engine {

std::string tickNumberText(std::optional<Tick> tick) {
    return tick ? std::to_string(*tick) : std::string(noTickText);
}

} // namespace engine
