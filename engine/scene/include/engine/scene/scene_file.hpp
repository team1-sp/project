#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/map_bounds.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/scene/editor_ids.hpp"

namespace engine {

class TypeRegistry;
class World;
struct ComponentTypeInfo;

// The version of the .scene format this build writes and reads
// (docs/design/scene-file-format.md).
inline constexpr int sceneFormatVersion = 1;

// The text of a .scene file, or why it could not be written.
struct SceneSaveResult {
    std::string text; // empty when refused
    std::optional<std::string> problem;
    std::vector<std::string> warnings;
};

// How a load names the scene and gives new IDs (srs.fr.2.65).
struct SceneLoadOptions {
    // Edit mode: an entity whose ID a loaded entity already uses gets the next Editor ID of this
    // allocator (srs.fr.2.63), which is first raised to the file's highest ID. Without one
    // (runtime), it gets the next runtime ID (srs.fr.2.64).
    EditorIdAllocator* editorIds = nullptr;
    // The scene's name in warnings; empty: its asset ID.
    std::string sceneName;
};

// A reference the load emptied because its target is not in the file (srs.fr.2.66). In Edit mode
// the Editor shows the field as Missing with the old ID (srs.fr.36.75).
struct EmptiedReference {
    EntityId entity = noEntity; // the entity that holds the field, by its ID in the World
    std::string field;          // "Type.field"
    EntityId was = noEntity;    // the ID the file named
};

// What loading a .scene file did. When `problem` is set, nothing was loaded: the World is as it
// was. Warnings are also written to the World's log sink, naming the entity.
struct SceneLoadResult {
    std::optional<std::string> problem;
    std::vector<Entity> entities; // created, in file order
    std::vector<std::string> warnings;
    // Entities that got a new ID because a loaded entity used theirs (srs.fr.2.65). In Edit mode
    // the Editor marks the scene as changed when this is not empty, so the new IDs are saved.
    std::vector<EntityIdChange> changedIds;
    std::vector<EmptiedReference> emptiedReferences;
    // The highest Editor ID the scene has used: the file's record, raised to the IDs its entities
    // have now. The Editor passes it back to saveScene() (srs.fr.2.63).
    EntityId highestId = noEntity;
    // The scene's Map Bounds (srs.fr.2.87), which the Editor also passes back to saveScene().
    std::optional<MapBounds> mapBounds;
};

// Writes the entities whose source scene is `scene` (srs.fr.2.84), with their components, field
// values and parent-child relations, as the text of a .scene file (srs.fr.2.19). Components of
// unregistered types are written back exactly as they were read (srs.fr.2.22). The file records
// the highest ID the scene has used: `highestUsed` (from its load) or its highest entity ID,
// whichever is higher (srs.fr.2.63). A reference to an entity outside the scene, which a scene
// file cannot keep, is written as empty, with a warning (srs.fr.2.66). Refused when one of the
// entities has a runtime-range ID (srs.fr.2.105).
[[nodiscard]] SceneSaveResult saveScene(const World& world, AssetId scene,
                                        EntityId highestUsed = noEntity,
                                        const std::optional<MapBounds>& mapBounds = {});

// Creates every entity of a .scene text with its saved ID, components, field values and
// parent-child relations; each gets `scene` as its source scene (srs.fr.2.20, 2.83). The whole
// file is checked first: invalid JSON, another format, a newer version, an entity without an
// Editor-range ID, two entities with one ID or a parent cycle refuses the load. An entity whose
// ID a loaded entity already uses gets a new ID, and every reference of the scene to it follows,
// with a warning naming the scene and both IDs (srs.fr.2.65); in Edit mode a failure to issue
// the new ID refuses the load. A reference to an entity that is not in the file is emptied with a
// warning (srs.fr.2.66). A component of an unregistered type is kept as a placeholder and logged
// (srs.fr.2.22); a field value that does not fit keeps the field's default and is logged.
SceneLoadResult loadScene(World& world, std::string_view text, AssetId scene,
                          const SceneLoadOptions& options = {});

// The highest ID a .scene text records: its `highestId`, or its highest entity ID when that is
// higher. Nothing for a text that is not a scene file, including one without `highestId`. For the
// Editor's watermark when a project opens (srs.fr.2.63).
[[nodiscard]] std::optional<EntityId> sceneHighestId(std::string_view text);

// The result of migrateSceneText().
struct SceneMigration {
    std::string text;                  // the scene text for the new registry
    std::vector<std::string> warnings; // one per value that was lost, naming entity and field
    bool changed = false;              // a field value was dropped
};

// Prepares the text of a scene saved with the registry `from` for loading with `to`, after the
// project scripts were rebuilt (srs.fr.2.42). For every component whose type both registries
// have, a field keeps its value only when `to` has a field of the same name and the same type
// (and enumeration or text capacity); the value of a removed or retyped field is dropped, so the
// load gives the field its default, with a warning naming the entity, the field and the old
// value. New fields get their defaults from the load. Components of types `to` lacks are left
// as they are: the load keeps them as placeholders (srs.fr.2.22). Text that is not a scene file
// is returned unchanged.
[[nodiscard]] SceneMigration migrateSceneText(std::string_view text, const TypeRegistry& from,
                                              const TypeRegistry& to);

// The same with files. Saving writes a temporary file next to `path` and then replaces `path`,
// so a failed write never leaves half a scene. Loading names the scene by its file name unless
// the options name it.
[[nodiscard]] SceneSaveResult saveSceneFile(const World& world, AssetId scene,
                                            const std::filesystem::path& path,
                                            EntityId highestUsed = noEntity,
                                            const std::optional<MapBounds>& mapBounds = {});
SceneLoadResult loadSceneFile(World& world, const std::filesystem::path& path, AssetId scene,
                              SceneLoadOptions options = {});

// One component's field values as text, written like a component of a scene file with a format
// name of its own: {"format": "aegis-component", "type": "BoxCollider", "fields": {...}}. The
// Inspector's Copy Component puts it on the clipboard (srs.fr.22.17).
[[nodiscard]] std::string componentText(const TypeRegistry& types, const ComponentTypeInfo& type,
                                        const void* component);
// The type name of such a text, or nothing when the text is not one.
[[nodiscard]] std::optional<std::string> componentTextType(std::string_view text);
// Writes the field values of such a text, which must be of type `type`, into `component`. A field
// the text lacks or cannot give keeps its value. False, changing nothing, for another text.
bool readComponentText(const TypeRegistry& types, const ComponentTypeInfo& type,
                       std::string_view text, void* component);

} // namespace engine
