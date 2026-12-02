"""Renumber the requirements so their ids run 1..n without gaps, and fix every reference (DEC-152.3).

The SRS numbers requirements from 1 without gaps in each group. Instead of renumbering by hand,
edit docs/requirements/ freely and run this script; it needs no AI:

- **Add** a requirement: put its line where it belongs, with any placeholder id in its group,
  for example `- **srs.fr.14.new** ...` (or `srs.fr.14.new2` for a second one), plus its
  `  - Use cases: ...` line. Reference it elsewhere by the same placeholder if needed.
- **Remove** a requirement: delete its two lines. References to it are reported, not guessed.
- **Move** one to another group: move its lines to that file; it gets that group's next number.

Then run `python tools/renumber_requirements.py`. It numbers every functional group
(srs.fr.<n>.*) in file order and every non-functional group (srs.nfr.<n>.*) in file order,
rewrites each changed id in one pass across all tracked text files (so 14.15 -> 14.16 never
chains into 14.17), and appends the old -> new table to docs/requirements/renumbering.md.
History is never rewritten: docs/history/, the handoff log and docs/research/ keep the ids they
were written with, and renumbering.md lets a reader trace them. `srs.fr.0.*` is an example id.

Pending change files (docs/requirements/changes/, DEC-153.1) are rewritten too, so their target
ids stay right; feature work writes those files and tools/apply_requirement_changes.py applies
them and then calls this script.

User stories are numbered the same way (DEC-<PR>.2): the `## US-<n>.<k>` headings of each epic file
run 1..n in file order, a new story may carry a placeholder (`## US-14.new ...`), and every
`US-<n>.<k>` reference is rewritten, docs/requirements/stories.md included. A removed story's id
is then taken by the next story, so the script refuses while a story whose id would change has a
branch on origin (`<type>/us-<n>.<k>-...`): the Issue start workflow finds the issue from the
branch name. Merge or rename that branch first, or pass --no-branch-check when origin cannot be
reached and you have checked by hand. Issue titles follow on the next story sync
(tools/sync_stories.py).

It stops without writing anything when a removed id is still referenced outside history, and
lists where. `--check` only reports whether a renumbering is needed (CI runs it).

Usage: python tools/renumber_requirements.py [--check] [--no-branch-check] [repo root]
"""
import datetime
import pathlib
import re
import subprocess
import sys

REQ = "docs/requirements"
LOG = f"{REQ}/renumbering.md"
SKIP = ("docs/history/", "docs/agents/state/handoff-log.md", "docs/research/", "tools/renumber_requirements.py", f"{REQ}/README.md", LOG,
        "tools/apply_requirement_changes.py", "tools/tests/")  # tool tests use their own example ids  # history and human-only notes; pending change files ARE rewritten
TEXT = {".md", ".cpp", ".hpp", ".h", ".c", ".py", ".proto", ".txt", ".cmake", ".json", ".yml", ".yaml", ".toml",
        ".ini", ".cfg"}
ID = re.compile(r"\bsrs\.(n?fr)\.(\d+)\.(\w+)\b")
FR_LINE = re.compile(r"^- \*\*srs\.fr\.(\d+)\.(\w+)\*\* ")
NFR_LINE = re.compile(r"^(- \*\*|\| )srs\.nfr\.(\d+)\.(\w+)(\*\* | \|)")
GROUP = re.compile(r"^group: srs\.fr\.(\d+)$", re.MULTILINE)
STORY_ID = re.compile(r"\bUS-(\d+)\.(\d+|new\d*)\b")      # US-0.* is the example id
STORY_HEAD = re.compile(r"^## US-(\d+)\.(\d+|new\d*) ")


def tracked(root):
    out = subprocess.run(["git", "-C", str(root), "ls-files"], capture_output=True, text=True, check=True).stdout
    for rel in out.splitlines():
        if pathlib.PurePosixPath(rel).suffix in TEXT and (root / rel).is_file():
            yield rel


def plan(root):
    """Return (mapping old id -> new id for every requirement line, errors)."""
    mapping, errors = {}, []
    for path in sorted((root / REQ / "functional").glob("ep-*.md")):
        text = path.read_text(encoding="utf-8")
        group = int(GROUP.search(text).group(1))
        number = 0
        for line in text.split("\n"):
            match = FR_LINE.match(line)
            if match:
                number += 1
                old = f"srs.fr.{match.group(1)}.{match.group(2)}"
                if old in mapping:
                    errors.append(f"{old} appears twice in {REQ}/functional; give the new one a placeholder like srs.fr.{group}.new")
                mapping[old] = f"srs.fr.{group}.{number}"
    counters = {}
    for path in sorted((root / REQ / "non-functional").glob("*.md")):
        for line in path.read_text(encoding="utf-8").split("\n"):
            match = NFR_LINE.match(line)
            if match:
                group = int(match.group(2))
                counters[group] = counters.get(group, 0) + 1
                old = f"srs.nfr.{group}.{match.group(3)}"
                if old in mapping:
                    errors.append(f"{old} appears twice in {REQ}/non-functional")
                mapping[old] = f"srs.nfr.{group}.{counters[group]}"
    return mapping, errors


def plan_stories(root):
    """Return (mapping old story id -> new story id, errors): headings numbered 1..n per epic."""
    mapping, errors = {}, []
    for path in sorted((root / REQ / "functional").glob("ep-*.md")):
        text = path.read_text(encoding="utf-8")
        group = int(GROUP.search(text).group(1))
        number = 0
        for line in text.split("\n"):
            match = STORY_HEAD.match(line)
            if match:
                number += 1
                old = f"US-{match.group(1)}.{match.group(2)}"
                if int(match.group(1)) != group:
                    errors.append(f"{old} is in the file of group {group}; stories do not move between epics")
                if old in mapping:
                    errors.append(f"{old} appears twice in {REQ}/functional; give the new one a placeholder like US-{group}.new")
                mapping[old] = f"US-{group}.{number}"
    return mapping, errors


def story_branches(root, olds):
    """Branches on origin named after a story in `olds`; None when origin cannot be read."""
    result = subprocess.run(["git", "-C", str(root), "ls-remote", "--heads", "origin"], capture_output=True, text=True)
    if result.returncode != 0:
        return None
    wanted = {old.lower() for old in olds}
    found = []
    for line in result.stdout.splitlines():
        name = line.split("refs/heads/", 1)[-1]
        match = re.search(r"/(us-\d+\.\d+)-", name)
        if match and match.group(1) in wanted:
            found.append(name)
    return found


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    check = "--check" in argv
    branch_check = "--no-branch-check" not in argv
    rest = [a for a in argv if not a.startswith("--")]
    root = pathlib.Path(rest[0] if rest else ".").resolve()
    mapping, errors = plan(root)
    stories, story_errors = plan_stories(root)
    errors += story_errors
    changed = {old: new for old, new in mapping.items() if old != new}
    moved_stories = {old: new for old, new in stories.items() if old != new}

    # Ids before the edit that no longer exist: removed requirements (or typos) still referenced.
    files = [rel for rel in tracked(root) if not rel.startswith(SKIP)]
    dangling = []
    texts = {}
    for rel in files:
        text = (root / rel).read_text(encoding="utf-8", errors="surrogateescape")
        texts[rel] = text
        for number, line in enumerate(text.split("\n"), 1):
            for match in ID.finditer(line):
                if match.group(0) not in mapping and match.group(2) != "0":  # srs.fr.0.0 = template example
                    dangling.append(f"{rel}:{number}: {match.group(0)} is not a requirement (removed, or a typo)")
            for match in STORY_ID.finditer(line):
                if match.group(0) not in stories and match.group(1) != "0":
                    dangling.append(f"{rel}:{number}: {match.group(0)} is not a user story (removed, or a typo)")
    errors += dangling

    if check:
        for error in errors:
            print(f"::error::{error}")
        for kind, ids in (("requirement", changed), ("user story", moved_stories)):
            if ids:
                print(f"::error::{len(ids)} {kind} id(s) are out of order or placeholders "
                      f"(e.g. {next(iter(ids))} -> {next(iter(ids.values()))}); run `python tools/renumber_requirements.py`")
        if not errors and not changed and not moved_stories:
            print("Requirement and story ids run 1..n without gaps and every reference resolves.")
        return 1 if errors or changed or moved_stories else 0

    if errors:
        for error in errors:
            print(f"error: {error}")
        print("Nothing was changed. Fix the references above (point them at the replacing requirement), then run again.")
        return 1
    if not changed and not moved_stories:
        print("Nothing to renumber.")
        return 0
    shifted = [old for old in moved_stories if old.split(".")[1].isdigit()]
    index = root / REQ / "stories.md"
    waiting = [old for old in shifted if index.exists() and re.search(rf"^\| {re.escape(old)} \|[^|]*\|[^|]*\| new \|",
                                                                     index.read_text(encoding="utf-8"), re.MULTILINE)]
    if waiting:
        print(f"error: {', '.join(waiting)} would change id while its issue is still being created (Issue `new` in "
              f"{REQ}/stories.md). Record the issue number the story sync printed first.")
        return 1
    if shifted and branch_check:
        branches = story_branches(root, shifted)
        if branches is None:
            print("error: cannot list the branches on origin to check that no story being renumbered is in "
                  "progress. Run again with network access, or check by hand and pass --no-branch-check.")
            return 1
        if branches:
            for name in branches:
                print(f"error: branch {name} works on a story whose id would change")
            print("Nothing was changed. Merge or rename those branches first (the Issue start workflow finds the "
                  "issue from the branch name).")
            return 1

    def swap(match):
        return changed.get(match.group(0), match.group(0))

    def swap_story(match):
        return moved_stories.get(match.group(0), match.group(0))

    touched = []
    for rel, text in texts.items():
        new = STORY_ID.sub(swap_story, ID.sub(swap, text))
        if new != text:
            (root / rel).write_text(new, encoding="utf-8", errors="surrogateescape")
            touched.append(rel)
    log = root / LOG
    head = log.read_text(encoding="utf-8") if log.exists() else "# Requirement Renumbering\n"
    rows = "\n".join(f"| {old} | {new} |" for old, new in {**changed, **moved_stories}.items())
    log.write_text(head.rstrip("\n") + f"\n\n## {datetime.date.today().isoformat()}\n\n| Old | New |\n| --- | --- |\n{rows}\n",
                   encoding="utf-8")
    print(f"renumbered {len(changed)} requirement id(s) and {len(moved_stories)} story id(s) in {len(touched)} "
          f"file(s); table added to {LOG}")
    return 0



if __name__ == "__main__":
    sys.exit(main())
