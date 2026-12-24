# Aegis AI Services

Python package for Aegis's AI layer. It holds the shared project tooling and a demo AI service with
scripted answers (below). RL, bug detection, assistant and narrative capabilities will be added by
their own tasks.

## Requirements

- Python 3.12 (the project rejects other minor versions)
- `pip`

## Setup

From `ai-services/`, create an isolated environment and install the package with its pinned
development tools.

macOS:

```sh
python3.12 -m venv .venv
.venv/bin/python -m pip install --upgrade pip
.venv/bin/python -m pip install -e ".[dev]"
```

Windows PowerShell:

```powershell
py -3.12 -m venv .venv
.venv\Scripts\python -m pip install --upgrade pip
.venv\Scripts\python -m pip install -e ".[dev]"
```

## Checks

Run from `ai-services/` with the virtual environment activated, or replace `python` with the
environment-specific path shown above:

```sh
python -m ruff check .
python -m pytest
```

## Demo AI service (scripted answers)

`aegis_ai_services.demo_service` lets the Editor's AI Assistant answer during a demo (#472). It listens
on `127.0.0.1` only and implements the Editor's AgentBridge contract from `../proto/agent_bridge.proto`:

- the gRPC health check answers SERVING;
- `ListModels` returns one model, **Demo (scripted answers)**, so the Editor shows that the answers
  are scripted;
- `Answer` streams the first answer in [`demo_answers.json`](src/aegis_ai_services/demo_answers.json)
  whose keywords all appear in the question, or the file's fallback text;
- `Exchange` (playtest agent) answers UNIMPLEMENTED; `aegis_ai_services.playtest_service` serves it for
  an agent given as a Python function (US-9.18).

It calls no language model. The Python code for the contract is generated from the `.proto` file at
start-up with `grpcio-tools`, so the service needs the repository checkout and nothing generated is
committed.

```powershell
.venv\Scripts\python -m aegis_ai_services.demo_service --port 50051
# other questions and answers:  --answers my_answers.json
```

Edit `demo_answers.json` (or pass `--answers`) to change the demo questions. Keep each question's
keywords specific: they are matched as lower-case text anywhere in the question.

An answer can also depend on what is selected in the Editor (DEC-484.1). `context` lists text that
must appear in the request's context document, `without` lists text that must not, `line` lists
text that one line must hold together (such as `component MovingPlatform` and `(disabled)`), and `{name}` in
the answer is replaced by the first selected entity's name. With a Selection chip on a player whose
RigidBody is Static, "Why doesn't my player move?" gets the Static answer; without a chip, it gets
the general one. The Editor writes each selected component as one line, such as
`  component RigidBody bodyType=Static mass=1 gravityScale=1 ...`, so match on `bodyType=Static`,
`gravityScale=0 ` or `component BoxCollider`. Put these answers before the general ones: the first
match wins.

### Connecting the Editor on Windows

The Editor needs gRPC for C++, which comes from [vcpkg](https://github.com/microsoft/vcpkg). Once
per computer (the first install builds gRPC from source; about 22 minutes on 2026-11-04):

```powershell
git clone https://github.com/microsoft/vcpkg C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
C:\vcpkg\vcpkg install grpc protobuf --triplet x64-windows
setx VCPKG_ROOT C:\vcpkg
```

Open a new PowerShell (so `VCPKG_ROOT` is set), then from the repository root:

```powershell
cmake --preset windows-debug-ai
cmake --build --preset windows-debug-ai --target editor
.\build\windows-debug-ai\editor\Debug\editor.exe --project D:\Projects\CTIS\senior-project\<ProjectName>
```

For a Release Editor (for example on the presentation computer) use `windows-release-ai` the same
way; the Editor is then `.\build\windows-release-ai\editor\Release\editor.exe`. The plain
`windows-debug` and `windows-release` presets build the Editor **without** the AI service
connection: Test Connection then says "This Editor build has no AI connection" even when the
service is running (#481).

Start the service first. In the Editor, open **Edit > Project Settings...** (AI and Privacy), set
the Service address to `127.0.0.1:50051`, click **Test Connection** (green "Connected"), and pick
the model **Demo (scripted answers)**. The status bar then shows "AI service: connected", and
questions in the AI Assistant panel get the scripted answers. With no context chip attached, the
Editor's grounded assistant (US-11.1) puts its own note first, saying that no Semantic Graph or
telemetry data was attached; the scripted answer follows it.
