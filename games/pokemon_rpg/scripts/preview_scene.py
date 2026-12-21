"""Draws a scene to a picture, as the game would, and checks that the player can get everywhere (docs/19_sceneries).

    python games/pokemon_rpg/scripts/preview_scene.py swamp/route_1 --out preview.png
    python games/pokemon_rpg/scripts/preview_scene.py swamp/route_1 --out preview.png --boxes      # and what blocks
    python games/pokemon_rpg/scripts/preview_scene.py --check                                      # no picture, all scenes

It reads the scene file, not the Tiled map, so it shows any scene. The rules it copies from the game: tiles, then
sprites by layer and depth (y + sortOffset), each bottom centred; a wall or water tile blocks as a whole, a solid
collider by its box. The check walks a box in steps of 1/8 tile from the default spawn, once the player's and once that of
the widest Pokemon there is, as the player may become one. It reports every spawn, warp, item and wild Pokemon that box
can't reach (a flyer is left out), Pokemon that start in something, and items and Pokemon that are hidden. It doesn't jump.
"""
import argparse
import functools
import json
import math
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw

ASSETS = Path(__file__).resolve().parent.parent / "assets"
TILE = 128          # world px per tile, GameConfig::tileSize
VIEW = (8, 4.5)     # tiles the camera shows
STEP = 8            # positions per tile in the check
WORKERS = 4         # scenes checked at once
# Said, but no failure: the old map stays as it is, and the game moves who doesn't fit where it arrives (FreeSpot).
KNOWN = {"route_1: spawn 'from_viridian_forest' is inside something (as a dragonair)"}
LAYERS = ("background", "terrain", "groundDecoration", "characters", "projectiles", "foregroundEffects")


@functools.cache
def read(path: Path) -> dict:
    """A JSON file, read once: don't change what it returns."""
    return json.loads(path.read_text(encoding="utf-8"))


def merged(base, over):
    """`over` on `base`, as a prefab's overrides: objects key by key, null removes."""
    if not isinstance(base, dict) or not isinstance(over, dict):
        return over
    out = dict(base)
    for key, value in over.items():
        if value is None:
            out.pop(key, None)
        else:
            out[key] = merged(out[key], value) if key in out else value
    return out


@functools.cache
def prefab(prefab_id: str) -> dict:
    data = read(ASSETS / "prefabs" / f"{prefab_id}.prefab.json")
    components = data["components"]
    return merged(prefab(data["extends"]), components) if "extends" in data else components


def body(prefab_id: str) -> tuple:
    """The collider of a player or Pokemon in tiles: offset and size."""
    components = prefab(prefab_id)
    clips = read(ASSETS / "animations" / f"{components['animation']['set']}.anim.json")
    scale = components["sprite"].get("scale", 1) / clips["pixelsPerTile"]
    collider = components["collider"]
    return tuple(v * scale for v in (*collider["offset"][:2], *collider["size"][:2]))


@functools.cache
def walkers() -> dict:
    """Who the check walks as: name -> body. The player, and the widest Pokemon."""
    forms = {path.name.removesuffix(".prefab.json"): body(f"forms/{path.name.removesuffix('.prefab.json')}")
             for path in sorted((ASSETS / "prefabs" / "forms").glob("*.prefab.json"))}
    widest = max(forms, key=lambda name: forms[name][2])
    return {"the player": body("characters/player"), f"a {widest}": forms[widest]}


def overlap(a: tuple, b: tuple) -> bool:
    return a[0] < b[2] and a[2] > b[0] and a[1] < b[3] and a[3] > b[1]


def grown(box: tuple, by: float) -> tuple:
    return (box[0] - by, box[1] - by, box[2] + by, box[3] + by)


class Art:
    def __init__(self):
        self.images = {}

    def image(self, reference: str) -> Image.Image:
        if reference not in self.images:
            self.images[reference] = Image.open(ASSETS / reference.removeprefix("assets://")).convert("RGBA")
        return self.images[reference]

    @staticmethod
    def scaled(picture: Image.Image, scale: float) -> Image.Image:
        return picture.resize((round(picture.width * scale), round(picture.height * scale)), Image.NEAREST)

    def of(self, components: dict):
        """The picture of an entity, its px per tile and its offset, or None."""
        sprite = components.get("sprite", {})
        if "animation" in components:
            data = read(ASSETS / "animations" / f"{components['animation']['set']}.anim.json")
            clip = data["clips"][components["animation"]["initial"]]
            w, h = clip["frame"]
            picture = self.image(clip["image"])
            first = clip["strips"]["down"] if "strips" in clip else 0
            columns = clip.get("columns", 1)
            x, y = (first % columns * w, first // columns * h) if first else (0, 0)
            return picture.crop((x, y, x + w, y + h)), data["pixelsPerTile"], clip.get("offset", [0, 0])
        if "frame" in sprite:
            sheet = read(ASSETS / "sheets" / f"{sprite['sheet']}.sheet.json")
            x, y, w, h = sheet["frames"][sprite["frame"]]
            return self.image(sheet["image"]).crop((x, y, x + w, y + h)), sheet["pixelsPerTile"], [0, 0]
        return None


class Preview:
    def __init__(self, scene_id: str):
        self.id = scene_id
        self.scene = read(ASSETS / "scenes" / f"{scene_id}.scene.json")
        self.width, self.height = self.scene["size"]
        self.art = Art()
        self.tilesets = {layer["tileset"]: read(ASSETS / "tilesets" / f"{layer['tileset']}.tileset.json")
                         for layer in self.scene["layers"]}
        self.entities = [(e, merged(prefab(e["prefab"]), e.get("components", {}))) for e in self.scene["entities"]]

    # ---- what blocks ----

    def box(self, entity: dict, components: dict):
        """The collider as (left, top, right, bottom) in tiles, or None."""
        collider = components.get("collider")
        if not collider:
            return None
        scale = 1.0
        if collider.get("unit", "pixels") == "pixels":
            art = self.art.of(components)
            scale = components.get("sprite", {}).get("scale", 1) / art[1]
        width, depth = (v * scale for v in collider["size"][:2])
        dx, dy = (v * scale for v in collider.get("offset", [0, 0])[:2])
        x, y = entity["at"][0] + dx, entity["at"][1] + dy
        return (x - width / 2, y - depth, x + width / 2, y)

    def blocked_tiles(self) -> set:
        blocked = set()
        for layer in self.scene["layers"]:
            solid = {int(i) for i, t in self.tilesets[layer["tileset"]]["tiles"].items() if t["terrain"] != "ground"}
            blocked |= {(x, y) for y, row in enumerate(layer["tiles"]) for x, t in enumerate(row) if t in solid}
        return blocked

    def solids(self) -> list:
        """What stands still and blocks."""
        return [self.box(e, c) for e, c in self.entities
                if "collider" in c and c["collider"].get("solid", True) and "wander" not in c]

    def misplaced(self) -> list:
        """Wild Pokemon that start inside something. A flyer may start over water, but over nothing else."""
        tiles = {(x, y, x + 1, y + 1) for x, y in self.blocked_tiles()}
        solids, wilds, found = self.solids(), [], []
        for entity, components in self.entities:
            if "wander" not in components:
                continue
            box, name = self.box(entity, components), entity.get("id", entity["prefab"])
            flies = components.get("locomotion", {}).get("mode") == "flying"
            if any(overlap(box, s) for s in solids) or not flies and any(overlap(box, t) for t in tiles):
                found.append(f"'{name}' starts inside something")
            found += [f"'{name}' starts inside '{other}'" for other, taken in wilds if overlap(box, taken)]
            wilds.append((name, box))
        return found

    def unreachable(self, body: tuple) -> list:
        """What someone with this body can't reach from the default spawn, and spawns inside something."""
        dx, dy, w, h = body
        blocking = self.solids() + [(x, y, x + 1, y + 1) for x, y in self.blocked_tiles()]

        def touching(box):
            """The positions, in steps, from which the body overlaps the box."""
            left, right = (box[0] - w / 2 - dx) * STEP, (box[2] + w / 2 - dx) * STEP
            top, bottom = (box[1] - dy) * STEP, (box[3] - dy + h) * STEP
            return ((x, y) for x in range(math.floor(left + 1e-6) + 1, math.ceil(right - 1e-6))
                    for y in range(math.floor(top + 1e-6) + 1, math.ceil(bottom - 1e-6)))

        def free(x, y):
            at = (x + dx - w / 2, y + dy - h, x + dx + w / 2, y + dy)
            return at[0] >= 0 and at[1] >= 0 and at[2] <= self.width and at[3] <= self.height and \
                not any(overlap(at, box) for box in blocking)

        found = [f"spawn '{name}' is inside something" for name, at in self.scene["spawns"].items() if not free(*at)]
        columns = range(math.ceil((w / 2 - dx) * STEP), math.floor((self.width - w / 2 - dx) * STEP) + 1)
        rows = range(math.ceil((h - dy) * STEP), math.floor((self.height - dy) * STEP) + 1)
        blocked = {at for box in blocking for at in touching(box)}
        start = tuple(round(v * STEP) for v in self.scene["spawns"]["default"])
        seen, todo = {start}, [start]
        while todo:
            cx, cy = todo.pop()
            for to in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                if to not in seen and to not in blocked and to[0] in columns and to[1] in rows:
                    seen.add(to)
                    todo.append(to)

        for name, (x, y) in self.scene["spawns"].items():
            if not any((cx / STEP - x) ** 2 + (cy / STEP - y) ** 2 <= 0.25 ** 2 for cx, cy in seen):
                found.append(f"spawn '{name}' can't be reached")
        for entity, components in self.entities:
            if components.get("locomotion", {}).get("mode") == "flying":
                continue
            # The box counts, as in the game: one walks into a warp and over an item, and beside what one speaks to.
            if "warp" in components or "worldItem" in components:
                near = 0
            elif "creature" in components or "interactable" in components:
                near = 1 / STEP
            else:
                continue
            if not any(at in seen for at in touching(grown(self.box(entity, components), near))):
                kind = "warp " if "warp" in components else ""
                found.append(f"{kind}'{entity.get('id', entity['prefab'])}' can't be reached")
        return found

    def problems(self) -> list:
        """Everything the check finds. What two walkers have in common is said once."""
        by_walker = {who: self.unreachable(body) for who, body in walkers().items()}
        said = {}
        for who, found in by_walker.items():
            for problem in found:
                said.setdefault(problem, []).append(who)
        return self.misplaced() + self.hidden() + [f"{problem} (as {' and as '.join(who)})" for problem, who in said.items()]

    def hidden(self) -> list:
        """Items, Pokemon and signposts of which less than half shows from behind what is drawn in front of them."""
        sprites, found = self.sprites(TILE // 2), []
        for i, (_, _, _, picture, left, top, (entity, components)) in enumerate(sprites):
            if not components.keys() & {"worldItem", "creature", "interactable"}:
                continue
            seen = picture.getchannel("A").point(lambda a: 255 if a > 127 else 0)
            total = seen.histogram()[255]
            for _, _, _, other, x, y, _ in sprites[i + 1:]:
                if x < left + picture.width and x + other.width > left and y < top + picture.height and y + other.height > top:
                    seen.paste(0, (x - left, y - top), other.getchannel("A").point(lambda a: 255 if a > 127 else 0))
            if seen.histogram()[255] < total / 2:
                found.append(f"'{entity.get('id', entity['prefab'])}' is hidden behind something")
        return found

    # ---- the picture ----

    def sprites(self, tile: int, more: list = ()) -> list:
        """What is drawn, from the back to the front: layer, depth, order, picture, left, top, its entity."""
        sprites = []
        for entity, components in self.entities + list(more):
            art = self.art.of(components)
            if not art:
                continue
            sprite, (picture, per_tile, offset) = components.get("sprite", {}), art
            scale = tile / per_tile * sprite.get("scale", 1)
            x, y = entity["at"][0] * tile, entity["at"][1] * tile
            picture = self.art.scaled(picture, scale)
            sprites.append((LAYERS.index(sprite.get("layer", "characters")), y + sprite.get("sortOffset", 0) * scale,
                            len(sprites), picture, round(x + offset[0] * scale - picture.width / 2),
                            round(y + offset[1] * scale - picture.height), (entity, components)))
        return sorted(sprites, key=lambda s: s[:3])

    def draw(self, boxes: bool, view: bool) -> Image.Image:
        out = Image.new("RGBA", (self.width * TILE, self.height * TILE), (0, 0, 0, 255))
        for layer in self.scene["layers"]:
            tileset = self.tilesets[layer["tileset"]]
            size, columns, image = tileset["pixelsPerTile"], tileset["columns"], self.art.image(tileset["image"])
            cache = {}
            for y, row in enumerate(layer["tiles"]):
                for x, t in enumerate(row):
                    if t < 0:
                        continue
                    if t not in cache:
                        left, top = t % columns * size, t // columns * size
                        cache[t] = image.crop((left, top, left + size, top + size)).resize((TILE, TILE), Image.NEAREST)
                    out.alpha_composite(cache[t], (x * TILE, y * TILE))

        player = {"at": self.scene["spawns"]["default"]}
        for _, _, _, picture, left, top, _ in self.sprites(TILE, [(player, prefab("characters/player"))]):
            cut = (max(-left, 0), max(-top, 0))
            if cut[0] < picture.width and cut[1] < picture.height:
                out.alpha_composite(picture.crop((*cut, picture.width, picture.height)), (left + cut[0], top + cut[1]))

        over = Image.new("RGBA", out.size, (0, 0, 0, 0))
        pen = ImageDraw.Draw(over)
        if boxes:
            for x, y in self.blocked_tiles():
                pen.rectangle((x * TILE, y * TILE, (x + 1) * TILE, (y + 1) * TILE), fill=(0, 80, 255, 90))
            for entity, components in self.entities:
                box = self.box(entity, components)
                if box:
                    solid = components["collider"].get("solid", True)
                    pen.rectangle([v * TILE for v in box], fill=(255, 0, 0, 110) if solid else (255, 255, 0, 110))
        if view:
            x, y = (min(max(at - v / 2, 0), size - v) for at, v, size in
                    zip(self.scene["spawns"]["default"], VIEW, (self.width, self.height)))
            pen.rectangle((x * TILE, y * TILE, (x + VIEW[0]) * TILE, (y + VIEW[1]) * TILE), outline=(255, 255, 255, 220),
                          width=6)
        out.alpha_composite(over)
        return out


def check(scene_id: str) -> tuple:
    """How many entities a scene has, and its problems. Runs in a process of its own."""
    preview = Preview(scene_id)
    return len(preview.entities), preview.problems()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("scenes", nargs="*", help="scene ids (default: all of them)")
    parser.add_argument("--out", type=Path, help="the picture to write; with several scenes a folder")
    parser.add_argument("--scale", type=float, default=0.5, help="1 is the size on the screen (default 0.5)")
    parser.add_argument("--boxes", action="store_true", help="show what blocks (red, blue tiles) and triggers (yellow)")
    parser.add_argument("--view", action="store_true", help="outline what the camera shows at the default spawn")
    parser.add_argument("--check", action="store_true", help="only check; exit 1 if something can't be reached")
    args = parser.parse_args()

    ids = args.scenes or sorted(p.relative_to(ASSETS / "scenes").as_posix().removesuffix(".scene.json")
                                for p in (ASSETS / "scenes").rglob("*.scene.json"))
    failed = False
    with ProcessPoolExecutor(max_workers=min(WORKERS, len(ids))) as pool:
        for scene_id, (count, problems) in zip(ids, pool.map(check, ids)):
            for problem in (f"{scene_id}: {problem}" for problem in problems):
                failed |= problem not in KNOWN
                print(problem + " (known)" * (problem in KNOWN), file=sys.stderr)
            if not problems:
                print(f"{scene_id}: everything can be reached as {' and as '.join(walkers())} ({count} entities)")
    if args.out and not args.check:
        for scene_id in ids:
            path = args.out if len(ids) == 1 else args.out / f"{scene_id.replace('/', '_')}.png"
            path.parent.mkdir(parents=True, exist_ok=True)
            picture = Preview(scene_id).draw(args.boxes, args.view)
            size = (round(picture.width * args.scale), round(picture.height * args.scale))
            picture.convert("RGB").resize(size, Image.LANCZOS if args.scale < 1 else Image.NEAREST).save(path)
            print(f"wrote {path}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
