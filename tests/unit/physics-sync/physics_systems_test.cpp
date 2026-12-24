// Who calls the physics adapter in a tick, and what the two synchronization systems declare
// (US-3.20; srs.fr.3.63).
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "physics_game.hpp"
#include "recording_adapter.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::TickPhase;
using engine::VelocityComponent;
using engine::physics_sync::testing::RecordingAdapter;

// A run as a built game makes it, on an adapter that writes down what it is told.
struct PhysicsRun {
    PhysicsRun() {
        physics.connect(world, simulation);
        physics.start();
    }

    void phase(TickPhase which) { simulation.runPhase(which, engine::TickContext{0, input}); }
    void tick() {
        for (const TickPhase which : engine::tickPhases) {
            phase(which);
        }
    }

    Entity box(float x, float y, RigidBodyType type) {
        const Entity e = world.createEntity();
        world.add(e, PositionComponent{x, y, 0.0f, 1.0f, 1.0f});
        world.add(e, VelocityComponent{});
        world.add(e, BoxColliderComponent{});
        world.add(e, RigidBodyComponent{type, 1.0f, 1.0f, 0.0f, false});
        return e;
    }

    const engine::InputActionState input;
    RecordingAdapter* adapter = nullptr;
    engine::physics_sync::PhysicsRuntime physics{
        [this]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            auto made = std::make_unique<RecordingAdapter>();
            adapter = made.get();
            return made;
        }};
    engine::World world{engine::physics_sync::testing::types()};
    engine::EcsSimulation simulation{world};
};

} // namespace

TEST(PhysicsSystems, Tick_EachPhaseCallsTheAdapterOnlyForItsOwnPart) {
    PhysicsRun run;
    const Entity crate = run.box(0, 1, RigidBodyType::Dynamic);
    run.box(0, 0, RigidBodyType::Static);
    for (int i = 0; i < 3; ++i) {
        // Something to synchronize in, to step and to collect in every tick.
        run.world.get<VelocityComponent>(crate).xMetersPerSecond = 0.1f;
        run.world.markWritten<VelocityComponent>(crate);
        for (const TickPhase phase : engine::tickPhases) {
            run.adapter->calls.clear();
            run.adapter->steps.clear();
            run.adapter->reads = 0;
            run.phase(phase);
            EXPECT_EQ(!run.adapter->calls.empty(), phase == TickPhase::PhysicsSyncIn);
            EXPECT_EQ(run.adapter->steps, phase == TickPhase::PhysicsStep
                                              ? std::vector<float>{1.0f / 60.0f}
                                              : std::vector<float>{});
            EXPECT_EQ(run.adapter->reads > 0, phase == TickPhase::PhysicsSyncOut);
        }
    }
}

TEST(PhysicsSystems, DestroyedAndDisabledEntities_AreHandledInTheNextSyncIn) {
    PhysicsRun run;
    const Entity destroyed = run.box(0, 0, RigidBodyType::Dynamic);
    const Entity disabled = run.box(5, 0, RigidBodyType::Dynamic);
    run.tick();
    run.adapter->calls.clear();

    run.world.destroyEntity(destroyed);
    run.world.setEnabled(disabled, false);
    for (const TickPhase phase :
         {TickPhase::PhysicsStep, TickPhase::PhysicsSyncOut, TickPhase::GameplayRules}) {
        run.phase(phase);
        EXPECT_TRUE(run.adapter->calls.empty());
    }
    run.phase(TickPhase::PhysicsSyncIn);
    EXPECT_EQ(run.adapter->calls, (std::vector<std::string>{"destroy 0", "disable 1"}));
}

TEST(PhysicsSystems, Schema_ShowsWhatBothReadWriteAndPublish) {
    const PhysicsRun run;
    const engine::Schema schema = engine::buildSchema(run.world);
    const auto names = [](const std::vector<engine::DeclaredType>& types) {
        std::vector<std::string> list;
        for (const auto& type : types) {
            list.push_back(type.name);
        }
        return list;
    };
    using Names = std::vector<std::string>;
    ASSERT_EQ(schema.systems.size(), 2u);

    const auto& in = schema.systems[0].declaration;
    EXPECT_EQ(in.name, "PhysicsSyncIn");
    EXPECT_EQ(in.phase, TickPhase::PhysicsSyncIn);
    EXPECT_EQ(names(in.reads),
              (Names{"Hierarchy", "EntityInfo", "Position", "Velocity", "RigidBody", "BoxCollider",
                     "CircleCollider", "PolygonCollider", "Unlockable"}));
    EXPECT_TRUE(in.publishes.empty());

    const auto& out = schema.systems[1].declaration;
    EXPECT_EQ(out.name, "PhysicsSyncOut");
    EXPECT_EQ(out.phase, TickPhase::PhysicsSyncOut);
    EXPECT_EQ(names(out.reads), Names{"Hierarchy"});
    EXPECT_EQ(names(out.writesUntracked), (Names{"Position", "Velocity"}));
    EXPECT_EQ(names(out.publishes), Names{"Collision"});
    EXPECT_EQ(schema.writtenBy.at("Position"), Names{"PhysicsSyncOut"});
    EXPECT_EQ(schema.writtenBy.at("Velocity"), Names{"PhysicsSyncOut"});
}
