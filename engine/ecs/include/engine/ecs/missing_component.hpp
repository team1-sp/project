#pragma once

#include <string>

namespace engine {

// A component whose type is not registered: kept as the data a scene file gave it, so that
// saving writes it back unchanged and it can become a real component again once its type is
// registered (srs.fr.2.22, 2.101). No system and no query sees it.
struct MissingComponent {
    std::string typeName;
    std::string data; // the serialized component, exactly as it was read
};

} // namespace engine
