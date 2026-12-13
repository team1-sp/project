#pragma once

#include <functional>
#include <memory>

#include "engine/core/logging.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_sync/physics_sync.hpp"

namespace engine {
class EcsSimulation;
class SystemScheduler;
class World;
} // namespace engine

namespace engine::physics_sync {

// The physics of a game run (US-3.21): Editor Play mode or a built game. It is connected to one
// World once, and between start() and stop() it owns that run's physics world, made by the
// adapter factory, so that every tick runs synchronization-in, the physics step and
// synchronization-out in tick phases 3 to 5 (srs.fr.3.65). Outside a run, such as in Edit mode,
// the systems and the step do nothing. stop() destroys the physics world with every body and
// shape (srs.fr.3.66), so the next start() builds it again from the entities. It must outlive
// the World and the simulation.
class PhysicsRuntime {
public:
    // Makes the physics world of one run, such as a Box2D adapter with the project's Physics
    // settings (srs.fr.3.64). It never returns null.
    using AdapterFactory = std::function<std::unique_ptr<physics::IPhysicsAdapter>()>;

    // `log` (optional) gets the Info messages of dropped writes and pushes (srs.fr.3.59).
    explicit PhysicsRuntime(AdapterFactory factory, ILogSink* log = nullptr);
    PhysicsRuntime(const PhysicsRuntime&) = delete;
    PhysicsRuntime& operator=(const PhysicsRuntime&) = delete;
    ~PhysicsRuntime();

    // observe(), addSystems() and driveStep() together. Call once per World.
    void connect(World& world, EcsSimulation& simulation);
    // Registers its PhysicsSync as the World's observer, once per World; it stays registered
    // through World::reset().
    void observe(World& world);
    // Adds PhysicsSyncIn and PhysicsSyncOut; again after World::reset() removed every system
    // (a reload of the project's scripts).
    void addSystems(SystemScheduler& systems);
    // Makes the simulation's PhysicsStep phase step the run's physics world by exactly 1/60 s
    // (srs.fr.3.23), and do nothing outside a run.
    void driveStep(EcsSimulation& simulation);

    // Starts a run: creates the physics world (srs.fr.3.64, 3.67); the next synchronization-in
    // creates the bodies and shapes of every entity. A run already started is stopped first.
    void start();
    // Ends the run: destroys the physics world with every body and shape (srs.fr.3.66, 3.67).
    void stop();
    [[nodiscard]] bool isRunning() const { return adapter_ != nullptr; }

    // The run's physics world, or null outside a run; for read-only queries and tests.
    [[nodiscard]] physics::IPhysicsAdapter* adapter() { return adapter_.get(); }
    [[nodiscard]] const physics::IPhysicsAdapter* adapter() const { return adapter_.get(); }
    [[nodiscard]] PhysicsSync& sync() { return sync_; }
    [[nodiscard]] const PhysicsSync& sync() const { return sync_; }

private:
    AdapterFactory factory_;
    PhysicsSync sync_;
    std::unique_ptr<physics::IPhysicsAdapter> adapter_;
};

} // namespace engine::physics_sync
