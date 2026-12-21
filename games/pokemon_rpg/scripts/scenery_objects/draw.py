"""How the biomes' objects are drawn: the shapes and shading that all of them share.

The rules of the art, taken from the sheets there were first: 40 px a tile; light from the upper left; a plum outline of
one pixel around every part, tinted by what it surrounds; ramps of 4 to 7 colours, dithered; a flat oval shadow on the
ground; light as rings of one colour with alpha 30, 60, 90.

An Art's origin is where the object stands: x = 0 is its middle, y = 0 its foot, and up is negative.
"""
import math

from PIL import Image

LINE = "42262e"
SHADOW = (0x18, 0x24, 0x18, 84)


def rgb(colour):
    return colour if isinstance(colour, tuple) else tuple(int(colour[i:i + 2], 16) for i in (0, 2, 4))


def ramp(text):
    """Colours from dark to light."""
    return [rgb(c) for c in text.split()]


def mix(a, b, part):
    a, b = rgb(a), rgb(b)
    return tuple(round(p + (q - p) * part) for p, q in zip(a, b))


def rnd(*key):
    """0..1, always the same for the same key."""
    h = 2166136261
    for k in key:
        h = ((h ^ (int(k) & 0xffffffff)) * 16777619) & 0xffffffff
        h ^= h >> 13
    h = (h * 0x5bd1e995) & 0xffffffff
    return ((h ^ (h >> 15)) & 0xffffff) / 0x1000000


def noise(x, y, seed=0):
    """Smooth, 0..1."""
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    top = rnd(ix, iy, seed) * (1 - fx) + rnd(ix + 1, iy, seed) * fx
    low = rnd(ix, iy + 1, seed) * (1 - fx) + rnd(ix + 1, iy + 1, seed) * fx
    return top * (1 - fy) + low * fy


def tone(colours, level, x=0, y=0, dither=0.5):
    """The colour of a ramp at 0..1; between two of them it alternates like a chessboard."""
    at = max(0.0, min(0.999, level)) * (len(colours) - 1) + 0.5
    at += ((x + y) % 2 - 0.5) * dither
    return colours[max(0, min(len(colours) - 1, math.floor(at)))]


# ---- shapes: sets of pixels ----

def polygon(points):
    out = set()
    ys = [p[1] for p in points]
    for y in range(math.floor(min(ys)), math.ceil(max(ys)) + 1):
        cuts = []
        for (x1, y1), (x2, y2) in zip(points, points[1:] + points[:1]):
            if (y1 <= y + 0.5) != (y2 <= y + 0.5):
                cuts.append(x1 + (y + 0.5 - y1) * (x2 - x1) / (y2 - y1))
        cuts.sort()
        for left, right in zip(cuts[::2], cuts[1::2]):
            out.update((x, y) for x in range(math.ceil(left - 0.5), math.floor(right - 0.5) + 1))
    return out


def ellipse(cx, cy, rx, ry, rough=0.0, seed=0):
    out = set()
    for y in range(math.floor(cy - ry - 2), math.ceil(cy + ry + 2)):
        for x in range(math.floor(cx - rx - 2), math.ceil(cx + rx + 2)):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            edge = 1.0
            if rough:
                angle = math.atan2(dy, dx)
                edge += rough * (noise(angle * 2.2 + 20, 0, seed) - 0.5) * 2
            if dx * dx + dy * dy <= edge * edge:
                out.add((x, y))
    return out


def rect(x1, y1, x2, y2):
    return {(x, y) for x in range(round(x1), round(x2)) for y in range(round(y1), round(y2))}


def curve(*points, steps=60):
    """Points along a Bezier curve."""
    out = []
    for i in range(steps + 1):
        t, level = i / steps, list(points)
        while len(level) > 1:
            level = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(level, level[1:])]
        out.append(level[0])
    return out


class Art:
    def __init__(self):
        self.pixels, self.shadows, self.lights = {}, set(), {}
        self.box = None      # what blocks: (width, depth) in px at the foot, or None
        self.flat = False    # lies in the water or on the ground, so everything is drawn over it

    def blocks(self, width, depth):
        self.box = (round(width), round(depth))

    # ---- painting ----

    def paint(self, shape, colour, line=LINE, tint=0.22):
        """Fills a shape by colour(x, y), with an outline around it (line=None: without one)."""
        fill = {p: (rgb(colour(*p)) if callable(colour) else rgb(colour)) for p in shape}
        if line:
            for (x, y), c in fill.items():
                for q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if q not in fill:
                        self.pixels[q] = mix(line, c, tint)
        self.pixels.update(fill)

    def dot(self, x, y, colour):
        self.pixels[(round(x), round(y))] = rgb(colour)

    def dots(self, places, colour):
        for x, y in places:
            self.dot(x, y, colour)

    def stamp(self, x, y, rows, colours):
        """A small picture from characters; x, y is the middle of it."""
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c in colours:
                    self.dot(x - len(row) // 2 + i, y - len(rows) // 2 + j, colours[c])

    def shadow(self, rx, ry=None, cx=0.0, cy=0.0):
        self.shadows |= ellipse(cx, cy, rx, ry or max(2.0, rx * 0.24))

    def light(self, cx, cy, radius, colour, rings=(30, 60, 90)):
        for i, alpha in enumerate(rings):
            r = radius * (1 - i * 0.3)
            for p in ellipse(cx, cy, r, r):
                if self.lights.get(p, (0, 0, 0, 0))[3] < alpha:
                    self.lights[p] = (*rgb(colour), alpha)

    # ---- parts ----

    def stroke(self, points, start, end, colours, line=LINE, seed=0, grain=0.25, light=0.75):
        """A branch, stem or blade along points, its width going from start to end; round, lit from the left."""
        best = {}
        for i, (cx, cy) in enumerate(points):
            r = max(0.5, (start + (end - start) * i / max(1, len(points) - 1)) / 2)
            for y in range(math.floor(cy - r), math.ceil(cy + r) + 1):
                for x in range(math.floor(cx - r), math.ceil(cx + r) + 1):
                    dx, dy = x + 0.5 - cx, y + 0.5 - cy
                    far = math.hypot(dx, dy) / r
                    if far <= 1.0 and far < best.get((x, y), (9, 0))[0]:
                        best[(x, y)] = (far, (dx + dy * 0.6) / r)

        def colour(x, y):
            return tone(colours, light - 0.42 * best[(x, y)][1] + grain * (noise(x * 0.9, y * 0.35, seed) - 0.5), x, y, 0.3)
        self.paint(best.keys(), colour, line)
        return {p: self.pixels[p] for p in best}

    def ball(self, circles, colours, seed=0, line="2c2c2d", grain=0.3, squash=1.0, lift=0.0, clip=None):
        """Foliage, a rock or a heap: circles (x, y, radius) that melt into one, each lit from the upper left."""
        height = {}
        for n, (cx, cy, r) in enumerate(circles):
            for x, y in ellipse(cx, cy, r, r * squash):
                dx, dy = (x + 0.5 - cx) / r, (y + 0.5 - cy) / (r * squash)
                z = math.sqrt(max(0.0, 1 - dx * dx - dy * dy))
                if clip and not clip(x, y):
                    continue
                if (x, y) not in height or z * r + n * 0.4 > height[(x, y)][0]:
                    height[(x, y)] = (z * r + n * 0.4, dx, dy, z)
        ys = [p[1] for p in height]
        top, tall = min(ys), max(1, max(ys) - min(ys))

        def colour(x, y):
            _, dx, dy, z = height[(x, y)]
            level = 0.42 + lift - 0.27 * dx - 0.36 * dy + 0.14 * z - 0.24 * ((y - top) / tall - 0.35)
            streak = noise((x + y) * 0.22 + 9, (y - x * 0.6) * 0.62, seed) - 0.5
            return tone(colours, level + grain * 1.5 * streak + grain * 0.35 * (rnd(x, y, seed) - 0.5), x, y, 0.35)
        self.paint(height.keys(), colour, line)
        return set(height)

    def rock(self, cx, cy, rx, ry, colours, seed=0, line="271c26", rough=0.13, cracks=1):
        """A stone; cy is its middle. Flat light top, dark underside."""
        shape = ellipse(cx, cy, rx, ry, rough, seed)

        def colour(x, y):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            level = 0.55 - 0.18 * dx - 0.62 * dy + 0.3 * (noise(x * 0.45, y * 0.6, seed) - 0.5) + 0.12 * (rnd(x, y, seed) - 0.5)
            return tone(colours, level, x, y, 0.3)
        self.paint(shape, colour, line)
        for i in range(cracks):
            x, y = cx + (rnd(i, 1, seed) - 0.5) * rx, cy + ry * 0.1
            for step in range(2 + int(rnd(i, 2, seed) * 3)):
                if (round(x), round(y)) in shape:
                    self.dot(x, y, colours[0])
                x += 1 if rnd(i, step, seed) > 0.35 else 0
                y += 1 if rnd(i, step, seed + 1) > 0.6 else 0
        return shape

    def snow(self, cx, cy, rx, ry, seed=0):
        """A heap of snow."""
        shape = ellipse(cx, cy, rx, ry, 0.05, seed)

        def colour(x, y):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            return tone(SNOW, 0.78 - 0.16 * dx - 0.5 * dy + 0.12 * (noise(x * 0.5, y * 0.5, seed) - 0.5), x, y, 0.4)
        self.paint(shape, colour, "4a4455")

    def snow_on(self, shape, depth, seed=0, sides=True):
        """Snow that lies on the upper edge of a shape, with an uneven lower edge."""
        for x in {p[0] for p in shape}:
            column = sorted(p[1] for p in shape if p[0] == x)
            deep = depth * (0.55 + 0.9 * noise(x * 0.38, 3, seed))
            for y in column:
                if y - column[0] < deep:
                    far = (y - column[0]) / deep
                    self.dot(x, y, SNOW[-1] if far < 0.55 else SNOW[-3] if far < 0.8 else SNOW[2])
            if sides and rnd(x, 5, seed) > 0.82:
                self.dot(x, column[0] + round(deep), "84beda")

    def crystal(self, x, y, angle, length, width, style, line=None):
        """One prism from (x, y), leaning by `angle` degrees (left is negative)."""
        a = math.radians(angle)
        up, side = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
        half, shoulder = width / 2, 0.66

        def place(px, py):
            dx, dy = px + 0.5 - x, py + 0.5 - y
            t, s = (dx * up[0] + dy * up[1]) / length, dx * side[0] + dy * side[1]
            wide = half * (0.82 + 0.18 * max(0, t) / shoulder) if t < shoulder else half * (1 - t) / (1 - shoulder)
            return t, s / max(0.3, wide)
        shape = set()
        reach = math.ceil(length + width)
        for py in range(math.floor(y - reach), math.ceil(y + reach)):
            for px in range(math.floor(x - reach), math.ceil(x + reach)):
                t, u = place(px, py)
                if -0.06 <= t <= 1 and abs(u) <= 1:
                    shape.add((px, py))
        self.paint(shape, lambda px, py: style["colour"](*place(px, py), px, py), line or style["line"], 0.18)

    def spire(self, x, y, height, width, lean, colours, seed=0, line="271c26", rough=0.10, speck=0.2, cracks=0, power=0.8):
        """A tapering stone from (x, y); its tip is `lean` pixels to the side."""
        shape = {}
        for step in range(-math.ceil(width * 0.14), math.ceil(height) + 1):
            t = max(0.0, step / height)
            centre = x + lean * t ** 1.15
            half = width / 2 * (1 - t) ** power + 0.45
            half += width * rough * (noise(step * 0.28, 1, seed) - 0.5) * (1 - t)
            for px in range(math.floor(centre - half), math.ceil(centre + half) + 1):
                u = (px + 0.5 - centre) / half
                if abs(u) > 1 or (step < 0 and -step > width * 0.14 * math.sqrt(1 - u * u)):
                    continue
                shape[(px, round(y - step))] = (u, t)

        def colour(px, py):
            u, t = shape[(px, py)]
            level = 0.86 - 0.62 * abs(u + 0.4) - 0.1 * (1 - t)
            return tone(colours, level + 0.32 * (noise(px * 0.55, py * 0.3, seed) - 0.5) + speck * (rnd(px, py, seed) - 0.5), px, py, 0.3)
        self.paint(shape.keys(), colour, line)
        for i in range(cracks):
            t = 0.12 + 0.6 * rnd(i, 7, seed)
            cx, cy = round(x + lean * t ** 1.15 + (rnd(i, 8, seed) - 0.6) * width * 0.5 * (1 - t)), round(y - t * height)
            for k in range(2 + int(rnd(i, 9, seed) * 3)):
                if (cx + k, cy) in shape:
                    self.dot(cx + k, cy, colours[0])
        return set(shape)

    def slab(self, x, height, width, lean, colours, seed=0, line="302433", cracks=3):
        """A standing stone with a broken top, a lit front and a dark side; its top is `lean` pixels to the side."""
        corners = [(-0.5, 0.0), (-0.52, 0.5), (-0.4, 0.85), (-0.12, 1.0), (0.26, 0.92), (0.5, 0.62), (0.5, 0.0)]
        corners = [(u + 0.1 * (rnd(i, 1, seed) - 0.5), t + (0.1 * (rnd(i, 2, seed) - 0.5) if 0 < t < 1 else 0))
                   for i, (u, t) in enumerate(corners)]
        shape = polygon([(x + u * width + lean * t, -t * height + (0 if t else 1)) for u, t in corners])
        shape |= {p for p in ellipse(x, 0, width * 0.5, width * 0.13) if p[1] >= 0}

        def colour(px, y):
            t = max(0.0, -(y + 0.5) / height)
            u = (px + 0.5 - x - lean * t) / width
            grain = 0.36 * (noise(px * 0.4, y * 0.4, seed) - 0.5) + 0.14 * (rnd(px, y, seed) - 0.5)
            level = 0.34 if u > 0.2 + 0.05 * math.sin(y * 0.5 + seed) else 0.7 - 0.25 * (u + 0.2)
            if (px, y - 2) not in shape:
                level += 0.25
            return tone(colours, level + grain - 0.16 * (1 - t), px, y, 0.3)
        self.paint(shape, colour, line)
        for i in range(cracks):
            t = 0.25 + 0.5 * rnd(i, 7, seed)
            cx, cy = x + lean * t + (rnd(i, 8, seed) - 0.7) * width * 0.5, -t * height
            for k in range(3 + int(rnd(i, 9, seed) * 3)):
                if (round(cx), round(cy)) in shape:
                    self.dot(cx, cy, colours[0])
                cx, cy = cx + (rnd(i, k, seed) > 0.3), cy + (rnd(k, i, seed) > 0.45)
        return shape

    def mushroom(self, x, y, stem, thick, cap_w, cap_h, colours, lean=0.0, spots=3, seed=0, pale=None, line="403136"):
        """Stands at (x, y); `stem` is the height up to the cap."""
        pale = pale or STEM
        shape = {}
        for step in range(stem + 1):
            t = step / max(1, stem)
            centre = x + lean * t
            half = thick / 2 * (1.12 - 0.2 * t)
            for px in range(math.floor(centre - half), math.ceil(centre + half)):
                if abs(px + 0.5 - centre) <= half:
                    shape[(px, y - 1 - step)] = (px + 0.5 - centre) / half
        self.paint(shape.keys(), lambda px, py: tone(pale, 0.72 - 0.45 * shape[(px, py)] - (0.35 if py < y - stem + 1 else 0), px, py, 0.4), line)
        cx, cy, half = x + lean, y - stem, cap_w / 2
        cap = {}
        for py in range(round(cy - cap_h), round(cy) + 2):
            for px in range(math.floor(cx - half), math.ceil(cx + half)):
                u = (px + 0.5 - cx) / half
                if abs(u) > 1:
                    continue
                dome = cy - cap_h * math.sqrt(1 - u * u) ** 0.9
                brim = cy + 1.4 * math.sqrt(1 - u * u)
                if dome - 0.3 <= py + 0.5 <= brim:
                    cap[(px, py)] = (u, (py + 0.5 - dome) / max(1.0, brim - dome))

        def colour(px, py):
            u, v = cap[(px, py)]
            under = py + 0.5 > cy - max(1.0, cap_h * 0.24)
            if under:
                return colours[0] if px % 2 else colours[1]
            return tone(colours[1:], 0.95 - 0.5 * v - 0.32 * max(0, u + 0.15), px, py, 0.5)
        self.paint(cap.keys(), colour, line)
        for i in range(spots):
            sx = round(cx + (i + 0.5 - spots / 2) * cap_w / (spots + 0.6))
            sy = round(cy - cap_h * (0.45 + 0.28 * rnd(i, 3, seed)))
            if (sx, sy) in cap and (sx + 1, sy) in cap:
                self.dots([(sx, sy)] + ([(sx + 1, sy)] if cap_w > 13 else []), "f4f0e2")

    def blades(self, count, width, height, colours, seed=0, lean=0.0, thick=2.2, line="38332b"):
        """Grass from one foot, longest in the middle; behind first."""
        order = sorted(range(count), key=lambda i: rnd(i, 0, seed))
        for i in order:
            u = (i + 0.5) / count * 2 - 1
            tall = height * (1 - 0.45 * abs(u)) * (0.8 + 0.35 * rnd(i, 1, seed))
            foot = u * width * 0.28
            tip = u * width * 0.5 + lean * tall / height
            colour = colours[int(rnd(i, 2, seed) * (len(colours) - 1)):][:2]
            self.stroke(curve((foot, -1), (foot + (tip - foot) * 0.2, -tall * 0.6), (tip, -tall)), thick, 1.0, colour, line, seed)

    # ---- the finished picture ----

    def picture(self):
        """The image and how far its lower edge is below the foot. Its middle is x = 0."""
        layers = [{p: SHADOW for p in self.shadows}, self.lights, {p: (*c, 255) for p, c in self.pixels.items()}]
        every = [p for layer in layers for p in layer]
        half = max(max(-min(p[0] for p in every), max(p[0] for p in every) + 1), 1)
        top, low = min(p[1] for p in every), max(p[1] for p in every)
        image = Image.new("RGBA", (half * 2, low - top + 1))
        for layer in layers:
            one = Image.new("RGBA", image.size)
            for (x, y), c in layer.items():
                one.putpixel((x + half, y - top), c)
            image = Image.alpha_composite(image, one)
        return image, low + 1


# ---- colours that several biomes share ----

SNOW = ramp("7486b4 92a6cc b2c4e2 cedcf0 e6eef8 f8fcff ffffff")
STEM = ramp("70625c 928272 b4a48c d2c4aa e8dec8")
WOOD = ramp("42262e 5e3834 804e3a a26a42 c48c52 deae70 f2ce92")
IRON = ramp("35384c 4e506c 686c86 848aa0 a2a8ba c2c6d2")
STONE = ramp("302433 383650 4e506c 686c86 848aa0 a2a8ba c2c6d2 e2e4e6")


def facets(dark, light, line, light_left=False):
    """A crystal of two sides. dark, light: (edge or tip, main, near the ground)."""
    dark, light = ramp(dark), ramp(light)

    def colour(t, u, x, y):
        if light_left:
            u = -u
        near = t < 0.62 and (x + y) % 2 == 0 and noise(x * 0.4, y * 0.4, 4) > t * 1.1 or t < 0.12
        if u < 0.04:
            return dark[0] if u < -0.55 and t > 0.55 else dark[2] if near else dark[1]
        return light[0] if t > 0.8 else light[2] if near else light[1]
    return {"colour": colour, "line": line}


def glassy(shades, tip, line):
    """A crystal lit from the left with a bright ridge: shades from light to dark."""
    shades = ramp(shades)

    def colour(t, u, x, y):
        if t > 0.9:
            return rgb(tip)
        if u < -0.5:
            return shades[1]
        if u < 0.0:
            return shades[0]
        if u < 0.5:
            return shades[3] if (x + y) % 2 == 0 and noise(x * 0.5, y * 0.5, 2) > 0.5 else shades[2]
        return shades[3]
    return {"colour": colour, "line": line}
