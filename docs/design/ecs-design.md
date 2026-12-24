# ECS Design

Status: **contract and Phase 1 content decided** (DEC-018, DEC-040 … DEC-043, 2026-11-05). The ECS is custom-built in C++20 (DEC-013, DEC-018). This file is the short contract: what the ECS offers, which components, systems and events Phase 1 has, and how they meet the rest of the engine. The detailed API is [ecs-api-design.md](ecs-api-design.md), the event bus [ecs-event-bus-design.md](ecs-event-bus-design.md), the storage choice [../research/ecs-storage-research.md](../research/ecs-storage-research.md). The PB-010 D-decisions in those files are reviewed in PB-010.3 and logged as ADR-001. Requirements: ip.fr.2.1–2.4, srs.fr.2.*, srs.fr.3.*, srs.fr.6.*, srs.fr.22.34–22.45. Layer: Engine.

Words: a **tick** is one fixed simulation step of 1/60 s that runs the seven tick phases (srs.fr.1.12). A **frame** is a render frame only (srs.fr.1.1). Ticks, not frames, number simulation state, events and telemetry (DEC-042).

## 1. Contract (what the ECS must offer)

| Capability | Requirement | Where designed |
| --- | --- | --- |
| Create / destroy entities at runtime; a never-reused 64-bit `EntityId` plus a generation-checked runtime handle | ip.fr.2.1, srs.fr.2.1–2.2, 2.104 | API §4 |
| Add / remove / get / modify components; plain data only (R-8) | ip.fr.2.2 | API §5–6 |
| Systems run once per tick in their tick phase, in a defined, repeatable order | ip.fr.2.3, srs.fr.2.14 | API §8 |
| Queries by component combination, ascending `EntityId` | ip.fr.2.4, rule 6 | API §7 |
| Declared reads, writes, publishes, subscribes, entity creation/destruction, enable changes and random use, checked in every build | ip.fr.10.*, DEC-018 | API §8, §10 |
| Introspection and a `Schema` (types, fields, units, descriptions, systems, derived readBy/writtenBy) written to telemetry | ip.fr.10.*, Q-013 | API §11–12 |
| Deferred structural changes through a `CommandBuffer`, applied at the end of each tick phase | srs.fr.2.117, E-003 | API §9 |
| Typed events pushed to subscribed systems at the end of the publishing phase | srs.fr.2.46–2.47 | Event bus |
| Several independent Worlds per process | ADR-002 | API §5, §16 |

## 2. Phase 1 components (DEC-042, srs.fr.22.34–22.46)

Units follow [../components.md](../components.md) (DEC-036): meters, seconds, kilograms, radians, y up. The Inspector may show degrees; components store radians. Every component has `static constexpr std::string_view typeName` and a registered description per field (API §11). "Phase 1" is the slice built this semester (DEC-043, API §17).

| Component (`typeName`) | Fields | Kind | Written by | Read by |
| --- | --- | --- | --- | --- |
| `NameComponent` (`Name`, built-in) | `name` (`FixedString<64>`) | unmanaged | spawn code | Inspector, telemetry |
| `EntityInfoComponent` (`EntityInfo`, built-in) | `tag` (`TagId`), `layer` (0–31), `sourceScene` (`AssetId`) | unmanaged | spawn code | queries, telemetry |
| `PositionComponent` (`Position`) | `xMeters`, `yMeters`, `rotationRadians`, `scaleX`, `scaleY` | unmanaged, always enabled, write-tracked | spawn code, gameplay (pending write), PhysicsSyncOut (write-back) | PhysicsSyncIn, gameplay, renderer, telemetry |
| `VelocityComponent` (`Velocity`) | `xMetersPerSecond`, `yMetersPerSecond` | unmanaged, always enabled, write-tracked | PlayerMovement (pending write), PhysicsSyncOut (write-back) | PhysicsSyncIn, telemetry |
| `RigidBodyComponent` (`RigidBody`) | `bodyType` (Static, Kinematic, Dynamic), `massKilograms`, `gravityScale`, `linearDamping`, `fixedRotation` | unmanaged | spawn code | PhysicsSyncIn |
| `BoxColliderComponent` (`BoxCollider`) | `widthMeters`, `heightMeters`, `offsetXMeters`, `offsetYMeters`, `friction`, `restitution`, `isSensor` | unmanaged | spawn code | PhysicsSyncIn |
| `CircleColliderComponent` (`CircleCollider`) | `radiusMeters`, `offsetXMeters`, `offsetYMeters`, `friction`, `restitution`, `isSensor` | unmanaged | spawn code | PhysicsSyncIn |
| `PolygonColliderComponent` (`PolygonCollider`) | `vertexCount` (3 to 8), `vertex0` … `vertex7`, `offsetXMeters`, `offsetYMeters`, `friction`, `restitution`, `isSensor` | unmanaged | spawn code | PhysicsSyncIn |
| `SpriteComponent` (`Sprite`) | `sprite` (`AssetId`), `tint` (RGBA `uint32`, red in the highest byte), `orderInLayer`, `flipX`, `flipY`, `lockedStateSprite`, `unlockedStateSprite` (`AssetId`, srs.fr.22.36) | unmanaged | spawn code | renderer |
| `PlayerInputComponent` (`PlayerInput`) | `inputMap` (`AssetId`, empty = project map), `speedMetersPerSecond` | unmanaged | spawn code | PlayerMovement, Collect, Unlock, Objective |
| `InventoryComponent` (`Inventory`) | `items` (`FixedArray<AssetId, 8>`) | unmanaged in Phase 1 | Collect | Unlock, telemetry |
| `CollectibleComponent` (`Collectible`) | `itemId` (`AssetId`) | unmanaged | spawn code | Collect |
| `UnlockableComponent` (`Unlockable`) | `requiredItem` (`AssetId`), `interactionRangeMeters`, `isUnlocked`, `lockedSprite`, `unlockedSprite` | unmanaged | Unlock | PhysicsSyncIn (sensor rule, srs.fr.12.8), renderer |
| `CameraComponent` (`Camera`) | `zoom`, `followTarget` (`EntityId`, `noEntity` = none), `hasBounds`, `boundsMin`, `boundsMax` (`Vec2`, meters; srs.fr.22.46) | unmanaged | spawn code, Editor | renderer (view transform, srs.fr.4.25) |
| `ObjectiveComponent` (`Objective`) | none | empty, but a component (not a tag), so it can get its own enabled flag later | spawn code | Objective |
| `InputStateComponent` (`InputState`, singleton, runtime only) | per action `pressed`, `released`, `held` bits for MoveUp, MoveDown, MoveLeft, MoveRight, Interact; `moveX`, `moveY` (movement vector, srs.fr.5.19) | unmanaged | InputApplication | PlayerMovement, Unlock, agent bridge |

- Required components (srs.fr.3.36): colliders and RigidBody need Position; RigidBody needs Velocity and a collider; PlayerInput needs Position, Velocity and Inventory; Collectible, Unlockable and Objective need Position. Component add commands and the Editor's Add Component add what is missing, a Box Collider for a RigidBody without a collider (srs.fr.3.35, US-3.6); direct `World::add` calls (spawn code, scene loading) don't, so their order is free. A system cannot remove a component that another one needs (srs.fr.3.36).
- The player is the enabled entity with a `PlayerInputComponent`, lowest `EntityId` first (srs.fr.9.22). There is no separate player tag.
- `Obstacle` is a tag value (`EntityInfo.tag`) from the project's tag list (srs.fr.2.54), not a tag component.
- The physics components are in `engine/ecs/physics_components.hpp`, registered by `registerPhysicsComponents` (US-3.1). `RigidBody` defaults to Dynamic, 1 kg; the polygon defaults to a 1 m square, and its vertices are separate `Vec2` fields until the ECS has an array field type.
- Sprite and Unlockable are in `engine/ecs/render_components.hpp`, registered by `registerRenderComponents` (US-4.1, DEC-58.1). The state-sprite list of srs.fr.22.36 is one field per state (Locked, Unlocked) until the ECS has an array field type; the renderer uses it only for an entity with an enabled Unlockable (srs.fr.4.4). The Unlock system is the game's (DEC-301.1).
- Camera is in the same file (US-4.2, DEC-59.1). Its bounds are `hasBounds` plus two corners, as the ECS has no optional field; the camera entity's Position is the authored start of the view. The view transform itself is never stored in the ECS (srs.fr.4.25).
- Inventory, Collectible and Objective are in `engine/ecs/gameplay_components.hpp`, registered by `registerGameplayComponents` (US-21.1, DEC-96.1), so the Editor's Entity ▸ Demo items can create them; their systems are the game's (DEC-301.1). Inventory came with US-9.10 (DEC-308.1), because the Playtest Agent observes it.
- Later: managed components. The hierarchy and the entity and component enabled flags are built with US-2.1 and US-2.2 (DEC-46.3).

### Velocity and position authority (DEC-040)

The physics body owns velocity. After each physics step, PhysicsSyncOut writes the body's position, rotation and velocity into `PositionComponent` and `VelocityComponent` of dynamic bodies. Gameplay changes motion only by writing Position or Velocity, which marks a **pending write** (API §6), or by force and impulse commands; the next PhysicsSyncIn applies them, and write-back skips a component with a pending write (srs.fr.3.20–3.22, 3.51). Static bodies follow Position and ignore Velocity; a kinematic body keeps a written Velocity until it is written again (srs.fr.3.18, 3.19, 3.28).

## 3. Phase 1 systems and tick placement (DEC-041, DEC-042)

Each tick runs the phases of srs.fr.1.12 in order. In each phase: systems run in registration order, then events published in the phase are dispatched to their handlers, then structural changes are played back (API §9). Rendering runs per render frame after the ticks of that frame, reads the World, and is **not** a system (srs.fr.1.13). Telemetry is written by a recorder that observes the World and the event bus at the end of the telemetry phase (srs.fr.8.28), not by a system.

| # | Tick phase | System | Reads | Writes | Publishes / handles |
| --- | --- | --- | --- | --- | --- |
| 1 | InputApplication | `InputApplication` (engine) | the tick's input source: keyboard queue, recording, agent or none (srs.fr.5.7) | `InputState` | — |
| 2 | GameplayInput | `PlayerMovement` | `InputState`, `PlayerInput` | `Velocity` (pending write, srs.fr.6.1) | — |
| 3 | PhysicsSyncIn | `PhysicsSyncIn` (engine) | `Position`, `Velocity`, `RigidBody`, colliders, `Unlockable` | adapter bodies; clears pending marks | — |
| 4 | PhysicsStep | none; the game loop calls `runPhase(PhysicsStep)` and the simulation calls `adapter.step(1/60)` (DEC-059) | — | — | — |
| 5 | PhysicsSyncOut | `PhysicsSyncOut` (engine) | adapter bodies | `Position`, `Velocity` (untracked write-back) | publishes `Collision` |
| 5 | (dispatch) | `Collect` handler | `Collectible`, `PlayerInput` | `Inventory`; toggles enabled | handles `Collision`, publishes `ItemCollected` (srs.fr.6.2) |
| 5 | (dispatch) | `Objective` handler | `Objective`, `PlayerInput` | — | handles `Collision`, publishes `ObjectiveReached` (srs.fr.6.5) |
| 6 | GameplayRules | `Unlock` | `InputState`, `Position`, `PlayerInput`, `Inventory` | `Unlockable` | publishes `Unlocked`, `UnlockFailed` (srs.fr.6.3, 6.4, 6.8) |
| 7 | TelemetryRecording | `AgentObservation` (engine; only in runs the Playtest Agent plays, API §16) | what the agent sees (srs.fr.9.41); it declares and does nothing | — | — |

`InputApplication` and `PlayerMovement` are built (US-6.2, `engine/ecs/input_systems.hpp`, added with `addInputSystems()`); `InputState` keeps the actions as three bit sets, `pressed`, `held` and `released`, with `moveX` and `moveY`, and `PlayerInput` speed defaults to 5 m/s. Only engine systems may read the tick's raw input (`ctx.tickInput()`); gameplay systems read `InputState` (srs.fr.6.5).

`Collect` and `Objective` are declared in phase GameplayRules, but their handlers run at the dispatch point of PhysicsSyncOut, where `Collision` is published. The schema exports this as `runsIn` (D-22). The physics systems are the only simulation code that calls the Physics Adapter (DEC-041); see [physics-adapter-design.md](physics-adapter-design.md) §7.

`Collect`, `Objective` and `Unlock` and their four events are the demo game's own (EP-12), so the Engine has none of them: they are project scripts, `tests/scripting/key-and-door-project/Scripts/DemoMechanics.cpp`, until a demo game is chosen (DEC-301.1). The Engine's part is the sensor rule of srs.fr.12.8 in `PhysicsSyncIn`.

Guidelines:
- A system never calls another system. Communication is components plus events (R-2).
- A system declares everything it touches in `describe()`; an undeclared access stops the run (API §10).
- Systems hold no static mutable state; each World creates its own instances (D-23).
- **Gameplay systems** (srs.fr.6.1 to 6.4, US-6.1, DEC-63.1) are the only place gameplay logic runs. The game's project scripts register them with `SystemScheduler::addGameplay()`, which accepts only a system of a group in the GameplayInput or GameplayRules phase and refuses untracked writes; engine code registers its own systems, such as `PhysicsSyncIn` and `PhysicsSyncOut`, with `add()`. Gameplay decisions, such as unlocking or reaching an objective, are made only there, never by the Physics Adapter, the renderer or the Editor (srs.fr.6.2). Gameplay state lives in components or data assets (srs.fr.6.3), and randomness comes only from `ctx.random()` (srs.fr.6.4). The schema marks each system `gameplay`.
- **Reacting to physics** (srs.fr.6.7, 6.8, US-6.3): a gameplay system learns about contacts only from `Collision` events (published by PhysicsSyncOut) and raycasts (`PhysicsQueries`), and changes physics only by writing components, such as Velocity or a collider's is-sensor field; the write is applied in the next PhysicsSyncIn. Project scripts compile against the scripts SDK, which holds only the core and the ECS, so the Physics Adapter is out of their reach; `PhysicsQueries` and `PhysicsCommands` are not in the SDK yet either. Disabling an entity does not yet disable its body: that is US-3.6 (#245). Tests: `tests/unit/physics-sync/gameplay_physics_test.cpp`, `SampleScriptsTest.ScriptsSdk_OffersNoPhysicsToProjectScripts`.

## 4. Events (DEC-042)

Events are **pushed**, not read later in the tick. A system or the PhysicsSyncOut system publishes a typed event; at the end of the tick phase in which it was published, the bus calls every subscribed system's handler in system run order (srs.fr.2.47). A handler's own events wait for the next dispatch point. Every event carries a sequence number, its publication tick and phase. Built in US-2.8 (DEC-50.1). Details: [ecs-event-bus-design.md](ecs-event-bus-design.md).

| Event | Published by | Payload (fields are `EntityId` or `AssetId` unless stated) |
| --- | --- | --- |
| `Collision` | PhysicsSyncOut | `a`, `b`, `kind` (Begin, End) |
| `ItemCollected` | Collect | `collector`, `item`, `itemId` |
| `Unlocked` | Unlock | `player`, `unlockable`, `requiredItem`, `inventory` (`FixedArray<AssetId, 8>`, srs.fr.2.85) |
| `UnlockFailed` | Unlock | same fields as `Unlocked` |
| `ObjectiveReached` | Objective | `player`, `objective` |

## 5. Query semantics

- `each<A, B>` visits every alive, enabled entity that has both A and B at the moment of the call, in ascending `EntityId` (API §7).
- Results are never cached across calls.
- Example: `PlayerMovement` uses `each<const PlayerInputComponent, VelocityComponent>` and selects only the player.

## 6. Time, randomness, ids and errors (DEC-042)

- **Fixed step:** systems read `ctx.fixedDeltaSeconds()` (1/60 s, R-5). Nothing reads wall-clock time.
- **Randomness:** one gameplay generator, PCG32 seeded with the run's seed (srs.fr.7.5). Systems reach it with `ctx.random()` and must declare `usesRandom()`. Draws happen in system run order, so the same seed gives the same sequence.
- **`AssetId`:** 64-bit FNV-1a of the asset name (as for `TypeId`); the registry keeps the name so telemetry and the schema show it. **`TagId`:** index into the project's tag list, kept in `aegis.project`; a new project's list: `Untagged`, `Obstacle`, `Player` (DEC-98.1). Deleting a tag closes the gap, so the indexes of later tags change everywhere they are kept (`editor/project_labels.hpp`, US-2.10).
- **Errors:** precondition and access violations throw `engine::RunError` with the message, tick, system and `EntityId`. Only the game loop catches it: it logs the message and tick, goes to Error Pause in the Editor, and exits with a non-zero code headless (srs.fr.1.11). These checks are on in every build. Recoverable problems (a skipped command at playback) are logged warnings. Exceptions never cross the Physics Adapter boundary.

## 7. Scenes and the World (DEC-042)

In Phase 1 a scene is C++ spawn code: `buildTestScene(World&)` creates the player, walls, door (Unlockable), key (Collectible) and goal (Objective) with explicit Editor-range `EntityId`s (1 … 2³² − 1), so runs are reproducible and IDs are stable in telemetry. One World holds one loaded scene. Scenes are saved to and loaded from `.scene` files by `engine/scene` ([scene-file-format.md](scene-file-format.md), US-2.4, DEC-49.1); an ID that a loaded entity already uses gets a new one on load (srs.fr.2.65, US-2.12, DEC-51.1).

## 8. LLM-instructive metadata (DEC-018, Q-013 answered for Phase 1)

Every component, field, event, enum and system is registered with a description; fields also carry a unit. Which systems read and write each component is **derived** from the system declarations, never typed twice. All of it is exported as the schema record of every telemetry file (API §12), which is what the semantic layer and the LLM read. Valid ranges, example values and notes can be added to the registry later without changing the API.

## 9. Test checklist

Phase 1 items of [ecs-api-design.md](ecs-api-design.md) §15 and [ecs-event-bus-design.md](ecs-event-bus-design.md) §12, plus: the test scene builds with the expected IDs · player input moves the player through a pending Velocity write · write-back does not overwrite a pending write · collecting the key adds it to the inventory and disables the key · Interact with the key unlocks the door, without it publishes `UnlockFailed` · reaching the goal publishes `ObjectiveReached` once · two runs with the same seed and inputs give identical telemetry · an undeclared access throws `RunError` and a headless run exits non-zero.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-05 | Rewritten to the PB-010 design and DEC-040 … DEC-043: ticks, pushed events, SRS component set, Phase 1 systems, time/RNG/ids/errors, scenes as spawn code, Q-013 for Phase 1 | claude (PR #28 review) |
| 2026-11-23 | Hierarchy and enabled flags join Phase 1 (DEC-46.3); entity SRS numbers follow the final SRS | claude-code (US-2.1) |
| 2026-11-30 | `InputApplication`, `PlayerMovement`, `InputState` and `PlayerInput` built (US-6.2) | claude-code (US-6.2) |
| 2026-11-30 | Gameplay systems registered with `addGameplay()` (US-6.1, DEC-63.1) | claude-code (US-6.1) |
| 2026-11-30 | Stable IDs on load and copy (US-2.12, DEC-51.1) | claude-code (US-2.12) |
| 2026-11-30 | Event bus and reference clearing built (US-2.8, DEC-50.1) | claude-code (US-2.8) |
| 2026-11-30 | Scenes load from and save to `.scene` files (US-2.4, DEC-49.1) | claude-code (US-2.4) |
| 2026-12-01 | Camera component added (US-4.2, DEC-59.1) | claude-code (US-4.2) |
| 2026-11-26 | Polygon collider added; physics components live in `physics_components.hpp` (US-3.1) | Zeynep Ertürk + claude (US-3.1 session) |
| 2026-12-13 | Reacting to physics: Collision events in, component writes out (US-6.3) | Zeynep Ertürk + claude (US-6.3 session) |
| 2026-12-24 | Inventory built (US-9.10, DEC-308.1) | claude-code (US-9.10) |
| 2026-12-24 | Demo mechanics built as project scripts; sensor rule of unlocked entities (US-9.3, DEC-301.1) | claude-code (US-9.3) |
