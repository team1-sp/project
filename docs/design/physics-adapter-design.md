# Physics Adapter Design

Status: **interface written in C++ (PB-025, 2026-11-10); Box2D implementation not started (PB-026).** Library: **Box2D** (DEC-014), version **v3.1.1** (DEC-020). Requirements: ip.fr.3.1–3.8 (reference). Decisions: DEC-003, DEC-014, DEC-016 (2D only), DEC-049 (name, `BodyId` addressing, shared types). Rule: R-3.

## 1. Purpose

Isolate the physics library from the engine so it can be swapped and so the ECS never sees library types.

```
ECS / Engine ──► IPhysicsAdapter ──► Box2D
                    (our types)     (Box2D types stay in here)
```

## 2. Interface (engine-facing) — ip.fr.3.1

Written in PB-025. The interface is `engine::physics::IPhysicsAdapter` in the `engine::physics` target (`engine/physics/`, header-only, links only `engine::core`). The ClickUp text named it `IPhysicsWorld`; the team kept the name this document always used (DEC-049).

| File | Contents |
| --- | --- |
| `engine/core/include/engine/core/vec2.hpp` | `engine::Vec2` (x, y) |
| `engine/core/include/engine/core/entity_id.hpp` | `engine::EntityId`, `noEntity`, as in `ecs-api-design.md` §4; in `core` so the ECS reuses it |
| `engine/physics/include/engine/physics/body_desc.hpp` | `BodyType` (Static, Kinematic, Dynamic), `BodyDesc` (the body only; fields mirror `RigidBodyComponent`), `ShapeType` (Box, Circle, Polygon), `ShapeDesc` (one collider shape; mirrors the collider components), `maxPolygonVertices` (8) |
| `engine/physics/include/engine/physics/physics_types.hpp` | `BodyId`, `noBody`, `ShapeId`, `noShape`, `BodyState`, `ContactPhase`, `CollisionEvent`, `RaycastHit` |
| `engine/physics/include/engine/physics/physics_adapter.hpp` | `IPhysicsAdapter` |
| `engine/physics-box2d/include/engine/physics_box2d/box2d_physics_adapter.hpp` | `Box2DPhysicsAdapter`, `Box2DPhysicsConfig` (gravity, sub-steps): the implementation with Box2D v3.1.1 (US-3.1); Box2D stays in its `.cpp` |

| Function | Purpose | Notes |
| --- | --- | --- |
| `createBody(EntityId, const BodyDesc&) → BodyId` | Create a body, without shapes (DEC-53.1) | Registers the entity↔body mapping; a second body for the same entity is an error |
| `destroyBody(BodyId)` | Remove body | Must be called when the entity is destroyed (E-001) |
| `findBody(EntityId) → optional<BodyId>` | Entity → body lookup | For PhysicsSyncIn |
| `setBodyType(BodyId, BodyType)` | Change static / kinematic / dynamic | Mass is set again for a dynamic body (srs.fr.3.8, 3.46) |
| `setBodyProperties(BodyId, const BodyDesc&)` | New mass, gravity scale, linear damping and fixed rotation (srs.fr.3.57) | Wakes the body; the mass data is set again |
| `setBodyEnabled(BodyId, bool)` | Take the body out of the simulation, or put it back (US-2.26) | Keeps shapes, position and velocity; its touching pairs go without an End event (srs.fr.3.32, 3.56) |
| `addShape(BodyId, const ShapeDesc&) → ShapeId` | Add one collider shape (box, circle or convex polygon of 3 to 8 vertices) | One per collider component; a dynamic body keeps its RigidBody mass (srs.fr.3.33, 3.46) |
| `removeShape(ShapeId)` | Remove one shape | Mass is set again, as for `addShape` |
| `updateShape(ShapeId, const ShapeDesc&)` | New size, offset, friction or restitution for a shape of the same type and is-sensor value (srs.fr.3.25) | A type or is-sensor change is a `removeShape` plus `addShape`, done by PhysicsSyncIn |
| `setShapeMaterial(ShapeId, friction, restitution)` | New friction and restitution alone (srs.fr.3.57) | Keeps the contacts, which `updateShape` starts again |
| `setShapeLayer(ShapeId, layer)` | Another layer's collision rules (srs.fr.3.61) | Touching pairs the new layer doesn't allow go without an End event; allowed ones stay |
| `setTransform(BodyId, Vec2, angle)` | Teleport; wakes the body and those touching it | Sync direction ECS→physics |
| `setLinearVelocity(BodyId, Vec2)` | Set velocity | |
| `applyForce(BodyId, Vec2)` | Continuous push for this step | Newtons |
| `applyImpulse(BodyId, Vec2)` | Instant velocity change | Newton-seconds |
| `step(dtSeconds)` | Advance simulation | Called with fixed `dt = 1/60` (R-5) |
| `bodyState(BodyId) → BodyState` | Position, angle, linear and angular velocity after the step | For PhysicsSyncOut write-back |
| `collisionEvents() → span<const CollisionEvent>` | Entity pairs that started or stopped touching in the last step, contacts and sensor overlaps separately, with the collider pairs added or removed as a bit set (srs.fr.3.15, 3.16, 3.53; DEC-55.1) | Sorted by (`entityA`, `entityB`, `sensor`, `phase`), `entityA` the smaller; valid until the next step |
| `raycast(origin, direction, maxDistance, layers = all, includeSensors = false) → optional<RaycastHit>` | Nearest collider hit (srs.fr.3.17) | Returns `EntityId`, point, normal, distance; ties go to the lower `EntityId`; a start inside a collider is a hit at distance 0; gameplay uses it through `PhysicsQueries` (DEC-55.1) |

All values are meters, kilograms, seconds and radians, y up (DEC-036). No exceptions cross the interface; misuse (an unknown id, a second body for an entity, an invalid shape) is logged as an error and the call ignored, or `noBody` / `noShape` returned. Contract tests with a fake adapter: `tests/unit/physics/physics_adapter_test.cpp`; Box2D tests: `tests/unit/physics-box2d/box2d_physics_adapter_test.cpp`.

**Mass (srs.fr.3.46).** Box2D computes the mass data from the shapes; the adapter then sets the RigidBody mass, keeps the computed centre and scales the rotational inertia by the mass ratio. When the shapes are too small to have a mass, the centre is the body origin and the inertia that of a solid box around all the shapes with the RigidBody mass (US-3.9); without shapes, or with fixed rotation, the inertia is 0. The adapter gives such a shape density 0, because Box2D v3.1.1 asserts on an area below `FLT_EPSILON` and loses the inertia of a tiny shape far from the body origin.

**Boundary (R-3).** `engine::physics` never links Box2D. `tools/check_includes.py` (CI `format` job) fails a PR that includes Box2D outside `engine/physics-box2d/` or raylib outside `engine/rendering-raylib/`, anywhere in `engine/` or `editor/`. `sandbox/` is not checked because of the PB-008 spike (DEC-037).

## 3. Responsibilities

1. **Entity ↔ body mapping**, both directions (ip.fr.3.4): `PlayerEntity ↔ PhysicsBody 17`. Mapping is the only place where entity IDs and library body handles meet.
2. **Write-back** after every `Step` (ip.fr.3.5): body position, rotation and velocity → `PositionComponent` and `VelocityComponent` of the mapped entity, in the PhysicsSyncOut system (§7, DEC-040).
3. **Collision translation** (ip.fr.3.6): `Body 17 collided with Body 23` → `CollisionEvent(PlayerEntity, WallEntity)`, published by the PhysicsSyncOut system with its tick (§7).
4. **Body types and shapes** (ip.fr.3.2): static, dynamic, kinematic; box, circle; polygon (should).
5. **Gravity** applied to dynamic bodies (ip.fr.3.3) — configurable vector in adapter config.
6. **Lifecycle safety:** no orphan bodies, no stale mappings (see `common-errors.md` E-001/E-002).

## 4. Open design points (the human decides; ask — do not choose; TASK-008)

| Point | Options | Leaning |
| --- | --- | --- |
| Authoritative velocity | (a) ECS owns velocity, pushes into body every step; (b) body owns velocity, adapter writes back to ECS | **Decided (DEC-040):** (b). The body owns velocity; `VelocityComponent` mirrors it after each step. Gameplay changes motion only through pending writes of Position/Velocity or force/impulse commands, applied in the next sync-in (srs.fr.3.18–3.22, 3.51). Static bodies ignore Velocity; a kinematic body keeps a written Velocity until it is written again |
| How the ECS calls the adapter | an ECS observer reacting to component adds, or declared systems | **Decided (DEC-041):** only the two declared systems `PhysicsSyncIn` and `PhysicsSyncOut` call the adapter; an observer only reports destroyed and disabled entities. See §7 |
| Units | meters + pixels-per-meter scale vs raw pixels | **Decided (DEC-036):** meters everywhere in simulation; 32 pixels per meter, applied only in the renderer |
| Coordinate convention | y-up (Box2D) vs y-down (Raylib screen) | **Decided (DEC-036):** world is y up, angles counter-clockwise; the renderer flips y and negates angles (E-004). Findings: [research/box2d.md](../research/box2d.md) |
| Box2D handle type | **Decided: v3.1.1** (C API, id handles instead of pointers) | DEC-020 — the entity↔body mapping stores Box2D ids wrapped in our own type; verify names against the v3.1.1 headers before coding `[ASSUMPTION]` |
| Collision event contents | begin/end/stay? contact points, normals, impulses | Start with begin/end + normal; extend when telemetry needs it |
| Sensors/triggers | needed for door interaction range, key pickup | likely needed (interaction range = sensor or distance query) |
| Fixed-step accumulator location | game loop vs adapter | Game loop owns it; adapter just `Step(1/60)` |

## 5. Rules

- Library headers/types **never** appear outside the adapter implementation (R-3).
- The adapter never makes gameplay decisions (R-7).
- The adapter does not know about rendering.
- Deterministic: same inputs → same collision order. Sort events by (frame, bodyA, bodyB) before returning.
- In headless mode the adapter is identical to windowed mode.

## 6. Tests (see `testing/test-checklists.md`)

Dynamic body falls under gravity · static body does not move · collider produces collision · collision event carries correct entity IDs · raycast finds correct entity / none · fixed timestep gives identical trajectories across two runs · destroying entity removes body · write-back equals body position.

## 7. Place in the tick (DEC-040, DEC-041)

| Tick phase | Who | What |
| --- | --- | --- |
| PhysicsSyncIn | `PhysicsSyncIn` system | In the order of srs.fr.3.61: destroy bodies of entities destroyed or disabled earlier (reported by the adapter's `IWorldObserver`); create bodies for new entities with a collider, ascending `EntityId`; apply shape, body-type and material changes, the Unlockable sensor rule (srs.fr.12.8); apply pending Position and Velocity writes, then forces and impulses; clear the pending marks it applied |
| PhysicsStep | game loop, through `ISimulation::runPhase(PhysicsStep)` (DEC-059) | `adapter.step(1/60)`; no systems run |
| PhysicsSyncOut | `PhysicsSyncOut` system | Write position, rotation and velocity of dynamic bodies back to the ECS without marking them pending, skipping components with a pending write; publish one `CollisionEvent` per begin/end contact, sorted by (`EntityId` a, `EntityId` b) |

Both systems declare their reads, writes and publishes (`ecs-api-design.md` §8, §10), so the Semantic Graph shows every physics read and write. Each World gets its own adapter instance, passed to the two systems' factories.

**Code (US-3.1).** The systems live in `engine/physics-sync` (target `engine::physics_sync`, links the ECS and the interface, never Box2D; DEC-53.1). `PhysicsSync` is the World's `IWorldObserver` and remembers, per entity, its `BodyId` and one `ShapeId` per collider kind; `PhysicsSyncInSystem` takes it in its constructor. Set-up for one World:

```cpp
Box2DPhysicsAdapter physics;            // engine::physics_box2d
PhysicsSync sync{physics};              // outlives the World and the simulation
EcsSimulation simulation{world};
connectPhysics(world, simulation, sync, physics);  // observer, both systems, PhysicsStep
```

`connectPhysics` registers the observer, adds `PhysicsSyncInSystem` and `PhysicsSyncOutSystem`, and makes the PhysicsStep phase call `adapter.step(1/60)` through `EcsSimulation::setPhysicsStep` (srs.fr.3.23). Gravity is `Box2DPhysicsConfig::gravityMetersPerSecondSquared` until the project's Physics settings exist (srs.fr.3.9, EP-27).

**PhysicsSyncIn** (US-3.1, US-3.2) does steps 1 to 4 of srs.fr.3.58 for bodies and shapes: it destroys the bodies of destroyed entities, creates a body (typed by the RigidBody, static without one, at the entity's world transform, with its Velocity) with one shape per collider for each new entity with a collider, in ascending `EntityId`, adds and removes shapes as colliders come and go, destroys the body with the last collider and makes it static when the RigidBody is removed (srs.fr.3.2, 3.8). Then it applies pending writes: a Position write moves the body to the entity's new world transform, a Velocity write sets the velocity of a kinematic or dynamic body (ignored for a static one, srs.fr.3.18), and both marks are cleared (srs.fr.3.11, 3.22). Static and kinematic bodies of child entities follow their parent's world transform (srs.fr.3.39).

**PhysicsSyncOut** (US-3.2) writes each kinematic and dynamic body's world position and rotation to its Position, converted to the local transform under its parent (srs.fr.3.12, 3.37; `localFromWorld` in `engine/ecs/transform.hpp`, the inverse of srs.fr.3.49), and each dynamic body's velocity to its Velocity (srs.fr.3.13), with `writeUntracked`; a component with a pending write keeps its value (srs.fr.3.48). Then it publishes the adapter's events as `Collision` events (`engine/ecs/physics_components.hpp`), skipping entities destroyed since the step (srs.fr.2.115).

**Touching sets (US-3.3).** Each shape carries its collider kind (`ShapeDesc::colliderKind`) and layer. The adapter keeps, per entity pair and separately for contacts and sensors, the set of touching collider pairs (kind on the lower entity, kind on the higher one; srs.fr.3.62). After each step it applies Box2D's end notifications, then its begin notifications, each sorted, and publishes Begin when a set goes from empty to not empty and End when it goes back (srs.fr.3.53). Removing a shape or destroying a body removes its pairs at once, without an End event (srs.fr.3.56); notifications for shapes destroyed since the last step are still associated, then forgotten. A shape's Box2D category bit is its layer, which raycasts filter on; the layer collision matrix (srs.fr.3.24) is not applied yet.

**Raycasts (US-3.3).** `PhysicsQueries` (in `engine/physics-sync`) gives gameplay systems the adapter's `raycast` and nothing else (DEC-55.1). The adapter first looks for colliders that contain the start point (distance 0), then casts the ray, keeps every hit and returns the nearest, ties to the lower `EntityId`; sensors only when asked.

**Ownership and settings (US-3.4).** `Box2DPhysicsConfig` carries the sub-step count (1 to 8, srs.fr.27.8) and the layer collision matrix (`layerCollisions`, srs.fr.2.56; a pair collides only when both entries allow it); a shape's Box2D mask is its layer's row (srs.fr.3.24). The matrix comes from the project: `aegis.project` and a built game's `game.json` list the pairs that do not collide as `nonCollidingLayers`, and each run takes it when it starts (US-2.10). The sub-steps come from the project's Physics settings once those exist (EP-27); until then the default applies (4, srs.fr.27.43). PhysicsSyncIn compares each collider with the `ShapeDesc` it last gave the adapter: a size or offset change is an `updateShape`, an is-sensor change a recreation, a layer change a `setShapeLayer` (US-3.18) (srs.fr.3.25). Gameplay pushes bodies through `PhysicsCommands` (`applyForce`, `applyImpulse`; DEC-56.1), which PhysicsSyncIn applies after the pending writes in the order issued; pushes on static or kinematic bodies and Velocity writes to static bodies are dropped with one Info message per entity (srs.fr.3.59). The adapter publishes against the last published state of each entity pair, so pairs it removes and re-adds itself, as in a recreation, publish nothing (srs.fr.3.32, 3.56).

**Runs (US-3.21).** `PhysicsRuntime` (in `engine/physics-sync`) owns the physics world of one game run: Editor Play mode or a built game (DEC-465.1). It is connected to the World once (its `PhysicsSync` observes the World, PhysicsSyncIn and PhysicsSyncOut are added, the PhysicsStep phase steps the run's adapter) and makes a new adapter through its factory at `start()`; `stop()` detaches the `PhysicsSync`, which forgets every body, destroyed entity and queued push, and destroys the adapter with every body and shape (srs.fr.3.64 to 3.67). Outside a run the two systems and the step do nothing. `PlayMode` starts it after the Play snapshot and `beginRun()`, and stops it first thing on Stop, before runtime entities are destroyed and the snapshot is restored (srs.fr.3.66). The Aegis player starts it after the start scene is loaded and stops it when the game closes. A script reload adds the two systems again after `World::reset()` (`addGameSystems`). Both make a `Box2DPhysicsAdapter` with the default `Box2DPhysicsConfig` until the Physics tab (US-27.2) puts the project's Physics settings in `aegis.project` and `game.json` (srs.fr.27.43, DEC-465.2).

```cpp
PhysicsRuntime physics([] { return std::make_unique<Box2DPhysicsAdapter>(); }); // outlives the World
physics.connect(world, simulation);   // once: observer, both systems, PhysicsStep
physics.start();                      // Play / game start: a new physics world
physics.stop();                       // Stop / game close: the world and its bodies go
```

**Valid polygons (US-22.6).** `engine/physics_box2d/polygon_rule.hpp` decides which vertices make a polygon that Box2D keeps whole, and names the vertex at fault. The adapter and the Inspector both use it (srs.fr.22.57).

**Colliders and scale (US-3.7).** PhysicsSyncIn gives the adapter each collider in the entity's world scale (srs.fr.3.40): box sizes follow the absolute scale, a circle's radius the larger absolute axis, offsets and polygon vertices the signed scale. `b2ComputeHull` puts mirrored vertices back in counter-clockwise order. The scale is part of the `ShapeDesc` that PhysicsSyncIn compares every tick, so a scale change in a run resizes the shape.

**When motion takes effect (US-3.5).** A Position or Velocity write or a push made before PhysicsSyncIn, by a system or an event handler of the first three phases, acts in the same tick's step; one made after it stays pending and acts in the next tick's (srs.fr.3.27, 3.48). PhysicsSyncIn runs after the other systems of its phase and their events' handlers, PhysicsSyncOut before the other systems of its phase (srs.fr.3.47, US-3.10). A kinematic body keeps a written Velocity until the next write (srs.fr.3.28). `tests/unit/physics-sync/motion_timing_test.cpp` checks every phase.

**Destroyed and disabled entities (US-2.26).** Step 1 of PhysicsSyncIn destroys the bodies of entities destroyed since the last synchronization-in and disables the bodies of entities whose enabled flag is off now (srs.fr.2.117); step 8 enables the bodies of entities enabled again, with their old position and velocity (srs.fr.3.29). Until then the body still takes part in the steps, so a handler in the PhysicsSyncOut dispatch that destroys or disables an entity does not lose the other collision events of that step (srs.fr.2.118). Box2D forgets the velocity of a disabled body, so the adapter keeps it. A disabled body takes a Position write; a Velocity write, force or impulse on it is dropped with the Info message of srs.fr.3.59. An entity that is disabled before it ever had a body gets one when it is enabled.

**Disabled components (US-3.6).** A disabled collider has no shape until it is enabled again, then one made from its current values. A body whose colliders are all disabled is disabled in step 1, before its shapes go, so it keeps its velocity (srs.fr.3.30). A disabled RigidBody makes the body static; enabled again, the body gets its type and mass back, a kinematic one also its Velocity (srs.fr.3.31, 3.19), and a dynamic one starts at rest. None of these changes publishes a collision event (srs.fr.3.32).

**Moving ancestors (US-3.12).** A Position write on an entity with children is noted when it is marked. When the system, handler, playback or edit that made it is over, `World::settleMoves()` tells the observers (`onAncestorMoved`), and `PhysicsSync` gives every dynamic entity below a new local Position, unmarked, so its world position and rotation stay (srs.fr.3.51). So the next system already sees them unmoved; the writing system itself still reads the old local value. A pending Position write on the child is kept. PhysicsSyncOut writes kinematic bodies first, relative to where their parent was during the step, so a child goes along when its parent moves; then dynamic ones, parents before children. The next PhysicsSyncIn compares each static and kinematic child body with its ECS world transform and moves it there: that comparison is the ancestor-change mark of srs.fr.3.50, never a pending write. `Tracked` keeps where each body is, so ECS and body are separate states (srs.fr.3.52). The adapter converts angles with `sin`, `cos` and `atan2`: Box2D's approximations would turn a followed body away over time. When both happen before one synchronization-in, the pending write wins, in the ancestor's new world transform (srs.fr.3.55, US-3.14).

**Properties changed in a run (US-3.16).** PhysicsSyncIn compares each component with what it last gave the adapter, so any write reaches the body in the next synchronization-in, also of a disabled body (srs.fr.3.57). It does the steps of srs.fr.3.58 one after the other over all bodies: (3) shapes, (4) body types, (5) friction, restitution and layer, (6, 7) gravity scale, linear damping, fixed rotation and mass, (8) enabling, (9) positions, (10) velocities, (11) pushes. The adapter sets the mass data again after every change that touches it. Values Box2D can't take (a negative friction, restitution or damping, or one that isn't finite) are logged as an error and replaced. A test holds that PhysicsSyncIn alone changes the physics world, the physics step only steps it by 1/60 s and PhysicsSyncOut alone reads the results (srs.fr.3.63, US-3.20).

## 8. Visualising physics (optional aid)

`box2d-testbed` (Python: `pip install "box2d-python[testbed]"`, plus `glfw`, `pillow`) can be used to see Box2D behaviour. It is a learning tool, not part of the engine, and may be a different Box2D version.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-10 | Interface written in C++: files, final function list with `BodyId` and `findBody`, include check (PB-025) | Zeynep Ertürk + claude (PB-025 session) |
| 2026-11-26 | Bodies and shapes are created separately (DEC-53.1): `ShapeDesc`, `addShape`, `removeShape`, polygon shapes, `setBodyType`; `Box2DPhysicsAdapter`; PhysicsSyncIn in `engine/physics-sync` (US-3.1) | Zeynep Ertürk + claude (US-3.1 session) |
| 2026-11-26 | PhysicsSyncIn applies pending writes and follows parents; PhysicsSyncOut; `connectPhysics` wires the PhysicsStep (US-3.2) | Zeynep Ertürk + claude (US-3.2 session) |
| 2026-12-13 | Collision events with collider pairs, sensor events, touching sets; raycast with layers, sensors, ties, inside start; `PhysicsQueries` (US-3.3, DEC-55.1) | Zeynep Ertürk + claude (US-3.3 session) |
| 2026-12-13 | `updateShape`; sub-steps and layer collision matrix in `Box2DPhysicsConfig`; `PhysicsCommands`; runtime collider changes; published-state rule (US-3.4, DEC-56.1) | Zeynep Ertürk + claude (US-3.4 session) |
| 2026-12-13 | `PhysicsRuntime`: physics world per run, created by Play and the Aegis player, destroyed by Stop and at close; `PhysicsSync` attach/detach (US-3.21, DEC-465.1, DEC-465.2) | Işık Dönger + claude (US-3.21 session) |
| 2026-12-23 | `setBodyEnabled`; bodies of disabled entities are disabled in PhysicsSyncIn and enabled again (US-2.26) | Işık Dönger + claude (US-2.26 session) |
