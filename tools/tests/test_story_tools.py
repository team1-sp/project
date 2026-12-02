"""Tests for the story change and story sync tools (DEC-195.2, DEC-195.3).

Run: python3 -m unittest discover -s tools/tests
Each test copies docs/requirements/ and tools/ into a temporary git repository.
"""
import contextlib
import io
import pathlib
import shutil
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


class Repo(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.dir.name)
        shutil.copytree(ROOT / "docs" / "requirements", self.root / "docs" / "requirements")
        for path in (self.root / "docs/requirements/changes").glob("[0-9]*.md"):
            path.unlink()                         # the tests own the pending changes
        (self.root / "note.md").write_text("See US-14.4, US-14.6 and srs.fr.14.23.\n", encoding="utf-8")
        git(self.root, "init", "-q")
        git(self.root, "add", "-A")

    def tearDown(self):
        self.dir.cleanup()

    def change(self, text):
        (self.root / "docs/requirements/changes/900.md").write_text(
            "# Requirement changes: #900\n\nDecided by: DEC-900.1\n\n" + text, encoding="utf-8")
        git(self.root, "add", "-A")

    def epic14(self):
        return (self.root / "docs/requirements/functional/ep-14-editor-main-window-and-layout.md").read_text(encoding="utf-8")

    def index(self):
        return (self.root / "docs/requirements/stories.md").read_text(encoding="utf-8")


class StoryChanges(Repo):
    def test_remove_story_renumbers_the_next_stories_and_their_references(self):
        moves = "".join(f"## Move srs.fr.14.{n} to end of US-14.3\n\n" for n in (22, 24, 25, 26, 27, 28, 29, 30, 31))
        self.change("## Remove story US-14.4\nReferences: US-14.3\n\n## Remove srs.fr.14.23\nReferences: srs.fr.14.22\n\n"
                    + moves)
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        self.assertNotIn("Window menu and layouts", self.epic14())
        self.assertIn("## US-14.4 Empty project state", self.epic14())
        self.assertIn("## US-14.5 Keyboard focus and shortcuts", self.epic14())
        self.assertNotIn("US-14.6", self.index())
        self.assertEqual((self.root / "note.md").read_text(encoding="utf-8"),
                         "See US-14.3, US-14.5 and srs.fr.14.22.\n")
        self.assertIn("| US-14.5 | US-14.4 |", (self.root / "docs/requirements/renumbering.md").read_text(encoding="utf-8"))
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)
        self.assertEqual(quiet(renumber.main, ["--check", str(self.root)])[0], 0)

    def test_remove_story_refuses_while_it_has_requirements(self):
        self.change("## Remove story US-14.4\nReferences: none\n")
        code, out = quiet(apply.main, ["--check", str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("still has srs.fr.14.22", out)

    def test_add_story_with_moves_is_a_split(self):
        self.change("## Add story at end of EP-14\nTitle: Cheat sheet\n"
                    "Story: As a game developer, I want a cheat sheet, so that I learn the shortcuts.\n"
                    "Screens: F-14\nPoints: 2\nMilestone: Increment 2\nMoves: srs.fr.14.41\n"
                    "- **RC-900.1** The Editor shall show a cheat sheet.\n  - Use cases: UC-02; Initial Plan: —\n")
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        text = self.epic14()
        story = text[text.index("## US-14.7 Cheat sheet"):]
        self.assertIn("*Screens: F-14*", story)
        self.assertIn("- **srs.fr.14.41** The Editor shall show a cheat sheet.", story)
        self.assertIn("- **srs.fr.14.42** While the Game view captures keyboard input", story)
        self.assertIn("| US-14.7 | 2 | Increment 2 | new | all |", self.index())
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)

    def test_reword_story(self):
        self.change("## Reword story US-14.5\nTitle: First steps\nScreens: none\nPoints: 5\nMilestone: Increment 2\n")
        code, out = quiet(apply.main, [str(self.root), "--no-branch-check"])
        self.assertEqual(code, 0, out)
        text = self.epic14()
        block = text[text.index("## US-14.5 First steps"):text.index("## US-14.6")]
        self.assertNotIn("*Screens:", block)
        self.assertIn("| US-14.5 | 5 | Increment 2 | — | all |", self.index())
        # A planned story without an issue passes here; the story sync reports it.
        self.assertEqual(quiet(check.main, [str(self.root)])[0], 0)

    def test_story_changed_twice_is_refused(self):
        self.change("## Reword story US-14.5\nPoints: 5\n\n## Reword story US-14.5\nPoints: 3\n")
        code, out = quiet(apply.main, ["--check", str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("already changed", out)

    def test_renumbering_refuses_while_a_shifted_story_has_a_branch(self):
        origin = self.root / "origin.git"
        subprocess.run(["git", "init", "-q", "--bare", str(origin)], check=True)
        git(self.root, "-c", "user.email=t@t", "-c", "user.name=t", "commit", "-qm", "seed")
        git(self.root, "remote", "add", "origin", str(origin))
        git(self.root, "push", "-q", "origin", "HEAD:refs/heads/feat/us-14.5-shortcuts")
        moves = "".join(f"## Move srs.fr.14.{n} to end of US-14.3\n\n" for n in (22, 24, 25, 26, 27, 28, 29, 30, 31))
        self.change("## Remove story US-14.4\nReferences: US-14.3\n\n## Remove srs.fr.14.23\nReferences: srs.fr.14.22\n\n"
                    + moves)
        code, out = quiet(apply.main, [str(self.root)])
        self.assertEqual(code, 1)
        self.assertIn("feat/us-14.5-shortcuts", out)
        self.assertIn("## US-14.4 Window menu and layouts", self.epic14())   # rolled back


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


if __name__ == "__main__":
    unittest.main()
