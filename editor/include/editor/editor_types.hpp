#pragma once

#include "engine/ecs/type_registry.hpp"

namespace editor {

// The component types of the Editor's World (DEC-80.2): core, physics, input and rendering
// (US-4.2 adds rendering, so scenes can hold Sprite and Camera components). Finalized.
[[nodiscard]] engine::TypeRegistry makeEditorTypes();

} // namespace editor
