"""Makes Surf's art, two lines of foam one behind the other (docs/17_effect_improvements EI07, D194).

    python games/pokemon_rpg/scripts/make_surf_foam.py           # write textures/fx/pvfx/water/surf-foam if it is out of date
    python games/pokemon_rpg/scripts/make_surf_foam.py --check   # change nothing; exit 1 if it would change

The foam is the PVFX Foundry pack's shoreline-foam, of its version 0.10 (CC0). It is kept unchanged in
scripts/art/shoreline-foam/, as no other art of the game is made from it. Out of each of its frames comes one of ours:

- a second line LINE_GAP px behind the first, its mirror image from end to end, so the two don't look like copies;
- its five colours swapped for the blues of Water Gun;
- turned by a quarter, without loss, so that the line lies across its way and its front points right, as all art does
  (D160): the game then needs to know nothing about it.

It writes sprite-sheet.png and a manifest.json as import_fx.py reads them. clips.json beside them is written by hand.
Run import_fx.py afterwards.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image, ImageOps

SCRIPTS = Path(__file__).resolve().parent
SOURCE = SCRIPTS / "art" / "shoreline-foam"
OUTPUT = SCRIPTS.parent / "assets" / "textures" / "fx" / "pvfx" / "water" / "surf-foam"

COLOURS = {
    (19, 47, 70): (26, 76, 143),
    (24, 83, 111): (42, 123, 208),
    (40, 139, 153): (83, 184, 240),
    (111, 202, 196): (178, 236, 255),
    (232, 251, 239): (255, 255, 255),
}
LINE_GAP = 10     # px from the first line to the second
FRONT_AHEAD = 8   # px from the pivot to the front: half of Surf's depth (0.25 tiles of 64 px)
DEPTH = 32        # px of the canvas along the way; its width is the source's
COLUMNS = 8


def recoloured(image: Image.Image) -> Image.Image:
    out = Image.new("RGBA", image.size, (0, 0, 0, 0))
    for y in range(image.height):
        for x in range(image.width):
            r, g, b, a = image.getpixel((x, y))
            if a == 0:
                continue
            if (r, g, b) not in COLOURS:
                raise ValueError(f"unexpected colour {(r, g, b)}")
            out.putpixel((x, y), (*COLOURS[(r, g, b)], a))
    return out


def frames_of(manifest: dict, sheet: Image.Image) -> list[Image.Image]:
    """The source's frames, recoloured. The foam's front is at the bottom."""
    out = []
    for frame in manifest["frames"]:
        at = frame["sheet"]
        out.append(recoloured(sheet.crop((at["x"], at["y"], at["x"] + at["width"], at["y"] + at["height"]))))
    return out


def front_of(frames: list[Image.Image]) -> int:
    """The row just below the lowest pixel of any frame."""
    return max(box[3] for box in (frame.getbbox() for frame in frames) if box)


def ends_of(frames: list[Image.Image]) -> tuple[int, int]:
    """The columns where the line begins and, exclusive, ends."""
    boxes = [box for box in (frame.getbbox() for frame in frames) if box]
    return min(box[0] for box in boxes), max(box[2] for box in boxes)


def surf_frame(line: Image.Image, front: int, ends: tuple[int, int]) -> Image.Image:
    """Both lines, turned so that their front points right; the first one lies over the second."""
    width = line.width
    mirrored = ImageOps.mirror(line)
    shift = ends[0] + ends[1] - width  # back over the first line, which isn't in the middle of its canvas
    top = front - DEPTH + 2  # 2 px of room before the front
    flat = Image.new("RGBA", (width, DEPTH), (0, 0, 0, 0))
    for image, at in ((mirrored, (shift, -top - LINE_GAP)), (line, (0, -top))):
        layer = Image.new("RGBA", flat.size, (0, 0, 0, 0))
        layer.paste(image, at)
        flat.alpha_composite(layer)
    return flat.transpose(Image.Transpose.ROTATE_90)  # counter-clockwise: the bottom is on the right


def make(source: Path) -> tuple[Image.Image, str]:
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf-8"))
    lines = frames_of(manifest, Image.open(source / "sprite-sheet.png").convert("RGBA"))
    front, ends = front_of(lines), ends_of(lines)
    frames = [surf_frame(line, front, ends) for line in lines]
    width, height = frames[0].size
    sheet = Image.new("RGBA", (COLUMNS * width, -(-len(frames) // COLUMNS) * height), (0, 0, 0, 0))
    entries = []
    for i, frame in enumerate(frames):
        x, y = i % COLUMNS * width, i // COLUMNS * height
        sheet.paste(frame, (x, y))
        box = frame.getbbox()
        entries.append({"frame": i, "duration": manifest["frames"][i]["duration"],
                        "visible_bounds": list(box) if box else None,
                        "sheet": {"x": x, "y": y, "width": width, "height": height}})
    made = {
        "schema": "pvfx.fx.export-manifest/1",
        "made_by": "scripts/make_surf_foam.py",
        "program": "water/surf-foam",
        "loop_mode": manifest["loop_mode"],
        "source_size": [width, height],
        "pivot": [DEPTH - 2 - FRONT_AHEAD, height - (ends[0] + ends[1]) // 2],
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
        print("water/surf-foam: up to date")
        return 0
    if args.check:
        print("water/surf-foam: would change", file=sys.stderr)
        return 1
    OUTPUT.mkdir(parents=True, exist_ok=True)
    sheet.save(image_path)
    manifest_path.write_text(manifest, encoding="utf-8", newline="\n")
    print(f"water/surf-foam: written ({sheet.width} x {sheet.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
