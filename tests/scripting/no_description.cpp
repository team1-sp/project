// Test scripts library (US-2.7, srs.fr.2.39): a component type without a description.
#include <string_view>

#include "engine/scripting/script_api.hpp"

namespace {

struct UndescribedComponent {
    static constexpr std::string_view typeName = "Undescribed";
    float value = 0.0f;
};

const engine::scripting::ScriptRegistration undescribed{[](engine::scripting::ScriptRegistrar& r) {
    r.types().component<UndescribedComponent>().field("value", &UndescribedComponent::value,
                                                      engine::Unit::None, "A value");
}};

} // namespace
