# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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
