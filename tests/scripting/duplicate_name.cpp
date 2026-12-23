// Test scripts library (US-2.7, srs.fr.2.40): a component type named like a standard one.
#include <string_view>

#include "engine/scripting/script_api.hpp"

namespace {

struct OtherPositionComponent {
    static constexpr std::string_view typeName = "Position";
    float x = 0.0f;
};

const engine::scripting::ScriptRegistration duplicate{[](engine::scripting::ScriptRegistrar& r) {
    r.types()
        .component<OtherPositionComponent>()
        .describe("Takes the standard Position's name.")
        .field("x", &OtherPositionComponent::x, engine::Unit::Meters, "X");
}};

} // namespace
