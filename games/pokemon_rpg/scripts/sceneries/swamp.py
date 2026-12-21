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
    s.exit("west", 11, "countryside/route_2", default=True)
    s.exit("east", 9, "swamp/village")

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
    s.put("signpost_crooked", 24.5, 8.8, "sign_east")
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
                       ("tree_swamp_small", 17.6, 8.6), ("tree_swamp_large", 20.6, 8.4), 
                       ("tree_dead_roots", 3.4, 14.6), ("tree_swamp_small", 10.6, 14.8),
                       ("tree_swamp_small", 24.0, 15.0)):
        s.put(name, x, y, room=1.2)

    s.wild("politoed_1", "politoed", 8.0, 8.2, (6, 7))
    s.wild("bulbasaur_1", "bulbasaur", 26.6, 8.2, (6, 7), ambush=1.5)
    s.wild("bulbasaur_2", "bulbasaur", 5.2, 13.6, (5, 7))
    s.wild("squirtle_1", "squirtle", 24.4, 13.6, (7, 8))
    # What grows together: the mushroom ground in the south east, a few glowing ones by the water, light plants, reeds.
    s.group(MUSHROOMS, 26.4, 12.0, 17, 1.7, gap=0.42)
    s.group({"mushrooms_glow": 1}, 16.6, 9.8, 5, 0.9, gap=0.42)
    s.group({"glow_plant": 1}, 2.6, 10.0, 4, 1.0, gap=0.6)
    s.group({"glow_plant": 1}, 22.4, 2.9, 5, 1.6, gap=0.6)
    s.group(REEDS, 10.6, 2.9, 5, 1.2)
    s.group(REEDS, 19.4, 6.4, 5, 1.2)
    s.group(REEDS, 11.2, 13.6, 6, 1.4)
    s.scatter(SINGLE, 24, room=1.0)
    return s


def village() -> Scenery:
    s = Scenery("swamp/village", "Lilypad Landing", "swamp", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT..........................TT",
        "T............................T",
        "T..........~~~~=~~~..........T",
        "T........~~~~~~=~~~~~........T",
        "T.......~~~~~~~=~~~~~~.......T",
        "T......~~~~~~~~=~~~~~~~......T",
        "T...#..~~~~~~~~=~~~~~~~..#...T",
        "#######================#######",
        "T.#....~~~~~~~~=~~~~~~~....#.T",
        "T.#.....~~~~~~~=~~~~~~.....#.T",
        "T.#......~~~~~~=~~~~~......#.T",
        "T.#........~~~~=~~~........#.T",
        "T.####..................####.T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=11)
    ground(s)
    s.exit("west", 9, "swamp/route_1", default=True)
    s.exit("east", 9, "swamp/route_2")

    s.forest(TREES, LOW)
    # Everybody lives around one lake: two huts stand in it, four on its shore.
    s.deck("walkway_h", 7, 9, 16)
    s.deck("walkway_v", 15, 4, 5, down=True)
    s.deck("walkway_v", 15, 10, 4, down=True)
    s.put_all(("hut_stilts", 11.6, 9.05), ("hut_stilts", 19.4, 9.05), ("hut_mossy", 4.5, 8.1), ("hut_mossy", 25.5, 8.1),
              ("hut_mossy", 5.0, 14.1), ("hut_stilts", 24.9, 14.05), room=1.6)
    s.put_all(("signpost_crooked", 5.8, 8.8), ("signpost_crooked", 23.8, 10.7), ("signpost_crooked", 16.3, 3.6))
    s.put_all(("props/countryside/barrel", 6.3, 7.8), ("props/countryside/barrel", 26.9, 8.0),
              ("props/countryside/barrel", 6.4, 13.9), ("props/countryside/campfire", 7.9, 13.9),
              ("stump_mossy", 9.0, 14.0), room=0.6)
    s.put_all(("tree_swamp_large", 9.0, 4.0), ("tree_swamp_small", 21.8, 3.9), ("tree_swamp_large", 26.4, 5.0),
              ("tree_swamp_small", 3.2, 5.0), ("tree_dead_roots", 20.4, 15.4), ("tree_swamp_small", 11.4, 15.6), room=1.2)
    s.put_all(("log_floating", 10.2, 11.9), ("log_floating", 20.4, 6.4))
    s.put("items/potion", 15.5, 3.3, "potion_1")
    s.group({"lilypads": 1}, 12.0, 6.0, 4, 1.6, gap=1.1, on="~")
    s.group({"lilypads": 1}, 19.2, 11.9, 5, 2.0, gap=1.1, on="~")
    s.group(REEDS, 7.6, 5.4, 6, 1.4)
    s.group(REEDS, 22.8, 12.8, 6, 1.4)
    s.group(REEDS, 8.0, 12.6, 5, 1.2)
    s.group({"glow_plant": 1}, 13.6, 3.3, 4, 1.1, gap=0.6)
    s.group({"glow_plant": 1}, 17.6, 14.9, 4, 1.1, gap=0.6)
    s.group(MUSHROOMS, 24.6, 3.4, 9, 1.4, gap=0.42)
    s.wild("politoed_1", "politoed", 21.4, 14.3, (6, 8))
    s.scatter(SINGLE, 12, room=1.0)
    return s


def route_2() -> Scenery:
    s = Scenery("swamp/route_2", "Sunken Path", "swamp", [
        "TTTTTTTTTT~~~TTTTTTTTTTTTTTTTT",
        "TTTTTTTTTT~~~TTTTTTTTTTTTTTTTT",
        "TT........~~~...............TT",
        "T.........~~~.......PPPPPPP..T",
        "T....#####===#####..PPPPPPP..T",
        "T....#....~~~....#..PPPPPPP..T",
        "T....#...~~~~....#..PPPSPPP..T",
        "T....#...~~~~....#######.....T",
        "######...~~~~....#...........T",
        "T....#...~~~~....#...........T",
        "T....#....~~~....#....~~~....T",
        "T....#....~~~....#..~~~~~~~..T",
        "T....#####===#####..~~~~~~~..T",
        "T.........~~~.......~~~~~~~..T",
        "T.........~~~.........~~~....T",
        "TT........~~~...............TT",
        "TTTTTTTTTT~~~TTTTTTTTTTTTTTTTT",
        "TTTTTTTTTT~~~TTTTTTTTTTTTTTTTT",
    ], seed=5)
    ground(s)
    s.exit("west", 8, "swamp/village", default=True)

    s.forest(TREES, LOW)
    s.deck("walkway_h", 10, 4, 3)
    s.deck("walkway_h", 10, 12, 3)
    s.put("hut_stilts", 23.6, 12.5, "hermit", room=1.5)
    s.put_all(("signpost_crooked", 4.4, 7.6), ("signpost_crooked", 18.2, 6.6))
    s.put_all(("tree_swamp_large", 3.0, 5.0), ("tree_swamp_small", 7.4, 7.2), ("tree_dead_roots", 7.6, 10.6),
              ("tree_swamp_large", 14.6, 7.6), ("tree_swamp_small", 14.8, 10.6), ("tree_dead_roots", 3.0, 13.4),
              ("tree_swamp_large", 15.8, 15.0), ("tree_swamp_small", 19.2, 9.6), ("tree_swamp_large", 27.4, 9.6),
              ("tree_dead_roots", 25.8, 5.4), room=1.2)
    s.put("items/potion", 21.0, 4.4, "potion_1")
    s.put("items/pokeball", 25.0, 4.3, "pokeball_1")
    s.put_all(("mushroom_large", 21.4, 5.4), ("rock_mossy_large", 22.8, 4.2))
    s.put_all(("lilypads", 11.4, 6.6), ("lilypads", 11.0, 9.8), ("log_floating", 11.6, 15.0), ("lilypads", 21.2, 11.8),
              ("lilypads", 25.8, 13.2))
    s.put("vines_hanging", 7.6, 2.7, room=0.4)
    s.group(MUSHROOMS, 3.4, 10.8, 13, 1.6, gap=0.42)
    s.group({"glow_plant": 1}, 19.4, 14.6, 5, 1.2, gap=0.6)
    s.group({"mushrooms_glow": 1}, 14.6, 14.0, 5, 1.0, gap=0.42)
    s.group(REEDS, 8.4, 14.6, 6, 1.3)
    s.group(REEDS, 14.4, 2.9, 5, 1.1)
    s.group(REEDS, 21.0, 15.0, 5, 1.2)
    s.group(REEDS, 24.8, 9.6, 5, 1.2)
    s.wild("bulbasaur_1", "bulbasaur", 8.2, 9.2, (7, 9))
    s.wild("politoed_1", "politoed", 14.0, 9.0, (8, 9), ambush=1.5)
    s.wild("ivysaur_1", "ivysaur", 24.0, 8.4, (8, 9))
    s.wild("squirtle_1", "squirtle", 18.8, 12.8, (7, 9))
    s.scatter(SINGLE, 20, room=1.0)
    return s


SCENES = {"swamp/route_1": route_1, "swamp/village": village, "swamp/route_2": route_2}
