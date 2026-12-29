# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-246.1 — US-3.7: world-scale colliders, reparenting that keeps the place, degrees in the Inspector
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #246 (US-3.7) on `feat/us-3.7-transforms-and-coordinates`, stacked on US-3.5, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.37 to 3.41: one rule for local and world coordinates.
- **Result:** Done, awaiting review. Colliders follow the entity's world scale, `World::reparent()` keeps the world transform (Hierarchy drops and `commands().setParent()` use it), and the Inspector shows rotations in degrees. srs.fr.3.37 and 3.39 were already built.
- **Files changed:** `engine/ecs` (world, transform, command_buffer), `engine/physics-sync`, `editor` (hierarchy_panel, field_editing, inspector), tests, docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1125/1125 (11 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.8 adds the 0.001 scale limit, the refused reparent and the approximate-shape warning.
- **Traps:** `World::setParent()` still leaves the Position alone, because loading and copying need that; gameplay and Editor moves use `reparent()`.
- **Records:** HND-246.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:46 to 19:51 UTC.

### HND-247.1 — US-3.8: scale limit, refused reparents and the approximate-shape badge
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #247 (US-3.8) on `feat/us-3.8-transform-limits`, stacked on US-3.7, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.42 to 3.45: the transform model's limits are stated and enforced.
- **Result:** Done, awaiting review. Scale fields refuse values closer to 0 than 0.001, a reparent that would need one is refused (toast in the Editor, logged error at runtime), and an entity whose world shape is approximated has a warning badge in the Hierarchy and the Inspector.
- **Files changed:** `engine/ecs` (transform, world_transform, world, command_buffer), `editor` (hierarchy_panel, inspector, field_editing, transform_gizmo, main_window_view), tests, docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1130/1130 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.9.
- **Traps:** system code can still write a scale of 0 into Position, because components are plain data; only the Inspector, the gizmos and reparenting enforce the limit.
- **Records:** HND-247.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:51 to 19:56 UTC.

### HND-24.1 — RL-based automated game-testing literature review and AI-bridge context (PB-062)
- **Date:** 2026-11-04, updated 2026-11-22
- **Agent:** codex/gpt-5/pb062 (review); claude, PR #25 thread (merges with main and section 6)
- **Work:** #24 (PB-062), PR #25
- **Goal:** Summarize the three required RL game-testing papers, review modl.ai and comparable tools, and derive implications for Aegis. Then answer Işık Dönger's review: how context from the AI-bridge layer improves autonomous testing.
- **Result:** Ready for review. `research/rl-testing-lit.md` covers Bergdahl et al. (2020), Gordillo et al. (2021) and Zheng et al. (2019/Wuji); compares five tools; maps agent/oracle approaches to the four bug classes; proposes a goal-seeking plus curiosity PPO kernel with scripted/random baselines and deterministic oracles. New section 6 defines six bridge context tiers (C0 opaque observation to C5 snapshot/seed control), maps each to testing uses with literature evidence ([9]-[17]), lists `[PROPOSED]` bridge-contract additions (schema handshake, action mask, event stream, episode control, graph query) and a context-ablation experiment.
- **Merge note:** `main` was merged in several times. This entry was HND-015, then HND-032; `main` used those numbers, so it now carries the issue number (DEC-148.1). The task board it also updated is retired (DEC-149.1).
- **Files changed:** `docs/research/rl-testing-lit.md` (new), `docs/README.md`, `docs/agents/state/handoff-log.md`.
- **Verified:** `python3 tools/check_md_links.py docs` reports 0 broken links; `tools/check_ids.py` passes. Section 6 citations were checked against publisher/arXiv listings on 2026-11-22.
- **Not verified:** Vendor claims were not tested hands-on. No proposal was implemented or benchmarked. [12]-[14] are recent preprints or single-team results.
- **Next:** Team reviews; any `[PROPOSED]` bridge-contract change needs its own decision entry. The demo game (Q-016) must be chosen before scenario-specific bounds, goals or rewards can be fixed.
- **Traps:** RL exploration does not itself prove a bug; logical rules need explicit oracles. Failure to reach a goal is evidence, not proof of unreachability. LLMs explain candidates; they are not oracles.
- **Effort:** agent 1.3 h; total 1.3 h; human not separable; tokens not available; estimated from commit times (2026-11-04 19:29 to 19:56 and 2026-11-22 14:41 to 15:33 UTC), so both figures are the whole span

### HND-24.2 — SpannerCG and graph-context research for the Semantic Graph (PR #25)
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6, for Işık Dönger, in a cloud copy
- **Work:** #24 (PB-062), PR #25
- **Goal:** add the SpannerCG research to PR #25 as another research note (asked by Işık Dönger, 2026-12-23).
- **Result:** Done, awaiting review. `research/code-graph-context.md` says what SpannerCG is, reviews related research (Talk like a Graph, GraphToken, CodexGraph, LocAgent, KLPEG), compares it with EP-10 and lists what it means for Aegis. Findings only: no decision, requirement or code changed. Also merged `main` (conflicts only in state files: `main`'s `current-status.md` kept, retired `task-board.md` removed, this PR's handoff entry renumbered).
- **Files changed:** `docs/research/code-graph-context.md` (new), `docs/research/rl-testing-lit.md` (change table), `docs/README.md`, this log.
- **Verified:** the package README and the cited parts of [3] and [4] were read directly; Google's post through an extracted summary with quotes; [5] to [7] from their abstracts. `check_md_links.py`, `check_ids.py`, `check_boot.py`, `check_requirements.py` pass.
- **Not verified:** Google's savings claims (no method published); SpannerCG was not installed. No build or unit tests: only Markdown differs from `main`.
- **Next:** 1. Review and merge PR #25. 2. After the merge the temporary `pb-` branch pattern can go.
- **Traps:** the percentages in [3] come from 2023 models and small synthetic graphs; do not quote them as results for Aegis.
- **Records:** HND-24.1 (renumbered), HND-24.2.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (session_effort.py finds no transcript in the cloud copy); estimated from thread timestamps 00:50 to 01:00 UTC, research answer included

### HND-24.3 — Newer evidence and a check against the playtest requirements (PB-062)
- **Date:** 2026-12-25
- **Agent:** claude-code/opus-5.6, for Arda Sarıtaş, in a cloud copy
- **Work:** #24 (PB-062), PR #25
- **Goal:** complete the literature research, including how AI-bridge context helps testing.
- **Result:** Done, awaiting review. `research/rl-testing-lit.md` section 7 adds nine sources (2020 to 2026), compares the two required strategies with the four bug classes, updates the bridge tiers and proposes an order of work. Three earlier statements were corrected ([11], [12], [14]).
- **Main finding:** `unlock-without-item` and `out-of-bounds` are found almost only by chance, because the objective-seeking rules avoid both cases. Rule-breaking goals on the existing planner would close this without RL.
- **Files changed:** `docs/research/rl-testing-lit.md`, `docs/research/code-graph-context.md` (audience line), this log.
- **Verified:** most sources read in full text or in the cited parts (list in section 7.5); the strategy rules read in the requirements and in the code of #543 to #551. `check_md_links.py`, `check_ids.py`, `check_boot.py`, `check_requirements.py` pass.
- **Not verified:** the gaps were derived from the rules, not measured in runs. The full text of Wuji [3] was not re-read. No build or tests: only Markdown changed.
- **Next:** 1. Işık reviews. 2. The team decides whether RL is a deliverable, an experiment or dropped (section 7.4). 3. If wanted, a requirement change for the rule-breaking goals.
- **Traps:** section 7.3 describes unmerged pull requests.
- **Records:** HND-24.3. The RL question is in the PR body, not in `open-questions.md`, because the boot files are at their size limit.
- **Effort:** not measured (session_effort.py finds no transcript for this folder)

### HND-24.4 — Corrections from a second research pass (PB-062)
- **Date:** 2026-12-25
- **Agent:** claude-code/opus-5.6, for Arda Sarıtaş, in a cloud copy
- **Work:** #24 (PB-062), PR #25
- **Goal:** check eight corrections from an independent second pass and apply those that hold.
- **Result:** Done, awaiting review. All eight are applied, one of them narrower than proposed: in [25] the invincible player is stated for the full-game runs, not for the bug-finding runs. The order of work in section 7.4 stays; the reason to wait with RL is now cost and game size, not "random play beats RL".
- **Files changed:** `docs/research/rl-testing-lit.md`, this log.
- **Verified:** each point against the paper's text, tables or figures. `check_md_links.py`, `check_ids.py`, `check_boot.py` pass.
- **Not verified:** values marked "read from Fig." are estimates from a graph. No build or tests: only Markdown changed.
- **Next:** 1. Işık reviews. 2. The team decides whether RL is a deliverable, an experiment or dropped.
- **Traps:** the first version of section 7 stated [18] more strongly than the paper allows; use the current text.
- **Records:** HND-24.4.
- **Effort:** not measured (session_effort.py finds no transcript for this folder)
