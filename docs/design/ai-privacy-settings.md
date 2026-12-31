# AI Service and Privacy Settings

Status: **implemented for US-33.5** (srs.fr.33.28–33.33) and **US-33.4** (srs.fr.33.21–33.27).

## Contract

The feature is split at the window boundary:

- `AiPrivacySettingsController` owns validation, state transitions, request generations,
  connection/model presentation state and immediate persistence. It has no Dear ImGui dependency.
- `MainWindowView::drawProjectSettings()` renders the AI and Privacy tab and forwards user actions
  to the controller. It does not call gRPC or make policy decisions.
- `IAiServiceRequestRunner` is asynchronous. `AgentBridgeRequestRunner` runs the address-bound
  `AgentBridge` operations off the UI thread; tests enqueue responses explicitly and in any order.
- `AgentBridge` remains the transport-neutral service seam. It now exposes `checkHealth(timeout)`
  and `listModels(timeout)` in addition to #72's answer stream. The optional gRPC target owns
  `grpc.health.v1.Health/Check`, `ListModels` protobuf mapping and status translation.

Every request carries a monotonically increasing identifier and the validated address. The
controller applies a completion only when both still match the newest request for that operation.
Changing the address invalidates both generations, clears the selected model and connected state,
and turns off both address-bound sharing permissions.

## Address and model state

`isValidServiceAddress()` accepts DNS host names, four-octet IPv4 and bracketed IPv6 followed by a
decimal port from 1 through 65 535. An invalid focus-loss commit leaves the last validated address
in use and exposes exactly `Address must be host:port`.

Opening the tab requests models with a five-second deadline. A successful health check also requests
models. Successful lists replace the presentation list and preserve only a selected identifier still
present; display names are never persisted. Empty, failed and unselected states remain distinct.
The settings model exposes `sendingEnabled()` and `sendDisabledReason()` (`Select a model`) for the
assistant sending pipeline.

Health failures are presented as `Address not valid`, `Service not reachable`, `Deadline exceeded`,
`Service not serving`, or `<gRPC status>: <message>`. A serving response presents
`Connected · N ms`; the injectable request-runner clock supplies `N`.

## Privacy and persistence

Source-code sharing, telemetry sharing and Ask before every send default off. Enabling either data
category creates a category-specific confirmation without changing the saved value; confirming
changes that category only, while cancellation changes neither. `AiPrivacySettings` implements
#72's read-only `DataTransmissionPolicy` and exposes `requiresConsent(category)`, which the
per-question consent below reads.

`AiPrivacySettingsStore` writes only the validated address, model identifier and three booleans as
`AEGIS_AI_PRIVACY 1` under:

```
<user-local-project>/settings/ai-privacy.settings
```

The user-local project area is injected, so this store cannot select shared/version-controlled
project settings. It stores no provider key, token or credential. Replacement uses temporary and
backup files; missing files load caller-supplied new-project defaults.

## Service state (US-33.4)

`isServiceConnected()` is the state the panel's dot, the status bar and sending use. It is false
when the project opens and after the Service address changes; `projectOpened()` and a committed new
address start the health check themselves. A SERVING answer makes it true. A failed check, or
`reportUnreachable(address)` for a question that ended with `Unavailable` or `DeadlineExceeded`,
makes it false. `connectionState()` stays the state of the last Test Connection, so a running check
does not take a connected service offline, and a failure from an old address is ignored.

## Per-question consent (US-33.4)

`ConsentingQuestionSender` (`question_consent.hpp`) is the only way from the chat to the AI service:

1. Offline: show the toast `AI service unavailable`, send nothing, keep the question and its chips.
2. Assemble the question's context once. Nothing is sent while assembling.
3. For source code, then telemetry: `discloseCategory()` lists what the context holds of it. None:
   go on. `requiresConsent()` false: allow it. Otherwise `request()` is the dialog to draw.
4. Allow Once allows the category for this question, Always Allow also turns on its Allow sending
   setting, Deny removes its data with `withoutCategory()`, and ✕ or Esc sends nothing.
5. `ServiceQuestionSender` sends that same context to the current address and model.

The dialog, the removal and the request all use the context of step 2, so a file or run that
changes while the dialog is open is never sent unseen. `QuestionDataPolicy` denies a category until
it is allowed, and `ReadOnlyAssistant` checks it again before the request leaves. After a Deny the
answer starts with "Note: telemetry was not sent, so this answer may be limited.", which is stored
with the chat.

`ConsentDialog` draws F-11. Keyboard navigation is off in it, so Enter presses no button
(srs.fr.35.15), and its buttons wait 0.4 s after it opens, so a double click on the source code
dialog cannot answer the telemetry dialog that follows it.

## What a question contains (US-33.6)

Clicking a context chip shows the exact text it adds. Every sent question has Show what was sent: its
items, files, tick ranges and sizes, also after the chat is reopened. The record stays in the user's
area of the project beside the chat and contains what was sent, so also source code and telemetry the
user allowed. Denying a category removes it before the record is made
([architecture](../architecture/ai-assistant-layer.md), §12).

Consent works field by field (US-33.8). A bug finding whose description names `door.cpp` is telemetry
and that description is also source code: with telemetry allowed and source code denied, the finding
is sent without its description. The consent dialog lists each such text.

## Preview Request (US-33.7)

Preview Request shows the exact request before it is sent, also while the service is offline. It
leaves out source code or telemetry the user has not allowed yet, says so, and can show the request
with it; only the consent dialog on Send allows anything. Show what was sent shows the same view
afterwards.

## Feedback (US-33.3)

Thumbs up and down and dismissed suggestions are stored beside the chat in the user's area of the
project. No request contains them.

## Scope (US-33.9)

Every setting of the tab is stored in `.aegis/user/settings/ai-privacy.settings`, which only the
current user has and Git ignores; `aegis.project` holds none of them. A project the user opens for
the first time starts with their default AI service address, and stores it at once, so changing the
default later moves no existing project. The default is `defaultAiServiceAddress` in the Editor's
per-user settings file and is empty at first. The Hub's AI service address field (srs.fr.13.62) will
edit it; until the Hub exists it can only be changed in that file (DEC-421.1).

## Verification

`tests/unit/editor/ai_privacy_settings_test.cpp` covers address forms and boundaries, focus-loss
retention, model-list states and selection, five-second deadlines, latency/failure presentation,
privacy confirmation independence, Ask-before-send persistence, stale completions and settings
round trips. `main_menu_test.cpp` and `status_bar_test.cpp` cover the three routes to the tab.
`question_consent_test.cpp` covers offline sending, the dialog order, each answer and the service
failures through the real chat, assistant and settings with a fake bridge;
`data_consent_test.cpp` covers what is listed and removed per category.
