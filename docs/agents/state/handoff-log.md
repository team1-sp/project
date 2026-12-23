# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-100.1 — US-22.3: editing fields in the Inspector
- **Date:** 2026-12-13
- **Agent:** claude (US-22.3 session), working with Zeynep Ertürk
- **Work:** #100 (US-22.3), branch from `main` after US-22.2 (#463)
- **Goal:** srs.fr.22.22 to 22.33: number, vector, colour, asset and body-type fields in the component foldouts, Edit Collider, one undo step per change.
- **Result:** Done except list fields (srs.fr.22.31), which wait for the ECS's list fields (DEC-100.1). `editor/field_editing.{hpp,cpp}`: rows (X and Y pairs), the ranges of srs.fr.22.56, the body-type rule, writing to every shown entity, `FieldDrag`, colour hex, `ProjectAssetCatalog` and the `AEGIS_ASSET` drop. `editor/collider_editing.{hpp,cpp}`: handles and their drags. The panel in `inspector_panel.cpp` (typed numbers, label drags, checkboxes, enum combos, asset picker with ✕, colour picker with hex, entity fields that take Hierarchy drops, Edit Collider). Engine: `FieldInfo::assetKind` and `rgbaColor`.
- **Files changed:** `engine/ecs` (field, type registry, component registrations), `editor` (field and collider editing, inspector, panel, main window, main), tests, docs below.
- **Verified (Linux, GCC):** `headless` with `ENGINE_WARNINGS_AS_ERRORS=ON` builds with no warnings and `ctest` passes (15 new tests); the windowed Editor builds on Linux with warnings as errors. Hand test under Xvfb: sprite picker lists the project's images and the picked sprite is drawn, tint by hex, width 0 and "abc" flash red and revert, Static hides the dynamic fields and greys Mass, a Friction label drag is one undo step, Edit Collider's right-edge drag keeps the left edge and is one undo step. clang-format 19.1.7, check_ids, check_boot, check_md_links, check_includes, check_requirements pass.
- **Not verified:** Windows and macOS (CI); drops from a Project panel (none exists yet); several selected entities by hand.
- **Next:** EP-23 (#102) replaces `ProjectAssetCatalog` and sends `AEGIS_ASSET` drops. List fields with + and − when the ECS gets lists (Inventory). Polygon vertex handles with srs.fr.22.57.
- **Traps:** the boot files are at the 60 KB budget again: DEC-036, 53.1, 55.1, 56.1 and 99.1 index titles were shortened to fit DEC-100.1. Number boxes keep the typed text only while focused, so a value that changes during typing is overwritten on Enter.
- **Records:** DEC-100.1, HND-100.1.
- **Effort:** agent ? h; total 0.4 h; human ? h; tokens ?; measured (thread message times; usage not read)

### HND-101.1 — US-22.5: adding components (Add Component picker and Component menu)
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5 (project thread "Build US-22.5 on stack 468"), for Işık Dönger
- **Work:** #101 (US-22.5), branch `feat/us-22.5-adding-components`, stacked on #466 (US-3.21) in stack 468 (#467 US-22.3 → #466 → this PR)
- **Goal:** srs.fr.22.47 to 22.55: the Inspector's Add Component button opens the picker (F-03) with search, categories, a description pane and disabled rows; the Component menu (D-05) adds to every selected entity and opens the picker.
- **Result:** Done, awaiting review. Window-free `editor/component_picker.{hpp,cpp}`: the menu layout, the picker catalog (with a Custom category for project-script types), `ComponentPickerModel` (search, category, Back, highlight, choose), `addComponentToEntities` (adds last in the component order, reports skipped entities) and the Console warning text. `component_picker_panel.cpp` draws the button and the popup (search focused, arrow keys and Enter, hover highlights, right pane); the Component menu is enabled only with a selection (`Menu::enabled`), and its items call the same add path. DEC-101.1.
- **Files changed:** `editor/include/editor/component_picker.hpp`, `editor/src/component_picker.cpp`, `editor/src/component_picker_panel.cpp`, `editor/include/editor/main_menu.hpp`, `editor/src/main_menu.cpp`, `editor/src/main_window_view.{hpp,cpp}`, `editor/src/inspector_panel.cpp`, `editor/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/unit/editor/component_picker_test.cpp` (12), `tests/unit/editor/main_menu_test.cpp` (1), decision log and index.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 985/985 before formatting, the 32 picker and menu tests after. Hand test under Xvfb: Component menu greyed without a selection; picker opens under the button with the search focused, "coll" lists the three colliders and Collectible, Down + Enter adds Circle Collider at the bottom, open; Component ▸ Physics ▸ Circle Collider again logs "Entity already has a Circle Collider; it was not added again."; Search… opens the picker in the middle, Physics lists the colliders with Circle Collider greyed and explained. clang-format 19.1.7; check_ids, check_boot, check_includes, check_md_links, check_requirements pass.
- **Not verified:** Windows and macOS builds (CI); several selected entities by hand; Play mode by hand.
- **Next:** the Audio Source and Inventory stories only register their types; the menu and the picker then enable them.
- **Traps:** the boot files were over the 60 KB budget with this PR's index row; four long index titles (DEC-048, 049, 055, 059) were shortened. Under Xvfb with no window manager, keys only reach raylib after a click in the window, and a key press must last over one frame.
- **Records:** DEC-101.1, HND-101.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-13T19:38 (request) to 19:48 UTC (PR ready to open).

### HND-120.1 — US-33.4: AI service state and per-question consent
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5 (US-33.4 session)
- **Work:** #120 (US-33.4), branch `feat/us-33.4-service-state-and-consent` from `main`
- **Goal:** srs.fr.33.21 to 33.27: the service state, no sending while offline, and the AI Data Consent dialog (F-11).
- **Result:** Done, awaiting review. `ConsentingQuestionSender` is the only way from the chat to the service; it assembles the context once, asks per category, removes denied data and sends that same context (DEC-120.1). Also fixed, from US-33.2: a long context chip pushed its ✕ and the + button out of the panel; chips are now shortened to fit and wrap to the next row.
- **Files changed:** `assistant/.../grounded/data_consent.{hpp,cpp}` (new) and the grounded pipeline, `editor/question_consent.{hpp,cpp}` and `consent_dialog.{hpp,cpp}` (new), AI settings, chat services and panel, the bridge's failure kind, tests, docs below.
- **Verified (macOS, `macos-debug` with `AEGIS_WITH_GRPC_BRIDGE=ON` and `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds; `ctest` 1028/1028. Ten rules broken one at a time each fail a test. By hand in the Editor against a fake gRPC service: checked and connected on open; a `door.cpp` Console error opens the source code dialog; Enter answers nothing; Esc sends nothing and keeps the question; Deny sends the question without the message and shows the note; Allow Once sends it and asks again next time, listing the earlier messages; Always Allow turns on only source code; a stopped service gives the toast, the grey dot and a blocked Send.
- **Not verified:** Windows and Linux (CI); the real Python service; the telemetry dialog by hand (no Editor source gives telemetry without a run), only in tests.
- **Next:** 1. review DEC-120.1. 2. Request preview and Show what was sent can use the same assembled context.
- **Traps:** a synthetic click that presses and releases within one frame is missed by the Editor: hold the button about 0.15 s. The boot files are at the 60 KB budget: two index titles were shortened.
- **Records:** DEC-120.1, HND-120.1.
- **Effort:** agent 0.4 h; total 0.4 h; human 0.0 h (total − agent); tokens 12.29M (input 108, output 0.10M, cache write 0.83M, cache read 11.36M); measured (session_effort.py)

### HND-120.2 — US-33.4: fix the macOS CI build (-Wdangling-gsl)
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5 (project thread "Fix macOS build error on PR 471"), for Işık Dönger
- **Work:** #120 (US-33.4), PR #471, branch `feat/us-33.4-service-state-and-consent`
- **Goal:** make the `build (macos-latest, macos-debug)` job pass.
- **Result:** Done. The runner's Apple clang failed `question_consent_test.cpp:330` with `-Werror,-Wdangling-gsl`: a `const std::string&` bound to `.text` of an element reached through the `std::span` returned by `settledMessages()`. Clang treats the temporary span as an owner, so it warns; the reference was not really dangling, but the test now copies the string.
- **Files changed:** `tests/unit/editor/question_consent_test.cpp`, this log.
- **Verified:** CI on the PR (macOS job log read; fix is one line).
- **Not verified:** local macOS build (cloud Linux session).
- **Traps:** a local macOS clang can pass where the runner's newer Apple clang flags `-Wdangling-gsl`; copy instead of binding a reference into a temporary `std::span`.
- **Records:** HND-120.2.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-14T14:52 (request) to 14:58 UTC (push).

### HND-472.1 — #472: demo AI service with scripted answers and the Windows gRPC preset
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5 (project thread "Plan AI assistant demo for Increment 1"), for Işık Dönger
- **Work:** #472, branch `feat/472-demo-ai-service`, stacked on #471 (US-33.4)
- **Goal:** let the Editor's AI Assistant answer in the Increment 1 presentation on Windows: a localhost service that speaks the AgentBridge contract, and a Windows preset that builds the Editor with the gRPC bridge.
- **Result:** Done, awaiting review. `aegis_ai_services.demo_service` (health check SERVING, `ListModels` = one model "Demo (scripted answers)", `Answer` streams the first keyword-matched answer from `demo_answers.json` or a fallback, `Exchange` UNIMPLEMENTED; binds 127.0.0.1 only). `bridge_protocol.py` generates the Python code from `proto/agent_bridge.proto` at start-up with grpcio-tools (nothing generated committed). `windows-debug-ai` configure/build preset: windows-debug + `AEGIS_WITH_GRPC_BRIDGE=ON` + vcpkg toolchain from `$env{VCPKG_ROOT}`. No language model is called.
- **Files changed:** `ai-services/pyproject.toml` (grpcio, grpcio-health-checking, grpcio-tools 1.86.0; package data), `ai-services/src/aegis_ai_services/{bridge_protocol.py,demo_service.py,demo_answers.json}`, `ai-services/tests/test_demo_service.py` (8), `ai-services/README.md`, `README.md`, `CMakePresets.json`.
- **Verified (Linux):** Python 3.12 venv: `ruff check`, `ruff format --check`, `pytest` 9/9 (tests start the service and call it over gRPC). Editor built on Linux with raylib, `AEGIS_WITH_GRPC_BRIDGE=ON`, `ENGINE_WARNINGS_AS_ERRORS=ON` against apt gRPC 1.51: no warnings. Hand test under Xvfb with the service on 127.0.0.1:50051 and the project's `ai-privacy.settings` pointing at it: status bar "AI service: connected", green dot in the panel, "How do I move the player with a script?" got the scripted answer streamed after US-11.1's no-context note. `CMakePresets.json` parses.
- **Not verified:** the `windows-debug-ai` preset on Windows (vcpkg gRPC + MSVC; nobody has built `engine_bridge_grpc` with MSVC in this repo); macOS; Test Connection and the model picker clicked by hand (the settings file was written directly).
- **Next:** 1. Işık: on the presentation PC run the README steps (vcpkg once, `windows-debug-ai`), Test Connection, ask the chosen questions. 2. Edit `demo_answers.json` for the final demo questions. 3. Follow-up: a real model behind the same service (for example a local Ollama model).
- **Traps:** VS's bundled vcpkg may refuse classic-mode `vcpkg install`; the README uses a standalone clone. Keywords are matched as substrings ("move" also matches "remove"). The Editor sends the request with no Semantic Graph (Increment 2), so the grounded assistant always prefixes a "context does not contain the information" note.
- **Records:** HND-472.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-14T15:11 (request) to 15:20 UTC (PR #473 opened).

### HND-475.1 — #475: sharp windows on macOS Retina displays
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5, for Arda Sarıtaş
- **Work:** #475, branch `fix/475-blurred-window-on-macos-retina`, on Arda's computer
- **Goal:** the Editor and the sandbox programs render at the full resolution of a Retina display.
- **Result:** Done, awaiting review. `RaylibWindow::open()` sets `FLAG_WINDOW_HIGHDPI` on macOS. Other platforms are unchanged.
- **Files changed:** `engine/rendering-raylib/src/raylib_window.cpp`, `history/problems/` (engine.md, README).
- **Verified:** macOS (M2 Pro, Apple Clang, `macos-debug`): build, `ctest` 1028/1028, clang-format 19.1.7. By hand: see PRB-475.1.
- **Not verified:** moving the window between a Retina and a normal monitor; Play mode; the maximized state; Windows and Linux (CI; the new line is not compiled there).
- **Next:** 1. Review. 2. Windows with display scaling above 100 % is a separate question (PRB-475.1, Solution).
- **Traps:** the Scene view and the Game view's Free Aspect work in physical pixels (srs.fr.20.2), so on a Retina display 100 % now shows twice as much of the world in each direction, with entities half as large as before. `box2d_raylib_spike` opens its own window and is still blurred. macOS takes F11 for Show Desktop; Ctrl+F11 reaches the Editor.
- **Records:** PRB-475.1, HND-475.1.
- **Effort:** agent 0.4 h; total 0.4 h; human 0.0 h (total − agent); tokens 6.05M (input 78, output 0.02M, cache write 0.24M, cache read 5.79M); measured (session_effort.py)

### HND-477.1 — #477: the AI Assistant chat scrolls to the answer, and Enter empties the box
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5, for Arda Sarıtaş
- **Work:** #477, branch `fix/477-assistant-chat-scroll-and-enter`, on Arda's computer
- **Goal:** the sent question and its answer are visible without scrolling, and Enter leaves an empty message box.
- **Result:** Done, awaiting review. `ChatAutoScroll` (window-free) decides when the list scrolls to its end: a question was sent, another chat was opened, or the list was at its end. The message box reloads the draft when the model changes it (PRB-477.1).
- **Files changed:** `editor/` (`chat_auto_scroll.*` new, `assistant_chat_panel.*`, `CMakeLists.txt`: the panel is now the library `editor_assistant_panel`, so tests can use it), `tests/unit/editor/{chat_auto_scroll,assistant_chat_panel}_test.cpp` (new), `history/problems/` (editor.md, README).
- **Verified:** macOS (Apple Clang, `macos-debug` with the gRPC bridge): build, `ctest` 1036/1036 (8 new), clang-format 19.1.7. By hand with the demo service, before the Enter fix and sending with the button: the list follows the answer, stays when scrolled up, and goes down on the next question.
- **Not verified:** by hand: Enter in the Editor, opening a chat from History. Windows and Linux (CI).
- **Next:** 1. Review. 2. Hand test: send two questions with Enter.
- **Traps:** the panel shows an answer only when it is complete, so an answer taller than the panel is shown from its end.
- **Records:** PRB-477.1, HND-477.1.
- **Effort:** agent 0.3 h; total 0.4 h; human 0.1 h (total − agent); tokens 8.40M (input 62, output 0.02M, cache write 0.08M, cache read 8.29M); measured (session_effort.py)

### HND-479.1 — #479: the AI Assistant offers Graph only when the Semantic Graph has data
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5, for Arda Sarıtaş
- **Work:** #479, branch `fix/479-graph-context-without-graph`, on Arda's computer
- **Goal:** the user cannot attach an empty graph and think that the assistant sees the scene.
- **Result:** Done, awaiting review. `EditorContextItemProvider` takes the `SemanticGraphQuery` and returns no Graph item when the graph has no node for the current selection (or no node at all without one), so the + menu disables Graph like the other types with nothing to attach.
- **Files changed:** `editor/` (`assistant_chat_services.*`, `main.cpp`), `tests/unit/editor/assistant_chat_context_test.cpp`.
- **Verified:** macOS (Apple Clang, `macos-debug` with the gRPC bridge): build, `ctest` 1029/1029 (1 new), clang-format 19.1.7.
- **Not verified:** the menu by hand in the Editor. Windows and Linux (CI).
- **Next:** 1. Review. 2. EP-10 passes its real graph to `EditorContextItemProvider` in `main.cpp` instead of `no_project::EmptyGraph`; Graph is then enabled without another change.
- **Traps:** the + menu asks for each type every frame while it is open, so `neighbourhood()` with `maxNodes` 1 has to be cheap in the real graph. A Selection chip is still attachable and reports its entity as "not in the Semantic Graph".
- **Records:** HND-479.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens 4.02M (input 30, output 8363, cache write 0.03M, cache read 3.98M); measured (session_effort.py)

### HND-481.1 — #481: Windows Release Editor can connect to the AI service
- **Date:** 2026-12-18
- **Agent:** claude-code/opus-5.5, for Işık Dönger
- **Work:** #481, branch `fix/481-windows-release-ai-preset`, in a cloud copy
- **Goal:** a Release Editor on Windows reaches the demo AI service, and a build without the AI connection says so instead of "Service not reachable".
- **Result:** Done, awaiting review. Cause: `windows-release` never turned on `AEGIS_WITH_GRPC_BRIDGE` (only `windows-debug-ai` did), so the Editor had no bridge and Test Connection always failed, whatever ran on 127.0.0.1. New `windows-release-ai` configure/build preset (windows-release + bridge + vcpkg). Without the bridge, Test Connection and the model list now say "This Editor build has no AI connection: build it with an -ai preset (windows-release-ai)".
- **Files changed:** `CMakePresets.json`, `editor/src/ai_privacy_settings.cpp` (only `failureText`; the no-bridge failure keeps its message, so the `std::async` request lambdas are not touched), `tests/unit/editor/ai_privacy_settings_test.cpp` (1 new test), `README.md`, `ai-services/README.md`.
- **Verified:** Linux (GCC, `headless`): build, `AiPrivacySettings*` 20/20 (1 new), clang-format 19.1.7, presets JSON parses.
- **Not verified:** `windows-release-ai` on Windows (vcpkg gRPC + MSVC Release); the message by hand in the Editor.
- **Next:** 1. Review. 2. Işık: `cmake --preset windows-release-ai`, build, Test Connection against the running demo service.
- **Traps:** the service address in AI and Privacy must match the service's `--port` (default 50051).
- **Records:** HND-481.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps 17:06–17:10 UTC

### HND-484.1 — #484: the AI Assistant reads the selected entity's components
- **Date:** 2026-12-21
- **Agent:** claude-code/opus-5.5, for Işık Dönger
- **Work:** #484, branch `fix/484-assistant-reads-selection`, in a cloud copy
- **Goal:** in the Increment 1 demo, a Selection chip lets the assistant answer from the selected entity's real component values, for example a player with a Static body.
- **Result:** Done, awaiting review. `editor::SelectionGraph` (DEC-484.1) reads the selected entities from the open World; the context document carries one `  component ...` line per component and the answer opens with what the entity has. The demo service matches answers on context text (`context`, `without`, `{name}`); selection answers for a moving platform (no MovingPlatform script, script disabled, Static body), a falling Dynamic body (Gravity Scale 1, no collider), Gravity Scale 0, a Static or body-less player.
- **Files changed:** `assistant/` (`evidence_records.hpp`, `answer_format.cpp`, `citations.cpp`, `diagnosis.cpp`), `editor/` (`selection_graph.*` new, `no_project_assistant.hpp`, `main.cpp`, `CMakeLists.txt`), `tests/unit/editor/selection_graph_test.cpp` (new), `ai-services/` (`demo_service.py`, `demo_answers.json`, tests, README), decision log + index.
- **Verified:** Linux (GCC, `headless`): build, `engine_tests` 1017/1017, `SelectionGraph*` 4/4; `ai-services` pytest 14/14, ruff; clang-format 19.1.7.
- **Not verified:** `editor/src/main.cpp` (not built in `headless`); Windows `windows-release-ai` build and the chip by hand.
- **Next:** 1. Review. 2. Hand test: select Player with Body Type Static, attach Selection, ask "Why doesn't my player move?". 3. EP-10 replaces `SelectionGraph` in `main.cpp`.
- **Traps:** answers match on the Editor's line text (`bodyType=Static`, `gravityScale=0 ` with the space); changing `componentLine()` formatting breaks them.
- **Records:** DEC-484.1, HND-484.1.
- **Effort:** agent 0.6 h; total 0.7 h; human 0.1 h (total − agent: card answer, scenario list); tokens not available (no transcript in the cloud copy); estimated from thread timestamps 13:24–14:05 UTC

### HND-215.1 — US-1.5: tick numbers and tick counts
- **Date:** 2026-12-22
- **Agent:** claude-code/opus-5.6/implementation-stack
- **Work:** #215 (US-1.5) on `feat/us-1.5-tick-numbers-and-counts`, the bottom of the stack US-1.5 → US-8.1 → US-8.4 → US-8.8, in a cloud copy
- **Goal:** srs.fr.1.19 and 1.20: every place that shows or stores a tick says whether it is a count of ticks executed or a tick number, and a run without a completed tick has no last tick.
- **Result:** Done, awaiting review (DEC-215.1). `lastTickNumber()` and `tickNumberText()` in `engine/core/tick.hpp`, `Application::lastCompletedTick()`; used by the input recording's failure log, the Play mode counter, the player's statistics overlay, the sandbox output and Diagnose Last Run. Also: US-16.2 waits for US-16.3 (`dependencies.md`, asked by Işık Dönger), and the boot files are trimmed to stay under the 60 KB budget (Q-014 keeps only what is open; "(extracted)" removed from the decision index).
- **Files changed:** `engine/core` (tick, application, input_recording), `editor` (play_mode, assistant_entry_points, assistant_chat_context), `player/src/main.cpp`, `sandbox/src/main.cpp`, tests, docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1049/1049; clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI); the player's overlay by eye.
- **Repo state:** committed and pushed.
- **Next:** test reports (US-7.x) and the Test Runner write both values with these functions.
- **Traps:** open PR #470 (US-24.2) edits the same `assistant_entry_points` and `assistant_chat_context` files: `LatestRun::lastTick` and `LastRunContext::eventAndSampleRange` are optional now. raylib's default font has no "—", so the player's overlay shows "-".
- **Records:** DEC-215.1, HND-215.1.
- **Effort:** agent 0.4 h; total 0.5 h; human 0.1 h (total − agent; answers to the questions asked for the whole stack before the start); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T18:31 (request) to 19:02 UTC, the questions included.

### HND-287.1 — US-8.1: the telemetry recorder
- **Date:** 2026-12-22
- **Agent:** claude-code/opus-5.6/implementation-stack
- **Work:** #287 (US-8.1) on `feat/us-8.1-recording`, stacked on US-1.5, in a cloud copy
- **Goal:** srs.fr.8.1 to 8.7: samples with chosen fields every N ticks, every event, and the totals of tick time and telemetry time.
- **Result:** Done, awaiting review (DEC-287.1). New module `engine/telemetry`: `TelemetryRecorder` records one run into a `TelemetryRecording` in memory. New ECS seams: `IEventObserver`, `ITickObserver`. Nothing is visible in the Editor yet, and nothing starts a recorder yet.
- **Files changed:** `engine/telemetry` (new), `engine/ecs` (event_bus, ecs_simulation, event_observer, tick_observer, world_transform, world), `engine/rendering` (scene_order: `worldTransformOf` moved), `tests/unit/telemetry` (new), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1066/1066 (17 new); recording cost measured (DEC-287.1); clang-format 19.1.7, check_ids, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI); the 10 % overhead limit (ip.nfr.1.3) on a real scene.
- **Repo state:** committed and pushed.
- **Next:** US-8.2 (files, on/off) and US-8.3 (format, Play mode, headless) make the recorder: after `World::beginRun()` and scene loading, before tick 0; `finish()` after the run, before runtime entities are destroyed.
- **Traps:** do not call `World::reset()` while a recorder listens. An event that is never dispatched stays pending until US-8.9.
- **Records:** DEC-287.1, HND-287.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T19:02 to 19:06 UTC.
- **Effort:** agent 0.3 h; total 0.5 h; human 0.2 h (total − agent; answers to the questions asked for the whole stack before the start); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T18:31 (request) to 19:02 UTC, the questions included.

### HND-290.1 — US-8.4: lifecycle and field-write records
- **Date:** 2026-12-22
- **Agent:** claude-code/opus-5.6/implementation-stack
- **Work:** #290 (US-8.4) on `feat/us-8.4-lifecycle-and-cause-records`, stacked on US-8.1, in a cloud copy
- **Goal:** srs.fr.8.18 and 8.19: which entities existed, who created, destroyed, enabled or disabled them, and what each event's handlers changed.
- **Result:** Done, awaiting review (DEC-290.1). `TelemetryRecording::lifecycle()` and `fieldWrites()`, one numbering for all records, `ctx.set()` for exact field-write records, `World::requester()`.
- **Files changed:** `engine/ecs` (world, world_observer, field_write_observer, system_context, system_scheduler, event_bus, command_buffer), `engine/telemetry`, `tests/unit/telemetry/cause_records_test.cpp` (new), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1074/1074 (8 new); clang-format 19.1.7, check_ids, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-8.5 (Arda Sarıtaş) adds the header hashes and the replay matching; the creation record already has the entity's name, scene and runtime flag. US-8.11 adds colliders to the creation record.
- **Traps:** a handler that writes through `ctx.get<T>()` leaves no field-write record. `onEntityCreated()` comes before the entity's other components. Code that loads scenes during a run should open a `RequesterScope`.
- **Records:** DEC-290.1, HND-290.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T19:07 to 19:12 UTC.

### HND-294.1 — US-8.8: tick boundaries
- **Date:** 2026-12-22
- **Agent:** claude-code/opus-5.6/implementation-stack
- **Work:** #294 (US-8.8) on `feat/us-8.8-tick-boundaries`, top of the stack US-1.5 → US-8.1 → US-8.4 → US-8.8, in a cloud copy
- **Goal:** srs.fr.8.26 and 8.27: recorded state is the state after a tick or the initial state "Start", and a tick's records have one order with the sample last.
- **Result:** Done, awaiting review (DEC-294.1). `TickBoundary`, `runStart`, `boundaryText()`; `TelemetryRecording::recordsOf()` and `lastCompletedTick()`; samples carry a record number.
- **Files changed:** `engine/telemetry`, `tests/unit/telemetry/tick_boundary_test.cpp` (new), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1081/1081 (7 new); clang-format 19.1.7, check_ids, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-8.9 (tick finalization) builds on the order in `TelemetryRecorder::onPhaseEnded()`; replay (US-30.3) uses `TickBoundary`.
- **Traps:** gaps in the record numbers are normal. A record's tick can be one that never completed: compare with `lastCompletedTick()`.
- **Records:** DEC-294.1, HND-294.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T19:13 to 19:14 UTC.

### HND-223.1 — US-2.15: the event limit and final event status
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #223 (US-2.15) on `feat/us-2.15-event-delivery`, stacked on US-8.8, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.76 to 2.80: events reach their handlers by an exact rule, at most 10 000 per tick, and telemetry shows how each event ended.
- **Result:** Done, awaiting review. srs.fr.2.76 to 2.78 were already built in US-2.8. New: `EventBus::maxDispatchedPerTick`, `IEventObserver::onDropped()` with `DropReason::Limit`, one logged error per tick, and `EventStatus::Dropped` in the telemetry recording.
- **Files changed:** `engine/ecs` (event, event_bus, event_observer, system_scheduler, world), `engine/telemetry`, `tests/unit/ecs/event_limit_test.cpp` (new), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1088/1088 (7 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.17 (lifecycle and payloads), then US-2.21 (the drop at the end of a run).
- **Traps:** an `IEventObserver` must implement `onDropped()`. When a RunError ends a tick, the error about its dropped events is not logged until US-2.21.
- **Records:** HND-223.1; no decision entry, the event bus design already fixed the algorithm.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:31 to 19:36 UTC.

### HND-233.1 — US-2.25: ending subscriptions and exact dispatch
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #233 (US-2.25) on `feat/us-2.25-dispatch-rules`, stacked on US-2.15, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.114 to 2.116: every event reaches the same handlers in every run, also when systems or subscriptions change.
- **Result:** Done, awaiting review. New: `SubscriptionId`, returned by `ctx.subscribe()`, and `ctx.unsubscribe()`. The rest of the rules were already built (US-2.8, US-3.3); tests for the missing cases were added.
- **Files changed:** `engine/ecs` (event, event_bus, system_context, system_scheduler), tests (event_bus, recorder, physics_sync_out), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1094/1094 (6 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.17 needs the gameplay systems of US-12.2 for its Collect and Unlock payloads, so US-2.21 and US-8.9 wait behind it.
- **Traps:** `unsubscribe()` with an ended subscription, or another system's, throws `RunError`.
- **Records:** HND-233.1; no decision entry, the event bus design already fixed the API.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:37 to 19:40 UTC.
