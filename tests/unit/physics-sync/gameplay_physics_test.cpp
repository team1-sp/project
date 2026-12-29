// Gameplay systems reacting to physics (US-6.3; srs.fr.6.7, 6.8): a gameplay system registered
// the way a project script registers it learns about contacts from Collision events and changes
// physics only by writing components, which take effect in the next PhysicsSyncIn.
#include <functional>
#include <memory>
#include <utility>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_sync.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::CollisionEvent;
using engine::CollisionPhase;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::SystemContext;
using engine::TickPhase;
using engine::VelocityComponent;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// What the gameplay system does when the player starts touching the pad.
using Reaction = std::function<void(engine::EventContext&, Entity player, Entity pad)>;

// A gameplay system as a project script writes it: GameplayRules, a Collision handler, and
// component writes as its only way to change physics.
class PadSystem final : public engine::ISystem {
public:
    PadSystem(Entity player, Entity pad, Reaction reaction, int& reactions)
        : player_(player)
        , pad_(pad)
        , reaction_(std::move(reaction))
        , reactions_(reactions) {}
    void describe(engine::SystemDescription& d) const override {
        d.name("Pad")
            .purpose("Reacts when the player lands on the pad.")
            .group("Rules")
            .writes<VelocityComponent, BoxColliderComponent>()
            .subscribes<CollisionEvent>();
    }
    void setup(SystemContext& ctx) override { ctx.subscribe<CollisionEvent>(&PadSystem::onHit); }
    void update(SystemContext&) override {}
    void onHit(const engine::EventInfo&, const CollisionEvent& event, engine::EventContext& ctx) {
        const auto a = ctx.find(event.a);
        const auto b = ctx.find(event.b);
        const bool playerAndPad =
            a && b && ((*a == player_ && *b == pad_) || (*a == pad_ && *b == player_));
        if (event.phase == CollisionPhase::Begin && !event.sensor && playerAndPad) {
            ++reactions_;
            reaction_(ctx, player_, pad_);
        }
    }

private:
    Entity player_;
    Entity pad_;
    Reaction reaction_;
    int& reactions_;
};

// A player falling onto a wide pad, connected to Box2D the way a game is.
struct PadGame {
    explicit PadGame(Reaction reaction) {
        engine::physics_sync::connectPhysics(world, simulation, sync, physics);
        pad = world.createEntity();
        world.add(pad, PositionComponent{0.0f, 0.0f, 0.0f, 1.0f, 1.0f});
        world.add(pad, BoxColliderComponent{20.0f, 1.0f});
        player = world.createEntity();
        world.add(player, PositionComponent{0.0f, 1.5f, 0.0f, 1.0f, 1.0f});
        world.add(player, VelocityComponent{});
        world.add(player, CircleColliderComponent{});
        world.add(player, RigidBodyComponent{RigidBodyType::Dynamic, 1.0f, 1.0f, 0.0f, false});
        world.systems().defineGroup("Rules", TickPhase::GameplayRules, "Test rules.");
        world.systems().addGameplay([this, reaction = std::move(reaction)] {
            return std::make_unique<PadSystem>(player, pad, reaction, reactions);
        });
    }

    void tick() {
        const engine::InputActionState input;
        for (const TickPhase phase : engine::tickPhases) {
            simulation.runPhase(phase, engine::TickContext{tickNumber, input});
        }
        ++tickNumber;
    }

    // Ticks until the gameplay system has reacted; false if it never did within two seconds.
    bool tickUntilReacted() {
        for (int i = 0; i < 120 && reactions == 0; ++i) {
            tick();
        }
        return reactions > 0;
    }

    engine::physics::BodyState body(Entity e) const {
        return physics.bodyState(*physics.findBody(world.idOf(e)));
    }

    engine::physics_box2d::Box2DPhysicsAdapter physics;
    engine::physics_sync::PhysicsSync sync{physics};
    engine::World world{types()};
    engine::EcsSimulation simulation{world};
    engine::Tick tickNumber = 0;
    Entity pad;
    Entity player;
    int reactions = 0;
};

} // namespace

TEST(GameplayPhysics, BouncePad_VelocityWrittenOnCollisionLaunchesThePlayerNextStep) {
    PadGame game([](engine::EventContext& ctx, Entity player, Entity) {
        ctx.set(player, &VelocityComponent::yMetersPerSecond, 6.0f);
    });
    ASSERT_TRUE(game.tickUntilReacted());
    EXPECT_EQ(game.reactions, 1);

    // The write waits for the next PhysicsSyncIn: the body has not been launched yet.
    EXPECT_TRUE(game.world.hasPendingWrite<VelocityComponent>(game.player));
    EXPECT_LT(game.body(game.player).linearVelocityMetersPerSecond.y, 1.0f);

    game.tick();
    EXPECT_FALSE(game.world.hasPendingWrite<VelocityComponent>(game.player));
    EXPECT_GT(game.body(game.player).linearVelocityMetersPerSecond.y, 5.0f);
    EXPECT_GT(game.world.get<PositionComponent>(game.player).yMeters, 1.0f);
}

TEST(GameplayPhysics, CrumblingPlatform_TurnedIntoASensorOnCollisionLetsThePlayerFall) {
    PadGame game([](engine::EventContext& ctx, Entity, Entity pad) {
        ctx.set(pad, &BoxColliderComponent::isSensor, true);
    });
    ASSERT_TRUE(game.tickUntilReacted());
    const float restingY = game.world.get<PositionComponent>(game.player).yMeters;

    for (int i = 0; i < 60; ++i) {
        game.tick();
    }
    EXPECT_LT(game.world.get<PositionComponent>(game.player).yMeters, restingY - 1.0f);
    EXPECT_EQ(game.reactions, 1); // the recreated pad publishes no second contact Begin
}
