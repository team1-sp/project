#include "engine/physics_box2d/polygon_rule.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <box2d/box2d.h>
#include <box2d/collision.h>
#include <box2d/math_functions.h>

#include "engine/physics/body_desc.hpp"

namespace engine::physics_box2d {

namespace {

// b2ComputeHull() welds vertices closer than this and removes a vertex that is less than half of
// it away from the line through its neighbours (4 and 2 times Box2D's linear slop of 0.005 m).
constexpr float weldDistance = 0.02f;
constexpr float lineDistance = 0.01f;

PolygonCheck refused(std::optional<std::size_t> vertex, std::string problem) {
    return PolygonCheck{{}, vertex, std::move(problem)};
}

bool same(b2Vec2 a, Vec2 b) {
    return a.x == b.x && a.y == b.y;
}

} // namespace

PolygonCheck checkPolygon(std::span<const Vec2> vertices) {
    if (vertices.size() < 3 || vertices.size() > physics::maxPolygonVertices) {
        return refused({}, "a polygon needs 3 to 8 vertices");
    }
    std::array<b2Vec2, physics::maxPolygonVertices> points{};
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        if (!std::isfinite(vertices[i].x) || !std::isfinite(vertices[i].y)) {
            return refused(i, "is not a finite position");
        }
        points.at(i) = b2Vec2{vertices[i].x, vertices[i].y};
        for (std::size_t j = 0; j < i; ++j) {
            if (b2DistanceSquared(points.at(i), points.at(j)) < weldDistance * weldDistance) {
                return refused(i, "is less than 0.02 m from another vertex");
            }
        }
    }
    const b2Hull hull = b2ComputeHull(points.data(), static_cast<int>(vertices.size()));
    if (hull.count == 0) {
        return refused({}, "the vertices lie on one line");
    }
    const std::span<const b2Vec2> kept(hull.points, static_cast<std::size_t>(hull.count));
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        if (std::any_of(kept.begin(), kept.end(),
                        [&](b2Vec2 point) { return same(point, vertices[i]); })) {
            continue;
        }
        // The hull is counter-clockwise, so a point inside it is to the left of every edge.
        float inside = std::numeric_limits<float>::max();
        for (std::size_t k = 0; k < kept.size(); ++k) {
            const b2Vec2 from = kept[k];
            const b2Vec2 edge = b2Normalize(b2Sub(kept[(k + 1) % kept.size()], from));
            inside = std::min(inside, b2Cross(edge, b2Sub(points.at(i), from)));
        }
        return refused(i, inside <= lineDistance ? "lies on a line between its neighbours"
                                                 : "lies inside the polygon of the others");
    }
    PolygonCheck check;
    for (const b2Vec2 point : kept) {
        const auto found = std::find_if(vertices.begin(), vertices.end(),
                                        [point](Vec2 vertex) { return same(point, vertex); });
        check.counterClockwise.push_back(
            static_cast<std::size_t>(std::distance(vertices.begin(), found)));
    }
    std::rotate(check.counterClockwise.begin(),
                std::find(check.counterClockwise.begin(), check.counterClockwise.end(), 0u),
                check.counterClockwise.end());
    return check;
}

} // namespace engine::physics_box2d
