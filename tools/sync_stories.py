"""Keep the GitHub story and epic issues in step with docs/requirements/ (DEC-195.3).

docs/requirements/ is the source of the user stories: the epic files hold each story's heading,
sentence and requirements, and docs/requirements/stories.md holds its points, milestone and
issue. This script compares them with the issues and, with --apply, makes the issues match. It
uses the REST API through `gh api` and no AI. It changes, for each story with an issue:

- the title: `US-<n>.<k> <heading>` (`US-<n>.<k> (in part) <heading>` when the issue covers part);
- the top of the body, up to the end of the "Acceptance criteria" list: the story sentence, the
  epic, use cases and points line, and one checkbox per requirement. A ticked box stays ticked
  while its requirement keeps its id or its wording. Everything below the list ("Work so far",
  notes, the footer) is kept as it is;
- the `uc:UC-xx` labels (from the requirements' use cases; other labels are left alone), the
  milestone, and the sub-issue link to its epic's issue.

For each epic issue it sets the title `EP-<nn> <title>`, the epic sentence, the counts line and
the "Later stories" checklist (the stories without an issue, or covered only in part). A story
row with Issue `new` gets a new issue under its epic (labels copied from the epic's `area:`
labels); the script prints the number, which the next change records in stories.md. An open
story issue that no row names is closed as "not planned" with a comment: its story was removed.
Closed issues are never reopened, and Projects board fields (status, sprint, assignee) are never
touched.

Blocked-by links come from docs/requirements/dependencies.md (DEC-214.2): for each row it adds the
missing GitHub issue dependency "blocked by" between the story issues, through the REST issue
dependencies API (closed story issues are left alone). It never removes a link; a link on GitHub that the file does not list is
reported. A story without an issue number is skipped; issues that this run creates are linked in
the same run, after they exist. Every write is followed by a pause of about 1.2 s
(SYNC_WRITE_PAUSE), and a 403 or 429 rate-limit answer is retried after its Retry-After or
X-RateLimit-Reset time, or with a growing backoff (DEC-214.3).

Without --apply (or with --check) it only lists the differences and exits 1 when there are any.
The `Story sync` workflow runs --apply after every push to main that changes docs/requirements/,
and either mode by hand.

Usage: python tools/sync_stories.py [--check | --apply] [--repo <owner/name>] [repo root]
"""
import json
import os
import pathlib
import re
import subprocess
import sys
import time

REQ = "docs/requirements"
INDEX_ROW = re.compile(r"^\| (US-\d+\.\d+) \| (\d+) \| ([^|]*) \| (#\d+|new|—) \| ([^|]*) \|$")
STORY_HEAD = re.compile(r"^## (US-\d+\.\d+) (.+)$")
FR = re.compile(r"^- \*\*(srs\.fr\.\d+\.\d+)\*\* (.+)$")
MAP = re.compile(r"^  - Use cases: ([^;]+);")
CRITERIA = re.compile(r"^### Acceptance criteria\s*$", re.MULTILINE)
BOX = re.compile(r"^- \[([ xX])\] \*\*(srs\.fr\.[\w.]+)\*\* (.*)$")
LATER = re.compile(r"^#{2,6}\s+Later stories\s*$", re.MULTILINE)
NEXT = re.compile(r"^(?:#{1,6}[ \t].*|---[ \t\r]*)$", re.MULTILINE)
STORY_TITLE = re.compile(r"^(US-\d+\.\d+)( \(in part\))? ")
DEP_ROW = re.compile(r"^\| (US-\d+\.\d+) \| (US-\d+\.\d+(?:, US-\d+\.\d+)*) \| ([^|]*) \|$")
WRITE_PAUSE = float(os.environ.get("SYNC_WRITE_PAUSE", "1.2"))   # seconds after each write
MAX_TRIES = 6


# ---------------------------------------------------------------- the files

def load(root):
    """Return (epics, stories): epics by number, stories by id in file order."""
    epics, stories = {}, {}
    for path in sorted((root / REQ / "functional").glob("ep-*.md")):
        text = path.read_text(encoding="utf-8")
        front = dict(x.split(": ", 1) for x in text.split("\n---\n", 1)[0].splitlines() if ": " in x)
        number = int(front["epic"][3:])
        heading = re.search(r"^# EP-\d+ (.+)$", text, re.MULTILINE).group(1).strip()
        epic = {"number": number, "title": front.get("epic_title", heading).strip(),
                "sentence": re.search(r"^\*\*Epic:\*\* (.+)$", text, re.MULTILINE).group(1).strip(), "stories": []}
        epics[number] = epic
        current = None
        for line in text.split("\n"):
            head = STORY_HEAD.match(line)
            if head:
                current = {"id": head.group(1), "heading": head.group(2).strip(), "epic": number, "frs": []}
                stories[current["id"]] = current
                epic["stories"].append(current["id"])
            elif current and line.startswith("**Story:** "):
                current["sentence"] = line[len("**Story:** "):].strip()
            elif current and FR.match(line):
                m = FR.match(line)
                current["frs"].append({"id": m.group(1), "text": m.group(2).strip(), "uc": []})
            elif current and MAP.match(line) and current["frs"]:
                current["frs"][-1]["uc"] = re.findall(r"UC-\d+", MAP.match(line).group(1))
    for number, line in enumerate((root / REQ / "stories.md").read_text(encoding="utf-8").split("\n"), 1):
        m = INDEX_ROW.match(line)
        if not m:
            continue
        story = stories[m.group(1)]
        story.update(points=int(m.group(2)), milestone=None if m.group(3) == "—" else m.group(3),
                     issue=None if m.group(4) == "—" else m.group(4).lstrip("#"),
                     scope=None if m.group(5) == "all" else [x.strip() for x in m.group(5).split(",")])
    return epics, stories


def load_dependencies(root):
    """Blocked-by lists by story id, from docs/requirements/dependencies.md ({} when it is missing)."""
    path = root / REQ / "dependencies.md"
    deps = {}
    if path.exists():
        for line in path.read_text(encoding="utf-8").split("\n"):
            m = DEP_ROW.match(line)
            if m:
                deps[m.group(1)] = [x.strip() for x in m.group(2).split(",")]
    return deps


def covered(story):
    frs = story["frs"]
    return [fr for fr in frs if fr["id"] in story["scope"]] if story["scope"] else frs


def id_range(frs):
    ids = [fr["id"] for fr in frs]
    nums = [int(x.rsplit(".", 1)[1]) for x in ids]
    if len(ids) == 1:
        return ids[0]
    if nums == list(range(nums[0], nums[0] + len(nums))):
        return f"{ids[0]} to {ids[-1]}"
    return ", ".join(ids)


def story_title(story):
    return f"{story['id']}{' (in part)' if story['scope'] else ''} {story['heading']}"


def story_head(story, epic, old_body):
    """The generated top of a story issue's body, keeping ticked boxes."""
    ticked_ids, ticked_texts = set(), set()
    for line in (old_body or "").split("\n"):
        m = BOX.match(line.strip())
        if m and m.group(1) in "xX":
            ticked_ids.add(m.group(2))
            ticked_texts.add(m.group(3).strip())
    frs = covered(story)
    ucs = sorted({uc for fr in frs for uc in fr["uc"]}, key=lambda x: int(x[3:]))
    points = f"part of {story['id']}" if story["scope"] else str(story["points"])
    lines = [f"**User story:** {story['sentence']}", "",
             f"**Epic:** EP-{epic['number']:02d} {epic['title']} · **Use cases:** {', '.join(ucs) or '—'} · "
             f"**Story points:** {points}", ""]
    if story["scope"]:
        lines += [f"Only these requirements of {story['id']} are in this issue. The rest of the story stays in the "
                  "epic's later stories.", ""]
    lines += ["### Acceptance criteria", "",
              f"Done when every functional requirement below is met ({id_range(frs)}, SRS A Section 6.1).", ""]
    for fr in frs:
        mark = "x" if fr["id"] in ticked_ids or fr["text"] in ticked_texts else " "
        lines.append(f"- [{mark}] **{fr['id']}** {fr['text']}")
    return "\n".join(lines)


def story_tail(old_body):
    """What follows the acceptance criteria list in an existing body, kept as it is."""
    body = (old_body or "").replace("\r\n", "\n")
    m = CRITERIA.search(body)
    if not m:
        return body.strip() and "\n\n" + body.strip()
    lines = body[m.end():].split("\n")
    i, seen_box = 0, False
    while i < len(lines):
        line = lines[i].strip()
        if line.startswith("- ["):
            seen_box = True
        elif line and (seen_box or NEXT.match(line)):
            break       # the first line after the list, or a heading or rule when the list is empty
        i += 1
    rest = "\n".join(lines[i:]).strip()
    return "\n\n" + rest if rest else ""


NEW_TAIL = "\n\n---\nSource: docs/requirements/ (tools/sync_stories.py).\n\n---\n_Generated by [Claude Code](https://claude.ai/code)_"


def epic_parts(epic, stories):
    """Generated (sentence line, counts line, later stories section) of an epic issue."""
    own = [stories[s] for s in epic["stories"]]
    planned = {}
    for s in own:
        if s.get("issue") or s.get("milestone"):
            planned[s.get("milestone") or "no milestone"] = planned.get(s.get("milestone") or "no milestone", 0) + 1
    split = ", ".join(f"{n} in {m}" for m, n in planned.items())
    counts = (f"**Source:** SRS A Section 6.3, EP-{epic['number']:02d} · **Stories:** {len(own)}"
              f"{f' ({split})' if split else ''} · **Story points:** {sum(s['points'] for s in own)}")
    later = [s for s in own if not s.get("issue") or s.get("scope")]
    section = ["### Later stories", "",
               "Not planned yet. To plan one, give it a milestone and `new` in `docs/requirements/stories.md`; "
               "the story sync then creates its issue under this epic.", ""]
    section += [f"- [ ] **{s['id']}** {s['heading']} · {s['points']} SP · {id_range(s['frs'])}" for s in later] or ["None."]
    return f"> {epic['sentence']}", counts, "\n".join(section)


def epic_body(epic, stories, old_body):
    sentence, counts, later = epic_parts(epic, stories)
    body = (old_body or "").replace("\r\n", "\n").strip()
    if not body:
        return f"{sentence}\n\n{counts}\n\n{later}"
    lines = body.split("\n")
    quote = next((i for i, x in enumerate(lines) if x.startswith("> ")), None)
    if quote is None:
        lines[0:0] = [sentence, ""]
    else:
        lines[quote] = sentence
    source = next((i for i, x in enumerate(lines) if x.startswith("**Source:**")), None)
    if source is None:
        at = (quote or 0) + 2
        lines[at:at] = [counts, ""]
    else:
        lines[source] = counts
    body = "\n".join(lines)
    m = LATER.search(body)
    if not m:
        cut = re.search(r"^---\s*$", body, re.MULTILINE)
        at = cut.start() if cut else len(body)
        return (body[:at].rstrip() + "\n\n" + later + "\n\n" + body[at:].lstrip()).strip()
    end = NEXT.search(body, m.end() + 1)
    rest = body[end.start():] if end else ""
    return (body[:m.start()] + later + ("\n\n" + rest if rest else "")).strip()


# ---------------------------------------------------------------- GitHub

RUN = subprocess.run      # replaced in the tests
SLEEP = time.sleep


def split_response(text):
    """(status, headers, body) of `gh api --include` output."""
    text = text or ""
    head, sep, body = text.replace("\r\n", "\n").partition("\n\n")
    if not head.startswith("HTTP/"):
        return 0, {}, text
    lines = head.split("\n")
    parts = lines[0].split()
    status = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 0
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            key, value = line.split(":", 1)
            headers[key.strip().lower()] = value.strip()
    return status, headers, body


def rate_limit_wait(status, headers, body, attempt, now=None):
    """Seconds to wait before retrying a rate-limited request, or None when it is another error."""
    if status not in (403, 429):
        return None
    if headers.get("retry-after", "").isdigit():
        return float(headers["retry-after"])
    if headers.get("x-ratelimit-remaining") == "0" and headers.get("x-ratelimit-reset", "").isdigit():
        return max(1.0, int(headers["x-ratelimit-reset"]) - (now or time.time()) + 1)
    if status == 429 or "rate limit" in (body or "").lower():
        return 60.0 * 2 ** attempt      # secondary rate limit without a time: wait at least a minute
    return None


def gh(*args, body=None):
    write = body is not None or any(a in ("POST", "PATCH", "PUT", "DELETE") for a in args)
    cmd = ["gh", "api", "--include", *args]
    if body is not None:
        cmd += ["--input", "-"]
    for attempt in range(MAX_TRIES):
        result = RUN(cmd, input=json.dumps(body) if body is not None else None, capture_output=True, text=True)
        status, headers, payload = split_response(result.stdout)
        if result.returncode == 0:
            if write:
                SLEEP(WRITE_PAUSE)
            return json.loads(payload) if payload.strip() else None
        wait = rate_limit_wait(status, headers, payload, attempt)
        if wait is None or attempt == MAX_TRIES - 1:
            raise RuntimeError(f"gh api {' '.join(args[:3])} failed: {result.stderr.strip() or status}")
        print(f"rate limited (HTTP {status}) on gh api {' '.join(args[:3])}; retrying in {wait:.0f} s")
        SLEEP(wait)


def gh_pages(path):
    items, page = [], 1
    sep = "&" if "?" in path else "?"
    while True:
        batch = gh(f"{path}{sep}per_page=100&page={page}") or []
        items += batch
        if len(batch) < 100:
            return items
        page += 1


def parent_of(repo, number):
    try:
        return gh(f"repos/{repo}/issues/{number}/parent")
    except RuntimeError as exc:
        if "404" in str(exc) or "Not Found" in str(exc):
            return None
        raise


def labels_of(issue):
    return {label["name"] for label in issue.get("labels", [])}


def norm(text):
    return "\n".join(line.rstrip() for line in (text or "").replace("\r\n", "\n").strip().split("\n"))


# ---------------------------------------------------------------- compare and apply

class Plan:
    def __init__(self):
        self.actions = []   # (description, callable or None)

    def add(self, text, do=None):
        self.actions.append((text, do))


def build(repo, epics, stories):
    plan = Plan()
    plan.issues = {}
    issues = [i for i in gh_pages(f"repos/{repo}/issues?state=all&labels=type:story") if "pull_request" not in i]
    epic_issues = [i for i in gh_pages(f"repos/{repo}/issues?state=all&labels=type:epic") if "pull_request" not in i]
    by_number = {str(i["number"]): i for i in issues}
    plan.issues = by_number
    epic_by_number = {}
    for i in epic_issues:
        m = re.match(r"EP-(\d+) ", i["title"])
        if m:
            epic_by_number[int(m.group(1))] = i
    milestones = {m["title"]: m["number"] for m in gh_pages(f"repos/{repo}/milestones?state=all")}
    uc_labels = {x["name"] for x in gh_pages(f"repos/{repo}/labels") if x["name"].startswith("uc:")}
    named = {s["issue"] for s in stories.values() if s.get("issue") and s["issue"] != "new"}

    for number, epic in epics.items():
        if number not in epic_by_number:
            plan.add(f"error: EP-{number:02d} has no issue labelled type:epic titled 'EP-{number:02d} ...'")

    # Rows marked `new` whose issue the sync already created: matched by title among unnamed issues.
    for story in stories.values():
        if story.get("issue") != "new":
            continue
        match = [i for i in issues if str(i["number"]) not in named and STORY_TITLE.match(i["title"])
                 and STORY_TITLE.match(i["title"]).group(1) == story["id"]]
        if match:
            story["issue"] = str(match[0]["number"])
            named.add(story["issue"])
            plan.add(f"note: {story['id']} is #{story['issue']}; record `#{story['issue']}` in {REQ}/stories.md")

    for story in stories.values():
        epic = epics[story["epic"]]
        epic_issue = epic_by_number.get(story["epic"])
        if story.get("milestone") and not story.get("issue"):
            plan.add(f"error: {story['id']} has milestone {story['milestone']} but no issue; write `new` to create one")
        if story.get("milestone") and story["milestone"] not in milestones:
            plan.add(f"error: {story['id']}: milestone {story['milestone']!r} does not exist on GitHub")
            continue
        wanted_uc = {f"uc:{uc}" for fr in covered(story) for uc in fr["uc"]} & uc_labels
        if story.get("issue") == "new":
            if not epic_issue:
                continue
            labels = sorted({"type:story"} | {x for x in labels_of(epic_issue) if x.startswith("area:")} | wanted_uc)
            body = story_head(story, epic, "") + NEW_TAIL
            payload = {"title": story_title(story), "body": body, "labels": labels}
            if story.get("milestone"):
                payload["milestone"] = milestones[story["milestone"]]

            def create(payload=payload, story=story, epic_issue=epic_issue):
                made = gh(f"repos/{repo}/issues", body=payload)
                story["issue"] = str(made["number"])          # so that the links of this run can use it
                by_number[story["issue"]] = made
                gh(f"repos/{repo}/issues/{epic_issue['number']}/sub_issues", body={"sub_issue_id": made["id"]})
                print(f"created #{made['number']} for {story['id']}; record `#{made['number']}` in {REQ}/stories.md")
            plan.add(f"{story['id']}: create its issue under #{epic_issue['number']} in {story.get('milestone') or 'no milestone'}",
                     create)
            continue
        if not story.get("issue"):
            continue
        issue = by_number.get(story["issue"])
        if issue is None:
            plan.add(f"error: {story['id']}: #{story['issue']} is not an issue labelled type:story")
            continue
        n = issue["number"]
        title = story_title(story)
        if issue["title"] != title:
            plan.add(f"#{n}: title {issue['title']!r} -> {title!r}",
                     lambda n=n, title=title: gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"title": title}))
        body = story_head(story, epic, issue["body"]) + story_tail(issue["body"])
        if norm(body) != norm(issue["body"]):
            plan.add(f"#{n}: body ({story['id']} sentence, epic line or acceptance criteria)",
                     lambda n=n, body=body: gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"body": body}))
        have = labels_of(issue)
        have_uc = {x for x in have if x.startswith("uc:")}
        if have_uc != wanted_uc or "type:story" not in have:
            labels = sorted((have - have_uc) | wanted_uc | {"type:story"})
            plan.add(f"#{n}: labels {sorted(have)} -> {labels}",
                     lambda n=n, labels=labels: gh(f"repos/{repo}/issues/{n}/labels", "-X", "PUT", body={"labels": labels}))
        current = (issue.get("milestone") or {}).get("title")
        if current != story.get("milestone"):
            target = milestones.get(story.get("milestone")) if story.get("milestone") else None
            plan.add(f"#{n}: milestone {current or '—'} -> {story.get('milestone') or '—'}",
                     lambda n=n, target=target: gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"milestone": target}))
        if epic_issue:
            parent = parent_of(repo, n)
            if not parent or parent["number"] != epic_issue["number"]:
                plan.add(f"#{n}: make it a sub-issue of #{epic_issue['number']} (EP-{story['epic']:02d})",
                         lambda e=epic_issue["number"], i=issue["id"]: gh(
                             f"repos/{repo}/issues/{e}/sub_issues", body={"sub_issue_id": i, "replace_parent": True}))

    for issue in issues:
        if issue["state"] == "open" and str(issue["number"]) not in named:
            n = issue["number"]

            def close(n=n):
                gh(f"repos/{repo}/issues/{n}/comments", body={"body": (
                    "Its story is no longer in `docs/requirements/` (removed, or the issue was replaced), so it is "
                    "closed as not planned by the story sync (`tools/sync_stories.py`). See "
                    "`docs/requirements/renumbering.md` for renumbered stories.")})
                gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"state": "closed", "state_reason": "not_planned"})
            plan.add(f"#{n}: close as not planned ({issue['title']!r} is in no row of {REQ}/stories.md)", close)

    for number, epic in epics.items():
        issue = epic_by_number.get(number)
        if not issue:
            continue
        n = issue["number"]
        title = f"EP-{number:02d} {epic['title']}"
        if issue["title"] != title:
            plan.add(f"#{n}: title {issue['title']!r} -> {title!r}",
                     lambda n=n, title=title: gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"title": title}))
        body = epic_body(epic, stories, issue["body"])
        if norm(body) != norm(issue["body"]):
            plan.add(f"#{n}: body (EP-{number:02d} sentence, counts or later stories)",
                     lambda n=n, body=body: gh(f"repos/{repo}/issues/{n}", "-X", "PATCH", body={"body": body}))
    return plan


def blockers_on_github(repo, issue):
    """Numbers (as strings) of the issues that block this issue on GitHub."""
    summary = issue.get("issue_dependencies_summary")
    if summary is not None and not summary.get("total_blocked_by"):
        return set()
    return {str(i["number"]) for i in gh_pages(f"repos/{repo}/issues/{issue['number']}/dependencies/blocked_by")}


def link(repo, deps, stories, issues):
    """Plan the missing blocked-by links of dependencies.md (DEC-214.2). Never removes one.

    Returns (plan, waiting): waiting counts the links whose story or blocker has no issue number
    yet ("new" ones are created by --apply before the links are made; "—" ones are later stories).
    """
    plan = Plan()
    waiting = {"new": 0, "none": 0}

    def number(sid):
        s = stories.get(sid) or {}
        return s.get("issue")

    for sid in sorted(deps, key=lambda x: tuple(int(p) for p in x[3:].split("."))):
        for b in deps[sid]:
            if b not in stories or sid not in stories:
                plan.add(f"error: dependencies.md: {sid} <- {b}: no such story")
        n = number(sid)
        if n in (None, "new"):
            waiting["new" if n else "none"] += len(deps[sid])
            continue
        issue = issues.get(n)
        if issue is None or issue.get("state") == "closed":
            continue        # missing: reported by the issue checks; closed: a done story needs no new blocker
        have = blockers_on_github(repo, issue)
        wanted = set()
        for b in deps[sid]:
            bn = number(b)
            if bn in (None, "new"):
                waiting["new" if bn else "none"] += 1
                continue
            wanted.add(bn)
            if bn in have:
                continue
            blocker = issues.get(bn)
            if blocker is None:
                plan.add(f"error: {b}: #{bn} is not an issue labelled type:story")
                continue
            plan.add(f"#{n}: blocked by #{bn} ({sid} after {b})",
                     lambda n=n, i=blocker["id"]: gh(f"repos/{repo}/issues/{n}/dependencies/blocked_by",
                                                     body={"issue_id": i}))
        for extra in sorted(have - wanted, key=int):
            plan.add(f"note: #{n} ({sid}) is blocked by #{extra} on GitHub, not in {REQ}/dependencies.md; kept")
    story_numbers = {s.get("issue"): sid for sid, s in stories.items() if s.get("issue") not in (None, "new")}
    for n, sid in story_numbers.items():
        if sid in deps or n not in issues or issues[n].get("state") == "closed":
            continue
        for extra in sorted(blockers_on_github(repo, issues[n]), key=int):
            plan.add(f"note: #{n} ({sid}) is blocked by #{extra} on GitHub, not in {REQ}/dependencies.md; kept")
    return plan, waiting


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    apply = "--apply" in argv
    repo = os.environ.get("GITHUB_REPOSITORY", "team1-sp/project")
    rest = []
    it = iter(argv)
    for arg in it:
        if arg == "--repo":
            repo = next(it)
        elif not arg.startswith("--"):
            rest.append(arg)
    root = pathlib.Path(rest[0] if rest else ".").resolve()
    epics, stories = load(root)
    deps = load_dependencies(root)
    plan = build(repo, epics, stories)
    if not apply:
        links, waiting = link(repo, deps, stories, plan.issues)
        plan.actions += links.actions
    errors = [text for text, _ in plan.actions if text.startswith("error:")]
    changes = [(text, do) for text, do in plan.actions if do]
    for text, _ in plan.actions:
        if not apply or not _:
            print(text)
    if not apply:
        to_link = sum(1 for text, do in links.actions if do)
        print(f"blocked-by links: {to_link} to add now; {waiting['new']} more once the `new` issues exist "
              f"(the same --apply run adds them); {waiting['none']} wait for stories without an issue.")
        print(f"{len(changes)} difference(s) between {REQ}/ and the issues." if changes or errors
              else f"The issues match {REQ}/.")
        return 1 if changes or errors else 0
    failed = run(changes)
    links, waiting = link(repo, deps, stories, plan.issues)   # after the new issues exist
    for text, do in links.actions:
        if not do:
            print(text)
    link_changes = [(text, do) for text, do in links.actions if do]
    failed += run(link_changes)
    errors += [text for text, _ in links.actions if text.startswith("error:")]
    total = len(changes) + len(link_changes)
    print(f"applied {total - failed} of {total} change(s); {waiting['none']} link(s) wait for stories without an issue")
    return 1 if failed or errors else 0


def run(changes):
    failed = 0
    for text, do in changes:
        try:
            do()
            print(f"done: {text}")
        except RuntimeError as exc:
            failed += 1
            print(f"failed: {text}: {exc}")
    return failed


if __name__ == "__main__":
    sys.exit(main())
