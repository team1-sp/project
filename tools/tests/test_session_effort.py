"""Tests for tools/session_effort.py (DEC-204.1).

Run: python3 -m unittest discover -s tools/tests
"""
import json
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import session_effort as effort  # noqa: E402


def line(time, branch, kind="user", message_id=None, usage=None, session="s1"):
    entry = {"type": kind, "timestamp": time, "gitBranch": branch, "sessionId": session, "uuid": time}
    if kind == "assistant":
        entry["message"] = {"id": message_id, "usage": usage}
    return json.dumps(entry)


USAGE = {"input_tokens": 10, "output_tokens": 100, "cache_creation_input_tokens": 1000,
         "cache_read_input_tokens": 10000}


class SessionEffortTest(unittest.TestCase):
    def write(self, lines, name="s1.jsonl"):
        folder = pathlib.Path(self.tmp.name)
        (folder / name).write_text("\n".join(lines) + "\n", encoding="utf-8")
        return folder

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def rows(self, folder, **kwargs):
        files = effort.transcript_files([folder])
        return effort.measure(effort.read_events(files), **kwargs)

    def test_story_from_branch(self):
        self.assertEqual(effort.story_of("feat/us-18.1-hierarchy-tree"), "US-18.1")
        self.assertEqual(effort.story_of("feat/us-11-2-read-only-assistant"), "US-11.2")
        self.assertEqual(effort.story_of("docs/204-effort-in-handoffs"), "#204")
        self.assertIsNone(effort.story_of("HEAD"))

    def test_stack_is_split_per_branch(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-18.1-tree"),
            line("2026-12-01T10:02:00Z", "feat/us-18.1-tree", "assistant", "m1", USAGE),
            line("2026-12-01T10:04:00Z", "feat/us-18.2-select"),
            line("2026-12-01T10:05:00Z", "feat/us-18.2-select", "assistant", "m2", USAGE),
        ])
        rows = self.rows(folder)
        self.assertEqual(rows["US-18.1"]["seconds"], 120)
        self.assertEqual(rows["US-18.2"]["seconds"], 180)  # the gap before a line counts for its story
        self.assertEqual(rows["US-18.1"]["output"], 100)
        self.assertEqual(rows["US-18.2"]["cache_read"], 10000)

    def test_idle_gap_is_capped(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-1.1-x"),
            line("2026-12-01T18:00:00Z", "feat/us-1.1-x"),
        ])
        self.assertEqual(self.rows(folder, idle_minutes=5)["US-1.1"]["seconds"], 300)

    def test_total_uses_longer_idle_cap(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-1.1-x"),
            line("2026-12-01T10:10:00Z", "feat/us-1.1-x"),
            line("2026-12-01T18:00:00Z", "feat/us-1.1-x"),
        ])
        row = self.rows(folder, idle_minutes=5, total_idle_minutes=15)["US-1.1"]
        self.assertEqual(row["seconds"], 600)
        self.assertEqual(row["total_seconds"], 1500)
        self.assertIn("agent 0.2 h; total 0.4 h; human 0.2 h (total − agent)", effort.effort_line(row))

    def test_lines_without_session_are_ignored(self):
        snapshot = json.dumps({"type": "file-history-snapshot", "timestamp": "2026-12-01T10:03:00Z"})
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-1.1-x"),
            snapshot,
            line("2026-12-01T10:04:00Z", "feat/us-1.1-x"),
        ])
        rows = self.rows(folder)
        self.assertEqual(rows["US-1.1"]["total_seconds"], 240)
        self.assertNotIn("(no story)", rows)

    def test_default_total_cap_is_thirty_minutes(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-1.1-x"),
            line("2026-12-01T10:25:00Z", "feat/us-1.1-x"),
            line("2026-12-01T12:00:00Z", "feat/us-1.1-x"),
        ])
        self.assertEqual(self.rows(folder)["US-1.1"]["total_seconds"], 25 * 60 + 30 * 60)

    def test_streamed_reply_counted_once(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "feat/us-1.1-x", "assistant", "m1", USAGE),
            line("2026-12-01T10:00:01Z", "feat/us-1.1-x", "assistant", "m1", USAGE),
        ])
        self.assertEqual(self.rows(folder)["US-1.1"]["output"], 100)

    def test_window_overrides_branch(self):
        folder = self.write([
            line("2026-12-01T10:00:00Z", "HEAD"),
            line("2026-12-01T10:01:00Z", "HEAD", "assistant", "m1", USAGE),
            line("2026-12-01T11:00:00Z", "HEAD"),
        ])
        window = effort.parse_window("US-4.2=2026-12-01T09:59/2026-12-01T10:30")
        rows = self.rows(folder, windows=[window])
        self.assertEqual(rows["US-4.2"]["output"], 100)
        self.assertIn("(no story)", rows)

    def test_subagent_files_are_read(self):
        folder = pathlib.Path(self.tmp.name)
        main = self.write([line("2026-12-01T10:00:00Z", "feat/us-1.1-x")])
        sub = folder / "s1" / "subagents"
        sub.mkdir(parents=True)
        (sub / "a.jsonl").write_text(line("2026-12-01T10:01:00Z", "feat/us-1.1-x", "assistant", "m9", USAGE,
                                          session="s1") + "\n", encoding="utf-8")
        files = effort.transcript_files([main / "s1.jsonl"])
        self.assertEqual(len(files), 2)


if __name__ == "__main__":
    unittest.main()
