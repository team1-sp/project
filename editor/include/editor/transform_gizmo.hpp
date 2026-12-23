#pragma once

#include <array>
#include <optional>
#include <vector>

#include "editor/scene_picking.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

class EntityNavigation;

// The transform tools of the toolbar (srs.fr.17.1 to 17.5).
enum class TransformTool { Hand, Move, Rotate, Scale, Rect };
// srs.fr.17.6: the gizmo's origin, the last selected entity's position or the centre of the
// bounds of all selected entities' positions.
enum class GizmoOrigin { Pivot, Center };
// srs.fr.17.7: the gizmo's axes, the entity's own or the world's.
enum class GizmoAxes { Global, Local };

// The tool options the Scene view's gizmo follows (DEC-92.1). The toolbar and the Q, W, E, R, T,
// Z, X and Ctrl+G keys set them (US-17.1, srs.fr.17.1 to 17.8); the Editor starts with the Move
// tool, Pivot, Global axes, grid snapping off and a grid step of 1 m, which the Scene
// view's grid step field sets (srs.fr.19.13).
struct TransformToolState {
    TransformTool tool = TransformTool::Move;
    GizmoOrigin origin = GizmoOrigin::Pivot;
    GizmoAxes axes = GizmoAxes::Global;
    bool snap = false;
    float gridStepMeters = 1.0F;
};

// srs.fr.17.6, 17.7: the other option of a toggle, and the label the toolbar shows for an option.
[[nodiscard]] GizmoOrigin toggled(GizmoOrigin origin);
[[nodiscard]] GizmoAxes toggled(GizmoAxes axes);
[[nodiscard]] const char* labelOf(GizmoOrigin origin); // "Pivot" or "Center"
[[nodiscard]] const char* labelOf(GizmoAxes axes);     // "Global" or "Local"

// Whether `tool` has a gizmo at the origin of srs.fr.17.6 (Move, Rotate and Scale). The Rect tool's
// corner handles sit on the sprite instead (rectFrameOf), and the Hand tool has none.
[[nodiscard]] bool hasGizmo(TransformTool tool);

// srs.fr.17.7: the angle, counter-clockwise in radians, of the gizmo's X axis: 0 on Global axes;
// on Local axes the world rotation of the last selected entity that has a Position, the entity
// Pivot mode uses (DEC-84.3). 0 when no selected entity has a Position.
[[nodiscard]] float gizmoAxesRadians(const engine::World& world,
                                     const std::vector<engine::EntityId>& selection,
                                     GizmoAxes axes);

// One selected entity that a gizmo drag changes, as it was when the drag started.
struct GizmoTarget {
    engine::EntityId id = engine::noEntity;
    // The parent's world transform (engine::worldOrigin for a root).
    engine::WorldTransform parent{};
    engine::WorldTransform world{};
    engine::PositionComponent local{};
};

// The selected entities a gizmo changes, in selection order: those that exist and have a Position,
// leaving out any whose ancestor is selected too, as that one already carries it (DEC-92.2).
[[nodiscard]] std::vector<GizmoTarget> gizmoTargets(const engine::World& world,
                                                    const std::vector<engine::EntityId>& selection);

// srs.fr.17.6: where the gizmo sits, in world meters, for the selected entities: in Pivot mode the
// position of the last selected entity that has a Position, in Center mode the centre of the
// bounds of all selected entities' positions. Nothing when no selected entity has a Position.
[[nodiscard]] std::optional<engine::Vec2>
gizmoOriginOf(const engine::World& world, const std::vector<engine::EntityId>& selection,
              GizmoOrigin origin);

// Where a gizmo drag puts one target: its world position and world rotation, and its own (local)
// scale, which is what srs.fr.19.10 scales.
struct GizmoPose {
    engine::Vec2 worldPosition{};
    float worldRotationRadians = 0.0F;
    engine::Vec2 localScale{1.0F, 1.0F};

    bool operator==(const GizmoPose&) const = default;
};

// The pose `target` had when the drag started.
[[nodiscard]] GizmoPose startPose(const GizmoTarget& target);

// srs.fr.19.10, 19.12: the poses after a move by `offset` meters: the same offset for
// each target. While snapping, each moved axis of the result is rounded to the nearest multiple
// of `gridStep` (only x for `moveX`, only y for `moveY`, both otherwise).
struct MoveAxes {
    bool x = true;
    bool y = true;
};
[[nodiscard]] std::vector<GizmoPose> moveTargets(const std::vector<GizmoTarget>& targets,
                                                 engine::Vec2 offset, MoveAxes axes, bool snap,
                                                 float gridStep);

// srs.fr.17.7, 19.12: the poses after a move of `distance` meters along the unit vector `axis`, a
// Local axis of the gizmo: the same offset for each target. While snapping, the distance is
// rounded to the nearest multiple of `gridStep`, so the move stays on the axis (DEC-84.4).
[[nodiscard]] std::vector<GizmoPose> moveAlongAxis(const std::vector<GizmoTarget>& targets,
                                                   engine::Vec2 axis, float distance, bool snap,
                                                   float gridStep);

// srs.fr.19.10: the poses after a rotation by `radians` (counter-clockwise): each
// target's own rotation changes by that amount; in Center mode its position also turns about
// `origin`, in Pivot mode it stays.
[[nodiscard]] std::vector<GizmoPose> rotateTargets(const std::vector<GizmoTarget>& targets,
                                                   engine::Vec2 origin, float radians,
                                                   GizmoOrigin mode);

// srs.fr.19.10: the poses after scaling by `factor` on the gizmo's axes, turned by `axesRadians`
// (0 for Global axes, srs.fr.17.7): each target's own scale is multiplied by it; in Center mode its
// position also moves away from or towards `origin` by that factor along those axes, in Pivot mode
// it stays.
[[nodiscard]] std::vector<GizmoPose> scaleTargets(const std::vector<GizmoTarget>& targets,
                                                  engine::Vec2 origin, engine::Vec2 factor,
                                                  GizmoOrigin mode, float axesRadians = 0.0F);

// The Position that puts `target` at `pose`, under the parent it had when the drag started.
[[nodiscard]] engine::PositionComponent localPositionFor(const GizmoTarget& target,
                                                         const GizmoPose& pose);

// The parts of a gizmo the mouse can drag. The Rect tool's corners are named on the sprite's own
// axes (y up), in the order of rectCorners().
enum class GizmoHandle {
    MoveX,
    MoveY,
    MoveFree,
    RotateRing,
    RotateHandle,
    ScaleX,
    ScaleY,
    ScaleUniform,
    RectLowerLeft,
    RectLowerRight,
    RectUpperRight,
    RectUpperLeft
};

// The gizmo's size on screen, in physical pixels at a handle scale of 1; it does not change with
// the zoom.
namespace gizmoSize {
inline constexpr float axisLength = 80.0F;     // arrows and scale handles from the origin
inline constexpr float centreHalf = 7.0F;      // half the side of the centre square
inline constexpr float endHalf = 6.0F;         // half the side of a scale handle
inline constexpr float ringRadius = 70.0F;     // the Rotate ring
inline constexpr float knobRadius = 7.0F;      // the Rotate handle's knob on the ring (DEC-84.7)
inline constexpr float hitTolerance = 6.0F;    // how near a line or the ring counts as on it
inline constexpr float minScaleFactor = 0.01F; // a drag never scales to 0 or mirrors
} // namespace gizmoSize

// srs.fr.17.3, DEC-84.7: the angle, counter-clockwise in radians, at which the Rotate tool's
// handle sits on its ring when no drag is going: the world rotation of the last selected entity
// that has a Position (the entity Pivot mode uses), whatever the Global/Local setting, so the
// handle shows which way that entity faces. 0 when no selected entity has a Position.
[[nodiscard]] float rotateHandleRadians(const engine::World& world,
                                        const std::vector<engine::EntityId>& selection);

// The handle of `tool`'s gizmo under `mouse`, both in canvas pixels (y down), with the gizmo at
// `originPixels`, its axes turned by `axesRadians` (gizmoAxesRadians) and its sizes multiplied by
// `handleScale`; centre squares and end handles come before the lines. The Rotate tool's handle
// (a knob on the ring at `handleRadians`, rotateHandleRadians) comes before its ring.
[[nodiscard]] std::optional<GizmoHandle> hitGizmo(TransformTool tool, engine::Vec2 originPixels,
                                                  engine::Vec2 mouse, float handleScale,
                                                  float axesRadians = 0.0F,
                                                  float handleRadians = 0.0F);

// srs.fr.17.5: the rectangle the Rect tool's corner handles sit on, in world meters: the displayed
// sprite (scene_picking's spriteCorners) of one entity, centred on its position and turned with it.
struct RectFrame {
    engine::EntityId id = engine::noEntity;
    engine::Vec2 centre{};
    float rotationRadians = 0.0F;
    engine::Vec2 halfSize{};
};

// The Rect tool's frame for the selection: the last selected entity's displayed sprite (DEC-84.1).
// Nothing when that entity has no Position or no displayed sprite.
[[nodiscard]] std::optional<RectFrame> rectFrameOf(const engine::World& world,
                                                   const engine::rendering::SceneOrder& sceneOrder,
                                                   const std::vector<engine::EntityId>& selection,
                                                   const ImageSizeLookup& imageSize);

// The frame's corners in world meters: lower left, lower right, upper right, upper left on the
// sprite's own axes, the order of the Rect handles in GizmoHandle.
[[nodiscard]] std::array<engine::Vec2, 4> rectCorners(const RectFrame& frame);

// srs.fr.17.5: the pose after dragging `corner` of `frame` to `pointer` (world meters): the
// corner opposite stays where it is and the dragged one follows the pointer along the sprite's own
// axes; the Position moves to the new centre and the own scale changes by the size ratio, so the
// sprite and the colliders resize together. Each side keeps at least gizmoSize::minScaleFactor of
// its start length, so the sprite never collapses or mirrors (DEC-84.2).
[[nodiscard]] GizmoPose rectResize(const GizmoTarget& target, const RectFrame& frame,
                                   GizmoHandle corner, engine::Vec2 pointer);

// The Rect handle under `mouse`, with the corners at `cornersPixels` (in rectCorners() order,
// canvas pixels) and the handle size multiplied by `handleScale`.
[[nodiscard]] std::optional<GizmoHandle>
hitRectCorner(const std::array<engine::Vec2, 4>& cornersPixels, engine::Vec2 mouse,
              float handleScale);

} // namespace editor
