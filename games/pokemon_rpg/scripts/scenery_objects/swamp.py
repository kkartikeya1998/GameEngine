"""New objects of the swamp."""
from . import houses as H
from .draw import STEM, Art, curve, ellipse, noise, ramp, rect, rnd, tone
from .parts import Items, flowers, fronds, log_down, stones, tree_branched, trunk, tuft

ITEMS = Items()

LINE = "282628"
LEAF = ramp("162624 203428 2c462c 3c5a30 526e36 6e843e 8c9c4c")
REED = ramp("3a522e 526c36 728840 96a44e b8bc60")
BARK = ramp("281c25 383432 4a443c 5e5648 766c58 948870")
MOSS = ramp("46602e 627c34 889c40 a4a842")
ROCK = ramp("242a30 323a3e 444c4c 58605c 6e766c 888e7e a6aa94")
TIMBER = ramp("282628 423832 584a3c 6e5e48 867456 9e8c68")
CUT = ramp("584a3c 867456 9e8c68 b6a67e")
ORANGE = ramp("702a2e 9a4036 be6042 dc8858 f0b482")
VIOLET = ramp("342336 46305c 60447a 806098 a486b6 c8b2d4")
DARK_DOOR = ramp("201e24 302828 3e3a34 4a443c")
REED_ROOF = ramp("4e4a30 68643a 847e46 a09858 bcb470")
RUST_ROOF = ramp("3a2430 5c3238 7e4a40 a0684e be8a62")
TEAL_ROOF = ramp("202c34 2e4848 44665c 64866c 8ca880")
GLOW = "b4f06e"


@ITEMS.of("stones")
def mossy_stone_left_large(): return stones([(10, 20, 13, -5, 3), (-1, 38, 19, -16, 6)], ROCK, MOSS, ((-11, 2), (17, 3)), REED, LINE)


@ITEMS.of("stones")
def mossy_stone_right_large(): return stones([(-9, 22, 13, 8, 5), (2, 40, 17, 17, 9)], ROCK, MOSS, ((12, 5), (-16, 4)), REED, LINE)


@ITEMS.of("stones")
def mossy_stone_left_small(): return stones([(0, 21, 14, -9, 12)], ROCK, MOSS, ((8, 1),), REED, LINE)


@ITEMS.of("stones")
def mossy_stone_right_small(): return stones([(0, 23, 13, 9, 2)], ROCK, MOSS, ((-8, 7),), REED, LINE)


# ---- houses ----

def lamp(a, x, y):
    a.light(x + 0.5, y, 10, GLOW)
    a.paint(ellipse(x + 0.5, y, 3, 3), lambda px, py: "def9a7" if px <= x and py < y else "a3d755", "5f6c3d")


@ITEMS.of("houses")
def hut_reed_small():
    a = Art()
    a.shadow(32, 7)
    H.wall(a, 0, 0, 23, 22, "planks", 3, TIMBER)
    H.eaves_shadow(a, 0, 23, -20)
    H.door(a, 7, 0, wide=11, tall=17, rim=H.BRICK, wood=DARK_DOOR)
    H.window(a, -11, -11, wide=8, high=7)
    roof = H.roof_shape(0, -19, 31, 20, 34, power=2.0, arch=0.2)
    a.paint(roof.keys(), H.thatch(roof, REED_ROOF, 6, moss=0.1, high=8), LINE)
    lamp(a, -28, -13)
    return a


@ITEMS.of("houses")
def hut_rust_wide():
    a = Art()
    a.shadow(54, 8)
    H.wall(a, 0, 0, 44, 24, "planks", 8, TIMBER)
    H.eaves_shadow(a, 0, 44, -22)
    H.door(a, -12, 0, tall=18, rim=H.BRICK, wood=DARK_DOOR)
    for x in (-33, 10, 31):
        H.window(a, x, -13, wide=9, high=7, frame=ramp("33252a 6e4a34 a26a42"))
    roof = H.roof_shape(0, -21, 53, 41, 42)
    a.paint(roof.keys(), H.shingles(roof, RUST_ROOF, 4, moss=0.4), LINE)
    H.chimney(a, 27, -55, 11)
    return a


@ITEMS.of("houses")
def hut_stilts_teal():
    a = Art()
    a.shadow(36, 5, 0, -1)
    a.blocks(56, 10)
    posts = ramp("282628 383432 4a443c 5e5648 6e5e48")
    for x in (-26, 0, 26):
        a.stroke([(x, -s) for s in range(2, 26)], 6, 6, posts, LINE, x)
    a.stroke([(24, -22), (3, -6)], 3, 3, posts, LINE)
    for start in (-24, 24):
        side = 1 if start > 0 else -1
        a.stroke([(start - side * i, -22 + i * 0.75) for i in range(21)], 3, 3, posts, LINE)
    a.paint(rect(-36, -29, 36, -24), H.planks(TIMBER, 5, 5), LINE)
    H.wall(a, 0, -28, 30, 23, "planks", 6, TIMBER)
    H.eaves_shadow(a, 0, 30, -49)
    H.door(a, -13, -28, wide=11, tall=17, rim=H.BRICK, wood=DARK_DOOR)
    H.window(a, 13, -39, wide=11, high=7)
    for x in (-18, -8):                      # the ladder leads to the door
        a.stroke([(x, -s) for s in range(1, 27)], 2, 2, TIMBER[2:], LINE)
    for y in range(-23, -2, 4):
        a.paint(rect(-16, y, -9, y + 2), TIMBER[4], TIMBER[0])
    roof = H.roof_shape(0, -48, 39, 26, 36, power=2.0, arch=0.2)
    a.paint(roof.keys(), H.thatch(roof, TEAL_ROOF, 9, moss=0.12, high=8), LINE)
    lamp(a, 34, -41)
    return a


@ITEMS.of("houses")
def hut_mushroom():
    """A house in a mushroom."""
    a = Art()
    a.blocks(50, 20)
    a.shadow(32, 7)
    stem = {}
    for y in range(-36, 1):
        half = 25 - 7 * (-y / 36) ** 0.7
        for x in range(-27, 27):
            u = (x + 0.5) / half
            if abs(u) <= 1 and y < 2 - 4 * u * u:
                stem[(x, y)] = u
    a.paint(stem.keys(), lambda x, y: tone(STEM, 0.8 - 0.4 * stem[(x, y)] + 0.35 * (noise(x * 0.8, y * 0.12, 3) - 0.5)
                                           - (0.5 if y < -25 else 0), x, y, 0.4), "403136")
    H.door(a, -4, 0, wide=11, tall=18, rim=ramp("584a3c 867456 9e8c68 b6a67e"))
    H.window(a, 13, -14, wide=7, high=7)
    cap, half = {}, 42
    for x in range(-half, half):
        u = (x + 0.5) / half
        dome = -29 - 34 * (1 - u * u) ** 0.55
        brim = -30 + 5 * (1 - u * u) ** 0.5
        for y in range(-66, -22):
            if dome <= y + 0.5 <= brim:
                cap[(x, y)] = (u, (y + 0.5 - dome) / (brim - dome), brim - y)

    def colour(x, y):
        u, v, up = cap[(x, y)]
        if up < 5:
            return "4a1c28" if x % 3 == 0 else "702a2e"
        return tone(ORANGE, 0.98 - 0.62 * v - 0.3 * max(0, u) + 0.16 * (noise(x * 0.3, y * 0.4, 6) - 0.5), x, y, 0.5)
    a.paint(cap.keys(), colour, "402129")
    for x, y, rx, ry in ((-24, -48, 4, 3), (-7, -57, 5, 2.6), (13, -52, 5, 3.4), (30, -42, 3.4, 3), (-11, -41, 3.6, 2.4), (6, -39, 2.4, 1.6)):
        a.paint(ellipse(x, y, rx, ry), lambda px, py: "f4f0e2" if py < y + ry * 0.3 else "d2c4aa", None)
    H.chimney(a, 24, -52, 11, wide=7)
    return a


# ---- logs ----

@ITEMS.of("logs")
def log_mossy_vertical():
    a = Art()
    a.shadows |= rect(-9, -33, 10, -2) | ellipse(1, -2, 11, 4)
    log_down(a, 0, 36, 16, BARK, CUT, seed=2, moss=(0.6, MOSS), line=LINE)
    for x, y in ((7, -21), (8, -17)):        # bracket fungi
        a.paint(ellipse(x, y, 3.6, 1.6), lambda px, py: "dc8858" if py < y else "9a4036", "402129")
    return a


@ITEMS.of("logs")
def log_mossy_vertical_long():
    a = Art()
    a.shadows |= rect(-9, -50, 10, -2) | ellipse(1, -2, 11, 4)
    log_down(a, 0, 54, 15, BARK, CUT, seed=7, moss=(0.55, MOSS), line=LINE)
    for i, (x, tall) in enumerate(((-4, 5), (2, 7), (5, 4))):
        a.mushroom(x, -31 + i * 2, tall, 2.4, 8, 4, VIOLET, spots=1, seed=i, line="302242")
    return a


@ITEMS.of("logs")
def log_floating_vertical():
    """Lies in the water: ripples around it, no shadow."""
    a = Art()
    log_down(a, 0, 46, 15, BARK, CUT, seed=11, moss=(0.62, MOSS), line=LINE)
    for x, y in ellipse(0, -21, 13, 28) - ellipse(0, -21, 12, 27):
        if noise(x * 0.3, y * 0.2, 3) > 0.42:
            a.lights[(x, y)] = (0x70, 0x8c, 0x62, 150)
    for p in ellipse(0, -5, 10, 7) | rect(-9, -40, 9, -4):
        a.lights.setdefault(p, (0x28, 0x32, 0x33, 130))
    a.box, a.flat = None, True
    return a


# ---- flora ----

@ITEMS.of("flora")
def tree_willow():
    a = Art()
    a.shadow(26, 5, 0, -1)
    trunk(a, 0, 30, 12, BARK, 4, flare=2.0)
    for i, x in enumerate((-22, 22, -14, 15, -5, 7)):
        a.stroke(curve((0, -28), (x * 0.5, -44), (x, -40)), 4, 2, BARK, LINE, i)
    a.ball([(0, -64, 14), (-15, -56, 14), (15, -55, 14), (-25, -44, 9), (25, -43, 9), (0, -50, 17)], LEAF, 5, LINE, 0.45)
    for i in range(17):                      # hanging strands, the outer ones longest
        x = -32 + i * 4
        long = 12 + 15 * abs(x) / 32 + 9 * rnd(i, 1, 5)
        y = -36 - 9 * (1 - (x / 34) ** 2)
        a.stroke([(x + 1.2 * noise(k * 0.3, i, 2), y + k) for k in range(int(long))], 3.4, 1.2, LEAF[2 + i % 2:6], LINE, i, 0.5)
    return a


def vines(a, places, seed):
    """Moss that hangs from the leaves. places: (x, y, length)."""
    for i, (x, y, long) in enumerate(places):
        a.stroke([(x + noise(k * 0.3, i, seed), y + k) for k in range(long)], 1.8, 1, LEAF[3:6], LINE, i)


SWAMP_CROWN = [(0, -66, 12), (-13, -58, 12), (14, -57, 11), (1, -52, 13)]
BUNCH = [(0, -7, 8), (-7, -2, 7), (7, -2, 7)]


@ITEMS.of("flora")
def tree_swamp_branch():
    a, *_ = tree_branched(44, 11, SWAMP_CROWN, [(17, (25, -31), BUNCH)], LEAF, 5, LINE, BARK, 26, flare=1.6, roots=17)
    vines(a, ((-20, -48, 11), (-13, -45, 7), (9, -44, 9), (18, -26, 10), (26, -26, 7), (31, -28, 12)), 3)
    return a


@ITEMS.of("flora")
def tree_swamp_branches():
    a, *_ = tree_branched(46, 12, [(x, y - 3, r) for x, y, r in SWAMP_CROWN], [(14, (-26, -27), BUNCH), (22, (25, -38), BUNCH)],
                          LEAF, 9, LINE, BARK, 29, flare=1.6, roots=19)
    vines(a, ((-32, -23, 11), (-23, -22, 8), (-14, -48, 7), (7, -47, 10), (19, -33, 9), (29, -34, 14)), 6)
    return a


@ITEMS.of("flora")
def tree_willow_branches():
    """Three heads, each with its own curtain."""
    a = Art()
    a.shadow(31, 6, 0, -1)
    grown = [a.stroke(curve((0, -12), (-16, -15), (-26, -24), (-27, -36)), 7, 3, BARK, LINE, 2, 0.3, 0.62),
             a.stroke(curve((0, -19), (14, -22), (25, -30), (27, -44)), 7, 3, BARK, LINE, 3, 0.3, 0.62)]
    trunk(a, 0, 62, 13, BARK, 6, 1.9, 0.35, grown)
    heads = ((0, -66, 21, 13), (-28, -37, 13, 9), (28, -46, 13, 10))
    for n, (cx, cy, wide, long) in enumerate(heads):
        r = wide * 0.62
        a.ball([(cx, cy - r * 0.7, r), (cx - r * 0.9, cy, r * 0.85), (cx + r * 0.9, cy, r * 0.85)], LEAF, 5 + n, LINE, 0.45)
        for i, x in enumerate(range(-wide + 1, wide, 4)):
            far = abs(x) / wide
            length = int(long * (0.55 + 0.6 * far + 0.4 * rnd(i, n, 5)))
            y = cy + r * 0.55 * (1 - far * 0.9)
            a.stroke([(cx + x + noise(k * 0.3, i, n), y + k) for k in range(length)], 3.2, 1.2, LEAF[2 + i % 2:6], LINE, i, 0.5)
    return a


def leaning(side, seed):
    """A dead tree that leans over, with hanging moss."""
    a = Art()
    a.shadow(18, 4, 0, -1)
    a.blocks(18, 7)
    for x in (-9, -4, 6, 10):
        a.stroke(curve((0, -7), (x * 0.7, -5), (x * 1.5, 0)), 4, 1.6, BARK, LINE, x)
    a.stroke(curve((0, -3), (side * 3, -26), (side * 16, -34), (side * 27, -52)), 10, 3, BARK, LINE, seed, 0.6)
    limbs = (((7, -27), (16, -27), (25, -31)), ((14, -37), (8, -46), (5, -56)), ((20, -43), (28, -42), (34, -46)), ((-1, -19), (-7, -23), (-12, -33)))
    for limb in limbs:
        a.stroke(curve(*[(side * x, y) for x, y in limb]), 3.6, 1.4, BARK, LINE, seed)
    for i, (x, y, long) in enumerate(((21, -28, 13), (25, -30, 9), (30, -42, 14), (15, -35, 8), (-9, -31, 9))):
        a.stroke([(side * x + noise(k * 0.4, i, seed), y + k) for k in range(long)], 2.4, 1, LEAF[3:6], LINE, i)
    return a


@ITEMS.of("flora")
def tree_dead_left(): return leaning(-1, 3)


@ITEMS.of("flora")
def tree_dead_right(): return leaning(1, 8)


@ITEMS.of("flora")
def mushroom_violet_large():
    a = Art()
    a.shadow(20, 4.5)
    a.blocks(30, 8)
    a.mushroom(9, -2, 29, 8, 26, 13, VIOLET, spots=4, seed=1, line="302242")
    a.mushroom(-9, -1, 18, 7, 22, 10, VIOLET, spots=3, seed=2, line="302242")
    a.mushroom(1, 1, 8, 5, 12, 6, VIOLET, spots=2, seed=3, line="302242")
    return a


@ITEMS.of("flora")
def mushrooms_leaning():
    a = Art()
    a.shadow(15, 3.5)
    a.mushroom(4, -1, 20, 4, 15, 8, ORANGE, lean=5, spots=3, seed=4)
    a.mushroom(-3, 0, 14, 4, 13, 7, ORANGE, lean=-6, spots=2, seed=5)
    a.mushroom(1, 1, 6, 3, 8, 4, ORANGE, spots=1, seed=6)
    return a


@ITEMS.of("flora")
def pitcher_plant():
    a = Art()
    a.shadow(18, 3.5)
    for i, (x, y, tall) in enumerate(((0, -3, 27), (-13, -1, 15), (13, 0, 17))):
        side = -1 if x < 0 else 1
        a.stroke(curve((x * 0.3, y), (x * 1.1, y - tall * 0.2), (x, y - tall)), 2.6, 8.5, REED, "38332b", i)
        a.stroke(curve((x + side * 4, y - tall - 1), (x + side * 4, y - tall - 8), (x - side * 4, y - tall - 7)), 3, 2, ORANGE[1:4], "402129")
        a.paint(ellipse(x, y - tall - 1, 5, 2.6), "be6042", "402129")
        a.paint(ellipse(x, y - tall - 0.8, 3.4, 1.4), "4a1c28", None)
        a.dots([(x - 1, y - tall + 5), (x + 1, y - tall + 8), (x, y - tall + 11)], "9a4036")
    tuft(a, 0, 1, 7, 3, REED)
    return a


@ITEMS.of("flora")
def iris():
    head = ("..kkk..", ".kvvvk.", "kvkvkvk", "vvvyvvv", "kvdkdvk", ".kk.kk.")
    return flowers(((0, -5), (-10, -2), (10, -3), (-4, 1), (6, 2)), head,
                   {"k": "342336", "v": ("b896d0", "8c86dc", "dccaf0"), "y": "fadc78", "d": "60447a"}, 4, 13, REED)


@ITEMS.of("flora")
def reeds_red():
    a = Art()
    a.shadow(13, 3)
    a.blades(9, 24, 25, ramp("4a2c2c 6e3e34 8c5a3e a87c4c"), 6, line=LINE)
    a.blades(5, 16, 17, REED, 9, line=LINE)
    return a


@ITEMS.of("flora")
def fern_swamp():
    a = Art()
    fronds(a, LEAF[2:] + LEAF[-1:], LINE, 17, 19, 7)
    return a


@ITEMS.of("flora")
def lotus():
    """On the water, like the lily pads."""
    a = Art()
    a.flat = True
    for x, y, r in ((-10, -6, 9), (9, -9, 8), (4, 0, 7)):
        pad = ellipse(x, y, r, r * 0.55) - ellipse(x + r * 0.7, y - 1, r * 0.55, 1.6)
        a.paint(pad, lambda px, py: tone(LEAF[3:6], 0.7 - 0.5 * (py - y) / r + 0.5 * (noise(px * 0.5, py * 0.6, 3) - 0.5), px, py), LINE)
    petals = ramp("86486c c0869c f0a8c4 fce2e4")
    for dx, tall in ((-6, 5), (6, 5), (-3, 8), (3, 8), (0, 10)):
        a.stroke(curve((-10, -7), (-10 + dx, -9), (-10 + dx, -7 - tall)), 4.6, 1.2, petals, "563b48")
    a.dots([(-10, -9), (-9, -9)], "fadc78")
    return a
