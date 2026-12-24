# Game build

How the Editor's Build turns a project into a Windows game (EP-28, US-28.1 onward; DEC-109.1). Read on demand when you work on Build, the Aegis player or the game package.

## 1. The Aegis player

A built game is the **Aegis player** plus the project's data; nothing is compiled when the user builds (DEC-109.1, the human's choice of 2026-12-01). The player is the `player` CMake target (`player/`, output name `aegis_player`). It is built into the editor's output folder (`build/<preset>/editor/`, plus the configuration folder on Visual Studio), and the editor depends on it, so building the editor builds the player. The Editor finds it next to its own executable (`engine::currentExecutablePath()`).

At start the player:

1. reads `Data/game.json` next to its executable (or the folder given with `--data`);
2. builds a World with the standard component types (`engine::makeStandardTypes()`, the same list as the Editor's `makeEditorTypes()`);
3. adds the same systems as the Editor's Play mode (Increment 1: the input systems);
4. loads the first scene of the build at runtime (srs.fr.28.2, 2.63) and runs it in a 1280×720 window with the project's Rendering settings.

A **development build** (srs.fr.28.5) shows the stats overlay (FPS, render frame time, tick, entity count) and writes the log to the standard output; on Windows it opens a console window for it. Any other build writes no log and, on Windows, has no console window (`WIN32_EXECUTABLE`; the entry point stays `main`). A start failure is shown in a message box on Windows.

Sprite images come with the asset database (EP-23); until then every sprite is drawn as its placeholder, as in the Game view (DEC-58.1).

## 2. The game package

The output folder of a build holds:

| Path | What |
| --- | --- |
| `<Game>.exe` | the Aegis player, named after the project (`gameExecutableName`: characters Windows refuses become `_`) |
| `Data/game.json` | the manifest below |
| `Data/<asset name>` | each ticked scene by its asset name, e.g. `Data/Assets/Level1.scene` |

`game.json` (`engine/game`, `GameManifest`):

```json
{
  "format": "aegis-game",
  "version": 1,
  "name": "My Game",
  "scenes": ["Assets/Level1.scene", "Assets/Level2.scene"],
  "development": false,
  "rendering": { "clearColor": "#000000", "vsync": true, "targetFps": 60, "textureFilter": "Point" }
}
```

`scenes` lists the ticked scenes in build order; the first is the start scene. `rendering` uses the same JSON as the `rendering` member of `aegis.project` (`engine/game/rendering_json.hpp`), and `nonCollidingLayers` the same JSON as that member of `aegis.project` (`engine/game/layer_collisions_json.hpp`, US-2.10). The project's scripts library (US-2.7, DEC-200.4) is one more file of the build plan (`BuildFile`), copied next to the executable, and the optional manifest member `scripts`, its file name; the player loads it at start ([project-scripts.md](project-scripts.md) §7).

## 3. Build settings

`BuildSettings` (`editor/build_settings.hpp`) holds the scene list (asset name, ticked), Development build and the output folder. The scene list and Development build are shared by the team as the `build` member of `aegis.project`; the output folder is a path on this computer and lives in `.aegis/user/build.json`. Every change in the dialog is written at once. Platform is always Windows (srs.fr.28.4) and not stored.

## 4. Building

`planGameBuild` works out every file of the build before anything is written, from the **saved files** (srs.fr.28.8): the player, each ticked scene (loaded into a scratch World first, so a damaged scene fails the build before it starts) and `game.json`. Missing player, missing or damaged scenes and no ticked scene are errors naming the item. `writeBuildFiles` writes the plan into a folder.

`BuildController` (`editor/build_controller.hpp`) is the window-free side of the Build Settings dialog (F-06): Add Open Scene (saving a never-saved scene first, srs.fr.28.3), Browse… (`IFolderDialog`, nativefiledialog-extended's folder picker), Build and Build and Run (enabled per srs.fr.28.7), and the Save and Build / Build Saved Version / Cancel question when something is unsaved (srs.fr.28.8; Save and Build saves as step 1 of srs.fr.29.21 says). Build and Run starts the built game with `IProcessLauncher` (srs.fr.28.9).

File ▸ Build Settings... (Ctrl+Shift+B) opens the dialog while a project is open; File ▸ Build and Run (Ctrl+B) builds with the stored settings and starts the game while a scene is ticked, or opens Build Settings when no output folder is set yet (US-15.2, DEC-125.1). No build starts during Play mode.

A build runs on a background thread (`BuildJob`, US-28.2, DEC-110.1). `runGameBuild` checks the scenes, writes every file into the staging folder `<project>/Temp/Build/Staging` (srs.fr.28.17), then copies it into the output folder and deletes the staging folder, reporting each step to `IBuildProgress`. Cancel is honoured before each staged file and before the copy into the output folder starts; it deletes only the staging folder (srs.fr.28.11). From that copy on the build cannot be cancelled (`endCancelling()`, DEC-429.1). While a build runs, Esc and ✕ do what Cancel does, and the dialog closes only after the build has stopped (srs.fr.35.14). The modal Build dialog (F-12) shows the progress bar and log (srs.fr.28.10), then Open Folder and Run after success (srs.fr.28.12 to 28.14) or the error count and Show Errors after failure (srs.fr.28.15, 28.16; errors go to the Console as "Build: <error>").

The copy into the output folder (`publishBuild`, `editor/build_output.hpp`, US-28.3, DEC-111.1) keeps a manifest, `aegis-build.json`, in the output folder that lists the files of the last build. Before changing anything it fails when the manifest cannot be read or when a new file would overwrite a file the manifest does not list, naming each such file; otherwise it deletes the previous build's files the new build no longer has, copies the new files and writes the new manifest last. Other files in the output folder are never touched (srs.fr.28.17).

Before changing the output folder, `publishBuild` backs up the files it may change into `<project>/Temp/Build/Backup` (US-28.4, DEC-112.1). When a delete, copy or the manifest write fails part way, every change is put back newest first, so the folder holds the previous build and its manifest, and the error names the file and the reason. A file that cannot be put back deletes the manifest and adds "Build output is incomplete: <file>" (srs.fr.28.18). A game that is still running keeps its executable locked; that build fails and the previous build stays as it was. File operations go through `IOutputFiles` so tests can make one fail.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-12-01 | Backup and put-back on a failed copy (US-28.4, DEC-112.1) | claude-code/opus-5.5/us-28.4 |
| 2026-12-01 | Build manifest and safe copy into the output folder (US-28.3, DEC-111.1) | claude-code/opus-5.5/us-28.3 |
| 2026-12-01 | Background build, staging folder, Build dialog (US-28.2, DEC-110.1) | claude-code/opus-5.5/us-28.2 |
| 2026-12-01 | File menu entry points (US-15.2, DEC-125.1) | claude-code/opus-5.5/us-15.2 |
| 2026-12-01 | Created: Aegis player, game package, build settings, building (US-28.1, DEC-109.1) | claude-code/opus-5.5/us-28.1 |
