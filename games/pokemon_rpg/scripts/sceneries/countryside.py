"""The countryside's sceneries. What the characters of a blueprint mean: painter.py."""
from .painter import Scenery

TREES = {"tree_large": 5, "tree_round": 5}
LOW = {"rock_large": 2, "stump": 1, "bushes_large": 3}  # where a crown would hide a path
BUSHES = {"bushes_large": 2, "bushes_medium": 3, "bushes_small": 3}
SINGLE = {"rock_small": 5, "rock_medium": 3, "bushes_small": 3, "stump": 1}  # what stands alone, here and there
FLOWERS = {3: 2, 4: 2, 5: 3}


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 25, 2: 25, 30: 4, 39: 2, 40: 4}
    scene.path_variants = {19: 8, 6: 3, 7: 2, 8: 1, 31: 1}


def fence(scene: Scenery, x: float, y: float, length: int):
    for i in range(length):
        scene.put("fence", x + i + 0.5, y, room=0.6)


def route_1() -> Scenery:
    s = Scenery("countryside/route_1", "Clover Road", "countryside", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT..........................TT",
        "T..............PPPPPP........T",
        "T..............PPPPPP........T",
        "T..............PPPPPP........T",
        "T.....########.PPSPPP........T",
        "T.....#......#...#...#########",
        "T.....#......#...#...#.......T",
        "T.....#......#...#...#.......T",
        "#######......#...#...#.......T",
        "T.PPPPPP.....#########.......T",
        "T.PPPPPP.....................T",
        "T.PPPSPP.....................T",
        "T............................T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=3)
    ground(s)
    s.exit("west", 10, "route_1", default=True)
    s.exit("east", 7, "countryside/village")
    s.field(FLOWERS, 10.0, 9.4, 2.9, 1.7)
    s.field(FLOWERS, 25.5, 4.0, 2.8, 1.6)
    s.field(FLOWERS, 3.6, 4.2, 2.0, 1.2)

    s.forest(TREES, LOW)
    s.put_all(("signpost", 2.6, 9.8), ("signpost", 22.6, 6.8))
    # A camp off the road.
    s.put("tent", 25.6, 11.8, room=1.2)
    s.put_all(("campfire", 24.4, 13.4), ("log_seat", 23.0, 13.3), ("log_seat", 25.8, 13.6), ("chest", 27.2, 11.9))
    # The hills.
    s.put("items/potion", 19.5, 4.4, "potion_1")
    s.put("tree_round", 16.3, 4.9, room=1.0)
    s.put("items/pokeball", 3.0, 12.3, "pokeball_1")
    s.put_all(("rock_large", 6.4, 12.7), ("flag_red", 7.3, 12.0))
    s.put_all(("tree_large", 10.4, 5.0), ("tree_round", 4.2, 8.2), ("tree_large", 19.4, 9.8), ("tree_round", 24.4, 10.0),
              ("tree_large", 11.0, 14.6), ("tree_round", 15.4, 9.4), ("tree_round", 27.4, 5.8), ("tree_large", 19.6, 14.6),
              room=1.2)
    s.group(BUSHES, 13.6, 13.6, 6, 1.4, gap=0.7)
    s.group(BUSHES, 7.8, 3.4, 5, 1.2, gap=0.7)
    s.group(BUSHES, 27.0, 9.2, 4, 1.0, gap=0.7)
    s.wild("bulbasaur_1", "bulbasaur", 9.4, 8.4, (3, 5))
    s.wild("charmander_1", "charmander", 16.6, 13.8, (3, 5), ambush=1.5)
    s.flyer("spearow_1", "spearow", 24.6, 4.6, (3, 4))
    s.scatter(SINGLE, 20, room=1.0)
    return s


def village() -> Scenery:
    s = Scenery("countryside/village", "Milldale", "countryside", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT..........................TT",
        "T............................T",
        "T............................T",
        "T............................T",
        "T............................T",
        "T...........######...........T",
        "T....#...#..######..#...#....T",
        "##############################",
        "T...........######...........T",
        "T...........######...........T",
        "T..............#.............T",
        "T..............#.............T",
        "T.....#####################..T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=4)
    ground(s)
    s.exit("west", 9, "countryside/route_1", default=True)
    s.exit("east", 9, "countryside/route_2")
    s.field(FLOWERS, 3.6, 12.2, 1.7, 1.0)
    s.field(FLOWERS, 20.4, 11.8, 2.6, 1.1)
    s.field(FLOWERS, 14.9, 4.2, 3.0, 1.4)

    s.forest(TREES, LOW)
    s.put_all(("house_small", 5.5, 8.15), ("house_small", 9.5, 8.15), ("house_small", 20.5, 8.15), ("house_small", 24.5, 8.15),
              ("house_small", 9.6, 14.15), ("house_small", 21.4, 14.15), room=1.6)
    s.put("windmill", 25.2, 14.15, room=1.7)
    s.put("watchtower_stone", 27.3, 8.6, room=1.0)
    s.put("well", 15.0, 10.4, room=1.0)
    s.put_all(("red_banner", 12.4, 7.2), ("blue_banner", 17.6, 7.2), ("signpost", 3.0, 8.8), ("signpost", 18.9, 10.9))
    s.put_all(("barrel", 7.0, 8.0), ("barrel", 7.5, 8.3), ("barrel", 11.1, 8.0), ("barrel", 23.0, 8.0), ("chest", 22.1, 8.1),
              ("log_seat", 13.0, 11.6), ("log_seat", 17.0, 11.6), ("barrel", 23.1, 13.8), room=0.5)
    fence(s, 1.6, 11.2, 4)      # a garden
    fence(s, 1.6, 13.6, 4)
    fence(s, 7.6, 5.0, 4)       # behind the houses
    fence(s, 18.6, 5.0, 4)
    s.put_all(("tree_round", 7.5, 6.3), ("tree_large", 2.8, 5.0), ("tree_round", 12.6, 14.0), ("tree_round", 17.9, 13.6),
              ("tree_large", 26.8, 4.6), ("tree_round", 22.5, 6.0), ("tree_large", 4.2, 15.6), room=1.1)
    s.group(BUSHES, 12.0, 4.4, 4, 0.9, gap=0.7)
    s.group(BUSHES, 18.0, 4.0, 4, 0.9, gap=0.7)
    s.put("characters/fox", 13.2, 9.0, "trader", interactable__interaction="trades/potion_for_pokeball")
    s.put("items/potion", 27.2, 12.9, "potion_1")
    s.flyer("spearow_1", "spearow", 15.0, 4.6, (3, 5))
    s.scatter(SINGLE, 9, room=1.0)
    return s


def route_2() -> Scenery:
    s = Scenery("countryside/route_2", "Crossroads", "countryside", [
        "TTTTTTTTTTTTTTT#TTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTT#TTTTTTTTTTTTTT",
        "TT.............#............TT",
        "T.PPPPPP.......#.............T",
        "T.PPPPPP.......#.............T",
        "T.PPPPPP.......#.............T",
        "T.PPSPPP.......#.............T",
        "T...#...##############.......T",
        "T...#...#...#........#.......T",
        "#########...#........#########",
        "T...........#.........PPPPP..T",
        "T...........#.........PPPPP..T",
        "T...........####......PPPPP..T",
        "T..............#......PPSPP..T",
        "T..............#.............T",
        "TT.............#............TT",
        "TTTTTTTTTTTTTTT#TTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTT#TTTTTTTTTTTTTT",
    ], seed=9)
    ground(s)
    s.exit("west", 9, "countryside/village", default=True)
    s.exit("north", 15, "frozen/route_1")
    s.exit("south", 15, "swamp/route_1")
    s.exit("east", 9, "cave/route_1")
    s.field(FLOWERS, 18.4, 11.6, 2.4, 1.8)
    s.field(FLOWERS, 5.6, 12.2, 2.8, 1.5)
    s.field(FLOWERS, 22.0, 4.2, 2.6, 1.4)

    s.forest(TREES, LOW)
    # The tower at the crossing of all the ways.
    s.put("watchtower_stone", 17.6, 6.7, room=1.2)
    s.put_all(("blue_banner", 16.5, 6.8), ("red_banner", 18.8, 6.8), ("signpost", 14.4, 6.8), ("signpost", 13.6, 11.8),
              ("signpost", 26.4, 8.8))
    s.put("items/potion", 6.4, 4.4, "potion_1")
    s.put_all(("tree_round", 3.2, 5.2), ("chest", 25.6, 11.2), ("tree_large", 23.4, 12.0))
    s.put("items/pokeball", 26.3, 12.2, "pokeball_1")
    s.put_all(("tree_large", 10.6, 4.8), ("tree_round", 9.8, 11.4), ("tree_large", 3.4, 14.6), ("tree_round", 19.6, 14.4),
              ("tree_large", 25.4, 5.4), ("tree_round", 18.6, 4.0), ("tree_large", 9.4, 15.2), ("tree_round", 24.4, 8.2),
              room=1.2)
    s.group(BUSHES, 12.6, 14.2, 5, 1.2, gap=0.7)
    s.group(BUSHES, 27.0, 3.6, 5, 1.2, gap=0.7)
    s.group(BUSHES, 11.8, 3.2, 4, 1.0, gap=0.7)
    s.wild("charmander_1", "charmander", 10.4, 9.4, (4, 6))
    s.wild("bulbasaur_1", "bulbasaur", 17.6, 11.0, (4, 6), ambush=1.5)
    s.flyer("spearow_1", "spearow", 21.6, 4.4, (4, 5))
    s.flyer("spearow_2", "spearow", 6.0, 12.6, (4, 5))
    s.scatter(SINGLE, 18, room=1.0)
    return s


SCENES = {"countryside/route_1": route_1, "countryside/village": village, "countryside/route_2": route_2}
