// Lets the Playtest Agent play a scene file headless (US-9.1), until the Editor starts sessions
// (US-31.x). A developer and CI tool, not a product.
//
// Usage: aegis_playtest SCENE [--scripts LIBRARY] [--strategy random|objective] [--runs N]
//                       [--seed S] [--max-ticks N] [--runs-folder DIR]
//   SCENE            a .scene file
//   --scripts FILE   the project's built scripts library, with the game's own rules
//   --strategy NAME  random (default): random exploration; objective: walk to the Objectives
//   --runs N         1 to 10 000 runs (default 1); run k uses the seed S + k
//   --seed S         the base seed (0 to 4 294 967 295, default 0)
//   --max-ticks N    the ticks of a run (1 to 1 000 000, default 10 000)
//   --runs-folder DIR  saves each run's report and input recording there (US-7.2)
// Exit code: 0 when every run ended normally, 1 when the scene cannot be played, 2 for a wrong
// option.
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "engine/core/logging.hpp"
#include "engine/core/run_options.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/playtest/playtest_session.hpp"
#include "engine/scene/scene_file.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

constexpr int exitCodeCannotPlay = 1;
constexpr int exitCodeBadOption = 2;
constexpr std::uint32_t mostRuns = 10'000;

class ErrorOutputLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override {
        if (entry.severity == engine::LogSeverity::Info) {
            return;
        }
        std::fprintf(stderr, "%s: %s%s\n", engine::logSeverityName(entry.severity),
                     entry.tick ? ("tick " + std::to_string(*entry.tick) + ": ").c_str() : "",
                     entry.message.c_str());
    }
};

// The scene with the systems and the physics of a built game.
class SceneGame final : public engine::playtest::PlaytestGame {
public:
    SceneGame(const engine::scripting::GameTypes& types, const std::string& scene,
              std::uint32_t seed, engine::ILogSink& log)
        : physics_(
              [&log]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
                  return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(
                      engine::physics_box2d::Box2DPhysicsConfig{}, &log);
              },
              &log)
        , world_(types.types()) {
        world_.setLogSink(&log);
        world_.beginRun(seed);
        engine::addInputSystems(world_.systems());
        types.addSystems(world_.systems());
        const engine::SceneLoadResult loaded =
            engine::loadSceneFile(world_, scene, engine::assetIdFromName(scene));
        problem_ = loaded.problem;
        if (loaded.mapBounds) {
            sceneBounds_.push_back(*loaded.mapBounds);
        }
        mapBounds_ = engine::playtest::findMapBounds(world_, sceneBounds_);
        physics_.connect(world_, simulation_);
        physics_.start();
    }
    ~SceneGame() override { physics_.stop(); }
    SceneGame(const SceneGame&) = delete;
    SceneGame& operator=(const SceneGame&) = delete;

    [[nodiscard]] engine::World& world() override { return world_; }
    [[nodiscard]] engine::ISimulation& simulation() override { return simulation_; }
    [[nodiscard]] engine::playtest::RunMapBounds mapBounds() const override { return mapBounds_; }
    [[nodiscard]] const std::optional<std::string>& problem() const { return problem_; }

private:
    engine::physics_sync::PhysicsRuntime physics_; // outlives the World and the simulation
    engine::World world_;
    engine::EcsSimulation simulation_{world_};
    std::optional<std::string> problem_;
    std::vector<engine::MapBounds> sceneBounds_;
    engine::playtest::RunMapBounds mapBounds_;
};

struct Options {
    std::string scene;
    std::string scripts; // empty: none
    engine::playtest::PlaytestSessionConfig session;
};

// The reason when the command line is wrong, otherwise nothing.
std::optional<std::string> parse(const std::vector<std::string_view>& args, Options& options) {
    engine::RunOptions run;
    run.headless = true;
    for (std::size_t i = 0; i < args.size(); ++i) {
        std::string error;
        const std::string_view option = args[i];
        const engine::RunOptionParse parsed = engine::parseRunOption(args, i, run, error);
        if (parsed == engine::RunOptionParse::Invalid) {
            return error;
        }
        if (parsed == engine::RunOptionParse::Parsed) {
            continue;
        }
        const std::string_view value = i + 1 < args.size() ? args[i + 1] : std::string_view{};
        if (option == "--strategy") {
            if (value != "random" && value != "objective") {
                return "--strategy needs random or objective";
            }
            options.session.strategy = value == "random"
                                           ? engine::playtest::AgentStrategy::RandomExploration
                                           : engine::playtest::AgentStrategy::ObjectiveSeeking;
            ++i;
        } else if (option == "--scripts") {
            if (value.empty()) {
                return "--scripts needs a scripts library";
            }
            options.scripts = std::string(value);
            ++i;
        } else if (option == "--runs-folder") {
            if (value.empty()) {
                return "--runs-folder needs a folder";
            }
            options.session.runsFolder = std::string(value);
            ++i;
        } else if (option == "--runs") {
            const char* const end = value.data() + value.size();
            const std::from_chars_result read =
                std::from_chars(value.data(), end, options.session.runs);
            if (value.empty() || read.ec != std::errc{} || read.ptr != end ||
                options.session.runs < 1 || options.session.runs > mostRuns) {
                return "--runs needs a whole number from 1 to 10000";
            }
            ++i;
        } else if (option.starts_with("--") || !options.scene.empty()) {
            return "unknown option " + std::string(option);
        } else {
            options.scene = std::string(option);
        }
    }
    if (options.scene.empty()) {
        return "name the scene file to play";
    }
    if (!run.inputRecordingPath.empty()) {
        return "--input-recording cannot be used: the agent gives the input";
    }
    engine::applyRunOptionDefaults(run);
    options.session.scene = options.scene;
    options.session.baseSeed = run.seed;
    options.session.maxTicks = run.maxTicks;
    return std::nullopt;
}

void print(const engine::playtest::PlaytestRun& run, std::uint32_t runs) {
    std::string reached;
    for (const engine::EntityId objective : run.report.reachedObjectives) {
        reached += " " + std::to_string(static_cast<std::uint64_t>(objective));
    }
    std::printf("%s: seed %lu, %s, %llu ticks, objectives reached:%s\n",
                engine::playtest::playtestRunName(run.index, runs).c_str(),
                static_cast<unsigned long>(run.report.settings.seed),
                engine::runOutcomeName(run.report.outcome),
                static_cast<unsigned long long>(run.report.ticksExecuted),
                reached.empty() ? " none" : reached.c_str());
    for (const engine::headless::DetectedBug& bug : run.report.bugs) {
        std::printf("  bug: %s, entity %llu, tick %llu\n",
                    engine::headless::bugClassName(bug.bugClass),
                    static_cast<unsigned long long>(bug.entities.front()),
                    static_cast<unsigned long long>(bug.tick));
    }
    std::fflush(stdout);
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (const std::optional<std::string> problem =
            parse(engine::commandLineArguments(argc, argv), options)) {
        std::fprintf(stderr, "error: %s\n", problem->c_str());
        return exitCodeBadOption;
    }
    ErrorOutputLog log;
    engine::scripting::GameTypes::LoadResult scripts;
    if (options.scripts.empty()) {
        scripts.types = engine::scripting::GameTypes::standard();
    } else {
        scripts = engine::scripting::GameTypes::load(options.scripts);
    }
    if (!scripts.types) {
        std::fprintf(stderr, "error: cannot load the scripts: %s\n", scripts.problem.c_str());
        return exitCodeCannotPlay;
    }
    const engine::scripting::GameTypes& types = *scripts.types;
    {
        SceneGame scene(types, options.scene, 0, log);
        if (scene.problem()) {
            std::fprintf(stderr, "error: cannot load %s: %s\n", options.scene.c_str(),
                         scene.problem()->c_str());
            return exitCodeCannotPlay;
        }
        // srs.fr.9.30: refused before a run takes a number.
        if (const std::optional<std::string> problem =
                engine::playtest::sessionStartProblem(options.session, scene)) {
            std::fprintf(stderr, "error: %s\n", problem->c_str());
            return exitCodeCannotPlay;
        }
    }

    options.session.logSink = &log;
    engine::playtest::PlaytestSession session(options.session, [&](std::uint32_t seed) {
        return std::make_unique<SceneGame>(types, options.scene, seed, log);
    });
    const engine::playtest::PlaytestSessionReport played = session.run(
        [&](const engine::playtest::PlaytestRun& run) { print(run, options.session.runs); });
    std::printf("session: %s, %lu of %lu runs completed\n",
                engine::playtest::sessionOutcomeName(played.outcome),
                static_cast<unsigned long>(played.runsCompleted),
                static_cast<unsigned long>(played.runsRequested));
    if (const std::optional<std::string> incomplete =
            engine::playtest::sessionIncompleteText(played)) {
        std::printf("%s\n", incomplete->c_str());
    }
    if (played.problem) {
        std::fprintf(stderr, "error: %s\n", played.problem->c_str());
    }
    return played.outcome == engine::playtest::SessionOutcome::Completed && !played.problem
               ? 0
               : exitCodeCannotPlay;
}
