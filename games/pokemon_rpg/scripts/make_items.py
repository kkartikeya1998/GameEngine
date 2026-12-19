"""Draws the pictures of items on the ground (docs/16_battle_state BS07): assets/textures/items/items.png.

    python games/pokemon_rpg/scripts/make_items.py           # write the image, unless there is one
    python games/pokemon_rpg/scripts/make_items.py --force   # write it over the one that is there

One row of 16 x 16 px frames, in the order of ITEMS; sheets/items.sheet.json names them. The image may be replaced by
better art by hand, which is why an existing one is kept without --force. A new item: add its picture here (or to the
image), its frame to the sheet and its prefab, prefabs/items/<item id>.
"""
import argparse
import sys
from pathlib import Path

from PIL import Image

OUTPUT = Path(__file__).resolve().parent.parent / "assets" / "textures" / "items" / "items.png"
SIZE = 16

COLOURS = {
    ".": (0, 0, 0, 0),
    "k": (40, 36, 52, 255),     # outline
    "w": (248, 248, 248, 255),  # white, highlights
    "g": (184, 188, 204, 255),  # grey, shaded white
    "p": (152, 104, 216, 255),  # potion
    "d": (112, 68, 168, 255),   # potion, shaded
    "r": (224, 64, 56, 255),    # ball
    "m": (168, 36, 44, 255),    # ball, shaded
    "y": (248, 208, 64, 255),   # coin
    "o": (208, 144, 32, 255),   # coin, shaded
}

ITEMS = {
    "potion": """
................
......kkkk......
.....kgwwgkk....
.....kkkkkwk....
......kggk.k....
......kwgk......
.....kkkkkk.....
....kpppppdk....
...kpwpppppdk...
...kpwpppppdk...
...kwwwwwwggk...
...kwwwwwwggk...
...kppppppddk...
...kpppppdddk...
....kkkkkkkk....
................
""",
    "pokeball": """
................
................
.....kkkkkk.....
...kkrrrrrrkk...
..krrwwrrrrrmk..
..krwwrrrrrrmk..
.krrwrrkkrrrmmk.
.krrrrkwwkrrmmk.
.kkkkkkwwkkkkkk.
.kwwwwwkkwwwwgk.
..kwwwwwwwwwgk..
..kwwwwwwwwggk..
...kkwwwwggkk...
.....kkkkkk.....
................
................
""",
    "coin": """
................
................
................
.....kkkkkk.....
....kyyyyyyk....
...kywwyyyyok...
..kywyyooyyyok..
..kywyoyyoyyok..
..kyyyoyyyyyok..
..kyyyoyyoyyok..
..kyyyyooyyyok..
...kyyyyyyook...
....kooooook....
.....kkkkkk.....
................
................
""",
}


def picture(name: str, text: str) -> Image.Image:
    rows = text.split()
    if len(rows) != SIZE or any(len(row) != SIZE for row in rows):
        raise ValueError(f"{name}: needs {SIZE} rows of {SIZE} characters")
    image = Image.new("RGBA", (SIZE, SIZE))
    image.putdata([COLOURS[c] for row in rows for c in row])
    return image


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--force", action="store_true", help="write over an existing image")
    args = parser.parse_args()

    if OUTPUT.exists() and not args.force:
        print(f"{OUTPUT.name} exists and is kept (--force writes over it)")
        return 0
    strip = Image.new("RGBA", (SIZE * len(ITEMS), SIZE))
    for i, (name, text) in enumerate(ITEMS.items()):
        strip.paste(picture(name, text), (i * SIZE, 0))
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    strip.save(OUTPUT)
    print(f"{OUTPUT.name}: written ({strip.width} x {strip.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
