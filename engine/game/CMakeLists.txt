# The built game's package (US-28.1, DEC-109.1): what the Editor's Build writes next to the Aegis
# player and what the player reads at start. Window-free, so the headless preset builds and tests
# it: the component types every game has, the project's Rendering settings and layer
# collision matrix as JSON, and Data/game.json. nlohmann/json is public because rendering_json.hpp
# and layer_collisions_json.hpp convert them to and from JSON values for both aegis.project (editor_core) and game.json.
add_library(engine_game STATIC
    src/game_manifest.cpp
    src/layer_collisions_json.cpp
    src/system_order_json.cpp
    src/rendering_json.cpp
    src/standard_types.cpp
)
add_library(engine::game ALIAS engine_game)
target_include_directories(engine_game PUBLIC include)
target_link_libraries(engine_game
    PUBLIC engine::ecs engine::physics engine::rendering nlohmann_json::nlohmann_json
)
engine_set_warnings(engine_game)
