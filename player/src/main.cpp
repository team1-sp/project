// Aegis player: the program a built game runs (US-28.1, DEC-109.1). Build copies it into the
// output folder as <Game>.exe next to Data/game.json and the build's scenes. It loads the first
// scene of the build (srs.fr.28.2) and runs it with the same systems as the Editor's Play mode,
// physics included (US-3.21), drawn with the project's Rendering settings. A development build
// (srs.fr.28.5) shows the stats overlay and writes the log to the standard output (a console window
// on Windows); any other build writes no log and, on Windows, has no console window.
//
// Usage: <Game> [--data FOLDER] [--max-ticks N]
//   --data FOLDER  read the game from FOLDER instead of the Data folder next to the executable
//   --max-ticks N  close after N ticks (1 to 1 000 000), for tests
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "engine/core/application.hpp"
#include "engine/core/executable_path.hpp"
#include "engine/core/frame_renderer.hpp"
#include "engine/core/logging.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/game_manifest.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_assets.hpp"
#include "engine/rendering_raylib/raylib_window.hpp"
#include "engine/rendering_raylib/sprite_renderer.hpp"
#include "engine/rendering_raylib/text_overlay_renderer.hpp"
#include "engine/scene/scene_file.hpp"
#include "engine/scripting/script_library.hpp"
#include "platform.hpp"

namespace {

constexpr int exitCodeStartFailed = 1;
constexpr int exitCodeBadOption = 2;
constexpr engine::Tick largestMaxTicks = 1'000'000;

// A development build's log output (srs.fr.28.5).
class StandardOutputLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override {
        std::printf("%s: %s\n", engine::logSeverityName(entry.severity), entry.message.c_str());
        std::fflush(stdout);
    }
};

// Any other build writes no log.
class NoLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry /*entry*/) override {}
};

// The stats overlay of a development build: FPS and render frame time averaged over half a
// second, the tick and the entity count.
class StatsOverlay {
public:
    StatsOverlay(const engine::World& world, const engine::Application*& app)
        : world_(world)
        , app_(app) {}

    std::vector<std::string> lines() {
        using Clock = std::chrono::steady_clock;
        const Clock::time_point now = Clock::now();
        if (last_) {
            windowSeconds_ += std::chrono::duration<double>(now - *last_).count();
            ++windowFrames_;
            if (windowSeconds_ >= 0.5) {
                fps_ = static_cast<double>(windowFrames_) / windowSeconds_;
                frameMs_ = 1000.0 * windowSeconds_ / static_cast<double>(windowFrames_);
                windowSeconds_ = 0.0;
                windowFrames_ = 0;
            }
        }
        last_ = now;
        char fps[48];
        char frame[48];
        char ticks[72];
        char entities[48];
        std::snprintf(fps, sizeof fps, "FPS %.0f", fps_);
        std::snprintf(frame, sizeof frame, "Frame %.2f ms", frameMs_);
        // srs.fr.1.19: the last completed tick's number and, apart from it, the ticks executed.
        // The overlay's font has no em dash, so "-" stands for "no tick yet" (srs.fr.1.20).
        const engine::Tick executed = app_ != nullptr ? app_->ticksExecuted() : 0;
        const std::optional<engine::Tick> lastTick = engine::lastTickNumber(executed);
        std::snprintf(ticks, sizeof ticks, "Tick %s, %llu executed",
                      lastTick ? engine::tickNumberText(lastTick).c_str() : "-",
                      static_cast<unsigned long long>(executed));
        std::snprintf(entities, sizeof entities, "Entities %zu", world_.entityCount());
        return {fps, frame, ticks, entities};
    }

private:
    const engine::World& world_;
    const engine::Application*& app_;
    std::optional<std::chrono::steady_clock::time_point> last_;
    double windowSeconds_ = 0.0;
    int windowFrames_ = 0;
    double fps_ = 0.0;
    double frameMs_ = 0.0;
};

// The sprites, then, in a development build, the stats overlay over them.
class GameFrameRenderer final : public engine::IFrameRenderer {
public:
    GameFrameRenderer(engine::IFrameRenderer& sprites, engine::IFrameRenderer* overlay)
        : sprites_(sprites)
        , overlay_(overlay) {}

    void renderFrame() override {
        sprites_.renderFrame();
        if (overlay_ != nullptr) {
            overlay_->renderFrame();
        }
    }
    void releaseGraphics() override {
        if (overlay_ != nullptr) {
            overlay_->releaseGraphics();
        }
        sprites_.releaseGraphics();
    }

private:
    engine::IFrameRenderer& sprites_;
    engine::IFrameRenderer* overlay_;
};

} // namespace

int main(int argc, char** argv) {
    std::optional<std::filesystem::path> dataFolder;
    engine::ApplicationConfig config;
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        if (option == "--data" && i + 1 < argc) {
            dataFolder = std::filesystem::path(argv[++i]);
        } else if (option == "--max-ticks" && i + 1 < argc) {
            const std::string_view text(argv[++i]);
            std::uint64_t value = 0;
            const char* const end = text.data() + text.size();
            const std::from_chars_result parsed = std::from_chars(text.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || value < 1 ||
                value > largestMaxTicks) {
                std::fprintf(stderr, "error: --max-ticks needs a whole number from 1 to 1000000\n");
                return exitCodeBadOption;
            }
            config.maxTicks = value;
        } else {
            std::fprintf(stderr, "error: unknown or incomplete option %s\n", argv[i]);
            return exitCodeBadOption;
        }
    }
    if (!dataFolder) {
        const std::filesystem::path executable = engine::currentExecutablePath();
        if (executable.empty()) {
            player::reportStartError("Cannot find the game's folder.");
            return exitCodeStartFailed;
        }
        dataFolder = executable.parent_path() / engine::game::gameDataFolderName;
    }

    const engine::game::GameManifestResult read =
        engine::game::readGameManifest(*dataFolder / engine::game::gameManifestFileName);
    if (!read.succeeded()) {
        player::reportStartError(read.error);
        return exitCodeStartFailed;
    }
    const engine::game::GameManifest& game = read.manifest;
    if (game.development) {
        player::openLogConsole();
    }

    StandardOutputLog developmentLog;
    NoLog noLog;
    engine::ILogSink& log = game.development ? static_cast<engine::ILogSink&>(developmentLog)
                                             : static_cast<engine::ILogSink&>(noLog);

    // The project's scripts library next to the executable, when the game has scripts (US-2.7,
    // DEC-200.4): its component types and gameplay systems join the standard ones.
    std::unique_ptr<engine::scripting::GameTypes> gameTypes;
    if (game.scripts.empty()) {
        gameTypes = engine::scripting::GameTypes::standard();
    } else {
        engine::scripting::GameTypes::LoadResult loadedScripts =
            engine::scripting::GameTypes::load(dataFolder->parent_path() / game.scripts);
        if (!loadedScripts.types) {
            player::reportStartError("Cannot load the game's scripts: " + loadedScripts.problem);
            return exitCodeStartFailed;
        }
        gameTypes = std::move(loadedScripts.types);
    }
    // The game's physics (US-3.21, srs.fr.3.67): a Box2D world with the project's layer collision
    // matrix (srs.fr.2.56). The other Physics settings are their defaults until the Physics tab
    // (US-27.2) adds them to the project and game.json (srs.fr.27.43, DEC-465.1). Declared before
    // the World, which it observes.
    engine::physics_sync::PhysicsRuntime physics(
        [&log, &game]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            engine::physics_box2d::Box2DPhysicsConfig physicsConfig;
            physicsConfig.layerCollisions = game.layerCollisions;
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(physicsConfig,
                                                                                &log);
        },
        &log);

    engine::World world(gameTypes->types());
    world.setLogSink(&log);
    engine::addInputSystems(world.systems());
    gameTypes->addSystems(world.systems());

    // The first scene of the build is the one the game loads at start (srs.fr.28.2). It is loaded
    // as at runtime: an entity whose ID is taken gets a runtime ID (srs.fr.2.64).
    const std::string& startScene = game.scenes.front();
    const std::filesystem::path sceneFile = engine::game::sceneFileInData(*dataFolder, startScene);
    if (sceneFile.empty()) {
        player::reportStartError("game.json names a scene outside the game: " + startScene);
        return exitCodeStartFailed;
    }
    const engine::AssetId sceneId = engine::assetIdFromName(startScene);
    const engine::SceneLoadResult loaded = engine::loadSceneFile(world, sceneFile, sceneId);
    if (loaded.problem) {
        player::reportStartError("Cannot load " + startScene + ": " + *loaded.problem);
        return exitCodeStartFailed;
    }

    engine::EcsSimulation simulation(world);
    // Every tick runs synchronization-in, the physics step and synchronization-out (srs.fr.3.65);
    // the first synchronization-in creates the bodies of the start scene's entities.
    physics.connect(world, simulation);
    // The project's order of the systems (srs.fr.25.3), once all of them are there.
    if (const engine::OrderResult order = world.systems().setSavedOrder(game.systemOrder);
        !order.accepted) {
        player::reportStartError("Cannot order the game's systems: " + order.problem);
        return exitCodeStartFailed;
    }
    physics.start();
    engine::rendering::SceneOrder sceneOrder;
    sceneOrder.scenes = {sceneId};
    // Images come with the asset database (EP-23); until then every sprite is drawn as its
    // placeholder, as in the Editor's Game view (DEC-58.1).
    const engine::rendering::MapSpriteAssets spriteAssets;
    engine::rendering_raylib::SpriteRendererOptions options;
    options.settings = game.rendering;
    engine::rendering_raylib::SpriteRenderer sprites(world, spriteAssets, sceneOrder, &log,
                                                     options);
    sprites.observe(world);
    const engine::Application* runningApp = nullptr;
    StatsOverlay stats(world, runningApp);
    std::optional<engine::rendering_raylib::TextOverlayRenderer> overlay;
    if (game.development) {
        overlay.emplace([&stats] { return stats.lines(); });
    }
    GameFrameRenderer renderer(sprites, overlay ? &*overlay : nullptr);

    config.window.title = game.name;
    config.window.widthPixels = 1280;
    config.window.heightPixels = 720;
    engine::rendering::applyFrameRate(game.rendering, config.window);
    config.logSink = &log;

    engine::Application app(simulation, renderer, engine::rendering_raylib::RaylibWindow::open);
    runningApp = &app;
    if (!app.init(config)) {
        player::reportStartError("Cannot open the game's window.");
        return exitCodeStartFailed;
    }
    const int exitCode = app.run();
    app.shutdown();
    // srs.fr.3.67, 1.10: the physics world is released when the game closes.
    physics.stop();
    return exitCode;
}
