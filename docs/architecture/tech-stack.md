# Technology Stack

**Status: core stack DECIDED (2026-10-13).** Source of truth: `history/decision-log.md`. Agents MUST NOT change or work around these; if you think one is wrong, raise it with the human (`AGENT-PROTOCOL.md`).

## 1. Decided

| Area | Decision | Entry |
| --- | --- | --- |
| Language | **C++** | DEC-013 |
| Physics library | **Box2D** — only behind the Physics Adapter | DEC-014, DEC-003 |
| Graphics framework | **Raylib** — only behind the rendering abstraction | DEC-015, DEC-007 |
| ECS | **Custom-built** (so components can be LLM-instructive through the semantic layer) | DEC-018 |
| Box2D version | **v3.1.1** (C API with id handles) | DEC-020 |
| Build system / tests | **CMake** (presets, FetchContent pins) / **GoogleTest v1.17.0** | DEC-023 |
| Platforms | **Development on Windows and macOS, Windows priority; games built for Windows only for now; other platforms/builds delayed** | DEC-029 |
| C++ standard | **C++20** | DEC-019 |
| Raylib version | **6.2** (was v6.0; changed before any rendering code existed) | DEC-033 |
| Formatter | **clang-format 19** with the repo's `.clang-format` | DEC-031 |
| AI services | **Python 3.12**, Ruff 0.17.3, pytest 9.2.0, setuptools 84.2.1 | DEC-039 |
| Compilers | **Whatever each platform needs; none pinned now** (exact compiler per OS recorded when the build is set up) | DEC-030 |
| World units | **Meters, y up, 32 pixels per meter; renderer alone converts to screen space** | DEC-036 |
| Engine to AI-service protocol | **gRPC/protobuf** behind the engine's `AgentBridge` interface; production contract in `proto/agent_bridge.proto`, optional `engine::bridge_grpc`; optional pybind11 local-RL path only if profiling justifies it | DEC-038, DEC-067 (ADR-002) |
| Language models | **No own model.** Users supply their own provider account, subscription and API key; only free-tier or local use is guaranteed. Which providers are supported is PB-068 | DEC-045 |
| Editor UI | **Dear ImGui v1.93.0 (docking branch)** with the **rlImGui** raylib backend (commit 5c17e70), the backend only inside `engine/rendering-raylib` | DEC-063 |
| Scene files | **JSON** read and written with **nlohmann/json v3.12.0** (MIT, header-only), only inside `engine/scene` | DEC-49.1 |
| Scope | **2D only.** 3D is future work; keep the seams (adapter, rendering abstraction, ECS) so it stays possible, build nothing 3D | DEC-016 |

## 2. Still open (ask the human; do not decide)

| Area | Candidates / notes | Question |
| --- | --- | --- |
| What "LLM-instructive components" means concretely (metadata schema) | Deferred by the human ("too early") | Q-013 |

## 3. What the decisions mean in practice

- **C++:** entities are IDs, never raw pointers (lifetime safety); RAII for every resource; no allocations in per-frame hot paths. See `guidelines/coding-standards.md`.
- **Box2D v3.1.1:** a C API with id handles (not v2.4 objects/pointers); tutorials for v2.4 do not apply. Fits a 2D engine: static / kinematic / dynamic bodies, box/circle (and polygon) shapes, raycast, joints, restitution/friction, independent of rendering. 2D-only: a future 3D would need another library behind the same adapter, which is why DEC-003 stays.
- **Raylib:** simple window/input/drawing/shader API. It needs a window and an OpenGL context to load textures, shaders and fonts — so **headless mode must never initialise Raylib** and simulation uses asset IDs instead of loaded resources (`testing/headless-testing.md`). Default texture wrap is *repeat*; see PRB-001.
- **Custom ECS:** we own component definitions, so each component can carry structured semantics (what it means, units, who writes it) for the semantic layer and the LLM. See `design/ecs-design.md`.
- **2D only:** no 3D experiments, models, cameras or 3D physics (rule S-6).

## 4. Considered and not chosen (history)

Recorded so nobody re-opens them without a reason (summary from guide §6; full reasoning in the decision entries):

| Area | Not chosen | Why (as far as recorded) |
| --- | --- | --- |
| Language | C# (.NET) | Team chose C++ (DEC-013). Rationale beyond the decision not given |
| Physics | BEPUphysics | 3D-oriented; 2D-only scope (DEC-014, DEC-016) |
| Graphics | OpenGL (raw), SFML, MonoGame | Raylib chosen (DEC-015); benchmark compared OpenGL/Raylib/SFML |

## 5. Selection criteria used (guide §10)

Learning time · setup ease · team knowledge · 2D MVP suitability · physics integration · rendering integration · headless support · telemetry ease · semantic-graph data extraction · 3D potential · documentation quality · team experience. Use the same list for any future choice.

## 6. Principle that holds regardless

The engine is not directly coupled to Box2D or Raylib. The Physics Adapter and the rendering abstraction exist so libraries can be swapped (R-3, R-4).

## 7. Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-10-12 | Created from guide §6 and Initial Plan | claude-code/sonnet-5.5/012r |
| 2026-10-13 | Rewritten after the human decided the stack (DEC-013…016) | claude-code/sonnet-5.5/012r |
| 2026-10-13 | Custom ECS, Box2D v3.1.1 recorded (DEC-018, DEC-020); platforms (DEC-029) and compilers (DEC-030) decided; C++20 and Raylib v6.0 accepted 2026-10-15 (DEC-019, DEC-021) | claude-code/sonnet-5.5/012r |
| 2026-10-15 | CMake + GoogleTest decided (DEC-023) | claude-code (session 0171) |
| 2026-10-16 | Reconciled with GitHub main; platforms and compilers renumbered DEC-029/DEC-030 (collision with DEC-022/023) | claude-code/sonnet-5.5/012r |
| 2026-10-23 | Formatter clang-format 19 (DEC-031) | claude-code (session 0171) |
| 2026-10-24 | Raylib 6.2 (DEC-033); GoogleTest v1.17.0 pinned | claude-code (PB-002 session) |
| 2026-11-01 | World units and renderer conversion accepted (DEC-036) | claude (PB-008 session) |
| 2026-11-04 | Python 3.12 and pinned `ai-services` project tooling (DEC-039) | codex/gpt-5/pb006 |
| 2026-11-04 | PB-065 adds benchmark evidence and provisional ADR-002/DEC-038; protocol remains open | Codex |
| 2026-11-04 | Merged the two AI-protocol rows, removed the world-units row (decided in DEC-036), Python decision cited as DEC-039 after renumbering | claude (PR #23 review) |
| 2026-11-04 | gRPC/protobuf protocol accepted and moved to Decided (DEC-038) | claude (PR #23 review) |
| 2026-11-22 | Recorded the production streaming Answer contract and optional gRPC client (DEC-067) | codex/gpt-5/us112 |
| 2026-11-16 | Editor UI: Dear ImGui with rlImGui (DEC-063, US-14.1) | claude (US-14.1 thread) |
| 2026-11-30 | Scene files: JSON with nlohmann/json v3.12.0 (DEC-49.1, US-2.4) | claude-code (US-2.4) |
