#include "editor/entity_problems.hpp"

#include <algorithm>

#include "editor/inspector.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

std::vector<std::string> entityProblems(const engine::World& world, engine::Entity e) {
    std::vector<std::string> problems;
    for (const engine::MissingComponent& missing : world.missingComponents(e)) {
        problems.push_back(componentLabel(missing.typeName) + ": this component type is missing");
    }
    for (const engine::TypeId type : world.componentOrder(e)) {
        const engine::ComponentTypeInfo& info = *world.types().find(type);
        const std::string label = componentLabel(info.name);
        for (const std::vector<engine::TypeId>& anyOf : info.requiredComponents) {
            // A type that is not registered is never asked for, so the label can be empty.
            const std::string needed = requirementLabel(world, anyOf);
            const bool met = std::any_of(anyOf.begin(), anyOf.end(), [&](engine::TypeId option) {
                return world.types().find(option) != nullptr &&
                       world.component(e, option) != nullptr;
            });
            if (!met && !needed.empty()) {
                problems.push_back(label + ": needs " + needed);
            }
        }
        if (type == engine::typeIdOf<engine::UnlockableComponent>() &&
            world.get<engine::UnlockableComponent>(e).requiredItem == engine::noAsset) {
            problems.push_back(label + ": no required item");
        }
    }
    return problems;
}

} // namespace editor
