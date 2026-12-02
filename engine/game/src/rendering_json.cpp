#include "engine/game/rendering_json.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace engine::game {

namespace {

// "#RRGGBB" or "#RRGGBBAA" as RGBA with red in the highest byte; nothing for any other text.
std::optional<std::uint32_t> colorFromHex(const std::string& text) {
    if ((text.size() != 7 && text.size() != 9) || text[0] != '#') {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (std::size_t i = 1; i < text.size(); ++i) {
        const char c = text[i];
        std::uint32_t digit = 0;
        if (c >= '0' && c <= '9') {
            digit = static_cast<std::uint32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = static_cast<std::uint32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            digit = static_cast<std::uint32_t>(c - 'A' + 10);
        } else {
            return std::nullopt;
        }
        value = value * 16 + digit;
    }
    return text.size() == 7 ? (value << 8) | 0xFFu : value;
}

std::string hexFromColor(std::uint32_t rgba) {
    std::array<char, 10> text{};
    (void)std::snprintf(text.data(), text.size(), "#%08X", static_cast<unsigned int>(rgba));
    std::string hex(text.data());
    // Opaque colours are written as #RRGGBB.
    return (rgba & 0xFFu) == 0xFFu ? hex.substr(0, 7) : hex;
}

} // namespace

rendering::RenderingSettings renderingFromJson(const nlohmann::json& json) {
    rendering::RenderingSettings settings;
    if (!json.is_object()) {
        return settings;
    }
    if (const auto it = json.find("clearColor"); it != json.end() && it->is_string()) {
        if (const std::optional<std::uint32_t> color = colorFromHex(it->get<std::string>())) {
            settings.clearColor = *color;
        }
    }
    if (const auto it = json.find("vsync"); it != json.end() && it->is_boolean()) {
        settings.vsync = it->get<bool>();
    }
    if (const auto it = json.find("targetFps"); it != json.end() && it->is_number_integer()) {
        const std::int64_t fps = it->get<std::int64_t>();
        if (fps >= 0 && fps <= 240 &&
            rendering::isValidTargetFramesPerSecond(static_cast<int>(fps))) {
            settings.targetFramesPerSecond = static_cast<int>(fps);
        }
    }
    if (const auto it = json.find("textureFilter"); it != json.end() && it->is_string()) {
        if (const auto filter = rendering::textureFilterFromName(it->get<std::string>())) {
            settings.textureFilter = *filter;
        }
    }
    return settings;
}

nlohmann::json renderingToJson(const rendering::RenderingSettings& settings) {
    return nlohmann::json{
        {"clearColor", hexFromColor(settings.clearColor)},
        {"vsync", settings.vsync},
        {"targetFps", settings.targetFramesPerSecond},
        {"textureFilter", rendering::textureFilterName(settings.textureFilter)},
    };
}

} // namespace engine::game
