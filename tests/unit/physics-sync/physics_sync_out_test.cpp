// The ECS and the physics world in step (US-3.2; srs.fr.3.11 to 3.13, 3.18, 3.22, 3.37, 3.48).
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_sync.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::SystemContext;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;
using engine::World;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// A gameplay system for tests: runs `body` in GameplayInput, before PhysicsSyncIn.
class GameplayInput final : public engine::ISystem {
public:
    explicit GameplayInput(std::function<void(SystemContext&)> body)
        : body_(std::move(body)) {}
    void describe(engine::SystemDescription& d) const override {
        d.name("TestInput")
            .purpose("Writes components like a gameplay system.")
            .phase(TickPhase::GameplayInput)
            .writes<PositionComponent, VelocityComponent>();
    }
    void update(SystemContext& ctx) override { body_(ctx); }

private:
    std::function<void(SystemContext&)> body_;
};

// A World on the game loop's phases, connected to Box2D the way a game does it.
struct Game {
    Game() { engine::physics_sync::connectPhysics(world, simulation, sync, physics); }

    void tick(int count = 1) {
        const engine::InputActionState input;
        for (int i = 0; i < count; ++i) {
            for (const TickPhase phase : engine::tickPhases) {
                simulation.runPhase(phase, engine::TickContext{tickNumber, input});
            }
            ++tickNumber;
        }
    }

    Entity body(Vec2 at, std::optional<RigidBodyType> type) {
        const Entity e = world.createEntity();
        world.add(e, PositionComponent{at.x, at.y, 0.0f, 1.0f, 1.0f});
        world.add(e, VelocityComponent{});
        world.add(e, BoxColliderComponent{});
        if (type) {
            world.add(e, RigidBodyComponent{*type, 1.0f, 1.0f, 0.0f, false});
        }
        return e;
    }

    const PositionComponent& position(Entity e) const { return world.get<PositionComponent>(e); }
    const VelocityComponent& velocity(Entity e) const { return world.get<VelocityComponent>(e); }
    engine::physics::BodyState bodyState(Entity e) const {
        return physics.bodyState(*physics.findBody(world.idOf(e)));
    }

    engine::physics_box2d::Box2DPhysicsAdapter physics;
    engine::physics_sync::PhysicsSync sync{physics};
    World world{types()};
    engine::EcsSimulation simulation{world};
    engine::Tick tickNumber = 0;
};

} // namespace

TEST(PhysicsSyncOut, DynamicBody_PositionAndVelocityComeBackToTheEcs) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    game.tick(30);

    EXPECT_LT(game.position(crate).yMeters, 10.0f);
    EXPECT_FLOAT_EQ(game.position(crate).yMeters, game.bodyState(crate).positionMeters.y);
    EXPECT_LT(game.velocity(crate).yMetersPerSecond, -4.0f);            // about -5 m/s after 0.5 s
    EXPECT_FALSE(game.world.hasPendingWrite<PositionComponent>(crate)); // written untracked
}

TEST(PhysicsSyncOut, StaticBody_IsNeverMovedAndItsVelocityIgnored) {
    Game game;
    const Entity wall = game.body({3, 3}, std::nullopt);
    game.world.get<VelocityComponent>(wall) = VelocityComponent{5, 0};
    game.world.markWritten<VelocityComponent>(wall);
    game.tick(30);

    EXPECT_EQ(game.bodyState(wall).positionMeters, (Vec2{3, 3}));
    EXPECT_EQ(game.position(wall).xMeters, 3.0f);
}

TEST(PhysicsSyncOut, KinematicBody_MovesAtItsVelocityComponent) {
    Game game;
    const Entity platform = game.body({0, 0}, RigidBodyType::Kinematic);
    game.world.get<VelocityComponent>(platform) = VelocityComponent{2, 0};
    game.tick(60);

    EXPECT_NEAR(game.position(platform).xMeters, 2.0f, 1e-3f);
    EXPECT_EQ(game.velocity(platform).xMetersPerSecond, 2.0f); // physics leaves it alone
}

TEST(PhysicsSyncIn, GameplayPositionWrite_TeleportsTheBodyAndClearsTheMark) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    bool teleport = false;
    game.world.systems().add([&] {
        return std::make_unique<GameplayInput>([&](SystemContext& ctx) {
            if (teleport) {
                ctx.get<PositionComponent>(crate).xMeters = 7.0f; // marks a pending write
                teleport = false;
            }
        });
    });
    game.tick(10);
    teleport = true;
    game.tick();

    EXPECT_NEAR(game.bodyState(crate).positionMeters.x, 7.0f, 1e-4f);
    EXPECT_NEAR(game.position(crate).xMeters, 7.0f, 1e-4f);
    EXPECT_FALSE(game.world.hasPendingWrite<PositionComponent>(crate));
}

TEST(PhysicsSyncIn, GameplayVelocityWrite_SetsTheBodyVelocity) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    bool kick = true;
    game.world.systems().add([&] {
        return std::make_unique<GameplayInput>([&](SystemContext& ctx) {
            if (kick) {
                ctx.get<VelocityComponent>(crate).xMetersPerSecond = 3.0f;
                kick = false;
            }
        });
    });
    game.tick(30);

    EXPECT_NEAR(game.velocity(crate).xMetersPerSecond, 3.0f, 1e-3f);
    EXPECT_GT(game.position(crate).xMeters, 1.0f);
}

TEST(PhysicsSyncOut, ComponentWrittenAfterSyncIn_KeepsTheWrittenValue) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    game.tick(5);
    // A write after this tick's synchronization-in stays pending (srs.fr.3.48).
    game.world.get<PositionComponent>(crate).yMeters = 50.0f;
    game.world.markWritten<PositionComponent>(crate);
    const engine::InputActionState input;
    for (const TickPhase phase : {TickPhase::PhysicsStep, TickPhase::PhysicsSyncOut}) {
        game.simulation.runPhase(phase, engine::TickContext{game.tickNumber, input});
    }

    EXPECT_EQ(game.position(crate).yMeters, 50.0f);
    EXPECT_TRUE(game.world.hasPendingWrite<PositionComponent>(crate));
}

TEST(PhysicsSyncOut, DynamicChild_PositionIsWrittenRelativeToItsParent) {
    Game game;
    const Entity parent = game.world.createEntity();
    game.world.add(parent, PositionComponent{10, 0, std::numbers::pi_v<float> / 2, 2, 2});
    const Entity crate = game.body({0, 0}, RigidBodyType::Dynamic);
    game.world.get<PositionComponent>(crate) = PositionComponent{1, 0, 0, 1, 1};
    game.world.setParent(crate, parent);
    game.tick();

    // Local (1, 0) under a parent at (10, 0), turned a quarter and scaled 2: world (10, 2).
    EXPECT_NEAR(game.bodyState(crate).positionMeters.x, 10.0f, 0.01f);
    const engine::WorldTransform parentWorld =
        engine::compose(engine::worldOrigin, game.position(parent));
    const engine::WorldTransform world = engine::compose(parentWorld, game.position(crate));
    EXPECT_NEAR(world.position.x, game.bodyState(crate).positionMeters.x, 1e-4f);
    EXPECT_NEAR(world.position.y, game.bodyState(crate).positionMeters.y, 1e-4f);
}

TEST(PhysicsSyncIn, StaticChild_FollowsItsParent) {
    Game game;
    const Entity parent = game.world.createEntity();
    game.world.add(parent, PositionComponent{});
    const Entity sensor = game.body({2, 0}, std::nullopt);
    game.world.setParent(sensor, parent);
    game.tick();
    game.world.get<PositionComponent>(parent).xMeters = 5.0f; // the parent moves
    game.tick();

    EXPECT_NEAR(game.bodyState(sensor).positionMeters.x, 7.0f, 1e-4f);
}

TEST(PhysicsSyncOut, Declaration_WritesPositionAndVelocityUntracked) {
    Game game;
    const auto id = game.world.systems().find("PhysicsSyncOut");
    ASSERT_TRUE(id.has_value());

    EXPECT_EQ(game.world.systems().phaseOf(*id), TickPhase::PhysicsSyncOut);
    EXPECT_EQ(game.world.systems().declaration(*id).writesUntracked.size(), 2u);
    EXPECT_TRUE(game.world.systems().declaration(*id).writes.empty());
}

// --- US-3.3: Collision events and raycasts through the ECS ---

namespace {

// Records every Collision event it receives (GameplayRules phase).
class CollisionListener final : public engine::ISystem {
public:
    explicit CollisionListener(std::vector<engine::CollisionEvent>& received)
        : received_(received) {}
    void describe(engine::SystemDescription& d) const override {
        d.name("CollisionListener")
            .purpose("Records collisions.")
            .phase(TickPhase::GameplayRules)
            .subscribes<engine::CollisionEvent>();
    }
    void setup(SystemContext& ctx) override {
        ctx.subscribe<engine::CollisionEvent>(&CollisionListener::onCollision);
    }
    void update(SystemContext&) override {}
    void onCollision(const engine::EventInfo&, const engine::CollisionEvent& event,
                     SystemContext&) {
        received_.push_back(event);
    }

private:
    std::vector<engine::CollisionEvent>& received_;
};

} // namespace

TEST(PhysicsSyncOut, CrateLanding_PublishesOneCollisionNamingTheColliders) {
    Game game;
    std::vector<engine::CollisionEvent> received;
    game.world.systems().add([&] { return std::make_unique<CollisionListener>(received); });
    const Entity floor = game.body({0, 0}, std::nullopt);
    game.world.get<BoxColliderComponent>(floor).widthMeters = 20.0f;
    const Entity crate = game.body({0, 1.5f}, RigidBodyType::Dynamic);
    game.world.remove<BoxColliderComponent>(crate);
    game.world.add(crate, engine::CircleColliderComponent{});
    game.tick(60);

    ASSERT_EQ(received.size(), 1u);
    EXPECT_EQ(received[0].a, game.world.idOf(floor)); // the lower id
    EXPECT_EQ(received[0].b, game.world.idOf(crate));
    EXPECT_EQ(received[0].phase, engine::CollisionPhase::Begin);
    EXPECT_FALSE(received[0].sensor);
    EXPECT_TRUE(engine::hasColliderPair(received[0], engine::ColliderKind::Box,
                                        engine::ColliderKind::Circle));
    EXPECT_FALSE(engine::hasColliderPair(received[0], engine::ColliderKind::Circle,
                                         engine::ColliderKind::Box));
}

// srs.fr.2.116, 3.58: an entity destroyed in an earlier phase of the tick gets no CollisionEvent,
// although its body still takes part in that tick's step until the next synchronization-in.
TEST(PhysicsSyncOut, EntityDestroyedBeforeCollection_PublishesNoCollision) {
    Game game;
    std::vector<engine::CollisionEvent> received;
    game.world.systems().add([&] { return std::make_unique<CollisionListener>(received); });
    const Entity floor = game.body({0, 0}, std::nullopt);
    const Entity crate = game.body({0, 0.9f}, RigidBodyType::Dynamic); // overlaps in the first step
    game.simulation.setPhysicsStep([&](const engine::TickContext& /*context*/) {
        game.physics.step(static_cast<float>(engine::fixedDeltaSeconds));
        game.world.destroyEntity(crate);
    });
    game.tick(1);

    ASSERT_FALSE(game.physics.collisionEvents().empty()); // the adapter still reports the touch
    EXPECT_TRUE(game.world.isAlive(floor));
    EXPECT_TRUE(received.empty());
}

TEST(PhysicsSyncOut, ColliderPairBits_MatchTheAdapterNumbering) {
    for (std::uint8_t a = 0; a < engine::colliderKindCount; ++a) {
        for (std::uint8_t b = 0; b < engine::colliderKindCount; ++b) {
            engine::CollisionEvent event;
            event.colliderPairs = engine::physics::colliderPairBit(a, b);
            EXPECT_TRUE(
                engine::hasColliderPair(event, engine::ColliderKind{a}, engine::ColliderKind{b}));
        }
    }
}

TEST(PhysicsQueries, Raycast_FindsAnEntityByItsLayer) {
    Game game;
    const Entity wall = game.body({5, 0}, std::nullopt);
    game.world.get<engine::EntityInfoComponent>(wall).layer = 3;
    game.tick();
    const engine::physics_sync::PhysicsQueries queries{game.physics};

    const auto hit = queries.raycast({0, 0}, {1, 0}, 10.0f, engine::physics::LayerMask{1} << 3);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->entity, game.world.idOf(wall));
    EXPECT_EQ(queries.raycast({0, 0}, {1, 0}, 10.0f, engine::physics::LayerMask{1}), std::nullopt);
}

// --- US-3.4: runtime collider changes and forces (srs.fr.3.21, 3.25, 3.59) ---

namespace {

struct LogCollector final : engine::ILogSink {
    void write(engine::LogEntry entry) override { entries.push_back(std::move(entry)); }
    std::vector<engine::LogEntry> entries;
};

// A Game whose PhysicsSync logs, and whose gameplay pushes through PhysicsCommands.
struct LoggingGame {
    LoggingGame() { engine::physics_sync::connectPhysics(world, simulation, sync, physics); }
    void tick(int count = 1) {
        const engine::InputActionState input;
        for (int i = 0; i < count; ++i) {
            for (const TickPhase phase : engine::tickPhases) {
                simulation.runPhase(phase, engine::TickContext{tickNumber, input});
            }
            ++tickNumber;
        }
    }
    Entity body(Vec2 at, std::optional<RigidBodyType> type) {
        const Entity e = world.createEntity();
        world.add(e, PositionComponent{at.x, at.y, 0.0f, 1.0f, 1.0f});
        world.add(e, VelocityComponent{});
        world.add(e, BoxColliderComponent{});
        if (type) {
            world.add(e, RigidBodyComponent{*type, 1.0f, 0.0f, 0.0f, false}); // no gravity
        }
        return e;
    }

    LogCollector log;
    engine::physics_box2d::Box2DPhysicsAdapter physics;
    engine::physics_sync::PhysicsSync sync{physics, &log};
    engine::physics_sync::PhysicsCommands commands{sync};
    World world{types()};
    engine::EcsSimulation simulation{world};
    engine::Tick tickNumber = 0;
};

} // namespace

TEST(PhysicsSyncIn, ColliderResizedAtRuntime_TheShapeFollows) {
    Game game;
    const Entity wall = game.body({5, 0}, std::nullopt);
    game.tick();
    game.world.get<BoxColliderComponent>(wall).widthMeters = 4.0f;
    game.tick();

    const engine::physics_sync::PhysicsQueries queries{game.physics};
    EXPECT_NEAR(queries.raycast({0, 0}, {1, 0}, 10.0f)->distanceMeters, 3.0f, 1e-4f);
}

TEST(PhysicsSyncIn, ColliderTurnedIntoASensor_StopsHoldingTheCrate) {
    Game game;
    const Entity floor = game.body({0, 0}, std::nullopt);
    game.world.get<BoxColliderComponent>(floor).widthMeters = 20.0f;
    const Entity crate = game.body({0, 1.0f}, RigidBodyType::Dynamic);
    game.tick(60);
    ASSERT_NEAR(game.position(crate).yMeters, 1.0f, 0.02f); // resting

    game.world.get<BoxColliderComponent>(floor).isSensor = true; // recreated as a sensor
    game.tick(60);
    EXPECT_LT(game.position(crate).yMeters, -1.0f);
}

TEST(PhysicsCommands, ImpulseAndForces_MoveADynamicBodyAndAddUp) {
    LoggingGame game;
    const Entity jumper = game.body({0, 0}, RigidBodyType::Dynamic);
    game.tick();
    game.commands.applyImpulse(game.world.idOf(jumper), Vec2{0.0f, 2.0f}); // 1 kg: +2 m/s
    game.commands.applyImpulse(game.world.idOf(jumper), Vec2{0.0f, 1.0f}); // adds up: 3 m/s
    game.tick();

    EXPECT_NEAR(game.world.get<VelocityComponent>(jumper).yMetersPerSecond, 3.0f, 1e-3f);
    EXPECT_TRUE(game.log.entries.empty());
}

TEST(PhysicsCommands, PushOnAStaticBody_IsDroppedWithOneInfoMessage) {
    LoggingGame game;
    const Entity wall = game.body({0, 0}, std::nullopt);
    game.tick();
    game.commands.applyImpulse(game.world.idOf(wall), Vec2{5.0f, 0.0f});
    game.commands.applyForce(game.world.idOf(wall), Vec2{5.0f, 0.0f});
    game.tick(2);

    ASSERT_EQ(game.log.entries.size(), 1u);
    EXPECT_EQ(game.log.entries[0].severity, engine::LogSeverity::Info);
    EXPECT_EQ(game.log.entries[0].entity, game.world.idOf(wall));
    EXPECT_EQ(game.world.get<PositionComponent>(wall).xMeters, 0.0f);
}

// --- US-2.26: destruction and disable timing (srs.fr.2.117, 2.118) ---

namespace {

// Reacts to every Collision event in the PhysicsSyncOut dispatch.
class CollisionHandler final : public engine::ISystem {
public:
    using Handler = std::function<void(const engine::CollisionEvent&, SystemContext&)>;
    explicit CollisionHandler(Handler handler)
        : handler_(std::move(handler)) {}
    void describe(engine::SystemDescription& d) const override {
        d.name("CollisionHandler")
            .purpose("Destroys or disables entities on a collision.")
            .phase(TickPhase::PhysicsSyncOut)
            .subscribes<engine::CollisionEvent>()
            .destroysEntities()
            .togglesEnabled();
    }
    void setup(SystemContext& ctx) override {
        ctx.subscribe<engine::CollisionEvent>(&CollisionHandler::onCollision);
    }
    void update(SystemContext&) override {}
    void onCollision(const engine::EventInfo&, const engine::CollisionEvent& event,
                     SystemContext& ctx) {
        handler_(event, ctx);
    }

private:
    Handler handler_;
};

// A coin that two crates touch in the first step: two events of one step name it.
struct CoinAndTwoCrates {
    explicit CoinAndTwoCrates(CollisionHandler::Handler handler) {
        game.world.systems().add([handler] { return std::make_unique<CollisionHandler>(handler); });
        coin = game.body({0, 0}, std::nullopt);
        game.body({-0.9f, 0}, RigidBodyType::Dynamic);
        game.body({0.9f, 0}, RigidBodyType::Dynamic);
    }
    Game game;
    Entity coin{};
};

} // namespace

TEST(DestructionTiming, HandlerDestroysInSyncOut_EveryEventStillFindsTheEntity) {
    engine::EntityId coinId = engine::noEntity;
    int found = 0;
    CoinAndTwoCrates scene([&](const engine::CollisionEvent&, SystemContext& ctx) {
        const std::optional<Entity> coin = ctx.find(coinId);
        ASSERT_TRUE(coin.has_value());
        ++found;
        if (found == 1) {
            ctx.commands().destroy(*coin);
        }
    });
    coinId = scene.game.world.idOf(scene.coin);
    scene.game.tick();

    EXPECT_EQ(found, 2);
    EXPECT_FALSE(scene.game.world.isAlive(scene.coin));           // gone at the end of the phase
    EXPECT_TRUE(scene.game.physics.findBody(coinId).has_value()); // the body waits for sync-in
    scene.game.tick();
    EXPECT_FALSE(scene.game.physics.findBody(coinId).has_value());
}

TEST(DisableTiming, HandlerDisablesInSyncOut_LaterHandlersSeeTheFlagAndTheBodyStopsNextTick) {
    engine::EntityId coinId = engine::noEntity;
    std::vector<bool> enabledSeen;
    CoinAndTwoCrates scene([&](const engine::CollisionEvent&, SystemContext& ctx) {
        const Entity coin = *ctx.find(coinId);
        enabledSeen.push_back(ctx.isEnabled(coin));
        ctx.setEnabled(coin, false);
    });
    coinId = scene.game.world.idOf(scene.coin);
    scene.game.tick();
    EXPECT_EQ(enabledSeen, (std::vector<bool>{true, false}));
    EXPECT_TRUE(scene.game.physics.raycast({0, 5}, {0, -1}, 10.0f).has_value());

    scene.game.tick(30); // no End event, no contact
    EXPECT_EQ(enabledSeen.size(), 2u);
    EXPECT_EQ(scene.game.physics.raycast({0, 5}, {0, -1}, 10.0f), std::nullopt);
    EXPECT_TRUE(scene.game.physics.findBody(coinId).has_value()); // disabled, not destroyed
}

TEST(DisableTiming, DisabledCrate_StaysUntilEnabledAgain) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    game.tick(10);
    game.world.setEnabled(crate, false);
    const float y = game.position(crate).yMeters;
    const float speed = game.velocity(crate).yMetersPerSecond;
    game.tick(30);
    EXPECT_EQ(game.position(crate).yMeters, y);
    EXPECT_EQ(game.velocity(crate).yMetersPerSecond, speed);

    game.world.setEnabled(crate, true);
    game.tick(1);
    EXPECT_LT(game.velocity(crate).yMetersPerSecond, speed); // falls on from its old velocity
}

TEST(DisableTiming, EntityDisabledFromTheStart_GetsItsBodyWhenEnabled) {
    Game game;
    const Entity crate = game.body({0, 10}, RigidBodyType::Dynamic);
    game.world.setEnabled(crate, false);
    game.tick();
    EXPECT_FALSE(game.physics.findBody(game.world.idOf(crate)).has_value());
    game.world.setEnabled(crate, true);
    game.tick();
    EXPECT_TRUE(game.physics.findBody(game.world.idOf(crate)).has_value());
}

// srs.fr.3.59: a disabled body takes a Position write and drops a Velocity write or a push.
TEST(DisableTiming, WritesToADisabledBody_OnlyThePositionApplies) {
    LoggingGame game;
    const Entity crate = game.body({0, 0}, RigidBodyType::Dynamic);
    game.tick();
    game.world.setEnabled(crate, false);
    game.world.get<PositionComponent>(crate).xMeters = 4.0f;
    game.world.markWritten<PositionComponent>(crate);
    game.world.get<VelocityComponent>(crate).xMetersPerSecond = 9.0f;
    game.world.markWritten<VelocityComponent>(crate);
    game.commands.applyImpulse(game.world.idOf(crate), Vec2{5, 0});
    game.tick();

    const engine::physics::BodyState body =
        game.physics.bodyState(*game.physics.findBody(game.world.idOf(crate)));
    EXPECT_EQ(body.positionMeters.x, 4.0f);
    EXPECT_EQ(body.linearVelocityMetersPerSecond.x, 0.0f);
    EXPECT_FALSE(game.world.hasPendingWrite<VelocityComponent>(crate));
    EXPECT_EQ(game.log.entries.size(), 1u); // one Info message per entity per run
}
