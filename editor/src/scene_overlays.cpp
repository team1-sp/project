#include "editor/scene_overlays.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace editor {

using engine::Vec2;
using engine::rendering::WorldLine;

std::optional<float> parseGridStep(const std::string& text) {
    char* end = nullptr;
    const float step = std::strtof(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(step) || step <= 0.0F) {
        return std::nullopt;
    }
    if (std::string_view(end).find_first_not_of(" \t") != std::string_view::npos) {
        return std::nullopt;
    }
    return step;
}

std::vector<WorldLine> velocityArrows(const engine::World& world,
                                      const engine::rendering::SceneOrder& sceneOrder,
                                      const EntityFilter& shown) {
    std::vector<WorldLine> lines;
    engine::rendering::forEachInHierarchyOrder(
        world, sceneOrder, [&](const engine::rendering::OrderedEntity& visit) {
            const engine::Entity e = visit.entity;
            const auto* velocity = world.tryGet<engine::VelocityComponent>(e);
            if (velocity == nullptr || !world.isEnabled(e) ||
                !world.isComponentEnabled<engine::VelocityComponent>(e) ||
                (shown && !shown(world.idOf(e)))) {
                return;
            }
            const Vec2 move{velocity->xMetersPerSecond, velocity->yMetersPerSecond};
            const float length = std::hypot(move.x, move.y);
            if (!std::isfinite(length) || length <= 0.0F) {
                return;
            }
            const Vec2 from = visit.transform.position;
            const Vec2 tip{from.x + move.x, from.y + move.y};
            lines.push_back(WorldLine{from, tip, sceneViewColor::velocity});
            // The head: two lines back from the tip, at most a quarter of a meter long.
            const float head = std::min(length * 0.25F, 0.25F);
            const Vec2 along{move.x / length * head, move.y / length * head};
            for (const float side : {0.5F, -0.5F}) {
                const Vec2 end{tip.x - along.x - along.y * side, tip.y - along.y + along.x * side};
                lines.push_back(WorldLine{tip, end, sceneViewColor::velocity});
            }
        });
    return lines;
}

std::vector<EntityIdLabel> entityIdLabels(const engine::World& world,
                                          const engine::rendering::SceneOrder& sceneOrder,
                                          const EntityFilter& shown) {
    std::vector<EntityIdLabel> labels;
    engine::rendering::forEachInHierarchyOrder(
        world, sceneOrder, [&](const engine::rendering::OrderedEntity& visit) {
            const engine::EntityId id = world.idOf(visit.entity);
            if (world.isEnabled(visit.entity) && (!shown || shown(id))) {
                labels.push_back(
                    {visit.transform.position, std::to_string(static_cast<std::uint64_t>(id))});
            }
        });
    return labels;
}

} // namespace editor
