#!/usr/bin/env python3
"""
Fork: Chaos Mode's little textures (packages/generator/data/static/chaos_art.bin,
in the ROM at CHAOS_ART_VROM): the soft shapes, the badges and the discs that
Custom_Chaos/art.c draws with, each loaded from the ROM only when it is drawn.

First pictures of 32x32 texels, 512 bytes each (I4: how much of the color): the
soft shapes and what things are made of, in the order of chaos_lib.h's
ART_GLOW..., the glyphs (GLYPH_SWIRL...), and the top left quarter of a disc 64
texels wide. Then the quarter of one 128 wide, 64x64 texels, 2048 bytes. Then
the badges in the order of ART_HEART..., 2688 bytes each: 48x48 texels of light
and cover (IA8), times the color, and the shine over it, 24x24 in rows of 32
(I4).

    python3 scripts/chaos-art.py [preview.png]
"""
import math
import os
import sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'packages', 'generator', 'data', 'static', 'chaos_art.bin')
SIZE = 32


def clamp(v):
    return min(1.0, max(0.0, v))


def noise(x, y):
    """A little noise, the same every time"""
    h = (x * 374761393 + y * 668265263) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return ((h >> 8) & 0xff) / 255.0


# The soft shapes, at (u, v) from -1 to 1, v down

def glow(u, v, x, y):
    return clamp(1 - math.hypot(u, v)) ** 2


def spark(u, v, x, y):
    """A bright middle and four thin rays"""
    a = clamp(1 - math.hypot(u, v) * 2.2)
    b = clamp(1 - abs(v) * 9) * clamp(1 - abs(u)) + clamp(1 - abs(u) * 9) * clamp(1 - abs(v))
    return clamp(a * a * 1.4 + b)


PUFFS = [(0.05, 0.1, 0.5), (-0.42, 0.16, 0.4), (0.42, 0.24, 0.4), (-0.2, -0.36, 0.42), (0.28, -0.3, 0.4), (0.0, 0.52, 0.4), (-0.56, -0.18, 0.3), (0.62, -0.1, 0.3), (0.05, -0.62, 0.3)]


def smoke(u, v, x, y):
    """A puff of a few round ones together, soft all around"""
    near = max(clamp(1 - ((u - a) ** 2 + (v - b) ** 2) / (r * r)) for a, b, r in PUFFS)
    round_ = clamp(1 - math.hypot(u, v))
    return clamp(round_ * (0.66 + 0.5 * near)) * 0.95


def note(u, v, x, y):
    """An eighth note: its head, stem and flag"""
    a = (u + 0.28) * 0.82 + (v - 0.45) * 0.35
    b = (v - 0.45) * 0.82 - (u + 0.28) * 0.35
    if a * a / 0.075 + b * b / 0.04 < 1:
        return 1
    if 0 < u < 0.15 and -0.8 < v < 0.45:
        return 1
    return 1 if 0 < u < 0.6 and max(-0.8, -0.8 + u * 0.9) < v < -0.45 + u * 0.9 else 0


def bubble(u, v, x, y):
    """A thin film seen from the side at its rim, a window's light along it above and what comes through below, a point of light"""
    d = math.hypot(u, v)
    if d > 0.98:
        return 0
    way = math.atan2(v, u)
    film = 0.08 + 0.42 * (d / 0.92) ** 5 if d < 0.92 else clamp((0.98 - d) / 0.06) * 0.5
    window = clamp(1 - abs(d - 0.7) * 8) * clamp(1.6 - abs(way + 2.3) * 2.6)
    under = clamp(1 - abs(d - 0.78) * 9) * clamp(1.2 - abs(way - 0.85) * 2.4) * 0.6
    point = clamp(1 - math.hypot(u - 0.36, v + 0.5) * 9)
    return clamp(film + window + under + point)


def flame(u, v, x, y):
    """A drop of fire, round at the bottom, pointed at the top, brightest low in the middle"""
    if v > 0.25:
        a = math.hypot(u, v - 0.25) / 0.7
    else:
        a = abs(u) / max(1e-6, 0.7 * (1 - (0.25 - v) / 1.25))
    return clamp(clamp(1 - a) * 1.6) * (0.55 + 0.45 * clamp(1 - math.hypot(u, v - 0.4) * 1.5))


def lens(u, v, x, y):
    """Clear in the middle, full toward the rim"""
    a = clamp((1 - math.hypot(u, v)) * 1.5)
    return 1 - a * a * (3 - 2 * a)


# Three that repeat without a seam, for the signs in the world (Custom_Chaos/signs.c)

SEEDS = [(0.12, 0.2), (0.47, 0.08), (0.8, 0.27), (0.3, 0.5), (0.66, 0.56), (0.05, 0.75), (0.45, 0.85), (0.86, 0.88)]


def cells(u, v, x, y):
    """Cells with bright veins between them: lava, cracked ice, light through water"""
    s, t = (u + 1) / 2, (v + 1) / 2
    near = sorted(math.hypot((s - a + 0.5) % 1 - 0.5, (t - b + 0.5) % 1 - 0.5) for a, b in SEEDS)
    return clamp(clamp(1 - (near[1] - near[0]) * 9) ** 1.5 + clamp(0.3 - near[0]) * 0.5)


def stream(u, v, x, y):
    """Uneven streaks from top to bottom: rising light, falling water"""
    a, b = (u + 1) * math.pi, (v + 1) * math.pi
    w = math.sin(3 * a + 0.8 * math.sin(b)) + math.sin(5 * a + 1.7 + 0.6 * math.sin(b + 2)) + 0.7 * math.sin(8 * a + 1.2 * math.sin(2 * b))
    return clamp(0.32 + w * 0.3 + 0.12 * math.sin(b + 2 * math.sin(a)))


# The badges, lit from the top left: the light (0 to 1), or None outside

def leaf(u, v, x, y):
    """A leaf, or drawn narrow a feather: bent, its veins paler, the stem below"""
    c = 0.16 * math.sin(v * 2.2)
    d = u - c
    if v > 0.7:
        return clamp(1.3 - abs(d) * 12) * 0.8 if v < 0.97 else 0
    t = clamp((v + 0.98) / 1.68)
    w = 0.6 * max(0, math.sin(math.pi * t ** 1.15)) ** 0.85
    body = clamp((w - abs(d)) * 9)
    vein = 0.5 + 0.5 * math.sin((v + abs(d) * 0.9) * 17)
    mid = clamp(1 - abs(d) * 11)
    return clamp(body * (0.8 + 0.2 * vein) * (1 - 0.45 * mid) + body * mid * 0.1)


def liquid(u, v, x, y):
    """Thick and wet: slow swirls, short glints of light along them"""
    a, b = (u + 1) * math.pi, (v + 1) * math.pi
    p = a + 0.9 * math.sin(b) + 0.4 * math.sin(2 * b + a + 1)
    q = b + 0.8 * math.sin(a + 1) + 0.5 * math.sin(2 * a - b)
    line = 0.5 + 0.5 * math.sin(q + 1.4 * math.sin(p))
    glint = clamp(0.25 + math.sin(2 * p + 0.8 * math.sin(q)))
    return clamp(0.34 + 0.2 * math.sin(p + 0.9 * math.sin(q)) + 0.12 * math.sin(2 * q) + 0.75 * line ** 7 * glint)


# What things are made of, light and dark at once: over a panel, faint, in black
# or white (Art_Flow). They repeat without a seam

def tile_noise(x, y, w, h, seed=0):
    """Smooth noise that repeats every w by h"""
    i, j = math.floor(x), math.floor(y)
    a, b = x - i, y - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    n = lambda p, q: noise(p % w + 31 * seed, q % h + 57 * seed)
    return (n(i, j) * (1 - a) + n(i + 1, j) * a) * (1 - b) + (n(i, j + 1) * (1 - a) + n(i + 1, j + 1) * a) * b


def wood(u, v, x, y):
    """Its grain runs across, around a knot"""
    p, q = (u + 1) * 4, (v + 1) * 4
    bend = tile_noise(p / 2, q / 2, 4, 4) * 1.5 + 0.5 * math.exp(-((u - 0.25) ** 2 * 9 + (v - 0.1) ** 2 * 30))
    line = 0.5 + 0.5 * math.sin((q + bend) * math.tau / 1.6)
    return clamp(0.12 + 0.6 * line ** 3 + 0.35 * tile_noise(p / 2, q * 4, 4, 32, 1) - 0.1)


def paper(u, v, x, y):
    """Old paper: stains, fibers"""
    p, q = (u + 1) * 16, (v + 1) * 16
    a = tile_noise(p / 8, q / 8, 4, 4, 2) * 0.6 + tile_noise(p / 4, q / 4, 8, 8, 3) * 0.3 + tile_noise(p, q, 32, 32, 4) * 0.35
    return clamp((a - 0.42) * 1.7)


def steel(u, v, x, y):
    """Brushed across"""
    p, q = (u + 1) * 16, (v + 1) * 16
    return clamp(0.15 + 0.75 * tile_noise(p / 8, q, 4, 32, 5) ** 2 + 0.2 * tile_noise(p / 2, q, 16, 32, 6) - 0.1)


def weave(u, v, x, y):
    """Cloth: threads over and under each other"""
    p, q = (u + 1) * 8, (v + 1) * 8
    over = (math.floor(p / 2) + math.floor(q / 2)) % 2
    a, b = (p / 2) % 1, (q / 2) % 1
    t = b if over else a
    return clamp(0.15 + 0.7 * abs(2 * t - 1) ** 2 + 0.2 * noise(int(p * 2), int(q * 2)))


def dots(u, v, x, y):
    """Print: dots in slanted rows"""
    p, q = (u + 1) * 4, (v + 1) * 4
    d = min(math.hypot((p % 2) - 1, (q % 2) - 1), math.hypot(((p + 1) % 2) - 1, ((q + 1) % 2) - 1))
    return clamp((0.52 - d) * 5)


# The glyphs: what kind of effect it is, at a glance (Art_Glyph). One color,
# 32x32 each; (u, v) from -1 to 1

def seg(u, v, ax, ay, bx, by):
    """How far from a line"""
    dx, dy = bx - ax, by - ay
    t = clamp(((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy))
    return math.hypot(u - ax - dx * t, v - ay - dy * t)


def oval(u, v, x, y, rx, ry):
    return math.hypot((u - x) / rx, (v - y) / ry) < 1


def g_swirl(u, v):
    """Chaos itself: three arms turning"""
    r, a = math.hypot(u, v), math.atan2(v, u)
    if r < 0.2:
        return 1
    return 1 if r < 0.95 and (a * 3 / math.tau + r * 1.15) % 1 < 0.52 - 0.18 * r else 0


def g_boot(u, v):
    if -0.45 < u < 0.15 and -0.85 < v < 0.35:
        return 0 if -0.62 < v < -0.48 else 1
    if -0.45 < u < 0.85 and 0.1 + max(0, u - 0.15) * 0.45 < v < 0.55:
        return 1
    return 1 if -0.5 < u < 0.9 and 0.66 < v < 0.86 else 0


def g_mask(u, v):
    if oval(u, v, -0.34, -0.12, 0.22, 0.2) or oval(u, v, 0.34, -0.12, 0.22, 0.2):
        return 0
    if abs(math.hypot(u, v - 0.12) - 0.42) < 0.07 and v > 0.3:
        return 0
    return 1 if (v < 0 and abs(u) < 0.82 and v > -0.72 - 0.12 * math.cos(u * 4)) or (v >= 0 and math.hypot(u / 0.82, v / 0.92) < 1) else 0


def g_eye(u, v):
    if abs(v) > 0.62 * math.cos(clamp(abs(u) / 0.96) * math.pi / 2) or abs(u) > 0.96:
        return 0
    r = math.hypot(u, v)
    return 0 if 0.2 < r < 0.36 else 1


def g_sword(u, v):
    a, b = (u + v) * 0.7071, (u - v) * 0.7071       # Along it (to the top right: b), across
    if -0.3 < b < 1.12 and abs(a) < 0.15 * min(1, (1.12 - b) * 3.2):
        return 1
    if -0.52 < b < -0.34 and abs(a) < 0.46:
        return 1
    return 1 if -1.05 < b < -0.52 and abs(a) < 0.1 or math.hypot(a, b + 1.02) < 0.17 else 0


def g_bomb(u, v):
    if oval(u, v, -0.36, 0.02, 0.13, 0.2):
        return 0
    if math.hypot(u + 0.1, v - 0.26) < 0.62:
        return 1
    if abs(u - 0.26) + abs(v + 0.36) < 0.3:
        return 1
    if seg(u, v, 0.3, -0.42, 0.5, -0.7) < 0.08:
        return 1
    return 1 if abs(u - 0.66) * 1.2 + abs(v + 0.76) * 1.2 < 0.26 else 0


def g_sun(u, v):
    r, a = math.hypot(u, v), math.atan2(v, u)
    if r < 0.42:
        return 1
    return 1 if 0.54 < r < 0.96 and abs((a * 8 / math.tau + 0.5) % 1 - 0.5) < 0.24 - 0.12 * (r - 0.54) / 0.42 else 0


def g_glass(u, v):
    if 0.76 < abs(v) < 0.95:
        return 1 if abs(u) < 0.66 else 0
    if abs(v) > 0.72:
        return 0
    w = 0.09 + 0.44 * (abs(v) / 0.72) ** 0.8
    if abs(u) > w:
        return 0
    return 0 if abs(u) < w - 0.12 and -0.7 < v < -0.3 else 1


def g_talk(u, v):
    if oval(u, v, 0, -0.14, 0.92, 0.66):
        return 0 if any(math.hypot(u - x, v + 0.14) < 0.13 for x in (-0.44, 0, 0.44)) else 1
    return 1 if v > 0.3 and u > -0.62 and v < 0.92 and u < -0.62 + (0.92 - v) * 1.0 else 0


def g_die(u, v):
    if max(abs(u), abs(v)) > 0.8 or math.hypot(max(0, abs(u) - 0.6), max(0, abs(v) - 0.6)) > 0.2:
        return 0
    return 0 if min(math.hypot(u - x, v - y) for x, y in ((0, 0), (0.43, 0.43), (-0.43, 0.43), (0.43, -0.43), (-0.43, -0.43))) < 0.155 else 1


def g_pad(u, v):
    if min(abs(u), abs(v)) < 0.29 and max(abs(u), abs(v)) < 0.9:
        return 0 if math.hypot(u, v) < 0.15 else 1
    return 0


def g_corner(u, v):
    """A box's top left corner: two lines that meet in a curl"""
    a, b = u + 1, v + 1
    if a > 0.18 and b > 0.18 and ((b < 0.42 and a < 1.9 - b) or (a < 0.42 and b < 1.9 - a)):
        return 1
    return 1 if 0.12 < math.hypot(a - 0.86, b - 0.86) < 0.34 else 0


def g_heart(u, v):
    x, y = u * 1.22, -v * 1.22 + 0.2
    return 0 if (x * x + y * y - 1) ** 3 - x * x * y ** 3 > 0 else 1


def g_skull(u, v):
    if math.hypot(abs(u) - 0.33, v - 0.02) < 0.21 or (0.2 < v < 0.44 and abs(u) < (v - 0.2) * 0.45):
        return 0
    if v > 0.6 and min(abs(u), abs(abs(u) - 0.24)) < 0.05:
        return 0
    return 1 if math.hypot(u, v + 0.14) < 0.8 or (abs(u) < 0.46 and 0.2 < v < 0.92) else 0


ARMS = [(math.sin(i * math.tau / 5), -math.cos(i * math.tau / 5)) for i in range(5)]


def g_star(u, v):
    b = max(u * x + v * y for x, y in ARMS)
    x, y = max(ARMS, key=lambda p: u * p[0] + v * p[1])
    return 1 if 0.2645 * (1 - b) - 0.636 * abs(x * v - y * u) > 0 else 0


def g_check(u, v):
    return 1 if min(seg(u, v, -0.72, 0.05, -0.22, 0.58), seg(u, v, -0.22, 0.58, 0.74, -0.56)) < 0.17 else 0


GLYPHS = [g_swirl, g_boot, g_mask, g_eye, g_sword, g_bomb, g_sun, g_glass, g_talk, g_die, g_pad, g_corner, g_heart, g_skull, g_star, g_check]


def glyph_tex(f):
    """Sixteen samples in each texel: at their size every one counts. (A texel free all around)"""
    at = lambda k, i: ((k + (i + 0.5) / 4) / SIZE * 2 - 1) * 1.07
    return [min(15, int(sum(f(at(x, i), at(y, j)) for i in range(4) for j in range(4)) / 16 * 15 + 0.5)) for y in range(SIZE) for x in range(SIZE)]


# The badges, drawn from shapes with a height: how far in from their edge, lit
# from the top left

def smooth(a, b, v):
    t = clamp((v - a) / (b - a))
    return t * t * (3 - 2 * t)


# How far inside a shape's edge a point is (< 0: outside)

def ball_(x, y, r, ry=None):
    ry = ry or r
    return lambda u, v: (1 - math.hypot((u - x) / r, (v - y) / ry)) * min(r, ry)


def box(x0, y0, x1, y1, r=0.0):
    def f(u, v):
        a, b = abs(u - (x0 + x1) / 2) - (x1 - x0) / 2 + r, abs(v - (y0 + y1) / 2) - (y1 - y0) / 2 + r
        return r - math.hypot(max(a, 0), max(b, 0)) - min(max(a, b), 0)
    return f


def poly(pts, r=0.0):
    """Any outline; r: its corners rounded, by as much bigger"""
    edges = [(pts[i], pts[(i + 1) % len(pts)]) for i in range(len(pts))]

    def f(u, v):
        d, inside = 9.0, False
        for (ax, ay), (bx, by) in edges:
            d = min(d, line(u, v, ax, ay, bx, by))
            if (ay > v) != (by > v) and u < (bx - ax) * (v - ay) / (by - ay) + ax:
                inside = not inside
        return (d if inside else -d) + r
    return f


def line(u, v, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = clamp(((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy))
    return math.hypot(u - ax - dx * t, v - ay - dy * t)


def stroke(pts, w):
    return lambda u, v: w - min(line(u, v, *a, *b) for a, b in zip(pts, pts[1:]))


def ring(x, y, r, w):
    return lambda u, v: w - abs(math.hypot(u - x, v - y) - r)


def both(*fs):
    return lambda u, v: max(f(u, v) for f in fs)


def but(f, *cut):
    return lambda u, v: min(f(u, v), *(-c(u, v) for c in cut))


def within(f, g):
    return lambda u, v: min(f(u, v), g(u, v))


def star_(x, y, r, inner, n=5, turn=0.0):
    return poly([(x + math.sin(i * math.pi / n + turn) * (r if i % 2 == 0 else inner), y - math.cos(i * math.pi / n + turn) * (r if i % 2 == 0 else inner)) for i in range(2 * n)])


LIGHT = (-0.42, -0.6, 0.68)
SHINE = (-0.24, -0.35, 0.906)


class Part:
    """A shape: how far its edge is rounded, how high, how light it is; a wet, hard or dull surface"""

    def __init__(self, f, edge=0.2, high=1.0, tone=0.8, gloss=0.0, sharp=30, line=0.0, sunk=False):
        self.f, self.edge, self.high, self.tone, self.gloss, self.sharp, self.line, self.sunk = f, edge, high, tone, gloss, sharp, line, sunk

    def height(self, u, v):
        t = clamp(self.f(u, v) / self.edge)
        h = math.sqrt(1 - (1 - t) ** 2) * self.edge * self.high
        return -h if self.sunk else h

    def light(self, u, v):
        """(its light, its shine), None outside"""
        d = self.f(u, v)
        if d < 0:
            return None
        if d < self.line:
            return 0.1, 0.0
        e = 0.014
        x = (self.height(u + e, v) - self.height(u - e, v)) / (2 * e)
        y = (self.height(u, v + e) - self.height(u, v - e)) / (2 * e)
        n = 1 / math.sqrt(x * x + y * y + 1)
        x, y = -x * n, -y * n
        lit = max(0.0, x * LIGHT[0] + y * LIGHT[1] + n * LIGHT[2]) / LIGHT[2]
        back = max(0.0, 0.5 * x + 0.8 * y) ** 2 * 0.5
        shine = max(0.0, x * SHINE[0] + y * SHINE[1] + n * SHINE[2]) ** self.sharp * self.gloss
        return clamp(self.tone * (0.3 + 0.7 * lit) + back * 0.35), clamp(shine)


def draw(parts, u, v):
    """What of them is on top here"""
    for p in reversed(parts):
        got = p.light(u, v)
        if got:
            return got
    return None


def heart_edge(u, v):
    lo, hi = 0.0, 1.0

    def out(a, b):
        x, y = a * 1.26, -b * 1.26 + 0.2
        return (x * x + y * y - 1) ** 3 - x * x * y ** 3 > 0
    if out(u, v):
        return -0.01
    for _ in range(8):
        m = (lo + hi) / 2
        if m == 0 or out(u / m, (v - 0.02) / m + 0.02):
            lo = m
        else:
            hi = m
    return 0.72 * (1 - hi) + 1e-6


STAR = star_(0, 0.08, 0.98, 0.42)


def star(u, v):
    """Five points, each arm two slanted faces, all in a thin edge"""
    d = STAR(u, v)
    if d < 0:
        return None
    if d < 0.045:
        return 0.16, 0.0
    a = math.atan2(u, -(v - 0.08)) % math.tau
    k = round(a / (math.tau / 5)) * (math.tau / 5)
    ax, ay = math.sin(k), -math.cos(k)
    side = 1 if ax * (v - 0.08) - ay * u > 0 else -1
    nx, ny = -ay * side * 0.62, ax * side * 0.62
    nx, ny = (-ay * side) * 0.5 + ax * 0.25, (ax * side) * 0.5 + ay * 0.25
    n = 1 / math.sqrt(nx * nx + ny * ny + 1)
    lit = (nx * LIGHT[0] + ny * LIGHT[1] + LIGHT[2]) * n / LIGHT[2]
    edge = clamp((0.1 - d) / 0.05) * 0.18 * (1 if lit > 0.9 else 0.4)
    glint = max(0.0, 1 - math.hypot((u + 0.2) * 1.0 + (v + 0.2) * 0.6, (v + 0.2) * 1.7 - (u + 0.2)) * 4.2)
    return clamp(0.2 + 0.66 * max(0.0, lit) ** 1.6 + edge), clamp(glint ** 1.5 * 0.9 + (0.28 if lit > 1.1 else 0) * clamp(d * 4))


def rupee(u, v):
    """A tall gem, six slanted faces around a flat one, light going through it"""
    f = poly([(0, -0.98), (0.56, -0.52), (0.56, 0.52), (0, 0.98), (-0.56, 0.52), (-0.56, -0.52)])
    d = f(u, v)
    if d < 0:
        return None
    if d < 0.045:
        return 0.14, 0.0
    x, y = abs(u), abs(v)
    if x < 0.29 and y < 0.62 - x * 0.55:
        rim = min(0.29 - x, 0.62 - x * 0.55 - y)
        s = clamp(1 - abs((u + v * 0.45) + 0.12) * 9) * 0.6 + clamp(1 - abs((u + v * 0.45) - 0.06) * 16) * 0.35
        return clamp(0.74 - v * 0.2 + (0.22 if rim < 0.035 else 0)), s
    if x > 0.29 and y < 0.62 - 0.29 * 0.55 + (x - 0.29) * 0.4:
        return (0.92, 0.12) if u < 0 else (0.4, 0.0)
    if v < 0:
        return (1.0, 0.35) if u < 0 else (0.72, 0.05)
    return (0.52, 0.0) if u < 0 else (0.26, 0.0)


SKULL = [
    Part(both(box(-0.42, 0.2, 0.42, 0.9, 0.16), ball_(0, -0.16, 0.82, 0.76)), 0.42, 0.8, 0.98, 0.25, 14, 0.045),
    Part(ball_(-0.33, 0.02, 0.23, 0.25), 0.1, 1, 0.12, sunk=True),
    Part(ball_(0.33, 0.02, 0.23, 0.25), 0.1, 1, 0.12, sunk=True),
    Part(poly([(0, 0.2), (0.12, 0.4), (-0.12, 0.4)], 0.02), 0.06, 1, 0.14),
    Part(box(-0.3, 0.58, -0.26, 0.86, 0.02), 0.03, 0.3, 0.3),
    Part(box(-0.1, 0.56, -0.06, 0.87, 0.02), 0.03, 0.3, 0.3),
    Part(box(0.08, 0.56, 0.12, 0.87, 0.02), 0.03, 0.3, 0.3),
    Part(box(0.26, 0.58, 0.3, 0.86, 0.02), 0.03, 0.3, 0.3),
]

BADGES = {
    'heart': [Part(heart_edge, 0.42, 1.0, 0.86, 0.95, 26, 0.03)],
    'rupee': rupee,
    'star': star,
    'skull': SKULL,
    'ball': [Part(ball_(0, 0, 0.97), 0.97, 1.0, 0.86, 1.0, 40)],
    'coin': [Part(ball_(0, 0, 0.97), 0.1, 1.0, 0.82, 0.5, 16, 0.035), Part(ball_(0, 0, 0.76), 0.06, 1.0, 0.7, 0.25, 12, 0, True)],
    'button': [Part(ball_(0, 0.02, 0.97), 0.1, 0.8, 0.34, 0.2, 10), Part(ball_(0, -0.02, 0.84), 0.5, 0.6, 0.86, 0.75, 22, 0.03)],
    'bomb': [
        Part(stroke([(0.3, -0.42), (0.42, -0.66), (0.62, -0.74)], 0.07), 0.07, 1, 1.0),
        Part(poly([(0.06, -0.42), (0.3, -0.62), (0.48, -0.4), (0.26, -0.2)], 0.02), 0.08, 1, 0.8, 0.5, 14, 0.02),
        Part(ball_(-0.1, 0.24, 0.7), 0.7, 1, 0.6, 1.0, 34, 0.03)],
    'bolt': [Part(poly([(0.22, -0.96), (-0.56, 0.14), (-0.06, 0.14), (-0.26, 0.96), (0.56, -0.2), (0.06, -0.2)], 0.02), 0.14, 0.9, 0.86, 0.5, 14, 0.045)],
    'lock': [
        Part(within(ring(0, -0.3, 0.4, 0.13), box(-1, -1, 1, 0.1)), 0.13, 1, 0.62, 0.7, 14, 0.03),
        Part(box(-0.66, -0.1, 0.66, 0.9, 0.12), 0.14, 0.8, 0.84, 0.35, 16, 0.04),
        Part(both(ball_(0, 0.3, 0.14), poly([(-0.05, 0.3), (0.05, 0.3), (0.1, 0.62), (-0.1, 0.62)])), 0.05, 1, 0.14, sunk=True)],
    'crown': [
        Part(poly([(-0.9, -0.5), (-0.45, 0.02), (0, -0.78), (0.45, 0.02), (0.9, -0.5), (0.72, 0.66), (-0.72, 0.66)], 0.02), 0.16, 0.9, 0.84, 0.6, 14, 0.04),
        Part(ball_(-0.88, -0.56, 0.12), 0.12, 1, 0.95, 1, 14, 0.02), Part(ball_(0, -0.8, 0.14), 0.14, 1, 0.95, 1, 14, 0.02), Part(ball_(0.88, -0.56, 0.12), 0.12, 1, 0.95, 1, 14, 0.02),
        Part(box(-0.74, 0.44, 0.74, 0.72, 0.06), 0.08, 1, 0.66, 0.4, 14, 0.03),
        Part(ball_(0, 0.2, 0.13, 0.17), 0.13, 1, 0.55, 1, 20, 0.03)],
    'bell': [
        Part(ball_(0, 0.72, 0.18), 0.18, 1, 0.6, 0.8, 16, 0.03),
        Part(ring(0, -0.84, 0.1, 0.06), 0.06, 1, 0.7),
        Part(poly([(-0.16, -0.72), (0.16, -0.72), (0.4, -0.5), (0.5, 0.1), (0.62, 0.36), (0.82, 0.6), (-0.82, 0.6), (-0.62, 0.36), (-0.5, 0.1), (-0.4, -0.5)], 0.04), 0.36, 0.9, 0.86, 0.9, 18, 0.04),
        Part(box(-0.86, 0.5, 0.86, 0.68, 0.08), 0.09, 1, 0.78, 0.5, 14, 0.02)],
    'meat': [
        Part(stroke([(0.34, 0.34), (0.74, 0.74)], 0.11), 0.11, 1, 1.0, 0.2, 10, 0.03),
        Part(both(ball_(0.7, 0.86, 0.13), ball_(0.86, 0.7, 0.13)), 0.13, 1, 1.0, 0.2, 10, 0.03),
        Part(poly([(-0.52, -0.84), (0.06, -0.86), (0.42, -0.42), (0.5, 0.14), (0.42, 0.46), (0.14, 0.5), (-0.42, 0.42), (-0.86, 0.06), (-0.84, -0.52)], 0.06), 0.5, 0.9, 0.7, 0.7, 20, 0.04)],
    'clock': [
        Part(ball_(0, 0, 0.97), 0.12, 1, 0.6, 0.6, 14, 0.03), Part(ball_(0, 0, 0.8), 0.05, 0.6, 1.0, 0, 10, 0, True)]
        + [Part(stroke([(math.sin(i * math.tau / 12) * 0.62, -math.cos(i * math.tau / 12) * 0.62), (math.sin(i * math.tau / 12) * 0.71, -math.cos(i * math.tau / 12) * 0.71)], 0.045 if i % 3 == 0 else 0.025), 0.03, 0.2, 0.25) for i in range(12)],
}


def samples(x, y):
    """Four in each texel: smooth edges"""
    for s in range(4):
        yield ((x + 0.25 + 0.5 * (s & 1)) / SIZE) * 2 - 1, ((y + 0.25 + 0.5 * (s >> 1)) / SIZE) * 2 - 1


def soft_tex(f):
    return [min(15, int(sum(f(u, v, x, y) for u, v in samples(x, y)) / 4 * 15 + 0.5)) for y in range(SIZE) for x in range(SIZE)]


def badge_tex(what, size=48, shine=24, per=4):
    """Its light and cover, and the shine over it"""
    f = what if callable(what) else (lambda u, v: draw(what, u, v))
    base, over = bytearray(), []
    for n in (size, shine):
        for y in range(n):
            for x in range(n if n == size else 32):
                got = [f((x + (i + 0.5) / per) / n * 2 - 1, (y + (j + 0.5) / per) / n * 2 - 1) for i in range(per) for j in range(per)]
                on = [g for g in got if g]
                if n == size:
                    base.append((min(15, int(sum(g[0] for g in on) / len(on) * 15 + 0.5)) << 4 | int(len(on) / len(got) * 15 + 0.5)) if on else 0)
                else:
                    over.append(min(15, int(sum(g[1] for g in on) / len(got) * 15 + 0.5)))
    return bytes(base) + pack(over)


def disc_tex(size):
    """The top left quarter, its middle at the bottom right corner"""
    return [int(clamp(size - math.hypot(x + 0.5 - size, y + 0.5 - size)) * 15 + 0.5) for y in range(size) for x in range(size)]


def pack(nibbles):
    return bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))


SOFT = [glow, spark, smoke, note, bubble, flame, lens, cells, stream, liquid, leaf, wood, paper, steel, weave, dots]

small = [soft_tex(f) for f in SOFT] + [glyph_tex(f) for f in GLYPHS] + [disc_tex(32)]
badges = [badge_tex(what) for what in BADGES.values()]
with open(OUT, 'wb') as out:
    for p in small + [disc_tex(64)]:
        out.write(pack(p))
    for b in badges:
        out.write(b)
print(os.path.normpath(OUT), os.path.getsize(OUT), 'bytes')

if len(sys.argv) > 1:
    from PIL import Image, ImageChops
    sheet = Image.new('RGB', (12 * 100, 5 * 100), (52, 84, 60))
    for i, p in enumerate(small):
        im = Image.new('L', (SIZE, SIZE))
        im.putdata([v * 17 for v in p])
        sheet.paste(im.resize((96, 96), Image.BILINEAR), (i % 12 * 100, i // 12 * 100))
    colors = [(255, 50, 70), (60, 235, 100), (255, 212, 50), (244, 240, 224), (230, 40, 40), (255, 205, 60), (70, 110, 255), (70, 84, 170), (255, 226, 60), (230, 180, 60), (255, 205, 60), (250, 196, 60), (214, 120, 60), (255, 250, 235)]
    for i, b in enumerate(badges):
        light, cover, over = Image.new('L', (48, 48)), Image.new('L', (48, 48)), Image.new('L', (32, 24))
        light.putdata([(v >> 4) * 17 for v in b[:2304]])
        cover.putdata([(v & 15) * 17 for v in b[:2304]])
        over.putdata([v * 17 for c in b[2304:] for v in (c >> 4, c & 15)])
        light, cover, over = (im.resize((96, 96), Image.BILINEAR) for im in (light, cover, over.crop((0, 0, 24, 24))))
        r = Image.merge('RGB', [Image.eval(light, lambda v, k=k: v * k // 255) for k in colors[i]])
        r = Image.merge('RGB', [ImageChops.add(c, over) for c in r.split()])
        sheet.paste(r, ((i + len(small)) % 12 * 100, (i + len(small)) // 12 * 100), cover)
    sheet.save(sys.argv[1])
