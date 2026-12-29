# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-378.1 — US-25.1: add the Systems panel
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #378 (US-25.1) on `feat/us-25.1-systems-list`, stacked on US-36.5, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** See, disable and reorder the systems of a tick.
- **Result:** The Systems panel lists every system by tick phase with its last time, turns systems off, reorders them by drag, shows what each reads and writes, and resets the order. The order is saved in aegis.project and goes into a built game.
- **Files changed:** `editor/systems_panel.hpp` and `.cpp` (`systemPhases`, `SystemsController`), `editor/src/systems_panel_view.cpp`, `SystemScheduler::defaultOrder` and `setSavedOrder`, `engine/game/system_order_json.hpp`, `Panel::Systems`, tests in `systems_panel_test.cpp` and `system_order_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1314/1314 (9 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.2 (Per render frame row), US-25.3 (tooltip of the engine systems) and US-36.6 (groups and rules) build on this panel.
- **Traps:** A scripts reload makes the scheduler anew, so `SystemsController::apply()` must follow every reload. The default order is now by name, not by registration, in the Editor and in a built game.
- **Records:** HND-378.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:00 to 22:08 UTC.

### HND-381.1 — US-26.1: Components panel with filters, search and sorting
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #381 (US-26.1) on `feat/us-26.1-component-list`, stacked on US-25.1, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** List every registered component type with its use (srs.fr.26.1 to 26.9).
- **Result:** The Components tab lists every component type with category, fields, entity count, reading and writing systems and where it is defined, with the All, Built in and Project filters, search, sorting by any column and Refresh. New Component Script… in the no-results state is disabled until US-26.3.
- **Files changed:** `editor/components_panel.hpp` (`ComponentsPanelModel`), `components_panel_view.cpp`, `Panel::Components`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1319/1319 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-26.2 adds the details pane and the row menu; US-26.3 enables New Component Script….
- **Traps:** The list is a copy taken on Refresh, when the tab appears and after a scripts reload or scene change; "Defined in" is found by searching the Scripts files for the component's `typeName`, because the registry does not keep the file.
- **Records:** HND-381.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:08 to 22:12 UTC.

### HND-379.1 — US-25.2: per render frame row in the Systems panel
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #379 (US-25.2) on `feat/us-25.2-render-frame-row`, stacked on US-26.1, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** Show that rendering and presentation run per render frame, outside the tick order (srs.fr.25.7).
- **Result:** Below the tick phases the Systems panel shows a read-only Per render frame row with a lock and no handle or checkbox. Reset Order never touches it, because it is no system of the scheduler.
- **Files changed:** `editor/src/systems_panel_view.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1319/1319 (0 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.3, the tooltip on the engine systems.
- **Traps:** The row is fixed text and shows no time; the design draws one (2.12), but srs.fr.25.7 asks for none.
- **Records:** HND-379.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:12 to 22:13 UTC.

### HND-380.1 — US-25.3: engine systems say why they cannot be changed
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #380 (US-25.3) on `feat/us-25.3-engine-systems-tooltip`, stacked on US-25.2, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** Show PhysicsSyncIn and PhysicsSyncOut as engine systems that always run (srs.fr.25.8).
- **Result:** The disabled checkbox and drag handle of PhysicsSyncIn and PhysicsSyncOut show the tooltip "Engine system: always runs". Their rows, times and place after Reset Order came with US-25.1; a test now covers the reset.
- **Files changed:** `editor/src/systems_panel_view.cpp`, `systems_panel_test.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1320/1320 (1 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.4 and later stories of the Systems panel.
- **Traps:** none
- **Records:** HND-380.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:13 to 22:14 UTC.

### HND-316.1 — US-9.18: the Playtest Agent plays through the AgentBridge
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.18
- **Work:** #316 (US-9.18) on `feat/us-9.18-agent-bridge`, on top of US-25.3 (PR #542, stack 490), on Arda Sarıtaş's computer.
- **Goal:** Observations out, input in, the same for an agent in this process and in Python (srs.fr.9.51).
- **Result:** Done, awaiting review. `BridgedAgent` (`engine/playtest`) is a run's input source over any `AgentBridge`; `InProcessAgentBridge` and the gRPC client carry it; `aegis_ai_services.playtest_service` serves a Python function as the agent.
- **Files changed:** `engine/playtest/`, `engine/bridge/`, `proto/agent_bridge.proto`, `ai-services/`, their tests, docs named in DEC-316.1.
- **Verified (macOS, Apple Clang):** `headless` preset: `ctest` 1312/1312 (18 new). With `AEGIS_WITH_GRPC_BRIDGE` and warnings as errors: `bridge_grpc_tests` 3/3. `macos-debug`: `editor` and `player` build. pytest 17/17, Ruff. By hand: a 600-tick run played by a Python agent ended at the same position, to the last bit, as in process; a killed and a missing agent ended the run with Error and the tick.
- **Not verified:** Windows and Linux (CI).
- **Next:** US-9.10 (Inventory and map bounds are missing in the engine), US-9.19 (Stop during an exchange, finalizing the report), US-9.1.
- **Traps:** an unlocked entity's collider is reported as a sensor (srs.fr.12.8), but physics still blocks on it until US-12.3.
- **Records:** DEC-316.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens 3.66M (input 26, output 0.05M, cache write 0.18M, cache read 3.42M); measured (session_effort.py)

### HND-316.2 — US-9.18: GCC 13 Release build fixed
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.18-ci
- **Work:** #316 (US-9.18, PR #543) on `feat/us-9.18-agent-bridge`, in a cloud copy.
- **Goal:** Make CI on PR #543 pass.
- **Result:** `observeEntity()` reserves its colliders, which removes a false GCC 13 warning that stopped the Release build of the `bridge-benchmark` job. No change in behaviour.
- **Files changed:** `engine/playtest/src/agent_observation.cpp`, `history/problems/`.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1312/1312. Release with `AEGIS_WITH_GRPC_BRIDGE` and the bridge benchmarks: `ctest` 1316/1316, with the 3 `bridge_grpc_tests`. clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows (CI, once the PR targets `main`).
- **Next:** US-9.19 (#317), when Arda Sarıtaş says so. Its report and its Stopped outcome need US-7.2 (#275), which `dependencies.md` does not list.
- **Traps:** none
- **Records:** PRB-316.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-317.1 — US-9.19: agent failures and Stop during an exchange
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.19
- **Work:** #317 (US-9.19) on `feat/us-9.19-agent-connection-failures`, stacked on #543, in a cloud copy.
- **Goal:** A crashed, silent or wrong agent ends the run with Error; Stop never waits for the agent (srs.fr.9.52).
- **Result:** Done, awaiting review, except the report: there is none before US-7.2 (#275). `Application::requestStop()` ends a headless run as Stopped and cancels a pending exchange.
- **Files changed:** `engine/core` (`application`, `input_source`), `engine/bridge` (new `exchange_cancellation.hpp`, `exchange()` takes it), `engine/playtest`, `GroundedAgentBridge`, their tests, docs named in DEC-317.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1323/1323 (11 new; one test had to run again alone, see Traps). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1331/1331 (4 more new gRPC tests). pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. ThreadSanitizer: 3000 runs with Stop racing the start of a wait, clean. By hand with a real Python agent: killed, silent (error after 2.0 s) and unknown action end with Error at tick 30; Stop after 0.7 s of a silent agent ends at once as Stopped.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`).
- **Next:** US-7.2 (#275): the report must also be written for a run an agent failure ended.
- **Traps:** the Python service has one worker and does not notice a cancelled call, so a stuck agent function blocks the next run's exchanges until it returns. Two test suites cannot run at the same time on one computer: `SampleScriptsTest` uses a fixed folder in the temp directory.
- **Records:** DEC-317.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-308.1 — US-9.10: the agent sees the Inventory and the map bounds
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.10
- **Work:** #308 (US-9.10) on `feat/us-9.10-agent-observations`, stacked on #544, in a cloud copy.
- **Goal:** complete the agent's allowed inputs (srs.fr.9.41).
- **Result:** Done, awaiting review. New: the Inventory component (`FixedArray` field), optional Map Bounds in scene files, `findMapBounds()`, and both in the `Observation`, in process and over gRPC.
- **Files changed:** `engine/{core,ecs,scene,bridge,playtest}`, `proto/`, `editor` (demo Player, picker, Inspector, `SceneWorkspace` keeps the bounds), their tests, docs named in DEC-308.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1339/1339 (16 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1347/1347. The Editor with raylib builds. GCC 15.2 compiles every changed C++ file of the headless build. pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. By hand: a real Python agent got the items and the bounds, given and inferred, of a scene file.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); the Inspector's Inventory row was compiled, not looked at.
- **Next:** US-12.2 (#74) fills the Inventory in a run; US-9.1 uses `findMapBounds()` for the out-of-bounds check and the report.
- **Traps:** CI's Linux runner has GCC 15.2, which gives warnings GCC 13 does not. A conda-forge `gxx_linux-64=15.2` reproduces them.
- **Records:** DEC-308.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-299.1 — US-9.1: the Playtest Agent plays a scene
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.1
- **Work:** #299 (US-9.1) on `feat/us-9.1-playtest-agent`, stacked on #546, in a cloud copy.
- **Goal:** an agent that plays the game headless with two strategies, in several runs.
- **Result:** Done, awaiting review. New: `PlaytestAgent` (random exploration; objective-seeking with a path around walls to an Objective), `runPlaytestSession()`, and the command-line tool `aegis_playtest`.
- **Files changed:** `engine/playtest`, `sandbox/` (now also built without raylib), `tests/`, docs named in DEC-299.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1361/1361 (22 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1369/1369. The build with raylib on compiles. GCC 15.2 compiles the new C++ files. pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. By hand with `aegis_playtest`: the Objective behind a wall is reached, also from a start off the grid; a closed wall and a missing player behave as specified; the same seeds give the same output.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); a real game's scene, because there is none yet.
- **Next:** US-7.2 (#275) for the report, Stop on objective and input recordings; #74, then US-9.3 (#301) for keys and locked doors.
- **Traps:** without map bounds, a player that starts outside the box around the other colliders only explores (DEC-299.1). A gap exactly as wide as the player may be planned but not passed.
- **Records:** DEC-299.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-301.1 — US-9.3: the Playtest Agent fetches keys and opens doors
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.3
- **Work:** #301 (US-9.3) on `feat/us-9.3-agent-strategies`, stacked on #547, in a cloud copy. #301 and #74 are assigned to elifnur-ozcelik; Arda Sarıtaş asked for this work.
- **Goal:** the full target order of srs.fr.9.15.
- **Result:** Done, awaiting review. The agent goes to an Objective, else to a door it has the key of, else to a key that a door needs. New for that: the demo mechanics (srs.fr.12.2 to 12.7) as a project script, the sensor rule of unlocked entities (srs.fr.12.8) and `aegis_playtest --scripts`.
- **Files changed:** `engine/playtest`, `engine/physics-sync`, `sandbox/`, `tests/scripting/key-and-door-project/`, tests, docs named in DEC-301.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1375/1375 (14 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1383/1383. The build with raylib on compiles. GCC 15.2 compiles the changed C++ files. clang-format 19.1.7 and the check tools pass. With the sensor rule switched off, the two door tests fail. By hand with `aegis_playtest`: the agent reaches the Objective behind the locked door, and never does without the key.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); the new project was not opened in the Editor.
- **Next:** #74 for the demo game itself; #275 for the report and Stop on objective.
- **Traps:** without `--scripts` no game rules run, so an Objective is never reached.
- **Records:** DEC-301.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-275.1 — US-7.2: run limits, run numbers and the test report
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-7.2
- **Work:** #275 (US-7.2) on `feat/us-7.2-run-limits-and-report`, stacked on #548, in a cloud copy. #275 is assigned to Işık Dönger; Arda Sarıtaş asked for this work. No branch or open PR existed for it.
- **Goal:** what the agent's sessions need from US-7.2.
- **Result:** Partly done, awaiting review. New: `engine/headless` (`HeadlessRun`: Stop on objective, Stop on failure for logged errors, stop from any thread, progress, run numbers, `Runs/run-<n>.json`), `PlaytestSession` with a session outcome, `aegis_playtest --runs-folder`.
- **Files changed:** `engine/core` (`Application`), `engine/headless`, `engine/playtest`, `sandbox/`, tests, docs named in DEC-275.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1396/1396 (21 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1404/1404. The build with raylib on compiles. GCC 15.2 compiles the changed C++ files. clang-format 19.1.7 and the check tools pass. By hand: two runs of the key-and-door scene leave numbered reports and recordings.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); two processes that use one Runs folder at once.
- **Next:** US-9.2 fills `bugs` and `checkedBugClasses`; the Editor shows the progress; Play mode sessions take their numbers with `allocateRunNumber()`.
- **Traps:** Stop on failure sees only errors logged through the run's `RunLog`: give it to the World and the physics too.
- **Records:** DEC-275.1.
- **Effort:** agent 0.5 h; total 0.5 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-304.1 — US-9.6, 9.7, 9.9, 9.13, 9.15 to 9.17: the agent's remaining rules
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.6
- **Work:** #304, #313, #314, #315 and parts of #305, #307, #311 on `feat/us-9.7-agent-start-and-session-report`, stacked on #549, in a cloud copy.
- **Goal:** close the gaps between these stories' text and what US-9.1, 9.3 and 7.2 built.
- **Result:** Done for #304, #313, #314 and #315, awaiting review. Fixed: a path blocked farther on is planned again at once; an Objective that is also a locked Unlockable blocks and is no door to open. New: report `notes`, `sessionStartProblem()`, `sessionIncompleteText()`.
- **Files changed:** `engine/playtest`, `engine/headless`, `sandbox/`, tests, docs named in DEC-304.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1404/1404 (8 new; the two for the wrong rules failed before the fix). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1412/1412. The build with raylib on compiles. GCC 15.2 compiles the changed C++ files. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`).
- **Next:** #305 needs the dialogs of US-29.1 and 31.2; #307 needs the findings of US-9.12; #311 needs the bug checks of US-9.2.
- **Traps:** `PlaytestGame::mapBounds()` returns `RunMapBounds`, so that the report can say they were inferred.
- **Records:** DEC-304.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-302.1 — US-9.4: missing collider and out of bounds checks
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.4
- **Work:** #302 (US-9.4) and the part of #300 (US-9.2, elifnur-ozcelik) it needs, on `feat/us-9.4-bug-class-rules`, stacked on #550, in a cloud copy.
- **Goal:** the bug class rules, working in headless runs.
- **Result:** Done, awaiting review. New: `BugDetector` in `engine/headless`; the run report lists the bugs and the classes looked for; Stop on failure stops at a new bug; `aegis_playtest` prints bugs.
- **Files changed:** `engine/headless`, `engine/playtest`, `sandbox/`, tests, docs named in DEC-302.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1412/1412 (8 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1420/1420. The build with raylib on compiles. GCC 15.2 compiles the changed C++ files. clang-format 19.1.7 and the check tools pass. By hand: `aegis_playtest` reports both bugs in a broken copy of a test scene and none in the key-and-door scene.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); the speed of the checks in large scenes.
- **Next:** #300: unlock without item, objective not reached, grouping, expected findings.
- **Traps:** the checks need the standard component types in the World's registry.
- **Records:** DEC-302.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-569.1 — Enforce recorded event handler writes at compile time with `EventContext`
- **Date:** 2026-12-29
- **Agent:** antigravity/gemini/569
- **Work:** PR #569 (`no-issue`) on `fix/569-event-context-handlers`, stacked on #551 (`feat/us-9.4-bug-class-rules`), in a cloud copy, requested by Işık Dönger during review of #488.
- **Goal:** prevent event handlers from silently bypassing telemetry (`srs.fr.8.19`) via mutable `ctx.get<T>()`/`tryGet<T>()`/`single<T>()`/`each<T>()`/`query<T>()` references, and raise the agent boot file budget to 100 KB.
- **Result:** Done, awaiting review. Added `engine::EventContext` (one-way wrapper over `SystemContext&` allowing only `const` component reads and `set()`), updated `EventHandler`, `SystemContext::subscribe`, `SystemScheduler::deliver`, all 11 handler test/script files (converting 5 unrecorded `ctx.get<T>()` handler writes to `ctx.set()`), fixed misplaced `World::set()` in `ecs-api-design.md`, and raised `tools/check_boot.py` budget to 100 KB.
- **Files changed:** `engine/ecs/{include/engine/ecs/{event_bus,system,system_context}.hpp,src/system_scheduler.cpp}`, `tests/scripting/{events.cpp,key-and-door-project/Scripts/DemoMechanics.{h,cpp}}`, `tests/unit/{ecs/{event_bus,event_limit,system_access}_test.cpp,physics-sync/{gameplay_physics,motion_timing,physics_sync_out}_test.cpp,telemetry/{cause_records,recorder,tick_boundary}_test.cpp}`, `tools/check_boot.py`, `docs/agents/README.md`, `docs/design/{ecs-api-design,ecs-event-bus-design,project-scripts,telemetry-and-events}.md`, `docs/history/{decision-log,decision-index}.md`, `docs/agents/state/handoff-log.md`.
- **Verified (Linux, GCC 13.3):** `headless` preset builds clean and `ctest --preset headless` passes 1413/1413 (1 new compile-time concept test `EventContext.AllowsOnlyConstReadsAndSetAtCompileTime`). `clang-format 19.1.7 --dry-run -Werror`, `check_md_links.py`, `check_requirements.py`, `renumber_requirements.py --check`, `apply_requirement_changes.py --check`, `check_boot.py`, `check_ids.py`, `check_includes.py`, and `tools/tests` (37/37) all pass.
- **Not verified:** Windows, macOS, raylib/Editor build, and gRPC bridge build (left to CI once retargeted to `main`).
- **Next:** Merge after `#551` (and the rest of the stack) lands on `main`, and verify the other 5 side-leaves of the stack do not add new `SystemContext&` event handlers.
- **Traps:** `tests/scripting/events.cpp` and `tests/unit/telemetry/tick_boundary_test.cpp` both had handler writes through `ctx.get<T>()` that were silently omitted from telemetry; converting `LastPhase::onPing` changed `recordsOf(1)` from `"EWLLS"` to `"EWWLLS"`.
- **Records:** DEC-569.1, DEC-569.2.
- **Effort:** agent 0.5 h; total 0.5 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from session timestamps.

