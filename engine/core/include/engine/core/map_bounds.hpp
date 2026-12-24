#pragma once

#include "engine/core/vec2.hpp"

namespace engine {

// The area a scene's map covers, in world units (srs.fr.2.87). The minimum is below the maximum on
// both axes (srs.fr.22.56).
struct MapBounds {
    Vec2 min;
    Vec2 max;

    friend bool operator==(const MapBounds&, const MapBounds&) = default;
};

} // namespace engine
