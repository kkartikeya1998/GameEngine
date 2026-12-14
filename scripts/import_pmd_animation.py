"""Writes an animation set (docs/assets/FORMAT.md, section 4) from a PMD sprite folder.

    python scripts/import_pmd_animation.py assets/textures/creatures/bulbasaur -o bulbasaur.anim.json

The folder holds AnimData.xml and the "<Name>-Anim.png" sheets, and must be inside "assets".
Without -o the set is printed.
"""
import argparse
import json
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

NAME_MAP = {
    "Idle": "idle", "Walk": "walk", "Attack": "attack",
    "Sleep": "sleep", "Hurt": "hurt", "Faint": "faint",
}  # animations not listed here (Rotate, Charge, ...) aren't used yet
NON_LOOPING = {"attack", "hurt", "faint"}


def asset_reference(path: Path) -> str:
    """The "assets://..." reference of a file below a folder named "assets"."""
    parts = path.resolve().parts
    if "assets" not in parts:
        raise SystemExit(f"{path} isn't inside an 'assets' folder")
    root = len(parts) - 1 - parts[::-1].index("assets")
    return "assets://" + "/".join(parts[root + 1:])


def convert(folder: Path) -> dict:
    """The set's clips by name, in NAME_MAP order."""
    anims = {anim.findtext("Name"): anim for anim in ET.parse(folder / "AnimData.xml").findall(".//Anim")}

    clips = {}
    for raw_name, clip_name in NAME_MAP.items():
        if raw_name not in anims:
            continue

        # A copy must name a clip that isn't a copy itself.
        source, seen = raw_name, set()
        while source in anims and source not in seen and anims[source].findtext("CopyOf"):
            seen.add(source)
            source = anims[source].findtext("CopyOf")
        if source != raw_name:
            if source in NAME_MAP and source in anims and source not in seen:
                clips[clip_name] = {"copy": NAME_MAP[source]}
            else:
                print(f"skipped {raw_name}: it copies {source}, which isn't imported", file=sys.stderr)
            continue

        anim = anims[raw_name]
        clip = {
            "image": asset_reference(folder / f"{raw_name}-Anim.png"),
            "frame": [int(anim.findtext("FrameWidth")), int(anim.findtext("FrameHeight"))],
            "layout": "rows8",
            "durations": [int(d.text) for d in anim.findall("Durations/Duration")],
        }
        if clip_name in NON_LOOPING:
            clip["loop"] = False
        clips[clip_name] = clip
    return clips


def format_set(clips: dict, pixels_per_tile: int) -> str:
    """One clip per line."""
    lines = ",\n".join(f"    {json.dumps(name)}: {json.dumps(clip)}" for name, clip in clips.items())
    return f'{{\n  "pixelsPerTile": {pixels_per_tile},\n  "clips": {{\n{lines}\n  }}\n}}\n'


def main() -> None:
    parser = argparse.ArgumentParser(description="Writes an animation set from a PMD sprite folder.")
    parser.add_argument("folder", type=Path, help="holds AnimData.xml and the *-Anim.png sheets")
    parser.add_argument("-o", "--output", type=Path, help="the .anim.json file to write")
    parser.add_argument("--pixels-per-tile", type=int, default=64)
    args = parser.parse_args()

    text = format_set(convert(args.folder), args.pixels_per_tile)
    if args.output:
        args.output.write_text(text, encoding="utf-8", newline="\n")
    else:
        print(text, end="")


if __name__ == "__main__":
    main()
