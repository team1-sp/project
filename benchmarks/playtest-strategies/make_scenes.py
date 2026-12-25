"""Writes the scenes of the strategy comparison: make_scenes.py OUTPUT_FOLDER TRIALS

Two maps, each with one key, one locked door and one objective. For every bug and trial the bug is
planted at another random place, so that no result rests on one lucky position.
"""
import json
import random
import sys
from pathlib import Path

KEY = "0x9e3779b97f4a7c15"
GAP = 1.5  # metres; the player is 1 m wide


class Scene:
    def __init__(self, width, height):
        self.w, self.h, self.entities = width, height, []

    def add(self, name, tag, x, y, w, h, sensor, *extra):
        self.entities.append({
            "id": len(self.entities) + 1, "name": name, "tag": tag,
            "components": [
                {"type": "Position", "fields": {"x": x, "y": y}}, *extra,
                {"type": "BoxCollider", "enabled": True,
                 "fields": {"width": w, "height": h, "isSensor": sensor}}]})

    def wall(self, x0, y0, x1, y1, sensor=False):
        if x1 - x0 > 1e-6 and y1 - y0 > 1e-6:
            self.add("Wall", 1, (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, sensor)

    def text(self):
        return json.dumps({"format": "aegis-scene", "version": 1,
                           "highestId": len(self.entities),
                           "mapBounds": {"min": [0, 0], "max": [self.w, self.h]},
                           "entities": self.entities})


# Per map: size, start, key, a second place for the key, door cell (x, y, w, h), objective, inner
# walls (x0, y0, x1, y1), the inner walls that shut the objective off, and the border spans
# (side, from, to) before and behind the door.
MAPS = {
    "small": dict(
        size=(10, 8), start=(1.5, 2.5), key=(1.5, 6.5), key2=(3.5, 0.5), door=(5.5, 4, 1, 2),
        goal=(8.5, 2.5), inner=[], shut=[(5, 0, 6, 3), (5, 5, 6, 8)],
        near=[("left", 0, 8), ("bottom", 0, 5), ("top", 0, 5)],
        far=[("right", 0, 8), ("bottom", 6, 10), ("top", 6, 10)]),
    "large": dict(
        size=(32, 21), start=(2.5, 2.5), key=(29.5, 2.5), key2=(3.5, 18.5), door=(21.5, 16, 1, 2),
        goal=(29.5, 18.5),
        inner=[(10, 0, 11, 4), (10, 6, 11, 15), (10, 17, 11, 21), (21, 0, 22, 4),
               (21, 6, 22, 10), (0, 10, 4, 11), (6, 10, 22, 11)],
        shut=[(21, 11, 22, 15), (21, 17, 22, 21), (22, 10, 32, 11)],
        near=[("left", 0, 10), ("left", 11, 21), ("bottom", 0, 10), ("bottom", 11, 21),
              ("bottom", 22, 32), ("right", 0, 10), ("top", 0, 10), ("top", 11, 21)],
        far=[("right", 11, 21), ("top", 22, 32)]),
}


def build(m, bug, rng):
    w, h = m["size"]
    scene = Scene(w, h)
    scene.add("Player", 2, *m["start"], 1, 1, False,
              {"type": "Velocity", "fields": {}},
              {"type": "RigidBody", "enabled": True,
               "fields": {"bodyType": "Dynamic", "gravityScale": 0.0, "fixedRotation": True}},
              {"type": "PlayerInput", "enabled": True, "fields": {"speed": 5.0}},
              {"type": "Inventory", "enabled": True, "fields": {"items": []}})
    scene.add("Key", 0, *(m["key2"] if bug == "key-moved" else m["key"]), 0.5, 0.5, True,
              {"type": "Collectible", "enabled": True, "fields": {"itemId": KEY}})
    scene.add("Door", 0, *m["door"], False,
              {"type": "Unlockable", "enabled": True,
               "fields": {"requiredItem": KEY, "interactionRange": 2.0, "isUnlocked": False}})
    scene.add("Goal", 0, *m["goal"], 1, 1, True,
              {"type": "Objective", "enabled": True, "fields": {}})
    gap = None
    if bug in ("gap-near", "gap-far"):
        side, a, b = rng.choices(m[bug[4:]], [b - a for _, a, b in m[bug[4:]]])[0]
        at = rng.uniform(a, b - GAP)
        gap = (side, at, at + GAP)
    for side, length in (("left", h), ("right", h), ("bottom", w), ("top", w)):
        spans = [(-1, length + 1)]
        if gap and gap[0] == side:
            spans = [(-1, gap[1]), (gap[2], length + 1)]
        for a, b in spans:
            scene.wall(*{"left": (-1, a, 0, b), "right": (w, a, w + 1, b),
                         "bottom": (a, -1, b, 0), "top": (a, h, b, h + 1)}[side])
    for wall in m["inner"]:
        scene.wall(*wall)
    ghost = None
    if bug == "ghost-wall":  # a stretch of wall that is a trigger by mistake
        ghost = rng.choices(range(len(m["shut"])),
                            [max(x1 - x0, y1 - y0) for x0, y0, x1, y1 in m["shut"]])[0]
    for i, (x0, y0, x1, y1) in enumerate(m["shut"]):
        if i != ghost:
            scene.wall(x0, y0, x1, y1)
        elif x1 - x0 > y1 - y0:
            at = rng.uniform(x0, x1 - GAP)
            scene.wall(x0, y0, at, y1)
            scene.wall(at, y0, at + GAP, y1, True)
            scene.wall(at + GAP, y0, x1, y1)
        else:
            at = rng.uniform(y0, y1 - GAP)
            scene.wall(x0, y0, x1, at)
            scene.wall(x0, at, x1, at + GAP, True)
            scene.wall(x0, at + GAP, x1, y1)
    return scene.text()


def main():
    out, trials = Path(sys.argv[1]), int(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for name, m in MAPS.items():
        for bug in ("none", "key-moved"):
            (out / f"{name}_{bug}.scene").write_text(build(m, bug, random.Random(0)))
        for bug in ("gap-near", "gap-far", "ghost-wall"):
            for trial in range(trials):
                rng = random.Random(f"{name}/{bug}/{trial}")
                (out / f"{name}_{bug}_{trial}.scene").write_text(build(m, bug, rng))


main()
