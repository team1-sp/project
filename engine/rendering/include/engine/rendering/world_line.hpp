#pragma once

#include <cstdint>

#include "engine/core/vec2.hpp"

namespace engine::rendering {

// A straight line between two world points, in meters, that a view draws as a helper: the Editor's
// Scene view draws its grid, collider outlines and camera bounds with them (srs.fr.19.1). The
// colour is RGBA with red in the highest byte, like SpriteComponent::tint.
struct WorldLine {
    Vec2 fromMeters{};
    Vec2 toMeters{};
    std::uint32_t rgba = 0xFFFFFFFFu;

    friend bool operator==(const WorldLine&, const WorldLine&) = default;
};

} // namespace engine::rendering
