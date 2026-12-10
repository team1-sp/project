# Requirements

**This folder owns Aegis's requirements** (DEC-152.2): the 36 epics, 291 user stories and 1203 functional requirements with their use-case and Initial Plan mapping, and the non-functional requirements. The course deliverables in `team1-sp/docs` (SRS sections 6.1, 6.3, 6.4 and 7.1 to 7.6, later the SDD) are rebuilt from these files by a script in that repository. The docs repository reads from here; nothing here reads from there.

Agents read this folder **on demand** ([reading tiers](../agents/README.md#reading-tiers-dec-1521)): open the epic file of the story you work on. Never read the whole folder.

## Layout

| Path | Holds | Becomes in the SRS |
| --- | --- | --- |
| [conventions.md](conventions.md) | Id format, keywords, system names, screen codes, ticks and frames | 6.1 Conventions |
| `functional/ep-<nn>-<slug>.md` | One epic: its statement, intro, stories and requirements | 6.1 group `srs.fr.<n>`, 6.3 epic table, 6.4 rows |
| `non-functional/<name>.md` | One non-functional section (`srs.nfr.<n>.*`) | 7.1 to 7.6 |
| [stories.md](stories.md) | Each story's points, milestone and GitHub issue (DEC-195.1) | 10.2 points (not generated yet) |
| [dependencies.md](dependencies.md) | Which stories block which; the source of the issues' "blocked by" links (DEC-214.2) | nothing |
| [changes/](changes/README.md)`<n>.md` | Pending changes from feature PRs, applied in one batch (DEC-153.1) | nothing until applied |

An epic file looks like this (the order and the line shapes are fixed):

```markdown
---
epic: EP-01
group: srs.fr.1
part: engine            # engine | editor: which half of SRS 6.1 the group is in
epic_title: ...         # only when the 6.3 epic title differs from the group title
---

# EP-01 Engine Core and Game Loop

**Epic:** As a game developer, I want ..., so that ...

Optional intro paragraphs of the group.

## US-1.1 Render frames and simulation ticks

**Story:** As a game developer, I want ..., so that ...

*Screens: C-01*            (optional, Editor groups)

- **srs.fr.1.1** In windowed mode, the Engine shall ...
  - Use cases: UC-06, UC-07; Initial Plan: ip.fr.1.1
```

A story's heading is the subsection title in SRS 6.1; its acceptance criteria in 6.3 are its requirements, first to last. `Initial Plan: -` means none. `tools/check_requirements.py` (CI) checks every rule of this layout.

## Changing a requirement

1. A requirement change is a decision: **humans decide** (DEC-017). Code work that finds a requirement wrong or missing proposes the change in its PR: edit the requirement here and log a `DEC` that quotes the old and the new wording, listed under "Decisions for review" (DEC-052). It binds only when a human merges the PR.
2. Keep every line shape above. One requirement is one line.
3. **Feature work writes the change, not the edit** (DEC-153.1): a pending file in [changes/](changes/README.md) says what to add, reword, remove or move, and new requirements are cited as `RC-<n>.<k>` until applied. One pull request later runs `python tools/apply_requirement_changes.py`, which applies every pending file and then does the steps below. Agents follow [playbooks/change-requirements.md](../agents/playbooks/change-requirements.md).
4. **Ids are numbered from 1 without gaps** in each group, the SRS convention, and a script keeps them that way (DEC-152.3). Never renumber by hand. The apply script (and a docs-repository proposal) edits the files this way:
   - **Add:** put the line where it belongs with a placeholder id in its group, `- **srs.fr.14.new** ...` (`srs.fr.14.new2` for a second one), plus its `Use cases` line.
   - **Remove:** delete its two lines, and point any reference to it at the requirement that replaces it.
   - **Move:** move the two lines to the other epic file.
   - Then run `python tools/renumber_requirements.py`. It numbers every group in file order, rewrites every reference across the repository in one pass (code, tests, docs; not `docs/history/`, the handoff log or `docs/research/`), and adds the old → new table to [renumbering.md](renumbering.md). It refuses to run while a removed id is still referenced, and lists where. CI runs it with `--check`.
5. **User stories change the same way** (DEC-195.2): `Add story at end of EP-<nn>`, `Reword story US-<x.y>` and `Remove story US-<x.y>` in a change file ([form](changes/README.md#user-stories)). Story ids are continuous too, as if a removed story never existed: a new story goes at the end of its epic, and after a removal `tools/renumber_requirements.py` gives the next stories their new numbers, rewrites every `US-<x.y>` reference (stories.md included) and logs the table in renumbering.md. A split is an added story whose `Moves:` line takes requirements from the old one. The renumbering refuses while a story whose id would change has a branch on origin.
6. Do not edit `team1-sp/docs`. Its Markdown and Word files are rebuilt from here only when a deliverable is submitted (S-3).

## User stories and GitHub

This folder is the source of the backlog's story and epic issues (DEC-195.3). [stories.md](stories.md) links each story to its issue, and `tools/sync_stories.py` makes the issues match the files. It uses the REST API and no AI.

| On GitHub | Comes from |
| --- | --- |
| Story issue title | `US-<x.y> <heading>`, or `US-<x.y> (in part) <heading>` when stories.md lists only some requirements |
| Story issue body, top to the end of "Acceptance criteria" | the `**Story:**` line, epic, use cases and points, one checkbox per requirement. Ticked boxes stay ticked; everything below the list ("Work so far", notes) is kept |
| `uc:UC-xx` labels, milestone, parent epic | the requirements' use cases, stories.md, the epic file |
| Epic issue title, sentence, counts and "Later stories" | the epic file and stories.md (a later story is one without an issue, or covered in part) |
| New story issue | a stories.md row with a milestone and Issue `new`; the sync prints the number, which the next change records |
| Closing as not planned | an open story issue that no row names (its story was removed) |
| "Blocked by" links between story issues | [dependencies.md](dependencies.md) (DEC-214.2): missing links are added, none is removed, and links only on GitHub are reported. Closed issues and stories without an issue number are skipped; issues created in the same run are linked once they exist |

It pauses about 1.2 s after every write and retries rate-limited (403/429) requests after their Retry-After or reset time (DEC-214.3), so a large apply runs slowly but finishes. It never reopens an issue and never touches Projects board fields (status, sprint, assignee); the board's Auto-add workflow adds new issues. The **Story sync** workflow runs it with `--apply` after every push to `main` that changes this folder, since a merged PR is the human approval, and by hand from the Actions tab, to check (default) or apply. Locally: `python tools/sync_stories.py --check .`.

Edit stories here, not on GitHub: a title or criterion changed on an issue is reported as a difference and put back by the next apply. Planning a later story (a milestone and `new` in stories.md) or changing points is a plain edit of stories.md in a PR; adding, rewording or removing a story is a change file.

## How the docs repository uses this folder

`team1-sp/docs` holds the deliverable Markdown with marked regions (`<!-- GENERATED:srs-fr-list -->` … `<!-- /GENERATED -->`). Its `tools/sync_from_project.py --project <checkout of this repo>` rewrites only those regions from these files, with no AI, and records the project commit in `SYNCED_FROM`. `--check` lists the deliverable sections that are out of date. Text outside the markers (section intros, GenAI usage notes) stays as people wrote it. The seed of this folder was taken from `team1-sp/docs` at commit `2ddcc2e` and rebuilds those SRS sections byte for byte.

## Changes that start in the docs repository

A deliverable update made in `team1-sp/docs` (for example the SRS V2 from meeting notes) may change requirements. Ownership does not move: the change comes here as an ordinary pull request (DEC-152.4).

1. In the docs repository, the SRS regions are edited with the same rules (placeholders for new requirements, deleted lines for removed ones, and for stories a `US-<n>.new` heading at the end of its epic or a deleted story; DEC-195.4).
2. Its `tools/propose_to_project.py` rebuilds these files from the edited regions on a branch `docs/<n>-…` (`<n>` = the coming PR number), runs `tools/renumber_requirements.py` and `tools/check_requirements.py`, writes `DEC-<n>.1` (who decided, the source, every added, removed and reworded id), its index row and `HND-<n>.1`, and commits. It refuses when these files changed after the docs repository's last sync.
3. The branch is pushed and opened as a draft `no-issue` PR with `tools/open_pr.py`, like any docs PR: same branch pattern, CI, review and squash merge by a human. On a member's computer the push waits for the member's approval (DEC-058).
4. After the merge, the docs repository syncs again and gets the final ids.

No special rule applies to these PRs; review them like any requirement change.

## Change table

| Date | Change | Author |
| --- | --- | --- |
| 2026-11-24 | Created from SRS 6.1, 6.3, 6.4 and 7.1 to 7.6 (DEC-152.2) | claude-code/opus-5.5/6r0a |
| 2026-12-02 | Story index, story changes with continuous story ids, story sync with GitHub (DEC-195.1 to DEC-195.4) | claude-code/opus-5.5/osc3de |
| 2026-12-10 | Story dependencies file and blocked-by links in the sync, write throttle (DEC-214.2, DEC-214.3) | claude-code/opus-5.5/214 |
