#!/usr/bin/env python3
import argparse
import json
from pathlib import Path


def convert_tilesets_to_components(data: dict) -> dict:
    components = {
        "Render": {},
        "Collision": {},
    }

    tilesets = data.get("tilesets", {})
    if not tilesets:
        raise SystemExit(
            f"No 'tilesets' found. Top-level keys: {list(data.keys())}"
        )

    for tileset_name, tileset in tilesets.items():
        texture = tileset["texture"]
        tile_size = tileset["tile_size"]

        for tile_name, tile in tileset.get("tile_types", {}).items():
            entity_name = f"{tileset_name}_{tile_name}"

            render = tile.get("render_component")
            if render:
                components["Render"][entity_name] = {
                    "texture": texture,
                    "tile_size": tile_size,
                    "x": render["x"],
                    "y": render["y"],
                    "w": render["w"],
                    "h": render["h"],
                }

            collision = tile.get("collision", tile.get("solid"))
            if collision:
                if isinstance(collision, bool):
                    collision = {"solid": collision}

                components["Collision"][entity_name] = {
                    "solid": collision.get("solid", True),
                    **{
                        key: value
                        for key, value in collision.items()
                        if key != "solid"
                    },
                }

    return {"components": components}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("input", help="Old tileset JSON file")
    parser.add_argument("-o", "--output", required=True, help="New components JSON file")
    args = parser.parse_args()

    with open(args.input, "r", encoding="utf-8") as f:
        data = json.load(f)

    converted = convert_tilesets_to_components(data)

    with open(args.output, "w", encoding="utf-8") as f:
        json.dump(converted, f, indent=2)
        f.write("\n")

    print(f"Render entries: {len(converted['components']['Render'])}")
    print(f"Collision entries: {len(converted['components']['Collision'])}")
    print(f"Wrote: {args.output}")


if __name__ == "__main__":
    main()