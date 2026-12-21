"""The cave's sceneries. What the characters of a blueprint mean: painter.py. Rooms are cut into solid rock (R)."""
from .painter import Scenery
from .residents import EVERYWHERE

# Who lives here: rarity, levels, maps.
WILD = {
    "zubat": ("common", (7, 9), EVERYWHERE),
    "geodude": ("common", (7, 10), EVERYWHERE),
    "aron": ("common", (7, 10), EVERYWHERE),
    "graveler": ("uncommon", (9, 11), ("route_1", "route_2")),
    "lairon": ("uncommon", (9, 11), ("village", "route_2")),
    "aggron": ("rare", (12, 13), ("route_2",)),
    "onix": ("ultra rare", (14, 14), ("route_1",)),
}

CRYSTALS = {"crystal_blue_small": 2, "crystal_purple": 1, "crystal_turquoise": 2, "crystal_purple_left_large": 1,
            "crystal_purple_right_large": 1, "crystal_turquoise_left": 2, "crystal_turquoise_right": 2,
            "crystal_blue_left_small": 2, "crystal_blue_right_small": 2}
# Each scene adds what grows only there.
MUSHROOMS = {"mushrooms_small": 4, "mushroom_glow": 4, "cave_plant": 2}
ROCKS = {"rock_formation_large": 1, "rock_formation_medium": 3, "stalagmite_large": 2, "stalagmite_small": 2, "rock_cave_small": 2,
         "stalagmite_left_large": 2, "stalagmite_right_large": 2, "stalagmite_left_small": 2, "stalagmite_right_small": 2}
SINGLE = {"rock_cave_small": 6, "stalagmite_small": 1, "stalagmite_left_small": 1, "stalagmite_right_small": 1, "rock_formation_medium": 1,
          "mushrooms_small": 1}  # here and there
SIGN = "props/countryside/signpost"  # the cave's art has none
SUPPORT = ((-24, -14), (14, 24))    # px of the posts of mine_support from its middle


def ground(scene: Scenery):
    scene.ground_variants = {0: 30, 1: 12, 2: 12, 3: 3, 4: 3, 5: 5, 30: 3, 39: 6, 40: 3, 57: 1, 66: 3, 71: 4}
    scene.path_variants = {19: 6, 6: 3, 7: 3, 8: 2, 31: 2}
    scene.water_variants = {59: 10, 63: 4, 64: 2, 65: 2}


def torches(scene: Scenery, *places: tuple):
    """On the face of the rock: (x, the row of the face)."""
    for x, row in places:
        scene.put("torch_wall", x, row + 1.2, room=0.4)


def route_1() -> Scenery:
    s = Scenery("cave/route_1", "Echo Tunnel", "cave", [
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRR....RR",
        "RRRRRRRRRRRR..........RR....RR",
        "RRRRRRRRRRRR.....~~~~.RR....RR",
        "RRRRRRRRRRRR.....~~~~.RR....RR",
        ".........RRR......~~~.........",
        "..............................",
        "##############################",
        "................#.............",
        ".........RRR....#.............",
        "RRRRRRRRRRRRRR..#.....RRRRRRRR",
        "RRRRRRRRRRRRRR..#.RRRRRRRRRRRR",
        "RRRR.DDDDDD.....#.RRRRRRRRRRRR",
        "RRRR.DDDDDD######.RRRRRRRRRRRR",
        "RRRR.DDDDDD.......RRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
    ], seed=2)
    ground(s)
    s.exit("west", 8, "countryside/route_2", default=True)
    s.exit("east", 8, "cave/village")

    torches(s, (2.5, 5), (6.5, 5), (13.5, 2), (20.5, 2), (26.0, 1), (5.5, 12), (9.5, 12))
    s.put_all((SIGN, 3.0, 7.8), (SIGN, 14.8, 7.8), (SIGN, 27.0, 7.8))
    s.gate("mine_support", 16.5, 12.9, SUPPORT)
    s.put_all(("minecart", 6.4, 14.7), ("crate", 5.0, 14.0), ("crate", 5.7, 13.9), ("barrel", 4.8, 14.9), ("lantern", 8.2, 13.9),
              ("timber_pile", 9.8, 14.0), ("timber_vertical_long", 7.9, 15.8), ("timber_across", 9.3, 15.7),
              ("lantern", 10.6, 9.9), room=0.6)
    s.put("items/pokeball", 27.4, 2.9, "pokeball_1")
    s.put("items/potion", 5.0, 15.6, "potion_1")
    s.taken.append((27.4, 3.5, 1.8))      # nothing before the ball
    s.put("crystal_turquoise_left", 25.2, 4.9)
    s.group(CRYSTALS, 25.8, 3.8, 6, 1.4, gap=0.85)
    s.group({**MUSHROOMS, "mushrooms_violet": 5, "moss_mound": 2}, 20.0, 11.0, 9, 1.4, gap=0.45)
    s.group({**MUSHROOMS, "mushrooms_violet": 2, "moss_mound": 3}, 2.4, 10.2, 5, 1.0, gap=0.45)
    s.group({"bellflower_blue": 1}, 21.3, 6.2, 3, 0.9, gap=0.6)
    s.group(ROCKS, 13.4, 4.6, 5, 1.1, gap=0.9)
    s.group(ROCKS, 27.4, 10.4, 3, 0.9, gap=0.9)
    s.flyer("zubat_1", "zubat", 7.6, 6.9, (7, 8))
    s.flyer("zubat_2", "zubat", 25.4, 7.2, (7, 9))
    s.wild("geodude_1", "geodude", 14.6, 10.8, (7, 9))
    s.wild("geodude_2", "geodude", 24.6, 10.0, (7, 9), ambush=1.5)
    s.wild("aron_1", "aron", 5.8, 10.4, (7, 9))
    s.wild("graveler_1", "graveler", 13.2, 15.6, (9, 10))
    # The chamber with the pool is its own: it is 2.6 tiles long.
    s.wild("onix_1", "onix", 15.4, 6.2, (14, 14), room=1.8, home=1)
    s.scatter(SINGLE, 14, room=0.9)
    return s


def village() -> Scenery:
    s = Scenery("cave/village", "Lantern Camp", "cave", [
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRR.................RRRRRRR",
        "RRRRRR.................RRRRRRR",
        "RR........DDDDDDDDD.........RR",
        "RR......DDDDDDDDDDDDD.......RR",
        ".......DDDDDDDDDDDDDDD........",
        "#######DDDDDDDDDDDDDDD.#######",
        ".......DDDDDDDDDDDDDDD........",
        "RR......DDDDDDDDDDDDD.......RR",
        "RR........DDDDDDDDD..~~~~~..RR",
        "RR...................~~~~~..RR",
        "RRRRR......RRRR......~~~~~..RR",
        "RRRRR......RRRR.............RR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
    ], seed=3)
    ground(s)
    s.exit("west", 8, "cave/route_1", default=True)
    s.exit("east", 8, "cave/route_2")

    s.put_all((SIGN, 4.2, 10.0), (SIGN, 25.8, 10.0))
    # The miners' camp: tents, shacks and a house of rock around one fire.
    s.put("props/countryside/campfire", 14.5, 8.8, "fire", room=1.0)
    s.put_all(("timber_vertical", 13.2, 9.1), ("timber_vertical", 15.8, 9.1), ("timber_across", 14.5, 10.0), room=0.6)
    s.put_all(("tent_blue_large", 9.6, 5.9), ("house_rock", 14.6, 5.4), ("props/countryside/tent", 19.4, 5.9),
              ("props/countryside/tent", 9.0, 12.0), ("tent_red_small", 18.4, 12.2), ("shack_tin_small", 4.4, 7.2),
              ("shack_miner", 24.4, 7.2), room=1.2)
    torches(s, (8.0, 2), (12.0, 2), (17.0, 2), (21.0, 2), (3.5, 4), (25.5, 4))
    s.put_all(("torch_standing", 2.6, 7.7), ("torch_standing", 2.6, 10.0), ("torch_standing", 27.4, 7.7),
              ("torch_standing", 27.4, 10.0), ("lantern", 11.6, 6.0), ("lantern", 16.7, 5.6), ("lantern", 11.0, 12.0),
              ("lantern", 20.4, 12.4), room=0.5)
    # Stores and carts.
    s.put_all(("crate", 21.6, 4.2), ("crate", 22.3, 4.1), ("crate", 21.9, 4.8), ("timber_pile", 20.3, 4.5), ("barrel", 7.0, 4.3),
              ("barrel", 7.6, 4.1), ("crate", 6.6, 4.9), ("minecart", 6.2, 6.9), ("minecart", 26.5, 6.7), ("minecart", 6.4, 13.6),
              ("crate", 7.8, 14.2), ("timber_vertical_long", 9.2, 14.7), room=0.5)
    s.put("items/potion", 5.6, 14.4, "potion_1")
    s.group(CRYSTALS, 3.4, 12.0, 4, 1.0, gap=0.85)
    s.group({**MUSHROOMS, "mushrooms_pink_left": 5, "mushrooms_pink_right": 5}, 25.0, 14.4, 6, 1.1, gap=0.45)
    s.group({**MUSHROOMS, "mushrooms_pink_left": 3, "mushrooms_pink_right": 3}, 16.6, 14.0, 5, 0.9, gap=0.45)
    s.flyer("zubat_1", "zubat", 11.8, 4.5, (7, 9))
    s.wild("geodude_1", "geodude", 19.4, 14.3, (7, 9))
    s.wild("aron_1", "aron", 5.6, 11.6, (7, 9))
    s.wild("aron_2", "aron", 27.0, 12.2, (8, 10))
    s.wild("lairon_1", "lairon", 23.6, 10.6, (9, 10))
    s.scatter(SINGLE, 8, room=0.9)
    return s


def route_2() -> Scenery:
    s = Scenery("cave/route_2", "Crystal Hollow", "cave", [
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRR........RRRRRRRRRRRRRRRR",
        "RRRRRR........RRRR............",
        "RRRRRR........RRRR############",
        "..............RRRR#...........",
        "..............RRRR#...........",
        "###########...RRRR#.....RRRRRR",
        "..........#...RRRR#..~~.RRRRRR",
        "..........#...RRRR#..~~.RRRRRR",
        "RRRRRR....#.......#..~~.RRRRRR",
        "RRRRRR....#########..~~.RRRRRR",
        "RRRRRR...............~~.RRRRRR",
        "RRRRRR..................RRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRR",
    ], seed=5)
    ground(s)
    s.exit("west", 8, "cave/village", default=True)
    s.exit("east", 5, "volcano/route_1")

    torches(s, (3.0, 5), (7.0, 2), (12.6, 2), (15.0, 10), (20.0, 3), (26.0, 3))
    s.put_all((SIGN, 5.4, 7.8), (SIGN, 27.0, 4.8))
    s.put("items/pokeball", 7.0, 3.9, "pokeball_1")
    s.put("items/potion", 13.0, 14.4, "potion_1")
    s.put_all(("lantern", 11.6, 13.7), ("lantern", 17.4, 11.8), ("minecart", 2.4, 7.4), ("crate", 4.0, 7.2), room=0.6)
    s.put("mushroom_giant", 7.6, 14.3, room=1.2)
    s.taken.append((8.0, 13.2, 1.4))
    s.group({**CRYSTALS, "crystal_rose_left": 2, "crystal_rose_right": 2}, 10.0, 4.8, 12, 2.4, gap=0.9)
    s.group({"crystal_rose_left": 1, "crystal_rose_right": 1, "crystal_blue_left_small": 1}, 20.8, 14.2, 4, 1.2, gap=0.9)
    s.group({**MUSHROOMS, "fern_glow": 4, "grass_glow": 4}, 8.4, 13.4, 9, 1.4, gap=0.45)
    s.group({**MUSHROOMS, "fern_glow": 4, "grass_glow": 4}, 27.0, 7.2, 5, 1.0, gap=0.45)
    s.group(ROCKS, 12.6, 9.4, 4, 1.0, gap=0.9)
    s.group(ROCKS, 22.4, 7.8, 3, 0.8, gap=0.9)
    s.flyer("zubat_1", "zubat", 8.6, 7.0, (8, 9))
    s.flyer("zubat_2", "zubat", 15.6, 11.9, (8, 9))
    s.wild("geodude_1", "geodude", 25.0, 6.8, (8, 10))
    s.wild("aron_1", "aron", 8.2, 10.4, (8, 10))
    s.wild("aron_2", "aron", 12.6, 7.0, (8, 10))
    s.wild("graveler_1", "graveler", 3.6, 10.6, (10, 11))
    s.wild("lairon_1", "lairon", 20.2, 9.2, (10, 11), ambush=1.5)
    s.wild("aggron_1", "aggron", 16.4, 14.5, (12, 13))
    s.scatter(SINGLE, 14, room=0.9)
    return s


SCENES = {"cave/route_1": route_1, "cave/village": village, "cave/route_2": route_2}
