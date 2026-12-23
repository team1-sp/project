#include "editor/scene_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace editor {

using engine::Vec2;
using engine::rendering::WorldLine;

namespace {

Vec2 operator+(Vec2 a, Vec2 b) {
    return {a.x + b.x, a.y + b.y};
}

Vec2 operator-(Vec2 a, Vec2 b) {
    return {a.x - b.x, a.y - b.y};
}

// A point of the entity's local shape space to world space: scaled, rotated, then moved.
Vec2 toWorld(const engine::WorldTransform& t, Vec2 local) {
    const float c = std::cos(t.rotationRadians);
    const float s = std::sin(t.rotationRadians);
    return Vec2{t.position.x + local.x * c - local.y * s, t.position.y + local.x * s + local.y * c};
}

Vec2 scaled(Vec2 v, Vec2 scale) {
    return {v.x * scale.x, v.y * scale.y};
}

// Closes the polygon through `points`, already in world space.
void addLoop(std::vector<WorldLine>& lines, const std::vector<Vec2>& points, std::uint32_t rgba) {
    for (std::size_t i = 0; i < points.size(); ++i) {
        lines.push_back(WorldLine{points[i], points[(i + 1) % points.size()], rgba});
    }
}

} // namespace

void SceneViewModel::update(const SceneViewInput& input) {
    const bool leftPressed = input.leftDown && !leftWasDown_;
    const bool middlePressed = input.middleDown && !middleWasDown_;
    leftWasDown_ = input.leftDown;
    middleWasDown_ = input.middleDown;

    if (pan_) {
        const bool held = pan_->button == PanButton::Left ? input.leftDown : input.middleDown;
        if (!held) {
            pan_.reset();
        }
    } else if (input.hovered) {
        if (middlePressed) { // srs.fr.19.2
            pan_ = Pan{PanButton::Middle, input.mousePixels};
        } else if (leftPressed && (input.altDown || input.handTool)) { // srs.fr.19.2, 19.3
            pan_ = Pan{PanButton::Left, input.mousePixels};
        }
    }
    if (pan_) {
        // The world point under the mouse moves with it: x to the right, y up in the world.
        const float scale = engine::rendering::pixelsPerMeter * camera_.zoom();
        const Vec2 moved = input.mousePixels - pan_->lastMouse;
        camera_.setCenter(camera_.center() - Vec2{moved.x / scale, -moved.y / scale});
        pan_->lastMouse = input.mousePixels;
    }

    // srs.fr.19.4: zoom about the cursor, keeping the world point under it in place.
    if (input.hovered && input.wheel != 0.0F) {
        const Vec2 before =
            engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels, view());
        camera_.setZoom(
            std::clamp(camera_.zoom() * std::pow(wheelZoomStep, input.wheel), minZoom, maxZoom));
        const Vec2 after =
            engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels, view());
        camera_.setCenter(camera_.center() + (before - after));
    }

    cursor_.reset();
    if (input.hovered) {
        cursor_ = engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels, view());
    }
}

std::string SceneViewModel::zoomLabel() const {
    return std::to_string(static_cast<int>(std::lround(camera_.zoom() * 100.0F))) + " %";
}

std::string cursorLabel(Vec2 worldMeters) {
    // Rounded first, then 0 added, so a value that rounds to zero shows 0.00, never -0.00.
    const auto shown = [](float v) {
        return std::round(static_cast<double>(v) * 100.0) / 100.0 + 0.0;
    };
    std::array<char, 64> text{};
    (void)std::snprintf(text.data(), text.size(), "X %.2f  Y %.2f", shown(worldMeters.x),
                        shown(worldMeters.y));
    return text.data();
}

std::vector<WorldLine> gridLines(const engine::rendering::ViewTransform& view, Vec2 canvasPixels,
                                 float stepMeters) {
    std::vector<WorldLine> lines;
    if (canvasPixels.x <= 0.0F || canvasPixels.y <= 0.0F || view.zoom <= 0.0F ||
        stepMeters <= 0.0F) {
        return lines;
    }
    // Steps of 1, 2 and 5 times a power of ten, so the lines thin out a little at a time.
    double decade = stepMeters;
    double step = stepMeters;
    for (int i = 0; step * engine::rendering::pixelsPerMeter * view.zoom < minGridSpacingPixels;
         ++i) {
        constexpr std::array<double, 3> factors{2.0, 5.0, 10.0};
        step = decade * factors[static_cast<std::size_t>(i % 3)];
        if (i % 3 == 2) {
            decade *= 10.0;
        }
    }
    const Vec2 half{canvasPixels.x / (2.0F * engine::rendering::pixelsPerMeter * view.zoom),
                    canvasPixels.y / (2.0F * engine::rendering::pixelsPerMeter * view.zoom)};
    const Vec2 lo = view.centerMeters - half;
    const Vec2 hi = view.centerMeters + half;
    // Whole multiples of the step, counted in integers so that the origin line is exact.
    const auto first = [step](float from) {
        return static_cast<long long>(std::ceil(from / step));
    };
    const auto last = [step](float to) { return static_cast<long long>(std::floor(to / step)); };
    for (long long i = first(lo.x); i <= last(hi.x); ++i) {
        const auto x = static_cast<float>(static_cast<double>(i) * step);
        lines.push_back(WorldLine{Vec2{x, lo.y}, Vec2{x, hi.y},
                                  i == 0 ? sceneViewColor::axis : sceneViewColor::grid});
    }
    for (long long i = first(lo.y); i <= last(hi.y); ++i) {
        const auto y = static_cast<float>(static_cast<double>(i) * step);
        lines.push_back(WorldLine{Vec2{lo.x, y}, Vec2{hi.x, y},
                                  i == 0 ? sceneViewColor::axis : sceneViewColor::grid});
    }
    return lines;
}

std::vector<WorldLine> colliderOutlines(const engine::World& world,
                                        const engine::rendering::SceneOrder& sceneOrder,
                                        const EntityFilter& shown) {
    std::vector<WorldLine> lines;
    engine::rendering::forEachInHierarchyOrder(
        world, sceneOrder, [&](const engine::rendering::OrderedEntity& visit) {
            const engine::Entity e = visit.entity;
            if (shown && !shown(world.idOf(e))) {
                return;
            }
            if (!world.isEnabled(e)) {
                return;
            }
            const engine::WorldTransform& t = visit.transform;
            const Vec2 absScale{std::fabs(t.scale.x), std::fabs(t.scale.y)};

            const auto* box = world.tryGet<engine::BoxColliderComponent>(e);
            if (box != nullptr && world.isComponentEnabled<engine::BoxColliderComponent>(e)) {
                const Vec2 centre = scaled(Vec2{box->offsetXMeters, box->offsetYMeters}, t.scale);
                const Vec2 half{box->widthMeters * absScale.x / 2.0F,
                                box->heightMeters * absScale.y / 2.0F};
                addLoop(lines,
                        {toWorld(t, centre + Vec2{-half.x, -half.y}),
                         toWorld(t, centre + Vec2{half.x, -half.y}),
                         toWorld(t, centre + Vec2{half.x, half.y}),
                         toWorld(t, centre + Vec2{-half.x, half.y})},
                        sceneViewColor::collider);
            }

            const auto* circle = world.tryGet<engine::CircleColliderComponent>(e);
            if (circle != nullptr && world.isComponentEnabled<engine::CircleColliderComponent>(e)) {
                constexpr int segments = 32;
                const Vec2 centre =
                    scaled(Vec2{circle->offsetXMeters, circle->offsetYMeters}, t.scale);
                const float radius = circle->radiusMeters * std::max(absScale.x, absScale.y);
                std::vector<Vec2> points;
                points.reserve(segments);
                for (int i = 0; i < segments; ++i) {
                    const float a = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) /
                                    static_cast<float>(segments);
                    points.push_back(
                        toWorld(t, centre + Vec2{radius * std::cos(a), radius * std::sin(a)}));
                }
                addLoop(lines, points, sceneViewColor::collider);
            }

            const auto* polygon = world.tryGet<engine::PolygonColliderComponent>(e);
            if (polygon != nullptr &&
                world.isComponentEnabled<engine::PolygonColliderComponent>(e) &&
                polygon->vertexCount >= 3) {
                const std::array<Vec2, 8> vertices{
                    polygon->vertex0, polygon->vertex1, polygon->vertex2, polygon->vertex3,
                    polygon->vertex4, polygon->vertex5, polygon->vertex6, polygon->vertex7};
                const Vec2 offset{polygon->offsetXMeters, polygon->offsetYMeters};
                const std::size_t count = std::min<std::size_t>(polygon->vertexCount, 8);
                std::vector<Vec2> points;
                points.reserve(count);
                for (std::size_t i = 0; i < count; ++i) {
                    points.push_back(toWorld(t, scaled(offset + vertices[i], t.scale)));
                }
                addLoop(lines, points, sceneViewColor::collider);
            }
        });
    return lines;
}

std::vector<WorldLine> cameraBoundsOutlines(const engine::World& world,
                                            const engine::rendering::SceneOrder& sceneOrder,
                                            const EntityFilter& shown) {
    std::vector<WorldLine> lines;
    engine::rendering::forEachInHierarchyOrder(
        world, sceneOrder, [&](const engine::rendering::OrderedEntity& visit) {
            const engine::Entity e = visit.entity;
            if (shown && !shown(world.idOf(e))) {
                return;
            }
            const auto* camera = world.tryGet<engine::CameraComponent>(e);
            if (camera == nullptr || !camera->hasBounds || !world.isEnabled(e) ||
                !world.isComponentEnabled<engine::CameraComponent>(e)) {
                return;
            }
            const Vec2 lo = camera->boundsMin;
            const Vec2 hi = camera->boundsMax;
            addLoop(lines, {lo, Vec2{hi.x, lo.y}, hi, Vec2{lo.x, hi.y}},
                    sceneViewColor::cameraBounds);
        });
    return lines;
}

} // namespace editor
