#pragma once

#include <memory>
#include <optional>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/world.hpp"
#include "engine/telemetry/recorder.hpp"
#include "engine/telemetry/recording.hpp"
#include "engine/telemetry/settings.hpp"

namespace telemetry_test {

// One run of a World whose recorder the test starts when its entities and systems are in place.
struct RecordedRun {
    engine::World world{ecs_test::types()};
    engine::EcsSimulation simulation{world};
    std::optional<engine::telemetry::TelemetryRecorder> recorder;
    engine::Tick nextTick = 0;

    RecordedRun() { world.beginRun(); }

    void start(const engine::telemetry::TelemetrySettings& settings = {}) {
        recorder.emplace(world, simulation, settings);
    }

    // Runs the next `count` ticks through the simulation, as the game loop does.
    void runTicks(engine::Tick count) {
        for (; count > 0; --count) {
            const engine::InputActionState input;
            const engine::TickContext context{nextTick, input};
            for (const engine::TickPhase phase : engine::tickPhases) {
                simulation.runPhase(phase, context);
            }
            ++nextTick;
        }
    }

    [[nodiscard]] const engine::telemetry::TelemetryRecording& recording() const {
        return recorder->recording();
    }
};

} // namespace telemetry_test
