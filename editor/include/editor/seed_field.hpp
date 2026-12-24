#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "editor/project_paths.hpp"

namespace editor {

// The rules of the Seed field (US-7.12, srs.fr.7.32), without a window. The Headless Run dialog
// (F-07, US-29.1) and the Playtest Agent setup (F-08, US-31.1) draw it. engine::parseSeed() reads
// the value.

// The dialogs that have a Seed field. Each remembers its own last seed.
enum class SeedDialog { HeadlessRun, PlaytestAgent };

// Why `text` is not a seed, shown under the field, or nothing when it is one.
[[nodiscard]] std::optional<std::string> seedProblem(std::string_view text);

// The seed `dialog` opens with: the last one used in it, or 0 the first time in a project. A
// damaged file counts as the first time.
[[nodiscard]] std::uint32_t lastSeed(const ProjectPaths& paths, SeedDialog dialog);
// Remembers `seed` when a run starts from `dialog`, in this user's area of the project
// (`.aegis/user/seeds.json`). Returns the reason on failure, empty on success.
[[nodiscard]] std::string rememberSeed(const ProjectPaths& paths, SeedDialog dialog,
                                       std::uint32_t seed);

} // namespace editor
