#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/chat_store.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/physics/layer_collisions.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace editor {

// The file that marks a folder as an Aegis project (srs.fr.13.19, 13.29).
inline constexpr const char* projectFileName = "aegis.project";

// Where an open project keeps its files. Window-free, so the tests and every later story use the
// same layout (DEC-80.1):
//   <root>/aegis.project   project ID, name, the Editor ID watermark (srs.fr.2.63), Rendering
//                          settings, tags and layers
//   <root>/Assets/         the project's assets; the scene file pickers start here
//   <root>/.aegis/user/    this user's settings, chats and recent scenes; ignored by git
//   <root>/Temp/           files the Editor makes and throws away, such as a build's staging
//                          folder (srs.fr.28.17); never needed to open the project (DEC-109.1)
class ProjectPaths final : public aegis::assistant::UserProjectPaths {
public:
    explicit ProjectPaths(std::filesystem::path root);

    [[nodiscard]] const std::filesystem::path& root() const { return root_; }
    [[nodiscard]] std::filesystem::path projectFile() const;
    [[nodiscard]] std::filesystem::path assetsFolder() const;
    // This user's own area of the project, which holds a `.gitignore` of `*` so that git never
    // picks it up even when the project's own `.gitignore` forgets it.
    [[nodiscard]] std::filesystem::path userLocalArea() const override;
    // The project's Temp folder (srs.fr.15.19, 28.17).
    [[nodiscard]] std::filesystem::path tempFolder() const;

    // The name an asset of the project goes by: its path relative to the root, with forward
    // slashes ("Assets/Level1.scene"), or the full path for a file outside the project.
    [[nodiscard]] std::string assetName(const std::filesystem::path& file) const;
    // The reverse of assetName().
    [[nodiscard]] std::filesystem::path fromAssetName(const std::string& name) const;

private:
    std::filesystem::path root_;
};

// The project's tags and layers (srs.fr.2.54, 2.55). An entity's tag is an index into `tags`
// (DEC-042 item 7) and its layer an index into `layers`. A new project has the tags Untagged,
// Obstacle and Player and the layer Default (srs.fr.2.81); Player comes last so that scenes saved
// with the Phase 1 list (Untagged, Obstacle) keep their tags (DEC-98.1). Unnamed layer slots are
// empty; the Tags and Layers tab (srs.fr.36.48) names them later.
struct TagsAndLayers {
    static constexpr std::size_t layerCount = engine::physics::layerCount;
    static constexpr std::size_t maxNameBytes = 64;

    std::vector<std::string> tags{"Untagged", "Obstacle", "Player"};
    std::array<std::string, layerCount> layers{"Default"};
    // Which layers collide (srs.fr.2.56); a run takes it when it starts.
    engine::physics::LayerCollisions collisions = engine::physics::everyLayerCollides();

    friend bool operator==(const TagsAndLayers&, const TagsAndLayers&) = default;
};

// Why `name` cannot be added to `labels`' tag list (srs.fr.22.6), or empty when it can: a tag name
// is 1 to 64 bytes, has no leading or trailing space and is not already in the list, whatever
// its letter case.
[[nodiscard]] std::string tagNameProblem(const TagsAndLayers& labels, std::string_view name);
// Why the layer slot `layer` cannot be named `name`, or empty when it can: the slot is Default,
// which cannot be renamed (srs.fr.2.81), or the name breaks the rules of a tag name among the
// other layers.
[[nodiscard]] std::string layerNameProblem(const TagsAndLayers& labels, std::size_t layer,
                                           std::string_view name);
// Untagged and Obstacle, and the layer Default, cannot be deleted (srs.fr.2.81).
[[nodiscard]] bool isBuiltInTag(engine::TagId tag);
[[nodiscard]] bool isBuiltInLayer(std::size_t layer);

// What `aegis.project` holds.
struct ProjectMetadata {
    std::string id;
    std::string name;
    // The highest Editor entity ID the project has issued (srs.fr.2.63).
    engine::EntityId editorIdWatermark = engine::noEntity;
    // The project's Rendering settings (srs.fr.27.5, US-4.2), kept as the `rendering` member.
    // A missing member or value gives the factory default (srs.fr.27.43); Project Settings >
    // Rendering (EP-27) edits them later.
    engine::rendering::RenderingSettings rendering;
    // The project's tag list, layer names and layer collision matrix (srs.fr.2.54 to 2.56), kept
    // as the `tags`, `layers` and `nonCollidingLayers` members. A missing or damaged member gives
    // the new-project lists (srs.fr.2.81).
    TagsAndLayers tagsAndLayers;
    // The user's manual order of the systems by name (srs.fr.25.3), kept as the `systemOrder`
    // member; empty, and no member, for the default order.
    std::vector<std::string> systemOrder;
};

struct ProjectMetadataResult {
    ProjectMetadata metadata;
    std::string error; // empty on success
    [[nodiscard]] bool succeeded() const { return error.empty(); }
};

[[nodiscard]] ProjectMetadataResult readProjectMetadata(const std::filesystem::path& file);
// Writes through a temporary file next to `file`, so a failed write never leaves half a file.
// Members this build does not know are kept. Returns the reason on failure, empty on success.
[[nodiscard]] std::string writeProjectMetadata(const std::filesystem::path& file,
                                               const ProjectMetadata& metadata);

// The result of addProjectTag(): the new tag, or why there is none.
struct AddTagResult {
    std::optional<engine::TagId> tag;
    std::string error; // empty on success
};

// Add Tag… (srs.fr.22.6): appends `name` to `metadata`'s tag list and writes `metadata` to
// `projectFile`. `metadata` changes only when the file was written.
[[nodiscard]] AddTagResult addProjectTag(const std::filesystem::path& projectFile,
                                         ProjectMetadata& metadata, std::string_view name);

// Writes `text` to `file` through a temporary file in the same folder, so a failed write never
// leaves half a file. Returns the reason on failure, empty on success.
[[nodiscard]] std::string writeFileAtomically(const std::filesystem::path& file,
                                              const std::string& text);

// A new random project ID: 32 hexadecimal digits.
[[nodiscard]] std::string makeProjectId();

struct OpenedProject {
    std::optional<ProjectPaths> paths; // set when the project is open
    ProjectMetadata metadata;
    bool created = false; // the folder had no aegis.project, so one was written
    std::string error;    // why the project could not be opened
};

// Opens the project in `folder` for the Editor's `--project` option (DEC-80.1). A folder without
// `aegis.project` (also one that does not exist yet) becomes a new project named after the
// folder, with an ID from `newProjectId`. Creates `Assets/` and the per-user area when missing.
// The Project Hub (EP-13) replaces the option later.
[[nodiscard]] OpenedProject
openProjectFolder(const std::filesystem::path& folder,
                  const std::function<std::string()>& newProjectId = makeProjectId);

} // namespace editor
