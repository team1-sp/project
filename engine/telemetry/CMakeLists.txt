# The telemetry recorder (US-8.1, docs/design/telemetry-and-events.md): what happened in every tick
# of a run. It observes the World, the event bus and the tick phases, and changes none of them
# (R-6). Window-free, so the headless preset builds and tests it.
add_library(engine_telemetry STATIC
    src/recorder.cpp
    src/recording.cpp
)
add_library(engine::telemetry ALIAS engine_telemetry)
target_include_directories(engine_telemetry PUBLIC include)
target_link_libraries(engine_telemetry PUBLIC engine::ecs)
engine_set_warnings(engine_telemetry)
