# AI Assistant Layer

Uses the semantic graph and project data to explain, diagnose and help with design. Sub-layers: **Architecture reading → LLM model → User assistant**.

Status: **US-11.2 core, US-33.5 AI/privacy settings, US-11.1 grounded answers, the US-33.2 chat
state and the US-33.4 service state and consent implemented**.
The Semantic layer has no query implementation yet, so US-11.2 depends only on the minimal
read-only `SemanticGraphView` structure seam (DEC-067).

## 1. Capabilities (ip.fr.11.*)

| Capability | Requirement |
| --- | --- |
| Accept natural-language questions via a chat interface | ip.fr.11.1 |
| Answer questions about current/recorded engine state, e.g. "Why did the door not open?" | ip.fr.11.2 |
| Diagnose a reported bug from telemetry and event history, **citing frames and entities** | ip.fr.11.3 |
| Use the project's source code as extra context | ip.fr.11.4 |
| Say "information unavailable" instead of guessing | ip.fr.11.5 |
| **Never modify engine state or source code** | ip.fr.11.6 |
| Suggest design changes from graph structure (should) | ip.fr.11.7 |
| Get LLM responses from an external service over gRPC (may) | ip.fr.11.8 |

## 2. Sub-layers

```
User assistant layer      chat UI, conversation, formatting, citations
        ↓
LLM model layer           prompt assembly, model provider (local or cloud), guardrails
        ↓
Architecture reading layer graph queries + source retrieval → structured context
        ↓
Semantic graph / telemetry / source code
```

- **Architecture reading:** turns a question into graph queries (entities, components, events, frames) and source lookups; returns a compact, cited context.
- **LLM model:** receives only the compact context + the question. Must be instructed to cite frames/entities and to abstain when evidence is missing.
- **User assistant:** presents answer + evidence (frame numbers, entity names) so the user can verify.

## 3. Principles

1. **Evidence first.** An answer without a frame/entity citation is only allowed when explicitly labelled as general knowledge.
2. **Abstain over guess** (ip.fr.11.5).
3. **Read-only** toward the engine and source (ip.fr.11.6). Any "suggested change" is text for a human.
4. **Privacy default-off** for external services: no source code or telemetry leaves the machine unless the user enabled it in configuration (ip.nfr.2.1).
5. **Latency target:** answer within 30 s for ≥ 90% of questions, excluding service outages (ip.nfr.1.5).
6. **Model-agnostic.** Provider behind an interface so a local model or a different vendor can be used.
7. **No own model; user-supplied provider** (DEC-045). We do not build or train a model. Users bring their own provider account and API key (stored in the OS credential store); the project guarantees only free-tier or local use.

## 4. Techniques (what each is for)

| Technique | Use for | Not for |
| --- | --- | --- |
| LLM | Understanding questions, explaining evidence, suggesting repairs | Being the source of truth about engine state |
| Graph queries | Facts about entities/events/frames | Ambiguous prose interpretation |
| Embeddings / retrieval (RAG) | Finding relevant source/design documents | Exact state queries |
| Classical code analysis | Reading symbols, component access, system relationships | Interpreting lore |
| Reinforcement learning | Automated Playtest Agent only | The narrative checker |
| Fine-tuning | Not needed initially | — |

## 5. Suggested build order `[PROPOSED]` (see DEC-010; protocol decided in DEC-038)

1. Local script that loads a telemetry export + graph and answers 3 fixed questions without an LLM.
2. Add LLM with the compact-context prompt.
3. Add source-code retrieval.
4. Chat UI.
5. Engine ↔ AI service contract: gRPC/protobuf behind `AgentBridge` (DEC-038).
6. Optional: MCP server exposing project tools to external AI clients.

## 6. Narrative Design Assistant (stretch)

LLM + RAG over game-design documents, cross-referenced with the semantic graph to audit inconsistencies between story and active rules ("Ludonarrative Checker"). Not part of the MVP; do not start without a plan entry.

## 7. How to evaluate

Use the demo game's injected bugs as ground truth: for each bug, ask the assistant the natural question ("Why can the player open the door with no key?") and check (a) correct diagnosis, (b) correct cited frames/entities, (c) correct abstention when evidence is missing. Record results in `testing/`.

## 8. Implemented US-11.2 boundary

The window-free C++ target `aegis::assistant` implements the contract needed before the UI and
grounded-diagnosis stories:

- `ReadOnlyAssistant` receives only a `const SemanticGraphView`, read-only
  `DataTransmissionPolicy`, `AgentBridge` and `ChatStore`. It has no `World`, project-source writer
  or general project filesystem capability. It rejects a request before AgentBridge sees any data
  category the policy disallows. A design suggestion is
  stored as `MessageContent::DesignSuggestion` text for manual application; there is no execute or
  apply operation (srs.fr.11.8–11.9).
- A configured question calls the `AgentBridge::startAssistantResponse()` server-streaming operation.
  Protocol-library types stay inside optional `engine::bridge_grpc`; the production protobuf contract
  is `proto/agent_bridge.proto`. No service means no request or chat mutation (srs.fr.11.10, DEC-038).
- `AnswerOperation::cancel()` changes a streaming answer to `Stopped`, persists the part received and
  calls the stream's idempotent cancellation. The gRPC implementation maps this to
  `ClientContext::TryCancel()`; cancellation before consume, during streaming and after completion is
  safe (srs.fr.11.11).
- `ChatStore` writes format `AEGIS_CHAT 1` beneath
  `<UserProjectPaths::userLocalArea()>/assistant/chats`. Every message records role, state, content
  kind, text, citations and data-category names. Replacement uses a temporary file and backup;
  corrupt or unsupported existing files are rejected rather than overwritten (srs.fr.11.12).

US-33.5 supplies the validated address, model identifier and `DataTransmissionPolicy` implementation
from a window-free controller. It extends the transport-neutral bridge with the standard gRPC health
check and model discovery, keeps transport work off the UI thread, and persists no secrets under the
injected user-local project settings area. See
[`design/ai-privacy-settings.md`](../design/ai-privacy-settings.md). The per-question consent dialog
is US-33.4 (§11); citation interpretation and grounded diagnosis are US-11.1 (§9).

## 9. Implemented US-11.1 grounded answers

`aegis::assistant` adds the grounded pipeline under `assistant/include/aegis/assistant/grounded/`
(DEC-070). Each stage is a separate unit:

| Stage | Unit | What it does |
| --- | --- | --- |
| Question model | `GroundedQuestion`, `ContextItem` | Typed question text plus the attached items: Selection, Last run, Graph, Graph nodes, Source code, Asset, Log entry, Component type (srs.fr.11.1, 11.6). |
| Evidence retrieval | `SemanticGraphQuery`, `RunTelemetryQuery`, `AssetCatalogQuery`, `ProjectSourceReader`; `assembleContext()` | Const query seams returning copies; called only for attached items. Enforces the policy per category, the `Scripts/` allowlist and the 200 KB limit, limits Last run to its tick range (default 600 ticks, Start always kept), and applies the earlier-message consent rules (srs.fr.11.5, 11.6, 33.46, 33.56, 33.59). `ScriptsFolderReader` is the production file reader; it never writes and refuses paths that resolve outside `Scripts/`. |
| Diagnosis | `diagnose()` | Deterministic findings from records only: unlock failures from event payloads, value changes from handler write records, and debug-flag assessments (not applied, not recorded, not exercised, effect not observable, cause). Declarations alone become labelled hypotheses; missing records are named (srs.fr.11.2, 11.3, 11.7). |
| Citations | `StateCitation`, `EntityCitation`, `SourceCitation`; `encodeCitation()`/`decodeCitation()`; `checkCitation()` | Typed values; Start is distinct from tick 0; source citations carry the `sha256:` content hash at question time. A citation is returned only if it matches retrieved evidence (srs.fr.11.4). |
| Formatting | `formatDiagnosis()`, `renderContextDocument()` | The deterministic answer text and the versioned `AEGIS_GROUNDED_CONTEXT 1` document for the AI service. |
| Transport | `GroundedAgentBridge`, `GroundedAssistant` | The chat-facing API. `ask()` assembles, diagnoses, then runs US-11.2's `ReadOnlyAssistant` through a decorator of the configured bridge that sends the document in `semanticGraphStructure`, streams the diagnosis first and drops AI-service citations that do not match the evidence. |

The concrete Semantic Graph, telemetry recording, asset catalogue and the EP-33 context chips are
not built yet; they implement these seams in their own stories. Tests use deterministic fakes and no
network or model. The production `DataTransmissionPolicy` is US-33.5's `AiPrivacySettings`;
`GroundedAgentBridge` forwards `checkHealth()` and `listModels()` unchanged to the bridge it wraps.
Consent dialogs are US-33.4 (§11); request preview is US-33.7; the chat panel is US-33.2 (§10).

## 10. Implemented US-33.2 chat panel state

The Editor's AI Assistant panel keeps its state in `editor_core` (DEC-071), window-free and tested
headlessly; `assistant_chat_panel.cpp` only draws it with Dear ImGui.

| Unit | What it does |
| --- | --- |
| `AssistantChat` | Composer draft (Enter sends, Shift+Enter is a new line, whitespace-only is empty), Send/Stop state, one running answer at a time, New Chat and History. A rejected send keeps the draft and chips; a successful one clears the draft and keeps the chips. |
| `ContextChipSet`, `ContextChip` | One chip per US-11.1 `ContextItem` type with a stable id, label, detail and the bytes it adds to the request; changes return a new set. The + menu lists only types not attached. `fittedChipText()` shortens the detail to the panel's width. |
| `IChatQuestionSender` | The only sending seam, so US-33.4 adds consent and offline rules around it (§11). `GroundedChatQuestionSender` calls `GroundedAssistant::ask()` and runs US-11.2's `AnswerOperation::run()` on a worker thread; Stop calls `AnswerOperation::cancel()` once. |
| `ChatStoreLoader` | History reopens chats through US-11.2's `ChatStore::load()`; citations stay `{kind, payload}` and are decoded with `decodeCitation()` only for display. |
| `GroundedContextSizeEstimator` | A chip's size is the length of its `renderEvidence()` text; it reads only the const sources. |
| `EditorContextItemProvider` | Selection, Graph, Last run, Source code and the selected Console entry; the other types have no Editor source yet. |

While an answer runs, the panel draws every message except the one the worker thread writes, then
the whole chat once the operation has finished; switching chats waits for the answer to end. The
History list holds the chats opened in this Editor session; `ChatStore` has no listing operation, so
chats saved in earlier sessions are not listed yet.

## 11. Implemented US-33.4 service state and consent

Every question, typed or from an entry point, passes `ConsentingQuestionSender` in `editor_core`
(DEC-120.1). The flow is in [`design/ai-privacy-settings.md`](../design/ai-privacy-settings.md).

| Unit | What it does |
| --- | --- |
| `discloseCategory()`, `withoutCategory()` (`grounded/data_consent.hpp`) | List what an assembled context holds of source code or telemetry, and remove it: files, stack traces, file names in graph nodes, script assets and log messages that name a file; runs, event nodes and relations, and entries logged during a run; earlier messages whole. |
| `GroundedAssistant::askAssembled()` | Sends an approved context without reading the sources again; the policy still refuses a category it does not allow. `ask()` keeps refusing a question with a denied item (DEC-070). |
| `AssistantStreamResult::failure`, `AnswerResult::failure` | The transport's failure kind, so an unreachable service or a passed deadline takes the service offline. |
| `ConsentingQuestionSender`, `ServiceQuestionSender` | The offline and consent rules, and sending to the address and model of the project's settings. |
| `ChatEntryPointSender` | Puts an entry point's question in the message box and sends it as Send does. |

In today's Editor only a Console log entry and the project's scripts can carry source code or
telemetry: the Semantic Graph and run telemetry have no production source yet.

## 12. Implemented US-33.6 context content

What each chip sends, its preview and the record of what was sent (DEC-418.1).

| Unit | What it does |
| --- | --- |
| `EntityFacts::details`, `ComponentFacts` | A selected entity's tag, layer, parent, children and each component's values and description. `SelectionGraph` reads them from the live World for every selected entity. A citation compares identity facts only (`sameIdentity()`). |
| `SelectionContext::event`, `findingId` | A selected event or bug finding; its record is telemetry. `RunTelemetryQuery::event()` and `finding()` supply it. |
| `RunEvidence` | Also the report values, bug findings, recording header, schema and creation colliders. The tick range limits only events, later writes and samples. |
| `boundedNeighbourhood()` | The nodes the Graph context carries: focus first, then by distance, then by node ID, at most 500, with the number left out. For the Semantic Graph's `neighbourhood()` (EP-10). |
| `scriptsDefining()`, `ScriptsFolderReader::listScripts()` | The default files of a Source code chip: the scripts that define the selected entities' component types and the systems that use them or can run on the entity, found in the scripts' text. |
| `renderEvidence()`, `ContextPreview` | The exact text a chip adds, shown when it is clicked. |
| `AssistantChat::sourceSize()` | The attached files together; over 200 KB `canSend()` is false. Measured again each second, because the files are edited in another program. |
| `describeRequest()`, `ChatStore::saveSentRequest()` | What a question sent: items with sizes that add up to the document, and the document. Kept as `chats/<chat id>.sent/<message index>.request` in the user's area before anything is sent; if it cannot be kept, nothing is sent. |

No production source gives run telemetry or graph nodes yet, so those contents are tested with fakes.

## 13. Implemented US-33.7 request preview and what counts as project data

| Unit | What it does |
| --- | --- |
| `IChatQuestionSender::previewRequest()` | The request Send would send now, assembled and filtered as `send()` does it, without sending or asking. A category the user is asked about on Send is left out and named; the preview can show it on request, which allows nothing (DEC-419.1). |
| `prepareTurn()`, `describeRequest()` | Make the document and its item list, for the preview and for the record of a sent question, so both show the same content. |
| `isScriptAsset()` | Whether an asset's name and path are source code: a script, a file in `Scripts/` or one with a source file extension. |
| `SelectionGraph::componentType()` | A registered component type's description and fields and the systems that declare to read or write it, from the live World. |

The typed question is never filtered. Earlier messages carry the categories of the request they
belong to, so a reopened chat asks for consent like any other question.

## 14. Implemented US-33.3 answers

| Unit | What it does |
| --- | --- |
| `splitAnswer()`, `recordingAdvice()` | Split an answer into text, the "Information not available:" list and "Suggestion:" paragraphs, which the panel shows as cards. The request document asks the AI service to use the same marks (DEC-417.1). |
| `CitationNavigator` | What each citation chip shows and where a click leads: the Telemetry panel, the current entity, or the file and line in the code editor. |
| `IRunNavigator` | Whether a run has a recording, and opening it. `NoRecordedRuns` until runs are recorded, so state citations are disabled with "No telemetry recorded for this run". |
| `ChatFeedback`, `ChatStore::saveFeedback()` | Votes and dismissed suggestions, in `chats/<chat id>.feedback` in the user's area. They are never part of a request. |

An entity citation that matches no current entity shows "no longer exists". Opening its run's replay
instead (srs.fr.35.20) is US-33.10.

## 15. Implemented US-33.8 field-level classification

`data_consent.cpp` classifies each field of the assembled context, and the dialog, the previews and
the removal all use it, so they agree.

| Fields | Category |
| --- | --- |
| Attached files, stack traces, script assets, file names in graph nodes | Source code |
| Run records, selected events and findings, event nodes and relations, log entries with a tick | Telemetry |
| Text the project or a run fills in: component values and descriptions, event data, report, header, schema, recorded values, finding descriptions, log messages | Also source code when the text names a source file, or in free text a line |
| Names, tags, layers, types and other assets | Neither |

Without consent a field is replaced by "[left out: contains source-code]" and the rest of its record
is sent. In a component line only the value that names the file is replaced. When policy does not
allow source code, `assembleContext()` does the same instead of refusing the item (DEC-420.1).
Earlier messages are kept or left out whole, and their attachments are never sent again.
