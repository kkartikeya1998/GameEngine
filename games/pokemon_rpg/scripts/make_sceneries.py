"""Paints the sceneries' Tiled maps from their blueprints in scripts/sceneries/ (docs/19_sceneries).

    python games/pokemon_rpg/scripts/make_sceneries.py                   # every scenery
    python games/pokemon_rpg/scripts/make_sceneries.py swamp/route_1     # one

It writes maps/<id>.tmj, and what the signposts say in assets/interactions/signs/<id>.interaction.json; run
import_tiled.py after it. Every run overwrites the map, so a scenery is edited in its
blueprint for as long as it has one. To go on by hand in Tiled, delete its function from the blueprint first.

It paints nothing if the wild Pokemon of a biome aren't those of its table (WILD in the blueprint, sceneries/residents.py).
"""
import argparse
import json
import sys

from sceneries import cave, countryside, frozen, residents, swamp, volcano
from sceneries.painter import MAPS

BIOMES = {"countryside": countryside, "swamp": swamp, "frozen": frozen, "cave": cave, "volcano": volcano}
BLUEPRINTS = {scene_id: make for biome in BIOMES.values() for scene_id, make in biome.SCENES.items()}


SIGNS = MAPS.parent / "assets" / "interactions" / "signs"


def names(sceneries: dict) -> dict:
    """The name of every scene by its id: of its map, or of its blueprint if it has one."""
    found = {}
    for path in MAPS.rglob("*.tmj"):
        properties = json.loads(path.read_text(encoding="utf-8")).get("properties", [])
        found[path.relative_to(MAPS).with_suffix("").as_posix()] = next(
            (p["value"] for p in properties if p["name"] == "name"), "")
    return found | {scene_id: scenery.name for scene_id, scenery in sceneries.items()}


def write(path, text: str):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("ids", nargs="*", help="sceneries (default: all of them)")
    args = parser.parse_args()
    unknown = [i for i in args.ids if i not in BLUEPRINTS]
    if unknown:
        print(f"no blueprint for {', '.join(unknown)}; there are {', '.join(BLUEPRINTS)}", file=sys.stderr)
        return 1
    try:
        sceneries = {scene_id: make() for scene_id, make in BLUEPRINTS.items()}
        wrong = [problem for name, biome in BIOMES.items()
                 for problem in residents.problems(name, biome.WILD, [sceneries[scene_id] for scene_id in biome.SCENES])]
        if wrong:
            raise ValueError("\n".join(wrong))
        known = names(sceneries)
        for scene_id in args.ids or BLUEPRINTS:
            scenery = sceneries[scene_id]
            write(SIGNS / f"{scene_id}.interaction.json", scenery.sign(known))
            write(MAPS / f"{scene_id}.tmj", scenery.text())
            print(f"wrote maps/{scene_id}.tmj")
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
