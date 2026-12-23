#include "engine/game/system_order_json.hpp"

namespace engine::game {

std::vector<std::string> systemOrderFromJson(const nlohmann::json& json) {
    std::vector<std::string> names;
    if (json.is_array()) {
        for (const nlohmann::json& name : json) {
            if (name.is_string()) {
                names.push_back(name.get<std::string>());
            }
        }
    }
    return names;
}

} // namespace engine::game
