// Test scripts library, second version (US-2.7): Patrol lost oldOnly, lives became a float and
// extra is new, so a reload keeps speed, defaults lives and extra and warns about the others.
#include <string_view>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/scripting/script_api.hpp"

namespace {

struct PatrolComponent {
    static constexpr std::string_view typeName = "Patrol";
    float speed = 5.0f;
    float lives = 1.5f;
    float extra = 9.0f;
};

class PatrolMoveSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override {
        d.name("PatrolMove")
            .purpose("Moves Patrol entities left by their speed each tick.")
            .group("Patrol")
            .writes<engine::PositionComponent>()
            .reads<PatrolComponent>();
    }
    void update(engine::SystemContext& ctx) override {
        ctx.each<engine::PositionComponent, const PatrolComponent>(
            [](engine::PositionComponent& position, const PatrolComponent& patrol) {
                position.xMeters -= patrol.speed;
            });
    }
};

const engine::scripting::ScriptRegistration patrol{[](engine::scripting::ScriptRegistrar& r) {
    r.types()
        .component<PatrolComponent>()
        .describe("Test patrol, version 2.")
        .field("speed", &PatrolComponent::speed, engine::Unit::MetersPerSecond, "Speed")
        .field("lives", &PatrolComponent::lives, engine::Unit::None, "Lives, now a float")
        .field("extra", &PatrolComponent::extra, engine::Unit::None, "New in version 2");
    r.group("Patrol", engine::TickPhase::GameplayRules, "Test patrol movement.");
    r.system<PatrolMoveSystem>();
}};

} // namespace
