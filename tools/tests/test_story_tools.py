"""Tests for the story change and story sync tools (DEC-195.2, DEC-195.3).

Run: python3 -m unittest discover -s tools/tests
Each test builds a small example docs/requirements/ in a temporary git repository; the example
ids (EP-01, US-1.x, srs.fr.1.x) are not the real ones, and tools/renumber_requirements.py skips
this folder.
"""
import contextlib
import io
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import apply_requirement_changes as apply  # noqa: E402
import check_requirements as check  # noqa: E402
import renumber_requirements as renumber  # noqa: E402
import sync_stories as sync  # noqa: E402


def git(root, *args):
    subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True, text=True)


def quiet(func, *args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = func(*args)
    return code, out.getvalue()


EPIC = """---
epic: EP-01
group: srs.fr.1
part: engine
---

# EP-01 Example

**Epic:** As a game developer, I want an example, so that the tests have one.

{stories}"""
STORY = "## US-1.{k} {title}\n\n**Story:** As a game developer, I want {title}, so that I test.\n\n*Screens: B-0{k}*\n\n{frs}\n"
FR = "- **srs.fr.1.{n}** The Engine shall do thing {n}.\n  - Use cases: UC-0{k}; Initial Plan: —\n"
SHAPE = {1: (1, 2), 2: (3, 4), 3: (5, 6), 4: (7, 8)}      # story -> its requirements
TITLES = {1: "Alpha", 2: "Beta", 3: "Gamma", 4: "Delta"}
INDEX = ("# User Story Index\n\n| Story | Points | Milestone | Issue | Requirements |\n| --- | --- | --- | --- | --- |\n"
         "| US-1.1 | 2 | Increment 1 | #10 | all |\n| US-1.2 | 3 | — | — | all |\n| US-1.3 | 1 | — | — | all |\n"
         "| US-1.4 | 2 | — | — | all |\n")


class Repo(unittest.TestCase):
    """A repository with one example epic (EP-01, stories US-1.1 to US-1.4, srs.fr.1.1 to 1.8)."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.dir.name)
        req = self.root / "docs" / "requirements"
        (req / "functional").mkdir(parents=True)
        (req / "non-functional").mkdir()
        (req / "changes").mkdir()
        (req / "conventions.md").write_text("# Requirement Conventions\n", encoding="utf-8")
        (req / "non-functional" / "constraints.md").write_text("# Constraints\n\n- **srs.nfr.4.1** The product shall run.\n",
                                                                encoding="utf-8")
        stories = "\n".join(STORY.format(k=k, title=TITLES[k], frs="".join(FR.format(n=n, k=k) for n in frs))
                             for k, frs in SHAPE.items())
        (req / "functional" / "ep-01-example.md").write_text(EPIC.format(stories=stories), encoding="utf-8")
        (req / "stories.md").write_text(INDEX, encoding="utf-8")
        (req / "renumbering.md").write_text("# Requirement Renumbering\n", encoding="utf-8")
        (self.root / "note.md").write_text("See US-1.2, US-1.4 and srs.fr.1.3.\n", encoding="utf-8")
        git(self.root, "init", "-q")
        git(self.root, "add", "-A")
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)

    def tearDown(self):
        self.dir.cleanup()

    def change(self, text):
        (self.root / "docs/requirements/changes/900.md").write_text(
            "# Requirement changes: #900\n\nDecided by: DEC-900.1\n\n" + text, encoding="utf-8")
        git(self.root, "add", "-A")

    def epic(self):
        return (self.root / "docs/requirements/functional/ep-01-example.md").read_text(encoding="utf-8")

    def index(self):
        return (self.root / "docs/requirements/stories.md").read_text(encoding="utf-8")


REMOVE_BETA = ("## Remove story US-1.2\nReferences: US-1.1\n\n## Remove srs.fr.1.3\nReferences: srs.fr.1.4\n\n"
               "## Move srs.fr.1.4 to end of US-1.1\n\n")


class StoryChanges(Repo):
    def test_remove_story_renumbers_the_next_stories_and_their_references(self):
        self.change(REMOVE_BETA)
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        self.assertNotIn("Beta", self.epic())
        self.assertIn("## US-1.2 Gamma", self.epic())
        self.assertIn("## US-1.3 Delta", self.epic())
        self.assertNotIn("US-1.4", self.index())
        self.assertIn("| US-1.3 | 2 | — | — | all |", self.index())
        # US-1.2 was removed (-> US-1.1), US-1.4 became US-1.3, srs.fr.1.3 was removed (-> 1.4, now 1.3).
        self.assertEqual((self.root / "note.md").read_text(encoding="utf-8"), "See US-1.1, US-1.3 and srs.fr.1.3.\n")
        self.assertIn("| US-1.4 | US-1.3 |", (self.root / "docs/requirements/renumbering.md").read_text(encoding="utf-8"))
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)
        self.assertEqual(quiet(renumber.main, ["--check", str(self.root)])[0], 0)

    def test_remove_story_refuses_while_it_has_requirements(self):
        self.change("## Remove story US-1.2\nReferences: none\n")
        code, out = quiet(apply.main, ["--check", str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("still has srs.fr.1.3, srs.fr.1.4", out)

    def test_add_story_with_moves_is_a_split(self):
        self.change("## Add story at end of EP-01\nTitle: Epsilon\n"
                    "Story: As a game developer, I want epsilon, so that I test.\n"
                    "Screens: F-14\nPoints: 2\nMilestone: Increment 2\nMoves: srs.fr.1.8\n"
                    "- **RC-900.1** The Editor shall show epsilon.\n  - Use cases: UC-02; Initial Plan: —\n")
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        text = self.epic()
        story = text[text.index("## US-1.5 Epsilon"):]
        self.assertIn("*Screens: F-14*", story)
        self.assertIn("- **srs.fr.1.8** The Editor shall show epsilon.", story)
        self.assertIn("- **srs.fr.1.9** The Engine shall do thing 8.", story)
        self.assertIn("| US-1.5 | 2 | Increment 2 | new | all |", self.index())
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)

    def test_reword_story(self):
        self.change("## Reword story US-1.3\nTitle: Gamma rays\nScreens: none\nPoints: 5\nMilestone: Increment 2\n")
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        text = self.epic()
        block = text[text.index("## US-1.3 Gamma rays"):text.index("## US-1.4")]
        self.assertNotIn("*Screens:", block)
        self.assertIn("| US-1.3 | 5 | Increment 2 | — | all |", self.index())
        # A planned story without an issue passes here; the story sync reports it.
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)

    def test_story_changed_twice_is_refused(self):
        self.change("## Reword story US-1.3\nPoints: 5\n\n## Reword story US-1.3\nPoints: 3\n")
        code, out = quiet(apply.main, ["--check", str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("already changed", out)

    def test_renumbering_refuses_while_a_shifted_story_has_a_branch(self):
        origin = self.root / "origin.git"
        subprocess.run(["git", "init", "-q", "--bare", str(origin)], check=True)
        git(self.root, "-c", "user.email=t@t", "-c", "user.name=t", "commit", "-qm", "seed")
        git(self.root, "remote", "add", "origin", str(origin))
        git(self.root, "push", "-q", "origin", "HEAD:refs/heads/feat/us-1.4-delta")
        self.change(REMOVE_BETA)
        code, out = quiet(apply.main, [str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("feat/us-1.4-delta", out)
        self.assertIn("## US-1.2 Beta", self.epic())   # rolled back

    def test_index_must_match_the_headings(self):
        (self.root / "docs/requirements/stories.md").write_text(INDEX.replace("| US-1.4 | 2 | — | — | all |\n", ""),
                                                                 encoding="utf-8")
        code, out = quiet(check.main, [str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("missing ['US-1.4']", out)


class Dependencies(Repo):
    """docs/requirements/dependencies.md checks (DEC-214.2). US-1.1 is in Increment 1, the rest later."""

    def deps(self, rows, milestones=None):
        index = INDEX
        for story, milestone in (milestones or {}).items():
            index = "\n".join(l.replace(" | — | — |", f" | {milestone} | new |") if l.startswith(f"| {story} |") else l
                               for l in index.split("\n"))
        (self.root / "docs/requirements/stories.md").write_text(index, encoding="utf-8")
        (self.root / "docs/requirements/dependencies.md").write_text(
            "# Story Dependencies\n\n| Story | Blocked by | Reason |\n| --- | --- | --- |\n" + rows, encoding="utf-8")
        return quiet(check.main, [str(self.root)])

    def test_valid_file_passes(self):
        code, out = self.deps("| US-1.2 | US-1.1 | needs alpha |\n| US-1.3 | US-1.1, US-1.2 | needs both |\n")
        self.assertEqual(code, 0, out)

    def test_unknown_id_and_bad_row(self):
        code, out = self.deps("| US-1.2 | US-1.9 | ghost |\n| US-1.3 | alpha | x |\n")
        self.assertEqual(code, 1)
        self.assertIn("US-1.9 is not a story", out)
        self.assertIn("a row is", out)

    def test_cycle_is_refused(self):
        code, out = self.deps("| US-1.2 | US-1.3 | a |\n| US-1.3 | US-1.4 | b |\n| US-1.4 | US-1.2 | c |\n")
        self.assertEqual(code, 1)
        self.assertIn("blocked-by cycle", out)

    def test_no_wait_for_a_later_milestone(self):
        code, out = self.deps("| US-1.1 | US-1.2 | planned waits for later |\n"
                              "| US-1.3 | US-1.4 | increment 2 waits for final |\n",
                              {"US-1.3": "Increment 2", "US-1.4": "Final Product"})
        self.assertEqual(code, 1)
        self.assertIn("US-1.1 (Increment 1) cannot wait for US-1.2 (—)", out)
        self.assertIn("US-1.3 (Increment 2) cannot wait for US-1.4 (Final Product)", out)
        code, out = self.deps("| US-1.4 | US-1.3 | final waits for increment 2 |\n",
                              {"US-1.3": "Increment 2", "US-1.4": "Final Product"})
        self.assertEqual(code, 0, out)

    def test_sync_reads_the_rows(self):
        self.deps("| US-1.3 | US-1.1, US-1.2 | needs both |\n")
        self.assertEqual(sync.load_dependencies(self.root), {"US-1.3": ["US-1.1", "US-1.2"]})


class Result:
    def __init__(self, code, stdout, stderr=""):
        self.returncode, self.stdout, self.stderr = code, stdout, stderr


class SyncThrottle(unittest.TestCase):
    """Pause after writes and rate-limit retries of sync_stories.gh (DEC-214.3)."""

    def setUp(self):
        self.slept, self.calls = [], []
        self.old = sync.RUN, sync.SLEEP
        sync.SLEEP = self.slept.append

    def tearDown(self):
        sync.RUN, sync.SLEEP = self.old

    def answers(self, *results):
        queue = list(results)

        def run(cmd, **kwargs):
            self.calls.append(cmd)
            return queue.pop(0)
        sync.RUN = run

    def test_pause_after_a_write_only(self):
        self.answers(Result(0, "HTTP/2.0 200 OK\r\nA: b\r\n\r\n{\"x\": 1}"), Result(0, "HTTP/2.0 201 Created\n\n{}"))
        self.assertEqual(sync.gh("repos/o/r/issues/1"), {"x": 1})
        self.assertEqual(self.slept, [])
        sync.gh("repos/o/r/issues", body={"title": "t"})
        self.assertEqual(self.slept, [sync.WRITE_PAUSE])
        self.assertIn("--include", self.calls[0])

    def test_secondary_rate_limit_is_retried_after_retry_after(self):
        limited = Result(1, "HTTP/2.0 403 Forbidden\nRetry-After: 30\n\n{\"message\": \"You have exceeded a secondary rate limit\"}")
        self.answers(limited, Result(1, "HTTP/2.0 429 Too Many Requests\n\n{}"), Result(0, "HTTP/2.0 201 Created\n\n{}"))
        with contextlib.redirect_stdout(io.StringIO()):
            sync.gh("repos/o/r/issues/1/dependencies/blocked_by", body={"issue_id": 5})
        self.assertEqual(self.slept, [30.0, 120.0, sync.WRITE_PAUSE])    # Retry-After, then backoff 60 * 2^1

    def test_other_errors_are_not_retried(self):
        self.answers(Result(1, "HTTP/2.0 403 Forbidden\n\n{\"message\": \"Resource not accessible\"}", "gh: HTTP 403"))
        with self.assertRaises(RuntimeError):
            sync.gh("repos/o/r/issues", body={})
        self.assertEqual(len(self.calls), 1)

    def test_primary_limit_waits_for_the_reset(self):
        headers = {"x-ratelimit-remaining": "0", "x-ratelimit-reset": "1100"}
        self.assertEqual(sync.rate_limit_wait(403, headers, "", 0, now=1000), 101)
        self.assertIsNone(sync.rate_limit_wait(404, {}, "rate limit", 0))


class SyncLinks(unittest.TestCase):
    """Blocked-by links from dependencies.md (DEC-214.2)."""

    def setUp(self):
        self.old = sync.gh, sync.gh_pages
        self.posts = []
        on_github = {"/12/": [{"number": 11}, {"number": 99}]}
        sync.gh_pages = lambda path: next((v for k, v in on_github.items() if k in path), [])
        sync.gh = lambda *args, body=None: self.posts.append((args[0], body))

    def tearDown(self):
        sync.gh, sync.gh_pages = self.old

    def test_adds_missing_links_reports_extra_ones_and_waits_for_new_issues(self):
        stories = {"US-1.1": {"issue": "11"}, "US-1.2": {"issue": "12"}, "US-1.3": {"issue": "new"},
                   "US-1.4": {"issue": "14"}, "US-1.5": {"issue": None}}
        issues = {"11": {"number": 11, "id": 1011, "state": "open"},
                  "12": {"number": 12, "id": 1012, "state": "open", "issue_dependencies_summary": {"total_blocked_by": 2}},
                  "14": {"number": 14, "id": 1014, "state": "open", "issue_dependencies_summary": {"total_blocked_by": 0}}}
        deps = {"US-1.2": ["US-1.1"], "US-1.3": ["US-1.1"], "US-1.4": ["US-1.2", "US-1.3", "US-1.5"]}
        plan, waiting = sync.link("o/r", deps, stories, issues)
        texts = [t for t, _ in plan.actions]
        self.assertEqual(texts, ["note: #12 (US-1.2) is blocked by #99 on GitHub, not in docs/requirements/dependencies.md; kept",
                                 "#14: blocked by #12 (US-1.4 after US-1.2)"])
        self.assertEqual(waiting, {"new": 2, "none": 1})
        for _, do in plan.actions:
            if do:
                do()
        self.assertEqual(self.posts, [("repos/o/r/issues/14/dependencies/blocked_by", {"issue_id": 1012})])
        stories["US-1.3"]["issue"] = "13"          # created by the same --apply run
        issues["13"] = {"number": 13, "id": 1013, "state": "open", "issue_dependencies_summary": {"total_blocked_by": 0}}
        plan, waiting = sync.link("o/r", deps, stories, issues)
        self.assertIn("#13: blocked by #11 (US-1.3 after US-1.1)", [t for t, _ in plan.actions])
        self.assertIn("#14: blocked by #13 (US-1.4 after US-1.3)", [t for t, _ in plan.actions])
        self.assertEqual(waiting, {"new": 0, "none": 1})


class SyncBodies(unittest.TestCase):
    STORY = {"id": "US-9.2", "heading": "Reports", "epic": 9, "points": 3, "milestone": "Increment 1", "issue": "7",
             "scope": None, "sentence": "As a game developer, I want reports, so that I see bugs.",
             "frs": [{"id": "srs.fr.9.4", "text": "The Engine shall write a report.", "uc": ["UC-08"]},
                     {"id": "srs.fr.9.5", "text": "The Editor shall show it.", "uc": ["UC-02", "UC-08"]}]}
    EPIC = {"number": 9, "title": "Bug Detection", "sentence": "As a game developer, I want bugs found.", "stories": ["US-9.2"]}

    def test_story_body_keeps_ticks_and_everything_below_the_criteria(self):
        old = ("**User story:** old\n\n### Acceptance criteria\n\n- [x] **srs.fr.9.3** The Engine shall write a report.\n"
               "- [ ] **srs.fr.9.4** Old wording.\n\n### Work so far\n\n#12 did it.\n\n---\n_footer_")
        body = sync.story_head(self.STORY, self.EPIC, old) + sync.story_tail(old)
        self.assertIn("- [x] **srs.fr.9.4** The Engine shall write a report.", body)    # same wording, new id
        self.assertIn("- [ ] **srs.fr.9.5** The Editor shall show it.", body)
        self.assertIn("**Use cases:** UC-02, UC-08 · **Story points:** 3", body)
        self.assertIn("(srs.fr.9.4 to srs.fr.9.5, SRS A Section 6.1)", body)
        self.assertTrue(body.endswith("### Work so far\n\n#12 did it.\n\n---\n_footer_"))
        self.assertEqual(sync.story_title(self.STORY), "US-9.2 Reports")

    def test_in_part_issue(self):
        story = dict(self.STORY, scope=["srs.fr.9.5"])
        self.assertEqual(sync.story_title(story), "US-9.2 (in part) Reports")
        body = sync.story_head(story, self.EPIC, "")
        self.assertNotIn("srs.fr.9.4", body)
        self.assertIn("**Story points:** part of US-9.2", body)

    def test_epic_body_lists_later_stories_and_keeps_the_rest(self):
        later = dict(self.STORY, id="US-9.3", heading="Replays", issue=None, milestone=None)
        stories = {"US-9.2": self.STORY, "US-9.3": later}
        epic = dict(self.EPIC, stories=["US-9.2", "US-9.3"])
        old = ("> old sentence\n\n**Source:** x\n\nIntro kept.\n\n### Later stories\n\nNot planned yet.\n\n"
               "- [ ] **US-9.3** Old name · 1 SP · srs.fr.9.9\n\n---\n_footer_")
        body = sync.epic_body(epic, stories, old)
        self.assertTrue(body.startswith("> As a game developer, I want bugs found."))
        self.assertIn("**Stories:** 2 (1 in Increment 1) · **Story points:** 6", body)
        self.assertIn("Intro kept.", body)
        self.assertIn("- [ ] **US-9.3** Replays · 3 SP · srs.fr.9.4 to srs.fr.9.5", body)
        self.assertNotIn("Old name", body)
        self.assertTrue(body.endswith("---\n_footer_"))

    def test_the_real_files_load(self):
        epics, stories = sync.load(ROOT)
        self.assertEqual(len(epics), 36)
        self.assertTrue(all("points" in s and s["sentence"] for s in stories.values()))
        self.assertTrue(set(sync.load_dependencies(ROOT)) <= set(stories))


if __name__ == "__main__":
    unittest.main()
