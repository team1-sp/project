# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-248.1 — US-3.9: exact mass data, also for shapes too small to have a mass
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #248 (US-3.9) on `feat/us-3.9-mass-data`, stacked on US-3.8, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.46: a dynamic body has the RigidBody mass, with the centre and inertia of its shapes.
- **Result:** Done, awaiting review. The mass override was already built in US-3.1. New: when the shapes give no mass, the inertia is that of a solid box around the colliders, and shapes too small for Box2D no longer reach its assertion.
- **Files changed:** `engine/physics-box2d`, tests, docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1133/1133 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.13.
- **Traps:** Box2D v3.1.1 asserts (Debug) on a polygon area below `FLT_EPSILON`; `densityOf()` gives such shapes density 0. A fixed-rotation body keeps inertia 0 whatever its shapes.
- **Records:** HND-248.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:56 to 19:59 UTC.

### HND-252.1 — US-3.13: one collision event per entity pair with several colliders
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #252 (US-3.13) on `feat/us-3.13-entity-pair-events`, stacked on US-3.9, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.53, 3.54: collision events stand for entity pairs, however many colliders touch.
- **Result:** Done, awaiting review. The touching sets and collider identifiers were already built in US-3.3 and US-3.4; this adds the tests for the cases that had none.
- **Files changed:** tests (collision_pairs_test), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1137/1137 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.15 (recreated shapes), then US-3.19 (stale notifications).
- **Traps:** none.
- **Records:** HND-252.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T19:59 to 20:00 UTC.

### HND-254.1 — US-3.15: recreated and refiltered shapes repeat no collision event
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #254 (US-3.15) on `feat/us-3.15-raw-physics-notifications`, stacked on US-3.13, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.56: Box2D's notifications only update the touching sets, so a recreated collider repeats no event.
- **Result:** Done, awaiting review. The rule was already built in US-3.3 and US-3.4; this adds the tests for recreated and refiltered shapes.
- **Files changed:** tests (collision_pairs_test), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1140/1140 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.19 (stale notifications).
- **Traps:** a pair whose only touching shape is recreated in one synchronization-in publishes nothing, because the adapter compares with the last published state (US-3.4).
- **Records:** HND-254.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:00 to 20:01 UTC.

### HND-258.1 — US-3.19: touching sets that never drift
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #258 (US-3.19) on `feat/us-3.19-touching-sets`, stacked on US-3.15, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.3.62: a stale Box2D notification can never repeat or lose a collision event.
- **Result:** Done, awaiting review. The rule was already built in US-3.3; this adds the tests that would catch a drift.
- **Files changed:** tests (collision_pairs_test), docs.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1142/1142 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-3.6 (enabled state and component dependencies).
- **Traps:** the random test counts a second Begin as right only after the adapter itself removed a pair of those entities.
- **Records:** HND-258.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:01 to 20:01 UTC.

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

### HND-564.1 — Requirement change: rule-breaking as a third agent strategy
- **Date:** 2026-12-25
- **Agent:** claude-code/opus-5.6, for Arda Sarıtaş
- **Work:** PR #564 (no issue), branch `docs/564-rule-breaking-strategy`, in a cloud copy
- **Goal:** draft the requirement change that a preliminary strategy comparison suggests.
- **Result:** Done, awaiting review. `docs/requirements/changes/564.md` adds one story (5 points, no milestone) with RC-564.1 to RC-564.7 and rewords srs.fr.9.2 and 9.32.
- **Files changed:** the change file, decision log and index, handoff log; one sentence cut from `current-status.md` (its Health table says the same) for the boot budget.
- **Verified:** `apply_requirement_changes.py --check`, `check_requirements.py`, `check_ids.py`, `check_md_links.py`, `check_boot.py`; the change also applies cleanly in a throwaway copy.
- **Not verified:** no product code was written. RC-564.6, RC-564.7 and map bounds of several rectangles were not part of the experiment.
- **Next:** 1. The team reviews the strategy, its points and its milestone. 2. When the change is applied, add the story's "blocked by" row (US-9.3, US-9.7, US-9.16) to `requirements/dependencies.md`. 3. Build it after the playtest PRs #543 to #551 merge.
- **Traps:** the experiment (branch `claude/project-thread-bc743n`, `experiments/playtest-strategies/`) is built on PR #551, not on `main`.
- **Records:** DEC-564.1, HND-564.1.
- **Effort:** not measured (no transcript in the cloud copy).
