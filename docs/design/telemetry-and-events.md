# Telemetry and Events

Status: **Phase 1 record set decided (DEC-042, 2026-11-05)**; exact field spelling of the file is settled by US-8.3. Requirements: ip.fr.8.1–8.5, ip.fr.9.3, ip.nfr.1.3, srs.fr.8.*. Decisions: DEC-008, DEC-042, DEC-043.

Telemetry is numbered by **tick** (one 1/60 s simulation step, srs.fr.1.12), never by render frame. Event types and their payloads are defined in [ecs-design.md](ecs-design.md) §4 and the [event bus design](ecs-event-bus-design.md); component types and fields come from the registry and are listed in the schema record.

## 1. Goals

1. Make every state change and event observable per tick (observability principle).
2. Feed bug detection (ip.fr.9.*) and the semantic graph (ip.fr.10.*).
3. Cost at most 10 % of average tick time (ip.nfr.1.3, srs.fr.8.7); switchable by configuration (ip.fr.8.5).

## 2. Who writes it

A **telemetry recorder** in `engine/telemetry` (C++, target `engine::telemetry`; DEC-287.1) makes the records. It is not an ECS system: it observes the World (`IWorldObserver`), the event bus (`IEventObserver`) and the tick phases (`ITickObserver`, set on `EcsSimulation`), which call it at the end of the TelemetryRecording phase in the order of srs.fr.8.28 (systems, dispatch, playback, sample, write, timing). It only reads (R-6). With recording off there is no recorder, so nothing is measured or allocated. The semantic layer reads what it wrote (R-1).

**Built so far (US-8.1):** `TelemetryRecorder` records one run into a `TelemetryRecording` in memory.

```cpp
world.beginRun(seed);                                       // after the scenes are loaded
telemetry::TelemetryRecorder recorder(world, simulation, settings); // before tick 0
...                                                         // the run
recorder.finish();                                          // also after a RunError
recorder.recording().samples();                             // events(), totals(), ...
```

- `TelemetrySettings` holds the sample fields and N with the defaults of srs.fr.8.4 (srs.fr.8.3 to 8.6). The settings tab is US-27.5.
- A `TickSample` is the state after the tick: world transforms and velocities in ascending `EntityId`, disabled entities included, and the times. The recorder takes the state of every tick into one reused buffer and keeps it when the tick is a sampled one, so the last tick of the run can be added at `finish()` whatever happened to the World after it.
- An `EventRecord` is made at publication and gets its dispatch tick at dispatch (srs.fr.2.80). An event over the limit of 10,000 dispatched events per tick gets the status dropped with the reason "limit" (srs.fr.2.79, US-2.15). The reason "run ended" comes with US-2.21; until then an event that is still queued when the run ends stays pending.
- `TelemetryTotals` adds up the tick time and the telemetry phase time of every completed tick (srs.fr.8.7).
- A `LifecycleRecord` (US-8.4, srs.fr.8.18) is one creation, destruction or enabled-state change, whatever N, with the system that asked for it or the part of the Engine (`World::requester()`, `RequesterScope`). Entities that exist when the recorder is made get creation records without a tick: the run's initial state. A creation record is made once the entity is complete, at the end of the phase's command playback, with its name, source scene, runtime flag, enabled flag and world position and rotation. A change between two ticks belongs to the later one.
- A `FieldWriteRecord` (US-8.4, srs.fr.8.19) is one component field written with `ctx.set(entity, &Component::field, value)` while an event handler ran, with its cause and its old and new values. Writes through references from `get()`, `tryGet()`, `single()` or `each()` are not recorded (DEC-290.1).
- Every record has a `RecordSequence`, one increasing numbering for all kinds over the whole recording (srs.fr.8.27). It is not the event's `seq`. Numbers can be missing, because a tick that is not sampled leaves out its sample's number.
- Tick time and telemetry phase time are measured last, after the tick's records are written (US-8.7, srs.fr.8.25). Every sample has its telemetry phase time, whatever the sample fields.
- An `IRecordingWriter` given to the recorder writes the records at the end of each tick and once more at `finish()`, so writing counts as recording cost. A tick's times are known only after its write, so its sample is written with the next tick. `summary()` closes the recording with both totals and the time of the final write (DEC-293.1). Nothing implements the writer yet (US-8.2).

**State at a tick (US-8.8, srs.fr.8.26, DEC-294.1).** Recorded state is always state at a **tick boundary** (`TickBoundary`): after tick N completed, or "Start" (`runStart`), the initial state before tick 0. Replay (US-30.3), samples and records all use this meaning.

| Boundary | What belongs to it |
| --- | --- |
| Start | the creation records of the entities the run starts with, after scene loading and debug injection; it is not a tick, and it stays when no tick completes |
| tick N | the events published while N ran, the field writes and lifecycle changes made in it or between N - 1 and N, and last its sample: the state after its last dispatch and command playback |

An event that is published in the last dispatch of tick N and handled in tick N + 1 stays an event of N; what its handler changes belongs to N + 1. `TelemetryRecording::recordsOf(boundary)` gives everything of one boundary in order. `lastCompletedTick()` is the last boundary a run reached; records of a later tick are of a tick that did not complete.

Not built yet: switching recording on and off, files and export (US-8.2), the JSON Lines format and the connection to Play mode and headless runs (US-8.3), the schema record (US-8.10).

## 3. Phase 1 records

One JSON object per line. The first two records are always the run header and the schema.

| Record `type` | When | Content | Req |
| --- | --- | --- | --- |
| `run` | first line | run ID, mode (windowed/headless), scene, seed, input source, build, format version, sample every N ticks | srs.fr.8.10 |
| `schema` | second line | the ECS schema: phases, components with fields, units, layout and descriptions, events, enums, systems with declarations and `runsIn`, derived readBy/writtenBy (`ecs-api-design.md` §12) | ip.fr.10.*, Q-013 |
| `entity` | at creation, destruction, enable and disable | sequence, tick (none in the initial state), `EntityId`, change, enabled flag, who asked for it; at creation also name, source scene, created at runtime, world position and rotation | srs.fr.8.18, 8.20 |
| `fieldWrite` | when an event handler writes a field with `ctx.set()` | sequence, tick, event seq and type, handling system, subscription index, write index in the dispatch, entity, component, field, old and new value | srs.fr.8.19 |
| `event` | at publication | seq, tick, phase, name, publisher, entity IDs, payload | srs.fr.2.82, 8.2 |
| `sample` | every Nth tick and the last tick | tick; position and rotation of every entity with Position; velocity of every entity with Velocity; tick time and physics step time in ms; system times when ticked | srs.fr.8.1–8.7 |
| `bug` | when a check fires | class, tick, entity IDs, message | ip.fr.9.3 |

Later: final event status records in the file (`eventStatus`, srs.fr.2.80; the recorder already has the status), Play-mode start-state records, delta or binary encoding if overhead requires it (measure first).

```json
{"type":"run","runId":"r-0001","mode":"headless","scene":"test-scene","seed":42,"input":"agent","format":1,"sampleEvery":1}
{"type":"schema","schemaVersion":1,"components":[...],"systems":[...]}
{"type":"event","seq":118,"tick":412,"phase":"PhysicsSyncOut","name":"Collision","publisher":"PhysicsSyncOut","entities":[3,7],"payload":{"a":3,"b":7,"kind":"Begin"}}
{"type":"entity","tick":412,"id":7,"change":"disabled","by":"Collect"}
{"type":"sample","tick":412,"tickMs":0.9,"physicsMs":0.3,"entities":[{"id":3,"pos":[10.0,5.0],"rot":0.0,"vel":[0.0,0.0]}]}
{"type":"bug","tick":530,"class":"unlock-without-item","entities":[3,15]}
```

`EntityId`s are unsigned 64-bit; runtime IDs start at 2³² and stay below 2⁵³, so JSON numbers are safe. Rules: the format version is in the header; add fields, never repurpose them; document every change here.

## 4. Bug classes (ip.fr.9.2, srs.fr.9.*)

| Code | Class | Detection |
| --- | --- | --- |
| `missing-collider` | An entity that needs a collider has none | srs.fr.9.18: enabled entity with an enabled RigidBody, Collectible, Unlockable or Objective, or tag Obstacle, without a collider |
| `unlock-without-item` | Unlock without the required item | srs.fr.9.5: an `Unlocked` payload whose inventory lacks the required item; uses only the payload |
| `objective-not-reached` | Objective not reached within the budget | srs.fr.9.6: session-level, Playtest Agent sessions only |
| `out-of-bounds` | Player leaves the map | Player position outside the map bounds |

## 5. Rules for developers

- A new component or event is registered with descriptions (`ecs-api-design.md` §11); it then appears in the schema record automatically. Add it to `ecs-design.md` §2 or §4.
- **An event handler writes component fields with `ctx.set()`**, not through a reference, so that the recording shows what the event changed (srs.fr.8.19).
- Only the recorder writes telemetry files (single writer).
- No telemetry call inside physics or system inner loops; the recorder samples at the end of the tick.
- Telemetry must not change simulation results (R-6).

## 6. Consumers

| Consumer | Uses |
| --- | --- |
| Bug detector and test report (ip.fr.7.5) | events, samples |
| Semantic layer | schema, samples, events, entity records, run header |
| AI Assistant | through the semantic layer; cites ticks and entity IDs |
| Developers | replay and inspection in tests |

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-12-24 | Times cover the write, the writer interface and the closing summary (US-8.7, DEC-293.1) | claude-code/opus-5.6/us-8.7 |
| 2026-12-22 | The recorder lives in `engine/telemetry`, not `semantic/`; what US-8.1, US-8.4 and US-8.8 built (DEC-287.1, DEC-290.1, DEC-294.1) | claude-code/opus-5.6/implementation-stack |
| 2026-11-05 | Rewritten for DEC-042: ticks instead of frames, recorder instead of TelemetrySystem, schema and entity records, SRS event names and bug classes | claude (PR #28 review) |
