#include "editor/editor_types.hpp"

#include "engine/game/standard_types.hpp"

namespace editor {

engine::TypeRegistry makeEditorTypes() {
    // The same types as a built game (DEC-109.1).
    return engine::makeStandardTypes();
}

} // namespace editor
