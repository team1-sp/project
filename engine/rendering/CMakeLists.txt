# The window-free part of rendering (US-4.1, DEC-58.1; US-4.2): which sprites a frame draws, where
# and in what order, through which camera view, with which project settings, and where their images
# are. Links only the ECS, never raylib (R-4), so it builds and
# is tested in the headless preset; rendering-raylib draws what it gives.
add_library(engine_rendering STATIC
    src/camera_view.cpp
    src/game_camera.cpp
    src/rendering_settings.cpp
    src/scene_order.cpp
    src/sprite_assets.cpp
    src/sprite_draw_list.cpp
    src/sprite_view.cpp
)
add_library(engine::rendering ALIAS engine_rendering)
target_include_directories(engine_rendering PUBLIC include)
target_link_libraries(engine_rendering PUBLIC engine::ecs)
engine_set_warnings(engine_rendering)
