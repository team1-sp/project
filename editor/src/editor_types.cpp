#include "editor/editor_types.hpp"

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"

namespace editor {

engine::TypeRegistry makeEditorTypes() {
    engine::TypeRegistry types;
    engine::registerCoreComponents(types);
    engine::registerPhysicsComponents(types);
    engine::registerInputComponents(types);
    engine::registerRenderComponents(types);
    engine::registerGameplayComponents(types);
    types.finalize();
    return types;
}

} // namespace editor
