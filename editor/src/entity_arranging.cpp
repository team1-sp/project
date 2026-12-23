#include "editor/entity_arranging.hpp"

#include <algorithm>
#include <limits>
#include <optional>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"

namespace editor {

bool setCameraTarget(engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
                     engine::EntityId id) {
    const std::optional<engine::Entity> camera =
        engine::rendering::findActiveCamera(world, sceneOrder);
    if (!camera || !world.find(id)) {
        return false;
    }
    engine::EntityId& target = world.get<engine::CameraComponent>(*camera).followTarget;
    if (target == id) {
        return false;
    }
    target = id;
    return true;
}

bool moveSpriteTo(engine::World& world, engine::AssetId scene, engine::EntityId id, SpriteEnd end) {
    const std::optional<engine::Entity> e = world.find(id);
    auto* sprite = e ? world.tryGet<engine::SpriteComponent>(*e) : nullptr;
    if (sprite == nullptr) {
        return false;
    }
    std::int32_t outermost = sprite->orderInLayer;
    const auto& infos = world.pool<engine::EntityInfoComponent>();
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        const engine::Entity other = infos.entityAt(pos);
        const auto* its = world.tryGet<engine::SpriteComponent>(other);
        if (its != nullptr && world.get<engine::EntityInfoComponent>(other).sourceScene == scene) {
            outermost = end == SpriteEnd::Front ? std::max(outermost, its->orderInLayer)
                                                : std::min(outermost, its->orderInLayer);
        }
    }
    using Limits = std::numeric_limits<std::int32_t>;
    if (outermost == (end == SpriteEnd::Front ? Limits::max() : Limits::min())) {
        return false;
    }
    sprite->orderInLayer = outermost + (end == SpriteEnd::Front ? 1 : -1);
    return true;
}

} // namespace editor
