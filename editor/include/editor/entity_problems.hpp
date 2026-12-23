#pragma once

#include <string>
#include <vector>

#include "engine/ecs/entity.hpp"

namespace engine {
class World;
}

namespace editor {

// What is wrong with `e`, one line per problem that starts with the component's name, for the error
// badge in the Hierarchy and the warning at the top of the Inspector (srs.fr.18.14, 18.15):
//   a component whose type is missing (srs.fr.2.22),
//   a component that lacks one it requires (srs.fr.3.34),
//   an Unlockable without a required item.
// Empty when nothing is. A Missing entity reference joins them with US-36.5 (srs.fr.36.75).
[[nodiscard]] std::vector<std::string> entityProblems(const engine::World& world, engine::Entity e);

} // namespace editor
