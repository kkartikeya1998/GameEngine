"""Writes scenes (docs/04_assets/FORMAT.md, section 6) from Tiled maps (section 6.1).

    python games/pokemon_rpg/scripts/import_tiled.py                                       # every maps/**/*.tmj
    python games/pokemon_rpg/scripts/import_tiled.py games/pokemon_rpg/maps/route_1.tmj    # one map
    python games/pokemon_rpg/scripts/import_tiled.py --check                               # fails if a scene differs from its map

The map maps/<id>.tmj becomes assets/scenes/<id>.scene.json. The Tiled file is the source: don't edit a generated
scene by hand, edit the map and run this again. Every problem of every map is listed, and nothing is written if there
is one (exit code 1).
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAPS = ROOT / "maps"
SCENES = ROOT / "assets" / "scenes"

SPAWN_LAYER = "spawns"
AREA_LAYER = "areas"
# What Tiled writes on an object that isn't a plain rectangle, which has no mark of its own.
OTHER_SHAPES = ("point", "ellipse", "capsule", "polygon", "polyline", "text", "gid", "template")
FLIP_FLAGS = 0xF0000000  # horizontal, vertical, diagonal and hexagonal-rotation bits of a gid
LINE_WIDTH = 120


class Problems:
    """Every problem of one map, as "<file>: <where>: <message>"."""

    def __init__(self, file: str):
        self.file = file
        self.messages = []

    def add(self, where: str, message: str):
        self.messages.append(f"{self.file}: {where}: {message}" if where else f"{self.file}: {message}")


def read_json(path: Path, problems: Problems, where: str):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        problems.add(where, f"can't read {path.name}: {error}")
        return None


def tilesets_of(tmj: Path, tilesets: list, tile_size: int, problems: Problems) -> list:
    """(first gid, gid count, scene tileset id) of each tileset, sorted by first gid."""
    ranges = []
    for i, entry in enumerate(tilesets):
        where = f"tilesets[{i}]"
        source = entry.get("source")
        if not source:
            problems.add(where, "is embedded in the map; export it to maps/tilesets/<id>.tsj and use that")
            continue
        path = (tmj.parent / source).resolve()
        tsj = read_json(path, problems, where)
        if tsj is None:
            continue
        if tsj.get("tilewidth") != tile_size or tsj.get("tileheight") != tile_size:
            problems.add(where, f"tiles are {tsj.get('tilewidth')}x{tsj.get('tileheight')} px, the map's {tile_size}")
        # "summer.tsj" is the scene tileset "summer".
        ranges.append((entry["firstgid"], tsj.get("tilecount", 0), Path(source).name.split(".")[0]))
    return sorted(ranges)


def tile_layer(layer: dict, where: str, size: tuple, ranges: list, problems: Problems):
    width, height = size
    data = layer.get("data")
    if not isinstance(data, list):
        problems.add(where, "tile data must be saved as CSV, not compressed")
        return None
    if layer.get("width") != width or layer.get("height") != height or len(data) != width * height:
        problems.add(where, f"must be {width}x{height} tiles, like the map")
        return None
    if layer.get("offsetx", 0) or layer.get("offsety", 0):
        problems.add(where, "must not be offset")

    used = set()
    tiles = []
    for y in range(height):
        row = []
        for x in range(width):
            gid = data[y * width + x]
            if gid & FLIP_FLAGS:
                problems.add(where, f"tile ({x}, {y}) is flipped or rotated; scenes can't say that")
                gid &= ~FLIP_FLAGS
            if gid == 0:
                row.append(-1)
                continue
            owner = next((r for r in reversed(ranges) if r[0] <= gid), None)
            if owner is None or gid >= owner[0] + owner[1]:
                problems.add(where, f"tile ({x}, {y}) has gid {gid}, which no tileset holds")
                row.append(-1)
                continue
            used.add(owner[2])
            row.append(gid - owner[0])
        tiles.append(row)

    if len(used) != 1:
        problems.add(where, "uses no tileset" if not used else f"uses {len(used)} tilesets ({', '.join(sorted(used))}); "
                     "a layer has one, so split it")
        return None
    return {"name": layer.get("name", ""), "tileset": used.pop(), "tiles": tiles}


def property_value(prop: dict, where: str, problems: Problems):
    """The JSON value of a Tiled custom property: numbers and booleans as they are, and a string that starts with
    "[" or "{", or is "null", parsed as JSON."""
    kind, value = prop.get("type", "string"), prop.get("value")
    if kind in ("int", "float", "bool"):
        return value
    if kind != "string":
        problems.add(where, f"is a '{kind}' property; use a string, number or bool")
        return None
    text = value.strip()
    if text.startswith(("[", "{")) or text == "null":
        try:
            return json.loads(text)
        except json.JSONDecodeError as error:
            problems.add(where, f"isn't valid JSON: {error}")
            return None
    return value


def overrides(obj: dict, where: str, problems: Problems) -> dict:
    """The "components" of an entity from its custom properties: "warp.scene" = "x" is {"warp": {"scene": "x"}}."""
    components = {}
    for prop in obj.get("properties", []):
        name = prop.get("name", "")
        here = f"{where}.properties '{name}'"
        value = property_value(prop, here, problems)
        path = name.split(".")
        if not all(path):
            problems.add(here, "needs a name like 'component' or 'component.key'")
            continue
        node = components
        for key in path[:-1]:
            child = node.setdefault(key, {})
            if not isinstance(child, dict):
                problems.add(here, f"'{key}' already has a value that isn't an object")
                break
            node = child
        else:
            if path[-1] in node:
                problems.add(here, "sets a value another property sets")
            node[path[-1]] = value
    return components


def point(obj: dict, where: str, tile_size: int, problems: Problems):
    """The object's position in tiles, if it is a plain point."""
    if obj.get("gid") or not obj.get("point") or obj.get("rotation", 0):
        problems.add(where, "must be a point object, not rotated (tiles and shapes aren't read, and rectangles only in "
                    f"the object layer '{AREA_LAYER}')")
        return None
    return [obj["x"] / tile_size, obj["y"] / tile_size]


def rectangle(obj: dict, where: str, tile_size: int, problems: Problems):
    """The object's top left corner and size in tiles, if it is a plain rectangle."""
    if any(obj.get(shape) for shape in OTHER_SHAPES) or obj.get("rotation", 0):
        problems.add(where, "must be a rectangle, not rotated (points, tiles and other shapes aren't read here)")
        return None
    return {"at": [obj["x"] / tile_size, obj["y"] / tile_size],
            "size": [obj["width"] / tile_size, obj["height"] / tile_size]}


def add_area(obj: dict, name: str, where: str, tile_size: int, areas: dict, problems: Problems):
    """Adds one rectangle to the scene's areas. What an area is for is said by who names it, so a class or a property
    on it would be lost: an error."""
    area = rectangle(obj, where, tile_size, problems)
    if not name:
        problems.add(where, "an area needs a name")
    elif name in areas:
        problems.add(where, f"area '{name}' is there twice")
    else:
        areas[name] = area
    if obj.get("type") or obj.get("class"):
        problems.add(where, "an area has no class, only a name")
    if obj.get("properties"):
        problems.add(where, "an area has no properties, only a name")


def object_layer(layer: dict, where: str, tile_size: int, spawns: dict, areas: dict, entities: list,
                 problems: Problems):
    if layer.get("offsetx", 0) or layer.get("offsety", 0):
        problems.add(where, "must not be offset")
    is_spawns = layer.get("name") == SPAWN_LAYER
    for i, obj in enumerate(layer.get("objects", [])):
        name = obj.get("name", "")
        here = f"{where}.objects[{i}]" + (f" '{name}'" if name else "")
        if layer.get("name") == AREA_LAYER:
            add_area(obj, name, here, tile_size, areas, problems)
            continue
        at = point(obj, here, tile_size, problems)
        if is_spawns:
            if not name:
                problems.add(here, "a spawn needs a name")
            elif name in spawns:
                problems.add(here, f"spawn '{name}' is there twice")
            elif at is not None:
                spawns[name] = at
            continue

        prefab = obj.get("type") or obj.get("class")  # "class" in Tiled 1.9, "type" before and after
        if not prefab:
            problems.add(here, "needs a class: the prefab it places")
            continue
        entity = {}
        if name:
            entity["id"] = name
        entity["prefab"] = prefab
        entity["at"] = at
        components = overrides(obj, here, problems)
        if components:
            entity["components"] = components
        entities.append(entity)


def convert(tmj: Path) -> tuple:
    """The scene dict of one map, and its problems."""
    problems = Problems(tmj.relative_to(ROOT).as_posix() if tmj.is_relative_to(ROOT) else str(tmj))
    data = read_json(tmj, problems, "")
    if data is None:
        return None, problems.messages

    if data.get("orientation") != "orthogonal":
        problems.add("orientation", f"must be orthogonal, not {data.get('orientation')}")
    if data.get("infinite"):
        problems.add("infinite", "an infinite map has no size; turn it off")
    tile_size = data.get("tilewidth")
    if tile_size != data.get("tileheight"):
        problems.add("tilewidth", "tiles must be square")
    size = (data.get("width"), data.get("height"))

    name = None
    for prop in data.get("properties", []):
        if prop.get("name") == "name" and prop.get("type", "string") == "string":
            name = prop.get("value")
        else:
            problems.add(f"properties '{prop.get('name')}'", "the only map property is 'name', a string")
    if not name:
        problems.add("properties", "needs a string property 'name': the scene's name for people")

    ranges = tilesets_of(tmj, data.get("tilesets", []), tile_size, problems)
    layers, spawns, areas, entities = [], {}, {}, []
    for i, layer in enumerate(data.get("layers", [])):
        where = f"layers[{i}] '{layer.get('name', '')}'"
        kind = layer.get("type")
        if kind == "tilelayer":
            scene_layer = tile_layer(layer, where, size, ranges, problems)
            if scene_layer:
                layers.append(scene_layer)
        elif kind == "objectgroup":
            object_layer(layer, where, tile_size, spawns, areas, entities, problems)
        else:
            problems.add(where, f"is a '{kind}' layer; only tile layers and object layers are read")
    if not layers:
        problems.add("layers", "needs at least one tile layer")
    if "default" not in spawns:
        problems.add("layers", f"needs a point named 'default' in the object layer '{SPAWN_LAYER}'")

    scene = {"name": name, "size": list(size), "layers": layers, "spawns": spawns}
    if areas:
        scene["areas"] = areas
    scene["entities"] = entities
    return scene, problems.messages


def dump(value, indent: int = 0) -> str:
    """JSON with each value on one line if it fits in LINE_WIDTH, else one entry per line. The top level always
    spreads."""
    def inline(v) -> str:
        if isinstance(v, dict):
            return "{ " + ", ".join(f"{json.dumps(k)}: {inline(x)}" for k, x in v.items()) + " }" if v else "{}"
        if isinstance(v, list):
            return "[" + ", ".join(inline(x) for x in v) + "]"
        return json.dumps(v, ensure_ascii=False)

    def spread(v, depth: int, prefix_len: int) -> str:
        one_line = inline(v)
        if depth > 0 and depth * 2 + prefix_len + len(one_line) + 1 <= LINE_WIDTH or not isinstance(v, (dict, list)) \
                or not v:
            return one_line
        pad, inner = "  " * depth, "  " * (depth + 1)
        if isinstance(v, dict):
            items = [f"{inner}{json.dumps(k)}: {spread(x, depth + 1, len(json.dumps(k)) + 2)}" for k, x in v.items()]
            return "{\n" + ",\n".join(items) + "\n" + pad + "}"
        items = [inner + spread(x, depth + 1, 0) for x in v]
        return "[\n" + ",\n".join(items) + "\n" + pad + "]"

    return spread(value, indent, 0) + "\n"


def scene_path(tmj: Path) -> Path:
    """maps/<id>.tmj -> assets/scenes/<id>.scene.json."""
    relative = tmj.resolve().relative_to(MAPS)
    return SCENES / relative.with_suffix("").with_suffix(".scene.json")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("maps", nargs="*", type=Path, help="maps under maps/ (default: all of them)")
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a scene differs from its map")
    args = parser.parse_args()

    maps = [m.resolve() for m in args.maps] or sorted(MAPS.rglob("*.tmj"))
    if not maps:
        print(f"no maps under {MAPS}", file=sys.stderr)
        return 1

    outputs, problems = [], []
    for tmj in maps:
        if not tmj.is_relative_to(MAPS):
            problems.append(f"{tmj}: isn't under {MAPS}")
            continue
        scene, messages = convert(tmj)
        problems += messages
        if not messages:
            outputs.append((tmj, scene_path(tmj), dump(scene)))
    if problems:
        print(f"{len(problems)} problem{'s' if len(problems) != 1 else ''}:", file=sys.stderr)
        for message in problems:
            print("  " + message, file=sys.stderr)
        return 1

    stale = []
    for tmj, out, text in outputs:
        current = out.read_text(encoding="utf-8") if out.exists() else None
        if args.check:
            if current != text:
                stale.append(out)
        elif current != text:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(text, encoding="utf-8", newline="\n")
            print(f"wrote {out.relative_to(ROOT).as_posix()}")
    if stale:
        print("these scenes differ from their Tiled maps; run games/pokemon_rpg/scripts/import_tiled.py:", file=sys.stderr)
        for out in stale:
            print("  " + out.relative_to(ROOT).as_posix(), file=sys.stderr)
        return 1
    if args.check:
        print(f"{len(outputs)} scene{'s' if len(outputs) != 1 else ''} match their maps")
    return 0


if __name__ == "__main__":
    sys.exit(main())
