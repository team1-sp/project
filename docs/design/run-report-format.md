# Run Report Format

Status: **Accepted with US-7.2** (DEC-275.1). Requirements: srs.fr.7.7 to 7.12, 7.16, 5.14, 9.52. Code: `engine/headless` (`HeadlessRun`, `runReportText`, `allocateRunNumber`). Layer: Engine.

The test report says how one headless run ended. A host that gives `HeadlessRun` the project's Runs folder gets one per run, saved when the run ends.

## 1. Files in the Runs folder

| File | Content |
| --- | --- |
| `run-counter.txt` | The number of the last run. It is saved before the first tick, so a number is never given again, even after its run is deleted (srs.fr.7.12). |
| `run-<n>.json` | The test report of run n. |
| `run-<n>.input` | The input recording of run n, when the agent played it ([input-recording-format.md](input-recording-format.md)). |

- Without a counter the numbers go on after the highest `run-<n>.*` file.
- When the counter is damaged, no run starts, and the message names the file. A human writes the last number into it.
- One process at a time takes numbers from a folder. Two that start a run in the same moment could get the same number.
- A run that ended without a report (a crash, for example) keeps its number.

## 2. Fields

UTF-8 JSON, in this order:

| Field | Value |
| --- | --- |
| `format`, `version` | `"aegis-run-report"`, `1` |
| `run` | The run number |
| `startedAt` | UTC, `2026-12-24T18:30:05Z` |
| `outcome` | `Error`, `Stopped`, `Failure`, `Objective reached` or `Max ticks`. When the final tick met several end conditions, the first in this order (srs.fr.7.16). |
| `secondaryOutcomes` | The other end conditions the final tick met, in the same order |
| `error` | Only after an error: `message` and `tick`, the tick that failed |
| `ticksExecuted`, `lastTick` | Completed ticks, and the number of the last one (`null` when none completed) |
| `wallClockSeconds`, `ticksPerSecond` | Duration and average speed |
| `reachedObjectives` | Entity ids of the Objectives the player reached, in order |
| `warnings` | Warnings of a played recording (srs.fr.5.14) |
| `notes` | What a reader must know to judge the run: how the objective-seeking agent plans, and that the map bounds or its planning area were inferred (srs.fr.9.19, 9.26, 9.48) |
| `checkedBugClasses` | The bug classes that were looked for: `Missing collider`, `Out of bounds`. Without map bounds the second is not looked for (srs.fr.9.21). A class that is not listed says nothing about the run. |
| `bugs` | The bugs found, in order: `class`, `tick` (the first in which it was seen) and `entities` (their IDs). Each class and entity is listed once per run (srs.fr.9.8, 9.20). |
| `settings` | `scene`, `inputSource` (`None`, `Recording`, `Agent`), `inputRecording` (only for a recording), `agentStrategy` (only for the agent), `seed`, `maxTicks`, `stopOnObjective`, `stopOnFailure`, `recordTelemetry` |

`startedAt`, `wallClockSeconds` and `ticksPerSecond` differ between two runs that are otherwise the same. No system of the game sees them (R-6).

## 3. End conditions

- **Objective reached**: the tick created an event named `ObjectiveReached`. The event belongs to the game, not to the Engine, so its name identifies it (DEC-301.1).
- **Failure**: the tick logged an error through the run's `RunLog`. The host gives the same `RunLog` to the World and the physics, or their errors do not count. A bug that is found counts too.
- A condition whose setting is off neither ends the run nor appears in the report.

## 4. Versions

A new optional field keeps version 1. A changed or removed field raises it.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-12-24 | Created with US-7.2 (DEC-275.1) | claude-code (US-7.2) |
| 2026-12-24 | `notes` (US-9.6, DEC-304.1) | claude-code (US-9.6) |
| 2026-12-24 | `checkedBugClasses` and `bugs` are filled (US-9.4, DEC-302.1) | claude-code (US-9.4) |
