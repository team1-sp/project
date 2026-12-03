# Playbook — Record the Effort of a Story

Every handoff entry carries an **Effort:** line (DEC-<PR>.1). The team uses these lines to measure how many hours and tokens a story point really costs, for the effort estimation in SRS A Section 10. The same line is used for new work and for backfilled past work, so the two can be analysed together.

## The line

```markdown
- **Effort:** agent 1.4 h; human 0.5 h (stated); tokens 12.30M (input 120, output 0.21M, cache write 1.02M, cache read 11.07M); measured (session_effort.py)
```

| Part | What it is | Where it comes from |
| --- | --- | --- |
| agent | Active agent time on this story, in hours | `tools/session_effort.py` (gaps over 5 minutes count as 5 minutes) |
| human | Hours the person spent on this story: prompting, answering, testing by hand, reading the result | The person states it; ask before writing the entry. `(stated)` for the current work, `(estimated)` when recalled later |
| tokens | All tokens of the replies for this story, with the four kinds | `tools/session_effort.py`, or the usage the Claude app shows for a project thread |
| source | `measured (session_effort.py)`, `measured (thread usage)`, `backfilled (<how>)`, or `unknown` | Say how you got the numbers |

Write `?` for a number you cannot get, never a guess presented as measured. Review time is not on this line: the reviewer writes it in the approving review (see below).

## When you finish a story (forward)

1. Run `python tools/session_effort.py --story US-x.y` from the repository folder. It reads this folder's Claude Code transcripts under `~/.claude/projects/`. On a branch named after the story the split is automatic.
2. Ask the person: "How many hours did you spend on US-x.y yourself?" Put the answer as `human <h> h (stated)`. If they do not answer, write `human ? h`.
3. Paste the line into the handoff entry.

Tools other than Claude Code (Codex and others) keep usage elsewhere: give their numbers if the tool shows them, else `tokens ?` and `source unknown`.

## Stacks

A stack writes one handoff entry per story, as before (git-workflow.md §4), and each entry gets its own Effort line. The transcript records the git branch of every step, so `session_effort.py` splits one session across the stack's stories at each branch switch. Run it once with every story of the stack (`--story US-18.1 --story US-18.2 …`).

If the session did not work on the story branches (for example it worked outside the repository folder), give each story its time span with `--window US-18.1=2026-12-01T11:17/2026-12-01T11:52`. If neither works, measure the stack as a whole and split it by story points, and write `split by SP from the stack total` as the source.

## Review time

The reviewer writes the time they spent in the body of the approving review, on its own line: `Review: 0.5 h`. It is read from GitHub with the PR, so nothing is edited after the merge. A PR merged without a review (an admin's own PR) has no review time.

## Backfill (one time)

Entries written before DEC-<PR>.1 have no Effort line. For this backfill only, agents may edit earlier handoff entries, in `state/handoff-log.md` and in `history/handoff-archive/`, to add the Effort line and nothing else. Each member does their own stories:

1. List your entries: the handoff entries whose Work line names a story or PR you made (`git log --author` and the PR list help).
2. Find the sessions:
   - Claude Code on your computer: run `python tools/session_effort.py --since 2026-11-01` in the repository folder (add the folder under `~/.claude/projects/` as an argument if you worked in another copy). Its branch split gives each story.
   - Project threads in the Claude app: open the thread that did the story and read its usage. A thread that did several stories is split by story points.
   - Other chats: ask Claude in that chat to report the tokens of the conversation, or write `tokens ?`.
3. Human hours: your best recollection, marked `(estimated)`.
4. Source: `backfilled (session_effort.py)`, `backfilled (thread usage)` or `backfilled (split by SP)`.
5. Open one PR per member with only these edits (`docs/<n>-backfill-effort-<name>`, label `no-issue`).

After the backfill, the append-only rule applies again.
