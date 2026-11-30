# Scene File Format

Status: **Accepted with US-2.4** (DEC-49.1). Requirements: srs.fr.2.19 to 2.21, 2.83, 2.104. Code: `engine/scene` (`saveScene`, `loadScene`, `saveSceneFile`, `loadSceneFile` in `engine/scene/scene_file.hpp`). Layer: Engine.

A `.scene` file is UTF-8 JSON (DEC-49.1), written with two-space indentation so that it reads well and diffs stay small.

## 1. What a scene file holds

A scene file holds the entities of one scene: every entity whose `EntityInfo.sourceScene` is the scene's asset ID (srs.fr.2.83). For each one it keeps the ID, name, enabled flag, tag, layer, parent and every component with its field values (srs.fr.2.19).

- **Scene identity.** The scene's asset ID comes from the asset system, not from the file: the caller passes it to both save and load, and every loaded entity gets it as its source scene.
- **Runtime IDs.** Entities with a runtime-range ID (2^32 and above) are never written. Saving a scene that holds one is refused (srs.fr.2.104).
- **Derived data.** The built-in `Hierarchy` links are not written as fields; they are rebuilt from `parent` and the order of the entities.

## 2. Example

```json
{
  "format": "aegis-scene",
  "version": 1,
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
| file | `entities` | The scene's entities, in the order of §5. |
| entity | `id` | The entity ID, 1 to 2^32 − 1 (the Editor range). |
| entity | `name` | At most 64 bytes of UTF-8. A longer name is cut when it is loaded, with a warning. |
| entity | `enabled` | The entity enabled flag (srs.fr.2.5). |
| entity | `tag` | The index of the tag in the project's tag list; Phase 1: 0 Untagged, 1 Obstacle (DEC-042). |
| entity | `layer` | 0 to 31; 0 is Default (srs.fr.2.54). |
| entity | `parent` | The parent's ID, which must be an entity of the same file, or 0 for a root. |
| entity | `components` | The entity's components, in registration order of their types, then the kept components of unregistered types. |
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
| `EntityRef` | the entity ID, 0 for none | `11` |
| `AssetRef` | the asset ID as 16 hexadecimal digits, because a 64-bit hash does not fit a JSON number exactly in most readers | `"0x9e3779b97f4a7c15"` |
| `Tag` | the tag index | `1` |
| `FixedString` | a string | `"grumpy"` |

## 5. Order

Saving is deterministic, so saving a loaded scene gives the same text. The roots come in ascending ID. Each root is followed by its subtree, depth first, with each parent before its children and children in sibling order. Loading entities in file order therefore rebuilds the sibling order (srs.fr.2.20). An entity whose parent belongs to another scene is written as a root, with a warning.

## 6. Loading

The whole file is checked before the World changes. The load is refused, and nothing is created, when:
- the text is not valid JSON;
- `format` is not `"aegis-scene"`, or `version` is not 1;
- an entity has no ID in the Editor range, or two entities have the same ID;
- a loaded entity already uses one of the IDs: srs.fr.2.64 gives the incoming entity a new ID, which comes with US-2.12;
- the parent links form a cycle.

Everything else is recoverable (srs.nfr.5.10): the problem is logged as a warning naming the entity, and loading goes on.
- **A component of an unregistered type** is kept as its JSON object, a `MissingComponent` of its entity. No system or query sees it, and saving writes it back unchanged (srs.fr.2.21, 2.101).
- **Field values:** a value of the wrong kind or out of range keeps the field's default. A member that names no field is ignored. A field missing from the file keeps its default, so a field added after the file was saved needs no migration.
- **A parent that is not in the file** leaves the entity a root.
- **A built-in component in the component list** is ignored; its data belongs in the entity's members.

## 7. Versions

Version 1 is the format above. Adding an optional member does not change the version, because readers ignore members they do not know. Changing the meaning of a member, or removing one, needs a new version, and readers refuse versions they do not know.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-30 | Created with US-2.4 (DEC-49.1) | claude-code (US-2.4) |
