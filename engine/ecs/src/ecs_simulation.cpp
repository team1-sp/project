#include "engine/ecs/ecs_simulation.hpp"

#include <chrono>

#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

void EcsSimulation::runPhase(TickPhase phase, const TickContext& context) {
    if (tickObserver_ != nullptr) {
        tickObserver_->onPhaseStarted(phase, context);
    }
    if (phase == TickPhase::PhysicsStep && physicsStep_) {
        if (tickObserver_ != nullptr) {
            const auto start = std::chrono::steady_clock::now();
            physicsStep_(context);
            tickObserver_->onPhysicsStepped(
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                    .count());
        } else {
            physicsStep_(context);
        }
    }
    world_.systems().runPhase(phase, context);
    if (tickObserver_ != nullptr) {
        tickObserver_->onPhaseEnded(phase, context);
    }
}

} // namespace engine
