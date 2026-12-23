# Playbook — Record the Effort of a Story

Every handoff entry carries an **Effort:** line (DEC-204.1). The team uses these lines to measure how many hours and tokens a story point really costs, for the effort estimation in SRS A Section 10. The same line is used for new work and for backfilled past work, so the two can be analysed together.

## The line

```markdown
- **Effort:** agent 1.4 h; total 2.1 h; human 0.7 h (total − agent); tokens 12.30M (input 120, output 0.21M, cache write 1.02M, cache read 11.07M); measured (session_effort.py)
```

| Part | What it is | Where it comes from |
| --- | --- | --- |
| agent | Active agent time on this story, in hours | `tools/session_effort.py` (gaps over 5 minutes count as 5 minutes) |
| total | Time the person and the agent spent on the story together, from the first step to the last: prompting, the agent working, reading, testing by hand, waiting on CI. Measured, not recalled (DEC-204.2) | `tools/session_effort.py` (gaps over 30 minutes count as 30 minutes, DEC-204.3); for a project thread, the thread's message times with the same cap. Entries backfilled before DEC-204.3 used a 15-minute cap |
| human | The part of the total when the agent was not working: the person prompting, reading, testing by hand | `total − agent`, written `human <h> h (total − agent)`. If either number is `?`, write `human ? h`. A number the person states instead is marked `(stated)` or `(estimated)` |
| tokens | All tokens of the replies for this story, with the four kinds | `tools/session_effort.py`, or the usage the Claude app shows for a project thread |
| source | `measured (session_effort.py)`, `measured (thread usage)`, `backfilled (<how>)`, or `unknown` | Say how you got the numbers |

Write `?` for a number you cannot get, never a guess presented as measured. Review time is not on this line for new work: the reviewer writes it in the approving review (see below). Backfilled entries carry it as a `review` part (DEC-204.3).

## When you finish a story (forward)

1. Run `python tools/session_effort.py --story US-x.y` from the repository folder. It reads this folder's Claude Code transcripts under `~/.claude/projects/`. On a branch named after the story the split is automatic.
2. Keep the `human` part the script prints (`total − agent`). Ask the person only if the measured times look wrong for this story.
3. Paste the line into the handoff entry.

Tools other than Claude Code (Codex and others) keep usage elsewhere: give their numbers if the tool shows them, else `tokens ?` and `source unknown`.

## Stacks

A stack writes one handoff entry per story, as before (git-workflow.md §4), and each entry gets its own Effort line. The transcript records the git branch of every step, so `session_effort.py` splits one session across the stack's stories at each branch switch. Run it once with every story of the stack (`--story US-18.1 --story US-18.2 …`).

If the session did not work on the story branches (for example it worked outside the repository folder), give each story its time span with `--window US-18.1=2026-12-01T11:17/2026-12-01T11:52`. If neither works, measure the stack as a whole and split it by story points, and write `split by SP from the stack total` as the source.

## Review time

The reviewer writes the time they spent in the body of the approving review, on its own line: `Review: 0.5 h`. It is read from GitHub with the PR, so nothing is edited after the merge. A PR merged without a review (an admin's own PR) has no review time.

For PRs merged before DEC-204.3, the backfill wrote the review time into the story's Effort line as `review <h> h (backfilled, thread)` or `review <h> h (backfilled, timeline)`: from a project thread used only for the review, else from the PR timeline (from the last of ready for review, review requested and the last commit before the review, to the approval). Gaps over 3 hours, overnight gaps and approvals after the merge are left out (`review ? h`). A PR with several stories carries it on its first story's entry.

## Backfill (one time)

Entries written before DEC-204.1 have no Effort line. For this backfill only, agents may edit earlier handoff entries, in `state/handoff-log.md` and in `history/handoff-archive/*.md`, to add the Effort line and nothing else. It happens on PR #204's branch, `docs/204-effort-in-handoffs`, before that PR merges: each member's agent makes **exactly one commit** there, titled `<github-login>: Handoff log backfill` (for example `isikdonger: Handoff log backfill`).

1. **Get the branch:** `git fetch origin docs/204-effort-in-handoffs` and `git switch docs/204-effort-in-handoffs` (or `git merge origin/docs/204-effort-in-handoffs` if you already have it).
2. **Find your entries:** the entries whose Work line names a story, issue or PR that you made. Your PRs: `gh pr list --author <github-login> --state merged --limit 100`. Older entries (`HND-0xx`) name the work in the title; match them to your PRs by story id or date.
3. **Measure each one,** from the first source that has it:
   - Claude Code on your computer: run `python tools/session_effort.py --since 2026-10-01` in the repository folder. If you worked in another folder or copy, pass that folder's transcript folder (`~/.claude/projects/<folder with every non-letter or digit replaced by ->`; on Windows `%USERPROFILE%\.claude\projects\…`). The branch split gives each story. Use `--window STORY=START/END` for a session that was not on the story branch.
   - Project threads in the Claude app: the thread's usage gives agent time and tokens, and its message times give `total` (gaps over 15 minutes count as 15 minutes). A thread or session that did several stories is split by story points.
   - Other tools or deleted chats: write `?` for what you cannot find.
4. **Human hours (optional):** ask the member once whether they remember their own hours; mark them `(estimated)`, else write `human ? h`.
5. **Source:** `backfilled (session_effort.py)`, `backfilled (thread usage)`, `backfilled (split by SP)` or `backfilled (unknown)`.
6. **Add the line** as the entry's last bullet. Change nothing else in any entry.
7. **Check and commit once:** `python tools/check_ids.py` must pass. Show the member the diff, then commit with the title `<github-login>: Handoff log backfill` and one body line per entry (`HND-46.1 US-2.1: agent 2.1 h, human 1 h, 4.2M tokens`).
8. **Push without rewriting:** `git fetch origin docs/204-effort-in-handoffs`, `git merge FETCH_HEAD` (members edit different entries, so this merges cleanly), then `git push origin docs/204-effort-in-handoffs`. Never rebase or force-push this branch. If a push is rejected, fetch and merge again.

After the backfill, the append-only rule applies again.
