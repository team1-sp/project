# Problems: Build and tooling

**Append-only.** Scope: CMake, dependencies (vcpkg, FlatBuffers, gRPC, protobuf), compilers and warnings, Python environments, CI, scripts. How to use this folder: [README.md](README.md).

---

### PRB-002 — Ubuntu FlatBuffers package has no CMake config package
- **Date:** 2026-11-04
- **Reported by:** GitHub Actions `bridge-benchmark` job for PB-065
- **Area:** Build
- **Status:** Solved
- **Symptom:** CMake stopped during the Ubuntu 24.04 bridge configuration with
  `Could not find a package configuration file provided by "flatbuffers"` and listed
  `flatbuffersConfig.cmake` and `flatbuffers-config.cmake` as missing.
- **Context:** `libflatbuffers-dev`, `flatbuffers-compiler` and `flatbuffers-compiler-dev` 2.0.8 were
  installed successfully from Ubuntu packages. The same CMake project configured successfully with
  Homebrew FlatBuffers 25.12.19 on macOS.
- **Root cause:** Ubuntu's FlatBuffers development package supplies the headers, library and `flatc`
  executable but does not supply the CMake config package required by
  `find_package(flatbuffers CONFIG REQUIRED)`.
- **Solution:** Prefer the FlatBuffers config package when available, then fall back to locating the
  distro headers, library and `flatc` executable and expose the same imported CMake targets used by
  the benchmark.
- **How verified:** Forced the fallback locally with
  `-DCMAKE_DISABLE_FIND_PACKAGE_flatbuffers=ON`; configuration and compilation succeeded and all
  four CTest targets passed. The Ubuntu `bridge-benchmark` job on PR #23 then passed.
- **Prevention:** Optional benchmark dependencies must support both upstream/Homebrew CMake config
  packages and the packaging layout provided by the Ubuntu CI image.
- **Keywords:** FlatBuffers, flatbuffersConfig.cmake, Ubuntu, CMake, imported target, PB-065
- **Related:** PB-065, ADR-002, DEC-038
- **Occurrences:** GitHub Actions PR #23, Ubuntu 24.04

---

### PRB-003 — Clean Python environment could not download pinned build dependencies in the sandbox
- **Date:** 2026-11-04
- **Reported by:** codex/gpt-5/pb006
- **Area:** Tooling
- **Status:** Solved
- **Symptom:** Installing `./ai-services[dev]` in a fresh Python 3.12 virtual environment failed with `ERROR: Could not find a version that satisfies the requirement setuptools==84.2.1 (from versions: none)` and `ERROR: No matching distribution found for setuptools==84.2.1`.
- **Context:** Local PB-006 verification inside the restricted command sandbox.
- **Root cause:** The sandbox could not resolve or connect to PyPI; pip's preceding retries reported `Failed to establish a new connection: [Errno 8] nodename nor servname provided, or not known`. The package version exists and was independently verified on PyPI.
- **Solution:** Re-ran the clean-environment install with approved network access and `set -e`, then ran Ruff, pytest and `pip check` successfully.
- **How verified:** Python 3.12.13 installed setuptools 84.2.1, Ruff 0.17.3 and pytest 9.2.0; Ruff passed, pytest passed 1/1 and `pip check` found no broken requirements.
- **Prevention:** Expect fresh dependency installs to need network approval in restricted sessions, and use `set -e` for multi-command verification so the first failure controls the exit status.
- **Keywords:** pip, PyPI, setuptools 84.2.1, no matching distribution, nodename nor servname, sandbox, network
- **Related:** TASK-017, PB-006, DEC-039
- **Occurrences:** 2026-11-22 — codex/gpt-5/104-console — CMake FetchContent for the fresh US-24.1 worktree failed with `fatal: unable to access 'https://github.com/erincatto/box2d.git/': Could not resolve host: github.com`; rerunning the headless workflow with approved network access succeeded. The full macOS configure later stalled while fetching; it completed using the same pinned sources already present in the sibling `project-us-11-2` build through `FETCHCONTENT_SOURCE_DIR_*` cache variables. 2026-11-22 — codex/gpt-5/121-ai-privacy — the fresh headless and macOS US-33.5 configurations hit the same DNS error; approved access completed headless, and the macOS build reused the pinned sibling sources through the same cache variables.
- **Occurrence:** 2026-11-22 — codex/gpt-5/118-assistant — the first windowed Editor
  build failed while fetching pinned ImGui with `fatal: unable to access
  'https://github.com/ocornut/imgui.git/': Could not resolve host: github.com` and `Failed to
  clone repository`; rerunning the same build with approved network access succeeded.
- **Occurrence:** 2026-11-22 — codex/gpt-5/118-assistant — configuring the isolated worktree while
  fixing the AI Settings entry point failed while fetching pinned Box2D with `fatal: unable to
  access 'https://github.com/erincatto/box2d.git/': Could not resolve host: github.com`; rerunning
  the same headless configure/build with approved network access succeeded.
- **Amendments:** 2026-11-04 — renumbered from PRB-002 by Işık Dönger while merging `main` into the PB-065 branch, because both branches had created a PRB-002.

---

### PRB-004 — Bridge benchmark did not build or run on Windows
- **Date:** 2026-11-04
- **Reported by:** claude (PR #23 review), running the PB-065 benchmark on Işık Dönger's Windows 11 machine
- **Area:** Build
- **Status:** Solved
- **Symptom:** four separate failures at commit `df60602`:
  1. configure: `Could not find ZEROMQ_LIBRARY using the following names: zmq, libzmq`;
  2. build with `ENGINE_WARNINGS_AS_ERRORS=ON`: `grpc_bridge_benchmark` failed with `C2220` from `C4996: 'grpc::experimental::IdentityKeyCertPair::~IdentityKeyCertPair': Use IdentityKeyOrSignerCertPair instead`;
  3. ctest: 4 of 14 pytest cases failed with `ModuleNotFoundError: No module named 'aegis_bridge_pybind'`;
  4. `run_benchmarks.py`: `FileNotFoundError: missing benchmark executable: ...\grpc_bridge_benchmark`.
- **Context:** Windows 11, VS 2022 / MSVC 14.44, Visual Studio generator, vcpkg (bundled with VS) x64-windows, gRPC 1.84.0, Python 3.12.0.
- **Root cause:** (1) vcpkg names the ZeroMQ import library `libzmq-mt-4_3_5.lib`; (2) the deprecation warning comes from gRPC's own headers; (3) the Visual Studio generator puts the `.pyd` in `python/Release/`; (4) the runner looked only for a binary without `.exe` directly in the build folder.
- **Solution:** (1) use the `libzmq` target that cppzmq's config package provides, with the old `find_library` as fallback; (2) `/wd4996` on `grpc_bridge_benchmark` only, under `if(MSVC)`; (3) `LIBRARY_OUTPUT_DIRECTORY "$<1:...>"` so no config subfolder is added; (4) `run_benchmarks.py` uses the same `Release`/`Debug` `.exe` lookup as `test_integration.py`.
- **How verified:** on the Windows machine with equivalent local fixes: build passed with warnings as errors, ctest 4/4, and the full 40-case matrix passed with 0 errors. The committed versions of fixes 1 and 4 differ slightly from the local workarounds; Ubuntu CI covers fix 1's fallback path, and Windows needs a re-run to confirm the committed form.
- **Prevention:** README now documents the Windows setup. A Windows CI job for the bridge was not added because the uncached gRPC build takes about 20–40 minutes.
- **Keywords:** Windows, MSVC, vcpkg, libzmq-mt-4_3_5, ZEROMQ_LIBRARY, C4996, C2220, IdentityKeyCertPair, aegis_bridge_pybind, ModuleNotFoundError, .pyd, Release folder, run_benchmarks.py
- **Related:** PB-065, DEC-029, DEC-038, PRB-002
- **Occurrences:** —

---

### PRB-005 — Generated protobuf code failed AppleClang warnings-as-errors
- **Date:** 2026-11-22
- **Reported by:** codex/gpt-5/us112
- **Area:** Build / AgentBridge
- **Status:** Solved
- **Symptom:** the optional production gRPC bridge failed with
  `error: type nullability specifier '_Nullable' is a Clang extension [-Werror,-Wnullability-extension]`
  and the equivalent `_Nonnull` error while compiling generated `agent_bridge.pb.cc`.
- **Context:** macOS, AppleClang 17, Homebrew gRPC 1.85.1 / protobuf 36.2,
  `ENGINE_WARNINGS_AS_ERRORS=ON`, `AEGIS_WITH_GRPC_BRIDGE=ON`.
- **Root cause:** protobuf-generated checks expand Abseil's `absl_nullable` and `absl_nonnull` to
  Clang nullability extensions. The project warning policy promoted the generated-code diagnostic
  to an error; no project source triggered it.
- **Solution:** add `-Wno-nullability-extension` to `engine_bridge_grpc` for Clang compilers. The
  suppression is specific to this extension and optional target; project warnings remain errors.
- **How verified:** reconfigured and built `build/grpc-debug` with the options above; generated
  protobuf/gRPC sources, `grpc_agent_bridge.cpp` and all other targets compiled successfully.
- **Prevention:** keep generated protocol sources inside the optional transport target and scope
  third-party warning suppressions to that target/compiler.
- **Keywords:** AppleClang, protobuf 36.2, Abseil, _Nullable, _Nonnull,
  -Wnullability-extension, warnings as errors, agent_bridge.pb.cc
- **Related:** DEC-038, DEC-067, TASK-020
- **Occurrences:** US-11.2 local gRPC build. US-33.5's warnings-as-errors gRPC build first failed with `error: enumeration value 'DO_NOT_USE' not handled in switch [-Werror,-Wswitch]`; adding the sentinel case to the exhaustive status-name mapping made the health/model bridge build pass.

---

### PRB-58.1 — Pre-commit hook fails on Windows: `python3` is the Microsoft Store alias
- **Date:** 2026-12-01
- **Reported by:** claude-code/opus-5.5/8c89 (US-4.1, on Elifnur Özçelik's computer)
- **Area:** Tooling
- **Status:** Workaround
- **Symptom:** every `git commit` stops in `.githooks/pre-commit`, although `python tools/check_ids.py` passes. On a Turkish Windows the alias prints "Python bulunamadı" ("Python was not found"):
  ```
  Python bulunamadı... Record ids collide or are malformed. Fix your branch's entries (git-workflow.md §4), then commit again.
  ```
- **Context:** Windows 11, Git for Windows hooks run by `sh`, Python 3.12 installed from python.org (`python` and `py` work), the App Execution Alias for `python3` on.
- **Root cause:** the hook picks `command -v python3 || command -v python`. `python3` resolves to `%LOCALAPPDATA%\Microsoft\WindowsApps\python3`, a Store stub that only prints the message and exits non-zero, so the hook reports an id problem that does not exist.
- **Solution:** turn off the `python3.exe` (and `python.exe`) aliases in Settings → Apps → Advanced app settings → App execution aliases, so `python3` is not found and the hook falls back to `python`. Workaround used for one commit without changing the hook: put a `python3` script that runs the real interpreter first on `PATH` (`exec "/c/.../Python312/python" "$@"`, kept in the git-ignored `build/`). Never skip the hook with `--no-verify`.
- **How verified:** with the shim first on `PATH`, `command -v python3` shows the shim, the hook prints "Record ids are valid and unique, and the indexes match." and the commit succeeds.
- **Prevention:** the hook could check that the interpreter it found runs (`"$python" --version`) before using it; that change needs its own issue.
- **Keywords:** pre-commit, .githooks, check_ids.py, python3, WindowsApps, App execution alias, Python bulunamadı, Python was not found, Record ids collide or are malformed
- **Related:** #58, DEC-055, DEC-148.1
- **Occurrences:** —

---

### PRB-316.1 — GCC 13 Release build fails with `stringop-overflow` on a vector's `push_back`
- **Date:** 2026-12-24
- **Reported by:** claude-code/opus-5.6/us-9.18-ci
- **Area:** Build
- **Status:** Solved
- **Symptom:** the `bridge-benchmark` job of PR #543 stops in `engine/playtest/src/agent_observation.cpp`:
  ```
  /usr/include/c++/13/bits/stl_construct.h:97:14: error: writing 1 byte into a region of size 0 [-Werror=stringop-overflow=]
  ```
- **Context:** GCC 13.3, `CMAKE_BUILD_TYPE=Release` (`-O3`) and `ENGINE_WARNINGS_AS_ERRORS=ON`. The Debug `headless` build and Apple Clang do not warn.
- **Root cause:** a false positive. GCC inlines the growth of the still empty `ObservedEntity::colliders` and misjudges the size of the new memory. The code itself was correct.
- **Solution:** reserve the exact number of colliders before the first `push_back`, in `observeEntity()`.
- **How verified:** the target failed before and builds after the change with the CI job's settings on GCC 13.3; the whole build has no warnings and `ctest` passes 1316/1316.
- **Prevention:** the `bridge-benchmark` job is the only Release build with GCC in CI and catches it. Before pushing engine code from macOS, a Linux Release build shows it sooner.
- **Keywords:** stringop-overflow, writing 1 byte into a region of size 0, stl_construct.h, construct_at, _M_realloc_insert, push_back, GCC 13, Release, bridge-benchmark
- **Related:** #316, DEC-316.1
- **Occurrences:** —

---
