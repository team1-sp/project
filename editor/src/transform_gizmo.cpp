#include "editor/transform_gizmo.hpp"

#include <algorithm>
#include <cmath>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace editor {

using engine::Vec2;
using engine::WorldTransform;

namespace {

bool isSelected(const std::vector<engine::EntityId>& selection, engine::EntityId id) {
    return std::find(selection.begin(), selection.end(), id) != selection.end();
}

bool hasSelectedAncestor(const engine::World& world, engine::Entity e,
                         const std::vector<engine::EntityId>& selection) {
    engine::EntityId parent = world.get<engine::HierarchyComponent>(e).parent;
    while (parent != engine::noEntity) {
        if (isSelected(selection, parent)) {
            return true;
        }
        const std::optional<engine::Entity> up = world.find(parent);
        if (!up) {
            return false;
        }
        parent = world.get<engine::HierarchyComponent>(*up).parent;
    }
    return false;
}

WorldTransform parentTransformOf(const engine::World& world, engine::Entity e) {
    const engine::EntityId parent = world.get<engine::HierarchyComponent>(e).parent;
    if (parent == engine::noEntity) {
        return engine::worldOrigin;
    }
    const std::optional<engine::Entity> p = world.find(parent);
    return p ? engine::rendering::worldTransformOf(world, *p) : engine::worldOrigin;
}

float snapped(float value, float step) {
    return step > 0.0F ? std::round(value / step) * step + 0.0F : value;
}

float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab{b.x - a.x, b.y - a.y};
    const float lengthSquared = ab.x * ab.x + ab.y * ab.y;
    float t = 0.0F;
    if (lengthSquared > 0.0F) {
        t = std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lengthSquared, 0.0F, 1.0F);
    }
    const Vec2 nearest{a.x + ab.x * t, a.y + ab.y * t};
    return std::hypot(p.x - nearest.x, p.y - nearest.y);
}

bool inSquare(Vec2 p, Vec2 centre, float half) {
    return std::fabs(p.x - centre.x) <= half && std::fabs(p.y - centre.y) <= half;
}

} // namespace

bool hasGizmo(TransformTool tool) {
    return tool == TransformTool::Move || tool == TransformTool::Rotate ||
           tool == TransformTool::Scale;
}

std::vector<GizmoTarget> gizmoTargets(const engine::World& world,
                                      const std::vector<engine::EntityId>& selection) {
    std::vector<GizmoTarget> targets;
    for (const engine::EntityId id : selection) {
        const std::optional<engine::Entity> e = world.find(id);
        if (!e) {
            continue;
        }
        const auto* position = world.tryGet<engine::PositionComponent>(*e);
        if (position == nullptr || hasSelectedAncestor(world, *e, selection)) {
            continue;
        }
        const WorldTransform parent = parentTransformOf(world, *e);
        targets.push_back(GizmoTarget{id, parent, engine::compose(parent, *position), *position});
    }
    return targets;
}

std::optional<Vec2> gizmoOriginOf(const engine::World& world,
                                  const std::vector<engine::EntityId>& selection,
                                  GizmoOrigin origin) {
    std::vector<Vec2> positions;
    for (const engine::EntityId id : selection) {
        const std::optional<engine::Entity> e = world.find(id);
        if (e && world.has<engine::PositionComponent>(*e)) {
            positions.push_back(engine::rendering::worldTransformOf(world, *e).position);
        }
    }
    if (positions.empty()) {
        return std::nullopt;
    }
    if (origin == GizmoOrigin::Pivot) {
        return positions.back();
    }
    Vec2 lo = positions.front();
    Vec2 hi = positions.front();
    for (const Vec2 p : positions) {
        lo = Vec2{std::min(lo.x, p.x), std::min(lo.y, p.y)};
        hi = Vec2{std::max(hi.x, p.x), std::max(hi.y, p.y)};
    }
    return Vec2{(lo.x + hi.x) / 2.0F, (lo.y + hi.y) / 2.0F};
}

std::vector<GizmoPose> moveTargets(const std::vector<GizmoTarget>& targets, Vec2 offset,
                                   MoveAxes axes, bool snap, float gridStep) {
    std::vector<GizmoPose> result;
    result.reserve(targets.size());
    for (const GizmoTarget& target : targets) {
        GizmoPose moved = startPose(target);
        if (axes.x) {
            moved.worldPosition.x += offset.x;
            if (snap) {
                moved.worldPosition.x = snapped(moved.worldPosition.x, gridStep);
            }
        }
        if (axes.y) {
            moved.worldPosition.y += offset.y;
            if (snap) {
                moved.worldPosition.y = snapped(moved.worldPosition.y, gridStep);
            }
        }
        result.push_back(moved);
    }
    return result;
}

std::vector<GizmoPose> rotateTargets(const std::vector<GizmoTarget>& targets, Vec2 origin,
                                     float radians, GizmoOrigin mode) {
    std::vector<GizmoPose> result;
    result.reserve(targets.size());
    for (const GizmoTarget& target : targets) {
        GizmoPose turned = startPose(target);
        turned.worldRotationRadians += radians;
        if (mode == GizmoOrigin::Center) {
            const Vec2 arm = engine::rotate(radians, Vec2{target.world.position.x - origin.x,
                                                          target.world.position.y - origin.y});
            turned.worldPosition = Vec2{origin.x + arm.x, origin.y + arm.y};
        }
        result.push_back(turned);
    }
    return result;
}

std::vector<GizmoPose> scaleTargets(const std::vector<GizmoTarget>& targets, Vec2 origin,
                                    Vec2 factor, GizmoOrigin mode) {
    std::vector<GizmoPose> result;
    result.reserve(targets.size());
    for (const GizmoTarget& target : targets) {
        GizmoPose scaled = startPose(target);
        // The entity's own scale (srs.fr.19.10).
        scaled.localScale = Vec2{target.local.scaleX * factor.x, target.local.scaleY * factor.y};
        if (mode == GizmoOrigin::Center) {
            scaled.worldPosition = Vec2{origin.x + (target.world.position.x - origin.x) * factor.x,
                                        origin.y + (target.world.position.y - origin.y) * factor.y};
        }
        result.push_back(scaled);
    }
    return result;
}

GizmoPose startPose(const GizmoTarget& target) {
    return GizmoPose{target.world.position, target.world.rotationRadians,
                     Vec2{target.local.scaleX, target.local.scaleY}};
}

engine::PositionComponent localPositionFor(const GizmoTarget& target, const GizmoPose& pose) {
    return engine::localFromWorld(target.parent, pose.worldPosition, pose.worldRotationRadians,
                                  pose.localScale);
}

std::optional<GizmoHandle> hitGizmo(TransformTool tool, Vec2 originPixels, Vec2 mouse,
                                    float handleScale) {
    const float length = gizmoSize::axisLength * handleScale;
    const float tolerance = gizmoSize::hitTolerance * handleScale;
    const Vec2 xEnd{originPixels.x + length, originPixels.y};
    const Vec2 yEnd{originPixels.x, originPixels.y - length}; // y down on the canvas
    switch (tool) {
    case TransformTool::Move:
        if (inSquare(mouse, originPixels, gizmoSize::centreHalf * handleScale)) {
            return GizmoHandle::MoveFree;
        }
        if (distanceToSegment(mouse, originPixels, xEnd) <= tolerance) {
            return GizmoHandle::MoveX;
        }
        if (distanceToSegment(mouse, originPixels, yEnd) <= tolerance) {
            return GizmoHandle::MoveY;
        }
        return std::nullopt;
    case TransformTool::Rotate: {
        const float fromCentre = std::hypot(mouse.x - originPixels.x, mouse.y - originPixels.y);
        if (std::fabs(fromCentre - gizmoSize::ringRadius * handleScale) <= tolerance) {
            return GizmoHandle::RotateRing;
        }
        return std::nullopt;
    }
    case TransformTool::Scale:
        if (inSquare(mouse, originPixels, gizmoSize::centreHalf * handleScale)) {
            return GizmoHandle::ScaleUniform;
        }
        if (inSquare(mouse, xEnd, gizmoSize::endHalf * handleScale + tolerance / 2.0F) ||
            distanceToSegment(mouse, originPixels, xEnd) <= tolerance) {
            return GizmoHandle::ScaleX;
        }
        if (inSquare(mouse, yEnd, gizmoSize::endHalf * handleScale + tolerance / 2.0F) ||
            distanceToSegment(mouse, originPixels, yEnd) <= tolerance) {
            return GizmoHandle::ScaleY;
        }
        return std::nullopt;
    case TransformTool::Hand:
    case TransformTool::Rect:
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace editor
