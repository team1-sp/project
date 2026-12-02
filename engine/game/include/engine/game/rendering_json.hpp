#pragma once

#include "engine/rendering/rendering_settings.hpp"
#include <nlohmann/json.hpp>

namespace engine::game {

// The project's Rendering settings (US-4.2) as the `rendering` member of aegis.project and of a
// built game's game.json (DEC-109.1): {"clearColor": "#RRGGBB", "vsync": true, "targetFps": 60,
// "textureFilter": "Point"}. A missing or invalid value gives its factory default (srs.fr.27.45).
[[nodiscard]] rendering::RenderingSettings renderingFromJson(const nlohmann::json& json);
[[nodiscard]] nlohmann::json renderingToJson(const rendering::RenderingSettings& settings);

} // namespace engine::game
