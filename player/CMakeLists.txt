# The Aegis player (US-28.1, DEC-109.1): the program a built game runs. Build in the Editor copies
# it into the output folder as <Game>.exe, next to Data/game.json and the build's scenes, so no
# compiler is needed to build a game. It loads the first scene of the build and runs the same
# systems as the Editor's Play mode, drawn with the project's Rendering settings. It opens a
# window, so the headless preset does not build it (R-4, R-6).
add_executable(player
    src/main.cpp
    src/platform.cpp
)
# A game has no console window on Windows; a development build opens one for its log
# (player/src/platform.cpp). The entry point stays main().
set_target_properties(player PROPERTIES WIN32_EXECUTABLE ON)
if(MSVC)
    target_link_options(player PRIVATE /ENTRY:mainCRTStartup)
endif()
# The file name the Editor looks for next to itself (editor/src/main.cpp).
set_target_properties(player PROPERTIES OUTPUT_NAME aegis_player)
# Next to the editor executable, in build/<preset>/editor/ (plus the configuration folder on
# Visual Studio), so the Editor finds it without being told where it is.
set_target_properties(player PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/editor)
target_link_libraries(player PRIVATE
    engine::core
    engine::ecs
    engine::game
    engine::physics_box2d
    engine::physics_sync
    engine::rendering
    engine::rendering_raylib
    engine::scene
    engine::scripting
)
engine_set_warnings(player)
