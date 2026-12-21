"""Paints a Tiled map from a blueprint: rows of characters for the ground, and calls for what stands on it.

    .  ground            #  path               ~  water (or lava, ice): at least 2 tiles wide
    T  forest: trees, and nobody can walk in   =  water that can be walked over: put a bridge on it
    P  a raised platform, a rectangle          S  its stairs, in its bottom row

The tiles' edges, the trees, the walls along a platform and beside a bridge follow from the rows. Positions are in tiles,
as in the scene file, and a thing's position is its bottom centre. Tile numbers: docs/19_sceneries/TILES.md.
"""
import itertools
import json
import math
import random
from pathlib import Path

MAPS = Path(__file__).resolve().parents[2] / "maps"
SIZE = 40       # px per tile of the art, and so of the map
COLUMNS = 9

N, E, S, W = 1, 2, 4, 8
STEPS = {N: (0, -1), E: (1, 0), S: (0, 1), W: (-1, 0)}
DIAGONALS = {"nw": (N | W, (-1, -1)), "ne": (N | E, (1, -1)), "sw": (S | W, (-1, 1)), "se": (S | E, (1, 1))}
ORDER = ("nw", "ne", "sw", "se")

# Path tiles by the sides that go on, for a path one tile wide.
NARROW = {0: 14, S: 15, W: 16, N: 17, E: 23, E | W: 24, N | S: 25, N | E: 32, E | S: 33, S | W: 34, N | W: 35,
          N | E | S: 41, E | S | W: 42, N | S | W: 43, N | E | W: 44, N | E | S | W: 26}
# Tiles of a wide area by the sides that go on: path, water.
WIDE = {E | S: (9, 49), E | S | W: (10, 50), S | W: (11, 51), N | E | S: (18, 58), N | E | S | W: (19, 59),
        N | S | W: (20, 60), N | E: (27, 67), N | E | W: (28, 68), N | W: (29, 69)}
ONE_CORNER = {("nw",): (12, 52), ("ne",): (13, 53), ("sw",): (21, 61), ("se",): (22, 62)}
# From make_junction_tiles.py, in its order: the edges with one inner corner, then the middle with several.
_EDGE = [(N | E | S, "ne"), (N | E | S, "se"), (N | S | W, "nw"), (N | S | W, "sw"),
         (E | S | W, "sw"), (E | S | W, "se"), (N | E | W, "nw"), (N | E | W, "ne")]
_PAIRS = [(a, b) for i, a in enumerate(ORDER) for b in ORDER[i + 1:]]
_TRIPLES = [tuple(c for c in ORDER if c != out) for out in ORDER]
EDGE_CORNER = {key: (72 + i, 90 + i) for i, key in enumerate(_EDGE)}
MANY_CORNERS = {corners: 80 + i for i, corners in enumerate(_PAIRS + _TRIPLES)}
WATER_CORNERS = {("nw", "se"): 98, ("ne", "sw"): 99}


class Scenery:
    def __init__(self, scene_id: str, name: str, biome: str, rows: list, seed: int = 1):
        self.id, self.name, self.biome = scene_id, name, biome
        self.rows = rows
        self.width, self.height = len(rows[0]), len(rows)
        for y, row in enumerate(rows):
            if len(row) != self.width:
                raise ValueError(f"{scene_id}: row {y} has {len(row)} tiles, not {self.width}")
        self.random = random.Random(seed)
        self.spawns, self.areas, self.entities = [], [], []
        self.taken = []         # (x, y, radius) scatter keeps away from
        self.ground_variants = {}
        self.path_variants = {}
        self.water_variants = {}

    # ---- what stands on it ----

    def at(self, x: int, y: int) -> str:
        return self.rows[y][x] if 0 <= x < self.width and 0 <= y < self.height else ""

    def put(self, prefab: str, x: float, y: float, id: str = "", room: float = 0.8, **overrides):
        """An entity. `prefab` without a "/" is a prop of the biome; `room` is the radius scatter leaves free."""
        full = prefab if "/" in prefab else f"props/{self.biome}/{prefab}"
        self.entities.append((id, full, x, y, {k.replace("__", "."): v for k, v in overrides.items()}))
        self.taken.append((x, y, room))

    def spawn(self, name: str, x: float, y: float):
        self.spawns.append((name, x, y))
        self.taken.append((x, y, 1.0))

    def warp(self, id: str, x: float, y: float, width: float, height: float, scene: str, spawn: str = "default"):
        self.put("triggers/warp", x, y, id, collider__size=[width, height], warp__scene=scene, warp__spawn=spawn)

    def wild(self, id: str, species: str, x: float, y: float, levels: tuple, ambush: float = 0, **overrides):
        """A wild Pokemon: a battle on E, or with `ambush` when the player comes that close (tiles)."""
        how = {"interactable__interaction": "wild_ambush", "interactable__trigger": "proximity",
               "interactable__radius": ambush} if ambush else {"interactable__name": species.capitalize(),
                                                               "interactable__interaction": "wild_battle"}
        self.put(f"pokemon/{species}", x, y, id, creature__level=list(levels), **how, **overrides)

    def block(self, x: float, y: float, width: float, height: float):
        """An invisible wall: its top left corner and size."""
        self.entities.append(("", "props/blocker", x + width / 2, y + height, {"collider.size": [width, height]}))

    def forest(self, trees: dict, low: dict, across: float = 1.3, down: float = 0.85):
        """Trees (prefab -> weight) on every T, and a wall around them. Where a crown would hide a path, something
        `low` instead."""
        row, y = 0, 0.9
        while y < self.height + 0.5:
            x = 0.35 + (across / 2 if row % 2 else 0)
            while x < self.width:
                px = x + self.random.uniform(-0.15, 0.15)
                py = min(y + self.random.uniform(-0.12, 0.08), self.height - 0.02)
                if self.at(int(px), int(py)) == "T":
                    hides = any(self.at(int(px + dx), int(py - up)) in ("#", "=") for dx in (-0.6, 0, 0.6)
                                for up in (0.5, 1, 1.5, 2, 2.5))
                    if hides:
                        py = int(py) + 0.97     # low enough down to stay off the path itself
                    self.put(self.pick(low if hides else trees), round(px, 3), round(py, 3), room=1.0)
                x += across
            y += down
            row += 1
        for x, y, w, h in self.rectangles("T"):
            self.block(x, y, w, h)

    def scatter(self, things: dict, count: int, on: str = ".", room: float = 0.7, edge: float = 0.25):
        """`count` things (prefab -> weight) at random places on tiles of the kinds `on`, `edge` tiles inside them."""
        placed = tries = 0
        while placed < count and tries < count * 60:
            tries += 1
            x, y = self.random.uniform(0.3, self.width - 0.3), self.random.uniform(0.5, self.height - 0.05)
            around = {self.at(int(x + dx), int(y + dy)) for dx in (-edge, edge) for dy in (-edge, edge / 2)}
            if not around <= set(on) or any(math.dist((x, y), t[:2]) < room + t[2] / 2 for t in self.taken):
                continue
            self.put(self.pick(things), round(x, 3), round(y, 3), room=room)
            placed += 1

    def pick(self, weights: dict) -> str:
        return self.random.choices(list(weights), list(weights.values()))[0]

    def rectangles(self, kind: str) -> list:
        """The tiles of a kind as few rectangles (x, y, width, height)."""
        left = {(x, y) for y in range(self.height) for x in range(self.width) if self.at(x, y) == kind}
        found = []
        while left:
            x, y = min(left, key=lambda c: (c[1], c[0]))
            w = 1
            while (x + w, y) in left:
                w += 1
            h = 1
            while all((x + i, y + h) in left for i in range(w)):
                h += 1
            left -= {(x + i, y + j) for i in range(w) for j in range(h)}
            found.append((x, y, w, h))
        return found

    # ---- the tiles ----

    def sides(self, x: int, y: int, kinds: str) -> tuple:
        """The sides on which the kinds go on, and the corners between two such sides where they don't. Beyond the
        map they go on as at its edge."""
        def same(dx, dy):
            cx, cy = min(max(x + dx, 0), self.width - 1), min(max(y + dy, 0), self.height - 1)
            return self.at(cx, cy) in kinds
        mask = sum(side for side, step in STEPS.items() if same(*step))
        corners = tuple(c for c in ORDER if mask & DIAGONALS[c][0] == DIAGONALS[c][0] and not same(*DIAGONALS[c][1]))
        return mask, corners

    def area_tile(self, x: int, y: int, kinds: str, water: bool) -> int:
        mask, corners = self.sides(x, y, kinds)
        which = 1 if water else 0
        possible = [c for c in ORDER if mask & DIAGONALS[c][0] == DIAGONALS[c][0]]
        if not water and (mask not in WIDE or (corners and len(corners) == len(possible))):
            return NARROW[mask]     # every corner reaches in: a crossing of narrow paths
        tile = None
        if mask in WIDE:
            if not corners:
                tile = WIDE[mask][which]
            elif mask != N | E | S | W:
                tile = EDGE_CORNER[mask, corners[0]][which] if len(corners) == 1 and len(possible) == 2 else None
            elif len(corners) == 1:
                tile = ONE_CORNER[corners][which]
            else:
                tile = WATER_CORNERS.get(corners) if water else MANY_CORNERS[corners]
        if tile is None:
            raise ValueError(f"{self.id}: no tile for the water at ({x}, {y}): it must be at least 2 tiles wide")
        return tile

    def platform_tile(self, x: int, y: int) -> int:
        if self.at(x, y) == "S":
            return 48
        up, down = self.at(x, y - 1) in ("P", "S"), self.at(x, y + 1) in ("P", "S")
        left, right = self.at(x - 1, y) in ("P", "S"), self.at(x + 1, y) in ("P", "S")
        return (36 if not up else 45 if down else 54) + (0 if not left else 1 if right else 2)

    def tile(self, x: int, y: int) -> int:
        kind = self.at(x, y)
        if kind == "#":
            tile = self.area_tile(x, y, "#=", False)
            return self.pick(self.path_variants) if tile == 19 and self.path_variants else tile
        if kind in "~=":
            tile = self.area_tile(x, y, "~=", True)
            return self.pick(self.water_variants) if tile == 59 and kind == "~" and self.water_variants else tile
        if kind in "PS":
            return self.platform_tile(x, y)
        if kind in ".T":
            return self.pick(self.ground_variants) if self.ground_variants else 0
        raise ValueError(f"{self.id}: '{kind}' at ({x}, {y}) is no kind of ground")

    def walls(self):
        """What the tiles can't say, since a tile blocks as a whole: the thin edges of a platform (its cliff, the
        bottom row, is a wall in the tileset) and the water beside a bridge."""
        thin = 0.12
        for y in range(self.height):
            for x in range(self.width):
                kind = self.at(x, y)
                if kind in ("P", "S"):
                    if self.at(x, y - 1) not in ("P", "S"):
                        self.block(x, y + 0.05, 1, thin)
                    if kind == "S":
                        self.block(x, y + 0.6, 0.3, 0.35)
                        self.block(x + 0.7, y + 0.6, 0.3, 0.35)
                elif kind == "=":
                    if self.at(x, y - 1) == "~":
                        self.block(x, y, 1, thin)
                    if self.at(x, y + 1) == "~":
                        self.block(x, y + 1 - thin, 1, thin)
                    if self.at(x - 1, y) == "~":
                        self.block(x, y, thin, 1)
                    if self.at(x + 1, y) == "~":
                        self.block(x + 1 - thin, y, thin, 1)
        platforms = {}
        for x in range(self.width):
            for y in range(self.height):
                if self.at(x, y) == "P":
                    for side, dx in (("left", -1), ("right", 1)):
                        if self.at(x + dx, y) not in ("P", "S"):
                            platforms.setdefault((x, side), []).append(y)
        for (x, side), ys in platforms.items():
            run = [ys[0]]
            for y in ys[1:] + [None]:
                if y != run[-1] + 1 if y is not None else True:
                    self.block(x + 0.08 if side == "left" else x + 1 - 0.08 - thin, run[0], thin, len(run))
                    run = []
                if y is not None:
                    run.append(y)

    # ---- the file ----

    def tmj(self) -> dict:
        self.walls()
        ground, over = [], []
        for y in range(self.height):
            for x in range(self.width):
                tile, crossing = self.tile(x, y) + 1, self.at(x, y) == "="
                ground.append(0 if crossing else tile)
                over.append(tile if crossing else 0)
        depth = "../" * (self.id.count("/")) + "tilesets/"
        sources = [self.biome] + ([f"{self.biome}_crossing"] if any(over) else [])
        tilesets, first = [], 1
        for source in sources:
            tilesets.append({"firstgid": first, "source": f"{depth}{source}.tsj"})
            first += json.loads((MAPS / "tilesets" / f"{source}.tsj").read_text(encoding="utf-8"))["tilecount"]
        layers = [self.tile_layer(1, "ground", ground)]
        if any(over):
            shift = tilesets[1]["firstgid"] - 1
            layers.append(self.tile_layer(2, "crossings", [t + shift if t else 0 for t in over]))

        objects = []

        def add(name, kind, x, y, properties=(), **more):
            objects.append({"id": next(numbers), "name": name, "type": kind, "x": round(x * SIZE, 2),
                            "y": round(y * SIZE, 2), "width": 0, "height": 0, "rotation": 0, "visible": True,
                            **({"properties": list(properties)} if properties else {}), **more})

        numbers = itertools.count(1)
        for name, x, y in self.spawns:
            add(name, "", x, y, point=True)
        layers.append(self.object_layer(len(layers) + 1, "spawns", objects))
        objects = []
        for name, prefab, x, y, overrides in self.entities:
            add(name, prefab, x, y, [prop(k, v) for k, v in sorted(overrides.items())], point=True)
        layers.append(self.object_layer(len(layers) + 1, "entities", objects))
        return {"type": "map", "version": "1.10", "tiledversion": "1.11.0", "orientation": "orthogonal",
                "renderorder": "right-down", "infinite": False, "compressionlevel": -1, "width": self.width,
                "height": self.height, "tilewidth": SIZE, "tileheight": SIZE, "nextlayerid": len(layers) + 1,
                "nextobjectid": next(numbers), "properties": [prop("name", self.name)], "tilesets": tilesets,
                "layers": layers}

    def tile_layer(self, number: int, name: str, data: list) -> dict:
        return {"id": number, "name": name, "type": "tilelayer", "x": 0, "y": 0, "width": self.width,
                "height": self.height, "opacity": 1, "visible": True, "data": data}

    @staticmethod
    def object_layer(number: int, name: str, objects: list) -> dict:
        return {"id": number, "name": name, "type": "objectgroup", "draworder": "topdown", "x": 0, "y": 0,
                "opacity": 1, "visible": True, "objects": objects}

    def text(self) -> str:
        """One line per tile row and per object, so a change is readable in a diff."""
        data = self.tmj()
        layers = []
        for layer in data.pop("layers"):
            key = "data" if "data" in layer else "objects"
            values = layer.pop(key)
            if key == "data":
                lines = [", ".join(map(str, values[i:i + self.width])) for i in range(0, len(values), self.width)]
            else:
                lines = [json.dumps(v) for v in values]
            head = json.dumps(layer)[:-1]
            layers.append(f'  {head}, "{key}": [\n   ' + ",\n   ".join(lines) + "\n  ]}")
        return json.dumps(data, indent=1)[:-2] + ',\n "layers": [\n' + ",\n".join(layers) + "\n ]\n}\n"


def prop(name: str, value) -> dict:
    kind = {bool: "bool", int: "int", float: "float"}.get(type(value), "string")
    return {"name": name, "type": kind, "value": value if kind != "string" or isinstance(value, str)
            else json.dumps(value)}
