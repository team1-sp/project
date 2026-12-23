#include "engine/game/standard_types.hpp"

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"

namespace engine {

void registerStandardComponents(TypeRegistry& types) {
    registerCoreComponents(types);
    registerPhysicsComponents(types);
    registerInputComponents(types);
    registerRenderComponents(types);
    registerGameplayComponents(types);
}

TypeRegistry makeStandardTypes() {
    TypeRegistry types;
    registerStandardComponents(types);
    types.finalize();
    return types;
}

} // namespace engine
