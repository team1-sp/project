#pragma once

#include <vector>

#include "editor/about.hpp"

namespace editor {

// The third-party libraries and fonts in this Editor, with their licence texts, which live inside
// the executable (srs.fr.34.5).
[[nodiscard]] const std::vector<ThirdPartyLicence>& thirdPartyLicences();

} // namespace editor
