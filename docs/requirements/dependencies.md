# Story Dependencies

Which user stories block which (DEC-213.2). This file is the source of the GitHub "blocked by" links between story issues: `tools/sync_stories.py` adds every link listed here that GitHub lacks, never removes one, and reports links on GitHub that this file does not list. A story without an issue number is skipped until its issue exists; the run that creates an issue links it in the same run.

A row lists the stories that must be done before the story can be built or tested: a technical or functional prerequisite, not a preferred order. Stories without blockers have no row. `tools/check_requirements.py` (CI) checks that:

- every id is a story heading, and the graph has no cycle;
- no story is blocked by a story in a later milestone (Increment 1, then Increment 2, then Final Product), so an Increment 2 story never waits for a Final Product story and a planned story never waits for a later (`—`) one.

`tools/renumber_requirements.py` rewrites the ids here like every other `US-` reference. The Increment 1 rows were imported from the links set on GitHub when the backlog was planned (2026-12-10).

| Story | Blocked by | Reason |
| --- | --- | --- |
| US-1.2 | US-1.1 | existing GitHub link (Increment 1 plan) |
| US-1.3 | US-1.1 | existing GitHub link (Increment 1 plan) |
| US-1.4 | US-1.1 | existing GitHub link (Increment 1 plan) |
| US-1.5 | US-1.3 | numbers the ticks of the tick phases |
| US-2.2 | US-2.1 | existing GitHub link (Increment 1 plan) |
| US-2.3 | US-2.2 | existing GitHub link (Increment 1 plan) |
| US-2.4 | US-2.2 | existing GitHub link (Increment 1 plan) |
| US-2.5 | US-2.2, US-2.4 | data assets are component field values saved as files |
| US-2.6 | US-2.4, US-2.12 | prefabs are saved entity trees with stable identities |
| US-2.8 | US-2.1 | existing GitHub link (Increment 1 plan) |
| US-2.9 | US-2.3 | groups and orders registered systems |
| US-2.10 | US-2.1, US-3.3 | tags on entities; layer collision needs collisions |
| US-2.11 | US-2.4, US-2.12 | loads several scene files with unique entity IDs |
| US-2.12 | US-2.1 | existing GitHub link (Increment 1 plan) |
| US-2.13 | US-2.11 | persistent entities only exist across scene changes |
| US-2.14 | US-2.6 | propagates changes of a prefab to its instances |
| US-2.15 | US-2.8 | delivery rules of the event bus |
| US-2.16 | US-2.10 | built-in tags are tags |
| US-2.17 | US-2.15 | lifecycle of a delivered event |
| US-2.18 | US-2.4, US-2.12 | copies of saved scenes and entities get new identities |
| US-2.19 | US-2.6 | identity of prefab entities |
| US-2.20 | US-2.6, US-2.19 | a variant is a prefab based on another prefab |
| US-2.21 | US-2.17 | final status ends the event lifecycle |
| US-2.22 | US-2.7 | reloads the project scripts |
| US-2.23 | US-2.12 | runtime ID range of entity identity |
| US-2.24 | US-2.19, US-2.20 | identity rules for variants and structure changes |
| US-2.25 | US-2.15 | dispatch when systems or subscriptions change |
| US-2.26 | US-2.3 | when destroyed or disabled entities leave queries |
| US-2.27 | US-2.7 | cache of registered custom types |
| US-2.28 | US-2.19 | allocation of prefab-local IDs |
| US-2.29 | US-2.20 | loops through nesting and variants |
| US-2.30 | US-2.20 | rule for creating a variant |
| US-2.31 | US-2.8, US-2.19 | entity references inside prefab entities |
| US-2.32 | US-2.6 | instance whose prefab file is gone |
| US-2.33 | US-2.3 | checks the declared reads and writes of systems |
| US-2.34 | US-2.9, US-3.20 | sync systems outside system groups |
| US-2.35 | US-2.5, US-2.27 | data assets of unregistered types use the type cache |
| US-3.1 | US-2.2 | existing GitHub link (Increment 1 plan) |
| US-3.2 | US-3.1, US-2.3 | existing GitHub link (Increment 1 plan) |
| US-3.3 | US-3.2 | existing GitHub link (Increment 1 plan) |
| US-3.4 | US-3.2 | existing GitHub link (Increment 1 plan) |
| US-3.5 | US-3.2 | timing of motion writes against the physics step |
| US-3.6 | US-3.4, US-2.26 | disabled entities and components leave the physics world |
| US-3.7 | US-3.2 | local and world transforms of simulated bodies |
| US-3.8 | US-3.7 | limits of the transform model |
| US-3.9 | US-3.1 | mass of a dynamic body |
| US-3.10 | US-3.5 | motion writes from every phase |
| US-3.11 | US-3.7 | composition of local and world transforms |
| US-3.12 | US-3.7 | children follow parents through world transforms |
| US-3.13 | US-3.3 | merges collision contacts per entity pair |
| US-3.14 | US-3.12 | precedence of body and ECS transforms |
| US-3.15 | US-3.3 | raw notifications versus public collision events |
| US-3.16 | US-3.17 | runtime property edits apply in sync-in order |
| US-3.17 | US-3.5, US-3.6 | orders motion writes and enable changes in sync-in |
| US-3.18 | US-3.12, US-3.17, US-2.10 | scale and layer edits reach bodies in sync-in |
| US-3.19 | US-3.13 | touching sets of entity-pair events |
| US-3.20 | US-3.17 | sync-in and sync-out as visible systems |
| US-4.1 | US-2.3 | existing GitHub link (Increment 1 plan) |
| US-4.2 | US-4.1 | existing GitHub link (Increment 1 plan) |
| US-4.3 | US-4.2 | selects among cameras |
| US-4.4 | US-2.3 | Audio Source component played by a system |
| US-4.5 | US-4.3 | camera following of the selected camera |
| US-4.6 | US-4.5 | follow position when the target goes away |
| US-4.7 | US-4.6 | lost target versus no target |
| US-5.1 | US-1.1 | existing GitHub link (Increment 1 plan) |
| US-5.2 | US-5.1 | delivers key presses to input actions per tick |
| US-5.3 | US-5.1 | ignores keys without focus |
| US-5.4 | US-5.2 | records per-tick input in one format |
| US-5.5 | US-5.4 | end and interruption of input recordings |
| US-5.6 | US-5.1 | Input Map semantics of actions and bindings |
| US-5.7 | US-5.6, US-6.2 | gameplay with a removed default action |
| US-5.8 | US-5.5 | recovery of an interrupted recording |
| US-5.9 | US-5.1 | default bindings of the input actions |
| US-6.1 | US-2.3 | existing GitHub link (Increment 1 plan) |
| US-6.2 | US-5.1, US-6.1 | existing GitHub link (Increment 1 plan) |
| US-6.3 | US-3.3, US-6.1 | existing GitHub link (Increment 1 plan) |
| US-6.4 | US-2.7, US-2.8 | custom event types are project script types on the event bus |
| US-7.1 | US-1.2, US-5.4 | headless run mode reading recorded input |
| US-7.2 | US-7.1 | limits and report of a headless run |
| US-7.3 | US-7.5 | repeatability rules build on fixed ordering |
| US-7.4 | US-7.2 | start state and outcome precedence of a run |
| US-7.5 | US-7.1 | fixes ordering in headless runs |
| US-7.6 | US-29.1, US-9.18 | agent choice in the Headless Run dialog drives the agent bridge |
| US-7.7 | US-7.1 | content snapshot of a headless run |
| US-7.8 | US-7.2 | inputs listed in the run report |
| US-7.9 | US-7.3, US-7.8 | determinism guarantee lists the run inputs |
| US-7.10 | US-7.7, US-2.5 | content outside the snapshot, such as data assets |
| US-7.11 | US-29.2, US-2.9 | toggles during a running headless run |
| US-7.12 | US-7.1 | seed of a headless run |
| US-7.13 | US-7.2, US-28.2 | headless run of a built game |
| US-8.1 | US-1.3, US-2.8 | records events and samples every tick |
| US-8.2 | US-8.1 | recording switch and files |
| US-8.3 | US-8.2, US-7.1 | recording in each run type |
| US-8.4 | US-8.1 | lifecycle and cause records |
| US-8.5 | US-8.4, US-7.4 | run provenance and replay limits |
| US-8.6 | US-8.3, US-17.4 | Play mode recording records its start snapshot |
| US-8.7 | US-8.1 | measures recording cost |
| US-8.8 | US-8.1 | meaning of the recorded state at a tick |
| US-8.9 | US-8.8, US-2.21 | tick sample includes finalized events |
| US-8.10 | US-8.2 | schema record in each file |
| US-8.11 | US-8.4, US-3.1 | colliders in creation records |
| US-8.12 | US-8.2 | reading a file being written or failed |
| US-9.1 | US-9.18, US-7.2 | agent plays headless runs through the bridge |
| US-9.2 | US-9.1, US-12.5 | bug classes found in agent runs; tested with the injected bugs |
| US-9.3 | US-9.8, US-9.10 | strategies plan on the grid with the allowed inputs |
| US-9.4 | US-9.2 | rules of the bug checks |
| US-9.5 | US-9.3 | replanning of a strategy |
| US-9.6 | US-9.1 | planning grid of the agent |
| US-9.7 | US-9.3 | prerequisites and key transitions of a strategy |
| US-9.8 | US-9.6 | cells of the planning grid |
| US-9.9 | US-9.11 | outcome of a session under the run policy |
| US-9.10 | US-9.18 | observations and inputs through the bridge |
| US-9.11 | US-9.1 | stop policy of session runs |
| US-9.12 | US-9.2 | findings pipeline of detected bugs |
| US-9.13 | US-9.2 | disabled role components in the bug checks |
| US-9.14 | US-9.12 | groups findings across runs |
| US-9.15 | US-9.6 | collision model of the grid |
| US-9.16 | US-9.3 | follows the planned path |
| US-9.17 | US-9.16, US-9.8 | finishes the approach at the end of a path |
| US-9.18 | US-7.1, US-5.1 | agent sends input actions to a headless run |
| US-9.19 | US-9.18 | failures of the agent connection |
| US-10.1 | US-2.3, US-2.8 | graph of entities, components, systems and events |
| US-10.2 | US-10.1 | queries and exports the graph |
| US-10.3 | US-10.1, US-8.4 | recorded history in the graph |
| US-10.4 | US-10.3 | triggered edges from recorded writes |
| US-11.1 | US-11.2 | existing GitHub link (Increment 1 plan) |
| US-12.1 | US-12.2 | demo template holds the demo mechanics |
| US-12.2 | US-6.2, US-6.3 | existing GitHub link (Increment 1 plan) |
| US-12.3 | US-12.2 | Interact of the demo mechanics |
| US-12.4 | US-12.2 | Unlockable of the demo mechanics |
| US-12.5 | US-12.2 | flags inject bugs into the demo mechanics |
| US-12.6 | US-12.5 | injection of the flagged bugs |
| US-12.7 | US-12.6, US-8.4 | records applied flags in telemetry |
| US-13.1 | US-15.2 | Hub opens projects |
| US-13.2 | US-13.1 | Projects page of the Hub |
| US-13.3 | US-13.1 | Projects page actions |
| US-13.4 | US-13.3 | New Project from the Hub |
| US-13.5 | US-13.3 | loading a project opened from the Hub |
| US-13.6 | US-13.1, US-13.4 | Templates page creates projects from templates |
| US-13.7 | US-13.1, US-33.5 | Settings page; default AI settings |
| US-13.8 | US-13.2 | fixes a recent project entry |
| US-13.9 | US-13.4 | defaults of the New Project dialog |
| US-13.10 | US-13.3 | errors when opening a project |
| US-13.11 | US-13.7 | defaults of Hub settings |
| US-13.12 | US-13.6 | template import and duplicate |
| US-13.13 | US-13.4 | folder picker of the New Project dialog |
| US-14.2 | US-14.1 | existing GitHub link (Increment 1 plan) |
| US-14.3 | US-14.1 | docking of the main window panels |
| US-14.4 | US-14.3 | layouts of docked panels |
| US-14.5 | US-14.1, US-15.1 | empty project in the main window |
| US-14.6 | US-14.1 | shortcut focus rules of the main window |
| US-15.1 | US-2.4, US-14.1 | existing GitHub link (Increment 1 plan) |
| US-15.2 | US-15.1, US-28.1 | existing GitHub link (Increment 1 plan) |
| US-15.3 | US-15.5 | Unsaved Changes dialog and autosave |
| US-15.4 | US-15.6 | save failures in the save results |
| US-15.5 | US-15.7, US-15.2 | checks the unsaved item set before leaving |
| US-15.6 | US-15.7 | results of saving the unsaved item set |
| US-15.7 | US-15.1 | set of items with unsaved changes |
| US-15.8 | US-15.5, US-29.2 | leaving during a running headless run |
| US-16.1 | US-15.1 | existing GitHub link (Increment 1 plan) |
| US-16.2 | US-16.1, US-18.2 | undoable clipboard actions on selected entities |
| US-16.3 | US-16.1, US-18.2, US-23.1 | undoable delete and rename of selected entities and assets |
| US-16.4 | US-16.1 | scope of undo |
| US-16.5 | US-16.1, US-2.18, US-2.19 | undo across Save As and prefab changes |
| US-17.1 | US-19.2 | existing GitHub link (Increment 1 plan) |
| US-17.2 | US-14.1, US-1.4 | existing GitHub link (Increment 1 plan) |
| US-17.3 | US-17.2, US-29.1, US-31.3, US-33.1 | Headless opens F-07; AI button badge counts Bug Report findings |
| US-17.4 | US-17.2 | Play mode snapshot |
| US-17.5 | US-17.2, US-29.1, US-31.2 | one of Play, headless run and agent session at a time |
| US-17.6 | US-17.1 | gizmo with a multi-selection |
| US-18.1 | US-14.1, US-2.1 | existing GitHub link (Increment 1 plan) |
| US-18.2 | US-18.1 | existing GitHub link (Increment 1 plan) |
| US-18.3 | US-18.1, US-3.6 | row badges include missing required components |
| US-18.4 | US-18.1, US-21.1 | existing GitHub link (Increment 1 plan) |
| US-18.5 | US-18.2, US-2.6, US-4.3, US-33.1 | context menu actions: prefab, camera target, Ask AI |
| US-18.6 | US-18.4 | empty-area menu of the tree |
| US-19.1 | US-14.1, US-4.1 | existing GitHub link (Increment 1 plan) |
| US-19.2 | US-19.1, US-18.2 | existing GitHub link (Increment 1 plan) |
| US-19.3 | US-19.1 | overlays of the Scene view |
| US-19.4 | US-19.2, US-23.1 | drops assets from the Assets panel |
| US-20.1 | US-17.2, US-4.1 | existing GitHub link (Increment 1 plan) |
| US-21.2 | US-21.1, US-2.6, US-18.5 | Entity menu prefab and camera target actions |
| US-21.3 | US-21.1, US-19.4 | placement of new entities including drops |
| US-22.1 | US-18.2 | existing GitHub link (Increment 1 plan) |
| US-22.2 | US-22.1, US-2.2 | existing GitHub link (Increment 1 plan) |
| US-22.3 | US-22.2 | existing GitHub link (Increment 1 plan) |
| US-22.4 | US-22.3 | fields of built-in components |
| US-22.5 | US-22.2 | existing GitHub link (Increment 1 plan) |
| US-22.6 | US-22.3 | validity of edited fields |
| US-23.1 | US-14.1 | Assets panel |
| US-23.2 | US-23.1 | create and import in the Assets panel |
| US-23.3 | US-23.1, US-33.7, US-35.2 | asset menu: Ask AI context and delete confirmation |
| US-23.4 | US-23.1, US-4.1 | import settings and sprite slicing |
| US-23.5 | US-23.4 | Asset Inspector per type |
| US-23.6 | US-23.2 | create and import in Scripts |
| US-23.7 | US-23.4, US-5.6, US-5.9 | edits Input Map assets |
| US-23.8 | US-23.2 | checks imported files |
| US-23.9 | US-23.4 | sprite references when re-slicing |
| US-24.1 | US-14.1 | existing GitHub link (Increment 1 plan) |
| US-24.2 | US-24.1, US-33.7 | log entry menu with Ask AI context |
| US-25.1 | US-14.1, US-2.9 | Systems panel lists groups and order |
| US-25.2 | US-25.1 | stages in the Systems panel |
| US-25.3 | US-25.1, US-3.20 | engine systems in the Systems panel |
| US-26.1 | US-14.1, US-2.7 | Components panel lists registered types |
| US-26.2 | US-26.1, US-10.1, US-33.7 | type actions: graph, Ask AI context |
| US-26.3 | US-26.1 | New component script from the panel |
| US-27.1 | US-14.1 | Project Settings window |
| US-27.2 | US-27.1, US-3.4 | Physics tab edits physics settings |
| US-27.3 | US-27.1, US-5.6, US-5.9 | Input tab edits the Input Map |
| US-27.4 | US-27.1, US-4.3 | Rendering tab |
| US-27.5 | US-27.1, US-8.2 | Telemetry tab |
| US-27.6 | US-27.1, US-12.5 | Debug Flags tab |
| US-27.7 | US-27.1 | Preferences window |
| US-27.8 | US-27.1 | when settings apply |
| US-27.9 | US-27.8, US-17.4 | settings edits during Play mode |
| US-27.10 | US-27.9 | closing settings during Play mode |
| US-27.11 | US-27.2, US-27.3, US-27.4, US-27.5, US-27.7 | factory defaults of every tab |
| US-27.12 | US-27.3 | unique action names on the Input tab |
| US-28.1 | US-15.1 | existing GitHub link (Increment 1 plan) |
| US-28.2 | US-28.1 | existing GitHub link (Increment 1 plan) |
| US-28.3 | US-28.2 | existing GitHub link (Increment 1 plan) |
| US-28.4 | US-28.2 | existing GitHub link (Increment 1 plan) |
| US-29.1 | US-7.2, US-7.12 | Headless Run dialog sets limits and seed |
| US-29.2 | US-29.1 | run in progress |
| US-29.3 | US-29.2, US-7.4 | run history with outcomes |
| US-29.4 | US-29.1, US-15.1 | Save and Run in the run dialog |
| US-29.5 | US-29.4 | never-saved scenes in Save and Run |
| US-30.1 | US-8.2 | Telemetry panel recording switch |
| US-30.2 | US-30.1, US-8.7 | charts and timeline |
| US-30.3 | US-30.2, US-8.5, US-19.1 | replay in the Scene view |
| US-30.4 | US-30.1 | export of recordings |
| US-30.5 | US-30.3 | replay rules |
| US-30.6 | US-30.4 | export failures |
| US-31.1 | US-12.5 | Run menu debug flags |
| US-31.2 | US-9.1, US-29.1 | Playtest Agent setup and run |
| US-31.3 | US-31.2, US-9.12 | Bug Report lists findings |
| US-31.4 | US-29.3 | references to deleted runs |
| US-31.5 | US-31.3, US-9.12 | expected findings in the Bug Report |
| US-31.6 | US-31.2, US-29.4 | session scene; Save and Run choice |
| US-32.1 | US-10.1, US-14.1 | Semantic Graph panel |
| US-32.2 | US-32.1 | explores the graph |
| US-32.3 | US-32.1, US-10.2 | export from the panel |
| US-32.4 | US-32.3 | export failures |
| US-33.1 | US-14.1, US-11.2 | existing GitHub link (Increment 1 plan) |
| US-33.2 | US-33.1, US-11.1 | existing GitHub link (Increment 1 plan) |
| US-33.3 | US-33.2 | citations and suggestions in answers |
| US-33.4 | US-33.2 | existing GitHub link (Increment 1 plan) |
| US-33.5 | US-11.2 | existing GitHub link (Increment 1 plan) |
| US-33.6 | US-33.4, US-33.5 | context items and consent settings |
| US-33.7 | US-33.6, US-33.11 | consent of typed text and history categories |
| US-33.8 | US-33.7 | field-level classification |
| US-33.9 | US-33.5 | scope of AI settings |
| US-33.10 | US-33.3 | entity citations in answers |
| US-33.11 | US-33.6 | answer categories of denied data |
| US-34.1 | US-14.1 | Help menu |
| US-34.2 | US-14.1 | About and shortcut reference |
| US-35.1 | US-14.1 | dialog rules |
| US-35.2 | US-35.1 | delete confirmation dialog |
| US-35.3 | US-14.1 | toasts |
| US-35.4 | US-35.1 | Enter and Esc in dialogs |
| US-35.5 | US-35.4 | keyboard rule precedence |
| US-35.6 | US-8.5, US-30.3, US-31.3 | navigation to recorded entities opens replay |
| US-35.7 | US-35.6, US-30.5 | historical selection in replay |
| US-35.8 | US-35.6, US-30.2 | navigation during a run opens the Telemetry panel |
| US-35.9 | US-35.6 | navigation to a run's initial state |
| US-36.1 | US-2.5, US-23.2 | create and edit data assets |
| US-36.2 | US-2.14, US-2.20 | instance overrides and variants |
| US-36.3 | US-2.19 | Prefab Mode edits a prefab |
| US-36.4 | US-2.22 | hot reload in the Editor |
| US-36.5 | US-2.8, US-22.3 | entity reference fields in the Inspector |
| US-36.6 | US-25.1, US-2.9 | group management in the Systems panel |
| US-36.7 | US-27.1, US-2.10 | Tags and Layers tab |
| US-36.8 | US-2.15, US-14.1 | Event Bus panel |
| US-36.9 | US-2.11, US-18.1 | several scenes in the Hierarchy |
| US-36.10 | US-17.4, US-2.5, US-2.14 | assets during Play mode |
| US-36.11 | US-36.2, US-2.20 | variants in the Editor |
| US-36.12 | US-36.2 | apply of overrides |
| US-36.13 | US-36.5, US-2.31 | reference states in the Inspector |
| US-36.14 | US-36.2 | Replace Prefab |
| US-36.15 | US-23.2 | New Script destination |
| US-36.16 | US-36.12 | Apply All |
| US-36.17 | US-36.3, US-36.5 | references in Prefab Mode |
| US-36.18 | US-36.9 | no loaded scene |
| US-36.19 | US-36.7 | unique tag and layer names |
| US-36.20 | US-21.2, US-2.30 | Create Variant on a dragged instance |

## Prerequisites waiting for the milestone split

These prerequisites cross from Increment 2 to Final Product, so they are not rows yet (the check would refuse them). Each one is settled by moving a story between the two milestones in `stories.md`, then adding its row here:

- **US-29.4** Save and Run saves every item with unsaved changes (srs.fr.15.24, US-15.7) and reports the result as srs.fr.15.23 states (US-15.6). Suggested: move US-15.6 and US-15.7 (1 SP each) to Increment 2.
- **US-33.10** Entity citation navigation is only the navigation rule of srs.fr.35.20 (US-35.6), whose fallback opens telemetry replay (US-30.3). Suggested: move US-33.10 (1 SP) to Final Product.
- **US-18.5** Entity context menu: "Show in Semantic Graph" opens the Semantic Graph panel (US-32.1) and Delete shows F-02 (US-35.2). Suggested: move US-18.5 (5 SP) to Final Product, or plan it in part without srs.fr.18.26 and srs.fr.18.34.

Two crossings are kept the other way round, as the later story waiting for the earlier one: the Asset, Log entry, Component type and Graph nodes contexts of US-33.7 are tested when US-23.3, US-24.2, US-26.2 and US-32.2 add their "Ask AI" actions (rows of those stories), and "Select Entities" of US-31.3 uses the full rule of US-35.6 once that story is done (row of US-35.6).
