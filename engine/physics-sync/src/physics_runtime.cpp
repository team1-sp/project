#include "engine/physics_sync/physics_runtime.hpp"

#include <memory>
#include <utility>

#include "engine/core/tick.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace engine::physics_sync {

PhysicsRuntime::PhysicsRuntime(AdapterFactory factory, ILogSink* log)
    : factory_(std::move(factory))
    , sync_(log) {
}

PhysicsRuntime::~PhysicsRuntime() {
    stop();
}

void PhysicsRuntime::connect(World& world, EcsSimulation& simulation) {
    observe(world);
    addSystems(world.systems());
    driveStep(simulation);
}

void PhysicsRuntime::observe(World& world) {
    world.addObserver(sync_);
}

void PhysicsRuntime::driveStep(EcsSimulation& simulation) {
    simulation.setPhysicsStep([this](const TickContext&) {
        if (adapter_) { // srs.fr.3.65: the step of the run's physics world, and none outside one
            adapter_->step(static_cast<float>(fixedDeltaSeconds));
        }
    });
}

void PhysicsRuntime::addSystems(SystemScheduler& systems) {
    systems.add([this] { return std::make_unique<PhysicsSyncInSystem>(sync_); });
    systems.add([this] { return std::make_unique<PhysicsSyncOutSystem>(sync_); });
}

void PhysicsRuntime::start() {
    stop();
    adapter_ = factory_();
    sync_.attach(*adapter_);
}

void PhysicsRuntime::stop() {
    // The PhysicsSync forgets the bodies before the physics world that owns them goes.
    sync_.detach();
    adapter_.reset();
}

} // namespace engine::physics_sync
