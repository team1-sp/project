# Decision Index

**Agents read this file at boot instead of the decision log** (DEC-152.1). Each row is one line: the decision in at most 120 characters. Open the full entry in [decision-log.md](decision-log.md) by its id only when you need its reasons, scope or wording (tracing back).

Rules (checked by `tools/check_ids.py`):
- Every `### DEC-…` entry in the decision log has exactly one row here, and every row an entry.
- The Decision column is one line of at most 120 characters. The full text belongs in the entry.
- A new decision adds its row at the bottom of **Active**. When a decision is superseded or rejected, its row moves to **Archived** in the same PR, with the new status.

Statuses: `Proposed` (waiting for an answer; binds nobody) · `Accepted` (binding) · `Rejected` · `Superseded by DEC-…`.

## Active

| ID | Decision | Status | Date |
| --- | --- | --- | --- |
| DEC-001 | Three-layer architecture with one-way dependencies | Accepted | 2026-10-12 |
| DEC-002 | ECS is the central data hub; gameplay decisions live in gameplay systems | Accepted | 2026-10-12 |
| DEC-003 | Physics is accessed only through a Physics Adapter | Accepted | 2026-10-12 |
| DEC-004 | Fixed physics timestep 1/60 s and fixed frame order | Accepted | 2026-10-12 |
| DEC-005 | Headless mode is a core requirement | Accepted | 2026-10-12 |
| DEC-007 | Graphics framework is accessed through an abstraction | Accepted | 2026-10-12 |
| DEC-008 | Telemetry is recorded every frame inside the loop | Accepted | 2026-10-12 |
| DEC-009 | Adopt this docs structure and agent protocol | Accepted | 2026-10-12 |
| DEC-010 | MCP is an optional later interoperability layer, not the first integration | Proposed | 2026-10-12 |
| DEC-013 | Programming language is C++ | Accepted | 2026-10-13 |
| DEC-014 | Physics library is Box2D, behind the Physics Adapter | Accepted | 2026-10-13 |
| DEC-015 | Graphics framework is raylib, behind the rendering abstraction | Accepted | 2026-10-13 |
| DEC-016 | Product scope is 2D only; 3D is future work and the architecture keeps it possible | Accepted | 2026-10-13 |
| DEC-017 | Humans decide, agents consult; the decision log is the single truth; course docs are not authoritative | Accepted | 2026-10-13 |
| DEC-018 | ECS is custom-built so components can be LLM-instructive through the semantic layer | Accepted | 2026-10-13 |
| DEC-019 | C++20 (its platform part was decided in DEC-029) | Accepted | 2026-10-13 |
| DEC-020 | Box2D version is v3.1.1 (C API) | Accepted | 2026-10-13 |
| DEC-022 | One repository for code and engineering docs; `team1-sp/docs` holds course deliverables only | Accepted | 2026-10-15 |
| DEC-023 | Build system CMake, test framework GoogleTest | Accepted | 2026-10-15 |
| DEC-024 | Işık Dönger reviews every PR; area owners are second code owners | Accepted | 2026-10-15 |
| DEC-026 | The semantic layer has its own top-level folder, separate from engine and ai-services | Accepted | 2026-10-15 |
| DEC-027 | Trunk-based git workflow; branch protection deferred, rules kept as a team agreement | Accepted | 2026-10-15 |
| DEC-029 | Develop on Windows and macOS (Windows first); engine and tool run on both; games for Windows only | Accepted | 2026-10-15 |
| DEC-030 | Compilers: whatever each platform needs; none pinned now | Accepted | 2026-10-15 |
| DEC-031 | Coding standards, Definition of Done and clang-format 19 accepted | Accepted | 2026-10-23 |
| DEC-032 | Only Işık Dönger and the advisor approve PRs; Işık's own PRs need no approval; `main` ruleset on | Accepted (advisor part superseded by DEC-151.1) | 2026-10-23 |
| DEC-033 | Raylib version is 6.2 | Accepted | 2026-10-24 |
| DEC-034 | The product name is Aegis | Accepted | 2026-10-24 |
| DEC-036 | Meters, y up, 32 px/m; converted only in the renderer | Accepted | 2026-11-01 |
| DEC-037 | The PB-008 spike in `sandbox/` may link Box2D and raylib directly (R-3/R-4 exception, spike only) | Proposed | 2026-11-01 |
| DEC-038 | ADR-002: the C++ to Python bridge is gRPC/protobuf behind AgentBridge | Accepted | 2026-11-04 |
| DEC-039 | `ai-services` uses Python 3.12 with pinned Python project tooling | Accepted | 2026-11-04 |
| DEC-040 | The physics body owns velocity; the ECS Velocity component mirrors it and carries pending writes | Accepted | 2026-11-05 |
| DEC-041 | The ECS and the Physics Adapter meet only in the PhysicsSyncIn and PhysicsSyncOut systems | Accepted | 2026-11-05 |
| DEC-042 | Pre-implementation ECS gaps settled: events, ticks, Phase 1 components, input, time, RNG, ids, errors | Accepted | 2026-11-05 |
| DEC-043 | About 20 % of the whole project is built this semester; the ECS builds its Phase 1 slice | Accepted | 2026-11-05 |
| DEC-044 | Coding standards amended for the ECS design: naming, tags, declarations, errors, RNG | Accepted | 2026-11-05 |
| DEC-045 | No own LLM; users bring their own model provider and key; only free-tier or local use is guaranteed | Accepted | 2026-11-06 |
| DEC-046 | PB-011: window in `rendering-raylib` behind `IWindow`; loop uses `ISimulation` and `IFrameRenderer` | Accepted | 2026-11-10 |
| DEC-047 | PB-012: loop follows srs.fr.1.2 to 1.6, at most 5 ticks per frame, exact integer accumulator | Accepted | 2026-11-10 |
| DEC-048 | The editor hosts `engine::Application` and owns the window; `sandbox` is a dev/CI host | Accepted | 2026-11-11 |
| DEC-049 | PB-025: `IPhysicsAdapter`, bodies by `BodyId` via `findBody(EntityId)` | Accepted | 2026-11-11 |
| DEC-050 | Backlog moves from ClickUp to one GitHub project; branches use the issue number and move the card | Accepted | 2026-11-11 |
| DEC-051 | US-1.1: a frame collects input first via `IWindow::collectInput()`; raylib uses custom frame control | Accepted | 2026-11-12 |
| DEC-052 | A PR's decisions are written `Accepted`, listed for review and bind on merge; `Proposed` only while asked | Accepted | 2026-11-12 |
| DEC-053 | Agents commit after a human approves the change, then push and update the draft PR; humans merge | Accepted | 2026-11-12 |
| DEC-054 | Draft PRs are opened with `tools/open_pr.py`; no workflow creates commits or PRs | Accepted | 2026-11-12 |
| DEC-055 | Branches merge `main` (never rebase) before push; the later branch renumbers collided ids | Accepted | 2026-11-12 |
| DEC-057 | US-1.2: `parseRunOptions()` gives run mode and settings; a `RunError` ends the run with outcome `Error` | Accepted | 2026-11-15 |
| DEC-058 | Agents ask before committing only on a member's computer; in a cloud copy they commit and push freely | Accepted | 2026-11-15 |
| DEC-059 | US-1.3: each tick runs the seven `TickPhase`s via `ISimulation::runPhase()` | Accepted | 2026-11-16 |
| DEC-060 | US-1.4: `Application` pause, resume and step act at the next tick boundary; one tick per step | Accepted | 2026-11-16 |
| DEC-061 | Agents work in a cloud copy by default; on a member's computer only when the work needs it or they ask | Accepted | 2026-11-16 |
| DEC-062 | `Epic close` closes an epic when all sub-issues are closed; with later stories left it gets `increment-done` | Accepted | 2026-11-16 |
| DEC-063 | US-14.1: Editor UI is Dear ImGui (docking) via rlImGui; the window-free menu model lives in `editor_core` | Accepted | 2026-11-16 |
| DEC-064 | US-14.1: Editor look follows the Figma design: embedded fonts, design palette, Font Awesome toolbar icons | Accepted | 2026-11-16 |
| DEC-065 | srs.fr.14.15 reworded: a dragged-out panel floats inside the main window, not as a separate OS window | Accepted | 2026-11-17 |
| DEC-066 | US-14.2: the status bar is built from a window-free `EditorStatus` model in `editor_core` | Accepted | 2026-11-17 |
| DEC-067 | US-11.2: read-only assistant core with AgentBridge streaming, cancellable answers, user-local chats | Accepted | 2026-11-22 |
| DEC-068 | US-24.1: structured logs owned by a window-free Console model; non-mutating projection, injected seams | Accepted | 2026-11-22 |
| DEC-069 | US-33.5: window-free AI settings; AgentBridge health and models | Accepted | 2026-11-22 |
| DEC-070 | US-11.1: grounded answers with evidence seams, typed citations and a citation-checking AgentBridge decorator | Accepted | 2026-11-22 |
| DEC-071 | US-33.2: window-free AI chat state, injectable sender, answers on a worker thread | Accepted | 2026-11-22 |
| DEC-148.1 | Record ids are `<PREFIX>-<GitHub #>.<counter>`; append-only logs merge with `union` | Accepted | 2026-11-22 |
| DEC-149.1 | Task board retired: tasks are GitHub issues, assignee is the claim; `current-status.md` is increment-level | Accepted | 2026-11-22 |
| DEC-151.1 | Işık Dönger is the only code owner and approver; the advisor is no longer a code owner | Accepted | 2026-11-22 |
| DEC-152.1 | One-line decision index; handoffs rotate; problems split by area; closed records archived | Accepted | 2026-11-24 |
| DEC-152.2 | The project owns the requirements (`docs/requirements/`); the docs repo rebuilds deliverables from it | Accepted | 2026-11-24 |
| DEC-152.3 | Requirement ids stay continuous; `tools/renumber_requirements.py` renumbers them and every reference | Accepted | 2026-11-24 |
| DEC-152.4 | Requirement edits made in the docs repo come back as a normal project PR made by `propose_to_project.py` | Accepted | 2026-11-24 |
| DEC-153.1 | Feature PRs write requirement changes to `changes/<n>.md`; one apply PR applies and renumbers | Accepted | 2026-11-24 |
| DEC-46.1 | ADR-001: sparse-set component storage | Accepted | 2026-11-05 |
| DEC-46.2 | D-2 to D-29 are the ECS design | Accepted | 2026-11-05 |
| DEC-46.3 | Hierarchy, enabled flags in US-2.1/2.2 | Accepted | 2026-11-23 |
| DEC-46.4 | US-2.1 ID and command rules | Accepted | 2026-11-23 |
| DEC-47.1 | Built-in components have no enabled flag | Accepted | 2026-11-23 |
| DEC-47.2 | Field kinds UInt8, UInt32, Tag | Accepted | 2026-11-23 |
| DEC-47.3 | Position, Velocity are core components | Accepted | 2026-11-23 |
| DEC-48.1 | US-2.3: groups, order rules, enable/disable | Accepted | 2026-11-24 |
| DEC-158.1 | Merge a PR that has PRs stacked on it with a merge commit; squash the rest | Accepted | 2026-11-24 |
| DEC-160.1 | Requirements say windowed mode, not normal mode | Accepted | 2026-11-24 |
| DEC-53.1 | Bodies start empty; `addShape` per collider; ECS link in physics-sync | Accepted | 2026-11-26 |

### Still open, no entry yet (do not decide silently)

what "LLM-instructive components" means concretely (Q-013, deferred by the human) · license · GitHub access, visibility and branch protection (see Q-014) · reference hardware for the performance targets · telemetry file format (Proposed in design doc, not yet decided). See `agents/state/open-questions.md`.
| DEC-49.1 | US-2.4: JSON .scene files (nlohmann/json) in `engine/scene` | Accepted | 2026-11-30 |
| DEC-50.1 | US-2.8: event bus, reference clearing | Accepted | 2026-11-30 |
| DEC-51.1 | US-2.12: stable IDs on load and copy | Accepted | 2026-11-30 |
| DEC-63.1 | US-6.1: `addGameplay()` | Accepted | 2026-11-30 |
| DEC-61.1 | US-5.1: Input Map, agent input, recordings | Accepted | 2026-11-30 |
| DEC-196.1 | CI builds run one compile per core | Accepted | 2026-12-02 |
| DEC-196.2 | PRs stacked on another PR run only quick CI checks and warn on open blockers until they target main | Accepted | 2026-12-02 |
| DEC-196.3 | Windows CI build uses ccache through the Visual Studio generator (CLToolExe, /Z7) | Accepted | 2026-12-02 |
| DEC-173.1 | CI uses ccache (macOS, Ubuntu, bridge benchmark) and a pip cache; Windows has no compiler cache | Accepted | 2026-12-01 |
| DEC-58.1 | US-4.1: sprite draw list in `engine/rendering`, image lookup seam, Sprite and Unlockable | Accepted | 2026-12-01 |
| DEC-174.1 | Code, docs and the Editor mode switch say windowed mode, not normal mode | Accepted | 2026-12-01 |
| DEC-80.1 | Editor opens a project from --project: aegis.project (ID, name, ID watermark), Assets/, per-user .aegis/user/ | Accepted | 2026-12-01 |
| DEC-80.2 | Editor scenes: one World, Camera entity, new scene unsaved, picker before check, per-user recent list | Accepted | 2026-12-01 |
| DEC-80.3 | nativefiledialog-extended v1.4.1 opens the OS file pickers (editor only) | Accepted | 2026-12-01 |
| DEC-82.1 | Undo steps are before/after snapshots of the loaded scene; New/Open clear, Save As remaps the history | Accepted | 2026-12-01 |
| DEC-85.1 | Play mode is the Editor's simulation: scene snapshot restored on Stop, own tick counter, Run menu commands | Accepted | 2026-12-01 |
| DEC-59.1 | US-4.2: draw through the active camera's view; Camera component; Rendering settings in aegis.project | Accepted | 2026-12-01 |
| DEC-87.1 | US-18.1: window-free Hierarchy model; rows start expanded; t: and id: give flat lists | Accepted | 2026-12-01 |
| DEC-88.1 | US-18.2: multi-entity selection in EntityNavigation; editor-only Scene view camera for double-click | Accepted | 2026-12-01 |
| DEC-96.1 | US-21.1: Entity menu creation via SceneWorkspace, one undo step; Demo component sets; row rename | Accepted | 2026-12-01 |
| DEC-89.1 | US-18.4: saved top-level (root) order; Hierarchy drag and drop, + button, E-01/E-02 menus | Accepted | 2026-12-01 |
| DEC-94.1 | US-20.1: Game view drawn offscreen with window-free controls; keyboard to the game only while captured | Accepted | 2026-12-01 |
| DEC-109.1 | US-28.1: a build is the Aegis player + Data/game.json + scenes; settings in aegis.project and .aegis/user | Accepted | 2026-12-01 |
| DEC-195.1 | `requirements/stories.md`: one row per story with points, milestone and issue | Accepted | 2026-12-02 |
| DEC-195.2 | Stories change through change files; story ids stay continuous | Accepted | 2026-12-02 |
| DEC-195.3 | `sync_stories.py` syncs story and epic issues with the files after merges | Accepted | 2026-12-02 |
| DEC-195.4 | Stories may be added and removed from the docs repo too | Accepted | 2026-12-02 |
| DEC-198.1 | 32 NFRs move to an internal file outside the SRS; they stay binding and checked | Accepted | 2026-12-02 |
| DEC-204.1 | Handoffs log agent time, human hours, tokens per story; review time in approval; one backfill | Accepted | 2026-12-03 |
| DEC-204.2 | Effort line adds a measured total time; human hours optional | Accepted | 2026-12-03 |
| DEC-204.3 | Human = total − agent; 30-min gap cap forward; review time backfilled | Accepted | 2026-12-05 |
| DEC-125.1 | US-15.2: File menu Build Settings... and Build and Run; no build in Play mode | Accepted | 2026-12-01 |
| DEC-197.1 | New story "Fullscreen main window" (title-bar Maximize works, F11), EP-14, Increment 1, 2 SP | Accepted | 2026-12-02 |
| DEC-197.2 | US-2.7 (project-script component and system types) joins Increment 1; demo script moves an entity | Accepted | 2026-12-02 |
| DEC-205.1 | SonarQube Cloud automatic analysis (free plan) as a non-blocking quality report | Accepted | 2026-12-03 |
| DEC-205.2 | check_includes.py fails when engine/ includes an Editor or AI Assistant header (R-1) | Accepted | 2026-12-03 |
| DEC-201.1 | Editor main window resizable (min 960 × 540); F11 uses raylib borderless windowed, maximized state restored | Accepted | 2026-12-08 |
| DEC-201.2 | F11 is an Editor window key: acts in dialogs, text fields and Game view capture; never reaches the game | Accepted | 2026-12-08 |
| DEC-201.3 | UI grows with window height (×1 to ×1.3, 0.05 steps) via FontScaleMain and dynamic fonts; sizes rescaled | Accepted | 2026-12-08 |
| DEC-201.4 | Main window reopens at saved size, position and maximized state, fitted onto a monitor; never fullscreen | Accepted | 2026-12-08 |
| DEC-201.5 | Edit ▸ Preferences: UI scale and auto-scale, per-user editor-settings.json; rest of US-27.7 later | Accepted | 2026-12-08 |
| DEC-201.6 | srs.fr.27.31 (UI scale) moves from US-27.7 into US-14.7, built in PR #207 | Accepted | 2026-12-08 |
| DEC-201.7 | Requirements PR #207 builds in full move to US-14.7 (srs.fr.16.18, 27.29, 27.31, RC-201.1) | Accepted | 2026-12-08 |
| DEC-110.1 | US-28.2: background build via Temp staging, Build dialog, cancel until publish | Accepted | 2026-12-01 |
| DEC-111.1 | US-28.3: aegis-build.json manifest; replace only listed files; else fail | Accepted | 2026-12-01 |
| DEC-112.1 | US-28.4: back up to Temp/Build/Backup; failed copy puts it back; else incomplete | Accepted | 2026-12-01 |
| DEC-91.1 | US-19.1: Hand-tool pan is a model input; the toolbar sets it with US-17.1 | Accepted | 2026-12-09 |
| DEC-91.2 | US-19.1: window-free SceneViewModel, SceneViewRenderer, zoom 10–1000 % ×1.2 per notch, grid thins out | Accepted | 2026-12-09 |
| DEC-98.1 | US-22.1: tags and layers in aegis.project (Player after Obstacle); Inspector header, plain component foldouts | Accepted | 2026-12-09 |
| DEC-211.1 | Earlier `?` handoff Effort lines (HND-201.1, 201.2) filled in from their project threads | Accepted | 2026-12-10 |
| DEC-212.1 | New story US-3.21 Physics in Play mode and built games (3 SP, Increment 1), not merged into US-3.4 | Accepted | 2026-12-09 |
| DEC-214.1 | 240 later stories get issues: 140 Increment 2, 100 Final Product | Accepted | 2026-12-10 |
| DEC-214.2 | Story dependencies in dependencies.md; sync adds blocked-by links, removes none | Accepted | 2026-12-10 |
| DEC-214.3 | Story sync pauses ~1.2 s after each write and retries 403/429 rate limits (Retry-After, reset, backoff) | Accepted | 2026-12-10 |
| DEC-214.4 | US-15.6, 15.7 move to Increment 2; US-18.5, 33.10 to Final Product (no story waits for a later milestone) | Accepted | 2026-12-10 |
| DEC-200.1 | Project scripts: one module library beside the engine; reload = save scene, World::reset, migrate, load | Accepted | 2026-12-09 |
| DEC-200.2 | Scripts build at project open and after each saved Scripts/ file, no new UI; results in the Console | Accepted | 2026-12-09 |
| DEC-200.3 | Scripts build against the Editor's own build tree (developer SDK file); packaged SDK later | Accepted | 2026-12-09 |
| DEC-200.4 | Built games ship aegis_scripts next to the executable, named in game.json; the player loads it | Accepted | 2026-12-09 |
| DEC-200.5 | Entity ▸ Demo and Collectible/Unlockable/Objective stay for now; removal is a later story | Accepted | 2026-12-09 |
| DEC-200.6 | US-2.7 pulls in no later story; US-12.2 untouched | Accepted | 2026-12-09 |
| DEC-200.7 | Sample projects in private repo team1-sp/samples; no samples/ here, CI uses a test copy | Accepted | 2026-12-10 |
| DEC-55.1 | Collision events carry collider pair bits; raycasts via `PhysicsQueries` | Accepted | 2026-12-13 |
| DEC-56.1 | Gameplay pushes bodies via `PhysicsCommands`, applied in PhysicsSyncIn | Accepted | 2026-12-13 |
| DEC-99.1 | Per-entity component order kept in scenes; needs lists; docs link | Accepted | 2026-12-13 |
| DEC-100.1 | Asset kinds, colour fields, project sprites, Edit Collider | Accepted | 2026-12-13 |
| DEC-92.1 | US-19.2: gizmo reads a tool state US-17.1 sets; hidden/locked via a pickable check US-18.3 fills | Accepted | 2026-12-13 |
| DEC-92.2 | US-19.2: gizmo, sprite, then box; one undo step per drag; descendants follow; world snap; no Play edits | Accepted | 2026-12-13 |
| DEC-84.1 | US-17.1: Rect resizes the last selected entity's sprite | Accepted | 2026-12-13 |
| DEC-84.2 | US-17.1: Rect keeps the opposite corner, never mirrors, no snap | Accepted | 2026-12-13 |
| DEC-84.3 | US-17.1: Local axes are the last selected entity's rotation | Accepted | 2026-12-13 |
| DEC-84.4 | US-17.1: Local snap rounds the distance along the axis | Accepted | 2026-12-13 |
| DEC-84.5 | US-17.1: tools need a scene; plain tool keys go to a capturing game | Accepted | 2026-12-13 |
| DEC-84.6 | US-17.1: Grid snap is Ctrl+G | Accepted | 2026-12-13 |
| DEC-84.7 | US-17.1: Rotate ring has a knob handle | Accepted | 2026-12-13 |
| DEC-84.8 | US-17.1: Preferences is Ctrl+Shift+E | Accepted | 2026-12-13 |
| DEC-465.1 | US-3.21: `PhysicsRuntime` owns each run's physics world | Accepted | 2026-12-13 |
| DEC-465.2 | US-3.21: default Physics settings until US-27.2 | Accepted | 2026-12-13 |
| DEC-101.1 | US-22.5: menu and picker share one catalog; Custom category | Accepted | 2026-12-13 |
| DEC-120.1 | US-33.4: consent on one assembled context | Accepted | 2026-12-14 |
| DEC-484.1 | Assistant reads the selection (part of srs.fr.33.34) | Accepted | 2026-12-21 |
| DEC-215.1 | Tick numbers are optional: lastTickNumber() turns a count into the last tick, "—" when none | Accepted | 2026-12-22 |
| DEC-287.1 | Telemetry recorder in `engine/telemetry`, in memory, as an observer of World, bus and phases | Accepted | 2026-12-22 |
| DEC-290.1 | Event handlers write fields with `ctx.set()`; telemetry records those writes and who asked for changes | Accepted | 2026-12-22 |
| DEC-294.1 | Recorded state is at "Start" or after tick N; one record order, sample last | Accepted | 2026-12-22 |
| DEC-316.1 | US-9.18: agent sends named transitions, observed between ticks | Accepted | 2026-12-24 |
| DEC-317.1 | US-9.19: Stop cancels a pending exchange | Accepted | 2026-12-24 |
| DEC-308.1 | US-9.10: Inventory, Map Bounds for the agent | Accepted | 2026-12-24 |
| DEC-299.1 | US-9.1: the Playtest Agent in C++ | Accepted | 2026-12-24 |
| DEC-301.1 | US-9.3: demo mechanics as a script | Accepted | 2026-12-24 |
| DEC-275.1 | US-7.2: run limits and report | Accepted | 2026-12-24 |
| DEC-304.1 | US-9.6 and six more: agent rules | Accepted | 2026-12-24 |
| DEC-302.1 | US-9.4: two bug checks | Accepted | 2026-12-24 |
| DEC-569.1 | Event handlers take `EventContext&` (`const` reads + `set()`) so handler writes cannot bypass telemetry | Accepted | 2026-12-29 |
| DEC-569.2 | Agent boot budget is 100 KB | Accepted | 2026-12-29 |

## Archived

Superseded and rejected decisions. Agents skip this table unless they trace a decision back.

| ID | Decision | Status | Date |
| --- | --- | --- | --- |
| DEC-006 | MVP is 2D; architecture must not block 3D | Superseded by DEC-016 | 2026-10-12 |
| DEC-011 | AI orchestration in Python, engine-facing contract via gRPC/protobuf | Superseded by DEC-038 (protocol) and DEC-039 (Python) | 2026-10-12 |
| DEC-012 | Graphics framework selection is decided by the shader benchmark | Superseded by DEC-015 | 2026-10-12 |
| DEC-021 | Raylib version is v6.0 | Superseded by DEC-033 | 2026-10-13 |
| DEC-025 | AI agents push only after a human approves; humans approve and merge every PR | Superseded by DEC-053 | 2026-10-15 |
| DEC-028 | GitHub issues are created from ClickUp tasks with ClickUp's GitHub integration | Superseded by DEC-050 | 2026-10-15 |
| DEC-035 | PR titles put the PB id in the Conventional Commit scope | Superseded by DEC-050 | 2026-10-24 |
| DEC-166.1 | Agent boot budget is 60 KB | Superseded by DEC-569.2 | 2026-12-01 |
