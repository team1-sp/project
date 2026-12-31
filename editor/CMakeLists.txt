# Editor logic that needs no window: the menu model, the shortcuts and the session state
# (US-14.1), the status bar's items (US-14.2) and the AI Assistant chat state (US-33.2). It
# links neither raylib nor Dear ImGui, so the tests use it in every preset.
add_library(editor_core STATIC
    src/about.cpp
    src/ai_privacy_settings.cpp
    src/assistant_chat.cpp
    src/assistant_chat_context.cpp
    src/assistant_chat_services.cpp
    src/chat_auto_scroll.cpp
    src/assistant_entry_points.cpp
    src/build_controller.cpp
    src/build_job.cpp
    src/build_settings.cpp
    src/command.cpp
    src/components_panel.cpp
    src/console_model.cpp
    src/dialog_keys.cpp
    src/editor_preferences.cpp
    src/editor_session.cpp
    src/editor_types.cpp
    src/entity_arranging.cpp
    src/entity_creation.cpp
    src/entity_deletion.cpp
    src/entity_navigation.cpp
    src/game_view.cpp
    src/external_code_editor.cpp
    src/build_output.cpp
    src/game_build.cpp
    src/entity_problems.cpp
    src/entity_reference.cpp
    src/hierarchy_panel.cpp
    src/collider_editing.cpp
    src/component_picker.cpp
    src/field_editing.cpp
    src/inspector.cpp
    src/main_menu.cpp
    src/panel_layout.cpp
    src/play_mode.cpp
    src/process_launcher.cpp
    src/project_labels.cpp
    src/project_paths.cpp
    src/question_consent.cpp
    src/scene_edit_controller.cpp
    src/scene_overlays.cpp
    src/scene_picking.cpp
    src/scene_view_marks.cpp
    src/scene_state.cpp
    src/scene_view.cpp
    src/scene_view_camera.cpp
    src/scene_workspace.cpp
    src/script_host.cpp
    src/scripts_build.cpp
    src/selection_graph.cpp
    src/shortcut_reference.cpp
    src/status_bar.cpp
    src/systems_panel.cpp
    src/toast.cpp
    src/transform_gizmo.cpp
    src/undo_history.cpp
)
add_library(editor::core ALIAS editor_core)
target_include_directories(editor_core PUBLIC include)
# The AI Assistant chat (US-33.2) uses US-11.1/US-11.2's window-free assistant core.
find_package(Threads REQUIRED)
# An open project (DEC-80.1) keeps its aegis.project file as JSON; the loaded scene (US-15.1)
# lives in an ECS World and is read and written with engine/scene.
target_link_libraries(editor_core PUBLIC aegis::assistant engine::bridge engine::core engine::ecs
                      engine::game engine::physics_sync engine::rendering engine::scene
                      engine::scripting
                      PRIVATE engine::physics_box2d Threads::Threads nlohmann_json::nlohmann_json)
# Open Folder after a build uses ShellExecuteW (US-28.2).
if(WIN32)
    target_link_libraries(editor_core PRIVATE shell32)
endif()
engine_set_warnings(editor_core)

# Editor app: hosts engine::Application and owns the main window (DEC-048). It opens a window,
# so it is built only when raylib is on, like sandbox/ (R-4, R-6). It draws with Dear ImGui
# (DEC-063) and reaches raylib only through engine::rendering_raylib.
if(ENGINE_WITH_RAYLIB)
    # The Editor's Dear ImGui style and its UI scale (DEC-201.3). It needs Dear ImGui but no
    # window, so the tests check it in every preset that has Dear ImGui.
    add_library(editor_ui_style STATIC src/ui_style.cpp)
    add_library(editor::ui_style ALIAS editor_ui_style)
    target_include_directories(editor_ui_style PUBLIC src/ui_style)
    target_link_libraries(editor_ui_style PUBLIC imgui)
    engine_set_warnings(editor_ui_style)

    # The AI Assistant panel (US-33.2). Like the style, it needs Dear ImGui but no window, so the
    # tests type into it and press its keys.
    add_library(editor_assistant_panel STATIC src/assistant_chat_panel.cpp)
    add_library(editor::assistant_panel ALIAS editor_assistant_panel)
    target_include_directories(editor_assistant_panel PUBLIC src)
    target_link_libraries(editor_assistant_panel PUBLIC editor::core imgui PRIVATE rlimgui_icons)
    engine_set_warnings(editor_assistant_panel)

    # The docks of the main window (US-14.3), a library for the same reason.
    add_library(editor_panel_dock STATIC src/panel_dock.cpp)
    add_library(editor::panel_dock ALIAS editor_panel_dock)
    target_include_directories(editor_panel_dock PUBLIC src)
    target_link_libraries(editor_panel_dock PUBLIC editor::core imgui PRIVATE rlimgui_icons)
    engine_set_warnings(editor_panel_dock)

    add_executable(editor
        src/component_picker_panel.cpp
        src/components_panel_view.cpp
        src/systems_panel_view.cpp
        src/consent_dialog.cpp
        src/help_dialogs.cpp
        src/inspector_panel.cpp
        src/licences.cpp
        src/main.cpp
        src/main_window_view.cpp
        src/scene_file_dialogs.cpp
        src/theme.cpp
    )
    target_link_libraries(editor PRIVATE
        editor::assistant_panel
        editor::core
        editor::panel_dock
        editor::ui_style
        engine::core
        engine::physics_box2d
        engine::rendering_raylib
        imgui
        rlimgui_icons
        nfd
    )
    engine_set_warnings(editor)
    # The project scripts build against this build tree's engine (US-2.7, DEC-200.3): the Editor
    # reads the scripts SDK that engine/scripting writes for its own configuration.
    target_compile_definitions(editor PRIVATE
        AEGIS_SCRIPT_SDK_FILE="${AEGIS_SCRIPT_SDK_DIR}/aegis-script-sdk.json")
    # Build copies the Aegis player next to the editor into the build's output folder (DEC-109.1),
    # so building the editor builds the player too.
    add_dependencies(editor player)
    # AI and Privacy's Test Connection reaches the AI service through the gRPC AgentBridge when
    # the build has it (US-33.5); otherwise it reports the service as unavailable.
    if(AEGIS_WITH_GRPC_BRIDGE)
        target_link_libraries(editor PRIVATE engine::bridge_grpc)
        target_compile_definitions(editor PRIVATE AEGIS_WITH_GRPC_BRIDGE)
    endif()
    # The fonts of the UI design live inside the executable (DEC-064).
    embed_file(editor interRegularTtf ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Regular.ttf)
    embed_file(editor interSemiBoldTtf ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-SemiBold.ttf)
    embed_file(editor jetBrainsMonoTtf
               ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/JetBrainsMono-Regular.ttf)
    # The licence texts that Help > About Aegis shows (US-34.2, srs.fr.34.5).
    embed_file(editor raylibLicence ${raylib_SOURCE_DIR}/LICENSE)
    embed_file(editor box2dLicence ${box2d_SOURCE_DIR}/LICENSE)
    embed_file(editor imguiLicence ${imgui_SOURCE_DIR}/LICENSE.txt)
    embed_file(editor rlImGuiLicence ${rlimgui_SOURCE_DIR}/LICENSE)
    embed_file(editor nfdLicence ${nfd_SOURCE_DIR}/LICENSE)
    embed_file(editor jsonLicence ${nlohmann_json_SOURCE_DIR}/LICENSE.MIT)
    embed_file(editor fontAwesomeLicence ${rlimgui_SOURCE_DIR}/extras/FontAwsome_LICENSE.txt)
    embed_file(editor interLicence ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-OFL.txt)
    embed_file(editor jetBrainsMonoLicence
               ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/JetBrainsMono-OFL.txt)
endif()
