#include "editor/scene_edit_controller.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

#include "editor/entity_navigation.hpp"
#include "editor/inspector.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_draw_list.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace editor {

using engine::Vec2;

namespace {

// The world angle, counter-clockwise with y up, of `mouse` seen from `origin` on the canvas.
float angleOf(Vec2 origin, Vec2 mouse) {
    return std::atan2(-(mouse.y - origin.y), mouse.x - origin.x);
}

// `a` moved by whole turns into (-pi, pi].
float wrapped(float a) {
    constexpr float pi = std::numbers::pi_v<float>;
    while (a > pi) {
        a -= 2.0F * pi;
    }
    while (a <= -pi) {
        a += 2.0F * pi;
    }
    return a;
}

std::string_view actionOf(TransformTool tool) {
    switch (tool) {
    case TransformTool::Rotate:
        return "Rotate";
    case TransformTool::Scale:
        return "Scale";
    case TransformTool::Hand:
    case TransformTool::Move:
    case TransformTool::Rect:
        break;
    }
    return "Move";
}

void writePoses(engine::World& world, const std::vector<GizmoTarget>& targets,
                const std::vector<GizmoPose>& poses) {
    for (std::size_t i = 0; i < targets.size() && i < poses.size(); ++i) {
        const std::optional<engine::Entity> e = world.find(targets[i].id);
        if (e && world.has<engine::PositionComponent>(*e)) {
            world.get<engine::PositionComponent>(*e) = localPositionFor(targets[i], poses[i]);
        }
    }
}

bool samePosition(const engine::PositionComponent& a, const engine::PositionComponent& b) {
    return a.xMeters == b.xMeters && a.yMeters == b.yMeters &&
           a.rotationRadians == b.rotationRadians && a.scaleX == b.scaleX && a.scaleY == b.scaleY;
}

void restoreStarts(engine::World& world, const std::vector<GizmoTarget>& targets) {
    for (const GizmoTarget& target : targets) {
        const std::optional<engine::Entity> e = world.find(target.id);
        if (e && world.has<engine::PositionComponent>(*e)) {
            world.get<engine::PositionComponent>(*e) = target.local;
        }
    }
}

} // namespace

void SceneEditController::update(const SceneEditInput& input,
                                 const engine::rendering::ViewTransform& view,
                                 SceneEditContext& context) {
    const bool pressed = input.leftDown && !leftWasDown_;
    leftWasDown_ = input.leftDown;

    if (auto* drag = std::get_if<Drag>(&state_)) {
        if (input.leftDown) {
            follow(*drag, input, view, context);
        } else {
            finish(*drag, context);
            state_ = Idle{};
        }
    } else if (auto* box = std::get_if<Box>(&state_)) {
        if (input.leftDown) {
            box->to = input.mousePixels;
        } else {
            // srs.fr.19.9: the box's corners in the world; y is up there.
            const Vec2 a = engine::rendering::screenToWorld(box->from, input.canvasPixels, view);
            const Vec2 b = engine::rendering::screenToWorld(box->to, input.canvasPixels, view);
            const WorldRect rect{Vec2{std::min(a.x, b.x), std::min(a.y, b.y)},
                                 Vec2{std::max(a.x, b.x), std::max(a.y, b.y)}};
            context.selection.selectEntities(boxSelect(context.world, context.sceneOrder, rect,
                                                       context.imageSize, context.pickable));
            state_ = Idle{};
        }
    } else if (const auto* press = std::get_if<Pressed>(&state_)) {
        if (!input.leftDown) {
            state_ = Idle{}; // a click on the empty area keeps the selection (srs.fr.19.7)
        } else if (std::hypot(input.mousePixels.x - press->from.x,
                              input.mousePixels.y - press->from.y) > input.dragThresholdPixels) {
            state_ = Box{press->from, input.mousePixels};
        }
    } else if (std::holds_alternative<Held>(state_)) {
        if (!input.leftDown) {
            state_ = Idle{};
        }
    } else if (pressed && input.hovered) {
        if (input.panGesture) {
            state_ = Held{};
        } else {
            this->press(input, view, context);
        }
    }

    showGizmo(input, view, context);
}

void SceneEditController::press(const SceneEditInput& input,
                                const engine::rendering::ViewTransform& view,
                                SceneEditContext& context) {
    const TransformToolState& tools = context.tools;
    const std::vector<engine::EntityId>& selected = context.selection.selectedEntities();

    // The gizmo lies over the sprites, so its handles come first.
    if (hasGizmo(tools.tool)) {
        if (const std::optional<Vec2> origin =
                gizmoOriginOf(context.world, selected, tools.origin)) {
            const Vec2 originPixels =
                engine::rendering::worldToScreen(*origin, input.canvasPixels, view);
            const std::optional<GizmoHandle> handle =
                hitGizmo(tools.tool, originPixels, input.mousePixels, input.handleScale);
            std::vector<GizmoTarget> targets = gizmoTargets(context.world, selected);
            if (handle && !targets.empty()) {
                Drag drag;
                drag.handle = *handle;
                drag.tool = tools.tool;
                drag.mode = tools.origin;
                drag.startMouse = input.mousePixels;
                drag.originWorld = *origin;
                drag.originPixels = originPixels;
                drag.targets = std::move(targets);
                drag.lastAngle = angleOf(originPixels, input.mousePixels);
                state_ = std::move(drag);
                return;
            }
        }
    }

    // srs.fr.19.7, 19.8: the sprite drawn last under the mouse, leaving out hidden and locked.
    const Vec2 point =
        engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels, view);
    const std::optional<engine::EntityId> hit =
        pickSprite(engine::rendering::buildSpriteDrawList(context.world, context.sceneOrder), point,
                   context.imageSize, context.pickable);
    if (hit) {
        context.selection.selectEntities({*hit});
        state_ = Held{};
        return;
    }
    state_ = Pressed{input.mousePixels};
}

void SceneEditController::follow(Drag& drag, const SceneEditInput& input,
                                 const engine::rendering::ViewTransform& view,
                                 SceneEditContext& context) {
    const Vec2 moved{input.mousePixels.x - drag.startMouse.x,
                     input.mousePixels.y - drag.startMouse.y};
    const float length = gizmoSize::axisLength * std::max(input.handleScale, 0.01F);
    switch (drag.tool) {
    case TransformTool::Rotate: {
        const float angle = angleOf(drag.originPixels, input.mousePixels);
        drag.radians += wrapped(angle - drag.lastAngle);
        drag.lastAngle = angle;
        drag.poses = rotateTargets(drag.targets, drag.originWorld, drag.radians, drag.mode);
        break;
    }
    case TransformTool::Scale: {
        Vec2 factor{1.0F, 1.0F};
        if (drag.handle == GizmoHandle::ScaleX) {
            factor.x = 1.0F + moved.x / length;
        } else if (drag.handle == GizmoHandle::ScaleY) {
            factor.y = 1.0F - moved.y / length; // up on the canvas grows
        } else {
            factor.x = 1.0F + (moved.x - moved.y) / (2.0F * length);
            factor.y = factor.x;
        }
        factor = Vec2{std::max(factor.x, gizmoSize::minScaleFactor),
                      std::max(factor.y, gizmoSize::minScaleFactor)};
        drag.poses = scaleTargets(drag.targets, drag.originWorld, factor, drag.mode);
        break;
    }
    case TransformTool::Hand:
    case TransformTool::Move:
    case TransformTool::Rect: {
        const float perMeter = engine::rendering::pixelsPerMeter * view.zoom;
        const Vec2 offset{moved.x / perMeter, -moved.y / perMeter};
        const MoveAxes axes{drag.handle != GizmoHandle::MoveY, drag.handle != GizmoHandle::MoveX};
        drag.poses = moveTargets(drag.targets, offset, axes, context.tools.snap,
                                 context.tools.gridStepMeters);
        break;
    }
    }
    // srs.fr.19.10: the World changes live, so the Inspector shows the values as they change.
    writePoses(context.world, drag.targets, drag.poses);
}

void SceneEditController::finish(Drag& drag, SceneEditContext& context) {
    // srs.fr.19.11: the drag becomes one undo step, from its start to its end (DEC-92.2).
    restoreStarts(context.world, drag.targets);
    bool changed = false;
    for (std::size_t i = 0; i < drag.targets.size() && i < drag.poses.size(); ++i) {
        changed = changed || !samePosition(localPositionFor(drag.targets[i], drag.poses[i]),
                                           drag.targets[i].local);
    }
    if (!changed) {
        return;
    }
    std::vector<engine::EntityId> ids;
    ids.reserve(drag.targets.size());
    for (const GizmoTarget& target : drag.targets) {
        ids.push_back(target.id);
    }
    const std::string name = headerStepName(actionOf(drag.tool), context.world, ids);
    const auto apply = [&world = context.world, &drag] {
        writePoses(world, drag.targets, drag.poses);
    };
    if (context.commit) {
        context.commit(name, apply);
    } else {
        apply();
    }
}

void SceneEditController::cancel(engine::World& world) {
    if (const auto* drag = std::get_if<Drag>(&state_)) {
        restoreStarts(world, drag->targets);
    }
    state_ = Idle{};
    gizmo_.reset();
}

std::optional<SceneEditController::PixelBox> SceneEditController::selectionBox() const {
    if (const auto* box = std::get_if<Box>(&state_)) {
        return PixelBox{box->from, box->to};
    }
    return std::nullopt;
}

void SceneEditController::showGizmo(const SceneEditInput& input,
                                    const engine::rendering::ViewTransform& view,
                                    SceneEditContext& context) {
    gizmo_.reset();
    if (const auto* drag = std::get_if<Drag>(&state_)) {
        // A move carries the gizmo with the selection; a rotation or scale keeps its origin.
        Vec2 origin = drag->originWorld;
        if (drag->tool == TransformTool::Move) {
            origin = gizmoOriginOf(context.world, context.selection.selectedEntities(), drag->mode)
                         .value_or(origin);
        }
        gizmo_ = GizmoView{drag->tool,
                           engine::rendering::worldToScreen(origin, input.canvasPixels, view),
                           drag->handle, drag->handle};
        return;
    }
    // srs.fr.19.7: the active tool's gizmo on the selection.
    if (!hasGizmo(context.tools.tool)) {
        return;
    }
    const std::optional<Vec2> origin =
        gizmoOriginOf(context.world, context.selection.selectedEntities(), context.tools.origin);
    if (!origin) {
        return;
    }
    GizmoView shown{context.tools.tool,
                    engine::rendering::worldToScreen(*origin, input.canvasPixels, view),
                    std::nullopt, std::nullopt};
    if (input.hovered && std::holds_alternative<Idle>(state_)) {
        shown.hovered =
            hitGizmo(shown.tool, shown.originPixels, input.mousePixels, input.handleScale);
    }
    gizmo_ = shown;
}

} // namespace editor
