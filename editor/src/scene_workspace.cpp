#include "editor/scene_workspace.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/entity_copy.hpp"
#include "engine/scene/scene_file.hpp"
#include <nlohmann/json.hpp>

namespace editor {

namespace {

constexpr const char* sceneExtension = ".scene";
constexpr const char* untitledName = "Untitled";

std::string readText(const std::filesystem::path& file, bool& ok) {
    std::ifstream in(file, std::ios::binary);
    ok = static_cast<bool>(in);
    return ok ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())
              : std::string();
}

std::filesystem::path withSceneExtension(std::filesystem::path path) {
    if (path.extension() != sceneExtension) {
        path += sceneExtension;
    }
    return path;
}

} // namespace

// --- RecentScenes ---

RecentScenes::RecentScenes(std::filesystem::path file)
    : file_(std::move(file)) {
    bool ok = false;
    const std::string text = readText(file_, ok);
    if (!ok) {
        return;
    }
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object() || !json.contains("scenes") ||
        !json["scenes"].is_array()) {
        return;
    }
    for (const nlohmann::json& entry : json["scenes"]) {
        if (entry.is_string() && entries_.size() < capacity &&
            std::find(entries_.begin(), entries_.end(), entry.get<std::string>()) ==
                entries_.end()) {
            entries_.push_back(entry.get<std::string>());
        }
    }
}

void RecentScenes::add(const std::string& name) {
    std::erase(entries_, name);
    entries_.insert(entries_.begin(), name);
    if (entries_.size() > capacity) {
        entries_.resize(capacity);
    }
    save();
}

void RecentScenes::remove(const std::string& name) {
    std::erase(entries_, name);
    save();
}

void RecentScenes::save() {
    lastError_.clear();
    std::error_code error;
    std::filesystem::create_directories(file_.parent_path(), error);
    nlohmann::json json = {{"scenes", entries_}};
    std::ofstream out(file_, std::ios::binary | std::ios::trunc);
    if (!out) {
        lastError_ = "cannot write " + file_.string();
        return;
    }
    out << json.dump(2) << "\n";
    if (!out) {
        lastError_ = "cannot write " + file_.string();
    }
}

// --- highestSceneIdIn ---

engine::EntityId highestSceneIdIn(const std::filesystem::path& root) {
    engine::EntityId highest = engine::noEntity;
    std::error_code error;
    std::filesystem::recursive_directory_iterator it(
        root, std::filesystem::directory_options::skip_permission_denied, error);
    if (error) {
        return highest;
    }
    for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(error)) {
        if (error) {
            break;
        }
        const std::filesystem::directory_entry& entry = *it;
        if (entry.is_directory(error) && entry.path().filename() == ".aegis") {
            it.disable_recursion_pending();
            continue;
        }
        if (!entry.is_regular_file(error) || entry.path().extension() != sceneExtension) {
            continue;
        }
        bool ok = false;
        const std::string text = readText(entry.path(), ok);
        if (const std::optional<engine::EntityId> id = engine::sceneHighestId(text);
            ok && id && *id > highest && *id <= engine::lastEditorEntityId) {
            highest = *id;
        }
    }
    return highest;
}

// --- SceneWorkspace ---

SceneWorkspace::SceneWorkspace(engine::World& world, engine::EditorIdAllocator& editorIds,
                               const ProjectPaths& paths, ISceneFileDialogs& dialogs,
                               RecentScenes& recent, EditorSession& session, ToastQueue& toasts)
    : world_(world)
    , editorIds_(editorIds)
    , paths_(paths)
    , dialogs_(dialogs)
    , recent_(recent)
    , session_(session)
    , toasts_(toasts) {
}

std::vector<engine::Entity> SceneWorkspace::sceneEntities() const {
    std::vector<engine::Entity> entities;
    if (!hasScene_) {
        return entities;
    }
    const auto& infos = world_.pool<engine::EntityInfoComponent>();
    std::vector<std::pair<engine::EntityId, engine::Entity>> byId;
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        if (infos.componentAt(pos).sourceScene == sceneId_) {
            byId.emplace_back(infos.idAt(pos), infos.entityAt(pos));
        }
    }
    std::sort(byId.begin(), byId.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    entities.reserve(byId.size());
    for (const auto& [id, entity] : byId) {
        entities.push_back(entity);
    }
    return entities;
}

void SceneWorkspace::markChanged() {
    if (hasScene_) {
        unsaved_ = true;
        sync();
    }
}

std::optional<engine::EntityId> SceneWorkspace::createEntity(NewEntityKind kind,
                                                             const Placement& placement) {
    if (!hasScene_) {
        return std::nullopt;
    }
    const engine::EditorIdResult id = editorIds_.next();
    if (id.problem) {
        toasts_.push({ToastKind::Error,
                      std::string("Could not create ") + defaultName(kind),
                      {*id.problem}});
        return std::nullopt;
    }
    const engine::Entity e = world_.createEntity(id.id);
    world_.get<engine::EntityInfoComponent>(e).sourceScene = sceneId_;
    buildNewEntity(world_, id.id, kind, placement);
    highestId_ = std::max(highestId_, id.id);
    markChanged();
    return id.id;
}

void SceneWorkspace::newScene() {
    runAfterUnsavedCheck([this] { createNewScene(); });
}

void SceneWorkspace::openScene() {
    // The picker comes first: cancelling it changes nothing, so there is nothing to check yet.
    const std::optional<std::filesystem::path> path =
        dialogs_.chooseSceneToOpen(paths_.assetsFolder());
    if (!path) {
        return;
    }
    runAfterUnsavedCheck([this, file = *path] { loadScene(file); });
}

void SceneWorkspace::openRecent(const std::string& name) {
    const std::filesystem::path path = paths_.fromAssetName(name);
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        recent_.remove(name);
        toasts_.push({ToastKind::Error, "Scene not found", {name}});
        return;
    }
    runAfterUnsavedCheck([this, path] { loadScene(path); });
}

bool SceneWorkspace::save() {
    if (!hasUnsavedChanges()) {
        return true;
    }
    const std::string name = displayName();
    const WriteOutcome outcome = writeScene(!scenePath_.has_value());
    const bool saved = outcome == WriteOutcome::Saved;
    reportSaveResult(saved ? 1 : 0, 1,
                     saved ? std::vector<std::string>{} : std::vector<std::string>{name});
    return saved;
}

void SceneWorkspace::saveAs() {
    if (!hasScene_) {
        return;
    }
    // A scene that was never saved has no file to keep apart from, so it keeps its IDs.
    if (!scenePath_) {
        const std::string name = displayName();
        const WriteOutcome outcome = writeScene(true);
        if (outcome != WriteOutcome::Cancelled) {
            const bool saved = outcome == WriteOutcome::Saved;
            reportSaveResult(saved ? 1 : 0, 1,
                             saved ? std::vector<std::string>{} : std::vector<std::string>{name});
        }
        return;
    }
    const std::optional<std::filesystem::path> chosen =
        dialogs_.chooseSceneToSave(scenePath_->parent_path(), scenePath_->filename().string());
    if (!chosen) {
        return;
    }
    const std::filesystem::path path = withSceneExtension(*chosen);
    const std::string assetName = paths_.assetName(path);
    const engine::AssetId newId = engine::assetIdFromName(assetName);
    if (newId == sceneId_) {
        // The same file: Save As to itself is a plain save.
        (void)save();
        return;
    }

    // Copies with new IDs and remapped references (srs.fr.2.85), so the new file and the old one
    // can be loaded together. Roots carry their descendants along.
    // In root order, so the copies keep it (DEC-89.1).
    std::vector<engine::Entity> roots;
    for (const engine::Entity e : world_.roots()) {
        if (world_.get<engine::EntityInfoComponent>(e).sourceScene == sceneId_) {
            roots.push_back(e);
        }
    }
    const engine::CopyResult copied =
        engine::copyEntities(world_, roots, engine::CopyOptions{newId, &editorIds_});
    if (copied.problem) {
        toasts_.push(
            {ToastKind::Error, "Could not save " + path.filename().string(), {*copied.problem}});
        return;
    }
    const std::optional<engine::MapBounds> mapBounds = mapBounds_;
    const engine::SceneSaveResult written =
        engine::saveSceneFile(world_, newId, path, engine::noEntity, mapBounds);
    if (written.problem) {
        for (const engine::Entity root : copied.roots) {
            if (world_.isAlive(root)) {
                world_.destroyEntity(root);
            }
        }
        toasts_.push(
            {ToastKind::Error, "Could not save " + path.filename().string(), {*written.problem}});
        return;
    }
    unloadScene();
    hasScene_ = true;
    sceneId_ = newId;
    scenePath_ = path;
    sceneName_ = path.stem().string();
    unsaved_ = false;
    highestId_ = engine::noEntity;
    for (const engine::EntityIdChange& change : copied.ids) {
        highestId_ = std::max(highestId_, change.to);
    }
    mapBounds_ = mapBounds;
    recent_.add(assetName);
    sync();
    toasts_.push({ToastKind::Info, "Saved", {}});
    notifyReplaced(copied.ids);
}

void SceneWorkspace::runAfterUnsavedCheck(std::function<void()> action) {
    if (!hasUnsavedChanges()) {
        action();
        return;
    }
    prompt_ = std::vector<std::string>{displayName()};
    pendingAction_ = std::move(action);
}

void SceneWorkspace::answerUnsavedPrompt(UnsavedChoice choice) {
    if (!prompt_) {
        return;
    }
    std::function<void()> action = std::move(pendingAction_);
    pendingAction_ = nullptr;
    prompt_.reset();
    switch (choice) {
    case UnsavedChoice::Save:
        // The action goes on only when every save succeeded (srs.fr.15.16, 15.21).
        if (save() && action) {
            action();
        }
        break;
    case UnsavedChoice::DontSave:
        // The action replaces or closes the scene, which discards the changes (srs.fr.15.17).
        if (action) {
            action();
        }
        break;
    case UnsavedChoice::Cancel:
        break;
    }
}

std::string SceneWorkspace::displayName() const {
    return scenePath_ ? paths_.assetName(*scenePath_) : sceneName_;
}

void SceneWorkspace::unloadScene() {
    if (!hasScene_) {
        return;
    }
    for (const engine::Entity e : sceneEntities()) {
        if (world_.isAlive(e)) {
            world_.destroyEntity(e);
        }
    }
    hasScene_ = false;
    unsaved_ = false;
    scenePath_.reset();
    sceneName_.clear();
    sceneId_ = engine::noAsset;
    highestId_ = engine::noEntity;
    mapBounds_.reset();
}

void SceneWorkspace::createNewScene() {
    const engine::EditorIdResult id = editorIds_.next();
    if (id.problem) {
        toasts_.push({ToastKind::Error, "Could not create the scene", {*id.problem}});
        return;
    }
    unloadScene();
    ++untitledCount_;
    hasScene_ = true;
    sceneName_ = untitledName;
    // Unique per session, so an unsaved scene never shares an asset ID with a file.
    sceneId_ = engine::assetIdFromName("untitled:" + std::to_string(untitledCount_));
    const engine::Entity camera = world_.createEntity(id.id);
    (void)world_.get<engine::NameComponent>(camera).name.assign("Camera");
    world_.get<engine::EntityInfoComponent>(camera).sourceScene = sceneId_;
    // The Camera's Position is the authored start point of the view (srs.fr.22.46).
    world_.add(camera, engine::PositionComponent{});
    world_.add(camera, engine::CameraComponent{});
    highestId_ = id.id;
    // Its Camera is in no file yet, so the new scene has unsaved changes (DEC-80.2).
    unsaved_ = true;
    sync();
    notifyReplaced({});
}

void SceneWorkspace::loadScene(const std::filesystem::path& path) {
    const std::string assetName = paths_.assetName(path);
    const engine::AssetId id = engine::assetIdFromName(assetName);
    bool ok = false;
    const std::string text = readText(path, ok);
    if (!ok) {
        toasts_.push({ToastKind::Error,
                      "Could not open " + path.filename().string(),
                      {"cannot read " + path.string()}});
        return;
    }
    // Check the whole file in a scratch World first, so a file that cannot load leaves the
    // loaded scene as it was.
    {
        engine::World scratch(world_.types());
        engine::EditorIdAllocator scratchIds(editorIds_.watermark());
        const engine::SceneLoadResult checked =
            engine::loadScene(scratch, text, id, {&scratchIds, path.filename().string()});
        if (checked.problem) {
            toasts_.push({ToastKind::Error,
                          "Could not open " + path.filename().string(),
                          {*checked.problem}});
            return;
        }
    }
    unloadScene();
    const engine::SceneLoadResult loaded =
        engine::loadScene(world_, text, id, {&editorIds_, path.filename().string()});
    if (loaded.problem) {
        toasts_.push(
            {ToastKind::Error, "Could not open " + path.filename().string(), {*loaded.problem}});
        sync();
        notifyReplaced({});
        return;
    }
    hasScene_ = true;
    sceneId_ = id;
    scenePath_ = path;
    sceneName_ = path.stem().string();
    highestId_ = loaded.highestId;
    mapBounds_ = loaded.mapBounds;
    // Entities that got new IDs must be saved with them (srs.fr.2.65).
    unsaved_ = !loaded.changedIds.empty();
    recent_.add(assetName);
    sync();
    notifyReplaced({});
}

void SceneWorkspace::setSceneId(engine::AssetId id) {
    for (const engine::Entity e : sceneEntities()) {
        world_.get<engine::EntityInfoComponent>(e).sourceScene = id;
    }
    sceneId_ = id;
}

SceneWorkspace::WriteOutcome SceneWorkspace::writeScene(bool askForPath) {
    std::filesystem::path path;
    if (askForPath) {
        // srs.fr.15.8: a scene that was never saved asks for its file name first.
        const std::optional<std::filesystem::path> chosen =
            dialogs_.chooseSceneToSave(paths_.assetsFolder(), sceneName_ + sceneExtension);
        if (!chosen) {
            return WriteOutcome::Cancelled;
        }
        path = withSceneExtension(*chosen);
    } else {
        path = *scenePath_;
    }
    const std::string assetName = paths_.assetName(path);
    const engine::AssetId oldId = sceneId_;
    const engine::AssetId newId = engine::assetIdFromName(assetName);
    setSceneId(newId);
    const engine::SceneSaveResult written =
        engine::saveSceneFile(world_, newId, path, highestId_, mapBounds_);
    if (written.problem) {
        setSceneId(oldId);
        // srs.fr.15.10: the reason, and the scene stays unsaved.
        toasts_.push(
            {ToastKind::Error, "Could not save " + path.filename().string(), {*written.problem}});
        return WriteOutcome::Failed;
    }
    for (const engine::Entity e : sceneEntities()) {
        highestId_ = std::max(highestId_, world_.idOf(e));
    }
    if (askForPath) {
        scenePath_ = path;
        sceneName_ = path.stem().string();
        recent_.add(assetName);
    }
    unsaved_ = false;
    sync();
    return WriteOutcome::Saved;
}

void SceneWorkspace::reportSaveResult(std::size_t saved, std::size_t total,
                                      const std::vector<std::string>& notSaved) {
    // srs.fr.15.23.
    if (saved == total) {
        toasts_.push({ToastKind::Info, "Saved", {}});
        return;
    }
    toasts_.push({ToastKind::Error,
                  "Saved " + std::to_string(saved) + " of " + std::to_string(total) + " \xC2\xB7 " +
                      std::to_string(total - saved) + " not saved",
                  notSaved});
}

SceneWorkspace::TypesReload SceneWorkspace::reloadTypes(const engine::TypeRegistry& types,
                                                        const std::function<void()>& resetWorld) {
    TypesReload result;
    if (!hasScene_) {
        resetWorld();
        result.applied = true;
        notifyReplaced({});
        return result;
    }
    const engine::SceneSaveResult saved = engine::saveScene(world_, sceneId_, highestId_);
    if (saved.problem) {
        result.problem = "the open scene cannot be kept: " + *saved.problem;
        return result;
    }
    engine::SceneMigration migrated = engine::migrateSceneText(saved.text, world_.types(), types);
    resetWorld();
    result.applied = true;
    result.warnings = std::move(migrated.warnings);
    const engine::SceneLoadResult loaded =
        engine::loadScene(world_, migrated.text, sceneId_, {&editorIds_, sceneName_});
    if (loaded.problem) {
        // Cannot happen with a text this World just wrote; the scene is empty now.
        result.problem = "the open scene could not be loaded back: " + *loaded.problem;
        unsaved_ = true;
    } else {
        highestId_ = std::max(highestId_, loaded.highestId);
        unsaved_ = unsaved_ || migrated.changed;
    }
    sync();
    notifyReplaced({});
    return result;
}

void SceneWorkspace::sync() {
    session_.setActiveScene(hasScene_ ? sceneName_ : std::string());
    session_.setUnsavedItems(hasUnsavedChanges() ? std::vector<std::string>{displayName()}
                                                 : std::vector<std::string>{});
}

void SceneWorkspace::notifyReplaced(const std::vector<engine::EntityIdChange>& remap) {
    if (sceneReplaced_) {
        sceneReplaced_(remap);
    }
}

} // namespace editor
