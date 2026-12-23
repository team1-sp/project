// Test scripts library (US-2.7): entry points that claim another engine build.
#include "engine/scripting/script_api.hpp"

AEGIS_SCRIPT_EXPORT const char* aegis_script_signature() {
    return "aegis-scripts api 0; engine 0.0.0; another compiler";
}

AEGIS_SCRIPT_EXPORT void aegis_register_scripts(engine::scripting::ScriptRegistrar* /*registrar*/) {
}
