# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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
- **Effort:** agent 0.3 h; total 0.5 h; human 0.2 h (total − agent; answers to the questions asked for the whole stack before the start); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-22T18:31 (request) to 19:02 UTC, the questions included.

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

### HND-293.1 — US-8.7: the writing of a tick's records counts in its time
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-8.7
- **Work:** #293 (US-8.7) on `feat/us-8.7-tick-timing`, stacked on #489, in a cloud copy.
- **Goal:** leave no part of a tick's work out of its timing (srs.fr.8.25).
- **Result:** Done, awaiting review, except that nothing writes files yet (US-8.2). New: `IRecordingWriter`, which the recorder calls before it measures; the telemetry phase time in every sample; `RecordingSummary` with the totals and the time of the final write.
- **Files changed:** `engine/telemetry`, `tests/unit/telemetry/tick_timing_test.cpp`, docs named in DEC-293.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1068/1068 (11 new). Merged with the other two stories of this session onto #549: `ctest` 1422/1422. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`).
- **Next:** US-8.2 implements `IRecordingWriter` for the recording file; the Telemetry share badge (US-30.x) reads the summary.
- **Traps:** a sample has no times yet in the `writeRecords()` call of its own tick, so the file writer must write it one call later. With the three branches merged into the top of the playtest stack (#549), the boot files are 0.2 KB over their budget: trim them when merging.
- **Records:** DEC-293.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-24T21:55 to 22:14 UTC, split over US-7.12, US-8.7 and US-35.4.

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

### HND-234.1 — US-2.26: destruction and disable timing
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #234 (US-2.26) on `feat/us-2.26-destruction-and-disable-timing`, stacked on US-2.25, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.117, 2.118: a destroyed or disabled entity stops taking part at an exact moment, in physics too.
- **Result:** Done, awaiting review. New `IPhysicsAdapter::setBodyEnabled()`; PhysicsSyncIn disables and enables bodies with the entity's flag (steps 1 and 8 of srs.fr.3.58). The destruction timing was already built; tests were added.
- **Files changed:** `engine/physics`, `engine/physics-box2d`, `engine/physics-sync`, a comment in `engine/ecs`, tests, docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1104/1104 (10 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.6: disabled colliders and RigidBodies, required components.
- **Traps:** Box2D forgets the velocity of a disabled body, so the adapter keeps it in `World::Body::whileDisabled`.
- **Records:** HND-234.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:40 to 19:44 UTC.

### HND-244.1 — US-3.5: motion write timing for every tick phase
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #244 (US-3.5) on `feat/us-3.5-motion-write-timing`, stacked on US-2.26, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.27, 3.28: motion written by gameplay takes effect at a defined point.
- **Result:** Done, awaiting review. The behaviour was already built in US-3.2 and US-3.4, so this adds the tests that fix it for every phase, from systems and from handlers, and a shared `Game` test fixture (`physics_game.hpp`).
- **Files changed:** tests (motion_timing, physics_game.hpp, physics_sync_out), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1114/1114 (10 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.10 fixes where in the PhysicsSyncIn phase the adapter synchronizes (srs.fr.3.47).
- **Traps:** none.
- **Records:** HND-244.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:44 to 19:46 UTC.
