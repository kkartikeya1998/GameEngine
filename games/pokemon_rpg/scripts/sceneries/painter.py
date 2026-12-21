"""Paints a Tiled map from a blueprint: rows of characters for the ground, and calls for what stands on it.

    .  ground            #  path               ~  water (or lava, ice): at least 2 tiles wide
    T  forest: trees, and nobody can walk in   =  water that can be walked over: put a bridge on it
    P  a raised platform, a rectangle          S  its stairs, in its bottom row
    R  solid rock (cave): at least 2 wide      D  bare earth (cave, whose paths are stone): at least 2 wide

The tiles' edges, the trees, the walls along a platform and beside a bridge follow from the rows. Positions are in tiles,
as in the scene file, and a thing's position is its bottom centre. Tile numbers: docs/19_sceneries/TILES.md.
"""
import itertools
import json
import math
import random
from pathlib import Path

import make_junction_tiles as junctions

MAPS = Path(__file__).resolve().parents[2] / "maps"
ASSETS = MAPS.parent / "assets"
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

# Where a platform's edge is drawn: boxes (left, top, right, bottom) in px of a tile, for its left side; the right side is
# the mirror image. The corners are round, so theirs are steps. The biomes differ by 3 px at most.
EDGE_TOP = (0, 3, 40, 8)
EDGE_SIDE = (1, 0, 6, 40)
EDGE_CLIFF = (0, 23, 40, 37)
CORNER_TOP = ((1, 28, 6, 40), (4, 18, 9, 30), (8, 13, 13, 22), (12, 8, 17, 15), (16, 5, 22, 11), (21, 3, 40, 8))
CORNER_CLIFF = ((1, 0, 6, 12), (4, 8, 9, 24), (9, 13, 15, 29), (15, 18, 21, 33), (21, 23, 40, 37))
# px from left to right that are open in the cliff: 0.75 tiles, for the widest Pokemon (0.66). The steps are drawn from 12 to
# 28, so a large one is drawn over the cliff beside them.
STAIRS = (5, 35)

# The round outer corners of solid rock: what of the tile is rock, for its top left and bottom left one.
ROCK_CORNER = {"rb": ((1, 28, 40, 40), (5, 18, 40, 28), (8, 13, 40, 18), (12, 8, 40, 13), (17, 5, 40, 8)),
               "tr": ((1, 0, 40, 10), (5, 10, 40, 22), (9, 22, 40, 28), (15, 28, 40, 33), (21, 33, 40, 37))}
ROCK_TILES = junctions.rock_tiles()
MIRROR = {"bl": "rb", "tl": "tr"}
SIDE_LETTERS = {N: "t", E: "r", S: "b", W: "l"}

# What a tree of a forest blocks around its foot (tiles): to each side, and behind it. Then the same for something low.
TREE_FOOT = (0.55, 0.7)
LOW_FOOT = (0.4, 0.3)
FINE = 4                # a forest's wall is made of quarters of a tile


def feet(species: str) -> float:
    """How far the feet of a Pokemon, the front edge of its box, are above its position, in tiles."""
    path = ASSETS / "prefabs" / "forms" / f"{species}.prefab.json"
    if not path.exists():
        raise ValueError(f"there is no Pokemon '{species}': {path.relative_to(MAPS.parent).as_posix()} is missing")
    form = json.loads(path.read_text(encoding="utf-8"))["components"]
    clips = json.loads((ASSETS / "animations" / f"{form['animation']['set']}.anim.json").read_text(encoding="utf-8"))
    return -form["collider"]["offset"][1] * form["sprite"].get("scale", 1) / clips["pixelsPerTile"]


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
        self.wilds = []         # (species, levels), from wild(): what residents.py checks
        self.exits = {}         # side -> scene, from exit(): what the signposts say
        self.taken = []         # (x, y, radius) scatter keeps away from
        self.painted = {}       # (x, y) -> ground tile, from field()
        self.ground_variants = {}
        self.path_variants = {}
        self.water_variants = {}

    # ---- what stands on it ----

    def at(self, x: int, y: int) -> str:
        return self.rows[y][x] if 0 <= x < self.width and 0 <= y < self.height else ""

    def put(self, prefab: str, x: float, y: float, id: str = "", room: float = 0.8, **overrides):
        """An entity. `prefab` without a "/" is a prop of the biome; `room` is the radius scatter leaves free. A
        signpost can be read: it says what sign() makes of the scene's name and its exits."""
        full = prefab if "/" in prefab else f"props/{self.biome}/{prefab}"
        if full.split("/")[-1].startswith("signpost"):
            id = id or f"sign_{sum('/signpost' in e[1] for e in self.entities) + 1}"
            overrides = {"interactable__name": "Signpost", "interactable__options":
                         [{"label": "Read", "interaction": f"signs/{self.id}"}], **overrides}
        self.entities.append((id, full, x, y, {k.replace("__", "."): v for k, v in overrides.items()}))
        self.taken.append((x, y, room))

    def put_all(self, *things: tuple, room: float = 0.8):
        """Several, each (prefab, x, y)."""
        for prefab, x, y in things:
            self.put(prefab, x, y, room=room)

    def spawn(self, name: str, x: float, y: float):
        self.spawns.append((name, x, y))
        self.taken.append((x, y, 1.0))

    def warp(self, id: str, x: float, y: float, width: float, height: float, scene: str, spawn: str = "default"):
        self.put("triggers/warp", x, y, id, collider__size=[width, height], warp__scene=scene, warp__spawn=spawn)

    def exit(self, side: str, line: int, scene: str, default: bool = False):
        """A way to another scene at the edge of the map, on row or column `line`, and the place where one arrives from
        there. The other scene has an exit back, so the names fit."""
        if side in self.exits:
            raise ValueError(f"{self.id}: two exits to the {side}; its signposts name one")
        self.exits[side] = scene
        w, h = self.width, self.height
        x, y, width, height, sx, sy = {
            "west": (0.2, line + 1, 0.4, 1, 1.5, line + 0.7), "east": (w - 0.2, line + 1, 0.4, 1, w - 1.5, line + 0.7),
            "north": (line + 0.5, 0.4, 1, 0.4, line + 0.5, 1.7),
            "south": (line + 0.5, h, 1, 0.4, line + 0.5, h - 1.1)}[side]
        self.warp("to_" + scene.replace("/", "_"), x, y, width, height, scene, "from_" + self.id.replace("/", "_"))
        self.spawn("from_" + scene.replace("/", "_"), sx, sy)
        if default:
            self.spawns.insert(0, ("default", sx, sy))

    def sign(self, names: dict) -> str:
        """The interaction of the scene's signposts: where one is, and what lies which way. `names`: scene id -> name.
        The dialogue box has room for four lines, so a scene with four exits says it in two pages."""
        ways = [f"{side.capitalize()}: {names[self.exits[side]]}" for side in ("north", "east", "south", "west")
                if side in self.exits]
        pages = [[self.name, *ways]] if len(ways) < 4 else [[self.name, *ways[:2]], [self.name, *ways[2:]]]
        steps = ",\n    ".join('{ "type": "dialogue", "text": ' + json.dumps("\n".join(page)) + " }" for page in pages)
        return '{\n  "repeatable": true,\n  "steps": [\n    ' + steps + "\n  ]\n}\n"

    def deck(self, prefab: str, x: float, y: float, length: int, down: bool = False):
        """A bridge over `length` tiles from (x, y) on, to the right or down, of as many pieces of 2.3 tiles as it takes."""
        pieces = max(1, math.ceil((length + 0.2) / 2.35))
        for i in range(pieces):
            at = (length + 0.4 - 2.3) * (i / (pieces - 1) if pieces > 1 else 0.5) - 0.2
            if down:
                self.put(prefab, x + 0.5, round(y + at + 2.3, 3))
            else:
                self.put(prefab, round(x + at + 1.15, 3), y + (0.88 if "walkway" in prefab else 1.1))

    def gate(self, prefab: str, x: float, y: float, posts: tuple):
        """A gate one walks through: only its posts block, each (left, right) in px from the middle of its foot."""
        self.put(prefab, x, y, room=1.0, collider=None)
        for left, right in posts:
            self.block(x + left / SIZE, y - 0.25, (right - left) / SIZE, 0.2)

    def field(self, tiles: dict, x: float, y: float, across: float, down: float):
        """A patch of ground tiles (tile -> weight), such as flowers: an ellipse with a ragged edge."""
        for cy in range(self.height):
            for cx in range(self.width):
                far = math.hypot((cx + 0.5 - x) / across, (cy + 0.5 - y) / down)
                if self.at(cx, cy) == "." and far + self.random.uniform(-0.15, 0.25) < 1:
                    self.painted[cx, cy] = self.pick(tiles)

    def wild(self, id: str, species: str, x: float, y: float, levels: tuple, ambush: float = 0, room: float = 0.8,
             home: int = 0, **overrides):
        """A wild Pokemon with its feet at (x, y): a battle on E, or with `ambush` when the player comes that close
        (tiles). It wanders wherever it likes, or with `home` stays that many tiles around its place."""
        self.wilds.append((species, tuple(levels)))
        how = {"interactable__interaction": "wild_ambush", "interactable__trigger": "proximity",
               "interactable__radius": ambush} if ambush else {"interactable__name": species.capitalize(),
                                                               "interactable__interaction": "wild_battle"}
        at = round(y + feet(species), 3)        # its position is below its feet
        if home:
            how["wander__allowedTiles"] = [[int(x) + dx, int(at) + dy] for dy in range(-home, home + 1)
                                           for dx in range(-home, home + 1)]
        self.put(f"pokemon/{species}", x, at, id, room=room, creature__level=list(levels), **how, **overrides)
        self.taken[-1] = (x, y, room)

    def flyer(self, id: str, species: str, x: float, y: float, levels: tuple, ambush: float = 0):
        """A wild Pokemon that flies, and lands now and then."""
        self.wild(id, species, x, y, levels, ambush, locomotion__mode="flying", locomotion__modes=["flying", "onFoot"])

    def block(self, x: float, y: float, width: float, height: float):
        """An invisible wall: its top left corner and size."""
        self.entities.append(("", "props/blocker", round(x + width / 2, 4), round(y + height, 4),
                              {"collider.size": [round(width, 4), round(height, 4)]}))

    def forest(self, trees: dict, low: dict, across: float = 1.3, down: float = 0.85):
        """Trees (prefab -> weight) on every T, and a wall that follows them. Where a crown would hide a path, something
        `low` instead."""
        feet = []
        row, y = 0, 0.9
        while y < self.height + 0.5:
            x = 0.35 + (across / 2 if row % 2 else 0)
            while x < self.width:
                px = x + self.random.uniform(-0.15, 0.15)
                py = min(y + self.random.uniform(-0.12, 0.08), self.height - 0.02)
                if self.at(int(px), int(py)) == "T":
                    hides = any(self.at(int(px + dx), int(py - up)) in ("#", "=") for dx in (-0.6, 0, 0.6)
                                for up in (0.5, 1, 1.5, 2))
                    if hides:
                        py = int(py) + 0.97     # low enough down to stay off the path itself
                    self.put(self.pick(low if hides else trees), round(px, 3), round(py, 3), room=1.0)
                    feet.append((px, py, *(LOW_FOOT if hides else TREE_FOOT)))
                x += across
            y += down
            row += 1

        def blocked(cx, cy):
            """The quarter (cx, cy) is at a tree's foot, or more than a tile inside the forest."""
            if self.at(cx // FINE, cy // FINE) != "T":
                return False
            x, y = (cx + 0.5) / FINE, (cy + 0.5) / FINE
            if any(abs(x - fx) <= side and fy - behind <= y <= fy for fx, fy, side, behind in feet):
                return True
            return all(self.at(int(math.floor(x + dx)), int(math.floor(y + dy))) in ("T", "")
                       for dx in (-1, 0, 1) for dy in (-1, 0, 1))
        cells = {(x, y) for y in range(self.height * FINE) for x in range(self.width * FINE) if blocked(x, y)}
        # A slit of one quarter between two trees is no way in.
        cells |= {(x + 1, y) for x, y in cells if (x + 2, y) in cells and self.at((x + 1) // FINE, y // FINE) == "T"}
        for x, y, w, h in rectangles(cells):
            self.block(x / FINE, y / FINE, w / FINE, h / FINE)

    def group(self, things: dict, x: float, y: float, count: int, spread: float, gap: float = 0.5, on: str = "."):
        """`count` things (prefab -> weight) close together around a place: denser in the middle, `gap` tiles apart."""
        placed = []
        for _ in range(count * 80):
            if len(placed) == count:
                break
            at = (round(self.random.gauss(x, spread / 2), 3), round(self.random.gauss(y, spread / 2.6), 3))
            around = {self.at(int(at[0] + dx), int(at[1] + dy)) for dx in (-0.3, 0.3) for dy in (-0.25, 0)}
            if around <= set(on) and all(math.dist(at, p) >= gap for p in placed) and \
                    all(math.dist(at, t[:2]) >= t[2] / 2 for t in self.taken):
                placed.append(at)
        for px, py in placed:
            self.put(self.pick(things), px, py, room=1.0)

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

    def rock_key(self, x: int, y: int) -> tuple:
        mask, corners = self.sides(x, y, "R")
        return "".join(letter for side, letter in SIDE_LETTERS.items() if mask & side), corners

    def platform_tile(self, x: int, y: int) -> int:
        if self.at(x, y) == "S":
            return 48
        up, down = self.at(x, y - 1) in ("P", "S"), self.at(x, y + 1) in ("P", "S")
        left, right = self.at(x - 1, y) in ("P", "S"), self.at(x + 1, y) in ("P", "S")
        return (36 if not up else 45 if down else 54) + (0 if not left else 1 if right else 2)

    def tile(self, x: int, y: int) -> int:
        kind = self.at(x, y)
        if kind == "#":
            if self.biome == "cave":    # stone slabs, always one tile wide
                return NARROW[self.sides(x, y, "#")[0]]
            tile = self.area_tile(x, y, "#=", False)
            return self.pick(self.path_variants) if tile == 19 and self.path_variants else tile
        if kind in "~=":
            tile = self.area_tile(x, y, "~=", True)
            return self.pick(self.water_variants) if tile == 59 and kind == "~" and self.water_variants else tile
        if kind == "D":
            tile = self.area_tile(x, y, "D", False)
            return self.pick(self.path_variants) if tile == 19 and self.path_variants else tile
        if kind == "R":
            key = self.rock_key(x, y)
            if key not in ROCK_TILES:
                raise ValueError(f"{self.id}: the rock at ({x}, {y}) is less than 2 tiles wide")
            return ROCK_TILES[key]
        if kind in "PS":
            return self.platform_tile(x, y)
        if kind in ".T":
            if (x, y) in self.painted:
                return self.painted[x, y]
            return self.pick(self.ground_variants) if self.ground_variants else 0
        raise ValueError(f"{self.id}: '{kind}' at ({x}, {y}) is no kind of ground")

    def edge(self, x: int, y: int, box: tuple, mirrored: bool = False):
        """A wall in tile (x, y), its box in px of the tile."""
        left, top, right, bottom = box
        if mirrored:
            left, right = SIZE - right, SIZE - left
        self.block(x + left / SIZE, y + top / SIZE, (right - left) / SIZE, (bottom - top) / SIZE)

    def walls(self):
        """The edges that are drawn inside a tile, which could only block as a whole: a platform's, with the cliff and
        the gap of its stairs, and the water beside a bridge."""
        for x, y, w, h in rectangles({(x, y) for y in range(self.height) for x in range(self.width)
                                      if self.at(x, y) in ("P", "S")}):
            if w < 3 or h < 2:
                raise ValueError(f"{self.id}: the platform at ({x}, {y}) is {w}x{h} tiles; it needs 3x2")
            right, bottom = x + w - 1, y + h - 1
            for box in CORNER_TOP:
                self.edge(x, y, box)
                self.edge(right, y, box, mirrored=True)
            for box in CORNER_CLIFF:
                self.edge(x, bottom, box)
                self.edge(right, bottom, box, mirrored=True)
            self.edge(x + 1, y, (0, EDGE_TOP[1], (w - 2) * SIZE, EDGE_TOP[3]))
            if h > 2:
                for at, mirrored in ((x, False), (right, True)):
                    self.edge(at, y + 1, (*EDGE_SIDE[:3], (h - 2) * SIZE), mirrored)
            start = SIZE        # px from the platform's left side: the straight cliff, up to each stair
            for stair in [i for i in range(w) if self.at(x + i, bottom) == "S"] + [None]:
                end = (w - 1) * SIZE if stair is None else stair * SIZE + STAIRS[0]
                if end > start:
                    self.edge(x, bottom, (start, EDGE_CLIFF[1], end, EDGE_CLIFF[3]))
                if stair is not None:
                    start = stair * SIZE + STAIRS[1]
        for y in range(self.height):
            for x in range(self.width):
                if self.at(x, y) == "R" and len(self.rock_key(x, y)[0]) == 2:
                    sides = self.rock_key(x, y)[0]
                    for box in ROCK_CORNER[MIRROR.get(sides, sides)]:
                        self.edge(x, y, box, mirrored=sides in MIRROR)
        if not self.crossing():
            return      # one can walk on what is beside the bridge
        thin = 0.12
        for y in range(self.height):
            for x in range(self.width):
                if self.at(x, y) != "=":
                    continue
                if self.at(x, y - 1) == "~":
                    self.block(x, y, 1, thin)
                if self.at(x, y + 1) == "~":
                    self.block(x, y + 1 - thin, 1, thin)
                if self.at(x - 1, y) == "~":
                    self.block(x, y, thin, 1)
                if self.at(x + 1, y) == "~":
                    self.block(x + 1 - thin, y, thin, 1)

    # ---- the file ----

    def crossing(self) -> bool:
        """Whether this biome's water blocks, so that what lies under a bridge needs the tileset without terrain."""
        return (MAPS / "tilesets" / f"{self.biome}_crossing.tsj").exists()

    def tmj(self) -> dict:
        ground, over = [], []
        for y in range(self.height):
            for x in range(self.width):
                tile, crossing = self.tile(x, y) + 1, self.at(x, y) == "=" and self.crossing()
                ground.append(0 if crossing else tile)
                over.append(tile if crossing else 0)
        self.walls()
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


def rectangles(cells: set) -> list:
    """Cells as few rectangles (x, y, width, height)."""
    left, found = set(cells), []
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


def prop(name: str, value) -> dict:
    kind = {bool: "bool", int: "int", float: "float"}.get(type(value), "string")
    if value is None:
        value = "null"      # takes the component away
    return {"name": name, "type": kind, "value": value if kind != "string" or isinstance(value, str)
            else json.dumps(value)}
