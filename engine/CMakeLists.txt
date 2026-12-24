# One CMake target per engine module, so the build enforces the layer rules.
# Only physics-box2d links Box2D and only rendering-raylib links raylib (R-3, R-4).
add_subdirectory(core)
add_subdirectory(ecs)
add_subdirectory(scene)
add_subdirectory(bridge)
add_subdirectory(physics)
add_subdirectory(physics-box2d)
add_subdirectory(physics-sync)
add_subdirectory(rendering)
add_subdirectory(game)
add_subdirectory(scripting)
add_subdirectory(telemetry)
add_subdirectory(headless)
add_subdirectory(playtest)

if(ENGINE_WITH_RAYLIB)
    add_subdirectory(rendering-raylib)
endif()
