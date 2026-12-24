# Component Conventions

Status: **units and axes `Accepted` (DEC-036, 2026-11-01)**; everything else about components is designed in [design/ecs-design.md](design/ecs-design.md), which lists the components themselves. This page holds the conventions every component must follow, so they live in one place. Created for ClickUp PB-008.3.

## 1. Units and axes (DEC-036)

| Quantity | Unit in components | Notes |
| --- | --- | --- |
| Position, size, distance | meters | Box2D is tuned for moving objects of about 0.1 to 10 m |
| Velocity | meters per second | |
| Angle | radians, counter-clockwise | as Box2D reports it |
| Angular velocity | radians per second | |
| Mass | kilograms | |
| Time | seconds | the simulation step is a fixed 1/60 s (R-5) |

- The world is **y up**: gravity is `(0, -10)` m/s².
- Components never store pixels or screen coordinates. **Only the renderer converts** to raylib's screen (pixels, y down, degrees clockwise), with **32 pixels per meter**. Physics, gameplay and telemetry use the component values unchanged.
- Name fields or document them with their unit (`coding-standards.md` section 1, rule 11).

Conversion used by the renderer (world origin at the bottom-left of the window in the PB-008 spike; the camera is not decided yet):

```
xPixels       = xMeters * 32
yPixels       = screenHeightPixels - yMeters * 32
screenDegrees = -angleRadians * 180 / pi
```

## 2. Component reference

The engine's own components, one section each. The Inspector's Open Documentation opens a component's section here (srs.fr.22.21, DEC-99.1), and its (i) button shows the same description, the unit of each field and the systems that read and write the component (srs.fr.22.12). "Needs" is the list of srs.fr.3.34: Remove Component names the components that need the one removed and removes them too only if the user confirms (srs.fr.22.15).

**Editing fields** (US-22.3, DEC-100.1). A number is stored on Enter or when the box loses focus, or changed by dragging its label (Shift: ten times faster); each change or drag is one undo step. Text that is not a number, or a value outside the field's range, flashes red, shows why and reverts (srs.fr.22.24, 22.56): Rigid Body mass from 0.001 to 1 000 000 kg on a dynamic body (a body with another mass can't become dynamic), linear damping 0 or more; Box Collider width and height and Circle Collider radius 0.001 m or more; friction 0 or more; restitution from 0 to 1; Unlockable interaction range and Player Input speed 0 or more; Camera zoom from 0.01 to 100; Camera bounds with min below max on both axes; every number finite. A static or kinematic Rigid Body shows only Body Type and a greyed Mass (srs.fr.22.29). X and Y fields share a row. Asset fields open a picker of the project's assets of their kind, take drops from the Project panel (EP-23) and clear with ✕; until EP-23 the Sprite assets are the image files under `Assets/`, named by their path (`Assets/Sprites/Key.png`), and Input Maps and Items have none yet. List fields (Inventory items, srs.fr.22.31) come with the ECS's list fields. Box, Circle and Polygon Colliders have **Edit Collider**, which shows handles in the Scene view: box edges, circle radius, and the centre for the offset.

### Position
Where the entity is in the world: position, rotation and scale (meters, radians, y up). No enabled checkbox.

### Velocity
How fast the entity moves (m/s); the physics body owns it for dynamic bodies. No enabled checkbox.

### Rigid Body
How the entity's physics body moves: Static, Kinematic or Dynamic, mass (kg), gravity scale, linear damping, fixed rotation. Needs Position, Velocity and at least one collider.

### Box Collider
A box shape on the entity's physics body: width and height (m), offset (m), friction, restitution, is-sensor. Needs Position.

### Circle Collider
A circle shape on the entity's physics body: radius (m) and the shared collider fields. Needs Position.

### Polygon Collider
A convex polygon shape of 3 to 8 vertices (m) and the shared collider fields. Needs Position.

The first `Vertex count` vertices are used. Editing one of them, or the count, is refused when the polygon isn't convex or Box2D would drop a vertex: one that lies inside the polygon of the others, on a line between its neighbours (within 0.01 m) or less than 0.02 m from another. The reason names the vertex (srs.fr.22.57). Accepted vertices are stored counter-clockwise, starting with Vertex0. To add a vertex, set its position first and then raise the count. A run skips a collider that breaks the rule, for example because the entity's scale brings vertices together, and logs an error.

### Sprite
How the entity is drawn: sprite asset, tint, order in layer, flips, and the state sprites of an Unlockable entity.

### Camera
What part of the scene is shown: zoom, an entity to follow and optional bounds (m).

### Player Input
Makes the entity a player that the input actions move: an optional Input Map and the speed (m/s). Needs Position, Velocity and Inventory (srs.fr.3.34).

### Input State
The input actions of the running tick and the movement vector; one runtime entity has it.

### Inventory
The items the entity has collected and still holds, at most 8. The Inspector shows them; adding and removing items there (srs.fr.22.31) is not built yet. The game's own scripts collect them in a run, such as the demo mechanics (`tests/scripting/key-and-door-project/`, DEC-301.1).

### Collectible
An item the player collects by touching it, such as a key. Needs Position.

### Unlockable
An entity the player unlocks with an item, such as a door: required item, interaction range (m), state and sprites. Needs Position.

### Objective
A goal the player must reach. Needs Position.

### Custom components
Components a project's scripts register (design/project-scripts.md) are described by their own `describe()` and field texts, which the (i) button shows; they have no section here.

## 3. Related

- Why and how this was chosen, with the Box2D findings: [research/box2d.md](research/box2d.md).
- The components, who writes and reads them: [design/ecs-design.md](design/ecs-design.md) section 2.
- Where the physics adapter converts nothing: [design/physics-adapter-design.md](design/physics-adapter-design.md) section 4.
- Pitfalls: [troubleshooting/common-errors.md](troubleshooting/common-errors.md) E-004, E-005, E-025, E-027.

## Change table

| Date | Change | By |
| --- | --- | --- |
| 2026-11-01 | Created with the units and axes decision (DEC-036, PB-008.3) | Zeynep Ertürk + claude (PB-008 session) |
| 2026-12-13 | §2 Component reference, which the Inspector's Open Documentation opens (US-22.2, DEC-99.1) | Zeynep Ertürk + claude (US-22.2 session) |
| 2026-12-13 | Editing fields: ranges, Rigid Body body types, asset fields, Edit Collider (US-22.3, DEC-100.1) | Zeynep Ertürk + claude (US-22.3 session) |
| 2026-12-24 | Inventory (US-9.10, DEC-308.1) | claude-code (US-9.10) |
