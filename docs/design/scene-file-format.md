# Scene File Format

Status: **Accepted with US-2.4** (DEC-49.1), stable IDs added with US-2.12 (DEC-51.1). Requirements: srs.fr.2.19 to 2.21, 2.62 to 2.65, 2.83, 2.104. Code: `engine/scene` (`saveScene`, `loadScene`, `saveSceneFile`, `loadSceneFile`, `sceneHighestId` in `engine/scene/scene_file.hpp`). Layer: Engine.

A `.scene` file is UTF-8 JSON (DEC-49.1), written with two-space indentation so that it reads well and diffs stay small.

## 1. What a scene file holds

A scene file holds the entities of one scene: every entity whose `EntityInfo.sourceScene` is the scene's asset ID (srs.fr.2.84). For each one it keeps the ID, name, enabled flag, tag, layer, parent and every component with its field values (srs.fr.2.19).

- **Scene identity.** The scene's asset ID comes from the asset system, not from the file: the caller passes it to both save and load, and every loaded entity gets it as its source scene.
- **Runtime IDs.** Entities with a runtime-range ID (2^32 and above) are never written. Saving a scene that holds one is refused (srs.fr.2.105).
- **References** point only at entities of the same file (srs.fr.2.66). Saving writes a reference to another scene's entity or to a runtime entity as 0, with a warning; the World keeps its value.
- **Highest ID.** The file records the highest entity ID the scene has ever used, for the Editor's ID watermark (srs.fr.2.63).
- **Derived data.** The built-in `Hierarchy` links are not written as fields; they are rebuilt from `parent` and the order of the entities.

## 2. Example

```json
{
  "format": "aegis-scene",
  "version": 1,
  "highestId": 11,
  "entities": [
    {
      "id": 10,
      "name": "Door",
      "enabled": true,
      "tag": 0,
      "layer": 0,
      "parent": 0,
      "components": [
        { "type": "Position", "fields": { "x": 1.5, "y": -2.0, "rotation": 0.25, "scaleX": 1.0, "scaleY": 1.0 } },
        { "type": "RigidBody", "enabled": true, "fields": { "bodyType": "Static", "massKilograms": 1.0, "gravityScale": 1.0, "linearDamping": 0.0, "fixedRotation": false } }
      ]
    },
    {
      "id": 11,
      "name": "Lock",
      "enabled": true,
      "tag": 0,
      "layer": 0,
      "parent": 10,
      "components": []
    }
  ]
}
```

## 3. Members

| Where | Member | Value |
| --- | --- | --- |
| file | `format` | Always `"aegis-scene"`. |
| file | `version` | The format version, `1`. A reader refuses any other version. |
| file | `highestId` | The highest entity ID the scene has used (srs.fr.2.63): the value it was loaded with or its highest entity ID, whichever is higher, so it stays after that entity is deleted. Required: `0` when the scene has used no ID, otherwise an Editor-range ID; a file without it, or with another value, is refused. |
| file | `mapBounds` | Optional: the scene's Map Bounds (srs.fr.2.87), `{ "min": [x, y], "max": [x, y] }` in meters. Left out when the scene has none. |
| file | `entities` | The scene's entities, in the order of §5. |
| entity | `id` | The entity ID, 1 to 2^32 − 1 (the Editor range). |
| entity | `name` | At most 64 bytes of UTF-8. A longer name is cut when it is loaded, with a warning. |
| entity | `enabled` | The entity enabled flag (srs.fr.2.5). |
| entity | `tag` | The index of the tag in the project's tag list; a new project: 0 Untagged, 1 Obstacle, 2 Player (DEC-042, DEC-98.1). Deleting a tag rewrites every scene file of the project, here and in Tag fields: the tag becomes 0 and later tags move down by one (US-2.10). |
| entity | `layer` | 0 to 31; 0 is Default (srs.fr.2.55). Deleting a layer sets it to 0 in every scene file of the project (srs.fr.2.58). |
| entity | `parent` | The parent's ID, which must be an entity of the same file, or 0 for a root. |
| entity | `components` | The entity's components in its component order, which the Inspector's Move Up and Move Down change (`World::componentOrder()`, srs.fr.22.16, DEC-99.1; registration order of the types until then), then the kept components of unregistered types. Loading keeps the file's order. |
| component | `type` | The registered type name, such as `"Position"`. |
| component | `enabled` | The component enabled flag (srs.fr.2.11). Left out for types without one: Position, Velocity and tags. |
| component | `fields` | One member per registered field, by field name. |

## 4. Field values

| Field kind | JSON value | Example |
| --- | --- | --- |
| `Bool` | `true` or `false` | `true` |
| `Int32`, `Int64`, `UInt8`, `UInt32` | an integer | `40` |
| `Float`, `Double` | a number; a float is written as the shortest decimal that reads back exactly | `0.1` |
| `Vec2` | `[x, y]` | `[0.5, -0.5]` |
| `Enum` | the registered value name; an unknown value is written as its number | `"Static"` |
| `EntityRef` | the entity ID of an entity of the same file, 0 for none (srs.fr.2.66) | `11` |
| `AssetRef` | the asset ID as 16 hexadecimal digits, because a 64-bit hash does not fit a JSON number exactly in most readers | `"0x9e3779b97f4a7c15"` |
| `Tag` | the tag index | `1` |
| `FixedString` | a string | `"grumpy"` |
| `FixedArray` | an array of asset IDs, each written as an `AssetRef` | `["0x9e3779b97f4a7c15"]` |

## 5. Order

Saving is deterministic, so saving a loaded scene gives the same text. The roots come in root order: the order the user gives the top-level entities in the Hierarchy (`World::roots()`, srs.fr.2.21, DEC-89.1). Each root is followed by its subtree, depth first, with each parent before its children and children in sibling order. Loading entities in file order therefore rebuilds both the root order and the sibling order (srs.fr.2.20). Files written before DEC-89.1 list the roots in ascending ID, which loads as that order, so they need no change. An entity whose parent belongs to another scene is written as a root, with a warning.

## 6. Loading

The whole file is checked before the World changes. The load is refused, and nothing is created, when:
- the text is not valid JSON;
- `format` is not `"aegis-scene"`, or `version` is not 1;
- `highestId` is missing, or is not `0` or an Editor-range ID (srs.fr.2.63);
- an entity has no ID in the Editor range, or two entities have the same ID;
- the parent links form a cycle;
- in Edit mode, an entity needs a new ID (below) and the Editor's allocator cannot issue one (srs.fr.2.63).

Everything else is recoverable (srs.nfr.7.25): the problem is logged as a warning naming the entity, and loading goes on.
- **An ID a loaded entity already uses** (srs.fr.2.65): the incoming entity is a different entity and gets a new ID, the next runtime ID at runtime and the next Editor ID in Edit mode, where the allocator is first raised to the file's highest ID. Every new ID is issued before the World changes. Parent links and references in the file follow it, a warning names the scene and both IDs, and the load result lists the change, so the Editor marks the scene as changed and saves the new ID.
- **A reference to an entity that is not in the file** is emptied, with a warning. The load result lists it, so the Editor can show the field as Missing with the old ID (srs.fr.36.75).
- **A component of an unregistered type** is kept as its JSON object, a `MissingComponent` of its entity. No system or query sees it, and saving writes it back unchanged (srs.fr.2.22, 2.101).
- **Field values:** a value of the wrong kind or out of range keeps the field's default. A member that names no field is ignored. A field missing from the file keeps its default, so a field added after the file was saved needs no migration.
- **Map Bounds** that are not a rectangle with its minimum below its maximum on both axes (srs.fr.22.56) are ignored: the scene has none.
- **A parent that is not in the file** leaves the entity a root.
- **A built-in component in the component list** is ignored; its data belongs in the entity's members.

## 7. Versions

Version 1 is the format above. Adding an optional member does not change the version, because readers ignore members they do not know. Changing the meaning of a member, or removing one, needs a new version, and readers refuse versions they do not know.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-30 | Created with US-2.4 (DEC-49.1) | claude-code (US-2.4) |
| 2026-11-30 | `highestId`, new IDs for IDs in use, references only inside the scene (US-2.12, DEC-51.1) | claude-code (US-2.12) |
| 2026-12-13 | Components are written in the entity's component order, and loading keeps it (US-22.2, DEC-99.1) | Zeynep Ertürk + claude (US-22.2 session) |
| 2026-12-24 | Optional `mapBounds`; `FixedArray` fields (US-9.10, DEC-308.1) | claude-code (US-9.10) |
