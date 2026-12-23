#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/scene_order.hpp"

namespace engine {

class World;

} // namespace engine

namespace engine::rendering {

// The view a render frame draws through (srs.fr.4.6): the active camera's, or the default view
// when no camera is eligible (srs.fr.4.15).
struct ActiveView {
    ViewTransform view;
    std::optional<Entity> camera;
};

// The camera of the game's view: picks the active camera and computes its view in every render
// frame (US-4.3), and keeps what a run must remember about cameras outside the ECS. It only reads
// the World, so cameras never change the simulation, and a headless run has none (srs.fr.4.17).
// The log sink is not owned.
class GameCamera {
public:
    explicit GameCamera(ILogSink* log = nullptr)
        : log_(log) {}

    // The view of this render frame on a screen of `viewportPixels`. In a run (`follow` On) it
    // logs, once per run (World::runCount()): an Info message that names the cameras that are not
    // used (srs.fr.4.13), the warning "No active camera" (srs.fr.4.15), and for each active camera
    // whose follow target is lost a warning that names it (srs.fr.4.16). The Game view in Edit mode
    // (`follow` Off) logs nothing. While the active camera's follow target is lost, the view stays
    // where it last followed in this run (srs.fr.4.16, 4.27).
    ActiveView frame(const World& world, const SceneOrder& sceneOrder, Vec2 viewportPixels,
                     CameraFollow follow);

private:
    void write(LogSeverity severity, std::string message, std::optional<EntityId> entity);

    ILogSink* log_;
    std::optional<std::uint64_t> run_;
    // Where the view of each camera was when it last followed in this run (srs.fr.4.27).
    std::map<EntityId, Vec2> lastFollowed_;
    bool reportedUnused_ = false;
    bool reportedNoCamera_ = false;
    std::set<EntityId> reportedLostTarget_;
};

} // namespace engine::rendering
