#pragma once

#include <cstdint>

namespace engine {

// One value of the project's tag list (srs.fr.2.54): its index in that list (DEC-042 item 7).
// A new project's list is Untagged, Obstacle, Player (DEC-042, DEC-98.1); Untagged is the default
// tag (srs.fr.2.81).
enum class TagId : std::uint32_t {};
inline constexpr TagId untaggedTag{0};
// The tag of obstacles, which bug checks rely on. Every project has both tags at these indexes:
// they cannot be deleted (srs.fr.2.81).
inline constexpr TagId obstacleTag{1};

} // namespace engine
