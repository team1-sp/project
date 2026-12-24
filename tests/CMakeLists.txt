# GoogleTest suite. Tests mirror the engine folders and never open a window, so the
# test target does not link raylib and runs in the headless preset too.
include(GoogleTest)

# Scripts libraries the project-script tests load (US-2.7).
add_subdirectory(scripting)

add_executable(engine_tests
    unit/core/application_test.cpp
    unit/core/fixed_timestep_test.cpp
    unit/core/frame_clock_test.cpp
    unit/core/fullscreen_switch_test.cpp
    unit/core/input_actions_test.cpp
    unit/core/input_map_test.cpp
    unit/core/input_playback_test.cpp
    unit/core/input_recording_test.cpp
    unit/core/input_source_test.cpp
    unit/core/run_options_test.cpp
    unit/core/tick_phase_test.cpp
    unit/core/tick_test.cpp
    unit/core/version_test.cpp
    unit/core/window_placement_test.cpp
    unit/ecs/command_buffer_components_test.cpp
    unit/ecs/command_buffer_test.cpp
    unit/ecs/component_pool_test.cpp
    unit/ecs/ecs_simulation_test.cpp
    unit/ecs/entity_reference_test.cpp
    unit/ecs/entity_table_test.cpp
    unit/ecs/event_bus_test.cpp
    unit/ecs/event_limit_test.cpp
    unit/ecs/field_test.cpp
    unit/ecs/gameplay_system_test.cpp
    unit/ecs/input_systems_test.cpp
    unit/ecs/fixed_array_test.cpp
    unit/ecs/fixed_string_test.cpp
    unit/ecs/gameplay_random_test.cpp
    unit/ecs/physics_components_test.cpp
    unit/ecs/query_test.cpp
    unit/ecs/render_components_test.cpp
    unit/ecs/schema_test.cpp
    unit/ecs/system_access_test.cpp
    unit/ecs/system_order_test.cpp
    unit/ecs/system_registration_test.cpp
    unit/ecs/system_run_test.cpp
    unit/ecs/transform_test.cpp
    unit/ecs/type_registry_test.cpp
    unit/ecs/world_components_test.cpp
    unit/ecs/world_entities_test.cpp
    unit/ecs/world_hierarchy_test.cpp
    unit/ecs/reparent_test.cpp
    unit/ecs/world_reset_test.cpp
    unit/game/game_manifest_test.cpp
    unit/scripting/game_types_test.cpp
    unit/scene/editor_ids_test.cpp
    unit/scene/entity_copy_test.cpp
    unit/scene/scene_file_test.cpp
    unit/scene/scene_migration_test.cpp
    unit/ecs/write_tracking_test.cpp
    unit/telemetry/cause_records_test.cpp
    unit/telemetry/recorder_test.cpp
    unit/telemetry/tick_boundary_test.cpp
    unit/editor/build_controller_test.cpp
    unit/editor/selection_graph_test.cpp
    unit/editor/build_job_test.cpp
    unit/editor/build_output_test.cpp
    unit/editor/build_settings_test.cpp
    unit/editor/dialog_keys_test.cpp
    unit/editor/editor_preferences_test.cpp
    unit/editor/entity_arranging_test.cpp
    unit/editor/entity_deletion_test.cpp
    unit/editor/entity_creation_test.cpp
    unit/editor/game_build_test.cpp
    unit/editor/game_view_test.cpp
    unit/editor/entity_problems_test.cpp
    unit/editor/entity_reference_test.cpp
    unit/editor/hierarchy_panel_test.cpp
    unit/editor/inspector_test.cpp
    unit/editor/field_editing_test.cpp
    unit/editor/collider_editing_test.cpp
    unit/editor/component_picker_test.cpp
    unit/editor/main_menu_test.cpp
    unit/editor/project_labels_test.cpp
    unit/editor/project_paths_test.cpp
    unit/editor/scene_edit_controller_test.cpp
    unit/editor/scene_picking_test.cpp
    unit/editor/scene_overlays_test.cpp
    unit/editor/scene_view_marks_test.cpp
    unit/editor/scene_view_test.cpp
    unit/editor/toast_test.cpp
    unit/editor/transform_gizmo_test.cpp
    unit/editor/scene_workspace_test.cpp
    unit/editor/script_host_test.cpp
    unit/editor/scripts_build_test.cpp
    unit/editor/undo_history_test.cpp
    unit/editor/play_mode_test.cpp
    unit/editor/play_mode_physics_test.cpp
    unit/editor/ai_privacy_settings_test.cpp
    unit/editor/assistant_chat_context_test.cpp
    unit/editor/assistant_chat_grounded_test.cpp
    unit/editor/assistant_chat_test.cpp
    unit/editor/chat_auto_scroll_test.cpp
    unit/editor/assistant_entry_points_test.cpp
    unit/editor/components_panel_test.cpp
    unit/editor/console_model_test.cpp
    unit/editor/question_consent_test.cpp
    unit/editor/status_bar_test.cpp
    unit/editor/systems_panel_test.cpp
    unit/bridge/agent_bridge_test.cpp
    unit/assistant/chat_store_test.cpp
    unit/assistant/read_only_assistant_test.cpp
    unit/assistant/grounded/citations_test.cpp
    unit/assistant/grounded/context_assembly_test.cpp
    unit/assistant/grounded/data_consent_test.cpp
    unit/assistant/grounded/diagnosis_test.cpp
    unit/assistant/grounded/evidence_test.cpp
    unit/assistant/grounded/grounded_assistant_test.cpp
    unit/physics/physics_adapter_test.cpp
    unit/physics-box2d/box2d_info_test.cpp
    unit/physics-box2d/box2d_physics_adapter_test.cpp
    unit/physics-box2d/collision_pairs_test.cpp
    unit/physics-box2d/polygon_rule_test.cpp
    unit/physics-sync/physics_sync_in_test.cpp
    unit/physics-sync/physics_sync_out_test.cpp
    unit/physics-sync/motion_timing_test.cpp
    unit/physics-sync/collider_scale_test.cpp
    unit/physics-sync/ancestor_moves_test.cpp
    unit/physics-sync/enabled_components_test.cpp
    unit/physics-sync/runtime_properties_test.cpp
    unit/physics-sync/sync_in_order_test.cpp
    unit/physics-sync/transform_states_test.cpp
    unit/physics-sync/world_transform_test.cpp
    unit/physics-sync/gameplay_physics_test.cpp
    integration/agent_run_test.cpp
    integration/headless_run_test.cpp
    unit/physics-sync/physics_runtime_test.cpp
    unit/physics-sync/physics_systems_test.cpp
    unit/playtest/agent_observation_test.cpp
    unit/headless/bug_checks_test.cpp
    unit/headless/headless_run_test.cpp
    unit/headless/run_files_test.cpp
    unit/playtest/bridged_agent_test.cpp
    unit/playtest/playtest_agent_test.cpp
    integration/playtest_session_test.cpp
    integration/demo_mechanics_test.cpp
    unit/rendering/camera_view_test.cpp
    unit/rendering/game_camera_test.cpp
    unit/rendering/rendering_settings_test.cpp
    unit/rendering/sprite_draw_list_test.cpp
    unit/rendering/sprite_view_test.cpp
)
target_link_libraries(engine_tests PRIVATE
    editor::core
    aegis::assistant
    engine::core
    engine::ecs
    engine::game
    engine::scene
    nlohmann_json::nlohmann_json
    engine::bridge
    engine::physics
    engine::physics_box2d
    engine::physics_sync
    engine::headless
    engine::playtest
    engine::rendering
    engine::scripting
    engine::telemetry
    GTest::gtest_main
)
engine_set_warnings(engine_tests)
# The test scripts libraries, by path (US-2.7).
add_dependencies(engine_tests test_scripts_patrol_v1 test_scripts_patrol_v2
                 test_scripts_no_description test_scripts_duplicate_name
                 test_scripts_wrong_signature test_scripts_not_scripts
                 test_scripts_events)
target_compile_definitions(engine_tests PRIVATE
    AEGIS_TEST_SCRIPTS_PATROL_V1="$<TARGET_FILE:test_scripts_patrol_v1>"
    AEGIS_TEST_SCRIPTS_PATROL_V2="$<TARGET_FILE:test_scripts_patrol_v2>"
    AEGIS_TEST_SCRIPTS_EVENTS="$<TARGET_FILE:test_scripts_events>"
    AEGIS_TEST_SCRIPTS_DEMO_MECHANICS="$<TARGET_FILE:test_scripts_demo_mechanics>"
    AEGIS_TEST_SCRIPTS_NO_DESCRIPTION="$<TARGET_FILE:test_scripts_no_description>"
    AEGIS_TEST_SCRIPTS_DUPLICATE_NAME="$<TARGET_FILE:test_scripts_duplicate_name>"
    AEGIS_TEST_SCRIPTS_WRONG_SIGNATURE="$<TARGET_FILE:test_scripts_wrong_signature>"
    AEGIS_TEST_SCRIPTS_NOT_SCRIPTS="$<TARGET_FILE:test_scripts_not_scripts>"
)

# PB-008 spike. The scene uses Box2D only, so these tests need no window; the target only
# exists when raylib is on.
if(TARGET sandbox_falling_box)
    target_sources(engine_tests PRIVATE
        unit/sandbox/falling_box_scene_test.cpp
        unit/sandbox/world_to_screen_test.cpp
    )
    target_link_libraries(engine_tests PRIVATE sandbox_falling_box)
endif()
# The Editor's UI style and its scaling (DEC-201.3) and the AI Assistant panel need Dear ImGui but
# no window; the libraries only exist when raylib is on, because the headless preset does not fetch
# Dear ImGui.
if(TARGET editor_ui_style)
    target_sources(engine_tests PRIVATE
        unit/editor/assistant_chat_panel_test.cpp
        unit/editor/ui_style_test.cpp
    )
    target_link_libraries(engine_tests PRIVATE editor::assistant_panel editor::ui_style)
endif()
gtest_discover_tests(engine_tests)

# The edge-patrol test fixture project script built for real with the Editor's scripts build
# (US-2.7; the hand-test sample lives in team1-sp/samples, DEC-200.7). A test of
# its own, because it runs CMake and the compiler and takes seconds, not milliseconds.
add_executable(sample_scripts_tests integration/sample_scripts_test.cpp)
target_link_libraries(sample_scripts_tests PRIVATE editor::core GTest::gtest_main)
engine_set_warnings(sample_scripts_tests)
target_compile_definitions(sample_scripts_tests PRIVATE
    AEGIS_SCRIPT_SDK_FILE="${AEGIS_SCRIPT_SDK_DIR}/aegis-script-sdk.json"
    AEGIS_SAMPLE_PROJECT="${CMAKE_CURRENT_SOURCE_DIR}/scripting/edge-patrol-project")
gtest_discover_tests(sample_scripts_tests PROPERTIES TIMEOUT 600)

# US-9.1: the Playtest Agent walks around a wall to the Objective of a scene file, twice.
add_test(NAME Playtest.ObjectiveSeeking_ReachesTheObjectiveInEveryRun
         COMMAND aegis_playtest ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/around-the-wall.scene
                 --scripts $<TARGET_FILE:test_scripts_demo_mechanics> --strategy objective --runs 2 --seed 4294967295 --max-ticks 600)
set_tests_properties(Playtest.ObjectiveSeeking_ReachesTheObjectiveInEveryRun PROPERTIES
    PASS_REGULAR_EXPRESSION
    "run 1 of 2: seed 4294967295, Objective reached, [0-9]+ ticks, objectives reached: 3[\r\n]+run 2 of 2: seed 0, Objective reached, [0-9]+ ticks, objectives reached: 3[\r\n]+session: Completed, 2 of 2 runs")
# US-9.3: it fetches the key, opens the door and reaches the Objective behind it.
add_test(NAME Playtest.KeyAndDoor_ReachesTheObjectiveBehindTheDoor
         COMMAND aegis_playtest
                 ${CMAKE_CURRENT_SOURCE_DIR}/scripting/key-and-door-project/Assets/KeyAndDoor.scene
                 --scripts $<TARGET_FILE:test_scripts_demo_mechanics> --strategy objective
                 --max-ticks 900)
set_tests_properties(Playtest.KeyAndDoor_ReachesTheObjectiveBehindTheDoor PROPERTIES
    PASS_REGULAR_EXPRESSION "Objective reached, [0-9]+ ticks, objectives reached: 6[\r\n]")
# US-9.7: refused before a run starts (srs.fr.9.30).
add_test(NAME Playtest.SceneWithoutPlayer_IsRefused
         COMMAND aegis_playtest ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/no-player.scene)
set_tests_properties(Playtest.SceneWithoutPlayer_IsRefused PROPERTIES
    PASS_REGULAR_EXPRESSION "^error: No player: add an enabled Player Input to an enabled entity[\r\n]+$")
add_test(NAME Playtest.UnknownStrategy_ExitsNonZero
         COMMAND aegis_playtest any.scene --strategy clever)
set_tests_properties(Playtest.UnknownStrategy_ExitsNonZero PROPERTIES WILL_FAIL TRUE)

# PB-011.3: a headless sandbox run must exit with code 0 and, in MSVC Debug builds, without a C
# runtime leak report (engine/core/leak_check.hpp). It opens no window, so it also runs in CI.
if(TARGET sandbox)
    add_test(NAME Sandbox.HeadlessRun_ExitsCleanly COMMAND sandbox --headless --max-ticks 600)
    set_tests_properties(Sandbox.HeadlessRun_ExitsCleanly PROPERTIES
        FAIL_REGULAR_EXPRESSION "Detected memory leaks")

    # US-1.3, srs.fr.1.12: a headless run runs the seven tick phases of every tick.
    add_test(NAME Sandbox.HeadlessRun_RunsSevenPhasesPerTick
             COMMAND sandbox --headless --max-ticks 600)
    set_tests_properties(Sandbox.HeadlessRun_RunsSevenPhasesPerTick PROPERTIES
        PASS_REGULAR_EXPRESSION "tick phases run: 4200\n")

    # US-1.2, srs.fr.7.33: a headless run without --max-ticks stops at 10 000 ticks.
    add_test(NAME Sandbox.HeadlessWithoutMaxTicks_RunsTenThousandTicks
             COMMAND sandbox --headless --seed 42)
    set_tests_properties(Sandbox.HeadlessWithoutMaxTicks_RunsTenThousandTicks PROPERTIES
        PASS_REGULAR_EXPRESSION "outcome: Max ticks.*ticks executed: 10000 .*last tick: 9999\n")

    # srs.fr.5.13, 5.14: a headless run plays a hand-written recording and warns about its seed.
    add_test(NAME Sandbox.InputRecording_IsPlayed
             COMMAND sandbox --headless --max-ticks 20 --seed 7 --input-recording
                     ${CMAKE_CURRENT_SOURCE_DIR}/unit/core/hand-written.input)
    set_tests_properties(Sandbox.InputRecording_IsPlayed PROPERTIES
        PASS_REGULAR_EXPRESSION "warning: .*seed \"42\".*ticks executed: 20 .*input recording ended at tick 12\n")
    add_test(NAME Sandbox.MissingInputRecording_ExitsNonZero
             COMMAND sandbox --headless --max-ticks 20 --input-recording no-such-file.input)
    set_tests_properties(Sandbox.MissingInputRecording_ExitsNonZero PROPERTIES WILL_FAIL TRUE)

    # srs.fr.7.33: an invalid option runs no tick and exits with a non-zero code.
    add_test(NAME Sandbox.InvalidSeed_ExitsNonZeroWithoutTicks
             COMMAND sandbox --headless --seed 4294967296)
    set_tests_properties(Sandbox.InvalidSeed_ExitsNonZeroWithoutTicks PROPERTIES WILL_FAIL TRUE)

    # srs.fr.1.11: a run error is logged with its tick number and the process exits non-zero.
    # Two tests, because CTest ignores the exit code of a test that matches its output.
    add_test(NAME Sandbox.RunError_ExitsNonZero
             COMMAND sandbox --headless --max-ticks 100 --fail-at-tick 41)
    set_tests_properties(Sandbox.RunError_ExitsNonZero PROPERTIES WILL_FAIL TRUE)
    add_test(NAME Sandbox.RunError_LogsMessageAndTick
             COMMAND sandbox --headless --max-ticks 100 --fail-at-tick 41)
    set_tests_properties(Sandbox.RunError_LogsMessageAndTick PROPERTIES
        PASS_REGULAR_EXPRESSION "error: tick 41: sandbox: --fail-at-tick")

    # srs.fr.1.20: a run that ends before tick 0 completes has 0 ticks executed and no last tick.
    add_test(NAME Sandbox.RunErrorInTickZero_HasNoLastTick
             COMMAND sandbox --headless --max-ticks 100 --fail-at-tick 0)
    set_tests_properties(Sandbox.RunErrorInTickZero_HasNoLastTick PROPERTIES
        PASS_REGULAR_EXPRESSION "ticks executed: 0 .*last tick: —\n")
endif()

# The gRPC AgentBridge needs gRPC and the generated protocol, so its test is a program of its own
# (US-9.18).
if(AEGIS_WITH_GRPC_BRIDGE)
    # engine/bridge found them already, but imported targets are visible only in its folder.
    find_package(Protobuf CONFIG QUIET)
    if(NOT Protobuf_FOUND)
        find_package(Protobuf REQUIRED)
    endif()
    find_package(gRPC CONFIG REQUIRED)
    add_executable(bridge_grpc_tests integration/grpc_agent_bridge_test.cpp)
    target_include_directories(bridge_grpc_tests PRIVATE
        "$<TARGET_PROPERTY:engine_bridge_grpc,INCLUDE_DIRECTORIES>")
    target_link_libraries(bridge_grpc_tests PRIVATE
        engine::bridge_grpc gRPC::grpc++ protobuf::libprotobuf GTest::gtest_main)
    gtest_discover_tests(bridge_grpc_tests)
endif()
