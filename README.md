# Aegis

[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=team1-sp_project&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=team1-sp_project)

Aegis is Team 1's AI-native 2D game engine (DEC-034): a C++20 engine (ECS, Box2D physics, raylib rendering) hosted by an editor application, with a Python AI layer next to it. Games, including our demo game, are built inside the editor (DEC-048).

This page gets you from a clean Windows 11 machine to a running editor. Deeper detail lives in the linked docs.

## What you need

| Tool | Version | How to get it on Windows 11 |
| --- | --- | --- |
| MSVC C++ compiler: **Build Tools for Visual Studio** (no IDE needed) or full Visual Studio, with the **Desktop development with C++** workload | 2022 (17.x) or newer; verified with Visual Studio 2026 (MSVC 19.51) | `winget install Microsoft.VisualStudio.2022.BuildTools`, then add the workload in the Visual Studio Installer. It also installs CMake and the Windows SDK. The Windows presets use the Visual Studio generator, so MinGW or a standalone Clang will not work with them |
| CMake | 3.25 or newer | Comes with Visual Studio, or `winget install Kitware.CMake` |
| Git | any recent | `winget install Git.Git` |
| Python (only for `ai-services/`) | 3.12 exactly | [python.org](https://www.python.org/downloads/), with the `py` launcher enabled |
| Internet access on the first configure | | CMake downloads raylib, Box2D, Dear ImGui and GoogleTest at pinned versions, so nothing else needs installing by hand |

Quick install from a PowerShell window (winget comes with Windows 11; accept the prompts):

```powershell
winget install --id Git.Git -e
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
winget install --id Kitware.CMake -e        # optional: the Build Tools already include CMake
winget install --id Python.Python.3.12 -e   # only for ai-services/
```

The Build Tools install takes a while (several GB). Afterwards, open **Developer PowerShell for VS 2022** from the Start menu and check: `cl` prints the MSVC version, and `cmake --version` prints 3.25 or newer.

Linux and macOS are built by CI on every pull request; Windows 11 is the platform the team develops and demos on. macOS commands are in [environment-setup.md](docs/troubleshooting/environment-setup.md).

## Build and test

Run these in a **Developer PowerShell for VS** (installed with the Build Tools too) (or any terminal where `cmake` is on the path):

```powershell
git clone https://github.com/team1-sp/project.git aegis
cd aegis
cmake --workflow --preset windows-debug
```

That one command configures into `build\windows-debug`, builds everything and runs all the tests. The first configure downloads the dependencies and can take several minutes; later builds reuse them.

The same steps one at a time:

```powershell
cmake --preset windows-debug             # configure
cmake --build --preset windows-debug     # build everything
ctest --preset windows-debug             # run all tests
ctest --preset windows-debug -R Scene    # run only tests whose name matches
```

Other presets: `windows-release` (optimised build) and `headless` (engine libraries and tests only, no window, no editor). `cmake --list-presets` shows the ones available on your machine. Writing and running single tests: [tests/README.md](tests/README.md).

## Run the editor

```powershell
.\build\windows-debug\editor\Debug\editor.exe --project C:\Temp\MyGame
```

`--project` opens the game project in that folder; a folder that does not exist yet, or has no `aegis.project` file, becomes a new project. Without `--project` the editor opens with no project and most actions are disabled (the Project Hub that replaces this option comes later). Close the window to exit.

What you can try today (Increment 1, in progress):

- **Hierarchy panel**: create entities from the **Entity** menu (empty, shaped, or the demo entities), create empty children, rename with F2, drag entities to reorder or re-parent them, expand and collapse the tree.
- **Scenes**: **File ▸ New Scene** (Ctrl+N), **Open Scene...** (Ctrl+O), **Save** (Ctrl+S) and **Save As...** (Ctrl+Shift+S). Scenes are saved inside the project folder.
- **Undo and redo**: Ctrl+Z and Ctrl+Y.
- **Play mode**: the **Play**, **Pause** and **Step** buttons on the toolbar run the scene's game loop; the status bar shows the current mode.
- **AI Assistant panel**: the chat panel is there, but it is not connected to an AI service in the default build, so sending a message is refused with a reason.

Not there yet: the **Game view** (US-20.1), so you cannot see the running game inside the editor, and the Project panel. Menu items that are not built yet are shown greyed out.

## Sandbox programs

Small developer programs used to hand-test engine features until the editor can show them. They are not products.

| Program | What it shows |
| --- | --- |
| `.\build\windows-debug\sandbox\Debug\camera_demo.exe` | Sprites drawn through a camera that follows a moving player inside bounds (US-4.2). Options: `--zoom 2`, `--no-follow`, `--no-bounds`, `--image FILE`, `--bilinear`, `--fps N`, `--clear RRGGBB`, `--max-ticks N` |
| `.\build\windows-debug\sandbox\Debug\box2d_raylib_spike.exe` | A Box2D box falling onto the ground, drawn with raylib |
| `.\build\windows-debug\sandbox\Debug\sandbox.exe` | The engine's game loop with a tick and timing read-out. Options: `--max-ticks N`, `--headless`, `--fps N`. Escape closes it |

## Python AI services

`ai-services/` is the Python package for the AI layer. Today it holds a **demo AI service with scripted answers** (#472): it answers the Editor's health check, model list and questions over localhost gRPC, without a language model. The Editor only talks to it when built with the CMake option `AEGIS_WITH_GRPC_BRIDGE` (off by default; on Windows use the `windows-debug-ai` or `windows-release-ai` preset; `windows-release` alone cannot connect).

```powershell
cd ai-services
py -3.12 -m venv .venv
.venv\Scripts\python -m pip install -e ".[dev]"
.venv\Scripts\python -m pytest
.venv\Scripts\python -m aegis_ai_services.demo_service --port 50051
```

Details: [ai-services/README.md](ai-services/README.md).

## Troubleshooting

| Problem | Fix |
| --- | --- |
| `No such preset` | Windows presets only exist on Windows. Run `cmake --list-presets`, and make sure you are in the repository root |
| `cmake` is not recognised | Use the **Developer PowerShell for VS** from the Start menu, or install CMake with `winget install Kitware.CMake` |
| Configure fails with no compiler or generator found | The **Desktop development with C++** workload is missing: add it in the Visual Studio Installer |
| First configure seems stuck | It is downloading raylib and the other dependencies; wait a few minutes. It needs github.com (set `HTTPS_PROXY` behind a proxy) |
| `editor` is not recognised | The editor is not on the path: run it with the full path shown above |
| `py -3.12` fails | Install Python 3.12 from python.org; `ai-services` rejects other versions |

More: [environment-setup.md](docs/troubleshooting/environment-setup.md) and [common-errors.md](docs/troubleshooting/common-errors.md).

## For the team

- How we work (branches, PRs, reviews, issues): [CONTRIBUTING.md](CONTRIBUTING.md)
- Code quality reports (SonarQube Cloud, non-blocking): [code-quality.md](docs/testing/code-quality.md)
- Backlog: the [GitHub project](https://github.com/orgs/team1-sp/projects/3)
- Engineering docs (architecture, design, requirements, decisions): [docs/](docs/README.md)
