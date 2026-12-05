"""Measure agent time and tokens per story from Claude Code session transcripts (DEC-204.1).

Claude Code saves every session as a JSON Lines transcript under ~/.claude/projects/<folder>/
(<session-id>.jsonl, plus <session-id>/subagents/*.jsonl for subagents). Every line has a
timestamp and the git branch of the working folder; every model reply carries its token usage.
This script reads those files and prints, for each story, the active agent time and the tokens,
ready to paste as the **Effort:** line of a handoff entry (templates/handoff.md).

Stories come from the branch name (`feat/us-18.1-...` -> US-18.1), so one session that builds a
whole stack is split per story at each branch switch. When a transcript has no useful branch
(for example a session started outside the repository), give the stories by time with --window.

Active time adds up the gaps between consecutive transcript lines, but a gap longer than --idle
minutes (default 5) counts as --idle at most, so a session left open overnight does not count.
Total time counts the same gaps with a longer cap, --total-idle (default 30 minutes, DEC-204.3): it is the
time the person and the agent spent on the story together (prompting, reading, testing by hand,
waiting on CI), measured instead of recalled. Human time is total minus agent: the part of the
total when the agent was not working (the person prompting, reading, testing by hand).

Examples:
  python tools/session_effort.py                              # all sessions of this folder
  python tools/session_effort.py --since 2026-12-01 --story US-18.1 --story US-18.2
  python tools/session_effort.py ~/.claude/projects/-home-me-project/abc.jsonl
  python tools/session_effort.py --window US-18.1=2026-12-01T11:17/2026-12-01T11:22 FILE
  python tools/session_effort.py --json > effort.json
"""
import argparse
import collections
import datetime
import json
import pathlib
import re
import sys

STORY = re.compile(r"(?:^|/)us-(\d+)[.-](\d+)(?:-|$)", re.IGNORECASE)
ISSUE = re.compile(r"^(?:feat|fix|docs|ci|refactor|test|chore|perf)/(\d+)-")
TOKEN_KINDS = ("input", "output", "cache_write", "cache_read")


def parse_time(text):
    text = text.strip().replace("Z", "+00:00")
    value = datetime.datetime.fromisoformat(text)
    if value.tzinfo is None:
        value = value.replace(tzinfo=datetime.timezone.utc)
    return value


def story_of(branch):
    """US-x.y for a story branch, #n for an issue branch, else the branch name."""
    if not branch or branch == "HEAD":
        return None
    match = STORY.search(branch)
    if match:
        return f"US-{int(match.group(1))}.{int(match.group(2))}"
    match = ISSUE.match(branch)
    if match:
        return f"#{match.group(1)}"
    return branch


def default_folder(cwd):
    """Claude Code's transcript folder for a working folder: every non-alphanumeric becomes '-'."""
    name = re.sub(r"[^A-Za-z0-9]", "-", str(cwd))
    return pathlib.Path.home() / ".claude" / "projects" / name


def transcript_files(paths):
    files = []
    for path in paths:
        path = pathlib.Path(path).expanduser()
        if path.is_dir():
            files += sorted(path.rglob("*.jsonl"))
        elif path.exists():
            files.append(path)
            side = path.with_suffix("")
            if side.is_dir():
                files += sorted(side.rglob("*.jsonl"))
    return files


def read_events(files):
    """Yield (time, branch, message_id, usage) for every transcript line with a timestamp."""
    for path in files:
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                try:
                    entry = json.loads(line)
                except json.JSONDecodeError:
                    continue
                stamp = entry.get("timestamp")
                if not stamp or not entry.get("sessionId"):
                    continue  # file-history snapshots carry a time but no session: not a step of work
                message = entry.get("message") if isinstance(entry.get("message"), dict) else {}
                usage = message.get("usage") if entry.get("type") == "assistant" else None
                yield (parse_time(stamp), entry.get("gitBranch"), entry.get("sessionId"),
                       message.get("id") or entry.get("uuid"), usage)


def parse_window(text):
    story, _, span = text.partition("=")
    start, _, end = span.partition("/")
    if not story or not start or not end:
        raise argparse.ArgumentTypeError(f"--window wants STORY=START/END, got {text!r}")
    return story, parse_time(start), parse_time(end)


def measure(events, windows=(), idle_minutes=5.0, since=None, until=None, total_idle_minutes=30.0):
    """Return {story: {"seconds", "total_seconds", "sessions", "first", "last", tokens...}}."""
    idle = idle_minutes * 60
    total_idle = total_idle_minutes * 60
    events = sorted((e for e in events if (not since or e[0] >= since) and (not until or e[0] <= until)),
                    key=lambda e: e[0])
    result = collections.defaultdict(lambda: {"seconds": 0.0, "total_seconds": 0.0, "sessions": set(), "first": None,
                                              "last": None, **{k: 0 for k in TOKEN_KINDS}})
    usage_by_id = {}
    previous = {}  # session -> time of its previous line
    for when, branch, session, message_id, usage in events:
        story = next((s for s, a, b in windows if a <= when <= b), None) or story_of(branch) or "(no story)"
        row = result[story]
        row["sessions"].add(session)
        row["first"] = min(row["first"] or when, when)
        row["last"] = max(row["last"] or when, when)
        if session in previous:
            gap = (when - previous[session]).total_seconds()
            row["seconds"] += min(gap, idle)
            row["total_seconds"] += min(gap, total_idle)
        previous[session] = when
        if usage:
            usage_by_id[(session, message_id)] = (story, usage)  # streamed replies repeat; keep the last
    for story, usage in usage_by_id.values():
        row = result[story]
        row["input"] += usage.get("input_tokens") or 0
        row["output"] += usage.get("output_tokens") or 0
        row["cache_write"] += usage.get("cache_creation_input_tokens") or 0
        row["cache_read"] += usage.get("cache_read_input_tokens") or 0
    return result


def millions(n):
    return f"{n / 1e6:.2f}M" if n >= 10_000 else str(n)


def effort_line(row):
    total = sum(row[k] for k in TOKEN_KINDS)
    agent, whole = round(row["seconds"] / 3600, 1), round(row["total_seconds"] / 3600, 1)
    return (f"agent {agent:.1f} h; total {whole:.1f} h; human {max(whole - agent, 0):.1f} h (total − agent); "
            f"tokens {millions(total)} "
            f"(input {millions(row['input'])}, output {millions(row['output'])}, "
            f"cache write {millions(row['cache_write'])}, cache read {millions(row['cache_read'])}); "
            f"measured (session_effort.py)")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("paths", nargs="*", help="transcript files or folders (default: this folder's sessions)")
    parser.add_argument("--story", action="append", default=[], help="only these stories (US-x.y or #n)")
    parser.add_argument("--since", type=parse_time, help="ignore lines before this time (ISO, UTC if no zone)")
    parser.add_argument("--until", type=parse_time, help="ignore lines after this time")
    parser.add_argument("--window", type=parse_window, action="append", default=[],
                        help="STORY=START/END: count lines in this time span for STORY, whatever the branch")
    parser.add_argument("--idle", type=float, default=5.0, help="longest gap in minutes that counts as work")
    parser.add_argument("--total-idle", type=float, default=30.0,
                        help="longest gap in minutes that counts toward the total time (person and agent)")
    parser.add_argument("--json", action="store_true", help="print JSON instead of Effort lines")
    args = parser.parse_args(argv)

    paths = args.paths or [default_folder(pathlib.Path.cwd())]
    files = transcript_files(paths)
    if not files:
        print(f"No transcripts found in {', '.join(map(str, paths))}. Pass the folder under "
              "~/.claude/projects/ that belongs to this repository.", file=sys.stderr)
        return 1
    rows = measure(read_events(files), args.window, args.idle, args.since, args.until, args.total_idle)
    if args.story:
        rows = {s: r for s, r in rows.items() if s in args.story}
    if args.json:
        out = {s: {**{k: r[k] for k in TOKEN_KINDS}, "agent_hours": round(r["seconds"] / 3600, 2),
                   "total_hours": round(r["total_seconds"] / 3600, 2),
                   "sessions": sorted(x for x in r["sessions"] if x), "first": r["first"].isoformat(),
                   "last": r["last"].isoformat()} for s, r in rows.items()}
        print(json.dumps(out, indent=2))
        return 0
    for story in sorted(rows, key=lambda s: rows[s]["first"]):
        row = rows[story]
        print(f"{story}  ({row['first']:%Y-%m-%d %H:%M} to {row['last']:%Y-%m-%d %H:%M} UTC, "
              f"{len(row['sessions'])} session(s))")
        print(f"- **Effort:** {effort_line(row)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
