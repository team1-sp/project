# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-377.1 — US-24.2: log entry context menu
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5/us-24.2, on Arda Sarıtaş's computer
- **Work:** #377 (US-24.2), the last open story of EP-24 (#103), branch `feat/us-24.2-log-entry-context-menu`
- **Goal:** srs.fr.24.12 to 24.18: the menu a right-click on a Console row opens (E-06).
- **Result:** Done, awaiting review. All items are there; Jump to Tick is always disabled until runs are recorded, and opening the Telemetry panel from it moved to US-30.2 (DEC-377.1, RC-377.1). Window-free `editor/log_entry_menu.{hpp,cpp}` (items, enabled states, copied texts), `AssistantEntryPoints::askAboutLogEntry`, the drawing and actions in `main_window_view.cpp`.
- **Files changed:** `editor` (log entry menu, assistant entry points and chat context, main window view), tests (`log_entry_menu_test.cpp` and two assistant tests), `design/console-logging.md`, `testing/test-checklists.md`, decision log and index, `requirements/changes/377.md`.
- **Verified (macOS, Apple Clang, `ENGINE_WARNINGS_AS_ERRORS=ON`):** `headless` builds and `ctest` passes 976/976; `macos-debug` builds with the editor and `ctest` passes 995/995. A throwaway Dear ImGui program with the same table and popup calls confirmed that a right-click acts on the clicked row. clang-format 19.1.7, check_ids, check_boot, check_includes, check_md_links, check_requirements pass.
- **Not verified:** the menu by hand in the running Editor; Windows and Linux (CI).
- **Repo state:** builds, tests pass.
- **Next:** 1. Hand test the menu. 2. US-30.2 enables Jump to Tick and opens the panel (RC-377.1). 3. No engine code fills `LogEntry::source` or `stackTrace` yet, so Open Source stays disabled and Copy with Stack Trace copies only the message until a log producer sets them. 4. Double-clicking an entry (srs.fr.24.11) still selects an entity that no longer exists; the menu shows a toast instead.
- **Traps:** `BeginPopupContextItem("name")` inside a row loop without `PushID` gives every row the same popup, and the menu then acts on the wrong row; without a name it uses the row's own ID. The boot files are at the 60 KB budget: seven index titles were shortened to fit DEC-377.1.
- **Records:** DEC-377.1, HND-377.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens 4.08M (input 64, output 0.03M, cache write 0.26M, cache read 3.78M); measured (session_effort.py), before the end of the session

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

### HND-377.2 — US-24.2: merge `main` into the branch
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6 (project thread "Resolve log entry menu conflicts"), for Arda Sarıtaş
- **Work:** #377, PR #470, branch `feat/us-24.2-log-entry-context-menu`, in a cloud copy
- **Goal:** PR #470 merges into `main` again.
- **Result:** Done, awaiting review. The one conflict was in `tests/CMakeLists.txt`: the branch and US-33.4 each added a test file after `console_model_test.cpp`; both are kept. No behaviour changed.
- **Files changed:** `tests/CMakeLists.txt`, decision index (duplicate DEC-152.1 row from the `union` merge removed, DEC-214.3 title shortened for the boot budget), decision log (blank line), handoff log rotated.
- **Verified:** Linux (GCC, `ENGINE_WARNINGS_AS_ERRORS=ON`): `headless` builds, `ctest` 1029/1029; with raylib and the Editor, `ctest` 1052/1052. clang-format 19.1.7 and the repo's check tools pass.
- **Not verified:** the menu by hand in the running Editor; macOS and Windows (CI).
- **Next:** 1. Hand test the menu (HND-377.1). 2. Review.
- **Traps:** `union` merges of the decision index keep both versions of a row that both sides reworded; `tools/check_ids.py` reports it.
- **Records:** HND-377.2.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-24T21:53 (request) to 22:02 UTC
