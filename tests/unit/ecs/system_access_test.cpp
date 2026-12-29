// Checking every system access against its declaration (US-2.3, US-2.33; srs.fr.2.16,
// 2.127, 7.5).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/world.hpp"

using ecs_test::HealthComponent;
using ecs_test::MarkerTag;
using ecs_test::PingEvent;
using ecs_test::PongEvent;
using ecs_test::runTick;
using ecs_test::testSystem;
using engine::Entity;
using engine::RunError;
using engine::SystemContext;
using engine::SystemDescription;
using engine::TickPhase;
using engine::World;

namespace {

// Adds a system with the given declaration and update to a world with one entity that has a
// Health and a Position, runs one tick and returns the RunError message, or "".
std::string violation(const std::function<void(SystemDescription&)>& declare,
                      const std::function<void(SystemContext&, Entity)>& act) {
    World world{ecs_test::types()};
    const Entity e = world.createEntity();
    world.add<HealthComponent>(e);
    world.add<engine::PositionComponent>(e);
    world.systems().add(testSystem(
        [declare](SystemDescription& d) {
            d.name("Probe").purpose("Touches the World.").phase(TickPhase::GameplayRules);
            declare(d);
        },
        [act, e](SystemContext& ctx) { act(ctx, e); }));
    try {
        runTick(world, 0);
    } catch (const RunError& error) {
        return error.what();
    }
    return "";
}

void none(SystemDescription&) {
}

} // namespace

// srs.fr.2.127: an undeclared read stops the run, naming the system, the type and the operation.
TEST(SystemAccessCheck, UndeclaredRead_IsARunErrorNamingSystemTypeAndOperation) {
    const std::string message = violation(none, [](SystemContext& ctx, Entity) {
        ctx.each<const HealthComponent>([](const HealthComponent&) {});
    });

    EXPECT_NE(message.find("Probe"), std::string::npos) << message;
    EXPECT_NE(message.find("read of Health"), std::string::npos) << message;
    EXPECT_NE(message.find("each"), std::string::npos) << message;
}

TEST(SystemAccessCheck, WriteNeedsAWriteDeclaration) {
    EXPECT_NE(
        violation([](SystemDescription& d) { d.reads<HealthComponent>(); },
                  [](SystemContext& ctx, Entity e) { ctx.get<HealthComponent>(e).points = 1; })
            .find("write of Health"),
        std::string::npos);
    EXPECT_EQ(violation([](SystemDescription& d) { d.reads<HealthComponent>(); },
                        [](SystemContext& ctx, Entity e) {
                            EXPECT_EQ(ctx.get<const HealthComponent>(e).points, 100);
                        }),
              "");
}

TEST(SystemAccessCheck, ADeclaredWrite_AllowsReadingToo) {
    EXPECT_EQ(violation([](SystemDescription& d) { d.writes<HealthComponent>(); },
                        [](SystemContext& ctx, Entity e) {
                            ctx.get<HealthComponent>(e).points -= 1;
                            EXPECT_TRUE(ctx.has<HealthComponent>(e));
                            ctx.each<const HealthComponent>([](const HealthComponent&) {});
                        }),
              "");
}

TEST(SystemAccessCheck, StructuralCommands_NeedTheirDeclarations) {
    EXPECT_NE(
        violation(none, [](SystemContext& ctx, Entity) { (void)ctx.commands().createEntity(); })
            .find("createsEntities()"),
        std::string::npos);
    EXPECT_NE(violation(none, [](SystemContext& ctx, Entity e) { ctx.commands().destroy(e); })
                  .find("destroysEntities()"),
              std::string::npos);
    EXPECT_NE(violation(none, [](SystemContext& ctx,
                                 Entity e) { ctx.commands().add<engine::VelocityComponent>(e); })
                  .find("write of Velocity"),
              std::string::npos);
    EXPECT_NE(violation(none, [](SystemContext& ctx,
                                 Entity e) { ctx.commands().setParent(e, engine::nullEntity); })
                  .find("write of Hierarchy"),
              std::string::npos);
    EXPECT_EQ(
        violation(
            [](SystemDescription& d) { d.createsEntities().writes<engine::VelocityComponent>(); },
            [](SystemContext& ctx, Entity) {
                const Entity made = ctx.commands().createEntity();
                ctx.commands().add<engine::VelocityComponent>(made);
            }),
        "");
}

TEST(SystemAccessCheck, EnabledFlagsAndRandom_NeedTheirDeclarations) {
    EXPECT_NE(violation(none, [](SystemContext& ctx, Entity e) { ctx.setEnabled(e, false); })
                  .find("togglesEnabled()"),
              std::string::npos);
    EXPECT_NE(violation(none, [](SystemContext& ctx,
                                 Entity e) { ctx.setComponentEnabled<HealthComponent>(e, false); })
                  .find("write of Health"),
              std::string::npos);
    EXPECT_NE(violation(none, [](SystemContext& ctx, Entity) { (void)ctx.random().next(); })
                  .find("usesRandom()"),
              std::string::npos);
}

namespace {

// A system that declares only its subscription and does something in the handler.
class Handler final : public engine::ISystem {
public:
    explicit Handler(std::function<void(engine::EventContext&)> act)
        : act_(std::move(act)) {}
    void describe(SystemDescription& d) const override {
        d.name("Handler")
            .purpose("Touches the World in a handler.")
            .phase(TickPhase::GameplayRules)
            .subscribes<PingEvent>();
    }
    void setup(SystemContext& ctx) override { ctx.subscribe<PingEvent>(&Handler::onPing); }
    void update(SystemContext&) override {}
    void onPing(const engine::EventInfo&, const PingEvent&, engine::EventContext& ctx) {
        act_(ctx);
    }

private:
    std::function<void(engine::EventContext&)> act_;
};

// What Handler's act throws when another system, which declares everything, sends the event.
std::string violationInHandler(const std::function<void(engine::EventContext&, Entity)>& act) {
    World world{ecs_test::types()};
    const Entity e = world.createEntity();
    world.add<HealthComponent>(e);
    world.systems().add([&act, e] {
        return std::make_unique<Handler>([&act, e](engine::EventContext& ctx) { act(ctx, e); });
    });
    world.systems().add(testSystem(
        [](SystemDescription& d) {
            d.name("Sender")
                .purpose("Sends the event.")
                .phase(TickPhase::GameplayInput)
                .writes<HealthComponent, MarkerTag, engine::HierarchyComponent>()
                .publishes<PingEvent, PongEvent>()
                .subscribes<PongEvent>()
                .createsEntities()
                .destroysEntities()
                .togglesEnabled()
                .usesRandom();
        },
        [](SystemContext& ctx) { ctx.publish(PingEvent{}); }));
    try {
        runTick(world, 0);
    } catch (const RunError& error) {
        return error.what();
    }
    return "";
}

} // namespace

// srs.fr.2.127: every operation is checked, in update() and in an event handler alike. A handler
// is checked against its own system's declaration, not the sender's.
TEST(SystemAccessCheck, EveryUndeclaredOperation_StopsTheRunFromUpdateAndFromAHandler) {
    struct SharedCase {
        std::string operation; // and the type or flag the message names
        std::string subject;
        std::function<void(engine::EventContext&, Entity)> act;
    };
    const std::vector<SharedCase> shared = {
        {"each", "read of Health",
         [](engine::EventContext& ctx, Entity) {
             ctx.each<const HealthComponent>([](const HealthComponent&) {});
         }},
        {"single", "read of Health",
         [](engine::EventContext& ctx, Entity) { (void)ctx.single<const HealthComponent>(); }},
        {"get", "read of Health",
         [](engine::EventContext& ctx, Entity e) { (void)ctx.get<const HealthComponent>(e); }},
        {"tryGet", "read of Health",
         [](engine::EventContext& ctx, Entity e) { (void)ctx.tryGet<const HealthComponent>(e); }},
        {"set", "write of Health",
         [](engine::EventContext& ctx, Entity e) { ctx.set(e, &HealthComponent::points, 1); }},
        {"has", "read of Health",
         [](engine::EventContext& ctx, Entity e) { (void)ctx.has<HealthComponent>(e); }},
        {"isComponentEnabled", "read of Health",
         [](engine::EventContext& ctx, Entity e) {
             (void)ctx.isComponentEnabled<HealthComponent>(e);
         }},
        {"setComponentEnabled", "write of Health",
         [](engine::EventContext& ctx, Entity e) {
             ctx.setComponentEnabled<HealthComponent>(e, false);
         }},
        {"setEnabled", "togglesEnabled()",
         [](engine::EventContext& ctx, Entity e) { ctx.setEnabled(e, false); }},
        {"createEntity", "createsEntities()",
         [](engine::EventContext& ctx, Entity) { (void)ctx.commands().createEntity(); }},
        {"destroy", "destroysEntities()",
         [](engine::EventContext& ctx, Entity e) { ctx.commands().destroy(e); }},
        {"setParent", "write of Hierarchy",
         [](engine::EventContext& ctx, Entity e) {
             ctx.commands().setParent(e, engine::nullEntity);
         }},
        {"add", "write of Marker",
         [](engine::EventContext& ctx, Entity e) { ctx.commands().add<MarkerTag>(e); }},
        {"remove", "write of Health",
         [](engine::EventContext& ctx, Entity e) { ctx.commands().remove<HealthComponent>(e); }},
        {"random", "usesRandom()", [](engine::EventContext& ctx, Entity) { (void)ctx.random(); }},
        {"publish", "event Pong",
         [](engine::EventContext& ctx, Entity) { ctx.publish(PongEvent{}); }},
    };
    for (const SharedCase& c : shared) {
        for (const bool handler : {false, true}) {
            const std::string message = handler
                                            ? violationInHandler(c.act)
                                            : violation(none, [&c](SystemContext& ctx, Entity e) {
                                                  engine::EventContext view(ctx);
                                                  c.act(view, e);
                                              });
            SCOPED_TRACE(c.operation + (handler ? " in a handler: " : ": ") + message);
            EXPECT_NE(message.find(handler ? "system Handler: " : "system Probe: "),
                      std::string::npos);
            EXPECT_NE(message.find(c.operation), std::string::npos);
            EXPECT_NE(message.find(c.subject), std::string::npos);
        }
    }

    // Mutable reference access and writeUntracked exist only on SystemContext (in update()).
    struct UpdateOnlyCase {
        std::string operation;
        std::string subject;
        std::function<void(SystemContext&, Entity)> act;
    };
    const std::vector<UpdateOnlyCase> updateOnly = {
        {"each", "write of Health",
         [](SystemContext& ctx, Entity) { ctx.each<HealthComponent>([](HealthComponent&) {}); }},
        {"tryGet", "write of Health",
         [](SystemContext& ctx, Entity e) { (void)ctx.tryGet<HealthComponent>(e); }},
        {"writeUntracked", "untracked write of Health",
         [](SystemContext& ctx, Entity e) { ctx.writeUntracked(e, HealthComponent{}); }},
    };
    for (const UpdateOnlyCase& c : updateOnly) {
        const std::string message = violation(none, c.act);
        SCOPED_TRACE(c.operation + ": " + message);
        EXPECT_NE(message.find("system Probe: "), std::string::npos);
        EXPECT_NE(message.find(c.operation), std::string::npos);
        EXPECT_NE(message.find(c.subject), std::string::npos);
    }
}

// srs.fr.7.5: with the declaration, systems draw from the run's seeded generator.
TEST(SystemAccessCheck, Random_FollowsTheRunsSeed) {
    const auto draws = [](std::uint64_t seed) {
        World world{ecs_test::types()};
        world.beginRun(seed);
        std::vector<std::uint32_t> values;
        world.systems().add(testSystem(
            [](SystemDescription& d) {
                d.name("Dice").purpose("Rolls dice.").phase(TickPhase::GameplayRules).usesRandom();
            },
            [&values](SystemContext& ctx) { values.push_back(ctx.random().nextBelow(1000)); }));
        for (engine::Tick tick = 0; tick < 5; ++tick) {
            runTick(world, tick);
        }
        return values;
    };

    EXPECT_EQ(draws(42), draws(42));
    EXPECT_NE(draws(42), draws(43));
}

// srs.fr.2.57, 2.16: a filter reads the entity's tag or layer, so it is declared like any read.
TEST(SystemAccessCheck, QueryFilter_NeedsEntityInfoDeclared) {
    const auto queryUntagged = [](SystemContext& ctx, Entity) {
        ctx.query<const HealthComponent>()
            .withTag(engine::untaggedTag)
            .each([](const HealthComponent&) {});
    };
    EXPECT_NE(violation([](SystemDescription& d) { d.reads<HealthComponent>(); }, queryUntagged)
                  .find("read of EntityInfo"),
              std::string::npos);
    EXPECT_EQ(
        violation(
            [](SystemDescription& d) { d.reads<HealthComponent, engine::EntityInfoComponent>(); },
            queryUntagged),
        "");
}

// Counting only reads, also with a component type that each() could write.
TEST(SystemAccessCheck, QueryCount_NeedsOnlyARead) {
    std::size_t found = 0;
    EXPECT_EQ(violation([](SystemDescription& d) { d.reads<HealthComponent>(); },
                        [&found](SystemContext& ctx, Entity) {
                            found = ctx.query<HealthComponent>().count();
                        }),
              "");
    EXPECT_EQ(found, 1u);
}
