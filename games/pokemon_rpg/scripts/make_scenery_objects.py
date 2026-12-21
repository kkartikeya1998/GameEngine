"""Draws the later objects of the biomes (docs/19_sceneries SN11) and puts them into the assets: into the lower part of
textures/tiles/<Biome>_Objects.png, into sheets/<biome>_objects.sheet.json, and one prefab each in props/<biome>/.

    python games/pokemon_rpg/scripts/make_scenery_objects.py                       # every biome
    python games/pokemon_rpg/scripts/make_scenery_objects.py cave
    python games/pokemon_rpg/scripts/make_scenery_objects.py --boards <folder>     # only pictures to judge them by

The objects are in scenery_objects/<biome>.py. What the image and the sheet had before stays as it is; what this script
made is made again, so change an object, its collider too, over there. A board shows the objects of a biome on its
ground, enlarged, beside the player and some of the first objects (brown labels).
"""
import argparse
import importlib
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ASSETS = Path(__file__).resolve().parent.parent / "assets"
BIOMES = ("countryside", "swamp", "frozen", "cave", "volcano")
KINDS = ("stones", "houses", "logs", "flora")
GAP = 4     # px between two frames
OLD = {
    "countryside": {"stones": ["rock_large"], "houses": ["house_small"], "logs": ["log_seat"], "flora": ["tree_round", "bushes_medium"]},
    "swamp": {"stones": ["rock_mossy_large"], "houses": ["hut_mossy", "hut_stilts"], "logs": ["log_floating"],
              "flora": ["tree_swamp_small", "mushroom_large"]},
    "frozen": {"stones": ["ice_crystal_large", "ice_crystal_small"], "houses": ["cabin_winter"], "logs": ["log_snow"],
               "flora": ["pine_snow_small", "bush_frost"]},
    "cave": {"stones": ["crystal_purple", "crystal_turquoise", "stalagmite_large"], "houses": ["minecart"], "logs": ["crate"],
             "flora": ["mushroom_glow", "mushrooms_small", "cave_plant"]},
    "volcano": {"stones": ["crystal_lava_large", "obsidian_large", "rock_spire"], "houses": ["ruin_wall"], "logs": ["stump_burnt"],
                "flora": ["tree_dead_small", "bush_scorched_small"]},
}


def old(biome, name):
    sheet = json.loads((ASSETS / "sheets" / f"{biome}_objects.sheet.json").read_text(encoding="utf-8"))
    x, y, w, h = sheet["frames"][name]
    return Image.open(ASSETS / sheet["image"].removeprefix("assets://")).convert("RGBA").crop((x, y, x + w, y + h))


def player():
    data = json.loads((ASSETS / "animations" / "squirtle.anim.json").read_text(encoding="utf-8"))
    clip = data["clips"]["idle"]
    w, h = clip["frame"]
    picture = Image.open(ASSETS / clip["image"].removeprefix("assets://")).convert("RGBA").crop((0, 0, w, h))
    size = 40 / data["pixelsPerTile"]
    return picture.resize((round(w * size), round(h * size)), Image.NEAREST)


def ground(biome, width, height):
    """The biome's plain ground: its first tile, over and over."""
    tiles = Image.open(ASSETS / "textures" / "tiles" / f"{biome.capitalize()}_Tiles.png").convert("RGBA").crop((0, 0, 40, 40))
    out = Image.new("RGBA", (width, height))
    for y in range(0, height, 40):
        for x in range(0, width, 40):
            out.paste(tiles, (x, y))
    return out


def board(biome, pictures, scale=4, width=400):
    """Rows by kind; what was there before comes first, with a brown label."""
    font = ImageFont.load_default(11)
    placed, titles, y = [], [], 4
    for kind in KINDS:
        things = [(name, old(biome, name), True) for name in OLD[biome][kind]]
        things += [(name, picture, False) for name, (k, picture) in pictures.items() if k == kind]
        if kind == "houses":
            things.insert(0, ("player", player(), True))
        titles.append((kind, y))
        y += 8
        rows, x = [[]], 6
        for name, picture, was in things:
            wide = max(picture.width, len(name) * 6 // scale + 4)
            if rows[-1] and x + wide > width:
                rows.append([])
                x = 6
            rows[-1].append((name, picture, x, wide, was))
            x += wide + 6
        for row in rows:
            y += max(picture.height for _, picture, *_ in row)
            placed += [(name, picture, x, y - picture.height, wide, was) for name, picture, x, wide, was in row]
            y += 9
    out = ground(biome, width, y + 2)
    for _, picture, x, top, wide, _ in placed:
        out.alpha_composite(picture, (x + (wide - picture.width) // 2, top))
    out = out.resize((out.width * scale, out.height * scale), Image.NEAREST)
    pen = ImageDraw.Draw(out)
    for name, picture, x, top, wide, was in placed:
        size, low = pen.textlength(name, font=font), (top + picture.height + 1) * scale
        left = (x + wide / 2) * scale - size / 2
        pen.rectangle((left - 3, low, left + size + 3, low + 15), fill=(130, 84, 30) if was else (40, 40, 52))
        pen.text((left, low + 1), name, fill="white", font=font)
    for kind, top in titles:
        pen.rectangle((0, top * scale - 8, out.width, top * scale + 10), fill=(40, 40, 52))
        pen.text((10, top * scale - 6), f"{biome}: {kind}", fill="white", font=font)
    return out


def packed(pictures, width, top):
    """Rows of frames below `top`, the tallest first. Returns name -> (x, y, w, h) and the height it takes."""
    places, x, y, tall = {}, GAP, top, 0
    for name, picture in sorted(pictures.items(), key=lambda item: -item[1].height):
        if x + picture.width + GAP > width:
            x, y, tall = GAP, y + tall + GAP, 0
        places[name] = (x, y, picture.width, picture.height)
        x, tall = x + picture.width + GAP, max(tall, picture.height)
    return places, y + tall + GAP


def prefab_text(biome, name, art, below):
    """Its foot is the line that sorts it and the lower edge of what blocks."""
    sprite = {"sheet": f"{biome}_objects", "frame": name}
    if art.flat:
        sprite["layer"] = "terrain"
    elif below:
        sprite["sortOffset"] = -below
    lines = [f'    "sprite": {spaced(sprite)}']
    if art.box:
        collider = {"offset": [0, -below]} if below else {}
        lines.append(f'    "collider": {spaced({**collider, "size": list(art.box)})}')
    return "{\n  \"components\": {\n" + ",\n".join(lines) + "\n  }\n}\n"


def spaced(value):
    return "{ " + json.dumps(value)[1:-1] + " }"


def write(biome, arts, pictures):
    sheet_file = ASSETS / "sheets" / f"{biome}_objects.sheet.json"
    sheet = json.loads(sheet_file.read_text(encoding="utf-8"))
    first = {name: frame for name, frame in sheet["frames"].items() if name not in arts}
    top = max(y + h for _, y, _, h in first.values()) + GAP
    image_file = ASSETS / sheet["image"].removeprefix("assets://")
    before = Image.open(image_file).convert("RGBA")
    places, height = packed({name: picture for name, (picture, _) in pictures.items()}, before.width, top)
    image = Image.new("RGBA", (before.width, height))
    image.paste(before.crop((0, 0, before.width, top)), (0, 0))
    for name, (x, y, _, _) in places.items():
        image.paste(pictures[name][0], (x, y))
    image.save(image_file)
    frames = {**first, **{name: list(places[name]) for name in arts}}
    rows = ",\n".join(f"    {json.dumps(name)}: {json.dumps(frame)}" for name, frame in frames.items())
    sheet_file.write_text(f'{{\n  "image": {json.dumps(sheet["image"])},\n  "pixelsPerTile": {sheet["pixelsPerTile"]},\n'
                          f'  "frames": {{\n{rows}\n  }}\n}}\n', encoding="utf-8", newline="\n")
    for name, art in arts.items():
        (ASSETS / "prefabs" / "props" / biome / f"{name}.prefab.json").write_text(
            prefab_text(biome, name, art, pictures[name][1]), encoding="utf-8", newline="\n")
    print(f"{biome}: {len(arts)} objects, the image is {image.width} x {image.height}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("biomes", nargs="*", default=BIOMES)
    parser.add_argument("--boards", type=Path, help="write only the boards, into this folder")
    args = parser.parse_args()
    for biome in args.biomes:
        items = importlib.import_module(f"scenery_objects.{biome}").ITEMS
        arts = {name: make() for name, (_, make) in items.items()}
        open_ways = [name for name, (kind, _) in items.items() if kind != "flora" and not arts[name].box and not arts[name].flat]
        if open_ways:
            sys.exit(f"{biome}: one could walk through {', '.join(open_ways)}: say what blocks (Art.blocks)")
        pictures = {name: art.picture() for name, art in arts.items()}
        if args.boards:
            args.boards.mkdir(parents=True, exist_ok=True)
            board(biome, {name: (kind, pictures[name][0]) for name, (kind, _) in items.items()}).save(args.boards / f"{biome}.png")
        else:
            write(biome, arts, pictures)
    return 0


if __name__ == "__main__":
    sys.exit(main())
