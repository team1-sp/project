#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/input_actions.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_sync.hpp"

// What the tests of the ECS and the physics world in step share.
namespace engine::physics_sync::testing {

struct LogCollector final : ILogSink {
    void write(LogEntry entry) override { entries.push_back(std::move(entry)); }
    std::vector<LogEntry> entries;
};

inline const TypeRegistry& types() {
    static const TypeRegistry registry = [] {
        TypeRegistry r;
        registerCoreComponents(r);
        registerPhysicsComponents(r);
        registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// A World on the game loop's phases, connected to Box2D the way a game does it.
struct Game {
    // `rigidBodyGravityScale` goes to the RigidBodies body() makes; 0 lets them float.
    explicit Game(float rigidBodyGravityScale = 1.0f)
        : gravityScale(rigidBodyGravityScale) {
        connectPhysics(world, simulation, sync, physics);
    }

    void tick(int count = 1) {
        const InputActionState input;
        for (int i = 0; i < count; ++i) {
            for (const TickPhase phase : tickPhases) {
                simulation.runPhase(phase, TickContext{tickNumber, input});
            }
            ++tickNumber;
        }
    }

    // A 1 m box, with a 1 kg RigidBody when `type` is given.
    Entity body(Vec2 at, std::optional<RigidBodyType> type) {
        const Entity e = world.createEntity();
        world.add(e, PositionComponent{at.x, at.y, 0.0f, 1.0f, 1.0f});
        world.add(e, VelocityComponent{});
        world.add(e, BoxColliderComponent{});
        if (type) {
            world.add(e, RigidBodyComponent{*type, 1.0f, gravityScale, 0.0f, false});
        }
        return e;
    }

    const PositionComponent& position(Entity e) const { return world.get<PositionComponent>(e); }
    const VelocityComponent& velocity(Entity e) const { return world.get<VelocityComponent>(e); }
    physics::BodyState bodyState(Entity e) const {
        return physics.bodyState(*physics.findBody(world.idOf(e)));
    }

    float gravityScale;
    LogCollector log;
    physics_box2d::Box2DPhysicsAdapter physics;
    PhysicsSync sync{physics, &log};
    PhysicsCommands commands{sync};
    World world{types()};
    EcsSimulation simulation{world};
    Tick tickNumber = 0;
};

} // namespace engine::physics_sync::testing
