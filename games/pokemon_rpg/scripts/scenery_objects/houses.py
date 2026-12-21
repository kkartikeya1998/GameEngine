"""Houses in the biomes' style, of any size: a wall, what is on it, and a roof that is seen from above."""
import math

from .draw import SNOW, WOOD, ellipse, noise, polygon, ramp, rect, rnd, tone

# Roof colours, dark to light. The first is the one of countryside's house_small.
RED = ramp("502634 74383c 985042 bc6e4a d8925c")
BLUE = ramp("2c2c4a 3a4470 4c6496 6488b4 8cb0d0")
GREEN = ramp("1e3a3a 2c5246 42744c 649650 94b862")
GOLD = ramp("5e3834 80543a a87c42 cca452 e6c878")
PLUM = ramp("38223e 56305a 7c4672 a4648a c88ca4")
TEAL = ramp("1e3440 285058 3a7476 5c9a90 8cc0ac")
SLATE = ramp("221c28 302836 403646 544858 6c5e6c")

PLASTER = ramp("8c7464 b09478 d4bc9c e8d8b8 f2e8d0")
BRICK = ramp("4e506c 686c86 848aa0 a2a8ba c2c6d2")
MOSS = ramp("567c3a 3a5c38 789c42")


def bricks(colours, seed, wide=9, high=4, moss=0.0):
    def colour(x, y):
        row = math.floor(y / high)
        along = x + (row % 2) * (wide // 2) + int(rnd(row, 3, seed) * 3)
        stone, inside = math.floor(along / wide), along % wide
        if y % high == high - 1 or inside == 0:
            return colours[0]
        if moss and rnd(x // 2, y // 2, seed) < moss * (1.4 if row >= -2 else 0.4):
            return MOSS[int(rnd(x, y, seed) * 3)]
        shade = 1 + int(rnd(stone, row, seed) * (len(colours) - 2))
        return colours[min(len(colours) - 1, shade + (1 if y % high == 0 and inside < wide - 2 else 0))]
    return colour


def planks(colours, seed, high=5):
    def colour(x, y):
        row, inside = math.floor(y / high), y % high
        if inside == high - 1:
            return colours[0]
        joint = (x + int(rnd(row, 1, seed) * 30)) % 26 == 0
        level = 0.62 - 0.12 * inside + 0.35 * (noise(x * 0.18, row * 7, seed) - 0.5) + 0.2 * (rnd(row, 4, seed) - 0.5)
        return colours[0] if joint else tone(colours, level, x, y, 0.3)
    return colour


def door(art, x, foot, wide=13, tall=20, wood=None, rim=None, wreath=False):
    """An arched door; rim: the colours of the stone around it, or None for a wooden frame."""
    wood = wood or ramp("42262e 5e3834 804e3a a26a42")
    around = rim or ramp("5e3834 804e3a a26a42 c48c52")
    edge = 3 if rim else 2
    x += 0.5

    def arch(w, h):
        r = w / 2
        bow = r * 0.9
        out = set()
        for px, py in rect(x - r - 1, foot - h - 1, x + r + 2, foot):
            dx, dy = (px + 0.5 - x) / r, (foot - h + bow - py - 0.5) / bow
            if abs(dx) <= 1 and (dy <= 0 or dx * dx + dy * dy <= 1):
                out.add((px, py))
        return out
    frame, leaf = arch(wide + 2 * edge, tall + edge), arch(wide, tall)

    def rimmed(px, py):
        if rim and (py + (px > x) * 2) % 5 == 0 and py > foot - tall + 4:
            return around[0]
        return around[-1] if px < x - wide / 2 else around[-2] if py < foot - tall + 2 else around[1]
    art.paint(frame, rimmed)
    art.paint(leaf, lambda px, py: wood[0] if (px - math.floor(x)) % 4 == 2 else
              tone(wood[1:], 0.75 - 0.06 * (px - x + 4) + 0.3 * (rnd(px, py // 3, 5) - 0.5), px, py, 0.2))
    for py in (foot - round(tall * 0.72), foot - 5):
        art.dots([(math.floor(x - wide / 2) + 1 + i, py) for i in range(wide // 2)], "4e506c")
    art.dots([(math.floor(x) + wide // 2 - 2, foot - round(tall * 0.45) + i) for i in range(2)], "fac765")
    if wreath:
        cy = foot - tall * 0.6
        ring = ellipse(x, cy, 4.2, 4.2) - ellipse(x, cy, 1.6, 1.6)
        art.paint(ring, lambda px, py: "1e4840" if rnd(px, py, 2) > 0.4 else "2a6048", "163438")
        for dx, dy in ((-3, 0), (2, -2), (1, 3)):
            art.dot(x + dx - 0.5, cy + dy, "dc5a4a")


def window(art, x, y, wide=9, high=8, lit=True, frame=None, box=False, shutters=None, seed=0, snow=False):
    """x, y: its middle."""
    frame = frame or ramp("583c33 804e3a a26a42")
    left, top = round(x - wide / 2), round(y - high / 2)
    if shutters:
        for sx in (left - 5, left + wide + 1):
            art.paint(rect(sx, top, sx + 4, top + high),
                      lambda px, py: shutters[0] if py % 3 == 0 else shutters[2 if px == sx else 1])
    art.paint(rect(left - 1, top - 1, left + wide + 1, top + high + 1),
              lambda px, py: frame[2] if px < left or py < top else frame[1])
    glass = ramp("d8893c fac765 ffe49a") if lit else ramp("2e3a56 4a6488 86aec8")
    mx, my = left + wide // 2, top + high // 2

    def pane(px, py):
        if px == mx or py == my and high > 5:
            return frame[0]
        return glass[2] if (px - left) + (py - top) in (2, 3) else glass[0] if py - top > high - 3 else glass[1]
    art.paint(rect(left, top, left + wide, top + high), pane, None)
    if box:
        art.paint(rect(left - 2, top + high + 1, left + wide + 2, top + high + 4),
                  lambda px, py: "804e3a" if py == top + high + 1 else "5e3834")
        for px in range(left - 2, left + wide + 2):
            art.dot(px, top + high, "567c3a" if rnd(px, 1, seed) > 0.4 else "789c42")
            if rnd(px, 2, seed) > 0.55:
                art.dot(px, top + high - 1, ("f0a8c4", "fff6e4", "fadc78", "a486d6")[int(rnd(px, 3, seed) * 4)])
    if snow:
        for px in range(left - 2, left + wide + 2):
            art.dots([(px, top + high + 1)] + ([(px, top + high)] if rnd(px, 4, seed) > 0.4 else []), "f8fcff")


def chimney(art, x, foot, tall=14, colours=None, snow=False, wide=9):
    colours = colours or BRICK
    right = x + wide // 2
    course = bricks(colours, 6, 5, 3)

    def shade(px, py):
        c = course(px, py)
        return colours[max(0, colours.index(c) - 1)] if px > right - 3 else c
    art.paint(rect(x - wide // 2, foot - tall, right + 1, foot), shade)
    art.paint(ellipse(x + 0.5, foot - tall, wide / 2 + 1.2, 2.8), "f8fcff" if snow else colours[3])
    art.paint(ellipse(x + 0.5, foot - tall, wide / 2 - 0.8, 1.7), "261a26", None)


def roof_shape(cx, foot, low, high, tall, dip=3.0, power=1.8, arch=0.13):
    """The outline of a roof: half as wide as `low` below and `high` above, its edges bent. {(x, y): (u, t, eave)}"""
    out = {}
    for x in range(math.floor(cx - low), math.ceil(cx + low)):
        across = x + 0.5 - cx
        eave = foot + dip * (1 - (across / low) ** 2)
        for y in range(math.floor(foot - tall - 2), math.ceil(foot + dip) + 1):
            t = (eave - y - 0.5) / tall
            if t < 0 or t > 1 - arch * (across / high) ** 2:
                continue
            half = low - (low - high) * t ** power
            if t < 0.05:
                half -= (0.05 - t) * 40
            if abs(across) <= half:
                out[(x, y)] = (across / half, t, eave)
    return out


def shingles(shape, colours, seed, moss=0.15, high=6, ridge=True):
    """Bent rows of shingles, each with a scalloped shadow below."""
    top, widest = {}, (max(x for x, _ in shape) - min(x for x, _ in shape)) / 2
    for x, y in shape:
        top[x] = min(top.get(x, 999), y)

    def colour(x, y):
        u, t, eave = shape[(x, y)]
        up = eave - y - 0.5
        if ridge and y - top[x] < 6 and abs(u) < 0.93 and t > 0.7:
            return colours[1] if y - top[x] == 5 else colours[3] if (x + 60) % 9 == 0 else colours[4]
        row, inside = math.floor(up / high), up % high
        wide = 9 + int(rnd(row, 1, seed) * 4)
        along = x + int(rnd(row, 2, seed) * 12) + 300
        bow = abs((along % wide) / wide - 0.5) * 2
        level = 2 + (rnd(along // (wide * 2), row, seed) > 0.42)
        if rnd(along // wide, row, seed + 5) > 0.96:
            level += 1
        if inside < 0.9 + 1.6 * (1 - bow * bow):
            level = 1
        elif inside < 3.4 and (x + y) % 2 == 0 and bow < 0.7:
            level -= 1
        left = (1 - u) * widest * 0.8
        if left < 4 or left < 8 and (x + y) % 2:
            level -= 1
        if moss and rnd(x // 2, y, seed + 2) < moss * 0.35 * (1.6 if inside < 2.5 else 0.5):
            return MOSS[int(rnd(x, y, seed) * 2)]
        return colours[max(0, min(4, level))]
    return colour


def thatch(shape, colours, seed, moss=0.1, high=9):
    def colour(x, y):
        u, t, eave = shape[(x, y)]
        up = eave - y - 0.5
        row, inside = math.floor(up / high), up % high
        if inside < 1 and row > 0:
            return colours[0]
        level = 0.55 + 0.05 * inside - 0.22 * max(0, u) + 0.5 * (rnd(x, y // 4, seed + row) - 0.5) + 0.2 * (noise(x * 0.2, row, seed) - 0.5)
        if moss and rnd(x, y, seed + 3) < moss * 0.4:
            return MOSS[int(rnd(x, y, seed) * 2)]
        return tone(colours, level, x, y, 0.2)
    return colour


def snowed(shape, seed):
    def colour(x, y):
        u, t, eave = shape[(x, y)]
        level = 0.5 + 0.3 * t - 0.1 * u + 0.75 * (noise((x + y) * 0.13, (y - x) * 0.33, seed) - 0.5) + 0.2 * (rnd(x, y, seed) - 0.5)
        return tone(SNOW[1:], level, x, y, 0.4)
    return colour


def half_snowed(art, shape, seed, part=0.45):
    """Snow on the upper part of a roof that is already drawn, slipping down in tongues."""
    snow = set()
    for (x, y), (_, t, _) in shape.items():
        if t > 1 - part - 0.34 * (noise(x * 0.16, 2, seed) - 0.5) - 0.12 * (noise(x * 0.5, 5, seed) - 0.5):
            snow.add((x, y))
    colour = snowed(shape, seed)
    for p in snow:
        art.dot(*p, colour(*p))
    for x, y in snow:
        if (x, y + 1) in shape and (x, y + 1) not in snow:
            art.dot(x, y, "92a6cc")
            art.dot(x, y + 1, "3a3450")


def wall(art, cx, foot, half, tall, kind, seed, colours=None, moss=0.05):
    """The front: timber (beams, plaster, a stone foot), logs, stone, planks."""
    if foot == 0:
        art.blocks(2 * half, 22)
    if kind == "timber":
        base = 11
        plaster = colours or PLASTER

        def beam(x, y):
            return tone(WOOD[1:5], 0.6 + 0.35 * (rnd(x, y // 4, seed) - 0.5), x, y, 0.3)
        art.paint(rect(cx - half, foot - tall, cx + half, foot - base),
                  lambda x, y: tone(plaster, 0.72 + 0.4 * (noise(x * 0.3, y * 0.3, seed) - 0.5), x, y))
        for x in (cx - half, cx + half - 4):
            art.paint(rect(x, foot - tall, x + 4, foot - base), beam)
        art.paint(rect(cx - half, foot - base - 3, cx + half, foot - base), beam)
        art.paint(rect(cx - half + 1, foot - base, cx + half - 1, foot), bricks(BRICK, seed, moss=0.2), "4e506c")
    elif kind == "logs":
        colours = colours or WOOD
        for row in range(math.ceil(tall / 5)):
            y = foot - (row + 1) * 5

            def log(px, py):
                if py - y == 4:
                    return colours[1]
                return tone(colours[2:], 0.75 - 0.17 * (py - y) + 0.3 * (noise(px * 0.2, row * 5, seed) - 0.5), px, py, 0.4)
            art.paint(rect(cx - half, y, cx + half, y + 5), log)
            for ex in (cx - half - 1, cx + half + 1):
                art.paint(ellipse(ex, y + 2.5, 3.2, 2.6), lambda px, py: colours[4] if py < y + 2 else colours[3])
    elif kind == "stone":
        art.paint(rect(cx - half, foot - tall, cx + half, foot), bricks(colours or BRICK, seed, moss=moss))
    else:
        colours = colours or WOOD[:6]
        art.paint(rect(cx - half, foot - tall, cx + half, foot), planks(colours, seed))
        for x in (cx - half, cx + half - 4):
            art.paint(rect(x, foot - tall, x + 4, foot), lambda px, py: tone(colours[2:], 0.6 - 0.12 * (px - x), px, py, 0.3))


def eaves_shadow(art, cx, half, y, deep=3):
    """The wall right under the roof is dark."""
    for px, py in rect(cx - half, y, cx + half, y + deep):
        if (px, py) in art.pixels:
            part = 0.5 if py < y + deep - 1 or (px + py) % 2 else 0.75
            art.pixels[(px, py)] = tuple(round(v * part) for v in art.pixels[(px, py)])


def gable(art, cx, foot, half, tall, colours, seed, front, over=6, thick=8, moss=0.15, snow=False):
    """A roof whose front is a triangle: the front itself, and the two slopes that meet over it."""
    art.paint(polygon([(cx - half, foot), (cx, foot - tall), (cx + half, foot)]), front)
    apex = foot - tall - thick
    slope = (tall + thick + 4) / (half + over)
    for side in (-1, 1):
        low = (cx + side * (half + over), foot + 4)
        band = polygon([(cx, apex), (cx, apex + thick + 2), (low[0] - side * 3, low[1] + 2), low])

        def colour(x, y):
            deep = y - (apex + abs(x + 0.5 - cx) * slope)
            level = 3 if side < 0 else 2
            if deep < 2.2:
                level += 1
            elif math.floor(abs(x + 0.5 - cx) + 3) % 7 == 0:
                level -= 2
            elif deep > thick * 0.8:
                level -= 1
            if moss and rnd(x, y, seed) < moss * 0.3:
                return MOSS[0]
            return colours[max(0, min(4, level))]
        art.paint(band, colour)
        if snow:
            art.snow_on(band, 4.2, seed, sides=False)
