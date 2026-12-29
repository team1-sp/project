// Test scripts library with event types of its own (US-6.4): Scorer publishes a ScoreChanged each
// tick, and Scoreboard moves the entity the event names by the points.
#include <cstdint>
#include <string_view>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/scripting/script_api.hpp"

namespace {

enum class ScoreReason : std::uint8_t { Found, Bonus };

struct ScoreChangedEvent {
    static constexpr std::string_view typeName = "ScoreChanged";
    engine::EntityId player = engine::noEntity;
    float points = 0.0f;
    ScoreReason reason = ScoreReason::Found;
};

class ScorerSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override {
        d.name("Scorer")
            .purpose("Gives every entity points each tick.")
            .group("Score")
            .reads<engine::PositionComponent>()
            .publishes<ScoreChangedEvent>();
    }
    void update(engine::SystemContext& ctx) override {
        ctx.each<const engine::PositionComponent>(
            [&ctx](engine::Entity e, const engine::PositionComponent&) {
                ctx.publish(ScoreChangedEvent{ctx.idOf(e), 2.5f, ScoreReason::Bonus});
            });
    }
};

class ScoreboardSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override {
        d.name("Scoreboard")
            .purpose("Moves an entity by the points it got.")
            .group("Score")
            .writes<engine::PositionComponent>()
            .subscribes<ScoreChangedEvent>();
    }
    void setup(engine::SystemContext& ctx) override {
        ctx.subscribe<ScoreChangedEvent>(&ScoreboardSystem::onScoreChanged);
    }
    void update(engine::SystemContext&) override {}
    void onScoreChanged(const engine::EventInfo&, const ScoreChangedEvent& event,
                        engine::EventContext& ctx) {
        const engine::Entity target = *ctx.find(event.player);
        const float nextX = ctx.get<const engine::PositionComponent>(target).xMeters + event.points;
        ctx.set(target, &engine::PositionComponent::xMeters, nextX);
    }
};

const engine::scripting::ScriptRegistration score{[](engine::scripting::ScriptRegistrar& r) {
    r.types()
        .enumeration<ScoreReason>("ScoreReason", "Why points were given")
        .value(ScoreReason::Found, "Found", "Something was found")
        .value(ScoreReason::Bonus, "Bonus", "A bonus");
    r.types()
        .event<ScoreChangedEvent>()
        .describe("An entity got points.")
        .field("player", &ScoreChangedEvent::player, engine::Unit::None, "Who got them")
        .field("points", &ScoreChangedEvent::points, engine::Unit::None, "How many")
        .field("reason", &ScoreChangedEvent::reason, engine::Unit::None, "Why");
    r.group("Score", engine::TickPhase::GameplayRules, "Test scores.");
    r.system<ScorerSystem>();
    r.system<ScoreboardSystem>();
}};

} // namespace
