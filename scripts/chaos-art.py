#!/usr/bin/env python3
"""
Fork: Chaos Mode's little textures (packages/generator/data/static/chaos_art.bin,
in the ROM at CHAOS_ART_VROM): the soft shapes, the badges and the discs that
Custom_Chaos/art.c draws with, each loaded from the ROM only when it is drawn.

First ART_FILES pictures of 32x32 texels, 512 bytes each: the soft shapes in
the order of chaos_lib.h's ART_GLOW... (I4: how much of the color), the glyphs,
four to a picture (GLYPH_SWIRL...), the badges
in the order of ART_HEART... (IA4: 3 bits of light, 1 of cover), then the top
left quarter of a disc 64 texels wide (I4). Then the quarter of one 128 wide,
64x64 texels, 2048 bytes.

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


def heart(u, v):
    x = u * 1.22
    y = -v * 1.22 + 0.22
    a = x * x + y * y - 1
    if a ** 3 - x * x * y ** 3 > 0:
        return None
    return clamp(0.72 - (u + v) * 0.18 + clamp(1 - math.hypot(u + 0.42, v + 0.36) * 4) * 0.6)


def rupee(u, v):
    """A tall gem: a flat face in the middle, slanted faces around it"""
    x = abs(u)
    edge = abs(v) + x * 0.8
    if x > 0.58 or edge > 1:
        return None
    if x < 0.27 and edge < 0.6:
        return clamp(0.82 - v * 0.1 + clamp(1 - math.hypot(u + 0.1, v + 0.3) * 7))
    if x >= 0.27 and abs(v) < 0.584 + (x - 0.27) * 0.8 and edge >= 0.5:
        return 0.78 if u < 0 else 0.42
    if v < 0:
        return 1.0 if u < 0 else 0.7
    return 0.55 if u < 0 else 0.3


ARMS = [(math.sin(i * math.tau / 5), -math.cos(i * math.tau / 5)) for i in range(5)]


def star(u, v):
    """Five points; each half of an arm a face of its own"""
    b, (ax, ay) = max((u * x + v * y, (x, y)) for x, y in ARMS)
    y = ax * v - ay * u
    if 0.2645 * (1 - b) - 0.636 * abs(y) < 0:
        return None
    return clamp(0.68 + 0.32 * (1 if y > 0 else -1) * (ay - ax) * 0.707)


def skull(u, v):
    """Its head and jaw, dark eyes and nose, gaps between the teeth"""
    if math.hypot(u, v + 0.15) > 0.78 and not (abs(u) < 0.42 and 0.2 < v < 0.88):
        return None
    if v > 0.58 and abs(abs(u) - 0.14) < 0.035:
        return None
    if math.hypot(abs(u) - 0.3, v - 0.02) < 0.2:
        return 0.0
    if 0.2 < v < 0.42 and abs(u) < (v - 0.2) * 0.45:
        return 0.0
    return clamp(0.95 - (u + v + 0.3) * 0.16)


def liquid(u, v, x, y):
    """Thick and wet: slow swirls, short glints of light along them"""
    a, b = (u + 1) * math.pi, (v + 1) * math.pi
    p = a + 0.9 * math.sin(b) + 0.4 * math.sin(2 * b + a + 1)
    q = b + 0.8 * math.sin(a + 1) + 0.5 * math.sin(2 * a - b)
    line = 0.5 + 0.5 * math.sin(q + 1.4 * math.sin(p))
    glint = clamp(0.25 + math.sin(2 * p + 0.8 * math.sin(q)))
    return clamp(0.34 + 0.2 * math.sin(p + 0.9 * math.sin(q)) + 0.12 * math.sin(2 * q) + 0.75 * line ** 7 * glint)


# The glyphs: what kind of effect it is, at a glance (Art_Glyph). One color,
# 16x16 each, four to a picture; (u, v) from -1 to 1 in its own quarter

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


def g_star(u, v):
    b = max(u * x + v * y for x, y in ARMS)
    x, y = max(ARMS, key=lambda p: u * p[0] + v * p[1])
    return 1 if 0.2645 * (1 - b) - 0.636 * abs(x * v - y * u) > 0 else 0


def g_check(u, v):
    return 1 if min(seg(u, v, -0.72, 0.05, -0.22, 0.58), seg(u, v, -0.22, 0.58, 0.74, -0.56)) < 0.17 else 0


GLYPHS = [g_swirl, g_boot, g_mask, g_eye, g_sword, g_bomb, g_sun, g_glass, g_talk, g_die, g_pad, g_corner, g_heart, g_skull, g_star, g_check]


def glyph_tex(four):
    """Four in a square, sixteen samples in each texel: at their size every one counts"""
    out = []
    for y in range(SIZE):
        for x in range(SIZE):
            f = four[(y >> 4) * 2 + (x >> 4)]
            s = sum(f(((x & 15) + (i + 0.5) / 4) / 8 - 1, ((y & 15) + (j + 0.5) / 4) / 8 - 1) for i in range(4) for j in range(4)) / 16
            out.append(min(15, int(s * 15 + 0.5)))
    return out


def samples(x, y):
    """Four in each texel: smooth edges"""
    for s in range(4):
        yield ((x + 0.25 + 0.5 * (s & 1)) / SIZE) * 2 - 1, ((y + 0.25 + 0.5 * (s >> 1)) / SIZE) * 2 - 1


def soft_tex(f):
    return [min(15, int(sum(f(u, v, x, y) for u, v in samples(x, y)) / 4 * 15 + 0.5)) for y in range(SIZE) for x in range(SIZE)]


def badge_tex(f):
    out = []
    for y in range(SIZE):
        for x in range(SIZE):
            lit = [l for l in (f(u, v) for u, v in samples(x, y)) if l is not None]
            out.append((int(sum(lit) / len(lit) * 7 + 0.5) << 1) | 1 if len(lit) >= 2 else 0)
    return out


def disc_tex(size):
    """The top left quarter, its middle at the bottom right corner"""
    return [int(clamp(size - math.hypot(x + 0.5 - size, y + 0.5 - size)) * 15 + 0.5) for y in range(size) for x in range(size)]


def pack(nibbles):
    return bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))


SOFT = [glow, spark, smoke, note, bubble, flame, lens, cells, stream, liquid, leaf]
BADGES = [heart, rupee, star, skull]

pictures = [soft_tex(f) for f in SOFT] + [glyph_tex(GLYPHS[i:i + 4]) for i in range(0, 16, 4)] + [badge_tex(f) for f in BADGES] + [disc_tex(32), disc_tex(64)]
with open(OUT, 'wb') as out:
    for p in pictures:
        out.write(pack(p))
print(os.path.normpath(OUT), os.path.getsize(OUT), 'bytes')

if len(sys.argv) > 1:
    from PIL import Image
    sheet = Image.new('L', (len(pictures) * 68, 64), 60)
    for i, p in enumerate(pictures):
        n = int(math.sqrt(len(p)))
        im = Image.new('L', (n, n))
        im.putdata([v * 17 for v in p])
        sheet.paste(im.resize((64, 64), Image.NEAREST), (i * 68, 0))
    sheet.save(sys.argv[1])
