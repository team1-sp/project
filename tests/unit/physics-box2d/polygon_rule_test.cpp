// Which vertices make a polygon collider (US-22.6; srs.fr.22.57).
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/vec2.hpp"
#include "engine/physics_box2d/polygon_rule.hpp"

namespace {

using engine::Vec2;
using engine::physics_box2d::checkPolygon;
using engine::physics_box2d::PolygonCheck;
using Order = std::vector<std::size_t>;

TEST(PolygonRuleTest, ConvexPolygon_IsAcceptedCounterClockwiseFromTheFirstVertex) {
    EXPECT_EQ(checkPolygon(std::vector<Vec2>{{0, 0}, {1, 0}, {1, 1}, {0, 1}}).counterClockwise,
              (Order{0, 1, 2, 3}));
    EXPECT_EQ(checkPolygon(std::vector<Vec2>{{0, 0}, {0, 1}, {1, 1}, {1, 0}}).counterClockwise,
              (Order{0, 3, 2, 1}));
    // Any order: these cross each other as given.
    EXPECT_EQ(checkPolygon(std::vector<Vec2>{{0, 0}, {1, 1}, {1, 0}, {0, 1}}).counterClockwise,
              (Order{0, 2, 1, 3}));
}

TEST(PolygonRuleTest, EightVertices_AreAcceptedAndNineAreNot) {
    std::vector<Vec2> ring;
    for (int i = 0; i < 8; ++i) {
        const float angle = 0.785398f * static_cast<float>(i);
        ring.push_back(Vec2{std::cos(angle), std::sin(angle)});
    }
    EXPECT_TRUE(checkPolygon(ring).accepted());
    ring.push_back(Vec2{2.0f, 2.0f});
    EXPECT_FALSE(checkPolygon(ring).accepted());
    EXPECT_FALSE(checkPolygon(std::vector<Vec2>{{0, 0}, {1, 0}}).accepted());
}

TEST(PolygonRuleTest, RefusedPolygon_NamesTheVertexAndTheReason) {
    const auto expectRefused = [](const std::vector<Vec2>& vertices, std::size_t vertex,
                                  const char* problem) {
        const PolygonCheck check = checkPolygon(vertices);
        EXPECT_EQ(check.vertex, vertex) << problem;
        EXPECT_EQ(check.problem, problem);
        EXPECT_TRUE(check.counterClockwise.empty());
    };
    expectRefused({{0, 0}, {2, 0}, {2, 2}, {1, 0.5f}}, 3, "lies inside the polygon of the others");
    expectRefused({{0, 0}, {1, 0.005f}, {2, 0}, {2, 2}}, 1,
                  "lies on a line between its neighbours");
    expectRefused({{0, 0}, {2, 0}, {2, 0.015f}, {0, 2}}, 2,
                  "is less than 0.02 m from another vertex");
    expectRefused({{0, 0}, {std::numeric_limits<float>::infinity(), 0}, {2, 2}}, 1,
                  "is not a finite position");
}

TEST(PolygonRuleTest, VerticesOnOneLine_AreRefusedAsAWhole) {
    const PolygonCheck check = checkPolygon(std::vector<Vec2>{{0, 0}, {1, 1}, {2, 2}});
    EXPECT_FALSE(check.accepted());
    EXPECT_FALSE(check.vertex.has_value());
}

} // namespace
