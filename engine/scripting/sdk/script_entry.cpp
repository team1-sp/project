// The scripts library's entry points (US-2.7, design/project-scripts.md §3). Compiled into every
// scripts library by the generated build (editor/src/scripts_build.cpp), never into the engine.
// No exception leaves them: a registration that throws is reported through the registrar.
#include <exception>
#include <string>

#include "engine/scripting/script_api.hpp"

AEGIS_SCRIPT_EXPORT const char* aegis_script_signature() {
    static const std::string signature = engine::scripting::buildSignature();
    return signature.c_str();
}

AEGIS_SCRIPT_EXPORT void aegis_register_scripts(engine::scripting::ScriptRegistrar* registrar) {
    try {
        for (const engine::scripting::RegisterScripts registerScripts :
             engine::scripting::ScriptRegistration::all()) {
            registerScripts(*registrar);
        }
    } catch (const std::exception& error) {
        registrar->fail(error.what());
    } catch (...) {
        registrar->fail("a script registration threw an unknown exception");
    }
}
