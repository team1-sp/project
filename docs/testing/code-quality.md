# Code quality reports

How we see code smells, bugs and duplication in the C++ engine and editor and in the Python AI services. Nothing here blocks a merge except the include rules in section 2.

## 1. SonarQube Cloud (DEC-205.1)

- **What:** SonarQube Cloud's free plan, which is free for public repositories, runs **automatic analysis** on `team1-sp/project`. It needs no build: Sonar reads the C++ and Python source from GitHub.
- **When it runs:** on every push to `main` and on the 5 most recently active pull requests. It does not run on other branches.
- **Where to look:** <https://sonarcloud.io/project/overview?id=team1-sp_project>, or the Sonar check on a pull request.
- **Non-blocking:** the Sonar check is not in the `main` ruleset's required checks and is not part of `ci-ok`. A failed quality gate is a report to read, not a merge stop. Do not add it to the required checks without a new decision.
- **What it analyzes:** set in [`.sonarcloud.properties`](../../.sonarcloud.properties). `benchmarks/`, `docs/` and generated gRPC stubs (`*_pb2.py`) are left out; `tests/`, `tools/tests/`, `ai-services/tests/` and `*_test.cpp` count as test code.
- **Limits of automatic analysis:** no test coverage, and no analysis of branches other than `main` and pull requests. Getting coverage means switching to a CI-based scan (a `compile_commands.json` from the `headless` preset plus a coverage report); the two modes cannot run together, so that needs a new decision.
- **Setup (once, by a human with admin rights on the GitHub organization):** sign in at <https://sonarcloud.io> with GitHub, import the `team1-sp` organization on the free plan, then import the `project` repository. Sonar comments on pull requests by default; this can be turned off under the project's Administration → Pull Requests settings.

## 2. Include rules in CI (blocking)

[`tools/check_includes.py`](../../tools/check_includes.py) runs in the CI `format` job, so a violation fails `ci-ok`:

- Box2D only in `engine/physics-box2d/`, raylib only in `engine/rendering-raylib/` (R-3, R-4).
- Nothing in `engine/` includes an Editor header (`editor/...`) or an AI Assistant header (`aegis/assistant/...`) (R-1, DEC-205.2).

Run it locally with `python3 tools/check_includes.py .`; its tests are in `tools/tests/test_check_includes.py`.

## 3. Running other tools by hand

There is no workflow for clang-tidy, cppcheck or a CMake target graph. Anyone can run them locally, for example `cmake --preset headless -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`, then `clang-tidy -p build/headless <file>` or `cppcheck --project=build/headless/compile_commands.json`, and `cmake --graphviz=targets.dot build/headless` for the target graph.

## 4. Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-12-03 | Created: SonarQube Cloud automatic analysis, engine layer include rule | claude (PR #205) |
