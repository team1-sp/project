# Decision Log

**Append-only. This log is the single source of truth.** Every architectural, technological, scope or process decision, with rationale, so nobody has to re-argue it. Where any other document (including the course documents under `senior-project/docs/`) disagrees with an `Accepted` entry here, this log wins and the other document must be updated (project docs) or flagged for humans (course docs). Template: [../agents/templates/decision-entry.md](../agents/templates/decision-entry.md). Procedure: [../agents/playbooks/record-decision.md](../agents/playbooks/record-decision.md).

Statuses: `Proposed` (a question is open in the conversation and nobody has answered it yet; binds nobody) · `Accepted` (binding) · `Rejected` · `Superseded by DEC-###`.
**Humans decide; agents consult.** An entry is `Accepted` only because a human decided it (see `Decided by`). A human approves a decision in one of two places (DEC-052): in the conversation, or in the review of the pull request that adds the entry. An entry added in a pull request is written `Accepted` from the start: the reviewer treats it as proposed, and it binds only once a human merges the PR. On `main`, `Accepted` therefore always means a human approved it, in the conversation or in the review. Writing it `Accepted` saves the extra commit that would otherwise flip `Proposed` to `Accepted` after approval; it does not let an agent decide anything. To reverse a decision, add a new entry that supersedes it.

## Index

The one-line index of every entry is [decision-index.md](decision-index.md). Agents read the index at boot and open an entry here only by its id, when they need to trace a decision back. A new entry adds its index row there in the same PR (`tools/check_ids.py`).


---

### DEC-001 — Three-layer architecture with one-way dependencies
- **Date:** 2026-10-12 (extracted from Senior Project Guide; confirm — Q-004)
- **Status:** Accepted
- **Proposed by:** team (guide) — recorded by claude-code/sonnet-5.5/012r
- **Context:** The product's value is that the engine exposes its internals to AI. Needs separation so each part is testable alone.
- **Options considered:** (1) monolith with AI bolted on; (2) three layers Engine / Semantic Architecture / AI Assistant.
- **Decision:** Three layers, lowest to highest: Engine (physics, ECS, rendering, UI) → Semantic Architecture (data, graph, relationships) → AI Assistant (architecture reader, LLM model, user assistant). A layer depends only on the layer(s) below it.
- **Rationale:** AI-native design; engine remains usable without AI; AI layer replaceable.
- **Consequences:** Engine emits data/events/telemetry but never imports semantic/AI code (rule R-1). AI Assistant is read-only toward the engine (ip.fr.11.6).
- **Revisit when:** a requirement forces upward calls from the engine.

### DEC-002 — ECS is the central data hub; gameplay decisions live in gameplay systems
- **Date:** 2026-10-12 (extracted)
- **Status:** Accepted
- **Context:** Physics, rendering and gameplay all need the same game objects.
- **Decision:** Data-oriented ECS: entities are IDs, components are pure data, systems hold logic, a World owns them, queries select entities. Physics and rendering do not communicate directly — only via ECS components and events. Whether a door opens is a gameplay-system decision, not a physics decision (ip.fr.6.6).
- **Rationale:** Enables headless mode, telemetry, and a clean semantic graph (entity *has* component, system *reads/writes* component).
- **Consequences:** Rules R-2, R-7, R-8. Systems must declare reads/writes (feeds ip.fr.10.2).

### DEC-003 — Physics is accessed only through a Physics Adapter
- **Date:** 2026-10-12 (extracted)
- **Status:** Accepted
- **Context:** Box2D (2D, C/C++) and BEPUphysics (3D, C#) are candidates; library not chosen.
- **Decision:** A Physics Adapter exposes `CreateBody, DestroyBody, SetBodyPosition, SetLinearVelocity, ApplyForce, ApplyImpulse, Raycast, Step, GetCollisionEvents` (ip.fr.3.1), maintains the entity↔body mapping (ip.fr.3.4), writes positions back to `PositionComponent` after each step (ip.fr.3.5) and translates collisions to `CollisionEvent` (ip.fr.3.6).
- **Rationale:** Swappable library; protects the 2D→3D path.
- **Consequences:** Rule R-3. No library types outside the adapter.

### DEC-004 — Fixed physics timestep 1/60 s and fixed frame order
- **Date:** 2026-10-12 (extracted; ip.fr.1.1, ip.fr.1.2)
- **Status:** Accepted
- **Decision:** Per frame: input → gameplay input processing → physics synchronisation → physics step (fixed 1/60 s) → collision event processing → gameplay rules → telemetry → rendering → present. Rendering FPS is independent.
- **Rationale:** Determinism, reproducible tests (ip.fr.7.3).
- **Consequences:** Rules R-5, R-9. Changing the order requires a new decision.

### DEC-005 — Headless mode is a core requirement
- **Date:** 2026-10-12 (extracted; ip.fr.1.4, ip.fr.7.*)
- **Status:** Accepted
- **Decision:** The full simulation (input, ECS, physics, gameplay, telemetry) runs without window or rendering calls, accepts an agent's input stream, and yields the same results as normal mode for identical inputs.
- **Rationale:** Automated playtesting, bug detection, telemetry for the semantic graph. Listed as core, not optional, in the guide.
- **Consequences:** Rule R-6; tests run headless.

### DEC-006 — MVP is 2D; architecture must not block 3D
- **Date:** 2026-10-12 (extracted)
- **Status:** Superseded by DEC-016 (clarified: 2D only, 3D future)
- **Decision:** Build a working 2D prototype first. Do not invest in 3D or advanced rendering until it works. Keep abstractions (adapter, render layer) so 3D is possible later.
- **Consequences:** Rule S-6. Technology comparisons use "3D expansion potential" as one criterion among others, not as the driver.

### DEC-007 — Graphics framework is accessed through an abstraction
- **Date:** 2026-10-12 (extracted from guide §6.6)
- **Status:** Accepted
- **Decision:** The engine is not directly coupled to a specific graphics framework (MonoGame / raylib / SFML / OpenGL); only the rendering layer touches it.
- **Consequences:** Rule R-4.

### DEC-008 — Telemetry is recorded every frame inside the loop
- **Date:** 2026-10-12 (extracted; ip.fr.8.*)
- **Status:** Accepted
- **Decision:** Per frame: frame number, position/velocity of entities, collision/door/key/goal events with frame numbers, frame time and physics step time; exportable in a documented machine-readable format; switchable by configuration; ≤ 10% overhead (ip.nfr.1.3).
- **Consequences:** `design/telemetry-and-events.md` defines the schema.

### DEC-009 — Adopt this docs structure and agent protocol
- **Date:** 2026-10-12
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager), who requested the docs system on 2026-10-12
- **Context:** Several humans and several AI models/tools will work on the project and need shared memory.
- **Decision:** Use `project/docs/` as described in its README, with append-only `history/` logs and the `agents/` coordination folder. (Authority rules refined by DEC-017.)
- **Consequences:** All agents follow `agents/AGENT-PROTOCOL.md`.

### DEC-010 — MCP is an optional later interoperability layer, not the first integration
- **Date:** 2026-10-12
- **Status:** Proposed (from earlier research conversation; not yet team-approved)
- **Context:** MCP could expose project tools to external AI clients. The core assistant must be proven first.
- **Decision (proposed):** Build order: local script → retrieval/graph queries → structured checks → engine↔AI integration → optional MCP server.
- **Rationale:** Avoid spending time on protocol plumbing before the core works.
- **Revisit when:** Phase 12 (AI Assistant Layer) starts.
- **Amendments:** 2026-10-15 — Işık Dönger: too early to decide; stays Proposed, agents must not raise it until a human does.

### DEC-011 — AI orchestration in Python; engine-facing contract via gRPC/protobuf
- **Date:** 2026-10-12
- **Status:** Superseded by DEC-038 (engine-facing protocol) and DEC-039 (Python for `ai-services`)
- **Context:** The guide says the assistant "may use an LLM via gRPC to a Python AI service" (ip.fr.11.8).
- **Decision (proposed):** Keep model orchestration/experiments in Python; define a strongly-typed protobuf contract between engine-side exporter and AI service. The engine side is C++ (DEC-013); the AI service language is still open.
- **Consequences:** Privacy rule ip.nfr.2.1 (no source/telemetry leaves the machine unless enabled).
- **Amendments:** 2026-10-15 — Işık Dönger: too early to decide; stays Proposed, agents must not raise it until a human does. 2026-11-04 — DEC-039 accepts Python 3.12 for `ai-services`; only the proposed gRPC/protobuf engine-facing contract remains open and deferred. 2026-11-04 — PB-065 benchmarked the options; DEC-038 (Proposed) and ADR-002 recommend gRPC/protobuf behind `AgentBridge`. This entry stays Proposed until a human decides DEC-038. 2026-11-04 — Işık Dönger accepted DEC-038, so both parts of this proposal are now decided and this entry is superseded.

### DEC-012 — Graphics framework selection is decided by the shader benchmark
- **Date:** 2026-10-12 (extracted from Initial Plan §4.2 and `shader-test/test-guideline.md`)
- **Status:** Superseded by DEC-015 (the framework was chosen: Raylib)
- **Decision:** The same scene is rendered with OpenGL, Raylib and SFML; the choice uses the benchmark criteria (visual fidelity, shader integration, code complexity, FPS, engine fit). Established as a decision criterion with the advisor.
- **Consequences:** TASK-001 blocks TASK-002. See `testing/benchmark-protocol.md`.

---

### DEC-013 — Programming language is C++
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager), on behalf of the team `[confirm the whole team agrees]`  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "Tech stack is decided. It's C++, Box2D, Raylib, 2d only with 3d expandibility in the future."
- **Context:** Options were C++ and C# (.NET) (guide §6.1; Q-001). The shader benchmark and Initial Plan §3 already framed the work as systems-level C++.
- **Options considered:** C++ (performance, control, native fit with Box2D and Raylib; manual memory management) vs C# (easier, GC; needs bindings for Box2D). C++ chosen.
- **Decision:** The engine is written in C++.
- **Rationale:** `[rationale not given beyond the decision — ask if needed]`. Natural fit with Box2D and Raylib (both native), avoids bindings.
- **Consequences:** C++ coding standards apply (C# sections removed); GC-related pitfalls obsolete; ownership/lifetime rules matter (entities are IDs, not pointers). Exact C++ standard, compilers, platforms and build system still open (Q-007, Q-009).
- **Docs updated:** `architecture/tech-stack.md`, `guidelines/coding-standards.md`, `guidelines/repository-structure.md`, `troubleshooting/common-errors.md`, `troubleshooting/environment-setup.md`, `agents/rules.md`, `agents/model-compatibility.md`, `agents/state/*`, `design/*`, `testing/*`, `README.md`.
- **Course documents affected (for humans):** Initial Plan "Required Software" and any text saying "C++ or C#".
- **Supersedes / Related:** answers Q-001; unblocks TASK-003.
- **Amendments:** 2026-10-13 — C++ standard and platforms: proposed only, see DEC-019. 2026-10-13 — Işık Dönger confirmed the team agrees on C++.

### DEC-014 — Physics library is Box2D (behind the Physics Adapter)
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager) `[confirm team]`  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** see DEC-013.
- **Context:** Box2D vs BEPUphysics (guide §6.2). With C++ and 2D-only scope, Box2D fits.
- **Decision:** Use Box2D. It is still accessed only through the Physics Adapter (DEC-003, R-3); Box2D types never leave the adapter implementation.
- **Rationale:** `[not given — ask if needed]`. 2D-focused, native C/C++, static/kinematic/dynamic bodies, raycast, joints, independent of rendering.
- **Consequences:** BEPUphysics no longer a candidate. **Open:** which Box2D major version (v2.4.x C++ API vs v3.x C API) — it changes adapter code and lifetime/handle handling (Q-008). The adapter keeps the swap-ability path to a 3D library later.
- **Docs updated:** as DEC-013 (notably `design/physics-adapter-design.md`).
- **Course documents affected (for humans):** Initial Plan text listing Box2D/BEPUphysics alternatives.
- **Related:** DEC-003, DEC-016, TASK-003, Q-008.
- **Amendments:** 2026-10-13 — version pinned: see DEC-020 (v3.1.1).
- **Amendments:** 2026-10-13 — Işık Dönger confirmed the team agrees (C++, Box2D and 2D-only).

### DEC-015 — Graphics framework is Raylib (behind the rendering abstraction)
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** the whole team, reported by Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** see DEC-013; team agreement confirmed 2026-10-13 ("The whole team agreed on raylib").
- **Context:** DEC-012 selected the framework via the OpenGL / Raylib / SFML shader benchmark.
- **Decision:** Use Raylib. Only the rendering layer touches it (DEC-007, R-4).
- **Rationale:** best compromise of ease of use and functionality; the benchmark showed no notable differences, so code complexity and ease of use decided (see Amendments).
- **Consequences:** Benchmark no longer decides anything; keep results as evidence. Raylib needs a window/GL context for texture loading and drawing, so **headless mode must never initialise Raylib** and simulation must use asset *IDs*, not loaded textures (see `testing/headless-testing.md`). PRB-001 (wrap mode) remains relevant.
- **Docs updated:** as DEC-013 (notably `testing/benchmark-protocol.md`, `architecture/engine-layer.md`).
- **Course documents affected (for humans):** Initial Plan text mentioning "Raylib or MonoGame".
- **Supersedes / Related:** DEC-012, DEC-007; TASK-001, TASK-002.
- **Amendments:** 2026-10-13 — rationale given by Işık Dönger: the whole team agreed on Raylib because it offered the best compromise of ease of use and functionality. The shader benchmark finished with no notable difference between frameworks (as expected), so the team decided on code complexity and ease of use instead. Version: see DEC-021.

### DEC-016 — Product scope is 2D only; 3D is future work, architecture keeps it possible
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager) `[confirm team]`  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** see DEC-013 ("2d only with 3d expandibility in the future").
- **Decision:** Everything built is 2D. No 3D features are implemented. The architecture (Physics Adapter, rendering abstraction, ECS) must not make a later 3D extension impossible; this is a design constraint, not work.
- **Consequences:** Rule S-6 now means: no 3D work, not even "basic 3D cube" experiments, unless a human decides otherwise. Stretch items "3D" are removed from the plan; 3D is documented as future work.
- **Docs updated:** as DEC-013 (notably `agents/rules.md`, `process/roadmap.md`).
- **Course documents affected (for humans):** Initial Plan text implying 2D/3D engine ("modular, data-driven 2D/3D").
- **Supersedes / Related:** DEC-006.
- **Amendments:** 2026-10-13 — Işık Dönger confirmed the team agrees (C++, Box2D and 2D-only).

### DEC-017 — Decision authority: humans decide, agents consult; decision log is the single truth; course docs are not authoritative
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** all uncertainty must be clearly stated to the human; the decision made after that conversation is "the one-truth"; everything else must be updated to the new decision; same when disagreeing with a decision; course documents (initial plan) "do not hold the absolute truths"; decisions made by the human, consulted with the agent, "need to be accepted and logged as the truth".
- **Decision:** (1) Agents never resolve a material uncertainty themselves; they surface it to the human with options. (2) The human's decision is logged `Accepted` and becomes the truth. (3) All project documents are updated to match (propagation). (4) Agents disagreeing with a decision say so; the old decision binds until the human changes it. (5) `senior-project/docs/` course documents are not authoritative and are not edited by agents; conflicts are listed for humans.
- **Consequences:** `AGENT-PROTOCOL.md` rewritten (Truth Rule, Raising uncertainty, Disagreeing); new playbook `record-decision.md`; rules P-3/P-4/S-3 revised; decision template gains fields; requirements `ip.*` are a reference snapshot.
- **Docs updated:** `agents/AGENT-PROTOCOL.md`, `agents/rules.md`, `agents/README.md`, `agents/communication-protocol.md`, `agents/model-compatibility.md`, `agents/playbooks/*`, `agents/templates/decision-entry.md`, `guidelines/documentation-rules.md`, `process/development-process.md`, `README.md`, `history/decision-log.md`.
- **Related:** DEC-009.

---

### DEC-018 — The ECS is custom-built
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "Custom ECS so we can make sure components are more llm instuctive with our semantics layer."
- **Context:** Q-012 / TASK-004. Options were a custom ECS or an existing C++ library (e.g. EnTT).
- **Options considered:** (A) custom — full control over component metadata and introspection; more work. (B) library — faster to start; must be wrapped to expose semantics. A chosen.
- **Decision:** Build our own ECS (entities as IDs, plain-data components, systems, World, queries). Components must be designed so the semantic layer can give an LLM clear, structured meaning about them ("LLM-instructive").
- **Rationale:** the semantic layer and AI assistant are the product's unique value; owning the ECS lets components carry the semantics the LLM needs.
- **Consequences:** `design/ecs-design.md` introspection is a requirement of the ECS itself (declared reads/writes, component and field descriptions). What "LLM-instructive" concretely means (field descriptions? units? ownership? human-readable names?) is **not yet decided** → Q-013. Custom ECS is also work to schedule (phase 3).
- **Docs updated:** `design/ecs-design.md`, `architecture/tech-stack.md`, `architecture/semantic-layer.md`, `agents/state/*`, `agents/rules.md`, `process/roadmap.md`.
- **Course documents affected (for humans):** none known (Initial Plan describes a custom ECS; check any mention of EnTT/Unity ECS).
- **Related:** DEC-002, Q-012, Q-013, TASK-004, TASK-010.

### DEC-019 — C++20; development on Windows and macOS; engine app and games target Windows only (for now)
- **Date:** 2026-10-13
- **Status:** Accepted (2026-10-15, see Amendments)
- **Decided by:** Işık Dönger (Project Manager) on 2026-10-15; first proposed 2026-10-13  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "C++20, Development will be done on Windows and MacOS but engine app and games are for now only Windows targeted , Raylib v6.0, still open" — clarified later: "still open" covers the whole answer; these are propositions, not decisions.
- **Decision:** Language standard is C++20. (The platform statements in this entry were decided separately in DEC-029.)
- **Consequences:** Code must not require anything newer than C++20, and every compiler used on a supported platform (DEC-030) must support C++20. Platform questions are answered in DEC-029 and DEC-030.
- **Docs updated:** `guidelines/coding-standards.md`, `troubleshooting/environment-setup.md`, `architecture/tech-stack.md`, `agents/state/*`.
- **Course documents affected (for humans):** any platform statement in the Initial Plan's required software/hardware.
- **Related:** DEC-013, Q-007, Q-009.
- **Amendments:** 2026-10-15 — the platform part (develop on Windows and macOS, Windows-only game builds) was decided in DEC-029; only the C++20 standard remains proposed here. 2026-10-13 — recording error by claude-code/sonnet-5.5/012r: I first logged this as Accepted. Işık Dönger clarified that "still open" covered the entire Q-007 answer (C++20, platforms, Raylib v6.0). C++ itself (DEC-013) is unaffected. 2026-10-15 — Işık Dönger: "all decisions are decided" (2026-10-15, said after the open points were listed: C++20 and Raylib v6.0). C++20 is now Accepted.

### DEC-020 — Box2D version is v3.1.1 (C API)
- **Date:** 2026-10-13
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "v3.1.1" (answer to Q-008: which Box2D version).
- **Decision:** Use Box2D v3.1.1, pinned. Not v2.4.x.
- **Consequences:** Box2D v3 is a C API using id handles (world/body/shape ids) rather than object pointers; many online tutorials target v2.4 and do not apply. The Physics Adapter's entity↔body mapping stores Box2D ids (wrapped in our own types). Check the pinned version's headers for exact names before writing adapter code. `[ASSUMPTION — v3 API details from memory; verify against v3.1.1 headers.]`
- **Docs updated:** `design/physics-adapter-design.md`, `troubleshooting/common-errors.md`, `guidelines/repository-structure.md`, `architecture/tech-stack.md`, `agents/state/*`.
- **Related:** DEC-014, Q-008.

### DEC-021 — Raylib version is v6.0
- **Date:** 2026-10-13
- **Status:** Superseded by DEC-033
- **Decided by:** Işık Dönger (Project Manager) on 2026-10-15; first proposed 2026-10-13 from their answer  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "all decisions are decided" (2026-10-15, said after the open points were listed: C++20 and Raylib v6.0)
- **Context:** Q-007. `[ASSUMPTION — a Raylib v6.0 release exists and matches the API you expect; verify before pinning.]`
- **Decision:** Pin Raylib v6.0.
- **Consequences:** `[VERIFIED 2026-10-15]` Raylib 6.0 exists (GitHub release tag `6.0`, marked Latest). Still to do at TASK-005: pin the exact version in the build (Q-009) and check the API against the 6.0 headers/CHANGELOG — 6.0 changed fullscreen/High-DPI handling (High-DPI needs `FLAG_WINDOW_HIGHDPI`) and the model/skeletal-animation API, so 5.5-era tutorials may not match.
- **Docs updated:** `architecture/tech-stack.md`, `guidelines/repository-structure.md`, `troubleshooting/*`, `agents/state/*`.
- **Related:** DEC-015, Q-007.
- **Amendments:** 2026-10-15 — Işık Dönger asked to confirm v6.0; claude-code/sonnet-5.5/012r checked the Raylib GitHub releases page and release notes: 6.0 is the latest release (previous: 5.5). Observation only, not a decision: 6.0 adds a software renderer and a headless "Memory" platform backend, which may matter for headless mode (DEC-003 area) — to be evaluated when headless mode is designed. 2026-10-24 — pinned in `cmake/Dependencies.cmake` as git tag `6.0` (commit `dbc56a8`) by PB-002. Observation only: tag `6.2` also exists now; the pin stays at 6.0 unless a human decides otherwise. 2026-10-24 — superseded by DEC-033 (6.2), decided by Işık Dönger the same day.

### DEC-022 — One repository for code and engineering docs
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "One repo, with docs only as course deliverables."
- **Context:** Backlog item PB-001.1 planned separate engine, ai-services and docs repositories. Cross-cutting changes (adapter interface + its users, the engine/Python contract) would then need several PRs merged in order.
- **Options considered:** (A) one repo with modules (CMake targets, Python packages) and per-area CI and owners; (B) one repo per part; (C) git submodules. A chosen.
- **Decision:** All code and the engineering docs live in `team1-sp/project`. `team1-sp/docs` holds course deliverables only.
- **Consequences:** Modularity comes from build targets, CODEOWNERS and path-filtered CI (`guidelines/repository-structure.md`). PB-001.1's acceptance criterion ("repos engine, ai-services and docs exist") needs updating in ClickUp.
- **Docs updated:** `guidelines/repository-structure.md`.
- **Related:** DEC-023, DEC-026.

### DEC-023 — Build system CMake, test framework GoogleTest
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "CMake+GoogleTest is fine."
- **Context:** Q-009 (deferred until now). The ClickUp backlog (PB-002) already assumed CMake with FetchContent and GoogleTest.
- **Decision:** CMake (with presets) builds everything; third-party code comes in through FetchContent at pinned versions; C++ tests use GoogleTest.
- **Consequences:** Unblocks TASK-005 / PB-002 except for the still-open C++ standard and toolchain (Q-007).
- **Docs updated:** `guidelines/coding-standards.md`, `guidelines/repository-structure.md`, `agents/state/open-questions.md`.
- **Related:** Q-009, DEC-019, PB-002.
- **Amendments:** 2026-10-16 — the "still-open C++ standard and toolchain" in Consequences is resolved: C++20 Accepted (DEC-019), compilers per platform need (DEC-030), platforms (DEC-029). TASK-005 / PB-002 is no longer blocked by Q-007. 2026-10-24 — PB-002 pinned GoogleTest at `v1.17.0` (commit `52eb810`) in `cmake/Dependencies.cmake`; the version was chosen by the agent and confirmed by Işık Dönger the same day: "googletest 1.17.0 is fine". Box2D is pinned at `v3.1.1` (DEC-020).

### DEC-024 — Işık Dönger reviews every PR; area owners are second code owners
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "I think I should be the reviewer for every pr because I am the project manager but we can discuss this." Owners: "physics+rendering adapter is Zeynep Ertürk, ecs+engine core Işık Dönger and Arda Karabulut, semantics layer is Elifnur Özçelik and Arda Sarıtaş".
- **Decision:** `.github/CODEOWNERS` makes Işık Dönger the default owner of every path and adds area owners as second owners: physics and rendering adapters Zeynep Ertürk; ECS and engine core Arda Karabulut; semantic layer Elifnur Özçelik and Arda Sarıtaş. One approval from any owner of a path counts.
- **Consequences:** Işık's own PRs and days he cannot review within 1 working day are covered by the area owner. Paths without an area owner (editor, game, ai-services, tooling) currently depend on Işık alone, and his own PRs there need a teammate's review by agreement. Revisit at the Increment 1 review.
- **Docs updated:** `guidelines/git-workflow.md`, `.github/CODEOWNERS`.
- **Related:** DEC-027.

### DEC-025 — AI agents push only after a human approves
- **Date:** 2026-10-15
- **Status:** Superseded by DEC-053
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "AI agents should only push from a human aprrovement."
- **Context:** Q-006.
- **Decision:** An AI agent pushes a branch only after a human approves that push. A human approves and merges every PR an agent opens. Agents never push to `main`.
- **Docs updated:** `guidelines/git-workflow.md`, `agents/state/open-questions.md`, `CONTRIBUTING.md`.
- **Related:** S-2, Q-006.

### DEC-026 — The semantic layer has its own top-level folder
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "Semantic-layer should live in seperate from engine and ai-services if possible."
- **Decision:** `semantic/` is a top-level folder with its own package, tests and CI job. It reads only what the engine exports; `ai-services/` may use it; `engine/` never depends on it (DEC-001).
- **Consequences:** Language is still open; Python is assumed for the skeleton. If it becomes C++, `semantic/` becomes its own CMake target under the same rule.
- **Docs updated:** `guidelines/repository-structure.md`.
- **Related:** DEC-001, DEC-022.

### DEC-027 — Trunk-based git workflow; branch protection deferred
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "for now we can defer branch-protection, I will talk with our instructor."
- **Context:** GitHub does not offer branch protection or rulesets for private repositories on the organization's free plan (the API answers "Upgrade to GitHub Pro or make this repository public"). Options: GitHub Team through GitHub Education, a public repo, or a team agreement.
- **Decision:** Trunk-based workflow with squash-merged PRs, PB-numbered branch names and Conventional Commit PR titles (`guidelines/git-workflow.md`). Until protection is available the rules are a team agreement, checked by CI (`ci-ok`) and the `Main guard` workflow.
- **Consequences:** Once the instructor's answer allows it, protection is switched on with the same rules; nothing else changes.
- **Docs updated:** `guidelines/git-workflow.md`, `CONTRIBUTING.md`.
- **Related:** DEC-024, PB-001.2.

### DEC-028 — GitHub issues are created from ClickUp tasks
- **Date:** 2026-10-15
- **Status:** Superseded by DEC-050
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "Clickup lets issue creation directly from a task. I think we will use that."; "pr should be created from clickup when a task is about to be started."
- **Decision:** When a task is started, the developer creates its GitHub issue from the ClickUp task with ClickUp's GitHub integration. One issue per top-level backlog item, titled like the task. A GitHub Action is planned to add the branch and a draft PR for each new `PB-` issue.
- **Consequences:** ClickUp stays the planning tool; setting the task to done after a merge is manual (ClickUp's automatic status changes are a paid feature).
- **Docs updated:** `CONTRIBUTING.md`.
- **Related:** DEC-027, PB-001.5.

### DEC-029 — Platforms: develop on Windows and macOS (Windows priority); games are built for Windows only for now
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "our final decision is that project needs to be able to developed on windows and mac, windows being priority. the games need to be able to built for windows only for now. supports for other platforms and builds will be delayed."
- **Context:** Q-007; DEC-019 (platform part). Human asked whether other compilers/platforms are easy to add later.
- **Options considered:** (1) Windows only; (2) Windows and macOS development, Windows-only game builds; (3) also web or other game targets now.
- **Decision:** The project is developed on Windows and macOS, with Windows the priority (when they conflict, Windows wins). Games are built for Windows only for now. Support for other platforms and other game build targets (e.g. web) is delayed.
- **Rationale:** `[rationale not given beyond the words above]`
- **Consequences:** The engine and tooling must build and run on macOS too, at lower priority than Windows (confirmed by the human 2026-10-15, see Amendments); no work on other game targets now. Engine code must not depend on Windows-only or macOS-only APIs without asking. Compilers: DEC-030. The build system must support both OSes (Q-009, deferred).
- **Docs updated:** `architecture/tech-stack.md`, `guidelines/coding-standards.md`, `troubleshooting/environment-setup.md`, `agents/state/*`.
- **Course documents affected (for humans):** platform/hardware statements in the Initial Plan, if any.
- **Related:** DEC-019, DEC-013, Q-007, Q-009.
- **Amendments:** 2026-10-16 — renumbered by claude-code/sonnet-5.5/012r: recorded locally on 2026-10-15 as DEC-022, but `team1-sp/project` main had already used DEC-022…028; to avoid two meanings for one ID this entry became DEC-029. 2026-10-15 — Işık Dönger: "2 of our team members will be using mac for the project. so both the development tool and the engine application must run on mac." Rationale: two team members work on macOS. This confirms that the engine application and the development tool must run on macOS ("development tool" read by the recording agent as the engine's editor/dev tooling `[ASSUMPTION]`).

### DEC-030 — Compilers: whatever each platform needs; none pinned now
- **Date:** 2026-10-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code/sonnet-5.5/012r
- **Human's words:** "compilers are whatever is needed based on the current platform needs"
- **Context:** Q-007 (compilers); DEC-029 (platforms).
- **Decision:** No compiler is pinned. Each platform uses the compiler that platform needs. Code must therefore compile with the compilers each supported platform needs, and must not rely on compiler-specific extensions.
- **Rationale:** Two team members use macOS and the rest Windows (DEC-029); the platform decides the toolchain.
- **Consequences:** The compiler and version per OS are written into `environment-setup.md` when TASK-005 sets up the build. Which compiler that is on each OS was not named by the human; do not assume (`[ASSUMPTION]` MSVC on Windows and Apple Clang on macOS — to be confirmed when the skeleton is built). The chosen C++ standard (DEC-019, Proposed) must be supported by all of them.
- **Docs updated:** `architecture/tech-stack.md`, `guidelines/coding-standards.md`, `troubleshooting/environment-setup.md`, `agents/state/*`, `process/roadmap.md`.
- **Course documents affected (for humans):** none known.
- **Related:** DEC-029, DEC-019, Q-007, Q-009.
- **Amendments:** 2026-10-16 — renumbered by claude-code/sonnet-5.5/012r: recorded locally on 2026-10-15 as DEC-023 (collision with the build-system decision on main).

---

### DEC-031 — Coding standards, Definition of Done and clang-format 19 accepted
- **Date:** 2026-10-23
- **Status:** Accepted
- **Decided by:** the team, approved by the advisor; reported by Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "everything in PB-005 is team decided and advisor approved."
- **Context:** PB-005 (coding standards and Definition of Done). The formatter was the last open item in `coding-standards.md`.
- **Decision:** `guidelines/coding-standards.md` and `process/definition-of-done.md` are accepted as written on 2026-10-23. C++ is formatted with clang-format 19 using the repo's `.clang-format` (LLVM base, 4-space indent, 100 columns, braces always inserted); other files follow `.editorconfig`. The DoD is pinned in the PR template.
- **Rationale:** `[rationale not given beyond the words above]` clang-format is the formatter the standards already named; the version is pinned because different clang-format versions format the same code differently.
- **Consequences:** CI fails a PR with unformatted C++ files. Everyone installs the same version (`pip install clang-format==19.1.7`). Changing a rule needs a PR and a new decision entry. The style options in `.clang-format` were picked by the recording agent to match `.editorconfig` `[ASSUMPTION — change them in a PR if the team wants different ones]`.
- **Docs updated:** `guidelines/coding-standards.md`, `process/definition-of-done.md`, `troubleshooting/environment-setup.md`, `architecture/tech-stack.md`, `CONTRIBUTING.md`, `.github/pull_request_template.md`.
- **Course documents affected (for humans):** none known.
- **Related:** DEC-019, DEC-023, PB-005.

### DEC-032 — Only Işık Dönger and the advisor approve PRs; Işık's own PRs need no approval
- **Date:** 2026-10-23
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (session 0171)
- **Human's words:** "make it so that my personal pr's or issues do not require a review? but only for me, and everyone else requires a review specifically from me or our advisor."
- **Context:** DEC-024 made area owners second code owners, so their approval counted. DEC-027 deferred branch protection because the repo was private on the free plan; the repo is now public, so rulesets are available.
- **Decision:** The only code owners are Işık Dönger (`@isikdonger`) and the advisor, Leyla Sezer (`@leylasezer196`). A ruleset on `main` requires a PR, one code-owner approval, squash merge, a green `ci-ok`, and blocks force pushes and deletion. Repository admins and organization owners may bypass it, only through a PR; that is how Işık merges his own PRs without review. Area teammates stay listed in CODEOWNERS as people to ask, without approval rights. Issues have no review step, so nothing changes for issues.
- **Rationale:** `[rationale not given beyond the words above]`
- **Consequences:** Supersedes the "area owners are second owners" part of DEC-024 and the "protection deferred" part of DEC-027. Every PR from another member waits for Işık or the advisor. Anyone else who is a repository admin or organization owner can also bypass `[ASSUMPTION — Işık is the only one; check Settings > Collaborators]`. The advisor needs write access for their approval to count.
- **Docs updated:** `.github/CODEOWNERS`, `CONTRIBUTING.md`, `guidelines/git-workflow.md`.
- **Course documents affected (for humans):** none known.
- **Related:** DEC-024, DEC-027.
- **Amendments:** 2026-11-22 — the advisor is no longer a code owner; Işık Dönger is the only one (DEC-151.1).

### DEC-033 — Raylib version is 6.2
- **Date:** 2026-10-24
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (PB-002 session)
- **Human's words:** "raylib 6.2 came after we decided so it can be updated to v6.2 since we havent started yet"
- **Context:** PB-002 pinned raylib 6.0 (DEC-021) and noted that tag `6.2` now exists. No engine code uses raylib yet, so moving costs nothing.
- **Options considered:** (1) stay on 6.0; (2) move to 6.2 before any rendering code exists. 2 chosen.
- **Decision:** Pin raylib 6.2 (git tag `6.2`, commit `0256645`) in `cmake/Dependencies.cmake`.
- **Rationale:** 6.2 is newer and nothing has been built on 6.0 yet.
- **Consequences:** API examples must match 6.2. The 6.0 notes in DEC-021 (High-DPI flag, fullscreen, software renderer, headless "Memory" backend) still need checking against 6.2 when rendering and headless work start.
- **Docs updated:** `cmake/Dependencies.cmake`, `architecture/tech-stack.md`, `guidelines/coding-standards.md`, `guidelines/repository-structure.md`, `troubleshooting/environment-setup.md`, `troubleshooting/common-errors.md`, `process/roadmap.md`, `agents/state/*`.
- **Course documents affected (for humans):** any place that names the raylib version.
- **Supersedes / Related:** supersedes DEC-021; DEC-015, PB-002.

### DEC-034 — The product name is Aegis
- **Date:** 2026-10-24
- **Status:** Accepted
- **Decided by:** the team, reported by Işık Dönger (Project Manager)  **Recorded by:** claude-code (PB-002 session)
- **Human's words:** "project name is Aegis decided by the team."
- **Context:** Q-005 (open since 2026-10-12): needed for namespaces, binary names and repo naming.
- **Decision:** The product is called Aegis. The CMake project is `aegis`.
- **Rationale:** `[rationale not given beyond the words above]`
- **Consequences:** C++ namespaces (`engine::`), target names (`engine_*`) and the repository name (`team1-sp/project`) are unchanged; renaming any of them is a separate decision `[ASSUMPTION — ask before renaming]`.
- **Docs updated:** `CMakeLists.txt`, `README.md`, `agents/state/open-questions.md`, `agents/state/current-status.md`, `agents/state/task-board.md`.
- **Course documents affected (for humans):** the Initial Plan and other deliverables that name the product.
- **Related:** Q-005.

### DEC-035 — PR titles put the PB id in the Conventional Commit scope
- **Date:** 2026-10-24
- **Status:** Superseded by DEC-050
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude-code (PB-002 session)
- **Human's words:** "pr title should be how it is now. with requirement right after the tag." Then chose `ci(PB-002): Create the CMake…` when asked which format that meant.
- **Context:** `guidelines/git-workflow.md` used the area label as the scope and put the PB id at the end (`feat(phys): … (PB-025)`); the Issue start workflow wrote `feat: … (PB-025)`.
- **Options considered:** (1) `ci(PB-002): Create …`; (2) `ci: PB-002 Create …`; (3) keep the id at the end. 1 chosen.
- **Decision:** PR titles, and so the squash commits on `main`, are `<type>(PB-<nnn>): <description>`. The area stays visible through the `area:*` labels. Bugs without a PB item were not discussed; they keep the old form `fix(game): … (#142)` until a human says otherwise `[ASSUMPTION]`.
- **Rationale:** `[rationale not given beyond the words above]`
- **Consequences:** `tools/start_task.py` writes draft PR titles in this form. The CI title check (`amannn/action-semantic-pull-request`) accepts any scope, so no workflow change is needed.
- **Docs updated:** `tools/start_task.py`, `guidelines/git-workflow.md`, `CONTRIBUTING.md`.
- **Supersedes / Related:** replaces the scope rule in DEC-027's workflow; DEC-028.

### DEC-036 — Meters, y up, 32 px/m; converted only in the renderer
- **Date:** 2026-11-01
- **Status:** Accepted
- **Decided by:** Zeynep Ertürk (owner of ClickUp PB-008.3)  **Recorded by:** claude (PB-008 session)
- **Human's words:** chose "32 px per meter" with "the world is in meters with Y pointing up (Box2D's way), and the conversion to pixels with Y pointing down happens only in the renderer" when asked which convention the PB-008 prototype should use.
- **Context:** TASK-008 / PB-008.3. Box2D works in meters and is tuned for objects of about 0.1–10 m, with y up; raylib draws in pixels with y down (E-004, E-005, E-025).
- **Options considered:** 32, 50 or 100 pixels per meter, all with a y-up meter world converted at the render boundary. 32 chosen. 64 was then tried in the spike and compared on screen: in the 800 x 450 window it shows only 12.5 x 7 m, so the box starts and ends off-screen unless a camera follows it. Zeynep kept 32.
- **Decision:** Simulation, ECS components and gameplay use meters, kilograms, seconds and radians, y up, angles counter-clockwise. The renderer converts with 32 pixels per meter, flips y and negates angles. Nothing else converts.
- **Rationale:** 32 is the value the PB-008 task suggested; a 1 m object is 32 px and an 800 x 450 window shows 25 m x 14 m, inside Box2D's preferred size range. `[further rationale not given]`
- **Consequences:** `PositionComponent` is in meters. The camera (where the world origin is on screen, zoom) is still open; the spike's bottom-left origin is not a decision.
- **Docs updated:** `components.md` (new), `research/box2d.md`, `design/physics-adapter-design.md`, `design/ecs-design.md`, `guidelines/coding-standards.md`, `troubleshooting/common-errors.md`, `agents/state/*`.
- **Course documents affected (for humans):** none known.
- **Revisit when:** the rendering abstraction or the camera is designed.
- **Supersedes / Related:** TASK-008, PB-008, DEC-014, DEC-015.

### DEC-037 — The PB-008 spike in `sandbox/` may link Box2D and raylib directly
- **Date:** 2026-11-01
- **Status:** Proposed
- **Proposed by:** Zeynep Ertürk (chose this option for PB-008.2)  **Recorded by:** claude (PB-008 session)
- **Context:** PB-008.2 asks for a Box2D + raylib prototype in `sandbox/` before the Physics Adapter exists. R-3/R-4 allow Box2D only in `engine/physics-box2d/` and raylib only in `engine/rendering-raylib/`.
- **Options considered:** (1) a separate spike target in `sandbox/` that links both libraries directly, marked as research code; (2) split the spike across the two engine targets, which starts building the adapter early. 1 chosen by Zeynep.
- **Decision (proposed):** `sandbox_falling_box` (links Box2D) and `box2d_raylib_spike` (links raylib) may break R-3/R-4. Box2D stays in `falling_box_scene.cpp` and raylib in `box2d_raylib.cpp`; no engine target uses them. The exception covers this spike only.
- **Consequences:** needs confirmation from Işık Dönger (architecture rules); asked in Q-017 and in the PB-008 pull request.
- **Supersedes / Related:** R-3, R-4, DEC-003, DEC-007, PB-008, Q-017.

### DEC-038 — ADR-002: the C++ to Python bridge is gRPC/protobuf behind AgentBridge
- **Date:** 2026-11-04
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager), on PR #23  **Proposed by:** Codex, from PB-065 evidence  **Recorded by:** claude (PR #23 review)
- **Human's words:** "I accept dec-38"
- **Context:** The headless C++ engine needs synchronous observation/action exchange with Python RL services and later assistant-facing services. PB-065 benchmarked gRPC and ZeroMQ with equivalent protobuf payloads and concurrent clients.
- **Options considered:** gRPC/protobuf; ZeroMQ via cppzmq/pyzmq with protobuf, MessagePack or FlatBuffers; shared memory; raw sockets; and Python bindings. See `research/ipc.md`.
- **Decision:** Start with gRPC/protobuf behind `AgentBridge` for fault-isolated service communication. Permit an optional pybind11 local-RL adapter if end-to-end profiling justifies it. Keep communication dependencies out of the default engine build.
- **Rationale:** Both transports meet the measured latency needs. ZeroMQ scaled better at 4–8 clients; gRPC's contracts, deadlines, status semantics and tooling reduce integration and maintenance risk. FlatBuffers did not beat protobuf on ZeroMQ; pybind11 established a much faster in-process ceiling but trades away isolation and remote access.
- **Consequences:** The first production bridge task pins gRPC and protobuf and generates code from a `.proto` contract; engine code depends only on `engine::bridge`. ZeroMQ and FlatBuffers stay benchmark evidence, not production dependencies. The Windows build of gRPC has not been tried yet and is the main risk (see Revisit when).
- **Docs updated:** `history/adr-002-cpp-python-communication.md`, `research/ipc.md`, `research/cpp-python-bridge.md`, `architecture/tech-stack.md`, `architecture/ai-assistant-layer.md`, `agents/state/current-status.md`, `agents/state/plan.md`, `agents/state/handoff-log.md`, `README.md`.
- **Course documents affected (for humans):** any course document that names the engine-to-AI-service protocol or still treats it as open (the guide only says the assistant "may use an LLM via gRPC", ip.fr.11.8).
- **Revisit when:** an end-to-end RL benchmark shows bridge overhead is material; concurrency exceeds 8 local instances; or Windows deployment cost changes the tradeoff.
- **Supersedes / Related:** supersedes the protocol part of DEC-011; related to DEC-005, DEC-013, DEC-019, DEC-029 and PB-065.
- **Amendments:** 2026-11-04 — Windows evidence (recorded by claude, PR #23 review): with MSVC 14.44 and vcpkg the bridge builds and passes after the PRB-004 fixes; the first vcpkg install took about 22 minutes. ZeroMQ had 3.4–5.5x gRPC's throughput at 8 clients there (macOS: about 2.5x). Packaging did not block gRPC, so the "Windows deployment cost" revisit trigger has not fired; the throughput gap is the number to watch in the end-to-end RL benchmark.

### DEC-039 — `ai-services` uses Python 3.12 with pinned Python project tooling
- **Date:** 2026-11-04
- **Status:** Accepted
- **Decided by:** Arda Saritas (PB-006 owner)  **Recorded by:** codex/gpt-5/pb006
- **Human's words:** "proceed with 3.12"
- **Context:** PB-006 / GitHub issue #20 requires a Python `ai-services` skeleton with a pinned Python version, Ruff and pytest. No accepted entry named the Python minor version; HND-013 explicitly treated Python 3.12 as an assumption pending PB-006.
- **Options considered:** Python 3.12 or 3.13. The agent recommended 3.12 for mature AI-library compatibility and alignment with the existing CI job; Arda selected 3.12.
- **Decision:** `ai-services` uses Python 3.12. The package metadata accepts `>=3.12,<3.13`, and `.python-version` records `3.12`. PB-006 also pins its required project tools: setuptools 84.2.1 (MIT, build backend, about 2.1 MB release), Ruff 0.17.3 (MIT, linter, platform wheel about 9–11 MB) and pytest 9.2.0 (MIT, test framework, about 2.2 MB release). These were current stable releases verified on PyPI on 2026-11-04.
- **Rationale:** A single supported minor version makes local and CI environments reproducible. Ruff and pytest are explicit PB-006 requirements; setuptools supplies the standard `src/`-layout build backend. All three projects are actively maintained and support Python 3.12.
- **Consequences:** Python CI and local setup use Python 3.12 and install the package's `dev` extra. This accepts only the Python language/runtime part of DEC-011; the engine-facing protocol remains Proposed and deferred.
- **Docs updated:** `ai-services/README.md`, `architecture/tech-stack.md`, `guidelines/repository-structure.md`, `troubleshooting/environment-setup.md`, `agents/state/*`.
- **Course documents affected (for humans):** any software-environment section that names the AI-service Python version.
- **Supersedes / Related:** accepts the language/runtime part of DEC-011; PB-006, GitHub issue #20, Q-018.
- **Amendments:** 2026-11-04 — renumbered from DEC-038 by Işık Dönger while merging `main` into the PB-065 branch, because both branches had created a DEC-038. Citations in project docs were updated to DEC-039. 2026-11-04 — the engine-facing protocol mentioned in Consequences is now decided by DEC-038.

### DEC-040 — The physics body owns velocity
- **Date:** 2026-11-05
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager, reviewer of PR #28)  **Proposed by:** `physics-adapter-design.md` §4 (TASK-008)  **Recorded by:** claude (PR #28 review)
- **Human's words:** "for physics adapter body (phyics adapter) should own velocity"
- **Context:** `physics-adapter-design.md` §4 left open whether the ECS or the Box2D body is authoritative for velocity. It decides which system declares `writes<Velocity>` and how gameplay changes motion. The SRS already describes the behaviour (srs.fr.3.13, 3.18–3.22, 3.28, 3.51).
- **Options considered:** (a) ECS owns velocity and pushes it into the body every step; (b) the body owns it and the adapter writes it back to the ECS.
- **Decision:** (b). After each physics step the body's position, rotation and linear velocity are authoritative for dynamic bodies and are written back to `PositionComponent` and `VelocityComponent` in PhysicsSyncOut. Gameplay changes motion only by writing Position or Velocity, which marks the component as a **pending write**, or by force and impulse commands; the next PhysicsSyncIn applies pending writes to the body, and write-back skips a component with a pending write. As the SRS states: static bodies follow the ECS Position and ignore Velocity; a kinematic body keeps a written Velocity until it is written again, and physics never changes a kinematic body's Velocity.
- **Rationale:** Box2D's collision response must not be overwritten by stale ECS values every step; pending writes keep gameplay control explicit and match the SRS.
- **Consequences:** The ECS needs write tracking for Position and Velocity (`ecs-api-design.md` §6) and an untracked write-back path used only by PhysicsSyncOut. `VelocityComponent` is a mirror for telemetry and gameplay reads.
- **Docs updated:** `design/physics-adapter-design.md` §4, `design/ecs-design.md`, `design/ecs-api-design.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** closes the velocity point of TASK-008; DEC-014, DEC-036, DEC-041.

### DEC-041 — ECS and Physics Adapter meet only in PhysicsSyncIn and PhysicsSyncOut
- **Date:** 2026-11-05
- **Status:** Accepted
- **Decided by:** Işık Dönger  **Proposed by:** claude (PR #28 review)  **Recorded by:** claude (PR #28 review)
- **Human's words:** "PhysicsSync system works."
- **Context:** Nothing defined how bodies are created and destroyed and who reads and writes ECS data for physics. Options were an `IWorldObserver` reacting to component adds, or declared systems.
- **Decision:** Two engine systems, `PhysicsSyncIn` (phase PhysicsSyncIn) and `PhysicsSyncOut` (phase PhysicsSyncOut), are the only code that calls the Physics Adapter from the simulation. PhysicsSyncIn creates and changes bodies and shapes and applies pending writes, in the order of srs.fr.3.61. PhysicsSyncOut writes positions and velocities back and publishes `CollisionEvent`. The game loop calls `adapter.step(1/60)` in PhysicsStep, which holds no systems. The adapter keeps an `IWorldObserver` only to learn about destroyed and disabled entities, and acts on them in the next PhysicsSyncIn (srs.fr.2.119). Both systems declare their reads, writes and publishes like any system and are created by factories that receive that World's adapter.
- **Rationale:** Declared systems make every physics read and write visible in the Semantic Graph and keep the access check complete.
- **Consequences:** The Physics Adapter uses the ECS `EntityId` type. `CollisionEvent` is published by the PhysicsSyncOut system, not by an engine module.
- **Docs updated:** `design/physics-adapter-design.md`, `design/ecs-design.md`, `design/ecs-api-design.md`, `design/ecs-event-bus-design.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-002, DEC-003, DEC-040, R-2, R-3.

### DEC-042 — Pre-implementation ECS gaps settled
- **Date:** 2026-11-05
- **Status:** Accepted
- **Decided by:** Işık Dönger  **Proposed by:** claude (PR #28 review, "Gaps before implementation")  **Recorded by:** claude (PR #28 review)
- **Human's words:** "for everything else your suggestions work."
- **Context:** After the PB-010 API design, `ecs-design.md` and `telemetry-and-events.md` contradicted it, and several things Phase 1 needs were `[TBD]`.
- **Decision:**
  1. Events are **pushed**: handlers run at the end of the publishing tick phase (event bus design). `ecs-design.md` §4's per-frame pull model is replaced.
  2. Simulation steps are **ticks** (srs.fr.1.12) everywhere in engine docs; "frame" means render frame only. PhysicsStep holds no systems; rendering is not a system; telemetry recording is done by a recorder that observes the World and the bus, not by a TelemetrySystem.
  3. Phase 1 components use the SRS names and fields (srs.fr.22.34–22.45), listed in `ecs-design.md` §2.
  4. `InputStateComponent` holds pressed, released and held states for the Phase 1 actions (MoveUp, MoveDown, MoveLeft, MoveRight, Interact) and the movement vector; it is also the agent's action shape.
  5. Systems read the fixed step through `ctx.fixedDeltaSeconds()`; there is one seeded gameplay random number generator (PCG32, srs.fr.7.5), reached through `ctx.random()` by systems that declare `usesRandom()`.
  6. Phase 1 scenes are built by C++ spawn code with explicit Editor-range entity IDs; the `.scene` format waits for the Editor.
  7. `AssetId` is a 64-bit FNV-1a hash of the asset name, with the name kept for export; `TagId` indexes the project's tag list (Phase 1: Untagged, Obstacle).
  8. Unrecoverable run errors (precondition and access violations) throw `engine::RunError`, caught only by the game loop, which logs the message and tick, Error-Pauses in the Editor and exits non-zero headless (srs.fr.1.11). The checks are on in every build. Exceptions never cross the adapter boundary.
  9. Telemetry Phase 1 records: run header, schema, per-tick sample, entity lifecycle, event publication. `telemetry-and-events.md` is rewritten to ticks.
  10. Q-013 is answered for Phase 1: description, unit, and the derived readBy/writtenBy; ranges, examples and notes can be added later.
- **Rationale:** Each item was a blocker or a contradiction for Phase 1 implementation; see the PR #28 review.
- **Consequences:** `ecs-design.md`, `telemetry-and-events.md`, `ecs-api-design.md` and `ecs-event-bus-design.md` are updated; the PB-010 D-decisions still go through the PB-010.3 review and ADR-001.
- **Docs updated:** `design/ecs-design.md`, `design/telemetry-and-events.md`, `design/ecs-api-design.md`, `design/ecs-event-bus-design.md`, `design/physics-adapter-design.md`, `architecture/engine-layer.md`, `architecture/glossary.md`, `agents/state/open-questions.md` (Q-013).
- **Course documents affected (for humans):** any course text that describes events as living for a frame or uses DoorState/RequiredItem component names.
- **Supersedes / Related:** DEC-002, DEC-008, DEC-018, Q-013, PB-010.

### DEC-043 — About 20 % of the whole project is built this semester
- **Date:** 2026-11-05
- **Status:** Accepted
- **Decided by:** Işık Dönger  **Recorded by:** claude (PR #28 review)
- **Human's words:** "for scope we will build only %20 of the whole project this semester."
- **Context:** The PB-010 ECS design covers the full SRS; it is more than the ECS owners can build and test this semester.
- **Decision:** This semester builds about 20 % of the whole project. For the ECS this is Phase 1 of `ecs-api-design.md` §17 (D-26): enough for the test scene (player, wall, door, key, goal), the semantic layer's schema and telemetry, and the AI bridge seams. Later items keep their place in the API.
- **Rationale:** `[not given]`
- **Consequences:** Implementation tasks for the ECS are cut to Phase 1; later items need their own PB tasks.
- **Docs updated:** `design/ecs-api-design.md` §17, `design/ecs-event-bus-design.md` §11, `design/ecs-design.md`.
- **Course documents affected (for humans):** the semester plan or roadmap sections of course documents, if they promise more.
- **Supersedes / Related:** D-26, PB-010.
- **Amendments:** 2026-11-23 — widened by DEC-46.3: the hierarchy and the entity and component enabled flags are built in Phase 1 (US-2.1, US-2.2).

### DEC-044 — Coding standards amended for the ECS design
- **Date:** 2026-11-05
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Proposed by:** `ecs-api-design.md` §14 (D-17, D-19) and DEC-042  **Recorded by:** claude (PR #28 review)
- **Human's words:** "you can edit coding-standart and pr description"
- **Context:** `coding-standards.md` (DEC-031) says changes go through a PR and a decision entry. The ECS design's naming (D-17, D-19), error policy and randomness rules (DEC-042) did not match it.
- **Decision:** `guidelines/coding-standards.md` is amended: systems declare everything in `describe()`; no static mutable state in systems; fixed step and gameplay RNG through `SystemContext`; invariant checks stay on in every build and throw `engine::RunError`; per-tick instead of per-frame wording; naming rows for types (PascalCase), functions and locals (camelCase), private members (trailing underscore), component and event fields (camelCase with units), namespace `engine`, tags (`<Name>Tag`, empty, filter only; empty SRS roles stay components); components and events are aggregates with `typeName` and no raw C arrays; only `RunError` may be thrown, never across the adapter boundary.
- **Rationale:** One set of rules for the code that implements PB-010.
- **Consequences:** Code review checks the new rules from the first ECS implementation PR.
- **Docs updated:** `guidelines/coding-standards.md`, `design/ecs-api-design.md` §14.
- **Course documents affected (for humans):** any course text that quotes the coding standard's naming table.
- **Supersedes / Related:** amends DEC-031; D-17, D-19, DEC-042.

### DEC-045 — No own LLM is built; users supply their own model provider and key
- **Date:** 2026-11-06
- **Status:** Accepted
- **Decided by:** Işık Dönger   **Recorded by:** claude (use cases thread)
- **Human's words:** "we must have decided that we will not build our own model at this time. [...] I am thinking that we can only gurantee free tier usage from other models and the user must use their own subscripti[on]" and, asked whether to record it, "you should only change related document in the project repo".
- **Context:** The AI service is a separate Python process reached over gRPC (DEC-038, DEC-039), and the provider sits behind an interface (`architecture/ai-assistant-layer.md` principle 6). No decision said which models are used or who pays for them. PB-068 (LLM provider selection and cost estimate) is still open.
- **Options considered:**
  1. Train or host our own model. Rejected: out of scope for a senior project.
  2. The team pays for one cloud provider for all users. Not possible to guarantee after the course.
  3. Users bring their own provider account or subscription and API key; the project guarantees only free-tier or local use. Chosen.
- **Decision:** Aegis does not build or train its own language model. The AI service talks to third-party or local models through the provider interface. Users supply their own provider account, subscription and API key. The project guarantees only that the assistant works with a free tier or a local model; paid tiers are the user's choice.
- **Rationale:** `[rationale not given — ask]`
- **Consequences:** The provider interface must support at least one free-tier cloud provider and one local option. Provider choice, quotas and terms are outside the project's control, so answer quality and limits depend on the user's provider. API keys stay in the OS credential store (SRS srs.nfr.3.7). PB-068 narrows to choosing which free-tier and local providers to support and test.
- **Docs updated:** `architecture/ai-assistant-layer.md`, `architecture/tech-stack.md`.
- **Course documents affected (for humans):** SRS Section 4 (assumptions and dependencies) and Section 5 (the "model provider" row says no provider is imposed). Handed to the SRS-A review thread as point 6.
- **Revisit when:** PB-068 picks the supported providers, or the free tiers they offer change.
- **Supersedes / Related:** DEC-010, DEC-038, DEC-039, PB-068.
- **Amendments:**

### DEC-046 — PB-011: window in `rendering-raylib` behind `IWindow`, loop seams `ISimulation` and `IFrameRenderer`, guarded MSVC leak check
- **Date:** 2026-11-10
- **Status:** Accepted
- **Proposed by:** Arda Karabulut (owner of PB-011; engine core area, DEC-024), who chose these options  **Recorded by:** claude-code (PB-011 session)
- **Context:** The ClickUp text of PB-011 puts the Window wrapper in a new `engine/platform` module, has `Application::Run` "call the scheduler each frame", names `demo/main.cpp` and asks for `_CrtSetDbgFlag`. Against that: only `engine/rendering-raylib` may link raylib (R-4, DEC-007, DEC-022) and `engine/core` must build without it (headless preset); `engine/ecs` does not exist yet and systems run per tick, not per render frame (srs.fr.1.13); no demo game is chosen (Q-016); `_CrtSetDbgFlag` exists only in the Microsoft C runtime, and the coding standard says to ask before adding platform-specific APIs.
- **Options considered:**
  1. Window: (a) `RaylibWindow` in `engine/rendering-raylib` with a raylib-free `IWindow` in `engine/core`; (b) a new `engine/platform` target that also links raylib, which needs an exception to R-4. Arda chose (a).
  2. Leak check: (a) one guarded C runtime call; (b) the same plus sanitizers in CI; (c) sanitizers only. Arda chose (a).
  3. How the loop calls the game: (a) two interfaces; (b) `std::function` callbacks in the config. Arda chose (a).
- **Decision (proposed):**
  1. `engine/core` defines `IWindow`, `WindowConfig` and `WindowFactory`. `engine/rendering-raylib` implements them as `RaylibWindow`, the only code that calls `InitWindow`, `WindowShouldClose` and `CloseWindow`. `Application` is given the factory and never calls it in headless mode. No `engine/platform` module is created; "window code only in the platform module" is met by `engine/rendering-raylib`.
  2. Until the ECS exists, `Application` calls `ISimulation::runTick()` for each tick and `IFrameRenderer::renderFrame()` once per render frame. An `Application` built from a simulation alone can only run headless.
  3. `engine::enableLeakReportAtExit()` (`engine/core/src/leak_check.cpp`) is the one place with compiler-specific code: under `_MSC_VER` and `_DEBUG` it turns on the C runtime leak report and also sends it to the standard error output; in every other build it does nothing.
  4. The example application is `sandbox`, not a `demo/` folder.
- **Rationale:** The chosen options change no architecture rule and keep the headless build free of raylib. `[further rationale not given]`
- **Consequences:** needs confirmation from Işık Dönger in the PB-011 pull request (Q-019). The ECS scheduler will implement `ISimulation`. `runSmokeWindow` is removed and `sandbox` runs on `Application`. Leaks are checked automatically only in MSVC Debug builds.
- **Docs updated:** `architecture/engine-layer.md`, `troubleshooting/environment-setup.md`, `troubleshooting/common-errors.md`, `agents/state/*`.
- **Course documents affected (for humans):** none known. The ClickUp text of PB-011 still names `engine/platform` and `demo/main.cpp`.
- **Revisit when:** `engine/rendering` (renderer interface and null renderer) or `engine/ecs` is created, or the team wants sanitizers in CI.
- **Supersedes / Related:** R-4, DEC-007, DEC-022, DEC-024, DEC-037, Q-016, Q-019, PB-011, TASK-006.
- **Amendments:** 2026-11-11 — accepted by Işık Dönger after merging PR #35 (Q-019): "I want you to update decision from pr 35 and 37 as accepted since they are only proposed now." Item 4 is clarified by DEC-048: `sandbox` is a developer and CI test host, the editor hosts the application, and the demo game is built inside the editor. Recorded by claude (PB-122 thread).

### DEC-047 — PB-012: the game loop follows srs.fr.1.2 to 1.6 with an exact integer accumulator and the tick counter in `engine/core`
- **Date:** 2026-11-10
- **Status:** Accepted
- **Proposed by:** claude-code (PB-012 session), from srs.fr.1.2 to 1.6  **Recorded by:** claude-code (PB-012 session)
- **Context:** `architecture/engine-layer.md` had the cap on ticks per render frame only as `[PROPOSED: cap 5]`. The SRS fixes the loop (srs.fr.1.2 to 1.6), but it is a course document and the decision log had no entry. The ClickUp text of PB-012 says "simulation frame counter" and `EngineContext`, gives `maxStepsPerFrame` no value and does not say how time is represented.
- **Options considered:**
  1. Limit on catching up: (a) at most 5 ticks per render frame, drop the time of the further whole ticks, keep the part of a tick (srs.fr.1.3, 1.4); (b) clamp the frame time, as the PB-008 spike does (0.25 s). For comparison, Unity 6.5 also stops catching up beyond a maximum time, and the fixed-step group of its Entities 6.5 package also defaults to 1/60 s. (a) is proposed because the SRS states it.
  2. Accumulator: (a) exact integers, nanoseconds times 60; (b) `double` seconds; (c) a tick rounded to 16 666 667 ns. In one second, (b) runs 59 ticks at 144 frames per second and (c) runs 59 at every frame rate. (a) is proposed.
  3. Counter: a tick counter in the loop, passed to `ISimulation::runTick(tick)`, instead of a "frame number" in an `EngineContext`. DEC-042 item 2 already fixes the word tick.
- **Decision (proposed):**
  1. `FixedTimestep` in `engine/core` implements 1(a) with `maxTicksPerRenderFrame = 5` and reports when the warning "Simulation is running slower than real time" is due, at most once per second of real time. Until a logger exists, `Application` writes it to the standard error output.
  2. The accumulator is exact (2(a)).
  3. `Tick` is `std::uint64_t` in `engine/core/tick.hpp`. `Application` keeps the counter: 0 when a run starts and one more after every completed tick; simulated time is the counter times 1/60 s (srs.fr.1.5, 1.6).
  4. `FrameClock` (the task's `Time`) reads `std::chrono::steady_clock` once per render frame; nothing in a tick reads real time. A headless run uses no clock and needs a maximum number of ticks (srs.fr.7.4, 7.7).
- **Rationale:** It follows the SRS as written and keeps "60 ticks are 1.0 s" true at every frame rate.
- **Consequences:** needs confirmation from Işık Dönger in the PB-012 pull request (Q-020). Not built yet: pause, resume and step (srs.fr.1.16 to 1.18), `RunError` handling (srs.fr.1.11), the headless run settings (srs.fr.7.x).
- **Docs updated:** `architecture/engine-layer.md`, `troubleshooting/common-errors.md` (E-007, E-031), `troubleshooting/environment-setup.md`, `testing/test-checklists.md`, `agents/state/*`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** pause and step are built (they change what the accumulator keeps), or a logger exists.
- **Supersedes / Related:** DEC-004, DEC-042, DEC-046, R-5, R-6, E-006, E-007, E-031, Q-020, PB-012, TASK-006.
- **Amendments:** 2026-11-11 — accepted by Işık Dönger after merging PR #37 (Q-020): "I want you to update decision from pr 35 and 37 as accepted since they are only proposed now." Recorded by claude (PB-122 thread).

### DEC-048 — The editor hosts `engine::Application` and owns the main window
- **Date:** 2026-11-11
- **Status:** Accepted
- **Decided by:** Işık Dönger   **Recorded by:** claude (PB-122 thread)
- **Human's words:** reviewing PR #35: "shouldnt this task be to initialize the main window that the engine will run in, aka the editor. Demo is a game that will be developed within the editor." Asked for the layout, then: "okey you can go ahead and open pr."
- **Context:** DEC-046 item 4 named `sandbox` "the example application", and the PB-011 text named `demo/main.cpp`, which read as if a game hosts the engine. `editor/` was a placeholder that only printed its version and did not link the renderer.
- **Options considered:**
  1. The editor hosts `Application` and opens the main window; `sandbox` stays as a test host. Chosen.
  2. Keep `sandbox` as the only window application until the editor shell (PB-110).
- **Decision:**
  1. `engine::Application` stays in `engine/core` and knows no editor and no game (DEC-046).
  2. The `editor` executable is the application that hosts the engine: it builds `Application` with `RaylibWindow` and owns the main window. Editor panels draw in the render frame (srs.fr.1.13).
  3. `sandbox` is a developer and CI test host, not the product and not a stand-in for the demo.
  4. Games, including the demo game (Q-016), are content built and run inside the editor; they never host the engine.
  5. The editor opens a window, so like `sandbox` it is built only when `ENGINE_WITH_RAYLIB` is on; the `headless` preset builds neither (R-4, R-6).
- **Rationale:** The SRS puts Editor panels in the render frame (srs.fr.1.13) and the run-mode switch in the Editor (srs.fr.1.8), so the editor is the host.
- **Consequences:** PB-122 moves `editor/` onto `Application`. PB-110 (editor shell) builds its panels on that window. Rule S-6 no longer lists editor tooling as out of scope.
- **Docs updated:** `agents/rules.md` (S-6), `architecture/engine-layer.md`, `guidelines/repository-structure.md`, `troubleshooting/environment-setup.md`, `agents/state/*`.
- **Course documents affected (for humans):** none known.
- **Revisit when:** the editor shell (PB-110) or the run-mode switch (srs.fr.1.8) is built.
- **Supersedes / Related:** clarifies DEC-046 item 4; DEC-029, R-4, R-6, Q-016, PB-110, PB-122.
- **Amendments:**

### DEC-049 — PB-025: the physics interface is `IPhysicsAdapter`, bodies are addressed by `BodyId`, and `Vec2` and `EntityId` live in `engine/core`
- **Date:** 2026-11-11
- **Status:** Accepted
- **Decided by:** Zeynep Ertürk (owner of PB-025; physics adapter area, DEC-024) chose the three options on 2026-11-10; Işık Dönger (project manager, reviewer of PR #33) accepted them on 2026-11-11  **Recorded by:** claude (PB-025 review session)
- **Human's words:** Işık Dönger: "I approve the first one, second and third also seems correct to me" (the three choices listed in PR #33).
- **Context:** The ClickUp text of PB-025 (PB-025.2) names the interface `IPhysicsWorld`, while `design/physics-adapter-design.md`, R-3 and DEC-003 always say Physics Adapter. The design doc addressed bodies by `BodyId` but let `DestroyBody` take either an entity or a `BodyId`, and had no entity-to-body lookup, which `PhysicsSyncIn` needs (DEC-041). `Vec2` and `EntityId` were only designed (`ecs-api-design.md` §4), not written, and the physics target must not depend on an ECS target that does not exist yet.
- **Options considered:**
  1. Name: (a) `IPhysicsAdapter`, as in the design doc and the rules; (b) `IPhysicsWorld`, as in ClickUp. Zeynep chose (a).
  2. Addressing: (a) every call takes a `BodyId`, plus `findBody(EntityId)`; (b) every call takes an `EntityId` and the adapter keeps the mapping inside. Zeynep chose (a).
  3. Shared types: (a) `Vec2` and `EntityId` in `engine/core`, copied from `ecs-api-design.md` §4; (b) in `engine/physics`; (c) wait for `engine/ecs`. Zeynep chose (a).
- **Decision:**
  1. The interface is `engine::physics::IPhysicsAdapter` in the header-only `engine::physics` target, which links only `engine::core`.
  2. Bodies are addressed by `BodyId` (64-bit, so the Box2D implementation can pack a `b2BodyId` into it). `createBody(EntityId, BodyDesc)` returns it, `findBody(EntityId)` looks it up and `destroyBody(BodyId)` removes it. Collision events and raycasts report `EntityId`, not `BodyId`.
  3. `engine::Vec2` and `engine::EntityId` are defined in `engine/core` (`vec2.hpp`, `entity_id.hpp`); the ECS reuses them.
- **Rationale:** One name across the rules, the design doc and the code. A `BodyId` avoids a map lookup in every call, and the lookup the sync systems need is one explicit call. `engine/core` is the one target both physics and the ECS already depend on, so neither depends on the other (R-2). `[further rationale not given]`
- **Consequences:** PB-026 implements `Box2DPhysicsAdapter` against this interface in `engine/physics-box2d/`. The ECS (Phase 1) must include `engine/core/entity_id.hpp` instead of defining its own `EntityId`. The ClickUp subtask PB-025.2 still says `IPhysicsWorld`.
- **Docs updated:** `design/physics-adapter-design.md` (§2 and the decisions line), `agents/state/current-status.md`, `agents/state/task-board.md`, `agents/state/handoff-log.md` (HND-021).
- **Course documents affected (for humans):** none known. The ClickUp text of PB-025.2 names `IPhysicsWorld`.
- **Revisit when:** PB-026 shows that `BodyId` addressing does not fit Box2D v3, or `engine/ecs` is created and wants `EntityId` elsewhere.
- **Supersedes / Related:** DEC-003, DEC-014, DEC-024, DEC-041, R-2, R-3, PB-025, PB-026, TASK-019.
- **Amendments:**

### DEC-050 — The backlog moves from ClickUp to one GitHub project; branches use the issue number; the branch starts the task
- **Date:** 2026-11-11
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)  **Recorded by:** claude (issue #126)
- **Human's words:** "Okey, lets go with Github Projects with one project. But I am going to ask you to create all the issues and everything from stracth instead of copying clickup. Because main reason I wanted to do this was because we needed an overhaul and clickup wasnt easily altered."; "my problem is actions should not be creating pr's, only the branch."; "feat/us-15.2 would be clear"; "I do not like this poll idea ... branch creation should be instant since project status will be changed right before starting implementation."
- **Context:** ClickUp was hard to change and its backlog had drifted from the SRS. The Issue start workflow opened a draft PR for every new `PB-` issue, which failed with "GitHub Actions is not permitted to create or approve pull requests".
- **Decision:**
  1. Planning moves to one GitHub project, team1-sp #3 (Iterative development template). Epics (`EP-xx`) and user stories (`US-x.y`) come from SRS A Section 6.3; each story is a sub-issue of its epic and its functional requirements are its acceptance criteria. Increment 1 stories (SRS B) are issues in the Increment 1 milestone; later stories stay as checklists in their epics until planned. Iteration, Estimate, Size and Priority are project fields.
  2. One branch per user story, named `<type>/us-<x.y>-<short-description>` (`feat/us-15.2-build-settings-file-menu`); other issues use `<type>/<issue>-<short-description>`; `<type>/pb-<nnn>-…` stays valid for branches started before this decision. A colon cannot appear in a git branch name, so the PR-title form `feat(US-15.2): …` cannot be used for branches. The `branch-names` ruleset enforces the same pattern.
  3. PR titles use the story id as the Conventional Commit scope (`feat(US-1.1): …`), or the issue number for other issues (`fix(#142): …`).
  4. The developer creates the branch (instant), and that starts the task: the Issue start workflow runs on the branch creation, moves the issue's card to In progress with the `PROJECT_TOKEN` secret, assigns the creator if nobody is assigned and comments the checkout command. The PR fill workflow copies `Closes #<issue>`, labels, milestone, assignees and a Conventional Commit title from the issue into a new PR. No workflow creates branches or PRs. (Creating the branch from the status was rejected: project status changes do not trigger workflows, so it would need polling.)
- **Rationale:** GitHub issues are the backlog itself, so nothing has to be synchronised, and AI agents can edit them directly. Opening PRs from Actions needs a repository setting the team does not want and a PR with an empty start commit.
- **Consequences:** Someone with org access must add the `PROJECT_TOKEN` repository secret; until then cards are not moved, but the comment, assignment and PR filling still work. If a GitHub branch-name ruleset exists, its pattern must be updated to match `tools/check_pr.py`. ClickUp is no longer updated; old `PB-` ids remain in history and in older docs.
- **Docs updated:** `CONTRIBUTING.md`, `guidelines/git-workflow.md`, `process/development-process.md`, `.github/pull_request_template.md`, `.github/ISSUE_TEMPLATE/1-backlog-item.yml`, `.github/labels.yml`, `.github/workflows/issue-start.yml`, `.github/workflows/pr-fill.yml`, `tools/start_task.py`, `tools/fill_pr.py`, `tools/check_pr.py`.
- **Course documents affected (for humans):** the Initial Plan names ClickUp as the planning tool (§4.2).
- **Revisit when:** the team needs more than one project.
- **Supersedes / Related:** supersedes DEC-028 and the scope rule of DEC-035; related DEC-024, DEC-027, DEC-032.
- **Amendments:** 2026-11-12 — the PR fill workflow of point 4 is replaced by `tools/open_pr.py`, which the agent or developer runs after the first push (DEC-054). The rest of point 4 stands.

### DEC-051 — US-1.1: a render frame collects input first; raylib is built with custom frame control
- **Date:** 2026-11-12
- **Status:** Accepted
- **Decided by:** Işık Dönger   **Recorded by:** claude (US-1.1 thread)
- **Human's words:** "You can log the decision as accepted, push and then create the pr." (2026-11-12, after reviewing the US-1.1 change)
- **Proposed by:** claude (US-1.1 thread), from srs.fr.1.1
- **Context:** srs.fr.1.1 orders a normal-mode render frame as (1) collect keyboard input, (2) run the due ticks, (3) render, (4) present. Since PB-011 (DEC-046) the loop ran ticks, `beginFrame`, `renderFrame`, `endFrame`, and `RaylibWindow::endFrame()` called raylib's `EndDrawing()`, which presents, waits for the frame-rate cap and only then polls input. Input was therefore collected at the end of the previous frame, before the wait: the first frame's ticks saw no collected input, and input arriving during the wait reached the ticks one frame late. raylib cannot poll a second time at the start of the frame, because `PollInputEvents()` copies the current key state into the previous one and would erase the key-press edges of the first poll.
- **Options considered:**
  1. Keep `EndDrawing()` as it is and document that the poll at the end of frame N is step 1 of frame N + 1. No raylib change, but the order is only true by argument, cannot be seen in the interface or tested, and keeps up to one frame of extra input latency.
  2. Build raylib with `SUPPORT_CUSTOM_FRAME_CONTROL=1` (a documented raylib build flag; `config.h` honours a compile definition) and give `IWindow` an explicit `collectInput()`. `EndDrawing()` then only flushes the draw batch; `RaylibWindow` calls `PollInputEvents()` in `collectInput()`, and `SwapScreenBuffer()` plus the frame-rate wait in `presentFrame()`. raylib's own frame timing (`GetFrameTime()`, `GetFPS()`) is no longer updated; the engine does not use it (its loop measures time with `FrameClock`).
- **Decision:** option 2. `IWindow` has `collectInput()`, `beginFrame()` and `presentFrame()` (renamed from `endFrame()`); `Application` calls them in the srs.fr.1.1 order, and the game loop tests check that order.
- **Rationale:** the order of srs.fr.1.1 holds by construction and is tested; input is collected after the frame-rate wait, right before the ticks that use it.
- **Consequences:** raylib code outside `RaylibWindow` must present and poll itself: the PB-008 spike (`sandbox/src/box2d_raylib.cpp`) now calls `PollInputEvents()`, `SwapScreenBuffer()` and `WaitTime()` and measures its frame time with `GetTime()`. Zeynep Ertürk (`engine/rendering-raylib`) should still look at the window wrapper in the US-1.1 pull request. The warning of srs.fr.1.4 still goes to the standard error output until a logger and the Console exist; pause (srs.fr.1.3 "while not paused") is US-1.4.
- **Docs updated:** `architecture/engine-layer.md`, `testing/test-checklists.md`, `agents/state/handoff-log.md`, `agents/state/current-status.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** a raylib upgrade changes custom frame control, or the renderer moves off raylib.
- **Supersedes / Related:** DEC-033, DEC-046, DEC-047, R-4, srs.fr.1.1, srs.fr.5.1, US-1.1 (#41).

### DEC-052 — A decision is `Proposed` only while it waits for an answer in the conversation; a decision a PR carries is written `Accepted` and approved in the review
- **Date:** 2026-11-12
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)   **Recorded by:** claude (ci/131 thread)
- **Human's words:** "Change the workflow so that decisions are only logged as proposed when waiting for approval through the conversation. Otherwise it should be logged as approved and wait for approval in the review part. This change is not to allow for ai agents to make the decisions themself with bypassing the human!! This is to solve the requiring an additional commit to change the proposed log to accepted." (2026-11-12)
- **Context:** Agents wrote every decision their change carried as `Proposed`, even though the reviewer of the pull request approves or rejects it anyway. When the reviewer agreed, another commit was needed only to flip the entry to `Accepted` (for example DEC-046 and DEC-047 after PRs #35 and #37, and DEC-051 before PR #130 was opened).
- **Options considered:**
  1. Keep `Proposed` until a human approves, then commit the flip. Simple, but costs a commit and a review round for every accepted decision.
  2. Write the entry `Accepted` in the PR and make the review the approval step: the reviewer treats it as proposed, and the merge accepts it.
- **Decision:** option 2. `Proposed` means a question is open in the conversation and nobody has answered it. A decision the human made in the conversation is `Accepted`, with their words. A decision a pull request carries is also written `Accepted` (no extra marker, so nothing has to be removed at merge), is listed under "Decisions for review" in the PR body, and binds only once a human merges the PR. A rejected or changed entry is fixed on the branch before the merge. Humans still decide (DEC-017): an agent puts open choices to the human first, and an unlisted entry is not approved by the merge.
- **Rationale:** the review already is a human approval step, and every PR is merged by a human (DEC-025), so nothing reaches `main` as `Accepted` without a human. The flip commit added no information.
- **Consequences:** the PR template has a "Decisions for review" section that reviewers check (`process/code-review.md`). Entries may still change on their branch until the merge; once on `main` they are append-only as before.
- **Docs updated:** `history/decision-log.md` (header), `agents/templates/decision-entry.md`, `agents/playbooks/record-decision.md`, `agents/rules.md` (P-3, section D), `agents/AGENT-PROTOCOL.md` (steps 20 to 21a), `agents/model-compatibility.md`, `agents/communication-protocol.md`, `process/code-review.md`, `.github/pull_request_template.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** a decision that skipped the conversation turns out to need wider discussion than a review gives.
- **Supersedes / Related:** refines DEC-017 and DEC-025; related DEC-050.

### DEC-053 — AI agents ask before committing, not before pushing
- **Date:** 2026-11-12
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)   **Recorded by:** claude (ci/131 thread)
- **Human's words:** "Requiring approval before pushing should be removed. Because after commiting commits cannot be altered and changes will require new commit anyway so pushing isnt effective. Commits should require approval." (2026-11-12)
- **Context:** DEC-025 made agents ask before every push. By then the commit already exists, and since history is never rewritten (S-2), any requested change is a new commit whether or not the first one was pushed. The approval protected nothing and delayed CI and the draft PR.
- **Decision:** An AI agent shows the human its change and commits only after the human approves it. Once a commit is approved, the agent pushes it and opens or updates the draft PR without asking again. Merging `main` into the branch with no conflicts, or with only state and history files resolved by the rules of DEC-055, is committed without asking again; a merge that needed any other resolution is shown first. A human approves and merges every PR. Agents never push to `main`, force-push or rewrite history.
- **Rationale:** the approval belongs where the change becomes permanent, which is the commit.
- **Consequences:** CI runs and the draft PR exists as soon as the human approves the change.
- **Docs updated:** `guidelines/git-workflow.md`, `CONTRIBUTING.md`, `agents/AGENT-PROTOCOL.md` (step 23a), `agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** a pushed commit causes harm that an earlier approval would have stopped.
- **Supersedes / Related:** supersedes DEC-025; related S-2, DEC-054, DEC-055.

### DEC-054 — Agents open the draft PR with `tools/open_pr.py`; the PR fill workflow is removed
- **Date:** 2026-11-12
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)   **Recorded by:** claude (ci/131 thread)
- **Human's words:** "Pr should not be required to be opened manually. ... either after branch creation github actions push an initial commit ... or creation of both branch and pr should be moved to agents instead of github."; on Claude's recommendation of the second: "In point 2, I approve your proposal." (2026-11-12)
- **Context:** Since DEC-050 a developer opened each PR by hand and the PR fill workflow filled it, but agents already opened and filled their own PRs, so the workflow did nothing. GitHub cannot open a PR for a branch with no commits beyond `main`.
- **Options considered:**
  1. After the branch is created, a workflow pushes a "task started" commit and opens a draft PR. Needs the "Allow GitHub Actions to create pull requests" setting rejected in DEC-050 (or a personal token, which makes the token owner the PR author); a PR opened with the workflow token does not trigger CI or other workflows; every local branch falls behind its remote at once; and the start commit edits shared docs, which adds merge conflicts.
  2. The agent (or developer) opens the PR after the first push, with a local tool that fills it from the issue.
- **Decision:** option 2. `tools/open_pr.py` opens a draft PR for the current branch with `Closes #<issue>`, the issue's labels, milestone and assignees, and a Conventional Commit title; agents run it right after their first push. `.github/workflows/pr-fill.yml` and `tools/fill_pr.py` are removed. The Issue start workflow still runs on branch creation. No workflow creates branches, commits or PRs.
- **Rationale:** the PR is opened by the person (or the agent working for them), so authorship is right and CI runs; nothing needs a repository setting or a bot commit.
- **Consequences:** `docs`, `ci` and `chore` changes without an issue are named after their own PR number (`ci/131-update-agent-workflow`, PR title `ci(#131): Update agent workflow`, `no-issue` label, no `Closes` line); `open_pr.py` does this when the branch number has no issue (Işık Dönger, 2026-11-12: "make sure everything works with ci/pr_number-description branch name and ci(pr-number): description pr name"). A PR opened by hand is no longer filled; `pr-hygiene` (`tools/check_pr.py`) still fails it without a valid title and `Closes #<issue>`.
- **Docs updated:** `guidelines/git-workflow.md`, `CONTRIBUTING.md`, `agents/AGENT-PROTOCOL.md` (step 23a), `agents/state/current-status.md`, `tools/issue_ref.py`; DEC-050 amended.
- **Course documents affected (for humans):** none.
- **Revisit when:** humans keep opening PRs by hand and forgetting the fields.
- **Supersedes / Related:** replaces the PR fill part of DEC-050; related DEC-053.

### DEC-055 — Branches keep in step with `main` by merging it; collided ids are caught in CI; conflicting PRs are flagged
- **Date:** 2026-11-12
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)   **Recorded by:** claude (ci/131 thread)
- **Human's words:** "There should be addition to workflow to account for merge conflicts happening because of pr merges while working on the pr."; on Claude's proposal: "In point 3, I approve your proposal but I have a question. This does not solve merge conflicts after ready-for-review ... do you have any proposal to mitigate this." (2026-11-12). The conflict flag answers that question and is approved in the review of this PR.
- **Context:** PRs merged while another branch is open cause conflicts that the reviewer resolved during review, mostly in docs. Two branches that append to the same log can also merge without any git conflict and still give two entries the same id.
- **Decision:**
  1. Before starting, the agent lists open PRs and the files they touch and tells the human about overlap in code or design docs.
  2. The branch merges `origin/main` (never rebases) before every push, before ready for review and when flagged, then builds and tests again.
  3. In state and history files both sides are kept and the branch being synced renumbers its own colliding ids. Code and design-doc conflicts are resolved only when both sides fit together; otherwise the agent asks the human.
  4. `tools/check_ids.py` in the `docs` CI job fails on a duplicate DEC, HND, PRB, Q or TASK id, or a decision or problem entry missing from its index.
  5. The `Conflict flag` workflow (`tools/flag_conflicts.py`) runs after each merge to `main` and on pushes to PRs: a PR that conflicts with `main` gets the `needs-sync` label and one comment, and the label is removed once it no longer conflicts. The author syncs; the reviewer only re-checks the merge commit; a PR with `needs-sync` is not merged.
- **Rationale:** conflicts are found by the author, early and in small pieces, instead of by the reviewer at the end.
- **Consequences:** the `needs-sync` label is added to `.github/labels.yml`. The ruleset option "require branches to be up to date before merging" stays off unless the team turns it on.
- **Docs updated:** `guidelines/git-workflow.md` §4, `CONTRIBUTING.md`, `agents/AGENT-PROTOCOL.md` (steps 14a, 23a), `.github/labels.yml`, `.github/workflows/ci.yml`, `.github/workflows/conflict-flag.yml`.
- **Course documents affected (for humans):** none.
- **Revisit when:** conflicts still reach review regularly.
- **Supersedes / Related:** related DEC-053, DEC-054, P-6.

### DEC-057 — US-1.2: run options in `engine/core`, run errors end the run in the game loop, Editor parts wait for their stories
- **Date:** 2026-11-15
- **Status:** Accepted (carried by the US-1.2 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-1.2 pull request   **Recorded by:** claude (US-1.2 thread)
- **Human's words:** none yet; listed under "Decisions for review" in the PR.
- **Proposed by:** claude (US-1.2 thread), from srs.fr.1.7 to 1.11 and DEC-042
- **Context:** US-1.2 (#42) asks for srs.fr.1.7 to 1.11. Normal and headless mode (srs.fr.1.7) and closing the window (srs.fr.1.10) were built in PB-011 and PB-012. Missing were the command-line run mode and settings of a built game (srs.fr.1.8, 7.33), the fullscreen state of the standalone window (srs.fr.1.9) and the handling of unrecoverable run errors (srs.fr.1.11), which DEC-042 had already given the shape "throw `engine::RunError`, only the game loop catches it". The rest of those requirements needs Editor features that are other stories: the mode switch (srs.fr.17.19, US-17.3, not in Increment 1), Play mode and Error Pause (US-17.2, US-24.1), the Game view (US-20.1) and the project's Rendering settings (srs.fr.27.23, US-27.4).
- **Decision:**
  1. `engine/core/run_options.hpp` has `RunOptions` and `parseRunOptions()` for the options of srs.fr.7.33: `--headless`, `--max-ticks N` (1 to 1 000 000, default 10 000 in a headless run), `--seed S` (0 to 4 294 967 295, srs.fr.7.32) and `--input-recording F`. An unknown option or an invalid value gives an error naming the option; the caller writes it to the standard error output, runs no tick and exits non-zero. `parseRunOption()` reads one option, so an application with options of its own (the sandbox's `--fps`) can combine both. The built game (US-28.x) will use it; the sandbox uses it now. The editor does not take `--headless`: its mode comes from the mode switch.
  2. `--input-recording` is parsed, but the sandbox refuses it with "input recording playback is not built yet" and runs no tick, until playback (srs.fr.5.12 onwards) exists. The seed is parsed and printed; nothing draws random numbers until the gameplay generator (srs.fr.7.5) exists.
  3. `engine/core/run_error.hpp` has `engine::RunError` (a `std::runtime_error`). `Application::runOneTick()` is the only place it is caught. It writes `error: tick N: <message>` to the standard error output (there is no logger yet), runs no further tick, does not render or present the frame in progress, and `run()` returns exit code 1. The failed tick does not count as executed. Other exceptions are bugs and are not caught. This applies in headless mode and in normal mode outside the Editor; Error Pause in Play mode comes with US-17.2.
  4. `Application::outcome()` returns a `RunOutcome`: `NotRun`, `WindowClosed`, `MaxTicks` or `Error`, with the report names "Not run", "Window closed", "Max ticks" and "Error" (`runOutcomeName()`). The headless names follow srs.fr.7.16; `Stopped`, `Failure` and `Objective reached` come with US-7.2.
  5. `WindowConfig` has `fullscreen`, which `RaylibWindow::open` turns into raylib's `FLAG_FULLSCREEN_MODE`. Who fills it from the project's Rendering settings is US-27.4 and US-28.x.
  6. The sandbox gets `--seed`, `--input-recording`, `--fullscreen` and `--fail-at-tick N` (tick N throws `RunError`, so CI can check srs.fr.1.11 on a real process), and prints the run's mode, seed and outcome.
- **Rationale:** everything the engine needs for the two run modes is built and tested now, behind the interfaces the Editor and the built game will call, without building Editor features that belong to other stories.
- **Consequences:** srs.fr.1.8 (Editor mode switch), 1.9 (Rendering settings, Game view) and 1.11 (Error Pause in Play mode) stay partly open after US-1.2; the PR says which parts. A logger (Console, US-24.1) replaces the standard error output later.
- **Docs updated:** `architecture/engine-layer.md`, `testing/test-checklists.md`, `testing/headless-testing.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** the logger, Play mode or the build pipeline exists.
- **Supersedes / Related:** DEC-042 (item 8), DEC-046, DEC-047, DEC-048, US-1.2 (#42).

### DEC-058 — Agents ask before committing only on a member's computer; in a cloud copy they commit and push without asking
- **Date:** 2026-11-15
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager)   **Recorded by:** claude (US-1.2 thread)
- **Human's words:** "if worked on the local commit/pushes should ask for permissions. otherwise it should be auto commit/pushed" (2026-11-15)
- **Context:** DEC-053 made every agent ask before committing. Agents running in a cloud session work in their own clone of the repository: their commits change nothing on a member's computer and reach `main` only through a PR that a human reviews and merges, so the approval added a wait without protecting anything. An agent working on a member's own computer changes that member's working copy and local branches.
- **Decision:** An agent working on a member's own computer (folder access or a session on the device) shows the change and commits and pushes only after that member approves. An agent working in its own cloud copy of the repository commits and pushes to the story branch without asking, then opens or updates the draft PR with `tools/open_pr.py`. Everything else in DEC-053 stays: a merge of `main` that needed a resolution beyond the state and history file rules of DEC-055 is shown first; a human approves and merges every PR; agents never push to `main`, force-push or rewrite history.
- **Rationale:** the approval belongs where an agent's commit touches a member's own files; in a cloud copy the PR review is the approval step.
- **Consequences:** cloud agents' changes appear on the branch and in the draft PR as soon as they are built and tested.
- **Docs updated:** `guidelines/git-workflow.md` §1, `CONTRIBUTING.md`, `agents/AGENT-PROTOCOL.md` (step 23a), `agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** a cloud agent's push causes harm that an approval would have stopped.
- **Supersedes / Related:** refines DEC-053; related DEC-052, DEC-054, DEC-055, S-2.

### DEC-059 — US-1.3: the game loop runs the seven tick phases itself and gives every tick its input action state
- **Date:** 2026-11-16
- **Status:** Accepted (carried by the US-1.3 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-1.3 pull request   **Recorded by:** claude (US-1.3 thread)
- **Human's words:** none yet; listed under "Decisions for review" in the PR.
- **Proposed by:** claude (US-1.3 thread), from srs.fr.1.12 to 1.15, srs.fr.5.5 to 5.7, 5.11 and DEC-041, DEC-042
- **Context:** US-1.3 (#43) asks that every tick runs the same seven phases in the same order in normal and headless mode (srs.fr.1.12, 1.13), that the input application phase gives the tick the input action state of its input source (srs.fr.1.14) and that a frame without a tick still renders the last completed tick (srs.fr.1.15, already met in US-1.1). `ISimulation::runTick(tick)` left the phase order to whoever implements it, so nothing in the loop guaranteed it. `TickPhase` was only designed, inside `engine/ecs` (`ecs-api-design.md` §8), which does not exist yet. Nothing in the engine held input actions or input sources. Key bindings and the Input Map are US-5.1; focus loss is US-5.3; recordings are US-5.4.
- **Options considered:**
  1. Who runs the phases: (a) the game loop calls `ISimulation::runPhase(phase, context)` once per phase; (b) keep `runTick()` and let the ECS run its phases inside it. (a) is chosen: the loop owns the order, both modes reach the simulation through one function, and the ECS `SystemScheduler::runPhase()` maps onto it one to one.
  2. Where input transitions come from: (a) an `IInputSource` interface that the loop asks once per tick, with a `KeyboardQueue` for normal mode and `NoInputSource` for None; (b) pass input through `IWindow`. (a) is chosen: recordings and the agent (srs.fr.5.3, 5.11, 9.51) become sources too, and headless mode, which has no window, uses the same path.
- **Decision:**
  1. `engine/core/tick_phase.hpp` has `enum class TickPhase` (InputApplication, GameplayInput, PhysicsSyncIn, PhysicsStep, PhysicsSyncOut, GameplayRules, TelemetryRecording), `tickPhases` in execution order and `tickPhaseName()` with the names the schema uses. The ECS uses this type instead of defining its own.
  2. `ISimulation::runTick(tick)` is replaced by `runPhase(TickPhase, const TickContext&)`. `Application::runOneTick()`, the only function both modes use to run a tick, calls it for each phase of `tickPhases` in order. `TickContext` holds the tick number and the tick's `InputActionState`. The PhysicsStep phase is still called: the ECS-backed simulation steps the Physics Adapter there and runs no systems (DEC-041 said "the game loop calls `adapter.step(1/60)`"; the loop now does so through this call).
  3. A phase that throws `engine::RunError` ends the tick there: the later phases of that tick do not run and the tick is not counted (srs.fr.1.11 as in DEC-057).
  4. `engine/core/input_actions.hpp` has the Phase 1 actions of DEC-042 item 4 (`InputAction`: MoveUp, MoveDown, MoveLeft, MoveRight, Interact), `InputTransition` and `InputActionState`, whose `applyTick()` follows srs.fr.5.6 and 5.7. The Input Map (US-5.1, srs.fr.5.22 onwards) replaces the fixed list.
  5. `engine/core/input_source.hpp` has `IInputSource::takeTransitions(tick, out)`, `NoInputSource` and `KeyboardQueue` (srs.fr.5.5: transitions of frames that run no tick stay queued; the first tick afterwards takes them all). Before phase 1 of each tick, `Application` takes the transitions from the run's source and applies them to the run's `InputActionState`. `ApplicationConfig::inputSource` selects a source; without one, normal mode uses the keyboard queue (`Application::keyboardQueue()`) and headless mode uses None (srs.fr.7.3). While another source is active, the keyboard queue is emptied every render frame (srs.fr.5.11). A new run starts with nothing held and nothing queued.
  6. Nothing pushes keyboard transitions yet: turning raylib keys into actions needs the default bindings and the Input Map (srs.fr.5.1, 5.28; US-5.1). Focus-lost markers (US-5.3), recording playback (US-5.4) and the agent source come with their stories as `IInputSource` implementations or additions.
  7. The sandbox prints `tick phases run: N`, so CI checks seven phases per tick on a real process.
- **Rationale:** the phase order is fixed in one place that both run modes share, so they cannot drift apart, and every later input source plugs into the same tick input path.
- **Consequences:** `editor`, `sandbox` and the tests implement `runPhase()`. `ecs-api-design.md` §8 now points to `engine/core` for `TickPhase`. US-5.1 fills the keyboard queue from the window.
- **Docs updated:** `architecture/engine-layer.md`, `design/ecs-api-design.md`, `design/ecs-design.md`, `design/physics-adapter-design.md`, `testing/test-checklists.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** the ECS scheduler, the Input Map or recording playback is built.
- **Supersedes / Related:** DEC-041, DEC-042 (items 2, 4), DEC-046 (item 2), DEC-047, DEC-057, US-1.3 (#43).

### DEC-060 — US-1.4: pause, resume and step in the game loop
- **Date:** 2026-11-16
- **Status:** Accepted (carried by the US-1.4 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-1.4 pull request   **Recorded by:** claude (US-1.4 thread)
- **Human's words:** none yet; listed under "Decisions for review" in the PR.
- **Proposed by:** claude (US-1.4 thread), from srs.fr.1.16 to 1.18, 17.12 to 17.14, 24.6 and DEC-047
- **Context:** US-1.4 (#44) asks that a pause takes effect at the next tick boundary, drops the whole ticks still due and keeps the part of a tick (srs.fr.1.16), adds no real time while paused (srs.fr.1.17) and measures real time again from the resume, so the pause neither simulates paused time nor causes the slow-simulation warning (srs.fr.1.18). Step (srs.fr.17.14) runs one tick without the accumulator. The Pause and Step buttons, Ctrl+Shift+P and Ctrl+Alt+P belong to Play mode (US-17.2), and Error Pause to US-24.1; this story gives them the engine calls. `FixedTimestep` already holds only the part of a tick between frames: the whole ticks of a frame live in the loop's `FrameTicks`.
- **Options considered:**
  1. How the paused time is kept out: (a) keep reading the frame clock every frame, give the timestep nothing while paused, and on resume take off the part of the next frame time that passed before the resume; (b) restart the frame clock on resume. (a) is chosen: frame times stay true for FPS and render frame time, and `FrameClock::sinceFrameStart()` is the only addition.
  2. Where the pause is checked: (a) before every tick of a frame and once after the frame's ticks; (b) only between frames. (a) is chosen: srs.fr.24.6 needs a pause asked for inside a tick to stop the frame's remaining ticks.
- **Decision:**
  1. `Application::requestPause()` asks for a pause. The loop checks the request before each tick of a render frame and after the frame's ticks; at that boundary the pause takes effect: the frame's ticks that have not started are dropped (they are the accumulator's whole ticks) and `FixedTimestep` keeps the part of a tick. Render frames go on, collecting input and rendering the last completed tick.
  2. While paused, the frame clock is still read every frame, but `FixedTimestep::advance()` is not called, so no real time and no warning interval reach it.
  3. `resume()` ends the pause and stores `FrameClock::sinceFrameStart()`, the paused part of the next frame time, which the next frame takes off before it calls `advance()`. A `resume()` before the pause has taken effect cancels the request.
  4. `requestStep()` while paused counts one step; the next render frame runs one tick per step through `runOneTick()` and renders it, without calling the timestep. A step can reach `maxTicks` or throw `RunError` like any tick.
  5. The calls act only during a normal-mode `run()` and return false otherwise: headless runs have no Pause (srs.fr.17.28 enables it only in Play mode). A new run starts unpaused. They are called on the loop's thread, from input collection, from a tick or from rendering; the Editor's controls come with US-17.2 and Error Pause with US-24.1.
- **Rationale:** the timestep stays exact and unchanged: pause and step only decide whether it is called and with how much time, so no paused time and no rounding enter the accumulator.
- **Consequences:** Play mode's Pause, Step and the toolbar counter (US-17.2) and Error Pause (US-24.1) call these functions. The sandbox has no pause control.
- **Docs updated:** `architecture/engine-layer.md`, `testing/test-checklists.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** the Editor's Play mode controls or Error Pause are built, or the game loop moves to another thread than the Editor's UI.
- **Supersedes / Related:** DEC-047, DEC-057, DEC-059, US-1.4 (#44).

### DEC-061 — Agents do code work in a cloud copy by default, on a member's computer only when the work needs it
- **Date:** 2026-11-16
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager) asked for the rule; the wording below is for review in the ci/136 pull request   **Recorded by:** claude (ci/136 thread)
- **Human's words:** "Adding a rule when the agents work on the local and when work on the cloud." (2026-11-16)
- **Context:** Agents can work in two places: in their own cloud copy of `team1-sp/project` (a Claude Code cloud session), or on a member's own computer, through folder access or a Remote Control session. DEC-058 already says how commits differ between the two, but nothing said which place to pick.
- **Options considered:**
  1. Cloud copy by default — cheaper and faster to start, can build, run the tests, commit, push and open the PR itself; the member only runs `git pull`. Cannot reach files that live only on the member's computer, local tools or signed-in accounts.
  2. Member's computer by default — uses the member's own setup, but every commit and push waits for their approval (DEC-058), the computer must stay on, and the agent changes their working copy.
- **Decision:** Code and repository docs work happens in the agent's own cloud copy by default: build, test, commit, merge `origin/main`, push and open the draft PR there, without asking (DEC-058); the member then runs `git pull`. An agent works on a member's computer only when (a) the files live only there, such as the Word deliverables in `docs/deliverables` on the member's computer, (b) the work needs a tool, program or signed-in account that exists only there (Visual Studio, a Windows-only check, the member's GitHub or ClickUp login), or (c) the member asks for it. On the member's computer it prefers folder access for reading and editing files, uses Remote Control only to run commands there, and commits or pushes only after the member approves (DEC-058). In a cloud session `tools/open_pr.py` fails, because it uses `gh repo view` and GraphQL is blocked there (HTTP 403): the agent opens the draft PR with the GitHub `create_pull_request` tool, with the same title and body `open_pr.py` would build, then sets labels, milestone and assignee with `gh api -X PATCH repos/team1-sp/project/issues/<pr>`.
- **Rationale:** most work is code and docs in the repository, which the cloud copy handles end to end without waiting on anyone; the member's computer is used only for what nothing else can reach.
- **Consequences:** members `git pull` the branch to look at cloud work locally. Work that needs Windows-only checks still relies on CI's Windows job or a member's computer.
- **Docs updated:** `guidelines/git-workflow.md` §1, `agents/AGENT-PROTOCOL.md` (steps 5a, 23a), `agents/rules.md` (P-12), `CONTRIBUTING.md`, `agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** cloud sessions can run GraphQL (then `open_pr.py` works there too), or a cloud copy cannot build something the team needs.
- **Supersedes / Related:** related DEC-054, DEC-058.

### DEC-062 — The `Epic close` workflow closes an epic once all of its stories are done, and marks it `increment-done` while only later stories are left
- **Date:** 2026-11-16
- **Status:** Accepted
- **Decided by:** Işık Dönger (Project Manager), 2026-11-16, in the conversation (option 2 chosen); the rest of the details are for review in the ci/136 pull request   **Recorded by:** claude (ci/136 thread)
- **Human's words:** "Adding an action that auto closes user epic issues that are sub-issues are closed." (2026-11-16); on epics with later stories: chose "Keep open, add increment-done" (2026-11-16)
- **Context:** Epics (`EP-xx`, label `type:epic`) are parent issues whose stories are GitHub sub-issues (DEC-050). Stories close when their PRs merge; epics stayed open until someone closed them by hand (EP-01 was closed by hand on 2026-11-16). Stories not planned yet are a "Later stories" checklist in the epic's body, not sub-issues.
- **Options considered:**
  1. Close as soon as all sub-issues are closed, reopen by hand when a later story is planned — simple, but the board says the epic is done while SRS stories are still left, and Actions cannot trigger on a sub-issue being linked, so reopening cannot be automated reliably.
  2. Keep the epic open while unchecked later stories remain, and mark the in-between state with an `increment-done` label — the board stays honest, nothing has to be reopened, and a label needs no `PROJECT_TOKEN`.
  3. Same as 2 without a label — nothing shows that the epic has no planned work left.
- **Decision:** option 2. `.github/workflows/epic-close.yml` runs `tools/close_epics.py` when an issue is closed, reopened or edited: it checks the issue itself if it is an epic, then its parent (found with the sub-issues API). For an open `type:epic` issue with at least one sub-issue: while any sub-issue is open, it stays open without `increment-done`; when all are closed but the "Later stories" section still has unchecked items (items that only link an issue are not counted), it stays open and gets `increment-done`; when all are closed and no later stories are left, it is commented on and closed as completed (and the check goes one level up). Run by hand (`workflow_dispatch`, optional dry run), it checks every open epic. Closed epics are never reopened. It uses the workflow's own token; the project's built-in "Item closed" workflow moves the card to Done, so it needs no `PROJECT_TOKEN`.
- **Rationale:** an epic covers all of its SRS stories, so it is closed only when all of them are done; the label still shows that an Increment's part of it is finished.
- **Consequences:** converting a later story to a sub-issue edits the epic's body, which runs the check and takes the label off. An epic with no sub-issues never changes by itself. EP-01 (#40) was closed by hand on 2026-11-16 with US-1.5 still in its later stories; under this rule it would be open with `increment-done`, and the workflow leaves it closed unless someone reopens it.
- **Docs updated:** `guidelines/git-workflow.md` §1, `CONTRIBUTING.md`, `.github/labels.yml`, `agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** later stories are planned as sub-issues up front, or GitHub Actions can trigger on sub-issue links.
- **Supersedes / Related:** related DEC-050.

### DEC-063 — US-14.1: the Editor's main window with Dear ImGui
- **Date:** 2026-11-16
- **Status:** Accepted (carried by the US-14.1 pull request; binds once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (library choice, 2026-11-17); the rest by the reviewer of the US-14.1 pull request   **Recorded by:** claude (US-14.1 thread)
- **Human's words:** Işık Dönger, US-14.1 thread, 2026-11-17, after seeing the themed editor: "okey it looks good. then I approve ImGui+rIlmGui."

- **Proposed by:** claude (US-14.1 thread), from srs.fr.14.1 to 14.6, 14.12 to 14.27, 15.15, 15.22 and the B-01, C-01 and D-01 to D-09 frames
- **Context:** US-14.1 (#77) asks for the main window with the menu bar, toolbar, the Default panel layout and the status bar (srs.fr.14.1), the project and scene in the title with "*" for unsaved changes (14.2), the unsaved-changes check before closing (14.3), the nine menus (14.4), disabled items in muted text with no hover effect (14.5) and Ctrl/Cmd shortcuts (14.6). raylib draws shapes and text but has no menus, tabs or docking, and no UI library had been chosen (tech-stack.md). Later stories need tab docking, splitting and floating panels (srs.fr.14.12 to 14.15). No project, scene or Unsaved Changes dialog (F-01) exists yet.
- **Options considered:**
  1. UI library: (a) Dear ImGui, docking branch, with the rlImGui backend for raylib; (b) raygui, raylib's own immediate-mode GUI; (c) our own widgets drawn with raylib. (a) is chosen: menus, disabled items, tabs and the dock builder are built in, and the docking stories reuse them; (b) and (c) have no menus or docking. The choice was offered to the human with (a) recommended.
  2. Where the backend lives: rlImGui includes raylib.h, so it is built in `engine/rendering-raylib` (R-4); the editor uses only `imgui.h`.
  3. What a not-yet-built menu item does: (a) show it disabled; (b) leave it out. (a) is chosen: the menus match D-01 to D-09 now, and srs.fr.14.5 already says an item is disabled while its condition is not met.
- **Decision:**
  1. Dear ImGui v1.93.0-docking and rlImGui (commit 5c17e70, no release tags) are fetched by `cmake/Dependencies.cmake` only when raylib is on. `imgui` is a static library target of the core files; `rlimgui` is built in `engine/rendering-raylib` without our warning flags, with the icon font left out. `engine::rendering_raylib::ImGuiRenderer` is the `IFrameRenderer` that owns the Dear ImGui context: it creates it in the first render frame, measures the frame time itself (custom frame control, DEC-051, leaves raylib's frame time unset) and releases it in `releaseGraphics()`.
  2. `editor_core` (always built, linked by the tests) holds the window-free parts: `Command` (label, shortcut, enabled condition, action), `shortcutText()` with Ctrl on Windows and Cmd on macOS (srs.fr.14.6; Exit is Alt+F4 / Cmd+Q, srs.fr.15.15), the nine menus and the C-01 toolbar from `buildMainMenu()` and `buildToolbar()`, and `EditorSession` with the project, active scene, unsaved items (srs.fr.15.24), the window title (srs.fr.14.2: "Aegis Editor 0.1 — <project> — <scene>*", following B-01) and `confirmClose()`.
  3. A command without an enabled condition is a feature not built yet and is drawn disabled (srs.fr.14.5); an empty submenu (Open Recent) is disabled too. Enabled now: File > Exit and Window > General's six panels (Ctrl+1 to Ctrl+6). The toolbar is all disabled until the Scene view and Play mode stories.
  4. `MainWindowView` (editor, Dear ImGui) draws the menu bar, the toolbar and the status bar as viewport side bars and the panels in a dock space with the Default layout of srs.fr.14.1, built with the dock builder at start: Hierarchy left, Scene and Game centre, Inspector right, Project and Console bottom. No imgui.ini is written until the layout stories save layouts. Enabled commands also run from their shortcuts.
  5. `engine/core`: `ApplicationConfig::confirmClose` is asked when the user asks to close the window and can keep it open; `Application::requestClose()` ends a normal-mode run after the render frame (File > Exit, after its own check); `Application::setWindowTitle()` and `IWindow::setTitle()` change the title; `WindowConfig::escapeClosesWindow` lets the Editor keep Escape (Stop Headless Run, D-06); `IFrameRenderer::releaseGraphics()` runs right before the window closes.
  6. `EditorSession::confirmClose()` returns true with nothing unsaved. With unsaved items it keeps the Editor open and flags a request for the Unsaved Changes dialog (F-01), which closes the Editor itself when it comes with US-15.x. Stopping a simulation operation first (srs.fr.15.25) comes with Play mode.
- **Rationale:** Dear ImGui is the common choice for engine editors, covers srs.fr.14.5 and the later docking requirements out of the box, and keeps raylib inside its adapter target. Keeping the menu model and session out of Dear ImGui lets the tests check srs.fr.14.2 to 14.6 without a window.
- **Consequences:** two new pinned dependencies (changing their versions is a decision, coding-standards §6). The Editor has no project until the Project Hub (US-13.x), so it shows "No project open". Fonts and colours follow in DEC-064. Docking by drag, floating panels and saved layouts (srs.fr.14.12 to 14.27) build on this dock space.
- **Docs updated:** `architecture/tech-stack.md`, `architecture/engine-layer.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** panels in separate operating-system windows are wanted again (rlImGui has no multi-viewport support, DEC-065).
- **Supersedes / Related:** DEC-033, DEC-048, DEC-051, US-14.1 (#77).

### DEC-064 — US-14.1: the Editor's theme follows the Figma design
- **Date:** 2026-11-16
- **Status:** Accepted (carried by the US-14.1 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-14.1 pull request   **Recorded by:** claude (US-14.1 thread)
- **Human's words:** Işık Dönger, US-14.1 thread, 2026-11-17: "first build on top of the already built ImGui and adds the theme to make it look like the figma design so I can see how far off it will be."
- **Proposed by:** claude (US-14.1 thread), from the B-01, B-02 and C-01 frames and the palette of `aegis-figma-update-6`
- **Context:** the first version used Dear ImGui's stock dark style and its ASCII-only pixel font, so it looked unlike the design. The design uses Inter (Regular, Semi Bold) and JetBrains Mono, a grey palette with a #3a79bb accent, 3 px corners and icons on the toolbar.
- **Options considered:**
  1. Fonts: (a) commit the three TTF files (about 1.1 MB, SIL Open Font License) and embed them in the executable; (b) download the release archives at configure time (Inter's is 34 MB); (c) load them from files beside the executable. (a) is chosen: it builds offline, keeps `editor.exe` a single file, and `.gitattributes` already treats `*.ttf` as binary assets.
- **Decision:**
  1. `editor/assets/fonts/` holds Inter 4.1 Regular and Semi Bold and JetBrains Mono 2.304 Regular with their licenses and a README naming the sources. `cmake/EmbedFile.cmake` (`embed_file()`) turns each into a generated C++ array linked into `editor`.
  2. `editor/src/theme.cpp` (`applyTheme()`) loads the fonts at 13 px and sets Dear ImGui's colours and sizes from the design's palette: panels #282828, bars #232323, tabs #2d2d2d / #3c3c3c with a #3a79bb top line, selection #2c5d87, text #e6e6e6, 3 px corners. `ImGuiRenderer` takes a setup callback for this and scales fonts and sizes by the display's DPI scale.
  3. rlImGui's Font Awesome 6 icons are turned back on and merged into Inter Regular; the toolbar uses them, laid out as in C-01 (tools left, mode switch, run buttons and tick counter centre, AI Assistant and Layout right). The status bar shows the mode, the FPS and the AI service state (offline) at the right.
  4. Dear ImGui's dock window-menu button is hidden; the design's ⋮ menu (E-07) comes with the docking stories.
- **Rationale:** shows how close Dear ImGui gets to the design (asked by the human) with styling only, no custom widgets.
- **Consequences:** the window's title bar stays the operating system's, not the design's custom one. Disabled controls are drawn at 45 % opacity (srs.fr.14.5), so the toolbar looks fainter than the design, which shows them enabled.
- **Docs updated:** `editor/assets/fonts/README.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none.
- **Revisit when:** the design changes its fonts or palette, or a light theme is wanted.
- **Supersedes / Related:** DEC-063, US-14.1 (#77).

### DEC-065 — srs.fr.14.15: floating panels stay inside the main window
- **Date:** 2026-11-17
- **Status:** Accepted
- **Decided by:** Işık Dönger   **Recorded by:** claude (US-14.1 thread)
- **Human's words:** US-14.1 thread, 2026-11-17: "I also decide changing srs.fr.14.15 wording to floating panel inside the main window."
- **Proposed by:** claude (US-14.1 thread)
- **Context:** srs.fr.14.15 said that a panel tab dragged outside the main window becomes a floating window. With Dear ImGui and rlImGui (DEC-063) that needs multi-viewport support, which rlImGui lacks because raylib manages one window. The options put to the human were (a) reword the requirement to a floating panel inside the main window, (b) replace rlImGui with Dear ImGui's GLFW and OpenGL backends (about 3 to 5 days, more risk on macOS), (c) leave the requirement out of scope.
- **Decision:** (a). srs.fr.14.15 now reads: "When the user drags a panel tab out of its dock and drops it where no dock accepts it, the Editor shall show the panel as a floating panel inside the main window." Dear ImGui's docking already behaves this way.
- **Rationale:** costs nothing, keeps the requirement testable and keeps option (b) open for a later increment.
- **Consequences:** the docking story that holds srs.fr.14.15 is met by Dear ImGui's floating docked windows. A panel cannot be moved to another monitor without the main window spanning it.
- **Docs updated:** `history/decision-log.md`. Agents in this repository do not change the SRS or other deliverables in team1-sp/docs; the team updates the SRS wording there.
- **Course documents affected (for humans):** SRS A, srs.fr.14.15 (Section 6.1).
- **Revisit when:** separate operating-system windows are wanted, which needs option (b).
- **Supersedes / Related:** DEC-063.

### DEC-066 — US-14.2: the status bar shows the Editor's state from a window-free model
- **Date:** 2026-11-17
- **Status:** Accepted (carried by the US-14.2 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-14.2 pull request   **Recorded by:** claude (US-14.2 thread)
- **Human's words:** Işık Dönger, US-14.2 thread, 2026-11-17: "Can you start on the US-14.2."
- **Proposed by:** claude (US-14.2 thread), from srs.fr.14.7 to 14.11 and the status bars of the B-01, B-02, B-04, B-08 and C-08c frames and the B-01 and D-06 spec cards
- **Context:** US-14.2 (#78) asks the status bar for the last Console message (14.7), the mode, FPS and entity count (14.8), the AI service dot (14.9), a red REC while telemetry records (14.10) and the active debug flags in orange (14.11). None of the sources exist yet: the Console log is US-24.1, Play mode EP-17, scenes and entities EP-02/EP-18, the AI service settings US-33.5, the Telemetry panel EP-30 and debug flags EP-12. The design shows no frame with debug flags on, and none with an empty message.
- **Options considered:**
  1. Click targets that are not built yet (Project Settings F-04, the Telemetry panel): (a) keep the item visible but not clickable until its story, like a disabled menu item (srs.fr.14.5); (b) add empty action methods now. (a) is chosen: no dead calls.
  2. Where the debug flags go: (a) first in the right-hand group, before REC; (b) in the message area. (a) is chosen: the message area changes with every log line, so the flags would be hidden.
- **Decision:**
  1. `editor_core` gets `EditorStatus` (last Console message, `EditorMode` Edit/Play/Paused/Headless, headless ticks per second, optional entity count, `AiServiceState` and service name, telemetry recording, active debug flag names) and `buildStatusBar()`, which turns it into a `StatusBar`: the message at the left and, at the right, debug flags, REC, mode, FPS, entities and AI service, in this order. Each `StatusItem` has its text, a muted or warning colour, an optional dot and a `Command` for its click. The stories that own each source fill `EditorStatus`; the Editor owns one in `main.cpp`.
  2. Texts follow the design: "Edit mode", "Play mode", "Paused", "Headless run"; "FPS —" in Edit mode, the render frame rate in Play mode and while paused, "FPS 2 840 ticks/s" in a headless run; "Entities 24", "Entities —" with no scene; "AI service: offline" (grey #6a6a6a dot), "AI service: connected" or "AI service: local · connected" (green #6bcb3c dot); "REC telemetry" with a red #e04a4a dot; flag names joined by commas in #e0b03c. Numbers are grouped in threes with a space. No message is shown while the Console has none.
  3. Clicking the message opens the Console panel (srs.fr.14.7). The AI service and REC items name their targets but stay unclickable until US-33.5 and EP-30 add them. A clickable item highlights under the mouse, shows a hand cursor and its target as a tooltip. A message too long for the room left is cut with "...".
  4. `MainWindowView` draws the bar 22 px high in #2a2a2a with a #1a1a1a line above and #a8a8a8 text, from the B-01 palette.
- **Rationale:** the tests check srs.fr.14.7 to 14.11 without a window, and each later story only sets one field.
- **Consequences:** a fresh Editor shows "Edit mode · FPS — · Entities — · AI service: offline" and no message. srs.fr.14.9 and 14.10's clicks are met once US-33.5 and EP-30 enable them.
- **Docs updated:** `agents/state/current-status.md`, `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this follows SRS 6.1.
- **Revisit when:** the design adds a frame with debug flags on, or the Console story wants severity icons in the status bar.
- **Supersedes / Related:** DEC-063, DEC-064, US-14.1 (#77), US-14.2 (#78).

### DEC-067 — US-11.2 uses a read-only assistant core, AgentBridge streaming and user-local chats
- **Date:** 2026-11-22
- **Status:** Accepted (carried by the US-11.2 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-11.2 pull request   **Recorded by:** codex/gpt-5/us112
- **Context:** US-11.2 (#72) requires a read-only assistant, manual Semantic Graph design
  suggestions, configured gRPC responses through AgentBridge, cancellation and user-local chat
  persistence. `main` had only the transport-neutral synchronous playtest `AgentBridge`; the
  Semantic Graph, project path service, assistant core and production gRPC contract did not exist.
  The issue explicitly permits only the smallest stable interfaces for those gaps and excludes the
  chat UI (#119), grounded diagnosis (#71) and settings UI (#121).
- **Options considered:**
  1. Assistant placement: (a) a window-free top-level C++ `assistant/` target above the bridge and
     Semantic layer seams; (b) put orchestration in `editor_core`; (c) put it only in the Python AI
     service. (a) keeps the product layer independent from the UI while the configured C++ client can
     call the separate Python service. (b) couples the layer to the Editor and (c) cannot enforce the
     local client-side read-only/storage boundary.
  2. Responses: (a) server-streaming `Answer` returning text chunks, opaque citations and category
     names, with cancellation on the stream; (b) a unary answer. (a) preserves partial answers and
     maps Stop to gRPC `ClientContext::TryCancel()` without a second transport.
  3. Project paths: (a) inject `UserProjectPaths::userLocalArea()` and append
     `assistant/chats`; (b) invent a concrete hidden-directory name now. (a) makes shared settings
     unreachable and leaves the concrete cross-platform project layout to its owning story.
- **Decision:**
  1. `aegis::assistant` is a window-free C++ target. `ReadOnlyAssistant` receives only a const
     `SemanticGraphView`, read-only `DataTransmissionPolicy`, `AgentBridge` and `ChatStore`; it
     receives no engine state, project-source writer or general project filesystem interface and
     rejects disallowed data categories before starting the bridge. Design suggestions are
     `MessageContent::DesignSuggestion` text with no apply operation.
  2. The production `AgentBridge` protobuf service has the existing `Exchange` RPC and a
     server-streaming `Answer` RPC. The transport-neutral C++ interface exposes a cancellable
     `AssistantResponseStream`; optional `engine::bridge_grpc` owns all gRPC/protobuf types and maps
     cancellation to `TryCancel()`. Default builds keep communication dependencies out (DEC-038).
  3. Chat format `AEGIS_CHAT 1` stores every message's role, state, content kind, text, citations and
     string data-category names under `<userLocalArea>/assistant/chats`. Saves replace valid files
     through temporary/backup paths and refuse to overwrite corrupt or unsupported data.
- **Rationale:** This is the smallest vertical slice that enforces every US-11.2 boundary while
  leaving the UI, evidence gathering, citation semantics, service/model settings and concrete
  project-local directory policy to their owning stories.
- **Consequences:** The future project layer supplies `UserProjectPaths`; the Semantic layer
  implements the read-only view; #121 supplies a validated address/model and constructs the gRPC
  bridge; #119 runs/cancels operations and displays persisted history; #71 interprets structured
  citations. New citation kinds and data categories require no format change because their values
  are stored as strings.
- **Docs updated:** `architecture/ai-assistant-layer.md`, `architecture/semantic-layer.md`,
  `architecture/tech-stack.md`, `guidelines/repository-structure.md`,
  `testing/test-checklists.md`, `agents/state/task-board.md`, `agents/state/current-status.md`,
  `agents/state/handoff-log.md`.
- **Course documents affected (for humans):** none; this implements SRS A srs.fr.11.8–11.12.
- **Revisit when:** #71 fixes concrete citation schemas, the project-local path owner defines the
  directory layout, or AgentBridge streaming/deadline evidence requires a wire revision.
- **Supersedes / Related:** DEC-001, DEC-038, DEC-039, DEC-045, TASK-020, US-11.2 (#72).

### DEC-068 — US-24.1: structured Console logging and navigation contracts
- **Date:** 2026-11-22
- **Status:** Accepted (carried by the US-24.1 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-24.1 pull request   **Recorded by:** codex/gpt-5/104-console
- **Proposed by:** codex/gpt-5/104-console, from srs.fr.24.1 to 24.11 and issue #104
- **Context:** The Editor had an empty Console panel and `EditorStatus.lastConsoleMessage`, while `Application` wrote warnings and errors directly to stderr. US-24.1 needs one structured entry format, non-destructive view operations, Error Pause through the existing game loop, Clear on Play before US-17.2's controller exists, and testable source/entity activation before the related Preferences and Hierarchy stories exist.
- **Options considered:**
  1. Store Console entries in the ImGui view, or own them in a window-independent `ConsoleModel`. The model is chosen so headless tests cover all state and projection behavior.
  2. Collapse by message text alone, or require every structured field to match. Full equality is chosen so messages at different ticks or with different stacks, sources or entities never lose important inspection context.
  3. Search with exact case, or ignore case. Case-insensitive substring search is chosen to match the Hierarchy search rule and normal editor search behavior.
  4. Call operating-system/editor and selection code directly, or inject interfaces. `IExternalCodeEditor` and `IEntityNavigator` are chosen; the production launcher runs the configured command without a shell and entity navigation updates shared selection state.
- **Decision:** `engine::LogEntry` is the canonical owning record: severity, complete message, optional tick, stack trace, source location and entity. `ConsoleModel` owns entries in insertion order on the Editor/game-loop thread, supplies counters and index-based filtered/collapsed rows without mutating entries, updates `EditorStatus`, and exposes `onPlayStarted()`/`onPlayStopped()` until #85 connects the final Play controller. Collapse compares every `LogEntry` field and search is a case-insensitive substring of the message. The first ticked Error of a Play run calls an injected callback wired to `Application::requestPause()`.
- **Rationale:** this keeps Dear ImGui out of state/filtering tests, preserves all diagnostic context, reuses the accepted tick-boundary pause mechanism, avoids global mutable logger state and prevents tests from opening external applications.
- **Consequences:** `ApplicationConfig::logSink` optionally receives structured entries and stderr remains the fallback for command-line/headless use. The Editor's external code-editor command defaults to `code` and can be set with `AEGIS_CODE_EDITOR`; it receives `--goto file:line`. US-17.2 (#85) must call the two lifecycle methods at its existing Play transition, and future Hierarchy/Inspector/Scene work observes `EntityNavigation::selectedEntity()`.
- **Docs updated:** `design/console-logging.md`, `architecture/engine-layer.md`, `guidelines/repository-structure.md`, `testing/test-checklists.md`, agent state and handoff.
- **Course documents affected (for humans):** none; this implements SRS A srs.fr.24.1 to 24.11.
- **Revisit when:** US-17.2 introduces the Play controller, Project Preferences owns the editor command, or entity selection gains scene-qualified/stable references.
- **Supersedes / Related:** DEC-057, DEC-060, DEC-063, DEC-066, TASK-021, GitHub #104, #85, #88, #123.

### DEC-069 — US-33.5 uses a window-free settings controller and AgentBridge service discovery
- **Date:** 2026-11-22
- **Status:** Accepted (carried by the US-33.5 pull request; binds once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-33.5 pull request   **Recorded by:** codex/gpt-5/121-ai-privacy
- **Context:** US-33.5 (#121) needs independently testable address validation, asynchronous health
  and model discovery, address-race protection, privacy policy and per-user project persistence.
  Merged #141 supplied an address-bound `AgentBridge` answer stream but no health or model operation.
  The general Project Settings framework, Project Hub and per-question consent dialog are separate
  stories.
- **Options considered:**
  1. Call gRPC from Dear ImGui, or extend the transport-neutral AgentBridge seam. The seam is chosen
     so UI/model tests use fakes and protocol types remain inside the optional transport target.
  2. Let asynchronous callbacks mutate controller state, or poll typed completions carrying request
     identifiers and addresses. Polling is chosen so mutations stay on the UI thread and stale
     completions are deterministically rejected.
  3. Store these values with shared project settings, or under an injected current-user project
     area. The user-local area is required by srs.fr.33.57 and prevents privacy choices from entering
     version control.
- **Decision:** `AiPrivacySettingsController` owns all window-independent state and persists
  `AEGIS_AI_PRIVACY 1` beneath `<user-local-project>/settings/ai-privacy.settings` through temporary
  and backup replacement. `AiPrivacySettings` implements #72's `DataTransmissionPolicy` and exposes
  per-category consent need for #120. `AgentBridge` adds synchronous, deadline-taking
  `checkHealth()` and `listModels()` operations; `AgentBridgeRequestRunner` executes them
  asynchronously through an injected address-bound bridge factory and clock. The production bridge
  uses wire-compatible `grpc.health.v1.Health/Check` plus `AgentBridge.ListModels`; UI code sees only
  transport-neutral results. Dear ImGui renders the controller and the Edit menu, AI menu and status
  bar share one availability-checked action.
- **Rationale:** this is the smallest complete slice that keeps protocol code out of the UI, makes
  every timing/race transition fakeable, reuses #72's service boundary and stores no credentials.
- **Consequences:** Project-opening code supplies the user-local project root and a production bridge
  factory when that lifecycle lands. #120 reads `requiresConsent()` but owns the general send/dialog
  sequence. A successful health check triggers a fresh five-second model-list request; changing the
  address clears the model/connection and both address-bound permissions.
- **Docs updated:** `design/ai-privacy-settings.md`, `architecture/ai-assistant-layer.md`,
  `guidelines/repository-structure.md`, `testing/test-checklists.md`, agent state and handoff.
- **Course documents affected (for humans):** none; this follows srs.fr.33.28–33.33, 33.57 and
  srs.nfr.4.11.
- **Revisit when:** Project Hub supplies default service addresses, the cross-platform project path
  owner standardizes the concrete user-local root, or #120 connects the send pipeline.
- **Supersedes / Related:** DEC-038, DEC-045, DEC-067, TASK-022, GitHub #121, #120.

### DEC-070 — US-11.1: grounded answers, typed citations and an AgentBridge decorator
- **Date:** 2026-11-22
- **Status:** Accepted (part 1 decided in the conversation; parts 2–6 carried by the US-11.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** ardasaritas (part 1, in the US-11.1 agent session, 2026-11-22); the reviewer of the US-11.1 pull request (parts 2–6)   **Recorded by:** claude-code/opus-5.5/us111
- **Human's words:** asked how to proceed because #72's `AssistantRequest` has no field for evidence, attached context or earlier messages and `ReadOnlyAssistant` persists citations as they stream, the human chose "Decorator, no API change".
- **Context:** US-11.1 (#71) needs grounded answers with structured citations (srs.fr.11.1–11.7). DEC-067 left citation semantics, evidence and diagnosis to #71 and fixed the AgentBridge request as `question`, `semanticGraphStructure` and `dataCategories`. `main` has no Semantic Graph, telemetry recording, debug flags or EP-33 context items yet. The task forbids changing the shared #72 APIs concurrently.
- **Options considered:**
  1. Transport of grounded context: (a) an `AgentBridge` decorator that fills the existing `semanticGraphStructure` string with a versioned grounded-context document and filters the response stream; (b) stop and ask for new `AssistantRequest`/proto fields and a `ReadOnlyAssistant` hook; (c) domain logic only, no transport. (a) delivers every criterion without editing a shared header or the proto.
  2. Citation form: (a) typed C++ values serialised as fixed-order `key=value` lines under the kinds `state`, `entity`, `source`; (b) parse citations from answer text. (a) keeps citations as data (DEC-067 stores kind/payload strings).
  3. Evidence access: (a) narrow const query interfaces (`SemanticGraphQuery`, `RunTelemetryQuery`, `AssetCatalogQuery`, `ProjectSourceReader`) returning copies; (b) give the assistant engine or recording objects. (a) keeps the assistant read-only (DEC-067) and testable with fakes.
- **Decision:**
  1. `GroundedAgentBridge` decorates the configured `AgentBridge` for one question: it puts the `AEGIS_GROUNDED_CONTEXT 1` document in `semanticGraphStructure`, streams the deterministic diagnosis first, passes only AI-service citations that decode as typed citations and match the retrieved evidence (re-encoded canonically, the rest counted in a note), keeps only data categories the request carried, and refuses a request for another question. `GroundedAssistant::ask()` drives it through `ReadOnlyAssistant`, so cancellation and `ChatStore` persistence are #72's.
  2. Citations: `StateCitation{run, Start | tick}`, `EntityCitation{id, name, source scene, runtime-created, optional run with optional Start | tick}`, `SourceCitation{attached file, line from 1, content hash}`. Payloads: `run=…`/`point=start|tick:N`; `id`, `name`, `scene`, `runtime`, optional `run`, `point`; `file`, `line`, `hash`. Values escape only `%`, LF, CR. Decoding is strict. Start is never tick 0.
  3. Content hash: `sha256:` + 64 lowercase hex digits of the file bytes at question time, from a local FIPS 180-4 implementation (no new dependency, S-5).
  4. Context and consent: only the question, earlier messages of the chat, and the attached items are read. An attached item whose data category the policy does not allow, a Source code path outside `Scripts/` (or with `.`/`..`/empty segments, backslash, drive or absolute prefix), an unreadable file or more than 200 KB of sources refuses the whole question before anything is sent. Earlier messages carrying a now-denied category become `[earlier message left out: contains <category>]`; included messages pass their categories on (srs.fr.33.46, 33.56, 33.59). Categories: `semantic-graph`, `telemetry` (Last run, event nodes, collided with / triggered edges, run log entries), `source-code` (Source code, file names in graph nodes, script assets, stack traces). Last run defaults to the last 600 ticks; Start records are always kept.
  5. Debug flags (srs.fr.11.3): a flag is named as the cause only when the report does not say "not applied", its debug-injection record exists, and a retrieved record shows its effect: a position sample of another entity inside a removed collider's unrotated bounds (no collider, out of bounds); an `UnlockedEvent` for the target whose `requiredItem` is not in `inventory` (unlock without item); an event involving an added ring obstacle and another entity (unreachable objective). Otherwise the answer says not applied, not recorded, not exercised, or that the needed records are missing.
  6. A sampled value change is attributed only to a recorded write in the interval; declared writers of the component become a hypothesis prefixed "Hypothesis (not established by the evidence):", and the missing write record is named.
- **Rationale:** every #71 criterion is met with the #72 seams unchanged; the deterministic part makes the debug-flag and abstention rules testable without a model.
- **Consequences:** the Python AI service (later story) reads the grounded document from `semantic_graph_structure` and returns citations in the payload form above. If the wire later gets dedicated context fields, only `GroundedAgentBridge` changes. The Semantic layer, telemetry recording, asset catalogue and EP-33 chips implement the query seams and context items in their stories; until then they are exercised with fakes. Field-by-field removal of denied data (srs.fr.33.54), consent dialogs and request preview UI remain EP-33/#121.
- **Docs updated:** `architecture/ai-assistant-layer.md`, `architecture/semantic-layer.md`, `guidelines/repository-structure.md`, `testing/test-checklists.md`, `agents/state/task-board.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`, `history/problem-log.md`.
- **Course documents affected (for humans):** none; this implements SRS A srs.fr.11.1–11.7.
- **Revisit when:** the AgentBridge request gains structured context fields, the telemetry recording defines its record schema (srs.fr.8.29), or the demo game fixes the event and payload names used for unlocks and collisions.
- **Supersedes / Related:** DEC-038, DEC-067, DEC-069 (US-33.5 settings and `checkHealth()`/`listModels()`), TASK-020, TASK-023, US-11.1 (#71), #119, #121.

### DEC-071 — US-33.2: AI Assistant chat state, sending seam and threading
- **Date:** 2026-11-22
- **Status:** Accepted (part 1 decided in the conversation; parts 2–6 carried by the US-33.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** ardasaritas (part 1, stacking on the open #71 and #118 PRs, in the US-33.2 agent session, 2026-11-22); the reviewer of the US-33.2 pull request (parts 2–6)   **Recorded by:** claude-code/opus-5.5/119-chat
- **Human's words:** asked whether to wait for PRs #144 and #145 or build on them, the human answered "they are done, let's stack, continue".
- **Context:** US-33.2 (#119) needs the composer, Stop, chips, New Chat and History (srs.fr.33.5–33.12) over #71's `GroundedAssistant`/`ContextItem`, #72's `AnswerOperation`/`ChatStore` and #118's panel, without changing those interfaces. `AnswerOperation::run()` blocks while it writes the answer into the shared `Chat` under a private mutex, so another thread cannot safely read that message while it streams. #118's `IConsentAwareQuestionSender` returns nothing and carries only Selection and Last run, so it cannot report a rejection or a running answer.
- **Options considered:** (a) a new editor-owned sending seam returning a running-answer handle, worker thread per answer, draw the running answer only after it ends; (b) ask #72 for a thread-safe answer snapshot to show text while it streams; (c) extend #118's sender. (a) meets every criterion without touching shared headers; live streaming text is not one of srs.fr.33.5–33.12.
- **Decision:**
  1. Stack #119 on the open #71 (#144) and #118 (#145) branches; #144 has since merged.
  2. `AssistantChat` in `editor_core` owns the draft, chips, open chat and History; Dear ImGui only draws it. It sends only through `IChatQuestionSender`; production `GroundedChatQuestionSender` calls `GroundedAssistant::ask()` and runs the returned `AnswerOperation` on its own thread; Stop calls `AnswerOperation::cancel()` once. One answer at a time; New Chat and History wait until it ends.
  3. While an answer runs, the panel draws every message except the one being written, with a spinner and Stop; the full answer (or the stopped part) appears when the operation ends.
  4. Whitespace-only messages are empty. A rejected send keeps the draft and chips; a successful send clears the draft and keeps the chips for the next question. An entry point's Selection replaces only the Selection chip.
  5. A chip's size is `renderContextDocument()` with the item minus without it, both with an empty diagnosis (US-11.1 rewords its diagnosis when evidence is attached, which would hide the item's bytes). Measuring ignores the data-sharing policy because nothing is sent.
  6. History lists the chats of the current Editor session and reopens them with `ChatStore::load()`; citations stay `{kind, payload}` and are decoded only for display.
- **Rationale:** every criterion is met with #71, #72 and #118 interfaces unchanged and the state model testable without a window.
- **Consequences:** live streaming text needs a thread-safe answer snapshot on `AnswerOperation` (a #72 change). Listing chats saved in earlier Editor sessions needs a `ChatStore` listing operation. Graph nodes, Source code, Asset and Component type chips are attachable once their panels provide a selection. US-33.3 decorates `IChatQuestionSender` for consent and offline rules; US-33.5 supplies the bridge, model and policy.
- **Docs updated:** `architecture/ai-assistant-layer.md`, `guidelines/repository-structure.md`, `agents/state/task-board.md`, `agents/state/current-status.md`, `agents/state/handoff-log.md`, `history/problem-log.md`.
- **Course documents affected (for humans):** none; this implements SRS A srs.fr.33.5–33.12.
- **Revisit when:** #72 gains an answer snapshot or chat listing, or the consent story needs to intercept sends differently.
- **Supersedes / Related:** DEC-067, DEC-070, TASK-020, TASK-024, TASK-023, US-33.1 (#118), US-11.1 (#71), #120, #121.

### DEC-148.1 — Record ids carry the GitHub number, and append-only logs merge with `union`
- **Date:** 2026-11-22
- **Status:** Accepted (approach agreed in the conversation; details carried by PR #148, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Review Arda's four AI assistant PRs", 2026-11-22); the reviewer of PR #148   **Recorded by:** claude-code/opus-5.5/148-ids
- **Human's words:** asked "is it better to be branch numbering or issue numbering?", was told the issue number (or the PR number when there is no issue), and answered "okey then create the thread for this pr."
- **Context:** parallel PRs append to the same logs and pick "highest id + 1", so two branches regularly take the same DEC, HND, PRB or TASK number (PR #33 vs #35/#37/#39, #145 vs #146, #147). Every sync then means renumbering entries and their references by hand, and the shared logs conflict on every merge with `main` even though both sides only appended. `check_ids.py` (DEC-055) and the `.githooks` hooks (#147) catch the collision but do not prevent it.
- **Options considered:** (a) keep sequential ids and renumber on collision (today); (b) story number in the id (`DEC-15.1.1`), which non-story work does not have and reads badly next to a counter; (c) the branch's GitHub number: the issue the PR closes, or the PR's own number. Issues and PRs share one number sequence, so (c) is unique across all work and links to it.
- **Decision:**
  1. New entries in the decision, problem, handoff, open-questions and GenAI logs use `<PREFIX>-<GitHub #>.<counter>`: `DEC-80.1`, `HND-80.2`, `PRB-142.1`, `Q-80.1`, `GEN-80.1`. The number is the issue the PR closes (`Closes #n`), or the PR's own number for `docs`/`ci`/`chore` work with the `no-issue` label. The counter starts at 1 for each prefix and number.
  2. Tasks are one per issue and use the issue number alone: `TASK-80`. Işık Dönger chose this over dropping TASK ids for new work (in the conversation, 2026-11-22).
  3. Existing entries keep their 3-digit ids; nothing is renumbered, and references to them stay valid.
  4. `.gitattributes` sets `merge=union` for the pure append logs only: `docs/agents/state/handoff-log.md`, `docs/history/decision-log.md` and `docs/history/problem-log.md`. `task-board.md`, `current-status.md` and `open-questions.md` are edited in place and are left out, because a union merge there would keep both the old and the new version of an edited line.
  5. `tools/check_ids.py` accepts both forms and rejects any other heading id. It keeps the duplicate and index checks. In pull request CI (`--base HEAD^1`), every id the PR adds must use one of its numbers (a `Closes #n` issue, or the PR number with `no-issue`). The `.githooks` hooks run the same checks without the PR-number match, which needs the PR.
- **Rationale:** two branches can no longer produce the same id, so syncing no longer means renumbering, and an id tells you which issue or PR to open. Union merges remove the remaining append-only conflicts for local merges, and the duplicate check catches the one way they can go wrong.
- **Consequences:** `merge=union` works only for a local `git merge origin/main`; GitHub's web conflict editor and the mergeability that the `Conflict flag` workflow reads ignore it, so a PR may still get `needs-sync` and is synced locally as before. If one side edits the last line of a log in place (for example the last index row's status) while the other appends after it, union keeps both versions; `check_ids.py` reports the doubled index row. Union also merges the identical `---` separator lines both sides add, so two new handoff entries may end up without a separator between them; that is cosmetic. The index is no longer in numeric order across old and new ids; it stays in merge order. Conflicts in `current-status.md` and `task-board.md` remain and are a separate, later decision (update them only after merging, or retire the task board in favour of the GitHub project).
- **Docs updated:** `guidelines/documentation-rules.md` §4, `guidelines/git-workflow.md` §4, `agents/communication-protocol.md` §6–7, `agents/AGENT-PROTOCOL.md`, `agents/templates/*`, `history/genai-usage-log.md` entry format, `CONTRIBUTING.md`, `.github/pull_request_template.md`, `.gitattributes`, `.githooks/pre-commit`, `.github/workflows/ci.yml`, `tools/check_ids.py`.
- **Course documents affected (for humans):** none.
- **Revisit when:** the team retires the task board, or ids from different PRs still collide.
- **Supersedes / Related:** refines DEC-055 (collided record ids are no longer expected for new entries); DEC-050, DEC-052, PR #147.
- **Amendments:** 2026-11-22 — part 2 (`TASK-<issue #>`) is superseded by DEC-149.1, which retires the task board and TASK ids.

### DEC-149.1 — Tasks are GitHub issues; the task board is retired and current-status.md is increment-level
- **Date:** 2026-11-22
- **Status:** Accepted (approach decided in the conversation; details carried by PR #149, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Make record IDs collision-free", 2026-11-22); the reviewer of PR #149   **Recorded by:** claude-code/opus-5.5/148-ids
- **Human's words:** "updating on the main is not a option." Then: "I think retiring task-board.md and rewriting the current-status.md is the best approach."
- **Context:** after DEC-148.1, record ids no longer collide, but `task-board.md` and `current-status.md` still conflict between parallel PRs because every PR edits them in place (status rows, the "In progress / next" list, `last_updated`). Updating them only on `main` after merging is ruled out. The task board was written before DEC-050 as the agents' lock (claims without a lock server); since DEC-050 the GitHub issue's assignee, one branch per story and the Issue start workflow do that job, so the board only mirrors the project. Q-015 (TASK vs PB ids) was still open.
- **Options considered:** (a) update both files only after merging, on `main` (ruled out by the human); (b) keep both and live with the conflicts; (c) retire the task board and make `current-status.md` a page that rarely changes.
- **Decision:**
  1. Tasks are GitHub issues on the project (team1-sp #3). An agent's claim is the issue's assignee (the member it works for) plus the work branch; blocked work is a comment on the issue plus a `Q-…` entry; Review and Done follow the PR and the merge. No new `TASK` ids are created (this supersedes DEC-148.1 part 2).
  2. `docs/agents/state/task-board.md` moves to `docs/history/task-board-archive.md`, frozen, so `TASK-000` to `TASK-025` references still resolve. `templates/task.md` is removed. `check_ids.py` still checks the archive's ids.
  3. `current-status.md` holds only increment-level content: phase, what exists per area, health, and what every new agent must know. Its per-story "In progress / next" list, decision lists and `last_updated` header are removed. A PR edits it only when the change makes something on it wrong; per-PR progress goes in the handoff entry.
  4. AGENT-PROTOCOL, rules P-2/P-10 and section D, the communication protocol, the agents README, the development process, the record-decision playbook and the templates follow from 1–3. Q-015 is answered by this entry.
- **Rationale:** both files stop being edited by every PR, so they stop conflicting, and agents and humans read status in one place (the project) instead of two that drift.
- **Consequences:** agents need GitHub access to see what is planned and claimed; offline sessions read the issue text the human gives them. `plan.md` is stale (still Phase 1) and should be revisited separately. `open-questions.md` is still edited in place, but rarely.
- **Docs updated:** `agents/state/current-status.md` (rewritten), `history/task-board-archive.md` (moved, header), `agents/templates/task.md` (removed), `agents/AGENT-PROTOCOL.md`, `agents/rules.md`, `agents/README.md`, `agents/communication-protocol.md`, `agents/playbooks/record-decision.md`, `agents/templates/{handoff,problem-entry,decision-entry}.md`, `agents/state/open-questions.md` (Q-015), `design/templates/design-doc-template.md`, `process/development-process.md`, `guidelines/{documentation-rules,git-workflow}.md`, `docs/README.md`, `CONTRIBUTING.md`, `tools/check_ids.py`.
- **Course documents affected (for humans):** none known; SRS/Initial Plan text about a repo task board, if any, is for the humans to check.
- **Revisit when:** agents need an offline task list again, or `current-status.md` starts changing in most PRs.
- **Supersedes / Related:** DEC-148.1 (part 2), DEC-050, DEC-055, Q-015.
- **Amendments:** 2026-11-24 — the archive file of part 2, `history/task-board-archive.md`, is deleted by DEC-152.1; the `TASK-0nn` entries stay in git history.

### DEC-151.1 — Işık Dönger is the only code owner
- **Date:** 2026-11-22
- **Status:** Accepted (carried by PR #151, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Make record IDs collision-free", 2026-11-22)   **Recorded by:** claude-code/opus-5.5/148-ids
- **Human's words:** asked whether removing `leylasezer` "as a codeowner and a reviewer" needs a PR or a repository setting, then: "you can now go ahead and also create the pr for codeowners change".
- **Context:** DEC-032 made Işık Dönger and the advisor, Leyla Sezer (`@leylasezer196`), the only code owners, so GitHub requested the advisor's review on every PR.
- **Decision:** `.github/CODEOWNERS` lists only `@isikdonger`. The `main` ruleset stays as it is (one code-owner approval, admin bypass through a PR), so every other member's PR needs Işık's approval and Işık's own PRs still need none. The advisor's repository access and Product Owner role are not changed by this entry.
- **Rationale:** `[rationale not given beyond the words above]`
- **Consequences:** GitHub no longer requests the advisor's review automatically; the advisor can still review when asked, but that approval does not count toward merging. Merges of other members' PRs depend on Işık alone.
- **Docs updated:** `.github/CODEOWNERS`, `CONTRIBUTING.md`, `guidelines/git-workflow.md`.
- **Course documents affected (for humans):** none known.
- **Revisit when:** another approver is needed (for example while Işık is unavailable).
- **Supersedes / Related:** supersedes the advisor part of DEC-032; DEC-024.

### DEC-46.1 — ADR-001: the ECS stores components in sparse sets, one independent pool per component type
- **Date:** 2026-11-05 (recorded 2026-11-23)
- **Status:** Accepted (carried by the US-2.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of PB-010, which proposed it) and Işık Dönger (approved and merged PR #28 on 2026-11-05); recorded at Arda Karabulut's request on 2026-11-23   **Recorded by:** claude-code/opus-5.5/us-2.1
- **Human's words:** Arda Karabulut, 2026-11-23, asked how to record ADR-001 and the PB-010 D-decisions: "İki giriş" (two entries: ADR-001, then the D-table).
- **Context:** PB-010.1 compared storage models for the custom ECS (DEC-018) at our scale: scenes up to 1,000 entities, 200 active, at least 600 headless ticks per second ([research/ecs-storage-research.md](../research/ecs-storage-research.md)). PR #28 merged the research and the API design built on it (D-1), but ADR-001 and the D-decisions were never written into this log: PB-010.3 has no issue. US-2.1 is the first code that depends on them.
- **Options considered:**
  1. Sparse sets: one `ComponentPool<T>` per type, O(1) add and remove that touch one pool, one packed array per type (EnTT).
  2. Archetypes: one table per component combination, the fastest multi-component iteration, but every add or remove moves the entity with all its components (Unity Entities 6.5).
  3. A "big matrix" of arrays indexed by entity, with holes.
- **Decision:** Components are stored in sparse sets: one independent `ComponentPool<T>` per component type, with no groups and no chunks. Every pool is kept in ascending `EntityId` (D-3).
- **Rationale:** the simplest correct storage for a student team; cheap adds and removes for gameplay roles and tags; every component type is one packed, enumerable array for the Semantic Graph export; at our scale iteration speed does not decide the choice (research §8, §9).
- **Consequences:** a multi-component query walks the smallest pool and probes the others. Groups, pagination, pointer stability and multithreading are left out; they can be added later without changing the API. The ideas taken from Unity (command buffers, tags, singleton components, cleanup through observers) do not depend on the storage model (research §9).
- **Docs updated:** none; the research and the design already describe it.
- **Course documents affected (for humans):** none known.
- **Revisit when:** profiling shows multi-component iteration dominating a tick, or the entity counts grow by orders of magnitude.
- **Supersedes / Related:** DEC-018, DEC-043, DEC-46.2; D-1; PB-010 (PR #28).

### DEC-46.2 — The PB-010 design decisions D-2 to D-29 are the ECS design
- **Date:** 2026-11-05 (recorded 2026-11-23)
- **Status:** Accepted (carried by the US-2.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (the PB-010 design choices) and Işık Dönger (review of PR #28, whose changes were applied; approved and merged on 2026-11-05); recorded at Arda Karabulut's request on 2026-11-23   **Recorded by:** claude-code/opus-5.5/us-2.1
- **Human's words:** Arda Karabulut, 2026-11-23: "İki giriş" (see DEC-46.1).
- **Context:** `design/ecs-api-design.md` §2 lists the decisions D-1 to D-29, made from Arda Karabulut's answers in PB-010.2. Işık Dönger's review of PR #28 changed five of them (sort at playback D-3, `{offset, FieldType, count}` fields D-6, structural-power declarations D-21, handler phases D-22, agent I/O D-25) and settled the related gaps in DEC-040 to DEC-044. They were to be logged in PB-010.3, which never got an issue.
- **Options considered:** (a) one entry per decision; (b) one entry for the whole table, referring to §2; (c) each decision with the story that builds it. Arda Karabulut chose (b).
- **Decision:** D-2 to D-29, as written in `design/ecs-api-design.md` §2, are the design every ECS story follows; D-1 is DEC-46.1. Each story builds the parts it needs. Changing one of them later needs its own entry that supersedes that item. The event bus choices E-1 to E-5 (`ecs-event-bus-design.md` §2) are recorded with US-2.8.
- **Rationale:** one place in this log that binds the design the ECS stories follow, without copying 28 table rows.
- **Consequences:** D-26 (build phases) is read together with DEC-043 and DEC-46.3. The design's SRS references follow the final SRS A of 2026-11-14 in §2, §4, §5, §7 to §9, §12 and §13; the event bus document is updated with US-2.8.
- **Docs updated:** `design/ecs-api-design.md` (SRS numbers), `design/ecs-design.md` (SRS numbers in §1).
- **Course documents affected (for humans):** none known.
- **Revisit when:** an ECS story finds that one of the decisions does not work as designed.
- **Supersedes / Related:** DEC-018, DEC-040 to DEC-044, DEC-46.1, DEC-46.3; PB-010 (PR #28).

### DEC-46.3 — US-2.1 and US-2.2 build the hierarchy and the entity and component enabled flags
- **Date:** 2026-11-23
- **Status:** Accepted (carried by the US-2.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-2.1 and US-2.2), 2026-11-23   **Recorded by:** claude-code/opus-5.5/us-2.1
- **Human's words:** asked whether the two stories build only the Phase 1 slice or everything their acceptance criteria list, he chose "Hepsini yap" (build all of it).
- **Context:** DEC-043 limits the ECS of this semester to the Phase 1 slice of `ecs-api-design.md` §17, which listed the hierarchy (`setParent`, recursive destroy) and the entity and component enabled flags under "Later". The Increment 1 stories US-2.1 (srs.fr.2.4, 2.5) and US-2.2 (srs.fr.2.11) require them, and other Increment 1 stories build on them: the Hierarchy panel, the Inspector's enabled checkboxes, rendering of enabled entities and the demo loop. Phase 1's own Collect rule disables entities (srs.fr.12.2), so §17 was inconsistent on its own.
- **Options considered:** (a) build everything the two stories list; (b) build Phase 1 only and leave srs.fr.2.4, part of 2.5 and 2.11 unchecked; (c) the enabled flags now and the hierarchy later.
- **Decision:** (a). US-2.1 builds the hierarchy and the entity enabled flag; US-2.2 builds the component enabled flags, as `ecs-api-design.md` §4 to §6 and §9 design them. DEC-043 still holds for everything else.
- **Rationale:** both stories can close with all of their acceptance criteria met, and the stories that build on them are not held back by a follow-up. `[further rationale not given]`
- **Consequences:** §17 lists these items under Phase 1. Skipping disabled entities and components in systems and queries comes with US-2.3 (srs.fr.2.15, 2.18). Whether US-2.3, US-2.4 and US-2.12 build more than Phase 1 is decided when each starts.
- **Docs updated:** `design/ecs-api-design.md` §17, `design/ecs-design.md` §2, DEC-043 (Amendments line).
- **Course documents affected (for humans):** none.
- **Revisit when:** the semester's scope is cut again.
- **Supersedes / Related:** amends DEC-043 and D-26; DEC-46.2; US-2.1 #46, US-2.2 #47.

### DEC-46.4 — US-2.1: ID reuse rules, run start, command buffer errors and created-then-destroyed parents
- **Date:** 2026-11-23
- **Status:** Accepted (carried by the US-2.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-2.1 pull request   **Recorded by:** claude-code/opus-5.5/us-2.1
- **Context:** the design (§4, §9) leaves a few details of entity creation and the command buffer open; US-2.1 needs an answer for each to meet srs.fr.2.1 to 2.4.
- **Decision:**
  1. An Editor-range ID may be given to an entity whenever no loaded entity uses it, because Undo and Revert restore an entity with its own ID (srs.fr.2.105); keeping the Editor from giving a discarded ID to a different entity is the Editor's watermark (srs.fr.2.62, US-2.12). A runtime-range ID is used at most once per run and only after `allocateRuntimeId()` reserved it (srs.fr.2.2, 2.63).
  2. `World::beginRun()` restarts the runtime IDs and is refused while an entity with a runtime ID is alive, because its ID would be given out again (srs.fr.2.2).
  3. A `CommandBuffer` refuses a stale handle when the command is recorded (`RunError`, coding standard rule 9). At playback, a command that no longer applies is skipped with a warning to the World's `ILogSink`, or to the standard error output when the World has none.
  4. An entity created and destroyed in the same buffer never appears and no observer hears of it (§9), unless the buffer also parents an entity to it; then it is created and destroyed for real, so that the child is destroyed with it (srs.fr.2.4).
  5. When an entity is destroyed, every observer hears about the whole subtree, parents before children and children in order, before any of its components are removed.
- **Rationale:** each closes a gap without changing the designed API, and none lets an ID reach a second entity.
- **Consequences:** a host starts a run with `beginRun()` on a World with no runtime entities left, for example after restoring the Play mode snapshot.
- **Docs updated:** `design/ecs-api-design.md` §9 (the created-then-destroyed row).
- **Course documents affected (for humans):** none.
- **Revisit when:** the snapshot design (D-24) or the scene loader needs other ID rules.
- **Supersedes / Related:** D-2, D-4, D-5, D-29; DEC-46.2.

### DEC-47.1 — The built-in components have no enabled flag of their own
- **Date:** 2026-11-23
- **Status:** Accepted (carried by the US-2.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-2.2 pull request   **Recorded by:** claude-code/opus-5.5/us-2.2
- **Context:** srs.fr.2.11 gives every component except Position and Velocity an enabled flag. The design stores an entity's name, tag, layer and parent as the built-in components Name, EntityInfo and Hierarchy (D-12), which the SRS describes as properties of the entity (srs.fr.2.5) and which the Inspector shows in the entity's header, not as component foldouts with their own checkbox (srs.fr.22.1).
- **Options considered:** (a) the built-ins have no flag, like Position and Velocity; the entity's enabled flag covers them; (b) they get a flag like any other component, which would let a system "disable" an entity's name or parent link.
- **Decision:** (a). Name, EntityInfo and Hierarchy have no enabled flag; `World::setComponentEnabled` refuses them, as it refuses Position and Velocity.
- **Rationale:** they are the entity's own data, read even for disabled entities (the Hierarchy panel, scene saving), and a disabled parent link would break srs.fr.2.4 and 2.5.
- **Consequences:** queries treat them as always enabled; only the entity flag hides them (US-2.3).
- **Docs updated:** `design/ecs-api-design.md` §6.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** D-12, D-13; DEC-46.3.

### DEC-47.2 — The field kinds of US-2.2 and when the others come
- **Date:** 2026-11-23
- **Status:** Accepted (carried by the US-2.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-2.2 pull request   **Recorded by:** claude-code/opus-5.5/us-2.2
- **Context:** the field types of `ecs-api-design.md` §11 have no kind for the built-in fields `EntityInfo.layer` (`std::uint8_t`), `EntityInfo.tag` (`TagId`) and `Hierarchy.childCount` (`std::uint32_t`). §17 leaves managed components for later, and the first `FixedArray` field is the Inventory of the demo loop.
- **Decision:**
  1. `FieldType` gains `UInt8`, `UInt32` and `Tag`. A `FieldValue` holds both unsigned kinds as `std::uint32_t` and writing checks the range.
  2. Enum fields need an `enum class` with an unsigned underlying type; a `FieldValue` holds the value as `std::int64_t`. `TypeRegistry::enumeration<E>(name, description)` takes a description, because every enum is registered with one (`ecs-design.md` §8).
  3. US-2.2 registers unmanaged (trivially copyable) components only, and `CommandBuffer::add` copies their bytes when the command is recorded. `String`, `List` and `FixedArray` fields, and managed components, come with the first component that needs them.
  4. Looking a type up by its C++ type also checks that the type registered under that name is the same C++ type, so two structs with one `typeName` cannot reach each other's pool.
- **Rationale:** the built-ins are reflected like every other component (srs.fr.2.12, scene files in US-2.4) without changing their types; the rest keeps US-2.2 to what its acceptance criteria need.
- **Consequences:** whoever adds the first managed or `FixedArray` field extends `FieldType`, `FieldValue`, `readField`/`writeField` and the command buffer's value storage.
- **Docs updated:** `design/ecs-api-design.md` §11.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** D-6, D-14; DEC-043.

### DEC-47.3 — Position and Velocity are engine components registered with `registerCoreComponents()`
- **Date:** 2026-11-23
- **Status:** Accepted (carried by the US-2.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-2.2 pull request   **Recorded by:** claude-code/opus-5.5/us-2.2
- **Context:** srs.fr.2.11 names Position and Velocity as the components without an enabled flag, so US-2.2 needs them. Physics, gameplay and rendering all use them (`ecs-design.md` §2); no story owns their definition.
- **Decision:** `PositionComponent` (x, y, rotation, scaleX, scaleY) and `VelocityComponent` (x, y), with the fields of `ecs-design.md` §2, live in `engine/ecs/core_components.hpp`, and `registerCoreComponents(TypeRegistry&)` registers them as always enabled. They are not built-in: an entity has them only when they are added. Write tracking for them (D-27) comes with the physics synchronization systems.
- **Rationale:** every module that uses them already depends on `engine::ecs`, so no module depends on another for them (R-2).
- **Consequences:** a host registers them before `finalize()`, like the other engine components.
- **Docs updated:** none beyond `ecs-design.md` §2, which already lists them.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** D-13, D-27, DEC-040, DEC-041.
### DEC-152.1 — Agent docs are read in tiers: a one-line decision index, rotated handoffs, problems by area, archives for closed records
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; details carried by PR #152, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Bridge project docs and docs repo", 2026-11-24); the reviewer of PR #152   **Recorded by:** claude-code/opus-5.5/6r0a
- **Human's words:** "If the whole document is read make the rule so one line explanations are mandetory and long explanation is when tracking-back is required." Then: "I agree on all points for decision-log … for problem-log I think the whole document is important, but maybe it can be re-worked to only be looked at when a problem occurs and not always or problems regarding different parts can be made a seperate files under one problems/ folder … plan.md and task-board.md should be deleted. Others can be made human-only. open-questions your suggestions works."
- **Context:** an agent's boot read was about 65 KB and grew with every PR: the decision-log index alone was 22 KB with rows of up to 330 characters, the handoff log was 67 KB (the protocol said "read the last 5", but tools often load the whole file), and open-questions held answered questions. `plan.md` still described Phase 1. The team will keep working with agents next semester, so the cost compounds.
- **Options considered:** (a) keep the files and rely on "read only part of it"; (b) split each growing record into a small live file agents read and an archive they skip; (c) delete old records.
- **Decision:**
  1. **Decision index.** The index moves out of `decision-log.md` into `history/decision-index.md`, which agents read at boot instead of the log. Each row is one line, the decision in at most 120 characters. Superseded and rejected rows sit in an Archived table that agents skip. Agents open a full entry in `decision-log.md` by its id only to trace a decision back. `check_ids.py` fails on a missing or extra row, a row over 120 characters, or a closed row in Active (or an open one in Archived).
  2. **Handoff rotation.** The live `handoff-log.md` keeps the newest entries. `tools/rotate_handoffs.py` moves older entries unchanged to `history/handoff-archive/<YYYY-MM>.md`, keeping 10; `check_ids.py` fails when the live log holds more than 15, which is when a PR runs the script. No workflow commits the rotation (DEC-054).
  3. **Problems by area.** `history/problem-log.md` becomes `history/problems/` with one append-only file per area (`build-and-tooling`, `engine`, `ai`, `editor`; split further when a file passes about 30 KB) and an index in its README. Agents read it only when a problem occurs, never at boot.
  4. **Open questions.** `open-questions.md` keeps only open questions; answered and obsolete ones move unchanged to `history/questions-archive.md`.
  5. **Deleted:** `agents/state/plan.md` (stale; the GitHub project and `current-status.md` cover it) and `history/task-board-archive.md` (its entries stay in git history).
  6. **Reading tiers.** `agents/README.md` lists three tiers: boot, on demand and human-only. Human-only files (`history/handoff-archive/`, `history/questions-archive.md`, `history/genai-usage-log.md`, ADRs, `research/`, `process/roadmap.md`) carry an audience line under their title. `tools/check_boot.py` keeps the boot files other than the handoff log under 50 KB, in CI.
  7. Moving an entry unchanged to its archive file is not an edit of a past entry (P-6). `check_ids.py` checks each id across its live and archive files.
- **Rationale:** agents read what they need for the session and nothing that only explains the past, so the boot cost stays flat while the records keep growing. Nothing is lost: full decisions, old handoffs and answered questions stay in the repository.
- **Consequences:** the boot set is about 45 KB plus the last handoffs (it was about 65 KB). Reaching the 30 KB first suggested would need `AGENT-PROTOCOL.md` (15 KB) and `rules.md` (7 KB) trimmed, which is a separate decision. An agent that needs a reason must now open the entry, one extra read. Parallel PRs that both rotate make the same change and merge cleanly.
- **Docs updated:** `history/decision-index.md` (new), `history/decision-log.md` (index moved), `history/problems/` (new, from `problem-log.md`), `history/handoff-archive/` (new), `history/questions-archive.md` (new), `agents/state/{handoff-log,open-questions}.md`, `agents/{README,AGENT-PROTOCOL,rules,communication-protocol}.md`, `agents/playbooks/{record-decision,fix-bug}.md`, `agents/templates/{decision-entry,problem-entry}.md`, `agents/state/current-status.md`, `guidelines/{documentation-rules,git-workflow}.md`, `process/{development-process,definition-of-done,roadmap}.md`, `troubleshooting/*`, `research/*.md`, `history/{genai-usage-log,adr-002-cpp-python-communication}.md`, `docs/README.md`, `.gitattributes`, `.github/workflows/ci.yml`, `tools/{check_ids,check_boot,rotate_handoffs}.py`.
- **Course documents affected (for humans):** none.
- **Revisit when:** the boot set passes its budget again, or agents keep needing an archived file at boot.
- **Supersedes / Related:** DEC-149.1 (its archive file is deleted), DEC-148.1, DEC-017, DEC-054, P-6.

### DEC-152.2 — The project repository owns the requirements; the docs repository rebuilds the deliverables from it with a script
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; details carried by PR #152, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Bridge project docs and docs repo", 2026-11-24); the reviewer of PR #152   **Recorded by:** claude-code/opus-5.5/6r0a
- **Human's words:** "project/docs definietly needs to be the owner and docs/ only extend from it. But main idea is that we need three layers of seperation … And we need to find a way to make these seperations as static as possible to not need genAI to cut usage." Then: "I think the converter should live in the docs/ if possible. Because since its the one that extends project/docs it should be the one calling instead of project/docs sending."
- **Context:** the SRS (team1-sp/docs) and the code drifted apart, and course rules (S-3, the user's rule of 2026-11-16) kept agents from touching the deliverables, so requirement changes from code work were recorded only as decisions. Instructors receive the deliverables at the demo and the final presentation, so they must match the final work. Next semester has no new deliverables except keeping these current.
- **Options considered:** (a) keep the SRS as the source and record drift as decisions; (b) a ledger of pending deliverable changes written by every PR; (c) the project owns the data, and the docs repository rebuilds its sections from it with a deterministic script only when submitting.
- **Decision:**
  1. **Three layers.** (1) `team1-sp/project` docs are the source: engineering docs, decisions, archives, and the data the deliverables reuse in a fixed format. (2) The converter lives in `team1-sp/docs` and pulls from a project checkout. (3) The deliverables are rebuilt in `team1-sp/docs` only when they are submitted.
  2. **Requirements live in `docs/requirements/`**: `conventions.md`, one file per epic under `functional/` (front matter, epic, stories as `## US-x.y` headings with `**Story:**`, each requirement one line with a `Use cases: …; Initial Plan: …` line), and one file per non-functional section under `non-functional/`. Seeded from team1-sp/docs commit `2ddcc2e` (36 epics, 291 stories, 1203 FRs, 49 NFRs); rendering it back gives SRS 6.1, 6.3, 6.4 and 7.1–7.6 byte for byte.
  3. **A requirement change is made here**, in the PR whose work needs it, with a decision a human approves (DEC-052). This replaces "record SRS changes from code work as decisions only": the decision still records it, and the text now changes here as well. Agents still never edit `team1-sp/docs` (S-3).
  4. Ids stay numbered from 1 without gaps (the SRS convention); a PR that removes or inserts a requirement renumbers the group and updates the references.
  5. `tools/check_requirements.py` (CI) keeps the layout the converter needs. Agents read only the epic file of their story (on demand).
  6. The docs-repository side (marked regions, `tools/sync_from_project.py`, `--check`, `SYNCED_FROM`, Word build, a short agent guide) is the humans' change to `team1-sp/docs`; a draft is handed over with this PR, not committed there.
- **Rationale:** normal work keeps one source true and pays nothing for the deliverables; the deliverables can be brought up to date at any time by a script, so AI is needed only for prose that exists only in the deliverables.
- **Consequences:** about 520 KB of requirements move into this repository (never read at boot). The SRS Word file still needs its format rules applied when it is rebuilt. Renumbering keeps the SRS convention but changes ids that code and tests cite (about 300 references today); stable ids would avoid that and are a separate decision. The SDD gets its own fixed-format sources when its outline exists.
- **Docs updated:** `requirements/` (new), `agents/{rules,AGENT-PROTOCOL,README}.md`, `agents/playbooks/record-decision.md`, `agents/state/current-status.md`, `guidelines/documentation-rules.md` §3 and §8, `docs/README.md`, `.github/workflows/ci.yml`, `tools/check_requirements.py` (new).
- **Course documents affected (for humans):** SRS 6.1, 6.3, 6.4 and 7.1–7.6 get GENERATED markers and are rebuilt from this repository by the docs-repository script.
- **Revisit when:** the SDD outline exists, or renumbering ids causes trouble in code.
- **Supersedes / Related:** DEC-017, DEC-022, DEC-152.1, S-3; the user's rule of 2026-11-16 on SRS changes from code work (refined by part 3).

### DEC-152.3 — Requirement ids stay continuous, and a script renumbers them and their references
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; details carried by PR #152, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Bridge project docs and docs repo", 2026-11-24); the reviewer of PR #152   **Recorded by:** claude-code/opus-5.5/6r0a
- **Human's words:** "I think all ids do need to be continous, but I also do not like rebuilding ids each time." Then: "can you make a script to run for renumbering automatically instead of an agent rebuilding it, that would work for me if it will keep the usage down enough."
- **Context:** DEC-152.2 part 4 kept the SRS rule that ids run 1..n without gaps, which renumbers later ids on every insertion or removal; about 300 references in code, tests and docs cite these ids. Stable ids with "Removed" lines and a batch renumber at submission were offered and declined.
- **Options considered:** (a) stable ids with gaps; (b) renumber in a batch at submission; (c) continuous ids at all times, renumbered by a script in the PR that changes a requirement.
- **Decision:** (c). A requirement is added with a placeholder id (`srs.fr.<n>.new`), removed by deleting its lines, or moved between epic files; `tools/renumber_requirements.py` then numbers every `srs.fr` and `srs.nfr` group in file order, rewrites every changed id in one pass across tracked text files except `docs/history/`, the handoff log and `docs/research/`, and appends the old → new table to `docs/requirements/renumbering.md`. It writes nothing while a removed id is still referenced. CI runs it with `--check`, which also fails on any reference to a requirement that does not exist. User stories (`US-x.y`) are not renumbered: they name GitHub issues and branches.
- **Rationale:** the SRS keeps its continuous numbering, and nobody (human or agent) spends effort on renumbering: one command, no AI.
- **Consequences:** a PR that inserts a requirement early in a group touches every file that cites the later ids (a test run showed 42 files for one insertion in group 1); two PRs that change the same group at once conflict in those lines, and the later one runs the script again after merging `main`. History keeps old ids; `renumbering.md` traces them. The first `--check` found three stale references (two `srs.fr.6.10` in design docs, fixed to srs.fr.12.8; the research notes are excluded as history).
- **Docs updated:** `requirements/README.md`, `agents/AGENT-PROTOCOL.md`, `design/{ecs-design,physics-adapter-design}.md`, `.github/workflows/ci.yml`, `tools/renumber_requirements.py` (new), `tools/check_requirements.py`.
- **Course documents affected (for humans):** none; the SRS keeps continuous ids.
- **Revisit when:** renumbering PRs collide often.
- **Supersedes / Related:** refines DEC-152.2 part 4.

### DEC-152.4 — Requirement changes made in the docs repository come back as an ordinary project PR, made by a script
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; details carried by PR #152, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Bridge project docs and docs repo", 2026-11-24); the reviewer of PR #152   **Recorded by:** claude-code/opus-5.5/6r0a
- **Human's words:** "we have worked on only the update from project/docs to docs/. But how about update from docs/ to project/docs. For example I was going to get to creating a workflow for updating the docs for V2 submission based on the meeting notes, but that also does touch requirement which lives and owned by project/docs." Then: "I want it to be added now".
- **Context:** DEC-152.2 made the project the owner of the requirements and the docs repository a consumer. Deliverable work (instructor feedback, meeting notes, the SRS V2) starts in the docs repository and can change requirements.
- **Decision:**
  1. Ownership does not move. The docs repository may edit the generated SRS regions with the project's rules (placeholders for new requirements, deleted lines for removed ones, a 6.4 row for each new one; no new or removed stories), and must then propose the edit.
  2. `tools/propose_to_project.py` (docs repository) parses the edited regions back into `docs/requirements/` on a branch `docs/<n>-…` from `main`, runs `tools/renumber_requirements.py` and `tools/check_requirements.py`, writes `DEC-<n>.1` (who decided, the source, every added, removed and reworded id), its index row and `HND-<n>.1`, and commits; `--push` opens the draft PR with `tools/open_pr.py`. No AI is involved.
  3. These PRs follow the normal rules: `no-issue` docs PR named after its number, CI, human review and merge; on a member's computer the push waits for the member (DEC-058). No special rule is added.
  4. Safety: the script refuses when the project's requirements changed after the docs repository's `SYNCED_FROM` commit. `SYNCED_FROM` stores a fingerprint of each generated region; `sync_from_project.py` refuses to overwrite a region edited since the last sync until it is proposed (or `--discard`ed), and a proposal marks its edits as sent so the sync after the merge replaces them with the final ids.
- **Rationale:** one owner and one review path for requirements, whichever repository the change starts in, with no hand renumbering and no AI cost.
- **Consequences:** verified end to end on copies: one rewording, one addition, one removal and one NFR rewording in the docs Markdown became a project branch (25 ids renumbered in 43 files, all checks passing, `DEC-999.1` written), and the sync afterwards rebuilt the docs regions with the final ids and nothing left out of date. The docs repository needs `gh` signed in (or `--number`) to know the coming PR number.
- **Docs updated:** `requirements/README.md`, `agents/playbooks/change-requirements.md`; docs-repository side (patch): `tools/propose_to_project.py`, `tools/srs_regions.py`, `tools/sync_from_project.py`, `AGENTS.md`.
- **Course documents affected (for humans):** none directly; the docs-repository patch adds the scripts.
- **Revisit when:** the SDD gets generated regions (it needs its own parser), or proposals often collide with project changes.
- **Supersedes / Related:** DEC-152.2, DEC-152.3, DEC-058.

### DEC-48.1 — US-2.3 builds system groups, ordering rules and system enable/disable; how queries see enabled flags
- **Date:** 2026-11-24
- **Status:** Accepted (carried by the US-2.3 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-2.3) for items 1 and 2, 2026-11-23; the reviewer of the US-2.3 pull request for items 3 to 6   **Recorded by:** claude-code/opus-5.5/us-2.3
- **Human's words:** asked whether US-2.3 builds only the Phase 1 scheduler or everything srs.fr.2.13 to 2.18 need, he chose "Hepsini yap" (build all of it); asked whether a disabled parent also hides its children, which the SRS does not say, he chose "Sadece kendisi" (only the entity itself).
- **Context:** srs.fr.2.14 runs systems "in the tick phase of its group and in the order computed by srs.fr.2.50", and 2.15 skips disabled systems; `ecs-api-design.md` §17 had only registration order in Phase 1 (DEC-043). The design (§7 rule 5) made a disable visible to queries "from the next system", while the final srs.fr.2.116 says "from the next query".
- **Decision:**
  1. US-2.3 builds system groups (srs.fr.2.48), runsBefore/runsAfter rules with a stable order that keeps the manual order where the rules allow (2.49, 2.50), refusal of cycles and of rules against the phase order with the last valid order kept (2.51), and enabling and disabling systems and groups (2.15, 2.52), as `ecs-api-design.md` §8 designs them. This widens DEC-043 for these items.
  2. An entity's enabled flag affects only that entity; its descendants keep their own flags.
  3. A disable is visible to queries from the next query, never inside a running one (srs.fr.2.116): the World applies the pending changes when an outermost query starts. Component enabled flags take effect for queries at once.
  4. A system whose rules would break the order is not added: `SystemScheduler::add` throws `RunError` with the cycle or the rule and its two phases, and the last valid order stays. `setManualOrder` returns the reason instead. A rule that names no known system or group is ignored.
  5. Systems declare publications and subscriptions now; checking them, and registering event types, comes with the event bus (US-2.8). The query builder's filters (`with`, `without`, tag, layer; srs.fr.2.56) and write tracking for Position and Velocity (D-27) come with their stories.
  6. `EcsSimulation` implements `ISimulation` (DEC-059): each phase runs its systems, then its command playback; the PhysicsStep phase calls a step function the physics stories set (DEC-041). The editor and the sandbox keep their own simulations until their stories switch to it. `buildSchema` gives the schema of srs.fr.8.29 in memory; the telemetry writer stores it.
- **Rationale:** items 1 and 2 are the owner's choices; items 3 to 6 follow the final SRS and keep the designed API.
- **Consequences:** §17 lists groups, ordering rules and enable/disable under Phase 1. US-2.8 adds `publish`/`subscribe` to `SystemContext` and the subscriptions' `runsIn` to the schema.
- **Docs updated:** `design/ecs-api-design.md` §7, §8, §17; `architecture/engine-layer.md` §1; `agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** amends DEC-043 and D-26; D-10, D-11, D-16, D-28; DEC-46.3, DEC-059.
### DEC-153.1 — Feature work writes requirement changes to pending files; one batch PR applies them and renumbers
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; details carried by PR #153, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Plan docs repo formatting rules and agent workflow", 2026-11-24); the reviewer of PR #153   **Recorded by:** claude-code/opus-5.5/6r0a
- **Human's words:** "can we make it so requirement changes is also static, only the what will be changed is written and we can sync when we want. I do not think requirements needs to be up-to-date in a moment." Then: "Continious ids are non-negotiable. [...] it will now only be renumbered when the change is applied? If then yes thats fine [...] Renumbering can be required to run directly after applying changes. And my flag for you is this applying changes should also include changing every reference".
- **Context:** under DEC-152.3 every feature PR that adds or removes a requirement edits a large epic file (ECS 53 KB, Physics 30 KB) and renumbers its group, which rewrites references in up to 56 code and test files and the project docs; parallel PRs that cite the same group conflict.
- **Decision:**
  1. Feature work writes the change in `docs/requirements/changes/<n>.md` (`<n>` = the issue or no-issue PR number): `Add after <id>` / `Add at end of US-x.y`, `Reword <id>`, `Remove <id>` with `References: <replacement>|none`, `Move <id> after <id>`. New requirements get a change id `RC-<n>.<k>`, which code, tests and docs cite until applied. Epic files are not edited and nothing is renumbered in feature PRs.
  2. `tools/apply_requirement_changes.py` applies every pending file in number order in one PR, when the team wants (at the latest before a docs sync for a deliverable): it applies the edits, points references to removed requirements at their replacements, turns every `RC-` id into a placeholder and runs `tools/renumber_requirements.py` right after, which numbers each group 1..n and rewrites every reference; it logs the table in `renumbering.md`, deletes the applied files, and writes nothing when any check fails.
  3. Ids stay continuous in the requirement files at all times (DEC-152.3 holds); they only change in apply PRs and docs-repository proposals. The renumber script also rewrites ids inside pending change files.
  4. CI runs `apply_requirement_changes.py --check`: every pending file applies cleanly and every cited `RC-` id has a pending definition, so a branch open during an apply fails until it uses the final ids.
- **Rationale:** feature PRs carry a few lines instead of a large-file edit and a repository-wide renumber; renumbering conflicts happen once per batch instead of once per change; the SRS still sees continuous ids, and every reference is rewritten by script.
- **Consequences:** between applies the requirement files lag behind accepted changes; the docs repository should apply first before syncing for a deliverable. A test on a copy applied one file with two adds, an NFR add, a reword, a removal with a replacement and a cross-epic move: 12 ids renumbered in 8 files, references (including `RC-` ids and the removed id) rewritten, `check_requirements.py` and `renumber_requirements.py --check` passing.
- **Docs updated:** `requirements/README.md`, `requirements/changes/README.md` (new), `agents/playbooks/change-requirements.md`, `agents/rules.md` (P-13), `agents/AGENT-PROTOCOL.md`, `.github/workflows/ci.yml`, `tools/apply_requirement_changes.py` (new), `tools/renumber_requirements.py`.
- **Course documents affected (for humans):** none; the SRS keeps continuous ids. The docs repository's sync should warn while change files are pending (docs-repository follow-up).
- **Revisit when:** pending files pile up long enough that agents work against stale requirement text.
- **Supersedes / Related:** refines DEC-152.3 (when renumbering runs); DEC-152.2, DEC-152.4.

### DEC-158.1 — A pull request with other PRs stacked on it is merged with a merge commit
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; carried by PR #158, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (project chat, 2026-11-24, choosing option 1: "option 1 is fine"; then "settings are fine. you can start on the ci")   **Recorded by:** claude-code/opus-5.5/158-stacks
- **Human's words:** "now can we circle back on making sure stack merge conflicts do not happen again. option 1 is fine"
- **Context:** the ECS stack #154 → #155 → #156 hit merge conflicts on files that were already identical, because #154 and #155 were squash-merged: `main` got each lower branch as one new commit while the next branch up still held the original commits. The fix each time was merging `main` into the stacked branch and keeping its side.
- **Decision:**
  1. A PR that has other open PRs stacked on it (their base is its branch) is merged with **Create a merge commit**, titled with the PR title (a Conventional Commit). Every other PR is still squash-merged.
  2. A stacked PR's body says `Stacked on #<n>`; the stack is merged from the bottom up. After the lower branch is deleted, GitHub moves the stacked PR's base to `main`.
  3. The `Stack flag` workflow (`tools/flag_stacks.py`) labels each open PR with an open PR stacked on it `has-stacked-prs` and comments the rule once per stacked PR; the label is removed when nothing is stacked on it. It is a reminder: GitHub cannot choose a PR's merge method.
- **Rationale:** a merge commit keeps the lower branch's commits on `main`, so the stacked branch shares history with `main` and has nothing to conflict on. Keeping squash for every other PR keeps `main` mostly one commit per PR.
- **Consequences:** `main` gets a merge commit plus the branch's own commits for each stacked base PR. The `main` ruleset must allow the merge method "Merge" besides "Squash" (repository settings already allow merge commits). `Main guard` still passes, since those commits belong to the merged PR.
- **Docs updated:** `guidelines/git-workflow.md` (§1, §2, §3, §4 "Stacked pull requests"), `CONTRIBUTING.md`, `agents/AGENT-PROTOCOL.md` (23a), `.github/pull_request_template.md`, `.github/labels.yml`.
- **Revisit when:** stacks become rare enough that the reminder is noise, or GitHub lets a ruleset pick the merge method per PR.
- **Supersedes / Related:** refines DEC-032 (squash-only `main`) and DEC-055 (merge conflicts).

### DEC-160.1 — The run mode with a window is called "windowed mode" in the requirements
- **Date:** 2026-11-24
- **Status:** Accepted (decided in the conversation; carried by PR #160, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (saved point, 2026-11-17; asked for in the project chat, 2026-11-24)   **Recorded by:** claude-code/srs-v2 thread
- **Human's words:** "I want you to add it to requirement change md." (project chat, 2026-11-24, about this rename and the srs.fr.14.15 rewording of DEC-065)
- **Context:** the requirements call the run mode that opens a window and runs render frames "normal mode", against headless mode. The word says nothing about what the mode is. "Editor mode" was rejected, because exported games and the sandbox run in this mode too.
- **Decision:** the requirements say "windowed mode" (and "windowed-mode") instead of "normal mode"; the Editor's mode switch offers Windowed and Headless. The change is queued in `requirements/changes/160.md` (srs.fr.1.1, 1.3, 1.7, 1.9, 1.10, 1.14, 4.1, 4.10, 4.20, 5.5, 5.7, 5.11, 5.13, 7.6, 17.9, 17.19) with the srs.fr.14.15 rewording of DEC-065, and the render frame convention in `requirements/conventions.md` and the story sentences of US-1.3, US-5.4 and US-7.1 are reworded now (a change file holds requirement lines only).
- **Rationale:** names the mode by what it does, and fits every host that runs it.
- **Consequences:** code, architecture docs and UI frames still say "normal mode" / "Normal" until a follow-up renames them (for example `Application` comments and the B-frames' mode switch).
- **Docs updated:** `requirements/changes/160.md`, `requirements/conventions.md`, `requirements/README.md` (example), `requirements/functional/ep-01-…`, `ep-05-…`, `ep-07-…` (story sentences), `history/decision-log.md`, `history/decision-index.md`.
- **Course documents affected (for humans):** SRS A 6.1 (the listed ids, the three story sentences and the Conventions), through the next docs sync.
- **Revisit when:** a third run mode with a window is added.
- **Supersedes / Related:** DEC-065, DEC-153.1.
### DEC-53.1 — Physics bodies are created without shapes; the ECS link lives in `engine/physics-sync`
- **Date:** 2026-11-26
- **Status:** Accepted (decided in the conversation; carried by the US-3.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Zeynep Ertürk (owner of US-3.1, #53)   **Recorded by:** claude (US-3.1 session)
- **Human's words:** chose "A) Change the menu: 'make a body', then 'add a shape to it' (or remove or change one) as separate steps" over "B) Keep one shape per body for now"; then "New folder engine/physics-sync" over "Inside engine/physics" for the PhysicsSyncIn/Out systems.
- **Context:** DEC-049's `createBody(EntityId, BodyDesc)` made a body with exactly one shape. The requirements give an entity several collider components on one body (srs.fr.3.2, srs.fr.3.8, srs.fr.3.30, srs.fr.3.33) and polygon colliders (srs.fr.3.5).
- **Decision:** `BodyDesc` holds only the body (type, transform, mass, gravity scale, damping, fixed rotation). A new `ShapeDesc` describes one collider (box, circle or convex polygon of up to 8 vertices; offset, friction, restitution, sensor). `createBody` makes a body without shapes; `addShape(BodyId, ShapeDesc) → ShapeId` and `removeShape(ShapeId)` add and remove shapes, and the adapter sets the mass data again after each (srs.fr.3.33, srs.fr.3.46). `ShapeId` is opaque and 64-bit, like `BodyId`. `setBodyType` changes a body's type. The PhysicsSyncIn and PhysicsSyncOut systems live in a new target `engine/physics-sync` (`engine::physics_sync`), which links the ECS and `engine::physics` but not Box2D, so the interface target stays free of the ECS.
- **Rationale:** matches Box2D (shapes are attached to bodies) and the later stories (shape changes and disabled colliders, srs.fr.3.25, srs.fr.3.30) without another interface change.
- **Consequences:** PhysicsSyncIn creates the body, then one shape per enabled collider component, and keeps the collider → `ShapeId` mapping. Shape updates in place (srs.fr.3.25) are not in the interface yet.
- **Docs updated:** `design/physics-adapter-design.md`, `design/ecs-design.md`, `guidelines/repository-structure.md`, `agents/state/current-status.md`.
- **Supersedes / Related:** refines DEC-049 (the interface); DEC-003, DEC-041.

### DEC-49.1 — US-2.4 saves and loads scenes as JSON `.scene` files with nlohmann/json, in `engine/scene`
- **Date:** 2026-11-30
- **Status:** Accepted (carried by the US-2.4 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-2.4) for items 1 to 3, 2026-11-23 and 2026-11-30; the reviewer of the US-2.4 pull request for items 4 to 6   **Recorded by:** claude-code/opus-5.5/us-2.4
- **Human's words:** asked for the scene file format, he chose "JSON + nlohmann/json"; asked where the code goes, "Yeni engine/scene hedefi" (a new engine/scene target); asked what saving a scene writes, "O sahnenin varlıkları" (the entities of that scene).
- **Context:** US-2.4 (srs.fr.2.19 to 2.21) needs a documented, text-based `.scene` file. DEC-042 item 6 had left the `.scene` format "for the Editor" and made Phase 1 scenes C++ spawn code. `ecs-api-design.md` §12 keeps file I/O out of `engine/ecs`.
- **Options considered:** format: JSON with nlohmann/json, JSON with our own reader, or our own line format like the chat store (DEC-067); place: a new `engine/scene` target or `engine/ecs`; contents: the entities of the scene (by `EntityInfo.sourceScene`) or every Editor entity of the World.
- **Decision:**
  1. `.scene` files are UTF-8 JSON read and written with **nlohmann/json v3.12.0** (MIT, header-only), fetched as a shallow clone of tag `v3.12.0` (commit `55f93686`), like the other libraries (the release asset download failed on the macOS CI runner with HTTP 618). This widens DEC-042 item 6: scene files exist before the Editor's scene stories.
  2. The code is the new target `engine/scene` (`engine::scene`), which links `engine::ecs` publicly and nlohmann/json privately; `engine/ecs` stays free of file I/O and JSON.
  3. Saving a scene writes the entities whose source scene is that scene; loading gives every entity the scene's asset ID as its source scene (srs.fr.2.83). An entity with a runtime-range ID refuses the save (srs.fr.2.104).
  4. The format is `docs/design/scene-file-format.md`: entity members (`id`, `name`, `enabled`, `tag` as an index, `layer`, `parent`) and a component list in registration order; enums by name, floats as their shortest exact decimal, asset IDs as hexadecimal text; parents before children, siblings in order, so saving is deterministic.
  5. A load checks the whole file before it changes the World. Until US-2.12 remaps colliding IDs (srs.fr.2.64), an ID a loaded entity already uses refuses the load; so do invalid JSON, another format or version, an entity without an Editor-range ID, duplicate IDs and parent cycles. Other problems are warnings to the World's log sink, naming the entity.
  6. A component of an unregistered type is kept in the World as a `MissingComponent` (its type name and JSON text), invisible to systems and queries, and written back unchanged (srs.fr.2.21, 2.101). For this and for loaders, `World` gets type-erased `addComponent`, `component`, `setComponentEnabled` and `isComponentEnabled` by `TypeId`, and `warn()` becomes public.
- **Rationale:** items 1 to 3 are the owner's choices; JSON is readable by the Python semantic layer and by tools, and the telemetry files are JSON too. Items 4 to 6 meet srs.fr.2.19 to 2.21 with the designed World API.
- **Consequences:** every preset fetches nlohmann/json (a shallow clone of about 29 MB, header-only build). US-2.12 adds the collision remapping and the scene's highest-ID record (srs.fr.2.62, 2.64). The Editor's scene stories (US-15.1) call `saveSceneFile` and `loadSceneFile`.
- **Docs updated:** `design/scene-file-format.md` (new), `design/ecs-design.md` §7, `design/ecs-api-design.md` §1, `guidelines/repository-structure.md`, `architecture/tech-stack.md`, `docs/README.md`, `cmake/Dependencies.cmake`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** amends DEC-042 item 6; DEC-022, DEC-043, DEC-46.3; S-5.

### DEC-50.1 — US-2.8 builds the event bus (E-1 to E-5) and clears references to destroyed entities; copy remapping waits for US-2.12
- **Date:** 2026-11-30
- **Status:** Accepted (carried by the US-2.8 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-2.8) for items 1, 3 and 4, 2026-11-30; the reviewer of the US-2.8 pull request for items 2 and 5 to 8   **Recorded by:** claude-code/opus-5.5/us-2.8
- **Human's words:** asked how much of the event bus to build, whether to clear references now, and where copy and duplicate remapping goes, he took the first option each time ("hepsini 1 seçtim"): "Kriterler + kapalı aboneler" (the criteria plus the disabled-subscriber rule), "Şimdi yap" (now), "US-2.12'de" (in US-2.12).
- **Context:** US-2.8 (srs.fr.2.42 to 2.47) asks for entity references and an event bus. `ecs-event-bus-design.md` gives the full bus, and its §11 Phase 1 slice leaves the disabled-subscriber rule for later; `ecs-api-design.md` §17 lists eager reference clearing (D-18) as later. DEC-46.2 left the event bus choices E-1 to E-5 to be recorded with US-2.8. The second half of srs.fr.2.43 (references between copies, srs.fr.2.66) is a criterion of US-2.12.
- **Options considered:** bus scope: the criteria plus srs.fr.2.76, 2.77 and 2.113, the whole design, or Phase 1 only; reference clearing: now or later; copy remapping: US-2.12 or US-2.8.
- **Decision:**
  1. The bus covers srs.fr.2.45 to 2.47 with 2.75 to 2.77, 2.113 and 2.115: typed publish and subscribe through `SystemContext`, sequence numbers per run from 1, the publication tick and phase in `EventInfo`, dispatch at the end of every tick phase before command playback, in sequence order, then system run order, then subscription order; handler-published events wait for the next dispatch point, after the last phase the first phase of the next tick. Later: the 10,000-per-tick limit (2.78), final statuses (2.79, 2.81), run-end drops (2.99), unsubscribing (2.114), engine publishers and the telemetry observer (E-2), managed payloads.
  2. E-1 to E-5 of `ecs-event-bus-design.md` §2 are accepted. Event types register with `TypeRegistry::event<E>()` like components (description and fields required, member count checked); systems declare `publishes<…>` and `subscribes<…>`, registration refuses unregistered event types, and an undeclared publish or subscribe throws `RunError`. For E-5, each queue keeps one reused byte buffer and payloads are copied in and out, which needs no allocation once warm while payloads are unmanaged.
  3. Reference clearing (D-18, srs.fr.2.44, runtime part): after every command playback and every direct `World::destroyEntity`, every `EntityId` field of a component type that refers to a destroyed entity becomes `noEntity`, including entities created and destroyed in one phase. The built-in Hierarchy links are kept by the hierarchy code; event payloads keep their IDs (srs.fr.2.115). The Edit-mode states of srs.fr.36.75 ("Missing (was ID n)") belong to the Inspector.
  4. Copy, paste and duplicate remapping (srs.fr.2.43 second half, 2.66) comes with US-2.12. The first half of srs.fr.2.43 holds because `.scene` files keep entity IDs (DEC-49.1).
  5. A subscription is a member function of the subscribing system's own class, bound to its instance. It may be made at any time; one made during a dispatch takes effect after that dispatch point. There is no `unsubscribe` until srs.fr.2.114, so `subscribe` returns nothing.
  6. `World::beginRun()` restarts the sequence numbers, discards events still queued from the earlier run and lets every existing subscription receive the new run's events.
  7. The schema lists the event types with their fields, and each subscription with the phases its handler can run in (D-22): its publishers' phases, plus the next dispatch point after a publisher's own handlers, also across the end of the tick.
  8. A handler's time is added to its system's time in that tick (srs.fr.2.17).
- **Rationale:** items 1, 3 and 4 are the owner's choices. The disabled-subscriber rule costs one check now that systems and groups can be disabled (DEC-48.1). Clearing in direct destroys as well keeps one rule for every runtime destroy, the Editor's Play mode included.
- **Consequences:** systems communicate through events from now on; gameplay stories add their event types with `types.event<E>()`. The telemetry story adds the event observer and the final statuses. US-2.12 adds copy remapping.
- **Docs updated:** `design/ecs-event-bus-design.md` (final SRS numbers, built items), `design/ecs-api-design.md` §9, §12, §13, §17, `design/ecs-design.md` §4.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** completes DEC-46.2 for E-1 to E-5; D-18, D-22; DEC-48.1, DEC-49.1.
- **Amendments:** 2026-12-29 — `E-1`'s `SystemContext&` handler parameter is replaced by `EventContext&` (wrapping the same `SystemContext`) by DEC-569.1.

### DEC-51.1 — US-2.12 keeps entity IDs stable across loads and copies; the project metadata file and prefab IDs come later
- **Date:** 2026-11-30
- **Status:** Accepted (carried by the US-2.12 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-2.12) for items 1, 4 and 5, 2026-11-30; the reviewer of the US-2.12 pull request for items 2, 3 and 6   **Recorded by:** claude-code/opus-5.5/us-2.12
- **Human's words:** asked how much of the Editor watermark (srs.fr.2.62) to build, he chose "Motor tarafı + kanca" (the engine side with a hook); asked about prefab-local IDs (srs.fr.2.67), "Prefab hikâyelerine bırak" (leave them to the prefab stories); asked what saving does with a reference outside the scene (srs.fr.2.65), "Boş yaz + uyarı" (write it empty, with a warning).
- **Context:** US-2.12 (srs.fr.2.62 to 2.67) asks for stable entity IDs across saving, loading, additive scenes, copies and prefabs. Runtime IDs (2.63) exist since US-2.1. The project has no metadata file and no prefabs yet (EP-36). `ecs-api-design.md` §4 leaves Editor IDs to the Editor and collisions to the scene loader. DEC-50.1 moved copy remapping of references (srs.fr.2.43, 2.66) here.
- **Options considered:** watermark: the engine side with a hook to save it, the same plus a project metadata file, or only the scene's highest ID; prefab-local IDs: with the prefab stories or as unused types now; a reference outside the scene when saving: written empty with a warning, or the save refused.
- **Decision:**
  1. `EditorIdAllocator` in `engine/scene` holds the project's watermark: `next()` returns the watermark plus 1 after the caller's save function has stored the new value, and refuses without issuing an ID when no Editor ID remains or saving fails; `raiseTo()` never lowers it. The Editor's project stories store it in the project's metadata.
  2. Every `.scene` file records `highestId`, the highest ID the scene has used: the value from its load or its highest entity ID, whichever is higher. It is required: `0` when the scene has used no ID, otherwise an Editor-range ID, and a file without it or with another value is refused. No file was saved between US-2.4 and US-2.12, so the format stays version 1. `sceneHighestId()` reads it when a project opens. Işık Dönger (reviewer) chose required over optional on 2026-12-01: an optional member would let an old file give out a deleted entity's ID again.
  3. On load, an entity whose ID a loaded entity already uses gets a new ID (srs.fr.2.64): the next runtime ID at runtime, the next Editor ID in Edit mode after the allocator is raised to the file's highest ID. Every new ID is issued before the World changes, and in Edit mode a refused one refuses the load. Parent links and references in the file follow; a warning names the scene and both IDs; the load result lists the changes, so the Editor marks the scene as changed. Persistent entities (srs.fr.2.69) come with their story.
  4. A scene file refers only to its own entities (srs.fr.2.65). Saving writes a reference to another scene's entity or to a runtime entity as empty, with a warning, and the World keeps it; loading empties a reference to an entity that is not in the file, with a warning, and lists it so the Editor can show the field as Missing (srs.fr.36.75).
  5. Prefab-local IDs (srs.fr.2.67) and instantiating prefabs (srs.fr.2.66, prefab part) come with the prefab stories of EP-36.
  6. `copyEntities()` in `engine/scene` copies entities with their descendants (srs.fr.2.66): new Editor IDs from the allocator or runtime IDs, the same name, flags, tag, layer, components and kept placeholders; references between copies point to the copies, other references stay only when their target is in the copy's scene; a copied root joins its original's parent when that parent is in the copy's scene. Every new ID is issued first, so a refused one copies nothing.
- **Rationale:** items 1, 4 and 5 are the owner's choices. Issuing every new ID before the World changes keeps a refused load or copy from leaving half of it behind.
- **Consequences:** the Editor's project and scene stories create the allocator with their saved watermark, raise it with `sceneHighestId()` of every scene when a project opens, pass it to `loadScene` and `copyEntities` in Edit mode, and keep each scene's `highestId` for its next save.
- **Docs updated:** `design/scene-file-format.md`, `design/ecs-design.md` §7, `design/ecs-api-design.md` §4, `guidelines/repository-structure.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** extends DEC-49.1; follows DEC-50.1 item 4; DEC-46.3.

### DEC-63.1 — US-6.1 registers gameplay systems through their own path, `addGameplay()`
- **Date:** 2026-11-30
- **Status:** Accepted (carried by the US-6.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-6.1) for item 1, 2026-11-30; the reviewer of the US-6.1 pull request for items 2 and 3   **Recorded by:** claude-code/opus-5.5/us-6.1
- **Human's words:** asked how to make srs.fr.6.1 a rule while engine and game systems are registered the same way and project scripts do not exist yet, he chose "Ayrı kayıt yolu" (a separate registration path).
- **Context:** srs.fr.6.1 defines gameplay systems as systems registered by the game's project scripts that belong to a group of the GameplayInput or GameplayRules phase; srs.fr.6.2 to 6.4 keep gameplay decisions, state and randomness in them. Engine systems such as `PhysicsSyncIn` and `PhysicsSyncOut` belong to no group (srs.fr.2.127) and run in other phases.
- **Options considered:** a separate registration path for project scripts; a flag every system declares in `describe()`, with engine systems marking themselves; only documented rules and tests.
- **Decision:**
  1. `SystemScheduler::addGameplay()` registers a gameplay system. It refuses, like `add()` and also, a system without a group, one whose group is not in the GameplayInput or GameplayRules phase, and one that declares untracked writes (D-27). Engine code keeps using `add()`, and the project scripts' registration interface (srs.fr.2.37) will call `addGameplay()`.
  2. The schema marks each system `gameplay`, so the Semantic Graph can tell gameplay systems from engine systems.
  3. srs.fr.6.2 and 6.3 are design rules (`ecs-design.md` §3): C++ cannot check them fully. Each World creates its own system instances (D-23), and a test shows two Worlds keep separate state; srs.fr.6.4 is the access check of `random()` (DEC-48.1).
- **Rationale:** item 1 is the owner's choice; it changes nothing for engine systems and their tests.
- **Consequences:** game code and demo systems register with `addGameplay()` inside a group.
- **Docs updated:** `design/ecs-design.md` §3, `design/ecs-api-design.md` §8.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** D-10, D-23, D-27; DEC-48.1.
### DEC-61.1 — US-5.1 turns keys into input actions with an Input Map, adds the agent's input source and writes input recordings; the Input tab, the bridge wiring and the run counter come later
- **Date:** 2026-11-30
- **Status:** Accepted (carried by the US-5.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Arda Karabulut (owner of US-5.1) for items 1 to 3, 2026-11-30; the reviewer of the US-5.1 pull request for items 4 and 5   **Recorded by:** claude-code/opus-5.5/us-5.1
- **Human's words:** asked how much of the keyboard translation to build, he chose "Map + çeviri + raylib" (the map, the translation and raylib); asked about the Playtest Agent's input, "Kaynak sınıfı, köprü sonra" (a source class, the bridge later); asked about input recordings, "Biçim + güvenli yazma" (the format and safe writing).
- **Context:** US-5.1 (srs.fr.5.1 to 5.4) asks for keyboard input turned into actions with an Input Map, a new project's default actions and bindings, agent actions through the keyboard's interface and an input recording of every Play mode session and agent run. `engine/core` had `InputAction`, `InputActionState`, `IInputSource` and the keyboard queue, but no key reached the queue. The Input tab (srs.fr.5.22), the recording format's reader (srs.fr.5.12 to 5.17) and the run counter (srs.fr.7.12) belong to other stories.
- **Options considered:** keyboard: an Input Map type with translation and raylib keys, or only the fixed default keys; agent: a source class, or that plus the AgentBridge wiring; recording: the format with the writing rules of srs.fr.5.18, the format written once at the end, or later.
- **Decision:**
  1. `engine/core` gets `Key`, `KeyEvent`, `InputMap` and `KeyTranslator`. `InputMap::defaults()` holds the five actions with the bindings of srs.fr.5.28. The translator ignores key repeat (srs.fr.5.24), holds an action while any of its keys is held and gives a transition for every action a key is bound to (srs.fr.5.25); an action the map lacks never fires (srs.fr.5.26). `IWindow::keyEvents()` reports each render frame's key changes; `RaylibWindow` compares key states after each poll. `ApplicationConfig::inputMap` is the map of the run, which the Editor chooses by srs.fr.5.22; the Input tab and the Player Input asset come with their stories.
  2. `AgentInputSource` is the Playtest Agent's `IInputSource`: a function gives each tick's transitions, applied by the keyboard's rules (srs.fr.5.3). Turning the AgentBridge's `Action` into transitions comes with the bridge and Playtest Agent stories.
  3. `InputRecorder` writes the format of `design/input-recording-format.md` (srs.fr.5.12) by the rules of srs.fr.5.18: the header with the completion flag off, an entry per tick with transitions, a marker of the ticks executed every 60 ticks, and the length with the flag on at a normal end; an error end keeps the flag off (srs.fr.5.19), and a write failure stops writing and is logged once (srs.fr.5.21). The host opens it at `Runs/run-<n>.input` with the run number and passes it as `ApplicationConfig::inputRecorder`; the run counter of srs.fr.7.12, Play mode and the headless runner that do so come with their stories.
  4. The length is padded to 20 characters and the flag to three, so the normal end writes both in place.
  5. `RaylibWindow` reads key state once per poll, so a key pressed and released between two polls is not seen and the changes of one render frame come in key order. Focus loss (srs.fr.5.8, 5.9) comes with US-5.3.
- **Rationale:** items 1 to 3 are the owner's choices. Keeping keys, maps and recordings in `engine/core` lets headless runs, tests and the Editor share them without the graphics framework (R-4).
- **Consequences:** the Editor's Play mode opens a recorder for each session; the headless runner does so for agent runs; the playback story reads the files; the Input tab edits `InputMap`.
- **Docs updated:** `design/input-recording-format.md` (new), `architecture/engine-layer.md`, `docs/README.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-042 item 4, DEC-051, DEC-059; DEC-038 (AgentBridge).
### DEC-166.1 — The agent boot budget is 60 KB
- **Date:** 2026-12-01
- **Status:** Superseded by DEC-569.2
- **Decided by:** Işık Dönger (raise the budget) and Arda Karabulut (60 KB), 2026-12-01   **Recorded by:** claude-code/opus-5.5/166
- **Human's words:** told that the boot files were full, Işık answered that the budget should be raised ("size arttırsın o zaman", relayed by Arda); asked how large, Arda chose "60 yap o zaman" (make it 60).
- **Context:** DEC-152.1 item 6 set the boot budget at 50 KB when the boot files were 50,132 bytes, about 1 KB below it, and four pull requests filled it the same day. On 2026-12-01 `main` is at 51,186 of 51,200 bytes. Every decision adds a 70 to 100 byte row to `decision-index.md`, so a pull request that records a decision fails the `docs` check. About 33 Increment 1 stories are still open.
- **Options considered:** 56 KB (the rest of Increment 1 with about 2 KB to spare); 60 KB (also part of Increment 2); keeping 50 KB and moving content out of the boot files (the archived index rows, a shorter `AGENT-PROTOCOL.md`).
- **Decision:** `tools/check_boot.py` keeps the boot files other than the handoff log under 60 KB (61,440 bytes) instead of 50 KB. The rest of DEC-152.1 stays.
- **Rationale:** each extra KB costs an agent session about 250 to 300 tokens, small next to a session, while a full budget stops every pull request that records a decision.
- **Consequences:** about 9 KB of room: the rest of Increment 1 and part of Increment 2. When it fills again, old index rows can move to an archive the way handoff entries do (DEC-152.1, "Revisit when").
- **Docs updated:** `tools/check_boot.py`, `docs/agents/README.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** amends DEC-152.1 item 6 (the 50 KB budget).

### DEC-196.1 — CI builds run one compile per core, and MSVC compiles a project's files in parallel
- **Date:** 2026-12-02
- **Status:** Accepted (carried by pull request #196, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (speed up the checks of stacked PRs), 2026-12-02   **Recorded by:** claude-code/opus-5.5/196
- **Human's words:** "Is there a way to speed up github actions and checks workflow for stacks? I find myself waiting a lot for checks to pass when reviewing/merging stacks one-by-one."
- **Context:** on stack #194 the macOS `build` job took 17 to 18 minutes whenever an editor file missed the compiler cache (main run 46957179058, PR run 46957843929), and 1 to 3 minutes otherwise. Its log shows every compile finished within a minute, then nothing for 15 minutes before the link. `cmake --build --parallel` with no number lets make start every file at once: 77 compilers started within two seconds on the 3-core, 7 GB `macos-latest` runner, so the runner ran out of memory and swapped. A run on 2026-11-30 (46518025593) stalled the same way for 35 minutes. Windows took 6 to 8 minutes because the Visual Studio generator compiles a project's files one at a time (`engine_tests` alone about 3 minutes).
- **Options considered:** a fixed job count per core; `CMAKE_BUILD_PARALLEL_LEVEL`; for Windows, Ninja plus sccache (DEC-173.1 item 2) or MSVC's `/MP`.
- **Decision:**
  1. The `build` job passes the runner's core count to `cmake --build --parallel` (`sysctl -n hw.ncpu` on macOS, `NUMBER_OF_PROCESSORS` on Windows, `nproc` on Linux); `bridge-benchmark` passes `nproc`.
  2. The Windows build step set `CL=-MP` (MSVC's `/MP`) on the PR's first runs, which took Windows from 6 to 8 minutes to 4m11 (run 46968870864); DEC-196.3 replaces it with the compiler cache and msbuild's `UseMultiToolTask`.
- **Rationale:** a compile per core keeps a cache miss at normal compile speed instead of swapping.
- **Consequences:** a cold macOS build should take minutes, not a quarter of an hour; the PR's own runs show the new times. Windows may use up to cores × cores compilers at once (msbuild projects × parallel files), which its 16 GB runner holds.
- **Docs updated:** `.github/workflows/ci.yml`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-173.1 (compiler cache), DEC-029 (CI platforms).

### DEC-196.2 — A PR stacked on another PR runs only the quick CI checks until it targets main
- **Date:** 2026-12-02
- **Status:** Accepted (carried by pull request #196, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger, 2026-12-02   **Recorded by:** claude-code/opus-5.5/196
- **Human's words:** chose "Quick checks while stacked" when asked "Run only quick checks on PRs stacked on another PR?"
- **Context:** each merge in a stack restarts CI on every PR above it (GitHub rebases or retargets them), and each run asks for a macOS runner. On stack #194 macOS jobs queued 5 to 10 minutes behind each other, ahead of the PR about to be merged. The upper PRs' Windows and macOS results are thrown away anyway when they rerun after the merge below. The `dependencies` job also failed on upper PRs whose blockers were the stories below them (US-28.3, US-28.4).
- **Options considered:** quick checks while stacked; full checks on every PR.
- **Decision:**
  1. The `changes` job builds the `build` matrix: a pull request whose base is not the default branch gets only `headless`; every other run gets Windows, macOS and `headless`. All other jobs run as before.
  2. GitHub retargets a stacked PR to `main` when the PR below merges; the `edited` (base change) or `synchronize` event starts a full run, so `ci-ok` on a PR that targets `main` always includes Windows and macOS.
  3. `tools/check_blockers.py` reports open blockers as warnings and passes while the PR is stacked; it fails as before once the PR targets `main`.
- **Rationale:** the human's choice; it frees the macOS runners for the PR being merged and keeps the full gate where the merge to `main` happens.
- **Consequences:** an upper stack PR shows no Windows or macOS result until it reaches the bottom of the stack, so a platform-only break surfaces one merge later.
- **Docs updated:** `.github/workflows/ci.yml`, `tools/check_blockers.py`, `guidelines/git-workflow.md` §3 and §4.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-158.1 (stacked PRs), DEC-196.1, DEC-029 (CI platforms).

### DEC-196.3 — The Windows CI build uses ccache through the Visual Studio generator
- **Date:** 2026-12-02
- **Status:** Accepted (carried by pull request #196, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger, 2026-12-02   **Recorded by:** claude-code/opus-5.5/196
- **Human's words:** asked "Is it also possible us to switch windows build in a way it can be cached", then "you can wait and add after seeing the current time".
- **Context:** with `/MP` (DEC-196.1) the Windows job took 4m11 and was still the slowest; macOS with a warm cache took 2m34. DEC-173.1 item 2 left Windows uncached because the Visual Studio generator ignores compiler launchers.
- **Options considered:** Ninja plus sccache or ccache with a CI-only generator; ccache behind the Visual Studio generator (ccache's documented `CLToolExe` setup).
- **Decision:**
  1. The Windows `build` job downloads ccache 4.11.3 (checked against its SHA-256), copies `ccache.exe` as `cl.exe`, and configures `windows-debug` with `CMAKE_VS_GLOBALS` `CLToolExe=cl.exe;CLToolPath=<that folder>;TrackFileAccess=false;UseMultiToolTask=true`, so msbuild calls ccache, which calls MSVC.
  2. CI sets `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded` (`/Z7`): each object holds its debug info, which ccache can store; a shared PDB (`/Zi`) cannot be cached.
  3. `UseMultiToolTask` compiles a project's files in parallel and replaces `CL=-MP`, which hands MSVC several files per call that ccache cannot cache.
  4. Windows uses the same cache steps as macOS and Ubuntu (`ccache-Windows-windows-debug-<sha>`, 500 MB).
- **Rationale:** the generator, preset and build folder stay what developers use; only CI adds the cache settings.
- **Consequences:** CI's Windows objects carry `/Z7` debug info while local builds use PDBs; the two only differ in where debug info lives. Another up to 500 MB of cache per push.
- **Docs updated:** `.github/workflows/ci.yml`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-173.1 item 2, DEC-196.1 item 2.
### DEC-173.1 — CI compiles with ccache on macOS, Ubuntu and the bridge benchmark, and caches pip; Windows stays without a compiler cache
- **Date:** 2026-12-01
- **Status:** Accepted (carried by pull request #173, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (add caching to the CI jobs), 2026-12-01   **Recorded by:** claude-code/opus-5.5/173
- **Human's words:** asked for "caching in ci jobs" in a CI pull request opened after stack #172 and PR #168 merged, then "does any other ci require caching?"
- **Context:** the `build` job caches only the FetchContent sources (PB-004.2); every run compiles our code and Box2D, raylib, GoogleTest and Dear ImGui from scratch. The macOS job of PR #167 compiled for 17.5 minutes; `main` runs take 7 to 10 minutes, Windows about 4.
- **Options considered:** ccache on macOS and Ubuntu; sccache on all three (MSVC included); also caching the whole `build/<preset>` folder.
- **Decision:**
  1. On macOS and Ubuntu the `build` job installs ccache and configures with `CMAKE_C_COMPILER_LAUNCHER` and `CMAKE_CXX_COMPILER_LAUNCHER=ccache`. `.ccache` (500 MB, compressed) is restored from the newest `ccache-<OS>-<preset>-` cache (a PR also sees `main`'s) and saved under the commit before the tests, also when the build fails. The job prints `ccache --show-stats`.
  2. Windows gets no compiler cache: `windows-debug` uses the Visual Studio generator, which ignores compiler launchers, and the job is already the fastest. Revisit if it becomes the slowest (Ninja plus sccache).
  3. The `build/<preset>` folder itself is not cached: stale CMake state could hide configure errors, while ccache checks each compile by its inputs.
  4. The `bridge-benchmark` job uses the same ccache setup (cache `ccache-bridge-`, 300 MB); it and the `python` job cache pip downloads with `actions/setup-python`'s `cache: pip`. Jobs under 15 seconds get no cache.
- **Rationale:** ccache needs no change to the presets developers use, and a cache miss only costs the normal compile.
- **Consequences:** each push stores up to about 1.3 GB of cache (three jobs); GitHub evicts the oldest entries past the repository's 10 GB limit.
- **Docs updated:** `.github/workflows/ci.yml`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** PB-004.2 (dependency cache), DEC-029 (CI platforms).

### DEC-58.1 — US-4.1 draws sprites from a window-free draw list in `engine/rendering`, finds images through an injected lookup and adds the Sprite and Unlockable components
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-4.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (owner of US-4.1) for items 1 to 3, 2026-12-01; the reviewer of the US-4.1 pull request for items 4 to 6   **Recorded by:** claude-code/opus-5.5/8c89
- **Human's words:** asked how the renderer gets a sprite's image, she chose "Lookup seam + placeholder"; asked what US-4.1 builds for srs.fr.4.4, "Both components, data only"; asked how far srs.fr.4.2 goes, "Full rule via a scene-order input".
- **Context:** US-4.1 (srs.fr.4.1 to 4.5) draws entities from their Sprite and Position. No asset registry or image loading exists (EP-23 is not in Increment 1), the Sprite and Unlockable components were designed (`ecs-design.md` §2) but not built, state sprites were marked "Later", and the World has no list of loaded scenes or persistent entities.
- **Options considered:** images: an injected lookup with a placeholder, or placeholders only; srs.fr.4.4: both components now (data only), or Sprite only with srs.fr.4.4 moved to US-12.2; srs.fr.4.2: the full rule with the scene order as an input, or order in layer and Hierarchy order only.
- **Decision:**
  1. `engine::rendering::ISpriteAssets` gives the image file of a sprite asset; `MapSpriteAssets` registers files by asset name (the AssetId is the name's hash, DEC-042 item 7). The host fills it; the asset database of EP-23 replaces it. A renderer draws a sprite whose asset is unknown or whose image does not load as a 1 m square in its tint and logs a warning once per asset.
  2. `SpriteComponent` (sprite, tint as RGBA `uint32` with red in the highest byte, order in layer, flips, `lockedStateSprite`, `unlockedStateSprite`) and `UnlockableComponent` (the fields of srs.fr.22.44) are data-only components in `engine/ecs/render_components.hpp`, registered by `registerRenderComponents`. The state-sprite list of srs.fr.22.36 is one field per state until the ECS has array fields, so it never holds two entries for one state. US-12.2 adds the gameplay system that unlocks.
  3. `buildSpriteDrawList(const World&, const SceneOrder&)` gives a frame's sprites in draw order. `SceneOrder` lists the active scene and the other loaded scenes in load order plus the persistent roots; persistent roots and their descendants are the second slot, and an entity of a scene not listed comes last. The host that loads scenes fills it (US-15.1, Play mode).
  4. The window-free part lives in the new target `engine/rendering` (`engine::rendering`, links only `engine::ecs`), as `repository-structure.md` planned; `rendering-raylib`'s `SpriteRenderer` (an `IFrameRenderer`) only places and draws what it gives, so the rules are tested headless (R-4, R-6).
  5. Hierarchy order is the order of `scene-file-format.md`: roots in ascending ID, each followed by its subtree depth first in sibling order. An entity is drawn when its own enabled flag is on (DEC-48.1: a disabled parent does not hide its children). An entity without a Position passes its parent's transform on, as in PhysicsSyncIn.
  6. Until the camera (US-4.2), the world origin is the screen centre. An image is drawn at its own pixel size times the world scale (32 px/m, DEC-036, so a 32-pixel image is 1 m at scale 1); a negative scale mirrors it on top of the flips.
- **Rationale:** items 1 to 3 are the owner's choices. A const `World&` makes srs.fr.4.5 a compile-time rule, and keeping sorting, transforms and sprite choice out of raylib lets every rule run in the headless tests.
- **Consequences:** the editor's Game view (US-20.1, US-17.2) and the camera (US-4.2) build on `SpriteRenderer` and `toScreen`; US-15.1 fills `SceneOrder`; EP-23 implements `ISpriteAssets`; US-12.2 writes `isUnlocked`.
- **Docs updated:** `design/ecs-design.md` §2, `architecture/engine-layer.md` §5, `guidelines/repository-structure.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-007, DEC-015, DEC-036, DEC-042 item 7, DEC-046, DEC-48.1, DEC-49.1; srs.fr.4.1 to 4.5, 22.36, 22.44.
### DEC-174.1 — Code, project docs and the Editor's mode switch say "windowed mode" instead of "normal mode"
- **Date:** 2026-12-01
- **Status:** Accepted (carried by pull request #174, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (saved point, 2026-11-17; asked for in the project thread, 2026-12-01)   **Recorded by:** claude-code/opus-5.5/174
- **Human's words:** after DEC-160.1 renamed the requirements: "Can you rename them now aswell" (the code, the project docs and the GitHub issues).
- **Context:** DEC-160.1 renames the run mode with a window to "windowed mode" in the requirements and left the code, the architecture docs and the UI as a follow-up.
- **Decision:** comments, test names (`WindowedMode…`), `Application::runWindowed()` and `runningWindowed_`, the sandbox's `mode:` line, the Editor toolbar's mode switch (Windowed / Headless), the bug report template's mode options and the engineering docs say "windowed mode". "Normal end" (a run that finished without error) and other uses of "normal" are unchanged. The GitHub issues of US-1.1, US-1.2, US-1.3, US-4.1, US-4.2, US-17.2, EP-05 and EP-07 were reworded the same day.
- **Rationale:** one name for the mode in the requirements, the code and the UI.
- **Consequences:** none in behaviour. The Figma frames were updated the same day: the mode switch shows Windowed / Headless in every frame with the toolbar.
- **Docs updated:** `history/decision-log.md`, `history/decision-index.md`, and the renamed engineering docs (architecture, design, testing, process, troubleshooting, agents).
- **Course documents affected (for humans):** none beyond DEC-160.1; any SRS-B figure showing the toolbar mode switch still says "Normal".
- **Supersedes / Related:** DEC-160.1.

### DEC-80.1 — The Editor opens a project from `--project <folder>`, with `aegis.project`, `Assets/` and a per-user area `.aegis/user/`
- **Date:** 2026-12-01
- **Status:** Accepted (the per-user area decided by a human; the rest carried by the US-15.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger: do the enabling step as the first commit of the US-15.1 branch (2026-11-23), per-user area inside the project (2026-11-22)   **Recorded by:** claude-code/opus-5.5/us-15.1
- **Human's words:** chose "Inside the project: .aegis/user/" over "OS app-data folder" on a decision card (2026-11-22); "OKey then can you start on US15-1" (2026-12-01).
- **Context:** no Increment 1 story opens a project (EP-13 is not in Increment 1), but srs.fr.15.1, 14.1, 17.9 and 33.21 assume one is open, and the AI Assistant had no per-user area for its chats and settings.
- **Decision:**
  1. `editor --project <folder>` opens the project in the folder. A folder without `aegis.project`, also one that does not exist yet, becomes a new project named after the folder, with a random 32-digit hexadecimal ID. Without the option no project is open. The Project Hub (US-13.3) replaces the option later.
  2. `aegis.project` (srs.fr.13.29) is JSON: `format` `"aegis-project"`, `version` 1, `id`, `name` and `editorIdWatermark`, the project's Editor ID watermark of srs.fr.2.62. Members a build does not know are kept when it rewrites the file, which it does through a temporary file.
  3. `<project>/Assets/` holds the project's assets; the scene file pickers start there.
  4. `<project>/.aegis/user/` is this user's area of the project (AI and Privacy settings, chats, recent scenes). The Editor writes a `.gitignore` of `*` into it, so git never picks it up.
  5. Window-free `editor::ProjectPaths` (implements `aegis::assistant::UserProjectPaths`) and `openProjectFolder()` in `editor_core`. With a project open, the AI Assistant's chats live in its per-user area, the chat follows its AI and Privacy settings, and Project Settings shows the AI and Privacy controls (US-33.5's store, request runner and controller). Test Connection uses the gRPC AgentBridge when the build has `AEGIS_WITH_GRPC_BRIDGE`, otherwise it reports the service as unavailable.
- **Rationale:** the smallest step that gives US-15.1 and the AI settings a real project without building the Project Hub, and without an SRS-B scope change.
- **Consequences:** to try the Editor with a project, start it with `--project`. srs.fr.13.20 ("Not an Aegis project") applies to the Hub, not to this developer option.
- **Docs updated:** `editor/src/main.cpp` usage comment, `docs/agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-048 (the editor hosts the engine), US-33.5, US-13.3.

### DEC-80.2 — How the Editor creates, opens and saves scenes in Increment 1
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-15.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-15.1 (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-15.1
- **Human's words:** "OKey then can you start on US15-1."
- **Context:** US-15.1 needs a World in the Editor, a Camera, the Unsaved Changes dialog (F-01, US-15.3) and toasts (US-35.3), and the last two are not Increment 1 stories. The SRS leaves open whether a new scene counts as unsaved and how a never-saved scene takes part in Save As.
- **Decision:**
  1. The Editor has one ECS World (core, physics and input components) behind `EcsSimulation`, with no systems in Edit mode. `editor::SceneWorkspace` in `editor_core` holds the loaded scene; Increment 1 loads one scene at a time, so the items of srs.fr.15.24 are that scene or none.
  2. New Scene's Camera is an entity named "Camera" with a Position; the Camera component comes with US-4.2.
  3. A new scene starts with unsaved changes ("Untitled*"), because its Camera is in no file; closing or replacing it asks first.
  4. Open Scene shows the file picker first and applies the unsaved-changes check only when a file was picked, so cancelling the picker never asks. A file that cannot be loaded is checked in a scratch World first, so the loaded scene stays.
  5. Save As of a scene that was never saved is its first save and keeps the entity IDs; Save As of a saved scene writes copies with new IDs (srs.fr.2.84) and loads them in place of the old scene.
  6. The recent scenes are kept per user in `<project>/.aegis/user/recent-scenes.json`, by asset name (path relative to the project).
  7. Until US-15.3 and US-35.3: a minimal Unsaved Changes dialog (item list; Save, Don't Save, Cancel; Save goes on only when every save succeeded) and minimal toasts in the bottom-right corner (3 s, errors 6 s), each also written to the Console. Closing the main window and File > Exit use the same dialog.
  8. An unsaved scene's asset ID is `assetIdFromName("untitled:<n>")`; a saved scene's is the hash of its asset name.
- **Rationale:** the smallest set of choices that meets srs.fr.15.1 to 15.10 and never loses unsaved work without asking.
- **Consequences:** US-15.3 and US-35.3 replace the minimal dialog and toasts. US-18.x and US-22.x call `SceneWorkspace::markChanged()` when they change the scene. A native file picker blocks the main window while it is open, so the Console may report that the simulation ran slower than real time.
- **Docs updated:** `docs/agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-80.1, DEC-49.1 (scene file format), DEC-51.1 (stable IDs).

### DEC-80.3 — nativefiledialog-extended v1.4.1 opens the operating system's file pickers
- **Date:** 2026-12-01
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-01   **Recorded by:** claude-code/opus-5.5/us-15.1
- **Human's words:** chose "nativefiledialog-extended" over "tinyfiledialogs" and "No library: in-app picker" on a decision card asking which library should open the OS file picker for Open Scene and Save As.
- **Context:** srs.fr.15.2 and 15.9 ask for the operating system's file picker; raylib and Dear ImGui have none. A new library is a decision (S-5, coding-standards §6).
- **Decision:** nativefiledialog-extended v1.4.1 (zlib licence), fetched like the other libraries, only when raylib is on, and linked only into the editor executable (`NativeSceneFileDialogs`). Its submodules are not fetched and its Wayland support is off (raylib's window is X11 on Linux); on Linux it needs GTK 3.
- **Rationale:** real Windows and macOS dialogs through their native APIs, and a CMake target like the other dependencies.
- **Consequences:** a Linux build with raylib needs `libgtk-3-dev`. The headless preset does not fetch it.
- **Docs updated:** `cmake/Dependencies.cmake`, `docs/agents/state/current-status.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-063 (Dear ImGui), DEC-023 (dependencies).

### DEC-82.1 — Undo steps are snapshots of the loaded scene before and after each user action
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-16.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-16.1 stacked on US-15.1 (2026-12-01); the design is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-16.1
- **Human's words:** "Better yet, can you work on also US-16.1 and US-17.2 in paralel and as a stack."
- **Context:** srs.fr.16.1 puts every change to entities, components, field values, hierarchy and scene membership on one history; no Increment 1 editing command exists yet (US-18.x and US-22.x add them).
- **Decision:**
  1. `editor::UndoHistory` (window-free, `editor_core`) records one step per user action through `perform(name, change)`: the loaded scene's state before and after the change (`SceneState`: each entity's ID, name, flags, tag, layer, parent and component bytes, in hierarchy order). Undo and redo destroy the scene's entities and recreate the other state with the same IDs (srs.fr.2.105), then mark the scene as changed.
  2. Edit > Undo and Redo (Ctrl+Z, Ctrl+Y) name the step ("Undo Move Player", srs.fr.16.4) and are disabled while their stack is empty.
  3. New Scene, Open Scene and Open Recent clear the history; Save As remaps every step to the new entity IDs, entity references included (srs.fr.16.5, 16.22).
  4. Undoing back to the saved state still leaves the scene marked as changed.
- **Rationale:** one generic step type covers every kind of scene change the later stories make, without a command class per change; Increment 1 scenes are small, so a whole-scene snapshot per step is cheap.
- **Consequences:** editing stories wrap each user action in `UndoHistory::perform()`. The history has no size limit yet; a later story can cap it or move to per-entity steps if scenes grow. Prefab, data asset and Input Map steps (srs.fr.16.1) come with their stories.
- **Docs updated:** none beyond this entry and the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-80.2.
### DEC-85.1 — Play mode is the Editor's simulation, with a scene snapshot and its own tick counter
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-17.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-17.2 stacked on US-16.1 (2026-12-01); the design is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-17.2
- **Human's words:** "Better yet, can you work on also US-16.1 and US-17.2 in paralel and as a stack."
- **Context:** srs.fr.17.9 to 17.18 ask for Play, Pause and Step in the Editor, with every change made during play discarded on Stop. US-1.4 gave `Application` pause, resume and step (DEC-060), and the Editor's World holds the loaded scene (DEC-80.2).
- **Decision:**
  1. `editor::PlayMode` (window-free, `editor_core`) is the game loop's simulation whenever a project is open. In Edit mode a tick does nothing; in Play mode it runs the World's systems through an inner `EcsSimulation`.
  2. Play takes a snapshot of the loaded scene (`captureScene`, shared with US-16.1's undo steps); Stop destroys every entity, runtime ones included, and restores the snapshot with the same IDs.
  3. Play mode keeps its own tick counter, which starts at 0 for each Play; the toolbar shows "Tick N · M executed · S s" (srs.fr.17.15). The counter keeps its last values after Stop until the next Play.
  4. Play, Pause and Step are the Run menu's commands; the toolbar buttons call the same commands (Ctrl+P, Ctrl+Shift+P, Ctrl+Alt+P). Play shows the Game panel, turns the Play button blue, tints the main window and puts "Changes in Play mode are not saved" on top of the Inspector.
  5. During Play, Save, Save As, Undo and Redo are disabled; New Scene, Open Scene, Open Recent and closing the Editor stop Play mode first (srs.fr.15.25).
  6. The World's systems in Increment 1 are the input systems; physics is not wired into the Editor yet. No compile step exists (US-2.7 is later), so the compile-error check of srs.fr.17.10 has nothing to read and Play is never refused for it.
- **Rationale:** reusing the scene snapshot keeps one restore path for undo and Stop; a counter of its own makes every Play start at tick 0 while `Application` keeps counting across the whole session.
- **Consequences:** the Inspector shows live values in Play mode once US-22.x builds it; physics and the demo's gameplay systems are added to the Editor's World by their stories.
- **Docs updated:** none beyond this entry and the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-060, DEC-80.2, DEC-82.1.

### DEC-59.1 — US-4.2 draws through the active camera's view, adds the Camera component and keeps the Rendering settings in `aegis.project`
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-4.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-4.2 stacked on US-4.1 (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-4.2
- **Human's words:** "I want to work on US-4.2, 18.1, 18.2, 18.4, 21.1 in paralel as much as possible. This stack should also include already made pr#180 US-4.1."
- **Context:** srs.fr.4.6 to 4.11 need a camera, a view transform, a clear colour, a frame-rate rule and a texture filter. The Camera component (srs.fr.22.46), the active camera rule (srs.fr.4.12, US-4.3), the view transform rule (srs.fr.4.25, US-4.5) and the Rendering tab of Project Settings (EP-27) are not built, and none of US-4.3, US-4.5 or EP-27 is in Increment 1. No Game view hosts `SpriteRenderer` yet (US-20.1).
- **Decision:**
  1. `CameraComponent` (`zoom`, `followTarget` as an entity reference, `hasBounds`, `boundsMin`, `boundsMax`) joins `render_components.hpp`. Bounds are a flag plus two corners, as the ECS has no optional field.
  2. `engine::rendering` gets the minimum of srs.fr.4.12 and 4.25 that srs.fr.4.6 needs: `findActiveCamera` (first enabled Camera on an enabled entity in scene order, then Hierarchy order) and `cameraView` (camera world position, then follow when on, then bounds), with `ViewTransform` kept outside the ECS. A zoom that is not above 0 counts as 1. A lost follow target leaves the view at the camera's position; the retained position, the warnings and the Info log of srs.fr.4.13, 4.16, 4.27 and 4.28 stay with US-4.3, US-4.6 and US-4.7. With no camera the default view is used and "No active camera" is logged once per renderer (srs.fr.4.15).
  3. The Hierarchy walk of US-4.1's draw list moves into `forEachInHierarchyOrder` (`scene_order.hpp`), shared by the draw list and the camera search; the draw order is unchanged.
  4. `rendering::RenderingSettings` (clear colour, VSync, Target FPS, texture filter, with the factory defaults of srs.fr.27.45) is kept as the `rendering` member of `aegis.project` (srs.fr.27.5) and read into `ProjectMetadata`. A missing or invalid value keeps its default rather than refusing the project. EP-27 adds the window that edits it.
  5. `WindowConfig` gets `vsync`; `applyFrameRate` sets VSync and ignores Target FPS when VSync is on, otherwise waits for Target FPS with 0 as no limit. `SpriteRenderer` clears with the clear colour and sets each texture's filter from `ISpriteAssets::filterOf` and the project setting.
  6. The Editor's World registers the rendering components (`editor::makeEditorTypes`), and New Scene's Camera gets a Camera component (DEC-80.2 item 2).
  7. Until the Game view exists, `sandbox/camera_demo` is the hand-test host: a grid of placeholder sprites, a circling player and a following, bounded camera, with options for zoom, follow, bounds, Target FPS, clear colour, an image and the filter.
- **Rationale:** the smallest set that makes srs.fr.4.6 to 4.11 testable headless without building the other camera stories; keeping the settings in the project file is where srs.fr.27.5 puts them.
- **Consequences:** the Game view (US-20.1) hosts `SpriteRenderer` with `CameraFollow::Off` in Edit mode (srs.fr.4.26) and `On` in Play mode, and applies the project's Rendering settings. US-4.3, US-4.6 and US-4.7 extend `cameraView`. EP-23 implements `filterOf` from the image import settings.
- **Docs updated:** `design/ecs-design.md` §2, `architecture/engine-layer.md` §5, `guidelines/repository-structure.md`, `agents/state/current-status.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-58.1 item 6 (the fixed view), DEC-80.2 item 2, DEC-036, DEC-046; srs.fr.4.6 to 4.12, 4.15, 4.25, 22.46, 27.5, 27.42, 27.45.

### DEC-87.1 — US-18.1 builds the Hierarchy from a window-free model with rows that start expanded and flat t: and id: results
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-18.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-18.1 in the US-4.1 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-18.1
- **Human's words:** "I want to work on US-4.2, 18.1, 18.2, 18.4, 21.1 in paralel as much as possible."
- **Context:** srs.fr.18.1 to 18.7 describe the tree and its search, but not whether rows start folded, how `t:` and `id:` results are laid out, how a component name is matched or what an unnamed entity shows.
- **Decision:**
  1. `editor::HierarchyPanelModel` (window-free, `editor_core`) keeps the search text and the folded rows and builds the rows from the World each frame: roots in ascending ID, each followed by its children in sibling order (scene-file-format.md), under the scene name. It shows every entity of the World, so runtime entities appear during Play mode. `SceneWorkspace::world()` gives the panels the World.
  2. Rows start expanded; only folded rows are remembered, for the session. A text search ignores the fold state, keeps the parents of matches and highlights each match; the fold state returns when the search is cleared.
  3. `t:<component>` and `id:<number>` list the qualifying entities flat, without their parents, because "show only" (srs.fr.18.4, 18.5) leaves no room for parents. The component name ignores letter case and spaces, so `t:box collider` finds `BoxCollider`. An `id:` that is not a number shows nothing.
  4. An entity with an empty name shows "(unnamed)" in muted text and matches no text search.
- **Rationale:** the smallest layout that meets the requirements and keeps the logic testable without a window.
- **Consequences:** US-18.2 adds selection to the same rows, US-18.3 the row icons and badges, US-18.4 the + button, drag and drop and context menus. `reveal()` expands a row's parents for selection made elsewhere.
- **Docs updated:** none beyond this entry and the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-80.2, DEC-48.1; srs.fr.18.1 to 18.7.

### DEC-88.1 — US-18.2 keeps a multi-entity selection in `EntityNavigation` and centres an editor-only Scene view camera
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-18.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-18.2 in the US-4.1 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-18.2
- **Human's words:** "I want to work on US-4.2, 18.1, 18.2, 18.4, 21.1 in paralel as much as possible."
- **Context:** srs.fr.18.8 to 18.11 select one or several entities, show the selection in the Inspector, outline it in the Scene view and centre the Scene view camera. The selection seam (`EntityNavigation`, US-24.1) held one entity; the Inspector (US-22.1) and the Scene view (US-19.1) are not built.
- **Decision:**
  1. `EntityNavigation` holds a list of selected entities in selection order; the last one is the primary, which `currentSelection()` and `selectedEntity()` give, so single-entity readers (Console links, the AI Assistant's context) keep working. Selecting an event or a finding clears the entities.
  2. `HierarchyPanelModel::click` applies srs.fr.18.8 to 18.10 to the rows as shown: a plain click selects one entity and sets the anchor; Ctrl+click toggles one and moves the anchor; Shift+click selects the shown rows from the anchor to the clicked row, keeping the anchor, and acts as a plain click when the anchor row is hidden.
  3. `editor::SceneViewCamera` (window-free, editor state only) holds the Scene view's centre and zoom; a double-click centres it on the entity's world position (srs.fr.18.11). US-19.1 adds pan and zoom and draws the Scene view through it; srs.fr.21.13 places new entities at its centre.
  4. Until US-22.1 and US-19.1, the Inspector lists the selected entities (primary marked) and the Scene view shows its camera's centre, so the selection and srs.fr.18.11 can be checked by hand. Those stories replace both lines; the Scene view outline (srs.fr.18.8) comes with US-19.x.
- **Rationale:** one shared selection for every panel, without breaking its single-entity users.
- **Consequences:** US-22.1 shows the primary (or the shared values of several) from `selectedEntities()`; US-19.x outlines them. A stale ID (an entity destroyed by undo) stays in the list until the next click; panels skip IDs the World does not have.
- **Docs updated:** none beyond this entry and the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-068 (the navigation seam), DEC-87.1; srs.fr.18.8 to 18.11, 21.13.

### DEC-96.1 — US-21.1 creates Entity menu entities through `SceneWorkspace` with one undo step each; Demo items get fixed component sets
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-21.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for US-21.1 in the US-4.1 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-21.1
- **Human's words:** "I want to work on US-4.2, 18.1, 18.2, 18.4, 21.1 in paralel as much as possible."
- **Context:** srs.fr.21.1 to 21.7 create empty, shaped and demo entities, placed by srs.fr.21.13. The Hierarchy's + button (US-18.4, srs.fr.18.17) shows the same items, so US-21.1 sits below US-18.4 in the stack (the board's "21.1 blocked by 18.4" link points the wrong way). Collectible and Objective had no component type yet, the Inspector (US-22.1) that would edit a name is not built, and no system plays the demo roles until US-12.2.
- **Decision:**
  1. `editor::buildCreateEntityEntries()` builds Create Empty (Ctrl+Shift+N) and the 2D Object and Demo submenus once, for the Entity menu and the + button. They call `IEditorActions::createEntity(kind)`, enabled while a scene is loaded and the Editor is in Edit mode: Stop throws play-time changes away (srs.fr.17.25), so creating during play is left out until a story asks for it.
  2. `SceneWorkspace::createEntity` takes the next Editor ID, marks the entity as the loaded scene's and calls `buildNewEntity`; the view wraps it in one `UndoHistory` step named "Create <Name>", selects the new entity and reveals its row.
  3. Placement (`entityMenuPlacement`): exactly one selected entity of the active scene becomes the parent, at local position zero; otherwise the scene root at the Scene view camera's centre (DEC-88.1).
  4. Components: Empty = Position; Sprite = Position, Sprite; Box/Circle/Polygon = Position, Velocity, Sprite, RigidBody (Dynamic) and the matching collider; Camera = Position, Camera. Velocity joins every RigidBody because srs.fr.3.34 requires it. Demo: Player = dynamic body with no gravity and fixed rotation, Box Collider, PlayerInput; Obstacle = Sprite, Box Collider, tag Obstacle and no RigidBody (srs.fr.12.14); Collectible = sensor Circle Collider and Collectible; Unlockable = static body, Box Collider, Unlockable; Objective = sensor Box Collider and Objective. Collectible and Unlockable share one item (`demoItem()`, "item:Key"), so the pair works together. Sprites have no image, so each role has its own tint.
  5. `CollectibleComponent` (`itemId`) and `ObjectiveComponent` (no fields) are added to `engine/ecs/gameplay_components.hpp` as design/ecs-design.md §2 already describes them, registered in the Editor's types. Inventory waits for US-12.2 (array field), so the Player lacks one component srs.fr.3.34 lists until then.
  6. "Open its name for editing" (srs.fr.21.1) is done in the Hierarchy row: a text field focused with the name selected; Enter or a click elsewhere renames as one undo step "Rename <old name>", Escape keeps the old name. Names must be 1 to 64 bytes (the Name component's size). The Inspector's Name field (srs.fr.22.3) comes later.
- **Rationale:** one creation path for every entry point; undo, selection and saving work the same for all kinds.
- **Consequences:** US-18.4's + button reuses `buildCreateEntityEntries`. US-12.2 adds Inventory to the Player item. If an Editor ID cannot be issued the toast says why, and an empty undo step is left on the history.
- **Docs updated:** design/ecs-design.md §2.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-88.1, DEC-82.1, DEC-58.1, DEC-042 (tag list); srs.fr.21.1 to 21.7, 21.13, 3.34, 12.14.

### DEC-89.1 — US-18.4 gives top-level entities a saved order, builds Hierarchy drag and drop on it, and adds the + button and the E-01/E-02 menus
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-18.4 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger chose "Save a top-level order" over keeping roots in ID order (2026-12-01); the other choices are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-18.4
- **Human's words:** "Then I definitely want "Save a top-level order" option. Either also include the docs changes in the 18.4 pr or open a seperate docs pr for it."
- **Context:** srs.fr.18.18 moves a dragged entity among its siblings. Roots had no order of their own: the Hierarchy, the renderer's Hierarchy order and scene files all listed them in ascending ID, so top-level rows could not be reordered. Unity keeps a free root order and saves it in the scene.
- **Decision:**
  1. **Root order (RC-89.1).** `World` keeps a sort key per entity slot (`rootOrder()`): a new entity, or one that becomes a root, gets a key after every other root; `setParent(child, nullEntity, before)` places a root before another root (or last) and renumbers the roots. `World::roots()` lists them in that order. Children keep their sibling links; `setParent(child, parent, before)` places a child before a sibling.
  2. **Everything that walked roots in ID order now uses root order:** Hierarchy rows, `forEachInHierarchyOrder` (sprite draw order of srs.fr.4.2), scene saving, the undo and Play-mode snapshots, and Save As copies. Saving writes the roots in root order and loading creates them in file order, so the order survives with no new field; older files (roots in ascending ID) load unchanged.
  3. **Drag and drop (srs.fr.18.18 to 18.20):** a row is split in quarters: top quarter = above (blue line), bottom quarter = below (blue line), middle = onto (highlight, last child). Just below an expanded parent means above its first child. The empty area under the rows makes the entity a root. A drop into itself or a descendant is refused (no line, not-allowed cursor) and changes nothing. Each drop is one undo step "Move <Name>". Only the dragged row moves, not the rest of the selection. Drag and drop is off in Play mode.
  4. **+ button (srs.fr.18.17):** left of the search box; it shows `buildCreateEntityEntries()` (DEC-96.1).
  5. **Context menus (srs.fr.18.23):** E-01 and E-02 show all their items. The ones whose stories exist work: Rename (in-row editing of DEC-96.1), Create Empty Child, Select Children, Ask AI about This (E-01); Create ▸ at the scene root, Expand All, Collapse All (E-02). The rest are disabled until US-18.5/US-18.6 (not in Increment 1). Right-clicking an unselected row selects it alone.
  6. **Not doable yet:** srs.fr.18.21 and 18.22 drag prefab and sprite assets from the Project panel, which EP-23 builds after Increment 1. They stay unchecked on #89.
  7. **Hand-test follow-ups (Işık Dönger's hand test, 2026-12-01):** a click on the empty area under the rows clears the selection; `t:` matches part of a component name (`t:box` finds Box Collider; srs.fr.18.4 does not ask for the full name); a bare `t:` or `id:` keeps the full tree and shows a hint of what to type instead of an empty list.
- **Rationale:** the Unity behaviour the human asked for, with the smallest format impact (order in the file, no new field).
- **Consequences:** requirement change file `requirements/changes/89.md` (reword srs.fr.18.18, add RC-89.1 after srs.fr.2.20). Code that needs "the roots" should call `World::roots()`, not filter the EntityInfo pool. Queries still return ascending ID (srs.fr.7.14); only Hierarchy order changed.
- **Docs updated:** design/scene-file-format.md §5, design/ecs-api-design.md, requirements/changes/89.md.
- **Course documents affected (for humans):** SRS-A srs.fr.18.18 wording and the new RC-89.1 once the change file is applied.
- **Supersedes / Related:** DEC-96.1, DEC-88.1, DEC-87.1, DEC-153.1; srs.fr.18.17 to 18.23, 2.20, 4.2.

### DEC-94.1 — US-20.1 draws the Game view into an offscreen image and gives the game the keyboard only while the Game view has captured it
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-20.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger took over US-20.1 and asked for it (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-20.1
- **Human's words:** "Can you start on the task US-20.1. I have created the branch."
- **Context:** srs.fr.20.1 to 20.8 need the World drawn inside a docked panel at a chosen size, a Stats overlay, Mute, Maximize on Play and keyboard capture. `SpriteRenderer` (US-4.1, US-4.2) clears and draws the whole window; the game loop gave every key to the game; the engine has no audio playback; nothing measured physics time or draw calls; no design screen of C-04 exists in the repository.
- **Decision:**
  1. **Offscreen image.** `rendering_raylib::GameViewRenderer` draws the World with a `SpriteRenderer` into a raylib render texture of the render size and adds it to the Game panel's Dear ImGui draw list; raylib stays in `engine/rendering-raylib` (R-4). `SpriteRenderer::drawWorld(size, follow)` is the old `renderFrame()` with an explicit target size and the number of sprites drawn. Follow is off in Edit mode and on in Play mode (srs.fr.4.26, DEC-59.1). The editor's frame renderer releases the image before Dear ImGui and the window.
  2. **Controls without a window.** `editor::GameViewModel` (in `editor_core`) holds Resolution ▾, the Custom size, Scale, Maximize on Play, Mute, Stats and the keyboard capture; `letterbox` and `magnify` place the image (srs.fr.20.2, 20.4). Custom… opens a "Custom Resolution" dialog with Width and Height fields, the reason in red under a refused field and Apply disabled until both are accepted (srs.fr.20.3). The toggles sit in one row above the image and are blue while on. The settings last for the session.
  3. **Keyboard capture (srs.fr.20.8).** `ApplicationConfig::acceptKey` lets the host refuse a key change before the Input Map sees it. The Editor's answer comes from `GameViewModel::acceptKey`: while captured every change reaches the game except Esc going down, which ends the capture and does not reach the game; while not captured presses are refused and releases pass, so an action held when the capture ended is released. A click on the image during Play mode captures; Stop releases. While captured, a hint "Keyboard captured by the game · Esc to release" shows in the panel's corner. Play mode does not capture by itself: srs.fr.17.9 focuses the Game tab, and srs.fr.20.8 starts capture with a click.
  4. **Maximize on Play (srs.fr.20.5)** covers the area between the toolbar and the status bar with the Game view, so Play, Pause, Step and Stop stay in reach (requirement change RC: reword srs.fr.20.5 in `requirements/changes/94.md`).
  5. **Mute (srs.fr.20.6)** keeps a volume factor (`gameVolume()`: 0 muted, 1 otherwise). The engine plays no audio yet (the Audio Source component is not built), so the audio system multiplies by it when it comes; until then Mute changes nothing audible.
  6. **Stats (srs.fr.20.7).** FPS and render frame time are averages over half a second of the Editor's render frames; physics step time is the real time of the last Play mode tick's phases PhysicsSyncIn to PhysicsSyncOut, measured by `PlayMode` for display only (R-6); entity count is `World::entityCount()`; draw calls are the sprites the Game view drew. The target rate follows srs.fr.20.7 with `targetFrameRate`; "VSync provided" is the window's VSync request, because raylib cannot tell whether the driver honours it. The FPS is red when its rounded value is below the target.
  7. **Frame rate.** With a project open the Editor's main window takes VSync and Target FPS from the project's Rendering settings (`applyFrameRate`, srs.fr.4.10), because the Game view is drawn in the main window's render frames.
  8. Sprite images still come from an empty `MapSpriteAssets` until the asset database (EP-23), so every sprite shows its placeholder (DEC-58.1). The "No active camera" warning is logged once per Editor session.
- **Rationale:** the smallest set that meets srs.fr.20.1 to 20.8 with the logic testable headless, reusing the renderer of US-4.1/4.2 so the Game view shows what a run's window shows.
- **Consequences:** the audio stories read `GameViewModel::gameVolume()`; EP-27's Rendering tab changes the settings the Editor passes at start (a restart applies them until it pushes them live); a saved layout story can keep the Game view settings.
- **Docs updated:** this entry, the index, `requirements/changes/94.md`, `agents/state/current-status.md` (Rendering row), the handoff.
- **Course documents affected (for humans):** SRS-A srs.fr.20.5 wording once the change file is applied.
- **Supersedes / Related:** DEC-59.1, DEC-58.1, DEC-85.1, DEC-063; srs.fr.20.1 to 20.8, 4.10, 4.18, 4.26, 17.9, 22.58.

### DEC-109.1 — US-28.1 builds a game as the prebuilt Aegis player plus a Data folder; build settings split between aegis.project and the per-user area
- **Date:** 2026-12-01
- **Status:** Accepted (item 1 decided by the human; items 2 to 7 carried by the US-28.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (item 1, decision card, 2026-12-01); the rest are the agent's choices, for review   **Recorded by:** claude-code/opus-5.5/us-28.1
- **Human's words:** chose "Prebuilt Aegis player" on the card "Choose how Build makes the Windows game executable" (the other option was compiling a C++ project with CMake and MSVC on the user's PC), after asking whether a prebuilt player limits what can be built: it does not, since everything a scene uses is in the player and project code (US-2.7) would be a library the player loads.
- **Context:** srs.fr.28.8 asks for "a Windows executable of the ticked scenes". No runtime host existed besides the Editor (DEC-048), and no story said how a build makes the executable or where build settings live.
- **Decision:**
  1. **Prebuilt player.** A new executable target `player` (`player/`, file `aegis_player`), built next to the editor, is the program every built game runs. Build copies it as `<Game>.exe` with `Data/game.json` and the ticked scenes; nothing is compiled. It runs the start scene with the same systems as Play mode and the project's Rendering settings (`docs/design/game-build.md`).
  2. **`engine/game`** (target `engine::game`) holds what the Editor and the player share: `makeStandardTypes()` (the Editor's `makeEditorTypes()` now returns it), the Rendering settings JSON (moved out of `project_paths.cpp`, public nlohmann/json link) and the `game.json` manifest. `engine::currentExecutablePath()` is in `engine/core`.
  3. **Package layout:** `<Game>.exe`, `Data/game.json`, `Data/<asset name>` per scene. The executable name is the project name with characters Windows refuses replaced by `_`.
  4. **Where settings live:** the scene list and Development build in the `build` member of `aegis.project` (shared by the team); the output folder in `.aegis/user/build.json` (a path on one computer). Every change is written at once.
  5. **Development build (srs.fr.28.5):** stats overlay (FPS, frame time, tick, entities) and log to the standard output, in a console window on Windows. Other builds have no log and no console window (`WIN32_EXECUTABLE`).
  6. **Builds use the saved files (srs.fr.28.8)**; every ticked scene is loaded into a scratch World first, so a missing or damaged scene fails the build before anything is written. Save and Build saves the loaded scene (the Increment 1 set of srs.fr.15.24) and, when the save fails or is cancelled, keeps the question open.
  7. **Project Temp folder:** `ProjectPaths::tempFolder()` is `<root>/Temp`, for the staging folder of US-28.3 and later recovery copies.
- **Rationale:** the way Unity's Mono player, Godot's export templates and Unreal's Blueprint-only projects build: seconds per build, no compiler on the user's PC, and cancel/staging stay simple. A project scripts library (US-2.7) becomes one more copied file.
- **Consequences:** the built game ships the whole engine; a project cannot change engine code. The player links the MSVC runtime dynamically like every target, so a PC without the Visual C++ Redistributable needs it (a static runtime would change every target; not done). Sprite images wait for EP-23. US-15.2 opens the dialog from the File menu; US-28.2 to 28.4 add the progress dialog, staging and put-back.
- **Docs updated:** `design/game-build.md` (new), `guidelines/repository-structure.md`, `agents/state/current-status.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** none required; SDD sections on the build pipeline, when written, should describe the Aegis player.
- **Supersedes / Related:** DEC-048, DEC-80.1, DEC-80.3, DEC-59.1, DEC-58.1, DEC-94.1; srs.fr.28.1 to 28.9.

### DEC-195.1 — A story index in docs/requirements links each story to its points, milestone and issue
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; details carried by PR #195, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Define user story change and GitHub sync workflow", 2026-12-02); the reviewer of PR #195   **Recorded by:** claude-code/opus-5.5/osc3de
- **Human's words:** "do you think we should also define the workflow for user story changes and github sync?"; later "Auto+manual works fine."
- **Context:** the epic files hold each story's heading, sentence and requirements, but not its story points, milestone or GitHub issue. The issue titles differ from the headings, so a sync cannot match them by title.
- **Decision:** `docs/requirements/stories.md` has one row per story, in epic-file order: `| Story | Points | Milestone | Issue | Requirements |`. Issue is `#<n>`, `new` (the sync creates it) or `—`; Requirements is `all` or the ids an "(in part)" issue covers. It was seeded from the issues on 2026-12-02: 291 stories, 745 points, 50 issues (US-15.2 in part, #125). `check_requirements.py` checks it; `renumber_requirements.py` rewrites its story ids.
- **Rationale:** the epic files keep the exact shape the docs repository reads; the issue link survives renumbering because it is keyed by the story id the renumbering rewrites.
- **Consequences:** planning a later story or changing points is an edit of this table in a PR. SRS 10.2 points could later be generated from it (docs-repository follow-up).
- **Docs updated:** `requirements/README.md`, `requirements/stories.md` (new), `tools/check_requirements.py`.
- **Course documents affected (for humans):** none.
- **Revisit when:** a story needs more than one issue.
- **Supersedes / Related:** DEC-152.2, DEC-195.2, DEC-195.3.

### DEC-195.2 — User stories change through change files, and story ids stay continuous
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; details carried by PR #195, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Define user story change and GitHub sync workflow", 2026-12-02); the reviewer of PR #195   **Recorded by:** claude-code/opus-5.5/osc3de
- **Human's words:** "If possible I would want it to remain continous, as if removed stories never have existed."
- **Context:** the playbook listed adding, removing and splitting stories as "Not covered"; story ids were never renumbered.
- **Decision:**
  1. A change file (`docs/requirements/changes/<n>.md`, DEC-153.1) may also hold `## Add story at end of EP-<nn>` (Title:, Story:, Points:, optional Screens:, Milestone:, Moves:, then `RC-` requirements), `## Reword story US-<x.y>` (any of Title:, Story:, Screens:, Points:, Milestone:), `## Remove story US-<x.y>` (`References: <story>|none`; its requirements are moved or removed first; applied after every other change) and `## Move <id> to end of US-<x.y>`. A split is an added story whose `Moves:` takes requirements from the old one. Story changes are backlog decisions a human makes.
  2. Story ids are continuous in each epic: a new story is appended, and after a removal `tools/renumber_requirements.py` numbers the `## US-` headings 1..n, rewrites every `US-<x.y>` reference outside history (stories.md included) and logs the table in `renumbering.md`. A placeholder heading is `US-<n>.new…`.
  3. The renumbering refuses while a story whose id would change has a branch on origin (`<type>/us-<x.y>-…`, found with `git ls-remote`), because the Issue start workflow finds the issue from the branch name, and while that story's row is `new`. `--no-branch-check` skips the branch check when origin cannot be reached.
- **Rationale:** one way to change the backlog, with the same review, and the SRS shows no gaps.
- **Consequences:** merged branch names and commit messages keep a renumbered story's old id; renumbering.md maps it. Tested on a copy: removing US-14.4 renumbered US-14.5 and US-14.6, rewrote references and the index, and both checks passed; a branch on a shifted story stopped it.
- **Docs updated:** `requirements/README.md`, `requirements/changes/README.md`, `agents/playbooks/change-requirements.md`, `tools/apply_requirement_changes.py`, `tools/renumber_requirements.py`, `tools/tests/test_story_tools.py` (new), `.github/workflows/ci.yml`.
- **Course documents affected (for humans):** SRS 6.1, 6.3 and 6.4 after a story change, through the docs sync.
- **Revisit when:** a story has to move to another epic (not supported).
- **Supersedes / Related:** refines DEC-152.3 and DEC-153.1; DEC-195.1, DEC-195.3.

### DEC-195.3 — A script makes the story and epic issues match docs/requirements, after every merge and by hand
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; details carried by PR #195, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Define user story change and GitHub sync workflow", 2026-12-02); the reviewer of PR #195   **Recorded by:** claude-code/opus-5.5/osc3de
- **Human's words:** "Then issue title's can be changes. I would have prefered current wording because it offers more explanation but sync is more important." Then chose "Keep headings, rename issues" on the question "Copy the 50 issue titles into the story headings once, then sync?". "Auto+manual works fine."
- **Context:** the issues (#41 to #125) were made from the SRS on 2026-11-11 and nothing kept them current; a requirement apply renumbers ids, so their checklists drift.
- **Decision:**
  1. `tools/sync_stories.py` (REST through `gh api`, no AI) sets each story issue's title to `US-<x.y> <heading>` (`(in part)` when stories.md lists some requirements), rewrites its body from the top to the end of the acceptance criteria (story sentence, epic, use cases, points, one checkbox per requirement; a ticked box stays ticked while its id or wording stays), keeps everything below, sets the `uc:` labels, milestone and parent epic, and closes an open story issue no row names as not planned. Each epic issue gets its title, sentence, counts line and "Later stories" list. A row with `new` gets an issue under its epic (the epic's `area:` labels); the number is printed and recorded in the next change.
  2. The files are the source: the headings stay and the 50 issue titles are renamed on the first run. Edits made on GitHub are reported and put back. Closed issues are never reopened; Projects board fields are never touched.
  3. The `Story sync` workflow runs `--apply` on every push to main that changes `docs/requirements/` and can be run by hand to check (default) or apply. Changes from the docs repository reach GitHub the same way, after their PR merges (DEC-152.4).
- **Rationale:** a merged PR is the human approval; one direction of truth avoids two places to edit.
- **Consequences:** the first run renames 49 story issues, rewrites 8 story bodies and the 36 epic bodies (the "Later stories" lines use the headings). Four issues (#41, #58, #59, #85) already say "windowed mode" from pending `changes/160.md`; the sync puts the files' wording back until that change is applied.
- **Docs updated:** `requirements/README.md`, `agents/playbooks/change-requirements.md`, `tools/sync_stories.py` (new), `.github/workflows/story-sync.yml` (new).
- **Course documents affected (for humans):** none.
- **Revisit when:** the board needs fields set from the files (needs GraphQL, which cloud sessions cannot use).
- **Supersedes / Related:** DEC-050 (issues built from the SRS), DEC-062 (epic close reads "Later stories"), DEC-195.1, DEC-195.2.

### DEC-195.4 — Stories may be added and removed from the docs repository too
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; binding once a human merges PR #195 and applies the docs-repository patch, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Define user story change and GitHub sync workflow", 2026-12-02)   **Recorded by:** claude-code/opus-5.5/osc3de
- **Human's words:** to "If you want story adds and removals to start there too, I'd write an updated patch for the docs repo's script": "That would be nice."
- **Context:** DEC-152.4 let the docs repository reword stories but not add or remove them.
- **Decision:** in the docs repository's SRS regions, a story is added as a 6.1 subsection at the end of its group with a `US-<n>.new` row in 6.3, and removed by deleting its subsection and 6.3 row after its requirements are moved or removed. `tools/propose_to_project.py` carries the change back in its usual project PR, adds or deletes the stories.md row (a new story gets its points from `--points US-<n>.new=<n>`, default 1, and no issue), lists added and removed stories in its `DEC` and runs the renumbering. The patch is handed over; agents still do not edit `team1-sp/docs`. Tested on copies: removing US-14.4 and adding a story at the end of EP-14 in the docs regions gave a project branch with US-14.1 to US-14.6, a matching stories.md and passing checks.
- **Consequences:** the docs-side change reaches GitHub through the story sync after the project PR merges.
- **Docs updated:** `requirements/README.md`; docs repository `AGENTS.md` and `tools/propose_to_project.py` (patch).
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** extends DEC-152.4; DEC-195.2.
### DEC-125.1 — US-15.2 opens Build Settings and runs Build and Run from the File menu; no build during Play mode
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-15.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for the US-28.x / US-15.2 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-15.2
- **Human's words:** "I want you to start working on my remaining task in product backlog and work on them in parallel and in a stack. US-28.1/28.2/28.3/28.4/15.2."
- **Context:** srs.fr.15.13 and 15.14 (#125, the Increment 1 part of US-15.2) put Build Settings... (Ctrl+Shift+B) and Build and Run (Ctrl+B) in the File menu. srs.fr.15.14 says "build with the last build settings", which needs an output folder that a first build may not have yet; a build during Play mode could save Play mode's state through Save and Build.
- **Decision:**
  1. File ▸ Build Settings... is enabled while a project is open and opens the F-06 window of DEC-109.1.
  2. File ▸ Build and Run is enabled while at least one scene is ticked in the build. It builds with the stored settings and starts the game; when no output folder is set yet, it opens Build Settings instead, so the user can choose one.
  3. Build and Run and the dialog's Build buttons are disabled during Play mode (the dialog says "Stop Play mode to build."), because a build reads the saved files and Save and Build must not save Play mode's state.
- **Rationale:** the smallest reading of srs.fr.15.14 that never fails silently on a first build, and the Unity behaviour (no build in Play mode).
- **Consequences:** none for other stories; US-28.2 replaces the result toast with the F-12 dialog for both entry points.
- **Docs updated:** `design/game-build.md` §4, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-109.1; srs.fr.15.13, 15.14, 28.7 to 28.9.

### DEC-197.1 — Fullscreen for the Editor's main window (new story at the end of EP-14, Increment 1)
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; binding once a human merges PR #197, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Project and prototype scope changes", 2026-12-02)   **Recorded by:** claude-code/opus-5.5/scope
- **Human's words:** "When will the fullscreen functionality will be added?" then "I meant the editor." and "I want F11 and also fullscreen button of the app, in the right corner with minimize and close button." then "No I did not want a new button, I tried to explain I wanted to use the already existing Windows title bar fullscreen button."
- **Context:** no requirement makes the Editor's main window fullscreen. srs.fr.14.17 maximizes one panel, srs.fr.20.5 maximizes the Game view on Play, and srs.fr.27.23 is the built game's setting. The engine opens a window fullscreen only at start (`WindowConfig::fullscreen`, US-1.2), and `RaylibWindow::open` never sets `FLAG_WINDOW_RESIZABLE`, so Windows greys out the title bar's Maximize button.
- **Decision:**
  1. A new story at the end of EP-14, "Fullscreen main window", 2 points, milestone Increment 1 (changes/197.md, RC-197.1 to RC-197.4).
  2. No new button: the main window becomes resizable, so the existing Maximize button of the Windows title bar works (with a double-click on the title bar and edge dragging), and the layout fills the new size.
  3. F11 switches between that state and borderless fullscreen, works in Play mode too and never reaches the game; the Editor always starts windowed.
- **Rationale:** the user asked for it; it is small and fits the remaining Increment 1 capacity.
- **Consequences:** the story sync creates its issue after the change is applied (Issue `new` in stories.md); Increment 1 grows by 2 points.
- **Docs updated:** `requirements/changes/197.md` (new).
- **Course documents affected (for humans):** SRS-A (EP-14 stories and requirements) and SRS-B (Increment 1 story list and points). The human edits them.
- **Supersedes / Related:** srs.fr.14.17, 14.41, 20.5, 27.23; US-1.2; DEC-195.2.
### DEC-197.2 — US-2.7 (custom component and system types) joins Increment 1, with a demo script
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; binding once a human merges PR #197, DEC-052)
- **Decided by:** Işık Dönger (in the conversation "Project and prototype scope changes", 2026-12-01 and 2026-12-02)   **Recorded by:** claude-code/opus-5.5/scope
- **Human's words:** "I would like to know what pulling US-2.7 would cost. Because our milestone is already at %68 done." then "I need to be able to show it in demo with a minimal script that moves a object back and forth between two edges of the screen. We are way ahead and both members for this part of the project is avaliable. So effort is not a worry."
- **Context:** Increment 1 left US-2.7 out, so the demo's gameplay was planned as C++ systems compiled into the Editor through `addGameplay()`. The registration checks of srs.fr.2.38 and 2.39 already exist (`TypeRegistry::finalize`, `SystemScheduler::add`), `MissingComponent` keeps data of unknown types, and ecs-api-design.md D-7 already plans for project-script DLLs. What is missing is loading code from the project folder, reloading it after a rebuild and moving field values (srs.fr.2.40, 2.41).
- **Decision:**
  1. US-2.7, all of it (srs.fr.2.36 to 2.41, 5 points), moves to Increment 1 (stories.md: milestone Increment 1, Issue `new`; the story sync creates the issue).
  2. Project scripts are C++ built into a library in the project folder that the Editor loads; its entry point registers the project's component and system types (gameplay systems through `addGameplay()`).
  3. The demo shows it with a minimal project script: a gameplay system that moves an entity back and forth between the left and right edges of the screen. US-12.2's rules may then be written the same way.
- **Rationale:** a Unity-like way to add game logic is what the demo should show, and the team has the capacity (Increment 1 was about 68% done on 2026-12-01).
- **Consequences:** Increment 1 grows by 5 points. srs.fr.2.40 points to srs.fr.2.100 (US-2.22, no reload during a run); the implementation keeps reloads out of Play mode, and US-2.22 itself stays a later story. Estimated cost (2026-12-01): about 3 to 4 points of work for loading alone, about 8 to 11 for the whole story with reload and field migration; the main risk is building the library with the same compiler and settings as the Editor, since the engine libraries are static.
- **Docs updated:** `requirements/stories.md` (US-2.7 row).
- **Course documents affected (for humans):** SRS-B (Increment 1 story list and points). The human edits it.
- **Supersedes / Related:** srs.fr.2.36 to 2.41, 2.100; US-12.2, US-2.22; DEC-195.1; ecs-api-design.md D-7.
### DEC-110.1 — US-28.2 runs a build on a background thread with a progress dialog; cancel works until publish starts
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-28.2 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for the US-28.x / US-15.2 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-28.2
- **Human's words:** "I want you to start working on my remaining task in product backlog and work on them in parallel and in a stack. US-28.1/28.2/28.3/28.4/15.2."
- **Context:** srs.fr.28.10 to 28.16 (#110) ask for a progress bar and log while a build runs, Cancel that leaves the output folder as it was, Open Folder and Run after success, and an error count with Show Errors after failure. Cancel needs somewhere to write that is not the output folder, which srs.fr.28.17 (US-28.3) names: the staging folder in the project's Temp folder.
- **Decision:**
  1. `BuildJob` runs the build on one background thread; the UI reads a `BuildStatus` copy (state, progress, log, result) under a mutex each frame. Cancel sets an atomic flag. Only one build runs at a time; closing the Editor cancels and joins it.
  2. `runGameBuild` writes every file into `<project>/Temp/Build/Staging` first, then copies the staging folder into the output folder and deletes the staging folder. US-28.3 builds its manifest rules on this step.
  3. Cancel is checked before each staged file and once more before the copy into the output folder starts; once that copy starts the build finishes, so Cancel never leaves a half-written output folder.
  4. The modal "Build" dialog shows the state line, a progress bar and the log (errors in red). Running: Cancel. Succeeded: Open Folder, Run, Close. Failed: "Build failed · N errors", Show Errors, Close. Cancelled: Close. Build and Run still starts the game itself when the build succeeds.
  5. Show Errors writes each error as an Error entry "Build: <error>" to the Console and opens the Console. The result toasts of US-28.1 are replaced by the dialog.
- **Rationale:** a single worker thread is the smallest thing that keeps the Editor responsive; staging first is what makes Cancel safe and is needed by US-28.3 anyway.
- **Consequences:** US-28.3 adds the manifest checks to the publish step; US-28.4 adds put-back to it.
- **Docs updated:** `design/game-build.md` §4, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-109.1, DEC-125.1; srs.fr.28.10 to 28.17.

### DEC-111.1 — US-28.3 keeps a build manifest in the output folder and replaces only the files it lists
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-28.3 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for the US-28.x / US-15.2 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-28.3
- **Human's words:** "I want you to start working on my remaining task in product backlog and work on them in parallel and in a stack. US-28.1/28.2/28.3/28.4/15.2."
- **Context:** srs.fr.28.17 (#111) asks the build to replace only the files of the previous build's manifest, leave other files in the output folder alone, and fail before changing the folder when a new file would overwrite a file the manifest does not list. The staging folder already exists (DEC-110.1). The SRS does not name the manifest file or its format.
- **Decision:**
  1. The manifest is `aegis-build.json` in the output folder's root: `{"format":"aegis-build","version":1,"files":[...]}`, each file relative to the output folder with `/` separators. The manifest does not list itself.
  2. Before any change the copy step reads the manifest and checks every new file. A file that exists in the output folder but is not listed fails the build with "The build would overwrite a file it did not write: <path>", one error per file. The first build into a folder that already holds the game's files (for example from a build made before this story) therefore fails; the user deletes those files once.
  3. A manifest that cannot be read, or that lists a path that is absolute or leaves the folder (`..`), fails the build with "Build manifest cannot be read: <path>: <reason>", so a damaged manifest never points a build at other files.
  4. The previous build's files that the new build no longer has (for example a scene taken out of the build) are deleted, with the folders they leave empty. The new files are copied, and the new manifest is written last, through a temporary file.
- **Rationale:** a manifest is the only way to know which files the Editor owns; failing early keeps the user's files safe, which is the point of srs.fr.28.17.
- **Consequences:** US-28.4 adds backups and put-back to this copy step.
- **Docs updated:** `design/game-build.md` §4, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-109.1, DEC-110.1; srs.fr.28.17.

### DEC-112.1 — US-28.4 backs up the previous build in Temp/Build/Backup and puts it back when the copy fails
- **Date:** 2026-12-01
- **Status:** Accepted (carried by the US-28.4 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger asked for the US-28.x / US-15.2 stack (2026-12-01); the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-28.4
- **Human's words:** "I want you to start working on my remaining task in product backlog and work on them in parallel and in a stack. US-28.1/28.2/28.3/28.4/15.2."
- **Context:** srs.fr.28.18 (#112) asks that a copy into the output folder that fails part way puts back the files already replaced, so the folder holds the previous build and its manifest, and that a file that cannot be put back deletes the manifest and shows "Build output is incomplete: <file>". The most common cause on Windows is a game that is still running, whose executable cannot be replaced.
- **Decision:**
  1. Before changing the output folder, `publishBuild` copies every file it may change (the previous manifest's files and the manifest itself) into `<project>/Temp/Build/Backup`. A backup that fails ends the build with "Cannot back up <file>: <reason>" before anything changes. The backup folder is deleted when the build ends.
  2. Every delete, copy and the manifest write is recorded before it is tried. On the first failure the changes are undone newest first: a backed-up file is copied back (skipped when it still holds the backup's bytes, as a locked executable does), and a file the previous build did not have is deleted with the folders it leaves empty.
  3. The error names the file and the reason ("Cannot write <file>: <reason>" or "Cannot delete <file>: <reason>"). When a file cannot be put back, the output folder's manifest is deleted and each such file adds "Build output is incomplete: <file>" before that error, so the next build treats the folder as having no manifest (DEC-111.1).
  4. The file operations go through `IOutputFiles` (`SystemOutputFiles` in the Editor), so tests can make one fail.
- **Rationale:** a copy backup works across drives (Temp and the output folder may be on different drives, where a rename cannot move files) and keeps the output folder free of Editor files.
- **Consequences:** a build needs free space for one more copy of the previous build in the project's Temp folder.
- **Docs updated:** `design/game-build.md` §4, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-110.1, DEC-111.1; srs.fr.28.17, 28.18.

### DEC-198.1 — Non-functional requirements the SRS leaves out stay binding in an internal file
- **Date:** 2026-12-02
- **Status:** Accepted (decided in the conversation; carried by PR #198, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (SRS V2 thread, 2026-12-02, choosing "Move to an internal file")   **Recorded by:** claude-code/srs-v2 thread
- **Human's words:** "Non-functional requirement to be removed: 1.1, 1.2, 1.3, 2.1, 3.1, 3.4, 3.5, 3.6, 3.7, 3.8, 3.9, 3.10, 3.11, 3.12, 3.13, 3.14, for 5 only keep 5.9 and 5.12, 6.1, 6.2, 6.3, 6.4, 6.5. … these being removed should not be a testament of these not being implemented or checked. This is simply because our instructors request."
- **Context:** the SRS V1 review (2026-11-23) found Section 7 too long and asked the team to cut it after talking to the advisor. The requirements themselves are still wanted in the product.
- **Decision:**
  1. The 32 listed requirements move to `requirements/non-functional/internal-quality.md` as group `srs.nfr.7` (srs.nfr.7.1 to 7.32, old → new in `requirements/renumbering.md`). They are as binding as before: implemented, reviewed and checked the same way.
  2. The docs repository's sync reads only the six SRS files (`srs-nfr file=<name>`), so the internal file never reaches the SRS. SRS Section 7 says that the team keeps further internal quality requirements (ids `srs.nfr.7.*`) and verifies them the same way, so functional requirements that cite them still make sense.
  3. The remaining SRS items are renumbered 1..n: usability 1.1; software system attributes 3.1 to 3.3; constraints 4.1 to 4.11 (unchanged); error handling 5.1 and 5.2. Performance (group 2) and other non-functional (group 6) are empty.
- **Rationale:** keeps one place for every requirement, keeps the SRS ids identical to the project's, and needs no change to the sync tools.
- **Consequences:** references across code and docs (not history) now cite `srs.nfr.7.*`. `performance.md` and `other-non-functional.md` hold only their titles; SRS 7.2 and 7.6 get a sentence from the docs repository.
- **Docs updated:** `requirements/non-functional/*.md`, `requirements/renumbering.md`, `design/scene-file-format.md`, the four epic files and `engine/core/run_error.hpp` (references), `history/decision-log.md`, `history/decision-index.md`.
- **Course documents affected (for humans):** SRS A Section 7 (7.1 to 7.6) and every SRS section that cites a moved id, through the next docs sync.
- **Revisit when:** a later deliverable wants the full list back.
- **Supersedes / Related:** DEC-152.2, DEC-152.3, DEC-153.1.

### DEC-204.1 — Handoff entries record each story's hours and tokens; review time goes in the approving review
- **Date:** 2026-12-03
- **Status:** Accepted (decided in the conversation; carried by PR #204, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (thread "Rework effort estimates from sprint data", 2026-12-03)   **Recorded by:** claude-code/effort thread
- **Human's words:** "I was thinking a docs pr that changes handoff so it also has the work hours and total token used." … "I would prefer if each handoff logs each stories time and token if possible. … I would want it to work sameway backwards and forwards, one time breaking the rule is fine." Review time: chose "In the approving review". Backfill: "I want every members commit once and in commit summary to specify which team members change it is. For example isikdonger: Handoff log backfill."
- **Context:** SRS A Section 10 is to be reworked from real sprint data, but GitHub holds no hours: nobody logged time, and story PRs are one or two squashed commits. Only start and merge times and story points exist.
- **Decision:**
  1. Every handoff entry ends with an **Effort:** line for its story: active agent time, the person's own hours (stated, or estimated when recalled later), tokens by kind, and the source. Format and steps: `agents/playbooks/record-effort.md`.
  2. `tools/session_effort.py` measures agent time and tokens from Claude Code's session transcripts and splits a session by the git branch of each step, so every story of a stack gets its own numbers; a time window or a story-point split is the fallback.
  3. The reviewer states the review time in the approving review (`Review: 0.5 h`); it is read from GitHub, not from a file.
  4. One-time exception to the append-only handoff log: each member's agent adds the Effort line to that member's earlier entries (live log and archive), and nothing else, as one commit per member on this PR's branch titled `<github-login>: Handoff log backfill`, before the PR merges.
  5. `tools/check_ids.py` fails a PR whose new handoff entry has no Effort line.
- **Rationale:** one format for past and future work lets the estimation compare them directly; the transcript already holds exact tokens and timestamps, while human and review hours only people can give.
- **Consequences:** agents ask the person for their hours before writing a handoff. Codex and other tools without transcripts write `?` where they cannot measure.
- **Docs updated:** `agents/templates/handoff.md`, `agents/AGENT-PROTOCOL.md` (step 26), `agents/playbooks/record-effort.md` (new), `agents/README.md`, `agents/state/handoff-log.md` (header), `process/code-review.md`, `guidelines/git-workflow.md`, `tools/check_ids.py`, `tools/session_effort.py` and its tests, `history/decision-log.md`, `history/decision-index.md`.
- **Course documents affected (for humans):** SRS A Section 10 and SRS B Section 1 once the data is analysed (the user reworks them).
- **Revisit when:** the backfill is done and the Section 10 rework shows which numbers it needs.
- **Supersedes / Related:** DEC-148.1, DEC-152.1, DEC-158.1.

### DEC-204.2 — The Effort line adds a measured total time; the person's own hours become optional
- **Date:** 2026-12-03
- **Status:** Accepted (decided in the conversation; carried by PR #204, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (thread "Backfill Işık's handoff effort data", 2026-12-03)   **Recorded by:** claude-code/effort-backfill thread
- **Human's words:** "I do not think I can provide that information, I would have to manually read every thread. … Is there a way that total time spent can be writen.?" Chose "Add total time (recommended)" on the decision card.
- **Context:** Nobody recalls their hours per story for past work, and agent time alone leaves out reading, testing by hand and waiting.
- **Decision:**
  1. The Effort line gets `total <h> h` after the agent time: the time the person and the agent spent on the story together, measured from timestamps with gaps over 15 minutes counted as 15 minutes.
  2. `tools/session_effort.py` prints it (`--total-idle`, default 15). For a project thread it comes from the thread's message times with the same cap.
  3. `human <h> h` stays but is optional; `human ? h` is fine.
- **Rationale:** measured, so it needs nobody's memory and is the same for past and future work.
- **Consequences:** agents no longer need an answer from the person before writing the handoff.
- **Docs updated:** `agents/playbooks/record-effort.md`, `agents/templates/handoff.md`, `agents/AGENT-PROTOCOL.md` (step 26), `tools/session_effort.py` and its tests, `history/decision-log.md`, `history/decision-index.md`.

### DEC-204.3 — Human time is total minus agent; 30-minute gap cap from now on; review time backfilled into the Effort line
- **Date:** 2026-12-05
- **Status:** Accepted (decided in the conversation; carried by PR #204, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (thread "Rework effort estimates from sprint data", 2026-12-05)   **Recorded by:** claude-code/estimation-rework thread
- **Human's words:** "If agent and total hours are present, write the human effort as total-agent." … "So I think we can disregard estimated 4 hour, which was a human input and just for for 3.9h total, 1h human." … "switch to 30 for future reference. review plan is fine."
- **Context:** after the backfill, `human` was `?` almost everywhere, and the one stated figure (4 h) was larger than its measured total. A sample of five project threads showed the 15-minute cap cutting hand-testing time. Past PRs carry no `Review:` line.
- **Decision:**
  1. `human` = `total − agent`, written `human <h> h (total − agent)`; `human ? h` when either number is unknown. So total = agent + human; stated hours are no longer used.
  2. `tools/session_effort.py` caps gaps at 30 minutes for `total` (`--total-idle`, default 30) for new entries. Backfilled totals keep the 15-minute cap.
  3. Transcript lines without a session id (file-history snapshots) are skipped, so they no longer count as a second session.
  4. Review time of PRs merged before this decision is backfilled into the story's Effort line as `review <h> h (backfilled, thread|timeline)`: a project thread used for the review, measured by its message times; else the PR timeline from the last of ready for review, review requested and the last commit before it, to the approval. Several PRs reviewed in one sitting are one span split by story points. Gaps over 3 hours and approvals after the merge are left out. New PRs keep `Review: <h> h` in the approving review (DEC-204.1).
- **Rationale:** every number stays measured and comparable; the 30-minute cap keeps hand testing without counting real breaks.
- **Consequences:** per-story totals before and after this decision use different caps; Section 10 should note it.
- **Docs updated:** `agents/playbooks/record-effort.md`, `agents/templates/handoff.md`, `tools/session_effort.py` and its tests, `state/handoff-log.md`, `history/handoff-archive/*.md`, `history/decision-log.md`, `history/decision-index.md`.
- **Course documents affected (for humans):** none directly.
- **Revisit when:** the Section 10 rework shows whether 15 minutes is the right cap.
- **Supersedes / Related:** amends DEC-204.1 (part 1).
### DEC-205.1 — SonarQube Cloud automatic analysis is the project's non-blocking code quality report
- **Date:** 2026-12-03
- **Status:** Accepted (decided in the conversation; carried by PR #205, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger ("Set up SonarQube Cloud quality reports" thread, 2026-12-03, choosing "Sonar + engine/editor layer rule")   **Recorded by:** claude-code/opus-5.5/205
- **Human's words:** "You can start a new thread for implementing SonarQube Cloud"; chose "Sonar + engine/editor layer rule" on the scope question.
- **Context:** the team wants a code smell, bug and duplication report for the C++ engine and editor and the Python AI services without slowing down or blocking merges. The repository is public, so SonarQube Cloud's free plan applies.
- **Decision:**
  1. SonarQube Cloud runs **automatic analysis** (no CI job, no token) on `main` and on pull requests. `.sonarcloud.properties` sets what is analyzed: `benchmarks/`, `docs/` and generated gRPC stubs are left out; `tests/`, `tools/tests/`, `ai-services/tests/` and `*_test.cpp` are test code.
  2. The Sonar check is **non-blocking**: it is not added to the `main` ruleset's required checks and is not part of `ci-ok`.
  3. A human with admin rights imports the organization and repository on sonarcloud.io; agents cannot, because it signs in with a personal GitHub account.
  4. clang-tidy, cppcheck and a CMake target graph get no workflow for now; they are run by hand when wanted (`testing/code-quality.md` §3).
- **Rationale:** automatic analysis supports C++ and Python without a build, costs no CI minutes and needs no secret. A CI-based scan only adds coverage, which we do not need yet.
- **Consequences:** no test coverage in Sonar. Getting coverage later means switching to a CI-based scan, which turns automatic analysis off; that needs a new decision.
- **Docs updated:** `testing/code-quality.md` (new), `docs/README.md`, root `README.md` (badge, link), `guidelines/repository-structure.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Revisit when:** the team wants coverage in reports, or wants the quality gate to block merges.
- **Supersedes / Related:** DEC-205.2.

### DEC-205.2 — check_includes.py fails when engine/ includes an Editor or AI Assistant header
- **Date:** 2026-12-03
- **Status:** Accepted (decided in the conversation; carried by PR #205, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (same thread and choice as DEC-205.1)   **Recorded by:** claude-code/opus-5.5/205
- **Human's words:** chose "Sonar + engine/editor layer rule"; the option read "a check_includes rule that fails when engine/ includes editor/ headers".
- **Context:** R-1 and DEC-048 say the engine never depends on the editor or the AI layers. The CMake targets enforce this only as long as nobody adds a link; nothing checked the includes.
- **Decision:** `tools/check_includes.py` fails on any `#include` of `editor/...` or `aegis/assistant/...` in a file under `engine/`. It runs in the existing CI `format` job, so a violation fails `ci-ok` and blocks the merge. The AI Assistant header prefix is included too because R-1 covers it the same way.
- **Rationale:** the cheapest check that catches a layering break the moment it is written.
- **Consequences:** `tools/tests/test_check_includes.py` tests the rules and that the repository has no violation. The `format` job also runs when only `check_includes.py` changes.
- **Docs updated:** `testing/code-quality.md` §2, `guidelines/repository-structure.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** R-1, DEC-048, DEC-205.1.

### DEC-91.1 — US-19.1: panning with the Hand tool is a model input until US-17.1 builds the tools
- **Date:** 2026-12-09
- **Status:** Accepted (decided in the conversation; carried by the US-19.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-19.1 thread, 2026-12-09)   **Recorded by:** claude-code/opus-5.5/us-19.1
- **Human's words:** chose "B: Model input only" on the question how srs.fr.19.3 should work while choosing tools belongs to US-17.1 (#84).
- **Context:** srs.fr.19.3 pans on a left drag "when the Hand tool is active", but nothing in the Editor tracks the active tool yet: the toolbar's Hand button and Q have no action, and choosing tools is srs.fr.17.1 (US-17.1, #84, which waits for US-19.2).
- **Options considered:** (A) add only "Hand is active" to US-19.1, set by the Hand button and Q; (B) the Scene view model takes "Hand tool active" as an input that nothing sets until US-17.1.
- **Decision:** B. `SceneViewInput::handTool` pans on a left drag when true; the Editor passes false until US-17.1 sets it from the toolbar. US-19.1 stays in its scope.
- **Consequences:** srs.fr.19.3 is covered by `SceneViewModel.LeftDrag_PansOnlyWithTheHandTool` and cannot be tried by hand until US-17.1; US-17.1 passes the active tool to the model.
- **Docs updated:** this entry, the index, the handoff; comments in `editor/scene_view.hpp` and `main_window_view.cpp`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-91.2.

### DEC-91.2 — US-19.1: how the Scene view pans, zooms and draws its helpers
- **Date:** 2026-12-09
- **Status:** Accepted (decisions for review in the US-19.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** the reviewer of the US-19.1 PR   **Recorded by:** claude-code/opus-5.5/us-19.1
- **Context:** srs.fr.19.1 to 19.6 leave the zoom limits and step, the grid at small zoom, the helper colours and the drawing path open.
- **Decision:**
  1. Like the Game view (DEC-94.1): `editor::SceneViewModel` has no window and moves the existing `SceneViewCamera`; `engine::rendering_raylib::SceneViewRenderer` draws into an offscreen image through the view it is given, with `rendering::WorldLine` helper lines under and over the sprites. The engine knows nothing of the editor (R-1); raylib stays in its target (R-4).
  2. `SpriteRenderer::drawSprites(target, view)` draws the sprites through a given view without clearing; `drawWorld` keeps its behaviour and now calls it.
  3. Pan: middle drag, Alt + left drag, or left drag with the Hand tool (DEC-91.1), started over the canvas and followed until release, also outside it.
  4. Zoom: ×1.2 per wheel notch about the cursor, from 10 % to 1000 %; the overlay's percentage button resets to 100 % and keeps the centre.
  5. Grid: a line per meter (the default grid step of srs.fr.19.13), every 10th or 100th when lines would be closer than 8 px; the lines through the origin are brighter.
  6. Collider outlines follow srs.fr.3.40 (sizes by the absolute world scale, a circle by the larger axis, offsets and polygon vertices by the signed scale), green, for enabled entities and colliders; circles have 32 segments. Camera bounds: the bounds rectangle of each enabled Camera that has bounds, yellow.
  7. The cursor's coordinates show only while the mouse is over the canvas, as "X 1.25  Y -3.00" (meters, two decimals). The Scene view's renderer logs nothing, so a missing sprite image is reported once, by the Game view.
- **Rationale:** reuses the Game view's pattern and the sprite drawing, so both views show the same sprites, and keeps the pan and zoom rules testable without a window.
- **Consequences:** the Scene panel no longer prints the camera centre. US-19.3 (grid toggle and step, Gizmos ▾) changes the grid step and which helpers are drawn.
- **Docs updated:** this entry, the index, `agents/state/current-status.md` (Rendering, Editor), the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-94.1, DEC-88.1, DEC-91.1.
### DEC-201.1 — US-14.7: the Editor's main window is resizable with a minimum size, and F11 uses raylib's borderless windowed mode
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; Işık Dönger asked for the story; the choices below are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** "No new UI button. The existing Windows title-bar Maximize button must work." (task for US-14.7, #201)
- **Context:** srs.fr.14.42 to 14.45. The main window was opened without `FLAG_WINDOW_RESIZABLE`, so the title bar's Maximize button was disabled and the edges could not be dragged. The Dear ImGui dock space, the toolbar and the status bar already follow the main viewport, which rlImGui sizes from `GetScreenWidth()`/`GetScreenHeight()` every frame, and the Game view sizes its image from its panel every frame.
- **Decision:**
  1. `WindowConfig` gets `resizable` (off by default, so a game's window does not change) and `minWidthPixels`/`minHeightPixels` (0 = no limit). The Editor sets `resizable` and a minimum of 960 × 540 pixels, so the toolbar and the Default layout keep room.
  2. `IWindow::toggleBorderlessFullscreen()` (default: returns false, changes nothing) and `Application::toggleBorderlessFullscreen()` switch fullscreen. `RaylibWindow` uses raylib's `ToggleBorderlessWindowed()` (a borderless window the size of the monitor the window is on, which keeps its size and position to return to), not exclusive fullscreen, so the display mode does not change and switching is quick.
  3. raylib's switch does not handle a maximized window, so the window-free `engine::FullscreenSwitch` (`engine/core/fullscreen_switch.hpp`) gives the steps: a maximized window is restored first and maximized again after switching back; a windowed one returns to its size and position.
  4. The Editor never opens fullscreen (srs.fr.14.45). Changed before the merge by DEC-201.4: it now reopens at its saved size, position and maximized state instead of always at 1280 × 720.
- **Rationale:** the smallest change that turns on the operating system's own Maximize, double-click and edge resizing; borderless windowed mode is what editors use for F11 and keeps Alt+Tab quick.
- **Consequences:** while an edge is dragged on Windows the system runs its own resize loop and no frame is drawn, so the last frame is stretched until the mouse is released; the next frame draws at the new size.
- **Docs updated:** `architecture/engine-layer.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-197.1 (the story), DEC-201.2.

### DEC-201.2 — F11 is a window key of the Editor that acts everywhere and never reaches the game
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; the reading below is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** "F11 should not leak into game input during Play mode." (task for US-14.7, #201)
- **Context:** srs.fr.14.43 and 14.44 ask F11 in Edit and Play mode, also while the Game view captures the keyboard. srs.fr.14.37 and 14.40 keep shortcuts away from text fields and modal dialogs; they do not say whether F11 is such a shortcut.
- **Decision:**
  1. `MainWindowView` switches fullscreen when F11 goes down (`ImGui::IsKeyPressed(ImGuiKey_F11, false)`), in every state: Edit and Play mode, a text field with focus, an open dialog and Game view keyboard capture. F11 is read as a window key, like the title bar's buttons, not as a shortcut on the scene that srs.fr.14.37 or 14.40 keep away.
  2. F11 has no menu item, no button and no entry in the Shortcuts list, and it cannot be rebound.
  3. F11 is not an `engine::Key`, so `RaylibWindow` never reports it as a key event and it never reaches the keyboard queue or the game (srs.fr.14.44).
- **Rationale:** a window key that stops working while a dialog is open or the game has the keyboard surprises users; no text field or dialog uses F11.
- **Consequences:** if `engine::Key` ever gets F11, the Game view's `acceptKey` must keep it from the game.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none. If the team wants the SRS to say it, srs.fr.14.44 could add "also while a text field has focus or a dialog is open"; change it through `docs/requirements/changes/` (P-13).
- **Supersedes / Related:** DEC-201.1, DEC-94.1 (Game view keyboard capture).

### DEC-201.3 — Text and controls grow gently with the main window's height, re-rendered sharp by Dear ImGui's dynamic fonts
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; the person who hand-tested PR #207 asked for it; the numbers are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** "now fonts present a clear problem, they should grow with the window size a bit and also should allow for font size changes through the Edit>Preferences. Also the window-size and font sizes etc. should be persistent through opening the editor." (hand test of PR #207 on Windows 11)
- **Context:** after US-14.7 the window can be maximized or made fullscreen, but the interface stayed at the design's 13 px, which looks small on a large window. The Editor uses Dear ImGui 1.93 with rlImGui, whose backend sets `ImGuiBackendFlags_RendererHasTextures`: Dear ImGui then rasterizes each font at the size it is drawn at and updates the texture itself.
- **Options considered:**
  1. Rebuild the font atlas at a new pixel size and reload rlImGui's font texture — the pre-1.92 way; needs work outside the frame and a backend call.
  2. `FontGlobalScale` on the old atlas — blurry text.
  3. Set `style.FontScaleMain` and scale the style's sizes from the design's values — Dear ImGui 1.92+ renders the glyphs at the new size, sharp, with no atlas code.
- **Decision:**
  1. Option 3. `editor::setThemeScale(scale)` sets `FontScaleMain = scale`, keeps `FontScaleDpi` at the display scale and sets every size again from the design's values times display scale × `scale` (`ImGuiStyle::ScaleAllSizes`), so changes never add up.
  2. `scale` = UI scale (DEC-201.5) × `windowScaleFactor(height)` while Auto-scale with window is on. The factor uses the window's height at 100 % display scaling: 1 up to 720 px (the default window), then √(height / 720), rounded down to steps of 0.05 and at most 1.3 (about 1.15 for a maximized window on a 1080p monitor, 1.3 from about 1 300 px). It never shrinks below 1, so the 960 × 540 minimum window keeps the design's size.
  3. The new scale is set after the frame's last widget and used from the next frame, so a frame never mixes sizes. The 0.05 steps keep resizing from re-rendering the glyphs on every pixel.
  4. The tick counter in the toolbar ends in "…" when a large scale leaves it too little room, instead of running under AI Assistant.
- **Rationale:** sharp text with the least code; the window-free factor is unit-tested in `editor_core`.
- **Consequences:** text and spacing change size when the window crosses a step, which the user can turn off in Preferences. At 150 % in a window near its 960 px minimum width the toolbar's groups can still touch (srs.nfr.1.1); a toolbar that wraps or hides groups is left to the layout stories.
- **Docs updated:** this entry, the index, the handoff, `docs/requirements/changes/201.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-064 (fonts), DEC-201.5, RC-201.1.

### DEC-201.4 — The main window reopens where it was closed, moved onto a monitor if needed, maximized if it was, never fullscreen
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; the person who hand-tested PR #207 asked for it; the details are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** "now fonts present a clear problem, they should grow with the window size a bit and also should allow for font size changes through the Edit>Preferences. Also the window-size and font sizes etc. should be persistent through opening the editor." (hand test of PR #207 on Windows 11)
- **Context:** DEC-201.1 item 4 opened the Editor at 1280 × 720 every time. srs.fr.14.45 says it opens "windowed, not fullscreen, whatever its state was when it was last closed".
- **Decision:**
  1. The Editor saves the main window's normal rectangle (its size and position while neither maximized, minimized nor fullscreen, which is what Restore returns to) and whether it is maximized, in the per-user settings file (DEC-201.5). Fullscreen is not saved: a window closed in fullscreen reopens in the state F11 would return it to, maximized or not, as srs.fr.14.45 asks. A fullscreen start risks a borderless window on a monitor that changed and has no title bar to recover with.
  2. `WindowConfig::placement` opens the window hidden, sizes and moves it, shows it and then maximizes it if saved so. `engine::fitOnMonitors` (window-free, unit-tested) first shrinks it to its monitor (not below the 960 × 540 minimum) and, when less than 64 px of its top edge lies on any monitor (a monitor unplugged or a resolution changed), centres it on the monitor it overlaps most, or the first one.
  3. `IWindow::state()` / `Application::windowState()` report the window's rectangle and its maximized, minimized and fullscreen states each frame; `EditorPreferencesStore::observeWindow` keeps the normal rectangle from them.
  4. The dock layout is not saved: Dear ImGui still writes no `imgui.ini` and every start shows the Default layout, as before; saved layouts belong to the layout stories.
- **Rationale:** what desktop editors do; the monitor check makes a saved position safe.
- **Consequences:** srs.fr.14.45 should say what is restored; proposed as a reword in `docs/requirements/changes/201.md`.
- **Docs updated:** DEC-201.1 item 4 (changed before the merge), `architecture/engine-layer.md`, this entry, the index, the handoff, `docs/requirements/changes/201.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-201.1 item 4, DEC-201.5.

### DEC-201.5 — Edit ▸ Preferences… opens with UI scale and Auto-scale with window, saved per user in editor-settings.json; the rest of US-27.7 stays a later story
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; the person who hand-tested PR #207 asked for it in this PR; the scope split is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** "now fonts present a clear problem, they should grow with the window size a bit and also should allow for font size changes through the Edit>Preferences. Also the window-size and font sizes etc. should be persistent through opening the editor." (hand test of PR #207 on Windows 11)
- **Context:** Preferences is US-27.7 (F-05; srs.fr.27.29 to 27.36), a later story with no milestone; Edit ▸ Preferences… (srs.fr.16.18, Ctrl+,) was shown disabled (srs.fr.14.5). srs.fr.27.31 offers UI scale 90, 100, 125 and 150 % and keeps it in the per-user setting the Hub shares (srs.fr.13.59); the Hub settings (US-13.7) are not built. No Figma frame for F-05 exists, so the window follows Project Settings (F-04) loosely.
- **Decision:**
  1. Edit ▸ Preferences… and Ctrl+, open a small Preferences window: "UI scale (font size)" as four buttons with the srs.fr.27.31 values, an "Auto-scale with window" checkbox (on by default, DEC-201.3), Reset to Defaults (UI scale 100 %, auto-scale on; the window's place stays) and Close; every change applies at once (srs.fr.27.29) and Esc or ✕ closes it without a prompt (srs.fr.35.18). Theme, External code editor, Autosave and Shortcuts stay with US-27.7.
  2. The file is per user, not per project: `%APPDATA%\Aegis\editor-settings.json` on Windows, `~/Library/Application Support/Aegis/editor-settings.json` on macOS, `$XDG_CONFIG_HOME/aegis/editor-settings.json` (default `~/.config`) on Linux. It holds `version`, `uiScalePercent`, `autoScaleWithWindow` and `window`. A missing or damaged file, or a damaged field, gives the default for that field; nothing stops the Editor from starting. When the Hub settings are built, they share `uiScalePercent` from this file (srs.fr.13.59).
  3. `EditorPreferencesStore` writes the file 1 s after the last change (one write per slider or window drag), and at exit; it writes beside the file and renames over it.
  4. US-14.7 implements srs.fr.16.18 (opening Preferences) and srs.fr.27.31 (UI scale) in part of US-27.7; the issue and the stories are not changed. Whether srs.fr.27.31 should move into US-14.7 is a question for the team.
- **Rationale:** the user asked for it in this PR; the values and the per-user rule come from the SRS, so a later US-27.7 adds fields to the same window and file.
- **Consequences:** US-27.7 starts from this window and file. The new requirement for auto-scaling and the reworded srs.fr.14.45 and srs.fr.27.45 are in `docs/requirements/changes/201.md`.
- **Docs updated:** this entry, the index, the handoff, `docs/requirements/changes/201.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-201.3, DEC-201.4, US-27.7, US-13.7.

### DEC-201.6 — srs.fr.27.31 (UI scale) moves from US-27.7 into US-14.7
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the user (2026-12-08), answering the question left open in DEC-201.5 item 4   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** the user chose to move srs.fr.27.31 into US-14.7 because it is already built in PR #207.
- **Context:** DEC-201.5 built the UI scale of srs.fr.27.31 (Edit ▸ Preferences…, 90/100/125/150 %, with auto-scale, DEC-201.3) in PR #207, while the requirement belonged to US-27.7 (Preferences), a later story.
- **Decision:** `docs/requirements/changes/201.md` gets `## Move srs.fr.27.31 to end of US-14.7`; the batch apply moves it and renumbers it into the EP-14 group. US-27.7 keeps the rest of Preferences (Theme, External code editor, Autosave, Shortcuts). The code does not change, and the points of US-14.7 and US-27.7 stay as they are.
- **Rationale:** the story that builds a requirement should hold it, so US-14.7's review and acceptance cover the UI scale and US-27.7 does not list work already done.
- **Consequences:** after the apply, srs.fr.27.31 becomes the last requirement of US-14.7 (srs.fr.14.46 in a trial apply on a copy), and its references (srs.fr.13.59, code comments) are rewritten by the apply. RC-201.1 (auto-scale) stays after it in US-27.7's place unless a later change moves it too.
- **Docs updated:** this entry, the index, `docs/requirements/changes/201.md`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** settles DEC-201.5 item 4; DEC-195.2 (story changes through change files), US-14.7, US-27.7.

### DEC-201.7 — Every requirement that PR #207 newly builds in full moves into US-14.7
- **Date:** 2026-12-08
- **Status:** Accepted (carried by the US-14.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the user with the advisor (2026-12-08); the list of requirements below is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-14.7
- **Human's words:** all requirements that this PR newly implements move into US-14.7, and the SRS is updated accordingly (through the docs repo's later sync from `docs/requirements`).
- **Context:** DEC-201.6 moved only srs.fr.27.31. PR #207 also builds Edit ▸ Preferences… with Ctrl+, (DEC-201.5), the Preferences window's apply-at-once and per-user saving, and auto-scale with window (RC-201.1, DEC-201.3). The window, F11 and restore behaviour (srs.fr.14.42 to 14.45, srs.fr.14.45 reworded) are already in US-14.7.
- **Decision:**
  1. `docs/requirements/changes/201.md` moves, in this order, to the end of US-14.7: srs.fr.16.18 (Edit ▸ Preferences… / Ctrl+, opens Preferences; from US-16.3), srs.fr.27.29 (Preferences applies every change at once and saves it per user, not in the project; from US-27.7) and srs.fr.27.31 (UI scale 90/100/125/150 %; from US-27.7, DEC-201.6).
  2. RC-201.1 (auto-scale with window) is new, so it is not moved: its change is now `## Add at end of US-14.7`, after the moves, instead of `Add after srs.fr.27.31`. A trial apply on a copy gives US-14.7 srs.fr.14.42 to 14.49 (16.18 → 14.46, 27.29 → 14.47, 27.31 → 14.48, RC-201.1 → 14.49).
  3. Left where they are, because the PR builds only part of them: srs.fr.27.45 (factory defaults; only the Preferences UI scale and auto-scale defaults are built; reworded only), srs.fr.35.18 (only the Preferences half, Esc or ✕ closes without a prompt; the Project Settings half is not this PR's), srs.fr.16.19 (undo history; Preferences changes are not undoable, the rest is other stories'), srs.fr.13.59 (the Hub's UI scale; the Hub settings are not built) and srs.nfr.1.1 (no clipping at every UI scale; DEC-201.3 notes the toolbar groups can touch at 150 % near the minimum width; non-functional requirements belong to no story). srs.fr.14.5 (disabled items) is older and only followed.
  4. Points are not changed: the change-file rules (`docs/requirements/changes/README.md`) do not require it. US-14.7 is 2 SP and now holds eight requirements, with Preferences, UI scaling and saved window placement well beyond the story's first scope, so its points (and US-27.7's 3 SP, which loses two requirements, and US-16.3's 3 SP, which loses one) should be revisited by the team; that is a backlog decision for a human (`## Reword story US-14.7` with `Points:`).
- **Rationale:** the story that builds a requirement holds it, so US-14.7's review and acceptance cover all of PR #207 and the later stories do not list work already done; a requirement built only in part stays with the story that finishes it.
- **Consequences:** the batch apply renumbers EP-14, EP-16 and EP-27 and rewrites every reference (code comments, tests, srs.fr.35.18, srs.fr.16.19, srs.fr.13.59, srs.nfr.1.1). The SRS in the docs repo follows at its next sync; no deliverable is changed here.
- **Docs updated:** this entry, the index, `docs/requirements/changes/201.md`.
- **Course documents affected (for humans):** none directly; the SRS follows at the next docs sync.
- **Supersedes / Related:** extends DEC-201.6; DEC-201.3, DEC-201.5, DEC-195.2, US-14.7, US-16.3, US-27.7.
### DEC-98.1 — US-22.1 keeps the project's tags and layers in aegis.project, adds Player after Obstacle, and draws the Inspector header with plain component foldouts
- **Date:** 2026-12-09
- **Status:** Accepted (carried by the US-22.1 pull request, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik chose items 1 and 2 (2026-12-09); the other choices are the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-22.1
- **Human's words:** chose "Untagged, Obstacle, Player (Recommended)" for the tag order and "Plain headers only (Recommended)" for what US-22.1 draws below the header.
- **Context:** srs.fr.22.5 to 22.7 pick from the project's tag list and named layers, and Add Tag… adds a tag to the project, but the project kept neither: `TagId` indexed a list that existed only in DEC-042's text (Untagged, Obstacle), and srs.fr.2.81 asks for Untagged, Player and Obstacle. srs.fr.22.1 ends with "one foldout per component", which US-22.2 (#99) builds.
- **Decision:**
  1. **Tag order.** A new project's tag list is Untagged, Obstacle, Player. Player is index 2, so scenes and code that use index 1 for Obstacle (DEC-042, `entity_creation.cpp`) stay right; srs.fr.2.81 names the tags but not their order.
  2. **Foldouts.** Below the header the Inspector draws one collapsing header per component that every shown entity has (srs.fr.22.9), named from its type ("Box Collider"), with no ⋮ menu, checkbox or fields; the built-in Name, EntityInfo and Hierarchy components are left out because the header shows them. US-22.2 and US-22.3 fill them in.
  3. **Storage.** `aegis.project` gets `tags` (list of names, index = `TagId`) and `layers` (32 names, empty = unnamed, slot 0 always Default) in `editor::TagsAndLayers` inside `ProjectMetadata`. A missing member gives the new-project lists; a damaged tag list is replaced whole (entities hold indexes) and keeps the project openable. The Engine reads no names yet, so the lists stay in the Editor until a story needs them in a built game.
  4. **Add Tag….** A dialog asks for the name (1 to 64 bytes, no leading or trailing space, not already a tag in any letter case), appends it, writes `aegis.project` at once and sets it on the shown entities. Adding the tag is not undone; setting it is an undo step. It is disabled in Play mode with "Stop Play mode first" (srs.fr.17.26).
  5. **Layer ▾** lists the named layers (Default until the Tags and Layers tab, srs.fr.36.48, names more) plus the shown layer if it has no name ("Layer 5"); Edit Layers… (srs.fr.36.53) waits for that tab.
  6. **Edits.** Each header edit applies to every shown entity and is one undo step in Edit mode ("Rename Ball", "Disable 3 Entities", "Set Tag of Crate"). In Play mode the header shows live values under the yellow bar and an edit applies at once, between ticks; it is not on the undo history, and Stop restores the snapshot (srs.fr.17.18). Name commits on Enter only; Escape or leaving the field keeps the old name. Values the shown entities do not share show "—"; the enabled checkbox shows ImGui's mixed mark, and a click enables all.
  7. **Padlock.** Locking keeps the entities shown when it was clicked; a lock whose entities are all gone opens by itself.
  8. **Not doable yet:** srs.fr.22.7's physics half (a layer change during a run reaching the bodies, srs.fr.3.61) needs layer filtering in the Physics Adapter, which US-3.3 (#55) builds; the Inspector already writes the layer the adapter will read.
- **Rationale:** the smallest change that gives the Inspector real lists without breaking saved scenes, and leaves US-22.2 the foldout seam.
- **Consequences:** a project file written by this Editor has `tags` and `layers`; older Editors keep them as unknown members. US-3.3 must apply `EntityInfo.layer` changes per srs.fr.3.61; until then that criterion stays unchecked on #98.
- **Docs updated:** design/ecs-design.md §2, design/ecs-api-design.md, design/scene-file-format.md (tag list), this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** extends DEC-042 item 7 (tag list); DEC-82.1 (undo), DEC-85.1 (Play mode), DEC-88.1 (selection); srs.fr.22.1 to 22.9, 2.54, 2.55, 2.81, 17.18, 17.26.

### DEC-211.1 — Earlier handoff Effort lines with `?` may be filled in from their project threads
- **Date:** 2026-12-10
- **Status:** Accepted (decided in the conversation; carried by PR #211, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (US-2.7 thread, 2026-12-09)   **Recorded by:** claude-code/opus-5.5/211
- **Human's words:** "Please update that line aswell as the previous entries that have had the same problem."
- **Context:** cloud threads wrote `agent ? h; total ? h; human ? h; tokens ?; unknown` because `session_effort.py` has no transcript in the cloud container. The thread's own usage and message times were available all along.
- **Decision:** like the DEC-204.1 backfill, agents may edit those earlier entries (HND-201.1, HND-201.2) to replace the Effort line and nothing else. Hours come from the thread's message times (gaps over 30 minutes count as 30, DEC-204.3), tokens from the thread's cumulative usage; the source says so.
- **Consequences:** the two lines on main and HND-200.1 on PR #210 carry numbers. The append-only rule applies again after this PR.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-204.1, DEC-204.2, DEC-204.3.

### DEC-212.1 — New story US-3.21 "Physics in Play mode and built games" in Increment 1
- **Date:** 2026-12-09
- **Status:** Accepted (carried by PR #212, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (StaringLight) chose a story change; the agent chose a new story over US-3.4, for review   **Recorded by:** claude-code/opus-5.5/physics-play-story
- **Human's words:** "Either add this to US-3.4 or add it as US-3.5."
- **Context:** a Rigidbody check in the Editor found that Play mode and the built game never create the Box2D adapter or run PhysicsSyncIn, the physics step and PhysicsSyncOut, so the merged engine-side physics (US-3.1, US-3.2) never runs in the Editor: a dynamic Rigidbody with a collider and a Velocity does not move or collide. srs.fr.1.12 (US-1.3) already names the three physics tick phases, but no requirement says that the Play mode and built-game hosts create the physics world, step it and drop it on Stop.
- **Decision:**
  1. A new story is added at the end of EP-03 (`docs/requirements/changes/212.md`), 3 SP, milestone Increment 1, issue created by the story sync after the merge. It gets the id **US-3.21**, not US-3.5: US-3.5 is "Motion write timing", and new stories go at the end of their epic (DEC-195.2).
  2. Requirements RC-212.1 to RC-212.5: Play mode creates the physics world from the project's Physics settings or their defaults; each tick (and Step) runs sync-in, step and sync-out, and nothing steps while paused; Stop destroys the world before the snapshot restore; a built game does the same and releases it on close; acceptance: a dynamic box moving by Velocity stops at a static box and is back at its Edit position after Stop.
  3. Not US-3.4: US-3.4 (#56, open, Zeynep Ertürk, 5 SP) is about who owns position and velocity (srs.fr.3.18 to 3.26); the hosts that run physics are Play mode (US-17.2) and build (US-28.x) work, so adding it there would grow an in-progress story with work outside its subject.
  4. Not pulled in (overlaps, left in their stories): srs.fr.3.63 (US-3.20, later: sync-in and sync-out as declared systems shown in the Semantic Graph); srs.fr.27.6 and 27.8 (US-27.2, later: the Physics tab that edits gravity and sub-steps); srs.fr.7.1 (EP-07, headless runs also run physics); srs.fr.3.24 layer filtering (US-3.4). US-3.21 only needs the three phases to run in Play mode and the built game.
- **Rationale:** the gap is small and separate from ownership rules, so its own story keeps US-3.4's scope and points, and gives the board a card someone can pick up for the prototype.
- **Consequences:** Increment 1 grows by 3 SP. The story has no assignee yet; physics is Zeynep Ertürk's area, while Play mode and build were built by Işık Dönger. A script that moves a body by writing Position still teleports it, without collision, as srs.fr.3.22 states; moving by Velocity or forces is what collides.
- **Docs updated:** `docs/requirements/changes/212.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** SRS A EP-03 gains US-3.21 at the next docs sync; Section 10 counts (stories, SP) change.
- **Supersedes / Related:** DEC-195.2 (story change files), DEC-85.1 (Play mode), DEC-153.1; srs.fr.1.12, 17.9, 17.14, 17.25, 28.9, 28.14, 3.63.
### DEC-200.1 — US-2.7: project scripts are one module library loaded beside the engine, and a reload rebuilds the World from the saved scene
- **Date:** 2026-12-09
- **Status:** Accepted (carried by the US-2.7 pull request, binding once a human merges it, DEC-052)
- **Decided by:** the PR reviewer; Işık Dönger asked for the full story (DEC-197.2); the design below is the agent's, for review   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** "Can you start on US-2.7." (2026-12-09)
- **Context:** srs.fr.2.37 to 2.42. `ecs-api-design.md` §1 left DLL loading and reload to their own design. The registry is frozen after `finalize()` and every Editor panel holds the one `World&`.
- **Decision:**
  1. Every `.cpp` under `Scripts/` builds into one module library. Script files register with `ScriptRegistration`/`ScriptRegistrar` (`engine/scripting/script_api.hpp`); the library exports only `aegis_script_signature` and `aegis_register_scripts` and links the engine's static `engine_ecs` and `engine_core` itself. All engine static libraries are built position-independent for this.
  2. `engine::scripting::GameTypes` loads it, refuses another compiler, configuration or engine version by signature, registers standard plus script types, and checks the systems in a scratch World. C++ types are compared by `typeid` name across the boundary.
  3. A reload keeps the `World` object: the open scene is saved to text, migrated by field name and type (`migrateSceneText`, srs.fr.2.42), `World::reset(types)` empties it with the new registry, the systems are added again and the scene is loaded back with its IDs. Selection and undo history are cleared. It waits while Play mode runs (srs.fr.2.41).
- **Rationale:** loading a copy beside the engine needs no exported engine symbols and works the same on Windows, Linux and macOS; reloading through the scene format reuses the loader's placeholder and default handling and keeps every `World&` valid.
- **Consequences:** a scripts library only loads in a program from the same build; undo history does not survive a reload.
- **Docs updated:** `design/project-scripts.md` (new), `design/game-build.md`, `guidelines/repository-structure.md`, this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-197.2, DEC-200.2 to DEC-200.6.

### DEC-200.2 — Scripts build at project open and after every saved script file, with no new UI; results go to the Console
- **Date:** 2026-12-09
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-09, in the US-2.7 master thread   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** confirmed choice B: compile scripts at project open and on each save in Scripts/, no new buttons.
- **Context:** no requirement says what starts a scripts build.
- **Decision:** `editor::ScriptHost` builds when the project opens and when a source file under `Scripts/` changes (checked every 0.75 s), on a thread of its own; a request during a build runs after it. The Console gets "building", compiler error lines and a summary, or "reloaded" with the types; the full output goes to `.aegis/scripts/last-build.log`. A failed build keeps the loaded scripts.
- **Rationale:** the user's choice; no SRS change needed.
- **Consequences:** Play is not disabled by build errors yet (srs.fr.17.10, US-2.22 stay later).
- **Docs updated:** `design/project-scripts.md`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-200.1.

### DEC-200.3 — For now, scripts build against the Editor's own build tree (developer SDK)
- **Date:** 2026-12-09
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-09, in the US-2.7 master thread (choice C)   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** accepted the default "scripts build against the editor's build tree" (choice C).
- **Context:** a packaged SDK does not exist.
- **Decision:** `engine/scripting/CMakeLists.txt` writes `aegis-script-sdk.json` and `aegis-script-sdk.cmake` per configuration into the build tree (CMake program, generator, platform, toolset, Visual Studio instance, compiler, configuration, include folders, engine libraries). The Editor executable is compiled with that file's path and generates the scripts' `CMakeLists.txt` from it.
- **Rationale:** the smallest setup that guarantees the same compiler and configuration as the engine.
- **Consequences:** an Editor moved away from its build tree cannot build scripts and says so in the Console; a packaged SDK is later work.
- **Docs updated:** `design/project-scripts.md`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-200.1.

### DEC-200.4 — Built games ship and load the scripts library
- **Date:** 2026-12-09
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-09, in the US-2.7 master thread (choice D)   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** confirmed choice D: built games load the scripts DLL.
- **Context:** `design/game-build.md` foresaw the scripts library as one more build file and manifest member.
- **Decision:** Build copies `.aegis/scripts/bin/aegis_scripts.dll` next to the game's executable and writes `"scripts": "aegis_scripts.dll"` into `Data/game.json` (a plain file name; anything else is refused). The player loads it at start and adds its systems after the input systems; a library that cannot be loaded stops the start with the reason. A project with script sources but no built library cannot be built.
- **Rationale:** the demo's script must work in a built game too.
- **Consequences:** none beyond the above.
- **Docs updated:** `design/game-build.md`, `design/project-scripts.md`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-109.1, DEC-200.1.

### DEC-200.5 — Entity ▸ Demo and the Collectible, Unlockable and Objective components stay for now
- **Date:** 2026-12-09
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-09, decision card in the US-2.7 master thread ("Keep both for now")   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** "Keep both for now" (removal is a later story).
- **Context:** the user wants the demo built like any user game (2026-12-01), but about 40 FRs (EP-09 Playtest Agent, EP-07/29 outcomes, EP-12, EP-22, srs.fr.2.83) name these roles as engine types.
- **Decision:** US-2.7 removes no code and rewords no FR. The Entity ▸ Demo submenu and the role components stay; their removal and the FR rewording are a later story.
- **Rationale:** the user's choice; keeps US-2.7 to its own requirements.
- **Consequences:** none now.
- **Docs updated:** this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-200.1.

### DEC-200.6 — US-2.7 pulls in no later story
- **Date:** 2026-12-09
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-09, in the US-2.7 master thread (choice E)   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** accepted the default "pull in no later stories".
- **Context:** US-36.4, US-2.22, srs.fr.2.119, US-36.1, US-26.3, srs.fr.6.9 and srs.fr.17.9/17.10 overlap the scripts work.
- **Decision:** they stay in their stories. US-2.7 logs results to the Console only; US-12.2 is not touched.
- **Rationale:** keeps the story to srs.fr.2.37 to 2.42.
- **Consequences:** no reload toast, no Play disabling on build errors, no New Script dialog yet.
- **Docs updated:** `design/project-scripts.md` §8, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-200.1.

### DEC-200.7 — Sample projects live in a separate private repository, team1-sp/samples; built games go on its Releases
- **Date:** 2026-12-10
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-10, in the US-2.7 master thread (chose "No link, separate repos")   **Recorded by:** claude-code/opus-5.5/us-2.7
- **Human's words:** "I was thinking creating another repository for sample project and builds for the project … samples/build and samples/aegis-projects. And samples/ be a private repository under the team-sp1 organization." and "What I wanted was to make sure there wasnt a blob in the project repo. For builds, it makes the most sense to put it on Github releases. As long as the other team members can reach the builds."
- **Context:** PR #210 first added `samples/edge-patrol/` to this repository. The user wants sample projects and builds out of the project repository so it never collects large files.
- **Decision:** the private repository team1-sp/samples holds `aegis-projects/<name>/` (sample projects, edge-patrol first) and an ignored `builds/` folder; built games are shared as GitHub Releases of that repository, which every team member with access can download. The repositories are not linked (no submodule) and this repository has no `samples/` folder. CI stays self-contained: `SampleScriptsTest` builds a small copy, `tests/scripting/edge-patrol-project/`.
- **Rationale:** no binaries or sample content in this repository's history; CI never needs a second repository or its credentials.
- **Consequences:** a hand test clones team1-sp/samples next to this repository. The CI copy and the sample can drift; the test copy only has to keep the test meaningful. The user's existing local sample and build folders were not moved and can be added to team1-sp/samples later.
- **Docs updated:** `design/project-scripts.md` §1, `guidelines/repository-structure.md`, `tests/scripting/edge-patrol-project/README.md`, this entry, the index, HND-200.2.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-200.1; replaces the `samples/` folder added earlier in PR #210.

### DEC-214.1 — The 240 later stories get issues: Increment 2 for the engine, run and AI epics, Final Product for the other Editor epics
- **Date:** 2026-12-10
- **Status:** Accepted
- **Decided by:** Işık Dönger (StaringLight), 2026-12-08, in the backlog project thread; the epic split below was proposed there and waits for his final OK in the review of PR #214   **Recorded by:** claude-code/opus-5.5/214
- **Human's words:** chose to give every later story an issue now, split between the Increment 2 and Final Product milestones.
- **Context:** `stories.md` had 292 stories: 52 planned in Increment 1 and 240 (573 SP) with Issue `—`. The story sync creates an issue for a row with a milestone and `new` (DEC-195.3).
- **Decision:** the 240 rows get Issue `new` and a milestone. Increment 2 (milestone #2): the later stories of EP-01 to EP-10, EP-12, EP-17, EP-18, EP-22, EP-29, EP-31 and EP-33, 140 stories and 350 SP. Final Product (milestone #3): EP-13 to EP-16, EP-19, EP-21, EP-23 to EP-27, EP-30, EP-32 and EP-34 to EP-36, 100 stories and 223 SP. DEC-214.4 then moves four stories, giving Increment 2 140 stories and 346 SP and Final Product 100 stories and 227 SP. US-2.7 and US-14.7 record their issues #200 and #201. The sprint of each story is planned on the board, not in this repository.
- **Rationale:** every story is visible and can be linked, sized and assigned on the board; the engine, headless, telemetry, agent and assistant work that the second increment demonstrates comes first.
- **Consequences:** the Story sync run after the merge creates 240 issues under their epics, adds them to the board through Auto-add and sends notifications to watchers. Three prerequisites cross from Increment 2 to Final Product (listed in `docs/requirements/dependencies.md`); settling them moves up to four stories between the milestones.
- **Docs updated:** `docs/requirements/stories.md`, this entry, the index.
- **Course documents affected (for humans):** SRS A Section 10.2 later, when the points table is generated.
- **Supersedes / Related:** DEC-195.1, DEC-195.3, DEC-214.2.

### DEC-214.2 — Story dependencies live in docs/requirements/dependencies.md, and the story sync adds them as GitHub "blocked by" links
- **Date:** 2026-12-10
- **Status:** Accepted
- **Decided by:** Işık Dönger (StaringLight), 2026-12-10, in the backlog project thread ("Dependencies outside of Increment 1 will not be planned the same way in srs. So we have to do it in this step ourself"); approval: review of PR #214   **Recorded by:** claude-code/opus-5.5/214
- **Human's words:** see above.
- **Context:** the Increment 1 issues have 60 blocked-by links set by hand on GitHub. The later stories had none, and the SRS does not plan them.
- **Decision:** `docs/requirements/dependencies.md` holds one row per story with blockers (`| Story | Blocked by | Reason |`), only for real prerequisites (the story cannot be built or tested without the blocker). It has 285 rows and 417 links: the 60 imported Increment 1 links and 357 for the later stories (with the five links added by DEC-214.4). `tools/sync_stories.py` adds every missing link through `POST /repos/{owner}/{repo}/issues/{n}/dependencies/blocked_by` with the blocker's issue id, never removes one, reports links found only on GitHub, skips closed issues and stories without an issue number, and links the issues it creates in the same run. `tools/check_requirements.py` refuses unknown ids, cycles and a story blocked by one in a later milestone (Increment 1 < Increment 2 < Final Product < `—`).
- **Rationale:** the files stay the single source of the backlog (DEC-195.3); a link is reviewed in a PR like a story change; the milestone rule keeps each increment buildable on its own.
- **Consequences:** three Increment 2 → Final Product prerequisites are kept out of the table until the split moves a story: US-29.4 needs US-15.6 and US-15.7, US-33.10 needs US-35.6, US-18.5 needs US-32.1 and US-35.2. A removed or renumbered story is rewritten here by `tools/renumber_requirements.py` like every `US-` reference.
- **Docs updated:** `docs/requirements/dependencies.md` (new), `docs/requirements/README.md`, `tools/sync_stories.py`, `tools/check_requirements.py`, `tools/tests/test_story_tools.py`, `.github/workflows/story-sync.yml`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-195.3, DEC-214.1, DEC-214.3.

### DEC-214.3 — The story sync pauses after every write and retries rate-limited requests
- **Date:** 2026-12-10
- **Status:** Accepted
- **Decided by:** Işık Dönger (StaringLight), 2026-12-10, in the backlog project thread (asked for a pause of about 1 to 1.5 s after each write and backoff on secondary rate limits); approval: review of PR #214   **Recorded by:** claude-code/opus-5.5/214
- **Human's words:** see Decided by.
- **Context:** the first apply after DEC-214.1 makes about 870 writes (240 issues, 240 sub-issue links, 357 dependency links, epic bodies). GitHub limits content creation (secondary rate limits) and `GITHUB_TOKEN` requests per hour.
- **Decision:** `gh()` in `tools/sync_stories.py` waits `SYNC_WRITE_PAUSE` seconds (default 1.2) after every successful write. A 403 or 429 answer that is a rate limit is retried up to 6 times: after its `Retry-After`, else after `X-RateLimit-Reset` when no requests remain, else after 60 s doubled per try. Other errors fail at once. The Story sync job may run up to 180 minutes.
- **Rationale:** a slow apply that finishes beats one that fails half-way and leaves the board inconsistent.
- **Consequences:** the first apply takes roughly 20 to 60 minutes, more when it waits out a limit.
- **Docs updated:** `tools/sync_stories.py`, `.github/workflows/story-sync.yml`, `docs/requirements/README.md`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-214.2.

### DEC-214.4 — Four stories move between Increment 2 and Final Product so that no story waits for a later milestone
- **Date:** 2026-12-10
- **Status:** Accepted
- **Decided by:** Işık Dönger (StaringLight), 2026-12-10, in the backlog project thread   **Recorded by:** claude-code/opus-5.5/214
- **Human's words:** chose "Apply all three suggested moves".
- **Context:** three Increment 2 stories needed Final Product stories (DEC-214.1, DEC-214.2): US-29.4 needs US-15.6 and US-15.7, US-33.10 needs US-35.6, and US-18.5 needs US-32.1 and US-35.2.
- **Decision:** US-15.6 and US-15.7 (1 SP each) move to Increment 2; US-33.10 (1 SP) and US-18.5 (5 SP) move to Final Product. The three links are added to `dependencies.md`.
- **Rationale:** each story ends up in the same milestone as its prerequisite, with the smallest change in size.
- **Consequences:** Increment 2 has 140 later stories and 346 SP, Final Product 100 and 227 SP; the dependency file has no milestone crossings left.
- **Docs updated:** `docs/requirements/stories.md`, `docs/requirements/dependencies.md`, this entry, the index.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-214.1, DEC-214.2.

### DEC-55.1 — Collision events carry collider pair bits; raycasts via `PhysicsQueries`
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-3.3 PR, binding once a human merges it, DEC-052)
- **Decided by:** Zeynep Ertürk (owner of US-3.3, #55)   **Recorded by:** claude (US-3.3 session)
- **Human's words:** chose "Small code number" over "Add list support to the ECS" for the collider pairs, and "Read-only physics queries" over "Through SystemContext" for raycasts.
- **Context:** srs.fr.3.15 and 3.16 put the collider pairs added or removed in a step into each CollisionEvent, but ECS event fields cannot hold lists yet (`field.hpp`: List and FixedArray come later). srs.fr.3.17 asks for a raycast operation for gameplay, while only PhysicsSyncIn and PhysicsSyncOut call the Physics Adapter (DEC-041).
- **Decision:** (1) `CollisionEvent::colliderPairs` is a `UInt32` bit set: bit `5 × kind on a + kind on b`, with kinds Box 0, Circle 1, Polygon 2 (`ColliderKind`, at most 5 kinds); `hasColliderPair()` reads it. The adapter numbers pairs the same way (`physics::colliderPairBit`). (2) `engine::physics_sync::PhysicsQueries` wraps a `const IPhysicsAdapter&` and offers only `raycast`; a gameplay system that casts rays takes one in its constructor. `SystemContext` is unchanged.
- **Rationale:** both fit the ECS and the adapter rule as they are, without changing the ECS reflection or `SystemContext`.
- **Consequences:** when the ECS gets list fields, the bit set can become a list of pairs (a later decision). Raycasts are not declared in a system's description, so the Semantic Graph does not show them yet.
- **Docs updated:** `design/physics-adapter-design.md`, `design/ecs-event-bus-design.md`, `agents/state/current-status.md`.
- **Supersedes / Related:** DEC-041, DEC-53.1, E-4 of `ecs-event-bus-design.md`.

### DEC-56.1 — Gameplay pushes bodies via `PhysicsCommands`, applied in PhysicsSyncIn
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-3.4 PR, binding once a human merges it, DEC-052)
- **Decided by:** Zeynep Ertürk (owner of US-3.4, #56)   **Recorded by:** claude (US-3.4 session)
- **Human's words:** chose "PhysicsCommands object" over "Force/impulse components".
- **Context:** srs.fr.3.21 lets gameplay change motion through ApplyForce and ApplyImpulse commands that the adapter queues; DEC-041 keeps the adapter calls in PhysicsSyncIn and PhysicsSyncOut. How a system issues a command was not designed.
- **Decision:** `engine::physics_sync::PhysicsCommands` (beside `PhysicsQueries`, DEC-55.1) offers `applyForce(EntityId, Vec2)` and `applyImpulse(EntityId, Vec2)`. A gameplay system takes one in its constructor. The commands are queued in `PhysicsSync`; PhysicsSyncIn applies them after the pending writes, in the order issued, so forces and impulses on one body add up. A command for an entity without a dynamic body is dropped with one Info message per entity per run (srs.fr.3.59).
- **Rationale:** the same shape as `PhysicsQueries`; no new component types and no ECS change.
- **Consequences:** commands are not declared in a system's description, so the Semantic Graph does not show them yet. The sub-step count and the layer collision matrix also come through `Box2DPhysicsConfig` until the project's Physics settings exist (EP-27), like gravity in US-3.2.
- **Docs updated:** `design/physics-adapter-design.md`, `agents/state/current-status.md`.
- **Supersedes / Related:** DEC-040, DEC-041, DEC-55.1.
### DEC-92.1 — US-19.2: the gizmo reads a tool state that US-17.1 sets; hidden and locked are a pickable check that US-18.3 fills
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-19.2 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-19.2 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-19.2
- **Human's words:** approved the implementation plan for #92 "and all four recommended technical decisions"; "Do not implement functionality belonging to #84 or #359."
- **Context:** srs.fr.19.7 shows "the gizmo of the active tool" and srs.fr.19.10 to 19.12 need Pivot/Center and grid snapping, but choosing the tool, Pivot/Center, Local/Global and the snap toggle are srs.fr.17.1 to 17.8 (US-17.1, #84, which waits for this story). srs.fr.19.7 and 19.9 leave out entities hidden with the eye toggle or locked with the lock icon, which come with US-18.3 (#359, open).
- **Options considered:** (A) build the toolbar tools and the row icons here; (B) the Scene view reads a `TransformToolState` and a pickable check that nothing changes until those stories do.
- **Decision:** B, like DEC-91.1. `editor::TransformToolState` holds tool, origin, axes, snap and grid step with the defaults Move, Pivot, Global, off and 1 m; `MainWindowView` owns one, and US-17.1 changes it from the toolbar and keys. This story draws and drags the Move, Rotate and Scale gizmos on the world axes, with Pivot and Center and snapping; the Rect tool (srs.fr.17.5) and Local axes (srs.fr.17.7) are US-17.1's. `editor::PickableFilter` leaves out hidden and locked entities in picking and the box; the Editor passes "every entity" until US-18.3 gives it the icons' state.
- **Consequences:** by hand, only the Move gizmo with Pivot and snapping off can be tried until US-17.1; Rotate, Scale, Center and snapping are covered by `TransformGizmo*` and `SceneEditControllerTest*` tests. srs.fr.19.7 to 19.9's hidden/locked part is covered by tests with a filter and cannot be tried by hand until US-18.3. US-17.1 also passes the Hand tool to `SceneViewInput::handTool` (DEC-91.1).
- **Docs updated:** this entry, the index, the handoff; comments in `editor/transform_gizmo.hpp`, `editor/scene_picking.hpp` and `main_window_view.cpp`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-91.1, DEC-92.2.

### DEC-92.2 — US-19.2: how picking, the selection box and gizmo drags work
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-19.2 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-19.2 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-19.2
- **Human's words:** approved the implementation plan for #92 and its recommended decisions: snapping in world positions, and no selection or gizmo drags in Play mode.
- **Context:** srs.fr.19.7 to 19.12 leave open what a press on a gizmo over a sprite does, when a press becomes a box, how one drag becomes one undo step with UndoHistory's before/after snapshots (DEC-82.1), what happens when a parent and its child are both selected, which positions snapping rounds, and whether the Scene view edits during Play mode.
- **Decision:** 1. A left press tries the active gizmo's handles first, then the sprite drawn last under the mouse (the sprite draw list's order, so exactly what the renderer draws last), then the empty area; Alt, the Hand tool and a running pan leave it to US-19.1's pan. 2. A press on a sprite selects its entity alone; a press on the empty area becomes a selection box once the mouse moves past ImGui's drag threshold, otherwise it is a click that keeps the selection; on release the box replaces the selection with what it covers (possibly nothing), in Hierarchy order. A sprite's displayed rectangle is its image size at 32 px per meter times the absolute world scale, rotated (the renderer's loaded image size, `SpriteRenderer::imagePixels`; the 1 m placeholder while unknown). Disabled entities are not shown and are not boxed. 3. A drag writes Position live (so the Inspector shows it); on release the start values are put back and the end values applied inside one `UndoHistory::perform`, named like the Inspector's steps ("Move Player", "Rotate 3 Entities"); a drag that ends where it started records nothing. 4. A selected entity whose ancestor is also selected is not changed itself; it follows its ancestor. 5. Snapping rounds the moved axes of world positions to the grid step. 6. Scale handles multiply the entity's own scale and never go below ×0.01. 7. In Play mode the Scene view neither selects nor drags, like Undo and Redo; a drag running when Play starts is put back.
- **Consequences:** `editor::scene_picking`, `editor::transform_gizmo` and `editor::SceneEditController` are window-free and tested headless; `MainWindowView` only passes input and draws the box and the gizmo with ImDrawList. `UndoHistory` is unchanged.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-82.1, DEC-91.2, DEC-92.1.

### DEC-84.1 — US-17.1: the Rect tool resizes the last selected entity's displayed sprite
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-17.1 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1
- **Human's words:** "I approve the implementation plan and all seven recommended decisions (D1–D7, option A)." (D2: Rect scope.)
- **Context:** srs.fr.17.5 shows "corner handles around the selected entity" but does not say which entity when several are selected, what rectangle the corners sit on, or what happens for an entity without a sprite. Gizmos for several entities are US-17.6 (#358, srs.fr.17.29).
- **Options considered:** (A) the last selected entity only, on its displayed sprite; (B) the bounds of all selected entities.
- **Decision:** A. The corners are those of the last selected entity's displayed sprite (`spriteCorners` of DEC-92.2: the image at 32 px per meter times the absolute world scale), on the sprite's own rotated axes, so Local/Global and Pivot/Center do not apply to it. When the last selected entity has no Position or no displayed sprite, the Rect tool shows no handles. The other selected entities are not changed.
- **Consequences:** `editor::rectFrameOf`, `rectCorners`, `rectResize` and `hitRectCorner`; `SceneEditController` starts a Rect drag on a corner handle. Several entities under the Rect tool are left to US-17.6.
- **Docs updated:** this entry, the index, the handoff; comments in `editor/transform_gizmo.hpp` and `editor/scene_edit_controller.hpp`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-92.1, DEC-92.2, DEC-84.2.

### DEC-84.2 — US-17.1: a Rect drag keeps the opposite corner, never mirrors, is not snapped and is one "Resize" step
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-17.1 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1
- **Human's words:** approved D3 (option A): clamp at the existing minimum, no snapping, the undo step "Resize <name>".
- **Context:** srs.fr.17.5 asks that the dragged corner follow the pointer while the opposite corner stays, by changing Position and scale only, but leaves open what happens when the pointer crosses the opposite corner, whether grid snapping (srs.fr.17.8, "snapping of moves") applies, and the undo step's name.
- **Options considered:** (A) clamp each side at the Scale gizmo's minimum, so the sprite never mirrors; (B) mirror the sprite when a corner crosses the opposite one.
- **Decision:** A. The pointer is measured from the opposite corner on the sprite's own axes; each side becomes that reach, at least `gizmoSize::minScaleFactor` (1 %) of its start length; the Position moves to the new centre, and the own scale is multiplied by each side's size ratio, keeping its sign, so a mirrored sprite stays mirrored. Sprites are centred on their position, so no pivot offset is needed. Rect drags are not snapped. The drag is one undo step, written live like DEC-92.2's drags and named "Resize <name>" ("Resize Player").
- **Consequences:** sprites and colliders resize together through the scale alone (srs.fr.3.60); collider fields are not touched. Under a parent with non-uniform scale and a different rotation, the size ratio still applies to the own scale, as the Scale gizmo does.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-92.2, DEC-84.1.

### DEC-84.3 — US-17.1: Local axes are the last selected entity's world rotation
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-17.1 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1
- **Human's words:** approved D7 (option A): use the last selected entity's world rotation, noted as overlapping #358.
- **Context:** srs.fr.17.7 switches the gizmo to "the entity's own axes" but a selection can hold several entities; srs.fr.17.29 (US-17.6, #358) later states that in Local mode the axes follow the last selected entity.
- **Options considered:** (A) the world rotation of the last selected entity with a Position, the entity Pivot mode uses; (B) Global axes whenever several entities are selected, until US-17.6.
- **Decision:** A. `gizmoAxesRadians` returns that world rotation (parents included) on Local axes and 0 on Global. The Move arrows and the Scale handles are drawn, hit and dragged along those axes; in Center mode the Scale gizmo spreads positions along them. The Rotate ring has no axes. Global axes behave exactly as in US-19.2.
- **Consequences:** this matches srs.fr.17.29's rule for several entities; US-17.6 keeps its own tests and guarantees for multi-selection.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-92.1, DEC-84.4.

### DEC-84.4 — US-17.1: snapping on a Local axis rounds the distance moved along it
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-17.1 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1
- **Human's words:** approved D4 (option A): an axis-constrained Local move snaps the distance along that axis; free moves and Global mode keep DEC-92.2's rounding.
- **Context:** DEC-92.2 rounds the moved axes of world positions to the grid step (srs.fr.19.12). On a turned Local axis that would push the entity off the axis it is dragged along.
- **Options considered:** (A) round the distance along the Local axis to whole grid steps; (B) always round world positions.
- **Decision:** A, only for the X and Y arrows on Local axes (`moveAlongAxis`). The centre square and every Global move keep DEC-92.2's world-position rounding.
- **Consequences:** a Local axis move of an entity off the grid stays off the grid, by whole steps along the axis.
- **Docs updated:** this entry, the index, the handoff.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-92.2 (refined for Local axes), DEC-84.3.

### DEC-84.5 — US-17.1: the transform tools work with a loaded scene; their plain keys are the game's while it has the keyboard
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Elifnur Özçelik (US-17.1 thread, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1
- **Human's words:** approved D5 and D6 (option A): the controls are enabled while a scene is loaded, in Edit and Play mode; the tool and toggle keys do not act while the Game view has captured the keyboard.
- **Context:** srs.fr.17.1 to 17.8 do not say when the controls are enabled (srs.fr.14.5). The keys Q, W, E, R, T, Z and X are common game keys; srs.fr.14.41 (US-14.6, #344, open) gives keys without Ctrl, Alt or Cmd to the game while it has captured the keyboard (srs.fr.20.8).
- **Options considered:** enabled (A) with a loaded scene in Edit and Play mode, or (B) in Edit mode only; keys (A) skipped while captured, or (B) left to US-14.6.
- **Decision:** A and A. The eight toolbar controls are enabled while a scene is loaded; in Play mode choosing a tool only changes the setting, as the Scene view neither selects nor drags then (DEC-92.2). The toolbar's shortcuts without Ctrl or Alt are skipped while the Game view has captured the keyboard; Ctrl+\ still works. Plain keys also do not act while a text field is active (ImGui's routing). The choice is not saved between sessions.
- **Consequences:** only US-17.1's own keys are guarded; the rest of srs.fr.14.41 stays with US-14.6.
- **Docs updated:** this entry, the index, the handoff; comments in `main_menu.hpp` and `main_window_view.cpp`.
- **Course documents affected (for humans):** none.
- **Supersedes / Related:** DEC-91.1, DEC-92.1, DEC-92.2.

### DEC-84.6 — US-17.1: Grid snap is Ctrl+G, not Ctrl+\
- **Date:** 2026-12-13
- **Status:** Accepted (asked for by Işık Dönger in the stack #460 review; the key was chosen by the agent and is listed for review in the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (review of stack #460, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1-review
- **Human's words:** "Second is shortcut for snapping. In srs its according to us layout but in turkish ctrl+\ is not possible it seems. So for this time I want a new shortcut."
- **Context:** srs.fr.17.8 binds Grid snap to Ctrl+\, Unity's key, which a Turkish Q keyboard types only with AltGr (PRB-84.1). Shortcuts are matched on physical keys at their US places (GLFW scancodes), so a punctuation key is a different character, or missing, on other layouts. Letter keys sit in the same place on US and Turkish Q, which is why Q, W, E, R, T, Z and X work there.
- **Options considered:** (A) Ctrl+G; (B) Ctrl+Shift+G; (C) plain G; (D) keep Ctrl+\ and document the physical key.
- **Decision:** A. Ctrl+G ("G" for grid) is a letter key with Ctrl, so it is also kept while the Game view has the keyboard (DEC-84.5) and needs no AltGr. No Editor command and no requirement uses Ctrl+G (checked against every shortcut in `docs/requirements/` and the menus; a test now fails if two commands share a shortcut). C was rejected as plain keys go to a game that captures the keyboard; B is longer for no gain. `Key::Backslash` is removed as nothing else used it.
- **Consequences:** the toolbar shows "Ctrl+G" (Cmd+G on macOS, srs.fr.14.6). On letter layouts that move G (Turkish F, AZERTY), Ctrl+G follows the physical key at the US G place like every other letter shortcut; that wider question stays Q-84.1 (US-14.6, #344). Ctrl+, (Preferences) keeps its PRB-84.1 workaround.
- **Docs updated:** this entry, the index, PRB-84.1, Q-84.1, the handoff, `requirements/changes/84.md` (reword srs.fr.17.8); comments in `main_menu.*` and `transform_gizmo.hpp`.
- **Course documents affected (for humans):** SRS srs.fr.17.8 (Ctrl+\ becomes Ctrl+G) and any screen or shortcut table that shows Ctrl+\; Işık edits the SRS.
- **Supersedes / Related:** DEC-84.5, PRB-84.1, Q-84.1.

### DEC-84.7 — US-17.1: the Rotate tool has a handle on its ring
- **Date:** 2026-12-13
- **Status:** Accepted (asked for by Işık Dönger in the stack #460 review; the design was chosen by the agent and is listed for review in the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (review of stack #460, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1-review
- **Human's words:** "First is there is no handle in rotate tool. Rotating works but only a circle is not good design. A handle should help with rotating."
- **Context:** srs.fr.17.3 asks only for "a ring"; US-19.2 drew a bare circle that rotates when dragged anywhere on it, with nothing to grab or to show the current angle.
- **Options considered:** (A) a knob on the ring at the entity's rotation, joined to the centre by a spoke, with the turn shaded and shown in degrees while dragging; (B) a separate lever outside the ring; (C) keep the bare ring.
- **Decision:** A. The knob sits on the ring at the world rotation of the last selected entity with a Position (`rotateHandleRadians`, the Pivot entity; independent of Global/Local), is hit before the ring (`GizmoHandle::RotateHandle`, radius 7 px times the handle scale, plus half the hit tolerance) and lights up when hovered or dragged. Dragging it, or the ring as before, turns the selection by the angle swept around the gizmo origin; during the drag the knob follows the pointer, the swept wedge is shaded from where the knob started, and the turn is written beside the knob ("+45.0°", counter-clockwise positive). The undo step stays "Rotate <name>". No rotation snapping is added.
- **Consequences:** `hitGizmo` takes the handle angle as a new last argument with a default of 0; `SceneEditController::GizmoView` carries `handleRadians` and `turnRadians`.
- **Docs updated:** this entry, the index, the handoff, `requirements/changes/84.md` (reword srs.fr.17.3).
- **Course documents affected (for humans):** SRS srs.fr.17.3 (the ring gets a handle); Işık edits the SRS.
- **Supersedes / Related:** DEC-92.2, DEC-84.3.

### DEC-84.8 — US-17.1: Preferences is Ctrl+Shift+E, not Ctrl+,
- **Date:** 2026-12-13
- **Status:** Accepted (asked for by Işık Dönger in the stack #460 review; the key was chosen by the agent and is listed for review in the US-17.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (review of stack #460, 2026-12-13)   **Recorded by:** claude-code/opus-5.5/us-17.1-review
- **Human's words:** "Yes preferences shortcut can also be changed" (after being told Ctrl+, has the same problem on Turkish Q).
- **Context:** srs.fr.16.18 binds Edit ▸ Preferences… to Ctrl+,. Shortcuts match physical US keys, and on Turkish Q that key types `ö`, so Ctrl+, cannot be typed as written (PRB-84.1). Every free Ctrl+letter was weighed against the menus and `docs/requirements/`: Ctrl+P, Ctrl+Shift+P and Ctrl+Alt+P are taken, and Ctrl+Alt combinations clash with AltGr.
- **Options considered:** (A) Ctrl+Shift+E ("Editor preferences"); (B) Ctrl+Shift+O; (C) keep Ctrl+,.
- **Decision:** A. Ctrl+Shift+E is used by no command or requirement; B was left free as it reads as an Open command next to Ctrl+O. Windows and macOS (Cmd+Shift+E) use the same key. `Key::Comma` is removed as nothing else used it. With DEC-84.6 this answers Q-84.1 with option C (change the SRS keys) for the two punctuation shortcuts the Editor had.
- **Consequences:** every Editor shortcut is now a letter, digit, F-key, Delete or Esc, at the same place on US and Turkish Q. Letter layouts that move letters (Turkish F, AZERTY) still follow US places; not asked for.
- **Docs updated:** this entry, the index, PRB-84.1, Q-84.1 (answered, archived), the handoff, `requirements/changes/84.md` (removes srs.fr.16.18 and adds RC-84.1 with the new key at the end of US-14.7; the pending `changes/201.md` already moved srs.fr.16.18 there, and an id may be changed by only one change file, so that Move line is dropped from 201.md: the result is the same requirement in US-14.7 with the new key).
- **Course documents affected (for humans):** SRS srs.fr.16.18 and any screen or shortcut table that shows Ctrl+,; Işık edits the SRS.
- **Supersedes / Related:** DEC-201.5, DEC-84.6, PRB-84.1, Q-84.1.

### DEC-99.1 — Per-entity component order kept in scenes; needs lists; docs link
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-22.2 PR, binding once a human merges it, DEC-052)
- **Decided by:** Zeynep Ertürk (owner of US-22.2, #99)   **Recorded by:** claude (US-22.2 session)
- **Human's words:** chose "Per entity, saved in scene", "Add the 'needs' list now", "Editor side only" and "components.md on GitHub".
- **Context:** US-22.2 (srs.fr.22.10 to 22.21) needs an order for Move Up and Move Down, the components each component needs (srs.fr.3.34, part of US-3.6, #245) for Remove Component's F-02, and a page for Open Documentation. The ECS had no component order, no needs lists and the project no documentation site.
- **Decision:**
  1. Each entity keeps its own component order (`World::componentOrder`, `setComponentOrder`): registration order until changed, a new component last. Scene files write components in that order and loading keeps it; undo snapshots and entity copies keep it. Queries and systems ignore it.
  2. The needs lists of srs.fr.3.34 are registered now (`needs<>()`, `needsOneOf<>()`); Inventory is left out until it exists. US-3.6 keeps the rest of its story.
  3. The component checkbox sets the component enabled flag, so systems skip it; its physics effect (srs.fr.3.30, 3.31) comes with US-3.6.
  4. Open Documentation opens the component's section of `docs/components.md` on GitHub (`main`); script components open its "Custom components" part.
  5. Copy Component puts the component on the system clipboard as JSON, `{"format": "aegis-component", "type", "fields"}`, the scene file's field format. Foldout states are per-user Editor preferences (`collapsedComponents`).
- **Rationale:** the order is the user's work, so it is saved like the hierarchy order (DEC-89.1); old files load in registration order unchanged. The needs lists are small data that F-02 cannot work without.
- **Consequences:** an entity's component order shows only in the Inspector and the file. When the project gets a documentation site, only `componentDocumentationUrl()` changes.
- **Docs updated:** `design/scene-file-format.md`, `design/ecs-api-design.md` §5, `components.md` §2.
- **Supersedes / Related:** DEC-89.1, DEC-98.1, DEC-201.5.

### DEC-465.1 — US-3.21: a `PhysicsRuntime` owns the physics world of each run; `PhysicsSync` attaches to it and detaches
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-3.21 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-3.21 session), for review by Işık Dönger (owner of US-3.21, #465)   **Recorded by:** claude (US-3.21 session)
- **Human's words:** "Can you start on task US-3.21." (no design choice asked; listed under "Decisions for review").
- **Context:** srs.fr.3.64 to 3.67 need a physics world created at Play and at game start, stepped every tick, and destroyed at Stop before the snapshot is restored. `connectPhysics` (US-3.2) binds one adapter to a `PhysicsSync` for the World's whole life, and a World's systems cannot be removed, so the Editor cannot add new sync systems for each Play.
- **Decision:** `engine::physics_sync::PhysicsRuntime` is connected to the World once (observer, PhysicsSyncIn, PhysicsSyncOut, PhysicsStep) and holds an adapter factory. `start()` makes a new adapter and attaches the `PhysicsSync` to it; `stop()` detaches it (forgetting every body, destroyed entity, queued push and once-per-run Info mark) and destroys the adapter. Without an adapter the two systems, the step and the observer do nothing. `PlayMode` takes an optional `PhysicsRuntime*`; `addGameSystems` and `applyScriptTypes` take one too, so a script reload adds the two systems again. The Aegis player uses the same class.
- **Rationale:** one wiring for the Editor and the built game; no ECS change (no system removal); `connectPhysics` and `PhysicsSync(adapter)` stay as they are for tests and headless code.
- **Consequences:** `PhysicsQueries` still binds one adapter, so a gameplay system that casts rays in Play mode needs one made per run; project scripts get no physics API yet (`ScriptsSdk_OffersNoPhysicsToProjectScripts`), so nothing uses it today.
- **Docs updated:** `design/physics-adapter-design.md` §7.
- **Supersedes / Related:** DEC-041, DEC-85.1, DEC-200.4, DEC-212.1.

### DEC-465.2 — US-3.21: Play mode and built games use the default Physics settings until the Physics tab (US-27.2) adds them to the project
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-3.21 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-3.21 session), for review by Işık Dönger   **Recorded by:** claude (US-3.21 session)
- **Human's words:** the coordinator's brief for US-3.21: leave out work that belongs to a later story such as the US-27.2 Physics tab, and report the overlap.
- **Context:** srs.fr.3.64 creates the physics world "with the project's Physics settings (srs.fr.27.6, 27.8), or their defaults (srs.fr.27.43) when the project has none". No project has Physics settings today: `aegis.project` and `game.json` have no physics section, and the tab that edits them is US-27.2 (Increment 2).
- **Decision:** the Editor and the Aegis player make the Box2D adapter with the default `Box2DPhysicsConfig` (gravity (0, -10) m/s², 4 sub-steps, every layer pair collides). Reading and writing the Physics settings, and carrying them into `game.json`, stay in US-27.2. No requirement wording changes: srs.fr.3.64 already covers a project with no settings.
- **Rationale:** the story is about running physics; the settings' file format and editing belong to the story that builds the tab.
- **Consequences:** US-27.2 passes the project's settings into the two adapter factories (`editor/src/main.cpp`, `player/src/main.cpp`).
- **Docs updated:** `design/physics-adapter-design.md` §7.
- **Supersedes / Related:** DEC-56.1, DEC-465.1.
### DEC-100.1 — Asset kinds, colour fields, project sprites, Edit Collider
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-22.3 PR, binding once a human merges it, DEC-052)
- **Decided by:** Zeynep Ertürk (owner of US-22.3, #100)   **Recorded by:** claude (US-22.3 session)
- **Human's words:** chose "Picker + ✕ now, drag ready" for asset fields and "Leave lists for later" for list fields.
- **Context:** US-22.3 (srs.fr.22.22 to 22.33) edits fields in the Inspector. An AssetRef field did not say what kind of asset it holds, the tint had no colour type, no asset database or Project panel exists (EP-23, #102), and the ECS has no list fields (Inventory does not exist).
- **Decision:**
  1. `FieldInfo` gets `assetKind` (`Any`, `Sprite`, `InputMap`, `Item`) and `rgbaColor`, set with `ComponentBuilder::assetKind()` and `rgbaColor()` after the field. The engine's sprite fields are `Sprite`, `inputMap` is `InputMap`, the item fields are `Item`, and Sprite's tint is a colour.
  2. Until EP-23, `editor::ProjectAssetCatalog` lists the image files under the project's `Assets/` as Sprite assets, named by their path from the project root with forward slashes (the AssetId is that name's hash, like scenes). The Editor also registers them with the Scene and Game views' sprite map, so a picked sprite is drawn. Input Maps and Items have no assets yet.
  3. An asset field accepts an ImGui drop of type `AEGIS_ASSET` carrying `editor::AssetDrop` {id, kind}; EP-23's Project panel sends it. A drop of another kind is refused with a message.
  4. List fields and their + and − buttons (srs.fr.22.31) wait for the ECS's list fields and the Inventory story.
  5. The allowed ranges of srs.fr.22.56 and the body-type rule of srs.fr.22.29 live in `editor/field_editing.cpp`; a refused value changes no entity. Each typed change, label drag, picker choice and collider handle drag is one undo step, named after the field ("Change Friction of Crate").
  6. Edit Collider shows handles for a box's edges (the opposite edge stays), a circle's radius and every collider's centre (its offset). Polygon vertex handles come with srs.fr.22.57.
- **Rationale:** items 2 to 4 are the owner's choices; the kinds and the colour mark are data the Inspector cannot work without, kept on the field so the scene format does not change.
- **Consequences:** an image added while the Editor runs is listed and drawn once a picker reads the folder again. EP-23 replaces the catalog and sends the drop.
- **Docs updated:** `components.md` §2, `design/ecs-api-design.md` §5.
- **Supersedes / Related:** DEC-58.1, DEC-98.1, DEC-99.1.

### DEC-101.1 — US-22.5: Add Component picker and Component menu share one catalog; Custom category; several entities
- **Date:** 2026-12-13
- **Status:** Accepted (decided in the conversation; carried by the US-22.5 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-22.5 session), for review by Işık Dönger (owner of US-22.5, #101)   **Recorded by:** claude (US-22.5 session)
- **Human's words:** "Can you start working on US-22.5 on top of stack #468." (no design choice asked; listed under "Decisions for review").
- **Context:** srs.fr.22.47 to 22.55 name the picker's behaviour and the menu's categories, but not what happens to components the engine does not have yet (Audio Source, Inventory), to project-script component types (US-2.7), to the runtime-only InputState type, or to several selected entities in the picker.
- **Decision:**
  1. `editor/component_picker.{hpp,cpp}` holds one window-free layout of srs.fr.22.53; the Component menu (D-05) and the picker (F-03) both use it. The menu's old "Tag" item is gone (tag is an entity property).
  2. Audio Source and Inventory are listed in both, disabled, until their stories register the types (srs.fr.14.5); the picker's right pane says they come later.
  3. The picker adds a last category, Custom, with every other registered, non-built-in type (project-script components), when there is one. InputState, which the engine keeps on its own runtime entity, is never listed.
  4. For several entities a picker row is disabled only when every entity already has the component. Choosing it, from the picker or the menu, adds it to each entity that lacks it as one undo step ("Add Box Collider to 3 Entities") and writes one Console warning per entity that had it (srs.fr.22.54). Like other Inspector edits it applies at once in Play mode (srs.fr.17.18).
  5. The added component goes last in the entity's component order, so its foldout is at the bottom (srs.fr.22.51); the foldout is opened and scrolled into view.
- **Rationale:** one list keeps the menu and the picker in step; listing not-yet-built components shows the planned set without letting a user add a type that does not exist.
- **Consequences:** the Audio and Inventory stories only need to register their types; the menu and the picker pick them up.
- **Docs updated:** none (editor behaviour; no requirement wording changes).
- **Supersedes / Related:** DEC-99.1, DEC-100.1, DEC-197.2.

### DEC-120.1 — US-33.4: consent works on one assembled context; denied data is removed from it
- **Date:** 2026-12-14
- **Status:** Accepted (carried by the US-33.4 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude-code/opus-5.5 (US-33.4 session), for review in the US-33.4 PR   **Recorded by:** claude-code/opus-5.5 (US-33.4 session)
- **Human's words:** "implement" with the link to #120 (no design choice asked; listed under "Decisions for review").
- **Context:** srs.fr.33.23 to 33.27 need a dialog that lists exactly what would be sent, and a Deny that still sends the question. DEC-070 refuses a whole question when an attached item is denied, and the dialog stays open over many frames while files and runs can change.
- **Options considered:** (a) assemble once, list from that context, remove denied categories from it and send it; (b) filter the sources and assemble again after the answers. (b) can send data the dialog did not list.
- **Decision:**
  1. (a). `GroundedAssistant::ask()` keeps DEC-070's refusal; the Editor sends through the new `askAssembled()`. A category is denied until the user or the settings allow it, and `ReadOnlyAssistant` still checks it before the request.
  2. Earlier messages that carry a category count as that category's data: they are listed ("2 earlier messages of this chat") and need consent again, also after Allow Once.
  3. A log message, graph node or missing asset that names a source file or "line N" counts as source code. This can ask once too often, never too rarely. It covers the part of srs.fr.33.40 and 33.55 that Deny needs.
  4. The note that an answer may be limited is the first line of the answer, like DEC-070's citation note, so the chat file format does not change and the note is there when the chat is reopened.
  5. The toast appears when a question is blocked because the service is offline and when a question's failure takes it offline, not for failed health checks, which the settings tab and the dot show.
  6. The sizes are the bytes an item adds to the request, as on the context chips.
- **Rationale:** what the user reads in the dialog is the data that is sent; the rules are testable without a window.
- **Consequences:** US-33.6 to US-33.8 (#418 and later) can build request preview and Show what was sent on the same context. srs.fr.33.41 and 33.42 are already met for sending.
- **Docs updated:** `design/ai-privacy-settings.md`, `architecture/ai-assistant-layer.md`, `testing/test-checklists.md`.
- **Supersedes / Related:** DEC-069, DEC-070, DEC-071.

### DEC-484.1 — The Editor's AI Assistant reads the selected entities from the live World (part of srs.fr.33.34, ahead of US-33.6)
- **Date:** 2026-12-21
- **Status:** Accepted (decided in the conversation; carried by the #484 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger   **Recorded by:** claude (advisor demo thread)
- **Human's words:** "What if we dont make it like semantic graph, we just make it be able to read the selection, and explain our semantic graph would solve it being able to offer this in big projects." Then chose "Yes, build selection reading".
- **Context:** the Editor passes `no_project::EmptyGraph` as the assistant's `SemanticGraphQuery`, so a Selection chip carries only "not in the Semantic Graph" and the demo cannot show a project-aware answer. The Semantic Graph is US-10.1/10.3 (Increment 2).
- **Decision:** `editor::SelectionGraph` implements `SemanticGraphQuery::entity()` from the open World: name, source scene, runtime flag and each non-built-in component as one line `Name field=value ...` (enums by name, `(disabled)` for a disabled component). `EntityFacts` gets `components`; the context document writes them as `  component ...` lines, and the diagnosis opens with what the selected entity has instead of the "context does not contain" note. `neighbourhood`, `nodes` and `componentType` stay empty, so Graph chips stay disabled (HND-479.1). The demo service's answers can require (`context`) or exclude (`without`) text in the context and name the entity with `{name}`.
- **Rationale:** srs.fr.33.34 (US-33.6) already says the Selection context carries every component with its field values, so this builds part of it early and needs no SRS change. Still missing for 33.34: tag, layer, parent and children IDs, semantic descriptions, and selected events or bug findings. The Graph context (srs.fr.33.36, EP-10) adds relations and whole-project reach, which the demo explains as the next step.
- **Consequences:** EP-10 replaces `SelectionGraph` with the real graph in `main.cpp` (same `SemanticGraphQuery`). Component lines are not budgeted per field; a component with many fields makes a long line.
- **Docs updated:** `ai-services/README.md`.
- **Supersedes / Related:** HND-479.1, US-10.1, US-10.3, US-33.6.


### DEC-215.1 — US-1.5: the last tick number is optional and comes from one function
- **Date:** 2026-12-22
- **Status:** Accepted (carried by the US-1.5 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-1.5 session), for review by Işık Dönger (owner of US-1.5, #215)   **Recorded by:** claude (US-1.5 session)
- **Human's words:** "Lets work with only straight implementation. [...] I do not want decisions stopping the implementation." (no design choice asked; listed under "Decisions for review").
- **Context:** srs.fr.1.19 and 1.20 separate "ticks executed" from "last tick number" and want "—" when tick 0 did not complete. The code used one `Tick` type for both, and the last tick was computed as count - 1 in several places.
- **Decision:**
  1. `lastTickNumber(ticksExecuted)` in `engine/core/tick.hpp` is the only conversion; it returns `std::optional<Tick>`. `Application::lastCompletedTick()` uses it. `Tick` stays one type; names say which is meant (`tick` for a number, `ticks...` for a count).
  2. `tickNumberText()` writes "—" for no tick. The player's statistics overlay writes "-", because raylib's default font has no em dash.
  3. The sandbox prints `last tick:` after `ticks executed:`. The Editor's Diagnose Last Run gives no tick range for a run without a completed tick.
  4. A failed write of the input recording is logged with the last completed tick, and its message says after how many ticks it failed.
- **Rationale:** an optional makes the compiler ask for the "no tick" case. Two separate types would touch every simulation signature for little gain.
- **Docs updated:** `architecture/engine-layer.md`.
- **Supersedes / Related:** DEC-047, DEC-057.

### DEC-287.1 — US-8.1: the telemetry recorder is an engine module that observes a run and records it in memory
- **Date:** 2026-12-22
- **Status:** Accepted (1 and 2 decided in the conversation; carried by the US-8.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (1, 2 and the status part of 4); claude (US-8.1 session) for the rest, for review by Işık Dönger (owner of US-8.1, #287)   **Recorded by:** claude (US-8.1 session)
- **Human's words:** "question 1-2 both A", "2.option" (option 2: leave "dropped" to US-8.9; US-8.1, 8.4 and 8.8 get built).
- **Context:** `telemetry-and-events.md` put the recorder in `semantic/`, while the ECS design and the repository structure named `engine/telemetry`. Files, format and the connection to runs are other stories (US-8.2, 8.3), and the event limit that drops events is US-2.21.
- **Decision:**
  1. US-8.1 builds the recorder with default settings and tests; records stay in memory. No files, no Play mode or headless connection, no settings tab.
  2. The recorder is `engine/telemetry` (target `engine::telemetry`, links `engine::ecs` only).
  3. It learns about a run through observers: `IEventObserver` on the event bus and `ITickObserver` on `EcsSimulation`, which Play mode and headless runs both use. Without a recorder nothing is measured.
  4. An event record is made at publication and gets the tick of dispatch, just before delivery, also when no system handles it. "Dropped" is US-8.9.
  5. The state is read after every tick into one reused buffer, and kept only for sampled ticks. Only this gives a true last sample (srs.fr.8.6) when the run ends with an error or after edits during a pause. Measured (GCC -O2, 1 000 entities with Position and Velocity): 0.05 ms per tick with N = 1, 0.03 ms with N = 10.
  6. Samples include disabled entities, because srs.fr.8.3 names every entity that has the component.
  7. A recording copies names and event types, so it can be read after its World is gone. Payloads are kept as raw bytes and turned into fields when read.
  8. `worldTransformOf()` moves from rendering to the ECS (`engine/ecs/world_transform.hpp`); rendering code still finds it under its old name.
- **Rationale:** the engine records and the semantic layer interprets (R-1); observers keep the ECS free of telemetry.
- **Docs updated:** `design/telemetry-and-events.md`, `design/ecs-event-bus-design.md`, `architecture/engine-layer.md`, `guidelines/repository-structure.md`, `agents/state/current-status.md`, `testing/test-checklists.md`.
- **Supersedes / Related:** corrects the module named in DEC-042's telemetry document; DEC-043, DEC-50.1.

### DEC-290.1 — US-8.4: event handlers write fields with `ctx.set()`, and the World knows who asks for a change
- **Date:** 2026-12-22
- **Status:** Accepted (1 decided in the conversation; carried by the US-8.4 PR, binding once a human merges it, DEC-052)
- **Decided by:** Işık Dönger (1); claude (US-8.4 session) for the rest, for review by Işık Dönger (owner of US-8.4, #290)   **Recorded by:** claude (US-8.4 session)
- **Human's words:** "3B" (option B: a new "set field" call that records every write exactly; scripts must use it to get exact records).
- **Context:** srs.fr.8.19 wants every field write of an event handler in order, each with its old and new value. Handlers write through references (`ctx.get<T>(e).field = x`), which the ECS cannot see. srs.fr.8.18 wants the system that asked for each creation, destruction and enabled-state change, which World observers were not told.
- **Options considered:** (a) compare components before and after each handler: one record per changed field, but several writes to one field become one and equal writes disappear; (b) a call that writes one field and reports it.
- **Decision:**
  1. (b): `SystemContext::set(entity, &Component::field, value)`. It is in the scripts SDK. A write through a reference still works and is not recorded; nothing warns about it.
  2. Only `set()` calls made while a handler runs are recorded, and a write of an equal value too. `setComponentEnabled()` and commands are not field writes.
  3. The subscription index and the write index count from 0. The write index counts the writes of one phase's dispatch, over all its events.
  4. `World::requester()` names who asks: the scheduler and command playback set the system, other Engine code names itself with `RequesterScope`, and the default is "Engine". The initial state is asked for by "Scene loading".
  5. `IWorldObserver::onEntityCreated()` is new. The recorder makes the creation record when the entity is complete: at the end of the phase, or just before the entity is destroyed.
  6. A change between two ticks belongs to the later tick, because the earlier tick's sample does not have it.
  7. This story adds the record numbering of srs.fr.8.27 that its records need, and the name, source scene and runtime flag of srs.fr.8.20. The rest of US-8.5 stays there.
- **Rationale:** the user chose exact records over a smaller API; telling observers through the World keeps their other calls unchanged.
- **Consequences:** gameplay handlers of later stories (Collect, Unlock, Objective) use `set()`. US-8.3 connects the recorder to Play mode, where Inspector edits must not be recorded (srs.fr.8.23): an enabled-state change by the Inspector is recorded as asked for by "Engine" until then.
- **Docs updated:** `design/telemetry-and-events.md`, `design/ecs-api-design.md` §9 and §10, `design/ecs-event-bus-design.md`, `design/project-scripts.md`, `testing/test-checklists.md`, `agents/state/current-status.md`.
- **Supersedes / Related:** DEC-287.1, DEC-46.4, DEC-50.1.
- **Amendments:** 2026-12-29 — item 1's allowance of unrecorded reference writes inside event handlers is superseded by DEC-569.1 (`EventContext` enforces `const` reads and `ctx.set()` writes at compile time).

### DEC-294.1 — US-8.8: a tick boundary is "Start" or a completed tick, and every record of a tick has one order
- **Date:** 2026-12-22
- **Status:** Accepted (carried by the US-8.8 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-8.8 session), for review by Işık Dönger (owner of US-8.8, #294)   **Recorded by:** claude (US-8.8 session)
- **Human's words:** "Lets work with only straight implementation. [...] I do not want decisions stopping the implementation." (no design choice asked; listed under "Decisions for review").
- **Context:** srs.fr.8.26 and 8.27 give one meaning to "the state at a tick" and one order to the records of a tick.
- **Decision:**
  1. `TickBoundary` is an optional tick, and no tick is the initial state "Start". So the type cannot confuse Start with tick 0.
  2. The record number runs over the whole recording instead of starting again in every tick. It keeps the order within a tick that srs.fr.8.27 asks for, and also orders records of different ticks.
  3. A tick's sample gets its number when the tick ends, also when the tick is not sampled. The last tick's sample, which is added at the end of the run, so stays before later records. Numbers can therefore be missing.
  4. `recordsOf(boundary)` gives one tick's records in order. Rebuilding the whole state at a boundary from them is left to replay (US-30.3), which has its own rules for sparse samples (srs.fr.30.13).
- **Rationale:** readers get one function and one order, and cannot mix up Start and tick 0.
- **Docs updated:** `design/telemetry-and-events.md`, `testing/test-checklists.md`, `agents/state/current-status.md`.
- **Supersedes / Related:** DEC-215.1, DEC-287.1, DEC-290.1.

### DEC-316.1 — US-9.18: the agent sends named transitions, and the observation is read when the next tick asks for input
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.18 PR, binding once a human merges it, DEC-052)
- **Decided by:** claude (US-9.18 session), for review by the reviewer of the US-9.18 PR; Arda Sarıtaş, owner of the contract (srs.nfr.4.11), told the agent to start after it proposed the new message   **Recorded by:** claude-code/opus-5.6/us-9.18
- **Human's words:** "Start #316".
- **Context:** `Exchange` carried an opaque payload and one action number, which nothing read. srs.fr.9.51 needs the observation of srs.fr.9.41 and input that follows the keyboard's rules. API design §16 let a system fill the observation, but a system runs before its phase's dispatch and playback, and srs.fr.9.51 wants the state after them.
- **Decision:**
  1. `Action` holds ordered (action name, down) transitions, like the keyboard queue and input recordings. Names, not numbers, because the project's Input Map will rename actions (srs.fr.5.22) and srs.fr.9.52 refuses a name the map lacks.
  2. `Observation` holds typed messages. The old fields 3 (`payload`, `action_id`) are reserved. The package stays `v1`: `Exchange` had no user.
  3. `BridgedAgent` reads the World when the game loop asks for a tick's input, before phase 1. In a headless run nothing changes between two ticks, so this is the state srs.fr.9.51 names, and it needs no second tick observer beside telemetry's.
  4. `AgentObservationSystem` only declares what is read. The host adds it to runs that an agent plays.
  5. The observation lists every event published in the last tick, the Engine's `Collision` too. srs.fr.9.41 says "gameplay events", which srs.fr.6.9 uses for a game's own types, but a player sees a bump as well, and the agent needs it to notice one.
  6. A collider of an unlocked entity is reported as a sensor (srs.fr.12.8), although PhysicsSyncIn does not make it one yet (US-12.3).
  7. A failed exchange, an answer to another observation or an unknown action throws `RunError`, so the tick does not run. The rest of srs.fr.9.52 is US-9.19.
  8. The code is a new module, `engine/playtest`, because `engine/bridge` is also linked by the Assistant and must not depend on the ECS.
- **Consequences:** two parts of srs.fr.9.41 have no engine type yet: the player's Inventory (US-12.2) and the map bounds (srs.fr.9.19). US-9.10 adds them as new fields.
- **Docs updated:** `design/ecs-api-design.md` §14, §16, §17, `design/ecs-design.md` §3, `guidelines/repository-structure.md`, `testing/test-checklists.md`, `agents/state/current-status.md`, `ai-services/README.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-038, DEC-61.1 item 2, D-25.

### DEC-317.1 — US-9.19: Stop cancels a pending exchange through the run's input source
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.19 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş chose the scope in the conversation; claude (US-9.19 session) the rest, for review by the reviewer of the US-9.19 PR   **Recorded by:** claude-code/opus-5.6/us-9.19
- **Human's words:** picked "Build #317 with a small engine Stop" (the stop request and the Stopped outcome of US-7.2 are built here; the report waits for #275).
- **Context:** srs.fr.9.52 wants Stop to cancel a pending exchange, but the game loop had no stop request (srs.fr.7.10, US-7.2, not started). US-9.18 already ended a run with Error on a failed exchange.
- **Decision:**
  1. `Application::requestStop()` works on headless runs only and from any thread, because a headless run keeps its own thread busy. Stopped is a normal end: exit code 0 and a complete input recording (srs.fr.5.18).
  2. A tick whose input was still awaited when Stop came has not started, so it does not run, also when the answer arrives just before the cancellation.
  3. The game loop knows no bridge: it calls `IInputSource::cancelWait()`, and `BridgedAgent` passes that on. The cancellation holds for the rest of the run, so a Stop just before an exchange starts is not lost.
  4. `AgentBridge::exchange()` takes an `ExchangeCancellation`. It is our own small class, because `std::stop_token` is not available in every standard library we build with.
  5. Only the Engine's own cancellation is a Stop. A call the agent cancels, or one that fails by itself while Stop is asked, is an Error, which comes first in srs.fr.7.16.
- **Consequences:** US-7.2 (#275) keeps the other stop conditions, the secondary reasons and the test report; its report then also covers runs an agent failure ended.
- **Docs updated:** `architecture/engine-layer.md`, `design/ecs-api-design.md` §16, `testing/test-checklists.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-316.1, DEC-057, DEC-042.

### DEC-308.1 — US-9.10: Inventory and Map Bounds, only as far as the agent observes them
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.10 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş chose the scope in the conversation; claude (US-9.10 session) the rest, for review by the reviewer of the US-9.10 PR   **Recorded by:** claude-code/opus-5.6/us-9.10
- **Human's words:** "thats ok you can implement some little parts of dffernt PRs", then "Go ahead" to building US-9.10 with only the Inventory component of US-12.2 (#74) and the scenes' Map Bounds of #226.
- **Context:** srs.fr.9.41 lets the agent see the player's Inventory and the map bounds. The Engine had neither (DEC-316.1).
- **Decision:**
  1. Inventory is the component `design/ecs-design.md` §2 already describes: `items`, a `FixedArray` of at most 8 asset IDs. A `FixedArray` field holds asset IDs only until a component needs another element.
  2. Player Input now needs Inventory (srs.fr.3.34), and Entity ▸ Demo ▸ Player gets one. A player in an older scene file lacks it: the Editor shows that as a problem of the entity, and the scene still loads and runs.
  3. A scene file has an optional `mapBounds`. The format version stays 1. An invalid rectangle is ignored with a warning instead of refusing the scene. The Editor keeps the bounds on every save, but cannot edit them before US-36.11.
  4. `findMapBounds()` works out the bounds of a run once and says whether they are inferred (srs.fr.9.19). A disabled Obstacle entity does not count, like its colliders in the physics. The host passes the rectangles to `BridgedAgent`.
  5. The agent gets a disabled Inventory with its flag and its items; treating it as empty (srs.fr.9.45) is the agent's rule, like the other inactive roles.
  6. The AgentBridge messages only gain fields, so the protocol package stays `v1`.
- **Consequences:** #74 still owns collecting items and unlocking; the + and − buttons (srs.fr.22.31) stay open. #226 still owns its other requirements. The bug check for leaving the map (srs.fr.9.7, 9.20) and the report lines of srs.fr.9.19 and 9.21 can use `findMapBounds()`.
- **Docs updated:** `components.md`, `design/ecs-design.md`, `design/ecs-api-design.md` §11 and §16, `design/scene-file-format.md`, `testing/test-checklists.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-316.1, DEC-47.2, DEC-49.1, DEC-96.1.

### DEC-299.1 — US-9.1: the Playtest Agent is C++ in the Engine's process; objective-seeking knows Objectives only
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.1 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş chose to build a small first version; claude (US-9.1 session) its content, for review by the reviewer of the US-9.1 PR   **Recorded by:** claude-code/opus-5.6/us-9.1
- **Human's words:** "yes, implement", to the offer of the smallest version of US-9.1 that borrows small parts of the stories it needs; before it, "thats ok you can implement some little parts of dffernt PRs".
- **Context:** US-9.1 asks for an agent with two strategies (srs.fr.9.2), whose rules are in other stories: US-9.3 (#301), US-9.5 to 9.8 and 9.16 to 9.18. The gameplay rules (US-12.2, #74), the run report and Stop on objective (US-7.2, #275) do not exist yet.
- **Decision:**
  1. The agent is `PlaytestAgent` in `engine/playtest`, asked through `InProcessAgentBridge`. It decides from the `Observation` alone, so the same rules could move behind the gRPC bridge.
  2. Random exploration is complete (srs.fr.9.12). Objective-seeking plans on the grid of srs.fr.9.26 to 9.29 and 9.35 and targets Objectives only (item 1 of srs.fr.9.15). Collectibles and Unlockables become targets with #301, once #74 gives them their rules; until then a locked door only blocks.
  3. An Objective counts as reached when a Begin collision between it and the player is observed, the condition of srs.fr.12.5. `ObjectiveReachedEvent` replaces that with #74. The run goes on to its maximum ticks, because Stop on objective belongs to #275.
  4. The agent's generator is seeded with 2^32 + the run's seed (srs.fr.7.22).
  5. Equally short paths are chosen by a breadth-first search from the target that looks up, down, left, right. On the way to the next cell the player first gets in line with that cell's centre, so it does not catch on a wall's corner. Boxes that overlap by less than 0.1 mm only touch, because positions are 32-bit floats.
  6. A grid of more than 1 000 000 cells is refused at the start of the run with its own message; the requirements set no limit.
  7. `aegis_playtest` in `sandbox/` plays a scene file from the command line without a window, with standard components and no project scripts. It is for developers and CI until the Editor starts sessions.
- **Consequences:** a player that is pushed or that slides (a dynamic crate, velocity set by a script) can leave the path; the agent then plans again, and the rule of srs.fr.9.16 drops a target it gets no closer to. In a scene without map bounds, srs.fr.9.26 leaves the player's own place out of the planning area: a player that starts outside the box around the other colliders has no cell and explores at random until it walks in. For the requirements' owners to judge. Start checks run at tick 0 only; the dialog's checks (srs.fr.9.30) can call `agentStartProblem()`. Open: bug checks (srs.fr.9.4 to 9.8), session report and its outcome (srs.fr.9.39), closest approach, input recording of the runs.
- **Docs updated:** `design/ecs-api-design.md` §16, `guidelines/repository-structure.md`, `testing/test-checklists.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-316.1, DEC-308.1, DEC-317.1, ADR-002.

### DEC-301.1 — US-9.3: the agent fetches keys and opens doors; the demo's mechanics are a project script
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.3 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş chose the scope in the conversation; claude (US-9.3 session) the rest, for review by the reviewer of the US-9.3 PR   **Recorded by:** claude-code/opus-5.6/us-9.3
- **Human's words:** "you can implement whats needed in 301 too"
- **Context:** items 2 and 3 of srs.fr.9.15 need a game whose player collects items and unlocks entities. Those rules are US-12.2 and 12.3 (srs.fr.12.2 to 12.7), which EP-12 gives to the demo game's own systems, not to the Engine. The demo game is not chosen (Q-016).
- **Decision:**
  1. The mechanics are project scripts in `tests/scripting/key-and-door-project/`: the systems Collect, Objective and Unlock and the events ItemCollected, Unlocked, UnlockFailed and ObjectiveReached, as `design/ecs-design.md` §3 and §4 describe them. The Editor and the player do not contain them. This is a test fixture, not the demo game or its spec; the demo game may start from this file.
  2. The Engine gets srs.fr.12.8: `PhysicsSyncIn` makes every collider of an unlocked entity a sensor. Without it no door ever opens.
  3. The agent reads the game's events by name. An Objective counts as reached only with ObjectiveReached (srs.fr.9.38), which replaces the collision rule of DEC-299.1. In a game without that event the agent reaches nothing and gives an Objective up after 120 ticks.
  4. While it follows a path, the agent presses Interact only for its target. Once the target is in range it stands still.
  5. ItemCollected, Unlocked and UnlockFailed also end a random exploration early, because srs.fr.9.24 asks for a new choice then.
  6. The requirements do not say what happens at a full Inventory: the item stays where it is, enabled, and no event is published. A disabled Inventory counts as empty for the unlock rule too.
  7. `aegis_playtest --scripts LIBRARY` plays a scene with a project's scripts library.
- **Consequences:** srs.fr.9.12 to 9.17 are built. #74 stays open for its assignee: the rules exist as a script, but not in a demo game. The debug flags (US-12.5) can change this script.
- **Docs updated:** `components.md`, `design/ecs-design.md` §2 and §3, `design/ecs-api-design.md` §16, `testing/test-checklists.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** items 2 and 3 of DEC-299.1; DEC-197.2, DEC-200.7, DEC-316.1.

### DEC-275.1 — US-7.2: end conditions, run numbers and the test report in `engine/headless`
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-7.2 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş approved the work in the conversation; claude (US-7.2 session) the design, for review by the reviewer of the US-7.2 PR   **Recorded by:** claude-code/opus-5.6/us-7.2
- **Human's words:** "go ahead implement"
- **Context:** an agent's run could end only at its maximum number of ticks, and left no report. The session (US-9.x) and Stop on objective (srs.fr.9.42) need US-7.2, which is assigned to Işık Dönger; no branch or open PR existed for it.
- **Decision:**
  1. A new module `engine/headless` runs one World to its end: `HeadlessRun`. `Application` knows only that a tick met an end condition (`ApplicationConfig::afterHeadlessTick`) and sorts the outcomes (srs.fr.7.16).
  2. Stop on objective recognises the event by its name, `ObjectiveReached`, as the agent does (DEC-301.1).
  3. Stop on failure reacts to an error logged through the run's `RunLog`. The host also gives that log to the World and the physics.
  4. The counter is `Runs/run-counter.txt`. A missing counter goes on after the highest run file; a damaged one stops the run from starting, because a guess could reuse a number. One process at a time takes numbers.
  5. The report is `Runs/run-<n>.json`, version 1, described in `design/run-report-format.md`. `checkedBugClasses` is empty until US-9.2, so that an empty list of bugs does not read as "no bugs".
  6. A run that cannot get a number does not start. If its input recording cannot be written, the run still plays and logs an error (srs.fr.5.21).
  7. `PlaytestSession` replaces `runPlaytestSession()`: its outcome is Completed, Stopped or Error, and an interrupted run is listed but not counted as completed (srs.fr.9.39). Its runs have Stop on objective on and Stop on failure off (srs.fr.9.42).
- **Consequences:** open in US-7.2: detected bugs in the report and as a failure (US-9.2), the Editor's display of the progress (srs.fr.7.13), run numbers for Play mode sessions, telemetry in headless runs.
- **Docs updated:** `design/run-report-format.md` (new), `design/ecs-api-design.md` §16, `guidelines/repository-structure.md`, `testing/headless-testing.md`, `testing/test-checklists.md`, `docs/README.md`, `agents/state/current-status.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-299.1, DEC-301.1, DEC-317.1, DEC-61.1.

### DEC-304.1 — US-9.6, 9.7, 9.9, 9.13, 9.15 to 9.17: the agent's remaining rules and what reports state
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the PR for #304, #313, #314 and #315, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş chose the scope in the conversation; claude the rest, for review by the reviewer of that PR   **Recorded by:** claude-code/opus-5.6/us-9.6
- **Human's words:** "can you build these", about #304, #305, #307, #311, #313, #314 and #315
- **Context:** most of these stories were built with US-9.1, 9.3 and 7.2. A comparison with their text found two wrong rules and three missing statements.
- **Decision:**
  1. The run report gets `notes`, sentences for a human: the agent's collision model (srs.fr.9.48), a planning area inferred from the colliders (srs.fr.9.26) and map bounds inferred from Obstacles (srs.fr.9.19). The format stays version 1.
  2. The agent plans again as soon as any cell on the rest of its path is blocked, not only the next one (srs.fr.9.49).
  3. An Objective or Collectible that is also a locked Unlockable blocks its cells while it is locked (srs.fr.9.37). Such a target is reached only by its own event, so the agent does not stop in front of it to interact (srs.fr.9.38).
  4. `sessionStartProblem()` checks a saved scene before a session starts (srs.fr.9.30). `aegis_playtest` uses it, so a refused scene takes no run number. The dialogs of US-29.1 and US-31.2 can call it.
  5. `sessionIncompleteText()` gives the sentence of srs.fr.9.40. No requirement names a file for a session's report, so none is written.
- **Consequences:** open: the dialogs' use of the check (#305), findings in the session report (#307) and the bug checks' use of active roles (#311). They wait for US-29.1, US-31.2, US-9.2 and US-9.12.
- **Docs updated:** `design/run-report-format.md`, `design/ecs-api-design.md` §16, `testing/test-checklists.md`; `agents/state/current-status.md` got shorter for the boot budget.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** DEC-299.1, DEC-301.1, DEC-275.1.

### DEC-302.1 — US-9.4: the missing collider and out of bounds checks live in `engine/headless`
- **Date:** 2026-12-24
- **Status:** Accepted (carried by the US-9.4 PR, binding once a human merges it, DEC-052)
- **Decided by:** Arda Sarıtaş asked for the rest of the work while away; claude (US-9.4 session) the scope and the design, for review by the reviewer of the US-9.4 PR   **Recorded by:** claude-code/opus-5.6/us-9.4
- **Human's words:** "can you finish the rest while I'm away in cloud ?"
- **Context:** the rules of US-9.4 say when an entity needs a collider and when the player is out of bounds. They mean nothing without the detection of US-9.2 (srs.fr.9.4, 9.7, 9.8), which is assigned to elifnur-ozcelik and has no branch.
- **Decision:**
  1. `BugDetector` holds the rules and the smallest detection they need: two of the four bug classes. Unlock without item, objective not reached, grouping, identities and expected findings stay with US-9.2, 9.12 and 9.14.
  2. It checks the state before the first tick and after every tick, instead of following each change. A state that a tick creates and repairs again is not a bug.
  3. An entity needs a collider by srs.fr.9.18 exactly: Player Input alone does not make it need one.
  4. A new bug is a failure for Stop on failure (srs.fr.7.9). Agent sessions have that off (srs.fr.9.42), so they go on and report it.
  5. Without map bounds the out-of-bounds class is left out of `checkedBugClasses`, and a note gives the reason (srs.fr.9.21).
  6. Sessions check both classes unless their config says otherwise (srs.fr.9.9).
- **Consequences:** #300 can add its two classes to `BugClass` and take over from here. #291, #312, #397 and #407 to #412 stay blocked by stories that are not built.
- **Docs updated:** `design/run-report-format.md`, `testing/headless-testing.md`, `testing/test-checklists.md`; `agents/state/current-status.md` got shorter for the boot budget.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** item 5 of DEC-275.1; DEC-304.1, DEC-308.1.

### DEC-569.1 — Event handlers take `EventContext&` so component field writes go through `ctx.set()` at compile time
- **Date:** 2026-12-29
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-29   **Recorded by:** antigravity/gemini/569
- **Human's words:** "Okey then lets go with this approach." (choosing separate `EventContext` over keeping mutable `ctx.get<T>()` open in event handlers during PR #488 review).
- **Context:** Under DEC-290.1, event handlers received `SystemContext&` and could still write fields through mutable `ctx.get<T>()`, `tryGet<T>()`, `single<T>()`, `each<T>()`, or `query<T>()` references; those writes worked in gameplay but were silently omitted from telemetry (`srs.fr.8.19`) and Semantic Graph `triggered` edges (`srs.fr.10.4`). Two existing test/script handlers (`tests/scripting/events.cpp`, `tests/unit/telemetry/tick_boundary_test.cpp`) already exhibited this silent omission.
- **Options considered:**
  1. Runtime `RunError` check in `SystemContext` when `!std::is_const_v<T>` and `world_.handler_ != nullptr` — small diff, preserves `SystemContext&` handler signature, but fails only at runtime.
  2. Separate `EventContext` wrapping `SystemContext&` — compile-time enforcement, one-way conversion from `SystemContext&` so shared read/`set()` helpers work in both `update()` and handlers, zero runtime cost.
  3. Keep doc-only convention (DEC-290.1) — silent telemetry gaps remain possible.
- **Decision:** Event handlers take `EventContext&` instead of `SystemContext&`. `EventContext` wraps the subscribing system's `SystemContext&` (preserving all D-11 access checks and the shared phase `CommandBuffer`), constrains `each`, `query`, `eachFiltered`, `single`, `get`, and `tryGet` to `const T` at compile time, omits `writeUntracked` and `tickInput`, and exposes `set()` as the sole component field mutation path. `EventContext` is implicitly constructible from `SystemContext&` (one-way) so shared read/`set()` helpers work from both `update()` and handlers.
- **Rationale:** Turning an accidental mutable reference write in a handler into a compile error eliminates silent `srs.fr.8.19` / `srs.fr.10.4` telemetry loss while keeping `update()` hot-path ergonomics untouched.
- **Consequences:** All event handler signatures in engine systems, tests, and project scripts use `EventContext&`; `SystemContext` keeps mutable reference access for `update()`.
- **Docs updated:** `design/ecs-api-design.md` §5 and §10, `design/ecs-event-bus-design.md` E-1/§4/§5, `design/project-scripts.md` §8, `design/telemetry-and-events.md` §2/§5.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** amends DEC-50.1 (`E-1` handler context type) and DEC-290.1 item 1; srs.fr.8.19, srs.fr.10.4.

### DEC-569.2 — The agent boot budget is 100 KB
- **Date:** 2026-12-29
- **Status:** Accepted
- **Decided by:** Işık Dönger, 2026-12-29   **Recorded by:** antigravity/gemini/569
- **Human's words:** "Raise the budget to 100KB."
- **Context:** DEC-166.1 set the agent boot budget (`tools/check_boot.py`) at 60 KB (61,440 bytes). By the top of the open implementation stack (`#551`), the boot files reached 61,430 bytes (10 bytes remaining), blocking any further decision index rows.
- **Options considered:**
  1. Raise the boot budget in `tools/check_boot.py` to 100 KB (102,400 bytes).
  2. Tighten or archive older decision index rows to stay under 60 KB.
- **Decision:** `tools/check_boot.py` keeps the boot files other than the handoff log under 100 KB (102,400 bytes) instead of 60 KB. The rest of DEC-152.1 stays.
- **Rationale:** Gives ample headroom for the remaining project decisions without repeatedly halting PRs on boot-budget checks.
- **Consequences:** ~40 KB of headroom for future decision rows and boot docs.
- **Docs updated:** `tools/check_boot.py`, `docs/agents/README.md`.
- **Course documents affected (for humans):** none known.
- **Supersedes / Related:** supersedes DEC-166.1; amends DEC-152.1 item 6.

