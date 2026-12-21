"""The swamp's sceneries. What the characters of a blueprint mean: painter.py."""
from .painter import Scenery

TREES = {"tree_swamp_large": 5, "tree_swamp_small": 4, "tree_dead_roots": 1}
LOW = {"stump_mossy": 2, "rock_mossy_large": 3, "reeds_cattails": 3, "mushroom_large": 2}   # where a crown would hide a path
MUSHROOMS = {"mushrooms_small": 5, "mushrooms_glow": 4, "mushroom_large": 1}
REEDS = {"reeds": 3, "reeds_cattails": 2}
# What stands alone, here and there.
SINGLE = {"rock_mossy_small": 8, "rock_mossy_medium": 4, "stump_mossy": 2, "mushrooms_small": 1, "mushrooms_glow": 1,
          "glow_plant": 1}


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 25, 2: 25, 3: 6, 4: 5, 5: 4, 30: 3, 39: 2, 40: 3, 70: 2, 71: 4}
    scene.path_variants = {19: 6, 6: 3, 7: 2, 8: 1, 31: 2}
    scene.water_variants = {59: 12, 63: 1, 64: 1, 65: 2}


def route_1() -> Scenery:
    s = Scenery("swamp/route_1", "Murkwater Trail", "swamp", [
        "TTTTTTTTTTTTT~~~~TTTTTTTTTTTTT",
        "TTTTTTTTTTTT~~~~~~TTTTTTTTTTTT",
        "TT.........~~~~~~~~........TTT",
        "T.PPPPPPP..~~~~~~~~..........T",
        "T.PPPPPPP..~~~~~~~~..PPPPPP..T",
        "T.PPPPPPP...~~~~~~...PPPPPP..T",
        "T.PPPSPPP....~~~~....PPSPPP..T",
        "T....#.......~~~.......#.....T",
        "T....#.......~~........#.....T",
        "T....##......~~........#######",
        "T.....#......~~........#.....T",
        "####..#..####==###.....#.....T",
        "T..#######...~~..#######.....T",
        "TT....###....~~...####......TT",
        "TT....###....~~~..####......TT",
        "TTT.........~~~~...........TTT",
        "TTTTTTTTTTTT~~~~TTTTTTTTTTTTTT",
        "TTTTTTTTTTTT~~~~TTTTTTTTTTTTTT",
    ], seed=7)
    ground(s)
    s.spawn("default", 1.5, 11.7)
    s.spawn("from_east", 28.3, 9.7)
    s.warp("to_west", 0.2, 12.0, 0.4, 1, "route_1")
    s.warp("to_east", 29.8, 10.0, 0.4, 1, "viridian_forest")

    s.forest(TREES, LOW)
    s.put("walkway_h", 14.0, 11.9, "bridge")
    # Two huts along the road, and the clearing before them.
    s.put("hut_stilts", 18.9, 11.85, "hut_1", room=1.5)
    s.put("hut_mossy", 21.3, 12.0, "hut_2", room=1.5)
    s.put("signpost_crooked", 16.4, 12.8, "sign_huts")
    s.put("rock_mossy_medium", 20.1, 14.6)
    s.put("stump_mossy", 18.6, 14.2)
    s.put("stump_mossy", 21.4, 14.3)
    # The platforms, each with something to climb for.
    s.put("items/potion", 3.2, 4.5, "potion_1")
    s.put("tree_swamp_large", 4.4, 5.2, room=1.2)
    s.put("mushroom_large", 7.6, 5.2)
    s.put("glow_plant", 6.4, 4.4)
    s.put("glow_plant", 2.7, 5.8)
    s.put("items/potion", 25.8, 4.9, "potion_2")
    s.put("tree_dead_roots", 22.2, 5.6, room=1.2)
    s.put("rock_mossy_large", 24.6, 5.2)
    s.put("mushrooms_glow", 25.2, 5.9)
    s.put("signpost_crooked", 4.4, 11.0, "sign_west")
    # The water and its banks.
    for name, x, y in (("lilypads", 13.2, 3.4), ("lilypads", 16.6, 5.0), ("lilypads", 14.4, 1.0),
                       ("log_floating", 15.4, 2.9), ("log_floating", 13.9, 15.6), ("lilypads", 14.5, 7.9)):
        s.put(name, x, y)
    for name, x, y in (("reeds_cattails", 10.8, 4.6), ("reeds", 11.3, 5.6), ("reeds_cattails", 12.4, 7.0),
                       ("reeds", 12.8, 8.2), ("reeds_cattails", 15.4, 8.9), ("reeds", 19.3, 3.4),
                       ("reeds_cattails", 18.6, 5.7), ("reeds", 17.4, 6.7), ("reeds", 12.7, 12.9),
                       ("reeds_cattails", 15.4, 13.6), ("reeds", 11.8, 15.4)):
        s.put(name, x, y, room=0.6)
    s.put("vines_hanging", 5.0, 2.7, room=0.4)
    s.put("vines_hanging", 24.0, 2.7, room=0.4)
    for name, x, y in (("tree_swamp_small", 10.0, 8.6), ("tree_swamp_large", 8.6, 10.2), ("tree_dead_roots", 2.6, 9.0),
                       ("tree_swamp_small", 17.6, 8.6), ("tree_swamp_large", 20.6, 8.4), ("tree_swamp_large", 26.6, 13.6),
                       ("tree_swamp_small", 25.0, 11.9), ("tree_dead_roots", 3.4, 14.6), ("tree_swamp_small", 10.6, 14.8),
                       ("tree_swamp_small", 24.0, 15.0)):
        s.put(name, x, y, room=1.2)

    s.wild("politoed_1", "politoed", 8.0, 8.2, (3, 5))
    s.wild("bulbasaur_1", "bulbasaur", 26.6, 8.2, (3, 5), ambush=1.5)
    s.wild("bulbasaur_2", "bulbasaur", 5.0, 14.6, (3, 4))
    s.wild("squirtle_1", "squirtle", 24.4, 13.6, (4, 5))
    # What grows together: the mushroom ground in the south east, a few glowing ones by the water, light plants, reeds.
    s.group(MUSHROOMS, 26.8, 11.3, 17, 1.7, gap=0.42)
    s.group({"mushrooms_glow": 1}, 16.6, 9.8, 5, 0.9, gap=0.42)
    s.group({"glow_plant": 1}, 2.6, 10.0, 4, 1.0, gap=0.6)
    s.group({"glow_plant": 1}, 22.4, 2.9, 5, 1.6, gap=0.6)
    s.group(REEDS, 10.6, 2.9, 5, 1.2)
    s.group(REEDS, 19.4, 6.4, 5, 1.2)
    s.group(REEDS, 11.2, 13.6, 6, 1.4)
    s.scatter(SINGLE, 24, room=1.0)
    return s


SCENES = {"swamp/route_1": route_1}
