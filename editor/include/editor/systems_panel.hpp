#pragma once

// The Systems panel (C-09) without a window (US-25.1, srs.fr.25.1 to 25.6).

#include <cstddef>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/tick_phase.hpp"
#include "engine/ecs/system.hpp"

namespace engine {
class ILogSink;
class World;
struct SystemDeclaration;
} // namespace engine

namespace editor {

struct ProjectMetadata;

// srs.fr.25.4: 25 % of 16.7 ms, the real-time length of one tick.
inline constexpr double slowSystemMilliseconds = 0.25 * 16.7;

// One system's row.
struct SystemRow {
    engine::SystemId id = 0;
    std::string name;
    std::size_t number = 0; // its place in the run order of the tick, from 1
    bool enabled = true;
    // PhysicsSyncIn and PhysicsSyncOut: always run and keep their place (srs.fr.25.3, 2.128).
    bool alwaysRuns = false;
    // Its execution time in the last tick; none when it did not run in it.
    std::optional<double> milliseconds;
    [[nodiscard]] bool slow() const {
        return milliseconds.has_value() && *milliseconds > slowSystemMilliseconds;
    }
};

// The systems of one tick phase in run order.
struct SystemPhase {
    engine::TickPhase phase = engine::TickPhase::InputApplication;
    std::string label; // "Gameplay input"
    std::vector<SystemRow> rows;
};

// srs.fr.25.1: every registered system in run order. Phases without systems are left out.
[[nodiscard]] std::vector<SystemPhase> systemPhases(const engine::World& world);

// The panel's changes to the World's systems. The World is made anew when the project's scripts
// are reloaded, so apply() gives it the project's order and the user's disabled systems again.
// Everything must outlive it.
class SystemsController {
public:
    SystemsController(engine::World& world, ProjectMetadata& metadata,
                      std::filesystem::path projectFile, engine::ILogSink& log)
        : world_(world)
        , metadata_(metadata)
        , projectFile_(std::move(projectFile))
        , log_(log) {}

    [[nodiscard]] const engine::World& world() const { return world_; }

    // After the systems were added: the project's saved order, or the default one, and the
    // systems disabled since the project was opened. A saved order that the rules refuse is
    // logged, and the default order is used.
    void apply();

    // srs.fr.25.2: a disabled system is skipped from the next tick on, and the Console says so.
    // An always-running system stays as it is.
    void setEnabled(engine::SystemId system, bool enabled);

    // srs.fr.25.3: puts `system` in the place of `target`, a system of the same phase, and saves
    // the order in the project. False when nothing moved: an always-running system, another
    // phase, or a before/after rule that keeps the system where it is.
    bool move(engine::SystemId system, engine::SystemId target);

    // srs.fr.25.6: forgets the manual order.
    void resetOrder();

private:
    void save(std::vector<std::string> order);
    void warn(const std::string& message);

    engine::World& world_;
    ProjectMetadata& metadata_;
    std::filesystem::path projectFile_;
    engine::ILogSink& log_;
    std::set<std::string> disabled_;
};

} // namespace editor
