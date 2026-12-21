"""Turns every effect copied from the PVFX Foundry pack into an animation set (docs/15_move_effects).

    python games/pokemon_rpg/scripts/import_fx.py           # write what is missing or out of date
    python games/pokemon_rpg/scripts/import_fx.py --check   # change nothing; exit 1 if anything would change

An effect is a folder assets/textures/fx/pvfx/<family>/<effect>/ with three files:

- sprite-sheet.png and manifest.json, unchanged from the pack's effects/<family>/<effect>/strict/grid/;
- clips.json, written by hand: "pixelsPerTile", optional, how many pixels of the art make a tile (64 by default, the
  Pokemon sprites' size; fewer draws it bigger), and "clips", which clips the set has, by name (a move plays them by
  name: "travel", "end", "cast", "hit", "impact" and "burst"). Each has "frames", the first and last frame; with "centre": true every frame
  is moved sideways so that what it shows is centred on the pivot, for art that travels inside its own canvas while the
  game moves it too. "centre": <frame> moves every frame as far as that frame needs, so the clip goes on from it: the
  end of a wave from the crest its "travel" holds. "once": true plays frames of an effect that loops only once.
  "pivot": [x, y] replaces the manifest's for this clip, for art made to stand on the ground that the game plays in the air.

animations/fx/<family>/<effect>.anim.json is written from them. The family is part of the id because the pack uses some
names twice. Each frame keeps the pack's duration, and the manifest's pivot, the point of the canvas that belongs on the
position, becomes the clip's "offset". A clip loops if the pack's effect does, unless it is played "once".

The generated files belong to this script: an edit to them is lost at the next run (--check reports it).
"""
import argparse
import json
import sys
from pathlib import Path

ASSETS = Path(__file__).resolve().parent.parent / "assets"
EFFECTS = ASSETS / "textures" / "fx" / "pvfx"
SETS = ASSETS / "animations" / "fx"
PIXELS_PER_TILE = 64  # unless clips.json says otherwise; as the Pokemon sprites (import_pokemon.py), so the pixels are the same size
SCHEMA = "pvfx.fx.export-manifest/1"


def number(value: float):
    return int(value) if value == int(value) else round(value, 4)


def columns_of(manifest: dict) -> int:
    """Frames per row of the sheet: 8, or fewer when the effect has fewer."""
    return max(frame["sheet"]["x"] for frame in manifest["frames"]) // manifest["source_size"][0] + 1


def check_grid(manifest: dict) -> None:
    width, height = manifest["source_size"]
    columns = columns_of(manifest)
    for i, frame in enumerate(manifest["frames"]):
        at = frame["sheet"]
        wanted = (i % columns * width, i // columns * height, width, height)
        if (at["x"], at["y"], at["width"], at["height"]) != wanted:
            raise ValueError("manifest.json: not a grid sheet (copy the effect's strict/grid folder)")


def to_centre(frame: dict, pivot_x: int) -> int:
    """How far right the frame moves so that what it shows is centred on the pivot."""
    bounds = frame["visible_bounds"]  # [left, top, right, bottom]; null for an empty frame
    return pivot_x - (bounds[0] + bounds[2]) // 2 if bounds else 0


def clip_of(name: str, wanted: dict, manifest: dict, image: str) -> dict:
    """One clip of the set; a ValueError says what is wrong."""
    unknown = sorted(set(wanted) - {"frames", "centre", "once", "pivot"})
    if unknown:
        raise ValueError(f"clips.json: {name}: unknown key {unknown[0]!r}")
    frames = manifest["frames"]
    first, last = wanted["frames"]
    if not 0 <= first <= last < len(frames):
        raise ValueError(f"clips.json: {name}.frames: must lie in 0 to {len(frames) - 1}, first to last")
    once = wanted.get("once", False)
    if type(once) is not bool:
        raise ValueError(f"clips.json: {name}.once: must be true or false")
    width, height = manifest["source_size"]
    pivot = wanted.get("pivot", manifest["pivot"])
    if type(pivot) is not list or len(pivot) != 2 or any(type(value) is not int for value in pivot):
        raise ValueError(f"clips.json: {name}.pivot: must be [x, y], whole pixels of the canvas")
    pivot_x, pivot_y = pivot
    used = frames[first:last + 1]
    clip = {
        "image": image,
        "frame": [width, height],
        "columns": columns_of(manifest),
        "strips": {"down": first},
        "durations": [number(f["duration"]["numerator_ms"] / f["duration"]["denominator"] * 60 / 1000) for f in used],
        "loop": manifest["loop_mode"] == "loop" and not once,
        "offset": [number(width / 2 - pivot_x), height - pivot_y],  # frames are drawn from their bottom centre
    }
    centre = wanted.get("centre", False)
    if type(centre) is int:
        if not 0 <= centre < len(frames):
            raise ValueError(f"clips.json: {name}.centre: must be true, or a frame in 0 to {len(frames) - 1}")
        clip["offset"][0] = number(clip["offset"][0] + to_centre(frames[centre], pivot_x))
    elif centre is True:
        clip["frameOffsets"] = [[to_centre(f, pivot_x), 0] for f in used]
    elif centre is not False:
        raise ValueError(f"clips.json: {name}.centre: must be true, or a frame in 0 to {len(frames) - 1}")
    return clip


def set_of(folder: Path) -> str:
    manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
    if manifest.get("schema") != SCHEMA:
        raise ValueError(f"manifest.json: expected schema {SCHEMA}")
    check_grid(manifest)
    sheet = folder / "sprite-sheet.png"
    if not sheet.is_file():
        raise ValueError("sprite-sheet.png is missing")
    choices = json.loads((folder / "clips.json").read_text(encoding="utf-8"))
    unknown = sorted(set(choices) - {"pixelsPerTile", "clips"})
    if unknown:
        raise ValueError(f"clips.json: unknown key {unknown[0]!r}")
    pixels_per_tile = choices.get("pixelsPerTile", PIXELS_PER_TILE)
    if type(pixels_per_tile) is not int or pixels_per_tile <= 0:
        raise ValueError("clips.json: pixelsPerTile: must be a whole number > 0")
    clips = choices["clips"]
    if not clips:
        raise ValueError("clips.json: needs at least one clip")
    image = "assets://" + sheet.relative_to(ASSETS).as_posix()
    lines = [f"    {json.dumps(name)}: {json.dumps(clip_of(name, wanted, manifest, image))}"
             for name, wanted in clips.items()]
    return f'{{\n  "pixelsPerTile": {pixels_per_tile},\n  "clips": {{\n' + ",\n".join(lines) + "\n  }\n}\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if anything would change")
    args = parser.parse_args()

    problems, stale, expected = [], [], set()
    folders = sorted(p.parent for p in EFFECTS.glob("*/*/manifest.json"))
    for folder in folders:
        effect = folder.relative_to(EFFECTS).as_posix()
        path = SETS / f"{effect}.anim.json"
        expected.add(path)
        try:
            text = set_of(folder)
        except (KeyError, TypeError) as error:
            problems.append(f"{effect}: missing or malformed value: {error!r}")
            continue
        except (OSError, ValueError) as error:
            problems.append(f"{effect}: {error}")
            continue
        if path.exists() and path.read_text(encoding="utf-8") == text:
            continue
        stale.append(path.relative_to(ASSETS).as_posix())
        if not args.check:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8", newline="\n")
            print(f"wrote {stale[-1]}")
    for path in sorted(SETS.glob("**/*.anim.json")):
        if path not in expected:
            problems.append(f"{path.relative_to(ASSETS).as_posix()} has no effect folder in textures/fx/pvfx: delete it")

    for line in problems:
        print(line, file=sys.stderr)
    if args.check:
        for line in stale:
            print(f"{line} is missing or out of date")
    if not stale and not problems:
        print(f"{len(folders)} effect(s), nothing to change")
    return 1 if problems or (args.check and stale) else 0


if __name__ == "__main__":
    sys.exit(main())
