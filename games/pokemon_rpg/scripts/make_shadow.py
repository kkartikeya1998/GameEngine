"""Makes the shadow drawn under every creature (docs/10_height H04, D87) from the Pokemon sprites' own shadow art.

    python games/pokemon_rpg/scripts/make_shadow.py           # write assets/textures/fx/shadow.png if it is out of date
    python games/pokemon_rpg/scripts/make_shadow.py --check   # change nothing; exit 1 if it would change

Every PMD sprite folder's "<Name>-Shadow.png" draws, in each frame, the same three nested rings around the feet: green
(ShadowSize 0), red (1) and blue (2), and a white centre pixel. import_pokemon.py reads them as markers (the feet, the
collider). Here the first frame of Idle-Shadow.png becomes a soft shadow: the rings' pixels, black, darker towards the
centre, cropped to the outer ring (22 x 8 px in every shipped folder). All folders must agree, so the one image fits
every creature; the game scales it to each one's footprint (sheets/fx.sheet.json, frame "shadow").
"""
import argparse
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image

ASSETS = Path(__file__).resolve().parent.parent / "assets"
SPRITES = ASSETS / "textures" / "pokemon"
OUTPUT = ASSETS / "textures" / "fx" / "shadow.png"

# Alpha of each ring's pixels, from the centre out: the shadow fades towards its edge.
ALPHA = {
    (255, 255, 255): 112,  # the centre pixel
    (0, 255, 0): 112,      # small
    (255, 0, 0): 80,       # medium
    (0, 0, 255): 48,       # large
}


def rings(folder: Path) -> Image.Image:
    """The first Idle frame (facing down) of the folder's Idle-Shadow.png, cropped to its rings."""
    anims = {a.findtext("Name"): a for a in ET.parse(folder / "AnimData.xml").getroot().iter("Anim")}
    idle = anims["Idle"]
    width, height = int(idle.findtext("FrameWidth")), int(idle.findtext("FrameHeight"))
    frame = Image.open(folder / "Idle-Shadow.png").convert("RGBA").crop((0, 0, width, height))
    box = frame.getbbox()
    if box is None:
        raise ValueError(f"{folder.name}: Idle-Shadow.png has no rings in its first frame")
    return frame.crop(box)


def shadow_of(ring_image: Image.Image) -> Image.Image:
    out = Image.new("RGBA", ring_image.size, (0, 0, 0, 0))
    for y in range(ring_image.height):
        for x in range(ring_image.width):
            r, g, b, a = ring_image.getpixel((x, y))
            if a == 0:
                continue
            if (r, g, b) not in ALPHA:
                raise ValueError(f"unexpected colour {(r, g, b)} at {(x, y)}")
            out.putpixel((x, y), (0, 0, 0, ALPHA[(r, g, b)]))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if the image would change")
    args = parser.parse_args()

    folders = sorted(p for p in SPRITES.iterdir() if p.is_dir() and not p.name.startswith("_"))
    if not folders:
        print(f"no sprite folders in {SPRITES}", file=sys.stderr)
        return 1
    try:
        images = {folder.name: rings(folder) for folder in folders}
    except (OSError, KeyError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1
    first_name, first = next(iter(images.items()))
    for name, image in images.items():
        if image.size != first.size or image.tobytes() != first.tobytes():
            print(f"{name}: Idle-Shadow.png's rings differ from {first_name}'s", file=sys.stderr)
            return 1
    try:
        shadow = shadow_of(first)
    except ValueError as error:
        print(f"{first_name}: {error}", file=sys.stderr)
        return 1

    current = Image.open(OUTPUT).convert("RGBA") if OUTPUT.exists() else None
    if current is not None and current.size == shadow.size and current.tobytes() == shadow.tobytes():
        print(f"{OUTPUT.relative_to(ASSETS).as_posix()}: up to date")
        return 0
    if args.check:
        print(f"{OUTPUT.relative_to(ASSETS).as_posix()}: would change", file=sys.stderr)
        return 1
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    shadow.save(OUTPUT)
    print(f"{OUTPUT.relative_to(ASSETS).as_posix()}: written ({shadow.width} x {shadow.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
