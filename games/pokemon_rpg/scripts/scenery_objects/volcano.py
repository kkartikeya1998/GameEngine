"""New objects of the volcano."""
import math

from . import houses as H
from .cave import tent
from .draw import Art, curve, ellipse, glassy, noise, polygon, ramp, rect, rnd, tone
from .parts import DAISY, Items, fronds, log_across, log_down, trunk

ITEMS = Items()

LINE = "271a24"
ROCK = ramp("16121c 221c28 302836 403646 544858 6c5e6c 887a84 9e9692")
SPIRE = ramp("302836 403646 544858 605a5e 6c5e6c 7e7676 9e9692")
LAVA = glassy("feb042 fcc05a f77f2d e25323", "ffe9a8", "74302a")
OBSIDIAN = glassy("826ea4 544074 382850 261a38", "ccc2e8", "181024")
CHAR = ramp("100c12 1a1319 322428 423032 56403e 70564e")
CUT = ramp("322428 56403e 70564e 8c6e5e")
EMBER = ramp("502222 703026 aa2822 e25323 f77f2d feb042 ffe49a")
SCORCHED = ramp("34181e 502222 703026 92462a b4603a")
BRICK = ramp("26202c 483a42 5c525e 746872 8e8288")
ASH_ROOF = ramp("1c1722 302836 443a4a 5c5060 7a6c78")
BLOOD_ROOF = ramp("2a1420 4a1c26 702a2e 94403a b8624c")
OCHRE_ROOF = ramp("32201c 56342a 7c4c32 a46c3e c89454")
GLOW = "ff742c"
HOT = ("ff742c", "feb042", "ffe49a")


# ---- stones ----

def crystals(parts, stones, style, glow=None):
    """parts: (x, y, angle, length, width), those behind first; stones: (x, rx, ry, seed) around their foot."""
    a = Art()
    reach = max(abs(s[0]) + s[1] for s in stones)
    a.shadow(reach + 2, 3.5, 0, 0)
    a.blocks(reach * 1.6, 8 if len(stones) > 1 else 6)
    if glow:
        a.light(*glow, GLOW, (30, 60))
    for x, y, angle, length, width in parts:
        a.crystal(x, y - 3, angle, length, width, style)
    for x, rx, ry, seed in stones:
        a.rock(x, -1, rx, ry, ROCK[:7], seed, LINE)
    return a


LARGE = ((-8, 9, 4, 1), (8, 9, 4, 2))


@ITEMS.of("stones")
def crystal_lava_left_large():
    return crystals([(7, 0, -13, 24, 9), (-5, 0, -52, 25, 9), (0, 0, -30, 42, 12)], LARGE, LAVA, (-9, -20, 21))


@ITEMS.of("stones")
def crystal_lava_right_large():
    return crystals([(-7, 0, 11, 22, 9), (6, 0, 50, 26, 9), (0, 0, 29, 44, 12)], LARGE, LAVA, (10, -20, 21))


@ITEMS.of("stones")
def crystal_lava_left_small(): return crystals([(3, 0, -14, 14, 7), (0, 0, -38, 23, 8)], ((0, 10, 3.6, 3),), LAVA, (-5, -11, 13))


@ITEMS.of("stones")
def crystal_lava_right_small(): return crystals([(0, 0, 33, 24, 9)], ((0, 9, 3.6, 5),), LAVA, (6, -11, 13))


@ITEMS.of("stones")
def obsidian_left_large(): return crystals([(7, 0, -10, 27, 10), (-5, 0, -48, 26, 9), (0, 0, -28, 43, 13)], LARGE, OBSIDIAN)


@ITEMS.of("stones")
def obsidian_right_large(): return crystals([(-7, 0, 14, 24, 9), (6, 0, 54, 23, 8), (0, 0, 32, 42, 13)], LARGE, OBSIDIAN)


@ITEMS.of("stones")
def obsidian_left_small(): return crystals([(0, 0, -36, 24, 9), (4, 1, -18, 12, 6)], ((0, 10, 3.6, 7),), OBSIDIAN)


@ITEMS.of("stones")
def obsidian_right_small(): return crystals([(-3, 0, 16, 18, 8), (2, 0, 44, 20, 7)], ((0, 10, 3.6, 8),), OBSIDIAN)


def spires(*parts):
    a = Art()
    reach = max(abs(p[0]) + p[2] / 2 for p in parts)
    a.shadow(reach + 4)
    a.blocks(reach * 1.7, 11)
    for x, height, width, lean, seed in parts:
        a.spire(x, 0, height, width, lean, SPIRE, seed, LINE, rough=0.14, speck=0.3, cracks=4)
    return a


@ITEMS.of("stones")
def rock_spire_left(): return spires((12, 30, 14, -8, 2), (0, 56, 19, -20, 1), (-11, 20, 12, -8, 3))


@ITEMS.of("stones")
def rock_spire_right(): return spires((-12, 34, 14, 10, 5), (1, 54, 19, 21, 8), (13, 18, 11, 7, 6))


def column(a, x, foot, height, wide, lean, seed):
    """A basalt column: six sides, a flat top."""
    half, body = wide / 2, {}
    for step in range(-4, height):
        t = max(0, step / height)
        centre = x + lean * t
        for px in range(math.floor(centre - half), math.ceil(centre + half)):
            u = (px + 0.5 - centre) / half
            if abs(u) <= 1 and step >= -min(1.0, (1 - abs(u)) * 2) * wide * 0.2:
                body[(px, foot - step)] = u

    def colour(px, y):
        u = body[(px, y)]
        level = 3 if u < -0.45 else 5 if u < -0.32 else 2.6 if u < 0.42 else 1.2
        return ROCK[max(1, int(level + 1.3 * (noise(px * 0.6, y * 0.2, seed) - 0.4) + 0.3 * ((px + y) % 2)))]
    a.paint(body.keys(), colour, LINE)
    cx, cy = x + lean, foot - height
    top = polygon([(cx + half * u, cy + wide * v) for u, v in ((-1, 0), (-0.5, -0.22), (0.5, -0.22), (1, 0), (0.5, 0.22), (-0.5, 0.22))])
    a.paint(top, lambda px, y: tone(ROCK[4:7], 0.55 + 0.7 * (noise(px * 0.4, y * 0.5, seed) - 0.5), px, y, 0.5), LINE)


def columns(*parts):
    a = Art()
    reach = max(abs(p[0]) + p[2] / 2 for p in parts)
    a.shadow(reach + 4, 5)
    a.blocks(reach * 1.7, 12)
    for i, (x, height, wide, lean, foot) in enumerate(parts):
        column(a, x, foot, height, wide, lean, i)
    return a


@ITEMS.of("stones")
def basalt_left(): return columns((3, 48, 15, -20, -5), (12, 34, 14, -13, -3), (-9, 30, 14, -13, -1), (3, 18, 13, -8, 1))


@ITEMS.of("stones")
def basalt_right(): return columns((-3, 46, 15, 19, -5), (-12, 30, 14, 12, -3), (10, 34, 14, 15, -1), (-2, 16, 13, 7, 1))


# ---- houses ----

def cracks(a, shape, seed, count, glow=False):
    """Lava that shows through."""
    places = sorted(shape)
    for i in range(count):
        x, y = places[int(rnd(i, 1, seed) * len(places))]
        for k in range(5 + int(rnd(i, 2, seed) * 6)):
            if (x, y) in shape:
                a.dot(x, y, HOT[1] if 1 < k < 5 else HOT[0])
            x += (rnd(i, k, seed) > 0.45) - (rnd(i, k, seed) < 0.12)
            y += rnd(k, i, seed) > 0.4


@ITEMS.of("houses")
def house_ash_small():
    a = Art()
    a.shadow(36, 7)
    H.wall(a, 0, 0, 25, 25, "stone", 4, BRICK, 0)
    H.eaves_shadow(a, 0, 25, -23)
    H.door(a, -7, 0, rim=BRICK, wood=ramp("1a1319 322428 423032 56403e"))
    H.window(a, 13, -13, wide=9, high=8, frame=ramp("1a1319 322428 56403e"))
    roof = H.roof_shape(0, -22, 34, 23, 38)
    a.paint(roof.keys(), H.shingles(roof, ASH_ROOF, 3, moss=0), LINE)
    H.chimney(a, 13, -51, 12, BRICK)
    a.light(13.5, -64, 8, GLOW, (30, 60))
    a.dots([(12, -65), (14, -67), (13, -63), (15, -64)], "feb042")
    return a


@ITEMS.of("houses")
def house_blood_wide():
    a = Art()
    a.shadow(57, 8)
    H.wall(a, 0, 0, 47, 27, "stone", 8, BRICK, 0)
    H.eaves_shadow(a, 0, 47, -25)
    H.door(a, 0, 0, wide=15, rim=BRICK, wood=ramp("1a1319 322428 423032 56403e"))
    for x in (-34, -19, 19, 34):
        H.window(a, x, -14, wide=8, high=9, frame=ramp("1a1319 322428 56403e"))
    roof = H.roof_shape(0, -24, 56, 44, 46, dip=3.5)
    a.paint(roof.keys(), H.shingles(roof, BLOOD_ROOF, 6, moss=0), LINE)
    H.chimney(a, -30, -62, 13, BRICK)
    H.chimney(a, 33, -60, 10, BRICK, wide=7)
    return a


@ITEMS.of("houses")
def house_ochre_tall():
    a = Art()
    a.shadow(35, 7)
    H.wall(a, 0, 0, 26, 50, "stone", 11, BRICK, 0)
    a.paint(rect(-28, -29, 28, -25), H.planks(CHAR[1:] + CUT[2:3], 3, 4), LINE)
    H.eaves_shadow(a, 0, 26, -49)
    frame = ramp("1a1319 322428 56403e")
    H.door(a, 0, 0, rim=BRICK, wood=ramp("1a1319 322428 423032 56403e"))
    H.window(a, -17, -12, wide=6, high=9, frame=frame)
    H.window(a, 17, -12, wide=6, high=9, frame=frame)
    H.window(a, -10, -38, wide=9, high=8, frame=frame)
    H.window(a, 10, -38, wide=9, high=8, frame=frame)
    roof = H.roof_shape(0, -48, 35, 23, 37)
    a.paint(roof.keys(), H.shingles(roof, OCHRE_ROOF, 9, moss=0), LINE)
    H.chimney(a, 12, -76, 12, BRICK)
    return a


@ITEMS.of("houses")
def hut_lava_dome():
    """Cooled lava, hollow, still hot in its cracks."""
    a = Art()
    a.shadow(38, 7)
    a.blocks(66, 22)
    body = a.ball([(-16, -10, 18), (16, -10, 18), (0, -20, 25), (0, -8, 22)], ROCK[:7], 3, LINE, 0.4, clip=lambda x, y: y < 0)
    cracks(a, {p for p in body if abs(p[0]) > 9 or p[1] < -28}, 5, 12)
    H.door(a, 0, 0, rim=BRICK, wood=ramp("1a1319 322428 423032 56403e"))
    for x in (-20, 20):
        a.paint(ellipse(x + 0.5, -13, 4, 4), lambda px, py: "feb042" if py > -14 else "ffe49a", ROCK[1])
        a.dots([(x, y) for y in range(-17, -9)] + [(px, -13) for px in range(x - 3, x + 5)], ROCK[1])
    H.chimney(a, 13, -40, 10, BRICK, wide=7)
    return a


@ITEMS.of("houses")
def tent_crimson_large():
    a = Art()
    tent(a, 34, 48, BLOOD_ROOF, ramp("7c4c32 a46c3e c89454 e8c07c"), 4)
    return a


@ITEMS.of("houses")
def tent_ash_small():
    a = Art()
    tent(a, 22, 34, ramp("302836 544858 7a6c78 9e9692 c0b8b0"), ramp("702a2e 94403a b8624c"), 7)
    return a


# ---- logs ----

def glow_in(a, body, seed, rare=0.8):
    """Embers in the bark."""
    for x, y in body:
        n = noise(x * 0.5, y * 0.28, seed)
        if n > rare:
            a.dot(x, y, HOT[1] if n > rare + 0.07 else "e25323")


@ITEMS.of("logs")
def log_charred_across():
    a = Art()
    a.shadow(18, 3)
    body = log_across(a, 0, 0, 36, 13, CHAR, CUT, seed=3)
    glow_in(a, {p for p in body if p[0] < 8 and p[1] < -3}, 5)
    return a


@ITEMS.of("logs")
def log_charred_vertical():
    a = Art()
    a.shadows |= rect(-9, -30, 10, -2) | ellipse(1, -2, 11, 4)
    body = log_down(a, 0, 34, 15, CHAR, CUT, seed=2)
    glow_in(a, {p for p in body if p[1] < -14}, 9)
    return a


@ITEMS.of("logs")
def log_charred_vertical_long():
    a = Art()
    a.shadows |= rect(-9, -46, 10, -2) | ellipse(1, -2, 11, 4)
    a.light(0, -36, 15, GLOW, (30,))
    body = log_down(a, 0, 52, 15, CHAR, CUT, seed=6)
    glow_in(a, {p for p in body if p[1] < -14}, 4, 0.74)
    a.stroke([(-5 - i, -30 - i * 0.7) for i in range(9)], 5, 4.4, CHAR, CHAR[0])
    return a


@ITEMS.of("logs")
def log_pile_charred():
    a = Art()
    a.shadow(25, 6, 0, -2)
    a.light(0, -14, 20, GLOW, (30,))
    for x, foot, seed in ((-15, 0, 1), (0, 0, 2), (15, 0, 3), (-7.5, -11, 4), (7.5, -11, 6)):
        body = log_down(a, x, 22, 15, CHAR, CUT, seed=seed, foot=foot)
        glow_in(a, {p for p in body if p[1] < foot - 13}, seed, 0.7)
    a.blocks(42, 14)
    return a


# ---- flora ----

MOLTEN = ramp("aa2822 e25323 f77f2d feb042 ffe49a")


def puddle(a, x, y, rx, ry, seed):
    """Lava on the ground, with a crust around it."""
    a.paint(ellipse(x, y, rx + 1.2, ry + 0.8, 0.12, seed), "271a24", "16121c")
    a.paint(ellipse(x, y, rx, ry, 0.12, seed), lambda px, py: tone(MOLTEN, 0.85 - 0.5 * math.hypot((px + 0.5 - x) / rx, (py + 0.5 - y) / ry)
                                                                   + 0.3 * (noise(px * 0.6, py * 0.8, seed) - 0.5), px, py, 0.4), None)


def drip(a, leaves, x, long, seed, runs=8, falling=()):
    """Lava that runs down the leaves at x, hangs from them in a drop and falls. falling: how far below it more drops are."""
    foot = max(y for px, y in leaves if px == x)
    for k in range(runs):                    # over the leaves
        px = x + (noise(k * 0.3, seed, 4) > 0.6)
        if (px, foot - k) in leaves:
            a.dot(px, foot - k, "ffe49a" if k < runs * 0.6 else "feb042")
            a.dot(px + 1, foot - k, "aa2822")
    end = foot + long
    a.paint({(x, y) for y in range(foot, end + 1)}, "feb042", "c43d23", 0)
    a.paint({(x, end), (x - 1, end + 1), (x, end + 1), (x + 1, end + 1), (x - 1, end + 2), (x, end + 2), (x + 1, end + 2)},
            lambda px, py: "ffe49a" if px <= x and py < end + 2 else "feb042" if px <= x else "f77f2d", "c43d23", 0)
    for deep in falling:
        y = end + 3 + deep
        a.dots([(x, y - 1), (x, y)], "ffe49a")
        a.dots([(x - 1, y), (x + 1, y), (x, y + 1)], "e25323")


@ITEMS.of("flora")
def tree_ember():
    """Its leaves glow."""
    a = Art()
    a.shadow(20, 5, 0, -1)
    a.light(0, -42, 36, GLOW, (30, 60))
    trunk(a, 0, 24, 10, CHAR, 4, flare=2.0)
    for side in (-1, 1):
        a.stroke(curve((0, -20), (side * 8, -26), (side * 14, -33)), 4, 3, CHAR, CHAR[0])
    for x, y, rx, ry, seed in ((-17, -1, 6, 2.2, 3), (19, 1, 5, 2, 5), (11, 3, 2.4, 1.2, 8)):
        puddle(a, x, y, rx, ry, seed)
    leaves = a.ball([(0, -54, 13), (-14, -46, 12), (14, -45, 12), (-1, -38, 14)], EMBER, 7, "34181e", 0.5)
    for x, long, runs, falling in ((-22, 3, 6, ()), (-17, 9, 15, (8,)), (-10, 2, 9, ()), (10, 6, 12, (7,)), (19, 11, 13, (7,))):
        drip(a, leaves, x, long, x + 40, runs, falling)
    return a


def leaning(side, seed):
    a = Art()
    a.shadow(15, 4, 0, -1)
    a.blocks(16, 6)
    for x in (-8, -3, 5, 9):
        a.stroke(curve((0, -6), (x * 0.7, -4), (x * 1.4, 0)), 4, 1.6, CHAR, CHAR[0], x)
    a.stroke(curve((0, -3), (side * 2, -24), (side * 14, -32), (side * 23, -50)), 9, 3, CHAR, CHAR[0], seed, 0.62)
    for limb in (((6, -24), (15, -24), (23, -30)), ((12, -34), (7, -43), (5, -53)), ((18, -41), (26, -41), (31, -46)), ((1, -18), (-7, -22), (-11, -31))):
        a.stroke(curve(*[(side * x, y) for x, y in limb]), 3.6, 1.4, CHAR, CHAR[0], seed)
    for k in range(5):
        a.dots([(side * 1 + (k % 2), -8 - k), (side * 7 + (k % 2), -23 - k)], HOT[k % 2])
    return a


@ITEMS.of("flora")
def tree_dead_left(): return leaning(-1, 4)


@ITEMS.of("flora")
def tree_dead_right(): return leaning(1, 9)


@ITEMS.of("flora")
def bush_ember():
    a = Art()
    a.shadow(16, 4)
    a.light(0, -9, 21, GLOW, (30, 60))
    a.blocks(24, 8)
    leaves = a.ball([(-8, -7, 8), (8, -7, 8), (0, -11, 9)], EMBER[:6], 5, "34181e", 0.5)
    puddle(a, -10, 2, 5.5, 1.8, 2)
    puddle(a, 9, 3, 6.5, 2, 4)
    for x, runs in ((-10, 10), (2, 8), (9, 13)):
        drip(a, leaves, x, 0 if x != 2 else 1, x + 40, runs)
    return a


@ITEMS.of("flora")
def fire_flowers():
    a = Art()
    a.shadow(13, 3.5)
    a.light(0, -18, 20, GLOW, (30, 60))
    for side in (-1, 1):
        a.stroke(curve((0, 0), (side * 7, -6), (side * 13, -4)), 4, 1.4, SCORCHED, "1e1018")
    flame = ("...k...", "..kok..", ".kork..", ".koyok.", "koyyyok", "koywyok", ".koyok.", "..kkk..")
    for x, tall in ((0, 22), (-9, 13), (9, 15)):
        a.stroke(curve((x * 0.2, 0), (x * 0.5, -tall * 0.6), (x, -tall)), 2.2, 1.8, CHAR[2:], CHAR[0])
        a.stamp(x, -tall - 2, flame, {"k": "aa2822", "o": "f77f2d", "r": "e25323", "y": "feb042", "w": "ffe9a8"})
    return a


@ITEMS.of("flora")
def grass_ash():
    a = Art()
    a.shadow(12, 3)
    a.blades(10, 24, 18, ramp("423646 605a5e 7e7676 9e9692"), 4, line="221c28")
    a.blades(4, 16, 13, ramp("703026 aa2822 e25323 f77f2d"), 8, line="34181e")
    return a


@ITEMS.of("flora")
def fern_scorched():
    a = Art()
    fronds(a, SCORCHED + ramp("dc7a44"), "1e1018", 15, 17)
    return a


@ITEMS.of("flora")
def cactus_spiny():
    a = Art()
    skin = ramp("26202c 3c3440 544858 6e6468 8e8288")
    a.shadow(17, 3.5)
    a.blocks(12, 6)
    a.stroke([(-13, -13 - s * 0.9) for s in range(10)], 6.5, 6, skin, LINE, 1)
    a.stroke(curve((0, -9), (-13, -7), (-13, -15)), 6, 6, skin, LINE, 1)
    a.stroke(curve((0, -14), (13, -14), (13, -26)), 6, 5.5, skin, LINE, 2)
    a.stroke([(0, -s) for s in range(1, 33)], 11, 10, skin, LINE, 3)
    for y in range(-32, -2, 4):
        a.dots([(-3, y), (1, y + 2)], "d8c8bc")
    a.dots([(-14, -20), (-12, -16), (12, -24), (14, -20)], "d8c8bc")
    for x, y in ((0, -35), (-13, -25), (13, -29)):
        a.stamp(x, y, DAISY, {"k": "702a2e", "w": "f77f2d", "y": "ffe49a", "s": "e25323"})
    return a


@ITEMS.of("flora")
def mushrooms_ember():
    a = Art()
    a.shadow(15, 3.5)
    a.light(0, -13, 18, GLOW, (30, 60))
    caps, pale = ramp("502222 aa2822 c43d23 e25323 f77f2d feb042"), ramp("322428 56403e 70564e 8c7468 a89488")
    a.mushroom(4, -1, 18, 5, 17, 9, caps, lean=2, spots=3, seed=2, pale=pale, line="2b1c2c")
    a.mushroom(-6, 0, 11, 4, 13, 7, caps, lean=-3, spots=2, seed=5, pale=pale, line="2b1c2c")
    a.mushroom(1, 1, 5, 3, 8, 4, caps, spots=1, seed=7, pale=pale, line="2b1c2c")
    return a
