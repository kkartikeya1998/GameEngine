"""Turns every Pokemon sprite folder into game content (docs/04_assets/FORMAT.md, "Adding a Pokemon").

    python games/pokemon_rpg/scripts/import_pokemon.py           # write what is missing or out of date
    python games/pokemon_rpg/scripts/import_pokemon.py --check   # change nothing; exit 1 if anything would change

A sprite folder is assets/textures/pokemon/<id>/, as downloaded from the PMD sprite collection: AnimData.xml and the
"<Name>-Anim.png", "<Name>-Shadow.png" (and "-Offsets.png") sheets. The folder name is the Pokemon's id. For each one:

- animations/<id>.anim.json is written from AnimData.xml: the clips the game plays (idle, walk, attack, sleep, hurt,
  faint, jump, from Hop, and hover, from Hover, the clip a flyer plays (docs/11_actor_state D115), when the folder has
  them) and "run", walk played twice as fast. An animation that copies another (CopyOf) plays that one's sheets; an
  Idle that does (Dragonair's is its Walk) is measured there too. PMD frames are centred on
  the body, and each clip has its own frame size, so a clip's feet (the white pixel of its <Name>-Shadow.png, first
  frame facing down) aren't where Idle's are: the clip's "offset" moves them there. It is written only when it isn't
  0 (Idle's never is). Hop draws its rise into the frames, but the game raises a jumper by its height (z) itself:
  jump's "frameOffsets" move each frame down by its rise, the lowest opaque row of the frame (facing down) against
  frame 0's, so every frame stands where frame 0 does (a frame reaching lower than frame 0 isn't moved up).
- prefabs/forms/<id>.prefab.json is written: the Pokemon's look, the components that come from its art (sprite,
  animation, collider, healthBar). The player's prefab extends one, and an evolution swaps them (D64).
  Where it stands, blocks and shows its health bar is read from the art:
    - feet: the shadow's centre (the white pixel of Idle-Shadow.png) gives sprite.sortOffset;
    - collider: the shadow of the folder's ShadowSize (green, red or blue ring; SHADOW_SIZES where the folder's is too
      small) gives collider.offset and .size, its width and depth; the height, size's third number, is from the feet to the highest pixel (below), at least MIN_HEIGHT;
    - health bar: the highest opaque pixel of any Idle frame gives healthBar.offset.
    - scale: the species' height in metres and the size of the body as it is drawn give sprite.scale (body_of, scale_of),
      which scales the picture and all of this.
  All but the scale are in pixels of the image, from the bottom centre of the first Idle frame facing down.
- prefabs/pokemon/<id>.prefab.json is written: a wild creature (creatures/wild_base) of species <id> with the same
  four components as its form.
- species/<id>.species.json is written only if there is none: a stub (type normal, height 1, every base stat 50, Tackle, baseExp
  50, growth mediumFast) that you fill in. An existing species file is never changed.

The generated files (all but the species) belong to this script: an edit to them is lost at the next run (--check reports it). To change
one placement, override its components in the map (FORMAT §6.1).
"""
import argparse
import json
import math
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image

ASSETS = Path(__file__).resolve().parent.parent / "assets"
SPRITES = ASSETS / "textures" / "pokemon"
PIXELS_PER_TILE = 64  # image px per tile, as for every shipped set: the scale the sprites are drawn at

CLIPS = {
    "Idle": "idle", "Walk": "walk", "Attack": "attack",
    "Sleep": "sleep", "Hurt": "hurt", "Faint": "faint", "Hop": "jump", "Hover": "hover",
}  # PMD animations not listed here (Rotate, Charge, ...) aren't played
NON_LOOPING = {"attack", "hurt", "faint", "jump"}
CANCEL_RISE = {"jump"}  # MovementAnimationSystem drives it by the jump's arc; z draws the height
RUN = {"copy": "walk", "speed": 2}  # MovementAnimationSystem plays "run" while sprinting

WHITE = (255, 255, 255)

# How large a Pokemon is drawn (docs/20_wild_pokemon, D208, D220): see body_of and scale_of.
BODY_AT_1M = 0.5          # tiles
BODY_POWER = 0.6          # below 1: the order of the heights stays, their differences shrink
BODY_LIMITS = (0.28, 1.5)  # tiles
MAX_SCALE = 2             # approached, never reached

STUB_HEIGHT = 1.0  # metres, of a species that is still to be filled in
MIN_HEIGHT = 18  # px of the picture as it is drawn, 0.28 tiles: a lower body would let a flyer's projectile pass over it
SHADOW_COLOURS = {0: (0, 255, 0), 1: (255, 0, 0), 2: (0, 0, 255)}  # ShadowSize: small, medium, large
SHADOW_SIZES = {"ponyta": 1}  # in place of the folder's: a horse on a bird's shadow (D222)


class Problems:
    def __init__(self):
        self.lines = []

    def add(self, where, message):
        self.lines.append(f"{where}: {message}")


def asset_reference(path: Path) -> str:
    return "assets://" + path.relative_to(ASSETS).as_posix()


def feet(folder: Path, raw_name: str, width: int, height: int, problems: Problems):
    """Where the feet of <raw_name> are, from the bottom centre of its first frame facing down (image px, +y down):
    the white pixel of <raw_name>-Shadow.png. None if there is none."""
    try:
        shadow_image = Image.open(folder / f"{raw_name}-Shadow.png").convert("RGBA")
    except OSError as error:
        problems.add(folder.name, f"can't read {raw_name}-Shadow.png: {error}")
        return None
    centre = [p for p in pixels(shadow_image, (0, 0, width, height)) if p[2] == WHITE]
    if not centre:
        problems.add(folder.name, f"{raw_name}-Shadow.png has no shadow centre (white pixel) in its first frame")
        return None
    return centre[0][0] - width / 2, centre[0][1] - height


def rise(folder: Path, raw_name: str, width: int, height: int, frames: int, problems: Problems):
    """How far each frame of <raw_name>-Anim.png (facing down) is drawn above its first: frame 0's lowest opaque row
    minus the frame's (image px, up), and 0 for a frame that reaches lower than frame 0 (Fearow's landing: its
    wings below its feet), which is no rise. None if the sheet can't be read or a frame is empty."""
    try:
        image = Image.open(folder / f"{raw_name}-Anim.png").convert("RGBA")
    except OSError as error:
        problems.add(folder.name, f"can't read {raw_name}-Anim.png: {error}")
        return None
    lowest = []
    for frame in range(frames):
        box = image.getchannel("A").crop((frame * width, 0, (frame + 1) * width, height)).getbbox()
        if box is None:
            problems.add(folder.name, f"{raw_name}-Anim.png: frame {frame} (facing down) is empty")
            return None
        lowest.append(box[3] - 1)
    return [max(0, lowest[0] - row) for row in lowest]


def frame_size(anim) -> tuple:
    return int(anim.findtext("FrameWidth")), int(anim.findtext("FrameHeight"))


def source_of(raw_name: str, anims: dict):
    """The animation whose sheets <raw_name> plays: itself, or the one its CopyOf leads to. None if that is missing."""
    seen = set()
    while raw_name in anims and raw_name not in seen:
        copied = anims[raw_name].findtext("CopyOf")
        if not copied:
            return raw_name
        seen.add(raw_name)
        raw_name = copied
    return None


def clips_of(folder: Path, anims: dict, problems: Problems) -> dict:
    """The set's clips by name, in CLIPS order, then run."""
    idle = source_of("Idle", anims)
    idle_feet = feet(folder, idle, *frame_size(anims[idle]), problems)
    clips = {}
    for raw_name, clip_name in CLIPS.items():
        if raw_name not in anims:
            continue
        source = source_of(raw_name, anims)
        if source is None:
            problems.add(folder.name, f"{raw_name} copies an animation that isn't there: left out")
            continue
        if source != raw_name and source in CLIPS:
            clips[clip_name] = {"copy": CLIPS[source]}
            continue

        # Its own sheets, or those of one that isn't a clip itself (Zubat's Hover is its Shoot).
        anim = anims[source]
        width, height = frame_size(anim)
        clip = {
            "image": asset_reference(folder / f"{source}-Anim.png"),
            "frame": [width, height],
            "layout": "rows8",
            "durations": [int(d.text) for d in anim.findall("Durations/Duration")],
        }
        if clip_name in NON_LOOPING:
            clip["loop"] = False
        clip_feet = feet(folder, source, width, height, problems)
        if idle_feet and clip_feet:
            # Drawn at the position plus the offset, the clip's feet land on Idle's.
            offset = [number(idle_feet[0] - clip_feet[0]), number(idle_feet[1] - clip_feet[1])]
            if offset != [0, 0]:
                clip["offset"] = offset
        if clip_name in CANCEL_RISE:
            rises = rise(folder, source, width, height, len(clip["durations"]), problems)
            if rises is not None:
                clip["frameOffsets"] = [[0, r] for r in rises]
        clips[clip_name] = clip
    if "walk" in clips:
        clips["run"] = dict(RUN)
    return clips


def pixels(image: Image.Image, box) -> list:
    """(x, y, rgb) of every opaque pixel of `box` of `image`, x and y in the box."""
    frame = image.crop(box)
    width, height = frame.size
    data = frame.load()
    out = []
    for y in range(height):
        for x in range(width):
            r, g, b, a = data[x, y]
            if a > 0:
                out.append((x, y, (r, g, b)))
    return out


def bounds(points):
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return min(xs), min(ys), max(xs), max(ys)


def placement(folder: Path, idle: str, size: tuple, shadow_size: int, scale: float, problems: Problems):
    """scale, sortOffset, collider (offset, size) and healthBar offset from the art of <idle>, the animation that Idle plays
    (Idle, or the one it copies), whose frames are `size`; or None."""
    width, height = size
    try:
        shadow_image = Image.open(folder / f"{idle}-Shadow.png").convert("RGBA")
        anim_image = Image.open(folder / f"{idle}-Anim.png").convert("RGBA")
    except OSError as error:
        problems.add(folder.name, f"can't read the {idle} sheets: {error}")
        return None

    shadow = pixels(shadow_image, (0, 0, width, height))  # the first frame, facing down
    centre = [p for p in shadow if p[2] == WHITE]
    colour = SHADOW_COLOURS.get(shadow_size, SHADOW_COLOURS[1])
    ring = [p for p in shadow if p[2] == colour]
    if not centre or not ring:
        problems.add(folder.name, f"{idle}-Shadow.png has no shadow centre or no shadow of its ShadowSize")
        return None

    # The highest opaque pixel of every Idle frame, in every direction: the bar clears the tallest pose.
    columns, rows = anim_image.width // width, anim_image.height // height
    top = height
    for row in range(rows):
        for column in range(columns):
            opaque = pixels(anim_image, (column * width, row * height, (column + 1) * width, (row + 1) * height))
            if opaque:
                top = min(top, bounds(opaque)[1])
    if top == height:
        problems.add(folder.name, f"{idle}-Anim.png is empty")
        return None

    cy = centre[0][1]
    x0, y0, x1, y1 = bounds(ring)
    feet_up = height - (cy + 1)  # the feet above the frame's bottom
    size = [x1 - x0 + 1, y1 - y0 + 1, max(height - top - feet_up, math.ceil(MIN_HEIGHT / scale))]
    # The position is the frame's bottom centre; resolve puts a box at x - w/2 + offsetX, y - h + offsetY.
    offset = [x0 + size[0] / 2 - width / 2, y1 + 1 - height]
    sort_offset = cy + 1 - height
    return {
        "scale": scale,
        "sortOffset": number(sort_offset),
        "collider": {"offset": [number(v) for v in offset], "size": size},
        "healthBar": height - top,
    }


def drawn_body(folder: Path, idle: str, size: tuple) -> float:
    """How large the art of <idle> is, in tiles: the square root of width times height of what is opaque in the first
    frame, averaged over the directions."""
    width, height = size
    opaque = Image.open(folder / f"{idle}-Anim.png").convert("RGBA").getchannel("A")
    sizes = []
    for row in range(opaque.height // height):
        box = opaque.crop((0, row * height, width, (row + 1) * height)).getbbox()
        if box:
            sizes.append(math.sqrt((box[2] - box[0]) * (box[3] - box[1])))
    return sum(sizes) / len(sizes) / PIXELS_PER_TILE


def body_of(metres: float) -> float:
    """How large a Pokemon of this height should be, in tiles."""
    low, high = BODY_LIMITS
    return min(max(BODY_AT_1M * metres ** BODY_POWER, low), high)


def scale_of(metres: float, drawn: float) -> float:
    """sprite.scale: what makes the drawn body as large as it should be. Above 1 it bends towards MAX_SCALE, so that
    art that is small for its height (Dragonair's) isn't blown up."""
    wanted = body_of(metres) / drawn
    if wanted > 1:
        room = MAX_SCALE - 1
        wanted = 1 + room * math.tanh((wanted - 1) / room)
    return round(wanted, 2)


def height_of(pokemon_id: str, problems: Problems):
    """The species' height in metres; the stub's if it has no file yet. None if the file has none."""
    path = ASSETS / "species" / f"{pokemon_id}.species.json"
    if not path.exists():
        return STUB_HEIGHT
    try:
        metres = json.loads(path.read_text(encoding="utf-8")).get("height")
    except (OSError, ValueError) as error:
        problems.add(pokemon_id, f"can't read its species file: {error}")
        return None
    if not isinstance(metres, (int, float)) or metres <= 0:
        problems.add(pokemon_id, 'its species file needs a "height" in metres, > 0')
        return None
    return metres


def number(value):
    return int(value) if float(value).is_integer() else value


def format_set(clips: dict) -> str:
    lines = ",\n".join(f"    {json.dumps(name)}: {json.dumps(clip)}" for name, clip in clips.items())
    return f'{{\n  "pixelsPerTile": {PIXELS_PER_TILE},\n  "clips": {{\n{lines}\n  }}\n}}\n'


def look_lines(pokemon_id: str, place: dict) -> list:
    """The components of a Pokemon's form: those that come from its art."""
    collider = place["collider"]
    return [
        f'    "sprite": {{ "scale": {json.dumps(number(place["scale"]))}, "sortOffset": {json.dumps(place["sortOffset"])} }}',
        f'    "animation": {{ "set": {json.dumps(pokemon_id)}, "initial": "idle" }}',
        f'    "collider": {{ "offset": {json.dumps(collider["offset"])}, "size": {json.dumps(collider["size"])} }}',
        f'    "healthBar": {{ "offset": {json.dumps(place["healthBar"])} }}',
    ]


def format_prefab(extends, lines: list) -> str:
    head = f'  "extends": {json.dumps(extends)},\n' if extends else ""
    return "{\n" + head + '  "components": {\n' + ",\n".join(lines) + "\n  }\n}\n"


def format_form(pokemon_id: str, place: dict) -> str:
    return format_prefab(None, look_lines(pokemon_id, place))


def format_pokemon(pokemon_id: str, place: dict) -> str:
    lines = look_lines(pokemon_id, place)
    lines.insert(3, f'    "creature": {{ "species": {json.dumps(pokemon_id)} }}')
    return format_prefab("creatures/wild_base", lines)


def format_species_stub(pokemon_id: str) -> str:
    name = pokemon_id.replace("_", " ").title()
    return (
        "{\n"
        f'  "name": {json.dumps(name)},\n'
        '  "types": ["normal"],\n'
        f'  "height": {json.dumps(STUB_HEIGHT)},\n'
        '  "base": { "hp": 50, "attack": 50, "defense": 50, "spAttack": 50, "spDefense": 50, "speed": 50 },\n'
        '  "moves": ["tackle"],\n'
        '  "baseExp": 50,\n'
        '  "growth": "mediumFast"\n'
        "}\n"
    )


def outputs(folder: Path, problems: Problems) -> list:
    """(path, text, only_if_missing) of every file `folder` makes."""
    pokemon_id = folder.name
    try:
        root = ET.parse(folder / "AnimData.xml").getroot()
    except (OSError, ET.ParseError) as error:
        problems.add(pokemon_id, f"can't read AnimData.xml: {error}")
        return []
    anims = {anim.findtext("Name"): anim for anim in root.iter("Anim")}
    for needed in ("Idle", "Walk"):
        if needed not in anims:
            problems.add(pokemon_id, f"AnimData.xml has no {needed} animation (movement plays it)")
            return []
    idle = source_of("Idle", anims)
    if idle is None:
        problems.add(pokemon_id, "Idle copies an animation that isn't there")
        return []
    try:
        shadow_size = int(root.findtext("ShadowSize", "1"))
    except ValueError:
        shadow_size = 1
    shadow_size = SHADOW_SIZES.get(pokemon_id, shadow_size)
    metres = height_of(pokemon_id, problems)
    if metres is None:
        return []
    size = frame_size(anims[idle])
    try:
        scale = scale_of(metres, drawn_body(folder, idle, size))
    except (OSError, ZeroDivisionError) as error:
        problems.add(pokemon_id, f"can't measure {idle}-Anim.png: {error}")
        return []
    place = placement(folder, idle, size, shadow_size, scale, problems)
    if place is None:
        return []
    return [
        (ASSETS / "animations" / f"{pokemon_id}.anim.json", format_set(clips_of(folder, anims, problems)), False),
        (ASSETS / "prefabs" / "forms" / f"{pokemon_id}.prefab.json", format_form(pokemon_id, place), False),
        (ASSETS / "prefabs" / "pokemon" / f"{pokemon_id}.prefab.json", format_pokemon(pokemon_id, place), False),
        (ASSETS / "species" / f"{pokemon_id}.species.json", format_species_stub(pokemon_id), True),
    ]


def main() -> int:
    parser = argparse.ArgumentParser(description="Turns every Pokemon sprite folder into game content.")
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if anything would change")
    args = parser.parse_args()

    problems = Problems()
    folders = sorted(p.parent for p in SPRITES.glob("*/AnimData.xml"))
    stale = []
    for folder in folders:
        for path, text, only_if_missing in outputs(folder, problems):
            shown = path.relative_to(ASSETS).as_posix()
            if path.exists():
                if only_if_missing or path.read_text(encoding="utf-8") == text:
                    continue
                stale.append(f"{shown} is out of date")
            else:
                stale.append(f"{shown} is missing" + (" (a species stub: fill it in)" if only_if_missing else ""))
            if not args.check:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8", newline="\n")
                print(f"wrote {shown}" + ("  <- a stub: set its name, types, height, base stats, baseExp and growth, then run this again" if only_if_missing else ""))

    ids = {folder.name for folder in folders}
    for kind in ("pokemon", "forms"):
        for prefab in sorted((ASSETS / "prefabs" / kind).glob("*.prefab.json")):
            pokemon_id = prefab.name.removesuffix(".prefab.json")
            if pokemon_id not in ids:
                problems.add(pokemon_id, f"prefabs/{kind}/{prefab.name} has no sprite folder textures/pokemon/{pokemon_id}/: "
                                         f"delete it, prefabs/forms|pokemon/{pokemon_id} and animations/{pokemon_id}.anim.json, "
                                         f"or restore the folder")

    for line in problems.lines:
        print(line, file=sys.stderr)
    if args.check:
        for line in stale:
            print(line)
        print(f"{len(folders)} Pokemon" + (" match their sprite folders" if not stale else f": {len(stale)} file(s) out of date"))
        return 1 if stale or problems.lines else 0
    if not stale:
        print(f"{len(folders)} Pokemon, nothing to change")
    return 1 if problems.lines else 0


if __name__ == "__main__":
    sys.exit(main())
