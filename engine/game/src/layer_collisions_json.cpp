#include "engine/game/layer_collisions_json.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::game {

namespace {

bool isLayer(const nlohmann::json& json) {
    return json.is_number_unsigned() && json.get<std::uint64_t>() < physics::layerCount;
}

} // namespace

physics::LayerCollisions layerCollisionsFromJson(const nlohmann::json& json) {
    physics::LayerCollisions matrix = physics::everyLayerCollides();
    if (!json.is_array()) {
        return matrix;
    }
    for (const nlohmann::json& pair : json) {
        if (pair.is_array() && pair.size() == 2 && isLayer(pair[0]) && isLayer(pair[1])) {
            physics::setLayersCollide(matrix, pair[0].get<std::size_t>(),
                                      pair[1].get<std::size_t>(), false);
        }
    }
    return matrix;
}

nlohmann::json layerCollisionsToJson(const physics::LayerCollisions& matrix) {
    nlohmann::json pairs = nlohmann::json::array();
    for (std::size_t a = 0; a < physics::layerCount; ++a) {
        for (std::size_t b = a; b < physics::layerCount; ++b) {
            if (!physics::layersCollide(matrix, a, b)) {
                pairs.push_back(nlohmann::json::array({a, b}));
            }
        }
    }
    return pairs;
}

} // namespace engine::game
