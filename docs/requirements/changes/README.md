# Pending Requirement Changes

Feature work does not edit the epic files or renumber ids (DEC-153.1). It writes what should change here, one file per pull request, and the requirement files are updated later, in one pull request, by `tools/apply_requirement_changes.py`. Ids stay continuous: the apply step renumbers right after applying and rewrites every reference.

## Writing a change file

Name it `<n>.md`, where `<n>` is the issue the pull request closes, or the pull request's own number for no-issue work (the same number as its `DEC-<n>.*`). Each change is a `##` heading followed by its lines. Ids are today's ids on `main`.

```markdown
# Requirement changes: #171

Decided by: DEC-171.1

## Add after srs.fr.0.15
- **RC-171.1** When the user ..., the Editor shall ...
  - Use cases: UC-03; Initial Plan: —

## Add at end of US-0.2
- **RC-171.2** The Editor shall ...
  - Use cases: UC-03; Initial Plan: —

## Add at end of non-functional/constraints.md
- **RC-171.3** The product shall ...

## Reword srs.fr.0.17
- **srs.fr.0.17** The new wording of the requirement.

## Remove srs.fr.0.4
References: srs.fr.0.5

## Move srs.fr.0.2 after srs.fr.0.3
```

(`srs.fr.0.*` is the example group; write real ids.)

| Change | Lines under the heading |
| --- | --- |
| `Add after <id>` / `Add at end of US-<x.y>` / `Add at end of non-functional/<file>.md` | The new requirement in the shape of its file, with the id `RC-<n>.<k>` (`k` = 1, 2, … in this file). A functional requirement has its `Use cases` line. `<id>` may be an `RC-` id added earlier. |
| `Reword <id>` | The requirement line with its own id and the new wording; add the `Use cases` line only to change it. |
| `Remove <id>` | `References: <replacing id>` (every reference is pointed there) or `References: none` (the apply refuses while anything still cites it). |
| `Move <id> after <id>` | none; it takes the number of its new place. |

Code, tests and docs cite a new requirement as `RC-<n>.<k>` until it is applied.

## User stories

Stories change in the same file (DEC-194.2). Story ids stay continuous: a new story goes at the end of its epic, and removing one renumbers the stories after it (and every `US-<x.y>` reference) when the file is applied. A story change is a backlog decision a human makes, so its `DEC` quotes them.

```markdown
## Add story at end of EP-00
Title: Shortcut cheat sheet
Story: As a game developer, I want a list of every shortcut, so that I learn them.
Screens: F-14
Points: 2
Milestone: Increment 2
Moves: srs.fr.0.40, srs.fr.0.41
- **RC-171.4** The Editor shall ...
  - Use cases: UC-02; Initial Plan: —

## Reword story US-0.5
Title: First steps in an empty project
Points: 3

## Remove story US-0.6
References: US-0.5

## Move srs.fr.0.12 to end of US-0.4
```

(`EP-00`, `US-0.*` and `srs.fr.0.*` are example ids.)

| Change | Lines under the heading |
| --- | --- |
| `Add story at end of EP-<nn>` | `Title:`, `Story:` (the "As a …, I want …, so that …" sentence) and `Points:`; optional `Screens:`, `Milestone:` (the issue is then created by the story sync) and `Moves:` (existing requirements of the same epic that move into it, in order); then its new requirements as for `Add`. It needs at least one requirement. A **split** is an added story with `Moves:`. |
| `Reword story US-<x.y>` | Any of `Title:`, `Story:`, `Screens:` (`none` removes them), `Points:`, `Milestone:`. |
| `Remove story US-<x.y>` | `References: <replacing story>` or `References: none`. Its requirements must be moved or removed by change files first; it is removed after every other change. Its issue is closed as not planned by the story sync. |
| `Move <id> to end of US-<x.y>` | none; moves a requirement between stories. |

## Applying

When the team wants the requirement files current (at the latest before a docs sync for a deliverable), one pull request runs:

```sh
python tools/apply_requirement_changes.py      # applies every file here in number order, renumbers, rewrites references
python tools/check_requirements.py .
```

It applies the files, points references to removed requirements and stories at their replacements, turns every `RC-` id into its final `srs.fr` or `srs.nfr` id across the repository, renumbers every group 1..n, adds the old → new table to [renumbering.md](../renumbering.md) and deletes the applied files. Nothing is written when a check fails. CI runs `--check` on every pull request: each file must apply cleanly and every cited `RC-` id must have a pending file.
