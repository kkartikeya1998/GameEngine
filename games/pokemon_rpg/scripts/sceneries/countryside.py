"""The countryside's sceneries. What the characters of a blueprint mean: painter.py."""
from .painter import Scenery
from .residents import EVERYWHERE

# Who lives here: rarity, levels, maps.
WILD = {
    "sentret": ("common", (3, 6), EVERYWHERE),
    "oddish": ("common", (3, 6), EVERYWHERE),
    "starly": ("common", (3, 5), EVERYWHERE),
    "mareep": ("uncommon", (4, 6), ("village", "route_2")),
    "ponyta": ("uncommon", (4, 6), ("route_1", "route_2")),
    "scyther": ("rare", (7, 8), ("route_2",)),
    "snorlax": ("ultra rare", (10, 10), ("route_1",)),
}

# The forest is green, with one other colour in each scene.
TREES = {"tree_large": 10, "tree_round": 10, "tree_poplar": 3, "tree_birch": 3, "tree_round_branch": 1, "tree_round_branches": 1}
LOW = {"rock_large": 2, "stump": 1, "bushes_large": 3, "bush_blueberry": 1}  # where a crown would hide a path
BUSHES = {"bushes_large": 2, "bushes_medium": 3, "bushes_small": 3, "bush_blueberry": 3}
AUTUMN = {"bush_autumn": 3, "bushes_medium": 1, "bushes_small": 1}
MEADOW = {"flowers_white": 3, "flowers_mixed": 3, "grass_tall": 1}
SHADE = {"fern": 3, "grass_tall": 2}
SINGLE = {"rock_small": 5, "rock_medium": 3, "bushes_small": 2, "stump": 1, "fern": 1, "grass_tall": 1}  # what stands alone, here and there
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

    s.forest({**TREES, "tree_autumn": 2}, LOW)
    s.put_all(("signpost", 2.6, 9.8), ("signpost", 22.6, 6.8))
    # A camp off the road.
    s.put("tent", 25.6, 11.8, room=1.2)
    s.put_all(("campfire", 24.4, 13.4), ("log_vertical", 23.3, 13.6), ("log_vertical_long", 25.6, 13.8), ("log_seat", 24.4, 14.25),
              ("log_pile", 23.4, 11.8), ("chest", 27.2, 11.9))
    # The hills.
    s.put("items/potion", 19.5, 4.4, "potion_1")
    s.put("tree_birch", 16.3, 4.9, room=1.0)
    s.put("items/pokeball", 3.0, 12.3, "pokeball_1")
    s.put_all(("standing_stone_left_large", 5.2, 12.6), ("standing_stone_right_small", 6.4, 12.8), ("flag_red", 7.3, 12.0))
    s.put_all(("tree_autumn_branches", 10.4, 5.0), ("tree_birch_branch", 4.2, 8.2), ("tree_large", 19.4, 9.8), ("tree_autumn", 24.4, 10.0),
              ("tree_large", 11.0, 14.6), ("tree_poplar", 15.4, 9.4), ("tree_round", 27.4, 5.8), ("tree_round_branch", 19.6, 14.6),
              room=1.2)
    s.taken.append((19.6, 12.9, 1.0))     # the crown of the last one: no rock behind it
    s.group(BUSHES, 13.6, 13.6, 6, 1.4, gap=0.7)
    s.group(AUTUMN, 7.8, 3.4, 5, 1.2, gap=0.7)
    s.group(BUSHES, 27.0, 9.2, 4, 1.0, gap=0.7)
    s.group(MEADOW, 10.6, 9.6, 6, 1.3, gap=0.6)
    s.group(MEADOW, 26.0, 3.6, 5, 1.2, gap=0.6)
    s.group(SHADE, 8.9, 14.1, 4, 0.8)
    s.wild("sentret_1", "sentret", 10.0, 8.6, (3, 4))
    s.wild("sentret_2", "sentret", 7.8, 5.0, (3, 5))
    s.wild("oddish_1", "oddish", 9.4, 12.7, (3, 4))
    s.wild("oddish_2", "oddish", 25.6, 4.7, (3, 5))
    s.flyer("starly_1", "starly", 23.6, 3.6, (3, 4))
    s.wild("ponyta_1", "ponyta", 16.8, 13.7, (4, 5), ambush=1.5)
    # In the meadow no path leads to.
    s.wild("snorlax_1", "snorlax", 4.2, 4.6, (10, 10), room=1.6, home=1)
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

    s.forest({**TREES, "tree_blossom": 2}, LOW)
    # The doors of the blue and the golden one aren't in the middle.
    s.put_all(("house_teal_gable", 5.5, 8.15), ("house_small", 9.5, 8.15), ("house_plum_tall", 20.5, 8.15),
              ("house_gold_thatch", 24.275, 8.15), ("cottage_blue", 18.2, 14.15), ("house_small", 21.4, 14.15), room=1.6)
    s.put("house_green_wide", 9.6, 14.15, room=2.4)
    s.put("windmill", 25.2, 14.15, room=1.7)
    s.put("watchtower_stone", 27.3, 8.6, room=1.0)
    s.put("well", 15.0, 10.4, room=1.0)
    s.put_all(("red_banner", 12.4, 7.2), ("blue_banner", 17.6, 7.2), ("signpost", 3.0, 8.8), ("signpost", 18.9, 10.9))
    s.put_all(("barrel", 7.0, 8.0), ("barrel", 7.5, 8.3), ("log_pile", 11.35, 8.0), ("barrel", 22.8, 8.1), ("chest", 22.0, 8.1),
              ("log_seat", 13.0, 11.6), ("log_vertical", 17.2, 11.6), ("barrel", 23.1, 13.8), room=0.5)
    fence(s, 1.6, 11.2, 4)      # a garden
    for i in range(4):
        s.put_all(("sunflowers", 2.1 + i, 12.2), ("tulips", 2.1 + i, 13.0), room=0.5)
    fence(s, 1.6, 13.6, 4)
    fence(s, 7.6, 5.0, 4)       # behind the houses
    fence(s, 18.6, 5.0, 4)
    s.put_all(("tree_apple", 7.5, 6.3), ("tree_blossom_branch", 2.8, 5.0), ("tree_apple_branches", 12.7, 14.15),
              ("tree_blossom", 26.8, 4.6), ("tree_poplar", 22.4, 6.6), ("tree_large", 4.2, 15.6), room=1.1)
    s.group(BUSHES, 12.0, 4.4, 4, 0.9, gap=0.7)
    s.group(BUSHES, 18.0, 4.0, 4, 0.9, gap=0.7)
    s.group({"tulips": 3, "flowers_white": 2}, 15.0, 3.6, 5, 1.1, gap=0.6)
    s.put("characters/fox", 13.2, 9.0, "trader", interactable__interaction="trades/potion_for_pokeball")
    s.put("items/potion", 27.2, 12.9, "potion_1")
    s.wild("mareep_1", "mareep", 9.4, 3.9, (4, 5))      # their pasture, behind the fences
    s.wild("mareep_2", "mareep", 20.4, 3.9, (4, 6))
    s.wild("sentret_1", "sentret", 23.8, 4.8, (3, 5))
    s.wild("oddish_1", "oddish", 15.0, 4.8, (3, 5))
    s.flyer("starly_1", "starly", 27.0, 11.4, (3, 5))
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

    # No branches here: they would reach over the paths through the forest.
    s.forest({**TREES, "tree_autumn": 1, "tree_blossom": 1, "tree_poplar": 2, "tree_round_branch": 0, "tree_round_branches": 0}, LOW)
    # The tower at the crossing of all the ways.
    s.put("watchtower_stone", 17.6, 6.7, room=1.2)
    s.put_all(("blue_banner", 16.5, 6.8), ("red_banner", 18.8, 6.8), ("signpost", 14.4, 6.8), ("signpost", 13.6, 11.8),
              ("signpost", 26.4, 8.8))
    s.put("items/potion", 6.4, 4.4, "potion_1")
    s.put_all(("tree_birch", 3.2, 5.2), ("chest", 25.6, 11.2), ("tree_blossom", 23.4, 12.0))
    s.put("items/pokeball", 26.3, 12.2, "pokeball_1")
    s.put_all(("tree_autumn", 10.6, 4.8), ("tree_round", 9.8, 11.4), ("tree_autumn_branches", 3.4, 14.6), ("tree_round", 19.6, 14.6),
              ("tree_apple", 25.4, 5.4), ("tree_birch_branch", 18.6, 4.0), ("tree_round_branches", 9.4, 15.2), ("tree_poplar", 24.4, 8.2),
              room=1.2)
    # Old stones, and a tree that fell long ago.
    s.put_all(("standing_stone_left_large", 17.5, 13.0), ("standing_stone_right_large", 20.2, 12.9),
              ("standing_stone_left_small", 18.8, 11.5), ("standing_stone_right_small", 20.4, 11.6))
    s.put_all(("log_vertical_long", 7.0, 14.3), ("log_seat", 5.7, 14.3))
    s.group(SHADE, 6.6, 13.9, 5, 1.2)
    s.group(BUSHES, 12.4, 14.6, 5, 1.0, gap=0.7)
    s.group(BUSHES, 27.0, 3.6, 5, 1.2, gap=0.7)
    s.group(AUTUMN, 11.8, 3.2, 4, 1.0, gap=0.7)
    s.group(MEADOW, 21.6, 3.8, 5, 1.2, gap=0.6)
    s.group(MEADOW, 5.4, 11.8, 5, 1.1, gap=0.6)
    s.wild("sentret_1", "sentret", 10.6, 10.0, (4, 6))
    s.wild("sentret_2", "sentret", 26.8, 6.8, (5, 6))
    s.wild("oddish_1", "oddish", 5.6, 12.6, (4, 6))
    s.flyer("starly_1", "starly", 22.6, 3.8, (4, 5))
    s.wild("mareep_1", "mareep", 21.0, 5.8, (5, 6))
    s.wild("ponyta_1", "ponyta", 13.0, 4.8, (5, 6), ambush=1.5)
    s.wild("scyther_1", "scyther", 17.4, 10.8, (7, 8), ambush=1.5)      # at the old stones
    s.scatter(SINGLE, 18, room=1.0)
    return s


SCENES = {"countryside/route_1": route_1, "countryside/village": village, "countryside/route_2": route_2}
