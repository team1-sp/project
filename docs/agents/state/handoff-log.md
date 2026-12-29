# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-418.1 — US-33.6: context content and consent rules
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6, for arda
- **Work:** #418 (US-33.6), branch `feat/us-33.6-context-and-consent` from `main`, in a cloud copy
- **Goal:** each context chip carries what srs.fr.33.34 to 33.37 say, shows exactly what it adds, and each sent question shows what it sent.
- **Result:** Done, awaiting review (DEC-418.1). Selection: every selected entity with tag, layer, parent, children and described components, or a selected event or finding. Last run: report values, findings, header, schema, creation colliders and a tick range on the chip. Source code: default files found in the scripts' text, files added and removed on the chip, Send disabled over 200 KB. Graph: `boundedNeighbourhood()` for EP-10 and the left-out count. Clicked chips preview their text; Show what was sent reads a record kept beside the chat. Fixed: citations of live entities were always removed as unsupported.
- **Files changed:** `assistant/` (grounded pipeline, `chat_store`, new `graph_neighbourhood`, `script_definitions`, `sent_request`), `editor/` (`assistant_chat*`, `selection_graph`, `selection`, `assistant_entry_points`, `no_project_assistant.hpp`, `main.cpp`), tests, docs.
- **Verified:** Linux (GCC): `headless` and Raylib builds with their whole test suites, clang-format 19.1.7, doc checks. In the real Editor under Xvfb: attaching Selection and its preview.
- **Not verified:** Windows and macOS; a real AI service. Run telemetry and Graph content only with fakes: `main` has no source for them.
- **Next:** 1. Review. 2. #419 (US-33.7) is stacked on this.
- **Traps:** `RunTelemetryQuery::event()`/`finding()` default to nothing; the telemetry stories must override them. US-33.11's category union (srs.fr.33.59) already holds in `ReadOnlyAssistant` and `GroundedAgentBridge`; #423 may only need its tests.
- **Records:** DEC-418.1, HND-418.1.
- **Effort:** agent 0.8 h; total 0.8 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps

### HND-419.1 — US-33.7: typed text, chat history and destinations
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6, for arda
- **Work:** #419 (US-33.7), branch `feat/us-33.7-typed-text-and-history`, stacked on #558 (US-33.6), in a cloud copy
- **Goal:** the user sees exactly what a question sends, before and after, and denied data has no other way out.
- **Result:** Done, awaiting review (DEC-419.1). Preview Request shows the exact request after the consent rules; Show what was sent has the same view. Component type context has fields and reading and writing systems, read from the World. Only a script's name and path count as source code among assets. Reopened chats and address changes were already covered by US-33.4 and 33.5 and now have tests.
- **Files changed:** `assistant/` (`data_consent`, `answer_format`, `grounded_assistant`, `sent_request`), `editor/` (`assistant_chat*`, `question_consent`, `selection_graph`), tests, docs.
- **Verified:** Linux (GCC): `headless` and Raylib builds with their whole test suites, clang-format 19.1.7, doc checks. In the real Editor under Xvfb: Preview Request with a Selection chip.
- **Not verified:** Windows and macOS; a real AI service.
- **Next:** 1. Review #558, then this. 2. PR #470 (US-24.2) waits for #419 to close; its Log entry item already has what srs.fr.33.51 asks for.
- **Traps:** `SemanticGraphQuery::nodes()` must return only edges between the asked nodes; `boundedNeighbourhood(graph, ids, 0, 500)` does.
- **Records:** DEC-419.1, HND-419.1.
- **Effort:** agent 0.4 h; total 0.4 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps

### HND-417.1 — US-33.3: answers
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6, for arda
- **Work:** #417 (US-33.3), branch `feat/us-33.3-answers`, stacked on #559 (US-33.7), in a cloud copy
- **Goal:** follow citations, see what is missing, and use suggestions without anything being applied.
- **Result:** Done but for opening the Telemetry panel, awaiting review (DEC-417.1). Citation chips lead to entities and files; state citations are disabled until runs are recorded. Cards for missing information and suggestions; Copy; votes and dismissed suggestions kept beside the chat.
- **Files changed:** `assistant/` (new `answer_blocks`, `chat_feedback.hpp`; `chat_store`, `answer_format`), `editor/` (new `citation_navigation`; `assistant_chat*`, `main_window_view.hpp`, `main.cpp`), tests, docs.
- **Verified:** Linux (GCC): `headless` and Raylib builds with their whole test suites, clang-format 19.1.7, doc checks.
- **Not verified:** Windows and macOS; the cards and chips by hand; a real AI service following the marks.
- **Next:** 1. Review #558, #559, then this. 2. The Telemetry panel story implements `editor::IRunNavigator`. 3. US-33.10 (#422) adds replay to entity citations.
- **Traps:** the lines "Information not available:" and "Suggestion:" are parsed by `splitAnswer()`; change them only in `answer_format.hpp`.
- **Records:** DEC-417.1, HND-417.1.
- **Effort:** agent 0.4 h; total 0.4 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps

### HND-420.1 — US-33.8: field-level classification
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6, for arda
- **Work:** #420 (US-33.8), branch `feat/us-33.8-classification`, stacked on #560 (US-33.3), in a cloud copy
- **Goal:** denied data never reaches the AI service through a field of another item or an old message.
- **Result:** Done, awaiting review (DEC-420.1). Texts that name a source file are listed, asked about and left out one by one; the rest of the record is still sent. The order of the history rules was already right and now has tests.
- **Files changed:** `assistant/` (`data_consent`, `context_assembly`), `tests/unit/assistant/grounded/data_consent_test.cpp`, docs.
- **Verified:** Linux (GCC): `headless` and Raylib builds with their whole test suites, clang-format 19.1.7, doc checks.
- **Not verified:** Windows and macOS; a real run, because no production source gives telemetry yet (fakes only).
- **Next:** 1. Review #558, #559, #560, then this.
- **Traps:** a new text field in `evidence_records.hpp` must be added to `visitProjectTexts()` in `data_consent.cpp`, or it is sent unclassified.
- **Records:** DEC-420.1, HND-420.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps

### HND-421.1 — US-33.9: AI settings scope
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6, for arda
- **Work:** #421 (US-33.9), branch `feat/us-33.9-settings-scope`, stacked on #561 (US-33.8), in a cloud copy
- **Goal:** AI settings are personal, and a new project starts with the user's default AI service address.
- **Result:** Done but for the Hub's field, awaiting review (DEC-421.1). The settings were already stored per user and project; the default address and tests are new.
- **Files changed:** `editor/` (`editor_preferences`, `ai_privacy_settings`, `main.cpp`), their tests, docs.
- **Verified:** Linux (GCC): `headless` and Raylib builds with their whole test suites, clang-format 19.1.7, doc checks.
- **Not verified:** Windows and macOS.
- **Next:** 1. Review #558 to #561, then this. 2. The Hub settings story edits `EditorPreferences::defaultAiServiceAddress`.
- **Traps:** `main.cpp` now loads the preferences before it opens the project.
- **Records:** DEC-421.1, HND-421.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (no transcript in the cloud copy); estimated from thread timestamps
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
- **Effort:** agent 0.3 h; total 0.5 h; human 0.2 h (total − agent; answers to the questions asked for the whole stack before the start); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T18:31 (request) to 19:02 UTC, the questions included.
