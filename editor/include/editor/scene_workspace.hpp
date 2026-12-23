#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "editor/editor_session.hpp"
#include "editor/entity_creation.hpp"
#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/scene/editor_ids.hpp"

namespace engine {
class TypeRegistry;
class World;
} // namespace engine

namespace editor {

// A short message in the corner of the main window (US-35.3 brings the full toast behaviour).
enum class ToastKind { Info, Error };

struct Toast {
    ToastKind kind = ToastKind::Info;
    std::string text;
    // Further lines, such as the items that were not saved (srs.fr.15.23).
    std::vector<std::string> details;

    friend bool operator==(const Toast&, const Toast&) = default;
};

// Toasts waiting to be shown. The view takes them each frame and decides how long they stay.
class ToastQueue {
public:
    void push(Toast toast) { pending_.push_back(std::move(toast)); }
    [[nodiscard]] std::vector<Toast> takePending() {
        std::vector<Toast> taken;
        taken.swap(pending_);
        return taken;
    }

private:
    std::vector<Toast> pending_;
};

// The operating system's file pickers for scenes (srs.fr.15.2, 15.9). Both return nothing when
// the user cancels. The editor executable implements it with nativefiledialog-extended
// (DEC-80.3); tests use a fake.
class ISceneFileDialogs {
public:
    virtual ~ISceneFileDialogs() = default;
    // A `.scene` file to open, starting in `folder`.
    [[nodiscard]] virtual std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& folder) = 0;
    // Where to save a scene, starting in `folder` with `defaultName` ("Untitled.scene").
    [[nodiscard]] virtual std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& folder, const std::string& defaultName) = 0;
};

// File > Open Recent (srs.fr.15.4): the last opened scenes, most recent first, by asset name,
// kept in the project's per-user area (DEC-80.2).
class RecentScenes {
public:
    static constexpr std::size_t capacity = 10;

    // Reads `file` if it exists; a missing or damaged file gives an empty list.
    explicit RecentScenes(std::filesystem::path file);

    [[nodiscard]] const std::vector<std::string>& entries() const { return entries_; }
    // Puts `name` first, removing an older entry for it and anything past the capacity.
    void add(const std::string& name);
    void remove(const std::string& name);
    // Why the list could not be written by the last change; empty when it was.
    [[nodiscard]] const std::string& lastError() const { return lastError_; }

private:
    void save();

    std::filesystem::path file_;
    std::vector<std::string> entries_;
    std::string lastError_;
};

// The answers of the Unsaved Changes dialog (F-01; srs.fr.15.16 to 15.18).
enum class UnsavedChoice { Save, DontSave, Cancel };

// The highest entity ID any `.scene` file under `root` records (srs.fr.2.63), for the project's
// watermark when it opens. Skips the per-user area and files that are not scene files.
[[nodiscard]] engine::EntityId highestSceneIdIn(const std::filesystem::path& root);

// The Editor's loaded scene and the File menu's scene commands (US-15.1, srs.fr.15.1 to 15.10),
// without a window. Increment 1 loads one scene at a time, so the items with unsaved changes
// (srs.fr.15.24) are that scene or nothing. The World, allocator, paths, dialogs, recent list,
// session and toasts must outlive it.
class SceneWorkspace {
public:
    SceneWorkspace(engine::World& world, engine::EditorIdAllocator& editorIds,
                   const ProjectPaths& paths, ISceneFileDialogs& dialogs, RecentScenes& recent,
                   EditorSession& session, ToastQueue& toasts);

    // Called after New Scene, Open Scene, Open Recent or Save As replaced the loaded scene's
    // entities, so the Hierarchy, Scene view, Inspector and selection refresh (srs.fr.15.3). It
    // gets the old-to-new entity IDs when Save As gave new IDs (srs.fr.2.85), otherwise nothing.
    using SceneReplaced = std::function<void(const std::vector<engine::EntityIdChange>& remap)>;
    void onSceneReplaced(SceneReplaced callback) { sceneReplaced_ = std::move(callback); }

    [[nodiscard]] bool hasScene() const { return hasScene_; }
    // The World that holds the loaded scene, for the panels that show and edit it (US-18.x).
    [[nodiscard]] engine::World& world() { return world_; }
    [[nodiscard]] const engine::World& world() const { return world_; }
    // "Level1" for Assets/Level1.scene, "Untitled" for a scene that was never saved.
    [[nodiscard]] const std::string& sceneName() const { return sceneName_; }
    [[nodiscard]] const std::optional<std::filesystem::path>& scenePath() const {
        return scenePath_;
    }
    [[nodiscard]] engine::AssetId sceneId() const { return sceneId_; }
    [[nodiscard]] bool hasUnsavedChanges() const { return hasScene_ && unsaved_; }
    // The loaded scene's entities, in ascending ID.
    [[nodiscard]] std::vector<engine::Entity> sceneEntities() const;
    // For the editing stories: the loaded scene now differs from its file.
    void markChanged();
    // The Entity menu (US-21.1): creates a `kind` entity in the loaded scene with the next Editor
    // ID, at `placement` (srs.fr.21.13), and marks the scene changed. Nothing when no scene is
    // loaded or no Editor ID is left (a toast says why).
    std::optional<engine::EntityId> createEntity(NewEntityKind kind, const Placement& placement);

    // What reloadTypes() did.
    struct TypesReload {
        bool applied = false;              // the World now uses the new types
        std::string problem;               // why it did not, or what went wrong after
        std::vector<std::string> warnings; // values lost to changed fields (srs.fr.2.42)
    };
    // The project scripts were rebuilt (srs.fr.2.41): saves the loaded scene with the World's
    // current types, calls `resetWorld`, which must give the World `types` and its systems
    // (World::reset()), and loads the scene back with the same entity IDs, migrating the field
    // values of changed component types (srs.fr.2.42). The unsaved flag stays, and is set when a
    // value was lost; the selection and undo history are cleared like after Open Scene, because
    // their component data has the old layouts. Refused, leaving the World as it was, when the
    // scene cannot be saved.
    TypesReload reloadTypes(const engine::TypeRegistry& types,
                            const std::function<void()>& resetWorld);

    // File > New Scene, Ctrl+N (srs.fr.15.1).
    void newScene();
    // File > Open Scene..., Ctrl+O (srs.fr.15.2, 15.3).
    void openScene();
    // File > Open Recent > `name` (srs.fr.15.4, 15.5).
    void openRecent(const std::string& name);
    [[nodiscard]] const std::vector<std::string>& recentScenes() const { return recent_.entries(); }
    // File > Save, Ctrl+S (srs.fr.15.7, 15.8, 15.10, 15.23). Returns true when every item with
    // unsaved changes was saved (also when there was none).
    bool save();
    // File > Save As..., Ctrl+Shift+S (srs.fr.15.9).
    void saveAs();

    // The unsaved-changes check of srs.fr.15.22: runs `action` now when nothing is unsaved,
    // otherwise asks for the Unsaved Changes dialog and runs it after the user's answer.
    void runAfterUnsavedCheck(std::function<void()> action);
    // The items the Unsaved Changes dialog lists while it is asked for; nothing otherwise.
    [[nodiscard]] const std::optional<std::vector<std::string>>& unsavedPrompt() const {
        return prompt_;
    }
    void answerUnsavedPrompt(UnsavedChoice choice);

private:
    enum class WriteOutcome { Saved, Failed, Cancelled };

    [[nodiscard]] std::string displayName() const;
    void unloadScene();
    void createNewScene();
    void loadScene(const std::filesystem::path& path);
    void setSceneId(engine::AssetId id);
    WriteOutcome writeScene(bool askForPath);
    void reportSaveResult(std::size_t saved, std::size_t total,
                          const std::vector<std::string>& notSaved);
    void sync();
    void notifyReplaced(const std::vector<engine::EntityIdChange>& remap);

    engine::World& world_;
    engine::EditorIdAllocator& editorIds_;
    const ProjectPaths& paths_;
    ISceneFileDialogs& dialogs_;
    RecentScenes& recent_;
    EditorSession& session_;
    ToastQueue& toasts_;
    SceneReplaced sceneReplaced_;

    bool hasScene_ = false;
    bool unsaved_ = false;
    std::string sceneName_;
    std::optional<std::filesystem::path> scenePath_;
    engine::AssetId sceneId_ = engine::noAsset;
    // The highest Editor ID the scene has used (srs.fr.2.63), passed back to each save.
    engine::EntityId highestId_ = engine::noEntity;
    unsigned int untitledCount_ = 0;

    std::optional<std::vector<std::string>> prompt_;
    std::function<void()> pendingAction_;
};

} // namespace editor
