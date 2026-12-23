# AI-Native Game Engine — Project Documentation

> Location: `project/docs/` (the engine/tooling repository).
> The course deliverables (Initial Plan, etc.) live in the **separate** `senior-project/docs/` repository. This folder is the *working* documentation for building the product.

This is the single entry point for every human developer and every AI agent working on the project.

## What the project is (30-second version)

A 2D game engine prototype designed to be **AI-native**. Three layers, strictly one-directional dependencies:

```
AI Assistant Layer          reads the graph + source, explains / diagnoses / suggests
        ▲
Semantic Architecture Layer turns engine runtime data into a graph
        ▲
Engine Layer                game loop, ECS, physics (via adapter), rendering, UI
```

The product is **2D only** (DEC-016); the architecture keeps a later 3D extension possible. Stack: **C++, Box2D, Raylib** (DEC-013…015). The product's unique value is the AI-native architecture (semantic graph + assistant + headless automated playtesting), not "yet another game engine". Full detail: [architecture/system-overview.md](architecture/system-overview.md).

## Start here

| You are… | Read this first |
| --- | --- |
| **An AI agent / model** | [agents/AGENT-PROTOCOL.md](agents/AGENT-PROTOCOL.md) — mandatory, every session |
| A new human developer | [architecture/system-overview.md](architecture/system-overview.md) → [guidelines/repository-structure.md](guidelines/repository-structure.md) → [process/development-process.md](process/development-process.md) |
| Debugging something | [troubleshooting/debugging-playbook.md](troubleshooting/debugging-playbook.md), then search [history/problems/](history/problems/README.md) |
| Wondering "why did we do it this way?" | [history/decision-log.md](history/decision-log.md) |
| Looking for current progress | [agents/state/current-status.md](agents/state/current-status.md) |

## Folder map

```
docs/
├── README.md                      ← you are here
├── components.md                  conventions every component follows (units, axes)
├── architecture/                  WHAT the system is
│   ├── system-overview.md           three layers, data flow, invariants
│   ├── engine-layer.md              loop, ECS, physics, rendering, UI, scenes
│   ├── semantic-layer.md            data / graph / relationships
│   ├── ai-assistant-layer.md        reader / LLM / user assistant
│   ├── tech-stack.md                options, status of each technology choice
│   └── glossary.md                  canonical terminology (use these words)
├── design/                        HOW specific parts are designed
│   ├── design-principles.md
│   ├── ecs-design.md
│   ├── input-recording-format.md   the input recording file (US-5.1)
│   ├── physics-adapter-design.md
│   ├── scene-file-format.md        the .scene file (US-2.4)
│   ├── telemetry-and-events.md
│   └── templates/design-doc-template.md
├── guidelines/                    RULES for writing code, git, docs
│   ├── coding-standards.md
│   ├── repository-structure.md
│   ├── git-workflow.md
│   ├── documentation-rules.md
│   └── genai-usage-rules.md        course rules on disclosing AI-generated text
├── process/                       HOW the team works
│   ├── development-process.md       Scrum adaptation, sprint rhythm
│   ├── roadmap.md                  phases and exit criteria
│   ├── definition-of-done.md
│   └── code-review.md
├── testing/                       HOW we verify
│   ├── test-strategy.md
│   ├── test-checklists.md
│   ├── headless-testing.md
│   ├── benchmark-protocol.md       graphics framework / shader benchmark
│   └── code-quality.md             SonarQube Cloud reports, include rules (DEC-205.1)
├── research/                      WHAT we learned from spikes
│   ├── box2d.md                    Box2D v3.1.1 notes and units (PB-008)
│   ├── rl-testing-lit.md           RL game-testing literature, tools and AI-bridge context (PB-062)
│   ├── code-graph-context.md       SpannerCG and graph-context research for the Semantic Graph (PR #25)
│   ├── ipc.md                      C++/Python IPC option matrix (PB-065)
│   ├── cpp-python-bridge.md        gRPC/ZeroMQ research and measurements (PB-065)
│   ├── pb-065-benchmark-results.json raw bridge benchmark results (macOS)
│   └── pb-065-windows-results.json   raw bridge benchmark results (Windows)
├── troubleshooting/               HOW we fix things
│   ├── debugging-playbook.md
│   ├── common-errors.md            anticipated pitfalls (not yet encountered)
│   └── environment-setup.md
├── requirements/                  WHAT the product must do: epics, stories, FR/NFR (owned here, DEC-152.2)
├── history/                       APPEND-ONLY memory of the project
│   ├── problems/                   every problem actually hit + its solution, one file per area
│   ├── decision-index.md           one line per decision; what agents read at boot
│   ├── decision-log.md             every decision + rationale (ADR style)
│   ├── handoff-archive/            older handoff entries, one file per month (human-only)
│   ├── questions-archive.md        answered and obsolete questions (human-only)
│   ├── adr-002-cpp-python-communication.md C++/Python bridge decision (DEC-038)
│   └── genai-usage-log.md          AI usage disclosures required by the course
└── agents/                        AGENT-ONLY: coordination between models
    ├── README.md
    ├── AGENT-PROTOCOL.md           exactly how to approach every session
    ├── rules.md                    hard rules (MUST / MUST NOT)
    ├── communication-protocol.md   how agents talk to each other through files
    ├── model-compatibility.md      how to write/read docs so any model can use them
    ├── state/                      LIVE shared state
    │   ├── current-status.md
    │   ├── handoff-log.md
    │   └── open-questions.md
    ├── playbooks/                  step-by-step approach per kind of work
    │   ├── implement-feature.md
    │   ├── fix-bug.md
    │   ├── record-decision.md      human decision → log → update every doc
    │   ├── change-requirements.md  add, edit, remove, move requirements (script renumbers)
    │   ├── write-tests.md
    │   └── update-docs.md
    └── templates/                  copy-paste entry formats
        ├── task.md
        ├── handoff.md
        ├── problem-entry.md
        └── decision-entry.md
```

## Conventions used everywhere

- **Language:** English. (Team-facing educational guides outside this folder may be Turkish; code, comments, commits and these docs are English.)
- **Terminology:** use the words in [architecture/glossary.md](architecture/glossary.md). Do not invent synonyms ("physics library" ≠ "physics engine" ≠ "physics adapter").
- **IDs:** new entries are `<PREFIX>-<GitHub #>.<counter>` (`DEC-80.1`, `HND-148.1`); tasks are GitHub issues (DEC-149.1); older entries keep `DEC-###` etc. Never reused or renumbered ([guidelines/documentation-rules.md §4](guidelines/documentation-rules.md#4-entry-ids), DEC-148.1).
- **Dates:** ISO `YYYY-MM-DD`.
- **Certainty tags:** `[VERIFIED]` (checked against code/docs/run), `[ASSUMPTION]`, `[TBD]` (decision not made yet), `[PROPOSED]` (suggested, not accepted).
- **Source of truth:** the `Accepted` entries in [history/decision-log.md](history/decision-log.md). Humans decide, agents consult (DEC-017). Course documents under `senior-project/docs/` (Initial Plan etc.) are **not** authoritative.
- **Requirement references:** the Initial Plan's requirement IDs `ip.fr.*` / `ip.nfr.*` are a *reference snapshot*. Cite them (e.g. `ip.fr.3.4`) for convenience; if one conflicts with an accepted decision, the decision wins.
- **Append-only files** (`history/*`, `agents/state/handoff-log.md`) are never rewritten, only appended to. Corrections are new entries that reference the old one.
- **Doc size:** keep each file under ~400 lines; split instead of growing.

## Who owns what

| Area | Owner | Agents may… |
| --- | --- | --- |
| `architecture/`, `design/` | Team (humans decide) | propose via `decision-log` (`Proposed`); edit to match an `Accepted` decision (propagation) |
| `guidelines/`, `process/` | Team | same as above |
| `testing/`, `troubleshooting/` | Shared | edit freely, log changes in the file's change table |
| `history/` | Shared, append-only | append |
| `agents/` | Agents (humans may edit) | edit per [agents/communication-protocol.md](agents/communication-protocol.md) |

## Team and advisor (for context)

Team 1: Işık Dönger (Project Manager), Arda Sarıtaş (Scrum Master), Arda Karabulut, Elifnur Özçelik, Zeynep Ertürk. Advisor / Product Owner: Leyla Sezer. Source: Initial Plan §3, §5, repo README.
