#pragma once

#include "engine/ecs/type_registry.hpp"

namespace engine {

// The component types of every Aegis World, in the Editor and in a built game: core, physics,
// input, rendering and gameplay (DEC-80.2, US-4.2, US-21.1). One list, so a scene the Editor saves
// loads with the same types in the Aegis player (DEC-109.1). Registered, not finalized.
void registerStandardComponents(TypeRegistry& types);

// A finalized registry with the standard component types.
[[nodiscard]] TypeRegistry makeStandardTypes();

} // namespace engine
