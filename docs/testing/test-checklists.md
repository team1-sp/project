# Test Checklists

Source: Senior Project Guide "Testing Checklist", extended with requirement IDs. Tick items by linking the test name (`[x] test name — file`). Items stay in this file; progress is also visible in tests.

## Game loop (ip.fr.1.*, srs.fr.1.1 to 1.18)

Tests are in `tests/unit/core/`.

- [x] Render frame order: collect input, due ticks, render, present (srs.fr.1.1) — `ApplicationTest.WindowedModeFrame_CollectsInputThenRunsDueTicksThenRendersThenPresents`
- [x] 60 ticks are 1.0 s at 30, 60, 120, 144 and 240 frames per second (ip.fr.1.2, srs.fr.1.2) — `FixedTimestep.OneSecondAtSteadyFrameRates_RunsExactly60Ticks`, `ApplicationTest.OneSecondAtSteadyFrameRates_RunsSixtyTicks`
- [x] At most 5 ticks per render frame, further whole ticks dropped, part of a tick kept (srs.fr.1.3, 1.4) — `FixedTimestep.FiveSecondSpike_RunsFiveTicksAndDropsTheRest`, `FixedTimestep.MoreThanFiveTicksDue_DropsWholeTicksAndKeepsThePart`
- [x] Slow-simulation warning at most once per second (srs.fr.1.4) — `FixedTimestep.TicksDroppedEveryFrame_WarnsOncePerSecond`
- [x] Tick counter starts at 0 and goes up after each completed tick; simulated time is the counter times 1/60 s (srs.fr.1.5, 1.6) — `ApplicationTest.DuringATick_TickCounterIsThatTicksNumber`, `ApplicationTest.HeadlessSixtyTicks_SimulatedTimeIsOneSecond`
- [x] Headless: no window, no rendering, stops at the maximum number of ticks (ip.fr.1.4, srs.fr.1.7, 7.1, 7.7) — `ApplicationTest.HeadlessMode_RunsMaxTicksWithoutWindowOrRendering`, `Sandbox.HeadlessRun_ExitsCleanly`
- [x] Closing the window ends the run with exit code 0 and releases the window (ip.fr.1.3, srs.fr.1.10) — `ApplicationTest.WindowClosedByUser_RunReturnsZeroAndShutdownClosesWindow`
- [x] A render frame with no tick due still renders and presents the last completed tick (srs.fr.1.15) — `ApplicationTest.FrameWithNoTickDue_StillRendersAndPresents`, `ApplicationTest.RenderFrame_SeesOnlyCompletedTicks`
- [x] Every tick runs the seven tick phases in their fixed order, in headless and windowed mode (srs.fr.1.12) — `TickPhases.*`, `ApplicationTest.HeadlessTick_RunsTheSevenPhasesInOrder`, `ApplicationTest.WindowedModeTick_RunsTheSevenPhasesInOrder`, `Sandbox.HeadlessRun_RunsSevenPhasesPerTick`
- [x] With the same input source, headless and windowed mode give the simulation identical phases, ticks and input states (srs.fr.1.12, 1.13, R-6) — `ApplicationTest.SameInputSource_HeadlessAndWindowedModeRunIdenticalPhases`
- [x] A phase that throws a run error ends its tick; later phases do not run (srs.fr.1.11, 1.12) — `ApplicationTest.PhaseThrowsRunError_LaterPhasesOfThatTickDoNotRun`
- [x] Each tick gets the input action state of its source, built by srs.fr.5.6 before phase 1 and unchanged during the tick; keyboard transitions of frames without a tick go to the next tick; headless uses None; another source makes the keyboard ignored (srs.fr.1.14, 5.5, 5.7, 5.11, 7.3) — `InputActionState.*`, `KeyboardQueue.*`, `NoInputSource.*`, `ApplicationTest.InputState_IsTheSameInEveryPhaseOfATick`, `ApplicationTest.HeldAction_StaysHeldInTicksWithoutTransitions`, `ApplicationTest.KeyboardTransitionsOfFramesWithoutTick_GoToTheNextTick`, `ApplicationTest.FrameWithSeveralTicks_OnlyTheFirstTickGetsTheKeyboardTransitions`, `ApplicationTest.WindowedModeWithAnotherSource_IgnoresTheKeyboard`, `ApplicationTest.HeadlessWithoutSource_TicksGetNoInput`
- [x] Key presses reach exactly one tick through the Input Map, also a tap within one render frame (srs.fr.1.14, 5.1, 5.5, 5.6) — `ApplicationTest.KeysOfARenderFrame_ReachTheNextTickAsInputActions`, `ApplicationTest.KeysTappedWithinAFrame_ReachExactlyOneTick`
- [x] Losing keyboard focus or capture ends held actions without a released state; keys already down when it returns are ignored until they go up; the recording holds the marker (srs.fr.5.8 to 5.10) — `ApplicationTest.WindowFocusLostAndReturned_HeldActionEndsWithoutARelease`, `ApplicationTest.HostTakesTheKeyboard_HeldActionEndsWithoutARelease`, `KeyTranslator.KeyDownWhenTheKeyboardReturns_IsIgnoredUntilItGoesUp`, `InputRecordingTest.FocusLostMarker_IsWrittenInItsPlace`
- [x] Unrecoverable run error: message and tick logged, run stops at that tick, non-zero exit code, outcome Error (srs.fr.1.11) — `ApplicationTest.HeadlessTickThrowsRunError_RunStopsAtThatTickWithOutcomeError`, `ApplicationTest.RunError_LogsMessageAndTickNumber`, `ApplicationTest.WindowedModeTickThrowsRunError_StopsWithoutRenderingThatFrame`, `Sandbox.RunError_ExitsNonZero`, `Sandbox.RunError_LogsMessageAndTick`
- [ ] Editor Play mode: a run error Error-Pauses at that tick, Pause and Step disabled until Stop (srs.fr.1.11, 24.6) — needs Play mode (US-17.2)
- [x] Command-line run options `--headless`, `--max-ticks` (default 10 000), `--seed`, `--input-recording`; an invalid or unknown option is refused with an error naming it and no tick runs (srs.fr.1.8, 7.32, 7.33) — `RunOptions.*`, `Sandbox.HeadlessWithoutMaxTicks_RunsTenThousandTicks`, `Sandbox.InvalidSeed_ExitsNonZeroWithoutTicks`
- [ ] Standalone window size and fullscreen from the project's Rendering settings (srs.fr.1.9, 27.23) — `WindowConfig::fullscreen` exists and reaches the window factory (`ApplicationTest.WindowConfigGiven_FactoryReceivesIt`); the settings need projects
- [x] A pause takes effect at the next tick boundary, also from inside a tick; whole ticks due are dropped and the part of a tick is kept (srs.fr.1.16, 24.6) — `ApplicationTest.PauseRequestedDuringATick_NoFurtherTickStarts`, `ApplicationTest.PauseAndResume_DiscardWholeTicksKeepTheFractionAndSimulateNoPausedTime`
- [x] While paused no real time is added and no slow-simulation warning is logged (srs.fr.1.17) — `ApplicationTest.WhilePaused_LongFramesRunNoTickAndDoNotWarn`
- [x] Resume measures real time from the moment of resuming and continues from the kept fraction (srs.fr.1.18) — `ApplicationTest.PauseAndResume_DiscardWholeTicksKeepTheFractionAndSimulateNoPausedTime`, `ApplicationTest.ResumeDuringAFrame_PausedPartOfTheNextFrameTimeIsNotSimulated`, `FrameClock.SinceFrameStart_IsTheTimeSinceTheLastMeasurement`
- [x] Step while paused runs exactly one tick per step without changing the accumulator (srs.fr.17.14, 1.17) — `ApplicationTest.StepWhilePaused_RunsExactlyOneTickAndLeavesTheAccumulator`, `ApplicationTest.TwoStepsInOneFrame_RunTwoTicks`, `ApplicationTest.StepReachesMaxTicks_RunEndsWithMaxTicks`
- [x] Step and resume do nothing while running; a headless run cannot pause; a new run starts unpaused — `ApplicationTest.StepOrResumeWhileRunning_ChangeNothing`, `ApplicationTest.HeadlessRunOrNoRun_CannotBePaused`, `ApplicationTest.SecondRun_StartsUnpaused`
- [ ] Editor Pause, Step and Ctrl+Shift+P / Ctrl+Alt+P in Play mode (srs.fr.17.12 to 17.14) — needs Play mode (US-17.2)

## ECS (ip.fr.2.*)

- [ ] Entity creation returns unique IDs (2.1)
- [ ] Entity deletion removes it from queries; stale handle detected (2.1)
- [ ] Component add / remove (2.2)
- [ ] Component read / modify (2.2)
- [ ] System selects the correct entities for its query (2.4) — e.g. MovementSystem selects Player/Enemy, not Wall/Door
- [ ] Systems run once per frame in defined, repeatable order (2.3)
- [ ] Query iteration order deterministic
- [ ] Structural change during iteration is safe/deferred

## Console (srs.fr.24.1 to 24.11)

Tests are in `tests/unit/editor/console_model_test.cpp` and
`tests/unit/core/application_test.cpp` and run in the headless preset.

- [x] Canonical entries preserve Info/Warning/Error, complete message, optional tick, stack,
  source and entity in insertion order; counts appear in the toolbar model and tab label
  (24.1, 24.2) — `ConsoleModel.AddingSeveritiesAndOptionalTicks_PreservesEntriesAndCounts`
- [x] Clear resets entries, counters, selection and status; Clear on Play follows its toggle
  (24.3, 24.4) — `ConsoleModel.Clear_RemovesEntriesResetsCountsSelectionAndStatus`,
  `ConsoleModel.PlayStarted_ClearOnPlayOnClearsAndOffPreservesEntries`
- [x] Collapse groups full structured equality only and does not mutate entries (24.5) —
  `ConsoleModel.CollapseOn_GroupsOnlyEntriesWhoseEveryStructuredFieldIsIdentical`
- [x] Error Pause uses `Application::requestPause()`, triggers once per Play run, completes the
  error tick and drops the frame's remaining ticks (24.6) —
  `ConsoleModel.ErrorPause_OnlyFirstTickedErrorOfEachPlayRunRequestsPause`,
  `ApplicationTest.ConsoleErrorPause_FirstErrorPausesAtItsTickBoundary`
- [x] Independent severity filters and case-insensitive substring search are non-destructive
  (24.7, 24.8) — `ConsoleModel.SeverityFilters_AreIndependentAndDoNotDeleteEntries`,
  `ConsoleModel.Search_IsCaseInsensitiveSubstringAndEmptySearchShowsAll`
- [x] Selection exposes the complete message, tick and stack trace (24.9) —
  `ConsoleModel.Selection_ExposesCompleteMessageTickAndStackTrace`
- [x] Double-click actions send the exact source/line and entity to injected interfaces (24.10,
  24.11) — `ConsoleModel.Activation_RequestsExactSourceAndEntityThroughInjectedInterfaces`,
  `EntityNavigation.NavigateTo_SelectsTheEntityForOtherEditorPanels`

## Physics via adapter (ip.fr.3.*)

- [ ] Dynamic body is affected by gravity (3.3)
- [ ] Static body does not move (3.2)
- [ ] Kinematic body moves only by code (3.2)
- [ ] Collider produces a collision (3.2)
- [ ] Collision event generated with correct entity IDs (3.6)
- [ ] Raycast finds the correct entity / none (3.7)
- [ ] Fixed timestep consistent: two runs with the same inputs give identical trajectories (1.2)
- [ ] Entity↔body mapping correct both ways (3.4)
- [ ] Write-back: PositionComponent == body position after Step (3.5)
- [ ] DestroyBody on entity destruction leaves no orphan body
- [x] A handler that destroys or disables an entity in the PhysicsSyncOut dispatch: every event of the step still finds it, later handlers see it disabled, its body goes or is disabled in the next sync-in (srs.fr.2.117, 2.118)
- [x] Late notifications of replaced shapes change nothing; under random changes every pair begins and ends in turn, the same in every run (srs.fr.3.62)
- [x] A shape recreated or moved to another layer publishes nothing itself, and nothing while the pair touches through another collider (srs.fr.3.56)
- [x] One Begin and one End per entity pair with several colliders, contacts and sensors apart, none for pairs the adapter removes (srs.fr.3.53, 3.54)
- [x] Mass data: the RigidBody mass, the shapes' centre and scaled inertia; tiny shapes give a box around them (srs.fr.3.46)
- [x] Colliders follow the world scale: sizes absolute, circle by the larger axis, offsets and polygon vertices mirrored by a negative scale (srs.fr.3.40)
- [x] Reparenting in the Hierarchy or from a system keeps the world position, rotation and scale (srs.fr.3.41)
- [x] A reparent that needs a local scale below 0.001 is refused; entering or leaving the approximate case logs a warning (srs.fr.3.43, 3.45)
- [ ] By hand: the warning badge in the Hierarchy and the Inspector, and the toast of a refused drop (srs.fr.3.43, 3.45)
- [x] The Inspector shows and takes rotations in degrees, the component stores radians (srs.fr.3.38)
- [x] A Position or Velocity write or a push from phases 1 and 2, or their handlers, acts in the same tick's step; a later one in the next tick's; a kinematic body keeps its Velocity (srs.fr.3.27, 3.28)
- [x] A new scale of an ancestor resizes the shapes below it; a new layer keeps the allowed touching pairs and drops the others without an End event (srs.fr.3.60, 3.61)
- [x] Every kind of change in one tick reaches the adapter step by step in the defined order; what a write or push can do is decided by the body after step 8 (srs.fr.3.58, 3.59)
- [x] Mass, gravity scale, damping, fixed rotation, friction and restitution changed in a run act from the next step, also on sleeping and disabled bodies; the mass survives every other change (srs.fr.3.57)
- [x] Static and kinematic children follow a moving ancestor without drift; dynamic children stay at once, without a pending write; a child's own pending write wins (srs.fr.3.50 to 3.52)
- [x] World transforms follow the formula for every sign of the parent's scale and are the same in the Editor, renderer and physics (srs.fr.3.49)
- [x] The physics synchronization systems join no group and run whatever system or group is disabled (srs.fr.2.128)
- [x] PhysicsSyncIn sees the writes of every system and handler of its phase; systems of the PhysicsSyncOut phase see that tick's results, whatever the manual order (srs.fr.3.47, 3.48)
- [x] A disabled collider has no shape, all colliders disabled stop the body, a disabled RigidBody is static; enabling brings back shape, velocity, type and mass (srs.fr.3.30 to 3.33)
- [x] Adding a component adds what it needs with an Info message; a system cannot remove a component another one needs (srs.fr.3.35, 3.36)
- [x] A disabled body does not move, collide, get hit by a raycast or publish an End event; enabled again it keeps its position and velocity (srs.fr.2.117, 3.29)

## Rendering data (ip.fr.4.*)

- [ ] Sprite drawn at the entity's PositionComponent (4.1)
- [ ] Sprite position equals physics body position (3.5 + 4.1)
- [ ] Door sprite matches DoorState (open/closed) (4.2)
- [ ] RenderSystem does not modify simulation state (4.3) — compare state hash before/after
- [ ] Camera follows selected entity (4.4, should)
- [ ] Simulation continues when rendering is disabled (7.1)

## Gameplay (ip.fr.6.*)

- [ ] Movement input updates VelocityComponent (6.1)
- [ ] Key pickup adds to Inventory (6.2)
- [ ] Door opens with key + Interact in range → DoorOpenedEvent, IsOpen=true (6.3)
- [ ] Door stays closed without key → DoorOpenFailedEvent (6.4)
- [ ] Goal reached → GoalReachedEvent (6.5)
- [ ] Physics code never decides door state (6.6) — review check

## Integration chain

- [ ] Input → ECS → Physics → ECS → Rendering: each link asserted separately
- [ ] Walk right into wall: velocity set → body moves → collision event → position stops → render data matches

## Headless (ip.fr.7.*)

- [ ] No window and no render function invoked (7.1)
- [ ] Accepts agent input stream (7.2)
- [ ] Same results as windowed mode for identical inputs (7.3)
- [ ] Run limited by max frames or terminated by goal/failure event (7.4)
- [ ] Test report produced (outcome, frames, bugs) (7.5)

## Telemetry (ip.fr.8.*, srs.fr.8.*)

- [ ] Every sampled tick has the ticked fields only, as the state after the tick (8.1, 8.3)
- [ ] Every Nth tick from tick 0 and the last completed tick are sampled, also after a run error (8.6)
- [ ] Every event is recorded with its publication tick and gets its dispatch tick, whatever N (8.2, 2.80)
- [ ] A subscription ended during a dispatch still receives the rest of it, and nothing after it (2.115)
- [ ] An event over the 10,000 of a tick is dropped with the reason "limit", and the tick logs one error (2.79)
- [ ] Every creation, destruction and enabled-state change is recorded with who asked for it, from the initial state on (8.18)
- [ ] Every `ctx.set()` in an event handler is recorded with its event, order and old and new values (8.19)
- [ ] The records of a tick have one order with the sample last, and the initial state is "Start", before tick 0 (8.26, 8.27)
- [ ] Tick time and telemetry phase time are totalled for every completed tick (8.7)
- [ ] A run computes the same with and without recording (R-6)
- [ ] Recording can be switched off (ip.fr.8.5); off ⇒ no overhead/alloc
- [ ] Export file matches documented schema (ip.fr.8.4)
- [ ] Overhead ≤ 10% (ip.nfr.1.3)

## Bug detection (ip.fr.9.*, 12.2)

- [ ] `B-NO-COLLIDER`, `B-DOOR-NO-KEY`, `B-GOAL-UNREACHABLE`, `B-OUT-OF-BOUNDS` each detected with class, frame, entity IDs
- [ ] Clean build: zero detections (no false positives)

## Semantic graph (ip.fr.10.*)

- [ ] Nodes for entities, components, systems, events (10.1)
- [ ] Edges: has, reads/writes, collidedWith, triggered (10.2)
- [ ] Built from telemetry only (10.3)
- [ ] Query interface answers the acceptance sketch (10.4)
- [ ] 10,000-frame recording processed < 60 s (ip.nfr.1.4)

## AI assistant (ip.fr.11.*)

- [ ] Answers "Why did the door not open?" with cited frames/entities (11.2, 11.3)
- [ ] Says "unavailable" when evidence is missing (11.5)
- [ ] Never modifies engine/source (11.6)
- [ ] No external transmission unless enabled (ip.nfr.2.1)
- [ ] Response time target (ip.nfr.1.5)
- [x] Read-only public boundary and manual text suggestions (srs.fr.11.8–11.9) —
  `ReadOnlyAssistantTest.DesignSuggestion_IsManualTextAndCannotMutateGraphOrProjectFiles`
- [x] Configured answers use AgentBridge (srs.fr.11.10) —
  `ReadOnlyAssistantTest.ConfiguredQuestion_RoutesOnlyThroughAgentBridgeAndPersistsReply`
- [x] Cancellation before, during and after an answer is safe and idempotent (srs.fr.11.11) —
  `ReadOnlyAssistantTest.Cancel*`
- [x] Versioned user-local chats round-trip messages, citations and data categories and reject bad
  data safely (srs.fr.11.12) — `ChatStoreTest.*`
- [x] Service address forms, port bounds and previous-valid retention (srs.fr.33.28) —
  `ServiceAddressValidation.*`, `AiPrivacySettingsTest.InvalidAddress*`
- [x] Model discovery states, identifier preservation, send-disabled reason and stale responses
  (srs.fr.33.29) — `AiPrivacySettingsTest.*List*`, `*Stale*`
- [x] Five-second health deadline, serving latency and specific failures (srs.fr.33.30) —
  `AiPrivacySettingsTest.TestConnection*`, `*HealthRequest*`
- [x] Default-off, category-specific confirmation/cancellation and Ask-before-send persistence
  (srs.fr.33.31–33.33) — `AiPrivacySettingsTest.Privacy*`, `*AskBeforeEverySend*`
- [x] Per-user project settings round trip outside shared settings —
  `AiPrivacySettingsTest.ProjectSettingsRoundTripUsesUserLocalSettingsArea`
- [x] The AI service is offline on open and after an address change, is checked at once, and goes
  offline when a check or a question fails as unreachable or too slow (srs.fr.33.21) —
  `AiPrivacySettingsTest.Service*`, `*AddressChangeGoesOffline*`, `*UnreachableQuestion*`,
  `Kinds/UnreachableAnswerTest.*`
- [x] Offline, no way of sending sends anything, and the question and chips stay (srs.fr.33.22) —
  `QuestionConsentTest.Offline*`
- [x] Source code and telemetry are asked about separately and listed exactly; Allow Once, Always
  Allow, Deny and closing the dialog (srs.fr.33.23–33.27) — `QuestionConsentTest.*`,
  `DataConsentTest.*`
- [x] Natural-language questions with attached context items through the chat-facing API, routed
  over AgentBridge with fakes (srs.fr.11.1) — `GroundedAssistantTest.Ask_*`
- [x] State answers from Semantic Graph and run records, e.g. why an unlock failed (srs.fr.11.2) —
  `GroundedDiagnosis.UnlockFailedEvent_*`, `GroundedDiagnosis.SampledChange*`
- [x] Debug flags of srs.fr.12.9–12.12 named as the cause only when applied, recorded and exercised;
  not applied, not recorded, not exercised and unobservable cases say so (srs.fr.11.3) —
  `GroundedDiagnosis.*Applied*`, `GroundedDiagnosis.*NotApplied*`, `GroundedDiagnosis.*NotExercised`,
  `GroundedDiagnosis.*RecordingOff*`, `GroundedDiagnosis.*Unobservable*`
- [x] State, entity and source citations are typed, round-trip, keep Start distinct from tick 0 and
  are validated against retrieved evidence (srs.fr.11.4) — `GroundedCitation.*`, `EvidenceCheck.*`,
  `GroundedAssistantTest.Ask_RemovesModelCitationsNotBackedByEvidence`
- [x] Only listed `Scripts/` files are read, with content hashes (srs.fr.11.5) —
  `ContextAssemblyTest.SourceCode_*`, `ScriptsFolderReader.*`, `ContentHash.*`
- [x] Only the question, consent-allowed earlier messages and attached items are used; disallowed
  context is refused before sending (srs.fr.11.6) — `ContextAssemblyTest.*`,
  `GroundedAssistantTest.Ask_UnauthorizedContext*`, `GroundedAssistantTest.Ask_EarlierMessages*`
- [x] Missing evidence is named and hypotheses are labelled (srs.fr.11.7) —
  `GroundedDiagnosis.NoAttachedEvidence_*`, `GroundedDiagnosis.*Hypothesis`
- [x] Answering leaves project files byte-identical (read-only, srs.fr.11.8) —
  `GroundedAssistantTest.Ask_WithScriptsFolderReader_IsReadOnlyOutsideUserLocalChat`
- [x] Selection carries every selected entity's tag, layer, parent, children and described components,
  or the selected event or finding as telemetry (srs.fr.33.34) — `SelectionGraphTest.*`,
  `ContextAssemblyTest.Selection_*`, `AssistantContextProvider.SeveralSelectedEntities_*`
- [x] Last run keeps the report, findings, header, schema and creation records whatever the tick range,
  which the chip can change (srs.fr.33.35) — `ContextAssemblyTest.LastRun_*`,
  `AssistantChatTest.RunTicks_*`
- [x] Graph takes the focus first, then by distance and node ID, at most 500 nodes, and shows how many
  were left out (srs.fr.33.36) — `GraphNeighbourhood.*`, `ContextChipSet.GraphChip_*`
- [x] Source code lists the scripts that define the selection's types, and none without a selection;
  only project scripts can be added (srs.fr.33.37) — `ScriptDefinitionsTest.*`,
  `AssistantContextProvider.SourceCode_*`, `AssistantChatTest.SourceFiles_*`
- [x] Over 200 KB of source disables Send and shows the size and the limit (srs.fr.33.38) —
  `AssistantChatTest.SourceFilesOverTheLimit_*`, `AssistantChatPanelTest.SourceFilesOverTheLimit_*`
- [x] A clicked chip shows exactly what it adds (srs.fr.33.39) — `AssistantChatGroundedTest.Preview_*`,
  `AssistantChatPanelTest.Clicking*`
- [x] A denied category leaves none of the new records (srs.fr.33.40) —
  `DataConsentTest.WithoutTelemetry_NoSelectedRecord*`
- [x] Each sent question shows what it sent, also in a reopened chat (srs.fr.33.43) —
  `GroundedAssistantTest.Ask_KeepsWhatWasSent*`, `AssistantChatGroundedTest.SentRequest_*`,
  `AssistantChatPanelTest.ShowWhatWasSent_*`
- [x] The typed text is sent as typed and labelled as the user's own (srs.fr.33.44); Preview Request
  equals what is sent and what Show what was sent shows (srs.fr.33.47) —
  `QuestionConsentTest.PreviewRequest_*`, `AssistantChatPanelTest.PreviewRequest_*`
- [x] A reopened chat and a new service address ask again (srs.fr.33.45, 33.46, 33.48, 33.49) —
  `QuestionConsentTest.ReopenedChat_*`, `QuestionConsentTest.NewServiceAddress_*`,
  `ContextAssemblyTest.History_*`, `AiPrivacySettingsTest.AddressChangeTurnsBoth*`
- [x] Asset, Log entry, Component type and Graph nodes contents and categories (srs.fr.33.50–33.53) —
  `DataConsentTest.Asset_*`, `DataConsentTest.GraphNodes_*`, `DataConsentTest.*LogEntry*`,
  `SelectionGraphTest.ComponentType_*`
- [x] AI and Privacy settings are the user's own in each project, and a new project starts with their
  default address (srs.fr.33.57) — `AiPrivacySettingsTest.NewProject_*`,
  `AiPrivacySettingsTest.Settings_*`, `EditorPreferences.DefaultAiServiceAddress_*`
- [ ] The Hub edits the default AI service address (srs.fr.13.62), once the Hub exists
- [x] Each field is source code, telemetry or neither, and only the fields of a denied category are
  left out (srs.fr.33.54, 33.55) — `FieldClassificationTest.*`, `DataConsentTest.LogEntry_*`
- [x] Earlier messages are kept or left out whole, without their attachments (srs.fr.33.56) —
  `DataConsentTest.History_*`, `ContextAssemblyTest.History_*`
- [x] Citation chips name a tick, Start, an entity or a file and line, and lead there; missing runs,
  entities and files and changed files say so (srs.fr.33.13–33.16) — `CitationNavigationTest.*`,
  `AssistantAnswerPanelTest.CitationChip_*`
- [x] Missing information is a card that says what to record (srs.fr.33.17) — `AnswerBlocks.*`,
  `AssistantAnswerPanelTest.MissingInformation_*`
- [x] A suggestion is a card with Copy and Dismiss, and nothing applies it (srs.fr.33.18) —
  `AnswerBlocks.*`, `AssistantAnswerPanelTest.Suggestion_*`
- [x] Copy, and votes kept only in the user's local area (srs.fr.33.19, 33.20) —
  `AssistantAnswerPanelTest.Answer_*`, `AssistantChatTest.Vote_*`, `AssistantChatTest.Feedback_*`,
  `ChatStoreTest.Feedback_*`
- [ ] A state citation opens the Telemetry panel (srs.fr.33.14), once that panel exists
- [ ] By hand in the Editor: chip previews, the file list, Show what was sent, citations and cards

## Performance (ip.nfr.1.*) — reference hardware `[TBD]`

- [ ] ≥ 60 FPS average with up to 200 entities, windowed mode (1.1)
- [ ] ≥ 600 simulation steps/s headless, demo game (1.2)
