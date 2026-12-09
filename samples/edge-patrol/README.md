# Edge patrol sample (US-2.7)

A project with one project script, `Scripts/EdgePatrol.h` and `Scripts/EdgePatrol.cpp`: the `EdgePatrol` component and a gameplay system that moves its entity between the left and right screen edges and turns around at each edge. `Assets/EdgePatrol.scene` has a camera and a blue square with the component.

Copy this folder somewhere, open it with `editor --project <folder>`, open `Assets/EdgePatrol.scene` and press Play. The Editor builds `Scripts/` when the project opens and again whenever a script file is saved, and reloads the scripts without a restart (`docs/design/project-scripts.md`).
