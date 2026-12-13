#pragma once

// Edit Collider (US-22.3, srs.fr.22.32, DEC-100.1), without a window: the handles the Scene view
// shows for a collider's size and offset, what dragging one writes, and the drag as one undo step.

#include <optional>
#include <vector>

#include "editor/field_editing.hpp"
#include "editor/scene_edit_controller.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct ViewTransform;
}

namespace editor {

// A box has a handle in the middle of each edge, a circle one on each side for its radius; every
// collider has one at its centre for the offset.
enum class ColliderHandle { Left, Right, Bottom, Top, Radius, Centre };

struct ColliderHandleView {
    ColliderHandle handle = ColliderHandle::Centre;
    engine::Vec2 world{};
};

// The handles of the collider of type `type` on `entity`, in world space; none when it has no such
// enabled collider. A circle's radius handles are all ColliderHandle::Radius.
[[nodiscard]] std::vector<ColliderHandleView>
colliderHandles(const engine::World& world, engine::EntityId entity, engine::TypeId type);

// Writes the collider so `handle` follows the world point: a box edge moves while the opposite
// edge stays (width or height and offset), a radius handle sets the radius, the centre sets the
// offset. Sizes stay at 0.001 m or more (srs.fr.22.56).
void moveColliderHandle(engine::World& world, engine::EntityId entity, engine::TypeId type,
                        ColliderHandle handle, engine::Vec2 worldPoint);

// The handle drags of the Scene view while Edit Collider is on. update() returns true when it
// took the mouse, so the selection and gizmo controller does not see the press.
class ColliderEditController {
public:
    bool update(const SceneEditInput& input, const engine::rendering::ViewTransform& view,
                engine::World& world, engine::EntityId entity, engine::TypeId type,
                const CommitChange& commit);
    // Puts a drag in progress back, such as when Play starts or editing ends.
    void cancel(engine::World& world);
    [[nodiscard]] bool dragging() const { return drag_.has_value(); }
    // The handle under the mouse or being dragged, for highlighting.
    [[nodiscard]] std::optional<std::size_t> activeHandle() const { return active_; }

private:
    struct Drag {
        FieldDrag before;
        ColliderHandle handle;
    };
    std::optional<Drag> drag_;
    std::optional<std::size_t> active_;
    bool leftWasDown_ = false;
};

// The size of a handle square, in physical pixels, before the display's scale.
inline constexpr float colliderHandlePixels = 9.0F;

} // namespace editor
