#pragma once

// What the Scene view's overlay shows (US-19.3, srs.fr.19.13, 19.14), without a window.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/scene_view.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/rendering/world_line.hpp"

namespace engine {
class World;
}
namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

// The Grid toggle and the Gizmos ▾ choices. The Scene view starts with the helpers of srs.fr.19.1.
struct SceneOverlays {
    bool grid = true;
    bool colliders = true;
    bool velocityArrows = false;
    bool cameraBounds = true;
    bool entityIds = false;
};

inline constexpr std::string_view gridStepProblem = "Grid step must be a number above 0";

// srs.fr.19.13: the grid step in meters that `text` says, or nothing unless it is one finite
// number above 0. Spaces around the number are fine.
[[nodiscard]] std::optional<float> parseGridStep(const std::string& text);

// srs.fr.19.14: an arrow from every enabled entity that `shown` accepts and that has an enabled
// Velocity other than zero, to where it would be one second later at that velocity.
[[nodiscard]] std::vector<engine::rendering::WorldLine>
velocityArrows(const engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
               const EntityFilter& shown = {});

// srs.fr.19.14: the text of an entity's ID and the entity's world position.
struct EntityIdLabel {
    engine::Vec2 worldMeters;
    std::string text;
};
[[nodiscard]] std::vector<EntityIdLabel>
entityIdLabels(const engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
               const EntityFilter& shown = {});

} // namespace editor
