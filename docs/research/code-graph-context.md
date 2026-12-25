# Code Graphs for AI Agents (SpannerCG) and the Semantic Graph

> **Audience: humans.** Agents skip this file unless a human asks or they trace something back ([reading tiers](../agents/README.md#reading-tiers-dec-1521), DEC-152.1).

Status: **research findings**, added to PR #25 (PB-062) on 2026-12-23 at Işık Dönger's request. Nothing here is a decision or a requirement. Sources were read on 2026-12-23: the package README [2] and the cited parts of papers [3] and [4] directly; the Google Cloud post [1] through an extracted summary with quotes; [5] to [7] from their abstracts only.

## 1. Question

Google released SpannerCG, a graph of a codebase that AI coding agents query instead of searching files. What does it, and the research around it, mean for the Aegis Semantic Graph (EP-10)?

**Short answer.** It is the same idea applied to a different subject. SpannerCG maps source code; the Semantic Graph maps a game and what happened in a run. It supports the reasoning behind EP-10 and replaces none of it. The research adds two warnings: the text form of a graph changes how well a language model reads it, and models are poor at noticing what a graph does *not* contain.

## 2. What SpannerCG is

- An open-source (MIT) indexer and MCP server from Google Cloud, announced on 2026-12-19 [1], derived from the CodeGraph project by Colby Mchenry [2].
- It indexes symbol definitions, call paths and cross-repository dependencies into a Spanner database. An agent asks one question and gets the source, the call paths and the "blast radius", meaning what depends on the symbol [1], [2].
- One index is shared by a team and updated from changed files only [2]. References are compiler-exact when a SCIP index is supplied, for C++ and Python among others; otherwise they are matched by name on a best-effort basis [2].
- **Claimed gain:** up to 50% fewer tokens and up to 65% fewer tool calls, from Google's internal A/B tests on open-source repositories [1].
- **Limits of that claim:** the post names no repositories, models or sample size, says that savings varied, and cites no source for its statement that agents spend 40% to 60% of their budget searching [1]. No research paper about SpannerCG was found. Treat the numbers as vendor claims.

## 3. Related research

| Work | Finding | Limits |
| --- | --- | --- |
| Talk like a Graph, Google Research [3] | The way a graph is written as text changes accuracy on graph tasks by 4.8 to 61.8 points, depending on the task. Listing each node with its own neighbours ("incident") reached 53.8% on "which nodes are connected to X", against 19.8% for a plain edge list ("adjacency") (PaLM 62B, zero-shot). Finding nodes that are *not* connected scored 0.5% or less. Graphs with fewer edges were easier on most tasks. | Small synthetic graphs and 2023 models; larger models did better on most tasks. |
| GraphToken, Google [5] | A learned graph encoder improved graph tasks by up to 73 points. | Extends the model's input with a trained encoder, so it does not fit a user's own hosted provider (DEC-046). |
| CodexGraph [6], LocAgent [7] | Agents that query a graph of a repository get structure-aware context. LocAgent reports up to 92.7% file-level localisation accuracy. | About code, not games. |
| KLPEG, game playtesting [4] | A knowledge graph of game elements lets a language model find what an update affects and test only that. With GPT-4.1, interactions that touched updated elements rose from 62% to 90% (Overcooked) and from 72% to 92% (Minecraft) compared with the same method without the graph. Bugs found rose from 13.02 to 14 of 14 and from 13.95 to 15 of 15. | Injected bugs, three updates per game, preprint. The bug-count gain is small, and with GPT-4o in Minecraft both versions found all 15. The authors note that a graph with missing mechanics gives an incomplete impact analysis. |

KLPEG is also reference [14] of [rl-testing-lit.md](rl-testing-lit.md), section 6.3.

## 4. SpannerCG compared with the Semantic Graph

| | SpannerCG | Semantic Graph (EP-10, planned) |
| --- | --- | --- |
| Subject | Source code | A game: entities, components, systems, events (srs.fr.10.1) |
| Built from | Parsed files, optionally a compiler index | Loaded scenes and registered types (srs.fr.10.9), and one recording (srs.fr.10.10) |
| Edges | Calls, references, dependencies | *has*, *reads*, *writes*, *collided with*, *triggered* (srs.fr.10.4) |
| Runtime history | None | Tick-stamped events, and the writes they caused |
| How the AI gets it | The agent queries it when it needs to | The user attaches a slice, at most 500 nodes within two relations (srs.fr.33.36) |
| Change impact | Built in | No requirement found |
| Storage | Spanner, cloud or local container | Works without a network (srs.nfr.7.6); storage is still open (`architecture/semantic-layer.md` §4) |

## 5. What this means for Aegis

1. **The motivation is stronger.** A current industry tool rests on the same argument: give the AI a map instead of making it search. The part a code graph cannot supply is the run history: which event changed which component, and at which tick.
2. **Attached context and on-demand queries are different designs.** SpannerCG, CodexGraph and LocAgent let the agent query. The Aegis assistant may use only what the user attached (srs.fr.11.6), which keeps consent simple but caps large projects at one 500-node slice. Letting the model query would change that consent rule, so it is a human decision.
3. **Change impact is a possible use of edges that are already planned.** The *reads* and *writes* edges could list which systems depend on a component. These are declarations: they show what *may* be affected, not what caused a change (srs.fr.11.3). For testing, this is the use in section 6.3 (tier C4) of [rl-testing-lit.md](rl-testing-lit.md), and KLPEG is the closest evidence for it.
4. **The text form deserves a measurement.** `writeGraph()` in `assistant/src/grounded/answer_format.cpp` writes all nodes first and then a separate list of edges. That is closer to the "adjacency" form than to the "incident" form, which was clearly better at neighbour questions in [3]. Whether this holds for current models and our graphs is untested.
5. **Absence should be computed, not left to the model.** Several Aegis bugs are missing relations: an obstacle without a collider, or a door opened without the item. Given the result in [3] for unconnected nodes, deterministic checks should find these and state them as facts. This agrees with keeping the oracles deterministic (rl-testing-lit.md, section 5.1).

## 6. Using SpannerCG on this repository

This is a separate question from the product. It could give the team's coding agents a map of the C++ and Python code. It needs either a billed Spanner Enterprise instance or a local Spanner Omni container, whose Developer edition is offered for 90 days [1], [2]. It was not installed or tested here.

## 7. References

[1] C. Qian and P. Mathur, “Cut AI coding agent token costs with code graphs on Spanner,” Google Cloud Blog, Dec. 19, 2026. [Online]. Available: [https://cloud.google.com/blog/products/databases/cut-ai-coding-agent-token-costs-with-code-graphs-on-spanner](https://cloud.google.com/blog/products/databases/cut-ai-coding-agent-token-costs-with-code-graphs-on-spanner)

[2] Google Cloud, “@google-cloud/spannercg,” version 0.1.19, npm, Dec. 2026. [Online]. Available: [https://www.npmjs.com/package/@google-cloud/spannercg](https://www.npmjs.com/package/@google-cloud/spannercg)

[3] B. Fatemi, J. Halcrow, and B. Perozzi, “Talk like a graph: Encoding graphs for large language models,” in *ICLR*, 2024. Preprint read: [arXiv:2310.04560](https://arxiv.org/abs/2310.04560)

[4] E. Mu, J. Cai, Y. Lu, M. Zhang, K. Tei, and J. Li, “Knowledge graph-enhanced large language model for incremental game playtesting,” 2025. [arXiv:2511.02534](https://arxiv.org/abs/2511.02534)

[5] B. Perozzi *et al.*, “Let your graph do the talking: Encoding structured data for LLMs,” 2024. [arXiv:2402.05862](https://arxiv.org/abs/2402.05862)

[6] X. Liu *et al.*, “CodexGraph: Bridging large language models and code repositories via code graph databases,” 2024. [arXiv:2408.03910](https://arxiv.org/abs/2408.03910)

[7] Z. Chen *et al.*, “LocAgent: Graph-guided LLM agents for code localization,” 2025. [arXiv:2503.09089](https://arxiv.org/abs/2503.09089)
