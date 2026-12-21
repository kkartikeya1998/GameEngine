"""Adds the junction tiles to the biomes' tile sheets (docs/19_sceneries).

    python games/pokemon_rpg/scripts/make_junction_tiles.py           # update the sheets that are out of date
    python games/pokemon_rpg/scripts/make_junction_tiles.py --check   # change nothing; exit 1 if one would change

The drawn tiles (0-71, docs/19_sceneries/TILES.md) hold a path one tile wide, and an area of path or water with one inner
corner. Where a narrow path meets a wide one, or an area has two inner corners at one tile, none fits. This makes the
missing ones: a drawn tile, with the quarters where the ground reaches in taken from the inner corner tiles. They go
into rows 9 to 12 of the same image, 72-89 for the path and 90-99 for the water (Countryside has no water). Rows 1 to 8
are only read, so running it again changes nothing.

The cave also gets solid rock, 108-143 (rows 13 to 16), for walls of any shape around its rooms: the raised platform with
its top darkened, as nobody walks there, and the inner corners that a room needs.
"""
import argparse
import sys
from itertools import combinations
from pathlib import Path

from PIL import Image

TILES = Path(__file__).resolve().parent.parent / "assets" / "textures" / "tiles"
SIZE = 40
COLUMNS = 9
DRAWN = 72         # tiles in the rows that are drawn
PATH_FIRST = 72
WATER_FIRST = 90

# A tile's inner corners, where the ground reaches into the area. Quarter of the tile, and which drawn tile has it.
CORNERS = ("nw", "ne", "sw", "se")
QUARTER = {"nw": (0, 0), "ne": (1, 0), "sw": (0, 1), "se": (1, 1)}
PATH_CORNER = {"nw": 12, "ne": 13, "sw": 21, "se": 22}
WATER_CORNER = {"nw": 52, "ne": 53, "sw": 61, "se": 62}

# The edges of an area: name, path tile, water tile, and the two corners such a tile can have.
EDGES = (("left", 18, 58, ("ne", "se")), ("right", 20, 60, ("nw", "sw")),
         ("top", 10, 50, ("sw", "se")), ("bottom", 28, 68, ("nw", "ne")))
PATH_MIDDLE, WATER_MIDDLE = 19, 59

# Solid rock, by where it goes on ("t" top, "r" right, "b" bottom, "l" left): its nine plain tiles, then those with inner corners.
ROCK_FIRST = 108
ROCK_PLAIN = {"rb": 36, "rbl": 37, "bl": 38, "trb": 45, "trbl": 46, "tbl": 47, "tr": 54, "trl": 55, "tl": 56}
ROCK_SHADE = 0.42
SIDES_OF = {"nw": "tl", "ne": "tr", "sw": "bl", "se": "rb"}


def rock_tiles() -> dict:
    """(where the rock goes on, its inner corners) -> tile."""
    keys = [(sides, ()) for sides in ROCK_PLAIN]
    for sides in ("trbl", "trb", "tbl", "rbl", "trl"):
        possible = [c for c in CORNERS if set(SIDES_OF[c]) <= set(sides)]
        keys += [(sides, combo) for n in range(1, len(possible) + 1) for combo in combinations(possible, n)]
    return {key: ROCK_FIRST + i for i, key in enumerate(keys)}


def recipes() -> dict:
    """New tile -> (base tile, {corner: the tile its quarter comes from})."""
    edge = [(path, water, (corner,)) for _, path, water, corners in EDGES for corner in corners]
    pairs = [(a, b) for i, a in enumerate(CORNERS) for b in CORNERS[i + 1:]]
    triples = [tuple(c for c in CORNERS if c != left_out) for left_out in CORNERS]

    path = [(p, corners) for p, _, corners in edge] + [(PATH_MIDDLE, c) for c in pairs + triples]
    # Water is at least two tiles wide, so two inner corners are only ever opposite each other.
    water = [(w, corners) for _, w, corners in edge] + [(WATER_MIDDLE, c) for c in (("nw", "se"), ("ne", "sw"))]
    made = {PATH_FIRST + i: (base, {c: PATH_CORNER[c] for c in corners}) for i, (base, corners) in enumerate(path)}
    made |= {WATER_FIRST + i: (base, {c: WATER_CORNER[c] for c in corners}) for i, (base, corners) in enumerate(water)}
    return made


def tile(image: Image.Image, index: int) -> Image.Image:
    x, y = index % COLUMNS * SIZE, index // COLUMNS * SIZE
    return image.crop((x, y, x + SIZE, y + SIZE))


def shaded_rock(drawn: Image.Image, sides: str) -> Image.Image:
    """A plain rock tile with its top dark: all that the drawn edge encloses."""
    out, middle = tile(drawn, ROCK_PLAIN[sides]).convert("RGBA"), tile(drawn, 46).convert("RGBA")
    p, m = out.load(), middle.load()
    edge = {(x, y) for x in range(SIZE) for y in range(SIZE)
            if sum(abs(a - b) for a, b in zip(p[x, y][:3], m[x, y][:3])) > 40}
    # The drawn line has gaps of a pixel or two: it is closed for the filling, and what that covered is filled after it.
    closed = {(x, y + d) for x, y in edge for d in range(-2, 3)}
    start = (SIZE - 1 if "r" in sides else 0, SIZE - 1 if "b" in sides else 0)
    if sides == "trl":
        start = (20, 0)
    inside, open_ = {start}, [start]
    while open_:
        x, y = open_.pop()
        for to in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= to[0] < SIZE and 0 <= to[1] < SIZE and to not in inside and to not in closed:
                inside.add(to)
                open_.append(to)
    for _ in range(2):
        inside |= {(x, y + d) for x, y in inside for d in (-1, 1) if 0 <= y + d < SIZE} - edge
    for x, y in inside:
        p[x, y] = tuple(round(c * ROCK_SHADE) for c in p[x, y][:3]) + (255,)
    return out


def rock_corner(result: Image.Image, corner: str, plain: dict):
    """The room reaches in at one corner: the edge of the rock beside it goes round it."""
    side = plain["tbl" if corner[1] == "e" else "trb"]
    along = plain["trl" if corner[0] == "s" else "rbl"]
    left = SIZE - 5 if corner[1] == "e" else 0
    rows = (23, SIZE) if corner[0] == "s" else (0, 6)
    result.paste(along.crop((left, rows[0], left + 5, rows[1])), (left, rows[0]))
    line = left if corner[1] == "e" else 2
    result.paste(side.crop((line, rows[0], line + 3, rows[1])), (line, rows[0]))


def extended(image: Image.Image, rock: bool) -> Image.Image:
    drawn = Image.new("RGBA", (COLUMNS * SIZE, DRAWN // COLUMNS * SIZE), (0, 0, 0, 0))
    drawn.paste(image.crop((0, 0, drawn.width, min(drawn.height, image.height))), (0, 0))
    has_water = tile(drawn, WATER_MIDDLE).getbbox() is not None
    made = {i: r for i, r in recipes().items() if has_water or i < WATER_FIRST}

    rocks = rock_tiles() if rock else {}
    last = max([*made, *rocks.values()])
    out = Image.new("RGBA", (drawn.width, (last // COLUMNS + 1) * SIZE), (0, 0, 0, 0))
    out.paste(drawn, (0, 0))
    half = SIZE // 2
    for index, (base, corners) in made.items():
        result = tile(drawn, base)
        for corner, source in corners.items():
            x, y = QUARTER[corner][0] * half, QUARTER[corner][1] * half
            result.paste(tile(drawn, source).crop((x, y, x + half, y + half)), (x, y))
        out.paste(result, (index % COLUMNS * SIZE, index // COLUMNS * SIZE))
    plain = {sides: shaded_rock(drawn, sides) for sides in ROCK_PLAIN} if rock else {}
    for (sides, corners), index in rocks.items():
        result = plain[sides].copy()
        for corner in corners:
            rock_corner(result, corner, plain)
        out.paste(result, (index % COLUMNS * SIZE, index // COLUMNS * SIZE))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if a sheet would change")
    args = parser.parse_args()

    stale = False
    for biome in ("Countryside", "Cave", "Frozen", "Swamp", "Volcano"):
        path = TILES / f"{biome}_Tiles.png"
        try:
            current = Image.open(path).convert("RGBA")
        except OSError as error:
            print(f"can't read {path}: {error}", file=sys.stderr)
            return 1
        wanted = extended(current, rock=biome == "Cave")
        if current.size == wanted.size and current.tobytes() == wanted.tobytes():
            print(f"{path.name}: up to date")
        elif args.check:
            print(f"{path.name}: would change", file=sys.stderr)
            stale = True
        else:
            wanted.save(path)
            print(f"{path.name}: written ({wanted.width} x {wanted.height})")
    return 1 if stale else 0


if __name__ == "__main__":
    sys.exit(main())
