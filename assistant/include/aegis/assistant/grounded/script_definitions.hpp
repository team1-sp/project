#pragma once

#include <span>
#include <string>
#include <vector>

#include "aegis/assistant/grounded/evidence_sources.hpp"

namespace aegis::assistant {

// The script files that define the named component and system types (srs.fr.33.37), in ascending
// order. It looks at the text of every script, with comments left out: a component's
// `typeName = "Health"`, a system's `.name("Patrol")`, and the declaration and member functions
// of a class that names such a system. A type the scripts do not define, such as an engine type,
// adds no file.
[[nodiscard]] std::vector<std::string> scriptsDefining(const ProjectSourceReader& scripts,
                                                       std::span<const std::string> componentTypes,
                                                       std::span<const std::string> systems);

} // namespace aegis::assistant
