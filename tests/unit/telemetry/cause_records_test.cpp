// Lifecycle and field-write records (US-8.4; srs.fr.8.18, 8.19, 8.27).
#include <concepts>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/run_error.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "telemetry_test_helpers.hpp"

namespace {

using ecs_test::editorId;
using ecs_test::HealthComponent;
using ecs_test::named;
using ecs_test::PingEvent;
using ecs_test::PongEvent;
using ecs_test::runtimeId;
using ecs_test::testSystem;
using engine::Entity;
using engine::EventInfo;
using engine::EventSeq;
using engine::PositionComponent;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;
using engine::telemetry::FieldWriteRecord;
using engine::telemetry::LifecycleChange;
using engine::telemetry::LifecycleRecord;
using telemetry_test::RecordedRun;

constexpr engine::AssetId levelScene{77};

// Creates, destroys, enables and disables; `act` says when.
engine::SystemFactory changer(std::string name, TickPhase phase,
                              std::function<void(SystemContext&)> act) {
    return testSystem(
        [name, phase](SystemDescription& d) {
            named(name, phase)(d);
            d.writes<PositionComponent, engine::HierarchyComponent>();
            d.createsEntities().destroysEntities().togglesEnabled();
        },
        std::move(act));
}

// Publishes one Ping about entity 1 in tick 0 and lets two callbacks change its health.
class Damage final : public engine::ISystem {
public:
    void describe(SystemDescription& d) const override {
        d.name("Damage").purpose("Hurts the pinged entity.").phase(TickPhase::GameplayRules);
        d.writes<HealthComponent, VelocityComponent>();
        d.publishes<PingEvent>().subscribes<PingEvent>();
    }
    void setup(SystemContext& ctx) override {
        ctx.subscribe(&Damage::onFirst);
        ctx.subscribe(&Damage::onSecond);
    }
    void update(SystemContext& ctx) override {
        const Entity target = *ctx.find(editorId(1));
        ctx.set(target, &HealthComponent::points, 100); // not in a handler: not recorded
        if (ctx.tick() == 0) {
            ctx.publish(PingEvent{editorId(1), 0});
        }
    }
    void onFirst(const EventInfo& /*info*/, const PingEvent& ping, engine::EventContext& ctx) {
        const Entity target = *ctx.find(ping.target);
        ctx.set(target, &HealthComponent::points, 90);
        ctx.set(target, &HealthComponent::points, 80);
    }
    void onSecond(const EventInfo& /*info*/, const PingEvent& ping, engine::EventContext& ctx) {
        const Entity target = *ctx.find(ping.target);
        ctx.set(target, &VelocityComponent::xMetersPerSecond, 2.5f);
        ctx.set(target, &HealthComponent::points, 80); // the same value again
    }
};

} // namespace

// srs.fr.8.18, 8.20, 8.26: the entities a run starts with get creation records without a tick.
TEST(LifecycleRecords, InitialEntities_HaveCreationRecordsBeforeTickZero) {
    RecordedRun run;
    const Entity parent = run.world.createEntity(editorId(4));
    run.world.add(parent, PositionComponent{10, 0});
    run.world.get<engine::NameComponent>(parent).name.assign("Door");
    run.world.get<engine::EntityInfoComponent>(parent).sourceScene = levelScene;
    const Entity child = run.world.createEntity(editorId(2));
    run.world.add(child, PositionComponent{1, 0, 0.5f});
    run.world.setParent(child, parent);
    run.world.setEnabled(child, false);
    run.world.createEntity(editorId(3)); // no Position

    run.start();
    run.recorder->finish(); // the run ended before a tick completed: the records stay

    const auto records = run.recording().lifecycle();
    ASSERT_EQ(records.size(), 3u);
    for (const LifecycleRecord& record : records) {
        EXPECT_EQ(record.change, LifecycleChange::Created);
        EXPECT_EQ(record.tick, std::nullopt);
        EXPECT_FALSE(record.requestedBySystem);
        EXPECT_EQ(run.recording().name(record.requestedBy), "Scene loading");
        EXPECT_FALSE(record.creation->createdAtRuntime);
    }
    EXPECT_EQ(records[0].entity, editorId(2));
    EXPECT_FALSE(records[0].enabled);
    EXPECT_EQ(records[0].creation->place->positionMeters, (Vec2{11, 0}));
    EXPECT_FLOAT_EQ(records[0].creation->place->rotationRadians, 0.5f);
    EXPECT_FALSE(records[1].creation->place.has_value());
    EXPECT_EQ(records[2].entity, editorId(4));
    EXPECT_TRUE(records[2].enabled);
    EXPECT_EQ(records[2].creation->name, "Door");
    EXPECT_EQ(records[2].creation->sourceScene, levelScene);
    EXPECT_EQ(run.recording().totals().ticks, 0u);
}

// srs.fr.8.18: a creation record holds the entity as the system that asked for it completed it.
TEST(LifecycleRecords, EntityASystemCreates_IsRecordedCompleteWithTheSystemsName) {
    RecordedRun run;
    run.world.systems().add(changer("Spawner", TickPhase::GameplayInput, [](SystemContext& ctx) {
        if (ctx.tick() == 1) {
            const Entity e = ctx.commands().createEntity();
            ctx.setEnabled(e, false);
            ctx.commands().add(e, PositionComponent{3, 4});
        }
    }));
    engine::telemetry::TelemetrySettings settings;
    settings.sampleEveryTicks = 50; // srs.fr.8.18: whatever N
    run.start(settings);

    run.runTicks(3);

    const auto records = run.recording().lifecycle();
    ASSERT_EQ(records.size(), 1u);
    EXPECT_EQ(records[0].change, LifecycleChange::Created);
    EXPECT_EQ(records[0].tick, std::optional<Tick>{1});
    EXPECT_EQ(records[0].entity, runtimeId(0));
    EXPECT_FALSE(records[0].enabled);
    EXPECT_TRUE(records[0].requestedBySystem);
    EXPECT_EQ(run.recording().name(records[0].requestedBy), "Spawner");
    EXPECT_TRUE(records[0].creation->createdAtRuntime);
    EXPECT_EQ(records[0].creation->place->positionMeters, (Vec2{3, 4}));
}

// srs.fr.8.18: destructions, with the descendants, and enabled-state changes.
TEST(LifecycleRecords, DestructionsAndEnabledChanges_NameTheirSystem) {
    RecordedRun run;
    const Entity parent = run.world.createEntity(editorId(1));
    const Entity child = run.world.createEntity(editorId(2));
    run.world.setParent(child, parent);
    const Entity other = run.world.createEntity(editorId(3));
    run.world.systems().add(
        changer("Switch", TickPhase::GameplayInput,
                [other](SystemContext& ctx) { ctx.setEnabled(other, ctx.tick() == 1); }));
    run.world.systems().add(
        changer("Remover", TickPhase::GameplayRules, [parent](SystemContext& ctx) {
            if (ctx.tick() == 1) {
                ctx.commands().destroy(parent);
            }
        }));
    run.start();

    run.runTicks(2);

    const auto records = run.recording().lifecycle().subspan(3); // after the initial state
    ASSERT_EQ(records.size(), 4u);
    EXPECT_EQ(records[0].change, LifecycleChange::Disabled);
    EXPECT_EQ(records[0].tick, std::optional<Tick>{0});
    EXPECT_FALSE(records[0].enabled);
    EXPECT_EQ(run.recording().name(records[0].requestedBy), "Switch");
    EXPECT_EQ(records[1].change, LifecycleChange::Enabled);
    EXPECT_TRUE(records[1].enabled);
    EXPECT_EQ(records[2].change, LifecycleChange::Destroyed);
    EXPECT_EQ(records[2].entity, editorId(1));
    EXPECT_EQ(records[2].tick, std::optional<Tick>{1});
    EXPECT_EQ(run.recording().name(records[2].requestedBy), "Remover");
    EXPECT_EQ(records[3].entity, editorId(2));
    EXPECT_FALSE(records[3].creation.has_value());
}

// DEC-46.4: an entity that gets a child in the buffer that destroys it lives for a moment; one
// without never appears.
TEST(LifecycleRecords, CreatedAndDestroyedInOnePhase) {
    RecordedRun run;
    run.world.systems().add(changer("Hasty", TickPhase::GameplayRules, [](SystemContext& ctx) {
        const Entity never = ctx.commands().createEntity();
        ctx.commands().destroy(never);
        const Entity parent = ctx.commands().createEntity();
        const Entity child = ctx.commands().createEntity();
        ctx.commands().setParent(child, parent);
        ctx.commands().destroy(parent);
    }));
    run.start();

    run.runTicks(1);

    std::vector<std::pair<LifecycleChange, engine::EntityId>> changes;
    for (const LifecycleRecord& record : run.recording().lifecycle()) {
        changes.emplace_back(record.change, record.entity);
    }
    EXPECT_EQ(changes, (std::vector<std::pair<LifecycleChange, engine::EntityId>>{
                           {LifecycleChange::Created, runtimeId(1)},
                           {LifecycleChange::Destroyed, runtimeId(1)},
                           {LifecycleChange::Created, runtimeId(2)},
                           {LifecycleChange::Destroyed, runtimeId(2)}}));
}

// srs.fr.8.18, 8.26: a change no system made, between two ticks, belongs to the later tick and
// names the part of the Engine.
TEST(LifecycleRecords, ChangesBetweenTicks_BelongToTheNextTick) {
    RecordedRun run;
    const Entity e = run.world.createEntity(editorId(1));
    run.start();
    run.runTicks(1);

    run.world.setEnabled(e, false);
    {
        const engine::RequesterScope loading(run.world, engine::Requester{"Scene loading", false});
        const Entity loaded = run.world.createEntity(editorId(2));
        run.world.add(loaded, PositionComponent{5, 6});
    }
    run.runTicks(1);

    const auto records = run.recording().lifecycle().subspan(1);
    ASSERT_EQ(records.size(), 2u);
    EXPECT_EQ(records[0].change, LifecycleChange::Disabled);
    EXPECT_EQ(records[0].tick, std::optional<Tick>{1});
    EXPECT_FALSE(records[0].requestedBySystem);
    EXPECT_EQ(run.recording().name(records[0].requestedBy), "Engine");
    EXPECT_EQ(records[1].tick, std::optional<Tick>{1});
    EXPECT_EQ(run.recording().name(records[1].requestedBy), "Scene loading");
    EXPECT_EQ(records[1].creation->place->positionMeters, (Vec2{5, 6}));
}

// srs.fr.8.19: every write of a handler with its cause, in the order of the dispatch, also
// several to one field and one that changes nothing.
TEST(FieldWriteRecords, HandlerWrites_AreRecordedOneByOne) {
    RecordedRun run;
    const Entity target = run.world.createEntity(editorId(1));
    run.world.add(target, HealthComponent{});
    run.world.add(target, VelocityComponent{});
    run.world.systems().add<Damage>();
    run.start();

    run.runTicks(2);

    const auto& recording = run.recording();
    const auto writes = recording.fieldWrites();
    ASSERT_EQ(writes.size(), 4u);
    const auto points = [](const engine::FieldValue& value) {
        return std::get<std::int32_t>(value);
    };
    for (std::size_t i = 0; i < writes.size(); ++i) {
        EXPECT_EQ(writes[i].tick, 0u);
        EXPECT_EQ(writes[i].event, EventSeq{1});
        EXPECT_EQ(recording.eventType(writes[i]).name, "Ping");
        EXPECT_EQ(recording.name(writes[i].system), "Damage");
        EXPECT_EQ(writes[i].writeIndex, i);
        EXPECT_EQ(writes[i].entity, editorId(1));
    }
    EXPECT_EQ(writes[0].subscription, 0u);
    EXPECT_EQ(recording.name(writes[0].component), "Health");
    EXPECT_EQ(recording.name(writes[0].field), "points");
    EXPECT_EQ(points(writes[0].oldValue), 100);
    EXPECT_EQ(points(writes[0].newValue), 90);
    EXPECT_EQ(points(writes[1].oldValue), 90);
    EXPECT_EQ(points(writes[1].newValue), 80);
    EXPECT_EQ(writes[2].subscription, 1u);
    EXPECT_EQ(recording.name(writes[2].component), "Velocity");
    EXPECT_FLOAT_EQ(std::get<float>(writes[2].newValue), 2.5f);
    EXPECT_EQ(points(writes[3].oldValue), 80);
    EXPECT_EQ(points(writes[3].newValue), 80);
}

// srs.fr.8.27: records of all kinds share one numbering, in the order they were made.
TEST(RecordSequence, CountsEveryKindOfRecordInOrder) {
    RecordedRun run;
    const Entity target = run.world.createEntity(editorId(1));
    run.world.add(target, HealthComponent{});
    run.world.add(target, VelocityComponent{});
    run.world.systems().add<Damage>();
    run.world.systems().add(
        changer("Late", TickPhase::TelemetryRecording,
                [target](SystemContext& ctx) { ctx.setEnabled(target, false); }));
    run.start();

    run.runTicks(1);

    const auto number = [](engine::telemetry::RecordSequence sequence) {
        return static_cast<std::uint64_t>(sequence);
    };
    const auto& recording = run.recording();
    EXPECT_EQ(number(recording.lifecycle()[0].sequence), 1u); // initial state
    EXPECT_EQ(number(recording.events()[0].sequence), 2u);
    EXPECT_EQ(number(recording.fieldWrites()[0].sequence), 3u);
    EXPECT_EQ(number(recording.fieldWrites()[3].sequence), 6u);
    EXPECT_EQ(number(recording.lifecycle()[1].sequence), 7u);
}

// srs.fr.2.16: set() needs the declared write, and marks it like get() (D-27).
TEST(SystemContextSet, ChecksTheDeclarationAndMarksThePendingWrite) {
    RecordedRun run;
    const Entity e = run.world.createEntity(editorId(1));
    run.world.add(e, VelocityComponent{});
    run.world.add(e, HealthComponent{});
    run.world.systems().add(testSystem(
        [](SystemDescription& d) {
            named("Pusher", TickPhase::GameplayInput)(d);
            d.writes<VelocityComponent>().reads<HealthComponent>();
        },
        [e](SystemContext& ctx) {
            ctx.set(e, &VelocityComponent::yMetersPerSecond, 1.5f);
            if (ctx.tick() == 1) {
                ctx.set(e, &HealthComponent::points, 1);
            }
        }));

    run.runTicks(1);
    EXPECT_FLOAT_EQ(run.world.get<VelocityComponent>(e).yMetersPerSecond, 1.5f);
    EXPECT_TRUE(run.world.hasPendingWrite<VelocityComponent>(e));

    EXPECT_THROW(run.runTicks(1), engine::RunError);
    EXPECT_EQ(run.world.get<HealthComponent>(e).points, 100);
}

template <typename Ctx>
concept CanConstGet = requires(Ctx& ctx, Entity e) {
    { ctx.template get<const HealthComponent>(e) } -> std::same_as<const HealthComponent&>;
    { ctx.template tryGet<const HealthComponent>(e) } -> std::same_as<const HealthComponent*>;
    { ctx.template single<const HealthComponent>() } -> std::same_as<const HealthComponent&>;
    ctx.template each<const HealthComponent>([](const HealthComponent&) {});
    ctx.template query<const HealthComponent>().count();
    ctx.set(e, &HealthComponent::points, 42);
};

template <typename Ctx>
concept CanMutableGet = requires(Ctx& ctx, Entity e) { ctx.template get<HealthComponent>(e); };

template <typename Ctx>
concept CanMutableTryGet =
    requires(Ctx& ctx, Entity e) { ctx.template tryGet<HealthComponent>(e); };

template <typename Ctx>
concept CanMutableSingle = requires(Ctx& ctx) { ctx.template single<HealthComponent>(); };

template <typename Ctx>
concept CanMutableEach =
    requires(Ctx& ctx) { ctx.template each<HealthComponent>([](HealthComponent&) {}); };

template <typename Ctx>
concept CanMutableQuery = requires(Ctx& ctx) { ctx.template query<HealthComponent>(); };

template <typename Ctx>
concept CanWriteUntracked =
    requires(Ctx& ctx, Entity e) { ctx.writeUntracked(e, HealthComponent{}); };

template <typename Ctx>
concept CanReadTickInput = requires(Ctx& ctx) { ctx.tickInput(); };

// Compile-time check (srs.fr.8.19): EventContext exposes only const component references,
// enforces field writes through set(), and cannot convert back to SystemContext&.
TEST(EventContext, AllowsOnlyConstReadsAndSetAtCompileTime) {
    using engine::EventContext;
    static_assert(std::is_convertible_v<SystemContext&, EventContext>);
    static_assert(!std::is_convertible_v<EventContext&, SystemContext&>);

    static_assert(CanConstGet<SystemContext>);
    static_assert(CanConstGet<EventContext>);

    static_assert(CanMutableGet<SystemContext>);
    static_assert(!CanMutableGet<EventContext>);

    static_assert(CanMutableTryGet<SystemContext>);
    static_assert(!CanMutableTryGet<EventContext>);

    static_assert(CanMutableSingle<SystemContext>);
    static_assert(!CanMutableSingle<EventContext>);

    static_assert(CanMutableEach<SystemContext>);
    static_assert(!CanMutableEach<EventContext>);

    static_assert(CanMutableQuery<SystemContext>);
    static_assert(!CanMutableQuery<EventContext>);

    static_assert(CanWriteUntracked<SystemContext>);
    static_assert(!CanWriteUntracked<EventContext>);

    static_assert(CanReadTickInput<SystemContext>);
    static_assert(!CanReadTickInput<EventContext>);
}
