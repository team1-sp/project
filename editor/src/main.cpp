// Editor: the application that hosts the engine and owns its main window (DEC-048). Games,
// including the demo game, are built and run inside it; they never host the engine themselves.
// The main window has the menu bar, toolbar, panels and status bar of srs.fr.14.1 (US-14.1),
// drawn with Dear ImGui (DEC-063); the status bar shows the Editor's state (US-14.2) and the
// panels' contents come with their own stories. With a project open (DEC-80.1) the File menu
// creates, opens and saves scenes in the Editor's ECS World (US-15.1), and the project's Scripts/
// are built and loaded into it (US-2.7).
//
// Usage: editor [--project FOLDER] [--max-ticks N]
//   --project FOLDER  open the project in FOLDER (DEC-80.1); a folder without aegis.project
//                     becomes a new project. Without it no project is open. The Project Hub
//                     (EP-13) replaces this option later.
//   --max-ticks N     close the window after N ticks (1 to 1 000 000); without it, the editor
//                     runs until the window is closed
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "editor/ai_privacy_settings.hpp"
#include "editor/assistant_chat.hpp"
#include "editor/assistant_chat_services.hpp"
#include "editor/assistant_entry_points.hpp"
#include "editor/build_controller.hpp"
#include "editor/citation_navigation.hpp"
#include "editor/console_model.hpp"
#include "editor/editor_preferences.hpp"
#include "editor/editor_session.hpp"
#include "editor/entity_navigation.hpp"
#include "editor/external_code_editor.hpp"
#include "editor/field_editing.hpp"
#include "editor/game_view.hpp"
#include "editor/play_mode.hpp"
#include "editor/process_launcher.hpp"
#include "editor/project_paths.hpp"
#include "editor/question_consent.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/script_host.hpp"
#include "editor/scripts_build.hpp"
#include "editor/status_bar.hpp"
#include "editor/undo_history.hpp"
#include "engine/core/application.hpp"
#include "engine/core/executable_path.hpp"
#include "engine/core/keys.hpp"
#include "engine/core/leak_check.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/core/version.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_assets.hpp"
#include "engine/rendering_raylib/game_view_renderer.hpp"
#include "engine/rendering_raylib/imgui_renderer.hpp"
#include "engine/rendering_raylib/raylib_window.hpp"
#include "engine/rendering_raylib/scene_view_renderer.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scripting/script_library.hpp"
#ifdef AEGIS_WITH_GRPC_BRIDGE
#include "engine/bridge/grpc_agent_bridge.hpp"
#endif
#include "main_window_view.hpp"
#include "no_project_assistant.hpp"
#include "scene_file_dialogs.hpp"
#include "theme.hpp"

namespace {

constexpr engine::Tick largestMaxTicks = 1'000'000;

constexpr int exitCodeStartFailed = 1;
constexpr int exitCodeBadOption = 2;

class NoLatestRunSource final : public editor::ILatestRunSource {
public:
    [[nodiscard]] std::optional<editor::LatestRun> latestRun() const override {
        return std::nullopt;
    }
};

// Play mode's hold on the game loop: the running Application's pause, resume and step.
class AppLoopControl final : public editor::IGameLoopControl {
public:
    explicit AppLoopControl(engine::Application*& app)
        : app_(app) {}
    bool requestPause() override { return app_ != nullptr && app_->requestPause(); }
    bool resume() override { return app_ != nullptr && app_->resume(); }
    bool requestStep() override { return app_ != nullptr && app_->requestStep(); }

private:
    engine::Application*& app_;
};

// The Editor's render frame: the main window through Dear ImGui, inside which the Game view
// (US-20.1) and the Scene view (US-19.1) draw the World. Their images are released before Dear
// ImGui and the window.
class EditorFrameRenderer final : public engine::IFrameRenderer {
public:
    EditorFrameRenderer(engine::rendering_raylib::ImGuiRenderer& ui,
                        std::optional<engine::rendering_raylib::GameViewRenderer>& gameView,
                        std::optional<engine::rendering_raylib::SceneViewRenderer>& sceneView)
        : ui_(ui)
        , gameView_(gameView)
        , sceneView_(sceneView) {}

    // Runs at the start of every render frame, before anything is drawn.
    void setBeforeFrame(std::function<void()> beforeFrame) {
        beforeFrame_ = std::move(beforeFrame);
    }

    void renderFrame() override {
        if (beforeFrame_) {
            beforeFrame_();
        }
        ui_.renderFrame();
    }
    void releaseGraphics() override {
        if (gameView_) {
            gameView_->releaseGraphics();
        }
        if (sceneView_) {
            sceneView_->releaseGraphics();
        }
        ui_.releaseGraphics();
    }

private:
    engine::rendering_raylib::ImGuiRenderer& ui_;
    std::optional<engine::rendering_raylib::GameViewRenderer>& gameView_;
    std::optional<engine::rendering_raylib::SceneViewRenderer>& sceneView_;
    std::function<void()> beforeFrame_;
};

// The game loop's simulation: Play mode when a project is open, otherwise nothing runs.
class EditorSimulation final : public engine::ISimulation {
public:
    void runPhase(engine::TickPhase phase, const engine::TickContext& context) override {
        if (play != nullptr) {
            play->runPhase(phase, context);
        }
    }

    editor::PlayMode* play = nullptr;
};

// Fills `config` and `projectFolder` from the command line. Returns false, after naming the
// option on the standard error output, when an option is unknown or its value is not valid.
bool parseOptions(int argc, char** argv, engine::ApplicationConfig& config,
                  std::optional<std::filesystem::path>& projectFolder) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        if (option == "--project" && i + 1 < argc) {
            projectFolder = std::filesystem::path(argv[++i]);
        } else if (option == "--max-ticks" && i + 1 < argc) {
            const std::string_view text(argv[++i]);
            std::uint64_t value = 0;
            const char* const end = text.data() + text.size();
            const std::from_chars_result parsed = std::from_chars(text.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || value < 1 ||
                value > largestMaxTicks) {
                std::fprintf(stderr, "error: --max-ticks needs a whole number from 1 to 1000000\n");
                return false;
            }
            config.maxTicks = value;
        } else {
            std::fprintf(stderr, "error: unknown or incomplete option %s\n", argv[i]);
            return false;
        }
    }
    return true;
}

// The Aegis player that Build copies as the game's executable (DEC-109.1): built next to the
// editor executable.
std::filesystem::path aegisPlayerPath() {
    const std::filesystem::path editorExecutable = engine::currentExecutablePath();
    if (editorExecutable.empty()) {
        return {};
    }
#ifdef _WIN32
    return editorExecutable.parent_path() / "aegis_player.exe";
#else
    return editorExecutable.parent_path() / "aegis_player";
#endif
}

std::string configuredCodeEditor() {
#ifdef _WIN32
    char* value = nullptr;
    std::size_t valueSize = 0;
    const errno_t result = _dupenv_s(&value, &valueSize, "AEGIS_CODE_EDITOR");
    std::string executable = result == 0 && value != nullptr ? value : "code";
    std::free(value);
    return executable;
#else
    const char* value = std::getenv("AEGIS_CODE_EDITOR");
    return value != nullptr ? value : "code";
#endif
}

// The AI service connection behind AI and Privacy (US-33.5): the gRPC AgentBridge when the build
// has it, otherwise none, so Test Connection reports the service as unavailable.
std::unique_ptr<engine::bridge::AgentBridge> makeAgentBridge(const std::string& address) {
#ifdef AEGIS_WITH_GRPC_BRIDGE
    return engine::bridge::makeGrpcAgentBridge(address);
#else
    (void)address;
    return nullptr;
#endif
}

// What an open project adds to the Editor: its folders, this user's AI settings in the
// project's per-user area (US-33.5), the Editor ID watermark kept in aegis.project
// (srs.fr.2.63) and the recent scenes (srs.fr.15.4).
// The project's image files as Sprite assets for the Inspector's pickers (srs.fr.22.26) and for
// the Scene and Game views, until the asset database of EP-23 (DEC-100.1).
class EditorAssets final : public editor::IAssetCatalog {
public:
    EditorAssets(std::filesystem::path root, engine::rendering::MapSpriteAssets& sprites)
        : catalog_(std::move(root))
        , sprites_(sprites) {
        registerSprites();
    }
    [[nodiscard]] std::vector<editor::AssetChoice> assetsOf(engine::AssetKind kind) const override {
        return catalog_.assetsOf(kind);
    }
    [[nodiscard]] std::optional<editor::AssetChoice> find(engine::AssetId id) const override {
        return catalog_.find(id);
    }
    void refresh() override {
        catalog_.refresh();
        registerSprites();
    }

private:
    void registerSprites() {
        for (const editor::AssetChoice& sprite : catalog_.assetsOf(engine::AssetKind::Sprite)) {
            if (!sprites_.imagePathOf(sprite.id)) {
                (void)sprites_.add(sprite.name, catalog_.pathOf(sprite).string());
            }
        }
    }

    editor::ProjectAssetCatalog catalog_;
    engine::rendering::MapSpriteAssets& sprites_;
};

editor::AiPrivacySettings newProjectAiSettings(const std::string& serviceAddress) {
    editor::AiPrivacySettings settings;
    settings.serviceAddress = serviceAddress;
    return settings;
}

struct OpenProject {
    OpenProject(editor::ProjectPaths projectPaths, editor::ProjectMetadata projectMetadata,
                const std::string& defaultAiServiceAddress)
        : paths(std::move(projectPaths))
        , metadata(std::move(projectMetadata))
        , aiSettingsStore(paths.userLocalArea(), newProjectAiSettings(defaultAiServiceAddress))
        , aiRequests([](std::string address) { return makeAgentBridge(address); })
        , aiSettings(aiSettingsStore, aiRequests)
        , editorIds(metadata.editorIdWatermark,
                    [this](engine::EntityId watermark) {
                        editor::ProjectMetadata updated = metadata;
                        updated.editorIdWatermark = watermark;
                        const std::string problem =
                            editor::writeProjectMetadata(paths.projectFile(), updated);
                        if (!problem.empty()) {
                            return false;
                        }
                        metadata = std::move(updated);
                        return true;
                    })
        , recentScenes(paths.userLocalArea() / "recent-scenes.json") {
        // The watermark is at least the highest ID any scene of the project records.
        editorIds.raiseTo(editor::highestSceneIdIn(paths.root()));
    }

    editor::ProjectPaths paths;
    editor::ProjectMetadata metadata;
    editor::AiPrivacySettingsStore aiSettingsStore;
    editor::AgentBridgeRequestRunner aiRequests;
    editor::AiPrivacySettingsController aiSettings;
    engine::EditorIdAllocator editorIds;
    editor::RecentScenes recentScenes;
};

} // namespace

int main(int argc, char** argv) {
    engine::enableLeakReportAtExit();

    engine::ApplicationConfig config;
    std::optional<std::filesystem::path> projectFolder;
    if (!parseOptions(argc, argv, config, projectFolder)) {
        return exitCodeBadOption;
    }

    // The Editor's per-user preferences (DEC-201.5): UI scale, auto-scaling and where the main
    // window was. A missing or damaged file gives the defaults.
    editor::EditorPreferencesStore preferences(editor::editorSettingsFile(
        editor::currentSettingsPlatform(), editor::processEnvironment()));
    if (!preferences.load()) {
        std::printf("Could not read the editor settings; using the defaults.\n");
    }

    editor::EditorSession session;
    std::unique_ptr<OpenProject> project;
    std::string projectMessage;
    if (projectFolder) {
        editor::OpenedProject opened = editor::openProjectFolder(*projectFolder);
        if (!opened.paths) {
            std::fprintf(stderr, "error: %s\n", opened.error.c_str());
            return exitCodeStartFailed;
        }
        session.openProject(opened.metadata.name);
        projectMessage = (opened.created ? "Created project " : "Opened project ") +
                         opened.metadata.name + " in " + opened.paths->root().string();
        project =
            std::make_unique<OpenProject>(std::move(*opened.paths), std::move(opened.metadata),
                                          preferences.preferences().defaultAiServiceAddress);
    }

    // What the status bar shows (srs.fr.14.7 to 14.11); the Console, Play mode, scene, AI
    // service, telemetry and debug flag stories fill it in.
    editor::EditorStatus status;
    engine::Application* runningApp = nullptr;
    editor::ConsoleModel console(status, [&runningApp] {
        if (runningApp != nullptr) {
            (void)runningApp->requestPause();
        }
    });
    editor::ProcessExternalCodeEditor externalEditor(configuredCodeEditor());
    editor::EntityNavigation selection;
    NoLatestRunSource latestRun;
    editor::ToastQueue toasts;

    // AI Assistant chat (US-33.2) over US-11.1's GroundedAssistant and US-11.2's ChatStore. Chats
    // live in the open project's per-user area. Every question passes the service-state and
    // consent rules (US-33.4) and goes to the service of the project's AI and Privacy settings;
    // without a project the service is offline and nothing is sent.
    const editor::no_project::NoUserArea noChatArea;
    aegis::assistant::ChatStore chatStore(
        project ? static_cast<const aegis::assistant::UserProjectPaths&>(project->paths)
                : noChatArea);
    editor::no_project::AssistantSources assistantSources =
        project ? editor::no_project::AssistantSources(project->paths.root())
                : editor::no_project::AssistantSources();
    if (project) {
        assistantSources.graph.setLabels(project->metadata.tagsAndLayers);
    }
    editor::AiPrivacySettingsController* const aiSettings =
        project ? &project->aiSettings : nullptr;
    editor::ServiceQuestionSender serviceSender(chatStore, aiSettings, assistantSources.view(),
                                                makeAgentBridge);
    editor::ConsentingQuestionSender chatSender(aiSettings, assistantSources.view(), serviceSender,
                                                toasts);
    const editor::ChatStoreLoader chatLoader(chatStore);
    const editor::EditorContextItemProvider chatItems(
        selection, latestRun, console, assistantSources.graph, *assistantSources.scripts,
        assistantSources.graph);
    const editor::GroundedContextSizeEstimator chatSizes(assistantSources.view());
    unsigned int chatCounter = 0;
    editor::AssistantChat assistantChat(
        chatSender, chatLoader, chatItems, chatSizes, [&chatCounter] {
            return editor::makeChatId(std::chrono::system_clock::now(), ++chatCounter);
        });
    editor::ChatEntryPointSender questions(assistantChat);
    editor::ProjectSettingsState projectSettings;
    editor::AssistantEntryPoints assistant(selection, latestRun, questions, projectSettings);
    if (aiSettings != nullptr) {
        aiSettings->projectOpened();
    }

    config.window.widthPixels = 1280;
    config.window.heightPixels = 720;
    config.window.title = session.mainWindowTitle();
    // srs.fr.14.42: the main window is resizable, so the title bar's Maximize button works; it
    // keeps at least the size the Default layout needs. It opens where it was last closed, moved
    // onto a monitor if needed, and maximized if it was; never fullscreen (srs.fr.14.45,
    // DEC-201.4).
    config.window.resizable = true;
    config.window.minWidthPixels = 960;
    config.window.minHeightPixels = 540;
    config.window.placement = preferences.preferences().window;
    // Escape stops a headless run in the Editor (D-06); it must not close the main window.
    config.window.escapeClosesWindow = false;
    // Closing the main window applies the unsaved-changes check first (srs.fr.14.3).
    config.confirmClose = [&session] { return session.confirmClose(); };
    config.logSink = &console;

    const engine::Version version = engine::engineVersion();
    std::printf("editor %d.%d.%d\n", version.major, version.minor, version.patch);
    if (!projectMessage.empty()) {
        std::printf("%s\n", projectMessage.c_str());
    }

    // The open project's scripts (US-2.7): the last built library loads before the World exists,
    // so the scene loads with its script components; the build at project open and the builds
    // after a saved script file reload them (DEC-200.1, DEC-200.2).
    editor::SystemCommandRunner commandRunner;
    std::optional<editor::ScriptHost> scripts;
    std::unique_ptr<engine::scripting::GameTypes> standardTypes;
    if (project) {
        const editor::ScriptsSdkResult sdk = editor::readScriptsSdk(AEGIS_SCRIPT_SDK_FILE);
        scripts.emplace(editor::scriptsLayout(project->paths), sdk.sdk, sdk.problem, commandRunner,
                        console);
        scripts->loadLastBuild();
    } else {
        standardTypes = engine::scripting::GameTypes::standard();
    }
    const engine::scripting::GameTypes& startTypes = scripts ? scripts->current() : *standardTypes;

    // The physics of Play mode (US-3.21): each Play makes a Box2D world with the project's
    // layer collision matrix as it is then (srs.fr.2.56). Until the Project Settings Physics tab
    // (US-27.2) adds the other Physics settings to the project, every project uses their defaults
    // (srs.fr.27.43, DEC-465.1). Declared before the World,
    // which it observes.
    engine::physics_sync::PhysicsRuntime physics(
        [&console, &project]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            engine::physics_box2d::Box2DPhysicsConfig physicsConfig;
            if (project) {
                physicsConfig.layerCollisions = project->metadata.tagsAndLayers.collisions;
            }
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(physicsConfig,
                                                                                &console);
        },
        &console);

    // The Editor's ECS World holds the loaded scene (US-15.1). Its systems run only in Play mode
    // (US-17.2): the input systems, the project scripts' gameplay systems and physics.
    engine::World world(startTypes.types());
    // The assistant reads the selected entity from this World (DEC-484.1).
    assistantSources.graph.attach(world);
    world.setLogSink(&console);
    physics.observe(world);
    editor::addGameSystems(world, startTypes, &physics);
    AppLoopControl loopControl(runningApp);
    EditorSimulation simulation;

    std::optional<editor::NativeSceneFileDialogs> fileDialogs;
    std::optional<editor::SceneWorkspace> scenes;
    std::optional<editor::UndoHistory> undoHistory;
    std::optional<editor::PlayMode> playMode;
    editor::SystemProcessLauncher processes;
    std::optional<editor::BuildController> build;
    if (project) {
        fileDialogs.emplace();
        scenes.emplace(world, project->editorIds, project->paths, *fileDialogs,
                       project->recentScenes, session, toasts);
        undoHistory.emplace(world, *scenes);
        // A replaced scene leaves nothing selected (srs.fr.15.3) and clears or, after Save As,
        // remaps the undo history (srs.fr.16.5).
        scenes->onSceneReplaced(
            [&selection, &undoHistory](const std::vector<engine::EntityIdChange>& remap) {
                selection.clear();
                undoHistory->sceneReplaced(remap);
            });
        playMode.emplace(world, *scenes, loopControl, status, console, toasts,
                         editor::PlayMode::HasCompileErrors{}, &physics);
        simulation.play = &*playMode;
        // Build Settings and Build (US-28.1).
        build.emplace(project->paths, project->metadata, aegisPlayerPath(), *scenes, session,
                      *fileDialogs, processes, toasts);
        // A built game gets the scripts library too (DEC-200.4).
        build->setScriptsLibrary([layout = editor::scriptsLayout(project->paths)] {
            return editor::hasCompiledSources(editor::snapshotScripts(layout.sources))
                       ? layout.library
                       : std::filesystem::path();
        });
        // srs.fr.2.41: a reload keeps the open scene and never happens during Play mode.
        scripts->setApplyTypes(
            [&world, &scenes, &console, &physics](const engine::scripting::GameTypes& t) {
                return editor::applyScriptTypes(world, *scenes, t, console, &physics);
            });
        scripts->setIsPlaying([&playMode] { return playMode && playMode->isPlaying(); });
        scripts->requestBuild();
    }

    // The Game view (US-20.1) draws the World with the project's Rendering settings, and the main
    // window's frame rate follows them (srs.fr.4.10, DEC-59.1), since the Game view is drawn in
    // the main window's render frames. Until the asset database (EP-23), the sprites are the
    // image files of the project's Assets folder, which the Inspector's asset pickers list
    // (DEC-100.1); an image added later is drawn once a picker has read the folder again.
    editor::GameViewModel gameView;
    engine::rendering::MapSpriteAssets spriteAssets;
    std::optional<EditorAssets> assets;
    if (project) {
        assets.emplace(project->paths.root(), spriteAssets);
    }
    engine::rendering::SceneOrder sceneOrder;
    std::optional<engine::rendering_raylib::GameViewRenderer> gameRenderer;
    std::optional<engine::rendering_raylib::SceneViewRenderer> sceneRenderer;
    const engine::rendering::RenderingSettings rendering =
        project ? project->metadata.rendering : engine::rendering::RenderingSettings{};
    if (project) {
        engine::rendering::applyFrameRate(rendering, config.window);
        engine::rendering_raylib::SpriteRendererOptions options;
        options.settings = rendering;
        gameRenderer.emplace(world, spriteAssets, sceneOrder, &console, options);
        gameRenderer->observe(world);
        // The Scene view (US-19.1) draws the same sprites; it logs nothing, so a missing image
        // is reported once, by the Game view.
        sceneRenderer.emplace(world, spriteAssets, sceneOrder, nullptr, options);
    }
    // srs.fr.20.8: the game gets the keyboard only while the Game view has captured it.
    config.acceptKey = [&gameView](const engine::KeyEvent& event) {
        return gameView.acceptKey(event);
    };
    config.hasKeyboard = [&gameView] { return gameView.keyboardCaptured(); };

    editor::MainWindowView mainWindow(
        session, status, console, assistant, assistantChat, projectSettings, externalEditor,
        selection, [&runningApp] { runningApp->requestClose(); },
        [&runningApp](const std::string& title) { runningApp->setWindowTitle(title); }, aiSettings);
    mainWindow.setConsent(&chatSender);
    mainWindow.setToggleFullscreen(
        [&runningApp] { (void)runningApp->toggleBorderlessFullscreen(); });
    mainWindow.setPreferences(&preferences, [&runningApp] { return runningApp->windowState(); });
    mainWindow.setLauncher(&processes);
    mainWindow.setAssetCatalog(assets ? &*assets : nullptr);
    editor::NoRecordedRuns recordedRuns;
    editor::CitationNavigator citations(assistantSources.graph, *assistantSources.scripts,
                                        project ? project->paths.root() : std::filesystem::path(),
                                        recordedRuns, selection, externalEditor, toasts);
    mainWindow.setCitations(&citations);
    mainWindow.setScenes(scenes ? &*scenes : nullptr, &toasts);
    mainWindow.setUndoHistory(undoHistory ? &*undoHistory : nullptr);
    mainWindow.setPlayMode(playMode ? &*playMode : nullptr);
    mainWindow.setSelection(&selection);
    mainWindow.setBuild(build ? &*build : nullptr);
    mainWindow.setGameView(project ? &gameView : nullptr, gameRenderer ? &*gameRenderer : nullptr,
                           &sceneOrder, rendering);
    mainWindow.setSceneViewRenderer(sceneRenderer ? &*sceneRenderer : nullptr);
    // The Inspector's Tag ▾ and Layer ▾ (US-22.1); Add Tag… writes aegis.project (srs.fr.22.6).
    if (project) {
        mainWindow.setTagsAndLayers(
            &project->metadata.tagsAndLayers, [&open = *project](std::string_view name) {
                return editor::addProjectTag(open.paths.projectFile(), open.metadata, name);
            });
    }
    engine::rendering_raylib::ImGuiRenderer ui([&mainWindow] { mainWindow.draw(); },
                                               editor::applyTheme);
    EditorFrameRenderer renderer(ui, gameRenderer, sceneRenderer);
    // Between render frames the scripts are checked: a saved file, a finished build, a reload.
    if (scripts) {
        renderer.setBeforeFrame([&scripts] { scripts->poll(editor::ScriptHost::Clock::now()); });
    }

    engine::Application app(simulation, renderer, engine::rendering_raylib::RaylibWindow::open);
    runningApp = &app;
    if (!app.init(config)) {
        return exitCodeStartFailed;
    }
    const int exitCode = app.run();
    // The last change, such as the window's last move, is written even if its delay has not
    // passed (DEC-201.5).
    if (!preferences.saveNow()) {
        std::printf("%s\n", preferences.lastError().c_str());
    }
    app.shutdown();
    return exitCode;
}
