#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/entity.hpp"

namespace engine {

class World;

// The version of the .scene format this build writes and reads
// (docs/design/scene-file-format.md).
inline constexpr int sceneFormatVersion = 1;

// The text of a .scene file, or why it could not be written.
struct SceneSaveResult {
    std::string text; // empty when refused
    std::optional<std::string> problem;
    std::vector<std::string> warnings;
};

// What loading a .scene file did. When `problem` is set, nothing was loaded: the World is as it
// was. Warnings are also written to the World's log sink, naming the entity.
struct SceneLoadResult {
    std::optional<std::string> problem;
    std::vector<Entity> entities; // created, in file order
    std::vector<std::string> warnings;
};

// Writes the entities whose source scene is `scene` (srs.fr.2.83), with their components, field
// values and parent-child relations, as the text of a .scene file (srs.fr.2.19). Components of
// unregistered types are written back exactly as they were read (srs.fr.2.21). Refused when one
// of the entities has a runtime-range ID, which a scene file cannot keep (srs.fr.2.104).
[[nodiscard]] SceneSaveResult saveScene(const World& world, AssetId scene);

// Creates every entity of a .scene text with its saved ID, components, field values and
// parent-child relations; each gets `scene` as its source scene (srs.fr.2.20, 2.83). The whole
// file is checked first: invalid JSON, another format, a newer version, an entity without an
// Editor-range ID, two entities with one ID, an ID a loaded entity already uses (srs.fr.2.64
// comes with US-2.12) or a parent cycle refuses the load. A component of an unregistered type is
// kept as a placeholder and logged (srs.fr.2.21); a field value that does not fit keeps the
// field's default and is logged.
SceneLoadResult loadScene(World& world, std::string_view text, AssetId scene);

// The same with files. Saving writes a temporary file next to `path` and then replaces `path`,
// so a failed write never leaves half a scene.
[[nodiscard]] SceneSaveResult saveSceneFile(const World& world, AssetId scene,
                                            const std::filesystem::path& path);
SceneLoadResult loadSceneFile(World& world, const std::filesystem::path& path, AssetId scene);

} // namespace engine
