#include "editor/scene_view_camera.hpp"

#include <algorithm>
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

bool SceneViewCamera::frame(const engine::World& world, const std::vector<engine::EntityId>& ids) {
    std::optional<engine::Vec2> lo;
    engine::Vec2 hi;
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        if (!e) {
            continue;
        }
        const engine::Vec2 at = engine::rendering::worldTransformOf(world, *e).position;
        if (!lo) {
            lo = at;
            hi = at;
        }
        lo = engine::Vec2{std::min(lo->x, at.x), std::min(lo->y, at.y)};
        hi = engine::Vec2{std::max(hi.x, at.x), std::max(hi.y, at.y)};
    }
    if (!lo) {
        return false;
    }
    center_ = engine::Vec2{(lo->x + hi.x) / 2.0F, (lo->y + hi.y) / 2.0F};
    return true;
}

} // namespace editor
