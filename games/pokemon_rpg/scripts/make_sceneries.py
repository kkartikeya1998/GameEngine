"""Paints the sceneries' Tiled maps from their blueprints in scripts/sceneries/ (docs/19_sceneries).

    python games/pokemon_rpg/scripts/make_sceneries.py                   # every scenery
    python games/pokemon_rpg/scripts/make_sceneries.py swamp/route_1     # one

It writes maps/<id>.tmj; run import_tiled.py after it. Every run overwrites the map, so a scenery is edited in its
blueprint for as long as it has one. To go on by hand in Tiled, delete its function from the blueprint first.
"""
import argparse
import sys

from sceneries import cave, countryside, frozen, swamp, volcano
from sceneries.painter import MAPS

BLUEPRINTS = {**countryside.SCENES, **swamp.SCENES, **frozen.SCENES, **cave.SCENES, **volcano.SCENES}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("ids", nargs="*", help="sceneries (default: all of them)")
    args = parser.parse_args()
    unknown = [i for i in args.ids if i not in BLUEPRINTS]
    if unknown:
        print(f"no blueprint for {', '.join(unknown)}; there are {', '.join(BLUEPRINTS)}", file=sys.stderr)
        return 1
    for scene_id in args.ids or BLUEPRINTS:
        try:
            text = BLUEPRINTS[scene_id]().text()
        except ValueError as error:
            print(error, file=sys.stderr)
            return 1
        path = MAPS / f"{scene_id}.tmj"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")
        print(f"wrote maps/{scene_id}.tmj")
    return 0


if __name__ == "__main__":
    sys.exit(main())
