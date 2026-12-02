#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/fixed_string.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_observer.hpp"

namespace ecs_test {

inline engine::EntityId editorId(std::uint64_t value) {
    return engine::EntityId{value};
}

inline engine::EntityId runtimeId(std::uint64_t offset) {
    return engine::EntityId{static_cast<std::uint64_t>(engine::firstRuntimeEntityId) + offset};
}

// Components only the tests use.
struct HealthComponent {
    static constexpr std::string_view typeName = "Health";
    std::int32_t points = 100;
};

enum class MoodKind : std::uint8_t { Calm, Angry };

struct MoodComponent {
    static constexpr std::string_view typeName = "Mood";
    MoodKind mood = MoodKind::Calm;
    engine::FixedString<16> label;
};

struct MarkerTag {
    static constexpr std::string_view typeName = "Marker";
};

// A component that refers to another entity (srs.fr.2.42).
struct FollowComponent {
    static constexpr std::string_view typeName = "Follow";
    engine::EntityId target = engine::noEntity;
    float distanceMeters = 1.0f;
};

// Events only the tests use (US-2.8).
struct PingEvent {
    static constexpr std::string_view typeName = "Ping";
    engine::EntityId target = engine::noEntity;
    std::int32_t value = 0;
};

struct PongEvent {
    static constexpr std::string_view typeName = "Pong";
    std::int32_t value = 0;
};

// One finalized registry for all ECS tests: the built-ins, Position, Velocity and the test types
// and events.
inline const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerInputComponents(r);
        r.enumeration<MoodKind>("MoodKind", "How an entity feels")
            .value(MoodKind::Calm, "Calm", "Not angry")
            .value(MoodKind::Angry, "Angry", "Angry");
        r.component<HealthComponent>()
            .describe("Hit points of a test entity.")
            .field("points", &HealthComponent::points, engine::Unit::None, "Remaining hit points");
        r.component<MoodComponent>()
            .describe("Mood of a test entity.")
            .field("mood", &MoodComponent::mood, engine::Unit::None, "Current mood")
            .field("label", &MoodComponent::label, engine::Unit::None, "Short label");
        r.component<MarkerTag>().describe("Marks a test entity.");
        r.component<FollowComponent>()
            .describe("Makes a test entity follow another.")
            .field("target", &FollowComponent::target, engine::Unit::None, "Entity to follow")
            .field("distance", &FollowComponent::distanceMeters, engine::Unit::Meters,
                   "How far behind it stays");
        r.event<PingEvent>()
            .describe("A test event that names an entity.")
            .field("target", &PingEvent::target, engine::Unit::None, "Entity the ping is about")
            .field("value", &PingEvent::value, engine::Unit::None, "Any number");
        r.event<PongEvent>()
            .describe("A test event that handlers publish.")
            .field("value", &PongEvent::value, engine::Unit::None, "Any number");
        r.finalize();
        return r;
    }();
    return registry;
}

// A system whose description and update are given as functions, so each test can say what it
// needs in a few lines.
class TestSystem final : public engine::ISystem {
public:
    using Describe = std::function<void(engine::SystemDescription&)>;
    using Update = std::function<void(engine::SystemContext&)>;

    TestSystem(Describe describe, Update update)
        : describe_(std::move(describe))
        , update_(std::move(update)) {}

    void describe(engine::SystemDescription& d) const override { describe_(d); }
    void update(engine::SystemContext& ctx) override {
        if (update_) {
            update_(ctx);
        }
    }

private:
    Describe describe_;
    Update update_;
};

inline engine::SystemFactory testSystem(TestSystem::Describe describe,
                                        TestSystem::Update update = {}) {
    return [describe, update] { return std::make_unique<TestSystem>(describe, update); };
}

// A system description with a name, a purpose and a phase.
inline TestSystem::Describe named(std::string name, engine::TickPhase phase) {
    return [name, phase](engine::SystemDescription& d) {
        d.name(name).purpose("Test system " + name + ".").phase(phase);
    };
}

// Runs every tick phase of tick `tick` in order, as the game loop does.
inline void runTick(engine::World& world, engine::Tick tick) {
    const engine::InputActionState input;
    const engine::TickContext context{tick, input};
    for (const engine::TickPhase phase : engine::tickPhases) {
        world.systems().runPhase(phase, context);
    }
}

// Remembers every observer call in order.
class RecordingObserver final : public engine::IWorldObserver {
public:
    void onEntityDestroyed(engine::Entity /*e*/, engine::EntityId id) override {
        destroyed.push_back(id);
    }
    void onEntityEnabledChanged(engine::Entity e, bool enabled) override {
        enabledChanges.emplace_back(e, enabled);
    }
    void onComponentAdded(engine::Entity /*e*/, engine::TypeId type) override {
        added.push_back(type);
    }
    void onComponentRemoved(engine::Entity /*e*/, engine::TypeId type) override {
        removed.push_back(type);
    }

    std::vector<engine::EntityId> destroyed;
    std::vector<std::pair<engine::Entity, bool>> enabledChanges;
    std::vector<engine::TypeId> added;
    std::vector<engine::TypeId> removed;
};

class RecordingLogSink final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override { entries.push_back(std::move(entry)); }

    std::vector<engine::LogEntry> entries;
};

} // namespace ecs_test
