// Gameplay systems (US-6.1; srs.fr.6.1, 6.3, 6.4).
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/world.hpp"

namespace {

using ecs_test::HealthComponent;
using ecs_test::runTick;
using ecs_test::testSystem;
using engine::RunError;
using engine::SystemContext;
using engine::SystemDescription;
using engine::TickPhase;
using engine::World;

void defineGroups(World& world) {
    world.systems().defineGroup("Rules", TickPhase::GameplayRules, "The game's rules.");
    world.systems().defineGroup("Sync", TickPhase::PhysicsSyncOut, "Not a gameplay phase.");
}

// A gameplay system of the group Rules that takes one point of Health per tick.
engine::SystemFactory drain() {
    return testSystem(
        [](SystemDescription& d) {
            d.name("Drain").purpose("Takes one point of health per tick.").group("Rules");
            d.writes<HealthComponent>();
        },
        [](SystemContext& ctx) {
            ctx.each<HealthComponent>([](HealthComponent& h) { --h.points; });
        });
}

std::string refusal(World& world, const engine::SystemFactory& factory) {
    try {
        world.systems().addGameplay(factory);
    } catch (const RunError& error) {
        return error.what();
    }
    return "accepted";
}

} // namespace

// srs.fr.6.1: a gameplay system belongs to a group of the GameplayInput or GameplayRules phase;
// the schema tells gameplay systems from engine systems.
TEST(GameplaySystem, InAGroupOfAGameplayPhase_IsAccepted) {
    World world{ecs_test::types()};
    defineGroups(world);
    const engine::SystemId gameplay = world.systems().addGameplay(drain());
    const engine::SystemId engineSystem =
        world.systems().add(testSystem(ecs_test::named("Engine", TickPhase::PhysicsSyncIn)));

    EXPECT_TRUE(world.systems().isGameplay(gameplay));
    EXPECT_FALSE(world.systems().isGameplay(engineSystem));
    const engine::Schema schema = engine::buildSchema(world);
    ASSERT_EQ(schema.systems.size(), 2u);
    EXPECT_FALSE(schema.systems[0].gameplay); // Engine runs first, in PhysicsSyncIn
    EXPECT_TRUE(schema.systems[1].gameplay);
}

// srs.fr.6.1, D-27: a gameplay system without a group, in another phase or with untracked
// writes is refused, and nothing is added.
TEST(GameplaySystem, OutsideAGameplayGroup_IsRefused) {
    World world{ecs_test::types()};
    defineGroups(world);

    EXPECT_NE(refusal(world, testSystem(ecs_test::named("Loose", TickPhase::GameplayRules)))
                  .find("a gameplay system belongs to a system group"),
              std::string::npos);
    EXPECT_NE(refusal(world, testSystem([](SystemDescription& d) {
                          d.name("Syncing").purpose("In the wrong phase.").group("Sync");
                      }))
                  .find("runs in the GameplayInput or GameplayRules phase, not in PhysicsSyncOut"),
              std::string::npos);
    EXPECT_NE(
        refusal(world, testSystem([](SystemDescription& d) {
                    d.name("Untracked").purpose("Writes like an engine system.").group("Rules");
                    d.writesUntracked<engine::PositionComponent>();
                }))
            .find("only engine systems may declare untracked writes"),
        std::string::npos);
    EXPECT_EQ(world.systems().size(), 0u);
}

// srs.fr.6.3, D-23: each World has its own instance of a gameplay system and its state lives in
// components, so two Worlds never share it.
TEST(GameplaySystem, StateLivesInComponentsOfEachWorld) {
    World first{ecs_test::types()};
    World second{ecs_test::types()};
    for (World* world : {&first, &second}) {
        defineGroups(*world);
        world->systems().addGameplay(drain());
        world->add(world->createEntity(), HealthComponent{100});
    }

    for (engine::Tick tick = 0; tick < 3; ++tick) {
        runTick(first, tick);
    }
    runTick(second, 0);

    EXPECT_EQ(first.single<HealthComponent>().points, 97);
    EXPECT_EQ(second.single<HealthComponent>().points, 99);
}

// srs.fr.6.4, 7.5: a gameplay system draws randomness only from the gameplay random number
// generator, which it declares; the same seed gives the same draws.
TEST(GameplaySystem, RandomnessComesOnlyFromTheDeclaredGenerator) {
    std::vector<std::uint32_t> draws[2];
    for (int run = 0; run < 2; ++run) {
        World world{ecs_test::types()};
        defineGroups(world);
        std::vector<std::uint32_t>& out = draws[run];
        world.systems().addGameplay(testSystem(
            [](SystemDescription& d) {
                d.name("Dice").purpose("Rolls a die each tick.").group("Rules").usesRandom();
            },
            [&out](SystemContext& ctx) { out.push_back(ctx.random().nextBelow(6)); }));
        world.beginRun(1234);
        for (engine::Tick tick = 0; tick < 5; ++tick) {
            runTick(world, tick);
        }
    }
    EXPECT_EQ(draws[0], draws[1]);

    World world{ecs_test::types()};
    defineGroups(world);
    world.systems().addGameplay(testSystem(
        [](SystemDescription& d) { d.name("Cheat").purpose("Draws undeclared.").group("Rules"); },
        [](SystemContext& ctx) { (void)ctx.random().next(); }));
    EXPECT_THROW(runTick(world, 0), RunError);
}
