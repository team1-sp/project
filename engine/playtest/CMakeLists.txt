# The Engine's side of the Playtest Agent (US-9.18, design/ecs-api-design.md §16): what the agent
# sees of the World, and the input source that asks it through the AgentBridge. It knows only the
# transport-neutral seam, never gRPC (DEC-038). Window-free, so the headless preset tests it.
add_library(engine_playtest STATIC
    src/agent_observation.cpp
    src/bridged_agent.cpp
    src/planning_grid.cpp
    src/playtest_agent.cpp
    src/playtest_session.cpp
)
add_library(engine::playtest ALIAS engine_playtest)
target_include_directories(engine_playtest PUBLIC include)
target_link_libraries(engine_playtest PUBLIC engine::bridge engine::core engine::ecs engine::headless)
engine_set_warnings(engine_playtest)
