"""Makes the low fence's art (docs/10_height H06) from the horizontal wooden fence of the summer objects sheet.

    python games/pokemon_rpg/scripts/make_low_fence.py           # write assets/textures/props/wooden_fence_low.png if out of date
    python games/pokemon_rpg/scripts/make_low_fence.py --check   # change nothing; exit 1 if it would change

A low fence can be jumped over, so it must look lower than the fences that can't (props/wooden_fence_horizontal and
_vertical, which have no height). The frame "wooden_fence_horizontal" of sheets/summer_objects.sheet.json is cut down:
two bands of rows where only the posts' bodies are drawn (above the rail, and below it) are taken out, so the posts keep
their caps and outlines and the rail stays whole. The image is 220 x 56 px, the posts' tops 52 px above its bottom
against the original's 76, at the sheet's scale (256 px a tile: 26 against 38 world px). sheets/wooden_fence_low.sheet.json gives it as the
frame "wooden_fence_low"; props/wooden_fence_low's collider height is that art's height above the collider's bottom.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image

ASSETS = Path(__file__).resolve().parent.parent / "assets"
SOURCE_SHEET = ASSETS / "sheets" / "summer_objects.sheet.json"
SOURCE_FRAME = "wooden_fence_horizontal"
OUTPUT = ASSETS / "textures" / "props" / "wooden_fence_low.png"

# Rows of the source frame taken out, [first, end): the posts' bodies above the rail (rows 10-31 are posts only, the
# caps end by row 14) and below it (rows 51-65, between the rail and the posts' feet).
CUT = [(15, 29), (53, 63)]


def source_frame() -> Image.Image:
    sheet = json.loads(SOURCE_SHEET.read_text(encoding="utf-8"))
    image_path = ASSETS / sheet["image"].removeprefix("assets://")
    x, y, width, height = sheet["frames"][SOURCE_FRAME]
    return Image.open(image_path).convert("RGBA").crop((x, y, x + width, y + height))


def cut(frame: Image.Image) -> Image.Image:
    rows = [y for y in range(frame.height) if not any(first <= y < end for first, end in CUT)]
    out = Image.new("RGBA", (frame.width, len(rows)), (0, 0, 0, 0))
    for i, y in enumerate(rows):
        out.paste(frame.crop((0, y, frame.width, y + 1)), (0, i))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if the image would change")
    args = parser.parse_args()

    try:
        fence = cut(source_frame())
    except (OSError, KeyError, ValueError) as error:
        print(f"can't read the frame {SOURCE_FRAME} of {SOURCE_SHEET.name}: {error}", file=sys.stderr)
        return 1

    shown = OUTPUT.relative_to(ASSETS).as_posix()
    current = Image.open(OUTPUT).convert("RGBA") if OUTPUT.exists() else None
    if current is not None and current.size == fence.size and current.tobytes() == fence.tobytes():
        print(f"{shown}: up to date")
        return 0
    if args.check:
        print(f"{shown}: would change", file=sys.stderr)
        return 1
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    fence.save(OUTPUT)
    print(f"{shown}: written ({fence.width} x {fence.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
