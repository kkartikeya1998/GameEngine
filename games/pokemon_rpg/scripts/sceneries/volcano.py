"""The volcano's sceneries. What the characters of a blueprint mean: painter.py. Its water is lava."""
from .painter import Scenery

TREES = {"rock_spire": 4, "pillar_basalt": 3, "rock_volcanic_large": 2, "tree_dead_large": 3}
LOW = {"rock_volcanic_large": 3, "rock_volcanic_medium": 1, "stump_burnt": 1}   # where something tall would hide a path
CRYSTALS = {"crystal_lava_large": 2, "crystal_lava_small": 3}
OBSIDIAN = {"obsidian_large": 2, "obsidian_small": 3}
SCRUB = {"bush_scorched_large": 2, "bush_scorched_small": 3, "stump_burnt": 1}
VENTS = {"vent_large": 1, "vent_small": 2}
SINGLE = {"rock_volcanic_small": 6, "rock_volcanic_medium": 3, "bush_scorched_small": 1, "rock_magma": 1}  # here and there
CRACKS = {70: 1, 71: 1, 39: 2, 5: 3}
ARCH = ((-27, -14), (11, 28))   # px of the piers of ruin_arch from its middle


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 25, 2: 25, 3: 3, 4: 3, 5: 2, 39: 4, 40: 5}
    scene.path_variants = {19: 6, 6: 3, 7: 3, 8: 2, 31: 2}
    scene.water_variants = {59: 12, 63: 3, 65: 3, 66: 1}


def border(scene: Scenery):
    scene.forest(TREES, LOW, across=1.15, down=0.8)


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
    s.put_all(("obsidian_large", 21.0, 4.5), ("obsidian_small", 25.4, 5.1))
    s.put_all(("tree_dead_large", 9.0, 8.6), ("tree_dead_small", 3.0, 12.4), ("tree_dead_large", 9.6, 15.0),
              ("tree_dead_small", 25.8, 10.6), ("tree_dead_large", 20.6, 15.2), ("rock_spire", 17.8, 5.4), ("rock_spire", 4.2, 14.8),
              room=1.1)
    s.group(CRYSTALS, 25.4, 13.6, 7, 1.4, gap=0.75)
    s.group(VENTS, 12.0, 14.1, 4, 1.1, gap=0.95)
    s.group(SCRUB, 10.0, 10.4, 5, 1.1, gap=0.75)
    s.group(OBSIDIAN, 17.6, 3.4, 4, 1.0, gap=0.75)
    s.wild("charmander_1", "charmander", 9.6, 13.4, (9, 11))
    s.wild("charmander_2", "charmander", 19.8, 9.8, (9, 11), ambush=1.5)
    s.wild("charmeleon_1", "charmeleon", 25.6, 9.0, (9, 10))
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
    # What is left of a town: the square, its gate to the shrine, and walls. People camp among them.
    s.gate("ruin_arch", 15.5, 6.2, ARCH)
    s.put_all(("ruin_wall", 12.7, 6.2), ("ruin_wall", 18.4, 6.2), ("pillar_ruined", 11.5, 8.4), ("pillar_ruined", 18.5, 8.4),
              ("pillar_ruined", 11.5, 11.4), ("pillar_ruined", 18.5, 11.4), room=0.8)
    s.put("props/countryside/campfire", 15.0, 10.9, "fire", room=0.9)
    s.put_all(("props/countryside/log_seat", 13.6, 10.9), ("props/countryside/log_seat", 16.4, 10.9), room=0.6)
    s.put_all(("ruin_wall", 5.0, 5.6), ("ruin_wall", 8.0, 5.2), ("ruin_wall", 22.2, 5.2), ("ruin_wall", 25.2, 5.6),
              ("ruin_wall", 12.0, 14.0), ("ruin_wall", 18.4, 14.2), room=1.0)
    s.put_all(("props/countryside/tent", 5.0, 7.8), ("props/countryside/tent", 8.2, 7.6), ("props/countryside/tent", 22.0, 7.6),
              ("props/countryside/tent", 25.2, 7.8), ("props/countryside/tent", 9.4, 13.4), ("props/countryside/tent", 20.8, 13.4),
              room=1.2)
    s.put_all(("props/cave/crate", 6.5, 7.6), ("props/cave/crate", 23.6, 7.4), ("props/cave/barrel", 9.7, 7.4),
              ("props/cave/barrel", 26.7, 7.6), ("props/cave/crate", 8.0, 13.3), ("props/cave/torch_standing", 13.6, 5.8),
              ("props/cave/torch_standing", 17.4, 5.8), ("signpost_charred", 3.0, 8.8), ("signpost_charred", 27.0, 8.8), room=0.5)
    # The shrine.
    s.put_all(("pillar_ruined", 13.8, 3.6), ("pillar_ruined", 17.2, 3.6), ("crystal_lava_large", 15.5, 3.2),
              ("obsidian_small", 12.4, 3.4), ("obsidian_small", 18.2, 3.4), room=0.6)
    s.put("items/pokeball", 15.5, 3.9, "pokeball_1")
    s.group(VENTS, 15.4, 13.9, 4, 1.0, gap=0.95)
    s.group(OBSIDIAN, 2.9, 3.6, 3, 0.8, gap=0.75)
    s.group(SCRUB, 26.6, 3.6, 4, 0.9, gap=0.75)
    s.wild("charmander_1", "charmander", 22.4, 14.8, (9, 11))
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

    border(s)
    # Two ways over the lava to the island in the middle.
    s.deck("bridge_charred_h", 8, 9, 7)
    s.deck("bridge_charred_v", 17, 3, 4, down=True)
    s.put("items/pokeball", 18.4, 8.6, "pokeball_1")
    s.put("items/potion", 19.4, 10.5, "potion_1")
    s.put_all(("pillar_ruined", 15.6, 8.0), ("pillar_ruined", 19.5, 8.0), ("crystal_lava_large", 19.4, 9.4), room=0.6)
    s.put_all(("signpost_charred", 6.6, 8.8), ("signpost_charred", 13.6, 3.8))
    s.put_all(("tree_dead_large", 3.2, 6.4), ("tree_dead_small", 7.2, 6.6), ("tree_dead_large", 8.0, 14.6), ("rock_spire", 24.8, 3.6),
              ("tree_dead_small", 21.6, 3.2), ("rock_spire", 3.4, 12.0), ("pillar_basalt", 22.4, 15.4), room=1.1)
    s.group(CRYSTALS, 26.8, 4.4, 5, 1.0, gap=0.75)
    s.group(CRYSTALS, 11.6, 14.6, 5, 0.9, gap=0.75)
    s.group(OBSIDIAN, 26.8, 11.0, 4, 1.0, gap=0.75)
    s.group(VENTS, 5.0, 14.0, 4, 1.1, gap=0.95)
    s.group(SCRUB, 8.6, 3.6, 5, 1.1, gap=0.75)
    s.wild("charmander_1", "charmander", 6.4, 12.0, (10, 12))
    s.wild("charmeleon_1", "charmeleon", 24.6, 13.6, (9, 11), ambush=1.5)
    s.wild("charizard_1", "charizard", 16.6, 10.4, (12, 14))
    s.flyer("fearow_1", "fearow", 20.6, 5.4, (10, 12))
    s.scatter(SINGLE, 16, room=1.0)
    return s


SCENES = {"volcano/route_1": route_1, "volcano/village": village, "volcano/route_2": route_2}
