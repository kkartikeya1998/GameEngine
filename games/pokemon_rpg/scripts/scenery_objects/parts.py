"""Objects that several biomes have in their own colours: logs, trees, ferns, flowers."""
from .draw import Art, curve, ellipse, noise, ramp, rnd, tone, WOOD

LEAF = ramp("1c3436 26483c 346240 488042 649e46 8aba4e bad86c")
FRESH = ramp("28503a 3c6e3a 588e3a 7aac3c a0c848 cce476")
MOSSY = ramp("3a5c38 567c3a 789c42 a0c848")
LEAF_LINE = "2c2c2d"


class Items(dict):
    """name -> (kind, how it is drawn), in the order they are written."""

    def of(self, kind):
        def add(make):
            self[make.__name__] = (kind, make)
            return make
        return add


def tuft(a, x, y, tall, seed, colours=FRESH):
    """A few blades of grass."""
    for i in range(4):
        dx = (i - 1.5) * 1.6
        high = tall * (0.7 + 0.4 * rnd(i, seed))
        a.stroke([(x + dx * (0.5 + t / 8), y - high * t / 8) for t in range(9)], 1.4, 0.8, colours[1 + i % 3:3 + i % 3], None)


def log_down(a, x, length, width, bark, wood, seed=0, foot=0, moss=None, line=None):
    """A log along the vertical axis: its far end is above, its cut end faces the viewer. moss: (how rare, colours).
    Returns its pixels."""
    a.blocks(width - 2, length - 11)
    half, face = width / 2, width * 0.42
    top = foot - length
    body = {}
    for y in range(round(top), foot):
        for px in range(int(x - half - 2), int(x + half + 3)):
            u = (px + 0.5 - x) / (half + 0.5 * (noise(y * 0.3, 1, seed) - 0.5))
            if abs(u) > 1 or y + 0.5 < top + half * 0.55 * (1 - (1 - u * u) ** 0.5):
                continue
            if y + 0.5 > foot - face and ((px + 0.5 - x) / half) ** 2 + ((y + 0.5 - foot + face) / face) ** 2 > 1:
                continue
            body[(px, y)] = u

    def colour(px, y):
        u = body[(px, y)]
        if moss and noise(px * 0.35, y * 0.35, seed + 4) > moss[0]:
            return moss[1][min(len(moss[1]) - 1, int(rnd(px, y, seed) * 2.2) + (1 if u < 0 else 0))]
        if noise(px * 1.3, y * 0.22, seed + 8) > 0.8:
            return bark[0]
        level = 0.74 - 0.5 * abs(u + 0.35) - 0.12 * (u > 0.5) + 0.45 * (noise(px * 0.8, y * 0.16, seed) - 0.5)
        return tone(bark, level, px, y, 0.3)
    a.paint(body.keys(), colour, line or bark[0])
    cy = foot - face

    def rings(px, y):
        far = (((px + 0.5 - x) / half) ** 2 + ((y + 0.5 - cy) / face) ** 2) ** 0.5
        if far > 0.78:
            return wood[1] if px > x else wood[2]
        return wood[1] if 0.38 < far < 0.55 else wood[3] if far < 0.38 or px < x else wood[2]
    a.paint(ellipse(x, cy, half - 0.4, face - 0.2), rings, bark[1])
    a.dots([(int(x), cy), (int(x) - 1, cy)], wood[0])
    return set(body)


def log_across(a, cx, foot, length, width, bark, wood, seed=0, moss=None, line=None):
    """A log along the horizontal axis, its cut end to the right."""
    a.blocks(length - 6, 6)
    left, right, half = cx - length / 2, cx + length / 2, width / 2
    face = width * 0.32
    cy = foot - half
    body = {}
    for px in range(int(left - 1), int(right - face) + 1):
        for y in range(int(foot - width - 1), foot + 1):
            v = (y + 0.5 - cy) / (half + 0.5 * (noise(px * 0.3, 1, seed) - 0.5))
            if abs(v) <= 1 and px + 0.5 >= left + half * 0.55 * (1 - (1 - v * v) ** 0.5):
                body[(px, y)] = v

    def colour(px, y):
        v = body[(px, y)]
        if moss and noise(px * 0.35, y * 0.35, seed + 4) > moss[0]:
            return moss[1][min(len(moss[1]) - 1, int(rnd(px, y, seed) * 2.2) + (1 if v < 0 else 0))]
        if noise(px * 0.22, y * 1.3, seed + 8) > 0.8:
            return bark[0]
        return tone(bark, 0.62 - 0.48 * v + 0.4 * (noise(px * 0.16, y * 0.8, seed) - 0.5), px, y, 0.3)
    a.paint(body.keys(), colour, line or bark[0])

    def rings(px, y):
        far = (((px + 0.5 - right + face) / face) ** 2 + ((y + 0.5 - cy) / half) ** 2) ** 0.5
        return wood[2] if far > 0.78 else wood[1] if 0.38 < far < 0.6 else wood[3]
    a.paint(ellipse(right - face, cy, face, half), rings, bark[1])
    return set(body)


def trunk(a, x, tall, wide, colours=WOOD, seed=0, flare=1.5, taper=0.0, grown=()):
    """grown: what grows out of it (Art.stroke's results), drawn before; no line is left between them and the trunk."""
    a.blocks(wide * 1.2, 6 if wide < 9 else 8)
    shape = {}
    for step in range(tall):
        t = step / tall
        half = wide / 2 * (1 - taper * t + (flare - 1) * (1 - t) ** 2.5)
        for px in range(int(x - half - 2), int(x + half + 2)):
            u = (px + 0.5 - x) / half
            if abs(u) <= 1:
                shape[(px, -1 - step)] = u

    def colour(px, y):
        level = 0.68 - 0.42 * shape[(px, y)] + 0.5 * (noise(px * 0.9, y * 0.18, seed) - 0.5) - (0.35 if y < -tall + 4 else 0)
        return tone(colours, level, px, y, 0.3)
    a.paint(shape.keys(), colour, colours[0])
    for part in grown:
        a.pixels.update({p: c for p, c in part.items() if p not in shape})


def tree(tall, wide, circles, colours, seed, line=LEAF_LINE, bark=WOOD, shadow=None, grain=0.42):
    """A trunk and leaves as circles (x, y, radius). Returns the art and the pixels of the leaves."""
    a = Art()
    a.shadow(shadow or wide * 2.1, None, 0, -1)
    trunk(a, 0, tall, wide, bark, seed)
    return a, a.ball(circles, colours, seed, line, grain)


def tree_branched(tall, wide, crown, limbs, colours, seed, line=LEAF_LINE, bark=WOOD, shadow=None, grain=0.42, flare=1.5, roots=0):
    """A tree with leaves on its side branches too. limbs: (the height at which it leaves the trunk, its end (x, y), its
    leaves as circles around that end); roots: how far they reach. Returns the art, the pixels of the crown and those of
    each limb's leaves."""
    a = Art()
    a.shadow(shadow or wide * 2.4, None, 0, -1)
    grown = []
    for i, (high, (x, y), _) in enumerate(limbs):
        path = curve((0, -high + 3), (x * 0.5, -high), (x * 0.95, y + (-high - y) * 0.4), (x, y))
        grown.append(a.stroke(path, max(4.5, wide * 0.62), 3, bark, bark[0], seed + i, 0.3, 0.62))
    for i, u in enumerate((-1, 1, -0.6, 0.65) if roots else ()):
        grown.append(a.stroke(curve((u * 2, -6), (u * roots * 0.7, -5), (u * roots, 1 if i > 1 else -1)), 5, 1.6, bark, bark[0], seed + i, 0.3, 0.6))
    trunk(a, 0, tall, wide, bark, seed, flare, 0.3, grown)
    shapes = [a.ball(crown, colours, seed, line, grain)]
    for i, (_, (x, y), circles) in enumerate(limbs):
        shapes.append(a.ball([(x + cx, y + cy, r) for cx, cy, r in circles], colours, seed + 5 + i, line, grain))
    return (a, *shapes)


def fruit(a, shape, count, seed, rows, colours, apart=7):
    """Things in the leaves, evenly spread."""
    places, spots = sorted(shape), []
    for i in range(count * 40):
        x, y = places[int(rnd(i, 1, seed) * len(places))]
        if len(spots) == count:
            break
        inside = all((x + dx, y + dy) in shape for dx, dy in ((-2, 0), (3, 0), (0, -2), (0, 3)))
        if inside and all(abs(x - p[0]) + abs(y - p[1]) > apart for p in spots):
            spots.append((x, y))
            a.stamp(x, y, rows, colours)


def fronds(a, colours, line, reach, tall, count=7):
    """A fern: arching fronds, the middle ones behind."""
    a.shadow(reach + 1, 3.5)
    for i in sorted(range(count), key=lambda i: abs(i - (count - 1) / 2)):
        u = i / (count - 1) * 2 - 1
        path = curve((u * 2, -1), (u * reach * 0.55, -tall * (1.3 - 0.3 * abs(u))), (u * reach * 1.1, -tall * (0.98 - 0.9 * abs(u))), steps=24)
        a.stroke(path, 1.6, 1.0, colours[1:3], line, i)
        for k in range(4, 25, 2):
            px, py = path[k]
            size = 3.4 * (1 - k / 30)
            for side in (-1, 1):
                a.stroke([(px, py), (px + side * size * 0.8, py + side * u * size * 0.4 + size * 0.5)], 1.6, 1.0,
                         colours[3:5] if side * 1 < 0 else colours[2:4], None, k)


def stones(parts, colours, moss=MOSSY, tufts=(), green=FRESH, line="302433"):
    """Standing stones. parts: (x, height, width, lean, seed), the ones behind first."""
    a = Art()
    reach = max(abs(p[0]) + p[2] / 2 for p in parts)
    a.shadow(reach + 4)
    a.blocks(reach * 1.7, 9 if len(parts) > 1 else 6)
    for x, height, width, lean, seed in parts:
        shape = a.slab(x, height, width, lean, colours, seed, line)
        top = min(p[1] for p in shape)
        for px, py in shape:
            low, high = py > -height * 0.2, py < top + height * 0.16
            if (low or high) and noise(px * 0.5, py * 0.5, seed + 9) > (0.5 if low else 0.55):
                a.dot(px, py, moss[1 + int(rnd(px, py, seed) * 2.5)] if px < x + (lean if high else 0) else moss[0])
    for x, seed in tufts:
        tuft(a, x, 1, 5, seed, green)
    return a


DAISY = (".kkk.", "kwwwk", "kwywk", "kswsk", ".kkk.")
TULIP = ("k.k.k", "kpkpk", "kpppk", "kddpk", ".kkk.")


def flowers(places, head, colours, seed, tall=9, green=FRESH):
    """One flower at each of places; a tuple of colours alternates from flower to flower."""
    a = Art()
    a.shadow(max(abs(p[0]) for p in places) + 5, 3)
    for i, (x, y) in enumerate(places):
        tuft(a, x, y, 5, seed + i, green)
        high = tall + int(rnd(i, 4, seed) * 4)
        a.stroke([(x, y - s) for s in range(high)], 1.2, 1.0, green[1:3], None)
        a.stamp(x, y - high, head, {k: v[i % len(v)] if isinstance(v, tuple) else v for k, v in colours.items()})
    return a
