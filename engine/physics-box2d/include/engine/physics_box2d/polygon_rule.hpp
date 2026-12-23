#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/core/vec2.hpp"

namespace engine::physics_box2d {

// Whether vertices in metres make a polygon collider (srs.fr.22.57): 3 to 8 vertices that form a
// convex polygon in which Box2D keeps every vertex. The physics adapter and the Editor both ask
// this, so what the Inspector accepts is what a run gets. Any order of the vertices is accepted.
struct PolygonCheck {
    // The vertices in counter-clockwise order, starting with the first one given: indexes into the
    // given vertices. Empty when the polygon is refused.
    std::vector<std::size_t> counterClockwise;
    // When refused: the vertex at fault, unless the whole polygon is, and what is wrong with it
    // ("lies inside the polygon of the others").
    std::optional<std::size_t> vertex;
    std::string problem;

    [[nodiscard]] bool accepted() const { return problem.empty(); }
};
[[nodiscard]] PolygonCheck checkPolygon(std::span<const Vec2> verticesMeters);

} // namespace engine::physics_box2d
