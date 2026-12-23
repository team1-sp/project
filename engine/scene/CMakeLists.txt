# Scene files (US-2.4, DEC-49.1): the entities of a scene saved to a documented, text-based
# .scene file and loaded back (docs/design/scene-file-format.md), with the Editor's entity IDs and
# entity copies (US-2.12), and what a deleted tag or layer changes (US-2.10). The only engine target that reads and writes scene files; the ECS
# itself does no file I/O (ecs-api-design.md §12).
# nlohmann/json stays private: no JSON type appears in the public header.
add_library(engine_scene STATIC
    src/editor_ids.cpp
    src/entity_copy.cpp
    src/label_removal.cpp
    src/scene_file.cpp
)
add_library(engine::scene ALIAS engine_scene)
target_include_directories(engine_scene PUBLIC include)
target_link_libraries(engine_scene
    PUBLIC engine::ecs
    PRIVATE nlohmann_json::nlohmann_json
)
engine_set_warnings(engine_scene)
