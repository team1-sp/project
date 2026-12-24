# Headless runs (US-7.2, docs/design/run-report-format.md): the end conditions of a run, its number
# in the project's Runs folder and its test report. Window-free. nlohmann/json stays private.
add_library(engine_headless STATIC
    src/bug_checks.cpp
    src/headless_run.cpp
    src/run_files.cpp
    src/run_report.cpp
)
add_library(engine::headless ALIAS engine_headless)
target_include_directories(engine_headless PUBLIC include)
target_link_libraries(engine_headless
    PUBLIC engine::core engine::ecs
    PRIVATE nlohmann_json::nlohmann_json
)
engine_set_warnings(engine_headless)
