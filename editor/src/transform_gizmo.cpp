#include "editor/transform_gizmo.hpp"

#include <algorithm>
#include <cmath>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_draw_list.hpp"
#include "engine/rendering/sprite_view.hpp"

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
    if (step <= 0.0F) {
        return value;
    }
    // In double, as a small grid step (srs.fr.19.13) would overflow the quotient in float.
    const double grid = step;
    return static_cast<float>(std::round(static_cast<double>(value) / grid) * grid) + 0.0F;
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

// The Rect handles in rectCorners() order.
constexpr std::array<GizmoHandle, 4> rectHandles{
    GizmoHandle::RectLowerLeft, GizmoHandle::RectLowerRight, GizmoHandle::RectUpperRight,
    GizmoHandle::RectUpperLeft};

// The signs of a Rect corner on the sprite's own axes.
Vec2 cornerSigns(GizmoHandle corner) {
    switch (corner) {
    case GizmoHandle::RectLowerRight:
        return Vec2{1.0F, -1.0F};
    case GizmoHandle::RectUpperRight:
        return Vec2{1.0F, 1.0F};
    case GizmoHandle::RectUpperLeft:
        return Vec2{-1.0F, 1.0F};
    default:
        return Vec2{-1.0F, -1.0F};
    }
}

// The new length of one side of a Rect: `reach` along the side's outward sign, at least
// minScaleFactor of the start length.
float rectSide(float reach, float startLength) {
    return std::max(reach, startLength * gizmoSize::minScaleFactor);
}

float sizeRatio(float now, float start) {
    return start > 0.0F ? now / start : 1.0F;
}

} // namespace

GizmoOrigin toggled(GizmoOrigin origin) {
    return origin == GizmoOrigin::Pivot ? GizmoOrigin::Center : GizmoOrigin::Pivot;
}

GizmoAxes toggled(GizmoAxes axes) {
    return axes == GizmoAxes::Global ? GizmoAxes::Local : GizmoAxes::Global;
}

const char* labelOf(GizmoOrigin origin) {
    return origin == GizmoOrigin::Pivot ? "Pivot" : "Center";
}

const char* labelOf(GizmoAxes axes) {
    return axes == GizmoAxes::Global ? "Global" : "Local";
}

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

float gizmoAxesRadians(const engine::World& world, const std::vector<engine::EntityId>& selection,
                       GizmoAxes axes) {
    if (axes == GizmoAxes::Global) {
        return 0.0F;
    }
    for (auto it = selection.rbegin(); it != selection.rend(); ++it) {
        const std::optional<engine::Entity> e = world.find(*it);
        if (e && world.has<engine::PositionComponent>(*e)) {
            return engine::rendering::worldTransformOf(world, *e).rotationRadians;
        }
    }
    return 0.0F;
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

std::vector<GizmoPose> moveAlongAxis(const std::vector<GizmoTarget>& targets, Vec2 axis,
                                     float distance, bool snap, float gridStep) {
    const float along = snap ? snapped(distance, gridStep) : distance;
    std::vector<GizmoPose> result;
    result.reserve(targets.size());
    for (const GizmoTarget& target : targets) {
        GizmoPose moved = startPose(target);
        moved.worldPosition.x += axis.x * along;
        moved.worldPosition.y += axis.y * along;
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
                                    Vec2 factor, GizmoOrigin mode, float axesRadians) {
    std::vector<GizmoPose> result;
    result.reserve(targets.size());
    for (const GizmoTarget& target : targets) {
        GizmoPose scaled = startPose(target);
        // The entity's own scale (srs.fr.19.10).
        scaled.localScale = Vec2{target.local.scaleX * factor.x, target.local.scaleY * factor.y};
        if (mode == GizmoOrigin::Center) {
            // The arm from the origin, scaled along the gizmo's axes.
            const Vec2 arm = engine::rotate(-axesRadians, Vec2{target.world.position.x - origin.x,
                                                               target.world.position.y - origin.y});
            const Vec2 out = engine::rotate(axesRadians, Vec2{arm.x * factor.x, arm.y * factor.y});
            scaled.worldPosition = Vec2{origin.x + out.x, origin.y + out.y};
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
    // srs.fr.3.44: a drag to nothing stops at the smallest scale.
    return engine::localFromWorld(
        target.parent, pose.worldPosition, pose.worldRotationRadians,
        Vec2{engine::limitedScale(pose.localScale.x), engine::limitedScale(pose.localScale.y)});
}

float rotateHandleRadians(const engine::World& world,
                          const std::vector<engine::EntityId>& selection) {
    return gizmoAxesRadians(world, selection, GizmoAxes::Local);
}

std::optional<GizmoHandle> hitGizmo(TransformTool tool, Vec2 originPixels, Vec2 mouse,
                                    float handleScale, float axesRadians, float handleRadians) {
    const float length = gizmoSize::axisLength * handleScale;
    const float tolerance = gizmoSize::hitTolerance * handleScale;
    // The mouse on the gizmo's own axes: x along its X arrow, y along its Y arrow (up on the
    // screen), from the origin. The canvas has y down.
    const Vec2 offset{mouse.x - originPixels.x, -(mouse.y - originPixels.y)};
    const Vec2 m = engine::rotate(-axesRadians, offset);
    const Vec2 o{0.0F, 0.0F};
    const Vec2 xEnd{length, 0.0F};
    const Vec2 yEnd{0.0F, length};
    switch (tool) {
    case TransformTool::Move:
        if (inSquare(m, o, gizmoSize::centreHalf * handleScale)) {
            return GizmoHandle::MoveFree;
        }
        if (distanceToSegment(m, o, xEnd) <= tolerance) {
            return GizmoHandle::MoveX;
        }
        if (distanceToSegment(m, o, yEnd) <= tolerance) {
            return GizmoHandle::MoveY;
        }
        return std::nullopt;
    case TransformTool::Rotate: {
        // The ring has no axes; the handle sits on it at `handleRadians` (DEC-84.7).
        const float radius = gizmoSize::ringRadius * handleScale;
        const Vec2 knob{radius * std::cos(handleRadians), radius * std::sin(handleRadians)};
        if (std::hypot(offset.x - knob.x, offset.y - knob.y) <=
            gizmoSize::knobRadius * handleScale + tolerance / 2.0F) {
            return GizmoHandle::RotateHandle;
        }
        const float fromCentre = std::hypot(offset.x, offset.y);
        if (std::fabs(fromCentre - radius) <= tolerance) {
            return GizmoHandle::RotateRing;
        }
        return std::nullopt;
    }
    case TransformTool::Scale:
        if (inSquare(m, o, gizmoSize::centreHalf * handleScale)) {
            return GizmoHandle::ScaleUniform;
        }
        if (inSquare(m, xEnd, gizmoSize::endHalf * handleScale + tolerance / 2.0F) ||
            distanceToSegment(m, o, xEnd) <= tolerance) {
            return GizmoHandle::ScaleX;
        }
        if (inSquare(m, yEnd, gizmoSize::endHalf * handleScale + tolerance / 2.0F) ||
            distanceToSegment(m, o, yEnd) <= tolerance) {
            return GizmoHandle::ScaleY;
        }
        return std::nullopt;
    case TransformTool::Hand:
    case TransformTool::Rect:
        return std::nullopt;
    }
    return std::nullopt;
}

std::optional<RectFrame> rectFrameOf(const engine::World& world,
                                     const engine::rendering::SceneOrder& sceneOrder,
                                     const std::vector<engine::EntityId>& selection,
                                     const ImageSizeLookup& imageSize) {
    if (selection.empty()) {
        return std::nullopt;
    }
    const engine::EntityId last = selection.back();
    for (const engine::rendering::SpriteDraw& draw :
         engine::rendering::buildSpriteDrawList(world, sceneOrder)) {
        if (draw.entity != last) {
            continue;
        }
        // Half of spriteCorners()' sides, without its rotation.
        const Vec2 pixels = displayedImagePixels(draw, imageSize);
        const float perMeter = 2.0F * engine::rendering::pixelsPerMeter;
        return RectFrame{last, draw.transform.position, draw.transform.rotationRadians,
                         Vec2{pixels.x * std::fabs(draw.transform.scale.x) / perMeter,
                              pixels.y * std::fabs(draw.transform.scale.y) / perMeter}};
    }
    return std::nullopt;
}

std::array<Vec2, 4> rectCorners(const RectFrame& frame) {
    std::array<Vec2, 4> corners{};
    for (std::size_t i = 0; i < rectHandles.size(); ++i) {
        const Vec2 sign = cornerSigns(rectHandles[i]);
        const Vec2 arm = engine::rotate(frame.rotationRadians,
                                        Vec2{sign.x * frame.halfSize.x, sign.y * frame.halfSize.y});
        corners[i] = Vec2{frame.centre.x + arm.x, frame.centre.y + arm.y};
    }
    return corners;
}

GizmoPose rectResize(const GizmoTarget& target, const RectFrame& frame, GizmoHandle corner,
                     Vec2 pointer) {
    const Vec2 sign = cornerSigns(corner);
    const Vec2 size{2.0F * frame.halfSize.x, 2.0F * frame.halfSize.y};
    // The opposite corner stays put; the pointer is measured from it on the sprite's own axes.
    const Vec2 toOpposite = engine::rotate(
        frame.rotationRadians, Vec2{-sign.x * frame.halfSize.x, -sign.y * frame.halfSize.y});
    const Vec2 opposite{frame.centre.x + toOpposite.x, frame.centre.y + toOpposite.y};
    const Vec2 reach = engine::rotate(-frame.rotationRadians,
                                      Vec2{pointer.x - opposite.x, pointer.y - opposite.y});
    const Vec2 newSize{rectSide(reach.x * sign.x, size.x), rectSide(reach.y * sign.y, size.y)};
    const Vec2 toCentre = engine::rotate(
        frame.rotationRadians, Vec2{sign.x * newSize.x / 2.0F, sign.y * newSize.y / 2.0F});

    GizmoPose pose = startPose(target);
    pose.worldPosition = Vec2{opposite.x + toCentre.x, opposite.y + toCentre.y};
    pose.localScale = Vec2{target.local.scaleX * sizeRatio(newSize.x, size.x),
                           target.local.scaleY * sizeRatio(newSize.y, size.y)};
    return pose;
}

std::optional<GizmoHandle> hitRectCorner(const std::array<Vec2, 4>& cornersPixels, Vec2 mouse,
                                         float handleScale) {
    const float half = (gizmoSize::endHalf + gizmoSize::hitTolerance / 2.0F) * handleScale;
    for (std::size_t i = 0; i < rectHandles.size(); ++i) {
        if (inSquare(mouse, cornersPixels[i], half)) {
            return rectHandles[i];
        }
    }
    return std::nullopt;
}

} // namespace editor
