# Git Workflow

Status: **Accepted** (DEC-024, DEC-027, 2026-10-15; DEC-053 to DEC-055, 2026-11-12; DEC-058, 2026-11-15; DEC-158.1, 2026-11-24). The repo keeps contribution history per member (course requirement), so **commit authorship matters**. Short version for contributors: [CONTRIBUTING.md](../../CONTRIBUTING.md).

## 1. Branching

Trunk-based: `main` is the only long-lived branch. No `develop` branch.

| Branch | Rule |
| --- | --- |
| `main` | Always builds and passes tests. No direct pushes, no force pushes, no deletion. Changes only by merged PR: squash-merged, or a merge commit when other PRs are stacked on it (§4) |
| Work branches | From the latest `main`, one backlog item (or one bug) per branch, merged within the sprint, deleted after merge |
| Tags `inc-1`, `inc-2`, `final` | Annotated tags on `main` at each increment review, created by a repo admin |

Branch names (DEC-050), lowercase, words joined with `-`, one branch per user story:

- `<type>/us-<x.y>-<short-description>` for an SRS user story, for example `feat/us-15.2-build-settings-file-menu`.
- `<type>/<issue>-<short-description>` for any other issue, for example `fix/142-door-opens-without-key`.
- `<type>/pb-<nnn>-…` stays valid for branches started before DEC-050.
- A `docs`, `ci` or `chore` change without an issue is named after its own pull request number: `ci/131-update-agent-workflow`, whose PR is #131 (the next number after the latest issue or PR). Its PR carries the `no-issue` label and no `Closes` line, and is titled `ci(#131): Update agent workflow`. `tools/open_pr.py` does this by itself when the branch number has no issue, and warns if the number is not the PR's own.

`tools/issue_ref.py` (used by `tools/check_pr.py`) and the repository's `branch-names` ruleset enforce this pattern:

```
^(feat|fix|test|refactor|docs|ci|chore|research)/(us-[0-9]+\.[0-9]+|[0-9]+|pb-[0-9]{3}(\.[0-9]+)?)-[a-z0-9]+(-[a-z0-9]+)*$
```

| Type | Use for |
| --- | --- |
| `feat` | New behaviour |
| `fix` | Bug fix |
| `test` | Tests only |
| `refactor` | Restructure without behaviour change |
| `docs` | Docs only |
| `ci` / `chore` | Pipelines, build, tooling, dependencies |
| `research` | Notebooks, spikes, prototypes that may not merge |

The `pr-hygiene` CI job rejects other names (`tools/check_pr.py`).

**Starting a task:** create the story's branch, from the issue's **Development → Create a branch** button (edit the suggested name to the pattern above) or by pushing it (DEC-050). Creating the branch is the start signal: the `Issue start` workflow (`tools/start_task.py`) runs on the branch creation, moves the issue's card to **In progress** on the [GitHub project](https://github.com/orgs/team1-sp/projects/3) (unless it is already further along), assigns the branch creator if nobody is assigned and comments the checkout command. Moving the card needs the `PROJECT_TOKEN` secret (see the workflow file). **Opening the pull request** (DEC-054): after the first commit is pushed, run `python tools/open_pr.py` on the branch. It opens a **draft** PR filled from the issue: `Closes #<issue>`, labels, milestone, assignees, and a Conventional Commit title (`--title` overrides it; `--body-file` gives the body, otherwise the PR template is used; `--dry-run` shows what it would create). Agents run it themselves right after their first push; nobody has to open the PR by hand. GitHub cannot open a PR for a branch with no commits beyond `main`, so the PR waits for the first commit. No workflow creates branches, commits or pull requests: a PR opened by a workflow would not trigger CI, and a bot "task started" commit would put every local branch behind its remote. A PR opened another way is still checked by the `pr-hygiene` CI job (`tools/check_pr.py`), which fails without a valid title and `Closes #<issue>`. Epics get no branch; work on their stories. The `Epic close` workflow (`tools/close_epics.py`, DEC-062) closes an epic once all of its sub-issues are closed and no unchecked "Later stories" are left; while only later stories are left, the epic stays open with the `increment-done` label; run it by hand from the Actions tab to check every open epic, with a dry run if wanted.

**Dependencies:** stories have "blocked by" links. Creating a branch for a story whose blockers are still open only gets a warning comment, and the `dependencies` CI job (`tools/check_blockers.py`) fails while any blocker is open, so `ci-ok` and the `main` ruleset block the merge. After a blocker closes, re-run the job or push again. A PR stacked on another PR's branch only gets a warning, because its blockers are usually the stories below it; the job checks again once the PR targets `main` (DEC-196.2).

**Agents** ask before committing only when they work on a member's own computer (DEC-058, refining DEC-053): there, changes land in the member's working copy and local branches, so the agent shows the change and commits and pushes only after the member approves. An agent that works in its own cloud copy of the repository commits and pushes to the story branch without asking, and opens or updates the draft PR; the review of the PR is the approval step. A human still approves and merges every PR (S-2). Agents never push to `main`, force-push or rewrite history.

**Where agents work** (DEC-061): code and repository docs work happens in the agent's own cloud copy of the repository by default, where it can build, test, commit, push and open the draft PR by itself; the member then runs `git pull`. An agent works on a member's computer only when the files live only there (such as the Word deliverables in `docs/deliverables` on the member's computer), when the work needs a tool, program or signed-in account that exists only there, or when the member asks. There it uses folder access to read and edit files, Remote Control only to run commands, and asks before every commit and push (DEC-058). In a cloud session `tools/open_pr.py` fails (it calls `gh repo view`, and GraphQL is blocked there with HTTP 403): open the draft PR with the GitHub `create_pull_request` tool, using the title and body `open_pr.py` would build, then set labels, milestone and assignee with `gh api -X PATCH repos/team1-sp/project/issues/<pr>`.

## 2. Commits and PR titles

PRs are squash-merged, so **the PR title becomes the commit on `main`** (a PR with others stacked on it is merged with a merge commit whose title is also the PR title, §4). It must be a [Conventional Commit](https://www.conventionalcommits.org/en/v1.0.0/), with the story id as the scope, or the issue number for issues that are not SRS stories (DEC-050, replacing the PB id of DEC-035):

```
feat(US-1.1): Run every simulation tick in a fixed phase order
ci(#126): Move the repo workflow from ClickUp to GitHub Projects
fix(#142): Door opens without the key
```

Types: `feat`, `fix`, `test`, `refactor`, `perf`, `docs`, `build`, `ci`, `chore`, `research`, `revert`. Commits inside a branch are free-form. Squash merging keeps the PR author as the commit author; co-authors stay as `Co-authored-by:` trailers. When an AI agent made a commit, keep the tool's co-author trailer. Never commit secrets, large binaries, build output or personal paths.

## 3. Pull requests

- Body: `Closes #<issue>` (or the `no-issue` label for a docs/ci/chore PR without an issue, titled with its own number: `ci(#131): …`), what and why, how it was verified, docs updated, and the Definition of Done checklist (template in `.github/pull_request_template.md`).
- Open as a draft early; mark ready for review when CI is green. Keep PRs under about 400 changed lines.
- Review: 1 approval from a code owner (`.github/CODEOWNERS`, DEC-032, DEC-151.1). The only code owner is Işık Dönger, so every other member's PR needs Işık's approval. Area teammates are listed in CODEOWNERS as people to ask for a review; their approval does not count toward merging. Işık's own PRs need no approval: repository admins merge them through the ruleset's PR bypass. Review practice: `process/code-review.md`. The approving review states the review time on its own line (`Review: 0.5 h`), and every handoff entry ends with the story's **Effort:** line, one per story in a stack too (DEC-<PR>.1, `agents/playbooks/record-effort.md`).
- All CI green (`ci-ok`) and conversations resolved before merging. The author squash-merges, or uses **Create a merge commit** when other PRs are stacked on it (§4); the issue closes and moves to Done on the project.

**Enforcement:** the repo is public, so GitHub rulesets work on the free plan. The `main` ruleset (DEC-032) requires a PR, one code-owner approval, squash or merge-commit merges (no rebase merges) and a green `ci-ok`, and blocks force pushes and deletion. Bypass: repository admins and organization owners, only through a PR. The `Main guard` workflow still flags commits that reached `main` without a merged PR.

## 4. Merge conflicts

Other PRs get merged while a branch is open, so `main` moves under it (DEC-055). The branch's author keeps it in step; the reviewer does not resolve conflicts.

**Before starting:** list the open PRs and the files they touch (`gh pr list --state open --json number,title,files`). If one touches the same code or design docs, tell the human before you begin, so the order can be agreed; shared logs (`history/*`, `agents/state/*`) do not count.

**Sync** by merging `origin/main` into the branch (`git fetch origin` then `git merge origin/main`), never by rebasing, so nothing pushed is rewritten:

- before every push,
- before marking the PR ready for review,
- whenever the PR gets the `needs-sync` label (see below).

After the merge, build and run the tests again before pushing.

**Resolving:**

- State and history files (`agents/state/*`, `history/*`, `testing/test-checklists.md`): keep **both** sides' entries. New record ids carry the branch's GitHub number (`DEC-80.1`, `HND-147.2`; DEC-148.1, [documentation-rules.md §4](documentation-rules.md#4-entry-ids)), so two branches cannot add the same id and nothing is renumbered. `.gitattributes` marks the append-only logs (`handoff-log.md`, `decision-log.md`, `decision-index.md`, `history/problems/*`, `questions-archive.md`) `merge=union`, so a local `git merge origin/main` keeps both sides' new entries without stopping; GitHub's web conflict view ignores this, so resolve those conflicts locally. `current-status.md` and `open-questions.md` are edited in place and still need a hand merge; `current-status.md` changes only when something on it changes (DEC-149.1), so that is rare. The `docs` CI job runs `tools/check_ids.py`, which fails on a malformed or duplicate id (a union merge can keep a line twice), on a decision or problem entry missing from its index, and, in a pull request, on a new id that does not use the pull request's number. An old-form collision (both sides added the same 3-digit id before DEC-148.1) is still fixed by renumbering the branch's own entry. The hooks in `.githooks/` run the same check before every commit and merge commit, so a collision shows up locally at sync time; enable them once per clone, agent and cloud copies included, with `git config core.hooksPath .githooks`.
- Code and design docs: resolve only when both sides clearly fit together, then test. When they contradict each other (two designs, two decisions), stop and ask the human; do not pick a side.
- An agent commits a merge without asking again when it had no conflicts, or only conflicts in state and history files resolved as above. A merge that needed any other resolution is shown to the human before it is committed (DEC-053), also in a cloud copy (DEC-058).

**After ready for review:** the `Conflict flag` workflow (`tools/flag_conflicts.py`) runs after every merge to `main`. Each open PR that now conflicts gets the `needs-sync` label and one comment; the label goes away by itself once a push resolves it. The author (or the agent working on the PR) syncs as above and pushes; the reviewer then only needs to look at the merge commit, not the whole PR again. A PR with `needs-sync` is not merged.

**Stacked pull requests** (DEC-158.1): a branch may start from another open PR's branch when it needs that unmerged work (for example US-2.2 on US-2.1); its PR then uses that branch as its base, and its body says `Stacked on #<n>`. Merge the stack from the bottom up, and merge every PR that has other PRs stacked on it with **Create a merge commit**, titled with the PR title. Squash only the PRs with nothing stacked on them. Why: a squash puts the lower branch on `main` as one new commit, while the stacked branch still holds the original commits, so git sees both sides changing the same lines and the stacked PR conflicts with `main` on files that are already identical (#154, #155 and #156 did this). A merge commit keeps the original commits on `main`; when the lower branch is deleted after the merge, GitHub moves the stacked PR's base to `main` and it merges cleanly. If a lower PR was squash-merged anyway, merge `origin/main` into the stacked branch and keep the stacked branch's side of the files the lower PR already carried, then test. The `Stack flag` workflow (`tools/flag_stacks.py`) labels every open PR that has another open PR stacked on it `has-stacked-prs` and comments this rule on it once per stacked PR; the label goes away when nothing is stacked on it any more. GitHub cannot pick the merge method for a PR, so the person merging chooses it in the merge dropdown. While a PR is stacked, CI runs only the quick checks (format, docs, the `headless` build and tests, PR hygiene, secrets); the Windows and macOS builds run once GitHub retargets it to `main` (DEC-196.2).

## 5. Tags / releases

Increment deliverables get an annotated tag `inc-1`, `inc-2`, `final` on `main`, aligned with the sprint review.

## 6. Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-10-12 | Proposed | claude-code/sonnet-5.5/012r |
| 2026-10-15 | Rewritten to the accepted repo plan: trunk-based, PB branch names, Conventional Commit PR titles, CODEOWNERS review, main guard | claude-code (session 0171) |
| 2026-10-23 | Only Işık and the advisor approve; Işık's PRs need no approval; `main` ruleset (DEC-032) | claude-code (session 0171) |
| 2026-10-15 | Issue start automation (branch and draft PR from ClickUp issues) | claude-code (session 0171) |
| 2026-10-24 | PR title scope is the PB id: `<type>(PB-<nnn>): …` (DEC-035) | claude-code (PB-002 session) |
| 2026-10-27 | Only `fix/` branches may use a bare issue number; pattern written out | claude-code |
| 2026-11-11 | GitHub Projects replaces ClickUp: issue-number branches, story-id PR scopes; creating a branch moves the card to In progress and new PRs are filled from the issue (DEC-050) | claude (issue #126) |
| 2026-11-22 | The advisor is no longer a code owner; Işık Dönger is the only approver (DEC-151.1) | claude-code (PR #151) |
| 2026-11-22 | §4: record ids carry the GitHub number; `merge=union` for append-only logs; `check_ids.py` matches new ids to the PR (DEC-148.1) | claude-code (PR #148) |
| 2026-11-12 | Agents ask before committing instead of before pushing (DEC-053); `tools/open_pr.py` opens the filled draft PR and the PR fill workflow is removed (DEC-054); merge-conflict rules, `check_ids.py` and the `needs-sync` flag (DEC-055) | claude (ci/131) |
| 2026-11-15 | Agents ask before committing only on a member's computer; in a cloud copy they commit and push without asking (DEC-058) | claude (US-1.2 thread) |
| 2026-11-16 | Where agents work: cloud copy by default, a member's computer only when needed, and the cloud fallback for `open_pr.py` (DEC-061); the `Epic close` workflow (DEC-062) | claude (ci/136) |
| 2026-11-24 | Stacked PRs: a PR with others stacked on it is merged with a merge commit; the `Stack flag` workflow reminds (DEC-158.1) | claude (ci/158) |
| 2026-12-02 | Stacked PRs run only the quick CI checks and warn on open blockers until they target `main` (DEC-196.2) | claude-code (PR #196) |
| 2026-12-03 | Review time in the approving review; Effort line per story in handoffs (DEC-<PR>.1) | claude-code (PR #<PR>) |
