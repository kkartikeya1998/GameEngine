"""Converts the old sheet, tileset, prop and map files to the format of docs/assets/FORMAT.md (section 9.3).

    python scripts/convert_assets.py [--assets assets] [--out assets]

Reads metadata/objects.json, metadata/tileset.json and the maps of SCENES under --assets. Writes the
summer_objects sheet, the summer tileset, one prefab per prop and one scene per map under --out.
It was run once, for step A08b. The written files are the source now: running it again overwrites them.
"""
import argparse
import json
import re
from collections import Counter
from pathlib import Path

TILE_SIZE = 128  # world pixels per tile that the old positions were written for
SCENES = {"simple_summer": "route_1", "viridian_forest_small": "viridian_forest"}  # old map file -> scene id
CREATURES = {1: "creatures/bulbasaur", 4: "creatures/charmander"}  # species -> prefab (written by hand)
DEFAULT_SPAWN = (200, 800)  # where the player started on a map without a "spawn"
SHEET = "summer_objects"
TILESET = "summer"
LINE = 118


def only(values, what):
    """The one value that all of `values` have."""
    distinct = set(values)
    if len(distinct) != 1:
        raise SystemExit(f"{what}: expected one value, got {sorted(distinct)}")
    return distinct.pop()


def number(value):
    """Whole numbers without ".0"."""
    return int(value) if value == int(value) else value


def rest(entry, *known):
    """Stops on a key that the conversion would lose."""
    unknown = set(entry) - set(known)
    if unknown:
        raise SystemExit(f"unexpected keys {sorted(unknown)} in {entry}")


def snake(name):
    """SS_Object_TreeMedium -> tree_medium, SS_Object_Rock01 -> rock_01."""
    words = re.findall(r"[A-Z][a-z]*|\d+", name.removeprefix("SS_Object_"))
    return "_".join(words).lower()


def tiles(origin):
    """A position in world pixels, in tiles. Exact: TILE_SIZE is a power of two."""
    return [number(origin["x"] / TILE_SIZE), number(origin["y"] / TILE_SIZE)]


def convert_sheet(objects):
    render = objects["components"]["Render"]
    for entry in render.values():
        rest(entry, "texture", "tile_size", "x", "y", "w", "h")
    return {
        "image": only((e["texture"] for e in render.values()), "prop image"),
        "pixelsPerTile": only((e["tile_size"] for e in render.values()), "prop tile_size"),
        "frames": {snake(name): [e["x"], e["y"], e["w"], e["h"]] for name, e in render.items()},
    }


def convert_prop(name, archetype, collision):
    rest(archetype, "render", "collision")
    if set(archetype.values()) != {name}:
        raise SystemExit(f"{name}: uses other entries than its own")
    sprite = {"sheet": SHEET, "frame": snake(name)}
    components = {"sprite": sprite}
    if "collision" in archetype:
        box = collision[name]
        rest(box, "offset_x", "offset_y", "width", "height")
        # A prop sorted by the bottom edge of its collider, also when that was 0x0.
        if box["offset_y"]:
            sprite["sortOffset"] = number(box["offset_y"])
        if box["width"] and box["height"]:
            collider = components["collider"] = {}
            if box["offset_x"] or box["offset_y"]:
                collider["offset"] = [number(box["offset_x"]), number(box["offset_y"])]
            collider["size"] = [number(box["width"]), number(box["height"])]
    return {"components": components}


def tile_number(name):
    """SS_Grass01 -> 0."""
    return int(name.removeprefix("SS_Grass")) - 1


def convert_tileset(metadata):
    if set(metadata["components"]) != {"Render"}:
        raise SystemExit("tileset.json: only Render entries are converted")
    render = metadata["components"]["Render"]
    pixels = only((e["tile_size"] for e in render.values()), "tile size")
    columns = max(e["x"] for e in render.values()) // pixels + 1
    for name, entry in render.items():
        index = tile_number(name)
        expected = {"x": index % columns * pixels, "y": index // columns * pixels, "w": pixels, "h": pixels}
        if any(entry[key] != value for key, value in expected.items()):
            raise SystemExit(f"{name} isn't cell {index} of a grid with {columns} columns")
    if sorted(map(tile_number, render)) != list(range(len(render))):
        raise SystemExit("tileset.json: the tile numbers have gaps")
    return {
        "image": only((e["texture"] for e in render.values()), "tile image"),
        "pixelsPerTile": pixels,
        "columns": columns,
        "count": len(render),
        "tiles": {},
    }


def convert_scene(old):
    rest(old, "id", "name", "width", "height", "tiles", "spawn", "map_objects", "wild_pokemon")
    width, height = old["width"], old["height"]
    cells = [tile_number(name) for name in old["tiles"]]
    if len(cells) != width * height:
        raise SystemExit(f"{old['name']}: {len(cells)} tiles for {width}x{height}")

    entities = []
    placed = Counter()

    def place(prefab, entry, components):
        interaction = entry.get("giftInteraction", entry.get("interaction"))
        if interaction:
            components["interactable"] = {"interaction": interaction}
        leaf = prefab.rpartition("/")[2]
        placed[leaf] += 1
        entity = {"id": f"{leaf}_{placed[leaf]}", "prefab": prefab, "at": tiles(entry["origin"])}
        if components:
            entity["components"] = components
        entities.append(entity)

    for entry in old.get("map_objects", []):
        rest(entry, "type", "origin", "giftInteraction", "interaction")
        place("props/" + snake(entry["type"]), entry, {})
    for entry in old.get("wild_pokemon", []):
        rest(entry, "speciesId", "level_min", "level_max", "origin", "giftInteraction", "interaction")
        place(CREATURES[entry["speciesId"]], entry, {"creature": {"level": [entry["level_min"], entry["level_max"]]}})

    spawn = old.get("spawn") or dict(zip("xy", DEFAULT_SPAWN))
    return {
        "name": old["name"],
        "size": [width, height],
        "layers": [{"name": "ground", "tileset": TILESET,
                    "tiles": [cells[row * width:(row + 1) * width] for row in range(height)]}],
        "spawns": {"default": tiles(spawn)},
        "entities": entities,
    }


def one_line(value):
    """`value` on one line, or None for a list of lists or objects, which gets a line per element."""
    if isinstance(value, dict):
        parts = {key: one_line(item) for key, item in value.items()}
        if None in parts.values():
            return None
        return "{ " + ", ".join(f"{json.dumps(k)}: {v}" for k, v in parts.items()) + " }" if parts else "{}"
    if isinstance(value, list):
        if any(isinstance(item, (dict, list)) for item in value):
            return None
        return "[" + ", ".join(map(one_line, value)) + "]"
    return json.dumps(value, ensure_ascii=False)


def pretty(value, indent=0, key=""):
    """JSON with one line per frame, component, tile row and entity."""
    flat = one_line(value)
    opened = indent == 0 or (indent == 1 and key in ("frames", "components"))
    if flat is not None and not (opened and value) and 2 * indent + len(key) + 4 + len(flat) <= LINE:
        return flat
    pad, end = "  " * (indent + 1), "  " * indent
    if isinstance(value, dict):
        lines = [f"{pad}{json.dumps(k)}: {pretty(v, indent + 1, k)}" for k, v in value.items()]
        return "{\n" + ",\n".join(lines) + f"\n{end}}}"
    return "[\n" + ",\n".join(pad + pretty(v, indent + 1) for v in value) + f"\n{end}]"


def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(pretty(value) + "\n", encoding="utf-8", newline="\n")
    print(path.as_posix())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--assets", type=Path, default=Path("assets"), help="the asset root to read")
    parser.add_argument("--out", type=Path, default=Path("assets"), help="the asset root to write")
    args = parser.parse_args()

    def read(name):
        return json.loads((args.assets / name).read_text(encoding="utf-8"))

    objects = read("metadata/objects.json")
    write(args.out / f"sheets/{SHEET}.sheet.json", convert_sheet(objects))
    write(args.out / f"tilesets/{TILESET}.tileset.json", convert_tileset(read("metadata/tileset.json")))
    for name, archetype in objects["archetypes"].items():
        write(args.out / f"prefabs/props/{snake(name)}.prefab.json",
              convert_prop(name, archetype, objects["components"]["Collision"]))
    for old_name, scene_id in SCENES.items():
        write(args.out / f"scenes/{scene_id}.scene.json", convert_scene(read(f"maps/{old_name}.json")))


if __name__ == "__main__":
    main()
