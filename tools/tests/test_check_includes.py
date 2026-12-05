"""Tests for tools/check_includes.py (R-1, R-3, R-4; DEC-205.2).

Run: python3 -m unittest discover -s tools/tests
"""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import check_includes  # noqa: E402


class CheckIncludesTest(unittest.TestCase):
    def test_engine_including_an_editor_header_fails(self):
        problems = check_includes.check_file("engine/ecs/src/world.cpp",
                                             '#include "editor/selection.hpp"\n')
        self.assertEqual(len(problems), 1)
        self.assertIn("the Editor", problems[0])

    def test_engine_including_an_assistant_header_fails(self):
        problems = check_includes.check_file("engine/core/include/engine/core/x.hpp",
                                             "#include <aegis/assistant/grounded/answer.hpp>\n")
        self.assertEqual(len(problems), 1)
        self.assertIn("the AI Assistant", problems[0])

    def test_editor_may_include_engine_and_editor_headers(self):
        text = '#include "engine/ecs/world.hpp"\n#include "editor/selection.hpp"\n'
        self.assertEqual(check_includes.check_file("editor/src/main.cpp", text), [])

    def test_engine_headers_named_like_editor_are_allowed(self):
        text = '#include "engine/core/editor_hooks.hpp"\n'
        self.assertEqual(check_includes.check_file("engine/core/src/a.cpp", text), [])

    def test_box2d_outside_its_adapter_fails(self):
        problems = check_includes.check_file("engine/physics/src/a.cpp",
                                             "#include <box2d/box2d.h>\n")
        self.assertEqual(len(problems), 1)
        self.assertEqual(check_includes.check_file("engine/physics-box2d/src/a.cpp",
                                                   "#include <box2d/box2d.h>\n"), [])

    def test_raylib_outside_its_adapter_fails(self):
        self.assertEqual(len(check_includes.check_file("editor/src/a.cpp",
                                                       "#include <raylib.h>\n")), 1)

    def test_repository_has_no_violations(self):
        problems = []
        for folder in check_includes.CHECKED_DIRS:
            for path in sorted((ROOT / folder).rglob("*")):
                if path.suffix in check_includes.SOURCE_SUFFIXES and path.is_file():
                    relative = path.relative_to(ROOT).as_posix()
                    text = path.read_text(encoding="utf-8", errors="replace")
                    problems.extend(check_includes.check_file(relative, text))
        self.assertEqual(problems, [])


if __name__ == "__main__":
    unittest.main()
