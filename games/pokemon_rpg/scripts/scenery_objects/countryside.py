"""New objects of the countryside."""
from . import houses as H
from .draw import STONE, WOOD, Art, curve, ellipse, noise, ramp, rect, rnd, tone
from .parts import DAISY, FRESH, LEAF, MOSSY, TULIP, Items, flowers, fronds, fruit, log_down, stones, tree, tree_branched

ITEMS = Items()

AUTUMN = ramp("4a2430 74342e a44c30 cc6e34 e8983e f6c25a")
AUTUMN_LINE = "3c2428"
ROCK = STONE[1:]
BLOSSOM = ramp("5a3452 86486c b46a8c dc94ac f2bccb fce2e4")


# ---- standing stones ----

@ITEMS.of("stones")
def standing_stone_left_large(): return stones([(10, 21, 12, -6, 4), (0, 44, 18, -17, 1)], ROCK, tufts=((-9, 1), (15, 2)))


@ITEMS.of("stones")
def standing_stone_right_large(): return stones([(-10, 18, 12, 6, 8), (1, 42, 20, 16, 5)], ROCK, tufts=((12, 3), (-15, 4)))


@ITEMS.of("stones")
def standing_stone_left_small(): return stones([(0, 25, 14, -10, 11)], ROCK, tufts=((7, 5),))


@ITEMS.of("stones")
def standing_stone_right_small(): return stones([(0, 23, 13, 9, 14)], ROCK, tufts=((-7, 6),))


# ---- houses ----

def plot(half):
    a = Art()
    a.shadow(half + 9, 8)
    return a


@ITEMS.of("houses")
def cottage_blue():
    a = plot(25)
    H.wall(a, 0, 0, 25, 26, "timber", 3)
    H.eaves_shadow(a, 0, 25, -23)
    H.door(a, -8, 0, rim=H.BRICK)
    H.window(a, 12, -14, box=True, seed=4)
    roof = H.roof_shape(0, -23, 33, 23, 40)
    a.paint(roof.keys(), H.shingles(roof, H.BLUE, 3))
    H.chimney(a, 14, -54, 12)
    return a


@ITEMS.of("houses")
def house_green_wide():
    a = plot(50)
    H.wall(a, 0, 0, 50, 28, "timber", 5)
    H.eaves_shadow(a, 0, 50, -25)
    H.door(a, 0, 0, rim=H.BRICK, wood=ramp("2c2c4a 3a4470 4c6496 6488b4"))
    for x, seed in ((-36, 1), (-20, 2), (20, 3), (36, 4)):
        H.window(a, x, -16, box=True, seed=seed)
    roof = H.roof_shape(0, -25, 58, 47, 48, dip=3.5)
    a.paint(roof.keys(), H.shingles(roof, H.GREEN, 8))
    H.chimney(a, 33, -66, 13)
    H.chimney(a, -36, -64, 10, wide=7)
    return a


@ITEMS.of("houses")
def house_gold_thatch():
    a = plot(33)
    H.wall(a, 0, 0, 33, 27, "stone", 9)
    H.eaves_shadow(a, 0, 33, -24)
    H.door(a, 9, 0, wood=ramp("26483c 346240 488042 649e46"))
    H.window(a, -15, -14, wide=11, box=True, seed=7)
    roof = H.roof_shape(0, -24, 42, 27, 46, dip=4, power=2.2, arch=0.22)
    a.paint(roof.keys(), H.thatch(roof, H.GOLD, 4, moss=0.05))
    H.chimney(a, -17, -63, 12)
    return a


@ITEMS.of("houses")
def house_plum_tall():
    a = plot(29)
    a.blocks(58, 22)
    H.wall(a, 0, -14, 30, 40, "timber", 6)
    a.paint(rect(-29, -25, 29, 0), H.bricks(H.BRICK, 2, moss=0.06))
    a.paint(rect(-30, -28, 30, -24), H.planks(WOOD[1:6], 4, 5))
    H.door(a, 0, 0, rim=H.BRICK)
    H.window(a, -17, -13, wide=7, high=7)
    H.window(a, 17, -13, wide=7, high=7)
    H.eaves_shadow(a, 0, 30, -51)
    for x, seed in ((-17, 5), (0, 6), (17, 8)):
        H.window(a, x, -40, wide=7, high=8, box=True, seed=seed)
    roof = H.roof_shape(0, -51, 38, 26, 38)
    a.paint(roof.keys(), H.shingles(roof, H.PLUM, 5))
    H.chimney(a, -14, -81, 13)
    return a


@ITEMS.of("houses")
def house_teal_gable():
    a = plot(33)
    H.wall(a, 0, 0, 32, 27, "timber", 7)

    def front(x, y):
        beam = abs(x + 0.5) < 2 or y >= -30 or abs(abs(x + 0.5) - 16) < 1.5
        if beam:
            return tone(WOOD[1:5], 0.6 + 0.3 * (rnd(x, y // 4, 2) - 0.5), x, y)
        return tone(H.PLASTER, 0.75 + 0.3 * (noise(x * 0.3, y * 0.3, 3) - 0.5), x, y)
    H.gable(a, 0, -26, 32, 37, H.TEAL, 4, front)
    H.window(a, 0, -39, wide=9, high=8)
    H.door(a, 0, 0, rim=H.BRICK)
    H.window(a, -20, -16, wide=9, box=True, seed=12)
    H.window(a, 20, -16, wide=9, box=True, seed=13)
    return a


# ---- logs ----

OAK = (WOOD[1:], ramp("804e3a a26a42 c48c52 deae70"))


@ITEMS.of("logs")
def log_vertical():
    a = Art()
    a.shadows |= rect(-9, -30, 10, -2) | ellipse(1, -2, 11, 4)
    log_down(a, 0, 33, 15, *OAK, seed=1, moss=(0.8, MOSSY))
    return a


@ITEMS.of("logs")
def log_vertical_long():
    a = Art()
    a.shadows |= rect(-9, -46, 10, -2) | ellipse(1, -2, 11, 4)
    log_down(a, 0, 50, 15, *OAK, seed=5, moss=(0.72, MOSSY))
    a.stroke([(5 + i, -27 - i * 0.7) for i in range(9)], 5, 4.6, OAK[0], WOOD[0])
    a.paint(ellipse(13.5, -33, 1.8, 2.4), OAK[1][2], None)
    return a


@ITEMS.of("logs")
def log_pile():
    a = Art()
    a.shadow(25, 6, 0, -2)
    for x, foot, seed in ((-15, 0, 1), (0, 0, 2), (15, 0, 3), (-7.5, -11, 4), (7.5, -11, 6)):
        log_down(a, x, 22, 15, *OAK, seed=seed, foot=foot, moss=(0.85, MOSSY))
    a.blocks(42, 14)
    return a


# ---- flora ----

@ITEMS.of("flora")
def tree_autumn():
    crown = [(0, -54, 16), (-16, -48, 14), (16, -47, 14), (-20, -35, 12), (20, -34, 12), (0, -38, 18), (-7, -26, 11), (8, -25, 11)]
    return tree(18, 13, crown, AUTUMN, 3, AUTUMN_LINE)[0]


@ITEMS.of("flora")
def tree_blossom():
    crown = [(-1, -50, 14), (-15, -42, 13), (15, -41, 12), (-1, -36, 15), (-10, -29, 9), (11, -29, 9)]
    a, shape = tree(20, 10, crown, BLOSSOM, 6, "42263a", ramp("42262e 523440 6e4a4c 8c6456 b08a70"))
    fruit(a, shape, 9, 5, (".w.", "wyw", ".w."), {"w": "fff6f4", "y": "fadc78"})
    for x, y in ((-20, -2), (-13, 2), (17, 1), (22, -3), (6, 3)):
        a.dots([(x, y), (x + 1, y)], "f2bccb")
    return a


@ITEMS.of("flora")
def tree_apple():
    a, shape = tree(17, 11, [(0, -44, 15), (-14, -36, 13), (14, -35, 13), (0, -29, 15)], LEAF, 9)
    fruit(a, shape, 8, 3, ("rrr", "rrd", ".d."), {"r": "d84c4a", "d": "982f3c"})
    return a


@ITEMS.of("flora")
def tree_poplar():
    return tree(14, 7, [(0, -80, 6), (0, -70, 9), (-1, -58, 11.5), (1, -46, 13), (0, -34, 13), (-1, -23, 11)], LEAF, 12, shadow=16)[0]


@ITEMS.of("flora")
def tree_birch():
    crown = [(0, -59, 12), (-10, -50, 11), (10, -49, 11), (0, -42, 13), (-5, -33, 8), (7, -33, 8)]
    a, _ = tree(30, 7, crown, FRESH, 15, "2c3a2d", ramp("585a68 98a0a8 ccd0cc e8e8dc f8f6ec"), 15)
    for y, x, n in ((-4, -3, 3), (-9, 0, 3), (-14, -3, 2), (-19, 1, 2), (-23, -2, 3)):
        a.dots([(x + i, y) for i in range(n)], "3c3a46")
    return a


# ---- trees with leaves on their side branches ----

CROWN = [(1, -72, 12), (-11, -64, 11), (13, -63, 11), (1, -57, 14)]
BUNCH = [(0, -8, 8), (-7, -3, 7), (6, -3, 7)]
SMALL = [(0, -6, 7), (-5, -2, 5.5), (5, -2, 5.5)]


@ITEMS.of("flora")
def tree_round_branch():
    return tree_branched(48, 11, CROWN, [(16, (-23, -32), BUNCH)], LEAF, 4, shadow=26)[0]


@ITEMS.of("flora")
def tree_round_branches():
    return tree_branched(50, 11, CROWN, [(14, (24, -28), BUNCH), (22, (-22, -40), SMALL)], LEAF, 8, shadow=27)[0]


@ITEMS.of("flora")
def tree_autumn_branches():
    crown = [(x * 1.1, y - 2, r * 1.08) for x, y, r in CROWN]
    return tree_branched(50, 12, crown, [(15, (-25, -30), BUNCH), (24, (24, -41), SMALL)], AUTUMN, 3, AUTUMN_LINE, shadow=28)[0]


@ITEMS.of("flora")
def tree_blossom_branch():
    bark = ramp("42262e 523440 6e4a4c 8c6456 b08a70")
    a, *leaves = tree_branched(48, 9, CROWN, [(17, (22, -33), BUNCH)], BLOSSOM, 6, "42263a", bark, 24)
    for shape, count in zip(leaves, (7, 3)):
        fruit(a, shape, count, 5, (".w.", "wyw", ".w."), {"w": "fff6f4", "y": "fadc78"})
    for x, y in ((-18, -2), (-11, 3), (15, 2), (23, -2), (28, 1), (5, 4)):
        a.dots([(x, y), (x + 1, y)], "f2bccb")
    return a


@ITEMS.of("flora")
def tree_apple_branches():
    a, *leaves = tree_branched(46, 11, [(x, y + 3, r) for x, y, r in CROWN], [(13, (-24, -27), BUNCH), (20, (23, -36), BUNCH)], LEAF, 9, shadow=27)
    for i, (shape, count) in enumerate(zip(leaves, (6, 3, 3))):
        fruit(a, shape, count, 3 + i, ("rrr", "rrd", ".d."), {"r": "d84c4a", "d": "982f3c"})
    return a


@ITEMS.of("flora")
def tree_birch_branch():
    crown = [(0, -74, 11), (-9, -66, 10), (9, -65, 10), (0, -58, 12)]
    a, *_ = tree_branched(50, 7, crown, [(22, (-19, -39), SMALL)], FRESH, 15, "2c3a2d", ramp("585a68 98a0a8 ccd0cc e8e8dc f8f6ec"), 18)
    for y, x, n in ((-4, -3, 3), (-9, 0, 3), (-14, -3, 2), (-20, 1, 2), (-29, -1, 3), (-35, -3, 2), (-41, 0, 3)):
        a.dots([(x + i, y) for i in range(n)], "3c3a46")
    return a


@ITEMS.of("flora")
def bush_autumn():
    a = Art()
    a.shadow(17, 4)
    a.ball([(-9, -8, 8.5), (8, -8, 9), (0, -13, 9.5)], AUTUMN, 2, AUTUMN_LINE)
    return a


@ITEMS.of("flora")
def bush_blueberry():
    a = Art()
    a.shadow(15, 4)
    shape = a.ball([(-7, -8, 8), (8, -7, 7.5), (0, -11, 9)], FRESH, 7)
    fruit(a, shape, 8, 2, ("bb", "bd"), {"b": "6c80d8", "d": "3c4690"}, 6)
    return a


@ITEMS.of("flora")
def flowers_white():
    places = ((0, -5), (-8, -3), (8, -2), (-3, 1), (4, 2))
    return flowers(places, DAISY, {"k": "6a7088", "w": "ffffff", "y": "fadc78", "s": "c2c6d2"}, 1)


@ITEMS.of("flora")
def flowers_mixed():
    return flowers(((-2, -5), (6, -4), (-9, -2), (10, 0), (2, 1), (-5, 2)), DAISY,
                   {"k": ("702c40", "8a5a28", "46305c"), "w": ("e86a6a", "fac84e", "a486d6"), "y": "fff6e4",
                    "s": ("b8404c", "d8923c", "7454a4")}, 5, 8)


@ITEMS.of("flora")
def tulips():
    return flowers(((0, -4), (-8, -3), (8, -3), (-4, 1), (4, 2)), TULIP,
                   {"k": ("702c40", "6e3a5c", "8a5a28"), "p": ("e86a6a", "f2a0c0", "fac84e"), "d": ("b8404c", "c46c96", "d8923c")}, 9, 10)


@ITEMS.of("flora")
def sunflowers():
    a = Art()
    a.shadow(14, 3.5)
    head = ("..kkkkk..", ".kykykyk.", "kyyyyyyok", "kkybbbykk", "kyybnbyok", "kkybbbokk", "kyyyyyook", ".kokokok.", "..kkkkk..")
    for x, high in ((0, 31), (-9, 23), (8, 25)):
        a.stroke([(x, -s) for s in range(high)], 2.2, 2, FRESH[1:4], "28503a")
        for side, up in ((-1, 0.35), (1, 0.5)):
            a.stroke(curve((x, -high * up), (x + side * 4, -high * up - 4), (x + side * 7, -high * up)), 3.2, 1.2, FRESH[1:5], "28503a")
        a.stamp(x, -high, head, {"k": "7a4a28", "y": "fadc58", "o": "e8a83c", "b": "6e4430", "n": "8c5e3a"})
    return a


@ITEMS.of("flora")
def grass_tall():
    a = Art()
    a.shadow(12, 3)
    a.blades(11, 24, 19, FRESH, 3, line="28503a")
    return a


@ITEMS.of("flora")
def fern():
    a = Art()
    fronds(a, FRESH, "28503a", 13, 15)
    return a
