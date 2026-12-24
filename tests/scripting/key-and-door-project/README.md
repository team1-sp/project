# Key and door test fixture (US-9.3, US-12.2)

A minimal Aegis project whose scripts are the demo's mechanics: the player collects an item by
touching it, unlocks an entity with Interact and reaches an Objective (srs.fr.12.2 to 12.7). The
Playtest Agent needs a game with these rules to play, and the demo game is not chosen yet (Q-016),
so this is a test fixture, not the demo
game or its spec. The demo game may start from `Scripts/`.

`tests/scripting/CMakeLists.txt` builds `Scripts/` into a scripts library for the tests and for
`aegis_playtest --scripts`. In `Assets/KeyAndDoor.scene` a wall with a locked door splits the room:
the key is on the player's side, the goal on the other.
