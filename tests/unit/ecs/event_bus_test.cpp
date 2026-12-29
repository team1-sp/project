// The event bus (US-2.8; srs.fr.2.46 to 2.47, 2.75 to 2.77, 2.113, 2.115;
// design/ecs-event-bus-design.md).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

using ecs_test::HealthComponent;
using ecs_test::PingEvent;
using ecs_test::PongEvent;
using ecs_test::runTick;
using engine::EventInfo;
using engine::RunError;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::World;

// One handler call, or one update when `seq` is 0.
struct Received {
    std::string by; // "<system>.<handler>"
    std::uint64_t seq = 0;
    Tick publishedTick = 0;
    TickPhase publishedPhase = TickPhase::InputApplication;
    Tick tick = 0; // the tick and phase the handler ran in
    TickPhase ranIn = TickPhase::InputApplication;
    std::int32_t value = 0;
};

using Log = std::vector<Received>;

// What a test system declares and does; empty functions do nothing.
struct Script {
    std::string name;
    TickPhase phase = TickPhase::GameplayRules;
    std::function<void(SystemDescription&)> declare; // more declarations
    std::function<void(SystemContext&)> setup;
    std::function<void(SystemContext&)> update;
    std::function<void(const PingEvent&, engine::EventContext&)>
        onPing; // more work in the Ping handler
    Log* log = nullptr;
};

// A system whose handlers record what they receive.
class EventSystem final : public engine::ISystem {
public:
    explicit EventSystem(Script script)
        : script_(std::move(script)) {}

    void describe(SystemDescription& d) const override {
        d.name(script_.name).purpose("Test system " + script_.name + ".").phase(script_.phase);
        if (script_.declare) {
            script_.declare(d);
        }
    }
    void setup(SystemContext& ctx) override {
        if (script_.setup) {
            script_.setup(ctx);
        }
    }
    void update(SystemContext& ctx) override {
        if (script_.update) {
            script_.update(ctx);
        }
    }

    void onPing(const EventInfo& info, const PingEvent& ping, engine::EventContext& ctx) {
        record("onPing", info, ping.value, ctx);
        if (script_.onPing) {
            script_.onPing(ping, ctx);
        }
    }
    void onPingAgain(const EventInfo& info, const PingEvent& ping, engine::EventContext& ctx) {
        record("onPingAgain", info, ping.value, ctx);
    }
    void onPong(const EventInfo& info, const PongEvent& pong, engine::EventContext& ctx) {
        record("onPong", info, pong.value, ctx);
    }

private:
    void record(const std::string& handler, const EventInfo& info, std::int32_t value,
                const engine::EventContext& ctx) {
        if (script_.log != nullptr) {
            script_.log->push_back(
                Received{script_.name + "." + handler, static_cast<std::uint64_t>(info.seq),
                         info.publishedTick, info.publishedPhase, ctx.tick(), ctx.phase(), value});
        }
    }

    Script script_;
};

engine::SystemId add(World& world, Script script) {
    return world.systems().add([script] { return std::make_unique<EventSystem>(script); });
}

void subscribePing(SystemContext& ctx) {
    ctx.subscribe(&EventSystem::onPing);
}

void subscribePong(SystemContext& ctx) {
    ctx.subscribe(&EventSystem::onPong);
}

void declarePing(SystemDescription& d) {
    d.publishes<PingEvent>();
}

void declarePingHandler(SystemDescription& d) {
    d.subscribes<PingEvent>();
}

// A system that publishes Ping{value} for each value, every tick.
Script sender(TickPhase phase, std::vector<std::int32_t> values, std::string name = "Sender") {
    Script script;
    script.name = std::move(name);
    script.phase = phase;
    script.declare = declarePing;
    script.update = [values](SystemContext& ctx) {
        for (const std::int32_t value : values) {
            ctx.publish(PingEvent{engine::noEntity, value});
        }
    };
    return script;
}

// A system that records every Ping it receives.
Script receiver(std::string name, Log& log, TickPhase phase = TickPhase::GameplayRules) {
    Script script;
    script.name = std::move(name);
    script.phase = phase;
    script.declare = declarePingHandler;
    script.setup = subscribePing;
    script.log = &log;
    return script;
}

std::vector<std::string> whoReceived(const Log& log) {
    std::vector<std::string> names;
    for (const Received& entry : log) {
        names.push_back(entry.by + " " + std::to_string(entry.value));
    }
    return names;
}

void note(Log& log, std::string what, std::int32_t value = 0) {
    Received entry;
    entry.by = std::move(what);
    entry.value = value;
    log.push_back(std::move(entry));
}

// Event types for the registration tests.
struct UndescribedEvent {
    static constexpr std::string_view typeName = "Undescribed";
    std::int32_t value = 0;
};

struct HalfRegisteredEvent {
    static constexpr std::string_view typeName = "HalfRegistered";
    std::int32_t a = 0;
    std::int32_t b = 0;
};

struct HealthEvent {
    static constexpr std::string_view typeName = "Health"; // the name of a component type
};

struct UnregisteredEvent {
    static constexpr std::string_view typeName = "Unregistered";
};

} // namespace

// srs.fr.2.48, 2.82: every event type has a semantic description and declares its payload
// fields, laid out like a component's.
TEST(EventBus, EventTypes_HaveDescriptionsAndPayloadFields) {
    const engine::EventTypeInfo* ping = ecs_test::types().findEvent<PingEvent>();

    ASSERT_NE(ping, nullptr);
    EXPECT_EQ(ping->name, "Ping");
    EXPECT_EQ(ping->description, "A test event that names an entity.");
    EXPECT_EQ(ping->size, sizeof(PingEvent));
    ASSERT_EQ(ping->fields.size(), 2u);
    EXPECT_EQ(ping->fields[0].type, engine::FieldType::EntityRef);
    EXPECT_EQ(ping->fields[1].name, "value");
    EXPECT_EQ(ping->fields[1].offset, offsetof(PingEvent, value));
    EXPECT_EQ(ecs_test::types().events().size(), 2u);
    EXPECT_EQ(ecs_test::types().find(engine::typeIdOf<PingEvent>()), nullptr); // no component
}

// srs.fr.2.39, 2.39: event types are checked like component types.
TEST(EventBus, EventRegistration_IsCheckedLikeComponents) {
    engine::TypeRegistry types;
    types.event<UndescribedEvent>().field("value", &UndescribedEvent::value, engine::Unit::None,
                                          "Any number");
    types.event<HalfRegisteredEvent>()
        .describe("Registers one of its two members.")
        .field("a", &HalfRegisteredEvent::a, engine::Unit::None, "First number");
    types.component<HealthComponent>()
        .describe("Hit points.")
        .field("points", &HealthComponent::points, engine::Unit::None, "Points");
    types.event<HealthEvent>().describe("Shares its name with a component type.");

    try {
        types.finalize();
        FAIL() << "finalize() accepted the event types";
    } catch (const RunError& error) {
        const std::string message = error.what();
        EXPECT_NE(message.find("event Undescribed has no description"), std::string::npos);
        EXPECT_NE(message.find("event HalfRegistered has 2 data members but 1 registered fields"),
                  std::string::npos);
        EXPECT_NE(message.find("two types are named Health"), std::string::npos);
    }
}

// srs.fr.2.47, 2.47: sequence numbers in publication order, the publication tick and phase; the
// handler runs at the end of the publishing phase, not in the subscriber's own phase.
TEST(EventBus, Publish_GivesSequenceNumbersAndThePublicationTick) {
    World world{ecs_test::types()};
    Log log;
    std::vector<std::uint64_t> returned;
    Script send = sender(TickPhase::GameplayInput, {});
    send.update = [&returned](SystemContext& ctx) {
        for (std::int32_t value = 1; value <= 2; ++value) {
            returned.push_back(
                static_cast<std::uint64_t>(ctx.publish(PingEvent{engine::noEntity, value})));
        }
    };
    add(world, send);
    add(world, receiver("Receiver", log));
    world.beginRun();

    runTick(world, 0);
    runTick(world, 1);

    EXPECT_EQ(returned, (std::vector<std::uint64_t>{1, 2, 3, 4}));
    EXPECT_EQ(world.events().lastSeq(), engine::EventSeq{4});
    ASSERT_EQ(log.size(), 4u);
    for (std::size_t i = 0; i < log.size(); ++i) {
        EXPECT_EQ(log[i].seq, i + 1);
        EXPECT_EQ(log[i].publishedTick, i / 2);
        EXPECT_EQ(log[i].publishedPhase, TickPhase::GameplayInput);
        EXPECT_EQ(log[i].tick, i / 2);
        EXPECT_EQ(log[i].ranIn, TickPhase::GameplayInput);
    }
    EXPECT_EQ(world.events().queuedCount(), 0u);
}

// srs.fr.2.47, 2.75: the queue is dispatched after every system of the publishing phase, and the
// handlers' changes are seen by the systems of later phases in the same tick.
TEST(EventBus, Dispatch_RunsAfterThePhaseAndBeforeLaterPhases) {
    World world{ecs_test::types()};
    const engine::Entity target = world.createEntity();
    world.add(target, HealthComponent{100});
    Log log;
    add(world, sender(TickPhase::GameplayInput, {7}));
    Script later;
    later.name = "Later";
    later.phase = TickPhase::GameplayInput;
    later.update = [&log](SystemContext&) { note(log, "Later.update"); };
    add(world, later);
    Script handler = receiver("Receiver", log);
    handler.declare = [](SystemDescription& d) {
        d.subscribes<PingEvent>().writes<HealthComponent>();
    };
    handler.onPing = [target](const PingEvent& ping, engine::EventContext& ctx) {
        ctx.set(target, &HealthComponent::points, ping.value);
    };
    add(world, handler);
    Script rules;
    rules.name = "Rules";
    rules.phase = TickPhase::GameplayRules;
    rules.declare = [](SystemDescription& d) { d.reads<HealthComponent>(); };
    rules.update = [&log, target](SystemContext& ctx) {
        note(log, "Rules.update", ctx.get<const HealthComponent>(target).points);
    };
    add(world, rules);

    runTick(world, 0);

    EXPECT_EQ(whoReceived(log),
              (std::vector<std::string>{"Later.update 0", "Receiver.onPing 7", "Rules.update 7"}));
}

// srs.fr.2.47: events in sequence order; each event to its subscribers in system run order, and
// to several handlers of one system in the order they subscribed. A new run order applies to the
// next dispatch.
TEST(EventBus, Delivery_FollowsSequenceRunOrderAndSubscriptionOrder) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {1, 2}));
    const engine::SystemId second = add(world, receiver("Second", log));
    Script both = receiver("First", log);
    both.setup = [](SystemContext& ctx) {
        ctx.subscribe(&EventSystem::onPing);
        ctx.subscribe(&EventSystem::onPingAgain);
    };
    const engine::SystemId first = add(world, both);
    add(world, receiver("Early", log, TickPhase::PhysicsSyncOut)); // an earlier phase

    runTick(world, 0);

    EXPECT_EQ(whoReceived(log),
              (std::vector<std::string>{"Early.onPing 1", "Second.onPing 1", "First.onPing 1",
                                        "First.onPingAgain 1", "Early.onPing 2", "Second.onPing 2",
                                        "First.onPing 2", "First.onPingAgain 2"}));

    const std::vector<engine::SystemId> order{0, first, second, 3};
    ASSERT_TRUE(world.systems().setManualOrder(order).accepted);
    log.clear();
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log),
              (std::vector<std::string>{"Early.onPing 1", "First.onPing 1", "First.onPingAgain 1",
                                        "Second.onPing 1", "Early.onPing 2", "First.onPing 2",
                                        "First.onPingAgain 2", "Second.onPing 2"}));
}

// srs.fr.2.77: an event a handler publishes waits for the next dispatch point and keeps its
// publication tick.
TEST(EventBus, HandlerEvent_WaitsForTheNextDispatchPoint) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {3}));
    Script relay = receiver("Relay", log);
    relay.declare = [](SystemDescription& d) { d.subscribes<PingEvent>().publishes<PongEvent>(); };
    relay.onPing = [](const PingEvent& ping, engine::EventContext& ctx) {
        ctx.publish(PongEvent{ping.value * 10});
    };
    add(world, relay);
    Script listener;
    listener.name = "Listener";
    listener.declare = [](SystemDescription& d) { d.subscribes<PongEvent>(); };
    listener.setup = subscribePong;
    listener.log = &log;
    add(world, listener);

    runTick(world, 0);

    ASSERT_EQ(log.size(), 2u);
    EXPECT_EQ(log[0].by, "Relay.onPing");
    EXPECT_EQ(log[1].by, "Listener.onPong");
    EXPECT_EQ(log[1].value, 30);
    EXPECT_EQ(log[1].seq, 2u);
    EXPECT_EQ(log[1].publishedTick, 0u);
    EXPECT_EQ(log[1].publishedPhase, TickPhase::GameplayInput); // where the handler ran
    EXPECT_EQ(log[1].ranIn, TickPhase::PhysicsSyncIn);          // the next dispatch point
}

// srs.fr.2.77: after the last phase of a tick, the next dispatch point is the end of the first
// phase of the next tick; the event keeps its publication tick.
TEST(EventBus, HandlerEventOfTheLastPhase_ReachesTheFirstPhaseOfTheNextTick) {
    World world{ecs_test::types()};
    Log log;
    Script send = sender(TickPhase::TelemetryRecording, {});
    send.update = [](SystemContext& ctx) {
        if (ctx.tick() == 0) {
            ctx.publish(PingEvent{engine::noEntity, 4});
        }
    };
    add(world, send);
    Script relay = receiver("Relay", log, TickPhase::TelemetryRecording);
    relay.declare = [](SystemDescription& d) { d.subscribes<PingEvent>().publishes<PongEvent>(); };
    relay.onPing = [](const PingEvent& ping, engine::EventContext& ctx) {
        ctx.publish(PongEvent{ping.value});
    };
    add(world, relay);
    Script listener;
    listener.name = "Listener";
    listener.declare = [](SystemDescription& d) { d.subscribes<PongEvent>(); };
    listener.setup = subscribePong;
    listener.log = &log;
    add(world, listener);

    runTick(world, 0);
    EXPECT_EQ(log.size(), 1u);
    EXPECT_EQ(world.events().queuedCount(), 1u);
    runTick(world, 1);

    ASSERT_EQ(log.size(), 2u);
    EXPECT_EQ(log[1].by, "Listener.onPong");
    EXPECT_EQ(log[1].publishedTick, 0u);
    EXPECT_EQ(log[1].tick, 1u);
    EXPECT_EQ(log[1].ranIn, TickPhase::InputApplication);
}

// srs.fr.2.78: a subscriber receives only events published after it subscribed; a subscription
// made by a handler during a dispatch takes effect after that dispatch point.
TEST(EventBus, Subscriber_ReceivesOnlyEventsPublishedAfterItSubscribed) {
    World world{ecs_test::types()};
    Log log;
    Script send = sender(TickPhase::GameplayInput, {});
    send.update = [](SystemContext& ctx) {
        const std::int32_t base = ctx.tick() == 0 ? 1 : 3;
        ctx.publish(PingEvent{engine::noEntity, base});
        if (ctx.tick() == 0) {
            ctx.publish(PingEvent{engine::noEntity, base + 1});
        }
    };
    add(world, send);
    Script late = receiver("Late", log);
    late.onPing = [](const PingEvent& ping, engine::EventContext& ctx) {
        if (ping.value == 1) {
            ctx.subscribe(&EventSystem::onPingAgain);
        }
    };
    add(world, late);

    runTick(world, 0);
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log), (std::vector<std::string>{"Late.onPing 1", "Late.onPing 2",
                                                          "Late.onPing 3", "Late.onPingAgain 3"}));
}

// srs.fr.2.78: an event queued before a system subscribed does not reach it.
TEST(EventBus, EventQueuedBeforeASubscription_DoesNotReachIt) {
    World world{ecs_test::types()};
    Log log;
    Script send = sender(TickPhase::TelemetryRecording, {});
    send.update = [](SystemContext& ctx) {
        if (ctx.tick() == 0) {
            ctx.publish(PingEvent{engine::noEntity, 1});
        }
    };
    add(world, send);
    Script relay = receiver("Relay", log, TickPhase::TelemetryRecording);
    relay.declare = [](SystemDescription& d) { d.subscribes<PingEvent>().publishes<PongEvent>(); };
    relay.onPing = [](const PingEvent& ping, engine::EventContext& ctx) {
        ctx.publish(PongEvent{ping.value});
    };
    add(world, relay);
    runTick(world, 0);
    ASSERT_EQ(world.events().queuedCount(), 1u); // the Pong waits for the next tick

    Script newcomer;
    newcomer.name = "Newcomer";
    newcomer.declare = [](SystemDescription& d) { d.subscribes<PongEvent>(); };
    newcomer.setup = subscribePong;
    newcomer.log = &log;
    add(world, newcomer);
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log), (std::vector<std::string>{"Relay.onPing 1"}));
    EXPECT_EQ(world.events().queuedCount(), 0u);
}

// srs.fr.2.114: a disabled system, or a system of a disabled group, receives no events; the
// events are still dispatched and not delivered later.
TEST(EventBus, DisabledSystemOrGroup_ReceivesNothing) {
    World world{ecs_test::types()};
    Log log;
    world.systems().defineGroup("Quiet", TickPhase::GameplayRules, "Systems that can be muted.");
    Script send = sender(TickPhase::GameplayInput, {});
    send.update = [](SystemContext& ctx) {
        ctx.publish(PingEvent{engine::noEntity, static_cast<std::int32_t>(ctx.tick())});
    };
    add(world, send);
    const engine::SystemId off = add(world, receiver("Off", log));
    Script grouped = receiver("Grouped", log);
    grouped.declare = [](SystemDescription& d) { d.group("Quiet").subscribes<PingEvent>(); };
    add(world, grouped);
    add(world, receiver("On", log));
    world.systems().setEnabled(off, false);
    world.systems().setGroupEnabled("Quiet", false);

    runTick(world, 0);
    EXPECT_EQ(world.events().queuedCount(), 0u);
    world.systems().setEnabled(off, true);
    world.systems().setGroupEnabled("Quiet", true);
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log), (std::vector<std::string>{"On.onPing 0", "Off.onPing 1",
                                                          "Grouped.onPing 1", "On.onPing 1"}));
}

// srs.fr.2.116: a handler still finds an entity whose destruction was requested in its phase;
// an event naming an entity destroyed earlier is still delivered.
TEST(EventBus, Handler_FindsAnEntityWhoseDestructionWasRequestedInThePhase) {
    World world{ecs_test::types()};
    const engine::Entity doomed = world.createEntity();
    const engine::EntityId doomedId = world.idOf(doomed);
    Log log;
    Script send = sender(TickPhase::GameplayInput, {});
    send.declare = [](SystemDescription& d) { d.publishes<PingEvent>().destroysEntities(); };
    send.update = [doomed, doomedId](SystemContext& ctx) {
        if (ctx.tick() == 0) {
            ctx.commands().destroy(doomed);
        }
        ctx.publish(PingEvent{doomedId, static_cast<std::int32_t>(ctx.tick())});
    };
    add(world, send);
    Script look = receiver("Look", log);
    look.onPing = [&log](const PingEvent& ping, engine::EventContext& ctx) {
        note(log, ctx.find(ping.target).has_value() ? "found" : "gone");
    };
    add(world, look);

    runTick(world, 0);
    EXPECT_FALSE(world.find(doomedId).has_value());
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log),
              (std::vector<std::string>{"Look.onPing 0", "found 0", "Look.onPing 1", "gone 0"}));
}

// E-3, srs.fr.2.127: publishing or subscribing needs a declaration; declarations name registered
// event types.
TEST(EventBus, UndeclaredPublishOrSubscribe_StopsTheRun) {
    World world{ecs_test::types()};
    Script quiet = sender(TickPhase::GameplayInput, {1}, "Quiet");
    quiet.declare = nullptr;
    add(world, quiet);
    try {
        runTick(world, 0);
        FAIL() << "the undeclared publish was accepted";
    } catch (const RunError& error) {
        EXPECT_NE(
            std::string(error.what()).find("system Quiet: undeclared publish of the event Ping"),
            std::string::npos);
    }

    World other{ecs_test::types()};
    Script deaf;
    deaf.name = "Deaf";
    deaf.setup = subscribePing;
    EXPECT_THROW(add(other, deaf), RunError);
    Script unknown;
    unknown.name = "Unknown";
    unknown.declare = [](SystemDescription& d) { d.publishes<UnregisteredEvent>(); };
    try {
        add(other, unknown);
        FAIL() << "an unregistered event type was accepted";
    } catch (const RunError& error) {
        EXPECT_NE(std::string(error.what())
                      .find("declares the event type Unregistered, which is not registered"),
                  std::string::npos);
    }
    Script component;
    component.name = "Component";
    component.declare = [](SystemDescription& d) { d.subscribes<HealthComponent>(); };
    EXPECT_THROW(add(other, component), RunError);
}

// srs.fr.2.47: sequence numbers count per run; events still queued from an earlier run are
// discarded, and the subscribers receive the new run's events.
TEST(EventBus, BeginRun_RestartsSequenceNumbersAndDiscardsQueuedEvents) {
    World world{ecs_test::types()};
    Log log;
    Script send = sender(TickPhase::TelemetryRecording, {});
    send.update = [](SystemContext& ctx) {
        if (ctx.tick() == 0) {
            ctx.publish(PingEvent{engine::noEntity, 1});
        }
    };
    add(world, send);
    Script relay = receiver("Relay", log, TickPhase::TelemetryRecording);
    relay.declare = [](SystemDescription& d) { d.subscribes<PingEvent>().publishes<PongEvent>(); };
    relay.onPing = [](const PingEvent& ping, engine::EventContext& ctx) {
        ctx.publish(PongEvent{ping.value});
    };
    add(world, relay);
    world.beginRun();
    runTick(world, 0);
    ASSERT_EQ(world.events().queuedCount(), 1u);

    world.beginRun();
    EXPECT_EQ(world.events().queuedCount(), 0u);
    EXPECT_EQ(world.events().lastSeq(), engine::EventSeq{0});
    log.clear();
    runTick(world, 0);

    ASSERT_EQ(log.size(), 1u);
    EXPECT_EQ(log[0].seq, 1u);
}

// srs.fr.2.115: a subscription a handler ends still receives the rest of the running dispatch,
// also the other handlers' events, and nothing after it.
TEST(EventBus, UnsubscribeDuringADispatch_TakesEffectAfterIt) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {1, 2}));
    engine::SubscriptionId first{};
    engine::SubscriptionId second{};
    Script leaving = receiver("Leaving", log);
    leaving.setup = [&](SystemContext& ctx) {
        first = ctx.subscribe(&EventSystem::onPing);
        second = ctx.subscribe(&EventSystem::onPingAgain);
    };
    leaving.onPing = [&](const PingEvent& ping, engine::EventContext& ctx) {
        if (ping.value == 1) {
            ctx.unsubscribe(second);
            ctx.unsubscribe(first); // the running handler itself
        }
    };
    add(world, leaving);
    add(world, receiver("Staying", log));

    runTick(world, 0);
    EXPECT_NE(first, second);
    EXPECT_EQ(whoReceived(log),
              (std::vector<std::string>{"Leaving.onPing 1", "Leaving.onPingAgain 1",
                                        "Staying.onPing 1", "Leaving.onPing 2",
                                        "Leaving.onPingAgain 2", "Staying.onPing 2"}));
    log.clear();
    runTick(world, 1);
    EXPECT_EQ(whoReceived(log), (std::vector<std::string>{"Staying.onPing 1", "Staying.onPing 2"}));
}

// srs.fr.2.115: outside a dispatch it takes effect at once, for the events already queued too.
TEST(EventBus, UnsubscribeInUpdate_TakesEffectBeforeTheNextDispatch) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {1}));
    engine::SubscriptionId subscription{};
    Script leaving = receiver("Leaving", log, TickPhase::GameplayInput);
    leaving.setup = [&](SystemContext& ctx) { subscription = ctx.subscribe(&EventSystem::onPing); };
    leaving.update = [&](SystemContext& ctx) {
        if (ctx.tick() == 1) {
            ctx.unsubscribe(subscription); // after Sender published in this phase
        }
    };
    add(world, leaving);

    runTick(world, 0);
    ASSERT_EQ(log.size(), 1u);
    runTick(world, 1);
    EXPECT_EQ(log.size(), 1u);
}

// A subscription made and ended in the same dispatch never receives anything.
TEST(EventBus, SubscriptionMadeAndEndedInOneDispatch_ReceivesNothing) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {1}));
    Script brief = receiver("Brief", log);
    brief.onPing = [](const PingEvent& /*ping*/, engine::EventContext& ctx) {
        ctx.unsubscribe(ctx.subscribe(&EventSystem::onPingAgain));
    };
    add(world, brief);

    runTick(world, 0);
    runTick(world, 1);

    EXPECT_EQ(whoReceived(log), (std::vector<std::string>{"Brief.onPing 1", "Brief.onPing 1"}));
}

TEST(EventBus, UnsubscribeTwiceOrAnotherSystemsSubscription_StopsTheRun) {
    World world{ecs_test::types()};
    Log log;
    add(world, sender(TickPhase::GameplayInput, {1}));
    engine::SubscriptionId others{};
    Script owner = receiver("Owner", log);
    owner.setup = [&](SystemContext& ctx) { others = ctx.subscribe(&EventSystem::onPing); };
    add(world, owner);
    Script thief = receiver("Thief", log);
    thief.setup = {};
    thief.update = [&](SystemContext& ctx) { ctx.unsubscribe(others); };
    const engine::SystemId thiefId = add(world, thief);
    EXPECT_THROW(runTick(world, 0), RunError);
    world.systems().setEnabled(thiefId, false);

    Script twice = receiver("Twice", log);
    twice.setup = [&](SystemContext& ctx) { others = ctx.subscribe(&EventSystem::onPing); };
    twice.onPing = [&](const PingEvent& /*ping*/, engine::EventContext& ctx) {
        ctx.unsubscribe(others);
        ctx.unsubscribe(others);
    };
    add(world, twice);
    EXPECT_THROW(runTick(world, 1), RunError);
}
