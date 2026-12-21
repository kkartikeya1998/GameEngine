"""Makes Rock Throw's flying stone (docs/20_wild_pokemon WP03, D221).

    python games/pokemon_rpg/scripts/make_rock_flight.py           # write textures/fx/pvfx/projectiles/rock-flight if it is out of date
    python games/pokemon_rpg/scripts/make_rock_flight.py --check   # change nothing; exit 1 if it would change

The PVFX Foundry pack has no stone in flight, only nature/boulder-toss, which draws the throw, the way and the landing in
one canvas. The game uses that effect's landing as it is. From its frames FRAMES, in which the stone tumbles through the
air with its trail of dust, this script makes a flight of its own: the stone's shadow on the ground is left out, and each
frame is moved so that the stone is in one place, the pivot.

It writes sprite-sheet.png and a manifest.json as import_fx.py reads them. clips.json beside them is written by hand.
Run import_fx.py afterwards.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image

EFFECTS = Path(__file__).resolve().parent.parent / "assets" / "textures" / "fx" / "pvfx"
SOURCE = EFFECTS / "nature" / "boulder-toss"
OUTPUT = EFFECTS / "projectiles" / "rock-flight"

FRAMES = range(2, 6)   # the ones in which the trail is as long as the stone
STONE = {(149, 138, 153), (94, 85, 104), (40, 33, 47), (111, 143, 58)}
SHADOW_FROM = 40       # the shadow is below this row, everything else of FRAMES above it
CANVAS = (48, 32)
PIVOT = (34, 16)       # as in the pack's flights: the tail is longer than the head


def flying(frame: Image.Image) -> Image.Image:
    """The stone and its trail, the stone's middle on the pivot."""
    air = frame.crop((0, 0, frame.width, SHADOW_FROM))
    stone = [(x, y) for y in range(air.height) for x in range(air.width)
             if air.getpixel((x, y))[3] and air.getpixel((x, y))[:3] in STONE]
    if not stone:
        raise ValueError("no stone in the frame")
    xs, ys = [x for x, _ in stone], [y for _, y in stone]
    left = PIVOT[0] - (min(xs) + max(xs) + 1) // 2
    top = PIVOT[1] - (min(ys) + max(ys) + 1) // 2
    box = air.getbbox()
    if box[0] + left < 0 or box[1] + top < 0 or box[2] + left > CANVAS[0] or box[3] + top > CANVAS[1]:
        raise ValueError("the stone and its trail don't fit the canvas")
    out = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
    out.paste(air, (left, top))
    return out


def make(source: Path) -> tuple[Image.Image, str]:
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf-8"))
    pack = Image.open(source / "sprite-sheet.png").convert("RGBA")
    width, height = CANVAS
    sheet = Image.new("RGBA", (len(FRAMES) * width, height), (0, 0, 0, 0))
    entries = []
    for i, number in enumerate(FRAMES):
        at = manifest["frames"][number]["sheet"]
        frame = flying(pack.crop((at["x"], at["y"], at["x"] + at["width"], at["y"] + at["height"])))
        sheet.paste(frame, (i * width, 0))
        entries.append({"frame": i, "duration": manifest["frames"][number]["duration"],
                        "visible_bounds": list(frame.getbbox()),
                        "sheet": {"x": i * width, "y": 0, "width": width, "height": height}})
    made = {
        "schema": "pvfx.fx.export-manifest/1",
        "made_by": "scripts/make_rock_flight.py",
        "program": "projectiles/rock-flight",
        "loop_mode": "loop",
        "source_size": [width, height],
        "pivot": list(PIVOT),
        "frames": entries,
    }
    return sheet, json.dumps(made, indent=2) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if anything would change")
    args = parser.parse_args()
    try:
        sheet, manifest = make(SOURCE)
    except (OSError, KeyError, ValueError) as error:
        print(f"{SOURCE.name}: {error}", file=sys.stderr)
        return 1

    image_path, manifest_path = OUTPUT / "sprite-sheet.png", OUTPUT / "manifest.json"
    current = Image.open(image_path).convert("RGBA") if image_path.exists() else None
    if (current is not None and current.size == sheet.size and current.tobytes() == sheet.tobytes() and
            manifest_path.exists() and manifest_path.read_text(encoding="utf-8") == manifest):
        print("projectiles/rock-flight: up to date")
        return 0
    if args.check:
        print("projectiles/rock-flight: would change", file=sys.stderr)
        return 1
    OUTPUT.mkdir(parents=True, exist_ok=True)
    sheet.save(image_path)
    manifest_path.write_text(manifest, encoding="utf-8", newline="\n")
    print(f"projectiles/rock-flight: written ({sheet.width} x {sheet.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
