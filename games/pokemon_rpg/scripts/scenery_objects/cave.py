"""New objects of the cave."""
from . import houses as H
from .draw import STEM, WOOD, Art, curve, ellipse, facets, mix, noise, ramp, rect, rnd, tone
from .parts import Items, fronds, log_across, log_down

ITEMS = Items()

LINE = "271c26"
ROCK = ramp("181822 242430 323442 424656 565c6e 6e7688 8c94a4")
PURPLE = facets("533368 a46dde 7e48bb", "faecff ead5f9 cb9ff1", "42284e")
TURQUOISE = facets("1d767b 54ccc0 2b9f9d", "f0fffa d3f5ef 95ebdb", "2a4048")
BLUE = facets("3a7ab8 84d6ee 59adda", "ffffff e8f7fb b8eef9", "3a4a5e")
ROSE = facets("8c2c54 ec6e98 c04874", "fff0f4 fcd2de f4a2bc", "4e2438")
TEAL = ramp("1d767b 268587 2b9f9d 54ccc0 95ebdb d3f5ef")
VIOLET = ramp("533368 6a3c94 7e48bb a46dde cb9ff1 ead5f9")
PINK = ramp("6e2446 942f5c c04874 ec6e98 f4a2bc fcd2de")
LEAF = ramp("1a3c36 265442 386e4e 3d7e62 549771 7cc09a")
GLOW, LILAC, BLUSH, LAMP = "54ccc0", "a46ede", "ec6e98", "ffc46e"
IRONWORK = ramp("242430 424656 565c6e 6e7688 8c94a4")
TIMBER = (WOOD[:6], ramp("804e3a a26a42 c48c52 deae70"))


def crystals(parts, bed, style, glow, seed=0, spark=None):
    """parts: (x, y, angle, length, width), those behind first; bed: (rx, ry) of the rock; glow: (x, y, radius, colour)."""
    a = Art()
    rx, ry = bed
    a.shadow(rx + 1, ry * 0.8, 1, 1)
    a.blocks(rx * 1.4, 3 + ry)
    a.light(*glow, (30, 60))
    for x, y, angle, length, width in parts:
        a.crystal(x, y - ry, angle, length, width, style)
    a.rock(0, -ry * 0.5, rx, ry, ROCK, seed, LINE)
    for i in range(3):
        a.dot((rnd(i, 1, seed) - 0.5) * rx * 1.5, -ry * 0.7 * rnd(i, 2, seed), spark or glow[3])
    return a


@ITEMS.of("stones")
def crystal_purple_left_large():
    return crystals([(6, 0, -12, 24, 8), (-5, 0, -50, 24, 8), (0, 0, -30, 40, 11), (9, 1, -34, 13, 6)], (17, 5.5), PURPLE, (-9, -22, 20, LILAC), 1)


@ITEMS.of("stones")
def crystal_purple_right_large():
    return crystals([(-6, 0, 10, 22, 8), (6, 0, 48, 25, 8), (0, 0, 31, 42, 11), (-10, 1, 26, 12, 5)], (17, 5.5), PURPLE, (10, -22, 20, LILAC), 4)


@ITEMS.of("stones")
def crystal_turquoise_left(): return crystals([(5, 0, -10, 19, 8), (-1, 0, -33, 32, 10), (-6, 1, -58, 15, 6)], (14, 5), TURQUOISE, (-7, -17, 17, GLOW), 2)


@ITEMS.of("stones")
def crystal_turquoise_right(): return crystals([(-5, 0, 14, 21, 8), (2, 0, 38, 30, 9), (-9, 1, 24, 11, 5)], (14, 5), TURQUOISE, (8, -16, 17, GLOW), 6)


@ITEMS.of("stones")
def crystal_rose_left(): return crystals([(4, 0, -16, 17, 7), (-1, 0, -38, 29, 9)], (12, 4.5), ROSE, (-7, -14, 15, BLUSH), 3)


@ITEMS.of("stones")
def crystal_rose_right(): return crystals([(-3, 0, 18, 26, 9), (3, 0, 46, 21, 7)], (12, 4.5), ROSE, (6, -14, 15, BLUSH), 5)


@ITEMS.of("stones")
def crystal_blue_left_small(): return crystals([(3, 0, -12, 11, 5), (0, 0, -34, 18, 7)], (9, 3.6), BLUE, (-4, -10, 10, "84d6ee"), 7)


@ITEMS.of("stones")
def crystal_blue_right_small(): return crystals([(0, 0, 32, 17, 7)], (8, 3.4), BLUE, (4, -9, 9, "84d6ee"), 8)


def spires(*parts, bed=None):
    a = Art()
    reach = max(abs(p[0]) + p[2] / 2 for p in parts)
    a.shadow(reach + 3)
    a.blocks(reach * 1.7, 8 if bed else 5)
    for x, height, width, lean, seed in parts:
        a.spire(x, 0, height, width, lean, ROCK[1:], seed, LINE)
    if bed:
        a.rock(bed[0], 0, bed[1], 2.6, ROCK[:5], 3, LINE)
    return a


@ITEMS.of("stones")
def stalagmite_left_large(): return spires((9, 26, 12, -9, 4), (0, 46, 15, -19, 1), (-10, 16, 9, -7, 6), bed=(1, 13))


@ITEMS.of("stones")
def stalagmite_right_large(): return spires((-9, 24, 11, 8, 2), (1, 44, 15, 20, 5), (11, 18, 9, 8, 8), bed=(0, 13))


@ITEMS.of("stones")
def stalagmite_left_small(): return spires((0, 26, 11, -11, 9))


@ITEMS.of("stones")
def stalagmite_right_small(): return spires((0, 24, 11, 10, 11))


# ---- houses ----

def lantern(a, x, y):
    """Hangs with its top at y - 5."""
    a.light(x + 0.5, y, 11, LAMP)
    for p, c in list(a.pixels.items()):     # and shines on what is behind it
        if (p[0] - x) ** 2 + (p[1] - y) ** 2 < 50:
            a.pixels[p] = mix(c, LAMP, 0.18)
    a.paint(rect(x - 1, y - 2, x + 2, y + 2), lambda px, py: "ffe49a" if px < x + 1 and py < y + 1 else "f2a83c", "332029")
    a.paint(rect(x - 2, y - 3, x + 3, y - 2), "76706f", "332029")
    a.dots([(x, y - 5), (x, y - 6)], "332029")


@ITEMS.of("houses")
def shack_miner():
    a = Art()
    a.shadow(37, 7)
    H.wall(a, 0, 0, 28, 25, "planks", 3, WOOD[:6])
    H.eaves_shadow(a, 0, 28, -22)
    H.door(a, 9, 0, wide=12, tall=18, wood=ramp("332029 42262e 5e3834 804e3a"))
    H.window(a, -13, -13, wide=10, high=8)
    roof = H.roof_shape(0, -22, 36, 25, 30, power=1.5)
    a.paint(roof.keys(), H.shingles(roof, ramp("332029 5e3834 804e3a a26a42 c48c52"), 4, moss=0, high=7), "332029")
    H.chimney(a, -14, -44, 11, IRONWORK, wide=7)
    lantern(a, -2, -12)
    return a


@ITEMS.of("houses")
def shack_tin_small():
    """A roof of bent metal, patched."""
    a = Art()
    a.shadow(29, 6)
    H.wall(a, 0, 0, 21, 22, "planks", 7, ramp("2a2430 443440 5e4a50 7a6260 948070 b09c84"))
    H.eaves_shadow(a, 0, 21, -20)
    H.door(a, -6, 0, wide=11, tall=17, wood=ramp("332029 42262e 5e3834 804e3a"))
    H.window(a, 11, -11, wide=7, high=7)
    roof = H.roof_shape(0, -19, 28, 21, 25, dip=2, power=1.2, arch=0.05)
    tin = ramp("2e4c52 3d6a70 5a8c8c 80aca6 aed0c4")

    def colour(x, y):
        u, t, _ = roof[(x, y)]
        wave = (x + 200) % 5
        if noise(x * 0.2, y * 0.25, 12) > 0.74:
            return ramp("6e4a3a 8c5a3e a87048")[min(2, wave // 2)]
        return tone(tin, (0.75, 0.9, 0.62, 0.4, 0.15)[wave] - 0.2 * max(0, u) - (0.3 if abs(t - 0.5) < 0.02 else 0), x, y, 0.3)
    a.paint(roof.keys(), colour, "271c26")
    a.stroke([(13, -38 - s) for s in range(12)], 4, 4, ramp("323442 565c6e 8c94a4"), LINE)
    a.paint(rect(10, -53, 17, -51), "6e7688", LINE)
    lantern(a, 25, -12)
    return a


@ITEMS.of("houses")
def house_rock():
    """Hewn out of one boulder."""
    a = Art()
    a.shadow(42, 8)
    a.blocks(74, 22)
    body = a.ball([(-19, -14, 19), (18, -13, 20), (-2, -28, 24), (12, -31, 18), (0, -10, 24)], ROCK, 6, LINE, 0.42, clip=lambda x, y: y < 0)
    for x, y in body:                       # crystals in the stone
        if rnd(x // 2, y // 2, 21) > 0.988:
            a.dot(x, y, "54ccc0" if x % 2 else "a46dde")
    H.door(a, -3, 0, rim=ramp("424656 565c6e 6e7688 8c94a4 a8b0be"))
    H.window(a, -24, -12, wide=8, high=8, frame=ramp("242430 424656 8c94a4"))
    H.window(a, 19, -14, wide=9, high=8, frame=ramp("242430 424656 8c94a4"))
    H.window(a, 5, -36, wide=7, high=7, frame=ramp("242430 424656 8c94a4"))
    H.chimney(a, -14, -46, 12, IRONWORK, wide=7)
    lantern(a, -14, -22)
    return a


def tent(a, half, tall, colours, stripe=None, seed=0, line=LINE):
    """Seen from the front: cloth over a pole, open in the middle."""
    a.shadow(half + 4, 5)
    a.blocks(half * 1.8, 16)
    cloth = {}
    for y in range(-tall, 1):
        t = -y / tall
        wide = half * (1 - t) ** 0.86 + 1.5
        for x in range(int(-wide) - 1, int(wide) + 1):
            u = (x + 0.5) / wide
            if abs(u) <= 1 and y <= 1.5 - 3 * (1 - abs(u)):
                cloth[(x, y)] = (u, t)

    def colour(x, y):
        u, t = cloth[(x, y)]
        fold = abs((u * 3.5 + 0.2 * noise(y * 0.2, 1, seed)) % 1 - 0.5)
        level = 0.72 - 0.3 * u - 0.5 * (fold < 0.09) + 0.15 * (noise(x * 0.4, y * 0.3, seed) - 0.5)
        if stripe and 0.24 < t < 0.36:
            return tone(stripe, level, x, y, 0.4)
        return tone(colours, level, x, y, 0.4)
    a.paint(cloth.keys(), colour, line)
    gap = {(x, y) for x, y in cloth if abs(x + 0.5) < half * 0.32 * (1 - (-y / tall) / 0.66) and y > -tall * 0.66}
    for x, y in gap:
        a.dot(x, y, "1e1620" if y < -4 or (x + y) % 2 else "34242a")
    for side in (-1, 1):                    # the flaps, folded back
        flap = curve((side * 1, -tall * 0.66), (side * half * 0.2, -tall * 0.35), (side * half * 0.4, -1))
        a.stroke(flap, 2, 5, colours[2:] if side < 0 else colours[1:4], line, seed)
    a.stroke([(0, -tall - s + 2) for s in range(6)], 3, 3, WOOD[1:5], "332029")
    for x in (-half - 1, half + 1):
        a.paint(ellipse(x, 0, 2.2, 1.8), WOOD[3], "332029")


@ITEMS.of("houses")
def tent_blue_large():
    a = Art()
    tent(a, 34, 48, H.BLUE, ramp("a29078 c8b898 e6dcc0 f4eedc"), 3)
    return a


@ITEMS.of("houses")
def tent_red_small():
    a = Art()
    tent(a, 22, 34, ramp("4a1c28 74282e a03c38 c45a48 e08a68"), ramp("a87c42 cca452 e6c878"), 5)
    return a


# ---- logs ----

@ITEMS.of("logs")
def timber_across():
    a = Art()
    a.shadow(18, 3, 0, 0)
    log_across(a, 0, 0, 36, 13, *TIMBER, seed=2)
    for x in (-8, 6):
        for y in range(-13, 0):
            a.dot(x, y, "8c94a4" if y < -9 else "565c6e" if y < -4 else "323442")
            a.dot(x + 1, y, "565c6e" if y < -9 else "424656" if y < -4 else "242430")
    return a


def timber(length, seed, x=0, foot=0, a=None, bands=(0.72, 0.35)):
    """A pit prop with iron bands around it."""
    if a is None:
        a = Art()
        a.shadows |= rect(-8, -length + 4, 9, -2) | ellipse(1, -2, 10, 4)
    log_down(a, x, length, 14, *TIMBER, seed=seed, foot=foot)
    for t in bands:
        y = round(foot - length * t)
        for px in range(int(x - 7), int(x + 7)):
            sag = round(1.6 * (1 - ((px + 0.5 - x) / 7) ** 2))
            a.dots([(px, y + sag)], "8c94a4" if px < x else "6e7688" if px < x + 4 else "424656")
            a.dots([(px, y + sag + 1)], "565c6e" if px < x else "323442")
    return a


@ITEMS.of("logs")
def timber_vertical(): return timber(34, 1)


@ITEMS.of("logs")
def timber_vertical_long(): return timber(52, 4, bands=(0.82, 0.55, 0.3))


@ITEMS.of("logs")
def timber_pile():
    a = Art()
    a.shadow(24, 6, 0, -2)
    for x, foot, seed in ((-14, 0, 1), (0, 0, 2), (14, 0, 3), (-7, -10, 4), (7, -10, 6), (0, -20, 7)):
        timber(22, seed, x, foot, a, (0.68,))
    a.blocks(40, 14)
    return a


# ---- flora ----

@ITEMS.of("flora")
def mushroom_giant():
    """As tall as a tree."""
    a = Art()
    a.blocks(26, 8)
    a.shadow(22, 5)
    a.light(0, -44, 40, GLOW, (30, 60))
    a.mushroom(11, -2, 26, 7, 26, 12, TEAL, lean=5, spots=3, seed=4, line="1f2f3a")
    a.mushroom(-4, 0, 48, 11, 46, 21, TEAL, lean=-3, spots=5, seed=1, line="1f2f3a")
    a.mushroom(5, 2, 9, 5, 14, 7, TEAL, spots=2, seed=8, line="1f2f3a")
    return a


@ITEMS.of("flora")
def mushrooms_violet():
    a = Art()
    a.shadow(15, 3.5)
    a.light(0, -14, 18, LILAC, (30, 60))
    a.mushroom(4, -1, 19, 4, 17, 8, VIOLET, lean=2, spots=3, seed=2, line="2e2440")
    a.mushroom(-6, 0, 12, 4, 13, 7, VIOLET, lean=-3, spots=2, seed=5, line="2e2440")
    a.mushroom(1, 1, 5, 3, 8, 4, VIOLET, spots=1, seed=7, line="2e2440")
    return a


def slanting(side, seed):
    a = Art()
    a.shadow(13, 3.5)
    a.light(side * 7, -16, 17, BLUSH, (30, 60))
    a.mushroom(-side * 2, 0, 22, 4, 16, 8, PINK, lean=side * 11, spots=3, seed=seed, line="3c2036")
    a.mushroom(side * 4, 0, 11, 4, 12, 6, PINK, lean=side * 9, spots=2, seed=seed + 1, line="3c2036")
    a.mushroom(-side * 6, 1, 7, 3, 9, 5, PINK, lean=side * 2, spots=1, seed=seed + 2, line="3c2036")
    return a


@ITEMS.of("flora")
def mushrooms_pink_left(): return slanting(-1, 3)


@ITEMS.of("flora")
def mushrooms_pink_right(): return slanting(1, 6)


@ITEMS.of("flora")
def fern_glow():
    a = Art()
    a.light(0, -11, 18, GLOW, (30, 60))
    fronds(a, LEAF, "1f2026", 15, 18)
    for i, (x, y) in enumerate(((-13, -8), (-7, -17), (1, -21), (8, -16), (14, -7))):
        a.dots([(x, y), (x, y + 1)], "95ebdb" if i % 2 else "d3f5ef")
    return a


@ITEMS.of("flora")
def bellflower_blue():
    """Its flowers hang and give light."""
    a = Art()
    a.shadow(12, 3)
    a.light(3, -20, 20, "84d6ee", (30, 60))
    for side in (-1, 1):
        a.stroke(curve((0, 0), (side * 6, -5), (side * 12, -3)), 3.6, 1.4, LEAF[1:5], "1f2026")
    stems = (((0, 0), (-2, -22), (-10, -24)), ((0, 0), (1, -32), (11, -29)), ((0, 0), (4, -18), (14, -15)))
    for stem in stems:
        a.stroke(curve(*stem), 2, 1.4, LEAF[1:5], "1f2026")
    bell = ("..k..", ".kwk.", "kwwbk", "kwbbk", "wwbbd", "w.b.d")
    for *_, (x, y) in stems:
        a.stamp(x, y + 4, bell, {"k": "2a4a78", "w": "e8f7fb", "b": "84d6ee", "d": "59adda"})
    return a


@ITEMS.of("flora")
def moss_mound():
    a = Art()
    a.shadow(15, 3.5)
    shape = a.ball([(-7, -4, 7.5), (7, -4, 7), (0, -6, 8.5)], LEAF[:5], 4, "1f2026", clip=lambda x, y: y < 1)
    for x, y in sorted(shape):
        if rnd(x, y, 8) > 0.96:
            a.dot(x, y, "95ebdb")
    a.mushroom(6, -8, 5, 2.4, 7, 4, TEAL, spots=0, line="1f2f3a")
    return a


@ITEMS.of("flora")
def grass_glow():
    a = Art()
    a.shadow(12, 3)
    a.light(0, -11, 16, GLOW, (30,))
    a.blades(9, 24, 18, ramp("1d767b 268587 2b9f9d 54ccc0 95ebdb"), 5, line="1f2f3a")
    return a
