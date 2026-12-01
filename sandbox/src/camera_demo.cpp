// Camera demo: a developer host for hand-testing US-4.2 (srs.fr.4.6 to 4.11) until the Editor's
// Game view exists (US-20.1). It is not the demo game (Q-016) and not a product (DEC-048).
//
// A grid of placeholder squares (1 m, tinted), a "player" square that circles the origin 12 m
// out, and a camera that follows the player inside bounds from (-15, -10) to (15, 10).
//
// Usage: camera_demo [--zoom Z] [--no-follow] [--no-bounds] [--fps N] [--clear RRGGBB]
//                    [--image FILE] [--bilinear] [--max-ticks N]
//   --zoom Z       camera zoom, a number above 0 (default 1)
//   --no-follow    the camera stays at its own position (0, 0)
//   --no-bounds    the camera has no bounds
//   --fps N        VSync off, Target FPS N (0 = no limit, or 30 to 240); default VSync on
//   --clear RRGGBB clear colour in hexadecimal (default 000000)
//   --image FILE   draw the player with this image instead of a placeholder
//   --bilinear     the project's Texture filter is Bilinear instead of Point
//   --max-ticks N  close after N ticks
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <system_error>

#include "engine/core/application.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_assets.hpp"
#include "engine/rendering_raylib/raylib_window.hpp"
#include "engine/rendering_raylib/sprite_renderer.hpp"

namespace {

constexpr int exitCodeStartFailed = 1;
constexpr int exitCodeBadOption = 2;

class PrintLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override {
        std::printf("%s: %s\n", engine::logSeverityName(entry.severity), entry.message.c_str());
    }
};

// Moves the player around a circle of 12 m, one turn every 8 s, in the gameplay rules phase.
class CirclingPlayer final : public engine::ISimulation {
public:
    CirclingPlayer(engine::World& world, engine::Entity player)
        : world_(world)
        , player_(player) {}

    void runPhase(engine::TickPhase phase, const engine::TickContext& context) override {
        if (phase != engine::TickPhase::GameplayRules) {
            return;
        }
        constexpr double radius = 12.0;
        constexpr double turnsPerSecond = 1.0 / 8.0;
        const double angle =
            2.0 * 3.14159265358979 * turnsPerSecond * static_cast<double>(context.tick + 1) / 60.0;
        auto& position = world_.get<engine::PositionComponent>(player_);
        position.xMeters = static_cast<float>(radius * std::cos(angle));
        position.yMeters = static_cast<float>(radius * std::sin(angle));
    }

private:
    engine::World& world_;
    engine::Entity player_;
};

bool parseNumber(std::string_view text, double& value) {
    char* end = nullptr;
    const std::string copy(text);
    value = std::strtod(copy.c_str(), &end);
    return end != copy.c_str() && *end == '\0';
}

} // namespace

int main(int argc, char** argv) {
    float zoom = 1.0f;
    bool follow = true;
    bool bounds = true;
    std::string image;
    engine::rendering::RenderingSettings settings;
    engine::ApplicationConfig config;
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        const bool hasValue = i + 1 < argc;
        double number = 0.0;
        if (option == "--zoom" && hasValue && parseNumber(argv[i + 1], number) && number > 0.0) {
            zoom = static_cast<float>(number);
            ++i;
        } else if (option == "--no-follow") {
            follow = false;
        } else if (option == "--no-bounds") {
            bounds = false;
        } else if (option == "--fps" && hasValue && parseNumber(argv[i + 1], number) &&
                   engine::rendering::isValidTargetFramesPerSecond(static_cast<int>(number))) {
            settings.vsync = false;
            settings.targetFramesPerSecond = static_cast<int>(number);
            ++i;
        } else if (option == "--clear" && hasValue) {
            const std::string_view hex(argv[++i]);
            std::uint32_t rgb = 0;
            const auto parsed = std::from_chars(hex.data(), hex.data() + hex.size(), rgb, 16);
            if (hex.size() != 6 || parsed.ec != std::errc{} ||
                parsed.ptr != hex.data() + hex.size()) {
                std::fprintf(stderr, "error: --clear needs six hexadecimal digits\n");
                return exitCodeBadOption;
            }
            settings.clearColor = (rgb << 8) | 0xFFu;
        } else if (option == "--image" && hasValue) {
            image = argv[++i];
        } else if (option == "--bilinear") {
            settings.textureFilter = engine::rendering::TextureFilter::Bilinear;
        } else if (option == "--max-ticks" && hasValue && parseNumber(argv[i + 1], number) &&
                   number >= 1.0) {
            config.maxTicks = static_cast<engine::Tick>(number);
            ++i;
        } else {
            std::fprintf(stderr, "error: unknown or incomplete option %s\n", argv[i]);
            return exitCodeBadOption;
        }
    }

    engine::TypeRegistry types;
    engine::registerCoreComponents(types);
    engine::registerRenderComponents(types);
    types.finalize();
    engine::World world(types);

    engine::rendering::MapSpriteAssets assets;
    const engine::AssetId playerSprite =
        image.empty() ? engine::assetIdFromName("player") : assets.add("player", image);
    const engine::AssetId tile = engine::assetIdFromName("tile"); // unknown: a placeholder

    // A grid every 3 m from -15 to 15 by -9 to 9: grey squares, red at the bounds' corners.
    for (int x = -15; x <= 15; x += 3) {
        for (int y = -9; y <= 9; y += 3) {
            const engine::Entity e = world.createEntity();
            world.add(e, engine::PositionComponent{static_cast<float>(x), static_cast<float>(y),
                                                   0.0f, 1.0f, 1.0f});
            engine::SpriteComponent sprite{tile};
            const bool corner = std::abs(x) == 15 && std::abs(y) == 9;
            sprite.tint = corner ? 0xE04040FFu : 0x808080FFu;
            world.add(e, sprite);
        }
    }
    const engine::Entity player = world.createEntity();
    world.add(player, engine::PositionComponent{12.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    engine::SpriteComponent playerLook{playerSprite};
    playerLook.tint = image.empty() ? 0x40C0FFFFu : engine::whiteTint;
    playerLook.orderInLayer = 1;
    world.add(player, playerLook);

    const engine::Entity camera = world.createEntity();
    world.add(camera, engine::PositionComponent{});
    engine::CameraComponent view;
    view.zoom = zoom;
    view.followTarget = follow ? world.idOf(player) : engine::noEntity;
    view.hasBounds = bounds;
    view.boundsMin = engine::Vec2{-15.0f, -10.0f};
    view.boundsMax = engine::Vec2{15.0f, 10.0f};
    world.add(camera, view);

    PrintLog log;
    const engine::rendering::SceneOrder sceneOrder;
    engine::rendering_raylib::SpriteRenderer renderer(
        world, assets, sceneOrder, &log,
        engine::rendering_raylib::SpriteRendererOptions{settings,
                                                        engine::rendering::CameraFollow::On});
    CirclingPlayer simulation(world, player);

    config.window.title = "Aegis camera demo (US-4.2)";
    config.window.widthPixels = 960;
    config.window.heightPixels = 540;
    engine::rendering::applyFrameRate(settings, config.window);
    config.logSink = &log;
    std::printf("vsync: %s, target fps: %d\n", config.window.vsync ? "on" : "off",
                config.window.targetFramesPerSecond);

    engine::Application app(simulation, renderer, engine::rendering_raylib::RaylibWindow::open);
    if (!app.init(config)) {
        return exitCodeStartFailed;
    }
    const int exitCode = app.run();
    app.shutdown();
    return exitCode;
}
