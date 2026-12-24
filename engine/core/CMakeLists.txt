# The version header is generated from the root project() version.
configure_file(version_config.hpp.in include/engine/core/version_config.hpp @ONLY)

add_library(engine_core STATIC
    src/application.cpp
    src/executable_path.cpp
    src/fixed_timestep.cpp
    src/frame_clock.cpp
    src/fullscreen_switch.cpp
    src/input_actions.cpp
    src/input_map.cpp
    src/input_playback.cpp
    src/input_recording.cpp
    src/input_source.cpp
    src/leak_check.cpp
    src/logging.cpp
    src/run_options.cpp
    src/seed.cpp
    src/tick.cpp
    src/tick_phase.cpp
    src/version.cpp
    src/window_placement.cpp
)
add_library(engine::core ALIAS engine_core)
target_include_directories(engine_core PUBLIC include "${CMAKE_CURRENT_BINARY_DIR}/include")
engine_set_warnings(engine_core)
