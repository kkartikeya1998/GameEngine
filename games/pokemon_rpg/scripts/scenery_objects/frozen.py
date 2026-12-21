"""New objects of the frozen land."""
from . import houses as H
from .draw import SNOW, WOOD, Art, curve, ellipse, facets, noise, ramp, rect, rnd, tone
from .parts import Items, fruit, log_down, trunk

ITEMS = Items()

ICE = facets("4483c0 87d8f0 5cafdc", "f8fcff ecfafe bbf1fb", "5a6a80")
DEEP = facets("3a4a9a 7c9ce4 5674c4", "f4f6ff d8e2fc aebef0", "4a4c70")
GLOW = "96e6fa"
ROCK = ramp("343854 48506e 606a88 7c88a2 9ca8be bec8d8")
PINE = ramp("10242e 163438 1e4840 2a6048 3c7850")
BLUE_PINE = ramp("16243c 1e3450 2c4c68 42688a 6a92ac")
OAK = (ramp("423440 684949 865d4f a47556 c29364 d8b17e"), ramp("865d4f a47556 c29364 d8b17e"))
STALK = ramp("2c5252 406e60 5a8c70 82ac88")
STALK_LINE = "292530"


def crystals(parts, mound, style=ICE, glow=None):
    """parts: (x, y, angle, length, width), those behind first; mound: (rx, ry) of the snow they come out of."""
    a = Art()
    rx, ry = mound
    a.shadow(rx + 2, ry * 0.8, 1, 0)
    a.blocks(rx * 1.6, 5 + ry)
    if glow:
        a.light(*glow, GLOW, (30, 60))
    for x, y, angle, length, width in parts:
        a.crystal(x, y - ry, angle, length, width, style)
    a.snow(0, -ry * 0.55, rx, ry, 3)
    return a


@ITEMS.of("stones")
def ice_crystal_left_large():
    return crystals([(6, 0, -14, 23, 7), (-4, 0, -52, 25, 7), (1, 0, -31, 44, 11), (9, 1, -38, 15, 6)], (17, 5.5), glow=(-9, -24, 22))


@ITEMS.of("stones")
def ice_crystal_right_large():
    return crystals([(-6, 0, 12, 20, 7), (6, 0, 50, 22, 7), (0, 0, 28, 46, 12), (-9, 1, 30, 14, 6), (8, 1, 24, 13, 5)], (18, 5.5), glow=(9, -24, 22))


@ITEMS.of("stones")
def ice_crystal_left_medium(): return crystals([(4, 0, -12, 16, 6), (-1, 0, -34, 29, 9)], (12, 4), glow=(-6, -15, 15))


@ITEMS.of("stones")
def ice_crystal_right_medium(): return crystals([(-3, 0, 20, 27, 8), (3, 0, 44, 20, 6)], (12, 4), glow=(6, -15, 15))


@ITEMS.of("stones")
def ice_crystal_left_small(): return crystals([(0, 0, -30, 17, 7)], (8, 3), glow=(-3, -9, 9))


@ITEMS.of("stones")
def ice_crystal_right_small(): return crystals([(0, 0, 33, 16, 7)], (8, 3), glow=(3, -9, 9))


@ITEMS.of("stones")
def ice_crystal_violet_left():
    return crystals([(5, 0, -10, 20, 7), (-2, 0, -36, 34, 10), (-6, 1, -56, 15, 5)], (14, 4.6), DEEP, (-7, -18, 17))


@ITEMS.of("stones")
def ice_crystal_violet_right():
    return crystals([(-5, 0, 8, 18, 7), (1, 0, 34, 32, 10), (6, 1, 58, 16, 5)], (14, 4.6), DEEP, (7, -18, 17))


def rock(parts, mound):
    a = Art()
    a.shadow(mound[0] + 3, 4)
    a.blocks(mound[0] * 1.6, 9)
    for x, height, width, lean, seed in parts:
        a.snow_on(a.slab(x, height, width, lean, ROCK, seed, "2f2534"), 4, seed)
    a.snow(0, 0, *mound, 5)
    return a


@ITEMS.of("stones")
def rock_frozen_left(): return rock([(9, 19, 12, -6, 4), (-1, 36, 17, -15, 1)], (17, 4))


@ITEMS.of("stones")
def rock_frozen_right(): return rock([(-9, 21, 12, 7, 8), (2, 34, 18, 14, 5)], (17, 4))


# ---- houses ----

def drifts(a, *places):
    for x, half in places:
        shape = {p for p in ellipse(x, 2, half, 7) if p[1] < 2}
        a.paint(shape, lambda px, py: "b2c4e2" if py > -1 else "e6eef8" if py > -3 else "f8fcff", "4a4455")


def icicles(a, y, *xs):
    for x in xs:
        a.dots([(x, y), (x, y + 1), (x, y + 2)], "84d6ee")
        a.dot(x, y + 3, "5cafdc")


@ITEMS.of("houses")
def cabin_small():
    a = Art()
    a.shadow(34, 7)
    H.wall(a, 0, 0, 23, 25, "logs", 3)
    H.eaves_shadow(a, 0, 26, -23)
    H.door(a, 7, 0, tall=18, wreath=True)
    H.window(a, -10, -13, wide=9, high=8, snow=True)
    roof = H.roof_shape(0, -22, 33, 23, 36)
    a.paint(roof.keys(), H.snowed(roof, 4), "4a4455")
    icicles(a, -19, -28, -23, 18, 27)
    H.chimney(a, -13, -49, 11, snow=True)
    drifts(a, (-18, 13), (23, 8))
    return a


@ITEMS.of("houses")
def cabin_blue_roof():
    a = Art()
    a.shadow(43, 8)
    H.wall(a, 0, 0, 32, 28, "logs", 6, ramp("4a3430 6e4e40 94705a b08c6e cca888 e2c6a4 f0dcc0"))
    H.eaves_shadow(a, 0, 35, -25)
    H.door(a, 0, 0, wood=ramp("2c2c4a 3a4470 4c6496 6488b4"), wreath=True)
    H.window(a, -20, -15, snow=True)
    H.window(a, 20, -15, snow=True)
    roof = H.roof_shape(0, -25, 42, 30, 46)
    a.paint(roof.keys(), H.shingles(roof, H.BLUE, 7, moss=0, ridge=False), "3a3450")
    H.half_snowed(a, roof, 3, 0.5)
    icicles(a, -21, -33, -26, -9, 12, 24, 35)
    H.chimney(a, 19, -59, 13, snow=True)
    drifts(a, (-26, 14), (27, 13))
    return a


@ITEMS.of("houses")
def lodge_red_wide():
    a = Art()
    a.shadow(60, 9)
    H.wall(a, 0, 0, 48, 28, "logs", 8, ramp("2e1c28 4a2c30 6a4038 8a5644 a87054 c48c66 dcb088"))
    H.eaves_shadow(a, 0, 51, -25)
    H.door(a, 0, 0, wide=15, rim=H.BRICK, wreath=True)
    for x in (-36, -20, 20, 36):
        H.window(a, x, -15, wide=9, snow=True)
    roof = H.roof_shape(0, -25, 58, 46, 48, dip=3.5)
    a.paint(roof.keys(), H.shingles(roof, H.RED, 5, moss=0, ridge=False), "3a2638")
    H.half_snowed(a, roof, 9, 0.55)
    icicles(a, -21, -50, -43, -28, -12, 9, 27, 40, 51)
    H.chimney(a, -31, -65, 13, snow=True)
    H.chimney(a, 34, -63, 10, snow=True, wide=7)
    drifts(a, (-33, 21), (34, 20))
    return a


@ITEMS.of("houses")
def cabin_green_gable():
    a = Art()
    a.shadow(41, 8)
    H.wall(a, 0, 0, 29, 27, "logs", 4)

    def front(x, y):
        if y % 5 == 4:
            return WOOD[1]
        return tone(WOOD[2:], 0.75 - 0.17 * (y % 5) + 0.3 * (noise(x * 0.2, y // 5 * 5, 4) - 0.5), x, y, 0.4)
    H.gable(a, 0, -26, 31, 40, H.GREEN, 6, front, thick=9, moss=0, snow=True)
    H.window(a, 0, -38, wide=9, high=8, snow=True)
    H.door(a, 0, 0, wreath=True)
    H.window(a, -18, -14, wide=9, snow=True)
    H.window(a, 18, -14, wide=9, snow=True)
    drifts(a, (-24, 13), (24, 13))
    return a


@ITEMS.of("houses")
def igloo():
    a = Art()
    a.shadow(36, 7)
    a.blocks(62, 22)
    ice = ramp("7486b4 a2b8dc c4d4ec dce8f6 f0f6fd ffffff")

    def blocks(rx, ry, seed):
        def colour(x, y):
            u, v = (x + 0.5) / rx, -(y + 0.5) / ry
            row = (-y - 1) // 6
            along = u / max(0.12, (1 - min(0.99, v) ** 2) ** 0.5) * 3.5 + 0.5 * (row % 2) + 10
            if (-y - 1) % 6 == 5 or along % 1 < 0.13 and v < 0.92:
                return ice[0] if u > 0.25 else ice[1]
            return tone(ice[1:], 0.72 - 0.3 * u + 0.25 * v + 0.22 * (rnd(int(along), row, seed) - 0.5), x, y, 0.4)
        return colour
    a.paint({p for p in ellipse(0, 0, 32, 39) if p[1] < 0}, blocks(32, 39, 3), "4a4455")
    a.paint({p for p in ellipse(0, 0, 14, 23) if p[1] < 1}, blocks(14, 23, 5), "4a4455")
    a.paint({p for p in ellipse(0, 0, 8.5, 16) if p[1] < 1}, lambda x, y: tone(ramp("1c2440 2a3658 3c4c78"), 0.2 - y / 22, x, y), "4a4455")
    a.paint({p for p in ellipse(0, 0, 4, 6) if p[1] < 0}, lambda x, y: "fac765" if y > -4 else "c48c52", None)
    drifts(a, (-26, 11), (27, 10))
    return a


# ---- logs ----

def snowy_log(a, x, length, width, seed, foot=0):
    """Snow along the top of the log and over the edge of its cut end."""
    log_down(a, x, length, width, *OAK, seed=seed, foot=foot, line="413b4f")
    face = width * 0.42
    for y in range(foot - length, round(foot - 1.7 * face)):
        inset = max(0, 4 - (y - foot + length))
        left = x - width * (0.36 + 0.22 * (noise(y * 0.4, 1, seed) - 0.5)) + inset
        right = x + width * (0.24 + 0.36 * (noise(y * 0.4, 2, seed) - 0.5)) - inset
        for px in range(round(left), round(right) + 1):
            a.dot(px, y, "92a6cc" if px >= right - 0.6 else "cedcf0" if px >= right - 2 else "f8fcff")
    a.snow_on({p for p in ellipse(x, foot - face, width / 2 - 1, face) if p[1] < foot - face}, 3, seed, False)
    a.dots([(x - width // 2, foot - 3), (x + width // 2, foot - 4)], "84beda")


@ITEMS.of("logs")
def log_snow_vertical():
    a = Art()
    a.shadows |= rect(-9, -30, 10, -2) | ellipse(1, -2, 11, 4)
    snowy_log(a, 0, 33, 15, 2)
    return a


@ITEMS.of("logs")
def log_snow_vertical_long():
    a = Art()
    a.shadows |= rect(-9, -46, 10, -2) | ellipse(1, -2, 11, 4)
    snowy_log(a, 0, 50, 15, 6)
    return a


@ITEMS.of("logs")
def log_pile_snow():
    a = Art()
    a.shadow(25, 6, 0, -2)
    for x, seed in ((-15, 1), (0, 2), (15, 3)):
        snowy_log(a, x, 20, 15, seed)
    for x, seed in ((-7.5, 4), (7.5, 5)):
        snowy_log(a, x, 22, 15, seed, -11)
    a.blocks(42, 14)
    return a


# ---- flora ----

def pine(tall, wide, layers, colours, seed, snow=0.3, stem=9, line="292e32"):
    """Layers of drooping branches, the lowest widest; snow: how much of each layer it covers."""
    a = Art()
    a.shadow(wide * 0.42, None, 0, -1)
    trunk(a, 0, stem + 4, max(5, wide * 0.17), WOOD, seed)
    step = (tall - stem) / (layers + 0.5)
    for i in range(layers):
        low = -stem - i * step
        half = wide / 2 * (1 - i / (layers + 0.35)) ** 0.85
        high = low - step * 1.75
        shape = {}
        for x in range(int(-half - 1), int(half + 2)):
            u = (x + 0.5) / half
            if abs(u) > 1:
                continue
            top = high + (low - high) * abs(u) ** 0.8
            jag = 5.2 * abs((x * 0.21 + rnd(i, seed)) % 1 - 0.5)
            for y in range(int(top) - 1, int(low + 5)):
                if top <= y + 0.5 <= low + 2.5 * abs(u) - jag + 1:
                    shape[(x, y)] = (u, y + 0.5 - top)

        def colour(x, y):
            u, deep = shape[(x, y)]
            return tone(colours, 0.52 - 0.32 * u + 0.55 * (noise(x * 0.35 + y * 0.2, y * 0.9, seed + i) - 0.5) - 0.02 * deep, x, y, 0.3)
        a.paint(shape.keys(), colour, line)
        for (x, y), (u, deep) in shape.items():
            reach = snow * step * 1.5 * (0.35 + 1.3 * noise(x * 0.4, i * 3, seed + 4))
            if deep < reach and (snow > 0.5 or abs(u) < 0.45 or noise(x * 0.3, i, seed) > 0.55):
                a.dot(x, y, "7486b4" if deep > reach - 1 else "b2c4e2" if u > 0.35 else "f8fcff" if deep < reach * 0.6 else "e6eef8")
    return a


@ITEMS.of("flora")
def pine_heavy_snow(): return pine(72, 46, 5, PINE, 4, snow=0.75)


@ITEMS.of("flora")
def pine_blue(): return pine(62, 38, 5, BLUE_PINE, 9, snow=0.3, line="202638")


@ITEMS.of("flora")
def pine_tall_slim(): return pine(92, 32, 8, PINE, 2, snow=0.35, stem=10)


@ITEMS.of("flora")
def pine_sapling(): return pine(30, 21, 3, PINE, 6, snow=0.45, stem=4)


@ITEMS.of("flora")
def tree_bare_snow():
    a = Art()
    bark = ramp("2e2430 4a3a40 665050 846a60 a48a78")
    a.shadow(17, 4, 0, -1)
    trunk(a, 0, 26, 8, bark, 3, flare=1.9)
    limbs = [((0, -22), (-4, -36), (-20, -42)), ((0, -22), (6, -34), (20, -44)), ((0, -22), (1, -42), (-3, -60)),
             ((-9, -36), (-14, -44), (-13, -53)), ((9, -36), (12, -46), (9, -55)), ((12, -39), (20, -37), (27, -39)),
             ((-10, -37), (-18, -36), (-25, -34))]
    for i, limb in enumerate(limbs):
        a.stroke(curve(*limb), 5 if i < 3 else 3, 1.6, bark, "2e2430", i)
    for i, limb in enumerate(limbs):
        width = 5 if i < 3 else 3
        for k, (x, y) in enumerate(curve(*limb)):
            if k > 11 and noise(k * 0.12, i, 7) > 0.32:
                above = y - (width + (1.6 - width) * k / 60) / 2
                a.dot(x - 0.5, above - 1, "f8fcff")
                a.dot(x - 0.5, above, "cedcf0")
    return a


@ITEMS.of("flora")
def bush_holly():
    a = Art()
    a.shadow(15, 4)
    shape = a.ball([(-7, -8, 8), (8, -8, 8), (0, -12, 9)], ramp("1e3a46 2c5252 406e60 5a8c70 82ac88"), 5, "292530")
    a.snow_on(shape, 4.5, 3)
    fruit(a, {p for p in shape if p[1] > -13}, 9, 6, ("rr", "rd"), {"r": "dc4a4a", "d": "982f3c"}, 5)
    return a


@ITEMS.of("flora")
def grass_frozen():
    a = Art()
    a.shadow(12, 3)
    a.blades(9, 22, 16, ramp("5c92be 84beda b2dcee e2f8fc"), 4, line="48628a")
    a.snow(0, 0, 9, 2.6, 2)
    return a


@ITEMS.of("flora")
def ice_flower():
    a = Art()
    a.shadow(13, 3.5)
    a.light(0, -14, 17, GLOW, (30, 60))
    for side in (-1, 1):
        a.stroke(curve((0, 0), (side * 7, -4), (side * 12, -3)), 3.4, 1.4, STALK, STALK_LINE)
    for x, tall, size in ((-9, 13, 4), (9, 14, 4), (0, 21, 5)):
        a.stroke(curve((x * 0.3, 0), (x * 0.4, -tall * 0.6), (x, -tall)), 2, 1.6, STALK, STALK_LINE)
        for dx, dy in ((-1, 0), (1, 0), (-0.7, -0.7), (0.7, -0.7), (0, -1), (-0.6, 0.6), (0.6, 0.6)):
            a.stroke(curve((x, -tall), (x + dx * size, -tall + dy * size), steps=8), 3, 1.4, ramp("5cafdc 87d8f0 bbf1fb f8fcff"), "4483c0")
        a.dots([(x - 1, -tall - 1), (x, -tall - 1), (x - 1, -tall), (x, -tall)], "ffffff")
    return a


@ITEMS.of("flora")
def snowdrops():
    a = Art()
    a.shadow(13, 3)
    a.snow(0, 0, 12, 3, 4)
    bell = ("..k..", ".kwk.", "kwwbk", "kwwbk", "kwgbk", ".k.k.")
    plants = ((-1, 17, 1), (-9, 11, -1), (7, 12, 1))
    for x, tall, side in plants:
        a.stroke(curve((x, -1), (x - side * 3, -4), (x - side * 4, -8)), 1.8, 1, STALK[1:], "1e3a46")
        a.stroke(curve((x, -2), (x, -tall - 4), (x + side * 4, -tall)), 1.4, 1, STALK[1:], "1e3a46")
    for x, tall, side in plants:
        a.stamp(x + side * 4, -tall + 3, bell, {"k": "7486b4", "w": "ffffff", "b": "cedcf0", "g": "5a8c70"})
    return a
