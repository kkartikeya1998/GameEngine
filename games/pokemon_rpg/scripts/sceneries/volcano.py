"""The volcano's sceneries. What the characters of a blueprint mean: painter.py. Its water is lava."""
from .painter import Scenery
from .residents import EVERYWHERE

# Who lives here: rarity, levels, maps.
WILD = {
    "slugma": ("common", (9, 12), EVERYWHERE),
    "numel": ("common", (9, 12), EVERYWHERE),
    "houndour": ("common", (9, 11), EVERYWHERE),
    "magmar": ("uncommon", (11, 13), ("route_1", "route_2")),
    "houndoom": ("uncommon", (11, 13), ("village", "route_2")),
    "camerupt": ("rare", (12, 14), ("route_1",)),
    "charizard": ("ultra rare", (16, 16), ("route_2",)),
}

TREES = {"rock_spire": 4, "rock_spire_left": 2, "rock_spire_right": 2, "pillar_basalt": 4, "basalt_left": 1, "basalt_right": 1,
         "rock_volcanic_large": 3, "tree_dead_large": 4, "tree_dead_left": 1, "tree_dead_right": 1}
LOW = {"rock_volcanic_large": 3, "rock_volcanic_medium": 1, "stump_burnt": 1}   # where something tall would hide a path
CRYSTALS = {"crystal_lava_large": 2, "crystal_lava_small": 2, "crystal_lava_left_large": 1, "crystal_lava_right_large": 1,
            "crystal_lava_left_small": 2, "crystal_lava_right_small": 2}
OBSIDIAN = {"obsidian_large": 2, "obsidian_small": 2, "obsidian_left_large": 1, "obsidian_right_large": 1, "obsidian_left_small": 2,
            "obsidian_right_small": 2}
SCRUB = {"bush_scorched_large": 2, "bush_scorched_small": 3, "stump_burnt": 1}
VENTS = {"vent_large": 1, "vent_small": 2}
SINGLE = {"rock_volcanic_small": 6, "rock_volcanic_medium": 3, "bush_scorched_small": 1, "rock_magma": 1,
          "grass_ash": 2}  # here and there
CRACKS = {70: 1, 71: 1, 39: 2, 5: 3}
ARCH = ((-27, -14), (11, 28))   # px of the piers of ruin_arch from its middle


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 25, 2: 25, 3: 3, 4: 3, 5: 2, 39: 4, 40: 5}
    scene.path_variants = {19: 6, 6: 3, 7: 3, 8: 2, 31: 2}
    scene.water_variants = {59: 12, 63: 3, 65: 3, 66: 1}


def border(scene: Scenery, **more: int):
    scene.forest({**TREES, **more}, LOW, across=1.15, down=0.8)


def route_1() -> Scenery:
    s = Scenery("volcano/route_1", "Cinder Pass", "volcano", [
        "TTTTTTTTTTTT~~~TTTTTTTTTTTTTTT",
        "TTTTTTTTTTTT~~~TTTTTTTTTTTTTTT",
        "TT..........~~~.............TT",
        "T..PPPPPP...~~~.....PPPPPP...T",
        "T..PPPPPP...~~~.....PPPPPP...T",
        "T..PPPPPP...~~~.....PPSPPP...T",
        "T..PPSPPP...~~~.......#......T",
        "T....#......~~~~~~....########",
        "T....#......~~~~~~....#......T",
        "#######.....~~~~~~....#......T",
        "T.....#........~~~....#......T",
        "T.....#........~~~....#......T",
        "T.....#########===#####......T",
        "T..............~~~...........T",
        "T..............~~~...........T",
        "TT.............~~~..........TT",
        "TTTTTTTTTTTTTTT~~~TTTTTTTTTTTT",
        "TTTTTTTTTTTTTTT~~~TTTTTTTTTTTT",
    ], seed=2)
    ground(s)
    s.exit("west", 9, "cave/route_2", default=True)
    s.exit("east", 7, "volcano/village")
    s.field(CRACKS, 19.8, 10.0, 1.8, 2.0)
    s.field(CRACKS, 10.4, 5.0, 1.8, 2.2)

    border(s)
    s.deck("bridge_charred_h", 15, 12, 3)
    s.put_all(("signpost_charred", 4.4, 8.8), ("signpost_charred", 23.6, 6.8), ("signpost_charred", 13.8, 11.8))
    s.put("items/potion", 7.8, 4.5, "potion_1")
    s.put_all(("pillar_ruined", 4.0, 4.6), ("rock_magma", 6.6, 5.2))
    s.put("items/pokeball", 24.8, 4.3, "pokeball_1")
    s.put_all(("obsidian_left_large", 21.3, 4.5), ("obsidian_right_small", 25.3, 5.1))
    s.put_all(("tree_dead_large", 9.0, 8.6), ("tree_dead_small", 4.6, 11.6), ("tree_dead_large", 9.6, 15.0),
              ("tree_dead_right", 25.6, 11.0), ("tree_dead_left", 20.6, 15.2), ("rock_spire_right", 17.8, 5.4), ("rock_spire", 5.8, 14.9),
              room=1.1)
    s.taken.append((17.9, 4.4, 1.2))
    s.put("log_charred_vertical_long", 12.0, 11.2)
    s.group({"cactus_spiny": 1}, 3.4, 13.0, 4, 1.2, gap=0.9)
    s.group(CRYSTALS, 25.4, 13.2, 7, 1.5, gap=0.9)
    s.group(VENTS, 12.0, 14.1, 4, 1.1, gap=0.95)
    s.group({**SCRUB, "fern_scorched": 6}, 10.0, 10.4, 5, 1.1, gap=0.75)
    s.group(OBSIDIAN, 17.6, 3.4, 4, 1.1, gap=0.9)
    s.wild("slugma_1", "slugma", 10.6, 7.6, (9, 11))
    s.wild("slugma_2", "slugma", 19.6, 9.8, (9, 11), ambush=1.5)
    s.wild("numel_1", "numel", 7.6, 13.6, (9, 11))
    s.wild("houndour_1", "houndour", 24.2, 9.2, (9, 10))        # two of a pack
    s.wild("houndour_2", "houndour", 26.8, 9.0, (9, 11))
    s.wild("magmar_1", "magmar", 18.9, 6.9, (11, 12))
    s.wild("camerupt_1", "camerupt", 22.8, 13.8, (12, 14))
    s.scatter(SINGLE, 18, room=1.0)
    return s


def village() -> Scenery:
    s = Scenery("volcano/village", "Ashen Ruins", "volcano", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT.........PPPPPPPP.........TT",
        "T..........PPPPPPPP..........T",
        "T..........PPPPSPPP..........T",
        "T..............#.............T",
        "T..........########..........T",
        "T..........########..........T",
        "T..........########..........T",
        "##############################",
        "T..........########..........T",
        "T..~~~.....########.....~~~..T",
        "T.~~~~~................~~~~~.T",
        "T.~~~~~................~~~~~.T",
        "T..~~~..................~~~..T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=7)
    ground(s)
    s.exit("west", 9, "volcano/route_1", default=True)
    s.exit("east", 9, "volcano/route_2")
    s.field(CRACKS, 5.0, 10.9, 2.6, 0.9)
    s.field(CRACKS, 25.0, 10.9, 2.6, 0.9)

    border(s)
    # What is left of a town: the square, its gate to the shrine, and walls. People live and camp among them.
    s.gate("ruin_arch", 15.5, 6.2, ARCH)
    s.put_all(("ruin_wall", 12.7, 6.2), ("ruin_wall", 18.4, 6.2), ("pillar_ruined", 11.5, 8.4), ("pillar_ruined", 18.5, 8.4),
              ("pillar_ruined", 11.5, 11.4), ("pillar_ruined", 18.5, 11.4), room=0.8)
    s.put("props/countryside/campfire", 15.0, 10.9, "fire", room=0.9)
    s.put_all(("log_charred_vertical", 13.8, 11.2), ("log_charred_vertical", 16.2, 11.2), ("log_charred_across", 15.0, 11.9), room=0.6)
    s.put_all(("ruin_wall", 5.0, 5.6), ("ruin_wall", 8.0, 5.2), ("ruin_wall", 22.2, 5.2), ("ruin_wall", 25.2, 5.6),
              ("ruin_wall", 12.0, 14.0), ("ruin_wall", 18.4, 14.2), room=1.0)
    s.put_all(("house_ash_small", 4.5, 7.8), ("house_blood_wide", 7.9, 7.9), ("house_ochre_tall", 22.0, 7.8), ("hut_lava_dome", 25.2, 7.8),
              ("tent_crimson_large", 10.0, 13.5), ("tent_ash_small", 8.1, 13.9), ("props/countryside/tent", 20.8, 13.4),
              room=1.2)
    s.put_all(("props/cave/crate", 6.0, 8.0), ("props/cave/crate", 23.6, 7.4), ("log_pile_charred", 10.2, 7.7),
              ("props/cave/barrel", 26.7, 7.6), ("props/cave/crate", 22.0, 13.3), ("props/cave/torch_standing", 13.6, 5.8),
              ("props/cave/torch_standing", 17.4, 5.8), ("signpost_charred", 3.0, 8.8), ("signpost_charred", 27.0, 8.8), room=0.5)
    # The shrine.
    s.put_all(("pillar_ruined", 13.8, 3.6), ("pillar_ruined", 17.2, 3.6), ("crystal_lava_large", 15.5, 3.2),
              ("obsidian_left_small", 12.4, 3.4), ("obsidian_right_small", 18.4, 3.4), room=0.6)
    s.put("items/pokeball", 15.5, 3.9, "pokeball_1")
    s.group(VENTS, 15.4, 13.9, 4, 1.0, gap=0.95)
    s.group(OBSIDIAN, 2.9, 3.6, 3, 0.8, gap=0.75)
    s.group({"fire_flowers": 1}, 26.4, 3.7, 4, 1.0, gap=0.75)
    s.group({"mushrooms_ember": 1}, 21.0, 3.2, 4, 0.9, gap=0.6)
    s.wild("slugma_1", "slugma", 7.7, 12.0, (9, 11))
    s.wild("slugma_2", "slugma", 22.4, 14.7, (9, 11))
    s.wild("numel_1", "numel", 21.8, 11.6, (9, 11))
    s.wild("houndour_1", "houndour", 6.6, 3.7, (9, 11))
    s.wild("houndoom_1", "houndoom", 9.2, 3.5, (11, 12))
    s.scatter(SINGLE, 8, room=1.0)
    return s


def route_2() -> Scenery:
    s = Scenery("volcano/route_2", "Heart of Fire", "volcano", [
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TT...#############..........TT",
        "T....#.........~~=~..........T",
        "T....#......~~~~~=~~~~.......T",
        "T....#....~~~~~~~=~~~~~~.....T",
        "T....#...~~~~~~~~=~~~~~~~....T",
        "T....#..~~~~~~~..#..~~~~~~...T",
        "T....#..~~~~~~~.###.~~~~~~...T",
        "########=======####.~~~~~~...T",
        "T.......~~~~~~~.....~~~~~~...T",
        "T........~~~~~~~~~~~~~~~~....T",
        "T.........~~~~~~~~~~~~~~.....T",
        "T...........~~~~~~~~~~.......T",
        "T..............~~~~..........T",
        "TT..........................TT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
        "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    ], seed=4)
    ground(s)
    s.exit("west", 9, "volcano/village", default=True)
    s.field(CRACKS, 25.6, 14.0, 2.2, 1.4)
    s.field(CRACKS, 4.0, 13.6, 2.4, 1.6)

    border(s, tree_ember=1)
    # Two ways over the lava to the island in the middle.
    s.deck("bridge_charred_h", 8, 9, 7)
    s.deck("bridge_charred_v", 17, 3, 4, down=True)
    s.put("items/pokeball", 18.4, 8.6, "pokeball_1")
    s.put("items/potion", 19.4, 10.5, "potion_1")
    s.put_all(("pillar_ruined", 15.6, 8.0), ("pillar_ruined", 19.5, 8.0), ("crystal_lava_large", 19.4, 9.4), room=0.6)
    s.put_all(("signpost_charred", 6.6, 8.8), ("signpost_charred", 13.6, 3.8))
    s.put_all(("tree_ember", 3.2, 6.6), ("tree_dead_small", 7.2, 6.6), ("tree_dead_right", 8.0, 14.6), ("rock_spire_left", 24.8, 3.6),
              ("tree_ember", 21.8, 3.4), ("basalt_left", 3.4, 12.0), ("basalt_right", 22.4, 15.4), ("log_charred_vertical_long", 3.2, 3.7), room=1.1)
    s.group(CRYSTALS, 26.8, 4.4, 5, 1.2, gap=0.9)
    s.group(CRYSTALS, 11.2, 14.2, 5, 1.1, gap=0.9)
    s.group(OBSIDIAN, 26.8, 11.0, 4, 1.1, gap=0.9)
    s.group(VENTS, 5.0, 14.0, 4, 1.1, gap=0.95)
    s.group({**SCRUB, "bush_ember": 5}, 8.6, 4.0, 5, 1.1, gap=0.75)
    s.wild("slugma_1", "slugma", 6.6, 11.8, (10, 12))
    s.wild("numel_1", "numel", 24.2, 13.6, (10, 12))
    s.wild("houndour_1", "houndour", 8.4, 5.9, (10, 11))
    s.wild("houndour_2", "houndour", 25.8, 6.0, (10, 11))
    s.wild("houndoom_1", "houndoom", 23.4, 4.6, (12, 13), ambush=1.5)
    s.wild("magmar_1", "magmar", 26.4, 8.4, (11, 13))
    # On the island in the middle of the fire.
    s.wild("charizard_1", "charizard", 16.6, 10.0, (16, 16), room=1.2, home=1)
    s.scatter(SINGLE, 16, room=1.0)
    return s


SCENES = {"volcano/route_1": route_1, "volcano/village": village, "volcano/route_2": route_2}
