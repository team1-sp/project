#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "editor/scene_picking.hpp"
#include "editor/transform_gizmo.hpp"
#include "engine/core/vec2.hpp"
#include "engine/rendering/camera_view.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

class EntityNavigation;

// One render frame's left-button state over the Scene view's canvas, in physical pixels (y down,
// from the canvas's top-left corner), and what US-19.1's navigation does with it.
struct SceneEditInput {
    engine::Vec2 canvasPixels{};
    engine::Vec2 mousePixels{};
    // The mouse is over the canvas and nothing covers it.
    bool hovered = false;
    bool leftDown = false;
    // A left press pans instead (Alt held, the Hand tool, or a pan already running; srs.fr.19.2,
    // 19.3), so it neither selects nor drags.
    bool panGesture = false;
    // How far the mouse must move, in physical pixels, before a press becomes a drag.
    float dragThresholdPixels = 6.0F;
    // Multiplies the gizmo's sizes (gizmoSize), for the display's scale and the UI scale.
    float handleScale = 1.0F;
};

// Runs a user action as one undo step named `name` (UndoHistory::perform).
using CommitChange = std::function<void(const std::string& name, const std::function<void()>&)>;

// What the controller works on; everything must outlive the update() call.
struct SceneEditContext {
    engine::World& world;
    const engine::rendering::SceneOrder& sceneOrder;
    EntityNavigation& selection;
    const TransformToolState& tools;
    ImageSizeLookup imageSize;
    PickableFilter pickable;
    CommitChange commit;
};

// Selection and gizmo drags in the Scene view (US-19.2, srs.fr.19.7 to 19.12), without a window:
// the panel passes each frame's input and draws the selection box and the gizmo it gives back.
//
// A left press over the canvas first tries the active tool's gizmo handle, then a sprite, then
// the empty area. A press on a sprite selects its entity alone (srs.fr.19.7, 19.8); a press and
// release on the empty area leaves the selection as it is; a drag from the empty area draws a
// selection box that, on release, selects what it covers (srs.fr.19.9). A gizmo drag writes the
// World live, so the Inspector shows the values as they change, and on release becomes one undo
// step (srs.fr.19.10, 19.11, DEC-92.2). The Rect tool's corner handles resize the last selected
// entity's sprite the same way (srs.fr.17.5, DEC-84.1).
class SceneEditController {
public:
    void update(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
                SceneEditContext& context);

    // Ends a press or drag without a step: a running gizmo drag puts back what it changed. For
    // Play mode, which neither selects nor drags in the Scene view (DEC-92.2).
    void cancel(engine::World& world);

    // The selection box, from the press to the mouse, in canvas pixels, while one is drawn.
    struct PixelBox {
        engine::Vec2 from{};
        engine::Vec2 to{};
    };
    [[nodiscard]] std::optional<PixelBox> selectionBox() const;

    // The gizmo to draw for the frame's selection: its tool and origin in canvas pixels, and the
    // handle being dragged or under the mouse. Nothing without a gizmo to show.
    struct GizmoView {
        TransformTool tool = TransformTool::Move;
        engine::Vec2 originPixels{};
        std::optional<GizmoHandle> active;
        std::optional<GizmoHandle> hovered;
        // srs.fr.17.7: the angle of the gizmo's X axis, counter-clockwise (gizmoAxesRadians).
        float axesRadians = 0.0F;
        // srs.fr.17.5: the Rect tool's corners in canvas pixels, in rectCorners() order.
        std::array<engine::Vec2, 4> rectPixels{};
        // srs.fr.17.3, DEC-84.7: where the Rotate handle sits on the ring, counter-clockwise:
        // the entity's rotation (rotateHandleRadians), and during a drag that angle plus the turn.
        float handleRadians = 0.0F;
        // During a Rotate drag, the turn so far, counter-clockwise; the handle started at
        // `handleRadians - *turnRadians`. The Scene view shades it and shows it in degrees.
        std::optional<float> turnRadians{};
    };
    [[nodiscard]] const std::optional<GizmoView>& gizmo() const { return gizmo_; }

    [[nodiscard]] bool dragging() const { return std::holds_alternative<Drag>(state_); }

private:
    struct Idle {};
    // The left button is down after a press that selects nothing more: on a sprite, or a pan.
    struct Held {};
    // Pressed on the empty area; a click until the mouse moves past the drag threshold.
    struct Pressed {
        engine::Vec2 from{};
    };
    struct Box {
        engine::Vec2 from{};
        engine::Vec2 to{};
    };
    struct Drag {
        GizmoHandle handle = GizmoHandle::MoveFree;
        TransformTool tool = TransformTool::Move;
        GizmoOrigin mode = GizmoOrigin::Pivot;
        engine::Vec2 startMouse{};
        engine::Vec2 originWorld{};
        engine::Vec2 originPixels{};
        GizmoAxes axes = GizmoAxes::Global;
        float axesRadians = 0.0F;
        // The Rect tool's frame when the drag started.
        RectFrame rect{};
        std::vector<GizmoTarget> targets;
        // The rotation so far, summed frame by frame so a drag past half a turn keeps going.
        float lastAngle = 0.0F;
        float radians = 0.0F;
        // Where the Rotate handle sat when the drag started (rotateHandleRadians).
        float startHandleRadians = 0.0F;
        std::vector<GizmoPose> poses;
    };
    using State = std::variant<Idle, Held, Pressed, Box, Drag>;

    void press(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
               SceneEditContext& context);
    // Starts a drag on a gizmo handle under the mouse; false when there is none.
    bool pressGizmo(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
                    SceneEditContext& context);
    bool pressRect(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
                   SceneEditContext& context);
    void follow(Drag& drag, const SceneEditInput& input,
                const engine::rendering::ViewTransform& view, SceneEditContext& context);
    void finish(Drag& drag, SceneEditContext& context);
    void showGizmo(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
                   SceneEditContext& context);

    State state_ = Idle{};
    bool leftWasDown_ = false;
    std::optional<GizmoView> gizmo_;
};

} // namespace editor
