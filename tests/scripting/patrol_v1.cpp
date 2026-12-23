// Test scripts library, first version (US-2.7): a Patrol component and a PatrolMove system.
#include <cstdint>
#include <string_view>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/scripting/script_api.hpp"

namespace {

struct PatrolComponent {
    static constexpr std::string_view typeName = "Patrol";
    float speed = 2.0f;
    std::int32_t lives = 3;
    float oldOnly = 7.0f;
};

class PatrolMoveSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override {
        d.name("PatrolMove")
            .purpose("Moves Patrol entities right by their speed each tick.")
            .group("Patrol")
            .writes<engine::PositionComponent>()
            .reads<PatrolComponent>();
    }
    void update(engine::SystemContext& ctx) override {
        ctx.each<engine::PositionComponent, const PatrolComponent>(
            [](engine::PositionComponent& position, const PatrolComponent& patrol) {
                position.xMeters += patrol.speed;
            });
    }
};

const engine::scripting::ScriptRegistration patrol{[](engine::scripting::ScriptRegistrar& r) {
    r.types()
        .component<PatrolComponent>()
        .describe("Test patrol, version 1.")
        .field("speed", &PatrolComponent::speed, engine::Unit::MetersPerSecond, "Speed")
        .field("lives", &PatrolComponent::lives, engine::Unit::None, "Lives")
        .field("oldOnly", &PatrolComponent::oldOnly, engine::Unit::None, "Removed in version 2");
    r.group("Patrol", engine::TickPhase::GameplayRules, "Test patrol movement.");
    r.system<PatrolMoveSystem>();
}};

} // namespace
