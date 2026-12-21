"""The frozen land's sceneries. What the characters of a blueprint mean: painter.py. Its water is ice: one walks on it."""
from .painter import Scenery
from .residents import EVERYWHERE

# Who lives here: rarity, levels, maps.
WILD = {
    "swinub": ("common", (6, 9), EVERYWHERE),
    "snorunt": ("common", (6, 9), EVERYWHERE),
    "spheal": ("common", (6, 9), EVERYWHERE),
    "lapras": ("uncommon", (8, 10), ("route_1", "route_2")),
    "sneasel": ("uncommon", (7, 9), ("village", "route_2")),
    "dratini": ("rare", (10, 11), ("route_2",)),
    "mamoswine": ("ultra rare", (14, 14), ("route_1",)),
}

# The routes add trees of their own: slim ones, and blue and bare ones.
TREES = {"pine_snow_large": 10, "pine_snow_small": 8, "pine_heavy_snow": 4}
LOW = {"rock_frozen_large": 3, "snowbank": 2, "stump_snow": 1}  # where a crown would hide a path
CRYSTALS = {"ice_crystal_large": 2, "ice_crystal_small": 2, "ice_crystal_left_large": 1, "ice_crystal_right_large": 1,
            "ice_crystal_left_medium": 2, "ice_crystal_right_medium": 2, "ice_crystal_left_small": 1, "ice_crystal_right_small": 1}
VIOLET = {"ice_crystal_violet_left": 3, "ice_crystal_violet_right": 3, "ice_crystal_left_small": 1, "ice_crystal_right_small": 1}
DRIFTS = {"snowbank": 1, "snow_mound": 4, "grass_frozen": 2}
SINGLE = {"rock_frozen_small": 5, "rock_frozen_medium": 3, "snow_mound": 4, "stump_snow": 1, "log_snow": 1, "log_snow_vertical": 1,
          "bush_frost": 2, "grass_frozen": 2}


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 25, 2: 25, 3: 4, 4: 3, 5: 6, 39: 3, 40: 2, 71: 4}
    scene.path_variants = {19: 8, 6: 3, 7: 2, 8: 1, 31: 2}
    scene.water_variants = {59: 12, 63: 4, 64: 2, 65: 1}


def route_1() -> Scenery:
    s = Scenery("frozen/route_1", "Frostpine Trail", "frozen", [
        "TTTTTTTTTTTTTTTTTTTTTT~~TTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTT~~TTTTTT",
        "TT....................~~....TT",
        "T.PPPPP...............~~.....T",
        "T.PPPPP...........####==######",
        "T.PPPPP...........#...~~.....T",
        "T.PPSPP.###########...~~.....T",
        "T...#...#.............~~.....T",
        "T...#...#..........~~~~~~....T",
        "T...#####.........~~~~~~~~...T",
        "T.......#........~~~~~~~~~~..T",
        "T.......#........~~~~~~~~~~..T",
        "T.......#######...~~~~~~~~...T",
        "T.............#....~~~~~~....T",
        "T.............#..............T",
        "TT............#.............TT",
        "TTTTTTTTTTTTTT#TTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTT#TTTTTTTTTTTTTTT",
    ], seed=2)
    ground(s)
    s.exit("south", 14, "countryside/route_2", default=True)
    s.exit("east", 4, "frozen/village")

    s.forest({**TREES, "pine_tall_slim": 5}, LOW)
    s.deck("bridge_snow_h", 22, 4, 2)
    s.put_all(("signpost_snow", 13.3, 14.8), ("signpost_snow", 25.4, 3.8), ("lantern_post", 7.4, 9.0),
              ("lantern_post", 17.4, 6.0), ("lantern_post", 15.6, 13.0))
    s.put("items/potion", 5.8, 4.4, "potion_1")
    s.put_all(("pine_snow_small", 3.0, 5.0), ("rock_frozen_medium", 5.6, 5.4))
    s.put_all(("pine_snow_large", 12.0, 4.6), ("pine_tall_slim", 13.6, 5.0), ("pine_snow_large", 4.2, 12.2),
              ("pine_tall_slim", 5.8, 11.6), ("pine_heavy_snow", 11.6, 10.4), ("pine_snow_large", 10.6, 15.0),
              ("pine_tall_slim", 26.4, 7.6), ("pine_snow_large", 18.4, 15.4), ("pine_snow_small", 15.4, 9.4), room=1.1)
    s.put_all(("rock_frozen_left", 27.4, 9.8), ("rock_frozen_right", 17.0, 13.8), ("log_snow_vertical_long", 9.7, 5.0),
              ("log_snow", 10.7, 5.0))
    s.put("items/pokeball", 26.2, 13.9, "pokeball_1")
    s.group(CRYSTALS, 26.8, 12.9, 6, 1.3, gap=0.9)
    s.group(CRYSTALS, 2.8, 9.6, 4, 1.0, gap=0.9)
    s.group(DRIFTS, 12.6, 8.4, 6, 1.4, gap=0.7)
    s.group(DRIFTS, 4.6, 14.6, 6, 1.4, gap=0.7)
    s.group({"bush_frost": 1}, 19.6, 6.4, 4, 1.0, gap=0.75)
    s.group({"snowdrops": 1}, 8.2, 14.0, 5, 1.0, gap=0.6)
    s.group({"snowdrops": 1}, 10.4, 9.0, 4, 0.9, gap=0.6)
    s.wild("lapras_1", "lapras", 20.2, 11.4, (8, 9))
    s.wild("spheal_1", "spheal", 24.6, 10.4, (6, 8))
    s.wild("swinub_1", "swinub", 10.0, 11.4, (6, 8))
    s.wild("swinub_2", "swinub", 6.8, 13.7, (6, 8))
    s.wild("snorunt_1", "snorunt", 16.8, 8.2, (6, 8))
    s.wild("snorunt_2", "snorunt", 25.2, 6.6, (6, 8), ambush=1.5)
    # In the clearing above the way.
    s.wild("mamoswine_1", "mamoswine", 16.2, 3.8, (14, 14), room=1.6, home=1)
    s.scatter(SINGLE, 18, room=1.0)
    return s


def village() -> Scenery:
    s = Scenery("frozen/village", "Hearthsnow", "frozen", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT..........................TT",
        "T............................T",
        "T............................T",
        "T............................T",
        "T............................T",
        "T............#####...........T",
        "T....#...#...#####..#...#....T",
        "##############################",
        "T............#####...........T",
        "T............#####......~~~..T",
        "T..............#.......~~~~~.T",
        "T..............#.......~~~~~.T",
        "T......###############..~~~..T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=6)
    ground(s)
    s.exit("west", 9, "frozen/route_1", default=True)
    s.exit("east", 9, "frozen/route_2")

    s.forest(TREES, LOW)
    # The door of the small one isn't in the middle.
    s.put_all(("cabin_winter", 5.5, 8.15), ("cabin_green_gable", 9.5, 8.15), ("cabin_blue_roof", 20.5, 8.15),
              ("cabin_small", 24.325, 8.15), ("lodge_red_wide", 9.0, 14.15), ("cabin_winter", 20.6, 14.15), ("igloo", 3.7, 13.95), room=1.6)
    s.put("statue_frozen", 15.5, 10.0, room=1.1)
    s.put("well_frozen", 12.0, 11.8, room=0.9)
    s.put_all(("lantern_post", 3.2, 8.9), ("lantern_post", 7.5, 8.8), ("lantern_post", 12.6, 8.8), ("lantern_post", 18.4, 8.8),
              ("lantern_post", 22.5, 8.8), ("lantern_post", 26.8, 8.8), ("lantern_post", 14.6, 13.8),
              ("lantern_post", 23.0, 13.9), room=0.6)
    s.put_all(("snowman", 18.6, 12.2), ("snowman", 7.4, 11.6), ("snowman", 27.4, 11.2), ("signpost_snow", 2.6, 10.9), ("signpost_snow", 26.2, 10.9),
              ("log_snow", 19.8, 11.6), ("log_snow_vertical", 22.7, 12.0))
    for x in (2.0, 3.0, 4.0, 5.0):      # a yard
        s.put("fence_ice", x + 0.1, 12.6, room=0.6)
    s.put_all(("pine_sapling", 3.4, 11.9), ("pine_sapling", 4.5, 11.8), ("pine_sapling", 5.6, 11.9), room=0.6)
    s.put_all(("props/countryside/barrel", 3.9, 8.0), ("props/countryside/barrel", 26.1, 8.0),
              ("log_pile_snow", 11.4, 13.95), ("props/countryside/barrel", 12.4, 13.9), room=0.5)
    s.put_all(("pine_snow_large", 3.0, 5.0), ("pine_sapling", 7.4, 5.0), ("pine_heavy_snow", 12.8, 5.2),
              ("pine_snow_large", 18.0, 5.0), ("pine_sapling", 22.5, 5.2), ("pine_heavy_snow", 26.8, 5.6),
              ("pine_snow_small", 15.4, 4.4), room=1.1)
    s.group(DRIFTS, 10.6, 4.0, 6, 1.4, gap=0.7)
    s.group({"bush_holly": 1}, 5.0, 4.0, 4, 1.0, gap=0.75)
    s.group(CRYSTALS, 20.6, 4.0, 5, 1.2, gap=0.9)
    s.put("items/potion", 16.6, 3.2, "potion_1")
    s.wild("spheal_1", "spheal", 25.6, 13.2, (6, 8))
    s.wild("swinub_1", "swinub", 8.4, 3.7, (6, 8))
    s.wild("swinub_2", "swinub", 9.4, 11.4, (6, 7))
    s.wild("snorunt_1", "snorunt", 23.9, 4.2, (6, 8))
    s.wild("sneasel_1", "sneasel", 14.4, 5.9, (7, 8))
    s.scatter(SINGLE, 9, room=1.0)
    return s


def route_2() -> Scenery:
    s = Scenery("frozen/route_2", "Mirror Lake", "frozen", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT..........................TT",
        "T....................PPPPPP..T",
        "T..........~~~~~~....PPPPPP..T",
        "T........~~~~~~~~~~..PPPPPP..T",
        "T.......~~~~~~~~~~~~.PPPSPP..T",
        "T......~~~~~~~~~~~~~~...#....T",
        "T......~~~~~~~~~~~~~~...#....T",
        "#######~~~~~~~~~~~~~~.###....T",
        "T......~~~~~~~~~~~~~~........T",
        "T.......~~~~~~~~~~~~.........T",
        "T........~~~~~~~~~~..........T",
        "T..........~~~~~~............T",
        "T............................T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=8)
    ground(s)
    s.exit("west", 9, "frozen/village", default=True)

    s.forest({**TREES, "pine_blue": 6, "tree_bare_snow": 2}, LOW)
    # The way goes over the ice, to the statue on the hill.
    s.put("statue_frozen", 23.5, 4.5, "shrine", room=1.0)
    s.put_all(("ice_crystal_left_large", 22.3, 4.7), ("ice_crystal_right_large", 24.7, 4.7), ("ice_crystal_left_small", 21.8, 5.5),
              ("ice_crystal_right_small", 25.4, 5.5), room=0.6)
    s.put("items/pokeball", 26.0, 4.2, "pokeball_1")
    s.put_all(("signpost_snow", 5.4, 8.8), ("lantern_post", 6.4, 8.9), ("lantern_post", 21.6, 8.9), ("lantern_post", 25.7, 9.0))
    s.put_all(("pine_snow_large", 4.0, 5.4), ("pine_blue", 6.4, 4.4), ("tree_bare_snow", 3.4, 13.0),
              ("pine_blue", 5.6, 14.6), ("pine_heavy_snow", 23.4, 13.4), ("tree_bare_snow", 26.4, 11.8),
              ("pine_snow_large", 21.0, 15.4), ("pine_blue", 9.0, 15.4), ("pine_snow_large", 26.8, 9.0), room=1.1)
    s.put("rock_frozen_right", 22.4, 11.6)
    s.put("items/potion", 26.6, 13.6, "potion_1")
    s.taken.append((26.6, 14.1, 1.4))      # nothing before the potion
    s.group(CRYSTALS, 25.4, 13.0, 6, 1.2, gap=0.9)
    s.group(VIOLET, 9.4, 3.2, 5, 1.2, gap=0.9)
    s.group(DRIFTS, 18.6, 3.0, 5, 1.2, gap=0.7)
    s.group(DRIFTS, 5.0, 11.8, 5, 1.2, gap=0.7)
    s.group({"ice_flower": 1}, 14.6, 14.5, 5, 1.2, gap=0.7)
    s.group({"ice_flower": 1}, 24.0, 8.0, 3, 0.8, gap=0.7)
    s.wild("lapras_1", "lapras", 14.4, 6.6, (8, 10))
    s.wild("dratini_1", "dratini", 17.6, 11.4, (10, 11))
    s.wild("spheal_1", "spheal", 10.6, 7.6, (7, 9))
    s.wild("spheal_2", "spheal", 10.4, 11.2, (7, 9), ambush=1.5)
    s.wild("swinub_1", "swinub", 5.4, 6.6, (7, 9))
    s.wild("swinub_2", "swinub", 7.4, 13.4, (7, 9))
    s.wild("snorunt_1", "snorunt", 16.4, 3.3, (7, 9))
    s.wild("sneasel_1", "sneasel", 24.4, 11.0, (8, 9), ambush=1.5)
    s.scatter(SINGLE, 16, room=1.0)
    return s


SCENES = {"frozen/route_1": route_1, "frozen/village": village, "frozen/route_2": route_2}
