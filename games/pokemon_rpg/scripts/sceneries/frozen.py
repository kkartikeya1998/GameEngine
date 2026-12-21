"""The frozen land's sceneries. What the characters of a blueprint mean: painter.py. Its water is ice: one walks on it."""
from .painter import Scenery

TREES = {"pine_snow_large": 5, "pine_snow_small": 4}
LOW = {"rock_frozen_large": 3, "snowbank": 2, "stump_snow": 1}  # where a crown would hide a path
CRYSTALS = {"ice_crystal_large": 2, "ice_crystal_small": 3}
DRIFTS = {"snowbank": 1, "snow_mound": 4}
SINGLE = {"rock_frozen_small": 5, "rock_frozen_medium": 3, "snow_mound": 4, "stump_snow": 1, "log_snow": 1, "bush_frost": 2}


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

    s.forest(TREES, LOW)
    s.deck("bridge_snow_h", 22, 4, 2)
    s.put_all(("signpost_snow", 13.3, 14.8), ("signpost_snow", 25.4, 3.8), ("lantern_post", 7.4, 9.0),
              ("lantern_post", 17.4, 6.0), ("lantern_post", 15.6, 13.0))
    s.put("items/potion", 5.8, 4.4, "potion_1")
    s.put_all(("pine_snow_small", 3.0, 5.0), ("rock_frozen_medium", 5.6, 5.4))
    s.put_all(("pine_snow_large", 12.0, 4.6), ("pine_snow_small", 13.6, 5.0), ("pine_snow_large", 4.2, 12.2),
              ("pine_snow_small", 5.8, 11.4), ("pine_snow_large", 11.6, 10.4), ("pine_snow_large", 10.6, 15.0),
              ("pine_snow_small", 26.4, 7.4), ("pine_snow_large", 18.4, 15.4), ("pine_snow_small", 15.4, 9.4), room=1.1)
    s.put("items/pokeball", 26.2, 13.9, "pokeball_1")
    s.group(CRYSTALS, 26.8, 13.0, 6, 1.2, gap=0.75)
    s.group(CRYSTALS, 3.0, 9.6, 4, 0.9, gap=0.75)
    s.group(DRIFTS, 12.6, 8.4, 6, 1.4, gap=0.7)
    s.group(DRIFTS, 4.6, 14.6, 6, 1.4, gap=0.7)
    s.group({"bush_frost": 1}, 19.6, 6.4, 4, 1.0, gap=0.75)
    s.wild("squirtle_1", "squirtle", 20.6, 10.6, (6, 8))
    s.wild("squirtle_2", "squirtle", 24.0, 11.6, (6, 8), ambush=1.5)
    s.wild("politoed_1", "politoed", 11.0, 13.4, (6, 8))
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
    s.put_all(("cabin_winter", 5.5, 8.15), ("cabin_winter", 9.5, 8.15), ("cabin_winter", 20.5, 8.15), ("cabin_winter", 24.5, 8.15),
              ("cabin_winter", 9.0, 14.15), ("cabin_winter", 20.6, 14.15), room=1.6)
    s.put("statue_frozen", 15.5, 10.0, room=1.1)
    s.put("well_frozen", 12.0, 11.8, room=0.9)
    s.put_all(("lantern_post", 3.2, 8.9), ("lantern_post", 7.5, 8.8), ("lantern_post", 12.6, 8.8), ("lantern_post", 18.4, 8.8),
              ("lantern_post", 22.5, 8.8), ("lantern_post", 26.8, 8.8), ("lantern_post", 14.6, 13.8),
              ("lantern_post", 23.0, 13.9), room=0.6)
    s.put_all(("snowman", 18.6, 12.2), ("snowman", 7.4, 11.6), ("snowman", 27.4, 11.2), ("signpost_snow", 2.6, 10.9), ("signpost_snow", 26.2, 10.9),
              ("log_snow", 19.8, 11.6), ("log_snow", 23.2, 11.1))
    for x in (2.0, 3.0, 4.0, 5.0):      # a yard
        s.put("fence_ice", x + 0.1, 12.6, room=0.6)
    s.put_all(("props/countryside/barrel", 3.9, 8.0), ("props/countryside/barrel", 26.1, 8.0),
              ("props/countryside/barrel", 11.0, 13.9), room=0.5)
    s.put_all(("pine_snow_large", 3.0, 5.0), ("pine_snow_small", 7.4, 5.0), ("pine_snow_large", 12.8, 5.2),
              ("pine_snow_large", 18.0, 5.0), ("pine_snow_small", 22.5, 5.2), ("pine_snow_large", 26.8, 5.6),
              ("pine_snow_small", 15.4, 4.4), ("pine_snow_small", 3.4, 14.4), room=1.1)
    s.group(DRIFTS, 10.6, 4.0, 6, 1.4, gap=0.7)
    s.group({"bush_frost": 1}, 5.0, 4.0, 4, 1.0, gap=0.75)
    s.group(CRYSTALS, 20.6, 4.2, 5, 1.1, gap=0.75)
    s.put("items/potion", 16.6, 3.2, "potion_1")
    s.wild("squirtle_1", "squirtle", 25.4, 13.2, (6, 8))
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

    s.forest(TREES, LOW)
    # The way goes over the ice, to the statue on the hill.
    s.put("statue_frozen", 23.5, 4.5, "shrine", room=1.0)
    s.put_all(("ice_crystal_large", 22.2, 4.7), ("ice_crystal_large", 25.0, 4.7), ("ice_crystal_small", 21.8, 5.5),
              ("ice_crystal_small", 25.6, 5.5), room=0.6)
    s.put("items/pokeball", 26.0, 4.2, "pokeball_1")
    s.put_all(("signpost_snow", 5.4, 8.8), ("lantern_post", 6.4, 8.9), ("lantern_post", 21.6, 8.9), ("lantern_post", 25.7, 9.0))
    s.put_all(("pine_snow_large", 4.0, 5.4), ("pine_snow_small", 6.4, 4.4), ("pine_snow_large", 3.4, 13.0),
              ("pine_snow_small", 5.6, 14.6), ("pine_snow_large", 23.4, 13.4), ("pine_snow_small", 26.4, 11.6),
              ("pine_snow_large", 21.0, 15.4), ("pine_snow_small", 9.0, 15.4), ("pine_snow_large", 26.8, 9.0), room=1.1)
    s.put("items/potion", 26.6, 13.6, "potion_1")
    s.group(CRYSTALS, 25.4, 13.2, 6, 1.2, gap=0.75)
    s.group(CRYSTALS, 9.4, 3.2, 5, 1.0, gap=0.75)
    s.group(DRIFTS, 18.6, 3.0, 5, 1.2, gap=0.7)
    s.group(DRIFTS, 5.0, 11.8, 5, 1.2, gap=0.7)
    s.group({"bush_frost": 1}, 14.6, 15.2, 5, 1.3, gap=0.75)
    s.wild("squirtle_1", "squirtle", 12.0, 7.6, (7, 9))
    s.wild("politoed_1", "politoed", 16.4, 11.4, (7, 9), ambush=1.5)
    s.wild("wartortle_1", "wartortle", 24.4, 11.0, (8, 9))
    s.flyer("spearow_1", "spearow", 15.0, 6.0, (7, 9))
    s.scatter(SINGLE, 16, room=1.0)
    return s


SCENES = {"frozen/route_1": route_1, "frozen/village": village, "frozen/route_2": route_2}
