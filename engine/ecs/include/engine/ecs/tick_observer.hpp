#pragma once

#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"

namespace engine {

// Engine-internal code that follows the tick phases of an EcsSimulation from outside the ECS:
// telemetry, which measures the tick and samples the World when the tick is over (srs.fr.8.3,
// 8.7). It must not change the World.
class ITickObserver {
public:
    virtual ~ITickObserver() = default;

    // Before anything of the phase runs, and after its systems, event dispatch and command
    // playback. A phase that a RunError ends has no onPhaseEnded().
    virtual void onPhaseStarted(TickPhase phase, const TickContext& context) = 0;
    virtual void onPhaseEnded(TickPhase phase, const TickContext& context) = 0;
    // The physics step ran and took this long (real time).
    virtual void onPhysicsStepped(double milliseconds) = 0;
};

} // namespace engine
