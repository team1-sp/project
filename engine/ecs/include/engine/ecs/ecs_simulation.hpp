#pragma once

#include <functional>
#include <utility>

#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/tick_observer.hpp"

namespace engine {

class World;

// The ECS behind the game loop's ISimulation seam (DEC-059): every tick phase runs the World's
// systems of that phase and then its command playback (srs.fr.1.12, 2.14). The PhysicsStep phase
// holds no systems (srs.fr.2.49); the game loop steps the Physics Adapter there through
// setPhysicsStep() (DEC-041), which the physics stories connect. The World is not owned.
class EcsSimulation final : public ISimulation {
public:
    explicit EcsSimulation(World& world)
        : world_(world) {}

    void setPhysicsStep(std::function<void(const TickContext&)> step) {
        physicsStep_ = std::move(step);
    }

    // Told about every phase from now on; null for none. Not owned. Without one, nothing is
    // measured.
    void setTickObserver(ITickObserver* observer) { tickObserver_ = observer; }

    void runPhase(TickPhase phase, const TickContext& context) override;

private:
    World& world_;
    std::function<void(const TickContext&)> physicsStep_;
    ITickObserver* tickObserver_ = nullptr;
};

} // namespace engine
