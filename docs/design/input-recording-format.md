# Input Recording Format

Status: **Accepted with US-5.1** (DEC-61.1): writing; reading and playback (srs.fr.5.13 to 5.17) with US-5.4 and US-5.5; recovery of incomplete recordings (srs.fr.5.20, 5.27) with US-5.8. Focus-lost markers (srs.fr.5.10) came with US-5.3. Requirements: srs.fr.5.4, 5.12, 5.18, 5.19, 5.21. Code: `engine/core` (`InputRecorder`, `inputRecordingPath` in `engine/core/input_recording.hpp`; `readInputRecording`, `RecordedInputSource` in `engine/core/input_playback.hpp`). Layer: Engine.

An input recording holds the input actions one run consumed, tick by tick, so that the run can be replayed in windowed or headless mode (srs.fr.5.13). It is a UTF-8 text file with `\n` line ends.

## 1. Which runs are recorded

Every Play mode session and every headless run whose input source is the Playtest Agent writes one, whether or not telemetry is recorded (srs.fr.5.4). The run's host decides: it opens an `InputRecorder` at `inputRecordingPath(runsFolder, runNumber)`, which is `Runs/run-<n>.input` with the run number of srs.fr.7.12, and passes it to `Application` as `ApplicationConfig::inputRecorder`. The game loop records every completed tick and ends the recording when the run ends.

## 2. Example

```text
aegis-input-recording 1
build 0.1.0
scene Scenes/LevelOne.scene
seed 42
source keyboard
length 65                  
complete yes
entries
3 +MoveUp
executed 60
61 -MoveUp +Interact -Interact
executed 65
```

## 3. Header

The first eight lines, in this order. A value is the rest of the line after one space; line breaks inside a value are written as spaces.

| Line | Value |
| --- | --- |
| `aegis-input-recording <version>` | The format version, `1`. |
| `build` | The Aegis build that wrote it; the engine version unless the host names the build. |
| `scene` | The scene the run started with. |
| `seed` | The run's seed (srs.fr.7.5). |
| `source` | Where the ticks' input came from (srs.fr.5.11): `keyboard`, `none`, `agent`, `hand-written`, or `recording <file name> <content hash>`. |
| `length` | The run's length in ticks: the ticks executed at a normal end, `0` until then. The digits are padded with spaces to 20 characters, so the normal end writes them in place. |
| `complete` | `yes` after a normal end, `no` (padded to three characters) until then (srs.fr.5.18, 5.19). |
| `entries` | Ends the header. |

## 4. Entries and markers

After the header come two kinds of lines, in tick order:

- **An entry** for each tick that consumed at least one transition or focus-lost marker (srs.fr.5.12): the tick number, then the transitions in the order the tick consumed them, `+<action>` for down and `-<action>` for up. Action names are those of `inputActionName()`: `MoveUp`, `MoveDown`, `MoveLeft`, `MoveRight`, `Interact`. `focus-lost` at its place among them says that the keyboard was taken from the game (srs.fr.5.10): every held action ends there, without a released state; example: `12 +Interact focus-lost`. One action may go down and up several times in one tick. A tick without transitions has no entry, so a run with the source None has no entries.
- **A marker** `executed <n>`: the number of ticks executed so far (srs.fr.1.19). Everything before a marker is on disk.

## 5. Writing (srs.fr.5.18)

1. When the run starts, the header is written with `length 0` and `complete no`.
2. Each completed tick adds its entry, if it has one. Every 60 ticks executed, the entries since the last marker are written with a marker and flushed to disk, so at most 60 ticks are lost when the process stops.
3. At a normal end (the run finished or was stopped, Play mode stopped, or the window closed), the rest is written with a final marker, then `length` and `complete yes` are written in place.
4. A run that ends with a run error, or not at all, writes the final marker when it still can and keeps `complete no` (srs.fr.5.19); recovery reads it up to its last marker (srs.fr.5.27).
5. When a write fails, writing stops and the game loop logs one error naming the file and the tick; the run goes on (srs.fr.5.21).

## 6. Reading and playback (srs.fr.5.13 to 5.17)

`readInputRecording(path)` reads a recording that the Engine or a person wrote. It refuses the file, naming the line, when the header or a line isn't as above, an action is unknown, tick numbers don't increase, an entry is at or after `length`, or an action goes up while it isn't held at that point (`focus-lost` ends every held action).

A person who writes a recording gives `source hand-written`, the real `length` and `complete yes`. The padding of `length` and `complete`, the markers, and the last line end can be left out; blank lines between entries and `\r\n` line ends are accepted.

**Recovery (srs.fr.5.27).** A recording with `complete no` is Incomplete. Its committed prefix is played: the entries before the last marker that has its line end, with ticks below that marker's number. The length is that number, or 0 without a marker. Only the prefix is checked; what follows is ignored, and the file isn't changed. `playbackWarnings()` then also states how many entries were ignored (srs.fr.5.20).

`RecordedInputSource` plays it as the run's input source: each tick gets its entry's list, and a tick without an entry gets nothing, so held actions stay held. The tick equal to `length` releases every action still held with up transitions, which the playing run's own recording stores as that tick's entry; after it there is no more input. `endedAt()` gives that tick for the run's report. `playbackWarnings()` gives the warnings for the run's report when the build, scene or seed differ (srs.fr.5.14). A run that plays a recording names it with `playedRecordingSource()` in its own recording's `source`.

## 7. Versions

Version 1 is the format above. A reader refuses versions it does not know.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-30 | Created with US-5.1 (DEC-61.1) | claude-code (US-5.1) |
| 2026-12-23 | Focus-lost markers | claude-code (US-5.3) |
| 2026-12-24 | Reading and playback | claude-code (US-5.4) |
| 2026-12-24 | The end of a played recording | claude-code (US-5.5) |
| 2026-12-24 | Recovery of incomplete recordings | claude-code (US-5.8) |
