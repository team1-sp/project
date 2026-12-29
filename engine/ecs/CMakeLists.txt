# The custom ECS (DEC-018, docs/design/ecs-api-design.md): entities, their IDs and hierarchy,
# component storage and deferred structural changes. It links only engine::core, so physics and
# rendering reach each other only through it (R-2).
add_library(engine_ecs STATIC
    src/command_buffer.cpp
    src/ecs_simulation.cpp
    src/entity_table.cpp
    src/event_bus.cpp
    src/field.cpp
    src/gameplay_components.cpp
    src/gameplay_random.cpp
    src/input_systems.cpp
    src/physics_components.cpp
    src/render_components.cpp
    src/schema.cpp
    src/system.cpp
    src/system_access.cpp
    src/system_context.cpp
    src/system_scheduler.cpp
    src/type_registry.cpp
    src/world.cpp
    src/world_transform.cpp
)
add_library(engine::ecs ALIAS engine_ecs)
target_include_directories(engine_ecs PUBLIC include)
target_link_libraries(engine_ecs PUBLIC engine::core)
engine_set_warnings(engine_ecs)
