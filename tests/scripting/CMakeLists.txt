# Scripts libraries for the project-script tests (US-2.7). Each is built like a project's
# scripts library (editor/src/scripts_build.cpp): a module library with hidden symbols that links
# the engine's static libraries and the SDK's entry points.
function(aegis_test_scripts name)
    add_library(${name} MODULE ${ARGN})
    target_link_libraries(${name} PRIVATE engine::ecs engine::scripting_api)
    set_target_properties(${name} PROPERTIES
        PREFIX ""
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}/libraries>")
    engine_set_warnings(${name})
endfunction()

set(entry "${PROJECT_SOURCE_DIR}/engine/scripting/sdk/script_entry.cpp")
aegis_test_scripts(test_scripts_patrol_v1 patrol_v1.cpp ${entry})
aegis_test_scripts(test_scripts_patrol_v2 patrol_v2.cpp ${entry})
aegis_test_scripts(test_scripts_events events.cpp ${entry})
# The demo's mechanics (US-9.3), also for aegis_playtest --scripts.
aegis_test_scripts(test_scripts_demo_mechanics
    key-and-door-project/Scripts/DemoMechanics.cpp ${entry})
aegis_test_scripts(test_scripts_no_description no_description.cpp ${entry})
aegis_test_scripts(test_scripts_duplicate_name duplicate_name.cpp ${entry})
aegis_test_scripts(test_scripts_wrong_signature wrong_signature.cpp)
aegis_test_scripts(test_scripts_not_scripts not_scripts.cpp)
