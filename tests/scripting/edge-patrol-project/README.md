# Edge patrol test fixture (US-2.7)

A minimal Aegis project with one project script, used only by `SampleScriptsTest`
(`tests/integration/sample_scripts_test.cpp`), which builds `Scripts/` with the Editor's scripts
build, loads it and checks that the entity turns at the screen edge. It keeps CI self-contained.

The sample projects people open by hand live in the separate private repository
[team1-sp/samples](https://github.com/team1-sp/samples) (`aegis-projects/edge-patrol/`), not here
(DEC-200.7). When you change the sample there, change this copy only if the test needs it.
