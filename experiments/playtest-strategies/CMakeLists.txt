# Preliminary strategy comparison for the Playtest Agent. Research code, not part of the product
# build: configure this folder, not the repository root (see README.md).
cmake_minimum_required(VERSION 3.25)
project(aegis_playtest_experiment LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(ENGINE_WITH_RAYLIB OFF CACHE BOOL "" FORCE)
set(ENGINE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(repo "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_subdirectory("${repo}" aegis)

add_executable(strategy_trials strategy_trials.cpp)
target_include_directories(strategy_trials PRIVATE "${repo}/engine/playtest/src") # PlanningGrid
target_link_libraries(strategy_trials PRIVATE engine::core engine::ecs engine::physics_box2d
    engine::physics_sync engine::playtest engine::scene engine::scripting)

# The key-and-door rules as they are, and a copy with one planted bug: Interact opens a door
# without its key.
set(mechanics "${repo}/tests/scripting/key-and-door-project/Scripts")
file(READ "${mechanics}/DemoMechanics.cpp" source)
set(check "if (std::find(held.begin(), held.end(), needed) == held.end()) {")
string(FIND "${source}" "${check}" found)
if(found EQUAL -1)
    message(FATAL_ERROR "DemoMechanics.cpp changed: the key check to remove is not there")
endif()
string(REPLACE "${check}" "if (false && std::find(held.begin(), held.end(), needed) == held.end()) {"
    broken "${source}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/broken/DemoMechanics.cpp"
    CONTENT "@broken@" @ONLY)
function(rules name source)
    add_library(${name} MODULE "${source}" "${repo}/engine/scripting/sdk/script_entry.cpp")
    target_include_directories(${name} PRIVATE "${mechanics}")
    target_link_libraries(${name} PRIVATE engine::ecs engine::scripting_api)
    set_target_properties(${name} PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
endfunction()
rules(rules_ok "${mechanics}/DemoMechanics.cpp")
rules(rules_no_key_check "${CMAKE_CURRENT_BINARY_DIR}/broken/DemoMechanics.cpp")
