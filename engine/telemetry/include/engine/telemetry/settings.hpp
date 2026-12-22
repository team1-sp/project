#pragma once

#include "engine/core/tick.hpp"

namespace engine::telemetry {

// The project's Telemetry settings that decide what a recording samples (srs.fr.8.3 to 8.6), with
// the factory defaults of srs.fr.8.4 and 27.43. They select sample fields only: events are always
// recorded (srs.fr.8.5). The settings tab that edits them is US-27.5.
struct TelemetrySettings {
    bool position = true;     // world position and rotation of every entity with a Position
    bool velocity = true;     // velocity of every entity with a Velocity
    bool tickTime = true;     // real time the tick's phases took
    bool physicsTime = true;  // real time the physics step took
    bool systemTimes = false; // execution time of each system
    // "Sample every N ticks", from tick 0 (srs.fr.8.6). At least 1.
    Tick sampleEveryTicks = 1;
};

} // namespace engine::telemetry
