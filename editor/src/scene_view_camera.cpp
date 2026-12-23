#include "editor/scene_view_camera.hpp"

#include <optional>

#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace editor {

bool SceneViewCamera::centreOn(const engine::World& world, engine::EntityId id) {
    const std::optional<engine::Entity> e = world.find(id);
    if (!e) {
        return false;
    }
    center_ = engine::rendering::worldTransformOf(world, *e).position;
    return true;
}

} // namespace editor
