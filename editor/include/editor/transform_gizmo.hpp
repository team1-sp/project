#pragma once

#include <optional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/transform.hpp"

namespace engine {
class World;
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

// The tool options the Scene view's gizmo follows (DEC-92.1). US-17.1 (#84) sets them from the
// toolbar and the Q, W, E, R, T, Z, X and Ctrl+\ keys; until then they keep these defaults: the
// Move tool, Pivot, Global axes, grid snapping off and a grid step of 1 m, which US-19.3 makes
// configurable (srs.fr.19.13). This story draws and drags the Move, Rotate and Scale gizmos on
// Global axes; the Rect tool and Local axes come with US-17.1.
struct TransformToolState {
    TransformTool tool = TransformTool::Move;
    GizmoOrigin origin = GizmoOrigin::Pivot;
    GizmoAxes axes = GizmoAxes::Global;
    bool snap = false;
    float gridStepMeters = 1.0F;
};

// Whether `tool` has a gizmo that this story draws and drags.
[[nodiscard]] bool hasGizmo(TransformTool tool);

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

// srs.fr.19.10: the poses after a rotation by `radians` (counter-clockwise): each
// target's own rotation changes by that amount; in Center mode its position also turns about
// `origin`, in Pivot mode it stays.
[[nodiscard]] std::vector<GizmoPose> rotateTargets(const std::vector<GizmoTarget>& targets,
                                                   engine::Vec2 origin, float radians,
                                                   GizmoOrigin mode);

// srs.fr.19.10: the poses after scaling by `factor` on the world axes:
// each target's own scale is multiplied by it; in Center mode its position also moves away from
// or towards `origin` by that factor, in Pivot mode it stays.
[[nodiscard]] std::vector<GizmoPose> scaleTargets(const std::vector<GizmoTarget>& targets,
                                                  engine::Vec2 origin, engine::Vec2 factor,
                                                  GizmoOrigin mode);

// The Position that puts `target` at `pose`, under the parent it had when the drag started.
[[nodiscard]] engine::PositionComponent localPositionFor(const GizmoTarget& target,
                                                         const GizmoPose& pose);

// The parts of a gizmo the mouse can drag.
enum class GizmoHandle { MoveX, MoveY, MoveFree, RotateRing, ScaleX, ScaleY, ScaleUniform };

// The gizmo's size on screen, in physical pixels at a handle scale of 1; it does not change with
// the zoom.
namespace gizmoSize {
inline constexpr float axisLength = 80.0F;     // arrows and scale handles from the origin
inline constexpr float centreHalf = 7.0F;      // half the side of the centre square
inline constexpr float endHalf = 6.0F;         // half the side of a scale handle
inline constexpr float ringRadius = 70.0F;     // the Rotate ring
inline constexpr float hitTolerance = 6.0F;    // how near a line or the ring counts as on it
inline constexpr float minScaleFactor = 0.01F; // a drag never scales to 0 or mirrors
} // namespace gizmoSize

// The handle of `tool`'s gizmo under `mouse`, both in canvas pixels (y down), with the gizmo at
// `originPixels` and its sizes multiplied by `handleScale`; centre squares and end handles come
// before the lines.
[[nodiscard]] std::optional<GizmoHandle> hitGizmo(TransformTool tool, engine::Vec2 originPixels,
                                                  engine::Vec2 mouse, float handleScale);

} // namespace editor
