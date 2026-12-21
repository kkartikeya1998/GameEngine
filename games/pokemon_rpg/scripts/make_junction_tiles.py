"""Adds the junction tiles to the biomes' tile sheets (docs/19_sceneries).

    python games/pokemon_rpg/scripts/make_junction_tiles.py           # update the sheets that are out of date
    python games/pokemon_rpg/scripts/make_junction_tiles.py --check   # change nothing; exit 1 if one would change

The drawn tiles (0-71, docs/19_sceneries/TILES.md) hold a path one tile wide, and an area of path or water with one inner
corner. Where a narrow path meets a wide one, or an area has two inner corners at one tile, none fits. This makes the
missing ones: a drawn tile, with the quarters where the ground reaches in taken from the inner corner tiles. They go
into rows 9 to 12 of the same image, 72-89 for the path and 90-99 for the water (Countryside has no water). Rows 1 to 8
are only read, so running it again changes nothing.
"""
import argparse
import sys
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


def extended(image: Image.Image) -> Image.Image:
    drawn = Image.new("RGBA", (COLUMNS * SIZE, DRAWN // COLUMNS * SIZE), (0, 0, 0, 0))
    drawn.paste(image.crop((0, 0, drawn.width, min(drawn.height, image.height))), (0, 0))
    has_water = tile(drawn, WATER_MIDDLE).getbbox() is not None
    made = {i: r for i, r in recipes().items() if has_water or i < WATER_FIRST}

    out = Image.new("RGBA", (drawn.width, (max(made) // COLUMNS + 1) * SIZE), (0, 0, 0, 0))
    out.paste(drawn, (0, 0))
    half = SIZE // 2
    for index, (base, corners) in made.items():
        result = tile(drawn, base)
        for corner, source in corners.items():
            x, y = QUARTER[corner][0] * half, QUARTER[corner][1] * half
            result.paste(tile(drawn, source).crop((x, y, x + half, y + half)), (x, y))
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
        wanted = extended(current)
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
