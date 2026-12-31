# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-245.1 — US-3.6: enabled state and component dependencies
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #245 (US-3.6) on `feat/us-3.6-enabled-state-and-dependencies`, stacked on US-3.19, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.30 to 3.36: disabled colliders and RigidBodies leave physics, and components bring what they need.
- **Result:** Done, awaiting review. 1152/1152 tests pass on Linux, 0 warnings.
- **Files changed:** engine/physics-sync (`takesPart`, `bodyTypeOf`), engine/ecs (`World::addRequiredComponents`, `componentNeeding`, command_buffer playback), editor component_picker, tests.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1152/1152 (10 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.10 (pending motion writes).
- **Traps:** `World::add` and `addComponent` add nothing extra, so spawn code and scene loading can use any order; only add commands and the Editor do. Swapping a collider in one buffer needs the add before the remove.
- **Records:** HND-245.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:02 to 20:08 UTC.

### HND-249.1 — US-3.10: pending motion writes
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #249 (US-3.10) on `feat/us-3.10-pending-motion-writes`, stacked on US-3.6, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.47 and 3.48: a motion write from any phase has a defined effect.
- **Result:** Done, awaiting review. 1158/1158 tests pass on Linux, 0 warnings.
- **Files changed:** engine/ecs (`PhasePlace`, `SystemDescription::place`, scheduler `runSystem`), engine/physics-sync, tests (motion_timing, system_order).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1158/1158 (6 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.34 (engine systems and groups), then US-3.11 and 3.12.
- **Traps:** a system placed after the dispatch must not publish or record commands; they would wait for the next phase. The Systems panel (EP-25) must show "The physics step runs no systems" when a move is refused; the scheduler already refuses it.
- **Records:** HND-249.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:08 to 20:11 UTC.

### HND-242.1 — US-2.34: engine systems and groups
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #242 (US-2.34) on `feat/us-2.34-engine-systems-and-groups`, stacked on US-3.10, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.128: turning off a group or system never stops the physics synchronization.
- **Result:** Done, awaiting review. 1160/1160 tests pass on Linux, 0 warnings.
- **Files changed:** engine/ecs (system_scheduler), tests (system_order, motion_timing).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1160/1160 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.11 (transform composition), US-3.12.
- **Traps:** setEnabled(false) on such a system is accepted but `runs()` stays true; the Systems panel (EP-25) should show no checkbox for it.
- **Records:** HND-242.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:11 to 20:14 UTC.

### HND-250.1 — US-3.11: transform composition
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #250 (US-3.11) on `feat/us-3.11-transform-composition`, stacked on US-2.34, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.49: one exact formula for world transforms.
- **Result:** Done, awaiting review. 1162/1162 tests pass on Linux, 0 warnings. The formula was already built (US-3.2, US-3.7) and is one function, `compose()`; this adds the missing tests.
- **Files changed:** tests (transform, world_transform).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1162/1162 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.12 (ancestor moves and body state).
- **Traps:** Box2D stores a rotation with an error of up to about 0.1 degrees, so compare body angles with a tolerance of 2e-3 rad.
- **Records:** HND-250.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:14 to 20:15 UTC.

### HND-251.1 — US-3.12: ancestor moves and body state
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #251 (US-3.12) on `feat/us-3.12-ancestor-moves`, stacked on US-3.11, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.50 to 3.52: children follow their parents in physics without dynamic bodies jumping.
- **Result:** Done, awaiting review. 1167/1167 tests pass on Linux, 0 warnings.
- **Files changed:** engine/ecs (`World::settleMoves`, `noteMoved`, `IWorldObserver::onAncestorMoved`, scheduler), engine/physics-sync (`onAncestorMoved`, PhysicsSyncOut order), engine/physics-box2d (exact angles), editor `markWrittenIfTracked`, tests.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1167/1167 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.14 (transform states), US-3.16.
- **Traps:** code that edits a running World between ticks must call `markWritten` and then `settleMoves`. The system that moves an ancestor still reads the child's old local Position until its update ends. A child entity can sit one tick ahead of its body, as srs.fr.3.55 allows.
- **Records:** HND-251.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:15 to 20:21 UTC.

### HND-255.1 — US-3.16: runtime physics properties
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #255 (US-3.16) on `feat/us-3.16-runtime-physics-properties`, stacked on US-3.12, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.57: a physics property changed in a run reaches the body in the next synchronization-in.
- **Result:** Done, awaiting review. 1175/1175 tests pass on Linux, 0 warnings.
- **Files changed:** engine/physics (`setBodyProperties`, `setShapeMaterial`), engine/physics-box2d, engine/physics-sync (one loop per step of srs.fr.3.58), tests.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1175/1175 (8 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.17 (order and dropped writes), US-3.18 (layer at runtime).
- **Traps:** `Tracked::shapeDescs` keeps the old friction and restitution until step 5, so step 3 only sees geometry.
- **Records:** HND-255.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:21 to 20:25 UTC.

### HND-256.1 — US-3.17: synchronization-in order
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #256 (US-3.17) on `feat/us-3.17-synchronization-in-order`, stacked on US-3.16, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.58 and 3.59: one defined order for every physics change of a tick.
- **Result:** Done, awaiting review. 1178/1178 tests pass on Linux, 0 warnings. The order was built with US-3.16 and the dropped writes with US-3.4 and US-2.26; this adds the tests that hold them.
- **Files changed:** tests (sync_in_order_test, with a recording adapter).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1178/1178 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.18 (layer at runtime).
- **Traps:** a new adapter call needs a line in the test's `RecordingAdapter`.
- **Records:** HND-256.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:25 to 20:26 UTC.

### HND-257.1 — US-3.18: scale and layer at runtime
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #257 (US-3.18) on `feat/us-3.18-scale-and-layer-at-runtime`, stacked on US-3.17, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.60 and 3.61: scale and layer edits during a run reach the physics.
- **Result:** Done, awaiting review. 1182/1182 tests pass on Linux, 0 warnings.
- **Files changed:** engine/physics (`setShapeLayer`), engine/physics-box2d (`forgetPairsNotAllowed`), engine/physics-sync step 5, tests.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1182/1182 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.14 and US-3.20 (tests of what is built), then US-2.10.
- **Traps:** the layer collision matrix still comes from `Box2DPhysicsConfig`'s default until US-2.10 and US-27.2 give the project one.
- **Records:** HND-257.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:26 to 20:28 UTC.

### HND-253.1 — US-3.14: transform states
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #253 (US-3.14) on `feat/us-3.14-transform-states`, stacked on US-3.18, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.55: the ECS transform, a pending write and the body transform have one clear precedence.
- **Result:** Done, awaiting review. 1187/1187 tests pass on Linux, 0 warnings. The precedence was built with US-3.12; this adds its tests and fixes a bug they found: a body asleep on a floor stayed in the air when the floor was moved away.
- **Files changed:** engine/physics-box2d (`setTransform` wakes the body and those touching it), tests (transform_states_test).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1187/1187 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.20 (physics systems), then US-2.10.
- **Traps:** Box2D's `b2Body_SetTransform` wakes nothing by itself.
- **Records:** HND-253.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:29 to 20:31 UTC.

### HND-259.1 — US-3.20: physics synchronization systems
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #259 (US-3.20) on `feat/us-3.20-physics-systems`, stacked on US-3.14, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.63: physics changes only inside two declared systems.
- **Result:** Done, awaiting review. 1190/1190 tests pass on Linux, 0 warnings. The two systems were built with US-3.1, US-3.2 and US-3.10; this adds the tests that hold them.
- **Files changed:** tests (physics_systems_test; recording_adapter.hpp, moved out of sync_in_order_test).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1190/1190 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.10 (tags and layers).
- **Traps:** a raycast through `PhysicsQueries` also asks the adapter from other systems (DEC-041); it can't change anything.
- **Records:** HND-259.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:31 to 20:33 UTC.
