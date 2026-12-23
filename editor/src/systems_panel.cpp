#include "editor/systems_panel.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "editor/project_paths.hpp"
#include "engine/core/logging.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

const char* phaseLabel(engine::TickPhase phase) {
    switch (phase) {
    case engine::TickPhase::InputApplication:
        return "Input application";
    case engine::TickPhase::GameplayInput:
        return "Gameplay input";
    case engine::TickPhase::PhysicsSyncIn:
        return "Physics sync-in";
    case engine::TickPhase::PhysicsStep:
        return "Physics step";
    case engine::TickPhase::PhysicsSyncOut:
        return "Physics sync-out";
    case engine::TickPhase::GameplayRules:
        return "Gameplay rules";
    case engine::TickPhase::TelemetryRecording:
        return "Telemetry recording";
    }
    return "";
}

bool alwaysRuns(const engine::SystemScheduler& systems, engine::SystemId system) {
    return systems.declaration(system).place != engine::PhasePlace::Ordered;
}

// Every system in the order it runs in a tick.
std::vector<engine::SystemId> tickOrder(const engine::SystemScheduler& systems) {
    std::vector<engine::SystemId> order;
    for (const engine::TickPhase phase : engine::tickPhases) {
        const std::span<const engine::SystemId> run = systems.runOrder(phase);
        order.insert(order.end(), run.begin(), run.end());
    }
    return order;
}

} // namespace

std::vector<SystemPhase> systemPhases(const engine::World& world) {
    const engine::SystemScheduler& systems = world.systems();
    const std::vector<engine::SystemTiming> timings = systems.lastTickTimings();
    std::vector<SystemPhase> phases;
    std::size_t number = 0;
    for (const engine::TickPhase phase : engine::tickPhases) {
        SystemPhase shown{phase, phaseLabel(phase), {}};
        for (const engine::SystemId id : systems.runOrder(phase)) {
            SystemRow row;
            row.id = id;
            row.name = systems.declaration(id).name;
            row.number = ++number;
            row.enabled = systems.isEnabled(id);
            row.alwaysRuns = alwaysRuns(systems, id);
            const auto timing =
                std::find_if(timings.begin(), timings.end(),
                             [id](const engine::SystemTiming& t) { return t.system == id; });
            if (timing != timings.end()) {
                row.milliseconds = timing->milliseconds;
            }
            shown.rows.push_back(std::move(row));
        }
        if (!shown.rows.empty()) {
            phases.push_back(std::move(shown));
        }
    }
    return phases;
}

void SystemsController::apply() {
    engine::SystemScheduler& systems = world_.systems();
    if (const engine::OrderResult order = systems.setSavedOrder(metadata_.systemOrder);
        !order.accepted) {
        warn("The project's system order cannot be used: " + order.problem);
        (void)systems.setSavedOrder({});
    }
    for (const std::string& name : disabled_) {
        if (const std::optional<engine::SystemId> system = systems.find(name)) {
            systems.setEnabled(*system, false);
        }
    }
}

void SystemsController::setEnabled(engine::SystemId system, bool enabled) {
    engine::SystemScheduler& systems = world_.systems();
    if (alwaysRuns(systems, system) || systems.isEnabled(system) == enabled) {
        return;
    }
    systems.setEnabled(system, enabled);
    const std::string& name = systems.declaration(system).name;
    if (enabled) {
        disabled_.erase(name);
    } else {
        disabled_.insert(name);
        warn("System " + name + " is disabled and does not run from the next tick on");
    }
}

bool SystemsController::move(engine::SystemId system, engine::SystemId target) {
    engine::SystemScheduler& systems = world_.systems();
    if (system == target || alwaysRuns(systems, system) || alwaysRuns(systems, target) ||
        systems.phaseOf(system) != systems.phaseOf(target)) {
        return false;
    }
    const std::vector<engine::SystemId> before = tickOrder(systems);
    std::vector<engine::SystemId> order = before;
    const auto from = std::find(order.begin(), order.end(), system);
    const auto to = std::find(order.begin(), order.end(), target);
    if (from < to) {
        std::rotate(from, from + 1, to + 1);
    } else {
        std::rotate(to, from, from + 1);
    }
    if (!systems.setManualOrder(order).accepted) {
        return false;
    }
    const std::vector<engine::SystemId> after = tickOrder(systems);
    if (after == before) {
        (void)systems.setManualOrder(before); // a rule put it back
        return false;
    }
    std::vector<std::string> names;
    names.reserve(after.size());
    for (const engine::SystemId id : after) {
        names.push_back(systems.declaration(id).name);
    }
    save(std::move(names));
    return true;
}

void SystemsController::resetOrder() {
    (void)world_.systems().setSavedOrder({});
    save({});
}

void SystemsController::save(std::vector<std::string> order) {
    metadata_.systemOrder = std::move(order);
    if (const std::string problem = writeProjectMetadata(projectFile_, metadata_);
        !problem.empty()) {
        warn("The system order was not saved: " + problem);
    }
}

void SystemsController::warn(const std::string& message) {
    engine::LogEntry entry;
    entry.severity = engine::LogSeverity::Warning;
    entry.message = message;
    log_.write(std::move(entry));
}

} // namespace editor
