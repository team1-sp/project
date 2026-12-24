#pragma once

#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"

namespace engine {
class World;
}

namespace editor {

// The Scene view's own camera: the world point at the view's centre and its zoom. It is editor
// state only, never part of the scene or the game (the game's camera is the Camera component,
// US-4.2). US-18.2 centres it on an entity (srs.fr.18.11); US-19.1 adds pan and zoom, and the Scene
// view draws through it. New entities from the Entity menu go to its centre (srs.fr.21.13).
class SceneViewCamera {
public:
    [[nodiscard]] engine::Vec2 center() const { return center_; }
    [[nodiscard]] float zoom() const { return zoom_; }
    void setCenter(engine::Vec2 center) { center_ = center; }
    // US-19.1: SceneViewModel keeps it within its zoom limits.
    void setZoom(float zoom) { zoom_ = zoom; }

    // srs.fr.18.11: centres the view on the entity's world position, keeping the zoom. Returns
    // false, leaving the view unchanged, when the World has no entity `id`.
    bool centreOn(const engine::World& world, engine::EntityId id);
    // srs.fr.16.15: centres the view on the middle of the bounds of the entities' world positions,
    // keeping the zoom. Returns false, leaving the view unchanged, when none of them exists.
    bool frame(const engine::World& world, const std::vector<engine::EntityId>& ids);

private:
    engine::Vec2 center_{};
    float zoom_ = 1.0f;
};

} // namespace editor
