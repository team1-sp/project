#include "editor/entity_reference.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "editor/hierarchy_panel.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

std::string entityReferenceText(const engine::World& world, engine::EntityId id) {
    if (id == engine::noEntity) {
        return "None";
    }
    const std::string number = std::to_string(static_cast<std::uint64_t>(id));
    const std::optional<engine::Entity> e = world.find(id);
    if (!e) {
        return "Missing (was ID " + number + ")";
    }
    const std::string name(world.get<engine::NameComponent>(*e).name.view());
    return (name.empty() ? "(unnamed)" : name) + " #" + number;
}

std::string referenceProblem(const engine::World& world, const std::vector<engine::EntityId>& ids,
                             engine::EntityId target) {
    if (target == engine::noEntity) {
        return {};
    }
    const std::optional<engine::Entity> to = world.find(target);
    if (!to) {
        return "That entity does not exist any more";
    }
    const engine::AssetId scene = world.get<engine::EntityInfoComponent>(*to).sourceScene;
    const bool sameScene = std::all_of(ids.begin(), ids.end(), [&](engine::EntityId id) {
        const std::optional<engine::Entity> from = world.find(id);
        return !from || world.get<engine::EntityInfoComponent>(*from).sourceScene == scene;
    });
    return sameScene ? "" : "References must stay in the same scene";
}

std::vector<EntityChoice> entityChoices(const engine::World& world,
                                        const std::vector<engine::Entity>& sceneEntities,
                                        const std::vector<engine::EntityId>& ids,
                                        std::string_view search) {
    std::vector<EntityChoice> choices;
    for (const engine::Entity e : sceneEntities) {
        const engine::EntityId id = world.idOf(e);
        if (!referenceProblem(world, ids, id).empty()) {
            continue;
        }
        std::string text = entityReferenceText(world, id);
        if (search.empty() || !findMatches(text, search).empty()) {
            choices.push_back({id, std::move(text)});
        }
    }
    return choices;
}

} // namespace editor
