#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace engine::game {

// The project's manual system order (srs.fr.25.3) as the `systemOrder` member of aegis.project and
// of a built game's game.json: the names of the systems in that order. An entry that is not a
// text is ignored; a missing or damaged member gives the default order.
[[nodiscard]] std::vector<std::string> systemOrderFromJson(const nlohmann::json& json);

} // namespace engine::game
