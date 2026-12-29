#!/usr/bin/env python3
"""
Fork: Chaos Mode's own models (packages/generator/data/static/chaos_models.bin,
in the ROM at CHAOS_MODELS_VROM): what an effect puts in the world when
the 3D kit's plain shapes (chaos_3d.h) are not enough. Each is one mesh,
sculpted here with chaos_mesh.py: smooth, with textures (wood, feathers,
cardboard...) and polished metal. K3_Model draws one by its number (K3M_BOMB...,
in Custom_Chaos/chaos_models.h, written here too): it is read from the ROM
when it is first drawn, and its memory given back once it no longer is.

The file goes into the ROM as it is. For each model a row of 32 bytes: where
it is in the file, how much memory it takes, its middle and size, a color
(what is drawn in its place with no memory left; 0 or 1: the one K3_Model is
given, 1 when that is polished), how long it takes to read, and its textures.
Then the textures, 512 bytes each or 2,048 the big ones, which the models share, and how likely each
answer is at first (chaos_pack.py). Then the models: not the vertices and
display list that the game draws, but what Reader_Model
(Custom_Chaos_Reader/model.c) makes them of, in a seventh of the room.

    python3 scripts/chaos-models.py [preview.png [name...]]

With a file name: a picture of the models too (all, or those named).
Notes: docs/custom/chaos-art.md.
"""
import math
import os
import struct
import sys
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chaos_mesh import *
from chaos_pack import CONTEXTS, likely, prepare, questions, write

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'packages', 'generator')
OUT = os.path.join(ROOT, 'data', 'static', 'chaos_models.bin')
HEADER = os.path.join(ROOT, 'src', 'common', 'ovl', 'actors', 'Custom_Chaos', 'chaos_models.h')
sin, cos, pi, tau = math.sin, math.cos, math.pi, math.tau


# ---------------------------------------------------------------------------
# Textures: 64x64 (32x32 without @big), how much of the color (0 to 1) at (u, v);
# they repeat
# ---------------------------------------------------------------------------

def big(f):
    """One of 64x64: four times the room of a small one, and as fine as there is"""
    f.size = 64
    return f


def shine(u, v):
    """What paint, plastic and glass reflect: a window up left, its bars, the sky fading down from the top, light from all around at the rim"""
    x, y = u * 2 - 1, v * 2 - 1
    r = math.hypot(x, y)
    # (Leaning, its corners round)
    a, b = (x + 0.36) * 0.94 + (y + 0.44) * 0.34, (y + 0.44) * 0.94 - (x + 0.36) * 0.34
    pane = clamp((1 - ((abs(a) / 0.225) ** 4 + (abs(b) / 0.155) ** 4) ** 0.25) * 6)
    around = clamp(1 - math.hypot(a / 0.62, b / 0.5)) ** 2 * 0.4
    # (What looks straight up is all sky: only a little of it, or every floor would be white)
    sky = 0.05 + 0.09 * clamp(-y)
    rim = clamp((r - 0.55) / 0.45) ** 2.2 * 0.62 * clamp(0.75 + y * 0.8)
    low = clamp(1 - math.hypot((x - 0.42) / 0.34, (y - 0.55) / 0.2)) * 0.2
    return clamp(max(pane, around + sky + rim + low))


def metal(u, v):
    """What metal reflects: a bright sky down to the horizon, dark ground right under it, lighter again below, a lamp up left"""
    x, y = u * 2 - 1, v * 2 - 1
    r = math.hypot(x, y)
    h = y - 0.10 - 0.06 * sin(2.6 * x + 0.6)
    if h < 0:
        c = 0.20 + 0.52 * clamp(1 + h * 1.15) ** 2.4
    else:
        c = 0.06 + 0.46 * clamp(h * 1.3) ** 1.4
    edge = clamp(0.5 - h * 14)
    c = c if abs(h) > 0.04 else mix(0.03, 0.68, edge)
    lamp = clamp(1.5 - math.hypot((x + 0.36) / 0.26, (y + 0.44) / 0.17) * 1.25)
    rim = clamp((r - 0.8) / 0.2) * 0.22 * clamp(0.6 + y)
    return clamp(max(c + rim, lamp))


def cells(u, v, n, seed=0):
    """Pebbles, n by n of them, no two alike, that repeat: how far (u, v) is from the middle of the nearest and of the next one, and which it is"""
    x, y = u * n, v * n
    near, next_, who = 9.0, 9.0, 0
    for j in range(math.floor(y) - 1, math.floor(y) + 2):
        for i in range(math.floor(x) - 1, math.floor(x) + 2):
            a, b = i % n, j % n
            d = math.hypot(i + 0.15 + 0.7 * noise(a, b, seed) - x, j + 0.15 + 0.7 * noise(a, b, seed + 1) - y)
            if d < near:
                near, next_, who = d, near, noise(a, b, seed + 2)
            elif d < next_:
                next_ = d
    return near, next_, who


@big
def feather(u, v):
    """Rows of small feathers over each other, or scales: each round at its end, a light rim there, in the shade of the one above, a quill and barbs"""
    for k in range(math.floor(v * 4) - 1, math.floor(v * 4) + 2):
        x = (u * 4 + 0.5 * (k & 1)) % 1 - 0.5
        y = v * 4 - k
        edge = 1.26 - 1.35 * x * x - 1.2 * x ** 4
        if 0 <= y <= edge:
            # (The last row that covers this place is the one on top: from the row above)
            t = y / edge
            one = noise(math.floor(u * 4 + 0.5 * (k & 1)) % 4, k % 4, 14)
            quill = clamp(1 - abs(x) * 26) * (0.24 if t < 0.86 else 0)
            barbs = 0.07 * sin(tau * (6 * y - 9 * abs(x))) * clamp(t * 1.4)
            rim = 0.22 * clamp(1 - abs(t - 0.93) * 16)
            return clamp(0.30 + 0.08 * one + 0.48 * smooth(t * 1.2) + barbs + rim - quill - 0.4 * clamp((t - 0.965) * 30))
    return 0.4


@big
def quill(u, v):
    """One feather, its root at v 0: a shaft down the middle, barbs slanting out from it, a split or two, light at its tip"""
    x = abs(u * 2 - 1)
    shaft = clamp(1 - abs(u * 2 - 1) * 14 / (1.3 - v)) * 0.36
    barbs = 0.10 * sin(tau * (13 * v - 5 * x)) + 0.05 * sin(tau * (29 * v - 11 * x + 0.3))
    split = 0.34 * max(clamp(1 - abs(v - 0.62 - 0.30 * x) * 44) * clamp((x - 0.35) * 4) * (u > 0.5), clamp(1 - abs(v - 0.40 - 0.30 * x) * 44) * clamp((x - 0.45) * 4) * (u < 0.5))
    under = 0.42 * clamp(1 - v * 3.4)
    return clamp(0.66 + barbs + 0.24 * smooth(v * 1.2 - 0.1) - 0.10 * x + shaft * 0.7 - 0.22 * clamp(1 - abs(abs(u * 2 - 1) - 0.13) * 14) - split - under)


def dimples(u, v):
    """A golf ball's: round hollows side by side, dark on their upper side, light on the lower"""
    x, y = u * 4, v * 4
    best = 9.0
    for k in (0, 1):
        a, b = (x + 0.5 * k) % 1 - 0.5, (y + 0.5 * k) % 1 - 0.5
        if math.hypot(a, b) < math.hypot(best, 0):
            best, at = math.hypot(a, b), b
    return clamp(0.86 + (at * 1.5 if best < 0.33 else 0.0) - 0.16 * clamp(1 - abs(best - 0.33) * 14))


@big
def fur(u, v):
    """Coat: tufts that end in points, row over row along v, strands in each, light at their tips"""
    best = 0.24
    # (The tips of a row lie over the roots of the next)
    for k in range(math.floor(v * 5) + 1, math.floor(v * 5) - 3, -1):
        for j in (0, 1):
            x = u * 7 + 0.5 * (k & 1) + 0.33 * j + 0.22 * sin(tau * (v + 0.2 * k))
            i = math.floor(x)
            who = noise(i % 7, (k % 5) * 2 + j, 21)
            y = (v * 5 - k - 0.35 * who - 0.15 * j) / (1.7 + 0.5 * who)
            if not 0 <= y < 1:
                continue
            a = x - i - 0.5 - 0.16 * (who - 0.5) * y
            wide = 0.62 * (1 - y ** 1.8)
            if abs(a) < wide:
                strand = 0.10 * sin(tau * (a * 5 + who)) * (0.4 + y)
                shade = clamp((wide - abs(a)) * 7)
                best = (0.36 + 0.48 * smooth(y * 1.15) + strand + 0.14 * (who - 0.5)) * (0.66 + 0.34 * shade)
    return clamp(best + 0.14 * (soft_noise(u, v, 4, 23) - 0.4))


@big
def stone(u, v):
    """Rough rock: broken faces, each at its own slant, lit along their upper edges, cracks and pits"""
    x, y = u + 0.03 * sin(tau * 2 * v) + 0.012 * sin(tau * 7 * v + 1), v + 0.03 * sin(tau * u + 2) + 0.012 * sin(tau * 6 * u)
    a, b, who = cells(x, y, 3, 31)
    c, d, one = cells(x + 0.1, y, 7, 36)
    crack = clamp(1 - (b - a) * 12) * smooth((soft_noise(u, v, 4, 32) - 0.35) * 3)
    chip = clamp(1 - (d - c) * 7) * 0.5 * clamp((one - 0.45) * 5)
    # Lit from above: lighter where it rises to the top
    high = lambda y: 0.6 * soft_noise(x, y, 6, 37) + 0.4 * soft_noise(x, y, 14, 38)
    rise = high(y + 0.03) - high(y)
    grit = 0.16 * (soft_noise(u, v, 32, 34) - 0.5) + 0.12 * (noise(int(u * 64), int(v * 64), 39) - 0.5)
    pit = 0.3 * clamp((soft_noise(u, v, 16, 35) - 0.80) * 8)
    return clamp(0.60 + 0.24 * (who - 0.5) + 0.20 * (one - 0.5) + 0.9 * rise + grit - 0.42 * crack - 0.24 * chip - pit)


@big
def leaves(u, v):
    """A bush's: leaf over leaf, every way, dark in between"""
    n = 5
    top, out = -1.0, 0.12
    for j in range(math.floor(v * n) - 1, math.floor(v * n) + 3):
        for i in range(math.floor(u * n) - 1, math.floor(u * n) + 2):
            a, b = i % n, j % n
            up = noise(a, b, 43)
            if up <= top:
                continue
            turn = 0.5 * pi + 1.6 * (noise(a, b, 42) - 0.5)
            x, y = u * n - i - 0.2 - 0.6 * noise(a, b, 40), v * n - j - 0.2 - 0.6 * noise(a, b, 41)
            along, across = x * cos(turn) + y * sin(turn), -x * sin(turn) + y * cos(turn)
            t = (along + 0.95) / 1.9
            if not 0 < t < 1:
                continue
            wide = 0.5 * sin(pi * t ** 0.8)
            if abs(across) < wide:
                vein = clamp(1 - abs(across) * 14) * 0.25
                top, out = up, clamp(0.4 + 0.4 * up + 0.3 * t - vein - 0.3 * clamp(abs(across) / wide * 4 - 3))
    return out


@big
def clay(u, v):
    """Turned on a wheel: lines around that the light catches, a drip or two of glaze, specks"""
    w = v + 0.006 * sin(tau * u) + 0.004 * sin(tau * 3 * u + 1)
    lines = 0.08 * sin(tau * 11 * w) + 0.07 * max(0.0, sin(tau * 5 * w + 1)) ** 6 + 0.05 * sin(tau * 26 * w)
    speck = 0.3 * clamp((soft_noise(u, v, 32, 51) - 0.86) * 9)
    cloud = 0.3 * (soft_noise(u, v, 4, 52) - 0.5) + 0.12 * (soft_noise(u, v, 16, 53) - 0.5)
    return clamp(0.78 + lines + cloud - speck)


@big
def leather(u, v):
    """Grains, round and lit from above, worn smooth here and there, creases"""
    a, b, who = cells(u, v, 10, 61)
    a2, b2, _ = cells(u, v + 0.02, 10, 61)
    round_, lip = smooth((b - a) * 2.2), smooth((b2 - a2) * 2.2)
    wear = smooth((soft_noise(u, v, 4, 62) - 0.35) * 2.2)
    crease = clamp(1 - abs(v - 0.5 - 0.12 * sin(tau * u) - 0.05 * sin(tau * 3 * u)) * 26) * 0.3 + clamp(1 - abs(v - 0.2 - 0.07 * sin(tau * u + 2)) * 34) * 0.16
    return clamp(0.42 + 0.34 * round_ * (0.8 + 0.2 * who) + 0.16 * (round_ - lip) + 0.24 * wear - crease)


@big
def ripples(u, v):
    """Water: light gathered in lines that cross, a finer net under them"""
    x, y = u + 0.03 * sin(tau * 2 * v), v + 0.03 * sin(tau * 2 * u + 1)
    a, b, _ = cells(x, y, 4, 71)
    c, d, _ = cells(y + 0.3, x + 0.1, 7, 73)
    far = soft_noise(u, v, 4, 72)
    return clamp(0.16 + 0.95 * clamp(1 - (b - a) * (2.4 + 2 * far)) ** 2.4 + 0.3 * clamp(1 - (d - c) * 2.6) ** 2 + 0.26 * far)


@big
def panes(u, v):
    """An insect's wing: clear panes between dark veins that fan out along v, a sheen in each, a dark edge at its end"""
    x = u * 5
    wide = 0.045 + 0.06 * v
    line = clamp(1.6 - abs(x - round(x)) / wide)
    k = math.floor(x)
    for at in (0.26 + 0.1 * noise(k % 5, 0, 81), 0.50 + 0.1 * noise(k % 5, 1, 81), 0.76 + 0.06 * noise(k % 5, 2, 81)):
        line = max(line, clamp(1.4 - abs(v - at - 0.04 * sin(pi * (x % 1))) / 0.013))
    edge = clamp((v - 0.9) * 30)
    sheen = 0.2 * clamp(1 - abs((x % 1) - 0.3 - 0.2 * v) * 5)
    return clamp(0.80 - 0.10 * v - 0.14 * soft_noise(u, v, 8, 82) + sheen) * (1 - max(line, edge) * 0.94)


@big
def lava(u, v):
    """A crust split by cracks, white hot in the middle of them, embers in the rock"""
    x, y = u + 0.025 * sin(tau * 2 * v) + 0.008 * sin(tau * 7 * v), v + 0.025 * sin(tau * 2 * u) + 0.008 * sin(tau * 8 * u)
    a, b, who = cells(x, y, 3, 91)
    c, d, _ = cells(x, y, 7, 94)
    w = 0.03 + 0.24 * soft_noise(u, v, 4, 92) ** 2
    main, fine = clamp(1.35 - (b - a) / w), clamp(1 - (d - c) * 9) * 0.5 * clamp(1.4 - (b - a) * 2.4)
    around = 0.3 * clamp(1 - (b - a) / (w * 3.2))
    return clamp(max(main, fine + around) + 0.09 * who + 0.13 * soft_noise(u, v, 16, 93))


@big
def hair(u, v):
    """Strands along v: locks, the hairs in them, a band of light across"""
    x = u + 0.014 * sin(tau * v) + 0.008 * sin(tau * 2 * v + 2)
    lock = 0.5 + 0.5 * sin(tau * (4 * x + 0.10 * sin(tau * v)))
    fine = 0.5 * sin(tau * (13 * x + 0.12 * sin(tau * v + 2)) + 1) + 0.5 * sin(tau * (22 * x + 0.2 * sin(tau * v)) + 3)
    one = soft_noise(u, v * 0.25, 32, 3) - 0.5
    light = 0.24 * math.exp(-((v - 0.34 - 0.05 * sin(tau * 4 * x)) / 0.13) ** 2) * lock
    return clamp(0.26 + 0.42 * lock ** 0.7 + 0.13 * fine + 0.3 * one + light)


@big
def wood(u, v):
    """Grain along v: the rings of the tree cut lengthwise, a knot they go around, pores, a split"""
    x, y = (u - 0.64 + 0.5) % 1 - 0.5, (v - 0.4 + 0.5) % 1 - 0.5
    far = math.sqrt(x * x * 5.5 + y * y * 1.1)
    knot = math.exp(-(far / 0.16) ** 2)
    w = u + 0.028 * sin(tau * v) + 0.012 * sin(tau * 3 * v + 1) + 0.055 * knot * (1 if x > 0 else -1) * clamp(abs(x) * 20)
    ring = (7 * w + 0.4 * sin(tau * 2 * w)) % 1
    late = smooth(ring * 1.12) * (1 - clamp((ring - 0.90) * 10))
    fine = soft_noise(u, v * 0.125, 64, 5) - 0.5
    pore = 0.2 * clamp((soft_noise(u + 0.3, v * 0.25, 64, 6) - 0.80) * 6)
    eye = 0.55 * math.exp(-(far / 0.06) ** 2) + 0.18 * clamp(1 - abs(far - 0.10) * 50)
    split = 0.4 * clamp(1 - abs(u - 0.21 - 0.008 * sin(tau * 2 * v)) * 110) * clamp((0.24 - abs(v - 0.72)) * 9)
    return clamp(0.52 + 0.36 * late + 0.24 * fine - pore - eye - split)


@big
def card(u, v):
    """Cardboard: its flutes showing through, fibers, scuffs"""
    flute = 0.055 * sin(tau * 12 * u)
    fiber = 0.22 * (soft_noise(u * 0.5, v, 64, 9) - 0.5)
    scuff = 0.18 * clamp((soft_noise(u, v, 8, 10) - 0.66) * 4)
    return clamp(0.84 + flute + fiber - 0.16 * (soft_noise(u, v, 4, 11) - 0.5) - scuff - 0.22 * clamp((soft_noise(u, v, 32, 1) - 0.88) * 10))


@big
def stamp(u, v):
    """Printed on a parcel: this way up (two arrows on a line), in a worn frame"""
    x, y = u * 2 - 1, v * 2 - 1
    ink = 0
    for c in (-0.42, 0.42):
        d = abs(x - c)
        if (-0.72 < y < -0.12 and d < (y + 0.72) * 0.52) or (-0.12 <= y < 0.46 and d < 0.12):
            ink = 1
    if 0.56 < y < 0.7 and abs(x) < 0.76:
        ink = 1
    if 0.84 < max(abs(x), abs(y)) < 0.94:
        ink = 1
    return clamp(1 - ink * (0.75 + 0.35 * soft_noise(u, v, 8, 2)))


def rubber_stamp():
    """Auto-Renewal: a rubber stamp 20 tall, its face at y 0: a turned handle, a brass collar, a block with the arrow of what goes around under it"""
    w = Mat(0xa85028, 0x5c2410, 'wood', shine=0xc09070)
    m = lathe(w, [(1.6, 5.6), (1.4, 8), (1.9, 10.4), (3.2, 13), (3.9, 15.8), (3.4, 18.4), (1.8, 19.8), (0, 20.2)], 14, uv=(1, 2))
    m.add(lathe(BRASS, [(2.2, 5.2), (2.5, 5.8), (2.2, 6.6), (1.6, 6.9)], 14))
    m.add(lathe(Mat(0x7c3818, 0x44200c, 'wood', shine=0x805840), [(8.2, 1.4), (8.4, 2.0), (8.4, 4.4), (7.8, 5.2), (0, 5.4)], 20, uv=(4, 1)))
    m.add(lathe(Mat(0xd84050, 0x902030), [(0, 0), (7.6, 0), (7.8, 0.4), (7.8, 1.5)], 20))
    return m


def contract():
    """...what it stamps: a sheet of parchment 24 by 32, facing +z, its ends rolled up, lines of writing, a red seal with ribbons"""
    p = Mat(0xf8e8bc, 0xd8b878, 'worn', two=True)
    m = sheet(p, lambda u, v: (12 * (1 - 2 * u) * -1, 14 - 28 * v, 0.6 * sin(3 * v) + 0.3 * cos(5 * u)), 4, 6, uv=(2, 2))
    for y, q in ((14.4, 1), (-14.4, -1)):
        m.add(tube(p, [(-12.6, y, 0.9), (12.6, y, 0.9)], 1.6, 9, closed=(True, True)))
    ink = Mat(0x503828)
    m.add(box(ink, 13, 1.2, 0.1), (0, 10.2, 1.1))
    for k in range(5):
        m.add(box(ink, 17 - 3 * (k % 3), 0.55, 0.1), (-1.4 + (k % 3) * -1.0 + 1, 6.6 - 2.5 * k, 1.15))
    r = Mat(0xd02028, shine=0xff9090)
    m.add(plate(r, [(-0.9, 0), (0.9, 0), (1.5, -4.4), (0.3, -3.6), (-0.7, -4.8)], 0.2), (7.6, -8.8, 1.2), (0, 0, 16))
    m.add(plate(r, [(-0.9, 0), (0.9, 0), (1.5, -4.4), (0.3, -3.6), (-0.7, -4.8)], 0.2), (6.4, -8.8, 1.2), (0, 0, -14))
    m.add(lathe(r, [(2.5, 0), (2.5, 0.6), (1.7, 0.9), (0, 0.7)], 14, shape=lambda a, i: 1 + 0.07 * sin(5 * a)).bend(lambda x, y, z: (x, -z, y)), (7, -8, 1.0))
    return m


def spent_shell():
    """Trigger Happy: an empty cartridge 6 long along +y from the origin: a rim, brass, a black mouth"""
    m = lathe(BRASS, [(0, 0), (1.3, 0), (1.3, 0.4), (1.0, 0.6), (1.2, 0.9), (1.2, 4.6), (0.9, 5.2), (0.9, 6)], 9, uv=(1, 1))
    m.add(lathe(Mat(0x181008), [(0.9, 6), (0, 5.4)], 9))
    return m


@big
def stripe(u, v):
    """Slanted stripes, a little worn"""
    x = (u + v) * 2 % 1
    return clamp(clamp(0.5 + (0.25 - abs(x - 0.5)) * 18) * (0.93 + 0.07 * soft_noise(u, v, 16, 18)) + 0.05 * soft_noise(u, v, 8, 19))


@big
def bands(u, v):
    """Rings along v, two of each, short hairs at their edges"""
    x = v * 2 % 1
    e = 0.03 * (noise(int(u * 64), int(x + 0.5), 4) - 0.5) + 0.02 * sin(tau * 9 * u)
    return clamp(clamp(0.5 + (0.26 + e - abs(x - 0.5)) * 12) * 0.92 + 0.08 * soft_noise(u, v, 16, 20))


def ramp(u, v):
    """Light at the top, dark at the bottom, with soft lumps"""
    return clamp(1.02 - v * 1.02 + 0.16 * (soft_noise(u, v, 8, 6) - 0.5))


@big
def worn(u, v):
    """Metal that has been used: brushed, scratches with a light and a dark side, dents, a little rust"""
    s = 0.72 + 0.22 * (soft_noise(u * 0.0625, v, 64, 7) - 0.5) + 0.26 * (soft_noise(u, v, 4, 8) - 0.5)
    for k in range(7):
        x0, y0, turn, long = noise(k, 1, 15), noise(k, 2, 15), noise(k, 3, 15) * pi, 0.12 + 0.2 * noise(k, 4, 15)
        x, y = (u - x0 + 0.5) % 1 - 0.5, (v - y0 + 0.5) % 1 - 0.5
        a, b = x * cos(turn) + y * sin(turn), -x * sin(turn) + y * cos(turn)
        if abs(a) < long:
            thin = 1 - abs(a) / long
            s += 0.34 * thin * clamp(1 - abs(b - 0.006) * 120) - 0.34 * thin * clamp(1 - abs(b + 0.008) * 120)
    for k in range(3):
        x, y = (u - noise(k, 5, 15) + 0.5) % 1 - 0.5, (v - noise(k, 6, 15) + 0.5) % 1 - 0.5
        d = math.hypot(x, y) / 0.07
        if d < 1:
            s += 0.26 * (1 - d) * (1 if y > 0 else -1)
    return clamp(s - 0.3 * clamp((soft_noise(u, v, 16, 11) - 0.80) * 6))


@big
def ridges(u, v):
    """A shell's growth lines across v, each lit on its upper side, paler bands between"""
    w = v + 0.02 * sin(tau * 2 * u) + 0.006 * sin(tau * 7 * u)
    a = (7 * w) % 1
    b = 0.5 + 0.5 * sin(tau * (2 * w + 0.04 * sin(tau * u)))
    step = smooth(a * 1.25) * (1 - clamp((a - 0.86) * 8))
    return clamp(0.16 + 0.34 * b + 0.44 * step + 0.10 * sin(tau * 24 * u) * step + 0.12 * (soft_noise(u, v, 16, 16) - 0.5))


@big
def veins(u, v):
    """A leaf's or a bulb's: a middle vein, side ones slanting up from it, the leaf bulging between them"""
    x = abs((u * 2) % 1 - 0.5)
    mid = clamp(1 - x * 22)
    a = (v * 5 + x * 2.0 + 0.5 * x * x) % 1
    side = clamp(1 - abs(a - 0.5) * 13) * clamp(1.15 - x * 1.6)
    bulge = 0.16 * sin(pi * ((a + 0.5) % 1)) * (0.5 + x)
    net = 0.07 * (soft_noise(u, v, 32, 17) - 0.5)
    return clamp(0.74 + bulge + net - 0.6 * max(mid, side * 0.62) + 0.16 * clamp(1 - abs(x - 0.06) * 26) - 0.12 * soft_noise(u, v, 8, 12))


@big
def cloth(u, v):
    """Woven: threads over and under each other, soft folds down v, a thicker thread now and then"""
    f = 0.70 + 0.15 * sin(tau * (2 * u + 0.10 * sin(tau * v))) + 0.08 * sin(tau * (5 * u + 0.08 * sin(tau * v + 1)) + 2)
    x, y = u * 32, v * 32
    over = (math.floor(x) + math.floor(y)) & 1
    thread = sin(pi * (x % 1)) if over else sin(pi * (y % 1))
    slub = 0.10 * clamp((soft_noise(u * 0.125, v, 64, 13) - 0.74) * 5) + 0.08 * (soft_noise(u, v * 0.125, 64, 14) - 0.5)
    return clamp(f - 0.10 + 0.20 * thread * (0.8 if over else 1) + slub)


# Letters as a brush makes them: strokes from place to place on a grid, across (0 to 4) and down (0 to 6)
LETTERS = {
    'A': '0620 2046 1434', 'C': '41301001051636 3645', 'D': '0006 0020414526 2606',
    'E': '400006 0333 0646', 'F': '400006 0333', 'H': '0006 4046 0343', 'I': '2026', 'K': '0006 4004 1346', 'L': '000646', 'M': '0600244046',
    'N': '06004640', 'O': '1030414536160501 0110', 'P': '0006 00304142330303', 'R': '0006 00304142330303 2346', 'S': '41301001123243453616 1605',
    'T': '0040 2026', 'U': '0005163645 4540', 'W': '0016233640', 'Y': '0023 4023 2326', '!': '2024 2626',
}


def written(u, v, lines, wide=0.055, seed=1):
    """How much paint is at a place: lines of (text, its middle down the board, how high, how far from one letter to the next), a brush `wide`"""
    ink = 0.0
    for text, mid, high, apart in lines:
        for k, c in enumerate(text):
            if c == ' ':
                continue
            tip, turn = (noise(k, len(text), seed) - 0.5) * 0.03, (noise(k, len(text), seed + 1) - 0.5) * 0.12
            across = apart * 0.62
            x = u - (0.5 + (k - (len(text) - 1) / 2) * apart)
            y = v - mid - tip
            x, y = x - y * turn, y + x * turn
            if abs(x) > across or abs(y) > high:
                continue
            for stroke in LETTERS[c].split():
                at = [((int(stroke[i]) / 4 - 0.5) * across, (int(stroke[i + 1]) / 6 - 0.5) * high) for i in range(0, len(stroke), 2)]
                for (ax, ay), (bx, by) in zip(at, at[1:] if len(at) > 1 else at):
                    long = (bx - ax) ** 2 + (by - ay) ** 2
                    t = clamp(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / long) if long else 0
                    d = math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay))
                    # Thick where the brush was put down, uneven at its sides
                    w = wide * (1.08 - 0.22 * t) * (0.92 + 0.16 * soft_noise(u, v, 16, seed + 2))
                    ink = max(ink, clamp((w / 2 - d) * 64 + 0.5))
    return ink


def board(u, v, lines, wide=0.075, seed=1):
    """A picket sign: letters painted on boards, the paint thin in places, a line around them"""
    grain = 0.90 + 0.10 * sin(tau * (9 * v + 0.35 * sin(tau * u))) * soft_noise(u, v, 8, seed + 5) - 0.10 * soft_noise(u, v, 16, seed + 6)
    gap = clamp(1 - abs((v * 3) % 1 - 0.0) * 40) + clamp(1 - abs((v * 3) % 1 - 1.0) * 40)
    e = min(u, v, 1 - u, 1 - v)
    line = clamp((0.012 - abs(e - 0.05)) * 90) * 0.75
    paint = max(line, written(u, v, lines, wide, seed)) * (0.86 + 0.14 * soft_noise(u, v, 32, seed + 7))
    return clamp((grain - 0.35 * clamp(gap)) * (1 - paint))


@big
def press(u, v):
    return board(u, v, (('DO', 0.21, 0.2, 0.25), ('NOT', 0.5, 0.2, 0.25), ('PRESS', 0.79, 0.2, 0.18)), 0.055, 11)


@big
def silence(u, v):
    return board(u, v, (('SILENCE', 0.5, 0.46, 0.127),), 0.045, 12)


@big
def pay(u, v):
    return board(u, v, (('FAIR', 0.29, 0.31, 0.22), ('PAY', 0.71, 0.31, 0.27)), 0.068, 13)


@big
def hits(u, v):
    return board(u, v, (('NO', 0.29, 0.31, 0.3), ('HITS', 0.71, 0.31, 0.22)), 0.066, 14)


@big
def day(u, v):
    return board(u, v, (('DAY', 0.29, 0.31, 0.27), ('OFF', 0.71, 0.31, 0.27)), 0.068, 15)


@big
def hp(u, v):
    return board(u, v, (('MORE', 0.29, 0.31, 0.22), ('HP!', 0.71, 0.31, 0.27)), 0.068, 16)


@big
def kickme(u, v):
    """On a sheet of paper, in a hurry: creases across it"""
    crease = 0.16 * clamp(1 - abs(v - 0.5 - 0.02 * sin(9 * u)) * 60) + 0.12 * clamp(1 - abs(u - 0.52 - 0.015 * sin(8 * v)) * 60)
    paper = 0.96 - crease - 0.08 * soft_noise(u, v, 8, 21)
    return clamp(paper * (1 - written(u, v, (('KICK', 0.3, 0.33, 0.215), ('ME!', 0.71, 0.33, 0.28)), 0.07, 22)))


@big
def rip(u, v):
    """Cut in stone: dark in the letters, light along the lower edge of each"""
    lines = (('RIP', 0.3, 0.27, 0.24), ('LINK', 0.68, 0.24, 0.2))
    ink, below = written(u, v, lines, 0.06, 23), written(u - 0.012, v - 0.022, lines, 0.06, 23)
    e = min(u, v, 1 - u, 1 - v)
    line = clamp((0.012 - abs(e - 0.06)) * 90)
    return clamp(0.62 + 0.3 * (soft_noise(u, v, 8, 24) - 0.5) + 0.16 * (soft_noise(u, v, 32, 25) - 0.5) + 0.34 * clamp(below - ink) - 0.6 * max(ink, line * 0.6))


TEXTURES = [shine, metal, feather, quill, dimples, hair, wood, card, stamp, stripe, bands, ramp, worn, ridges, veins, cloth, pay, hits, day, hp, press, silence,
            fur, stone, leaves, clay, leather, ripples, panes, lava, kickme, rip]


def texels(f):
    out = []
    n = getattr(f, 'size', TEX)
    for y in range(n):
        for x in range(n):
            s = sum(f((x + 0.25 + 0.5 * (k & 1)) / n, (y + 0.25 + 0.5 * (k >> 1)) / n) for k in range(4)) / 4
            out.append(int(clamp(s) * 15 + 0.5))
    return out


def bank():
    """Where each texture is in the file, in 512 bytes (what a small one takes; a big one four), the small ones first"""
    at, k = {}, 0
    for f in sorted(TEXTURES, key=lambda f: hasattr(f, 'size')):
        at[f.__name__] = k
        k += 4 if hasattr(f, 'size') else 1
    return at, k


# ---------------------------------------------------------------------------
# Models
# ---------------------------------------------------------------------------

STEEL = Mat(0x4c5260, shine=0xb0b8c8, env='metal')
IRON = Mat(0x23262e, shine=0x8a94a8, env='metal')
CHROME = Mat(0x6c7484, shine=0x98a0a8, env='metal')
GOLD = Mat(0xb06c0c, shine=0x5c9070, env='metal')
BRASS = Mat(0x9a6418, shine=0x688870, env='metal')
RUBBER = Mat(0x24242c, shine=0x484c58)
BLACK = Mat(0x0c0c10, shine=0x9098a8)


def to_head(m):
    """Into the frame of Link's head (Pack_HeadFrame): +x ahead, -y up, z across"""
    return m.bend(lambda x, y, z: (z, -y, x))


def plume(mat, root, way, out, long, wide, bend=0.0, nv=4, tip=0.25):
    """One feather: from its root along `way`, its face toward `out`, hollow underneath, its end bent (bend, of its length) that way"""
    way = norm(way)
    side = norm(np.cross(out, way))
    out = np.cross(way, side)
    root = np.asarray(root, float)

    def f(u, v):
        x = 2 * u - 1
        w = wide * (0.30 + 0.95 * smooth(v * 2.1)) * (1 - (1 - tip) * clamp((v - 0.62) / 0.38) ** 2.2)
        return tuple(root + way * (long * (v - 0.10 * v ** 6 * x * x)) + side * (x * w) + out * (wide * 0.34 * (1 - x * x) + bend * long * v * v))
    return sheet(mat, f, 2, nv)


def bony_hand(bone, at, size, nails=None):
    """Bones of a hand reaching to +z, palm down, from its wrist at `at`: four fingers of three joints, a thumb"""
    m = Mesh()
    x0, y0, z0 = at
    p = lambda x, y, z: (x0 + x * size, y0 + y * size, z0 + z * size)
    m.add(loft(bone, [(p(0, 0, -3.0), 0.9 * size, 0.8 * size), (p(0, 0.1, 0), 1.2 * size, 0.9 * size), (p(0, 0.2, 1.6), 2.2 * size, 0.8 * size), (p(0, 0.2, 3.4), 2.4 * size, 0.7 * size), (p(0, 0.1, 4.0), 1.9 * size, 0.4 * size)], 9, uv=(2, 1), closed=(False, True)))
    for k, (x, l) in enumerate(((-1.9, 4.4), (-0.65, 5.6), (0.65, 5.3), (1.9, 4.0))):
        q = [p(x, 0.2, 3.4), p(x * 1.18, 1.0, 3.4 + l * 0.45), p(x * 1.3, 0.7, 3.4 + l * 0.75), p(x * 1.36, -0.9, 3.4 + l)]
        m.add(tube(bone, [q[0], tuple(mix(a, b, 0.5) for a, b in zip(q[0], q[1])), q[1], tuple(mix(a, b, 0.5) for a, b in zip(q[1], q[2])), q[2], q[3]],
                   [0.62 * size, 0.40 * size, 0.58 * size, 0.36 * size, 0.46 * size, 0.06 * size], 6))
    m.add(tube(bone, [p(-1.6, 0, 0.6), p(-3.2, -0.3, 2.2), p(-3.6, -1.2, 3.6), p(-3.0, -2.2, 4.8)], [0.6 * size, 0.5 * size, 0.42 * size, 0.06 * size], 6))
    return m


def splat(mat, seed, reach, high, arms, uv=(3, 2), drops=()):
    """
    Something wet that hit the glass, in the plane of x and y: thick at its
    rim, thin where it was hit, arms that end round. arms: (angle, how far,
    how wide), all in the middle's own size; drops: (x, y, radius).
    """
    m = Mesh()

    def out(a):
        r = 1 + 0.05 * sin(3 * a + seed) + 0.04 * sin(7 * a + seed * 2.3)
        for at, far, wide in arms:
            d = abs((a - at + pi) % tau - pi) / wide
            r += far * math.exp(-d ** 3 * 0.8)
        return r * reach

    def f(u, v):
        a = tau * u
        r = out(a)
        # Up fast at its edge, highest just inside of that, a hollow in the middle
        edge = (1 - v) * r / reach
        h = high * smooth(clamp(edge * 4.2)) * (0.66 + 0.34 * smooth(clamp(v * 1.5)))
        h *= 1 + 0.14 * sin(3 * a + 5 * v + seed) * v
        return (cos(a) * r * v, sin(a) * r * v, max(h, 0.0))
    # (Even rings would put none near the edge)
    line = [0, 0.3, 0.55, 0.74, 0.87, 0.95, 1.0]
    m.add(sheet(mat, lambda u, v: f(u, line[int(round(v * 6))]), 44, 6, uv))
    for x, y, r in drops:
        a = math.degrees(math.atan2(y, x)) - 90
        m.add(lathe(mat, [(r, 0), (r * 0.94, r * 0.42), (r * 0.55, r * 0.74), (0, r * 0.82)], 10).bend(lambda x, y, z: (x, -z * (1.25 if z < 0 else 1), y)), (x, y, 0), (0, 0, a))
    return m


def dome(mat, w, h, deep, n=8):
    """Half a flat ball facing +z: w across half, h up half; a cheek, a spot, an iris"""
    return lathe(mat, [(1, 0), (0.7, 0.7), (0, 1)], n).bend(lambda x, y, z: (x * w, -z * h, y * deep))


def spot(mat, w, h, n=8):
    """A round facing +z with next to no height: a pupil, a glint"""
    return lathe(mat, [(1, 0), (0, 0.12)], n).bend(lambda x, y, z: (x * w, -z * h, y * min(w, h)))


def gem(mat, size, n, seed, spread=0.5):
    """Something broken off, around the origin: flat faces between `n` corners, each its own light (what a crystal or rubble is)"""
    pts = [norm(w + np.array([noise(k, i, seed) - 0.5 for i in range(3)]) * spread) * (0.9 + 0.2 * noise(k, 5, seed)) * np.array(size, float) for k, w in enumerate(ways(n))]
    m = Mesh()
    for i in range(n):
        for j in range(i + 1, n):
            for k in range(j + 1, n):
                c = np.cross(pts[j] - pts[i], pts[k] - pts[i])
                d = [float(np.dot(c, p - pts[i])) for q, p in enumerate(pts) if q not in (i, j, k)]
                if max(d) <= 1e-9 or min(d) >= -1e-9:
                    q = [(tuple(pts[z]), (pts[z][0] * 0.05, pts[z][1] * 0.05)) for z in ((i, j, k) if max(d) <= 1e-9 else (i, k, j))]
                    m.next().tri(mat, *q)
    return m


def flat(mat, outline):
    """An outline facing +z at z 0, one side only: what is printed or painted on something"""
    m = Mesh()
    if sum(a[0] * b[1] - a[1] * b[0] for a, b in zip(outline, outline[1:] + outline[:1])) < 0:
        outline = outline[::-1]
    for i, j, k in ears(outline):
        m.tri(mat, *(((outline[q][0], outline[q][1], 0), (outline[q][0] * 0.1, -outline[q][1] * 0.1)) for q in (i, j, k)))
    return m


def bar_(w, h):
    return [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]


def rounded_box(w, h, r, n=3):
    """The outline of a box w by h, its corners round"""
    out = []
    for x, y, a in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for i in range(n + 1):
            t = math.radians(a + 90 * i / n)
            out.append((x + r * cos(t), y + r * sin(t)))
    return out


def bomb():
    """Twenty units wide, its middle at the origin; the color given: its body"""
    m = Mesh()
    body = Mat(None, shine=0x8c9cd0)
    prof = [(0, -10)] + [(10 * sin(a), -10 * cos(a)) for a in (0.42, 0.85, 1.25, 1.6, 1.95, 2.3)] + [(5.1, 8.7)]
    m.add(lathe(body, prof, 14))
    m.add(lathe(STEEL, [(5.0, 8.0), (5.4, 8.9), (5.4, 8.9), (4.5, 9.5), (4.5, 9.5), (4.2, 11.4), (4.2, 11.4), (3.4, 11.9), (3.4, 11.9), (2.4, 10.8)], 10))
    m.add(lathe(Mat(0x181014), [(0, 10.9), (2.5, 10.8)], 8))
    m.add(tube(Mat(0xe8d4a0, 0x8c6c3c, 'stripe'), [(0, 10.5, 0), (0.3, 13, 0), (1.4, 15.4, 0), (3.2, 17.2, 0), (4.8, 18.4, 0)], [1.1, 1.05, 1.0, 0.95, 0.6], 5, up=(0, 0, 1), uv=(1, 2)))
    return m


def hen():
    """Thirty units tall, her feet at the origin. The color given: her feathers. Her wings: hen_wing"""
    m = Mesh()
    f = Mat(None, tex='feather')
    red = Mat(0xd82020, 0x8c1018, 'veins')
    beak = Mat(0xf0b030, shine=0x806020)
    line = [((0, 19.5, -12.5), 1.6, 1.6), ((0, 16.8, -9.5), 5.0, 4.6), ((0, 13.8, -5), 7.6, 6.6), ((0, 12.8, 0.5), 8.2, 7.2),
            ((0, 14.6, 5.2), 7.2, 6.6), ((0, 18.4, 7.8), 5.2, 5.0), ((0, 22.2, 8.4), 4.5, 4.4), ((0, 25.2, 8.6), 4.5, 4.5), ((0, 27.4, 8.6), 3.4, 3.4), ((0, 28.6, 8.6), 0, 0)]
    m.add(loft(f, line, 10, uv=(2, 3)))
    # Tail: a fan of feathers
    for i, a in enumerate((-34, -17, 0, 17, 34)):
        pts = [((0, 0, 0), 1.4, 0.9), ((0, 4.5, -3.0), 2.4, 0.8), ((0, 8.4, -3.5), 1.8, 0.5), ((0, 10.8, -2.4), 0, 0)]
        m.add(loft(f, pts, 4, up=(0, 0.3, 1), uv=(1, 1)), (0, 16.5, -9.8), (0, 0, a))
    # Comb, wattles
    comb = [(-3.4, 0), (3.4, 0), (4.4, 2.2), (2.8, 1.9), (2.6, 4.2), (1.0, 2.4), (0.0, 5.0), (-1.4, 2.5), (-2.8, 4.0), (-3.2, 1.9), (-4.4, 2.0)]
    m.add(plate(red, comb, 1.6, uv=0.12), (0, 28.0, 8.8), (0, -90, 0))
    m.both(ball(red, (0.9, 1.9, 1.0), 5, 3), (1.1, 20.6, 12.4), (10, 0, 8))
    # Beak
    m.add(loft(beak, [((0, 24.8, 11.8), 1.8, 1.5), ((0, 24.6, 14), 1.2, 1.0), ((0, 23.6, 16.2), 0, 0)], 6))
    m.add(loft(Mat(0xc07818), [((0, 23.5, 11.8), 1.4, 0.8), ((0, 23.2, 13.8), 0.8, 0.5), ((0, 23.0, 15), 0, 0)], 5))
    # Eyes, in a ring of red skin
    m.both(ball(red, (0.7, 1.9, 1.7), 7, 3), (4.0, 25.4, 10.0), (0, 24, 0))
    m.both(ball(BLACK, (0.7, 1.15, 1.1), 6, 3), (4.45, 25.5, 10.2), (0, 24, 0))
    # Legs and toes
    leg = Mat(0xe89c28, 0x9c5c14, 'bands')
    for s in (1, -1):
        m.add(tube(leg, [(3.2 * s, 7.8, -0.6), (3.4 * s, 4, -0.9), (3.5 * s, 0.9, -0.2)], [1.5, 0.75, 0.75], 4, up=(0, 0, 1), uv=(1, 2)))
        for a in (-32, 0, 32, 180):
            r = rotation((0, a, 0)) @ np.array((0, 0, 3.8 if a != 180 else 2.4))
            m.add(tube(leg, [(3.5 * s, 0.9, -0.2), (3.5 * s + r[0] * 0.6, 0.8, -0.2 + r[2] * 0.6), (3.5 * s + r[0], 0.3, -0.2 + r[2])], [0.7, 0.55, 0.0], 3))
    return m


def hen_wing():
    """The left one (+x), from its shoulder at the origin, folded back: a down shoulder, coverts over long feathers"""
    f, p = Mat(None, tex='feather'), Mat(None, tex='quill', two=True)
    m = Mesh()
    m.add(loft(f, [((0.2, 0.2, 4.2), 0, 0), ((0.9, 0.0, 3.0), 0.8, 2.2), ((1.35, -0.4, 0.6), 1.05, 3.2), ((1.2, -0.6, -2.0), 0.8, 2.9), ((0.7, -0.6, -4.2), 0, 0)], 10, uv=(3, 1.5)))
    for k in range(6):
        t = k / 5
        a = math.radians(mix(14, -34, t))
        m.add(plume(p, (0.95 + 0.14 * k, mix(1.6, -2.2, t), -1.6 + 0.8 * t), (-0.02, sin(a), -cos(a)), (1, 0.1, 0), mix(9.6, 6.2, t), 1.25, 0.05))
    for k in range(5):
        t = k / 4
        a = math.radians(mix(10, -40, t))
        m.add(plume(p, (1.55 + 0.1 * k, mix(1.7, -2.2, t), 0.6), (0.02, sin(a), -cos(a)), (1, 0.1, 0), mix(5.6, 4.4, t), 1.25, -0.02, 3))
    return m


def hen_head():
    """Over Link's own, in his head's frame (Pack_HeadFrame's units)"""
    m = Mesh()
    f = Mat(0xffffff, 0xb0acb8, 'feather')
    red = Mat(0xdc2424, 0x8c1018, 'veins')
    line = [((0, -330, 60), 620, 600), ((0, -120, 110), 590, 580), ((0, 160, 190), 520, 520), ((0, 480, 280), 580, 580), ((0, 760, 310), 610, 590), ((0, 1020, 300), 500, 480), ((0, 1190, 270), 260, 250), ((0, 1235, 260), 0, 0)]
    m.add(loft(f, line, 12, up=(0, 0, 1), uv=(4, 4)))
    # A ruff of feathers around the neck
    for i in range(11):
        a = tau * i / 11
        r = rotation((0, math.degrees(a), 0))
        pts = [((0, 30, 460), 170, 60), ((0, -200, 630), 200, 60), ((0, -500, 700), 0, 0)]
        m.add(loft(f, [(r @ np.array(p), w, h) for p, w, h in pts], 4, up=tuple(r @ np.array((0, 0, 1))), uv=(1, 1)), (0, 0, 90))
    comb = [(-480, -60), (470, -60), (620, 210), (430, 170), (400, 470), (190, 260), (60, 580), (-130, 280), (-330, 470), (-400, 190), (-600, 190)]
    m.add(plate(red, comb, 190, uv=0.0012), (0, 1150, 300), (0, -90, 0))
    beak = Mat(0xf4b428, shine=0x907028)
    m.add(loft(beak, [((0, 650, 800), 230, 190), ((0, 640, 1040), 170, 140), ((0, 560, 1250), 80, 80), ((0, 470, 1370), 0, 0)], 8))
    m.add(loft(Mat(0xc47c18), [((0, 480, 780), 180, 90), ((0, 450, 1000), 120, 60), ((0, 430, 1170), 0, 0)], 6))
    m.both(ball(red, (95, 230, 110), 6, 4), (110, 220, 880), (12, 0, 8))
    m.both(ball(red, (70, 200, 190), 8, 4, uv=(1, 1)), (520, 740, 560), (0, 32, 0))
    m.both(ball(BLACK, (70, 125, 120), 8, 4), (570, 750, 590), (0, 32, 0))
    return to_head(m)


def carton():
    """A parcel 44 units wide over Link: its flaps not quite shut, a hole to look out of, stamps"""
    m = Mesh()
    c = Mat(0xc89a60, 0x7c5630, 'card')
    inside = Mat(0x4a3018)
    ink = Mat(0xc89a60, 0x702818, 'stamp')
    tape = Mat(0xe0cc98, 0xb8985c, 'worn')

    def dent(x, y, z):
        k = 0.9 * (soft_noise(x / 60 + 0.5, y / 60, 4, 1) - 0.5) + 0.7 * (soft_noise(z / 60 + 0.5, y / 60, 4, 2) - 0.5)
        return x * (1 + k * 0.03), y, z * (1 + k * 0.03)

    for a in range(4):
        side = Mesh()
        if a == 0:
            # In front: around the hole
            for x0, x1, y0, y1 in ((-22, 22, 0, 28), (-22, 22, 33.5, 44), (-22, -11, 28, 33.5), (11, 22, 28, 33.5)):
                side.add(sheet(c, lambda u, v: (mix(x0, x1, u), mix(y1, y0, v), 22), 2, 1, uv=((x1 - x0) / 22, (y1 - y0) / 22)))
            side.add(sheet(Mat(0x140c06), lambda u, v: (mix(-11, 11, u), mix(33.5, 28, v), 20.4), 1, 1))
            side.add(sheet(Mat(0xe0b478), lambda u, v: (mix(-11, 11, u), 28, mix(20.4, 22, v)), 1, 1))
            for x in (-4.6, 4.6):
                side.add(ball(Mat(0xf8f8f0, glow=True), (2.0, 1.8, 0.5), 8, 4), (x, 30.7, 20.7))
                side.add(ball(Mat(0x101010, glow=True), (0.9, 1.3, 0.4), 6, 4), (x + 0.3, 30.7, 21.1))
        else:
            side.add(sheet(c, lambda u, v: (mix(-22, 22, u), 44 * (1 - v), 22), 3, 3, uv=(2, 2)))
        x = 9 if a != 2 else 8
        side.add(sheet(ink, lambda u, v: (x - 6.5 + 13 * u, 19 - 14 * v, 22.25), 1, 1), (0, 0, 0), (0, 0, (-2, 3, -3, 2)[a]))
        m.add(side, (0, 0, 0), (0, 90 * a, 0))
    m.bend(dent)
    # The flaps: thick, two folded under, two over them, one lifted
    m.add(plate(c, [(-21, -10.5), (21, -10.5), (21, 10.5), (-21, 10.5)], 0.9, 0, inside, uv=1 / 22), (0, 43.4, 11), (-88, 0, 0))
    m.add(plate(c, [(-21, -10.5), (21, -10.5), (21, 10.5), (-21, 10.5)], 0.9, 0, inside, uv=1 / 22), (0, 43.4, -11), (-92, 0, 0))
    for s, lift in ((1, 15), (-1, 5)):
        r = rotation((0, 0, -s * lift))
        mid = np.array((s * 22, 44.4, 0)) + r @ np.array((-s * 10.6, 0, 0))
        m.add(plate(c, [(-10.6, -22), (10.6, -22), (10.6, 22), (-10.6, 22)], 0.9, 0, inside, uv=1 / 22), tuple(mid), (-90, 0, -s * lift))
    m.add(sheet(tape, lambda u, v: (mix(-3, 3, u), 45.4 + 0.5 * sin(pi * v), mix(-22.4, -9, v)), 1, 3, uv=(1, 2)))
    m.add(sheet(tape, lambda u, v: (mix(3, -3, u), mix(45.4, 34, v), -22.5), 1, 2, uv=(1, 2)))
    return m


def pogo():
    """As the effect places it: Link's feet at the origin, the shaft 8 in front of him. Its spring: coil"""
    m = Mesh()
    red = Mat(0xd82c24, shine=0xffb0a0)
    m.add(lathe(red, [(1.0, 8.6), (1.9, 9.4), (1.9, 9.4), (1.9, 30), (1.9, 30), (1.3, 31), (1.3, 31)], 9), (0, 0, 8))
    m.add(lathe(CHROME, [(1.25, 30.5), (1.25, 40), (0.9, 40.8), (0, 41)], 8), (0, 0, 8))
    m.add(lathe(CHROME, [(2.6, 8.2), (3.4, 8.8), (3.4, 10.2), (2.6, 10.8), (1.9, 10.8)], 10), (0, 0, 8))
    m.add(lathe(GOLD, [(2.0, 27.6), (2.5, 28.0), (2.5, 29.2), (2.0, 29.6)], 9), (0, 0, 8))
    # Handlebar, ribbed grips
    m.add(tube(CHROME, [(-7, 39, 7.4), (-3, 39, 8), (3, 39, 8), (7, 39, 7.4)], 1.05, 6, uv=(1, 1)))
    grip = [(0, 0), (1.5, 0.3)] + [(1.35 + 0.5 * (i & 1), 0.6 + i * 0.95) for i in range(7)] + [(1.7, 7.4), (0, 7.8)]
    m.add(lathe(Mat(0x2458d0, shine=0x5878c0), grip, 7), (5.4, 39, 7.6), (0, 6, -90))
    m.add(lathe(Mat(0x2458d0, shine=0x5878c0), grip, 7), (-5.4, 39, 7.6), (0, -6, 90))
    # Foot rests: grooved, turned up at the ends
    tread = Mat(0x5c6474, 0x282c34, 'bands')
    for s in (1, -1):
        m.add(plate(tread, [(0, -2.4), (8.2, -2.8), (9.4, -1.9), (9.4, 1.9), (8.2, 2.8), (0, 2.4)], 1.2, 0.35, uv=0.2), (0, 9.6, 6.4), (-90, 0, 0) if s > 0 else (-90, 0, 180))
        m.add(box(tread, 1.0, 1.8, 3.6, 0.3), (9.3 * s, 10.6, 6.4))
    return m


def coil():
    """A spring 10 units long, from the origin up, 5 wide: stretched by its height"""
    n, pts = 40, []
    for i in range(n + 1):
        t = i / n
        # Round wire, its ends lying flat
        pts.append((2.5 * sin(tau * t * 3.5), mix(0.5, 9.5, smooth((t - 0.07) / 0.86) * 0.35 + clamp((t - 0.07) / 0.86) * 0.65), 2.5 * cos(tau * t * 3.5)))
    return tube(CHROME, pts, 0.5, 6, closed=(True, True))


def rubber_foot():
    """What a pogo stick lands on, its bottom at the origin: a tread, a groove, a steel collar"""
    m = lathe(RUBBER, [(0, 0), (2.0, 0), (2.5, 0.25), (2.7, 0.7), (2.7, 0.7), (2.35, 0.85), (2.35, 1.0), (2.65, 1.15), (2.65, 1.15), (2.55, 1.6), (2.0, 2.0), (1.4, 2.1)], 16,
              lambda a, i: 1 - 0.07 * (cos(8 * a) > 0) * (i in (2, 3)))
    m.add(lathe(STEEL, [(1.5, 1.9), (1.6, 2.1), (1.6, 2.4), (1.3, 2.6), (0, 2.6)], 12))
    return m


def balloon():
    """From its knot at the origin; the color given: its rubber"""
    m = Mesh()
    k = Mat(None, shine=0xffffff)
    prof = [(1.0, 1.6), (4.6, 5.4), (9.2, 10.6), (12.8, 17), (14, 23), (12.6, 29), (8.8, 33.6), (4.4, 35.8), (0, 36.5)]
    m.add(lathe(k, prof, 14))
    m.add(lathe(k, [(0, 0.8), (2.3, -0.8), (2.0, 0.0), (1.0, 1.7)], 7))
    return m


def party_hat():
    """Its brim around the origin; the color given: its paper"""
    m = Mesh()
    paper = Mat(None, 0xfff8e8, 'stripe')
    gold = Mat(0xffd838, 0xc07810, 'hair')
    m.add(lathe(paper, [(7.4, 0), (5.0, 7.6), (2.6, 15.2), (0.5, 22)], 14, uv=(3, 2)))
    # A ruffle: in and out, up and down
    ruf = Mesh()
    n = 20
    for i in range(n):
        def p(j, k):
            a = tau * j / n
            r = (7.0, 9.4)[k] + (0.9 * (1 if j & 1 else -1) if k else 0)
            return (r * sin(a), 0.8 - 1.6 * k + (0.7 * (1 if j & 1 else -1) if k else 0), r * cos(a)), (j / 5, k)
        ruf.quad(Mat(0xffd838, 0xc07810, 'hair', two=True), p(i, 1), p(i + 1, 1), p(i + 1, 0), p(i, 0))
    m.add(ruf)
    m.add(ball(gold, 3.3, 10, 6, uv=(3, 2), shape=lambda a, i: 1 + 0.16 * (1 if (round(a * 10 / tau) + i) & 1 else -1)), (0, 22.6, 0))
    return m


def mustache():
    """Under Link's nose, in his head's frame: full in the middle, its ends curled up"""
    m = Mesh()
    h = Mat(0x5c3818, 0x241206, 'hair')
    line = [((8, 40, 772), 40, 34), ((70, 58, 782), 72, 58), ((150, 52, 768), 74, 60), ((235, 58, 736), 60, 46), ((305, 100, 704), 42, 32),
            ((335, 168, 684), 28, 22), ((312, 226, 684), 17, 14), ((268, 236, 696), 9, 8), ((246, 214, 704), 0, 0)]
    half = loft(h, [((x, y, z), a, b) for (x, y, z), a, b in line], 8, up=(0, 0, 1), uv=(2, 3))
    m.both(half)
    return to_head(m)


def shades():
    """Sunglasses, in Link's head's frame: heavy frames, dark lenses that catch the light"""
    m = Mesh()
    frame = Mat(0x141418, shine=0x7c8498)
    lens = Mat(0x08101c, shine=0xa8d0ff)
    out = [(26, 372), (318, 392), (330, 330), (300, 236), (246, 186), (140, 180), (76, 214), (44, 296)]
    lin = [(56, 340), (290, 356), (298, 318), (272, 246), (230, 212), (146, 208), (98, 234), (72, 296)]
    half = Mesh()
    half.add(plate(frame, out[::-1], 40, 12, uv=0.002), (0, 0, 776), (0, 14, 0))
    half.add(plate(lens, lin[::-1], 16, 7, uv=0.002).bend(lambda x, y, z: (x, y, z + 12 * (1 - ((x - 175) / 130) ** 2))), (0, 0, 797), (0, 14, 0))
    # The arm, back to his ear, hooked down
    half.add(loft(frame, [((322, 352, 705), 15, 26), ((352, 350, 560), 13, 22), ((372, 344, 330), 12, 20), ((374, 300, 220), 11, 18), ((372, 240, 190), 6, 10)], 6))
    half.add(ball(CHROME, (6, 12, 12), 6, 4), (331, 356, 690))
    m.both(half)
    m.add(tube(frame, [(-40, 330, 782), (0, 346, 790), (40, 330, 782)], [16, 13, 16], 6))
    return to_head(m)


def bulwark():
    """An enemy's front armor: 20 units for its width and its height, sized to the enemy"""
    m = Mesh()
    steel = Mat(0xc4cce0, 0x646c84, 'worn')
    back = Mat(0x3c4050)

    def edge(t):
        """Half as wide as the shield is at t, from its top (0) to its point (1)"""
        return 8.6 * (1 - 0.10 * sin(pi * t)) * (1 - smooth((t - 0.55) / 0.45) * 0.86)

    def front(u, v):
        x = (u * 2 - 1) * edge(v)
        y = 10 - 20 * v + (1.2 * (1 - abs(u * 2 - 1)) if v == 0 else 0)
        return x, y, 3.2 - 5.2 * (x / 8.6) ** 2 + 0.6 * sin(pi * v)

    m.add(sheet(steel, front, 6, 6, uv=(2, 2)))
    m.add(sheet(back, lambda u, v: np.array(front(1 - u, v)) + (0, 0, -0.9), 2, 3))
    # A gold rim all the way around
    rim = [front(1, i / 6) for i in range(7)]
    ring = [front(i / 4, 0) for i in range(5)] + rim[1:] + [front(0, 1 - i / 6) for i in range(7)]
    m.add(tube(GOLD, ring, 0.7, 4, up=(0, 0, 1), closed=(False, False)))
    # A ridge down the middle, rivets, and the mark of chaos: three hooks turning
    m.add(loft(steel, [((0, 10.4, 3.4), 0.9, 0.5), ((0, 3, 4.2), 0.9, 0.7), ((0, -3, 4.2), 0.9, 0.7), ((0, -9.6, 3.2), 0.3, 0.3)], 5, up=(0, 0, 1), uv=(1, 2)))
    m.add(lathe(GOLD, [(4.7, -0.6), (4.7, 0.6), (4.7, 0.6), (4.0, 1.1), (3.7, 0.6)], 12), (0, 0.6, 4.0), (90, 0, 0))
    m.add(lathe(Mat(0x7c1420, shine=0xff9090), [(3.8, 0.5), (2.6, 1.2), (0, 1.6)], 12), (0, 0.6, 4.0), (90, 0, 0))
    for k in range(3):
        pts = []
        for i in range(5):
            a = k * tau / 3 + i * 0.62
            r = 0.5 + i * 0.65
            pts.append((r * sin(a), 0.6 + r * cos(a), 5.9 - 0.09 * r * r))
        m.add(tube(GOLD, pts, [0.55, 0.6, 0.5, 0.35, 0.0], 3, up=(0, 0, 1)))
    for x, v in ((0.84, 0.1), (0.84, 0.42), (0.74, 0.74)):
        p = front((x + 1) / 2, v)
        m.both(ball(GOLD, (0.7, 0.7, 0.5), 5, 3), p)
    return m


def mine():
    """32 units wide, its lamp's place at y 5. Hazard stripes around its side"""
    m = Mesh()
    metal = Mat(0x6c7864, 0x343c30, 'worn')
    m.add(lathe(metal, [(16, -5.5), (16.2, -3.2), (15.0, -2.8)], 12, uv=(6, 1)))
    m.add(lathe(Mat(0xf0b820, 0x1c1814, 'stripe'), [(15.0, -2.8), (14.6, 0.4)], 12, uv=(6, 0.5)))
    m.add(lathe(metal, [(15.4, 0.2), (15.4, 1.4), (15.4, 1.4), (14.2, 2.2), (9.4, 3.6), (5.6, 3.5)], 12, uv=(5, 2)))
    m.add(lathe(STEEL, [(5.8, 3.0), (5.6, 4.6), (4.6, 4.4)], 8))
    for k in range(6):
        a = 60 * k
        if k & 1:
            m.add(box(STEEL, 2.8, 1.8, 5.6), tuple(rotation((0, a, 0)) @ np.array((0, 2.7, 12.2))), (14, a, 0))
        else:
            m.add(lathe(GOLD, [(1.6, 0), (1.5, 1.6), (0, 2.4)], 6), tuple(rotation((0, a, 0)) @ np.array((0, 2.4, 12.0))))
    # A cage over the lamp
    for k in range(2):
        m.add(tube(STEEL, [(5.4 * cos(t), 3.8 + 5.2 * sin(t), 0) for t in [pi * i / 5 for i in range(6)]], 0.5, 3, up=(0, 0, 1)), (0, 0, 0), (0, 90 * k + 45, 0))
    return m


def emitter():
    """A beam's end: a lens at the origin facing +z, its housing behind it on a foot"""
    m = Mesh()
    case = Mat(0x4c5464, 0x20242c, 'worn')
    m.add(box(case, 8.4, 7.4, 8, 1.1), (0, 0, -5.4))
    m.add(lathe(STEEL, [(3.4, -2.0), (3.4, 1.0), (3.4, 1.0), (2.9, 1.6), (2.3, 1.2), (2.0, 0.2)], 10), (0, 0, 0), (90, 0, 0))
    m.add(lathe(Mat(0xff4030, glow=True), [(2.1, 0.3), (1.2, 0.8), (0, 1.0)], 8), (0, 0, 0), (90, 0, 0))
    for i in range(3):
        m.add(box(case, 9.4, 0.8, 1.1, 0.2), (0, 2.2 - i * 2.2, -7.6))
    m.add(lathe(case, [(4.6, -9.6), (4.6, -8.6), (1.6, -7.4), (1.3, -3)], 8), (0, 0, -5.4))
    m.add(tube(STEEL, [(2.6, 3.4, -8), (2.9, 6.5, -8.4), (3.2, 9.6, -8.8)], [0.45, 0.32, 0.25], 4))
    m.add(ball(Mat(0x60ff60, glow=True), 0.7, 6, 4), (-2.4, 4.0, -4))
    return m


def banana():
    """A peel dropped on the ground: its stem up, four strips slumped around it"""
    m = Mesh()
    skin = Mat(0xf4d434, 0xb08410, 'hair')
    pale = Mat(0xfdf2c4, 0xd8bc78, 'hair', two=True)
    tip = Mat(0x5c4012)
    m.add(tube(Mat(0xd8c038, 0x7c6414, 'hair'), [(0, 5.2, 0), (0.1, 7.0, 0), (0.7, 8.6, 0.2), (1.3, 9.7, 0.5)], [1.5, 0.95, 0.8, 0.9], 6, up=(0, 0, 1)))
    m.add(ball(tip, (1.0, 0.45, 1.0), 6, 4), (1.4, 9.9, 0.5), (0, 0, -30))
    for k, (reach, curl, bow) in enumerate(((11.0, 2.6, 0.8), (9.4, 0.6, -0.9), (11.8, 3.2, -0.5), (8.8, 1.0, 1.0))):
        #        out, up, half width
        path = [(0.4, 6.0, 1.3), (2.2, 5.2, 2.0), (4.2, 3.0, 2.5), (6.2, 1.1, 2.5), (reach * 0.8, 0.7, 1.9), (reach * 0.94, 0.8 + curl * 0.4, 1.1), (reach, 0.9 + curl, 0.0)]
        pts = [(bow * (r / 6) ** 2, y, r) for r, y, _ in path]
        strip = Mesh()

        def skin_at(u, v, lift):
            i = v * (len(path) - 1)
            a = min(int(i), len(path) - 2)
            t = i - a
            w = mix(path[a][2], path[a + 1][2], t)
            p = np.array(pts[a]) * (1 - t) + np.array(pts[a + 1]) * t
            x = (u * 2 - 1)
            return p[0] + x * w, max(0.1, p[1] + 0.55 * (1 - x * x) + lift), p[2]

        n = len(path) - 1
        strip.add(sheet(skin, lambda u, v: skin_at(u, v, 0), 3, n, uv=(1, 2)))
        strip.add(sheet(pale, lambda u, v: np.array(skin_at(1 - u, v, -0.35)), 2, n, uv=(1, 2)))
        m.add(strip, (0, 0, 0), (0, 90 * k + (0, 12, -8, 6)[k], 0))
    return m


def conch():
    """The Comet Conch: a sea snail's shell, coiled around y, its mouth to +z"""
    m = Mesh()
    shell = Mat(0x3c7cf0, 0x241c7c, 'ridges')
    lip = Mat(0xffe4d0, shine=0xffffff)
    line = []
    turns, n = 2.6, 30
    for i in range(n + 1):
        t = i / n
        a = turns * tau * (1 - t)
        k = math.exp(-1.55 * t * 1.0)
        big = 11.2 * k - 1.6
        r = 7.6 * k * (1 if t < 0.93 else (1 - t) / 0.07)
        # It climbs as it winds in
        line.append(((big * sin(a), 14.5 * (1 - k) * 1.05, big * cos(a)), r, r * 0.86))
    m.add(loft(shell, line, 9, uv=(2, 7), closed=(False, True)))
    # A flared pearly mouth
    p, w, h = line[0]
    way = norm(np.subtract(line[0][0], line[1][0]))
    yaw = math.degrees(math.atan2(way[0], way[2]))
    mouth = Mesh()
    mouth.add(lathe(lip, [(7.2, -2.4), (8.0, -0.6), (8.6, 1.0), (8.3, 1.9), (7.4, 1.7), (6.6, 0.4), (5.6, -2.4)], 14), (0, 0, 0), (90, 0, 0), (1, 0.92, 1))
    mouth.add(lathe(Mat(0x5c2860, 0x10040c, 'ramp'), [(5.7, -2.3), (3.6, -4.6), (0, -5.4)], 10, uv=(1, 0.9)), (0, 0, 0), (90, 0, 0), (1, 0.92, 1))
    m.add(mouth, p, (0, yaw, 0))
    return m


def howitzer():
    """A great brass round, 44 long, flying to +z"""
    m = Mesh()
    steel = Mat(0x586070, shine=0xb0c0d8)
    prof = [(0, -21), (13.6, -21), (13.6, -21), (15.8, -20.2), (15.8, -18.4), (15.8, -18.4), (13.4, -17.6), (13.4, -16.2), (15, -14.8),
            (15, 3), (14.2, 4.2)]
    m.add(lathe(BRASS, prof, 16), (0, 0, 0), (90, 0, 0))
    m.add(lathe(Mat(0xc8602c, shine=0xffc090), [(14.2, 4.2), (14.9, 4.8), (14.9, 6.8), (14.2, 7.4)], 16), (0, 0, 0), (90, 0, 0))
    m.add(lathe(steel, [(14.2, 7.4), (13.5, 11.2), (12.0, 15)], 16), (0, 0, 0), (90, 0, 0))
    m.add(lathe(Mat(0xe8e0d0, 0xc02820, 'stripe'), [(12.0, 15), (10.0, 18.4)], 16, uv=(4, 0.5)), (0, 0, 0), (90, 0, 0))
    m.add(lathe(steel, [(10.0, 18.4), (7.2, 21.4), (3.6, 23.6), (3.6, 23.6)], 16), (0, 0, 0), (90, 0, 0))
    m.add(lathe(BRASS, [(3.6, 23.4), (3.8, 24.2), (3.0, 25.6), (0, 26.4)], 10), (0, 0, 0), (90, 0, 0))
    # Vents at its back, where it burns
    for k in range(3):
        m.add(lathe(steel, [(4.2, 0), (4.4, -3), (3.4, -3), (2.6, -0.6)], 9), tuple(rotation((0, 0, 120 * k)) @ np.array((0, 6.6, -20.8))), (90, 0, 0))
    for k in range(8):
        a = tau * k / 8
        m.add(ball(STEEL, (1.0, 1.0, 0.7), 5, 3), (14.9 * sin(a), 14.9 * cos(a), -12.4), (0, 0, 0))
    return m


def hissbulb():
    """The Hiss Bulb, 27 units tall: a plant that walks up and bursts. The color given: its bulb. It walks on hiss_root"""
    m = Mesh()
    bulb = Mat(None, tex='veins')
    leaf = Mat(0x48a878, 0x145040, 'veins', two=True)
    lobes = lambda a, i: 1 + 0.07 * cos(5 * a)
    m.add(lathe(bulb, [(2.0, 4.0), (5.6, 5.4), (7.6, 8.6), (7.9, 11.6), (6.8, 15.2), (4.7, 18.6), (3.1, 21.0)], 15, lobes, uv=(5, 1.5)))
    # Its mouth: puckered lips around the dark, teeth inside, something burning in it
    m.add(lathe(Mat(0xe87048, 0x982818, 'veins'), [(3.0, 20.8), (4.5, 21.7), (4.9, 22.9), (3.9, 23.6), (2.6, 22.6), (2.2, 20.6)], 12, lambda a, i: 1 + 0.1 * cos(6 * a) * (i > 0), uv=(3, 1)))
    m.add(lathe(Mat(0x200818), [(0, 21.4), (2.5, 21.6)], 8))
    for k in range(6):
        a = tau * k / 6
        m.add(lathe(Mat(0xfff4d8), [(0.55, 0), (0, 2.0)], 4), (3.0 * sin(a), 22.6, 3.0 * cos(a)), (22 * -cos(a), 0, 22 * sin(a)))
    m.add(tube(Mat(0x60c080), [(0, 21, 0), (0.4, 24, 0.2), (1.4, 26.4, 0.6)], [0.45, 0.35, 0.3], 4))
    # Eyes: two amber seeds under heavy lids
    m.both(ball(Mat(0xffc030, glow=True), (1.45, 1.15, 0.7), 8, 4), (2.9, 14.4, 6.1), (-20, 24, -14))
    m.both(ball(Mat(0x1c0c08, glow=True), (0.42, 1.0, 0.4), 6, 4), (2.95, 14.35, 6.7), (-20, 24, 0))
    m.both(loft(Mat(0x7c2c58), [((1.2, 15.0, 6.9), 0.5, 0.5), ((2.8, 15.9, 6.6), 0.75, 0.75), ((4.7, 16.7, 5.2), 0.3, 0.3)], 5))
    # A collar of leaves, drooping
    for k in range(7):
        a = 360 * k / 7
        def f(u, v):
            w = 2.6 * sin(pi * clamp(v * 0.93 + 0.07)) ** 0.8
            x = (u * 2 - 1) * w
            return x, 7.0 - 5.2 * v * v + 1.6 * v - abs(x) * 0.18, 5.4 + 6.2 * v
        m.add(sheet(leaf, f, 2, 4, uv=(0.5, 1)), (0, 0, 0), (0, a + 12, 0))
    return m


def hiss_root():
    """One of its legs, from its hip at the origin"""
    r = Mat(0x8c6440, 0x3c2414, 'wood')
    m = Mesh()
    m.add(tube(r, [(0, 1.0, 0), (0, -1.6, 1.6), (0, -3.6, 2.8), (0, -4.9, 3.6), (0, -5.3, 5.4), (0, -4.7, 6.8)], [1.7, 1.45, 1.15, 1.0, 0.7, 0.0], 6, uv=(1, 2)))
    m.both(tube(r, [(0, -4.6, 3.6), (1.4, -5.3, 4.6), (2.6, -5.2, 5.2)], [0.8, 0.5, 0.0], 4))
    return m


def skiff():
    """The Wasp Skiff: a brass hull, a glass nose, engines on two arms, sails behind"""
    m = Mesh()
    hull = Mat(0xd8b070, 0x7c5428, 'worn')
    teal = Mat(0x209890, 0x0c4850, 'worn')
    glass = Mat(0x183c60, shine=0xb8f0ff)
    line = [((0, 1, -26), 3.0, 2.4), ((0, 0.6, -20), 6.4, 5.4), ((0, 0, -8), 8.6, 6.8), ((0, -0.4, 6), 7.8, 6.0), ((0, -1.6, 18), 5.0, 3.8), ((0, -3.4, 27), 2.0, 1.6), ((0, -4.4, 32), 0, 0)]
    m.add(loft(hull, line, 12, uv=(3, 4)))
    m.add(loft(glass, [((0, 4.6, -6), 0, 0), ((0, 5.8, -3), 4.0, 2.8), ((0, 5.8, 4), 4.8, 3.6), ((0, 3.8, 12), 3.8, 3.0), ((0, 1.2, 19), 0, 0)], 9))
    m.add(tube(GOLD, [(4.7 * cos(t), 5.6 + 3.7 * sin(t), 3.8) for t in [pi * i / 7 for i in range(8)]], 0.6, 4, up=(0, 0, 1)))
    # Arms out and down to the engines
    half = Mesh()
    half.add(loft(teal, [((6, 0.5, -6), 6.6, 1.5), ((16, 4.6, -8), 4.6, 1.1), ((25, 1.0, -9), 3.6, 1.0)], 6, up=(0, 1, 0), uv=(1, 2)))
    half.add(lathe(hull, [(3.2, -11), (4.6, -9), (5.2, -3), (5.0, 4), (3.9, 8), (3.9, 8), (3.0, 7.4), (2.4, 4)], 10, uv=(3, 2)), (28, -1.5, -7), (90, 0, 0))
    half.add(lathe(GOLD, [(4.0, 0), (4.4, 0.8), (4.4, 1.6), (3.6, 2.0)], 10), (28, -1.5, 0.4), (90, 0, 0))
    half.add(lathe(IRON, [(3.3, -13.4), (3.7, -11), (2.9, -10.4)], 9), (28, -1.5, -7), (90, 0, 0))
    half.add(ball(Mat(0x181820, shine=0x606880), (2.7, 2.7, 3.6), 8, 5), (28, -1.5, -1.6))
    # A sail behind each, ribbed
    sail = [(0, 0), (12, -3), (15.5, 7), (8.5, 15), (2.5, 10)]
    half.add(plate(Mat(0xe8683c, 0x902c18, 'bands'), sail, 0.9, 0.3, uv=0.06), (3.4, 4.0, -17), (0, 78, -24))
    # A gun under its chin
    half.add(lathe(IRON, [(1.1, 0), (1.1, 11), (1.1, 11), (1.6, 11.4), (1.6, 13), (0.9, 13.2)], 7), (5.2, -4.2, 8), (90, 0, 0))
    return m.both(half)


def bee():
    """Fat and furry, facing +z, about 20 long; its wings: bee_wing"""
    m = Mesh()
    fur = Mat(0xf8c420, 0x20140a, 'bands')
    line = [((0, -1.0, -9.6), 0, 0), ((0, -0.6, -8.2), 1.8, 1.8), ((0, 0, -5.6), 3.5, 3.5), ((0, 0.3, -2.6), 4.0, 3.9), ((0, 0.4, 0.2), 3.4, 3.3), ((0, 0.4, 1.4), 2.4, 2.4)]
    m.add(loft(fur, line, 8, uv=(2, 2)))
    m.add(ball(Mat(0xf0b020, 0xa86810, 'fur'), (2.9, 2.8, 2.6), 8, 4), (0, 0.8, 1.8))
    m.add(ball(Mat(0x2c1c10, 0x0c0604, 'fur'), (2.5, 2.4, 2.1), 8, 4), (0, 0.4, 4.9))
    m.both(ball(BLACK, (1.1, 1.6, 1.4), 6, 4), (1.9, 0.9, 5.7), (0, 26, 0))
    m.add(loft(IRON, [((0, -1.0, -9.2), 0.6, 0.6), ((0, -1.5, -12.4), 0, 0)], 4))
    m.both(tube(BLACK, [(0.8, 2.2, 5.9), (1.4, 3.9, 7.1), (2.0, 4.2, 8.6)], [0.25, 0.2, 0.0], 3))
    for z in (-1.0, 1.8):
        m.both(tube(BLACK, [(1.8, -1.6, z), (3.2, -3.2, z - 0.4), (3.0, -5.0, z - 1.4)], [0.35, 0.3, 0.0], 3))
    return m


def bee_wing():
    """The left ones (+x), from its back at the origin"""
    w = Mat(0xf8fcff, 0x8894a8, 'panes', two=True)
    m = Mesh()
    m.add(wing(w, 100, 64, 9.8, 8, 7, 0.9))
    m.add(wing(w, 132, 104, 6.8, 6, 5, 0.6), (0, -0.1, 0))
    for a in (100, 82, 64):
        # What stiffens them, at their front edge and between
        r = math.radians(a)
        m.add(tube(Mat(0x4c4434), [(0, 0, 0), (4.6 * sin(r), 0.75, 4.6 * cos(r)), ((8.4 if a != 82 else 5.4) * sin(r), 0.5, (8.4 if a != 82 else 5.4) * cos(r))], [0.28, 0.17, 0.06], 4))
    return m


def wraith():
    """The Hollow: a cloak with nobody in it, 90 tall, its middle at the origin. Its sleeves: wraith_arm"""
    m = Mesh()
    c = Mat(0x8c90b4, 0x2c2c48, 'cloth')
    dark = Mat(0x080610)

    def folds(a, i):
        k = max(0, 9 - i) / 9
        return 1 + 0.13 * k * cos(7 * a + 0.5 * i) + 0.05 * k * cos(4 * a + 1)

    n = 21
    prof = [(22, -40), (21.5, -31), (20, -20), (18.6, -9), (17.6, 0), (18.4, 7), (16.4, 12), (13.6, 16), (13, 20)]
    m.add(lathe(c, prof, n, folds, uv=(3, 3)))
    # The hem, in rags of different lengths
    hem = Mesh()
    for j in range(n):
        a, b = tau * j / n, tau * (j + 1) / n
        k = lambda t: 22 * folds(t, 0)
        drop = 5 + 9 * noise(j, 1, 3)
        mid = (a + b) / 2
        hem.tri(Mat(0x8c90b4, 0x2c2c48, 'cloth', two=True), ((k(a) * sin(a), -40, k(a) * cos(a)), (3 * j / n, 0)), ((21 * sin(mid), -40 - drop, 21 * cos(mid)), (3 * (j + 0.5) / n, drop / 24)), ((k(b) * sin(b), -40, k(b) * cos(b)), (3 * (j + 1) / n, 0)))
    m.add(hem)
        # The hood: its peak bent back, its rim around an empty face
    hood = [((0, 20.5, 14), 11.6, 13.4), ((0, 22, 12), 13.4, 15.2), ((0, 22.4, 5), 14.4, 16.4), ((0, 23.4, -4), 13.4, 16.2), ((0, 26.4, -11), 9.6, 12.4), ((0, 32, -17), 5, 6.4), ((0, 37.5, -23), 1.6, 1.8), ((0, 40, -27), 0, 0)]
    m.add(loft(c, hood, 13, uv=(3, 2)))
    inner = [((0, 20.5, 14), 11.6, 13.4), ((0, 20.5, 11), 10.4, 12.2), ((0, 20.5, 4), 8.6, 10), ((0, 20.5, 1), 0, 0)]
    face = loft(dark, inner, 11, inside=True)
    m.add(face)
    # A clasp at its throat
    m.add(lathe(GOLD, [(3.6, 0), (3.6, 0.8), (2.8, 1.6), (2.2, 1.2)], 10), (0, 5.4, 17.6), (74, 0, 0))
    m.add(ball(Mat(0x5020a0, shine=0xe0a0ff), (2.2, 2.2, 1.3), 8, 5), (0, 5.6, 18.4))
    return m


def wraith_arm():
    """The left one (+x), from its shoulder at the origin, reaching to +z: a wide torn sleeve, bony fingers"""
    m = Mesh()
    c = Mat(0x8c90b4, 0x24243c, 'cloth')
    bone = Mat(0xf0ecd4, 0x8c8468, 'hair')
    fold = lambda a, i: 1 + (0.03 + 0.02 * i) * sin(5 * a + 0.5) + 0.015 * i * sin(9 * a)
    sleeve = loft(c, [((-3, 1, -3), 5.4, 6), ((0, 0.4, 3), 5.5, 6.2), ((2, -1, 9), 5.5, 6.4), ((2.4, -1.8, 15), 6.0, 7.6), ((2.2, -2.8, 20.5), 6.7, 9.6), ((1.5, -3.4, 25), 7.2, 11.4)], 18, uv=(3, 2), shape=fold)

    def torn(x, y, z):
        """Its hem in rags, longer below"""
        if z < 23:
            return x, y, z
        a = math.atan2(x - 1.5, y + 3.4)
        return x * (1 + 0.03 * sin(9 * a)), y, z + 1.6 * sin(9 * a + 1) + 1.2 * sin(4 * a) - 0.12 * (y + 3.4)
    m.add(sleeve.bend(torn))
    m.add(loft(Mat(0x080610), [((1.5, -3.2, 24.4), 6.6, 10.4), ((2.2, -2, 15), 0, 0)], 14, inside=True))
    m.add(tube(bone, [(2.0, -1.4, 17), (1.6, -1.2, 23), (1.3, -1.0, 26)], [1.0, 0.8, 1.2], 7))
    m.add(bony_hand(bone, (1.2, -1.0, 27), 1.12))
    return m


def thundercloud():
    """90 wide, puff over puff, flat and dark underneath. The color given: its lit top"""
    puffs = [(-27, -1, 0, 14), (26, -2, 2, 13), (-13, 6, 8, 16), (12, 7, -5, 18), (-2, 15, 0, 15), (-38, -5, -2, 9.5), (38, -6, 0, 9), (5, -1, 12, 14), (-7, -2, -11, 14), (21, 7, 9, 10),
             (-24, 10, -7, 10), (12, 18, 5, 9), (-13, 18, 5, 8.5), (30, 5, -7, 8), (-32, 6, 6, 7.5), (17, -2, 14, 8.5), (-18, -3, 14, 9)]
    c = Mat(None, tex='ramp')
    m = Mesh()
    for k, (x, y, z, r) in enumerate(puffs):
        m.add(ball(c, (r, r * 0.92, r), 9, 6, uv=(2, 1)), (x, y, z), (0, 40 * k, 0))
    # Without what is inside of another puff; its underside pressed flat
    deep = lambda p: any(math.dist(p, q[:3]) < q[3] * 0.86 for q in puffs)
    m.tris = [t for t in m.tris if not all(deep(p) for p, _ in t[2])]
    return m.bend(lambda x, y, z: (x, y if y > -8 else -8 + (y + 8) * 0.3, z))


def iron_ball():
    """Fifteen wide, the ring for its chain on top: cast in two halves, dents in it"""
    m = Mesh()
    iron = Mat(0x3c404a, shine=0x787c88)
    m.add(ball(iron, 7.5, 20, 13))
    m.add(lathe(iron, [(7.3, -0.6), (7.75, -0.45), (7.85, 0), (7.75, 0.45), (7.3, 0.6)], 28), (0, 0, 0), (90, 0, 0))
    m.add(lathe(STEEL, [(3.2, 6.4), (3.2, 7.4), (2.8, 7.8), (2.0, 8.2), (0, 8.5)], 14))
    for k in range(4):
        a = tau * k / 4 + 0.4
        m.add(lathe(STEEL, [(0.45, 0), (0.3, 0.35), (0, 0.42)], 7), (2.5 * sin(a), 7.75, 2.5 * cos(a)), (30 * cos(a), 0, -30 * sin(a)))
    m.add(torus(STEEL, 1.7, 0.46, 16, 7), (0, 9.7, 0), (90, 0, 0))
    return m


def chain_link():
    """Five units along z, lying flat"""
    pts = []
    for k in range(12):
        a = tau * k / 12
        pts.append((1.42 * sin(a), 0, 1.42 * cos(a) + (0.85 if cos(a) > 0.01 else -0.85 if cos(a) < -0.01 else 0)))
    m = Mesh()
    rings = []
    for k, p in enumerate(pts):
        ahead = norm(np.subtract(pts[(k + 1) % 12], pts[k - 1]))
        side = np.cross((0, 1, 0), ahead)
        rings.append([(tuple(np.array(p) + side * (0.42 * sin(tau * j / 5)) + np.array((0, 0.42 * cos(tau * j / 5), 0))), (0, 0)) for j in range(5)])
    for k in range(12):
        for j in range(5):
            m.quad(CHROME, rings[k][(j + 1) % 5], rings[k][j], rings[(k + 1) % 12][j], rings[(k + 1) % 12][(j + 1) % 5])
    return m


def shackle():
    """Around an ankle, its hinge behind, a lock in front"""
    m = Mesh()
    m.add(lathe(STEEL, [(4.35, -1.6), (4.7, -1.95), (5.0, -1.7), (5.0, 1.7), (4.7, 1.95), (4.35, 1.6)], 18))
    m.add(torus(IRON, 5.02, 0.34, 18, 6), (0, 1.35, 0))
    m.add(torus(IRON, 5.02, 0.34, 18, 6), (0, -1.35, 0))
    for k in range(8):
        a = tau * (k + 0.5) / 8
        if abs(cos(a)) < 0.93:
            m.add(dome(BRASS, 0.5, 0.5, 0.34, 7), (5.0 * sin(a), 0, 5.0 * cos(a)), (0, math.degrees(a), 0))
    # The lock: a brass body, a keyhole, its bow through the hasp
    m.add(box(IRON, 1.6, 2.2, 1.2, 0.2), (0, 0.9, 5.3))
    m.add(plate(BRASS, rounded_box(3.2, 3.2, 0.6), 1.5, 0.3), (0, -0.9, 6.2))
    m.add(flat(BLACK, [(0.42 * cos(tau * i / 9), 0.42 * sin(tau * i / 9)) for i in range(9)]), (0, -0.6, 7.0))
    m.add(flat(BLACK, [(-0.16, 0), (0.16, 0), (0.3, -1.2), (-0.3, -1.2)]), (0, -0.7, 7.0))
    m.add(tube(CHROME, [(-1.0, 0.5, 6.2), (-1.0, 1.7, 6.2), (-0.6, 2.4, 6.2), (0, 2.65, 6.2), (0.6, 2.4, 6.2), (1.0, 1.7, 6.2), (1.0, 0.5, 6.2)], 0.3, 7, up=(0, 0, 1)))
    m.add(lathe(STEEL, [(0, -2.5), (0.6, -2.4), (0.85, -2.0), (0.85, 2.0), (0.6, 2.4), (0, 2.5)], 10), (0, 0, -5.2))
    return m


def puppet_cross():
    """What a puppet hangs from: turned wood, brass where it is joined"""
    m = Mesh()
    w = Mat(0xb87838, 0x5c3010, 'wood')
    bar = lambda l, r: [((0, 0, -l), 0, 0), ((0, 0, -l + 1), r * 0.8, r * 0.7), ((0, 0, -l + 3), r * 1.25, r * 1.05), ((0, 0, -l + 5), r * 0.85, r * 0.75), ((0, 0, -l * 0.5), r * 1.05, r * 0.85), ((0, 0, 0), r * 1.3, r), ((0, 0, l * 0.5), r * 1.05, r * 0.85), ((0, 0, l - 5), r * 0.85, r * 0.75), ((0, 0, l - 3), r * 1.25, r * 1.05), ((0, 0, l - 1), r * 0.8, r * 0.7), ((0, 0, l), 0, 0)]
    m.add(loft(w, bar(38, 2.4), 8, uv=(1, 4)), (0, 0.6, 0), (0, 90, 0))
    m.add(loft(w, bar(26, 2.3), 8, uv=(1, 3)), (0, -1.4, -8))
    m.add(loft(w, bar(17, 1.9), 8, uv=(1, 2)), (0, 0.4, -22), (0, 90, 0))
    m.add(lathe(BRASS, [(3.4, 2.0), (3.4, 3.0), (2.4, 3.8), (2.4, 3.8), (1.4, 5.2), (1.9, 6.4), (0, 7.2)], 9))
    m.add(lathe(BRASS, [(2.2, 1.6), (2.2, 2.4), (0, 3.0)], 8), (0, 0, -22))
    for p in ((30, 0.6, 0), (-30, 0.6, 0), (14, 0.4, -22), (-14, 0.4, -22), (0, -1.4, 10)):
        m.add(torus(BRASS, 1.0, 0.35, 6, 3), (p[0], p[1] - 2.6, p[2]), (90, 0, 0))
    return m


def rift_orb():
    """The Rift Orb, 24 wide: a cut crystal (the color given) inside two brass rings"""
    m = Mesh()
    gem = lathe(Mat(None, shine=0xffffff, glow=True), [(0, -8.6), (5.6, -5.2), (8.4, 0), (5.6, 5.2), (0, 8.6)], 7)
    # Each of its faces for itself
    cut = Mesh()
    for i, (mat, g, c) in enumerate(gem.tris):
        cut.group = i
        cut.tri(mat, *c)
    m.add(cut)
    m.add(torus(GOLD, 11.4, 0.7, 18, 4), (0, 0, 0), (0, 0, 24))
    m.add(torus(GOLD, 11.4, 0.7, 18, 4), (0, 0, 0), (72, 0, 90))
    for s in (1, -1):
        m.add(ball(BRASS, 1.5, 7, 5), tuple(rotation((0, 0, 24)) @ np.array((0, 0, 11.4 * s))))
        m.add(ball(BRASS, 1.5, 7, 5), tuple(rotation((0, 0, 24)) @ np.array((11.4 * s, 0, 0))))
    return m


def clay_pot():
    """28 wide, 32 tall, standing at the origin: a painted band, a dark mouth"""
    m = Mesh()
    clay = Mat(0xc87848, 0x7c3c20, 'clay')
    m.add(lathe(clay, [(0, 0), (8, 0), (8, 0), (8.8, 1.2), (11.6, 6), (13.4, 11.4)], 14, uv=(3, 1)))
    m.add(lathe(Mat(0xf0dcb0, 0x9c3824, 'stripe'), [(13.4, 11.4), (14, 15), (13.6, 18.6)], 14, uv=(7, 0.5)))
    m.add(lathe(clay, [(13.6, 18.6), (11.8, 23), (8.4, 26.6), (7.2, 28.2), (7.2, 28.2), (9.0, 30.4), (9.2, 31.6), (8.4, 32), (6.8, 31), (6.4, 28)], 14, uv=(3, 1.5)))
    m.add(lathe(Mat(0x1c0c08), [(0, 26.5), (6.6, 28.4)], 10))
    return m


def grapnel():
    """A hook thrown into a wall, its point at the origin toward +z"""
    m = Mesh()
    m.add(lathe(GOLD, [(0, -12), (2.6, -11.4), (2.6, -8.6), (1.6, -8), (1.4, -2), (2.2, -1), (1.8, 1), (0, 9)], 8), (0, 0, 0), (90, 0, 0))
    for k in range(3):
        r = rotation((0, 0, 120 * k))
        m.add(loft(STEEL, [(tuple(r @ np.array(p)), a, a) for p, a in (((0, 1.4, -1.6), 1.1), ((0, 5.2, -1.0), 1.1), ((0, 8.0, -3.6), 0.9), ((0, 8.8, -7.6), 0.0))], 5, up=tuple(r @ np.array((0, 0, 1)))))
    m.add(torus(STEEL, 2.0, 0.6, 9, 4), (0, 0, -13.4), (0, 0, 90))
    return m


def flame():
    """A jet of fire, its root at the origin and its tip to -z, 5 around and 22 long; the color given: its outside"""
    m = Mesh()
    m.add(fire_shell(Mat(None, tex='ramp', glow=True, two=True), 5.2, 18, 6, 24, 0, True), (0, 0, 0), (-90, 0, 0))
    m.add(fire_shell(Mat(0xffa028, 0xff6010, 'ramp', glow=True, two=True), 4.5, 21, 5, 20, 1.7, True), (0, 0, 0), (-90, 0, 0))
    m.add(fire_shell(Mat(0xffe068, 0xffa020, 'ramp', glow=True, two=True), 3.6, 23, 4, 16, 0.6, True), (0, 0, 0), (-90, 0, 0))
    m.add(loft(Mat(0xffffff, 0xffe888, 'ramp', glow=True), [((0, 0, 1.4), 0, 0), ((0, 0, 1.0), 1.5, 1.5), ((0, 0, -0.6), 2.6, 2.6), ((0, 0, -4), 2.7, 2.7), ((0, 0, -9), 1.8, 1.8), ((0, 0, -17), 0, 0)], 12, uv=(0, 0.95)))
    # Sparks thrown ahead
    for x, y, z, s in ((2.6, 2.2, -17, 0.5), (-2.8, 0.6, -19.5, 0.42), (0.8, -3.0, -18, 0.45), (-1.4, 3.0, -21, 0.32)):
        m.add(ball(Mat(0xffe890, glow=True), (s, s, s * 2.4), 5, 4), (x, y, z))
    return m


def jaw():
    """Gigachad's, over Link's own, in his head's frame: wide at the corners, a square chin with a cleft"""
    m = Mesh()
    skin = Mat(0xf4cca4, 0xdcac84, 'clay')
    near = lambda k, at, wide: math.exp(-((k - at) / wide) ** 2)
    # From under it (h = 0) to the mouth (1): how far it goes to the sides and ahead
    rows = [(0.0, 0.0), (0.0, 0.62), (0.05, 0.86), (0.16, 0.97), (0.34, 1.0), (0.56, 0.985), (0.78, 0.95), (1.0, 0.95), (1.0, 0.0)]

    def sculpt(x, h, z):
        side = 336 + 40 * h
        px = x * side
        pz = z * (832 if z > 0 else 60)
        # Narrower toward the chin, its corners kept
        px *= mix(1.0, 0.60, smooth((pz - 330) / 470))
        front = smooth((pz - 600) / 200)
        chin = near(h, 0.34, 0.26)
        pz += front * chin * (46 * near(abs(px), 96, 70) - 26 * near(px, 0, 26))
        # In under the lip
        pz -= front * 34 * near(h, 0.80, 0.13)
        y = -250 + 292 * h + 70 * (1 - smooth(pz / 420)) * (1 - h)
        return px, y, pz

    half = lambda a, i: (abs(sin(a)) ** 3.4 + abs(cos(a)) ** 3.4) ** (-1 / 3.4)
    m.add(lathe(skin, [(r, h) for h, r in rows], 26, half, uv=(5, 1)).bend(sculpt))
    m.add(loft(Mat(0xc88468, shine=0x40241c), [((-150, 34, 790), 0, 0), ((-84, 20, 818), 26, 24), ((0, 14, 832), 28, 28), ((84, 20, 818), 26, 24), ((150, 42, 790), 0, 0)], 6, up=(0, 1, 0)))
    m.add(loft(Mat(0x5c2c20), [((-172, 48, 780), 0, 0), ((-80, 42, 826), 14, 9), ((0, 38, 842), 14, 9), ((80, 46, 826), 14, 9), ((180, 76, 774), 0, 0)], 4, up=(0, 1, 0)))
    return to_head(m)


def boulder():
    """A broken rock, 20 across, its middle at the origin"""
    return chipped(Mat(0xa89880, 0x484034, 'stone'), (12, 10, 10.8), 5, 14, 22, 14, uv=(3, 2), rough=0.035)


def wish_star():
    """A plump star, 30 across, facing +z, its points round and its middle raised; the color given: all of it"""
    m = Mesh()
    gold = Mat(None, shine=0xffffff)
    n = 40
    rim, mid = [], []
    for i in range(n):
        a = tau * i / n
        k = (1 + cos(5 * a)) / 2
        r = 7.0 + 8.4 * k ** 1.5
        rim.append((r * sin(a), r * cos(a)))
        mid.append((r * 0.62 * sin(a), r * 0.62 * cos(a)))
    for s in (1, -1):
        for i in range(n):
            j = (i + 1) % n
            a, b, c, d = ((*rim[i], 0), (0, 0)), ((*rim[j], 0), (0, 0)), ((*mid[j], 4.4 * s), (0, 0)), ((*mid[i], 4.4 * s), (0, 0))
            top = ((0, 0, 6.6 * s), (0, 0))
            if s > 0:
                m.quad(gold, a, d, c, b)
                m.tri(gold, d, top, c)
            else:
                m.quad(gold, a, b, c, d)
                m.tri(gold, d, c, top)
    return m


def fairy_wing():
    """A right one (+x), its root at the origin, 17 long: light between white veins, a bright rim"""
    m = Mesh()
    skin = Mat(None, tex='ramp', glow=True, two=True)
    white = Mat(0xffffff, glow=True, two=True)

    def edge(a):
        # An upper lobe and a lower one
        r = 17.4 * max(0.0, cos((a - 0.44) * 1.5)) ** 0.5 if a > 0.02 else 13.8 * max(0.0, cos((a + 0.34) * 2.6)) ** 0.5
        return max(r, 5) * cos(a), max(r, 5) * sin(a)
    n = 30
    line = [edge(mix(-0.62, 1.02, i / n)) for i in range(n + 1)]
    z = lambda x, y: 1.6 * sin(min(1, math.hypot(x, y) / 17) * math.pi)
    pt = lambda k, e: ((k * e[0], k * e[1], z(k * e[0], k * e[1])), (0, 0.05 + 0.9 * (1 - k)))
    for a, b in zip(line, line[1:]):
        m.tri(skin, pt(0, a), pt(0.55, a), pt(0.55, b))
        m.quad(skin, pt(0.55, a), pt(0.94, a), pt(0.94, b), pt(0.55, b))
        m.quad(white, pt(0.94, a), pt(1, a), pt(1, b), pt(0.94, b))
    # Pearls along its rim, larger toward the tips, and an eye in each lobe
    for k in range(9):
        e = edge(mix(-0.5, 0.94, k / 8))
        r = 0.42 + 0.3 * sin(pi * k / 8)
        for o in (0.3, -0.3):
            x, y = 0.87 * e[0], 0.87 * e[1]
            m.add(plate(white, [(r * cos(t * tau / 7), r * sin(t * tau / 7)) for t in range(7)], 0.08), (x, y, z(x, y) + o))
    deep = Mat(None, tex='ramp', glow=True, two=True)
    for a, l, r in ((0.6, 11.4, 2.1), (-0.32, 8.4, 1.5)):
        x, y = l * cos(a), l * sin(a)
        for o in (0.42, -0.42):
            c0 = ((x, y, z(x, y) + o), (0, 0.98))
            ring = [((x + r * 1.25 * cos(t * tau / 10) * cos(a) - r * sin(t * tau / 10) * sin(a), y + r * 1.25 * cos(t * tau / 10) * sin(a) + r * sin(t * tau / 10) * cos(a), z(x, y) + o), (0, 0.5)) for t in range(10)]
            for t in range(10):
                m.next().tri(deep, c0, ring[t], ring[(t + 1) % 10])
    # Its veins, each with branches, on both sides
    for a, l, forks in ((0.78, 15.4, (0.5, 0.72)), (0.42, 15.8, (0.42, 0.66)), (-0.3, 12, (0.6,))):
        for a, r0, r1, w in [(a, 0, l, 0.34)] + [(a, l * k, l * (k + 0.26), 0.16) for k in forks] + [(-a - 9, l * k, l * (k + 0.26), 0.16) for k in forks]:
            bent = 0.42
            if a < -8:
                a, bent = -a - 9, -0.42
            p = np.array((r0 * cos(a), r0 * sin(a)))
            to = a + bent if r0 else a
            q = p + (r1 - r0) * np.array((cos(to), sin(to)))
            s = np.array((-sin(to), cos(to))) * w
            # (In steps, as the wing is curved)
            n = 1 if r0 else 5
            at = lambda k, side: p + (q - p) * k / n + s * side * (1 - k / n)
            for k in range(n):
                for o in (0.25, -0.25):
                    c = [((float(x), float(y), z(x, y) + o), (0, 0)) for x, y in (at(k, 1), at(k, -1), at(k + 1, -1), at(k + 1, 1))]
                    m.next().tri(white, *c[:3])
                    if k < n - 1:
                        m.tri(white, c[0], c[2], c[3])
    return m


def antenna():
    """The Autopilot's, on Link's head: a puck, a sprung mast and a dish facing +z; its lamp at 0, 21, 0"""
    m = Mesh()
    m.add(lathe(RUBBER, [(4.6, -1), (5.0, 0.4), (4.4, 1.6), (4.4, 1.6), (2.4, 2.4), (2.0, 3.4), (0, 3.4)], 10))
    m.add(tube(CHROME, [(1.5 * sin(tau * i / 6), 3 + i * 0.28, 1.5 * cos(tau * i / 6)) for i in range(19)], 0.42, 3))
    m.add(tube(STEEL, [(0, 3, 0), (0, 12, 0), (0, 19.4, 0)], [0.8, 0.6, 0.5], 5, up=(0, 0, 1)))
    dish = Mesh()
    white = Mat(0xe8ecf4, 0x9098ac, 'bands')
    dish.add(lathe(white, [(0, 0), (3.4, 0.5), (5.8, 1.9), (7.4, 4.2), (7.4, 4.2), (7.0, 4.3), (7.0, 4.3), (5.4, 2.3), (3.2, 1.0), (0, 0.6)], 12, uv=(1, 1)))
    dish.add(tube(STEEL, [(0, 0.6, 0), (0, 5.6, 0)], [0.5, 0.35], 4, up=(0, 0, 1)))
    dish.add(ball(Mat(0xd83028, shine=0xffb0a0), 1.0, 6, 4), (0, 6, 0))
    m.add(dish, (0, 11.6, 0.6), (62, 0, 0))
    return m


def disc():
    """A flat round, 20 across, facing +z; the color given: all of it"""
    m = Mesh()
    m.add(lathe(Mat(None, glow=True), [(10, 0), (0, 0.01)], 32), (0, 0, 0), (90, 0, 0))
    return m


def bellows():
    """Accordion Link's: ten units of pleats from the origin up, red with brass corners, wide enough for his waist"""
    leather = Mat(0xb82030, 0x5c0c18, 'cloth')
    fold = Mat(0x701020)
    prof = []
    for i in range(5):
        y = 0.6 + i * 1.92
        prof += [(5.4, y, leather), (7.6, y + 0.96, fold)]
    prof += [(5.4, 10.2)]
    square = lambda a, i: 1 / max(abs(sin(a)), abs(cos(a))) ** 0.62
    m = lathe(leather, prof, 8, square, uv=(6, 6))
    for y in (0.0, 10.2):
        m.add(lathe(Mat(0xc89030, shine=0x907030), [(5.2, y - 0.5), (8.0, y - 0.5), (8.0, y - 0.5), (8.0, y + 0.5), (8.0, y + 0.5), (5.2, y + 0.5)], 8, square))
    # Its keys, on the right
    for i in range(5):
        m.add(ball(Mat(0xf8f0e0, shine=0x404048), (0.5, 0.6, 0.6), 6, 4), (7.9, 1.6 + i * 1.7, 0))
    return m


def puddle():
    """What is left of Puddle Link: 60 across, thick at its rim, lumps in it; the color given: all of it"""
    goo = Mat(None, shine=0x586058)
    edge = lambda a, i: 1 + (0.13 * sin(3 * a + 0.5) + 0.09 * sin(5 * a + 2) + 0.05 * sin(8 * a)) * (1 if i < 5 else 0.5)
    m = lathe(goo, [(29.4, 0), (30.8, 0.7), (30.6, 1.6), (28.5, 2.4), (22, 2.0), (13, 2.6), (5, 3.4), (0, 3.6)], 26, edge)
    for x, z, r in ((14, 9, 4.2), (-17, 4, 3.4), (4, -18, 3.8), (-7, 15, 2.6), (20, -9, 2.4), (-10, -11, 1.8), (9, 19, 1.5)):
        m.add(dome(goo, r, r, r * 0.66, 11).bend(lambda a, b, c: (a, c, -b)), (x, 1.8, z))
    # What ran off
    for a, d, r in ((0.6, 35, 1.9), (2.5, 34.6, 1.4), (4.4, 36, 1.6)):
        m.add(dome(goo, r, r * 1.3, r * 0.6, 9).bend(lambda x, y, z: (x, z, -y)), (d * cos(a), 0, d * sin(a)))
    return m


def link_cap():
    """His hat, empty, its opening at the origin and its tail to -z; the color given: its cloth"""
    c = Mat(None, 0x123c18, 'cloth')
    m = loft(c, [((0, 0, 0), 5.4, 5.6), ((0, 2.6, -0.6), 5.3, 5.4), ((0, 5.0, -2.4), 4.4, 4.2), ((0, 5.9, -6), 3.2, 3.0), ((0, 5.2, -10), 2.2, 2.0), ((0, 3.6, -14), 1.2, 1.1), ((0, 2.0, -17), 0, 0)], 10, up=(0, 0, 1), uv=(3, 3))
    m.add(loft(Mat(0x103014), [((0, 0.4, 0), 4.9, 5.1), ((0, 2.4, -0.6), 0, 0)], 10, up=(0, 0, 1), inside=True))
    m.add(torus(c, 5.4, 0.7, 12, 5))
    return m


def flesh_gag():
    """Hot Pants: flesh grown over Link's mouth and down his chin, in his head's frame"""
    skin = Mat(0xf0b098, 0xb05848, 'veins')
    m = Mesh()
    m.add(blob(skin, [(0, 0, 700, 190), (-190, 30, 620, 150), (190, 30, 620, 150), (-60, -110, 660, 140), (90, -120, 650, 130), (-330, 70, 460, 110), (330, 70, 460, 110)], 16, 9, uv=(4, 2), mid=(0, 0, 560)))
    # Fingers of it, holding on to his cheeks
    for s in (-1, 1):
        for k, (y0, y1) in enumerate(((120, 330), (60, 150), (-20, -60))):
            m.add(loft(skin, [((s * 300, y0, 560), 50, 44), ((s * 420, (y0 + y1) / 2, 460), 46, 38), ((s * 500, y1, 330), 36, 30), ((s * 530, y1 + 10, 260), 0, 0)], 6, uv=(1, 1)))
    return to_head(m)


def nose_pole():
    """Long Nose's, in Link's head's frame but from its root at the origin: a wooden nose 1000 long, rings along it, a leaf on a twig"""
    w = Mat(0xf0b070, 0xb87038, 'wood')
    m = loft(w, [((0, 0, -60), 74, 74), ((0, 6, 120), 60, 60), ((0, 0, 330), 54, 54), ((0, 6, 560), 50, 50), ((0, 2, 780), 48, 48), ((0, 0, 930), 60, 60), ((0, 0, 985), 48, 48), ((0, 0, 1000), 0, 0)], 8, uv=(2, 6))
    for z in (0, 240, 470, 700):
        m.add(torus(Mat(0xa86030), 58, 9, 8, 4), (0, 3, z), (90, 0, 0))
    m.add(tube(Mat(0x7c4c20), [(0, 40, 640), (30, 130, 652), (50, 190, 650)], [13, 11, 8], 5))
    leaf = Mat(0x58b030, 0x2c7018, 'veins', two=True)
    m.add(sheet(leaf, lambda u, v: (50 + (u - 0.5) * 120 * sin(pi * clamp(v * 0.95 + 0.03)), 190 + 130 * v, 650 + 30 * sin(pi * v) + 60 * abs(u - 0.5)), 2, 4))
    return to_head(m)


def beard():
    """Old Man Link's, in his head's frame: white, down to his chest, with its mustache and eyebrows"""
    h = Mat(0xf4f4f8, 0xa8a8b8, 'hair')
    m = Mesh()
    line = [((0, 40, 660), 330, 190), ((0, -140, 690), 370, 210), ((0, -380, 670), 330, 190), ((0, -640, 640), 250, 150), ((0, -880, 650), 140, 90), ((0, -1060, 680), 0, 0)]
    m.add(loft(h, line, 12, up=(0, 0, 1), uv=(5, 2), shape=lambda a, i: 1 + 0.07 * cos(6 * a + i)))
    # Up his cheeks to his ears
    m.both(loft(h, [((290, 10, 600), 120, 130), ((400, 130, 470), 90, 110), ((450, 270, 330), 60, 80), ((460, 370, 270), 0, 0)], 7, uv=(2, 1)))
    m.both(loft(h, [((6, 66, 800), 50, 46), ((110, 72, 800), 84, 60), ((230, 20, 756), 66, 48), ((330, -80, 700), 40, 30), ((390, -190, 660), 0, 0)], 7, up=(0, 0, 1), uv=(2, 2)))
    m.both(loft(h, [((60, 440, 735), 30, 34), ((170, 480, 735), 40, 46), ((290, 455, 690), 32, 40), ((400, 400, 640), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2)))
    return to_head(m)


def cane():
    """An old man's: its crook around the hand at the origin, 24 long, a rubber tip"""
    w = Mat(0x9c6030, 0x5c3414, 'wood')
    m = tube(w, [(0, -23.2, 0), (0, -14, 0.3), (0, -5, 0), (0, -0.6, 0), (0, 1.6, -0.8), (0, 2.5, -2.8), (0, 1.8, -4.9), (0, -0.4, -5.8), (0, -1.6, -5.6)], [0.75, 0.75, 0.8, 0.85, 0.9, 0.9, 0.85, 0.8, 0.7], 7, up=(1, 0, 0), uv=(1, 5), closed=(True, True))
    m.add(lathe(RUBBER, [(0, 0), (1.1, 0), (1.1, 0), (1.0, 1.5), (1.0, 1.5), (0.7, 1.7)], 7), (0, -24, 0))
    m.add(torus(Mat(0xd0a040, shine=0x807030), 0.95, 0.3, 8, 4), (0, -3.4, 0))
    return m


def pacifier():
    """Baby Link's, in his head's frame: a shield with two holes to breathe, a button with a heart, a ring in a hinge"""
    m = Mesh()
    blue = Mat(0x4ca8f0, shine=0x90c0ff)
    bean = lambda a, i: 1 + 0.15 * cos(2 * a)
    m.add(lathe(blue, [(0, -14), (142, -14), (168, -4), (174, 8), (160, 20), (120, 22), (92, 12), (0, 10)], 24, bean), (0, 10, 800), (90, 0, 90))
    m.both(lathe(Mat(0x183058), [(24, 0), (0, 0.5)], 10), (0, 116, 812), (90, 0, 0))
    m.add(lathe(Mat(0x183058), [(24, 0), (0, 0.5)], 10), (0, -96, 812), (90, 0, 0))
    m.add(lathe(Mat(0xfff8ec, shine=0x606060), [(74, 0), (76, 16), (66, 34), (40, 42), (0, 44)], 18), (0, 10, 808), (90, 0, 0))
    heart = [(x * 0.9, y * 0.9) for x, y in ((0, -26), (22, -4), (28, 12), (20, 24), (8, 24), (0, 14), (-8, 24), (-20, 24), (-28, 12), (-22, -4))]
    m.add(plate(Mat(0xf04870, shine=0x806070), heart, 14, 4), (0, 26, 852))
    ring = Mat(0xffd040, shine=0x90805c)
    m.add(torus(ring, 100, 17, 24, 8), (0, -112, 868), (104, 0, 0))
    m.add(loft(blue, [((-34, -26, 850), 15, 17), ((34, -26, 850), 15, 17)], 10, closed=(True, True)))
    return to_head(m)


def snowball():
    """Snowball Link's, 20 across, its middle at the origin: packed snow, lumps, grass and a twig caught in it"""
    snow = Mat(0xffffff, 0xa8c4e4, 'ramp')
    bump = lambda a, i: 1 + 0.07 * (soft_noise(a / tau, i / 8, 4, 3) - 0.5) * (1 if 0 < i < 8 else 0)
    m = ball(snow, 10, 14, 8, uv=(4, 1), shape=bump)
    for x, y, z, r in ((6, 5, 5, 3.4), (-7, 2, 5, 3), (2, -7, 5.4, 3), (-3, 6, -6.4, 3.6), (7, -3, -5, 3.2), (-6, -5, -5, 3)):
        m.add(ball(Mat(0xf4f8ff, 0xb8d0ec, 'ramp'), r, 7, 4), (x, y, z))
    m.add(tube(Mat(0x6c4824), [(3, 8, 4), (4.6, 11.5, 6), (4, 14, 8)], [0.55, 0.4, 0.25], 4))
    m.add(tube(Mat(0x6c4824), [(4.6, 11.4, 6), (6.6, 12.6, 6)], [0.35, 0.2], 4))
    for a, b in ((-8, 4), (-6, -7), (8, 1)):
        m.add(ball(Mat(0x589038), (1.3, 0.4, 0.8), 5, 3), (a, b, 5.6 if a < 0 else 6), (30, 0, a * 9))
    return m


def stilt():
    """The foot's place at the origin: a turned pole 47 down to the ground and 32 up along his leg, a step, a strap"""
    w = Mat(0xc08a4c, 0x7c4c20, 'wood')
    m = lathe(w, [(0, -47), (1.7, -47), (1.9, -45), (1.5, -43), (1.5, -20), (1.7, -4), (1.6, 14), (1.3, 31), (0, 32)], 7, uv=(1, 8)).bend(lambda x, y, z: (x + 3.6, y, z))
    m.add(plate(w, [(-4, -2.6), (5, -4.6), (5, 0), (-4, 0)], 6.5, 0.5, uv=0.12), (0.6, -0.2, 0.8))
    m.add(lathe(RUBBER, [(2.1, -48), (2.3, -45.6), (2.3, -45.6), (0, -45)], 7).bend(lambda x, y, z: (x + 3.6, y, z)))
    red = Mat(0xc03028, 0x781810, 'cloth')
    for y in (6, 21):
        m.add(lathe(red, [(4.4, y), (4.7, y + 0.8), (4.4, y + 2)], 8), (0, 0, 0))
        m.add(lathe(red, [(2.0, y), (2.2, y + 0.8), (2.0, y + 2)], 6), (3.6, 0, 0))
    m.add(lathe(BRASS, [(1.75, -26), (2.0, -25.5), (2.0, -24), (1.75, -23.5)], 7), (3.6, 0, 0))
    return m


def crate():
    """A wooden box ten wide standing at the origin, its corners in iron"""
    w = Mat(0xb88048, 0x70441c, 'wood')
    dark = Mat(0x8c5c2c, 0x503010, 'wood')
    m = box(w, 9.4, 9.4, 9.4, uv=0.12).bend(lambda x, y, z: (x, y + 5, z))
    for a in range(4):
        side = Mesh()
        for y in (1, 9):
            side.add(box(dark, 10, 2, 0.8, uv=0.12), (0, y, 4.8))
        side.add(box(dark, 1.8, 9.6, 0.7, uv=0.12), (0, 5, 4.75), (0, 0, 45))
        side.add(ball(IRON, 0.55, 5, 3), (4.1, 1, 5.2)).add(ball(IRON, 0.55, 5, 3), (-4.1, 9, 5.2))
        m.add(side, (0, 0, 0), (0, 90 * a, 0))
    return m


def bedroll():
    """A rolled blanket across the back, tied twice, its underside at the origin"""
    c = Mat(0x4870b0, 0x283c70, 'stripe')
    m = Mesh()
    roll = lathe(c, [(3.3, -8), (3.6, -7.2), (3.6, 7.2), (3.3, 8)], 12, uv=(1, 3))
    for y, s in ((-8, -1), (8, 1)):
        for k, r in enumerate((3.3, 2.4, 1.5, 0.7)):
            roll.add(lathe(Mat(0xd8c8a0 if k & 1 else 0x5880c0), [(r, y + s * 0.05 * k), (0, y + s * (0.05 * k + 0.25))][::s], 10))
    m.add(roll, (0, 3.4, 0), (0, 0, 90))
    for x in (-4.5, 4.5):
        m.add(torus(Mat(0x7c4c24), 3.75, 0.4, 12, 4), (x, 3.4, 0), (0, 0, 90))
        m.add(box(BRASS, 1.2, 1.4, 0.5, 0.2), (x, 3.6, 4.0))
    return m


def chest():
    """A small treasure chest, 14 wide, standing at the origin"""
    w = Mat(0x9c5828, 0x582c10, 'wood')
    m = box(w, 13, 6, 9, 0.2, uv=0.12).bend(lambda x, y, z: (x, y + 3, z))
    arc = [(4.5 * cos(pi * k / 6), 6 + 3.6 * sin(pi * k / 6)) for k in range(7)]
    m.add(plate(w, arc, 13, 0.2, uv=0.12), (0, 0, 0), (0, 90, 0))
    band = [(4.9 * cos(pi * k / 6), 5.8 + 4.0 * sin(pi * k / 6)) for k in range(7)]
    for x in (-5.2, 0, 5.2):
        m.add(plate(GOLD, band, 1.5, 0.2), (x, 0, 0), (0, 90, 0))
        m.add(box(GOLD, 1.5, 6, 9.8, 0.2), (x, 3, 0))
    m.add(box(BRASS, 2.8, 3.2, 1.0, 0.4), (0, 5.6, 5.0))
    m.add(box(BLACK, 0.7, 1.4, 0.4, 0.1), (0, 5.4, 5.5))
    return m


def lantern():
    """Eight tall, standing at the origin: glass and a flame in brass, a ring to carry it by"""
    m = lathe(BRASS, [(2.6, 0), (3, 0.4), (3, 1.2), (3, 1.2), (2.4, 1.6)], 8, closed=(True, False))
    m.add(lathe(Mat(0xffd070, glow=True), [(2.2, 1.6), (2.7, 3.2), (2.4, 5.2)], 8))
    for k in range(4):
        m.add(tube(BRASS, [(0, 1.4, 2.7), (0, 3.2, 3.1), (0, 5.4, 2.7)], 0.28, 4), (0, 0, 0), (0, 90 * k + 45, 0))
    m.add(lathe(BRASS, [(2.8, 5.2), (3, 5.6), (1.4, 7.2), (1.0, 7.2), (0.7, 8), (0, 8.1)], 8))
    m.add(torus(IRON, 1.5, 0.22, 10, 4), (0, 9.3, 0), (90, 0, 0))
    return m


def paper_plane():
    """A dart folded from a sheet of green paper, 40 long, facing +z: creases, a drawn face on its nose"""
    top = Mat(0x58b858, 0x3c8c40, 'card', two=True)
    wing = Mat(0x68c860, 0x449848, 'card', two=True)
    keel = Mat(0x3c8840, two=True)
    white = Mat(0xf4f4e8, two=True)
    m = Mesh()
    nose, tail = (0, 1.6, 21), -17
    for s in (-1, 1):
        a, b, c, d = nose, (s * 1.0, 1.0, tail), (s * 7.5, 2.4, tail), (s * 16, 5.0, tail + 1)
        t = lambda p: (p[0] / 16, p[2] / 16)
        m.tri(top, (a, t(a)), (c, t(c)), (b, t(b)))
        m.next()
        m.tri(wing, (a, t(a)), (d, t(d)), (c, t(c)))
        m.next()
        m.tri(keel, (a, t(a)), ((0, -5.5, tail + 4), (0, 1)), (b, t(b)))
        m.next()
        # The sheet's white edge, turned over at the back
        e, f = (s * 14.4, 4.7, tail + 4), (s * 7.2, 2.6, tail + 3)
        m.tri(white, (d, (0, 0)), (e, (0, 1)), (f, (1, 1)))
        m.tri(white, (d, (0, 0)), (f, (1, 1)), (c, (1, 0)))
        m.next()
        m.add(ball(BLACK, (0.5, 0.35, 0.8), 6, 4), (s * 1.25, 2.4, 11.5))
        m.add(loft(Mat(0xf0d060), [((s * 0.5, 2.15, 15.5), 0.8, 0.25), ((s * 2.2, 2.3, 11.8), 0.7, 0.2), ((s * 3.0, 2.3, 8.6), 0, 0)], 4))
    return m


def office_chair():
    """Its wheels at the origin's height, the seat 20 up, facing +z: five feet on casters, a gas spring, a stitched back, armrests"""
    cloth_ = Mat(0x3c4458, 0x20242f, 'leather')
    m = Mesh()
    for k in range(5):
        a = tau * k / 5 + 0.3
        r = lambda d, y: (sin(a) * d, y, cos(a) * d)
        m.add(loft(IRON, [(r(0, 4.4), 1.6, 1.2), (r(6, 3.9), 1.2, 0.9), (r(11, 3.4), 0.9, 0.7), (r(11.6, 3.3), 0, 0)], 5))
        m.add(lathe(RUBBER, [(0, -0.8), (1.5, -0.8), (1.5, -0.8), (1.5, 0.8), (1.5, 0.8), (0, 0.8)], 8), r(10.8, 1.5), (90, math.degrees(a) + 40, 0))
    m.add(lathe(CHROME, [(1.9, 3.6), (1.9, 9), (1.9, 9), (1.2, 9), (1.2, 16.5)], 8))
    m.add(loft(cloth_, [((0, 18.2, -8.5), 0, 0), ((0, 18.2, -8), 7.8, 1.6), ((0, 18.0, 0), 9.4, 2.0), ((0, 18.2, 7), 8.8, 1.8), ((0, 17.6, 9.4), 6.0, 1.1), ((0, 17.2, 10), 0, 0)], 10, uv=(3, 2)))
    back = loft(cloth_, [((0, 25, -10.5), 0, 0), ((0, 25.6, -10.5), 6.5, 1.2), ((0, 32, -10), 8.6, 1.7), ((0, 39, -10.6), 8.2, 1.6), ((0, 44, -11.6), 6, 1.2), ((0, 45, -11.8), 0, 0)], 10, up=(0, 0, 1), uv=(3, 2))
    m.add(back)
    m.add(tube(IRON, [(0, 17, -6), (0, 16.6, -11.5), (0, 24, -13.2), (0, 33, -12)], [1.0, 1.1, 1.1, 0.9], 6, up=(1, 0, 0)))
    m.both(tube(IRON, [(8.5, 17.4, -2), (11.4, 18, -2), (11.6, 25, -2)], 0.7, 5, up=(0, 0, 1)))
    m.both(loft(RUBBER, [((11.6, 25.6, -6), 0.9, 0.6), ((11.6, 25.8, -5), 1.4, 0.8), ((11.4, 25.8, 4), 1.3, 0.8), ((11.2, 25.4, 5.6), 0, 0)], 6))
    return m


def bucket():
    """Upside down over Link's head, in his head's frame: dented iron, two hoops, its handle hanging, a slit"""
    iron = Mat(0x8c949c, 0x50565e, 'worn')
    m = Mesh()
    dent = lambda a, i: 1 + 0.03 * sin(3 * a + i) - 0.05 * math.exp(-((a - 2.2) / 0.4) ** 2)
    m.add(lathe(iron, [(760, -330), (735, -120), (690, 180), (655, 430), (610, 760), (560, 1160), (560, 1160), (520, 1190), (0, 1180)], 14, dent, uv=(5, 3)), (0, 0, 260))
    for r, y in ((772, -330), (700, 160), (590, 930)):
        m.add(torus(STEEL, r, 26, 14, 4), (0, y, 260))
    m.add(sheet(Mat(0x08080c), lambda u, v: (sin((0.5 - u) * -1.5) * 712, 380 - 120 * v, 260 + cos((0.5 - u) * 1.5) * 722), 6, 1))
    m.add(tube(IRON, [(-770, -240, 260), (-660, -420, 560), (-300, -520, 860), (300, -520, 860), (660, -420, 560), (770, -240, 260)], 22, 5))
    m.both(ball(IRON, (40, 60, 60), 6, 4), (765, -240, 260))
    return to_head(m)


def great_pot():
    """Stuck in a Pot: from Link's ankles (the origin) to his chin, 40 tall and 36 wide, painted bands, a rolled rim, a chip"""
    clay = Mat(0xc87440, 0x90481c, 'clay')
    band = Mat(0xe8d0a0, 0xa06038, 'bands')
    blue = Mat(0x3c5c98, 0x283c68, 'cloth')
    m = lathe(clay, [(9.5, 0.6), (12.5, 0, clay), (15.5, 7, clay), (18, 16, band), (18.2, 20, blue), (17.6, 24, clay), (14.8, 31, clay), (10.6, 36, clay), (9.2, 38, clay), (10.8, 39.2, clay), (11.2, 40.4, clay), (10, 41.2, Mat(0x5c2c10)), (7.6, 40.2, Mat(0x5c2c10)), (6.6, 36)], 14, uv=(4, 3))
    m.both(tube(clay, [(16.6, 27.5, 0), (20.4, 29.5, 0), (20, 33.6, 0), (14, 34.4, 0), (11.6, 34, 0)], [1.5, 1.4, 1.3, 1.2, 1.4], 6, up=(0, 0, 1)))
    # A crack down its front
    m.add(tube(Mat(0x481c08), [(-3, 34, 12.8), (-1.6, 30.6, 15.0), (-3.2, 28, 16.1), (-1.8, 25, 17.3)], [0.4, 0.45, 0.4, 0.05], 4, up=(0, 0, 1)))
    return m


def stake():
    """Rubber Band's: a post driven into the ground, 34 tall, the band's groove at 26; the origin at the ground"""
    w = Mat(0xa87844, 0x5c3818, 'wood')
    m = lathe(w, [(5, -4), (5.6, 2), (5.0, 12), (4.7, 22), (4.7, 22), (3.4, 23.5), (3.4, 28), (4.7, 29.5), (4.7, 29.5), (5.0, 33), (4, 34.5), (0, 35)], 9, lambda a, i: 1 + 0.05 * sin(3 * a + i), uv=(2, 3))
    for y in (6, 19):
        m.add(lathe(IRON, [(5.4, y), (5.9, y + 0.4), (5.9, y + 1.8), (5.4, y + 2.2)], 9))
    for a in range(5):
        m.add(ball(Mat(0x7c6040, 0x50381c, 'cloth'), (3.2, 1.8, 2.6), 6, 3), (sin(a * 1.26) * 6.5, 0.6, cos(a * 1.26) * 6.5), (0, a * 50, 0))
    return m


def belt():
    """Around Link's waist, a ring behind for a band or a chain: stitched leather, a buckle with its tongue, the end put through a loop"""
    hide = Mat(0x84502a, 0x442410, 'leather')
    round_ = lambda a, i: 1 - 0.14 * abs(cos(a)) ** 1.5
    m = lathe(hide, [(7.3, -1.35), (7.7, -1.35), (7.95, -1.05), (7.95, 1.05), (7.7, 1.35), (7.3, 1.35)], 24, round_, uv=(7, 1))
    for y in (-0.82, 0.82):
        m.add(lathe(Mat(0xd8b070), [(7.93, y - 0.1), (8.06, y), (7.93, y + 0.1)], 24, round_))
    for o, i, z in ((((-2.1, -2.0), (2.1, -2.0), (2.1, 2.0), (-2.1, 2.0)), ((-1.2, -1.15), (1.2, -1.15), (1.2, 1.15), (-1.2, 1.15)), 7.3),):
        for k in range(4):
            a, b, c, d = o[k], o[(k + 1) % 4], i[(k + 1) % 4], i[k]
            m.add(plate(BRASS, [a, b, c, d], 0.9, 0.22), (0, 0, z))
    m.add(tube(CHROME, [(-1.7, 0, 7.5), (0, 0.1, 8.0), (1.9, 0, 7.9)], [0.3, 0.28, 0.2], 6, closed=(True, True)))
    m.add(box(hide, 1.2, 3.3, 0.7, 0.2), (4.0, 0, 6.5), (0, 32, 0))
    # A plate riveted on behind, an eye on it, the ring in that
    m.add(box(STEEL, 4.4, 2.3, 0.7, 0.25), (0, 0, -7.1))
    for x in (-1.6, 1.6):
        m.add(ball(BRASS, 0.42, 8, 4), (x, 0, -7.5))
    m.add(torus(STEEL, 0.75, 0.26, 10, 5), (0, 0, -7.9), (0, 0, 90))
    m.add(torus(CHROME, 1.75, 0.36, 18, 7), (0, -1.3, -8.4), (76, 0, 0))
    return m


def golf_hole():
    """Golf Link's cup, 24 around, lying at the origin: cut grass, a white rim, dark inside, the flag's stick"""
    green = Mat(0x58b040, 0x3c8428, 'leaves')
    m = lathe(green, [(33, 0), (31, 1.2), (24.5, 1.5), (24.5, 1.5, Mat(0xf8f8f0)), (22.5, 1.7, Mat(0xc8c8c0)), (21.5, 0.6, Mat(0x101408)), (0, 0.5)], 18, lambda a, i: 1 + (0.05 * sin(5 * a) if i < 2 else 0), uv=(6, 1))
    m.add(lathe(Mat(0xf0f0f0, 0xd03028, 'bands'), [(0.9, 0), (0.9, 76), (0, 77)], 6, uv=(1, 3)))
    m.add(ball(GOLD, 1.8, 7, 4), (0, 78, 0))
    return m


def golf_flag():
    """The flag on it, from the stick (the origin's line) to +x, 76 up: three gold triangles on red"""
    c, gold = Mat(0xe03028, 0xa01c18, 'cloth', two=True), Mat(0xffd848, 0xd89820, 'ramp', two=True)
    f = lambda u, v: (0.8 + 25 * u, 75 - v * 17 * (1 - u) - 8.5 * u, 2.4 * sin(u * 5.5) * u)
    m = sheet(c, f, 8, 3, uv=(2, 1))
    for x, y in ((8.4, 67.9), (6.2, 64.2), (10.6, 64.2)):
        for side in (0.3, -0.3):
            p = [(x + dx, y + dy) for dx, dy in ((-2.1, 0), (2.1, 0), (0, 3.6))]
            q = [((px, py, f((px - 0.8) / 25, 0)[2] + side), (0, 0.8 if py == y else 0)) for px, py in p]
            m.next().tri(gold, *(q if side > 0 else q[::-1]))
    return m


def golf_ball():
    """Golf Link himself, 26 across: dimples, his eyes and his cap"""
    white = Mat(0xffffff, 0xb0b8c4, 'dimples')
    m = ball(white, 13, 16, 11, uv=(4, 2)).bend(lambda x, y, z: (x, y if y < 5.5 else 5.5 + (y - 5.5) * 0.3, z))
    m.both(ball(Mat(0xffffff, shine=0x101010), (2.7, 3.7, 1.2), 10, 5), (4, 2, 11.9), (0, 18, 0))
    m.both(ball(Mat(0x2860c0, shine=0x607890), (1.6, 2.5, 0.8), 8, 4), (4.0, 1.7, 13.0), (0, 18, 0))
    m.both(ball(BLACK, (0.8, 1.4, 0.5), 6, 3), (4.0, 1.7, 13.6), (0, 18, 0))
    m.both(ball(Mat(0xffffff, glow=True), (0.55, 0.75, 0.4), 5, 3), (3.6, 2.9, 13.9), (0, 18, 0))
    m.both(loft(Mat(0xb88020), [((1.6, 5.6, 13.0), 0, 0), ((4.2, 6.6, 12.6), 0.7, 0.5), ((6.8, 5.4, 11.2), 0, 0)], 6, up=(0, 0, 1)))
    m.add(ball(Mat(0xf0c098, shine=0x282018), (1.5, 1.3, 1.7), 8, 5), (0, -1.4, 13.0))
    m.add(tube(Mat(0x803020), [(-3.0, -4.4, 12.0), (-1.4, -5.8, 11.9), (0.2, -6.2, 11.7), (1.8, -5.7, 11.9), (3.4, -4.1, 12.0)], [0.2, 0.5, 0.55, 0.5, 0.2], 6))
    m.both(ball(Mat(0xf0a090), (1.5, 1.0, 0.5), 6, 3), (6.6, -2.8, 10.8), (0, 32, 0))
    cap = Mat(0x34a04c, 0x145020, 'cloth')
    m.add(loft(cap, [((0, 5.5, 0), 12.6, 12.6), ((0, 9.5, -0.8), 11.8, 12.0), ((0, 13.0, -2.4), 9.6, 9.6), ((0, 15.2, -5.4), 7.0, 6.8), ((0, 15.0, -9.6), 4.8, 4.6), ((0, 12.6, -14.6), 2.8, 2.6), ((0, 8.4, -18.5), 0, 0)], 13, up=(0, 0, 1), uv=(4, 3)))
    m.add(torus(cap, 12.4, 1.2, 16, 5), (0, 5.7, 0))
    # His hair, out under it
    for a in (-0.85, -0.45, 0.05, 0.4, 0.74):
        m.add(loft(Mat(0xffd860, 0xb07818, 'hair'), [((sin(a) * 11.6, 6, cos(a) * 11.6), 2.2, 1.2), ((sin(a) * 13.0, 4.4, cos(a) * 13.0), 1.9, 1.0), ((sin(a) * 13.3 + 0.5, 2.9, cos(a) * 13.3), 1.0, 0.6), ((sin(a) * 13.2 + 1.2, 1.4, cos(a) * 13.2), 0, 0)], 5))
    return m


def patch(mat, rim, stitch):
    """A tile of the Patchwork Floor, 98 across, 3 thick: a cushion sewn to its neighbors"""
    m = Mesh()
    m.add(sheet(mat, lambda u, v: (-47 + 94 * u, 2.6 + 0.8 * sin(pi * u) * sin(pi * v), -47 + 94 * v), 3, 3, uv=(3, 3)))
    for a in range(4):
        side = Mesh()
        side.add(sheet(rim, lambda u, v: (-49 + 98 * u + (2 - 4 * u) * (1 - v), 2.6 * (1 - v) - 0.8 * v, 47 + 2 * v), 1, 1))
        for k in range(5):
            side.add(sheet(stitch, lambda u, v: (-40 + 18 * k + 9 * u, 3.4, 42.4 + 2.2 * v), 1, 1))
        m.add(side, (0, 0, 0), (0, 90 * a, 0))
    return m


def tile_ice():
    """Patchwork Floor: ice, 98 across, lying at the origin, its cracks and a snowflake"""
    m = patch(Mat(0x90d8f8, shine=0x6c6048), Mat(0x5090c8), Mat(0xffffff))
    white = Mat(0xf0fcff, glow=True)
    for k in range(3):
        m.add(box(white, 40, 2.6, 0.8), (0, 3.8, 0), (90, 60 * k, 0))
    for k in range(6):
        for s in (-1, 1):
            m.add(box(white, 9, 2.0, 0.8), (cos(k * pi / 3) * 14 + cos(k * pi / 3 + s * 0.8) * 4, 3.8, -sin(k * pi / 3) * 14 - sin(k * pi / 3 + s * 0.8) * 4), (90, math.degrees(k * pi / 3 + s * 0.8), 0))
    return m


def tile_mud():
    """Patchwork Floor: mud, 98 across, lying at the origin, bubbles and a lost shoe's print"""
    m = patch(Mat(0x7c5830, 0x4c3418, 'stone'), Mat(0x503818), Mat(0xc8a868))
    wet = Mat(0x68482a, shine=0x584838)
    for x, z, r in ((-22, 16, 8), (18, 24, 5.5), (28, -20, 7), (-14, -26, 5), (4, -4, 9), (-33, -10, 4)):
        m.add(ball(wet, (r, r * 0.5, r), 9, 4), (x, 3, z))
    return m


def tile_spring():
    """Patchwork Floor: a trampoline, 98 across, lying at the origin, a target on it"""
    m = patch(Mat(0x40b860, 0x2c8c44, 'cloth'), Mat(0x207038), Mat(0xf8f0a0))
    for r, c in ((30, 0xf8d030), (21, 0xf0f0e8), (12, 0xf04838)):
        m.add(lathe(Mat(c), [(r, 3.2), (r - 1, 4.6 + (30 - r) * 0.05), (0, 4.8 + (30 - r) * 0.05)], 14))
    return m


def tile_speed():
    """Patchwork Floor: speed, 98 across, lying at the origin, its arrows ahead"""
    m = patch(Mat(0xf07028, 0xc84c18, 'stripe'), Mat(0x90300c), Mat(0xfff0c0))
    for k, c in enumerate((0xffb020, 0xffd830, 0xfff880)):
        y = -26 + 20 * k
        m.add(plate(Mat(c, glow=True), [(-22, y - 10), (0, y + 4), (22, y - 10), (22, y), (0, y + 14), (-22, y)], 1.8, 0.4), (0, 4.4, 0), (-90, 0, 0))
    return m


def big_cannon():
    """Grand Entrance's, on wheels, its barrel over the origin aimed up along +z: wide enough for Link, a star on it"""
    red = Mat(0xc82c28, shine=0x704038)
    barrel = Mesh()
    barrel.add(lathe(red, [(0, -26), (9, -25), (15, -21), (17, -14), (17, -14, GOLD), (18.4, -12.5, GOLD), (17, -11), (17, -11, red), (15.5, 10), (15.2, 24), (15.2, 24, GOLD), (18, 26, GOLD), (18.6, 30, GOLD), (17, 33, GOLD), (13.6, 33, Mat(0x201010)), (13.2, 20, Mat(0x100808)), (0, 6)], 14, uv=(4, 1)))
    barrel.add(ball(GOLD, 3.6, 8, 5), (0, -28, 0))
    star = [((5.6 if k % 2 == 0 else 2.4) * -sin(pi * k / 5), (5.6 if k % 2 == 0 else 2.4) * cos(pi * k / 5)) for k in range(10)]
    m = Mesh()
    m.both(plate(GOLD, star, 1.6, 0.4), (16.6, 4, 0), (0, 90, 0))
    barrel.add(m)
    out = Mesh()
    out.add(barrel, (0, 27, 2), (50, 0, 0))
    w = Mat(0x8c5428, 0x502c10, 'wood')
    for s in (-1, 1):
        out.add(plate(w, [(-24, 5), (15, 5), (16, 24), (2, 31), (-6, 22), (-24, 12)], 4, 0.6, uv=0.06), (s * 19.5, 0, 0), (0, -90, 0))
        wheel = Mesh()
        wheel.add(torus(w, 12, 2.2, 12, 4), (0, 0, 0), (90, 0, 0))
        for k in range(3):
            wheel.add(box(w, 23, 2.4, 1.8), (0, 0, 0), (0, 0, 60 * k))
        wheel.add(ball(GOLD, (3.2, 3.2, 2.6), 7, 3))
        out.add(wheel, (s * 25, 14, 4), (0, 90, 0))
    return out


def windup_key():
    """Wind-Up Link's, its stem from the origin to -z: a brass butterfly key, 22 wide"""
    m = lathe(BRASS, [(1.7, 0), (1.7, 9), (2.4, 9.4), (2.4, 11.4), (1.6, 12), (1.6, 15), (0, 15.4)], 8)
    m = Mesh().add(m, (0, 0, 1), (-90, 0, 0))
    m.both(torus(BRASS, 4.4, 1.5, 12, 5).bend(lambda x, y, z: (x * 1.15 + 5.9, y, z)), (0, 0, -13), (90, 0, 0))
    return m


def ring_post():
    """Cage Match: a corner post, 58 tall, its cushion toward -z (the ring's middle), a brass ball on top"""
    m = lathe(IRON, [(6.5, 0), (6.5, 2), (6.5, 2), (3.2, 4), (3.0, 55), (4.2, 56), (4.2, 57.5), (0, 58)], 9)
    m.add(ball(GOLD, 3.4, 9, 6), (0, 61, 0))
    pad = Mat(0xd02c2c, 0x7c1414, 'cloth')
    m.add(loft(pad, [((0, 10, -4.6), 3.4, 2.2), ((0, 12, -4.8), 4.6, 3.2), ((0, 32, -4.8), 4.8, 3.4), ((0, 52, -4.8), 4.6, 3.2), ((0, 54, -4.6), 3.4, 2.2)], 8, up=(0, 0, 1), uv=(3, 2), closed=(True, True)))
    for y in (16, 33, 50):
        m.add(torus(CHROME, 3.6, 0.9, 9, 4), (0, y, 0))
    return m


def parachute():
    """Reinforcements: from the shoulders it hangs at (the origin) up its lines to a striped canopy, 62 wide"""
    a, b = Mat(0xf4f0e4, 0xc8c0b0, 'cloth', two=True), Mat(0xe04030, 0xa02418, 'cloth', two=True)
    m = Mesh()
    prof = [(31, 44), (29.5, 50), (24, 57.5), (14, 62.5), (4, 64)]
    n = 10
    for k in range(n):
        a0, a1 = tau * k / n, tau * (k + 1) / n
        mid = (a0 + a1) / 2

        def f(u, v, a0=a0, a1=a1):
            i = min(len(prof) - 2, int(v * (len(prof) - 1)))
            t = v * (len(prof) - 1) - i
            r, y = mix(prof[i][0], prof[i + 1][0], t), mix(prof[i][1], prof[i + 1][1], t)
            puff = 1 + 0.05 * sin(pi * u) * (1 - v)
            an = mix(a0, a1, u)
            return (r * puff * sin(an), y + (3.0 * sin(pi * u) if v < 0.01 else 0), r * puff * cos(an))
        m.add(sheet(a if k & 1 else b, lambda u, v: f(u, 1 - v), 2, 4, uv=(1, 1)))
        if k % 2 == 0:
            m.add(tube(Mat(0xd8d0c0), [(30.5 * sin(a0), 44, 30.5 * cos(a0)), (2 * sin(a0), 3, 2 * cos(a0))], 0.35, 3))
    m.add(torus(Mat(0x7c4c24), 2.4, 0.8, 8, 4), (0, 2.4, 0))
    return m


def dirt_mound():
    """Burrowers: earth pushed up, 46 across, 17 high, stones and a root in it, at the origin"""
    d = Mat(0x8c6034, 0x5c3c1c, 'stone')
    lump = lambda a, i: 1 + 0.16 * (soft_noise(a / tau, i / 6, 5, 8) - 0.5) + 0.05 * sin(5 * a + i)
    m = lathe(d, [(23, -1), (19.5, 3.4), (14.5, 9), (9, 13.6), (4, 16.4), (0, 17)], 14, lump, uv=(5, 2))
    for a, r, s in ((0.4, 17, 3.4), (1.7, 19, 2.6), (2.9, 15, 4), (4.1, 18, 3), (5.4, 16, 3.6), (3.5, 9, 3)):
        m.add(ball(Mat(0x9c9080, 0x685c4c, 'stone'), (s, s * 0.8, s), 7, 4), (sin(a) * r, max(1.5, 14 - r * 0.7), cos(a) * r))
    m.add(tube(Mat(0x5c3818), [(4, 13, 4), (8, 18, 6), (11, 16.5, 9), (12, 11, 11)], [0.9, 0.7, 0.5, 0.2], 4))
    for a in (0.9, 2.3, 4.9):
        m.add(loft(Mat(0x58a030, 0x3c7820, 'veins'), [((sin(a) * 9, 11, cos(a) * 9), 1.4, 0.5), ((sin(a) * 11, 16, cos(a) * 11), 1.0, 0.4), ((sin(a) * 14, 19, cos(a) * 14), 0, 0)], 4))
    return m


def picket(tex):
    m = Mesh()
    m.add(box(Mat(0xc89458, 0x8c5c2c, 'wood'), 2.4, 44, 1.6, uv=0.06), (0, 12, -1.2))
    face = Mat(0xf8f0dc, 0x8c1c10, tex)
    m.add(box(Mat(0xe0d4b8), 30, 22, 1.2), (0, 40, 0))
    m.add(sheet(face, lambda u, v: (-14.6 + 29.2 * u, 50.6 - 21.2 * v, 0.75), 1, 1))
    m.add(sheet(face, lambda u, v: (14.6 - 29.2 * u, 50.6 - 21.2 * v, -0.75), 1, 1))
    for x in (-10, 10):
        m.add(ball(IRON, 0.7, 5, 3), (x, 49, 0.9))
    return m


def picket_pay():
    """On Strike: a sign on a stick, held at the origin, its board 40 up facing +z: FAIR PAY"""
    return picket('pay')


def picket_hits():
    """The same: NO HITS"""
    return picket('hits')


def picket_day():
    """The same: DAY OFF"""
    return picket('day')


def picket_hp():
    """The same: MORE HP!"""
    return picket('hp')


def hide_bush():
    """Hide and Seek: a bush to hide behind, 46 wide, 40 high, at the origin: leaves out of it on all sides, a few flowers"""
    leaf, loose = Mat(0x4c9c34, 0x2c6420, 'leaves'), Mat(0x74c048, 0x347424, 'ramp', two=True)
    m = blob(leaf, [(0, 16, 0, 15), (-13, 12, 3, 10), (13, 13, -2, 11), (-5, 28, -2, 10), (8, 26, 3, 9), (0, 10, 9, 9)], 14, 9, uv=(5, 4), mid=(0, 16, 0))
    for k, (_, _, c) in enumerate(list(m.tris)):
        if k % 2 or min(p[1] for p, _ in c) < 1:
            continue
        a, b, d = (np.array(p) for p, _ in c)
        out = norm(np.cross(b - a, d - a))
        side = norm(np.cross(out, (0.3 * sin(k), 1, 0.3 * cos(k * 1.7))))
        way = norm(out + np.cross(side, out) * (0.8 + 0.7 * sin(k * 2.3)) + side * 0.8 * sin(k * 5.1))
        root = (a + b + d) / 3 - out * 0.6
        long, wide = 4.6 + 1.6 * sin(k * 3.7), side * 1.5
        mid, tip = root + way * long * 0.55 + out * 0.7, root + way * long
        m.next()
        for p, q in ((mid - wide, tip), (tip, mid + wide)):
            m.tri(loose, (tuple(root), (0, 0.9)), (tuple(p), (0, 0.45)), (tuple(q), (0, 0.0 if q is tip else 0.45)))
    petal, heart = Mat(0xf8e8f0, 0xe0a0c0, 'ramp', two=True), Mat(0xf8c030)
    for x, y, z in ((-9, 20.5, 12), (6, 14, 16.5), (11, 27.5, 9.5), (-15, 10, 11), (-1, 34, 7.5)):
        f = lathe(petal, [(0, 0), (2.9, 1.0)], 15, lambda a, i: 0.62 + 0.38 * abs(cos(2.5 * a)), uv=(0, 0.4))
        f.add(ball(heart, (0.9, 0.9, 0.9), 6, 4), (0, 0.4, 0))
        m.add(f, (x, y, z), (68, 0, 14 * sin(x)))
    return m


def chipped(mat, size, seed, cuts=16, seg=14, bands=9, uv=(3, 2), rough=0.05):
    """A broken rock around the origin: a ball that `cuts` flat breaks were taken off, each face with a shading of its own"""
    planes = []
    for k, n in enumerate(ways(cuts)):
        n = norm(n + np.array([noise(k, i, seed) - 0.5 for i in range(3)]) * 0.9)
        planes.append((n, 0.74 + 0.2 * noise(k, 7, seed)))

    def reach(d):
        """How far the rock goes this way, and which break ends it there"""
        return min(((h / max(float(d @ n), 1e-3), i) for i, (n, h) in enumerate(planes)), key=lambda q: q[0])
    m = Mesh()
    for _, _, c in ball(mat, 1, seg, bands, uv=uv).tris:
        q = []
        for p, t in c:
            d = norm(p)
            l = min(reach(d)[0], 1.06) * (1 + rough * (noise(*(int(round(z * 9)) for z in (d[0] + 3 * d[2], d[1])), seed) - 0.5))
            q.append((tuple(d * l * size), t))
        m.group = reach(norm(sum(np.array(p) for p, _ in c)))[1]
        m.tri(mat, *q)
    return m


def dog():
    """Walk the Dog: 34 tall, facing +z, its legs' places at the origin's height; its legs: dog_leg, its tail: dog_tail"""
    fur = Mat(0xc88850, 0x8c5428, 'fur')
    light = Mat(0xf0dcb8, 0xc8a878, 'fur')
    m = Mesh()
    m.add(loft(fur, [((0, 21, -19), 0, 0), ((0, 21, -17), 6, 6), ((0, 20.5, -9), 8.4, 8.4), ((0, 21, 2), 9, 9.2), ((0, 22, 11), 8.2, 9), ((0, 26, 16), 6, 7), ((0, 29, 18), 0, 0)], 12, uv=(4, 3)))
    m.add(loft(light, [((0, 13.6, -8), 0, 0), ((0, 13.6, 0), 5, 2), ((0, 15.5, 11), 5, 3), ((0, 21, 17.4), 4, 2.6), ((0, 26, 19), 0, 0)], 8, uv=(2, 2)))
    # Neck, head, muzzle
    m.add(loft(fur, [((0, 24, 12), 6.4, 6.4), ((0, 30, 17), 5.8, 5.8), ((0, 34, 19), 5.4, 5)], 10, uv=(3, 1)))
    m.add(ball(fur, (7.4, 6.8, 7.2), 12, 8, uv=(3, 2)), (0, 36.5, 20))
    m.add(loft(light, [((0, 34.8, 24), 4.6, 3.6), ((0, 34.2, 29), 3.8, 3.0), ((0, 34.4, 32.4), 2.6, 2.2), ((0, 34.6, 33.4), 0, 0)], 9, uv=(2, 1)))
    m.add(ball(BLACK, (1.7, 1.3, 1.1), 7, 4), (0, 36.6, 33))
    # Mouth open, tongue out
    m.add(loft(Mat(0x5c1c20), [((0, 32.2, 25), 2.8, 1.2), ((0, 31.2, 30.6), 2.0, 1.0), ((0, 31.4, 31.4), 0, 0)], 7))
    m.add(loft(Mat(0xf08898, 0xc85868, 'cloth'), [((0, 31.8, 28), 1.7, 0.5), ((0, 30.6, 32), 1.8, 0.5), ((1.0, 27.4, 32.8), 1.7, 0.5), ((1.4, 25.6, 32.2), 0, 0)], 6, up=(0, 0, 1)))
    m.both(ball(Mat(0xffffff), (1.7, 2.1, 1.0), 7, 4), (3.2, 39.2, 25.4), (0, 22, 0))
    m.both(ball(BLACK, (1.0, 1.4, 0.8), 6, 4), (3.5, 39.0, 26.2), (0, 22, 0))
    # Ears that hang
    m.both(loft(Mat(0x8c5428, 0x5c3414, 'fur'), [((4.6, 42, 19), 2.8, 1.2), ((8.6, 40, 19), 3.2, 1.2), ((9.8, 34, 20), 2.9, 1.1), ((9.4, 30.4, 20.6), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2)))
    # The collar and its tag
    m.add(torus(Mat(0xd02828, shine=0x602020), 6.4, 1.1, 14, 5), (0, 28.6, 15.8), (48, 0, 0))
    m.add(ball(GOLD, (1.5, 1.5, 0.6), 7, 4), (0, 24.6, 21.6))
    # A patch on its back
    m.add(ball(Mat(0x8c5428, 0x5c3414, 'fur'), (6, 2.4, 7), 10, 5), (3, 28.2, -5), (0, 0, -20))
    return m


def dog_leg():
    """One leg, from its hip at the origin, 14 down to the paw"""
    fur = Mat(0xc88850, 0x8c5428, 'fur')
    m = loft(fur, [((0, 4, 0), 0, 0), ((0, 2.5, 0), 3.4, 4.0), ((0, -3, 0.4), 2.7, 3.0), ((0, -8, -0.4), 1.9, 2.1), ((0, -11.5, 0), 2.0, 2.2)], 7, up=(0, 0, 1), uv=(2, 1))
    m.add(ball(Mat(0xf0dcb8, 0xc8a878, 'fur'), (2.7, 1.8, 3.4), 8, 4), (0, -12.4, 1.0))
    return m


def dog_tail():
    """From its root at the origin, up and to -z"""
    return loft(Mat(0xc88850, 0x8c5428, 'fur'), [((0, 0, 0), 1.7, 1.7), ((0, 4, -4), 2.0, 2.0), ((0, 9, -6), 2.2, 2.2), ((0, 14, -5), 1.7, 1.7), ((0, 17, -3), 0, 0)], 7, uv=(2, 2))


def angry_sun():
    """The sun with a face, 46 across, facing +z: brows down, teeth shown. Its rays: sun_rays"""
    m = ball(Mat(0xffb420, shine=0x584818), (22, 22, 14), 18, 11)
    m.both(ball(Mat(0xffffff, shine=0x101010), (5.4, 5.8, 2.6), 11, 6), (7.4, 3.6, 11.4), (-6, 24, 0))
    dome = lambda c, w, h, d, n: lathe(c, [(1, 0), (0.7, 0.7), (0, 1)], n).bend(lambda x, y, z: (x * w, -z * h, y * d))
    m.both(dome(Mat(0xe04010), 3.0, 3.6, 0.9, 12), (6.7, 2.7, 13.7), (0, 22, 0))
    m.both(dome(Mat(0x181008), 1.7, 2.3, 0.6, 9), (6.5, 2.5, 14.5), (0, 20, 0))
    m.both(dome(Mat(0xffffff, glow=True), 0.8, 0.9, 0.4, 6), (7.2, 4.0, 14.6), (0, 20, 0))
    m.both(loft(Mat(0xb03808, 0x701800, 'hair'), [((1.2, 4.6, 15.2), 0, 0), ((3.2, 6.4, 15.2), 1.9, 1.6), ((7, 9.4, 14.0), 2.6, 2.0), ((11.6, 12.2, 11.2), 2.3, 1.8), ((15.2, 12.6, 8.4), 0, 0)], 8, up=(0, 0, 1)))
    m.both(tube(Mat(0xd87008), [(3.4, -2.4, 14.2), (7.4, -3.8, 13.4), (11.4, -1.6, 12.0)], [0.1, 0.55, 0.1], 4))
    # A mouth: dark inside, lips around it, two rows of teeth
    m.add(loft(Mat(0x5c0c04), [((-10.4, -4.6, 11.6), 0, 0), ((-7, -8.4, 12.4), 3.2, 1.2), ((0, -9.6, 13.2), 4.0, 1.4), ((7, -8.4, 12.4), 3.2, 1.2), ((10.4, -4.6, 11.6), 0, 0)], 8, up=(0, 0, 1)))
    lip = Mat(0xe06810, shine=0x482808)
    m.add(tube(lip, [(-10.8, -4.2, 11.8), (-6.6, -5.6, 14.0), (0, -5.9, 14.9), (6.6, -5.6, 14.0), (10.8, -4.2, 11.8)], [0.4, 0.8, 0.9, 0.8, 0.4], 6))
    m.add(tube(lip, [(-10.8, -4.2, 11.8), (-7.6, -11.0, 12.4), (0, -13.4, 12.8), (7.6, -11.0, 12.4), (10.8, -4.2, 11.8)], [0.4, 0.9, 1.1, 0.9, 0.4], 6))
    white = Mat(0xfffaec, shine=0x181818)
    for k in range(6):
        x = -6.75 + k * 2.7
        z = 14.3 - abs(x) * 0.14
        m.add(plate(white, [(-1.2, 1.2), (1.2, 1.2), (1.0, -1.0), (0, -1.6), (-1.0, -1.0)], 1.0), (x, -7.4 - 0.4 * (1 - (x / 7) ** 2), z))
        if 0 < k < 5:
            m.add(plate(white, [(-1.1, -1.0), (1.1, -1.0), (0.9, 0.8), (-0.9, 0.8)], 0.9), (x, -11.2 - 0.5 * (1 - (x / 7) ** 2), z - 0.8))
    m.add(ball(Mat(0xff9830, shine=0x504020), (3.2, 2.7, 2.7), 10, 6), (0, -1.6, 14.4))
    m.both(dome(Mat(0xf86820), 3.4, 2.6, 0.9, 10), (13.0, -4.6, 9.9), (6, 44, 0))
    return m


def sun_rays():
    """Twelve flames around it, in turn long and short, a brighter one inside each; they turn around z"""
    m = Mesh()
    a, b = Mat(0xff7810, 0xd83000, 'hair'), Mat(0xffb828, 0xf06808, 'hair')
    core = Mat(0xffe868, glow=True)
    for k in range(12):
        t = tau * k / 12
        r = 37 if k % 2 == 0 else 30
        p = lambda d, w, z=-1: (sin(t + w) * d, cos(t + w) * d, z)
        m.add(loft(a if k % 2 == 0 else b, [(p(19, -0.02), 5.2, 3.0), (p(22.5, 0.0), 4.9, 2.9), (p(mix(22, r, 0.5), 0.09), 3.2, 2.1), (p(r - 2.6, 0.18), 1.2, 0.9), (p(r, 0.15), 0, 0)], 7, up=(0, 0, 1), uv=(2, 1)))
        m.add(loft(core, [(p(20, 0.0, 1.2), 2.4, 1.2), (p(mix(20, r, 0.4), 0.05, 1.1), 1.7, 0.8), (p(r - 5, 0.13, 0.4), 0, 0)], 5, up=(0, 0, 1)))
    return m


def pixels(mat, rows, size, deep):
    """Blocks, from a picture in letters: runs of them joined, their edges slanted off"""
    m = Mesh()
    h, w = len(rows), len(rows[0])
    for j, row in enumerate(rows):
        i = 0
        while i < w:
            if row[i] == ' ':
                i += 1
                continue
            k = i
            while k < w and row[k] == row[i]:
                k += 1
            at = (((i + k) / 2 - w / 2) * size, (h / 2 - j - 0.5) * size, 0)
            if row[i] == '#':
                m.add(box(mat, (k - i) * size, size, deep, size * 0.13), at)
            else:
                m.add(box(Mat(0x101018), (k - i) * size, size, deep * 0.6), at)
                m.add(ball(Mat(0xffffb0, glow=True), (size * 0.34, size * 0.40, size * 0.2), 8, 4), (at[0], at[1], deep * 0.3))
            i = k
    return m


def invader_a():
    """Sky Invaders: a crab of blocks, 33 wide, facing +z; the color given: all of it"""
    return pixels(Mat(None, shine=0x606060), ['  #     #  ', '   #   #   ', '  #######  ', ' ##o###o## ', '###########', '# ####### #', '# #     # #', '   ## ##   '], 3.0, 6)


def invader_b():
    """Another: a squid of blocks, 24 wide"""
    return pixels(Mat(None), ['   ##   ', '  ####  ', ' ###### ', '##o##o##', '########', '  #  #  ', ' # ## # ', '# #  # #'], 3.0, 6)


def die():
    """A die 20 wide, its corners rounded: 1 to +z, 6 to -z, 2 to +x, 5 to -x, 3 up, 4 down"""
    white = Mat(0xfaf6ee, shine=0x404040)
    m = Mesh()
    n, flat, r = 5, 7.2, 2.8
    # Each side a grid, its rim bent around the edges and corners
    line = [-1.0, -0.86, -0.72, 0.72, 0.86, 1.0]

    def skin(u, v):
        p = np.array((line[int(round(u * n))] * 10, -line[int(round(v * n))] * 10, 10.0))
        core = np.clip(p, -flat, flat)
        d = p - core
        return tuple(core + norm(d) * r)
    turns = {1: (0, 0, 0), 6: (0, 180, 0), 2: (0, 90, 0), 5: (0, -90, 0), 3: (-90, 0, 0), 4: (90, 0, 0)}
    one = Mesh()
    for turn in turns.values():
        k = sheet(white, skin, n, n).bend(lambda x, y, z: (x, y, z))
        r3 = rotation(turn)
        one.tris += [(mt, 0, [(tuple(r3 @ np.array(p)), t) for p, t in c]) for mt, _, c in k.tris]
    m.add(one)
    pips = {1: [(0, 0)], 2: [(-1, 1), (1, -1)], 3: [(-1, 1), (0, 0), (1, -1)], 4: [(-1, 1), (1, 1), (-1, -1), (1, -1)], 5: [(-1, 1), (1, 1), (0, 0), (-1, -1), (1, -1)], 6: [(-1, 1), (1, 1), (-1, 0), (1, 0), (-1, -1), (1, -1)]}
    for n, turn in turns.items():
        side = Mesh()
        for x, y in pips[n]:
            k = 3.4 if n == 1 else 1.95
            # Hollows, painted: a rim, a bowl whose light comes from the other side
            side.add(lathe(Mat(0xc01820 if n == 1 else 0x14141c, shine=0x705050 if n == 1 else 0x606878), [(k, 0.04), (k * 0.8, 0.24), (0, 0.06)], 12), (x * 4.6, y * 4.6, 10), (90, 0, 0))
        m.add(side, (0, 0, 0), turn)
    return m


def board_space():
    """Board Game: a space 44 across, 3 high, at the origin, a white rim with studs, a star; the color given: its middle"""
    m = lathe(Mat(None, shine=0x606060), [(17.4, 2.7), (15, 2.7), (15, 2.7), (14, 3.2), (0, 3.5)], 28)
    m.add(lathe(Mat(0xf8f8f0, shine=0x282828), [(21.6, 0), (22, 0.4), (22, 1.9), (21.2, 2.9), (19.6, 3.4), (18, 3.3), (17.2, 2.6)], 28))
    gold = Mat(0xffd850, shine=0x907850)
    for k in range(12):
        a = tau * k / 12
        m.add(lathe(gold, [(0.85, 0), (0.6, 0.5), (0, 0.65)], 7), (19.7 * sin(a), 3.3, 19.7 * cos(a)))
    star = [((11.6 if k % 2 == 0 else 5.2) * -sin(pi * k / 5), (11.6 if k % 2 == 0 else 5.2) * cos(pi * k / 5)) for k in range(10)]
    # Each arm of the star folded along its middle
    white = Mat(0xfff8d8, shine=0x282828)
    for k in range(10):
        (ax, ay), (bx, by) = star[k], star[(k + 1) % 10]
        m.next().tri(white, ((ax, 3.5, -ay), (0, 0)), ((bx, 3.5, -by), (0, 0)), ((0, 6.2, 0), (0, 0)))
    return m


def fly_swatter():
    """Its net 100 square and flat around the origin, its handle to -z and the giant glove that holds it"""
    red = Mat(0xe03838, shine=0x602828)
    m = Mesh()
    n = 6
    for k in range(n + 1):
        x = -46 + 92 * k / n
        m.add(box(red, 3.4, 92, 2.2), (x, 0, 0), (90, 0, 0))
        m.add(box(red, 92, 3.4, 2.4), (0, 0, x), (90, 0, 0))
    edge = [(-49, 49), (0, 51), (49, 49), (51, 0), (49, -49), (0, -51), (-49, -49), (-51, 0), (-49, 49)]
    m.add(tube(red, [(x, 0, z) for x, z in edge], 3.0, 6))
    m.add(loft(red, [((0, 0, -48), 16, 2.5), ((0, 0.5, -62), 6, 3), ((0, 1, -90), 3.4, 3.4), ((0, 3, -190), 3.4, 3.4)], 7))
    glove = Mat(0xf8f8f8, 0xc8c8d8, 'cloth')
    # Closed around the handle: four fingers over it, the thumb beside, a cuff
    m.add(loft(glove, [((0, 5, -128), 0, 0), ((0, 6, -132), 17, 11), ((0, 7, -148), 21, 15), ((0, 8, -168), 18, 14), ((0, 9, -180), 13, 11)], 11, uv=(4, 2)))
    for k in range(4):
        z = -132 - k * 10
        m.add(loft(glove, [((-15, 12, z), 5.4, 5.4), ((-20, 2, z), 5.8, 5.8), ((-13, -9, z), 5.6, 5.6), ((0, -11, z), 5.0, 5.0), ((7, -8, z), 0, 0)], 7, up=(0, 0, 1)))
    m.add(loft(glove, [((14, 10, -146), 6, 6), ((21, 3, -136), 6, 6), ((17, -6, -126), 5.4, 5.4), ((8, -9, -122), 0, 0)], 7))
    m.add(lathe(Mat(0xf8f8f8, 0xb8b8c8, 'cloth'), [(13, 0), (19, 2), (20, 10), (18, 16), (16, 15)], 12), (0, 9, -178), (-90, 0, 0))
    m.add(lathe(Mat(0x3860c8, 0x203c88, 'cloth'), [(14.5, 0), (17, 30), (18, 60)], 11, uv=(4, 2)), (0, 9, -190), (-90, 0, 0))
    return m


def fish_tail():
    """Fish Slap's back half: held by the tail at the origin, 20 along +x to where fish_front hangs from it"""
    skin = Mat(0x60a0d0, 0x285878, 'feather')
    fin = Mat(0xe07840, 0xa84420, 'ridges', two=True)
    m = Mesh()
    m.add(loft(skin, [((-1, 0, 0), 0, 0), ((0, 0, 0), 1.8, 2.6), ((5, 0, 0), 2.2, 3.4), ((12, 0, 0), 4.0, 7.0), ((20, 0, 0), 5.4, 9.8), ((22, 0, 0), 5.0, 9.4)], 10, up=(0, 1, 0), uv=(3, 3)))
    m.add(plate(fin, [(2, 0), (-4, 9), (-11, 11), (-7, 0), (-11, -11), (-4, -9)], 0.9, 0.3))
    m.add(plate(fin, [(12, 5.5), (20, 8.6), (13, 12), (9, 9)], 0.8, 0.2))
    return m


def fish_front():
    """Its front half, 24 along +x from where it bends at the origin: a round eye, an open mouth"""
    skin = Mat(0x60a0d0, 0x285878, 'feather')
    fin = Mat(0xe07840, 0xa84420, 'ridges', two=True)
    m = Mesh()
    m.add(loft(skin, [((-2, 0, 0), 5.0, 9.2), ((0, 0, 0), 5.4, 9.8), ((7, 0, 0), 5.8, 10.2), ((15, 0.4, 0), 5.2, 8.6), ((21, 0.8, 0), 3.8, 5.6), ((23.6, 1.0, 0), 2.8, 3.8)], 11, up=(0, 1, 0), uv=(3, 3)))
    m.add(torus(Mat(0xf0a8a0), 3.0, 1.1, 10, 5), (23.8, 1.0, 0), (0, 0, 90))
    m.add(lathe(Mat(0x401820), [(3.0, 0), (0, 0.2)], 9), (23.2, 1.0, 0), (0, 0, -90))
    m.add(plate(fin, [(-2, 9.4), (10, 9.2), (6, 14.5), (-3, 14)], 0.8, 0.2))
    for side in (1, -1):
        m.add(ball(Mat(0xffffff), (2.6, 2.6, 1.2), 9, 5), (15.6, 2.8, side * 4.8))
        m.add(ball(BLACK, (1.3, 1.4, 0.8), 7, 4), (16.0, 2.8, side * 5.8))
        m.add(plate(fin, [(0, 0), (-7, -4), (-9, -8), (-3, -6)], 0.7, 0.2), (7, -2, side * 5.6), (side * 28, 0, 0))
        m.add(tube(Mat(0x30607c), [(11.4, 6.0, side * 4.4), (10.2, 1.0, side * 5.9), (11.4, -4.4, side * 4.8)], 0.5, 4))
    return m


def big_arrow():
    """Ride the Arrow: 52 long, flying to +z, its middle at the origin; three red feathers"""
    m = Mesh()
    m.add(lathe(Mat(0xb07c48, 0x704824, 'wood'), [(0, -26), (1.5, -25.4), (1.5, 18)], 7, uv=(1, 6)), (0, 0, 0), (90, 0, 0))
    m.add(lathe(STEEL, [(1.4, 17.2), (3.0, 17.6), (3.4, 18.4), (0.8, 25), (0, 28)], 8), (0, 0, 0), (90, 0, 0))
    for k in range(3):
        m.add(plate(Mat(0xd83030, 0xf0e0d8, 'feather', two=True), [(1, -24), (5.6, -27.5), (5.6, -18), (1, -12)], 0.5, 0.1), (0, 0, 0), (90, 0, 120 * k))
    return m


def bomb_leaves():
    """Bomb Garden: a rosette of six leaves 30 across at the origin, where the bomb sits"""
    leaf = Mat(0x48a838, 0x1c6020, 'veins', two=True)
    m = Mesh()
    for k in range(6):
        m.add(loft(leaf, [((0, 0.6, 1), 1.6, 0.5), ((0, 3.6, 6), 5.4, 0.5), ((0, 4.6, 11), 5.0, 0.5), ((0, 2.6, 15.6), 2.6, 0.4), ((0, 0.8, 18), 0, 0)], 5, uv=(1, 2)), (0, 0, 0), (0, 60 * k + (8 if k % 2 else 0), 0))
    m.add(ball(Mat(0x6c4c28), (4.4, 2.2, 4.4), 8, 4), (0, 0.6, 0))
    return m


def wave_body():
    """Tidal Wave: 120 wide along x, 104 tall, rolling to +z, its crest curling over; wave_foam goes on it. The color given: the water"""
    prof = [(-78, 0), (-58, 16), (-38, 44), (-20, 76), (-6, 96), (10, 104), (24, 98), (32, 84), (28, 76), (19, 84), (10, 80), (2, 62), (-1, 40), (3, 18), (14, 0)]

    def f(u, v):
        k = v * (len(prof) - 1)
        i = min(int(k), len(prof) - 2)
        a, b = prof[i], prof[i + 1]
        z = a[0] + (b[0] - a[0]) * (k - i)
        y = a[1] + (b[1] - a[1]) * (k - i)
        # Its crest higher here and lower there, swells running down it (the same at both ends: they stand side by side)
        h = y / 104
        return ((0.5 - u) * 120, y * (1 + 0.045 * cos(tau * u) + 0.02 * cos(tau * 3 * u)), z + (4 * cos(tau * u) + 2.4 * sin(tau * 2 * u)) * h + 1.6 * sin(tau * (3 * u + 2 * v)) * sin(pi * v))
    return sheet(Mat(None, tex='ripples', two=True), f, 12, 14, (3, 5))


def wave_foam():
    """Its foam: along the curl and where it breaks on the ground, spray over it"""
    foam = Mat(0xffffff, 0xa8d4f0, 'ramp')
    m = Mesh()
    for k in range(11):
        x = -55 + k * 11
        r = 5.4 + 2.4 * sin(k * 2.4)
        m.add(ball(foam, (r * 1.4, r, r), 7, 4), (x, 96 + 4 * cos(tau * (0.5 - x / 120)) + 2 * sin(k * 1.7), 26 + 3 * cos(k * 2.1)), (0, 0, 20 * sin(k)))
        r = 5.0 + 2.6 * sin(k * 1.9 + 1)
        m.add(ball(foam, (r * 1.5, r, r * 1.2), 7, 4), (x + 3, 2.4, 17 + 5 * cos(k * 1.3)))
    for k in range(9):
        r = 1.6 + 0.9 * sin(k * 2.9)
        m.add(ball(foam, r, 5, 3), (-52 + k * 13, 106 + 5 * sin(k * 2.2), 18 + 9 * sin(k * 1.3)))
    return m


def water_sheet():
    """Rising Flood: 100 across, flat with small waves, to be laid out much bigger; the color given: the water"""
    def f(u, v):
        return ((u - 0.5) * 100, 0.02 * (sin(u * tau * 5) + cos(v * tau * 4)), (0.5 - v) * 100)
    return sheet(Mat(None, tex='ripples', two=True), f, 10, 10, (22, 22))


def spike_wall():
    """Crushing Walls: a slab 80 wide, 110 tall and 16 deep, its face at z 0 toward +z, nine iron spikes 22 long on it"""
    stone = Mat(0x8c8478, 0x585048, 'stone')
    m = Mesh()
    m.add(box(stone, 80, 110, 14, 2, uv=0.04), (0, 55, -8))
    m.add(box(IRON, 80, 7, 18, 1), (0, 106, -8))
    m.add(box(IRON, 80, 7, 18, 1), (0, 6, -8))
    for x in (-36, 36):
        m.add(box(IRON, 6, 98, 17, 1), (x, 56, -8))
    for k in range(9):
        x, y = -24 + 24 * (k % 3), 26 + 29 * (k // 3)
        m.add(lathe(STEEL, [(6.2, 0), (6.2, 1.6), (4.0, 2.2), (3.6, 5), (0, 22)], 8), (x, y, -1.2), (90, 0, 0))
    return m


def bare_foot():
    """Giant Foot: 120 long from its heel to its toes (+z), its sole at the origin, its leg 230 up"""
    skin = Mat(0xf4bc94, 0xc87c5c, 'ramp')
    m = Mesh()
    m.add(loft(skin, [((0, 16, -50), 0, 0), ((0, 17, -47), 15, 14), ((0, 22, -36), 20, 21), ((0, 24, -18), 21, 25), ((0, 20, 4), 22, 20), ((-1, 14, 24), 25, 14), ((-2, 11, 38), 26, 10.5), ((-2, 9, 46), 22, 7.5), ((-2, 9, 50), 0, 0)], 14, uv=(1, 1)))
    m.add(loft(skin, [((0, 24, -20), 21, 25), ((0, 50, -23), 17.5, 19), ((0, 84, -24), 17, 18), ((0, 130, -26), 23, 25), ((0, 180, -26), 27, 29), ((0, 232, -24), 28, 30)], 13, up=(0, 0, 1), uv=(1, 1)))
    m.both(ball(skin, (4, 7, 7), 8, 5), (17, 44, -24))
    for x, z, r in ((15.5, 53, 9.4), (3.5, 54, 7.0), (-6.5, 52, 6.2), (-15.4, 48.5, 5.6), (-23, 43, 5.2)):
        m.add(loft(skin, [((x * 0.95, 9, z - 14), r * 0.86, r * 0.8), ((x, r * 0.9, z - 3), r * 0.92, r * 0.82), ((x, r * 0.95, z + 4), r, r * 0.92), ((x, r * 0.9, z + 4 + r * 0.8), r * 0.6, r * 0.55), ((x, r * 0.9, z + 4 + r), 0, 0)], 9, uv=(1, 1)))
        m.add(ball(Mat(0xfce4d4, shine=0x404040), (r * 0.62, r * 0.24, r * 0.6), 7, 4), (x, r * 1.72, z + 5), (24, 0, 0))
    return m


def cobweb():
    """100 across in the plane of x and y, its middle at the origin: nine spokes, five rings that sag"""
    silk = Mat(0xf0f4f8, 0xb8c0cc, two=True)
    m = Mesh()
    n = 9
    far = [50, 44, 52, 47, 50, 43, 51, 46, 49]
    at = lambda k, r: (sin(tau * k / n + 0.13 * sin(k * 5)) * r, cos(tau * k / n + 0.13 * sin(k * 5)) * r)
    for k in range(n):
        x, y = at(k, far[k])
        m.add(tube(silk, [(0, 0, 0), (x, y, 0)], 0.62, 3))
    for j, r in enumerate((8, 16, 25, 34, 42)):
        for k in range(n):
            a, b = at(k, r * far[k] / 50), at((k + 1) % n, r * far[(k + 1) % n] / 50)
            c = ((a[0] + b[0]) * 0.46, (a[1] + b[1]) * 0.46, 0)
            m.add(tube(silk, [(*a, 0), c, (*b, 0)], 0.42, 3))
    return m


def giant_weed():
    """Overgrown: a tuft of nine blades up to 96 tall, from the origin up, and two seed heads"""
    a, b = Mat(0x58a030, 0x1c5018, 'veins', two=True), Mat(0x7cb840, 0x2c681c, 'veins', two=True)
    m = Mesh()
    for k in range(9):
        t = tau * k / 9 + 0.3 * sin(k * 3)
        h, out = 66 + 30 * ((k * 5) % 9) / 9, 12 + 10 * ((k * 4) % 9) / 9
        c, s = cos(t), sin(t)
        m.add(loft(a if k % 2 else b, [((c * 3, 0, s * 3), 5.6, 0.7), ((c * out * 0.4, h * 0.4, s * out * 0.4), 6.4, 0.7), ((c * out, h * 0.8, s * out), 4.4, 0.6), ((c * out * 1.9, h, s * out * 1.9), 0, 0)], 4, up=(c, 0, s), uv=(1, 3)))
    for x, z, h in ((4, -3, 104), (-5, 4, 92)):
        m.add(tube(b, [(x * 0.4, 0, z * 0.4), (x, h * 0.6, z), (x * 1.8, h - 10, z * 1.8)], 1.1, 4))
        m.add(ball(Mat(0xc8a048, 0x886020, 'hair'), (3.6, 11, 3.6), 7, 5), (x * 1.8, h, z * 1.8))
    return m


def thorn_vine():
    """Its neighbor: two vines that wind around each other, 100 tall, thorns as long as a hand, a few leaves"""
    bark = Mat(0x4c6830, 0x24381c, 'ridges')
    thorn = Mat(0xe0c8a0, 0x9c6c48, 'ramp')
    leaf = Mat(0x48902c, 0x1c5018, 'veins', two=True)
    m = Mesh()
    for j in range(2):
        def p(k, j=j):
            t = k * 0.86 + j * pi
            r = 13 - k * 0.6
            return (cos(t) * r, k * 11.0, sin(t) * r)
        pts = [p(k) for k in range(10)]
        m.add(loft(bark, [((x, y, z), 4.4 - k * 0.36, 4.4 - k * 0.36) for k, (x, y, z) in enumerate(pts)], 6, up=(0.2, 0, 1), uv=(1, 6)))
        for k in range(1, 9):
            x, y, z = p(k)
            t = k * 2.1 + j
            m.add(loft(thorn, [((x, y, z), 2.2, 2.2), ((x + cos(t) * 11, y + 3.5, z + sin(t) * 11), 0, 0)], 5, up=(0, 1, 0)))
        for k in (2, 5, 8):
            x, y, z = p(k)
            t = k * 1.3 + j * 2 + 2
            c, s = cos(t), sin(t)
            m.add(loft(leaf, [((x, y, z), 1.2, 0.4), ((x + c * 8, y + 5, z + s * 8), 5.4, 0.5), ((x + c * 17, y + 3, z + s * 17), 0, 0)], 4, uv=(1, 1)))
    return m


def wall_eye():
    """Eyes Everywhere: 34 across, facing +z out of what it opened in: thick lids around a white ball; its iris: eye_iris"""
    lid = Mat(0x7c5448, 0x4c2c28, 'leather')
    m = Mesh()
    m.add(ball(Mat(0xf8f4e8, 0xe0b8a8, shine=0x505050), (14.5, 9.8, 5.0), 14, 7), (0, 0, 0))
    # Each lid an arch, thick in its middle, a crease over the upper one
    n = 10
    for s, tall, thick in ((1, 9.8, 1.0), (-1, 9.0, 0.85)):
        arch = []
        for k in range(n + 1):
            a = pi * k / n
            fat = sin(a) ** 0.6
            arch.append(((-17 * cos(a), s * tall * sin(a), 3.2 * sin(a)), (0.6 + 3.2 * fat) * thick, (0.6 + 3.8 * fat) * thick))
        m.add(loft(lid, arch, 7, up=(0, 0, 1), uv=(1, 4)))
    m.add(tube(Mat(0x5c3830, 0x3c2420, 'leather'), [(-15 * cos(pi * k / 8), 5.0 + 10.2 * sin(pi * k / 8), 1.6 + 2.0 * sin(pi * k / 8)) for k in range(1, 8)], [0, 0.7, 1.0, 1.1, 1.0, 0.7, 0], 5))
    for k in range(7):
        x = -12 + 4 * k
        y = 9.6 - 0.032 * x * x
        m.add(loft(BLACK, [((x, y + 1.2, 5.2), 0.7, 0.7), ((x * 1.12, y + 3.4, 8.6), 0.5, 0.5), ((x * 1.3, y + 7.0, 10.4), 0, 0)], 4, up=(0, 0, 1)))
    for side in (1, -1):
        m.add(tube(Mat(0xd84840), [(side * 13.6, 1.2, 1.9), (side * 10.4, 2.4, 3.6), (side * 8.2, 1.2, 4.3)], 0.34, 3))
        m.add(tube(Mat(0xd84840), [(side * 13.2, -1.8, 1.9), (side * 10.0, -2.6, 3.7)], 0.3, 3))
    return m


def eye_iris():
    """Its iris, 9 across, laid on the ball at z 0: a dark ring, fibers to the pupil, a light on it"""
    m = lathe(Mat(0x58240c), [(4.9, 0), (4.5, 0.45)], 24)
    m.add(lathe(Mat(0xf0b830, 0x8c3c08, 'hair'), [(4.5, 0.45), (3.4, 0.85), (2.1, 1.1)], 24, uv=(4, 1)))
    m.add(lathe(Mat(0xffe070), [(2.45, 1.02), (2.1, 1.16)], 20))
    m.add(lathe(BLACK, [(2.2, 1.05), (1.4, 1.3), (0, 1.38)], 18))
    m.add(lathe(Mat(0xffffff, glow=True), [(1.05, 0), (0.7, 0.2), (0, 0.24)], 10), (-1.7, 1.2, -1.7), (0, 0, 0))
    m.add(lathe(Mat(0xffe8c0, glow=True), [(0.45, 0), (0, 0.14)], 7), (1.7, 1.18, 1.6), (0, 0, 0))
    r = Mesh()
    r.add(m, (0, 0, 0), (90, 0, 0))
    return r


def crack():
    """Fault Line: 30 of it along z, split open: broken slabs that stand up along both edges, turf on them, rubble; crack_glow lies between"""
    rock, turf = Mat(0x84725c, 0x3c3028, 'stone'), Mat(0x7c8448, 0x4c4028, 'leaves')
    m = Mesh()
    for s in (1, -1):
        for k, (z, w, h, t) in enumerate(((-11.5, 10, 5.5, 18), (-3.5, 12, 8.4, -10), (4.5, 11, 6.2, 14), (12, 10, 7.4, -8))):
            if s < 0:
                h, t = h * 0.8 + 1.4, -t * 1.3
            rim = [(-4.6, -4), (4.6, -5), (4.9, h * 0.35), (3.4, h * 0.78), (0.8, h), (-2.2, h * 0.86), (-4.4, h * 0.55)]
            jag = [(x + 0.9 * (noise(k, i, 7 + s) - 0.5), y + 1.1 * (noise(k, i, 9 + s) - 0.5)) for i, (x, y) in enumerate(rim)]
            m.add(plate(rock, jag, 4.6, 0.9, uv=0.09), (s * w * 0.95, 0, z), (0, 90 + t, s * 24))
            if (k + (s > 0)) % 2:
                # What grew on it, lifted with it
                m.add(plate(turf, [(x * 0.96, y) for x, y in jag[2:]] + [(-4.2, h * 0.2), (4.6, h * 0.1)], 1.1, 0, uv=0.09), (s * (w * 0.95 + 2.3), 0.5, z), (0, 90 + t, s * 24))
        for z, r, x in ((-7, 2.6, 17), (4, 2.0, 16.5), (12, 2.4, 18)):
            m.add(chipped(rock, (r * 1.1, r * 0.8, r * 1.2), int(z + 20 + s), 7, 7, 5), (s * x, 0.7, z), (0, z * 9, 0))
    return m


def crack_glow():
    """The lava in it: crusts afloat on it; the color given: its light"""
    side = [(-16, 5.4, 6), (-12, 3, 2.4), (-8.5, 7.2, 5), (-5, 8.4, 8), (-1, 5, 5.4), (2.5, 4, 4.2), (6, 8.6, 8.2), (10, 8, 7), (13, 5, 4), (16, 4.6, 4)]
    m = Mesh()
    # From its edge to its middle: the color given, then yellow, then white
    for k, (o, i, c) in enumerate(((1.0, 0.64, Mat(None, glow=True)), (0.64, 0.30, Mat(0xffb040, glow=True)), (0.30, 0.0, Mat(0xfff4b8, glow=True)))):
        y0, y1 = 1.4 + 0.3 * k, 1.7 + 0.3 * k
        for (z0, r0, l0), (z1, r1, l1) in zip(side, side[1:]):
            for s in (1, -1):
                a0, a1 = (r0 if s > 0 else l0), (r1 if s > 0 else l1)
                q = [((s * a0 * o, y0, z0), (0, 0)), ((s * a1 * o, y0, z1), (0, 0)), ((s * a1 * i, y1, z1), (0, 0)), ((s * a0 * i, y1, z0), (0, 0))]
                q = q if s < 0 else q[::-1]
                m.quad(c, *q)
    crust = Mat(0x4c2010, 0x200c08, 'stone')
    for x, z, r, t in ((-3.6, -8, 1.9, 20), (3.8, -4.4, 1.6, 70), (-2.4, 4.6, 1.5, 120), (4.2, 8.4, 2.1, 10), (-4.4, 9.4, 1.4, 60), (0.6, 13, 1.2, 0)):
        m.add(lathe(crust, [(r, 0), (r * 0.8, 0.5), (0, 0.6)], 6, lambda a, i: 1 + 0.2 * sin(2 * a + x)), (x, 1.75, z), (0, t, 0))
    return m


def twister():
    """Dust Devils: a funnel 130 tall from the origin up, bent, 12 wide below and 84 above; the color given: its dust"""
    def f(u, v):
        t = tau * u
        r = 6 + 36 * v ** 1.6 + 2.4 * sin(v * 34)
        bx, bz = 7 * sin(v * 5), 7 * cos(v * 4) - 7
        return (cos(t) * r + bx, v * 130, sin(t) * r + bz)
    return sheet(Mat(None, tex='ridges', two=True), f, 12, 14, (3, 9))


def air_bubble():
    """Running Out of Air: 40 across, thin, a light on its shoulder; the color given: all of it"""
    m = ball(Mat(None, shine=0xc0c0c0), 20, 14, 9)
    return m


def coffin():
    """Coffin Dance: open, 78 long along z (his head to -z), 30 wide, its bottom at the origin: dark wood, a white lining, gold handles"""
    wood = Mat(0x5c3018, 0x2c140a, 'wood', shine=0x302018)
    satin = Mat(0xf8f0f0, 0xc8b8c8, 'cloth')
    out = [(-9, -39), (9, -39), (16, 18), (10, 39), (-10, 39), (-16, 18)]
    m = Mesh()
    m.add(plate(wood, out, 2.4, 0.5, uv=0.05), (0, 1.2, 0), (-90, 0, 0))
    m.add(plate(satin, [(x * 0.88, y * 0.94) for x, y in out], 1.6, 0.2, uv=0.05), (0, 3.0, 0), (-90, 0, 0))
    n = len(out)
    for k in range(n):
        (x0, z0), (x1, z1) = out[k], out[(k + 1) % n]
        cx, cz, dx, dz = (x0 + x1) / 2, (z0 + z1) / 2, x1 - x0, z1 - z0
        ln = (dx * dx + dz * dz) ** 0.5
        yaw = -math.degrees(math.atan2(dz, dx))
        m.add(box(wood, ln + 1.2, 13, 1.8, 0.4, uv=0.05), (cx, 7.5, -cz), (0, -yaw, 0))
        m.add(box(GOLD, ln + 1.8, 1.1, 2.4, 0.3), (cx, 14.2, -cz), (0, -yaw, 0))
        m.add(box(satin, ln * 0.94, 10, 0.9, 0.2, uv=0.05), (cx * 0.9, 8.4, -cz * 0.955), (0, -yaw, 0))
    for side in (1, -1):
        for z in (-26, -4, 18):
            x = 12.6 - (z + 4) * 0.115
            m.add(tube(GOLD, [(side * (x + 1.2), 9, z - 5), (side * (x + 3.6), 7.4, z - 4), (side * (x + 3.6), 7.4, z + 4), (side * (x + 1.2), 9, z + 5)], 0.8, 5))
    m.add(ball(Mat(0xffffff, 0xd0c8d8, 'cloth'), (8, 2.6, 5), 9, 5), (0, 5.4, -30))
    return m


def suit_front():
    """What makes a suit of a tunic: a pleated white shirt between black lapels, a bow tie, buttons, a rose; 14 wide, 16 tall, its middle at the origin, facing +z"""
    black, satin = Mat(0x202028, 0x08080c, 'cloth'), Mat(0x1c1c24, shine=0x50546c)
    m = Mesh()
    white = Mat(0xffffff, 0xc8ccd8, 'hair')
    m.add(loft(white, [((0, -7, 0.4), 0.8, 0.9), ((0, -2, 1.3), 2.6, 1.1), ((0, 4, 1.4), 4.0, 1.3), ((0, 7.6, 0.4), 4.2, 1.2)], 14, up=(0, 0, 1), uv=(3, 1)))
    red = Mat(0xd01c30, shine=0x906070)
    for s in (1, -1):
        m.add(loft(black, [((s * 1.0, -8, 0.8), 1.2, 0.8), ((s * 3.6, -2, 1.7), 2.1, 0.9), ((s * 5.9, 3.4, 1.3), 2.3, 1.0), ((s * 5.0, 7.8, 0.2), 1.4, 0.8)], 8, up=(0, 0, 1), uv=(1, 2)))
        # A lapel over it: a point out, a notch, a collar
        shape = [(1.0, -5.6), (2.3, -2.4), (5.2, 3.4), (4.2, 3.8), (4.9, 4.8), (4.4, 7.9), (3.4, 7.9), (2.6, 1.8), (1.0, -3.6)]
        m.add(plate(satin, [(x * s, y) for x, y in shape], 0.7, 0.25).bend(lambda x, y, z: (x, y, z + 2.75 - 0.05 * (y - 1) ** 2 * 0.6)))
        # A wing of the collar, the bow's half with its folds
        m.add(plate(Mat(0xffffff), [(s * 0.3, 7.9), (s * 2.6, 8.3), (s * 1.6, 6.9)], 0.5, 0.15), (0, 0, 2.2))
        m.add(loft(red, [((s * 0.5, 6.4, 2.9), 0.65, 0.6), ((s * 1.5, 6.5, 3.1), 1.25, 0.95), ((s * 3.0, 6.6, 2.7), 1.95, 0.9), ((s * 3.7, 6.6, 2.4), 1.8, 0.45), ((s * 3.8, 6.6, 2.3), 0, 0)], 10, up=(0, 0, 1)))
    m.add(ball(Mat(0xe42840, shine=0x906070), (0.95, 1.1, 0.9), 9, 6), (0, 6.4, 3.3))
    for y in (3.4, 0.6, -2.2):
        m.add(lathe(BLACK, [(0.55, 0), (0.55, 0.25), (0.35, 0.4), (0, 0.3)], 9), (0, y, 2.6 - 0.12 * abs(y - 2)), (90, 0, 0))
    # A rose in the buttonhole
    for k, r in enumerate((1.05, 0.72, 0.4)):
        m.add(lathe(Mat(0xf04058), [(r * 0.3, 0), (r, 0.45), (r * 0.82, 0.7)], 8, lambda a, i, k=k: 1 + 0.10 * cos(3 * a + k)), (-5.0, 1.4, 2.0 + 0.12 * k), (90, 0, 20))
    m.add(plate(Mat(0x40903c), [(0, 0), (-1.5, -0.6), (-0.8, -1.4)], 0.2), (-5.2, 0.8, 2.3))
    return m


def neck():
    """Skibidi Pots: ten units of a long neck, from the origin up, folds around it; the color given: its skin"""
    skin = Mat(None, shine=0x302820)
    prof = []
    for k in range(3):
        y = k * 10 / 3
        prof += [(3.35, y), (3.62, y + 0.35), (3.74, y + 1.6), (3.62, y + 2.95)]
    prof.append((3.35, 10))
    cords = lambda a, i: 1 + 0.06 * max(0, cos(2 * a)) ** 3 - 0.02 * cos(4 * a)
    return lathe(skin, prof, 16, cords)


def cage():
    """Bonk Jail: 84 across, 92 tall, standing at the origin: round iron bars, a dome with a hook, a barred door, a lock"""
    m = Mesh()
    r = 40
    for y, w in ((2, 2.6), (46, 1.7), (74, 2.4)):
        m.add(torus(IRON, r, w, 22, 5), (0, y, 0))
    n = 14
    for k in range(n):
        t = tau * k / n
        c, s = cos(t), sin(t)
        m.add(tube(STEEL, [(c * r, 1, s * r), (c * r, 74, s * r), (c * r * 0.72, 88, s * r * 0.72), (0, 95, 0)], 1.35, 4))
    m.add(ball(IRON, 4.6, 8, 5), (0, 95, 0))
    m.add(torus(IRON, 4.4, 1.2, 10, 5), (0, 103, 0))
    m.add(box(IRON, 11, 13, 5, 1), (0, 46, r + 1.2))
    m.add(lathe(GOLD, [(2.4, 0), (1.8, 0.9), (0, 1)], 8), (0, 47, r + 3.6), (90, 0, 0))
    m.add(plate(Mat(0xf0e8d0, 0xb8a880), [(-14, -6), (14, -6), (14, 6), (-14, 6)], 1.4, 0.4), (0, 66, r + 2.4))
    m.add(box(Mat(0xc02020), 24, 2.4, 0.8, 0.1), (0, 68.4, r + 3.4))
    m.add(box(Mat(0xc02020), 18, 2.4, 0.8, 0.1), (0, 64.0, r + 3.4))
    return m


def dove():
    """Dove Jump: 16 long, facing +z; its wings: dove_wing"""
    white, tail = Mat(0xffffff, 0xb8c0d4, 'feather'), Mat(0xffffff, 0xa8b0c8, 'ramp', two=True)
    m = Mesh()
    m.add(loft(white, [((0, 0.6, -7.4), 0.6, 0.5), ((0, 0.4, -5), 1.7, 1.4), ((0, 0, -1.6), 2.9, 2.8), ((0, 0.2, 2), 3.1, 3.2), ((0, 1.3, 4.8), 2.3, 2.5), ((0, 2.9, 6.6), 1.7, 1.8), ((0, 4.1, 7.9), 1.75, 1.8), ((0, 4.4, 9.2), 1.2, 1.3), ((0, 4.2, 10), 0, 0)], 12, uv=(3, 4)))
    # A fan of a tail
    for k in range(5):
        a = (k - 2) * 15
        m.add(loft(tail, [((0, 0, 0), 0.5, 0.2), ((0, 0.1, -3.4), 1.0, 0.16), ((0, 0.4, -6), 0.9, 0.14), ((0, 0.6, -7), 0, 0)], 4, uv=(0, 0.9)), (0, 0.7 + 0.06 * (k % 2), -5.6), (0, a, 0))
    m.add(loft(Mat(0xe89048), [((0, 4.1, 9.6), 0.62, 0.55), ((0, 3.9, 10.8), 0.4, 0.3), ((0, 3.5, 11.6), 0, 0)], 6))
    m.add(ball(Mat(0xe8dcd0), (0.7, 0.35, 0.5), 6, 4), (0, 4.7, 9.9))
    m.both(ball(BLACK, 0.42, 6, 4), (1.5, 4.8, 8.7))
    for s in (-1, 1):
        m.add(loft(Mat(0xe07068), [((s * 1.0, -2.4, -1), 0.3, 0.3), ((s * 1.0, -3.0, -3.4), 0.25, 0.25), ((s * 1.1, -2.7, -4.4), 0, 0)], 4))
    return m


def dove_wing():
    """The left one (+x), from its shoulder at the origin: long feathers along its back edge, short ones over them"""
    long, short = Mat(0xffffff, 0xa8b4d0, 'quill', two=True), Mat(0xffffff, 0xb0b8d0, 'feather', two=True)
    m = Mesh()
    for k in range(9):
        t = k / 8
        a = math.radians(mix(4, 78, t ** 1.6))
        l = mix(5.8, 8.6, sin(pi * min(1, t * 0.75 + 0.2)))
        m.add(plume(long, (1.2 + 11.8 * t, 0.4 * sin(pi * t) - 0.04 * k, 1.6 * sin(pi * t * 0.8)), (sin(a), 0, -cos(a)), (0, 1, 0), l, 0.95, -0.05, 3))
    for k in range(7):
        t = k / 6
        a = math.radians(mix(0, 66, t ** 1.6))
        m.add(plume(long, (1.0 + 10.6 * t, 0.62, 1.3 * sin(pi * t * 0.8) + 0.5), (sin(a), 0, -cos(a)), (0, 1, 0), 4.4, 1.0, -0.03, 3))
    m.add(loft(short, [((-0.6, 0.1, 0.4), 0.6, 1.8), ((3, 0.5, 0.9), 0.7, 2.2), ((7, 0.6, 1.1), 0.6, 2.0), ((11, 0.4, 0.8), 0.4, 1.4), ((14.4, 0.1, -0.4), 0, 0)], 10, up=(0, 0, 1), uv=(2, 3), closed=(True, False)))
    return m


def goron_ball():
    """Trolley Problem: a Goron rolled up, 60 across, rolling around x: a rocky back all around, spikes of stone, his arms and his face tucked in at the side"""
    skin = Mat(0xd8a058, 0x84501c, 'leather')
    rock = Mat(0x8c7664, 0x3c302a, 'stone')
    m = Mesh()
    m.add(ball(skin, (24, 28, 28), 14, 9, uv=(5, 3)))
    hump = lathe(rock, [(1.0, 0), (0.84, 0.66), (0, 1)], 9, lambda a, i: 1 + 0.07 * sin(4 * a + i), uv=(2, 1))
    for k in range(10):
        t = tau * k / 10
        c, s = cos(t), sin(t)
        m.add(hump, (0, c * 26.4, s * 26.4), (t * 180 / pi, 0, 0), (12.8, 7.6, 8.4))
        for x in (-8, 8):
            m.add(loft(rock, [((x, c * 29, s * 29), 3.8, 3.8), ((x * 1.2, c * 33, s * 33), 2.3, 2.3), ((x * 1.45, c * 38, s * 38), 0, 0)], 5, up=(1, 0, 0)))
    m.both(loft(skin, [((20, -14, 8), 5, 5), ((25, -4, 12), 5.4, 5.4), ((26, 8, 8), 5.0, 5.0), ((24, 14, -2), 5.6, 5.0), ((22, 16, -6), 0, 0)], 9, uv=(2, 2)))
    m.both(lathe(Mat(0xffffff), [(3.0, 0), (2.2, 1.0), (0, 1.4)], 10), (23.6, -2, -6), (0, 0, -90))
    m.both(lathe(BLACK, [(1.5, 0), (0, 0.6)], 8), (24.8, -2, -5.4), (0, 0, -90))
    m.both(tube(Mat(0xf8f8f0), [(23.8, -10, -10), (25.0, -11.5, -5), (24.6, -10, 0)], 1.1, 6))
    return m


def rail():
    """Its track: 60 of it along z: four sleepers, two rails 34 apart"""
    wood = Mat(0x7c5834, 0x48301c, 'wood')
    m = Mesh()
    for z in (-22.5, -7.5, 7.5, 22.5):
        m.add(box(wood, 50, 3, 7, 0.6, uv=0.04), (0, 1.5, z))
    m.both(box(STEEL, 2.6, 4.2, 60, 0.5), (17, 5, 0))
    m.both(box(IRON, 5, 1.0, 60, 0.2), (17, 3.2, 0))
    return m


def switch_lever():
    """The lever that turns it: an iron foot at the origin, an arm 34 up, a red knob"""
    m = Mesh()
    m.add(box(IRON, 16, 5, 12, 1.2), (0, 2.5, 0))
    m.add(lathe(BRASS, [(4.4, 0), (4.4, 3), (0, 3.4)], 9), (0, 5, 0))
    m.add(tube(STEEL, [(0, 6, 0), (6, 34, 0)], 1.5, 6))
    m.add(ball(Mat(0xe02020, shine=0x806060), 3.8, 9, 6), (6.6, 37, 0))
    return m


def ben_statue():
    """BEN: the Elegy's statue of Link, 50 tall, at attention, facing +z: worn plaster, wide eyes that don't blink, that grin"""
    body = Mat(0xb8a07c, 0x7c6448, 'clay')
    tunic = Mat(0x889060, 0x545c38, 'clay')
    hair = Mat(0xc8b070, 0x8c7440, 'clay')
    dark = Mat(0x201410)
    m = Mesh()
    m.add(lathe(body, [(11, 0), (11, 2), (9, 3.2), (0, 3.4)], 10, uv=(3, 1)))
    m.both(loft(Mat(0x7c5438, 0x4c3020, 'clay'), [((3.2, 3.2, 1), 2.6, 3.8), ((3.2, 5.4, 0.6), 2.4, 3.2), ((3.0, 9, 0), 2.1, 2.2)], 7, up=(0, 0, 1)))
    m.both(loft(body, [((3.0, 9, 0), 1.9, 1.9), ((2.8, 15, 0), 2.3, 2.3)], 7, up=(0, 0, 1)))
    m.add(loft(tunic, [((0, 12.4, 0), 7.4, 5.4), ((0, 17, 0), 5.4, 4.0), ((0, 20, 0), 5.2, 3.9), ((0, 27, 0), 6.2, 4.2), ((0, 29.4, 0), 3.4, 3.0), ((0, 30, 0), 0, 0)], 10, up=(0, 0, 1), uv=(3, 2)))
    m.add(torus(Mat(0x5c4028), 5.6, 0.9, 12, 5), (0, 18.4, 0))
    m.both(loft(tunic, [((5.6, 27.6, 0), 2.4, 2.4), ((7.6, 23, 0), 2.0, 2.0)], 7, up=(0, 0, 1)))
    m.both(loft(body, [((7.6, 23.4, 0), 1.6, 1.6), ((8.2, 17, 0.6), 1.5, 1.5), ((8.4, 13.6, 0.8), 1.9, 1.7), ((8.4, 12.4, 0.8), 0, 0)], 7, up=(0, 0, 1)))
    m.add(ball(body, (7.0, 7.4, 6.8), 14, 9, uv=(3, 2)), (0, 36.6, 0.6))
    m.both(loft(body, [((6.4, 36.6, 0), 1.4, 0.8), ((10.6, 38.4, -1.6), 0.8, 0.6), ((12.6, 39.4, -2.4), 0, 0)], 6, up=(0, 0, 1)))
    m.add(loft(hair, [((-6.4, 38.6, 3.4), 0, 0), ((-3.4, 41.6, 5.6), 2.4, 1.8), ((0.4, 42.4, 6.4), 3.0, 1.8), ((4.2, 41.2, 5.6), 2.4, 1.8), ((6.6, 37.6, 3.6), 0, 0)], 7, up=(0, 0, 1), uv=(1, 3)))
    m.add(loft(tunic, [((0, 40.6, -0.4), 7.4, 7.0), ((0, 44, -1.4), 6.4, 6.0), ((0, 46.4, -5), 4.2, 3.6), ((0, 44.6, -11), 2.6, 2.2), ((0, 40, -15), 0, 0)], 11, up=(0, 0.2, 1), uv=(3, 3)))
    # The face
    m.both(ball(Mat(0xf8f0dc), (2.2, 2.6, 1.0), 10, 6), (2.8, 37.0, 6.4), (0, 20, 0))
    m.both(ball(dark, (0.8, 0.9, 0.5), 7, 4), (2.9, 36.9, 7.4), (0, 20, 0))
    m.add(loft(body, [((0, 36.4, 6.6), 0.7, 0.5), ((0, 34.8, 8.2), 0.8, 0.7), ((0, 34.2, 7.2), 0, 0)], 6))
    m.add(loft(dark, [((-4.4, 34.4, 5.3), 0, 0), ((-2.6, 32.4, 6.3), 1.0, 0.6), ((0, 31.7, 6.8), 1.3, 0.7), ((2.6, 32.4, 6.3), 1.0, 0.6), ((4.4, 34.4, 5.3), 0, 0)], 7, up=(0, 0, 1)))
    for k in range(7):
        x = -2.7 + 0.9 * k
        m.add(box(Mat(0xf0e4c8), 0.74, 1.3, 0.5, 0.1), (x, 31.9 + 0.1 * x * x, 7.35 - 0.09 * x * x))
    m.add(tube(Mat(0x5c4a34), [(-1, 29, 4.3), (0.6, 25, 4.4), (-0.4, 21, 4.2)], 0.3, 3))
    return m


def fly():
    """Fly on the Screen: 46 long, its head to +y, its back to +z (to who looks at the glass); fly_wing goes on (+-5, 4, 6)"""
    grey = Mat(0x4c5870, 0x181c24, 'hair', shine=0x506888)
    belly = Mat(0x1c9c78, 0x0c3430, 'bands', shine=0x90ffd8, env='metal')
    eye, rim = Mat(0xb81420, 0x5c0810, 'dimples', shine=0xc09090), Mat(0xe8e0d0)
    leg = Mat(0x201c1c, shine=0x484040)
    m = Mesh()
    m.add(loft(belly, [((0, 2, 4), 4, 4), ((0, -3, 4.4), 8.6, 7.4), ((0, -7, 4.5), 9.7, 8.1), ((0, -11, 4.2), 9.7, 8), ((0, -15, 3.9), 8.6, 7.1), ((0, -19, 3.4), 6.6, 5.6), ((0, -23.5, 2.6), 2.4, 2.2), ((0, -24.6, 2.4), 0, 0)], 14, up=(0, 0, 1), uv=(2, 3)))
    m.add(ball(grey, (8.4, 8.8, 7.4), 13, 8, uv=(3, 2)), (0, 5, 4.8))
    m.add(ball(grey, (5.4, 4.4, 4.6), 10, 6), (0, 15, 4.4))
    # Bristles on its back
    for x, y in ((-3.5, 9), (3.5, 9), (-4.6, 3), (4.6, 3), (-2.4, -14), (2.4, -14)):
        m.add(loft(leg, [((x, y, 11), 0.22, 0.22), ((x * 1.25, y - 3.2, 14.4), 0, 0)], 3))
    for side in (1, -1):
        m.add(ball(eye, (4.2, 5.0, 4.4), 13, 8, uv=(5, 3)), (side * 4.4, 17, 5.4), (0, 0, side * -18))
        m.add(tube(leg, [(side * 1.2, 19, 6), (side * 1.9, 21.6, 7.4), (side * 3.4, 23.4, 7.0)], [0.6, 0.45, 0.2], 5))
        for y, a in ((10, 34), (4, 4), (-1, -36)):
            c, s = cos(math.radians(a)), sin(math.radians(a))
            m.add(tube(leg, [(side * 6, y, 2.6), (side * (6 + 8 * c), y + 8 * s, 6.6), (side * (6 + 15 * c), y + 17 * s, 0.6), (side * (6 + 19 * c), y + 20 * s, 0)], [1.15, 0.95, 0.55, 0.4], 6))
            m.add(ball(leg, 1.15, 6, 4), (side * (6 + 8 * c), y + 8 * s, 6.6))
    m.add(lathe(leg, [(0.8, 0), (0.7, 5), (1.9, 6), (1.2, 6.8), (0, 7)], 8), (0, 17, 1.6), (25, 0, 0))
    return m


def fly_wing():
    """Its right wing (+x), from the shoulder at the origin back along -y, 27 long"""
    # (Laid out flat, then stood up)
    m = Mesh()
    m.add(wing(Mat(0xe0ecf8, 0x485468, 'panes', two=True), 44, -14, 28, 8, 7, 2.2), (1, 0, 0), (-90, 0, 0))
    return m.bend(lambda x, y, z: (x, y, z + 0.06 * -y))


def wing(mat, a0, a1, reach, nu, nv, camber, lobes=0.0, dots=()):
    """An insect's, flat over y 0: from the origin, a fan between two angles (degrees: 0 is +z, 90 is +x), `reach` long, its veins fanning out along it; dots: white ones on its dark edge, at these u"""
    def f(u, v):
        a = math.radians(mix(a0, a1, 0.5 + (u - 0.5) * sin(pi * clamp(0.12 + v * 0.8)) ** 0.6))
        r = reach * v * (1 - 0.34 * abs(2 * u - 1) ** 2.4 + lobes * sin(pi * 5 * u) * v)
        return (r * sin(a), camber * sin(pi * min(1, v)) * (0.6 + 0.4 * sin(pi * u)), r * cos(a))
    m = sheet(mat, f, nu, nv, uv=(1, 1))
    for u in dots:
        x, y, z = f(u, 0.93)
        for h in (0.1, -0.1):
            m.add(lathe(Mat(0xfff8e0, glow=True, two=True), [(reach * 0.036, 0), (0, 0)], 6), (x, y + h, z))
    return m


def wiper():
    """Windshield: its hinge at the origin, its steel arm up along +y, a rubber blade from 60 to 222"""
    m = Mesh()
    m.add(lathe(BLACK, [(13, 0), (13, 3), (10, 6), (0, 7)], 14), (0, 0, 0), (90, 0, 0))
    m.add(loft(STEEL, [((0, 0, 7), 7, 2.6), ((0, 40, 9), 5, 2.4), ((0, 138, 9), 3.2, 2)], 8, up=(0, 0, 1)))
    m.add(box(BLACK, 12, 14, 6, 1.4), (0, 141, 7))
    # The bridge that holds the blade, and the blade: a spine and its lip
    m.add(tube(STEEL, [(0, 78, 4), (0, 100, 8), (0, 141, 9), (0, 182, 8), (0, 204, 4)], 1.8, 6))
    for y in (78, 119, 163, 204):
        m.add(box(BLACK, 8, 5, 5, 1), (0, y, 3))
    m.add(box(RUBBER, 5.4, 164, 2.6, 0.6), (0, 141, 1.6))
    m.add(box(Mat(0x303438, shine=0x505458), 1.8, 162, 2.4), (-1.4, 141, -0.6))
    return m


def mud_splat():
    """Windshield: wet mud on the glass, some 40 across, in the plane of x and y: a lump with arms, drops beside it, grit in it"""
    mud = Mat(0x70481f, shine=0x605040)
    m = splat(mud, 0.4, 13.5, 4.6, ((0.3, 0.55, 0.26), (1.25, 0.42, 0.24), (2.2, 0.62, 0.25), (3.3, 0.40, 0.3), (4.15, 0.58, 0.23), (5.3, 0.5, 0.27)),
              drops=((25, 9.6, 2.6), (-18.5, 19, 3.0), (-16, -21, 2.5), (15, -21, 3.1), (7, 22, 1.9), (-24, -4, 1.9)))
    for x, y, r in ((-4, 3, 1.5), (5, -3, 1.2), (1, 7, 1.0), (-6, -5, 1.1), (8, 4, 0.9)):
        m.add(chipped(Mat(0x8c6c48, 0x4c3420, 'stone'), (r, r, r), int(x + 9), 8, 7, 5), (x, y, 3.6))
    return m


def mud_smear():
    """What the blade leaves of it: 60 long along x, thin, streaked, thick where the blade let go"""
    mud = Mat(0x805830, shine=0x504030)
    m = Mesh()
    for y, a, b, w in ((10, -24, 18, 1.5), (7, -29, 27, 2.1), (3.4, -30, 24, 1.7), (0.2, -23, 30, 2.3), (-3.4, -30, 20, 1.6), (-6.4, -27, 27, 2.0), (-9.8, -16, 24, 1.3)):
        m.add(loft(mud, [((a, y, 0.1), 0, 0), ((a + 4, y + 0.3, 0.2), w * 0.5, 0.45), ((mix(a, b, 0.4), y - 0.3, 0.3), w * 0.8, 0.55), ((mix(a, b, 0.7), y + 0.2, 0.3), w * 0.7, 0.6), ((b - 4, y, 0.4), w, 1.1), ((b - 1, y - 0.1, 0.4), w * 0.8, 1.0), ((b, y, 0.2), 0, 0)], 7, up=(0, 0, 1)))
    for x, y, r in ((29, 4.6, 1.2), (31, -3.0, 0.9), (26, -9, 1.0), (22, 11, 0.8)):
        m.add(ball(mud, (r * 1.3, r, r * 0.7), 8, 4), (x, y, 0.2))
    return m


def seaweed():
    """Fish Tank: four wavy leaves of a water plant from the origin up, the tallest 104"""
    a, b = Mat(0x38a048, 0x0c4828, 'veins', two=True), Mat(0x78b838, 0x2c5c14, 'veins', two=True)
    m = Mesh()
    for k, (x, tall, wide, ph) in enumerate(((-12, 74, 4.6, 0.0), (-3, 104, 5.4, 1.4), (6, 88, 4.8, 2.6), (14, 56, 4.4, 4.0))):
        m.add(sheet(a if k % 2 == 0 else b, lambda u, v: (x + sin(v * 7 + ph) * (2 + 5 * v) + (u * 2 - 1) * wide * (1 - v ** 3) * (0.75 + 0.25 * cos(v * 28)), tall * v, cos(v * 5 + ph) * 4 + (k % 2) * 4), 2, 12, uv=(1, 4)))
    return m


def tank_castle():
    """Fish Tank: a small stone castle, 76 tall, 64 wide, at the origin: a keep with a gate, two towers with roofs"""
    stone = Mat(0xd8b8a8, 0x907468, 'stone')
    roof = Mat(0x5870c8, 0x283468, 'ridges', shine=0x303858)
    dark = Mat(0x201828)
    m = Mesh()
    m.add(box(stone, 40, 34, 20, 1.2, 0.05), (0, 17, 0))
    for x in (-15, -5, 5, 15):
        m.add(box(stone, 6, 6, 21, 0.8, 0.05), (x, 37, 0))
    for x, y, r in ((-23, 48, 9.6), (23, 40, 9.6)):
        m.add(lathe(stone, [(r + 1, 0), (r, 3), (r, y - 5), (r + 2, y - 1), (r + 2, y + 2)], 11, uv=(3, 4)), (x, 0, 2))
        m.add(lathe(roof, [(r + 4, y), (r * 0.5, y + 15), (0, y + 27)], 11, uv=(3, 2)), (x, 0, 2))
        m.add(plate(dark, [(-1.8, 0), (1.8, 0), (1.8, 6), (0, 8.4), (-1.8, 6)], 0.6), (x, y - 18, 2 + r))
    gate = [(-7.5, 0), (7.5, 0), (7.5, 11), (5.4, 16), (0, 18.6), (-5.4, 16), (-7.5, 11)]
    m.add(plate(Mat(0xb89888, 0x705848, 'stone'), [(x * 1.32, y * 1.16) for x, y in gate], 2, 0.4), (0, 0, 10.4))
    m.add(plate(dark, gate, 1), (0, 0, 11.6))
    for x in (-13.5, 13.5):
        m.add(plate(dark, [(-1.6, 0), (1.6, 0), (1.6, 5), (0, 7), (-1.6, 5)], 0.6), (x, 19, 10.2))
    return m


def tank_fish():
    """Fish Tank: 44 long, swimming to +x, its middle at the origin: white bands, fins; the color given: its body"""
    skin = Mat(None, shine=0x303030)
    band = Mat(0xf8f8f8, shine=0x303030)
    fin = Mat(None, tex='ridges', two=True)
    m = Mesh()
    line = [((-13, 0, 0), 1.4, 3.6), ((-8, 0, 0), 3.4, 7.4), ((-4, 0, 0), 4.6, 9.8), ((-1, 0, 0), 5.2, 11.0), ((5, 0, 0), 5.6, 11.4), ((9, 0, 0), 5.2, 10.2), ((12, 0, 0), 4.6, 8.4), ((17, 0, 0), 2.8, 4.8), ((20, 0, 0), 0, 0)]
    for mat, i, j in ((skin, 0, 1), (band, 1, 3), (skin, 3, 5), (band, 5, 6), (skin, 6, 8)):
        m.add(loft(mat, line[i:j + 1], 11))
    m.add(plate(fin, [(-12, 0), (-18, 8), (-24, 10), (-21, 0), (-24, -10), (-18, -8)], 1.0, 0.3))
    m.add(plate(fin, [(-8, 7), (8, 10), (4, 17), (-5, 16)], 0.9, 0.2))
    m.add(plate(fin, [(-6, -8), (-8, -14), (-1, -15), (4, -10)], 0.9, 0.2))
    for side in (1, -1):
        m.add(ball(Mat(0xffffff), (2.3, 2.5, 1.0), 8, 4), (14.4, 2.2, side * 3.4))
        m.add(ball(BLACK, (1.3, 1.5, 0.7), 7, 4), (14.9, 2.2, side * 4.2))
        m.add(plate(fin, [(0, 0), (-7, 3), (-8, -4), (-3, -4)], 0.8, 0.2), (3, -2, side * 5.4), (0, side * -28, 0))
    return m


def tank_gravel():
    """Fish Tank: its bottom: 344 wide along x, a bed 12 high in front of the picture's lower edge, with round pebbles, a shell, a starfish"""
    m = Mesh()
    bed = Mat(0xd8c094, 0x74583c, 'stone')
    m.add(loft(bed, [((x, 0.6 * sin(x * 0.07), 0), 9, 9.2 + 1.1 * sin(x * 0.05 + 1)) for x in (-172, -138, -104, -70, -36, 0, 36, 70, 104, 138, 172)], 8, uv=(1, 14), closed=(True, True)))
    colors = (0x4cb0e8, 0xf0ece0, 0xf07868, 0x94a4b8, 0xf8cc50, 0x78c060)
    for k in range(27):
        x = -166 + k * 12.7 + noise(k, 1, 5) * 4
        r = 3.8 + 3.6 * noise(k, 2, 5)
        m.add(lathe(Mat(colors[k * 7 % 6], shine=0x505050), [(1, -0.1), (0.74, 0.5), (0, 0.72)], 7), (x, 7.4 + 2 * noise(k, 3, 5), 3 + 4 * noise(k, 4, 5)), (18, k * 47, 0), (r * 1.25, r, r))
    star = Mat(0xf88838, 0xb84818, 'leather')
    for k in range(5):
        a = tau * k / 5 + 0.3
        m.add(loft(star, [((-62, 13, 8), 3, 2.0), ((-62 + 4.6 * sin(a), 13 + 4.6 * cos(a), 8.2), 2.2, 1.5), ((-62 + 9 * sin(a), 13 + 9 * cos(a), 7.6), 0, 0)], 6, up=(0, 0, 1)))
    shell = Mat(0xffd8c8, 0xd07870, 'ridges')
    m.add(sheet(shell, lambda u, v: (88 + 10 * v * sin(2.2 * (u - 0.5)), 8 + 10.5 * v * cos(2.2 * (u - 0.5)), 7 + 4 * sin(pi * v) * cos(2 * (u - 0.5)) + 0.7 * cos(tau * 6 * u) * v), 14, 4, uv=(1, 1)))
    return m


def toll_booth():
    """Toll Booth: a guard's hut 92 tall, 46 wide, at the origin, its window to +z: striped walls, a roof, a sign with a rupee"""
    white, red = Mat(0xf0ece0, 0xb0a898, 'worn'), Mat(0xd03028, shine=0x402020)
    wood = Mat(0x8c5c34, 0x4c2c14, 'wood')
    m = Mesh()
    m.add(box(Mat(0x90949c, 0x5c6068, 'worn'), 52, 6, 46, 1.2, 0.05), (0, 3, 0))
    m.add(box(white, 42, 32, 36, 1, 0.05), (0, 22, 0))
    for y in (13, 25):
        m.add(box(red, 42.8, 5.4, 36.8, 0.6), (0, y, 0))
    m.add(box(wood, 48, 3, 42, 0.8, 0.08), (0, 39.5, 1.5))
    m.add(box(Mat(0x101820), 34, 26, 30), (0, 53, -2))
    for x in (-19, 19):
        for z in (-16, 16):
            m.add(box(white, 4.4, 30, 4.4, 0.6, 0.05), (x, 55, z))
    roof = Mat(0x3868a8, 0x1c3868, 'ridges')
    m.add(box(wood, 50, 3, 44, 0.8, 0.08), (0, 70.5, 0))
    m.add(lathe(roof, [(37, 72), (20, 83), (0, 91)], 4, uv=(4, 2)), (0, 0, 0), (0, 45, 0))
    # The sign: a green rupee on white
    m.add(plate(wood, [(-16, -7), (16, -7), (16, 7), (-16, 7)], 2, 0.4), (0, 74.5, 27.2))
    m.add(plate(white, [(-14.4, -5.6), (14.4, -5.6), (14.4, 5.6), (-14.4, 5.6)], 1), (0, 74.5, 28.6))
    m.add(plate(Mat(0x28c840, shine=0x90f0a0), [(0, -5), (3, -2.6), (3, 2.6), (0, 5), (-3, 2.6), (-3, -2.6)], 1.6, 0.8), (0, 74.5, 29.6))
    return m


def toll_arm():
    """Toll Booth's barrier: from its hinge at the origin 120 along +x, red and white, a lamp at its end"""
    m = Mesh()
    m.add(box(IRON, 10, 12, 8, 1.2), (-4, 0, 0))
    for k in range(6):
        m.add(box(Mat(0xe02c24, shine=0x402020) if k % 2 == 0 else Mat(0xf4f0e8, shine=0x303030), 20, 5.6, 3, 0.5), (11 + 20 * k, 0, 0))
    m.add(ball(Mat(0xffa020, glow=True), 3.4, 8, 5), (122, 0, 0))
    return m


def poison_skull():
    """Poisoned: a small skull 16 tall that rises from him, its middle at the origin, facing +z; the color given: its bone"""
    bone, dark, glow = Mat(None, tex='ramp'), Mat(0x0c1808), Mat(0xc0ff60, glow=True)
    m = Mesh()
    # The dome, brows, cheekbones and the upper jaw in one
    m.add(blob(bone, [(0, 3.4, -0.6, 6.4), (0, 4.6, 0.8, 5.6), (3.0, 3.4, 4.4, 2.7), (-3.0, 3.4, 4.4, 2.7), (4.3, -1.7, 3.0, 2.0), (-4.3, -1.7, 3.0, 2.0), (0, -3.0, 3.6, 3.3)], 18, 13, uv=(1, 1), mid=(0, 1.6, 0.6)))
    for s in (-1, 1):
        m.add(ball(dark, (2.3, 2.5, 1.7), 11, 7), (s * 2.9, 1.0, 5.9), (0, s * 20, s * -14))
        m.add(ball(glow, 0.62, 6, 4), (s * 2.8, 0.9, 7.5))
        m.add(loft(dark, [((s * 0.25, -0.6, 7.2), 0.2, 0.5), ((s * 0.85, -2.5, 7.1), 0.75, 0.6)], 6, up=(0, 0, 1)))
    ivory = Mat(0xf4f0d8, 0xb0a880, 'ramp')
    for k in range(6):
        a = (k - 2.5) * 0.36
        m.add(box(ivory, 1.5, 2.3, 1.1, 0.3), (4.1 * sin(a), -5.6, 2.4 + 4.3 * cos(a)), (0, math.degrees(a), 0))
        if 0 < k < 5:
            m.add(box(ivory, 1.4, 1.7, 1.0, 0.3), (3.9 * sin(a), -8.0, 2.2 + 4.0 * cos(a)), (0, math.degrees(a), 0))
    # A jaw hanging a little open
    m.add(tube(bone, [(-4.1, -1.4, 1.9), (-4.4, -4.4, 1.7), (-4.3, -7.6, 2.2), (-2.9, -9.7, 4.7), (0, -10.0, 6.1), (2.9, -9.7, 4.7), (4.3, -7.6, 2.2), (4.4, -4.4, 1.7), (4.1, -1.4, 1.9)], [0.9, 1.25, 1.4, 1.4, 1.5, 1.4, 1.4, 1.25, 0.9], 7, uv=(1, 1), closed=(True, True)))
    return m


def bar_head():
    """The Bar Bites Back: the chaos bar's own snake, its head 22 long from the neck at the origin to +z: gilded, brows down, the bar's medal on its brow. Its lower jaw: bar_jaw"""
    m = Mesh()
    dark = Mat(0x2c1c44, shine=0x685090)
    m.add(loft(dark, [((0, 1, -5), 4.0, 3.6), ((0, 1.6, 0), 6.0, 4.8), ((0, 2.6, 5), 9.4, 6.2), ((0, 2.8, 10), 9.0, 5.8), ((0, 2.2, 16), 6.2, 4.2), ((0, 1.4, 21), 4.2, 2.8), ((0, 1.2, 23), 0, 0)], 12, uv=(3, 2), shape=lambda a, i: 1 if sin(a) > -0.2 else 0.7))
    # Its brows, gilded, over angry eyes
    m.both(loft(GOLD, [((9.6, 5.0, 3.0), 0, 0), ((8.6, 7.6, 6.0), 1.9, 1.5), ((5.8, 6.6, 12.5), 1.8, 1.4), ((3.2, 4.8, 16.4), 0, 0)], 7))
    m.both(ball(Mat(0xffe860, glow=True), (2.2, 2.0, 2.9), 8, 5), (6.6, 4.9, 10.4))
    m.both(ball(Mat(0x100818), (0.9, 1.9, 1.0), 6, 4), (7.9, 4.8, 12.0))
    # Nostrils, fangs
    m.both(ball(BLACK, (0.7, 0.5, 0.8), 5, 3), (1.7, 3.6, 20.4))
    fang = Mat(0xfff8e8, 0xd8c8a0, 'ramp')
    m.both(loft(fang, [((3.5, 0.6, 17.2), 1.3, 1.3), ((3.5, -3.4, 18.0), 0.9, 0.9), ((3.4, -7.2, 16.6), 0, 0)], 6, up=(0, 0, 1)))
    m.both(loft(fang, [((5.4, 0.6, 13.0), 0.9, 0.9), ((5.4, -2.6, 13.0), 0, 0)], 5, up=(0, 0, 1)))
    # The medal: a ring of gold, purple in it, a swirl of two arms
    m.add(lathe(GOLD, [(4.9, 0), (4.9, 1.0), (4.0, 1.7), (3.4, 1.0)], 14), (0, 7.8, 6.2), (14, 0, 0))
    m.add(lathe(Mat(0x8038e0, shine=0x9068c0), [(3.6, 0.9), (0, 1.5)], 12), (0, 7.8, 6.2), (14, 0, 0))
    for k in range(2):
        m.add(loft(Mat(0xf0d0ff, glow=True), [((0, 9.6, 6.3), 0.7, 0.4), ((1.5 * (1 - 2 * k), 9.4, 6.9 - 1.4 * k), 0.7, 0.4), ((2.3 * (1 - 2 * k), 9.3, 5.4 + 1.6 * k), 0.5, 0.3), ((1.2 * (1 - 2 * k), 9.6, 4.0 + 4.0 * k), 0, 0)], 5))
    # A gilded collar where the bar begins
    m.add(torus(GOLD, 5.2, 1.3, 14, 6), (0, 1.0, -4.4), (90, 0, 0))
    return m


def bar_jaw():
    """Its lower jaw, from its hinge at the origin to +z, a forked tongue on it"""
    m = loft(Mat(0x2c1c44, shine=0x685090), [((0, -0.6, 0), 6.6, 1.8), ((0, -0.8, 6), 7.2, 2.0), ((0, -0.6, 13), 5.2, 1.7), ((0, -0.2, 18), 3.2, 1.2), ((0, 0, 19.6), 0, 0)], 10, uv=(2, 1))
    m.add(loft(Mat(0xd04870, 0xa02850, 'ramp'), [((0, 0.9, 2), 5.0, 0.5), ((0, 1.1, 9), 4.6, 0.5), ((0, 1.1, 15.4), 2.2, 0.4)], 8))
    m.add(loft(Mat(0xff5078), [((0, 1.7, 6), 1.2, 0.4), ((0, 2.4, 16), 1.1, 0.4), ((0, 2.0, 23), 1.0, 0.35)], 5))
    m.both(loft(Mat(0xff5078), [((0.4, 2.0, 22.6), 0.6, 0.35), ((1.8, 2.6, 26), 0.5, 0.3), ((3.0, 4.0, 28.6), 0, 0)], 5))
    m.both(loft(Mat(0xfff8e8, 0xd8c8a0, 'ramp'), [((2.8, 0.4, 15.6), 0.8, 0.8), ((2.8, 4.2, 15.4), 0, 0)], 5, up=(0, 0, 1)))
    return m


def bar_piece():
    """A piece of its body, 11.5 long to +z, 5 around: glass full of light between gilded rings; the color given: its light"""
    m = loft(Mat(None, shine=0x605070), [((0, 0, -0.6), 4.0, 4.0), ((0, 0, 2.5), 5.0, 5.0), ((0, 0, 8.5), 5.0, 5.0), ((0, 0, 11.8), 4.0, 4.0)], 11, uv=(3, 1))
    m.add(torus(GOLD, 4.6, 1.3, 12, 6), (0, 0, 0.6), (90, 0, 0))
    # A ridge along its back
    m.add(loft(GOLD, [((0, 4.6, 2), 0.9, 0.6), ((0, 7.4, 4.0), 0.8, 1.6), ((0, 5.0, 9), 0, 0)], 5))
    return m


def bar_tail():
    """Its end, 26 long to -z from the origin, a rattle of gold rings"""
    m = loft(Mat(None, shine=0x605070), [((0, 0, 11), 4.6, 4.6), ((0, 0, 4), 4.4, 4.4), ((0, 0.4, -6), 3.0, 3.0), ((0, 1.6, -13), 1.8, 1.8)], 10, uv=(3, 2))
    for k in range(4):
        m.add(ball(GOLD, (3.0 - k * 0.45, 3.0 - k * 0.45, 2.0), 9, 5), (0, 2.0 + k * 1.3, -14.4 - k * 2.9), (-14 * k, 0, 0))
    m.add(torus(GOLD, 4.7, 1.2, 12, 6), (0, 0, 4.4), (90, 0, 0))
    return m


def to_chest(m):
    """Into the frame of Link's LIMB_UPPER: +x up his spine, +y ahead, +z to his left"""
    return m.bend(lambda x, y, z: (y, z, x))


def to_hips(m):
    """Into the frame of his LIMB_WAIST, thighs and shins: +x down, +y behind him, +z to his left"""
    return m.bend(lambda x, y, z: (-y, -z, x))


def cap(mat, r=1.0):
    """Link's cap, for the dolls, in his head's units: its brim around his brow, its tail behind him"""
    m = loft(mat, [((0, 560, 150), 560 * r, 590 * r), ((0, 760, 130), 575 * r, 600 * r), ((0, 1020, 20), 500 * r, 520 * r), ((0, 1190, -170), 380 * r, 400 * r), ((0, 1180, -480), 290 * r, 290 * r), ((0, 960, -800), 200 * r, 200 * r), ((0, 640, -960), 110 * r, 110 * r), ((0, 420, -960), 0, 0)], 11, up=(0, 0, 1), uv=(3, 3))
    m.add(loft(mat, [((0, 540, 150), 590 * r, 625 * r), ((0, 600, 150), 620 * r, 655 * r), ((0, 680, 150), 590 * r, 625 * r)], 12, up=(0, 0, 1), uv=(3, 1)))
    return m


def slinky_ring():
    """Slinky Link: one turn of the spring that is his middle, 11 across, flat around the origin; the color given: its metal"""
    return torus(Mat(None, shine=0xa8a8b0, env='metal'), 4.8, 0.62, 20, 6)


def toy_head():
    """Toy Brick Link's, in his head's frame: a yellow drum with a printed smile, his cap pressed on it"""
    skin = Mat(0xf8c420, shine=0x9c8850)
    m = lathe(skin, [(0, -260), (290, -260), (300, -245), (300, -150), (300, -150), (455, -150), (505, -125), (530, -80), (530, 770), (505, 830), (455, 860), (0, 860)], 26)
    m = m.bend(lambda x, y, z: (x, y, z + 180))
    ink, r = Mat(0x201810), 537
    at = lambda a, y, o=0: ((r + o) * sin(a), y, 180 + (r + o) * cos(a))

    def printed(mat, outline, o=0.0):
        """Flat on the drum: an outline of (angle, height)"""
        q = Mesh()
        mid = (sum(p[0] for p in outline) / len(outline), sum(p[1] for p in outline) / len(outline))
        for a, b in zip(outline, outline[1:] + outline[:1]):
            q.tri(mat, (at(*mid, o), (0, 0)), (at(*a, o), (0, 0)), (at(*b, o), (0, 0)))
        return q if sum((a[0] - mid[0]) * (b[1] - mid[1]) - (a[1] - mid[1]) * (b[0] - mid[0]) for a, b in zip(outline, outline[1:] + outline[:1])) > 0 else q.bend(lambda x, y, z: (x, y, z)).flip()
    oval = lambda a, y, w, h, n=12: [(a + w * cos(tau * k / n), y + h * sin(tau * k / n)) for k in range(n)]
    for s in (1, -1):
        m.add(printed(ink, oval(s * 0.40, 330, 0.125, 108)))
        m.add(printed(Mat(0xffffff, glow=True), oval(s * 0.40 + 0.045, 376, 0.045, 34, 8), 6))
        brow = [(s * 0.20, 478), (s * 0.40, 540), (s * 0.60, 500), (s * 0.60, 524), (s * 0.40, 580), (s * 0.19, 512)]
        for a, b, c, d in ((0, 1, 4, 5), (1, 2, 3, 4)):
            m.add(printed(Mat(0x7c4c10), [brow[a], brow[b], brow[c], brow[d]], 4))
        # Hair at the sides, printed: locks that end in points
        for a0, a1, low in ((0.74, 0.92, 330), (0.90, 1.12, 190), (1.10, 1.34, 60), (1.32, 1.62, 190)):
            m.add(printed(Mat(0xe09418, 0xa86008, 'hair'), [(s * a0, 800), (s * a1, 800), (s * (a1 + 0.02), 520), (s * (a0 + a1) / 2, low), (s * (a0 - 0.01), 540)], 6))
    smile = [(-0.44, 128), (-0.28, 62), (0, 32), (0.28, 62), (0.44, 128)]
    for (a, y), (b, z) in zip(smile, smile[1:]):
        m.add(printed(ink, [(a, y - 17), (b, z - 17), (b, z + 17), (a, y + 17)]))
    m.add(printed(Mat(0xc89810), [(0.36, 92), (0.52, 120), (0.50, 146), (0.44, 128)], 3))
    m.add(cap(Mat(0x2c9040, shine=0x509060), 1.02))
    return to_head(m)


def toy_chest():
    """His chest, from his waist at the origin, in LIMB_UPPER's frame: a slab narrower at the top, a belt and a strap printed on it; the color given: his tunic"""
    m = Mesh()
    a, b = 4.7, 3.5
    pts = [(-a, 0), (a, 0), (b + 0.25, 8.2), (b - 0.5, 8.8), (-b + 0.5, 8.8), (-b - 0.25, 8.2)]
    m.add(plate(Mat(None, shine=0x505050), pts, 4.6, 0.5))
    m.add(lathe(Mat(0xf8c420, shine=0x9c8850), [(1.7, 8.6), (1.7, 10.2), (1.5, 10.4), (0, 10.4)], 16))
    brown = Mat(0x7a4818, shine=0x483018)
    m.add(box(brown, 9.6, 1.5, 5.0, 0.3), (0, 0.95, 0))
    for o in (((-1.3, -1.15), (1.3, -1.15), (0.8, -0.65), (-0.8, -0.65)), ((-1.3, 1.15), (1.3, 1.15), (0.8, 0.65), (-0.8, 0.65)), ((-1.3, -1.15), (-1.3, 1.15), (-0.8, 0.65), (-0.8, -0.65)), ((1.3, -1.15), (1.3, 1.15), (0.8, 0.65), (0.8, -0.65))):
        m.add(plate(GOLD, o, 0.6, 0.14), (0, 0.95, 2.62))
    for z in (2.38, -2.38):
        m.add(loft(brown, [((-3.2, 8.5, z * 0.985), 0.62, 0.3), ((0.3, 5.3, z * 1.015), 0.62, 0.3), ((3.95, 1.7, z * 1.05), 0.62, 0.3)], 6, up=(0, 0, 1), closed=(True, True)))
    m.add(box(GOLD, 1.5, 1.3, 0.4, 0.15), (0.3, 5.3, 2.66), (0, 0, -43))
    m.add(plate(Mat(0xf8f0dc), [(-1.7, 8.6), (0, 5.9), (1.7, 8.6)], 0.4, 0.1), (0, 0, 2.3))
    for k in range(3):
        m.add(tube(Mat(0x7a4818), [(-0.95 + 0.3 * k, 8.1 - 0.75 * k, 2.55), (0.95 - 0.3 * k, 7.7 - 0.75 * k, 2.55)], 0.11, 4))
    # Folds pressed into the skirt under the belt's sides
    m.both(tube(Mat(None, shine=0x505050), [(3.9, 1.9, 2.25), (3.5, 4.4, 2.35), (3.3, 6.4, 2.25)], [0.05, 0.22, 0.05], 5))
    return to_chest(m)


def toy_hips():
    """What his legs hang from, in LIMB_WAIST's frame"""
    tan = Mat(0xf0e4c0, shine=0x202020)
    m = Mesh()
    m.add(box(tan, 9.0, 2.4, 4.4, 0.45), (0, -1.2, 0))
    m.add(plate(tan, [(-2.2, 0.8), (-2.2, -2.8), (-1.3, -3.9), (1.3, -3.9), (2.2, -2.8), (2.2, 0.8)], 1.0, 0.25), (0, -2.4, 0), (0, 90, 0))
    m.add(loft(tan, [((-4.2, -4.35, 0), 0.8, 0.8), ((-4.0, -4.35, 0), 1.0, 1.0), ((4.0, -4.35, 0), 1.0, 1.0), ((4.2, -4.35, 0), 0.8, 0.8)], 14, closed=(True, True)))
    for x in (-2.4, 2.4):
        m.add(lathe(tan, [(1.35, 0), (1.35, 1.0), (1.1, 1.25), (0, 1.25)], 14), (x, -0.1, 0))
    return to_hips(m)


def toy_leg():
    """One leg, from its hinge at the origin down +x to its sole at 17.6, its toes to -y"""
    white = Mat(0xf4ecd4, shine=0x282828)
    boot = Mat(0x94561f, shine=0x503828)
    m = Mesh()
    m.add(loft(white, [((-2.05, 0, 0), 1.85, 1.85), ((-1.8, 0, 0), 2.15, 2.15), ((1.8, 0, 0), 2.15, 2.15), ((2.05, 0, 0), 1.85, 1.85)], 18, closed=(True, True)))
    m.add(lathe(Mat(0xc8bc98), [(0.95, 0), (0.7, 0.02), (0, 0.02)], 12), (2.06, 0, 0), (0, 0, -90))
    m.add(box(white, 3.9, 9.8, 3.9, 0.4), (0, -4.9, -0.1))
    m.add(box(boot, 4.1, 8.0, 4.1, 0.45), (0, -13.4, -0.1))
    # The foot: rounded over the toes, a sole under it
    toe = [(-2.2, -14.6), (1.8, -14.6), (3.5, -14.9), (4.3, -15.7), (4.4, -16.8), (-2.2, -16.8)]
    m.add(plate(boot, [(-z, y) for z, y in toe], 4.1, 0.4), (0, 0, 0), (0, 90, 0))
    m.add(box(Mat(0x4c280c), 4.3, 0.9, 6.8, 0.25), (0, -17.1, 1.1))
    m.add(box(Mat(0x6c3c10, shine=0x403020), 4.5, 1.3, 4.6, 0.35), (0, -9.4, -0.1))
    m.add(box(GOLD, 1.5, 1.5, 0.5, 0.2), (0, -9.4, 2.2))
    return to_hips(m)


def toy_arm():
    """Half an arm, ten long down +x from its joint; the color given: his sleeve"""
    return loft(Mat(None, shine=0x686868), [((-1.75, 0, 0), 0, 0), ((-1.55, 0, 0), 0.75, 0.75), ((-0.9, 0, 0), 1.4, 1.4), ((0, 0, 0), 1.72, 1.72), ((4.5, 0, 0), 1.58, 1.58), ((9.4, 0, 0), 1.45, 1.45), ((10.2, 0, 0), 1.2, 1.2), ((10.6, 0, 0), 0.7, 0.7), ((10.75, 0, 0), 0, 0)], 16, uv=(2, 2))


def toy_hand():
    """A hand like a hook, from its wrist at the origin along +x, open to its end"""
    skin = Mat(0xf8c420, shine=0x9c8850)
    m = loft(skin, [((-0.6, 0, 0), 0.72, 0.72), ((-0.5, 0, 0), 0.9, 0.9), ((1.6, 0, 0), 0.9, 0.9)], 14, closed=(True, False))
    # A C, thick, its edges rounded
    n, mid, inner, outer, half = 16, 3.7, 1.35, 2.45, 1.45
    cut = [(outer, -half + 0.3), (outer, half - 0.3), (outer - 0.3, half), (inner + 0.3, half), (inner, half - 0.3), (inner, -half + 0.3), (inner + 0.3, -half), (outer - 0.3, -half)]
    ring = []
    for k in range(n + 1):
        a = math.radians(180 + 138 - 276 * k / n)
        ring.append([((mid + r * cos(a), r * sin(a), z), (0, 0)) for r, z in cut])
    for k in range(n):
        for j in range(8):
            if j in (0, 2, 4, 6):
                m.next()
            m.quad(skin, ring[k][j], ring[k][(j + 1) % 8], ring[k + 1][(j + 1) % 8], ring[k + 1][j])
    m.next()
    for r, back in ((ring[0], True), (ring[n], False)):
        for j in range(1, 7):
            c = (r[0], r[j], r[j + 1])
            m.tri(skin, *(c[::-1] if back else c))
        m.next()
    return m


def toy_brick():
    """A brick on the ground, 10 long, two by three studs; the color given: all of it"""
    c = Mat(None, shine=0x585858)
    m = box(c, 9.6, 4.2, 6.4, 0.25)
    m = m.bend(lambda x, y, z: (x, y + 2.1, z))
    for i in range(3):
        for j in range(2):
            m.add(lathe(c, [(1.05, 0), (1.05, 1.0), (0.85, 1.2), (0, 1.2)], 9), ((i - 1) * 3.2, 4.1, (j - 0.5) * 3.2))
    return m


def bone_skull():
    """Skeleton Link's, in his head's frame: hollow eyes with a spark in them, all his teeth, his cap still on"""
    bone, dark = Mat(0xf0e8d0, 0xb8a880, 'ramp'), Mat(0x181418)
    m = ball(bone, (520, 500, 560), 14, 9, uv=(2, 1))
    m = m.bend(lambda x, y, z: (x * (0.86 if y < -60 else 1), y + 500, z + 170))
    m.add(loft(bone, [((0, 330, 330), 330, 260), ((0, 150, 420), 330, 250), ((0, 30, 440), 290, 230)], 10, up=(0, 0, 1)))
    m.both(ball(bone, (150, 90, 210), 8, 4), (380, 250, 430), (0, 30, 0))
    m.add(loft(bone, [((0, -60, 420), 260, 240), ((0, -170, 430), 290, 250), ((0, -270, 450), 190, 170), ((0, -300, 450), 0, 0)], 10, up=(0, 0, 1)))
    m.add(loft(dark, [((0, 40, 440), 262, 218), ((0, -70, 440), 262, 218)], 10, up=(0, 0, 1)))
    for k in range(8):
        a = (k - 3.5) * 0.27
        for y, h in ((10, 74), (-72, 70)):
            m.add(box(Mat(0xfffcf0), 68, h, 40), (282 * sin(a), y, 438 + 236 * cos(a)), (0, math.degrees(a), 0))
    for side in (1, -1):
        m.add(ball(dark, (150, 165, 90), 10, 5), (side * 215, 420, 600), (0, side * 18, 0))
        m.add(ball(Mat(0xffd860, glow=True), (42, 42, 42), 7, 4), (side * 210, 425, 690))
    m.add(plate(dark, [(-70, 170), (70, 170), (0, 300)], 60), (0, 0, 690))
    m.add(cap(Mat(0x2c9040, 0x186028, 'cloth'), 1.0))
    return to_head(m)


def bone_ribs():
    """His chest, from his waist at the origin, in LIMB_UPPER's frame: a spine, six pairs of ribs, collar bones, shoulder blades"""
    bone = Mat(0xf8f0d8, 0x9c8860, 'hair')
    m = Mesh()
    for k in range(7):
        y = 0.4 + k * 1.46
        m.add(lathe(bone, [(0.55, -0.62), (0.95, -0.42), (0.95, 0.42), (0.55, 0.62)], 7, uv=(1, 1)), (0, y, -0.9))
        m.add(loft(bone, [((0, y, -1.6), 0.3, 0.45), ((0, y - 0.35, -2.6), 0, 0)], 4))
    for k in range(6):
        w = (2.2, 2.9, 3.3, 3.4, 3.2, 2.5)[k]
        y = 2.5 + k * 1.05
        end = (1.7, 1.1, 0.4, 0.4, 0.4, 0.4)[k]
        m.both(tube(bone, [(0, y + 0.5, -1.0), (w * 0.62, y + 0.85, -1.5), (w, y + 0.45, -0.3), (w * 0.97, y - 0.1, 1.1), (w * 0.66, y - 0.6, 2.2), (end, y - 0.35 + 0.1 * k, 2.55)], [0.34, 0.40, 0.42, 0.42, 0.36, 0.24], 5))
    m.add(loft(bone, [((0, 3.0, 2.5), 0, 0), ((0, 3.8, 2.7), 0.5, 0.3), ((0, 5.4, 2.75), 0.62, 0.36), ((0, 7.6, 2.5), 0.72, 0.38), ((0, 8.4, 2.3), 1.05, 0.42), ((0, 9.0, 2.1), 0.7, 0.3)], 7, up=(0, 0, 1), closed=(False, True)))
    m.both(tube(bone, [(0.5, 8.7, 2.1), (1.8, 9.2, 1.9), (3.3, 8.9, 0.7), (4.6, 7.8, -0.5)], [0.55, 0.40, 0.42, 0.62], 6, closed=(True, True)))
    m.both(plate(bone, [(1.0, 7.9), (3.0, 8.4), (4.3, 7.6), (3.5, 5.6), (2.2, 3.7), (1.5, 5.4)], 0.55, 0.2), (0, 0, -1.9))
    return to_chest(m)


def bone_hips():
    """His pelvis, in LIMB_WAIST's frame: two wings, holes under them, the tail's bone between"""
    bone = Mat(0xf8f0d8, 0x9c8860, 'hair')
    m = Mesh()
    m.add(lathe(bone, [(0.55, -0.7), (0.95, -0.45), (0.95, 0.45), (0.55, 0.7)], 8), (0, -0.2, -0.8))
    m.add(loft(bone, [((0, -0.8, -0.9), 1.5, 0.7), ((0, -2.0, -1.4), 1.3, 0.7), ((0, -3.2, -1.7), 0.8, 0.55), ((0, -4.4, -1.4), 0, 0)], 8, up=(0, 0, 1)))
    # A wing: from the hip's crest in to the socket, then around the hole to the front
    m.both(loft(bone, [((3.9, -0.2, 0.7), 0, 0), ((3.7, -0.6, 0.1), 0.45, 1.3), ((3.0, -1.4, -0.4), 0.55, 1.9), ((2.2, -2.5, -0.5), 0.6, 1.5), ((2.1, -3.6, -0.1), 1.0, 1.0)], 9, up=(1, 0, 0)))
    m.both(torus(bone, 0.95, 0.36, 10, 5), (1.45, -4.6, 0.7), (72, 0, 24))
    m.both(torus(bone, 0.75, 0.3, 10, 5), (2.7, -3.7, 0.1), (0, 0, 74))
    m.add(loft(bone, [((-0.9, -4.6, 1.4), 0.5, 0.55), ((0, -4.7, 1.55), 0.42, 0.5), ((0.9, -4.6, 1.4), 0.5, 0.55)], 7, closed=(True, True)))
    return to_hips(m)


def bone_long():
    """Any long bone of his, ten along +x between its joints, knobs at both ends"""
    bone = Mat(0xf0e8d0, 0xb8a880, 'ramp')
    m = loft(bone, [((0.2, 0, 0), 0.9, 0.9), ((1.6, 0, 0), 0.66, 0.66), ((5, 0, 0), 0.56, 0.56), ((8.4, 0, 0), 0.66, 0.66), ((9.8, 0, 0), 0.9, 0.9)], 7, uv=(1, 2))
    for x in (0.1, 9.9):
        for z in (0.62, -0.62):
            m.add(ball(bone, (0.95, 0.85, 0.85), 7, 5), (x, 0, z))
    return m


def bone_foot():
    """A foot, from its ankle at the origin, in LIMB_L_FOOT's frame"""
    bone = Mat(0xf0e8d0, 0xb8a880, 'ramp')
    m = ball(bone, (1.4, 1.1, 1.7), 8, 5)
    m = m.bend(lambda x, y, z: (x, y - 1.4, z))
    m.add(ball(bone, (1.0, 1.0, 1.2), 7, 4), (0, -2.0, -1.4))
    for k in range(4):
        x = (k - 1.5) * 0.85
        m.add(tube(bone, [(x * 0.7, -1.7, 1.2), (x * 1.1, -2.1, 3.2), (x * 1.25, -2.6, 5.2)], [0.42, 0.34, 0.4], 5, closed=(True, True)))
    return to_head(m)


def bone_hand():
    """A closed hand of bones, from its wrist at the origin along +x"""
    bone = Mat(0xf0e8d0, 0xb8a880, 'ramp')
    m = ball(bone, (1.2, 0.8, 1.2), 7, 4)
    for k in range(4):
        z = (k - 1.5) * 0.75
        m.add(tube(bone, [(0.6, 0, z * 0.8), (2.6, -0.4, z), (4.0, 0.8, z), (3.4, 2.4, z), (2.2, 2.2, z)], [0.36, 0.32, 0.34, 0.3, 0.26], 5, closed=(True, True)))
    m.add(tube(bone, [(0.8, 0.4, 1.2), (2.4, 1.8, 1.9), (3.2, 2.6, 0.8)], [0.36, 0.34, 0.28], 5, closed=(True, True)))
    return m


def glass_head():
    """Glass Link's, in his head's frame: his head blown in one piece with its cap and ears; the color given: the glass"""
    g = Mat(None, shine=0xe0e0e0)
    m = loft(g, [((0, -230, 420), 0, 0), ((0, -150, 390), 260, 250), ((0, 60, 270), 430, 420), ((0, 330, 190), 505, 520), ((0, 620, 160), 520, 560)], 13, up=(0, 0, 1), uv=(3, 2))
    m.add(cap(g, 0.97))
    m.add(ball(g, (70, 80, 110), 7, 4), (0, 180, 700))
    m.both(loft(g, [((440, 300, 160), 90, 150), ((720, 420, 40), 70, 110), ((1000, 560, -90), 0, 0)], 6, up=(0, 1, 0)))
    m.both(ball(g, (100, 120, 60), 8, 4), (200, 330, 640), (0, 18, 0))
    return to_head(m)


def glass_chest():
    """His chest, from his waist at the origin, in LIMB_UPPER's frame; the color given: the glass"""
    g = Mat(None, shine=0xe0e0e0)
    m = loft(g, [((0, -0.6, 0), 2.7, 2.1), ((0, 2.5, 0.2), 3.2, 2.4), ((0, 5.6, 0.2), 3.9, 2.7), ((0, 7.8, -0.2), 3.7, 2.2), ((0, 9.0, -0.6), 1.9, 1.6), ((0, 10.6, -0.8), 1.5, 1.4)], 13, up=(0, 0, 1), uv=(3, 2))
    m.both(ball(g, (1.9, 1.8, 1.8), 9, 6), (4.4, 7.0, -0.6))
    return to_chest(m)


def glass_hips():
    """His belt and the skirt of his tunic, in LIMB_WAIST's frame; the color given: the glass"""
    g = Mat(None, shine=0xe0e0e0)
    m = loft(g, [((0, 0.6, 0), 2.8, 2.2), ((0, -1.6, 0), 3.4, 2.7), ((0, -4.4, 0), 4.3, 3.5), ((0, -7.4, 0), 5.2, 4.4)], 14, up=(0, 0, 1), uv=(3, 2), shape=lambda a, i: 1 + (0.05 * i * cos(7 * a) if i > 1 else 0))
    m.add(torus(g, 2.95, 0.5, 13, 5), (0, -0.2, 0), (0, 0, 0))
    return to_hips(m)


def glass_limb():
    """An arm or a leg, ten along +x between its joints; the color given: the glass"""
    return loft(Mat(None, shine=0xe0e0e0), [((-1.7, 0, 0), 0, 0), ((-1.1, 0, 0), 1.2, 1.2), ((0.4, 0, 0), 1.7, 1.7), ((4.5, 0, 0), 1.5, 1.6), ((8.6, 0, 0), 1.25, 1.25), ((10.2, 0, 0), 1.35, 1.35), ((11.2, 0, 0), 0, 0)], 10, uv=(3, 2))


def glass_foot():
    """A foot, from its ankle at the origin, in LIMB_L_FOOT's frame; the color given: the glass"""
    g = Mat(None, shine=0xe0e0e0)
    return to_head(loft(g, [((0, -1.5, -2.0), 0, 0), ((0, -1.4, -1.4), 1.5, 1.4), ((0, -1.2, 0.4), 1.9, 1.7), ((0, -1.9, 3.0), 2.0, 1.0), ((0, -2.2, 5.2), 1.5, 0.7), ((0, -2.2, 6.0), 0, 0)], 10, uv=(3, 2)))


def glass_crack():
    """A crack, 9 across, facing +z: where it was hit, jagged lines that branch, thinner ones around, from one to the next, and chips along them"""
    c = Mat(0xffffff, glow=True)
    m = Mesh()

    def crack(line, wide, z=0.1):
        # (A corner's two pieces meet: across it, halfway between both ways)
        n = len(line)
        p = [np.array(q, float) for q in line]
        out = []
        for k in range(n):
            d = norm((*(p[min(k + 1, n - 1)] - p[max(k - 1, 0)]), 0))
            w = wide * (1 - k / (n - 1)) ** 0.8
            out.append((p[k] + np.array((d[1], -d[0])) * w, p[k] - np.array((d[1], -d[0])) * w))
        for a, b in zip(out, out[1:]):
            q = [((float(x), float(y), z), (0, 0)) for x, y in (a[0], b[0], b[1], a[1])]
            if np.linalg.norm(b[0] - b[1]) < 1e-6:
                m.tri(c, q[0], q[1], q[3])
            else:
                m.quad(c, *q)

    def rough(line, seed):
        # A corner more in the middle of each piece, beside it
        out = [line[0]]
        for k, (a, b) in enumerate(zip(line, line[1:])):
            d = 0.16 * sin(seed * 2.7 + k * 4.1)
            out += [((a[0] + b[0]) / 2 - (b[1] - a[1]) * d, (a[1] + b[1]) / 2 + (b[0] - a[0]) * d), b]
        return out
    lines = [[(0, 0), (1.2, 0.9), (1.7, 2.4), (3.4, 3.1), (4.2, 4.6)], [(1.7, 2.4), (0.8, 3.9), (1.2, 5.0)], [(0, 0), (-1.5, 0.6), (-2.3, 2.2), (-4.0, 2.4)], [(-1.5, 0.6), (-3.1, -0.4), (-4.6, 0.2)], [(0, 0), (-0.4, -1.8), (-1.7, -2.9), (-1.5, -4.7)], [(-0.4, -1.8), (0.9, -3.0), (0.7, -4.4)], [(0, 0), (1.9, -0.6), (3.0, -1.9), (4.8, -1.7)]]
    for k, line in enumerate(lines):
        crack(rough(line, k), 0.30 if line[0] == (0, 0) else 0.2)
    # Hairs off them
    for k, line in enumerate(([(3.4, 3.1), (4.5, 2.7), (5.0, 3.1)], [(-2.3, 2.2), (-2.1, 3.4), (-2.9, 4.3)], [(-1.7, -2.9), (-3.0, -3.3), (-3.5, -4.2)], [(3.0, -1.9), (3.1, -3.2), (4.0, -3.9)], [(0, 0), (0.2, 1.6), (-0.5, 2.6)], [(0, 0), (-1.4, -0.9), (-2.4, -1.2)], [(0, 0), (1.5, 0.1), (2.7, 0.5), (4.2, 0.3)])):
        crack(rough(line, k + 9), 0.11)
    # From one to the next, as a web
    for k, ring in enumerate(([(1.05, 0.8), (0.15, 1.3), (-1.2, 0.55), (-0.95, -0.7), (-0.3, -1.3), (1.0, -0.4), (1.05, 0.8)], [(1.7, 2.4), (-0.3, 2.4), (-2.2, 1.9)], [(-2.9, -0.35), (-1.9, -1.9), (-1.3, -2.6), (0.6, -2.7)], [(2.6, -1.4), (2.6, 0.5), (2.4, 2.7)])):
        for a, b in zip(ring, ring[1:]):
            crack(rough([a, b, (b[0] * 1.02, b[1] * 1.02)], k), 0.075)
    # Chips: where it was hit, and at the forks
    for x, y, r, a in ((0.1, 0.05, 0.62, 0.3), (1.65, 2.35, 0.34, 1.1), (-1.5, 0.6, 0.32, 2.0), (-0.45, -1.8, 0.34, 0.6), (3.0, -1.9, 0.26, 1.7), (-2.3, 2.2, 0.26, 0.2)):
        q = [((x + r * f * cos(a + t * tau / 5), y + r * f * sin(a + t * tau / 5), 0.12), (0, 0)) for t, f in enumerate((1, 0.6, 1.1, 0.7, 0.85))]
        for t in range(1, 4):
            m.tri(c, q[0], q[t], q[t + 1])
    return m


def snail_shell():
    """Snail Shell: a great spiral shell 44 long and 40 tall, its underside at the origin, its mouth ahead (+z)"""
    m = Mesh()
    a, b = Mat(0xe8c488, 0xa87440, 'ridges'), Mat(0x9c5828, 0x5c2c14, 'ridges')
    lip, dark = Mat(0xf8e8c8, 0xd0a878, 'ramp'), Mat(0x3c1c14)
    line, mats = [], []
    n = 40
    for k in range(n + 1):
        t = k / n
        ang = -0.55 + t * tau * 2.5
        # Each whorl a little inside the last, out to both sides toward the middle
        r = 12.4 * (1 - t) ** 1.3 + 0.4
        w = 11.0 * (1 - t) ** 1.15 + 0.8
        line.append(((0, 21.5 - r * cos(ang) * 0.92, r * sin(ang)), (w + 1.6 * sin(pi * t)) * 1.02, w * 0.92))
        mats.append(b if k % 4 == 3 else a)
    m.add(loft(a, line, 12, up=(1, 0, 0), uv=(2, 9), mats=mats[:-1], closed=(False, True)))
    # Its mouth: a rolled lip, dark inside
    (x, y, z), w, h = line[0]
    way = norm(np.array(line[0][0]) - np.array(line[1][0]))
    tilt = math.degrees(math.atan2(-way[1], way[2]))
    m.add(torus(lip, 1.0, 0.13, 20, 6), (x, y, z), (90 + tilt, 0, 0), (w * 0.98, 10, h * 0.98))
    m.add(lathe(dark, [(1.0, 0), (0, -0.25)], 16), (x, y, z), (90 + tilt, 0, 0), (w * 0.95, 10, h * 0.95))
    return m


def pupil(mat, wide, seg=10):
    """A round on a ball of 1 around the origin, a little over it, facing +z, `wide` degrees from its middle to its edge: for an eye"""
    m = Mesh()
    a = math.radians(wide)
    m.add(lathe(mat, [(1.05 * sin(a), 1.05 * cos(a)), (1.07 * sin(a / 2), 1.07 * cos(a / 2)), (0, 1.075)], seg), (0, 0, 0), (90, 0, 0))
    return m


def eyeball(r, look, iris=None, wide=26, white=0xffffff, seg=12):
    """An eye of r around the origin, looking `look` (degrees: down, to +x) from +z"""
    m = ball(Mat(white, shine=0x404040), 1, seg, seg * 2 // 3)
    if iris is not None:
        m.add(pupil(Mat(0x181014), wide * 1.74, seg + 2), (0, 0, 0), (look[0], look[1], 0), 0.995)
        m.add(pupil(iris, wide * 1.6, seg + 2), (0, 0, 0), (look[0], look[1], 0))
        m.add(pupil(BLACK, wide, seg), (0, 0, 0), (look[0], look[1], 0), 1.02)
    else:
        m.add(pupil(Mat(0x100c10), wide, seg + 2), (0, 0, 0), (look[0], look[1], 0))
    # A big light up left, a small one across from it
    m.add(pupil(Mat(0xffffff, glow=True), wide * 0.32, 9), (0, 0, 0), (look[0] - wide * 0.45, look[1] - wide * 0.45, 0), 1.05)
    m.add(pupil(Mat(0xc8d8f0, glow=True), wide * 0.13, 6), (0, 0, 0), (look[0] + wide * 0.42, look[1] + wide * 0.4, 0), 1.05)
    return Mesh().add(m, scale=r)


def snail_stalk():
    """A snail's eye, 9 long from its root at the origin to +z, looking to +x"""
    m = tube(Mat(0xf0c898, 0xd8a070, 'ramp'), [(0, 0, 0), (0.6, 0, 3.5), (0.2, 0, 7)], [0.75, 0.5, 0.55], 8)
    m.add(eyeball(1.7, (0, 82), None, 30), (0.2, 0, 8.2))
    return m


def gum_face():
    """Bubblegum: what is left of the bubble over his mouth and cheeks, in his head's frame; the color given: the gum"""
    g = Mat(None, shine=0x806070)
    m = blob(g, [(0, 20, 760, 190), (-210, 90, 690, 150), (230, 130, 660, 160), (60, 210, 760, 130), (-90, -130, 740, 130), (-300, 260, 590, 95), (150, -90, 730, 110)], 16, 10, mid=(0, 60, 700))
    for x, y, z, l in ((-260, 20, 720, 260), (120, -120, 740, 330), (300, 60, 680, 190), (-60, -190, 720, 220)):
        m.add(loft(g, [((x, y, z), 40, 40), ((x * 1.04, y - l * 0.6, z + 10), 22, 22), ((x * 1.04, y - l * 0.85, z + 10), 38, 38), ((x * 1.04, y - l, z + 8), 0, 0)], 6, up=(0, 0, 1)))
    return to_head(m)


def hot_tongue():
    """Hot Sauce: his tongue out, swollen, a groove down it, a chili's end still on it, sweat; in his head's frame"""
    t = Mat(0xf04468, shine=0x886070)
    # Its cut: flat below, a groove above
    groove = lambda a, i: 1 - 0.30 * math.exp(-((min(a, tau - a)) / 0.42) ** 2) * (0 < i < 5)
    m = loft(t, [((0, -10, 700), 150, 60), ((0, -40, 850), 168, 56), ((0, -170, 960), 172, 52), ((0, -330, 985), 158, 48), ((0, -430, 960), 112, 40), ((0, -480, 935), 0, 0)], 16, up=(0, 0, 1), shape=groove)
    lip = Mat(0xd87868, shine=0x382420)
    m.add(tube(lip, [(-196, 40, 730), (-120, 84, 800), (0, 98, 822), (120, 84, 800), (196, 40, 730)], [6, 24, 30, 24, 6], 7))
    m.add(loft(Mat(0x481018), [((0, 60, 740), 0, 0), ((0, 40, 780), 190, 88), ((0, -10, 760), 180, 96)], 12, up=(0, 0, 1)))
    m.add(plate(Mat(0xfff8ec), [(-110, 74), (110, 74), (104, 34), (-104, 34)], 26, 8), (0, 0, 806))
    c = Mat(0xe82010, shine=0xa87060)
    m.add(loft(c, [((-66, -196, 1034), 0, 0), ((-30, -178, 1050), 30, 30), ((30, -156, 1056), 52, 52), ((130, -134, 1052), 62, 62), ((212, -108, 1020), 56, 56), ((240, -98, 1008), 36, 36)], 11, closed=(False, True)))
    m.add(lathe(Mat(0x58b038, shine=0x305028), [(56, -14), (60, 0), (30, 16), (17, 30), (13, 80), (18, 112), (0, 114)], 9, lambda a, i: 1 + 0.14 * cos(5 * a) * (i < 2)), (228, -102, 1012), (12, 0, -76))
    for x, y, z, r in ((-250, 250, 700, 26), (262, 170, 690, 22), (-205, 120, 745, 18)):
        m.add(loft(Mat(0xc8ecff, shine=0x373737), [((x, y - r, z), r * 0.9, r * 0.6), ((x, y, z), r, r * 0.7), ((x, y + r * 1.8, z - 8), 0, 0)], 7, up=(0, 0, 1), closed=(True, False)))
    return to_head(m)


def rubber_arm():
    """Rubber Arm: ten units of it along +z from the origin, ringed where it stretches"""
    s = Mat(0xf4c498, shine=0x604838)
    line = []
    for k in range(4):
        z = k * 2.5
        line += [((0, 0, z), 1.34, 1.34), ((0, 0, z + 0.35), 1.5, 1.5), ((0, 0, z + 1.25), 1.58, 1.58), ((0, 0, z + 2.15), 1.5, 1.5)]
    return loft(s, line + [((0, 0, 10), 1.34, 1.34)], 13, uv=(2, 3))


def kite():
    """Kite Link: a diamond 66 tall in the plane of x and y, its cross at the origin, facing +z: four colors, two sticks, stitched edges"""
    m = Mesh()
    top, bottom, side = (0, 26), (0, -40), 25
    for (a, b), c in ((((-side, 0), top), 0xe83838), ((top, (side, 0)), 0xf8c828), (((side, 0), bottom), 0x2878e0), ((bottom, (-side, 0)), 0x30a848)):
        mat = Mat(c, None, 'cloth', two=True)
        m.add(plate(mat, [(0, 0), a, b][::-1], 0.5, uv=0.05), (0, 0, 0))
    wood = Mat(0xa87840, 0x704818, 'wood')
    m.add(tube(wood, [(0, 27, 0.8), (0, -41, 0.8)], 0.8, 6, closed=(True, True)))
    m.add(tube(wood, [(-side - 1, 0, 1.0), (0, 0, 2.6), (side + 1, 0, 1.0)], 0.8, 6, closed=(True, True)))
    m.add(tube(Mat(0xfff8e8), [(0, 26, 0), (side, 0, 0), (0, -40, 0), (-side, 0, 0), (0, 26, 0)], 0.55, 5))
    # A face on its back
    m.both(ball(Mat(0xffffff), (3.4, 4.4, 0.8), 9, 4), (6.5, 7, -0.6))
    m.both(ball(Mat(0x181018), (1.6, 2.4, 0.6), 7, 4), (6.0, 6.2, -1.3))
    m.add(tube(Mat(0x181018), [(-8, -5, -0.7), (-4, -9, -0.9), (4, -9, -0.9), (8, -5, -0.7)], 0.8, 5, closed=(True, True)))
    return m


def kite_bow():
    """A bow on its tail, 10 wide, its knot at the origin; the color given: its ribbon"""
    c = Mat(None, None, 'cloth')
    m = ball(c, (1.4, 1.5, 1.2), 7, 4)
    m.both(loft(c, [((0, 0, 0), 0.5, 0.9), ((2.6, 0.4, 0), 0.9, 2.2), ((5.2, 0.5, 0), 0.6, 2.7), ((5.4, 0.5, 0), 0, 0)], 6))
    return m


def rope_loop():
    """Back to Back: a loop of rope around two bodies, flat around the origin, 20 along x and along z"""
    r = Mat(0xd0a868, 0x906830, 'hair')
    m = torus(r, 10, 0.9, 18, 6, uv=(14, 1))
    m.add(ball(r, (1.9, 1.8, 1.6), 7, 5), (7.4, 0, 7.4))
    m.add(tube(r, [(7.4, 0, 7.4), (8.6, -2.2, 9.0), (8.4, -5.4, 9.4)], 0.8, 5, uv=(1, 3), closed=(True, True)))
    m.add(tube(r, [(7.4, 0, 7.4), (9.4, -1.6, 7.6), (10.2, -4.4, 8.2)], 0.8, 5, uv=(1, 3), closed=(True, True)))
    return m


def bounce_tile():
    """Bouncy Castle: a square of its floor, 99 across, lying at the origin: four fat ribs full of air, seams between them; the color given: its rubber"""
    c = Mat(None, shine=0x707070)
    m = Mesh()
    seam = Mat(0xffffff, shine=0x181818)
    # Pinched where the seams cross them
    line = [(-49.5, 0, 0), (-48.6, 5.6, 2.4), (-46, 9.6, 4.2), (-41, 12.0, 5.4), (-27, 12.6, 5.9), (-24.8, 12.0, 4.6), (-22.6, 12.6, 5.9), (0, 12.6, 6.0), (22.6, 12.6, 5.9), (24.8, 12.0, 4.6), (27, 12.6, 5.9), (41, 12.0, 5.4), (46, 9.6, 4.2), (48.6, 5.6, 2.4), (49.5, 0, 0)]
    for k in range(4):
        z = -37.2 + k * 24.8
        m.add(loft(c, [((x, 0.4, z), w, h) for x, w, h in line], 9, up=(0, 1, 0), uv=(2, 4)))
        for x in (-24.8, 24.8):
            m.add(loft(seam, [((x - 0.55, 0.4, z), 12.0, 4.75), ((x + 0.55, 0.4, z), 12.0, 4.75)], 9, up=(0, 1, 0)))
    return m


def firecracker():
    """Firecracker Shoes: a red stick 5 long along x, its middle at the origin, gold bands and a star on it, a fuse at its end"""
    red, gold = Mat(0xe02020, shine=0x907060), Mat(0xffd040, shine=0x908858)
    m = loft(red, [((-2.5, 0, 0), 0.8, 0.8), ((2.5, 0, 0), 0.8, 0.8)], 14, closed=(True, True))
    for a, b in ((-2.62, -1.9), (1.9, 2.62)):
        m.add(loft(gold, [((a, 0, 0), 0.8, 0.8), ((a + 0.08, 0, 0), 0.9, 0.9), ((b - 0.08, 0, 0), 0.9, 0.9), ((b, 0, 0), 0.8, 0.8)], 14, closed=(True, True)))
    for t in range(3):
        star = [((0.62 if k % 2 == 0 else 0.27) * -sin(pi * k / 5), (0.62 if k % 2 == 0 else 0.27) * cos(pi * k / 5)) for k in range(10)]
        q = Mesh().add(plate(gold, star, 0.14), (0, 0, 0.82))
        m.add(q, (0, 0, 0), (120 * t + 20, 0, 0))
    m.add(tube(Mat(0xf0e4c4, 0x8c7448, 'stripe'), [(-2.5, 0, 0), (-3.1, 0.1, 0), (-3.8, -0.35, 0), (-4.3, -1.1, 0)], [0.24, 0.2, 0.2, 0.18], 6, uv=(1, 2)))
    for k in range(6):
        a = tau * k / 6
        m.add(loft(Mat(0xffd850, glow=True), [((-4.35, -1.2, 0), 0.16, 0.16), ((-4.4 + 0.85 * cos(a), -1.25 + 0.85 * sin(a), 0.2 * (-1) ** k), 0, 0)], 4))
    m.add(ball(Mat(0xfff8c8, glow=True), 0.36, 8, 5), (-4.38, -1.22, 0))
    return m


def giant_log():
    """Log Rolling: 96 long along x, 38 thick, its middle at the origin: bark, cut ends with rings, a branch's stump"""
    bark, wood = Mat(0x80542c, 0x4c2c14, 'wood'), Mat(0xe0b878, 0xb88848, 'wood')
    wob = lambda a, i: 1 + 0.035 * sin(3 * a + i) + 0.03 * cos(5 * a - i)
    m = loft(bark, [((-48, 0, 0), 18.6, 18.6), ((-24, 0, 0), 19, 19), ((0, 0, 0), 18.6, 18.6), ((24, 0, 0), 19, 19), ((48, 0, 0), 18.6, 18.6)], 16, uv=(6, 3), shape=wob)
    for s in (1, -1):
        for r, c in ((18, wood), (13, Mat(0xc89458)), (11.5, wood), (7, Mat(0xc89458)), (5.6, wood)):
            m.add(lathe(c, [(r, 0), (r * 0.98, 0.35), (0, 0.4)], 14), (s * (47.4 + (18 - r) * 0.05), 0, 0), (0, 0, -90 * s))
    m.add(loft(bark, [((18, 14, 6), 5, 5), ((20, 23, 9), 3.8, 3.8)], 9, uv=(2, 1)))
    m.add(loft(wood, [((20, 23, 9), 3.6, 3.6), ((20.2, 23.6, 9.2), 0, 0)], 9))
    m.add(loft(Mat(0x50a038, 0x307020, 'cloth'), [((-34, -12, 11), 0, 0), ((-28, -13.4, 13.4), 6, 1.6), ((-18, -13, 13.4), 5, 1.6), ((-12, -12, 12), 0, 0)], 7, up=(0, -0.7, 0.7)))
    return m


def carpet_strip():
    """Flying Carpet: nine of its length along z around the origin, 38 wide, a woven pattern across it"""
    red, gold, blue, cream = Mat(0xc82440, 0x741020, 'cloth'), Mat(0xf8c840, 0xa87418, 'cloth'), Mat(0x3048b0, 0x141c54, 'cloth'), Mat(0xf8e8c8, 0xb89c70, 'cloth')
    m = Mesh()
    m.add(box(red, 25, 1.4, 9.2, 0, uv=0.06), (0, 0, 0))
    m.both(box(gold, 1.5, 1.6, 9.2, 0, uv=0.06), (13.0, 0, 0))
    m.both(box(blue, 3.4, 1.5, 9.2, 0, uv=0.06), (15.4, 0, 0))
    m.both(box(gold, 1.2, 1.7, 9.2, 0, uv=0.06), (17.6, 0, 0))
    m.both(box(red, 1.0, 1.5, 9.2, 0, uv=0.06), (18.6, 0, 0))

    def lozenge(c, w, h, y, x=0, z=0):
        """On both faces of it"""
        o = [(-w, 0), (-w * 0.6, -h * 0.55), (0, -h), (w * 0.6, -h * 0.55), (w, 0), (w * 0.6, h * 0.55), (0, h), (-w * 0.6, h * 0.55)]
        m.add(plate(c, o, 2 * y, 0, uv=0.06), (x, 0, z), (90, 0, 0))
    lozenge(gold, 8.2, 4.4, 0.80)
    lozenge(blue, 6.4, 3.4, 0.88)
    lozenge(cream, 3.8, 2.0, 0.96)
    lozenge(red, 1.8, 1.0, 1.04)
    for x in (-10.4, 10.4):
        for z in (-2.3, 2.3):
            lozenge(gold, 1.3, 1.5, 0.80, x, z)
    for x in (-15.4, 15.4):
        lozenge(cream, 1.0, 2.6, 0.84, x)
    return m


def carpet_end():
    """Its end toward +z: borders across, tassels bound with thread"""
    red, gold, blue, cream = Mat(0xc82440, 0x741020, 'cloth'), Mat(0xf8c840, 0xa87418, 'cloth'), Mat(0x3048b0, 0x141c54, 'cloth'), Mat(0xf8e8c8, 0xb89c70, 'hair')
    m = Mesh()
    m.add(box(red, 38, 1.4, 5.2, 0, uv=0.06), (0, 0, -2))
    m.add(box(blue, 38.1, 1.55, 1.6, 0, uv=0.06), (0, 0, -1.2))
    for k in range(7):
        m.add(plate(cream, [(-1.4, 0), (0, -0.6), (1.4, 0), (0, 0.6)], 1.72), (-15.6 + 5.2 * k, 0, -1.2), (90, 0, 0))
    m.add(box(gold, 38.4, 1.7, 2.4, 0.3, uv=0.06), (0, 0, 1.9))
    for k in range(10):
        x = -17.4 + k * 3.87
        m.add(loft(gold, [((x, 0, 3.0), 0.7, 0.6), ((x, -0.1, 3.7), 0.95, 0.85), ((x, -0.2, 4.3), 0.45, 0.45)], 7, uv=(1, 1)))
        m.add(loft(cream, [((x, -0.2, 4.2), 0.5, 0.5), ((x, -0.5, 6.0), 0.95, 0.75), ((x, -1.0, 8.8), 1.3, 0.7)], 7, uv=(2, 1), shape=lambda a, i: 1 + 0.12 * i * cos(4 * a), closed=(False, True)))
    return m


def rope_piece():
    """Rope Swing: 20 of a rope along +z from the origin: three strands laid around each other"""
    lay = lambda a, i: 1 + 0.17 * abs(cos(1.5 * (a + tau / 3 * i / 4)))
    return loft(Mat(0xe0b870, 0x7c5424, 'hair'), [((0, 0, 20 * k / 12), 1.22, 1.22) for k in range(13)], 12, uv=(3, 5), shape=lay)


def puck():
    """Shuffleboard: what he stands on, 42 across, 5 high, at the origin"""
    m = lathe(Mat(0x2868d8, shine=0x506080), [(17, 0), (20, 0.8), (21, 2.4), (20, 4.2), (17.6, 4.8)], 20)
    m.add(lathe(Mat(0xf0f0f4, shine=0x404048), [(17.6, 4.8), (16.6, 5.2), (13.6, 5.2), (12.8, 4.6)], 20))
    m.add(lathe(Mat(0xe83038, shine=0x603030), [(12.8, 4.6), (0, 4.6)], 18))
    m.add(plate(Mat(0xffffff), [(-4, -5), (4, -5), (0, 6)], 0.5), (0, 4.8, 1), (90, 0, 0))
    return m


def record_label():
    """Turntable: the middle of the record, 126 across, flat at the origin: the last grooves, a printed label, the pin"""
    black = Mat(0x0c0c10, shine=0xb4b4c4, env='metal')
    m = Mesh()
    r = 63.0
    for k in range(6):
        m.add(lathe(black, [(r, 1.1 * (k % 2)), (r - 3.7, 1.1 * (1 - k % 2))], 24))
        r -= 3.7
    red, cream = Mat(0xe83c30, shine=0x302020), Mat(0xfff0c0)
    m.add(lathe(red, [(41, 0.3), (40, 1.2), (40, 1.2), (0, 1.2)], 28))
    for a, b in ((38.6, 37.4), (18, 16.6)):
        m.add(lathe(cream, [(a, 1.9), (b, 1.9)], 28))
    # Printed: a star above, lines of writing below, notes at the sides
    star = [((8 if k % 2 == 0 else 3.5) * -sin(pi * k / 5), (8 if k % 2 == 0 else 3.5) * cos(pi * k / 5)) for k in range(10)]
    m.add(plate(cream, star, 0.3), (0, 1.9, -27), (-90, 0, 0))
    for z, w in ((23.5, 34), (28, 24), (32, 14)):
        m.add(box(cream, w, 1.7, 0.3), (0, 1.9, z), (-90, 0, 0))
    for s in (1, -1):
        m.add(plate(cream, [(s * 26.4, -4), (s * 29, -4), (s * 29, 5), (s * 32, 3), (s * 32, 5), (s * 28.2, 7.4), (s * 28.2, -1), (s * 26, -1.4)], 0.3), (0, 1.9, 0), (-90, 0, 0))
    m.add(lathe(CHROME, [(5.6, 1.2), (5.6, 2.0), (4.8, 2.6), (3.2, 2.6), (3.2, 2.6), (3.2, 7), (2.4, 8.8), (0, 9.4)], 14))
    return m


def record_wedge():
    """A tenth of its grooves, 61 to 131 from the middle, itself 95 from it toward -z: tracks, the gaps between them bright, each groove with a light of its own"""
    m = Mesh()
    black, gap = Mat(0x0c0c10, shine=0xb4b4c4, env='metal'), Mat(0x2c2c34, shine=0xc0c0d0, env='metal')
    half = math.radians(18.4)
    r, k = 61.0, 0
    edges_ = []
    while r < 128.5:
        quiet = k % 7 == 6
        w = 1.6 if quiet else 3.3
        edges_.append((r, min(r + w, 129), quiet))
        r += w
        k += 1
    edges_.append((129, 131, True))
    for k, (a, b, quiet) in enumerate(edges_):
        # Leaning in and out in turn: the light runs around them in rings
        tip = 0.0 if quiet else (1.1 if k % 2 else -1.1)
        m.next()
        for j in range(3):
            t0, t1 = -half + 2 * half * j / 3, -half + 2 * half * (j + 1) / 3
            p = lambda r, t, y: ((r * sin(t), y, r * cos(t) - 95), (0, 0))
            m.quad(gap if quiet else black, p(a, t0, max(tip, 0)), p(b, t0, max(-tip, 0)), p(b, t1, max(-tip, 0)), p(a, t1, max(tip, 0)))
    return m


def record_arm():
    """The arm that plays it: its post at the origin, reaching 110 to +z, its needle down on the record"""
    steel, dark = Mat(0xc0c4cc, shine=0xa0a0a8), Mat(0x383840, shine=0x606068)
    m = lathe(dark, [(13, 0), (13, 4), (9, 7), (7, 20), (8, 24), (0, 26)], 12)
    m.add(tube(steel, [(0, 22, -26), (0, 23, 0), (0, 24, 60), (6, 20, 96), (9, 12, 108)], 2.2, 7, closed=(True, True)))
    m.add(loft(dark, [((0, 22, -34), 6, 6), ((0, 22, -22), 6, 6)], 10, closed=(True, True)))
    m.add(box(dark, 9, 6, 16, 1.2), (10, 9, 112), (14, 14, 0))
    m.add(loft(Mat(0xf8c030, glow=True), [((11, 6, 118), 1.2, 1.2), ((11.4, 0.4, 119.4), 0, 0)], 6))
    return m


def tooth(h, r, mat):
    return loft(mat, [((0, 0, 0), r, r), ((0, h * 0.55, 0), r * 0.62, r * 0.62), ((0, h, 0), 0, 0)], 5)


def mimic_teeth():
    """Mimics: the lower half of a mouth on a pot 17 across, its rim at the origin: gums, teeth, a tongue out over the front"""
    m = Mesh()
    ivory, gum = Mat(0xfff4d8, shine=0x605848), Mat(0xa02840, 0x601020, 'veins', shine=0x603030)
    m.add(lathe(gum, [(8.9, -1), (9.2, 0.4), (7.8, 1.2), (6.6, 0.2), (0, -1.2)], 14, uv=(3, 1)))
    for k in range(11):
        a = tau * (k + 0.5) / 11
        m.add(tooth(4.6 if k % 2 else 3.4, 1.5, ivory), (8.0 * sin(a), 0.6, 8.0 * cos(a)), (0, math.degrees(a), 0))
    m.add(loft(Mat(0xe85070, 0xb02848, 'cloth', shine=0x604040), [((0, 0.4, -3), 0, 0), ((0, 1.4, 1), 3.4, 1.2), ((0.6, 1.8, 7), 3.6, 1.1), ((1.4, -0.4, 11.4), 3.4, 1.0), ((2.0, -5.4, 12.4), 3.0, 0.9), ((2.0, -8.6, 11.6), 0, 0)], 8, up=(0, 1, 0.3), uv=(1, 3)))
    return m


def mimic_lid():
    """The upper half: hinged at the origin, reaching 17 to +z: a brow, two glowing eyes, teeth down"""
    m = Mesh()
    ivory, skin = Mat(0xfff4d8, shine=0x605848), Mat(0x9c5434, 0x5c2814, 'clay')
    m.add(lathe(skin, [(0, 0), (8.9, 0), (9.3, 1.2), (8.4, 4.4), (5.6, 7), (0, 8)], 14, uv=(3, 2)), (0, 0, 8.4))
    m.add(lathe(Mat(0x701828), [(0, -0.3), (8.0, 0)], 12), (0, 0, 8.4), (0, 0, 0))
    for k in range(9):
        a = tau * (k - 4) / 13
        m.add(tooth(4.8 if k % 2 == 0 else 3.4, 1.5, ivory), (8.0 * sin(a), 0.4, 8.4 + 8.0 * cos(a)), (180, 0, 0))
    m.both(ball(Mat(0xffe040, glow=True), (2.2, 1.9, 1.4), 8, 5), (3.6, 4.6, 15.2), (-24, 20, 0))
    m.both(ball(BLACK, (0.7, 1.5, 0.6), 6, 4), (3.7, 4.6, 16.5), (-24, 20, 0))
    m.both(loft(Mat(0x5c2814), [((1.0, 5.6, 16.8), 0, 0), ((2.4, 6.4, 16.4), 1.0, 0.9), ((5.4, 7.8, 14.2), 1.2, 1.0), ((7.4, 8.6, 11.6), 0, 0)], 5))
    return m


def cream_pie():
    """Food Fight: 20 across, 9 tall, standing at the origin: a tin, a crust, cream in a swirl, a cherry"""
    m = Mesh()
    m.add(lathe(STEEL, [(0, 0), (7, 0), (9.6, 3.2), (10.4, 3.4)], 16))
    crust = Mat(0xd89848, 0xa06020, 'clay')
    n = 16
    for k in range(n):
        a = tau * k / n
        m.add(ball(crust, (2.2, 1.3, 1.5), 6, 4), (9.4 * sin(a), 3.8, 9.4 * cos(a)), (0, math.degrees(a), 0))
    cream = Mat(0xfff8e4, 0xe8d8b8, shine=0x202020)
    for r, y, s, c in ((6.8, 4.6, 2.7, 9), (3.8, 6.4, 2.5, 6)):
        for k in range(c):
            a = tau * k / c + r
            m.add(ball(cream, (s, s * 0.8, s), 7, 4), (r * sin(a), y, r * cos(a)))
    m.add(lathe(cream, [(6, 4), (4.4, 7), (2.4, 9), (0, 9.8)], 9))
    m.add(ball(Mat(0xe01828, shine=0xc08080), 1.7, 8, 6), (0, 10.6, 0))
    m.add(tube(Mat(0x487828), [(0, 12, 0), (0.6, 13.6, 0), (1.8, 14.8, 0.4)], 0.25, 4))
    return m


def tomato():
    """Fourteen across, its middle at the origin"""
    m = Mesh()
    b = ball(Mat(0xe02818, shine=0x906060), (7, 5.9, 7), 14, 8)
    b.bend(lambda x, y, z: (x * (1 + 0.05 * cos(5 * math.atan2(x, z))), y - 1.6 * math.exp(-(x * x + z * z) / 6) * (1 if y > 0 else -0.4), z * (1 + 0.05 * cos(5 * math.atan2(x, z)))))
    m.add(b)
    leaf = Mat(0x489830, 0x286018, 'veins', two=True)
    for k in range(5):
        a = tau * k / 5
        m.add(loft(leaf, [((0, 4.6, 0), 0.6, 0.3), ((2.4 * sin(a), 5.6, 2.4 * cos(a)), 1.2, 0.3), ((4.6 * sin(a), 5.0, 4.6 * cos(a)), 0, 0)], 4))
    m.add(tube(leaf, [(0, 4.4, 0), (0.3, 6.4, 0), (1.0, 7.6, 0.3)], [0.7, 0.5, 0.5], 5, closed=(False, True)))
    return m


def thrown_fish():
    """26 long along z, its head toward +z, its middle at the origin"""
    m = Mesh()
    side, belly = Mat(0x5888b0, 0x284868, 'feather'), Mat(0xe8f0f0, shine=0x606870)
    m.add(loft(side, [((0, 0, -9), 1.0, 0.7), ((0, 0.2, -5), 2.8, 1.6), ((0, 0.4, 1), 4.2, 2.4), ((0, 0.2, 7), 3.6, 2.3), ((0, -0.2, 11), 2.0, 1.5), ((0, -0.4, 13), 0, 0)], 10, up=(1, 0, 0), uv=(3, 3)))
    m.add(loft(belly, [((0, -1.2, -6), 0, 0), ((0, -2.2, 1), 1.7, 1.9), ((0, -1.8, 8), 1.5, 1.6), ((0, -1.2, 11.6), 0, 0)], 7))
    fin = Mat(0x386088, 0x183848, 'veins', two=True)
    m.add(plate(fin, [(-9, 0), (-14.6, 5.2), (-13, 0), (-14.6, -5.2)][::-1], 0.5), (0, 0, 0), (0, -90, 0))
    m.add(plate(fin, [(-3, 4), (-4.4, 7.4), (3, 6), (5, 3.6)][::-1], 0.5), (0, 0, 0), (0, -90, 0))
    m.both(loft(fin, [((2.2, -0.6, 4), 0.8, 0.3), ((4.4, -2.2, 0.6), 1.6, 0.3), ((5.2, -3, -1.6), 0, 0)], 4))
    m.both(ball(Mat(0xf8f0c0), (0.5, 1.4, 1.4), 7, 4), (1.7, 1.0, 9.0), (0, -14, 0))
    m.both(ball(BLACK, (0.4, 0.8, 0.8), 6, 4), (2.05, 1.0, 9.2), (0, -14, 0))
    m.add(torus(Mat(0xd08080), 1.0, 0.4, 8, 4), (0, -0.4, 12.4), (90, 0, 0))
    return m


def glass_splat(mat, seed, high):
    """Something wet that hit the glass, some 40 across, in the plane of x and y"""
    m = Mesh()

    def f(u, v):
        a = tau * u
        r = 16.5 + 2.2 * sin(3 * a + seed) + 2.0 * sin(5 * a + seed * 2.1) + 1.0 * cos(8 * a + seed)
        lump = 1 + 0.18 * v * sin(3 * a + 5 * v + seed)
        return (cos(a) * r * v, sin(a) * r * v, high * (1 - v ** 4) * lump)
    m.add(sheet(mat, f, 32, 5, (3, 2)))
    for x, y, r in ((23, 8, 2.8), (-20, 15, 3.2), (-16, -20, 2.6), (13, -23, 3.6)):
        m.add(ball(mat, (r, r * 1.2, 1.8), 7, 4), (x, y, 0.4))
    return m


def cream_splat():
    """Food Fight: pie on the glass: whipped cream in peaks, a piece of its crust, a cherry"""
    cream = Mat(0xfff8e8, shine=0x303030)
    m = splat(Mat(0xf4e8d0, shine=0x303030), 0.4, 15.5, 4.4, ((0.6, 0.30, 0.36), (1.9, 0.26, 0.42), (3.0, 0.34, 0.34), (4.3, 0.28, 0.4), (5.5, 0.24, 0.4)),
              drops=((24, 14, 3.0), (-21, 15, 3.4), (-18, -20, 2.7), (15, -23, 3.6)))
    curl = lambda s: lathe(cream, [(s, 0), (s * 1.06, s * 0.25), (s * 0.84, s * 0.62), (s * 0.5, s * 0.95), (0, s * 1.3)], 12, lambda a, i: 1 + 0.12 * cos(4 * (a + 0.4 * i)) * (i < 4))
    for x, y, s in ((-6, 5, 5.2), (4.6, 7, 4.6), (1, -5.4, 5.6), (-9.6, -4.4, 3.8), (9.8, -2.6, 4.2)):
        m.add(curl(s), (x, y, 2.8), (90, 0, 0))
    m.add(ball(Mat(0xd81830, shine=0xa06070), 2.9, 10, 6), (-1, 1.2, 7.0))
    m.add(tube(Mat(0x58782c), [(-1, 1.6, 9.6), (0.4, 3.0, 11.4), (2.6, 3.6, 12.0)], [0.35, 0.28, 0.24], 5))
    crust = Mat(0xe0a450, 0x945418, 'clay')
    m.add(loft(crust, [((8, 15, 2.6), 0, 0), ((9.4, 14.4, 3.0), 2.2, 1.5), ((13.6, 11.8, 3.4), 2.8, 1.9), ((16.0, 6.8, 3.0), 2.4, 1.6), ((16.4, 5, 2.6), 0, 0)], 9, up=(0, 0, 1), uv=(2, 2), shape=lambda a, i: 1 + 0.16 * (i & 1)))
    return m


def tomato_splat():
    """...and tomato: juice, a piece of its skin with the star of leaves, seeds in their jelly"""
    m = splat(Mat(0xd82010, shine=0x90604c), 1.7, 14.5, 3.2, ((0.1, 0.45, 0.26), (1.1, 0.38, 0.27), (2.0, 0.55, 0.24), (3.1, 0.42, 0.28), (4.0, 0.52, 0.22), (4.9, 0.58, 0.24), (5.65, 0.3, 0.24)),
              drops=((25, 2, 2.6), (-14, 23, 2.9), (-17, -20, 2.3), (9, -26, 3.0), (12, 21, 1.8), (-25, 2, 1.9)))
    for x, y, t in ((-7, 7, 10), (4, 10, 80), (10, 2, 140), (-2, -8, 30), (-11, -2, 100), (7, -9, 60), (-3, 13, 160), (13, -4, 20)):
        m.add(lathe(Mat(0xf89048, shine=0x808060), [(1.9, 0), (1.4, 0.7), (0, 1.0)], 8), (x, y, 2.7), (90, 0, t))
        m.add(ball(Mat(0xffe8a0), (1.0, 0.6, 0.6), 5, 3), (x, y, 3.5), (0, 0, t))
    skin = Mat(0xe83018, shine=0xa07868)
    m.add(sheet(skin, lambda u, v: (13 * (u - 0.5) * (1 - 0.3 * abs(2 * v - 1)), 11 * (0.5 - v), 2.4 + 5.2 * (1 - (2 * u - 1) ** 2) * (1 - (2 * v - 1) ** 2)), 6, 6), (0, 0, 0), (0, 0, 24))
    leaf = Mat(0x58a038, 0x28581c, 'veins', two=True)
    for k in range(5):
        a = tau * k / 5 + 0.3
        m.add(plate(leaf, [(-0.6, 0), (0.6, 0), (1.2, 2.0), (0, 4.6), (-1.2, 2.0)], 0.3), (0, 0, 7.6), (-14, 0, math.degrees(a)))
    m.add(tube(Mat(0x4c7828), [(0, 0, 7.4), (0.3, 0.2, 9.4)], [0.7, 0.55], 6, closed=(False, True)))
    return m


def hen_reins():
    """Cucco Cavalry: reins from her beak and a saddle blanket, on a cucco 30 tall"""
    m = Mesh()
    strap = Mat(0x6c3818, 0x40200c, 'leather')
    m.add(torus(strap, 2.5, 0.4, 10, 4), (0, 24.4, 12.9), (90, 0, 0))
    m.both(tube(strap, [(2.4, 24.4, 12.9), (5.4, 23.4, 9), (5.6, 21.4, 4), (2.6, 22.6, 1.6)], 0.35, 4))
    cloth = Mat(0x9c2040, 0x601028, 'leather', two=True)
    gold = Mat(0xf0c040, 0xb88820, 'leather')
    f = lambda u, v: (9.1 * sin((u - 0.5) * 3.3), 12.8 + 8.4 * cos((u - 0.5) * 3.3) + 0.4, -7 + 10 * v)
    m.add(sheet(cloth, f, 8, 3, (3, 3)))
    for v in (0.0, 1.0):
        m.add(tube(gold, [f(k / 8, v) for k in range(9)], 0.5, 4))
    return m


def imp_body():
    """An imp 30 tall without its arms and legs, facing +z; the color given: its skin"""
    m = Mesh()
    skin, dark = Mat(None, tex='leather'), Mat(0x3c2c28, 0x241814, 'cloth')
    m.add(loft(skin, [((0, 7.6, 0), 3, 3), ((0, 9, 0), 5, 4.6), ((0, 12.4, 0.8), 5.9, 5.6), ((0, 16, 0.4), 5.2, 4.6), ((0, 18.8, 0), 4.2, 3.4), ((0, 20.4, 0), 2.6, 2.4)], 11, up=(0, 0, 1), closed=(True, False)))
    # A head as wide as the shoulders, a jaw pushed forward
    m.add(loft(skin, [((0, 19.0, 0.8), 0, 0), ((0, 19.6, 1.2), 4.4, 4.2), ((0, 22.2, 1.0), 6.4, 5.6), ((0, 25.4, 0.4), 6.2, 5.6), ((0, 28.0, 0), 4.2, 4.2), ((0, 29.2, 0), 0, 0)], 12, up=(0, 0, 1)))
    # Ears, horns
    m.both(loft(skin, [((5.6, 23.6, 0), 1.3, 1.9), ((8.8, 25.2, -0.8), 0.9, 1.8), ((12.4, 27.4, -2), 0, 0)], 6, up=(0, 0, 1)))
    horn = Mat(0xf4e8c8, 0xb8a078, 'bands', shine=0x404030)
    m.both(loft(horn, [((2.8, 27.4, 1.4), 1.3, 1.3), ((4.0, 30, 2.0), 1.0, 1.0), ((4.2, 32.6, 3.4), 0, 0)], 7, uv=(1, 2)))
    # Eyes under a heavy brow, a grin with fangs
    m.both(ball(Mat(0xfff060, glow=True), (1.6, 1.2, 0.8), 8, 4), (2.6, 24.2, 6.0), (0, 22, 14))
    m.both(ball(BLACK, (0.5, 0.9, 0.4), 6, 4), (2.6, 24.2, 6.8), (0, 22, 0))
    m.both(loft(dark, [((0.6, 24.8, 7.0), 0, 0), ((2.6, 25.8, 6.6), 0.7, 0.6), ((5.2, 26.8, 4.6), 0, 0)], 5))
    m.add(loft(Mat(0x40101c), [((-4.4, 21.8, 5.0), 0, 0), ((-2.4, 20.9, 6.5), 0.9, 0.7), ((0, 20.6, 7.0), 1.1, 0.7), ((2.4, 20.9, 6.5), 0.9, 0.7), ((4.4, 21.8, 5.0), 0, 0)], 6, up=(0, 1, 0)))
    for x, h in ((-2.6, 1.8), (2.6, 1.8), (-0.9, 1.0), (0.9, 1.0)):
        m.add(tooth(h, 0.5, Mat(0xfff8e0)), (x, 20.2, 7.4 - abs(x) * 0.2))
    m.add(ball(skin, (1.2, 1.0, 1.3), 7, 4), (0, 23, 7.0))
    # A loincloth and its belt
    m.add(torus(Mat(0xc89838, shine=0x504010), 5.3, 0.7, 12, 4), (0, 9.8, 0.4))
    m.add(loft(dark, [((0, 9.8, 5.4), 2.6, 0.5), ((0, 6.8, 5.6), 2.9, 0.5), ((0, 4.2, 5.2), 2.2, 0.4)], 5, up=(0, 0, 1), closed=(True, True)))
    m.add(loft(dark, [((0, 9.8, -4.6), 2.6, 0.5), ((0, 6.4, -5.0), 2.8, 0.5), ((0, 4.4, -4.8), 2.0, 0.4)], 5, up=(0, 0, 1), closed=(True, True)))
    # A tail with a point
    m.add(tube(skin, [(0, 9.4, -4.4), (0, 7.6, -7.6), (1, 9, -11), (1.6, 12.6, -12.4)], [1.1, 0.9, 0.7, 0.5], 5))
    m.add(plate(Mat(0x8c1820), [(-2, 0), (2, 0), (0, 3.4)], 0.8, 0.2), (1.6, 12.2, -12.4))
    return m


def imp_arm():
    """Its arm from the shoulder at the origin down, 10 long"""
    skin = Mat(None, tex='leather')
    m = loft(skin, [((0, 0.8, 0), 1.2, 1.2), ((0, -1, 0), 1.7, 1.7), ((0.4, -4.4, 0), 1.2, 1.2), ((0.2, -7.6, 0.8), 1.4, 1.4), ((0, -9, 1), 1.9, 1.7), ((0, -10.6, 1.2), 0, 0)], 7, closed=(True, True))
    for x in (-1.1, 0, 1.1):
        m.add(tooth(1.7, 0.45, Mat(0xf4e8c8)), (x, -10, 1.6), (160, 0, 0))
    return m


def imp_leg():
    """Its leg from the hip at the origin down, 9 long"""
    skin = Mat(None, tex='leather')
    m = loft(skin, [((0, 1, 0), 1.8, 1.8), ((0, -2, 0.4), 1.9, 2.0), ((0, -5, 0), 1.2, 1.2), ((0, -7.6, 0), 1.3, 1.3)], 7, closed=(True, True))
    m.add(loft(skin, [((0, -7.8, -1.6), 0, 0), ((0, -7.9, -0.8), 1.5, 1.1), ((0, -8, 2), 1.9, 1.0), ((0, -8.4, 4), 1.3, 0.6), ((0, -8.6, 4.6), 0, 0)], 7))
    for x in (-1.1, 0, 1.1):
        m.add(tooth(1.9, 0.5, Mat(0xf4e8c8)), (x, -8.5, 3.9), (100, 0, 0))
    return m


def imp_club():
    """The arm with a club in its hand, the club pointing ahead of it"""
    m = imp_arm()
    wood = Mat(0x9c6838, 0x5c3818, 'wood')
    m.add(loft(wood, [((0, -9.4, -2), 0.9, 0.9), ((0, -9.4, 4), 1.1, 1.1), ((0, -9.4, 11), 2.6, 2.6), ((0, -9.4, 15), 2.9, 2.9), ((0, -9.4, 17), 1.6, 1.6), ((0, -9.4, 17.4), 0, 0)], 8, uv=(2, 2)))
    for k, z in ((0, 11), (1, 12.4), (2, 11), (3, 12.4), (4, 14.6), (5, 14.6)):
        a = tau * k / 6 * 1.7
        r = rotation((0, 0, -math.degrees(a)))
        p = r @ np.array((0, 2.4, 0))
        m.add(tooth(2.2, 0.7, IRON), (p[0], -9.4 + p[1], z), (0, 0, -math.degrees(a)))
    return m


def imp_lance():
    """Cucco Cavalry: a striped lance along +z, its grip at the origin, its tip at 50"""
    m = Mesh()
    a, b = Mat(0xe83048, 0xa81830), Mat(0xf8f0e0, 0xd8c8a8)
    zs = [-12, -4, 6, 16, 26, 36, 44]
    rr = [1.6, 1.8, 1.7, 1.5, 1.2, 0.9, 0.6]
    for k in range(len(zs) - 1):
        m.add(loft(a if k & 1 else b, [((0, 0, zs[k]), rr[k], rr[k]), ((0, 0, zs[k + 1]), rr[k + 1], rr[k + 1])], 8, closed=(k == 0, k == len(zs) - 2)))
    m.add(lathe(GOLD, [(1.7, 0), (5.2, 2.6), (4.8, 3.2), (1.7, 1.4)], 12), (0, 0, 2), (90, 0, 0))
    m.add(loft(STEEL, [((0, 0, 43), 1.4, 1.4), ((0, 0, 45), 1.5, 1.5), ((0, 0, 52), 0, 0)], 7))
    m.add(plate(Mat(0xf8d040, 0xb08820, 'cloth', two=True), [(0, 0), (0, 7), (9, 3.4)], 0.3), (0, 1.2, 40), (0, 90, 0))
    return m


def shadow_arm():
    """Grabby Shadows: 26 of an arm along z, 14 wide, flat; the color given: all of it"""
    m = Mesh()
    c = Mat(None)
    for z0, z1 in ((-13, 0), (0, 13)):
        m.quad(c, ((-7, 0, z0), (0, 0)), ((-7, 0, z1), (0, 1)), ((7, 0, z1), (1, 1)), ((7, 0, z0), (1, 0)))
    return m


def shadow_hand():
    """Its hand, reaching +z, flat, 44 long, the palm at the origin"""
    m = Mesh()
    c = Mat(None)
    p = lambda x, z: ((x, 0, z), (x * 0.02, z * 0.02))
    palm = [(-6, -14), (-10, -8), (-13, 2), (-11, 10), (0, 12), (11, 10), (13, 2), (10, -8), (6, -14)]
    for a, b in zip(palm, palm[1:] + palm[:1]):
        m.tri(c, p(0, 0), p(*a), p(*b))
    fingers = [((-11.5, 2, 9), (-22, 8, 6), (-23, 16, 3.6), (-17, 23)), ((-7.4, 10.4, 5.4), (-9.6, 21, 4.6), (-9, 28, 2.8), (-5.6, 35)), ((0, 11.6, 5.6), (0, 24, 4.8), (0, 32, 2.8), (0.6, 39)), ((7.4, 10.4, 5.4), (9.6, 21, 4.6), (9, 28, 2.8), (6, 35)), ((11.5, 2, 9), (22, 8, 6), (23, 16, 3.6), (18, 23))]
    for f in fingers:
        prev = None
        for k, q in enumerate(f):
            nxt = f[min(k + 1, len(f) - 1)]
            was = f[max(k - 1, 0)]
            dx, dz = nxt[0] - was[0], nxt[1] - was[1]
            n = (dx * dx + dz * dz) ** 0.5
            w = (q[2] if len(q) > 2 else 0) / 2
            l, r = (q[0] - dz / n * w, q[1] + dx / n * w), (q[0] + dz / n * w, q[1] - dx / n * w)
            if prev:
                if w:
                    m.quad(c, p(*prev[0]), p(*l), p(*r), p(*prev[1]))
                else:
                    m.tri(c, p(*prev[0]), p(q[0], q[1]), p(*prev[1]))
            prev = (l, r)
    return m


def jack_box():
    """Jack-in-the-Box: 34 to a side, standing at the origin, open at the top, striped; the color given: every other stripe"""
    m = Mesh()
    c, w, gold = Mat(None, shine=0x303030), Mat(0xfff4dc, 0xe8d0a0), GOLD
    for side in range(4):
        s = Mesh()
        for k in range(6):
            x = -16.5 + 5.5 * k
            s.quad(w if k & 1 else c, ((x, 0.5, 16.8), (0, 0)), ((x + 5.5, 0.5, 16.8), (1, 0)), ((x + 5.5, 33.5, 16.8), (1, 1)), ((x, 33.5, 16.8), (0, 1)))
        s.quad(Mat(0x8890a8, 0x505870), ((-16.5, 0.5, 15.4), (0, 0)), ((-16.5, 33.5, 15.4), (0, 1)), ((16.5, 33.5, 15.4), (1, 1)), ((16.5, 0.5, 15.4), (1, 0)))
        s.add(box(gold, 34.6, 2.4, 2.4), (0, 1.2, 16.2))
        s.add(box(gold, 34.6, 2.4, 2.4), (0, 32.8, 16.2))
        s.add(box(gold, 2.4, 33, 2.4), (16.4, 17, 16.4))
        star = [((7 if k % 2 == 0 else 3) * -sin(pi * k / 5), (7 if k % 2 == 0 else 3) * cos(pi * k / 5)) for k in range(10)]
        s.add(plate(Mat(0xffd830, shine=0x605020), star, 1.4, 0.3), (0, 17, 17.2))
        m.add(s, (0, 0, 0), (0, 90 * side, 0))
    m.quad(Mat(0x20101c), ((-16, 4, -16), (0, 0)), ((-16, 4, 16), (0, 1)), ((16, 4, 16), (1, 1)), ((16, 4, -16), (1, 0)))
    return m


def jack_lid():
    """Its lid, hinged at the origin, reaching 34 to +z; the color given: as the box"""
    m = Mesh()
    c, w = Mat(None, shine=0x303030), Mat(0xfff4dc, 0xe8d0a0)
    for k in range(6):
        m.add(box(w if k & 1 else c, 5.8, 2.2, 34.8), (-14.5 + 5.8 * k, 1.1, 17))
    m.add(lathe(GOLD, [(0, 5), (2.2, 4.4), (2.8, 3.2), (1.6, 2)], 9), (0, 0, 17))
    m.both(box(GOLD, 5, 3, 2, 0.4), (9, 0.4, -0.2))
    return m


def jack_crank():
    """Its crank, out of the side at the origin toward +x"""
    bend_ = [(0, 0, 0), (5, 0, 0), (6.2, 0.25, 0), (6.9, 1.0, 0), (7.1, 2.4, 0), (7.1, 7.0, 0), (7.4, 8.5, 0), (8.4, 9.3, 0), (13.6, 9.4, 0)]
    m = tube(STEEL, bend_, 0.9, 10, up=(0, 0, 1), closed=(True, True))
    m.add(loft(Mat(0xe83028, shine=0xa07070), [((8.4, 9.4, 0), 1.3, 1.3), ((8.8, 9.4, 0), 1.9, 1.9), ((10.0, 9.4, 0), 2.35, 2.35), ((11.6, 9.4, 0), 2.45, 2.45), ((13.0, 9.4, 0), 1.9, 1.9), ((13.5, 9.4, 0), 1.0, 1.0)], 14, closed=(True, True)))
    m.add(lathe(GOLD, [(0.9, 0), (1.0, 0.2), (0.6, 0.6), (0, 0.7)], 10), (13.4, 9.4, 0), (0, 0, -90))
    m.add(lathe(GOLD, [(3.4, 0), (3.4, 0.6), (3.0, 1.0), (2.0, 1.1), (1.7, 1.9), (1.0, 2.1)], 16, lambda a, i: 1 + (0.09 * cos(6 * a) if i < 3 else 0)), (0, 0, 0), (0, 0, -90))
    return m


def boxing_glove():
    """A boxing glove toward +z, 24 long, its cuff at the origin: laced, a seam over the knuckles, a white patch"""
    m = Mesh()
    red, white = Mat(0xd81820, shine=0xa08080), Mat(0xfffaf0, 0xb0a498, 'cloth')
    m.add(loft(white, [((0, 0, 0), 4.6, 4.0), ((0, 0, 0.3), 5.6, 5.0), ((0, 0, 1.2), 5.8, 5.2), ((0, 0, 2.0), 5.4, 4.8), ((0, 0, 2.8), 5.7, 5.1), ((0, 0, 5.2), 5.7, 5.1), ((0, 0, 5.9), 5.2, 4.6)], 16, closed=(True, False), uv=(4, 1)))
    flat = lambda a, i: 1 - 0.07 * cos(2 * a) - 0.05 * max(0, cos(a)) ** 4
    m.add(loft(red, [((0, 0, 5.6), 5.0, 4.4), ((0, 0.1, 6.6), 5.8, 5.1), ((0, 0.4, 9), 6.9, 6.1), ((0, 0.9, 13), 8.5, 7.7), ((0, 1.0, 17.4), 8.9, 8.1), ((0, 0.6, 21), 7.6, 7.0), ((0, 0, 23.6), 4.6, 4.4), ((0, -0.3, 24.6), 0, 0)], 18, shape=flat))
    m.add(tube(Mat(0x941018, shine=0x604040), [(-8.2, 0.6, 14.4), (-7.6, 2.6, 20.0), (-3.6, 3.2, 23.2), (0, 3.3, 23.9), (3.6, 3.2, 23.2), (7.6, 2.6, 20.0), (8.2, 0.6, 14.4)], [0.1, 0.35, 0.4, 0.4, 0.4, 0.35, 0.1], 5))
    m.add(loft(red, [((5.4, 3.0, 7.6), 0, 0), ((7.0, 3.9, 8.8), 2.4, 2.1), ((8.6, 4.4, 11.6), 3.2, 2.8), ((8.8, 3.8, 15.2), 3.3, 2.9), ((7.2, 2.4, 18.2), 2.7, 2.4), ((5.0, 1.2, 20.0), 0, 0)], 11))
    m.add(plate(white, [(-2.6, -1.4), (2.6, -1.4), (3.0, 1.4), (-3.0, 1.4)], 0.6, 0.2), (0, 5.4, 3.4), (-90, 0, 0))
    lace = Mat(0xffffff)
    for k, z in enumerate((6.8, 9.2, 11.6)):
        y = -5.35 - (z - 6.8) * 0.40
        for s in (1, -1):
            m.add(tube(lace, [(-2.8 * s, y + 0.7, z), (0, y - 0.15 - 0.12 * s, z + 1.2), (2.8 * s, y - 0.3, z + 2.4)], 0.36, 4))
    return m


def straw_roll():
    """Sumo Ring: 60 of the straw around the ring, along x, tied three times, its underside a little sunk"""
    straw = Mat(0xf0d488, 0x9c7430, 'hair')
    lay = lambda a, i: 1 + 0.035 * cos(5 * a + 1.1 * i)
    m = loft(straw, [((-30, 2.2, 0), 3.8, 3.6), ((-28, 2.4, 0), 4.9, 4.4), ((-18, 2.4, 0), 4.6, 4.1), ((-9, 2.5, 0), 5.2, 4.7), ((0, 2.4, 0), 4.6, 4.1), ((9, 2.5, 0), 5.2, 4.7), ((18, 2.4, 0), 4.6, 4.1), ((28, 2.4, 0), 4.9, 4.4), ((30, 2.2, 0), 3.8, 3.6)], 10, uv=(3, 7), closed=(True, True), shape=lay)
    for x in (-18.5, -17.3, -0.6, 0.6, 17.3, 18.5):
        m.add(torus(Mat(0x8c6424, 0x4c300c, 'stripe'), 4.6, 0.55, 12, 4, uv=(6, 1)), (x, 2.4, 0), (0, 0, 90))
    return m


def sumo_belt():
    """The belt of an imp who wrestles: thick cloth wound around its waist, a knot behind, strings before; a topknot, a band"""
    m = Mesh()
    c = Mat(0x3448b0, 0x141c50, 'cloth')
    # Three turns of it, one over the other
    for k, y in enumerate((8.4, 9.9, 11.4)):
        m.add(loft(c, [((0, y - 0.85, 0.45), 5.9, 5.5), ((0, y - 0.5, 0.45), 6.55, 6.15), ((0, y + 0.45, 0.5), 6.65, 6.25), ((0, y + 0.85, 0.5), 6.0, 5.6)], 16, up=(0, 0, 1), uv=(5, 1), closed=(k == 0, k == 2)))
    m.add(loft(c, [((0, 11.9, 6.4), 2.2, 0.9), ((0, 9.6, 7.0), 2.5, 0.8), ((0, 6.8, 6.2), 2.8, 0.7), ((0, 4.8, 3.4), 2.2, 0.8), ((0, 4.6, 0), 1.8, 0.8)], 8, up=(0, 0, 1), closed=(True, True), uv=(2, 2)))
    m.add(loft(c, [((-3.6, 10.6, -5.8), 0.9, 1.2), ((-1.6, 10.2, -6.9), 1.7, 2.2), ((0, 10.0, -7.3), 1.3, 1.7), ((1.6, 10.2, -6.9), 1.7, 2.2), ((3.6, 10.6, -5.8), 0.9, 1.2)], 8, uv=(2, 1), closed=(True, True)))
    m.both(loft(c, [((0.5, 9.4, -7.0), 0.8, 0.5), ((1.5, 6.4, -7.6), 1.3, 0.5), ((1.8, 4.2, -7.0), 1.5, 0.4)], 6, up=(0, 0, 1), closed=(False, True)))
    for k in range(9):
        x = -5.2 + 1.3 * k
        z = 6.9 - abs(x) * 0.28
        m.add(tube(Mat(0xf8f0d8), [(x, 8.0, z), (x * 1.05, 6.2, z + 0.7), (x * 1.08, 4.2, z + 0.4)], [0.24, 0.24, 0.34], 4))
    hair = Mat(0x3c3840, 0x08080c, 'hair')
    m.add(loft(hair, [((0, 27.2, -1.6), 2.9, 2.9), ((0, 28.8, -1.6), 1.7, 1.7), ((0, 29.9, -1.6), 0.95, 0.95), ((0, 31.2, -1.4), 1.5, 1.2), ((0, 32.0, -0.2), 1.9, 1.0), ((0, 31.8, 1.4), 1.6, 0.8), ((0, 31.4, 2.4), 0, 0)], 9, uv=(2, 2)))
    m.add(torus(Mat(0xf8f0e0, 0xb0a080, 'cloth'), 1.05, 0.42, 12, 6), (0, 29.9, -1.6))
    return m


FOLK_SKIN = Mat(0xf0c090, 0xd89868, shine=0x181410)
FOLK_WHITE = Mat(0xffffff)


def folk_arm():
    """A person's arm from the shoulder at the origin down to the wrist, 13 long, folds at the elbow, a cuff; the color given: the sleeve"""
    c = Mat(None, tex='cloth')
    fold = lambda a, i: 1 + 0.05 * sin(3 * a + 2.2 * i) * (0 < i < 8)
    m = loft(c, [((0, 1.7, 0), 0, 0), ((0, 1.1, 0), 1.7, 1.7), ((0, -0.4, 0), 2.45, 2.4), ((0.1, -3.4, 0), 2.35, 2.3), ((0.2, -5.4, 0), 2.0, 2.05), ((0.25, -6.6, 0), 2.35, 2.3), ((0.2, -7.6, 0.1), 2.0, 2.0), ((0.05, -11.2, 0.5), 2.2, 2.15), ((0, -11.6, 0.55), 2.0, 1.95), ((0, -11.6, 0.55), 2.5, 2.45), ((0, -13, 0.7), 2.6, 2.5), ((0, -13, 0.7), 1.6, 1.6)], 11, uv=(2, 2), shape=fold, closed=(False, True))
    m.add(lathe(Mat(0xf8f0d8, shine=0x070f27), [(0.42, 0), (0.3, 0.2), (0, 0.24)], 7), (2.4, -12.3, 0.9), (0, 0, -90))
    return m


def folk_hand():
    """The left hand hanging from the wrist at the origin, its fingers a little curled; the color given: all of it"""
    c = Mat(None, shine=0x282018)
    m = loft(c, [((0, 0.6, 0.6), 1.25, 1.25), ((0, -0.4, 0.7), 1.2, 1.45), ((0, -1.4, 0.9), 1.4, 2.05), ((-0.1, -2.8, 1.0), 1.35, 2.3), ((-0.2, -3.8, 1.1), 1.05, 2.15), ((-0.3, -4.3, 1.1), 0, 0)], 10)
    for k, l in enumerate((2.3, 2.9, 3.0, 2.6)):
        z = -0.5 + 1.08 * k
        # Knuckle, joints, a round tip
        q = [(-0.1, -3.1, z), (-0.25, -3.7 - l * 0.28, z + 0.1), (-0.5, -3.7 - l * 0.58, z + 0.12), (-1.0, -3.7 - l * 0.86, z + 0.15), (-1.5, -3.7 - l, z + 0.15)]
        m.add(tube(c, q, [0.66, 0.60, 0.62, 0.50, 0.0], 6))
    m.add(tube(c, [(0, -0.8, 1.9), (-0.5, -1.9, 3.2), (-0.9, -3.0, 3.8), (-1.2, -4.0, 3.8), (-1.3, -4.5, 3.6)], [0.75, 0.82, 0.66, 0.56, 0.0], 6))
    return m


def folk_leg():
    """The leg from the hip at the origin down, 17 long, folds at the knee, a turned-up hem, and its shoe with laces; the color given: the trousers"""
    c = Mat(None, tex='cloth')
    fold = lambda a, i: 1 + 0.045 * sin(3 * a + 2.0 * i) * (1 < i < 7)
    m = loft(c, [((0, 1.5, 0), 2.6, 2.8), ((0, -1, 0.1), 3.1, 3.2), ((0, -5.6, 0.3), 2.75, 2.85), ((0, -7.2, 0.5), 2.45, 2.6), ((0, -8.4, 0.4), 2.75, 2.8), ((0, -9.6, 0.1), 2.45, 2.5), ((0, -12.6, -0.2), 2.6, 2.7), ((0, -12.9, -0.2), 2.45, 2.55), ((0, -12.9, -0.2), 2.95, 3.05), ((0, -14.6, -0.2), 2.95, 3.05), ((0, -14.6, -0.2), 2.0, 2.0)], 11, uv=(2, 2), shape=fold, closed=(True, True))
    shoe, sole = Mat(0x5c3420, shine=0x706050), Mat(0x20140e)
    m.add(loft(shoe, [((0, -15.2, -3.2), 0, 0), ((0, -14.9, -2.7), 1.7, 1.5), ((0, -14.6, -0.8), 2.2, 2.0), ((0, -15.0, 2.0), 2.45, 1.7), ((0, -15.6, 4.6), 2.5, 1.35), ((0, -15.9, 6.4), 1.8, 0.95), ((0, -16.1, 7.2), 0, 0)], 11))
    m.add(loft(sole, [((0, -16.7, -3.3), 1.2, 0.35), ((0, -16.7, -2.4), 2.1, 0.4), ((0, -16.7, 1.0), 2.3, 0.4), ((0, -16.7, 4.8), 2.7, 0.4), ((0, -16.7, 6.8), 1.7, 0.35), ((0, -16.7, 7.4), 0.8, 0.3)], 6, closed=(True, True)))
    for z, y in ((1.4, -13.35), (2.7, -13.85)):
        m.add(tube(Mat(0xe8d8b8), [(-1.0, y - 0.25, z), (0, y + 0.1, z + 0.15), (1.0, y - 0.25, z)], 0.17, 4))
    return m


def folk_head(m, skin=None, eye=0x302018, brow=0x402818, smile=1.0):
    """A head on a neck: its middle 40 up, eyes with lids, ears, a nose, lips, cheeks"""
    s = skin or FOLK_SKIN
    m.add(tube(s, [(0, 31, 0), (0, 35.5, 0.2)], 2.2, 9))
    # A brow over the eyes, a jaw narrower than the cheeks
    form = lambda a, i: 1 + 0.035 * cos(2 * a) * (i in (3, 4)) - 0.03 * cos(4 * a)
    m.add(loft(s, [((0, 33.4, 0.9), 0, 0), ((0, 33.9, 0.9), 2.7, 2.9), ((0, 35.6, 0.8), 4.4, 4.7), ((0, 38.2, 0.5), 5.6, 5.8), ((0, 41, 0.2), 6.0, 6.0), ((0, 43.6, 0), 5.4, 5.6), ((0, 45.8, 0), 3.4, 3.6), ((0, 46.6, 0), 0, 0)], 14, up=(0, 0, 1), shape=form))
    m.both(loft(s, [((5.6, 38.2, 0.2), 0.4, 0.5), ((6.2, 39.4, 0.0), 0.65, 1.2), ((6.5, 40.9, -0.3), 0.5, 1.15), ((6.2, 41.7, -0.3), 0, 0)], 6, up=(0, 0, 1)))
    for k in (1, -1):
        m.add(dome(FOLK_WHITE, 1.42, 1.6, 0.75, 9), (k * 2.3, 40.6, 5.45), (0, k * 20, 0))
        m.add(spot(Mat(eye if eye != 0x302018 else 0x6c4420), 0.92, 1.08, 8), (k * 2.25, 40.5, 6.22), (0, k * 14, 0))
        m.add(spot(Mat(0x100c0c), 0.5, 0.6, 7), (k * 2.25, 40.5, 6.36), (0, k * 14, 0))
        m.add(spot(Mat(0xffffff, glow=True), 0.24, 0.28, 5), (k * 2.25 + 0.36, 40.95, 6.5), (0, k * 14, 0))
        m.add(tube(s, [(k * 0.8, 41.4, 5.6), (k * 2.3, 42.25, 6.1), (k * 3.9, 41.4, 5.0)], [0.15, 0.42, 0.15], 5))
    m.both(loft(Mat(brow, None, None), [((0.8, 42.9, 5.9), 0, 0), ((1.5, 43.4, 5.9), 0.5, 0.45), ((3.0, 43.7, 5.4), 0.45, 0.4), ((4.4, 42.9, 4.3), 0, 0)], 5))
    m.add(loft(s, [((0, 41.6, 5.7), 0, 0), ((0, 40.0, 6.4), 0.55, 0.6), ((0, 38.8, 7.1), 1.05, 0.95), ((0, 38.1, 6.4), 0, 0)], 7, up=(0, 0, 1)))
    lip = Mat(0xb04840, shine=0x302020)
    m.add(loft(lip, [((-2.3, 36.7 + 0.6 * smile, 5.1), 0, 0), ((-1.1, 36.55 + 0.1 * smile, 5.8), 0.42, 0.4), ((0, 36.5, 5.95), 0.5, 0.42), ((1.1, 36.55 + 0.1 * smile, 5.8), 0.42, 0.4), ((2.3, 36.7 + 0.6 * smile, 5.1), 0, 0)], 5, up=(0, 0, 1)))
    return m


def folk_torso(c, wide=1.0, uv=(3, 2)):
    """From the hips to the neck"""
    return loft(c, [((0, 14.6, 0), 4.6 * wide, 3.8 * wide), ((0, 16, 0), 6.2 * wide, 5.0 * wide), ((0, 20, 0.3), 6.6 * wide, 5.4 * wide), ((0, 25, 0.2), 6.8 * wide, 5.0 * wide), ((0, 29.6, 0), 7.0, 4.2), ((0, 32, 0), 4.6, 3.2), ((0, 33, 0), 2.4, 2.4)], 13, up=(0, 0, 1), uv=uv, closed=(True, False))


def folk_mime():
    """Mime Attack: a striped shirt, braces, a white face with a tear, a beret, no smile"""
    m = Mesh()
    white, black = Mat(0xf4f4f4, 0xd8d8e0, 'cloth'), Mat(0x202028, shine=0x202028)
    prof = [(14.6, 4.6, 3.8), (16, 6.2, 5.0), (20, 6.6, 5.4), (25, 6.8, 5.0), (29.6, 7.0, 4.2), (32, 4.6, 3.2), (33, 2.4, 2.4)]

    def at(y):
        for (y0, a0, b0), (y1, a1, b1) in zip(prof, prof[1:]):
            if y <= y1:
                t = (y - y0) / (y1 - y0)
                return mix(a0, a1, t), mix(b0, b1, t)
        return prof[-1][1:]
    ys = [14.6, 16.4, 18.4, 20.4, 22.4, 24.4, 26.4, 28.4, 30.4, 33]
    for k, (y0, y1) in enumerate(zip(ys, ys[1:])):
        m.add(loft(black if k & 1 else white, [((0, y0, 0.1), *at(y0)), ((0, y1, 0.1), *at(y1))], 13, up=(0, 0, 1), closed=(k == 0, False)))
    red = Mat(0xd02838)
    m.both(tube(red, [(3.4, 15.6, 5.0), (3.6, 21, 5.8), (3.8, 27, 5.0), (3.6, 31.6, 2.4), (3.4, 30.4, -3.4), (3.2, 22, -5.4), (3, 15.6, -4.8)], 0.55, 4))
    pale = Mat(0xffffff, 0xe8e8f0, shine=0x202020)
    folk_head(m, pale, 0x101018, 0x101018, -1.0)
    m.both(tube(Mat(0x101018), [(2.5, 42.5, 6.1), (2.5, 38.6, 6.3)], 0.3, 4))
    m.add(ball(Mat(0x3878d8, shine=0x80a0c0), (0.55, 0.9, 0.4), 6, 4), (2.6, 37.6, 6.0))
    m.add(tube(Mat(0xc01830), [(-1.5, 36.6, 5.6), (0, 37.1, 6.1), (1.5, 36.6, 5.6)], 0.6, 5, closed=(True, True)))
    # The beret
    m.add(loft(black, [((0, 43.6, 0), 5.8, 5.8), ((0.6, 45.0, -0.4), 8.0, 7.8), ((1.4, 47.0, -0.8), 7.0, 6.8), ((1.8, 48.2, -1.0), 0, 0)], 14, up=(0, 0, 1)))
    m.add(tube(black, [(1.8, 48.0, -1), (2.2, 49.8, -1)], 0.4, 4, closed=(False, True)))
    return m


def mime_glove():
    """His right hand, flat on something in the plane of x and y, seen from +z: a white glove, 12 tall"""
    g = Mat(0xffffff, 0xe4e4f0, shine=0x101010)
    m = loft(g, [((0, -5.6, 0), 2.6, 1.0), ((0, -4, 0), 2.9, 1.1), ((0, 0, 0), 3.4, 1.0), ((0, 2.2, 0), 3.2, 0.9)], 9, up=(0, 0, 1), closed=(True, True))
    for x, y, a, l in ((-2.7, 1.8, 10, 4.2), (-0.95, 2.4, 3, 5.4), (0.9, 2.4, -4, 5.2), (2.6, 1.6, -13, 4.0)):
        m.add(loft(g, [((0, 0, 0), 1.0, 0.8), ((0, l * 0.75, 0), 1.0, 0.85), ((0, l * 0.94, 0), 0.65, 0.6), ((0, l, 0), 0, 0)], 6, up=(0, 0, 1)), (x, y, 0), (0, 0, a))
    m.add(loft(g, [((0, 0, 0), 1.2, 0.9), ((0, 3.2, 0), 1.1, 0.85), ((0, 4.2, 0), 0.7, 0.6), ((0, 4.5, 0), 0, 0)], 6, up=(0, 0, 1)), (3.0, -2.4, 0), (0, 0, -52))
    m.add(torus(Mat(0xe0e0ec), 2.6, 0.6, 9, 4).bend(lambda x, y, z: (x, y, z * 0.45)), (0, -5.6, 0))
    for x in (-1.2, 0, 1.2):
        m.add(tube(Mat(0x404048), [(x, -2.6, 1.05), (x, 0.6, 1.05)], 0.2, 4))
    return m


def folk_gran():
    """Strict Grandma: a long dress, an apron, a shawl, a bun, half-moon glasses"""
    m = Mesh()
    dress = Mat(None, tex='cloth')
    m.add(loft(dress, [((0, 0.2, 0), 9.6, 8.6), ((0, 1.4, 0), 10.2, 9.2), ((0, 8, 0), 8.6, 7.6), ((0, 16, 0), 7.4, 6.4), ((0, 21, 0.4), 7.4, 6.4), ((0, 27, 0.8), 7.4, 6.0)], 12, up=(0, 0, 1), uv=(4, 3), closed=(True, False), shape=lambda a, i: 1 + 0.03 * cos(6 * a) * (i < 3)))
    m.add(torus(Mat(0xf8f0f8), 9.8, 0.7, 12, 3), (0, 1.0, 0))
    apron = Mat(0xfff8f0, 0xd8c4c4, 'cloth')
    m.add(sheet(apron, lambda u, v: ((u - 0.5) * mix(9.0, 12.6, v), 19 - 15 * v, mix(7.2, 9.6, v) - 2.2 * (2 * u - 1) ** 2), 5, 2, (2, 2)))
    m.add(torus(apron, 7.1, 0.6, 11, 3), (0, 19, 0.2))
    shawl = Mat(0xe080a4, 0x8c3454, 'cloth')
    m.add(loft(shawl, [((0, 25.4, 0.4), 7.0, 5.6), ((0, 25.2, 0.4), 8.8, 7.0), ((0, 28.6, 0.2), 8.6, 5.8), ((0, 32.2, 0), 4.8, 4.0), ((0, 33.6, 0), 3.0, 3.0)], 12, up=(0, 0, 1), uv=(3, 2), shape=lambda a, i: 1 + 0.03 * cos(6 * a) * (i == 1)))
    m.add(dome(Mat(0x30b0a0, shine=0x80a0a0), 0.9, 1.1, 0.8, 8), (0, 29.6, 5.6), (-14, 0, 0))
    folk_head(m, None, 0x304878, 0xd8d8e0, -1.4)
    hair = Mat(0xf0f0f8, 0x9c9cb0, 'hair')
    m.add(loft(hair, [((0, 37.4, -4.4), 0, 0), ((0, 38.4, -3.4), 5.0, 3.6), ((0, 42, -2.0), 6.6, 5.6), ((0, 45, -0.8), 5.8, 5.6), ((0, 47.0, -0.4), 3.4, 3.4), ((0, 47.6, -0.4), 0, 0)], 11, up=(0, 0, 1), uv=(5, 2)))
    m.add(ball(hair, (3.6, 3.2, 3.6), 8, 5, uv=(3, 2)), (0, 49.2, -2.4))
    m.add(tube(Mat(0xa06030), [(-5, 50.4, -3.4), (5, 48.6, -2.0)], 0.35, 4, closed=(True, True)))
    m.both(torus(GOLD, 1.9, 0.26, 9, 3), (2.4, 39.4, 6.7), (74, 18, 0))
    m.add(tube(GOLD, [(-0.8, 39.8, 7.3), (0.8, 39.8, 7.3)], 0.22, 3))
    return m


def slipper():
    """Her slipper, held by its heel at the origin, 12 long toward -y"""
    m = Mesh()
    pink, sole, fluff = Mat(0xe87098, 0xb04870, 'cloth'), Mat(0xb08858, 0x806038, 'leather'), Mat(0xfff0f4, 0xd8a8c0, 'fur')
    # A sole with a heel under it, and what the foot stands on
    m.add(loft(sole, [((0, 1.5, 0), 0, 0), ((0, 1.1, 0), 1.3, 0.5), ((0, 0, 0), 1.9, 0.6), ((0, -3, 0), 1.8, 0.55), ((0, -5.4, 0), 2.1, 0.55), ((0, -8, 0), 2.6, 0.55), ((0, -10, 0), 2.2, 0.55), ((0, -11.2, 0), 1.0, 0.5), ((0, -11.5, 0), 0, 0)], 10, up=(0, 0, 1), uv=(2, 3)))
    m.add(loft(sole, [((0, 0.9, -0.8), 1.5, 0.6), ((0, -2.2, -0.8), 1.6, 0.6)], 8, up=(0, 0, 1), closed=(True, True)))
    m.add(loft(fluff, [((0, 0.9, 0.5), 1.2, 0.4), ((0, -2, 0.5), 1.6, 0.4), ((0, -4.8, 0.6), 1.9, 0.5)], 8, up=(0, 0, 1), closed=(True, True)))
    # Its toe, a rim of fluff at the opening, a pompon
    m.add(loft(pink, [((0, -4.6, 1.5), 2.5, 1.5), ((0, -6.4, 1.75), 3.0, 1.75), ((0, -8.6, 1.55), 2.9, 1.5), ((0, -10.4, 1.05), 2.0, 1.05), ((0, -11.6, 0.5), 0, 0)], 12, up=(0, 0, 1), uv=(3, 2)))
    m.add(tube(fluff, [(2.7 * cos(a), -4.5 + 0.35 * sin(3 * a), 1.2 + 1.9 * sin(a)) for a in [pi * (k / 8 * 1.24 - 0.12) for k in range(9)]], [0.55, 0.75, 0.85, 0.8, 0.9, 0.8, 0.85, 0.75, 0.55], 6, up=(0, 1, 0), uv=(1, 4), closed=(True, True)))
    m.add(blob(fluff, [(0, 0, 0, 1.2)] + [(1.0 * cos(k * 2.4), 1.0 * sin(k * 2.4), 0.6 * cos(k * 1.3), 0.65) for k in range(7)], 10, 7, uv=(2, 1)), (0, -6.6, 3.7))
    return m


def folk_kid():
    """Loudmouth: a jersey with a 1, a cap turned round, freckles, a mouth wide open"""
    m = Mesh()
    m.add(folk_torso(Mat(None, tex='cloth')))
    m.add(plate(FOLK_WHITE, [(-1, -3.4), (1, -3.4), (1, 3.4), (-1.0, 3.4), (-2.4, 2.0), (-1, 2.0)], 0.6), (0, 24, 5.6))
    folk_head(m)
    m.add(ball(Mat(0x581018), (2.5, 2.1, 1.0), 9, 5), (0, 36.8, 5.4))
    m.add(box(FOLK_WHITE, 2.8, 0.7, 0.5), (0, 38.2, 5.9))
    m.add(ball(Mat(0xe86078), (1.4, 0.7, 0.6), 7, 4), (0, 35.6, 6.0))
    for x, y in ((3.6, 38.6), (4.3, 39.2), (3.0, 38.0)):
        m.both(ball(Mat(0xc07040), 0.32, 4, 3), (x, y, 5.6 - (x - 3) * 0.7))
    hair = Mat(0xd86828, 0x984010, 'hair')
    m.add(loft(hair, [((0, 38.4, -4.8), 0, 0), ((0, 39.4, -3.0), 5.0, 3.6), ((0, 43, -1.2), 6.3, 5.8), ((0, 44.6, -0.6), 6.0, 6.0)], 12, up=(0, 0, 1), uv=(4, 2)))
    cap = Mat(0x2868c8, 0x184888, 'cloth')
    m.add(loft(cap, [((0, 43.0, 0), 6.6, 6.7), ((0, 45.4, 0), 6.2, 6.3), ((0, 47.6, 0), 4.0, 4.0), ((0, 48.6, 0), 0, 0)], 13, up=(0, 0, 1)))
    m.add(ball(GOLD, 0.8, 6, 4), (0, 48.7, 0))
    m.add(loft(cap, [((0, 43.2, -5.4), 5.0, 0.6), ((0, 42.6, -9), 4.6, 0.5), ((0, 42.0, -11.4), 2.6, 0.4), ((0, 41.9, -12), 0, 0)], 9))
    return m


def megaphone():
    """Its mouthpiece at the origin, 17 long toward +z: a grip with a trigger, a carrying loop, bands around the horn"""
    m = Mesh()
    red, white, dark = Mat(0xe83020, shine=0x90706c), Mat(0xfcf8f0, shine=0x202020), Mat(0x30323c, shine=0x505460)
    r = lambda mat, prof: m.add(lathe(mat, prof, 18), (0, 0, 0), (90, 0, 0))
    r(dark, [(1.2, 0.4), (1.9, 0), (2.3, 0.4), (2.1, 1.4), (1.7, 2.0)])
    r(white, [(1.7, 2.0), (2.7, 2.5), (3.0, 3.2), (3.0, 6.6), (2.7, 7.0)])
    r(red, [(2.7, 7.0), (3.4, 9.6), (4.7, 12.4), (6.5, 14.8)])
    r(white, [(6.5, 14.8), (8.2, 16.4), (8.7, 16.8), (8.6, 17.2), (8.2, 17.1)])
    m.add(lathe(Mat(0x581010, two=True), [(8.2, 17.1), (6.2, 14.6), (4.4, 12.2), (2.8, 8.4), (0, 8.2)], 18).flip().flip(), (0, 0, 0), (90, 0, 0))
    m.add(lathe(dark, [(2.6, 0), (2.3, 1.0), (0, 1.4)], 12), (0, 0, 8.2), (90, 0, 0))
    m.add(loft(dark, [((0, -2.2, 5.0), 0.9, 1.25), ((0, -4.4, 5.2), 0.8, 1.1), ((0, -7.2, 4.6), 0.95, 1.3), ((0, -7.8, 4.5), 0.7, 1.0)], 9, up=(0, 0, 1), closed=(True, True)))
    m.add(box(Mat(0xf8d030, shine=0x605020), 0.8, 1.6, 0.6, 0.2), (0, -3.9, 6.5))
    m.add(tube(dark, [(0, 2.9, 3.6), (0, 4.6, 4.2), (0, 4.6, 6.2), (0, 2.9, 6.6)], 0.38, 6))
    return m


def folk_post():
    """Special Delivery: a uniform with brass buttons, a satchel, a peaked cap with a badge"""
    m = Mesh()
    blue = Mat(None, tex='cloth')
    m.add(folk_torso(blue))
    for y in (18.4, 21.6, 24.8, 28):
        m.add(ball(GOLD, 0.7, 6, 4), (0, y, 5.8 if y < 26 else 5.0))
    m.add(loft(Mat(0xf8f8f8), [((0, 32, 3.0), 1.6, 0.8), ((0, 30, 4.4), 0.6, 0.4)], 5))
    strap = Mat(0x885428, 0x5c3414, 'leather')
    m.add(tube(strap, [(6.2, 31.4, 1.6), (2.4, 28, 5.2), (-3.4, 21.6, 6.0), (-7.4, 17.4, 2.6)], 0.8, 4))
    m.add(tube(strap, [(6.2, 31.4, 1.6), (4, 28, -4.2), (-3, 21, -5.4), (-7.4, 17.4, -2.0)], 0.8, 4))
    m.add(box(Mat(0xa86c38, 0x744820, 'leather'), 4.4, 9, 11, 1.2, uv=0.1), (-9.4, 13.6, 0))
    m.add(box(strap, 4.8, 4.4, 11.4, 1.2), (-9.5, 16.4, 0))
    m.add(box(GOLD, 0.8, 1.8, 1.8, 0.3), (-12.0, 14.2, 0))
    for z in (-2.4, 1.4):
        m.add(box(FOLK_WHITE, 2.4, 5.4, 3.2), (-9.4, 18.4, z), (6, 0, 0))
    folk_head(m, None, 0x302018, 0x704018, 1.4)
    m.add(loft(Mat(0x704018, 0x482808, 'hair'), [((0, 38.0, -4.6), 0, 0), ((0, 39.4, -3.0), 5.0, 3.6), ((0, 43, -1.0), 6.3, 5.8), ((0, 44.4, -0.6), 6.0, 6.0)], 12, up=(0, 0, 1), uv=(4, 2)))
    m.both(loft(Mat(0x704018, 0x482808, 'hair'), [((0.2, 38.0, 6.6), 0.7, 0.6), ((2.0, 38.2, 6.4), 0.8, 0.7), ((4.2, 39.4, 5.4), 0, 0)], 5))
    cap = Mat(0x203878, 0x101c48, 'cloth')
    m.add(loft(cap, [((0, 43.4, 0), 6.4, 6.6), ((0, 45.4, 0.2), 6.4, 6.6), ((0, 47.6, 0.2), 8.0, 8.0), ((0, 49.0, -0.6), 6.8, 6.8), ((0, 49.6, -0.8), 0, 0)], 14, up=(0, 0, 1)))
    m.add(torus(GOLD, 6.5, 0.45, 14, 4), (0, 45.2, 0.2))
    m.add(loft(Mat(0x181820, shine=0x606070), [((0, 44.0, 5.4), 5.0, 0.5), ((0, 43.4, 9), 4.2, 0.5), ((0, 42.9, 10.6), 0, 0)], 9))
    m.add(plate(GOLD, [(-1.8, 1.6), (-1.8, -0.4), (0, -2), (1.8, -0.4), (1.8, 1.6)], 0.8, 0.2), (0, 47.4, 7.6), (-14, 0, 0))
    return m


def parcel():
    """20 across, 14 tall, standing at the origin: brown paper, string, a red seal, stamps"""
    m = box(Mat(0xc89860, 0x98683c, 'card'), 20, 14, 16, 0.6, uv=0.08).bend(lambda x, y, z: (x, y + 7, z))
    cord = Mat(0xf4ecd8, 0xc8b890, 'hair')
    m.add(box(cord, 20.5, 14.5, 0.9).bend(lambda x, y, z: (x, y + 7, z)))
    m.add(box(cord, 0.9, 14.5, 16.5).bend(lambda x, y, z: (x, y + 7, z)))
    m.both(tube(cord, [(0, 14.4, 0), (2.4, 16.8, 0.6), (4.8, 15.4, 0.4), (0.4, 14.6, 0)], 0.4, 4))
    m.add(lathe(Mat(0xc81828, shine=0x804040), [(1.9, 0), (1.7, 0.7), (0, 0.8)], 10), (0, 14.4, 0))
    m.add(plate(Mat(0x60a8e0), [(-1.6, -2), (1.6, -2), (1.6, 2), (-1.6, 2)], 0.2), (6.4, 10.4, 8.1))
    m.add(plate(Mat(0xe8c040), [(-1.6, -2), (1.6, -2), (1.6, 2), (-1.6, 2)], 0.2), (6.0, 5.4, 8.1), (0, 0, 8))
    return m


def folk_sale():
    """Pushy Salesman: a checkered suit, a bow tie, a pencil mustache, teeth, a straw boater"""
    m = Mesh()
    check = Mat(0xd89838, 0x9c6018, 'stripe')
    m.add(folk_torso(check, 1.1, (8, 1)))
    m.add(loft(Mat(0xf8f4ec), [((0, 32.4, 2.6), 2.0, 0.8), ((0, 28, 4.9), 2.2, 0.8), ((0, 22, 5.9), 0, 0)], 6, up=(0, 0, 1)))
    lapel = Mat(0x7c4c18)
    m.both(loft(lapel, [((2.6, 32.4, 2.4), 1.0, 0.6), ((3.0, 28, 5.0), 1.5, 0.6), ((0.8, 21.4, 6.2), 0, 0)], 5, up=(0, 0, 1)))
    m.both(loft(Mat(0xd02040, shine=0x502020), [((0, 32.2, 3.8), 0.6, 0.6), ((3.0, 32.4, 3.8), 1.7, 0.7), ((3.6, 32.4, 3.8), 0, 0)], 6))
    m.add(ball(Mat(0xd02040), 0.9, 7, 4), (0, 32.2, 4.0))
    folk_head(m, None, 0x302018, 0x201008, 2.4)
    m.add(ball(Mat(0x581018), (3.2, 1.6, 0.9), 10, 5), (0, 36.7, 5.3))
    m.add(box(FOLK_WHITE, 4.6, 1.3, 0.6, 0.2), (0, 37.0, 6.0))
    m.add(ball(GOLD, 0.5, 5, 3), (1.2, 36.9, 6.4))
    m.both(tube(Mat(0x201008), [(0.2, 38.2, 6.7), (2.4, 38.5, 6.2), (4.6, 39.8, 5.0)], [0.5, 0.45, 0.2], 5))
    m.add(loft(Mat(0x201008, 0x100804, 'hair', shine=0x303030), [((0, 38.0, -4.6), 0, 0), ((0, 39.4, -3.0), 5.0, 3.6), ((0, 43, -1.0), 6.3, 5.8), ((0, 45.4, -0.2), 5.4, 5.6)], 12, up=(0, 0, 1), uv=(4, 2)))
    straw = Mat(0xf0d890, 0xc8a050, 'hair')
    m.add(lathe(straw, [(9.4, 0), (9.6, 0.5), (6.2, 0.9)], 16), (0, 44.4, -0.2), (-6, 0, 6))
    m.add(lathe(straw, [(6.2, 0.8), (6.2, 4.4), (5.8, 5.0), (0, 5.2)], 16), (0, 44.4, -0.2), (-6, 0, 6))
    m.add(lathe(Mat(0xd02040), [(6.3, 0.9), (6.35, 2.9)], 16), (0, 44.4, -0.2), (-6, 0, 6))
    return m


def folk_man():
    """Mistaken Identity: a heavy man with a beard and a scowl; the color given: his shirt"""
    m = Mesh()
    m.add(folk_torso(Mat(None, tex='cloth'), 1.25))
    m.add(torus(Mat(0x482c18, shine=0x302010), 7.4, 0.9, 14, 4).bend(lambda x, y, z: (x, y, z * 0.84)), (0, 16.6, 0))
    m.add(box(GOLD, 3, 2.4, 1, 0.4), (0, 16.6, 6.6))
    m.both(tube(Mat(0x604028, 0x402818, 'cloth'), [(3.8, 17, 6.0), (4.0, 23, 6.6), (4.0, 29, 4.4), (3.8, 32, 1.4), (3.6, 28, -4.6), (3, 17, -5.6)], 0.7, 4))
    folk_head(m, None, 0x302018, 0x301c10, -1.6)
    dark = Mat(0x4c3020, 0x2c1a10, 'hair')
    m.add(loft(dark, [((0, 31.0, 4.2), 0, 0), ((0, 32.6, 3.8), 3.0, 2.4), ((0, 35.0, 2.6), 5.0, 3.8), ((0, 37.0, 0.8), 5.8, 4.8), ((0, 38.8, -0.4), 6.2, 4.8)], 12, up=(0, 0, 1), uv=(4, 2)))
    m.both(loft(dark, [((0.2, 38.0, 6.8), 0.8, 0.7), ((2.2, 37.6, 6.4), 1.0, 0.9), ((3.6, 36.4, 5.2), 0, 0)], 6))
    m.both(loft(Mat(0x301c10), [((0.6, 41.9, 6.4), 0.4, 0.4), ((2.4, 43.0, 6.0), 0.8, 0.7), ((4.6, 44.0, 4.4), 0, 0)], 5))
    m.both(loft(dark, [((5.6, 42.6, -1.4), 1.2, 3.0), ((5.8, 39.6, -1.0), 1.0, 2.4), ((5.4, 38, -1), 0, 0)], 6, up=(0, 0, 1)))
    return m


def bowler():
    """Tax Collectors: a black bowler hat, 20 wide, its brim at the origin"""
    black = Mat(0x24242c, 0x101014, 'cloth', shine=0x303038)
    m = lathe(black, [(8.4, 0.2), (10.2, 1.0), (10.4, 1.7), (9.6, 1.4), (7.0, 0.8)], 16)
    m.add(lathe(black, [(7.0, 0.6), (7.2, 3.4), (6.4, 6.6), (4.0, 8.4), (0, 9.0)], 16))
    m.add(lathe(Mat(0x6c6c80), [(7.15, 1.0), (7.3, 2.8)], 16))
    return m


def briefcase():
    """...and a briefcase, 15 wide, standing at the origin: stitched edges, brass corners, locks, a rupee on it"""
    leather = Mat(0x8c5028, 0x4c2810, 'leather')
    m = box(leather, 15, 10, 4.4, 0.8, uv=0.12).bend(lambda x, y, z: (x, y + 5, z))
    m.add(box(Mat(0x40200c), 15.15, 0.35, 4.6, 0.1), (0, 7.2, 0))
    for x in (-7.0, 7.0):
        for y in (0.5, 9.5):
            m.add(box(GOLD, 1.7, 1.7, 4.7, 0.3), (x, y, 0))
    m.add(tube(Mat(0x5c3014, shine=0x483828), [(-3.0, 10.2, 0), (-2.8, 11.7, 0), (-1.8, 12.4, 0), (1.8, 12.4, 0), (2.8, 11.7, 0), (3.0, 10.2, 0)], [0.45, 0.5, 0.62, 0.62, 0.5, 0.45], 7, up=(0, 0, 1)))
    m.both(torus(GOLD, 0.7, 0.24, 9, 5), (3.0, 10.1, 0), (90, 0, 0))
    for x in (-4.4, 4.4):
        m.add(box(GOLD, 2.0, 2.4, 0.7, 0.25), (x, 7.0, 2.35))
        m.add(lathe(Mat(0x38240c), [(0.34, 0), (0, 0.05)], 7), (x, 6.6, 2.72), (90, 0, 0))
    # A rupee set in the leather: its table, its slants
    o = [(0, -2.9), (1.8, -1.4), (1.8, 1.4), (0, 2.9), (-1.8, 1.4), (-1.8, -1.4)]
    m.add(plate(Mat(0x38c860, shine=0x90c8a0), o, 1.2, 0.55), (0, 3.7, 2.3))
    return m


def cow():
    """Cow Stampede: 46 at the shoulder, facing +z, without legs (cow_leg) and tail (cow_tail)"""
    m = Mesh()
    hide, dark, pink = Mat(0xf8f4ec, 0xd8d0c4, 'fur'), Mat(0x382820, 0x201410, 'fur'), Mat(0xf0a8a0, 0xc87878)
    m.add(loft(hide, [((0, 33, -26), 0, 0), ((0, 32.6, -24.6), 7.4, 8), ((0, 31, -16), 11.6, 11.4), ((0, 29.6, -2), 12.6, 12.6), ((0, 31, 12), 11, 12), ((0, 34, 19), 7.4, 9), ((0, 36, 22), 0, 0)], 15, uv=(4, 3)))
    # Its spots, laid over the hide
    for x, y, z, r, s in ((10.4, 34, -9, (0, 60, 0), (7, 6, 2.6)), (-10.8, 33, 2, (0, -70, 0), (8, 6.4, 2.6)), (3, 41.4, -4, (80, 0, 0), (7, 8, 2.4)), (-9.6, 28, -16, (0, -62, 0), (5, 5, 2.4)), (9.8, 29, 9, (0, 66, 0), (5, 6, 2.6))):
        m.add(ball(dark, s, 10, 5, uv=(2, 2)), (x, y, z), r)
    m.add(ball(pink, (6, 4.4, 6), 10, 6), (0, 18.6, -11))
    for x, z in ((2.6, -9), (-2.6, -9), (2.6, -13.4), (-2.6, -13.4)):
        m.add(loft(pink, [((x, 15.8, z), 0.9, 0.9), ((x, 13.4, z), 0.6, 0.6), ((x, 13, z), 0, 0)], 5))
    # Neck, head, muzzle
    m.add(loft(hide, [((0, 35, 15), 7.4, 9), ((0, 40, 23), 5.8, 6.6), ((0, 44, 27), 5.4, 5.6)], 11, uv=(2, 1)))
    m.add(loft(hide, [((0, 48.6, 22), 0, 0), ((0, 47.6, 23.4), 5.6, 4.6), ((0, 45.6, 28), 6.8, 6.2), ((0, 42.0, 35), 5.2, 4.8), ((0, 40.4, 38.6), 4.8, 4.2)], 12))
    m.add(loft(pink, [((0, 41.0, 37), 5.4, 4.4), ((0, 39.6, 40.8), 5.6, 4.4), ((0, 38.8, 43), 3.6, 3), ((0, 38.6, 43.6), 0, 0)], 11))
    m.both(ball(Mat(0x603030), (0.9, 1.2, 0.6), 6, 4), (2.2, 40.4, 43.0))
    m.add(loft(dark, [((3.4, 47.6, 29.4), 0, 0), ((4.6, 45.4, 31), 2.6, 3.2), ((4.4, 42.6, 33.6), 0, 0)], 7))
    m.both(ball(Mat(0xffffff), (1.0, 2.0, 1.7), 8, 4), (5.6, 46.6, 30.6), (0, -14, 0))
    m.both(ball(BLACK, (0.7, 1.4, 1.1), 7, 4), (6.3, 46.6, 31.2), (0, -14, 0))
    m.both(loft(hide, [((6, 48, 25), 1.6, 1.0), ((10.6, 47.4, 24), 2.6, 1.1), ((14.2, 45.4, 23.4), 0, 0)], 7, up=(0, 1, 0.4)))
    m.both(loft(Mat(0xe8dcb8, 0xa89868, 'bands', shine=0x404030), [((3.6, 49.8, 25), 1.5, 1.5), ((7.4, 52.4, 25), 1.1, 1.1), ((8.4, 56, 26), 0, 0)], 7))
    m.add(torus(Mat(0xc83028, 0x902018, 'fur'), 7.0, 1.0, 14, 4), (0, 39.8, 22), (50, 0, 0))
    m.add(loft(GOLD, [((0, 35.4, 29.0), 1.0, 1.0), ((0, 33.4, 29.4), 2.6, 2.2), ((0, 30.6, 29.6), 3.2, 2.6), ((0, 30.4, 29.6), 0, 0)], 9))
    return m


def cow_leg():
    """From its joint at the origin 22 down"""
    hide, hoof = Mat(0xf8f4ec, 0xd8d0c4, 'fur'), Mat(0x403028, shine=0x302820)
    m = loft(hide, [((0, 4, 0), 3.6, 5.0), ((0, -3, 0), 3.4, 4.0), ((0, -10, -0.6), 2.4, 2.6), ((0, -17, 0), 2.4, 2.6), ((0, -18.4, 0.2), 2.8, 3.0)], 9, uv=(2, 2), closed=(True, False))
    m.add(loft(hoof, [((0, -18, 0.2), 2.9, 3.2), ((0, -22, 0.8), 3.4, 4.0)], 9, closed=(True, True)))
    return m


def cow_tail():
    """From its root at the origin down, a tuft at the end"""
    m = tube(Mat(0xf8f4ec, 0xd8d0c4, 'fur'), [(0, 0, 0), (0, -5, -3), (0, -12, -4), (0, -17, -3.6)], [1.4, 1.0, 0.8, 0.8], 5)
    m.add(loft(Mat(0x382820, 0x201410, 'fur'), [((0, -16.4, -3.6), 0.9, 0.9), ((0, -19.6, -3.6), 2.2, 2.0), ((0, -24.6, -3), 0, 0)], 7, uv=(2, 1)))
    return m


def skunk():
    """Skunked: 15 tall, 30 long, facing +z, its tail apart (skunk_tail)"""
    m = Mesh()
    fur, white, pink = Mat(0x282430, 0x141018, 'fur'), Mat(0xf8f8ff, 0xd0d0e0, 'fur'), Mat(0xe89098)
    m.add(loft(fur, [((0, 9, -13), 0, 0), ((0, 9, -11.6), 4.4, 4.4), ((0, 9, -4), 6.2, 6.0), ((0, 9, 4), 5.4, 5.4), ((0, 10.4, 9), 3.8, 3.8), ((0, 11, 11), 0, 0)], 12, uv=(4, 3)))
    m.both(loft(white, [((1.4, 14.2, -11), 0, 0), ((2.4, 14.8, -5), 1.4, 0.7), ((2.2, 14.2, 3), 1.3, 0.7), ((1.0, 14.6, 9), 0.9, 0.6), ((0.4, 16.8, 13), 0, 0)], 6))
    m.add(loft(fur, [((0, 12, 6.6), 0, 0), ((0, 12.6, 8.4), 4.2, 4.0), ((0, 12.8, 12), 4.6, 4.2), ((0, 11.8, 16), 2.8, 2.6), ((0, 11.0, 19), 1.4, 1.4), ((0, 10.9, 19.8), 0, 0)], 11, uv=(3, 2)))
    m.add(loft(white, [((0, 16.4, 9), 0, 0), ((0, 16.6, 12), 1.4, 0.7), ((0, 14.4, 16), 0.8, 0.6), ((0, 12.8, 18.4), 0, 0)], 6))
    m.add(ball(BLACK, (1.1, 0.9, 0.9), 7, 4), (0, 11.4, 20))
    m.both(ball(FOLK_WHITE, (1.0, 1.4, 0.8), 7, 4), (2.8, 14.2, 14.6), (0, 34, 0))
    m.both(ball(BLACK, (0.6, 0.9, 0.5), 6, 4), (3.1, 14.2, 15.2), (0, 34, 0))
    m.both(ball(fur, (1.5, 1.7, 0.8), 7, 4), (3.2, 17.2, 10.6))
    m.both(ball(pink, (0.8, 1.0, 0.6), 6, 4), (3.2, 17.1, 11.2))
    for z in (-8, 5):
        m.both(loft(fur, [((3.4, 6.4, z), 1.8, 2.2), ((3.6, 2, z + 0.4), 1.3, 1.5), ((3.6, 0.6, z + 1.2), 1.6, 2.2), ((3.6, 0, z + 1.4), 0, 0)], 7))
    return m


def skunk_tail():
    """From its root at the origin up, 24 tall, a plume with a white stripe"""
    fur, white = Mat(0x282430, 0x141018, 'fur'), Mat(0xf8f8ff, 0xd0d0e0, 'fur')
    m = loft(fur, [((0, -1, 1), 1.6, 1.6), ((0, 4, -2), 3.4, 3.2), ((0, 12, -4), 5.6, 5.0), ((0, 19, -2), 5.2, 4.6), ((0, 24, 3), 2.8, 2.6), ((0, 25.4, 6), 0, 0)], 11, uv=(4, 3), shape=lambda a, i: 1 + 0.1 * cos(5 * a + i))
    m.add(loft(white, [((0, 3, -5), 0, 0), ((0, 12, -8.2), 2.8, 1.8), ((0, 20, -5.6), 2.6, 1.8), ((0, 25.4, 0.6), 1.6, 1.4), ((0, 26.6, 5.6), 0, 0)], 8, up=(1, 0, 0), uv=(2, 3)))
    return m


def toy_hammer():
    """Squeaky Hammer: a squeaky toy hammer 36 long along +x from its grip, its head across y"""
    m = Mesh()
    yellow, red, blue = Mat(0xffd020, 0xd89810, shine=0x605030), Mat(0xf03028, 0xb81818, shine=0x705050), Mat(0x3070e0, shine=0x506090)
    x = lambda prof, mat: lathe(mat, [(r, -y) for y, r in prof][::-1], 10)
    m.add(tube(yellow, [(-5, 0, 0), (0, 0, 0), (12, 0, 0), (22, 0, 0)], [1.5, 1.5, 1.3, 1.6], 9, closed=(True, True)))
    m.add(tube(blue, [(-5.6, 0, 0), (-3, 0, 0), (2, 0, 0), (4, 0, 0)], [2.0, 1.9, 1.9, 2.0], 9, closed=(True, True)))
    # Its head: a barrel with bellows at both ends that squeak
    m.add(lathe(red, [(0, -5), (6.4, -5), (7.4, -4), (7.8, 0), (7.4, 4), (6.4, 5), (0, 5)], 16), (28, 0, 0))
    for s in (1, -1):
        prof = [(6.0, 5), (6.6, 5.8), (5.4, 6.6), (6.6, 7.6), (5.4, 8.6), (6.8, 9.6), (7.6, 10.6), (7.6, 12.4), (6.6, 13.6), (0, 14)]
        m.add(lathe(yellow, prof, 16), (28, 0, 0), (0, 0, 0) if s > 0 else (180, 0, 0))
    m.add(torus(Mat(0xffffff), 7.8, 0.6, 16, 4), (28, 0, 0))
    star = [((4.2 if k % 2 == 0 else 1.9) * -sin(pi * k / 5), (4.2 if k % 2 == 0 else 1.9) * cos(pi * k / 5)) for k in range(10)]
    for a in (0, 180):
        m.add(plate(Mat(0xffffff), star, 0.8), (28, 0, 7.5 if a == 0 else -7.5), (0, a, 0))
    return m


def rubber_hilt():
    """Rubber Sword: a hilt along +x, its guard at 4; the blade: rubber_blade, rubber_tip"""
    green, dark = Mat(0x40c860, shine=0x80a088), Mat(0x1c7838, shine=0x406048)
    grip = [((-4.4, 0, 0), 1.25, 1.25)]
    for x in (-3.4, -1.6, 0.2, 2.0):
        grip += [((x - 0.35, 0, 0), 1.15, 1.15), ((x + 0.1, 0, 0), 1.6, 1.6), ((x + 0.8, 0, 0), 1.65, 1.65), ((x + 1.25, 0, 0), 1.15, 1.15)]
    m = loft(dark, grip + [((4, 0, 0), 1.3, 1.3)], 11)
    m.add(ball(green, (1.7, 2.0, 2.0), 12, 7), (-5.2, 0, 0))
    m.add(ball(Mat(0xffd040, shine=0x908858), (0.5, 0.9, 0.9), 8, 5), (-6.9, 0, 0))
    m.add(loft(green, [((4.9, -7.0, 0), 0, 0), ((4.6, -6.4, 0), 1.0, 1.1), ((4.1, -4.8, 0), 1.25, 1.3), ((3.9, -2, 0), 1.45, 1.6), ((3.9, 0, 0), 1.8, 2.2), ((3.9, 2, 0), 1.45, 1.6), ((4.1, 4.8, 0), 1.25, 1.3), ((4.6, 6.4, 0), 1.0, 1.1), ((4.9, 7.0, 0), 0, 0)], 11))
    for z in (2.0, -2.0):
        m.add(dome(Mat(0xffd040, shine=0x908858), 1.1, 1.1, 0.5 if z > 0 else -0.5, 10) if z > 0 else dome(Mat(0xffd040, shine=0x908858), 1.1, 1.1, 0.5, 10).bend(lambda x, y, z: (-x, y, -z)), (3.9, 0, z))
    return m


def rubber_blade():
    """5 of its blade from the origin along +x, soft edges, a groove down its middle"""
    c = Mat(0xf878c0, shine=0xa08898)
    form = lambda a, i: 1 - 0.30 * abs(cos(a)) ** 6 + 0.04 * cos(4 * a)
    return loft(c, [((-0.6, 0, 0), 2.1, 0.9), ((0, 0, 0), 2.35, 1.3), ((5, 0, 0), 2.35, 1.3), ((5.6, 0, 0), 2.1, 0.9)], 14, up=(0, 0, 1), closed=(True, True), shape=form)


def rubber_tip():
    """...and its end, 7 long"""
    c = Mat(0xf878c0, shine=0xa08898)
    form = lambda a, i: 1 - 0.30 * abs(cos(a)) ** 6 * (i < 4) + 0.04 * cos(4 * a)
    return loft(c, [((-0.6, 0, 0), 2.1, 0.9), ((0, 0, 0), 2.35, 1.3), ((2.6, 0, 0), 2.3, 1.25), ((4.4, 0, 0), 1.95, 1.05), ((5.8, 0, 0), 1.35, 0.85), ((6.8, 0, 0), 0.65, 0.5), ((7.2, 0, 0), 0, 0)], 14, up=(0, 0, 1), closed=(True, False), shape=form)


def prop_broom():
    """Prop Sword: a broom, its stick along +x, 46 long: straw bound twice, ends sticking out"""
    m = tube(Mat(0xc08848, 0x74481c, 'wood'), [(-10, 0, 0), (-9.6, 0, 0), (-3, 0.15, 0.1), (10, -0.1, 0), (27, 0, 0)], [0.6, 1.0, 1.05, 0.95, 1.05], 10, uv=(1, 3), closed=(True, True))
    m.add(torus(Mat(0xc83828, 0x701810, 'stripe'), 1.5, 0.2, 10, 4), (-8.4, 1.3, 0), (90, 0, 0))
    straw = Mat(0xf0cc68, 0x946820, 'hair')
    m.add(loft(straw, [((24.4, 0, 0), 1.3, 1.3), ((25.4, 0, 0), 2.1, 1.9), ((28, 0, 0), 3.4, 2.5), ((30.6, 0, 0), 4.2, 2.6), ((36, 0, 0), 6.6, 3.0), ((41, 0, 0), 7.6, 2.9), ((44, 0, 0), 7.8, 2.4)], 16, up=(0, 0, 1), uv=(6, 1), closed=(True, True), shape=lambda a, i: 1 + 0.02 * i * cos(8 * a + i)))
    for k in range(15):
        a = -1 + 2 * k / 14
        y, z, l = a * 7.2, 1.7 * (-1) ** k * (1 - abs(a) * 0.5), 2.2 + 2.6 * noise(k, 1, 3)
        m.add(loft(straw, [((42.4, y * 0.96, z), 0.75, 0.55), ((44 + l, y * 1.05, z * 1.1), 0, 0)], 4, up=(0, 0, 1), uv=(1, 0.3)))
    bind = Mat(0xd84030, 0x801c14, 'cloth')
    for x, w, h in ((27.6, 3.5, 2.7), (31.0, 4.6, 2.9)):
        m.add(loft(bind, [((x, 0, 0), w, h), ((x + 0.25, 0, 0), w + 0.35, h + 0.3), ((x + 1.0, 0, 0), w + 0.5, h + 0.35), ((x + 1.3, 0, 0), w + 0.25, h + 0.1)], 14, up=(0, 0, 1), closed=(True, True), uv=(4, 0.3)))
    return m


def prop_ladder():
    """A ladder: 84 long along +x, rungs let into its sides, iron shoes"""
    w, r = Mat(0xd09850, 0x7c4c1c, 'wood'), Mat(0xb87c3c, 0x64380f, 'wood')
    m = Mesh()
    for y in (-5.5, 5.5):
        m.add(box(w, 1.7, 88, 2.6, 0.35, uv=0.07).bend(lambda x, y, z: (y, -x, z)), (34, y, 0))
    for k in range(9):
        x = -6 + k * 10
        m.add(tube(r, [(x, -6.7, 0), (x, -5, 0), (x, 0, 0), (x, 5, 0), (x, 6.7, 0)], [0.55, 0.75, 0.9, 0.75, 0.55], 7, uv=(1, 1), closed=(True, True)))
    for x in (-8, 76):
        for y in (-5.5, 5.5):
            m.add(box(IRON, 2.8, 2.2, 3.1, 0.35), (x, y, 0))
    return m


def prop_torch():
    """A torch along +x, 24 long, burning: cloth wound around its head in iron hoops, a flame of tongues"""
    m = tube(Mat(0xa87038, 0x583410, 'wood'), [(-6.4, 0, 0), (-6, 0, 0), (0, 0.15, 0), (6, 0, 0), (15, 0, 0)], [0.8, 1.15, 1.25, 1.45, 1.9], 10, uv=(1, 2), closed=(True, True))
    m.add(tube(Mat(0x5c3418, 0x2c180a, 'leather'), [(-4.6, 0, 0), (-4.4, 0, 0), (0.4, 0.1, 0), (0.6, 0.1, 0)], [1.3, 1.5, 1.6, 1.4], 10, uv=(2, 1)))
    m.add(loft(Mat(0xe0d0a8, 0x7c6838, 'cloth'), [((12.6, 0, 0), 1.9, 1.9), ((13.6, 0, 0), 2.7, 2.7), ((16.0, 0, 0), 3.1, 3.1), ((18.6, 0, 0), 3.4, 3.4), ((20.6, 0, 0), 2.8, 2.8), ((21.6, 0, 0), 1.6, 1.6)], 11, uv=(3, 2), closed=(True, True), shape=lambda a, i: 1 + 0.05 * sin(2 * a + 2 * i)))
    for x, r in ((14.6, 2.85), (17.6, 3.3)):
        m.add(torus(IRON, r, 0.42, 14, 5), (x, 0, 0), (0, 0, 90))
    fire = Mat(0xff8818, 0xe83400, 'ramp', glow=True, two=True)
    m.add(fire_shell(fire, 4.4, 15, 6, 12, 0.3, True), (18.4, 0, 0), (0, 0, -90))
    m.add(fire_shell(Mat(0xffe050, 0xffa018, 'ramp', glow=True, two=True), 3.2, 11, 5, 10, 1.2, True), (19.4, 0, 0), (0, 0, -90))
    m.add(loft(Mat(0xfffbd8, glow=True), [((19, 0, 0), 0, 0), ((20.6, 0, 0), 1.9, 1.9), ((23, 0.2, 0), 1.5, 1.5), ((27, 0, 0), 0, 0)], 7))
    for x, y, z, r in ((33, 2.4, 1.2, 0.4), (30, -2.8, -1.6, 0.5), (35.4, -0.6, 0.6, 0.3)):
        m.add(ball(Mat(0xffc840, glow=True), r, 5, 3), (x, y, z))
    return m


def prop_meat():
    """A leg of meat, its bone in the hand, 30 long along +x: browned skin, fat around the cut, the bone in it"""
    bone, skin = Mat(0xfcf4e0, shine=0x030b1f), Mat(0xb05424, shine=0x705030)
    m = tube(bone, [(-6, 0, 0), (-4, 0, 0), (1, 0, 0), (9, 0, 0)], [1.5, 1.05, 1.0, 1.4], 10, closed=(False, True))
    for y in (-1.15, 1.15):
        m.add(ball(bone, (1.7, 1.5, 1.6), 9, 6), (-6.6, y, 0))
    lump = lambda a, i: 1 + 0.04 * sin(3 * a + i * 1.3) + 0.03 * sin(5 * a - i)
    m.add(loft(skin, [((6.6, 0, 0), 1.3, 1.3), ((7.0, 0, 0), 2.2, 2.1), ((9.0, 0, 0), 3.0, 2.7), ((12, 0.1, 0), 4.8, 4.2), ((16, 0.5, 0), 6.9, 6.0), ((21, 0.8, 0), 7.7, 6.7), ((25.4, 0.7, 0), 7.0, 6.1), ((28, 0.4, 0), 5.6, 5.0)], 16, up=(0, 0, 1), shape=lump))
    m.add(loft(Mat(0xf8dcb0), [((28, 0.4, 0), 5.6, 5.0), ((28.7, 0.4, 0), 5.0, 4.4), ((28.8, 0.4, 0), 4.4, 3.8)], 16, up=(0, 0, 1), shape=lump))
    m.add(loft(Mat(0xf08878, 0xb04038, 'veins'), [((28.8, 0.4, 0), 4.4, 3.8), ((29.1, 0.4, 0), 2.4, 2.1), ((29.2, 0.4, 0), 0, 0)], 16, up=(0, 0, 1), uv=(2, 1), shape=lump))
    m.add(tube(bone, [(28.6, 0.5, 0), (29.9, 0.5, 0), (30.1, 0.5, 0)], [1.5, 1.35, 1.0], 10))
    m.add(tube(Mat(0xa03c28), [(30.0, 0.5, 0), (30.12, 0.5, 0)], [1.0, 0.0], 8))
    # Slashes the fire opened
    for x, t in ((13.6, 0.3), (17.4, 0.1), (21.2, -0.1)):
        q = [(x + 0.8 * abs(b), 0.5 + 6.9 * sin(b), 6.35 * cos(b)) for b in (t - 0.55, t - 0.2, t + 0.2, t + 0.55)]
        m.add(tube(Mat(0x5c200c), q, [0.05, 0.5, 0.5, 0.05], 4))
    return m


def frying_pan():
    """Frying Pan: a black iron pan, its handle along +x, 40 long, its bottom toward +z"""
    iron, dark = Mat(0x6c6c7a, 0x32323c, 'worn', two=True, shine=0x686c78), Mat(0x24242a, shine=0x484a54)
    m = Mesh()
    m.add(loft(Mat(0xa06838, 0x542c10, 'wood'), [((-6.4, 0, 0), 0.7, 0.7), ((-6, 0, 0), 1.25, 1.15), ((-3.6, 0, 0), 1.6, 1.4), ((0, 0, 0), 1.35, 1.2), ((4.4, 0, 0), 1.6, 1.4), ((7, 0, 0), 1.35, 1.15)], 10, uv=(1, 2), closed=(True, True)))
    m.add(loft(CHROME, [((6.8, 0, 0), 1.5, 1.3), ((8.4, 0, 0), 1.6, 1.4)], 10, closed=(True, True)))
    m.add(loft(iron, [((8, 0, 0), 1.0, 0.6), ((12, 0, 0.2), 1.2, 0.65), ((15.6, 0, 0.3), 2.4, 0.8)], 8, closed=(True, True)))
    for y in (-0.9, 0.9):
        m.add(ball(CHROME, 0.4, 6, 4), (15.6, y, -0.5))
    m.add(torus(CHROME, 1.0, 0.28, 10, 5), (-7.2, 0, 0), (90, 0, 0))
    m.add(lathe(iron, [(0, 3.4), (8.4, 3.4), (9.6, 2.6), (11.0, -1.2), (11.5, -1.8), (11.1, -2.1), (10.4, -1.0), (9.2, 1.9), (8.2, 2.5)], 24, uv=(4, 3)), (26, 0, 0), (90, 0, 0))
    m.add(lathe(dark, [(0, 2.5), (8.2, 2.5)], 24), (26, 0, 0), (90, 0, 0))
    # Breakfast, still in it: an egg with a browned edge, two rashers
    lace = lambda a, i: 1 + 0.10 * sin(3 * a + 0.5) + 0.05 * sin(7 * a)
    m.add(lathe(Mat(0xd8a868), [(4.5, 2.4), (4.2, 2.1)], 16, lace).flip().add(lathe(Mat(0xfffef6, shine=0x000109), [(4.3, 2.2), (3.4, 1.8), (0, 1.6)], 16, lace).flip()), (24.4, 2.0, 0), (90, 0, 0))
    m.add(dome(Mat(0xffb010, shine=0x806040), 1.9, 1.9, 1.2, 12).bend(lambda x, y, z: (-x, y, -z)), (24.2, 2.2, 1.7))
    for y in (-3.4, -5.6):
        m.add(sheet(Mat(0xe06850, 0x8c2418, 'bands', two=True), lambda u, v, y=y: (21 + 9.6 * u, y + 1.7 * (0.5 - v), 1.9 + 0.35 * sin(u * 16)), 10, 1, uv=(2, 1)))
    return m


def plunger():
    """Plunger: its stick along +x, its rubber cup at 21 to 29"""
    m = tube(Mat(0xe0b070, 0xa87840, 'wood'), [(-6, 0, 0), (6, 0, 0), (21, 0, 0)], 1.1, 8, uv=(1, 3), closed=(True, True))
    red = Mat(0xd02820, 0x901410, shine=0x704848, two=True)
    m.add(lathe(red, [(7.6, -29), (7.9, -27.6), (6.8, -25.4), (5.0, -23.6), (2.6, -22.6), (2.2, -20), (1.2, -19.6)], 14), (0, 0, 0), (0, 0, 90))
    m.add(torus(red, 7.6, 0.7, 14, 5), (28.6, 0, 0), (0, 0, 90))
    return m


def leaf_blower():
    """Leaf Blower: a motor on the back (the origin: the waist, facing +z), a hose around the side, a pipe ahead"""
    m = Mesh()
    orange, dark, steel = Mat(0xf08020, 0xb85810, shine=0x604830), Mat(0x303038, shine=0x505058), Mat(0xb8bcc8, shine=0x808088)
    m.add(box(orange, 15, 15, 7, 1.6), (0, 3, -10.4))
    m.add(lathe(dark, [(5.4, 0), (5.4, 1), (4.4, 1.8), (0, 1.8)], 14), (0, 4, -13.8), (-90, 0, 0))
    for k in range(5):
        a = tau * k / 5
        m.add(box(steel, 0.9, 3.6, 0.6), (2.2 * sin(a), 4 + 2.2 * cos(a), -15.8), (0, 0, -math.degrees(a)))
    m.add(loft(dark, [((-4, 10, -10), 2, 2), ((-4, 13, -10), 2, 2), ((-4, 13.6, -10), 1.2, 1.2)], 8, closed=(True, True)))
    m.both(tube(dark, [(5, 9.6, -7), (6, 11, -2), (5.4, 6, 3.4), (5, -2, -1), (5, -4, -7)], 0.9, 5))
    hose = [(6, -2, -11), (12, -4, -7), (13.6, -4.6, 0), (12, -4, 6)]
    m.add(tube(dark, hose, 2.6, 9, closed=(True, True)))
    for t in range(6):
        i, u = int(t * 0.5), t * 0.5 - int(t * 0.5)
        p = [mix(hose[i][c], hose[i + 1][c], u) for c in range(3)]
        d = [hose[i + 1][c] - hose[i][c] for c in range(3)]
        m.add(ball(Mat(0x484850), 3.0, 8, 5), tuple(p))
    m.add(loft(orange, [((12, -4, 5), 2.8, 2.8), ((11.4, -3.4, 12), 3.0, 3.0), ((10.4, -2.6, 22), 2.8, 2.8), ((9.8, -2.2, 28), 4.4, 1.8)], 11))
    m.add(loft(dark, [((9.8, -2.2, 27.6), 4.7, 2.0), ((9.6, -2.1, 29), 4.9, 2.1)], 11))
    return m


def dead_leaf():
    """A leaf blown about, 9 long, its middle at the origin, curled up at its edges; the color given: all of it"""
    c = Mat(None, tex='veins', two=True)
    m = Mesh()
    side = [(0, -4.0), (1.5, -3.2), (3.2, -3.0), (2.5, -1.6), (4.3, 0.2), (3.0, 0.8), (3.3, 2.2), (1.7, 2.4), (0.9, 4.0), (0, 5.2)]
    lift = lambda x, y: 0.13 * x * x - 0.05 * y * y + 0.12 * abs(x)
    v = lambda x, y: ((x, y, lift(x, y)), (0.25 + x * 0.075, y * 0.1))
    for s in (1, -1):
        for a, b in zip(side, side[1:]):
            # Out from the middle vein
            q = [v(0, a[1] * 0.9 - 0.2), v(s * a[0], a[1]), v(s * b[0], b[1]), v(0, b[1] * 0.9 - 0.2)]
            if a[0] == 0:
                m.tri(c, *(q[1:] if s > 0 else q[1:][::-1]))
            elif b[0] == 0:
                m.tri(c, *(q[:3] if s > 0 else q[:3][::-1]))
            else:
                m.quad(c, *(q if s > 0 else q[::-1]))
    m.add(tube(Mat(0x7c4c1c), [(0, 3.6, lift(0, 3.6)), (0, 0, 0.05), (0, -4, lift(0, 4)), (0.4, -5.6, -0.4), (1.1, -6.8, 0.2)], [0.05, 0.16, 0.22, 0.22, 0.3], 4, closed=(False, True)))
    return m


def haunted_bow():
    """Haunted Backpack: a bow drawn by nobody, aiming along +z, 34 tall, an arrow on it"""
    m = Mesh()
    wood = Mat(0x9c6030, 0x5c3414, 'wood')
    m.add(loft(wood, [((0, -17, -4), 0, 0), ((0, -15, -2), 0.9, 1.0), ((0, -9, 2.4), 1.3, 1.6), ((0, -3, 4), 1.5, 1.8), ((0, 3, 4), 1.5, 1.8), ((0, 9, 2.4), 1.3, 1.6), ((0, 15, -2), 0.9, 1.0), ((0, 17, -4), 0, 0)], 8, up=(0, 0, 1), uv=(1, 4)))
    for y in (-14.4, 14.4):
        m.add(torus(GOLD, 1.3, 0.5, 8, 4), (0, y, -1.4))
    m.add(tube(Mat(0x283c90, 0x182458, 'cloth'), [(0, -3, 4), (0, 3, 4)], 1.9, 8, closed=(True, True)))
    m.add(tube(Mat(0xf8f8e8), [(0, -16, -3), (0, 0, -9), (0, 16, -3)], 0.25, 4))
    m.add(tube(Mat(0xd8b078), [(0, 0, -9), (0, 0, 13)], 0.45, 5))
    m.add(loft(STEEL, [((0, 0, 12), 1.4, 0.6), ((0, 0, 16.4), 0, 0)], 6, closed=(True, False)))
    for a in (90, 210, 330):
        m.add(plate(Mat(0xe03030, two=True), [(0, 0), (0, 2), (3.6, 1.6), (4.6, 0)], 0.2), (0, 0, -9), (0, -90, a))
    return m


def haunted_hook():
    """...and a hookshot, pointing along +z, 22 long"""
    m = Mesh()
    blue, gold = Mat(0x3860b8, 0x203c80, shine=0x506890), GOLD
    m.add(loft(blue, [((0, 0, -9), 2.6, 2.6), ((0, 0, -8), 3.4, 3.4), ((0, 0, 4), 3.4, 3.4), ((0, 0, 6), 2.8, 2.8)], 11, closed=(True, True)))
    for z in (-7, 4):
        m.add(torus(gold, 3.5, 0.7, 11, 4), (0, 0, z), (90, 0, 0))
    m.add(box(Mat(0x8c5428, 0x5c3414, 'wood'), 2.4, 7, 3, 0.6), (0, -6, -4), (12, 0, 0))
    m.add(tube(STEEL, [(0, 0, 5), (0, 0, 9)], 1.4, 8))
    m.add(loft(STEEL, [((0, 0, 8.4), 2.6, 2.6), ((0, 0, 10), 2.2, 2.2), ((0, 0, 14), 0, 0)], 8, closed=(True, False)))
    for k in range(3):
        m.add(loft(STEEL, [((0, 1.6, 10.4), 0.7, 0.7), ((0, 3.8, 9.4), 0.7, 0.7), ((0, 4.6, 7), 0, 0)], 5, up=(1, 0, 0)), (0, 0, 0), (0, 0, 120 * k))
    return m


def cat_paw():
    """Cat Toy: a giant cat's paw, 62 wide, its sole at y 0, its toes toward +z; its leg goes on at (0, 16, -30)"""
    fur, dark, pink = Mat(0xf09840, 0xc06820, 'fur'), Mat(0xb85c20, 0x8c4014, 'fur'), Mat(0xf890a0, 0xd06878, shine=0x504048)
    white = Mat(0xfff8ec, 0xe0d0bc, 'fur')
    m = loft(fur, [((0, 17, -40), 17, 15), ((0, 17, -30), 20, 17), ((0, 17, -14), 25, 18), ((0, 17, 2), 29, 18), ((0, 15, 14), 27, 14), ((0, 13, 22), 18, 8)], 16, uv=(4, 2), closed=(True, True))
    for x, z, r in ((-22, 12, 0.92), (-8, 21, 1.05), (8, 21, 1.05), (22, 12, 0.92)):
        m.add(ball(white, (10.4 * r, 10.6 * r, 13 * r), 12, 8, uv=(2, 1)), (x, 11.5, z))
        m.add(ball(pink, (5.6 * r, 3.6, 6.2 * r), 9, 5), (x, 3.0, z + 3.4))
        m.add(loft(Mat(0xf8f0e0, 0xc8b898, shine=0x606058), [((0, 0, 0), 2.6, 2.6), ((0, 0.6, 5), 1.7, 2.0), ((0, -1.6, 9.6), 0, 0)], 7), (x, 11, z + 10 * r))
    m.add(blob(pink, [(-8, 2.8, -4, 6.6), (0, 2.8, 0, 7.4), (8, 2.8, -4, 6.6)], 14, 8))
    # Stripes over the back of it
    for z, w in ((-24, 21.4), (-10, 26.6)):
        arc = [(w * sin(a), 17 + 18.4 * cos(a), z + 3 * cos(a)) for a in [(-1.35 + 2.7 * k / 10) for k in range(11)]]
        m.add(tube(dark, arc, [0.6, 1.6, 2.4, 2.8, 3.0, 3.0, 3.0, 2.8, 2.4, 1.6, 0.6], 6, uv=(1, 2)))
    return m


def cat_leg():
    """...100 of its leg, from the origin along +z, stripes around it"""
    fur, dark = Mat(0xf8a448, 0xb05c18, 'fur'), Mat(0xb05820, 0x74340c, 'fur')
    m = Mesh()
    z = -3
    for k in range(5):
        for mat, d, r in ((fur, 13, 0), (dark, 7.8, 0.5)):
            # Lying over what comes after it, ragged there
            m.add(loft(mat, [((0, 0, z), 16.6 + r, 15.6 + r), ((0, 0, z + d * 0.5), 17.2 + r, 16.2 + r), ((0, 0, z + d + 1.6), 16.9 + r, 15.9 + r)], 16, uv=(5, d / 18), shape=lambda a, i: 1 + 0.02 * sin(8 * a) * (i == 2)))
            z += d
    return m


def fish_hook():
    """Catch of the Day: a giant fishhook, 46 tall to its eye, its bend at the origin, its point toward +x"""
    m = tube(STEEL, [(0, 43, 0), (0, 30, 0), (0, 14, 0), (1.4, 5, 0), (6, 0.4, 0), (11.6, 1.6, 0), (14.6, 7, 0), (14.6, 15, 0)], [1.5, 1.5, 1.6, 1.8, 2.0, 1.8, 1.5, 0.9], 9)
    m.add(loft(STEEL, [((14.6, 14, 0), 1.0, 1.0), ((14.8, 21, 0), 0, 0)], 7))
    m.add(loft(STEEL, [((14.2, 15.6, 0), 1.2, 0.9), ((11.0, 10.6, 0), 0, 0)], 6))
    m.add(torus(STEEL, 2.6, 0.9, 11, 6), (0, 45.6, 0), (90, 0, 0))
    m.add(tube(Mat(0xe03030, 0xa01818), [(0, 38, 0), (0, 42.6, 0)], 2.0, 9, closed=(True, True)))
    for a in range(0, 360, 60):
        m.add(loft(Mat(0xf8f8ff, 0xb0b8d8, 'feather', two=True), [((0, 0, 0), 0.6, 0.4), ((3.4, -4, 0), 1.8, 0.4), ((5.4, -10, 0), 0, 0)], 5), (0, 39, 0), (0, a, 0))
    return m


def bait_rupee():
    """...and its bait: a rupee 20 tall, its middle at the origin; the color given"""
    c, face = Mat(None, shine=0xc0c0c0, env='metal'), Mat(None, shine=0xf0f0f0)
    m = Mesh()
    out = [(0, 10), (5, 5), (5, -5), (0, -10), (-5, -5), (-5, 5)]
    at = lambda a, k, z: (a[0] * k, a[1] * (k + 0.07 if k < 1 else 1), z)
    v = lambda p: (p, (0, 0))
    for s in (1, -1):
        for a, b in zip(out, out[1:] + out[:1]):
            # A girdle, a slanted face, a thin edge around the flat one
            for (k0, z0), (k1, z1), mat in (((1, 0), (0.96, 0.7), c), ((0.96, 0.7), (0.58, 2.7), c), ((0.58, 2.7), (0.52, 2.9), face)):
                q = [v(at(a, k0, s * z0)), v(at(a, k1, s * z1)), v(at(b, k1, s * z1)), v(at(b, k0, s * z0))]
                m.next().quad(mat, *(q if s > 0 else q[::-1]))
        m.next()
        f = [v(at(a, 0.52, s * 2.9)) for a in out]
        for k in range(1, 5):
            m.tri(face, *((f[0], f[k + 1], f[k]) if s > 0 else (f[0], f[k], f[k + 1])))
    return m


def weigh_dial():
    """...and a spring scale on the line: a dial 34 wide facing +z, its middle at the origin"""
    t = Mesh()
    t.add(lathe(BRASS, [(0, -2.6), (14.4, -2.6), (16.4, -1.6), (17, 0.4), (16.4, 2.6), (15.4, 3.1), (14.6, 2.2)], 24), (0, 0, 0), (90, 0, 0))
    t.add(lathe(Mat(0xfffcee), [(14.8, 0), (0, 0)], 24), (0, 0, 2.3), (90, 0, 0))
    # The part where it is too much, red
    red = Mat(0xe03828)
    rim = lambda r, k: (r * sin(math.radians(95 + 55 * k / 5)), r * cos(math.radians(95 + 55 * k / 5)))
    for k in range(5):
        t.add(flat(red, [rim(13.6, k + 1), rim(13.6, k), rim(11.2, k), rim(11.2, k + 1)][::-1]), (0, 0, 2.5))
    ink = Mat(0x20242c)
    for k in range(21):
        a = math.radians(-150 + 300 * k / 20)
        long = k % 5 == 0
        l = 3.6 if long else 2.0
        t.add(flat(ink, bar_(1.0 if long else 0.5, l)), ((13.4 - l / 2) * sin(a), (13.4 - l / 2) * cos(a), 2.7), (0, 0, -math.degrees(a)))
    # A fish under its middle: what it is for
    t.add(flat(Mat(0x4078b0), [(-3.4, -7), (-1.6, -8.6), (1.0, -8.6), (2.8, -7.4), (4.4, -8.8), (4.0, -7), (4.4, -5.2), (2.8, -6.6), (1.0, -5.4), (-1.6, -5.4)]), (0, 0, 2.6))
    t.add(lathe(BRASS, [(2.2, 0), (1.9, 1.4), (0, 2.1)], 12), (0, 0, 2.3), (90, 0, 0))
    for s in (1, -1):
        t.add(tube(BRASS, [(0, s * 15.6, 0), (0, s * 18, 0), (0, s * 18.6, 0), (0, s * 21, 0)], [2.8, 2.6, 1.8, 1.7], 10, closed=(False, True)))
        t.add(torus(STEEL, 1.9, 0.5, 10, 4), (0, s * 22.4, 0), (90, 0, 0))
    return t


def magnify_glass():
    """Magnifying Glass: its ring 104 wide around the origin, its axis along y, its handle along +z to 150"""
    m = torus(BRASS, 54, 4.4, 30, 7)
    m.add(torus(Mat(0x805818, shine=0x605030), 50.6, 1.8, 30, 4))
    m.add(loft(BRASS, [((0, 0, 56), 3.4, 3.4), ((0, 0, 66), 3.8, 3.8), ((0, 0, 72), 6.4, 6.4), ((0, 0, 76), 6.8, 6.8), ((0, 0, 79), 5.4, 5.4)], 11, closed=(True, True)))
    m.add(loft(Mat(0x6c2c18, 0x3c140c, 'wood'), [((0, 0, 78), 5.0, 5.0), ((0, 0, 90), 6.0, 6.0), ((0, 0, 112), 7.6, 7.6), ((0, 0, 134), 7.2, 7.2), ((0, 0, 144), 5.8, 5.8)], 12, uv=(3, 3), closed=(True, True)))
    m.add(ball(BRASS, (6.6, 6.6, 5), 12, 7), (0, 0, 146))
    for z in (84, 140):
        m.add(torus(BRASS, 6.2, 1.1, 12, 5), (0, 0, z), (90, 0, 0))
    return m


def giant_fork():
    """Dinner Table: a giant silver fork, its four tines' tips at y 0, its handle up to y 200"""
    s = Mat(0xd0d4e0, 0x9098a8, shine=0x9898a0)
    m = Mesh()
    for x in (-18, -6, 6, 18):
        m.add(loft(s, [((x, 0, 0), 0, 0), ((x, 7, 0.4), 1.6, 1.3), ((x * 1.02, 26, 2.6), 2.5, 1.9), ((x * 1.0, 46, 5.4), 3.0, 2.2), ((x * 0.92, 54, 6.0), 3.4, 2.4)], 8, up=(0, 0, 1)))
    m.add(loft(s, [((0, 48, 5.4), 20, 1.4), ((0, 52, 5.9), 21.6, 2.6), ((0, 62, 6.0), 21, 2.9), ((0, 74, 4.6), 14, 3.0), ((0, 86, 2.2), 6.4, 3.0), ((0, 100, 0.6), 4.0, 2.8), ((0, 130, 0), 4.6, 2.6), ((0, 168, 0), 7.4, 2.8), ((0, 190, 0), 8.6, 2.6), ((0, 199, 0), 5.0, 2.0)], 14, up=(0, 0, 1), closed=(True, True)))
    for z in (2.7, -2.7):
        m.add(torus(Mat(0xa8acbc, shine=0x808088), 4.6, 0.7, 12, 4), (0, 183, z), (90, 0, 0))
        m.add(loft(s, [((0, 146, z), 1.0, 0.7), ((0, 160, z * 1.05), 2.2, 0.9), ((0, 174, z * 1.05), 1.0, 0.7)], 6, up=(0, 0, 1), closed=(True, True)))
    return m


def giant_knife():
    """...and a giant knife, its edge at y 0 from z -70 to 76, its handle beyond, a little up"""
    s, edge = Mat(0x98a0b4, shine=0x605c4b, env='metal'), Mat(0xe0e8f4, shine=0x1f170b)
    m = Mesh()
    # The blade's sides, seen from its side: (z, y): a slanted edge below, a hollow along its back
    back = [(-70, 21), (-40, 25), (0, 28.4), (30, 30), (54, 29), (68, 25.4), (77, 16)]
    line = [(-70, 7), (-40, 7), (0, 7), (30, 7), (54, 7.4), (68, 9.6), (77, 16)]
    low = [(-70, 0), (-40, 0), (0, 0), (30, 0), (54, 0.4), (70, 4.4), (77.6, 15.6)]
    for x in (1, -1):
        for a, b, mat, xa, xb in ((back, line, s, 1.1, 1.9), (line, low, edge, 1.9, 0.0)):
            m.next()
            for k in range(6):
                xs = lambda i, w: x * w * (1 if i < 6 else 0.05)
                q = [((xs(k, xa), a[k][1], a[k][0]), (0, 0)), ((xs(k, xb), b[k][1], b[k][0]), (0, 0)), ((xs(k + 1, xb), b[k + 1][1], b[k + 1][0]), (0, 0)), ((xs(k + 1, xa), a[k + 1][1], a[k + 1][0]), (0, 0))]
                m.quad(mat, *(q if x < 0 else q[::-1]))
    m.next()
    for k in range(6):
        w0, w1 = 1.1, 1.1 if k < 5 else 0.05
        q = [((w0, back[k][1], back[k][0]), (0, 0)), ((w1, back[k + 1][1], back[k + 1][0]), (0, 0)), ((-w1, back[k + 1][1], back[k + 1][0]), (0, 0)), ((-w0, back[k][1], back[k][0]), (0, 0))]
        m.quad(s, *q[::-1])
    m.add(loft(STEEL, [((0, 10.4, -67), 2.4, 10.4), ((0, 10.8, -70), 3.6, 10.0), ((0, 12, -75), 3.8, 8.0), ((0, 15, -84), 3.8, 5.8)], 14, up=(0, 1, 0), closed=(True, True)))
    grip = lambda a, i: 1 - 0.06 * cos(2 * a) + 0.05 * (i in (2, 4)) * max(0, -cos(a))
    m.add(loft(Mat(0xf4e4c0, 0xa8865c, 'wood'), [((0, 13.6, -81), 4.0, 5.8), ((0, 15, -88), 5.0, 6.8), ((0, 20, -110), 5.8, 7.8), ((0, 24.4, -132), 5.9, 7.6), ((0, 28.6, -154), 6.3, 8.8), ((0, 32, -170), 6.4, 9.2), ((0, 33.2, -177), 5.4, 7.4), ((0, 33.6, -179), 3.0, 4.4)], 16, up=(0, 1, 0), uv=(2, 4), closed=(True, True), shape=grip))
    for z, y in ((-104, 18.6), (-130, 24), (-156, 29)):
        m.add(tube(BRASS, [(-6.9, y, z), (-6.5, y, z), (6.5, y, z), (6.9, y, z)], [1.5, 2.1, 2.1, 1.5], 11, closed=(True, True)))
    return m


def axe_gate():
    """Swinging Axes: a gate 124 wide of two posts, a beam at y 272 along x that an axe hangs from"""
    w, i = Mat(0x8c5c34, 0x54341c, 'wood'), IRON
    m = Mesh()
    for s in (1, -1):
        m.add(box(w, 15, 312, 15, 2, uv=0.05), (62 * s, 126, 0))
        m.add(box(w, 11, 92, 11, 1.6, uv=0.05), (62 * s, 34, 27), (-30, 0, 0))
        m.add(box(w, 11, 92, 11, 1.6, uv=0.05), (62 * s, 34, -27), (30, 0, 0))
        for y in (74, 150, 240):
            m.add(box(i, 17.6, 7, 17.6, 1), (62 * s, y, 0))
        m.add(box(w, 11, 62, 9, 1.6, uv=0.05), (42 * s, 250, 0), (0, 0, 45 * s))
        m.add(lathe(i, [(9.6, 0), (9.6, 4), (6, 7), (3.4, 16), (0, 21)], 10), (62 * s, 281, 0))
    m.add(box(w, 152, 16, 17, 2, uv=0.05), (0, 280, 0))
    m.add(tube(i, [(-16, 272, 0), (16, 272, 0)], 5.6, 11, closed=(True, True)))
    for s in (1, -1):
        m.add(box(i, 5, 20, 21, 1), (13 * s, 276, 0))
    return m


def pendulum_axe():
    """...and the axe: its pivot at the origin, its double blade's middle at y -238, thin along x, 84 wide along z"""
    steel, i = Mat(0xc8ccd8, 0x8890a4, 'worn', shine=0x8c8c98), IRON
    m = tube(Mat(0x6c4424, 0x40240f, 'wood'), [(0, -4, 0), (0, -120, 0), (0, -252, 0)], [4.4, 4.6, 5.0], 10, uv=(2, 10), closed=(True, True))
    m.add(tube(i, [(-7, 0, 0), (7, 0, 0)], 8.4, 12, closed=(True, True)))
    for y in (-14, -70, -140, -206, -250):
        m.add(torus(i, 5.0, 1.3, 11, 5), (0, y, 0))
    half = [(4, 13), (14, 15), (26, 24), (33, 35)] + [(33 + 9.5 * cos(a), 35 * sin(a)) for a in [pi / 2 - pi * k / 10 for k in range(1, 10)]] + [(33, -35), (26, -24), (14, -15), (4, -13)]
    m.add(plate(steel, half, 6, bevel=2.6), (0, -238, 0), (0, -90, 0))
    m.add(plate(steel, half, 6, bevel=2.6), (0, -238, 0), (0, 90, 0))
    m.add(tube(i, [(0, -221, 0), (0, -255, 0)], 7.4, 11, closed=(True, True)))
    m.add(loft(steel, [((0, -254, 0), 4, 4), ((0, -266, 0), 0, 0)], 8))
    return m


def icicle():
    """Icicles: one 64 long, from the origin down to its point"""
    c = Mat(0xf4fcff, 0x5ca4dc, 'hair', glow=True)
    rib = lambda a, i: 1 + 0.10 * cos(3 * a + i * 0.8) + 0.05 * cos(5 * a - i)
    m = loft(c, [((0, 1, 0), 9, 9), ((0, -3, 0), 11, 10.4), ((0.4, -9, 0.2), 10.0, 9.6), ((0.2, -16, 0.2), 8.9, 8.5), ((-0.4, -24, 0.6), 8.1, 7.7), ((0, -32, 0.4), 6.4, 6.2), ((0.4, -41, 0.2), 5.3, 5.0), ((0.1, -49, 0.1), 3.5, 3.4), ((0, -57, 0), 2.1, 2.1), ((0.3, -64, 0), 0, 0)], 14, uv=(2, 2), closed=(True, False), shape=rib)
    for x, z, l, r in ((8.5, 3, 26, 4.2), (-6, 7.4, 33, 4.6), (-4, -8.4, 20, 3.9), (4.6, -7.6, 14, 3.2), (3, 9.2, 17, 3.0)):
        m.add(loft(c, [((x, 0, z), r, r), ((x, -l * 0.3, z), r * 0.86, r * 0.86), ((x * 0.98, -l * 0.65, z), r * 0.5, r * 0.5), ((x * 0.96, -l, z), 0, 0)], 8, uv=(1, 1), shape=rib))
    # Drops about to fall
    m.add(ball(Mat(0xe8f8ff, glow=True), (1.0, 1.5, 1.0), 7, 5), (0.3, -65, 0))
    return m


def frost_cap():
    """...and the lump of frost it hangs from, 46 wide, its underside at y -3"""
    c = Mat(0xf0f8ff, shine=0x0f0700)
    m = blob(c, [(0, 5, 0, 13), (13, 3, 4, 9), (-12, 4, 6, 10), (4, 3, -13, 9), (-8, 3, -10, 8), (16, 1, -7, 6), (5, 5, 14, 7)], 20, 11)
    ice = Mat(0xf4fcff, 0x5ca4dc, 'hair', glow=True)
    for x, z, l in ((17, 4, 13), (-16, 8, 16), (6, -17, 12), (-13, -12, 10), (4, 16, 15), (-4, 14, 8), (13, -9, 8)):
        m.add(loft(ice, [((x, 0, z), 3, 3), ((x, -l * 0.35, z), 2.4, 2.4), ((x, -l * 0.7, z), 1.2, 1.2), ((x, -l, z), 0, 0)], 7))
    # Crystals grown on it
    for x, y, z, t in ((6, 15, 5, -20), (-9, 13, 2, 30), (13, 10, -3, -50), (-3, 14, -8, 10)):
        q = lathe(Mat(0xc8ecff, shine=0x373737), [(1.2, -2), (1.7, 1.6), (0, 4.4)], 5)
        m.add(q, (x, y, z), (z * 3, 0, t))
    return m


def stone_face():
    """Thwomps: a carved stone block 78 wide and 88 tall on y 0, its face toward +z; the color given: its eyes' light"""
    s, d, k = Mat(0x98a0b0, 0x5c6478, 'stone'), Mat(0x687084, 0x3c4254, 'stone'), Mat(0x20222c)
    bone = Mat(0xe8e4d4, 0xa8a490)
    m = Mesh()
    m.add(box(s, 74, 82, 70, 7, uv=0.028), (0, 42, 0))
    # A rim above and below, bolted like a crusher's
    bolt = lathe(IRON, [(4, 0), (3.2, 1.6), (0, 2.4)], 6)
    for y in (6, 80):
        m.add(box(d, 80, 11, 76, 3, uv=0.04), (0, y, 0))
        for x in (-32, 0, 32):
            m.add(bolt, (x, y, 38), (90, 0, 0))
            m.add(bolt, (x, y, -38), (-90, 0, 0))
        for z in (-24, 24):
            m.add(bolt, (40, y, z), (0, 0, -90))
            m.add(bolt, (-40, y, z), (0, 0, 90))
    # Under it: blunt teeth of stone
    for x in (-24, 0, 24):
        for z in (-22, 0, 22):
            m.add(loft(d, [((x, 1, z), 10, 10), ((x, -4, z), 6, 6)], 4, up=(1, 0, 0), closed=(False, True)))
    # Eyes deep in their sockets, a flat nose, a mouth full of teeth
    for x in (-18, 18):
        m.add(ball(k, (13, 9.4, 4), 11, 6), (x, 54, 34.6))
        m.add(ball(Mat(None, glow=True), (7.6, 5.4, 3), 9, 5), (x * 0.94, 53, 37.4))
        m.add(ball(k, (2.4, 4, 1.4), 6, 4), (x * 0.9, 53, 40))
    m.add(loft(d, [((0, 57, 34), 4.4, 3), ((0, 47, 36), 6.4, 6), ((0, 38, 36), 10, 7), ((0, 35, 35), 8, 3)], 8, up=(0, 0, 1), closed=(True, True)))
    m.add(box(k, 54, 19, 6, 0), (0, 23.6, 34.6))
    for j in range(6):
        x = -20.5 + j * 8.2
        m.add(box(bone, 7.0, 8.6, 5, 0), (x, 28.6 - abs(j - 2.5) * 0.4, 36.6), (0, 0, 3 if j % 2 else -3))
        m.add(box(bone, 7.0, 8.2, 5, 0), (x, 19 + abs(j - 2.5) * 0.4, 36.4), (0, 0, -3 if j % 2 else 3))
    for e in (1, -1):
        m.add(loft(d, [((22 * e, 40, 35), 0, 0), ((30 * e, 33, 35), 3, 2.4), ((32.6 * e, 22, 35), 3, 2.4), ((29 * e, 13, 35), 0, 0)], 5))
    return m


def stone_brows():
    """...and its brows, lower when it is angry"""
    d = Mat(0x586074, 0x343a4a, 'stone')
    m = Mesh()
    for s in (1, -1):
        m.add(loft(d, [((3 * s, 60, 37), 3.4, 4), ((14 * s, 64.6, 39), 5.2, 5.4), ((27 * s, 69, 37.6), 4.6, 5), ((36 * s, 71, 34), 2, 3)], 9, up=(0, 0, 1), uv=(1, 2), closed=(True, True)))
    return m


def geyser_vent():
    """Geysers: a rocky vent 58 across and 13 high around the origin, hot water in it"""
    r, d = Mat(0xc0b098, 0x786450, 'stone'), Mat(0xe8dcc0, 0xb09870, 'stone')
    m = lathe(r, [(29, -3), (26, 2), (21, 7), (16.4, 11.6), (13, 12.4), (11, 10.6), (10.4, 5)], 18, uv=(4, 2))
    m.add(lathe(Mat(0x90e0e8, 0x409cb0, 'veins', shine=0x60787c), [(11, 7.6), (0, 7.6)], 14, uv=(2, 1)))
    for k in range(9):
        a = tau * k / 9 + 0.3 * sin(k * 7)
        s = 1 + 0.4 * sin(k * 5)
        m.add(ball(d if k % 3 else r, (5.2 * s, 4.4 * s, 4.4 * s), 7, 4, uv=(1, 1)), (21 * cos(a), 6 + sin(k * 3), 21 * sin(a)), (0, 40 * k, 0))
    return m


def steam_plume():
    """...and its jet: a billowing column 100 tall from the origin up, 30 wide below and 74 above; the color given: all of it"""
    c = Mat(None, tex='hair', two=True)
    def f(u, v):
        a = tau * u
        r = 13 + 17 * v ** 1.4 + (2 + 5 * v) * sin(v * 17 + 2 * sin(a)) + 2.5 * cos(5 * a + v * 9)
        return (r * cos(a) + 3 * sin(v * 8), 100 * v, r * sin(a) + 3 * cos(v * 6))
    return sheet(c, f, 14, 11, (3, 2))


def volcano():
    """Volcano: a cone 136 across and 100 tall on y 0, lava in its crater and down its sides"""
    rock, dark = Mat(0x807068, 0x403430, 'stone'), Mat(0x584844, 0x2c2220, 'stone')
    lava, hot = Mat(0xff7818, 0xd83008, 'veins', glow=True), Mat(0xffd050, glow=True)
    shape = lambda a, i: 1 + 0.07 * cos(5 * a + i) + 0.05 * cos(9 * a - i * 2)
    m = loft(rock, [((0, -14, 0), 74, 74), ((0, 4, 0), 66, 66), ((0, 26, 0), 52, 52), ((0, 52, 0), 38, 38), ((0, 78, 0), 27, 27), ((0, 97, 0), 21.4, 21.4), ((0, 100, 0), 18, 18), ((0, 94, 0), 15, 15)], 22, uv=(7, 5), shape=shape, closed=(False, False))
    m.add(lathe(lava, [(17, 97), (0, 98.4)], 14, uv=(1, 1)))
    m.add(lathe(hot, [(8, 98), (0, 99)], 9))
    # Streams down its sides, thick at their ends
    rad = lambda y: 66 - (66 - 21.4) * (y - 4) / 93 - 7 * sin(pi * (y - 4) / 93)
    for a0, end, w in ((0.3, 8, 5.4), (1.9, 34, 4.4), (3.3, 14, 5.8), (4.7, 46, 4.0), (5.5, 22, 4.6)):
        p = []
        n = 8
        for k in range(n + 1):
            y = 99 - (99 - end) * k / n
            a = a0 + 0.12 * sin(k * 1.7)
            r = rad(y) * 1.03 + 0.6
            p.append(((r * cos(a), y, r * sin(a)), w * (0.7 + 0.5 * k / n), 2.6 + 1.2 * k / n))
        p.append(((rad(end) * 1.03 * cos(a0) + 2 * cos(a0), end - 4, rad(end) * 1.03 * sin(a0) + 2 * sin(a0)), 0, 0))
        m.add(loft(lava, p, 7, up=(cos(a0), 0.5, sin(a0)), uv=(1, 5)))
    for k in range(7):
        a = tau * k / 7 + 0.5
        m.add(ball(dark, (11, 8, 9), 7, 5, uv=(1, 1)), (65 * cos(a), 3, 65 * sin(a)), (0, 50 * k, 0))
    return m


def lava_pool():
    """...80 across of the lava it pours out, flat on y 0: a crust that breaks up over the glow"""
    glow, crust = Mat(0xffa028, 0xe03808, 'veins', glow=True), Mat(0x503430, 0x281818, 'stone')
    n = 18
    rim = [((38 + 4 * sin(3 * a) + 2.4 * cos(5 * a)) * cos(a), (38 + 4 * sin(3 * a) + 2.4 * cos(5 * a)) * sin(a)) for a in [tau * k / n for k in range(n)]]
    m = Mesh()
    u = lambda x, z: (x * 0.022, z * 0.022)
    for k in range(n):
        (ax, az), (bx, bz) = rim[k], rim[(k + 1) % n]
        i = lambda x, z, s, y: ((x * s, y, z * s), u(x * s, z * s))
        m.tri(glow, ((0, 2.2, 0), (0, 0)), i(bx, bz, 0.88, 2), i(ax, az, 0.88, 2))
        m.quad(crust, i(ax, az, 0.88, 2), i(bx, bz, 0.88, 2), i(bx, bz, 1.0, 1.6), i(ax, az, 1.0, 1.6))
        m.quad(crust, i(ax, az, 1.0, 1.6), i(bx, bz, 1.0, 1.6), i(bx, bz, 1.05, -1.4), i(ax, az, 1.05, -1.4))
    for x, z, r, t in ((-12, 8, 7.6, 0), (13, 13, 6.4, 20), (3, -17, 8, 50), (-20, -12, 5, 80), (22, -5, 5.4, 35), (-2, 24, 4.4, 10)):
        q = [(r * (1 + 0.24 * sin(k * 2.6 + x)) * cos(tau * k / 7), r * (1 + 0.24 * sin(k * 2.6 + x)) * sin(tau * k / 7)) for k in range(7)]
        m.add(plate(crust, q, 1.6, bevel=0.6, uv=0.06), (x, 2.4, z), (-90, t, 0))
    return m


def lava_rock():
    """...and what it spits: a rock 20 across, its cracks still glowing"""
    m = chipped(Mat(0xffb038, 0x342422, 'lava'), (9.8, 9.2, 9.4), 11, 13, 14, 10, uv=(3, 2))
    return m


def hole_cracks():
    """Sinkholes: 80 across of ground that cracks, flat on y 0"""
    c = Mat(0x201810)
    m = Mesh()
    seed = lambda k: (math.sin(k * 12.9898) * 43758.5453) % 1
    for k in range(9):
        a = tau * k / 9 + 0.3 * seed(k)
        p, r = [(0, 0)], 0
        for s in range(4):
            r += 7 + 5 * seed(k * 7 + s)
            a += 0.8 * (seed(k * 3 + s * 5) - 0.5)
            p.append((r * cos(a), r * sin(a)))
        for s in range(4):
            (x0, z0), (x1, z1) = p[s], p[s + 1]
            l = math.hypot(x1 - x0, z1 - z0)
            nx, nz = -(z1 - z0) / l, (x1 - x0) / l
            w0, w1 = 2.3 * (1 - s / 4) + 0.3, 2.3 * (1 - (s + 1) / 4)
            v = lambda x, z: ((x, 0.6, z), (0, 0))
            m.quad(c, v(x0 + nx * w0, z0 + nz * w0), v(x1 + nx * w1, z1 + nz * w1), v(x1 - nx * w1, z1 - nz * w1), v(x0 - nx * w0, z0 - nz * w0))
    # Slabs that tip already
    e = Mat(0x9c8468, 0x685440, 'stone')
    for k in range(7):
        a = tau * k / 7 + 0.4
        m.add(plate(e, [(-6, -4), (5, -5), (7, 3), (0, 6), (-7, 4)], 2.4, bevel=0.8, uv=0.08), (17 * cos(a), 1.2, 17 * sin(a)), (-90 + 12 * cos(a * 3), math.degrees(a), 9))
    return m


def ice_block():
    """An enemy frozen in ice: a rough block 22 wide and 20 tall on y 0, to be sized to who is in it; the color given: the ice"""
    c = Mat(None, shine=0xffffff)
    m = Mesh()
    n = 7
    o = lambda s, t: [(s * (1 + 0.12 * sin(k * 2.7 + t)) * cos(tau * (k + 0.5 + 0.2 * sin(t * 3)) / n), s * (1 + 0.12 * cos(k * 3.1 + t)) * sin(tau * (k + 0.5 + 0.2 * sin(t * 3)) / n)) for k in range(n)]
    # Its sides flat, each its own light; the top slanted off
    rows = [(0, o(11.4, 0)), (6.0, o(10.9, 0.3)), (12.0, o(10.2, 0.6)), (16.8, o(8.8, 0.9)), (19.4, o(5.6, 1.2))]
    up = lambda k, y: y + (0.9 * sin(k * 2.2 + y) if 0 < y else 0)
    for (ya, a), (yb, b) in zip(rows, rows[1:]):
        for k in range(n):
            j = (k + 1) % n
            q = [(a[k][0], up(k, ya), a[k][1]), (b[k][0], up(k, yb), b[k][1]), (b[j][0], up(j, yb), b[j][1]), (a[j][0], up(j, ya), a[j][1])]
            for t in ((0, 1, 2), (0, 2, 3)):
                m.next().tri(c, *((q[z], (0, 0)) for z in t))
    y, t = rows[-1]
    for k in range(n):
        j = (k + 1) % n
        m.next().tri(c, ((0, 20.6, 0), (0, 0)), ((t[j][0], up(j, y), t[j][1]), (0, 0)), ((t[k][0], up(k, y), t[k][1]), (0, 0)))
    # Spikes of it around the foot, snow between them
    for k in range(9):
        a = tau * k / 9 + 0.4
        x, z, h = 10.4 * cos(a), 10.4 * sin(a), 5.0 + 3.4 * noise(k, 1, 6)
        q = Mesh().add(lathe(c, [(1.9, -0.6), (1.7, h * 0.62), (0, h)], 4))
        m.add(q, (x, 0, z), (16 * sin(a) + 6, k * 31, -16 * cos(a)))
    m.add(lathe(Mat(0xffffff, two=True), [(13.4, 0), (11.6, 1.3), (9.6, 1.7)], 14, lambda a, i: 1 + 0.07 * sin(4 * a + i) + 0.05 * cos(7 * a)))
    return m


def plank():
    """A board of a crate that broke, 18 long along x, its ends splintered, its middle at the origin"""
    o = [(-7.6, -2), (7.4, -2), (9.4, -1.2), (7.8, -0.5), (9.0, 0.4), (7.2, 1.0), (8.2, 2), (-7.2, 2), (-9.2, 1.3), (-7.4, 0.6), (-8.8, -0.4), (-7.2, -1.0)]
    m = plate(Mat(0xc88c50, 0x6c3c14, 'wood'), [(y, x) for x, y in o], 1.3, 0.22, uv=0.11).bend(lambda x, y, z: (y, x, -z))
    for x in (-5.2, 5.2):
        for z in (0.62, -0.62):
            m.add(lathe(IRON, [(0.62, 0), (0.4, 0.24), (0, 0.3)], 6), (x, 0.2, z), (90 if z > 0 else -90, 0, 0))
    return m


def quicksand():
    """Quicksand: 100 across, flat on y 0: wet sand turning in toward its middle, ridges that wind down into it, a dry rim"""
    n = 24
    wet, dry = Mat(0xd8b070, 0x8c6430, 'ripples'), Mat(0xe8cc90, 0xb08c50, 'stone')
    rings = [(4, -1.8), (12, -0.4), (22, 0.9), (32, 1.7), (41, 2.3), (47, 1.6), (51, -0.8)]
    m = Mesh()

    def at(i, k):
        r, y = rings[i]
        a = tau * k / n
        ridge = sin(3 * a + r * 0.20) if i < 4 else 0
        r2 = r * (1 + (0.05 * sin(a * 3 + 1) + 0.03 * cos(a * 5) if i > 3 else 0))
        return ((r2 * cos(a), y + 0.9 * ridge * min(1, i / 2), r2 * sin(a)), (3 * k / n + r * 0.03, r * 0.05))

    for i in range(len(rings) - 1):
        for k in range(n):
            q = [at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k)]
            m.quad(wet if i < 4 else dry, *q)
    for k in range(n):
        m.tri(wet, ((0, -2.4, 0), (0, 0)), at(0, k + 1), at(0, k))
    return m


def hailstone():
    """Hailstorm: a lump of ice 8 across, its middle at the origin"""
    return gem(Mat(0xa8d4f8, shine=0x576b27), (4.3, 4.0, 4.2), 15, 4)


def sink_hole():
    """...and the hole, 80 across: its walls darker and darker, broken ground around it"""
    m = Mesh()
    ring = [(40, 0x8c7254), (35, 0x644c36), (29, 0x402e20), (22, 0x241810), (14, 0x0c0806)]
    n = 20
    wob = lambda k, r: r * (1 + 0.05 * sin(k * 2.2) + 0.03 * cos(k * 5.1))
    for i in range(len(ring)):
        r0, c = ring[i]
        r1 = ring[i + 1][0] if i + 1 < len(ring) else 0
        mat = Mat(c, glow=i > 1)
        for k in range(n):
            a, b = tau * k / n, tau * (k + 1) / n
            v = lambda t, j, r: ((wob(j % n, r) * cos(t), 0.4 + i * 0.12, wob(j % n, r) * sin(t)), (0, 0))
            if r1:
                m.quad(mat, v(b, k + 1, r1), v(b, k + 1, r0), v(a, k, r0), v(a, k, r1))
            else:
                m.tri(mat, ((0, 0.4 + i * 0.12, 0), (0, 0)), v(b, k + 1, r0), v(a, k, r0))
    e = Mat(0xa89070, 0x6c5840, 'stone')
    for k in range(13):
        a = tau * k / 13 + 0.2 * sin(k * 4)
        s = 1 + 0.35 * sin(k * 5.3)
        m.add(plate(e, [(-6 * s, -4), (6 * s, -4.4), (7 * s, 3), (0, 5.4 * s), (-7 * s, 3)], 3.4, bevel=1.1, uv=0.08), (40 * cos(a), 1.6, 40 * sin(a)), (-90 + 24 * sin(k * 2.0), 90 - math.degrees(a), 14 * cos(k * 3.0)))
    return m


def roller_body():
    """Steamroller: 66 wide, 124 long, facing +z, on y 0, without its drum (at (0, 24, 38)) and wheels (at (+-27, 20, -26))"""
    g, b, k = Mat(0x3c7848, 0x24502e, 'worn', shine=0x384838), BRASS, IRON
    red = Mat(0xc83828, 0x8c2018, shine=0x584040)
    m = Mesh()
    # The boiler, its bands, its chimney
    m.add(loft(g, [((0, 38, -16), 14, 14), ((0, 38, 24), 14, 14), ((0, 38, 27), 12, 12)], 13, uv=(4, 3), closed=(True, True)))
    m.add(lathe(k, [(11.4, 0), (8, 2.4), (0, 3)], 13), (0, 38, 27), (90, 0, 0))
    m.add(ball(b, 2.2, 8, 5), (0, 38, 30.6))
    for z in (-10, 4, 18):
        m.add(torus(b, 14.0, 1.1, 13, 3), (0, 38, z), (90, 0, 0))
    m.add(lathe(k, [(4.6, 48), (4.2, 74), (5.0, 78), (8.4, 86), (8.8, 89), (7.4, 90), (6.0, 86), (3.4, 80)], 11), (0, 0, 16))
    m.add(torus(b, 4.8, 1.0, 11, 3), (0, 70, 16))
    m.add(lathe(b, [(4.4, 50), (4.4, 56), (3, 59), (0, 60)], 9), (0, 0, 0))
    # The fork that holds the drum
    m.add(loft(red, [((0, 54, 38), 3.6, 3.6), ((0, 49, 38), 5, 5)], 9, closed=(True, True)))
    m.add(box(red, 70, 5, 8, 1.4), (0, 52, 38))
    for s in (1, -1):
        m.add(box(red, 4, 32, 7, 1.2), (34 * s, 37, 38))
        m.add(ball(b, (2, 3, 3), 8, 5), (36.4 * s, 24, 38))
    m.add(box(red, 9, 6, 22, 1.4), (0, 53, 26))
    # The platform, its roof on four posts, a seat and a wheel
    m.add(box(Mat(0x604028, 0x3c2818, 'wood'), 40, 5, 38, 1, uv=0.06), (0, 24, -34))
    m.add(box(g, 40, 18, 3, 1, uv=0.05), (0, 34, -52))
    m.add(box(Mat(0x8c3c30, 0x5c2018), 17, 4, 13, 1.4), (0, 40, -30))
    m.add(box(k, 12, 13, 9, 1), (0, 32, -30))
    for x in (-18, 18):
        for z in (-50, -12):
            m.add(tube(b, [(x, 26, z), (x, 92, z)], 1.3, 5))
    m.add(loft(red, [((-23, 91, -31), 1.4, 25), ((-14, 95.6, -31), 1.6, 25), ((0, 97.4, -31), 1.6, 25), ((14, 95.6, -31), 1.6, 25), ((23, 91, -31), 1.4, 25)], 4, up=(0, 0, 1), closed=(True, True)))
    m.add(tube(k, [(0, 48, -16), (0, 56, -13)], 1.2, 6))
    m.add(torus(b, 6, 0.9, 11, 4), (0, 57, -12.4), (68, 0, 0))
    # An axle for the wheels
    m.add(tube(k, [(-31, 20, -26), (31, 20, -26)], 3.2, 8, closed=(True, True)))
    return m


def roller_drum():
    """...its drum, 62 wide along x and 48 across, around the origin"""
    s, d = Mat(0x9ca0ac, 0x686c78, 'worn', shine=0x585860), Mat(0x50545e, 0x34363e, 'worn')
    m = Mesh()
    m.add(lathe(s, [(18, -31), (23, -31), (24, -30), (24, 30), (23, 31), (18, 31)], 24, uv=(8, 4)), (0, 0, 0), (0, 0, 90))
    for e in (1, -1):
        m.add(lathe(d, [(18.4, 0.4), (17, -3), (6, -3), (5, 2), (0, 2.4)], 20, uv=(4, 2)), (31 * e, 0, 0), (0, 0, -90 * e))
        for k in range(5):
            a = tau * k / 5
            m.add(box(s, 2.6, 12.6, 3.4, 0.6), (30.4 * e, 11 * cos(a), 11 * sin(a)), (math.degrees(a), 0, 0))
    return m


def roller_wheel():
    """...and a rear wheel, 40 across and 10 thick, its hub toward +x"""
    s, r = Mat(0x868a96, 0x585c68, 'worn', shine=0x505058), Mat(0xc83828, 0x8c2018, shine=0x584040)
    m = Mesh()
    m.add(lathe(s, [(16, -5), (19, -5), (20, -4), (20, 4), (19, 5), (16, 5), (16, -5)], 20, uv=(7, 3)), (0, 0, 0), (0, 0, 90))
    for k in range(8):
        a = tau * k / 8
        m.add(box(r, 3.4, 13, 3, 0.6), (0, 10 * cos(a), 10 * sin(a)), (math.degrees(a), 0, 0))
    for k in range(14):
        a = tau * k / 14
        m.add(box(s, 9.6, 1.6, 2.4, 0.3), (0, 20.2 * cos(a), 20.2 * sin(a)), (math.degrees(a), 0, 0))
    m.add(tube(BRASS, [(-5, 0, 0), (6.4, 0, 0)], [4.6, 3.6], 10, closed=(True, True)))
    return m


def powder_keg():
    """Lit Fuse: a keg 34 tall and 30 wide on y 0, a skull painted on its front (+z)"""
    w, i = Mat(0xa06838, 0x603818, 'wood'), IRON
    m = lathe(w, [(12.4, 0), (13.2, 1.4), (15, 12), (15.2, 17), (15, 22), (13.2, 32.6), (12.4, 34), (11.6, 33), (0, 33)], 16, uv=(6, 1))
    for y, r in ((4.4, 14.1), (11.6, 15.2), (22.4, 15.2), (29.6, 14.1)):
        m.add(lathe(i, [(r - 0.4, y - 1.4), (r + 0.5, y - 1), (r + 0.5, y + 1), (r - 0.4, y + 1.4)], 16))
    bone, k = Mat(0xf8f4e8), Mat(0x201814)
    m.add(ball(bone, (4.6, 4.2, 1.4), 10, 6), (0, 18.6, 15.2))
    m.add(box(bone, 5, 3.6, 2, 0.5), (0, 14.4, 15.2))
    for x in (-1.8, 1.8):
        m.add(ball(k, (1.2, 1.4, 0.8), 7, 4), (x, 18.2, 16.4))
    for x in (-1.2, 0, 1.2):
        m.add(box(k, 0.4, 2, 0.6), (x, 13.8, 16.2))
    m.add(tube(Mat(0xc8a868), [(0, 33, 0), (1, 37, 0), (3.6, 39, 1)], 0.8, 5, closed=(False, True)))
    return m


def portal_ring():
    """Loose Portals: an oval ring 78 wide and 104 tall around the origin, facing +z; the color given: its fire"""
    c, w = Mat(None, tex='hair', glow=True), Mat(0xffffff, glow=True)
    m = Mesh()
    n = 30
    P = lambda a, r=0.0: ((35 + r) * cos(a), (48 + r) * sin(a), 0)
    pts = [P(tau * k / n) for k in range(n + 1)]
    m.add(tube(c, pts, 3.4, 7, uv=(1, 9)))
    m.add(tube(w, [P(tau * k / n, -2.2) for k in range(n + 1)], 1.1, 4))
    # Tongues of it that lick outward, all one way around
    for k in range(15):
        a = tau * k / 15
        l = 5 + 3 * sin(k * 4.0)
        m.add(loft(c, [(P(a, 1), 2.6, 1.6), (P(a + 0.10, 2.6 + l * 0.4), 1.8, 1.2), (P(a + 0.22, 3 + l), 0, 0)], 5, uv=(1, 1)))
    return m


def portal_swirl():
    """...and what turns in it: a whirl 100 across facing +z, sparks in it; the color given: its light arms"""
    c, d = Mat(None, tex='hair', glow=True, two=True), Mat(0x101430, glow=True, two=True)
    m = Mesh()
    n = 28
    for r0, r1, z0, z1, col in ((50, 30, 0, -3, d), (30, 12, -3, -8, Mat(0x080a20, glow=True, two=True)), (12, 0, -8, -12, Mat(0x02030c, glow=True, two=True))):
        for k in range(n if r0 > 12 else 14):
            t = n if r0 > 12 else 14
            a, b = tau * k / t, tau * (k + 1) / t
            p = lambda r, a, z: ((r * cos(a), r * sin(a), z), (0, 0))
            if r1:
                m.quad(col, p(r1, a, z1), p(r0, a, z0), p(r0, b, z0), p(r1, b, z1))
            else:
                m.tri(col, p(0, 0, z1), p(r0, a, z0), p(r0, b, z0))
    for k in range(6):
        thin = k % 2
        for s in range(10):
            q = []
            for t in (s, s + 1):
                r = 5 + 44 * (t / 10)
                a = tau * k / 6 + 3.0 * (t / 10) ** 0.8
                w = (0.08 + (0.10 if thin else 0.24) * sin(pi * min(1, t / 10 + 0.06)))
                z = 0.8 - 8 * (1 - t / 10) ** 2
                q.append(((r * cos(a - w), r * sin(a - w), z), (0, t / 4)))
                q.append(((r * cos(a + w), r * sin(a + w), z), (1, t / 4)))
            m.quad(c, q[0], q[2], q[3], q[1])
    for k in range(14):
        a, r, s = 2.4 * k, 12 + 34 * noise(k, 1, 8), 0.7 + 0.9 * noise(k, 2, 8)
        m.add(flat(Mat(0xffffff, glow=True, two=True), [(0, -s * 1.6), (s * 0.4, -s * 0.4), (s * 1.6, 0), (s * 0.4, s * 0.4), (0, s * 1.6), (-s * 0.4, s * 0.4), (-s * 1.6, 0), (-s * 0.4, -s * 0.4)]), (r * cos(a), r * sin(a), 1.6))
    return m


def fog_hand(open_):
    skin, claw = Mat(0x5c6470, 0x343a44, 'leather'), Mat(0x282a30, shine=0x484c54)
    m = loft(skin, [((0, 300, -60), 40, 38), ((0, 180, -48), 31, 29), ((0, 96, -36), 21, 18), ((0, 60, -31), 18, 14), ((0, 34, -29), 24, 15), ((0, 8, -28), 25, 14), ((0, -8, -27), 17, 9)], 13, uv=(3, 6), closed=(False, True))
    # Three fingers around from both sides, a thumb below
    k = 1.55 if open_ else 1.0
    for y in (24, 7, -10):
        for s in (1, -1):
            if s < 0 and y == 24:
                continue
            p = [(18 * s, y, -28), (31 * s * k, y + 2, -16), (33 * s * k, y, 3), (22 * s * k, y - 2, 18)]
            m.add(tube(skin, p, [8.4, 7.6, 7, 6], 9, uv=(1, 3)))
            for q in p[1:3]:
                m.add(ball(skin, 8.2, 8, 5, uv=(1, 1)), q)
            e, t = p[3], (3 * s * k, y - 4, 27 if not open_ else 36)
            m.add(ball(skin, 6.4, 8, 5), e)
            m.add(loft(claw, [(e, 5, 5), ((mix(e[0], t[0], 0.5), y - 2, e[2] + 6), 3.6, 3.6), (t, 0, 0)], 7))
    return m


def fog_claw():
    """Something in the Fog: a giant claw closed around the origin, its arm up to y 300, its palm behind (-z)"""
    return fog_hand(False)


def fog_claw_open():
    """...and open, coming down"""
    return fog_hand(True)


BALLS = (0xf04040, 0x3888f8, 0xf8d030, 0x48c850, 0xf080d0)


BALLS = (0xf04040, 0x3888f8, 0xf8d030, 0x48c850, 0xf080d0)


BALLS = (0xf04040, 0x3888f8, 0xf8d030, 0x48c850, 0xf080d0)


BALLS = (0xf04040, 0x3888f8, 0xf8d030, 0x48c850, 0xf080d0)


def ball_field(seg, bands, n, r):
    m = Mesh()
    floor = Mat(0x28305c)
    v = lambda x, z: ((x, -3.4, z), (0, 0))
    m.quad(floor, v(-46, -46), v(-46, 46), v(46, 46), v(46, -46))
    step = 90 / n
    seed = lambda k: (math.sin(k * 12.9898) * 43758.5453) % 1
    for i in range(n):
        for j in range(n):
            k = i * n + j
            x, z = (i + 0.5) * step - 45 + (step / 4 if j % 2 else -step / 4), (j + 0.5) * step - 45
            c = Mat(BALLS[int(seed(k + 3) * 5) % 5], shine=0x303030 if n > 4 else None)
            y = 3.6 * seed(k * 3 + 1) - 1.8
            # The upper half only
            prof = [(r * sin(a), r * cos(a)) for a in [0.5 * pi * 1.12 * t / bands for t in range(bands, -1, -1)]]
            m.add(lathe(c, prof, seg), (x, y, z), (0, 360 * seed(k + 9), 0))
    return m


def ball_patch():
    """Ball Pit: 90 by 90 of its balls, around y 0"""
    return ball_field(9, 2, 5, 11.4)


def ball_patch_far():
    """...and the same with less to them, for farther away"""
    return ball_field(6, 2, 4, 14)


def cat_body():
    """Cat in the Way: a tuxedo cat's body walking toward +x, over y 0; legs go on at (+-24, 34, +-7), its tail at (-34, 48, 0), its head at (38, 56, 0)"""
    fur, white = Mat(0x403c48, 0x16141c, 'fur'), Mat(0xfffaf0, 0xd8d0c0, 'fur')
    m = loft(fur, [((-39, 45, 0), 0, 0), ((-37, 45, 0), 7, 8), ((-29, 43, 0), 12, 14), ((-14, 42, 0), 13, 13.4), ((4, 43, 0), 13, 13), ((20, 44, 0), 12.4, 14), ((31, 49, 0), 10.6, 12.4), ((39, 57, 0), 9, 9), ((43, 62, 0), 6, 6)], 14, uv=(3, 4), closed=(True, True))
    # Its white front, and the haunch
    m.add(blob(white, [(27, 40, 0, 10.4), (33, 46, 0, 10), (39, 53, 0, 8.4), (16, 35.6, 0, 8.4), (2, 33.6, 0, 7.6), (-12, 32.6, 0, 7)], 14, 9, uv=(3, 1), mid=(24, 41, 0)))
    for s in (-1, 1):
        m.add(ball(fur, (12, 14, 6), 10, 7, uv=(2, 1)), (-25, 40, 8 * s), (0, 0, -14))
        m.add(ball(fur, (9, 12, 5.4), 9, 6, uv=(2, 1)), (24, 41, 7.6 * s), (0, 0, 10))
    # A red collar with a bell
    m.add(torus(Mat(0xe03038, 0x981820, shine=0x504040), 9.0, 1.5, 14, 6), (40, 58, 0), (0, 0, -42))
    m.add(ball(GOLD, 3.0, 8, 6), (46.6, 51, 0))
    return m


def cat_sit():
    """...sitting, facing +z, 66 to its neck: the head goes on at (0, 66, 6), its front legs at (+-8, 34, 13)"""
    fur, white = Mat(0x403c48, 0x16141c, 'fur'), Mat(0xfffaf0, 0xd8d0c0, 'fur')
    m = loft(fur, [((0, 0, -7), 21, 17), ((0, 5, -7), 25, 21), ((0, 16, -7), 25.4, 21), ((0, 30, -4), 20.6, 17.4), ((0, 44, 0), 15.6, 14), ((0, 56, 3), 12.4, 11.6), ((0, 66, 5), 10, 10)], 16, up=(0, 0, 1), uv=(4, 3), closed=(True, True))
    m.add(blob(white, [(0, 60, 9, 7.6), (-4.6, 50, 11, 8), (4.6, 50, 11, 8), (0, 40, 11, 8.6), (0, 29, 11, 8.4)], 14, 9, uv=(3, 1), mid=(0, 45, 9)))
    for s in (-1, 1):
        m.add(ball(fur, (9.4, 13, 14), 11, 8, uv=(2, 1)), (18 * s, 13, 0), (0, 0, 8 * s))
        m.add(ball(white, (6.6, 5, 9.6), 10, 6, uv=(2, 1)), (18 * s, 4.6, 15))
        for k in (-1, 1):
            m.add(ball(Mat(0xb0a898), (0.5, 2.4, 2.2), 5, 4), (18 * s + 2.2 * k, 5.2, 23.0))
    m.add(torus(Mat(0xe03038, 0x981820, shine=0x504040), 10.4, 1.7, 16, 6), (0, 63, 6), (12, 0, 0))
    m.add(ball(GOLD, 3.4, 8, 6), (0, 58.4, 17.4))
    m.add(box(BLACK, 0.8, 2.4, 0.8), (0, 57, 20.4))
    return m


def cat_head():
    """...its head, facing +z, its neck at the origin"""
    fur, white = Mat(0x403c48, 0x16141c, 'fur'), Mat(0xfffaf0, 0xd8d0c0, 'fur')
    pink, eye = Mat(0xf890a0, 0xd06878, shine=0x504048), Mat(0xd8f060, 0x78b028, shine=0xa0a0a0)
    m = ball(fur, (17.4, 14.6, 14.6), 16, 11, uv=(4, 2))
    m = Mesh().add(m, (0, 12, 0))
    for s in (-1, 1):
        # Ears, pink inside
        m.add(loft(fur, [((0, 0, 0), 7.4, 3.6), ((s * 1.4, 7, 0), 4.8, 2.6), ((s * 2.8, 14.6, -0.4), 0, 0)], 8, up=(0, 0, 1), uv=(1, 1)), (s * 10, 20.6, -1), (0, s * 14, -s * 14))
        m.add(loft(pink, [((0, 0, 2.6), 4.6, 1.6), ((s * 1.2, 6, 2.0), 2.8, 1.1), ((s * 2.2, 11.4, 0.8), 0, 0)], 7, up=(0, 0, 1)), (s * 10, 21.0, -0.6), (0, s * 14, -s * 14))
        # Eyes that judge you: the lids halfway down
        m.add(ball(eye, (4.9, 4.4, 2.6), 11, 7), (s * 7.4, 14, 12.0), (0, s * 22, 0))
        m.add(ball(BLACK, (1.2, 3.5, 1.2), 7, 5), (s * 7.8, 13.9, 14.0))
        m.add(ball(Mat(0xffffff, glow=True), 0.8, 5, 4), (s * 7.8 + 1.2, 15.2, 14.9))
        m.add(ball(fur, (5.8, 2.6, 3.4), 10, 6, uv=(1, 1)), (s * 7.4, 17.6, 11.8), (14, s * 22, -s * 7))
        m.add(ball(white, (4.8, 3.9, 4.2), 10, 7, uv=(1, 1)), (s * 3.6, 6.8, 13.6))
        for k in range(3):
            m.add(tube(Mat(0xf8f8f8, two=True), [(s * 6, 7 - k * 1.2, 15.4), (s * 14, 8.4 - k * 2.2, 15.6), (s * 21, 7.6 - k * 3.4, 13.4)], [0.36, 0.28, 0.1], 4))
    # A white blaze up between the eyes, and the nose
    m.add(loft(white, [((0, 5, 13.2), 4.4, 2.6), ((0, 11, 14.0), 2.6, 1.8), ((0, 17, 13.4), 1.5, 1.2), ((0, 22, 10.2), 0, 0)], 8, up=(0, 0, 1), uv=(1, 1)))
    m.add(loft(pink, [((0, 10.8, 16.4), 2.7, 1.5), ((0, 9.4, 17.5), 1.9, 1.3), ((0, 7.8, 17.2), 0, 0)], 7, up=(0, 0, 1)))
    m.add(tube(BLACK, [(-3.4, 5.2, 17.2), (-1.4, 4.6, 17.8), (0, 6.4, 17.6), (1.4, 4.6, 17.8), (3.4, 5.2, 17.2)], 0.4, 5))
    m.add(ball(white, (4.4, 2.8, 3.4), 9, 6, uv=(1, 1)), (0, 2.9, 12.4))
    return m


def cat_limb():
    """...a leg, from the origin 34 down to its white sock, its toes toward +z"""
    fur, white = Mat(0x403c48, 0x16141c, 'fur'), Mat(0xfffaf0, 0xd8d0c0, 'fur')
    m = loft(fur, [((0, 5, 0), 0, 0), ((0, 3, 0), 5.2, 5), ((0, -8, 0), 5.6, 5.4), ((0, -20, 0.3), 4.6, 4.6)], 10, up=(0, 0, 1), uv=(2, 2))
    m.add(loft(white, [((0, -18.6, 0.2), 4.9, 4.9), ((0, -26, 0.6), 4.7, 4.8), ((0, -30, 1), 5.2, 5.6)], 10, up=(0, 0, 1), uv=(2, 1)))
    m.add(ball(white, (6.2, 4.6, 7.2), 11, 7, uv=(2, 1)), (0, -29.4, 2.2))
    for k in (-1, 1):
        m.add(ball(Mat(0xb0a898), (0.5, 2.2, 1.8), 5, 4), (k * 2.0, -29.2, 8.2))
    return m


def cat_tail():
    """...its tail, from the origin back toward -x and up, 52 tall, its tip white"""
    fur, white = Mat(0x403c48, 0x16141c, 'fur'), Mat(0xfffaf0, 0xd8d0c0, 'fur')
    pts = [(4, -2, 0), (-5, 2, 0), (-12, 11, 0), (-14, 23, 0), (-12, 34, 0), (-13, 42, 0)]
    m = tube(fur, pts, [4.4, 4.4, 4.3, 4.2, 4.2, 4.3], 9, uv=(2, 4), closed=(True, False))
    m.add(loft(white, [((-12.8, 40.6, 0), 4.5, 4.5), ((-15, 47, 0), 4.2, 4.2), ((-19, 52, 0), 2.6, 2.6), ((-21.6, 54, 0), 0, 0)], 9, up=(0, 0, 1), uv=(2, 1)))
    return m


def crank_lamp():
    """Hand-Crank Lamp: a brass lantern 44 tall on y 0, its light at (0, 21, 0), its crank's axle at (15, 14, 0); the color given: the light in it"""
    tin, dark = Mat(0xd8a848, 0x8c6018, 'worn', shine=0x807050), Mat(0x605040, 0x302418, shine=0x303030)
    m = lathe(tin, [(0, 0), (15, 0), (16, 1.6), (16, 5), (13.6, 7.4), (11.6, 8.6), (11, 10)], 18, uv=(4, 1))
    m.add(lathe(tin, [(11.4, 32), (13.6, 33.4), (12, 36.6), (7, 40), (4, 41), (4.4, 43), (0, 44)], 18, uv=(4, 1)))
    # The light, the bars around it, the glass
    m.add(lathe(Mat(None, glow=True), [(0, 10.4), (4.6, 12), (6.6, 17), (6.2, 23), (3.4, 28), (0, 31.4)], 11))
    for k in range(6):
        a = tau * (k + 0.5) / 6
        m.add(tube(dark, [(11 * cos(a), 9, 11 * sin(a)), (12.8 * cos(a), 21, 12.8 * sin(a)), (11 * cos(a), 33, 11 * sin(a))], 0.8, 6))
    m.add(torus(dark, 12.8, 0.8, 18, 5), (0, 21, 0))
    # The gear box the crank sits in, and a carrying ring
    m.add(box(dark, 8, 9, 10, 1.6), (12.4, 12.6, 0))
    m.add(lathe(BRASS, [(4, 0), (4, 1.6), (1.6, 2)], 11), (16, 14, 0), (0, 0, -90))
    m.add(tube(dark, [(12 * cos(a), 34 + 16 * sin(a), 0) for a in [pi * k / 10 for k in range(11)]], 0.9, 6))
    return m


def crank_arm():
    """...and its crank, turning around x at the origin"""
    wood = Mat(0xc83828, 0x701c10, 'wood')
    m = tube(STEEL, [(-2, 0, 0), (6, 0, 0)], 1.4, 12, closed=(True, True))
    m.add(plate(STEEL, [(-2.7, -1.4), (-1.6, -2.9), (1.6, -2.9), (2.7, -1.4), (2.0, 11.4), (1.2, 13.4), (-1.2, 13.4), (-2.0, 11.4)], 1.7, 0.45), (5.4, 0, 0), (0, 90, 0))
    m.add(lathe(BRASS, [(2.2, 0), (2.2, 0.8), (1.6, 1.5), (0, 1.8)], 6), (6.2, 0, 0), (0, 0, -90))
    grip = [(0, 0), (1.9, 0.1), (2.3, 0.7), (2.3, 1.2), (1.8, 1.6), (2.5, 3.2), (2.9, 5.6), (2.6, 7.8), (2.3, 9.0), (2.9, 10.2), (2.4, 11.6), (0, 12.2)]
    m.add(lathe(wood, grip, 14, uv=(1, 1)), (6.4, 11.4, 0), (0, 0, -90))
    m.add(lathe(BRASS, [(2.0, 0), (2.4, 0.2), (2.4, 0.8), (2.0, 1.0)], 14), (7.4, 11.4, 0), (0, 0, -90))
    m.add(lathe(BRASS, [(1.0, 0), (0.7, 0.4), (0, 0.5)], 10), (18.4, 11.4, 0), (0, 0, -90))
    return m


def tea_table():
    """This Is Fine: a small round table, 20 tall and 27 across, on y 0, a tea pot on it"""
    w, d = Mat(0xc89458, 0x8c5c2c, 'wood'), Mat(0x986030, 0x5c3414, 'wood')
    m = lathe(w, [(0, 17.6), (12.6, 17.6), (13.6, 18.2), (13.6, 19.4), (12.8, 20), (0, 20)], 20, uv=(3, 2))
    m.add(lathe(d, [(2.8, 2), (2.2, 6), (1.8, 11), (3.4, 17.8)], 11, uv=(2, 2)))
    for k in range(3):
        a = tau * k / 3 + 0.5
        m.add(tube(d, [(1.6 * cos(a), 4.6, 1.6 * sin(a)), (6 * cos(a), 3.4, 6 * sin(a)), (9.6 * cos(a), 1.0, 9.6 * sin(a))], [1.6, 1.3, 1.1], 7, closed=(True, True)))
    # The pot
    c, g = Mat(0xf8f4ec, 0xc8c0b8, 'ramp'), Mat(0x3868c0, 0x204080, shine=0x606070)
    x, z = -5.4, 3.4
    m.add(lathe(c, [(0, 20), (3.0, 20), (4.4, 21.6), (4.8, 23.4), (4.0, 25.4), (2.4, 26.4)], 14), (x, 0, z))
    m.add(lathe(g, [(2.6, 26.2), (2.0, 27), (0.6, 27.5), (0.9, 28.3), (0, 28.9)], 11), (x, 0, z))
    m.add(tube(c, [(x + 4.2, 22.6, z), (x + 6.4, 23.6, z), (x + 7.2, 26, z)], [1.1, 0.8, 0.6], 7))
    m.add(tube(g, [(x - 4.2, 25, z), (x - 6.8, 25, z), (x - 7.0, 22.6, z), (x - 4.6, 21.8, z)], 0.55, 6))
    m.add(torus(g, 4.82, 0.35, 14, 4), (x, 23.4, z))
    # Biscuits on a plate
    m.add(lathe(c, [(0, 20.1), (3.4, 20.1), (4.6, 20.9)], 14), (5.8, 0, 5.6))
    for a, r in ((0, 1.6), (2.2, 1.6), (4.3, 1.6)):
        m.add(ball(Mat(0xd89848, 0xa06020, 'clay'), (1.7, 0.6, 1.7), 8, 4), (5.8 + r * cos(a), 21.0, 5.6 + r * sin(a)))
    return m


def tea_chair():
    """...its chair, facing +z, its seat 17 up"""
    w, d = Mat(0xb87c40, 0x784818, 'wood'), Mat(0x986030, 0x5c3414, 'wood')
    m = Mesh().add(box(w, 17, 2, 16, 0.7, uv=0.08), (0, 16, 0))
    for x in (-7, 7):
        m.add(tube(d, [(x * 1.1, 0, 7.4), (x, 15.4, 6.4)], [1.0, 1.3], 7))
        m.add(tube(d, [(x * 1.1, 0, -7.8), (x, 15, -6.6), (x * 1.02, 36, -8.6)], [1.0, 1.3, 1.1], 7, closed=(False, True)))
        m.add(tube(d, [(x * 1.06, 7, 6.8), (x * 1.06, 7, -7)], 0.7, 6))
    for y, z in ((24, -7.5), (29, -8.0), (34, -8.4)):
        m.add(box(w, 14, 3, 1.3, 0.4, uv=0.08), (0, y, z), (-5, 0, 0))
    return m


def tea_cup():
    """...a cup of tea, 5 tall, its bottom at the origin, its handle toward -x: painted flowers, a gold rim"""
    white, gold = Mat(0xfcf8f0, shine=0x030707), Mat(0xe8b830, shine=0x907850)
    m = lathe(white, [(0, 0.15), (1.5, 0), (1.85, 0.1), (1.7, 0.5), (1.9, 0.8), (2.7, 1.5), (3.25, 2.7), (3.5, 4.0), (3.75, 5)], 18)
    m.add(lathe(Mat(0xf0e8dc, two=True), [(3.6, 5), (3.35, 4.0)], 18).flip())
    m.add(lathe(Mat(0xb05c14, shine=0x705840), [(3.45, 4.3), (3.0, 4.2), (0, 4.2)], 18))
    m.add(torus(gold, 3.68, 0.16, 18, 5), (0, 5, 0))
    m.add(lathe(gold, [(1.9, 0.1), (1.98, 0.25), (1.8, 0.4)], 18))
    m.add(tube(white, [(-3.35, 4.2, 0), (-4.6, 4.7, 0), (-5.6, 4.1, 0), (-5.5, 2.9, 0), (-4.4, 1.9, 0), (-2.7, 1.6, 0)], [0.5, 0.42, 0.42, 0.42, 0.42, 0.5], 7, up=(0, 0, 1)))
    for k in range(5):
        a = tau * k / 5 + 0.62
        q = Mesh()
        for j in range(5):
            b = tau * j / 5
            q.add(dome(Mat(0x3068d8), 0.36, 0.36, 0.14, 6), (0.42 * sin(b), 0.42 * cos(b), 0))
        q.add(dome(Mat(0xf8c830), 0.24, 0.24, 0.26, 6))
        m.add(Mesh().add(q, (0, 0, 0), (12, 0, 0)), (3.28 * sin(a), 2.9, 3.28 * cos(a)), (0, math.degrees(a), 0))
    return m


def shake_cup():
    """Purple Shake: a tall cup of something purple, 17 tall, standing at the origin: a dome, a straw, drips"""
    p, l = Mat(0xa040d8, 0x601890, shine=0x706080), Mat(0xc880f0, 0x8838b8, 'cloth')
    m = lathe(Mat(0xf0e8f8, 0xb098c8, 'stripe'), [(0, 0), (3.0, 0), (3.2, 0.6), (4.4, 11), (4.7, 11.6)], 16, uv=(3, 1))
    m.add(lathe(p, [(3.5, 4), (3.9, 7)], 16).bend(lambda x, y, z: (x * 1.03, y, z * 1.03)))
    m.add(blob(l, [(0, 12.4, 0, 3.7), (1.4, 13.8, 0.6, 2.6), (-1.2, 13.6, -0.6, 2.7), (0, 15.8, 0, 1.9)], 14, 9, uv=(3, 2), mid=(0, 13, 0)))
    m.add(torus(p, 4.5, 0.8, 16, 6), (0, 11.6, 0))
    for a, y in ((0.4, 8.6), (1.9, 6.4), (3.1, 9.0), (4.6, 7.2), (5.6, 9.2)):
        r = 3.2 + 1.2 * y / 11
        m.add(tube(p, [(4.6 * cos(a), 11.4, 4.6 * sin(a)), ((r + 0.35) * cos(a), y, (r + 0.35) * sin(a))], [0.7, 0.9], 6, closed=(False, True)))
    m.add(tube(Mat(0xf8f8f8, 0xe04080, 'stripe'), [(1.0, 10, 0.4), (2.0, 17, 0.8), (2.6, 21, 1.0), (4.8, 22.4, 1.6)], 0.6, 7, uv=(1, 6)))
    m.add(ball(Mat(0xf03040, 0xa01020, shine=0x808080), 1.5, 9, 7), (-0.8, 18.0, 0))
    return m


def loose_sign():
    """Freak Accidents: a wooden board off its post, 46 across, its middle at the origin, facing +y: an arrow, bent nails"""
    w, d = Mat(0xc89458, 0x8c5c2c, 'wood'), Mat(0x986030, 0x5c3414, 'wood')
    m = plate(w, [(-23, -9), (14, -10), (24, 0), (14, 10), (-22, 9), (-20, 3), (-24, 0)], 3.2, 0.8, uv=0.05)
    for y in (-6, 6):
        m.add(box(d, 3, 7, 1.2, 0.3, uv=0.1), (-12, y, 2.0), (0, 0, 4))
    red = Mat(0xd03828, 0x901c14, 'worn')
    m.add(plate(red, [(-6, -2), (6, -2), (6, -5.6), (14, 0), (6, 5.6), (6, 2), (-6, 2)], 0.6), (2, 0, 1.7))
    m.add(plate(red, [(-6, -2), (6, -2), (6, -5.6), (14, 0), (6, 5.6), (6, 2), (-6, 2)], 0.6), (2, 0, -1.7), (180, 0, 0))
    m.add(tube(IRON, [(-14, 5, 1), (-14.4, 5.4, 4.2), (-12.6, 6, 5.4)], 0.4, 5))
    m.add(tube(IRON, [(-14, -5, 1), (-14, -5, 4.6)], 0.4, 5))
    return Mesh().add(m, (0, 0, 0), (-90, 0, 0))


def garden_rake():
    """...a rake lying on its back at the origin, its tines up, its handle 52 long toward -z"""
    w, i = Mat(0xd0a060, 0x906830, 'wood'), Mat(0xa8b0b8, 0x585c64, 'worn', shine=0x505058)
    m = tube(w, [(0, 1.4, -1), (0, 1.4, -52)], 1.1, 8, closed=(True, True), uv=(1, 6))
    m.add(lathe(i, [(1.5, -4), (1.6, 0), (0.9, 3)], 9), (0, 1.4, -3), (90, 0, 0))
    m.add(box(i, 24, 1.8, 1.6, 0.4), (0, 1.2, 0))
    for k in range(9):
        m.add(loft(i, [((-11 + 2.75 * k, 1.4, 0), 0.6, 0.6), ((-11 + 2.75 * k, 4.6, 0.4), 0.5, 0.5), ((-11 + 2.75 * k, 7.2, -0.8), 0, 0)], 5, up=(0, 0, 1)))
    return m


def flower_pot():
    """...a pot with a flower in it, 13 across, 25 tall, standing at the origin"""
    c, g = Mat(0xd07840, 0x985020, 'clay'), Mat(0x58a838, 0x2c6818, 'veins', two=True)
    m = lathe(c, [(0, 0), (4.4, 0), (5.8, 8), (5.9, 8.2), (6.8, 8.4), (6.8, 11), (5.8, 11.2)], 14, uv=(3, 1))
    m.add(lathe(Mat(0x5c3818, 0x382010, 'stone'), [(5.8, 10.4), (0, 11)], 11))
    m.add(tube(Mat(0x489030, 0x2c6818), [(0, 10, 0), (0.6, 15, 0), (0, 20, 0.6)], 0.6, 6))
    for s in (-1, 1):
        m.add(loft(g, [((0, 12, 0), 0.4, 0.2), ((s * 4, 15.4, 0.6), 1.9, 0.3), ((s * 8, 15.2, 1), 0, 0)], 6))
    for k in range(7):
        a = tau * k / 7
        m.add(ball(Mat(0xf05080, 0xb82858, 'feather'), (2.6, 1.0, 1.7), 8, 5), (3.6 * cos(a), 21 + 3.6 * sin(a), 1.4), (90, 0, 0), (1, 1, 1))
    m.add(ball(Mat(0xffd040, 0xd89018, shine=0x404040), (2.2, 2.2, 1.4), 9, 6), (0, 21, 1.8))
    return m


def grand_piano():
    """...a grand piano, 84 wide, 62 tall with its lid up, its keys toward +z, standing at the origin"""
    b = Mat(0x282430, 0x100c14, shine=0x707080)
    g = Mat(0xd8a838, 0x906818, 'worn', shine=0x807050)
    out = [(-36, 14), (36, 14), (36, -2), (28, -18), (12, -24), (4, -34), (-10, -42), (-26, -42), (-36, -32)]
    case = Mesh().add(plate(b, [(x, -z) for x, z in out], 13, 1.4), (0, 0, 0), (-90, 0, 0))
    m = Mesh().add(case, (0, 28, 0))
    # Strings and the frame under the lid
    inner = [(x * 0.92, z * 0.9 - 1) for x, z in out if z < 10] + [(33, 4), (-33, 4)]
    inner = [(-33, 4), (33, 4), (33, -3), (26, -17), (11, -22.4), (3, -32), (-10, -39.6), (-25, -39.6), (-33, -31)]
    m.add(plate(g, [(x, -z) for x, z in inner], 0.8), (0, 34.6, 0), (-90, 0, 0))
    lid = Mesh().add(plate(b, [(x + 36, -z) for x, z in out[2:] + [(-36, 2), (36, 2)]], 1.6, 0.3), (0, 0, 0), (-90, 0, 0))
    m.add(lid, (-36, 35.6, 0), (0, 0, 38))
    m.add(tube(g, [(20, 34, -8), (13, 70, -8)], 0.7, 6))
    # Keys
    m.add(box(Mat(0xfffcf4, 0xd0c8b8, shine=0x303030), 64, 2, 9, 0.3), (0, 31.6, 17.6))
    m.add(box(b, 70, 3, 11, 0.6), (0, 28.6, 17))
    for x in (-34.5, 34.5):
        m.add(box(b, 5, 7, 12, 1), (x, 31.4, 16.6))
    for k in range(19):
        if k % 7 not in (2, 6):
            m.add(box(BLACK, 1.8, 1.4, 5.4), (-30 + 3.35 * k, 33.1, 15.6))
    m.add(box(b, 44, 10, 1.4, 0.3), (0, 39, 8), (-14, 0, 0))
    m.add(box(Mat(0xf8f4e8, 0xd0c8b0), 16, 9, 0.6), (0, 40, 9.0), (-14, 0, 0))
    # Legs
    for x, z in ((-30, 8), (30, 8), (-18, -34)):
        m.add(lathe(b, [(1.6, 0), (2.0, 4), (3.2, 14), (4.6, 24)], 9), (x, 0, z))
        m.add(ball(g, 2.0, 8, 5), (x, 1.6, z))
    return m


def toast():
    """Toast Cat: a slice of toast 46 wide, 40 tall and 13 thick, its middle at the origin, facing +z, butter on both sides"""
    crust, bread = Mat(0xb87030, 0x7c4414, 'clay'), Mat(0xf0c880, 0xd09848, 'clay')
    out = [(-19, -20), (19, -20), (20.6, -18), (20.6, 3), (23, 8), (22.6, 14), (18.6, 18.6), (10, 20.4), (0, 21), (-10, 20.4), (-18.6, 18.6), (-22.6, 14), (-23, 8), (-20.6, 3), (-20.6, -18)]
    m = plate(crust, out, 13, 2.2, uv=0.05)
    m.add(plate(bread, [(x * 0.86, y * 0.86) for x, y in out], 13.8, 0.6, uv=0.04))
    for s in (-1, 1):
        m.add(blob(Mat(0xffe860, 0xe8b820, shine=0x606050), [(-5, 3, 6.4 * s, 5.6), (3, 5, 6.4 * s, 5.4), (1, -4, 6.4 * s, 5)], 14, 8, mid=(0, 1, 6.4 * s)).bend(lambda x, y, z, s=s: (x, y, 6.6 * s + (z - 6.4 * s) * 0.32)))
        m.add(box(Mat(0xfff0a0, 0xe8c040, shine=0x505040), 7, 7, 3, 0.8), (-1, 1, 8.2 * s), (0, 0, 20))
    return m


def rainbow_piece():
    """...and 10 of its rainbow along x, 36 tall and 3 thick, its middle at the origin: six round bands, each lighter along its middle"""
    m = Mesh()
    cols = ((0xf83434, 0xff5c50), (0xff8c18, 0xffa840), (0xffdc28, 0xfff068), (0x38d040, 0x6ce868), (0x3090ff, 0x60b0ff), (0x9848f8, 0xb870ff))
    for k, (c, l) in enumerate(cols):
        y = 15 - 6 * k
        for s in (1, -1):
            side = [(-3.02, 1.5, c), (-1.5, 1.8, c), (1.5, 1.8, l), (3.02, 1.5, c)]
            for (ya, za, _), (yb, zb, col) in zip(side, side[1:]):
                paint = Mat(l if abs(ya + yb) < 0.1 else c, glow=True)
                q = [((-5.2 * s, y + ya, za * s), (0, 0)), ((5.2 * s, y + ya, za * s), (0, 0)), ((5.2 * s, y + yb, zb * s), (0, 0)), ((-5.2 * s, y + yb, zb * s), (0, 0))]
                m.quad(paint, *q)
    for y, c in ((18.02, 0xff3c3c), (-18.02, 0xa050f8)):
        q = [((-5.2, y, 1.2), (0, 0)), ((5.2, y, 1.2), (0, 0)), ((5.2, y, -1.2), (0, 0)), ((-5.2, y, -1.2), (0, 0))]
        m.quad(Mat(c, glow=True), *(q if y > 0 else q[::-1]))
    return m


def hot_pepper():
    """Ghost Pepper Challenge: a pepper 32 long, hanging from its stalk at the origin, its tip curling toward +x; the color given: its skin"""
    skin = Mat(None, shine=0x909090)
    line = [((0, -1, 0), 4.0, 4.0), ((0, -3, 0), 6.6, 6.6), ((-0.4, -9, 0), 7.2, 7.0), ((-0.2, -16, 0), 5.8, 5.8), ((1.4, -23, 0), 3.8, 3.8), ((5.0, -29, 0), 1.8, 1.8), ((9.0, -31.6, 0), 0, 0)]
    m = loft(skin, line, 15, up=(0, 0, 1), shape=lambda a, i: 1 + 0.08 * cos(4 * a), closed=(True, False))
    g = Mat(0x58a038, 0x2c6018, 'veins')
    m.add(lathe(g, [(5.6, -3.4), (4.4, -1.0), (1.6, 0.6), (1.1, 1)], 12, lambda a, i: 1 + (0.24 * cos(5 * a) if i == 0 else 0)))
    m.add(tube(g, [(0, 0, 0), (0.4, 4, 0), (2.4, 7.4, 0)], [1.2, 1.0, 1.3], 7, closed=(False, True)))
    return m


def red_button():
    """Do Not Press: its console, 46 across and 16 tall, on y 0: striped steel, bolts; the cap goes on at (0, 14, 0)"""
    m = lathe(Mat(0x9098a0, 0x50545c, 'worn', shine=0x404048), [(23, 0), (22.4, 3), (19.6, 12), (18.4, 14), (15, 14.4)], 20, uv=(5, 1))
    m.add(lathe(Mat(0xf8d030, 0x201c18, 'stripe'), [(22.0, 4.4), (20.4, 10.2)], 20, uv=(7, 1)).bend(lambda x, y, z: (x * 1.02, y, z * 1.02)))
    m.add(torus(CHROME, 15.4, 1.5, 20, 7), (0, 14.4, 0))
    m.add(lathe(BLACK, [(15, 13.4), (0, 13.4)], 16))
    for k in range(6):
        a = tau * k / 6
        m.add(ball(IRON, 1.4, 7, 4), (17.4 * cos(a) * 1.05, 14.2, 17.4 * sin(a) * 1.05))
    return m


def button_cap():
    """...a red button 27 across and 9 high, its underside at the origin, worn in the middle by thumbs; the color given: it"""
    c = Mat(None, shine=0xb0a0a0)
    return lathe(c, [(13.4, 0), (13.8, 0.6), (13.8, 3.2), (13.3, 4.9), (12.0, 6.7), (9.8, 8.1), (7.2, 8.8), (5.4, 8.7), (3.4, 8.3), (0, 8.1)], 26)


def press_sign():
    """...the sign beside it: DO NOT PRESS, as the pickets"""
    return picket('press')


def butter_wing():
    """Butterfly Effect: a right wing (+x) lying flat, 8 long, its root at the origin; the color given: it"""
    c = Mat(None, 0x181018, 'panes', two=True)
    m = Mesh()
    m.add(wing(c, 176, 104, 9.6, 8, 5, 0.5, 0.03, (0.15, 0.3, 0.45, 0.6, 0.75)))
    m.add(wing(c, 98, 28, 7.2, 8, 5, 0.3, 0.05, (0.25, 0.45, 0.65)), (0, -0.12, 0))
    return m


def butter_body():
    """...its body, 7 long, facing -z at the origin: furry, ringed, eyes, feelers with knobs"""
    fur_, ring = Mat(0x5c4848, 0x181014, 'fur'), Mat(0x3c2c30, 0xe0a840, 'bands')
    m = loft(ring, [((0, 0.1, 4.6), 0, 0), ((0, 0.1, 4.0), 0.5, 0.5), ((0, 0, 2.6), 0.78, 0.78), ((0, 0, 0.9), 0.7, 0.72)], 8, uv=(1, 2))
    m.add(loft(fur_, [((0, 0, 1.2), 0.5, 0.5), ((0, 0.05, 0.4), 1.0, 1.05), ((0, 0.15, -1.0), 1.12, 1.15), ((0, 0.2, -2.0), 0.6, 0.6)], 9, uv=(2, 1)))
    m.add(loft(fur_, [((0, 0.25, -1.9), 0.5, 0.5), ((0, 0.3, -2.5), 0.85, 0.82), ((0, 0.3, -3.2), 0.78, 0.74), ((0, 0.2, -3.8), 0, 0)], 8, uv=(2, 1)))
    for s in (-1, 1):
        m.add(ball(Mat(0x181420, shine=0x8088a8), (0.42, 0.5, 0.45), 8, 5), (0.62 * s, 0.45, -3.0))
        m.add(tube(BLACK, [(0.3 * s, 0.8, -3.1), (0.7 * s, 1.5, -4.0), (1.2 * s, 1.9, -5.0), (1.9 * s, 1.9, -5.9)], [0.13, 0.09, 0.09, 0.1], 4))
        m.add(ball(Mat(0xf0b840), 0.24, 6, 4), (1.95 * s, 1.9, -6.0))
    return m


def tyrant_body():
    """Tyrant: a huge man in a long coat, gloves and a hat, facing +z, 96 tall over y 0; arms go on at (+-17, 74, 0), legs at (+-7, 40, 0)"""
    coat, dark = Mat(0x4c5444, 0x20261c, 'cloth'), Mat(0x343a30, 0x141810, 'cloth')
    skin = Mat(0xa8a49c, 0x66605c, 'clay')
    m = loft(coat, [((0, 14, -1), 17, 13), ((0, 24, 0), 16, 12), ((0, 40, 0), 14, 11), ((0, 50, 0), 14.4, 11), ((0, 64, 0), 18, 12.4), ((0, 73, 0), 19, 12), ((0, 79, 0), 12, 9), ((0, 82, 0), 6, 6)], 16, up=(0, 0, 1), uv=(5, 4), shape=lambda a, i: 1 + (0.05 * cos(7 * a) if i < 2 else 0))
    # The coat's front, its buttons, belt and collar
    m.add(loft(dark, [((0, 13.6, 11.6), 1.6, 1.4), ((0, 40, 10.8), 1.2, 1.0), ((0, 64, 11.8), 1.6, 1.4), ((0, 76, 9.4), 1.2, 1.0)], 6, up=(0, 0, 1), uv=(1, 4)))
    for s in (-1, 1):
        m.add(loft(dark, [((s * 2, 62, 12.6), 1, 1), ((s * 6.4, 73, 11.4), 5, 1.2), ((s * 7, 81, 6), 4, 1.4), ((s * 5, 84.6, 2), 2.4, 1.2)], 7, up=(0, 0, 1), uv=(1, 1)))
        for y in (47, 55):
            m.add(ball(BRASS, 1.2, 7, 4), (s * 5, y, 11.4))
        # Shoulders
        m.add(ball(coat, (8.4, 6.6, 8.4), 10, 6, uv=(2, 1)), (s * 15, 74, 0))
    m.add(lathe(Mat(0x2c1c10, 0x140c08, shine=0x504030), [(14.6, 41.6), (14.9, 45.4)], 18).bend(lambda x, y, z: (x, y, z * 0.8)))
    m.add(box(BRASS, 5.4, 4.8, 1.4, 0.5), (0, 43.5, 12))
    # The head: gray, a hard jaw, eyes with no color
    m.add(loft(skin, [((0, 80, 0), 5, 5), ((0, 83.6, 1.6), 5.6, 5.6), ((0, 87, 1.6), 5.8, 6.2), ((0, 92, 0.8), 5.6, 6.0), ((0, 95, 0), 5, 5.4)], 13, up=(0, 0, 1), uv=(2, 1), closed=(True, True)))
    m.add(box(skin, 7.4, 3.4, 3, 1.1, uv=0.1), (0, 83.4, 5.8))
    m.add(box(skin, 9, 1.6, 2.4, 0.6, uv=0.1), (0, 90.2, 6.2), (12, 0, 0))
    m.add(loft(skin, [((0, 90, 6.6), 1.0, 0.8), ((0, 86.8, 8.6), 1.5, 1.0), ((0, 86.2, 7.2), 0.9, 0.6)], 6, up=(0, 0, 1)))
    m.add(box(Mat(0x4c3030), 4.6, 0.6, 0.6), (0, 84.2, 7.4))
    for s in (-1, 1):
        m.add(ball(Mat(0xf0f0e0, glow=True), (1.2, 0.8, 0.7), 7, 5), (s * 2.5, 88.6, 7.0))
        m.add(ball(skin, (1.2, 2, 1.5), 6, 4), (s * 6, 87.6, 0.6))
    # The hat
    hat = Mat(0x30342c, 0x141610, 'cloth')
    m.add(lathe(hat, [(5, 91.8), (10.6, 92), (11.4, 92.8), (10.4, 93.4), (6.8, 93.8), (6.6, 97), (5.8, 100.4), (3, 101), (0, 100)], 16, uv=(3, 2)).bend(lambda x, y, z: (x, y + 0.012 * x * x, z * 1.08)))
    m.add(lathe(BLACK, [(6.95, 93.9), (6.85, 95.8)], 16).bend(lambda x, y, z: (x, y, z * 1.08)))
    return m


def tyrant_arm():
    """...an arm, from its shoulder at the origin down to a gloved fist 42 lower"""
    coat, glove = Mat(0x4c5444, 0x20261c, 'cloth'), Mat(0x302824, 0x14100c, shine=0x504840)
    m = loft(coat, [((0, 4, 0), 5, 5), ((0, -2, 0), 6.4, 6.4), ((0, -14, 0.4), 6.0, 6.0), ((0, -26, 1.4), 5.6, 5.8), ((0, -32, 2), 6.4, 6.4)], 11, up=(0, 0, 1), uv=(3, 3))
    m.add(blob(glove, [(0, -35, 2.2, 4.8), (0, -39, 3.2, 5.6), (1.6, -42, 4.2, 4.4), (-1.6, -42, 4.2, 4.4)], 12, 8, mid=(0, -38, 3)))
    for k in range(4):
        m.add(ball(glove, (1.6, 2.4, 2.2), 7, 5), (-4.2 + 2.8 * k, -43, 7.2))
    m.add(ball(glove, (1.7, 3, 1.9), 7, 5), (0, -38.4, 8.4), (30, 0, 0))
    return m


def tyrant_leg():
    """...a leg, from its hip at the origin down to a boot 40 lower"""
    m = loft(Mat(0x343a40, 0x181c20, 'cloth'), [((0, 3, 0), 6, 6), ((0, -10, 0), 6.4, 6.6), ((0, -28, 0), 5.2, 5.4)], 10, up=(0, 0, 1), uv=(2, 3))
    b = Mat(0x241c18, 0x0c0808, shine=0x484038)
    m.add(loft(b, [((0, -24, 0), 6.4, 6.6), ((0, -34, 0.4), 5.8, 6.4), ((0, -39.8, 1.4), 6.2, 8)], 11, up=(0, 0, 1)))
    m.add(ball(b, (6.2, 4.6, 8.4), 11, 7), (0, -36.4, 6.6))
    m.add(box(BLACK, 12.4, 2, 21, 0.6), (0, -39.4, 3.6))
    return m


def owl_body():
    """Night Shift: a clockwork owl, a stage prop gone bad, facing +z, 58 tall to its neck, standing at the origin"""
    wood, dark = Mat(0x7c5434, 0x3c2410, 'wood'), Mat(0x503420, 0x281408, 'wood')
    belly = Mat(0xc8a870, 0x7c5c30, 'feather')
    m = loft(wood, [((0, 8, 0), 12, 11), ((0, 16, 0), 19, 16), ((0, 30, 0), 21, 17.4), ((0, 44, 0), 18, 15), ((0, 56, 0), 11, 10)], 15, up=(0, 0, 1), uv=(5, 3), closed=(True, True))
    m.add(ball(belly, (14.6, 18, 8), 12, 8, uv=(4, 3)), (0, 28, 11.6))
    # A panel hanging open: gears
    m.add(lathe(BLACK, [(7.4, 0), (0, 0)], 14), (4, 34, 19.0), (84, 0, 0))
    for x, y, r in ((2, 36, 4.2), (7.6, 32, 3.2)):
        m.add(torus(BRASS, r * 0.8, r * 0.26, 10, 5), (x, y, 19.4), (90, 0, 0))
        for k in range(8):
            a = tau * k / 8
            m.add(box(BRASS, 1.1, 1.1, 1.2), (x + r * 1.06 * cos(a), y + r * 1.06 * sin(a), 19.4), (0, 0, 45 * k))
    m.add(box(dark, 12, 14, 1.4, 0.4, uv=0.08), (13.4, 26.4, 18), (10, 46, -14))
    # Wings of planks, one off its nail
    for s, drop in ((-1, 0), (1, 13)):
        for k in range(4):
            m.add(box(dark if k & 1 else wood, 3, 30 - 4 * k, 7, 0.6, uv=0.07), (s * (21 + 0.6 * k), 31 - 3 * k - drop, 5 - 5.4 * k), (6 * k - 6, 0, s * (6 + drop)))
    # Feet
    for s in (-1, 1):
        m.add(tube(IRON, [(s * 7, 12, 0), (s * 8, 2.4, 2)], 1.9, 8))
        for a in (-0.5, 0, 0.5):
            m.add(loft(IRON, [((s * 8, 2.4, 2), 1.8, 1.8), ((s * 8 + 6 * sin(a), 2.2, 9), 1.5, 1.5), ((s * 8 + 9 * sin(a), 0, 15), 0, 0)], 6))
    return m


def owl_head():
    """...its head, 44 wide, facing +z, its neck at the origin: one eye wide, one hanging by a wire, teeth where an owl has none"""
    wood, dark = Mat(0x7c5434, 0x3c2410, 'wood'), Mat(0x503420, 0x281408, 'wood')
    face = Mat(0xc8a870, 0x7c5c30, 'feather')
    m = Mesh().add(ball(wood, (21, 17, 17), 15, 10, uv=(5, 3)), (0, 15, 0))
    for s in (-1, 1):
        m.add(loft(dark, [((s * 11, 26, 2), 6, 3.4), ((s * 16, 36, 3), 3.6, 2.4), ((s * 22, 44, 1), 0, 0)], 8, up=(0, 0, 1), uv=(1, 1)))
        m.add(ball(face, (10.4, 10.4, 4.4), 12, 6, uv=(5, 1)), (s * 9.4, 17, 12.6), (0, s * 16, 0))
    # The good eye...
    m.add(ball(Mat(0x181010), (7.4, 7.4, 3), 11, 5), (-9.6, 17, 15.2), (0, -16, 0))
    m.add(ball(Mat(0xffc830, glow=True), (5.4, 5.4, 2.6), 11, 5), (-9.8, 17, 16.6), (0, -16, 0))
    m.add(ball(BLACK, (1.8, 4.4, 1.4), 8, 5), (-10.4, 17, 18.6))
    # ...and the other one
    m.add(ball(Mat(0x181010), (7.4, 7.4, 3), 11, 5), (9.6, 17, 15.2), (0, 16, 0))
    m.add(tube(Mat(0xc03020, 0x601008), [(9.6, 17, 16), (11, 14, 21), (12, 8, 22)], 0.7, 5))
    m.add(tube(Mat(0x3060b0, 0x103060), [(8.6, 16, 16), (12.6, 13, 20), (12.4, 8, 22)], 0.6, 5))
    m.add(ball(Mat(0xfff8e0, 0xc8b890, shine=0x606060), 4.8, 11, 8), (12.2, 4, 22.4))
    m.add(ball(Mat(0xc02818, glow=True), (2.0, 2.0, 1.2), 8, 4), (12.6, 3.4, 26.8))
    # Beak, jaw, teeth
    beak = Mat(0xd0a040, 0x785010, 'worn')
    m.add(loft(beak, [((0, 15, 15), 4.4, 3.4), ((0, 11, 21), 3.4, 3.0), ((0, 5.6, 23), 0, 0)], 8, up=(0, 0, 1), uv=(1, 1)))
    m.add(loft(dark, [((0, 3, 8), 12, 4), ((0, -2, 13), 10.4, 3.4), ((0, -3.6, 18), 6, 2.0)], 9, up=(0, 1, 0), uv=(2, 1), closed=(False, True)))
    m.add(ball(Mat(0x200808), (11, 3.4, 7), 11, 6), (0, 2.6, 11))
    for k in range(9):
        a = -1.15 + 2.3 * k / 8
        for y, up in ((-0.6, 1), (6.4, -1)):
            m.add(loft(Mat(0xf8f0d8, 0xc0b088), [((10.6 * sin(a), y, 9 + 8.6 * cos(a)), 1.3, 0.9), ((10.2 * sin(a), y + 4.4 * up, 9.4 + 8.4 * cos(a)), 0, 0)], 5, up=(0, 0, 1)))
    return m


def maze_ghost():
    """Power Pellet: a round-headed ghost, 34 tall, 28 wide, its frayed hem at the origin; the color given: it"""
    c = Mat(None, shine=0x707070, two=True)
    n = 28
    hem = lambda u: 3.4 * abs(((u * 7) % 1) - 0.5) * 2
    def f(u, v):
        a = tau * u
        if v < 0.5:
            t = v / 0.5
            r, y = 13.6 + 0.8 * (1 - t) * cos(7 * a), mix(hem(u), 20, t)
        else:
            t = (v - 0.5) / 0.5 * pi / 2
            r, y = 13.6 * cos(t), 20 + 14 * sin(t)
        return (r * cos(a), y, r * sin(a))
    m = sheet(c, f, n, 10, (3, 2))
    return m


def ghost_eyes():
    """...its eyes, over the same origin, looking to +z"""
    m = Mesh()
    for s in (-1, 1):
        q = ball(Mat(0xffffff, shine=0x101018), (4.4, 5.6, 3), 14, 8)
        q.add(dome(Mat(0x2858f0), 2.5, 2.9, 1.0, 14), (0.2 * -s, -0.7, 2.62))
        q.add(dome(Mat(0x101848), 1.5, 1.8, 0.8, 10), (0.2 * -s, -0.7, 3.2))
        q.add(dome(Mat(0xffffff, glow=True), 0.75, 0.85, 0.4, 7), (0.9, 0.7, 3.66))
        q.add(dome(Mat(0xa8c8ff, glow=True), 0.4, 0.45, 0.3, 6), (-0.9, -1.9, 3.5))
        m.add(q, (s * 5.4, 22, 11), (0, s * 20, 0))
    return m


def ghost_fright():
    """...and when it is afraid: two small eyes that look every way and a crooked mouth"""
    p = Mat(0xffe4c8, glow=True)
    m = Mesh()
    for s in (-1, 1):
        m.add(dome(p, 2.2, 2.4, 0.9, 10), (s * 4.6, 23, 12.4), (0, s * 16, 0))
        m.add(dome(Mat(0x3040c0, glow=True), 0.75, 0.8, 0.4, 7), (s * 4.6 + 0.6, 22.6 + 0.8 * s, 13.2), (0, s * 16, 0))
        m.add(tube(p, [(s * 2.2, 27.8, 12.0), (s * 4.6, 28.2, 11.6), (s * 7.2, 26.4, 10.8)], [0.3, 0.55, 0.3], 5, closed=(True, True)))
    q = []
    for k in range(13):
        x = -7.8 + 1.3 * k
        q.append((x, (13, 14.6, 15.7, 14.6)[k % 4], (14.6 ** 2 - (x * 0.95) ** 2) ** 0.5 - 0.1))
    m.add(tube(p, q, 0.72, 7, closed=(True, True)))
    return m


def big_slingshot():
    """Angry Cuccos: a slingshot 104 tall, cut from a forked tree, facing +z, standing at the origin; its band is tied on at (+-22, 92, 0)"""
    w, in_ = Mat(0x9c6838, 0x543014, 'wood'), Mat(0xe8c890, 0xb08850, 'wood')
    m = loft(w, [((0, -6, 0), 11, 11), ((0, 8, 0), 8.4, 8.4), ((0, 34, 0), 7.6, 7.6), ((0, 48, 0), 9, 8)], 12, up=(0, 0, 1), uv=(3, 4))
    for s in (-1, 1):
        m.add(tube(w, [(s * 1, 42, 0), (s * 9, 54, 0), (s * 18, 68, 0), (s * 22, 84, 0), (s * 23, 101, 0)], [8, 7, 6, 5.2, 4.8], 11, uv=(3, 3)))
        m.add(lathe(in_, [(4.9, 0), (0, 0.8)], 11), (s * 23, 101, 0))
        for y in (89, 91.6, 94.2):
            m.add(torus(Mat(0xc8402c, 0x701c10), 5.4, 1.4, 12, 5), (s * 22.4, y, 0))
    # A cut branch, roots, moss
    m.add(tube(w, [(4, 26, 2), (12, 31, 5)], [3.6, 3.0], 8))
    m.add(lathe(in_, [(3.0, 0), (0, 0.4)], 8), (12, 31, 5), (24, 0, -58))
    for a in (0.6, 2.0, 3.4, 5.2):
        m.add(tube(w, [(5 * cos(a), 7, 5 * sin(a)), (12 * cos(a), 1.6, 12 * sin(a)), (19 * cos(a), -3, 19 * sin(a))], [4.4, 3.2, 1.4], 7))
    m.add(blob(Mat(0x68a030, 0x386010, 'cloth'), [(-6, 46, 4, 4.6), (-2, 49, 6, 4.0), (3, 47, 5, 3.6)], 12, 7, mid=(-1, 47, 4)))
    return m


def bone_fire():
    """Bonfire: a mound of ash and bones with a ring of stones, 52 across, a twisted old sword stuck in it, 48 tall, at the origin"""
    ash, bone = Mat(0x787068, 0x38302c, 'stone'), Mat(0xe8dcc0, 0xa09070, 'clay')
    m = lathe(ash, [(21, -1), (17, 2.4), (11, 5.6), (5, 7.6), (0, 8.2)], 13, lambda a, i: 1 + 0.12 * cos(5 * a + i * 2), uv=(5, 2))
    m.add(lathe(Mat(0xff7020, 0x702008, 'veins', glow=True), [(9, 6.8), (4, 8.6), (0, 9)], 10, lambda a, i: 1 + 0.2 * cos(4 * a + 1), uv=(2, 1)))
    for k in range(10):
        a = tau * k / 10
        s = 1 + 0.3 * sin(k * 5)
        m.add(ball(Mat(0x908880, 0x4c4440, 'stone'), (6.0 * s, 4 * s, 4.6 * s), 6, 4, uv=(1, 1)), (22.6 * cos(a), 1.6, 22.6 * sin(a)), (0, 57 * k, 9 * k))
    for a, r, tip in ((0.3, 12, 20), (1.4, 10, 40), (2.6, 13, 10), (5.1, 12, 16)):
        rot = (0, -math.degrees(a), tip)
        b = tube(bone, [(-6, 0, 0), (0, 0, 0), (6, 0, 0)], [1.3, 0.9, 1.3], 5)
        for x in (-6, 6):
            b.add(ball(bone, 1.8, 5, 3), (x, 0, 0.9)).add(ball(bone, 1.8, 5, 3), (x, 0, -0.9))
        m.add(b, (r * cos(a), 5.6, r * sin(a)), rot)
    skull = ball(bone, (4, 3.8, 4.6), 9, 6)
    for s in (-1, 1):
        skull.add(ball(BLACK, (1.2, 1.4, 1), 6, 3), (s * 1.7, 0.2, 3.9))
    m.add(skull, (-9, 8, 9), (-10, -30, 14))
    # The sword: spiraling, rust red at its root
    blade, rust = Mat(0x808890, 0x3c4048, 'worn', shine=0x505058), Mat(0xb05830, 0x502010, 'worn')
    def twist(u, v):
        a = v * 7.0
        x, z = 2.6 * cos(tau * u), 0.9 * sin(tau * u)
        return (x * cos(a) - z * sin(a), 6 + 28 * v, -(x * sin(a) + z * cos(a)))
    m.add(sheet(blade, twist, 6, 10, (2, 4)))
    m.add(tube(rust, [(-8, 35.4, 0), (-4, 34.2, 0), (4, 34.2, 0), (8, 35.4, 0)], [1.0, 1.4, 1.4, 1.0], 6, closed=(True, True)))
    m.add(tube(Mat(0x5c3420, 0x1c0c08, 'worn'), [(0, 34.6, 0), (0, 44, 0)], 1.2, 6, uv=(1, 5)))
    m.add(ball(rust, 2.1, 7, 5), (0, 45.6, 0))
    return m


def tall_torch():
    """Sanity Meter: a torch on a stand, 58 tall at the origin; its fire goes on at (0, 56, 0)"""
    i, w = Mat(0x605c60, 0x28242c, 'worn', shine=0x404048), Mat(0x9c6838, 0x543014, 'wood')
    m = tube(w, [(0, 3, 0), (0, 46, 0)], 2.0, 9, uv=(1, 5))
    for k in range(3):
        a = tau * k / 3
        m.add(tube(i, [(0, 10, 0), (6 * cos(a), 6.4, 6 * sin(a)), (12 * cos(a), 0.6, 12 * sin(a))], [1.6, 1.4, 1.2], 7, closed=(False, True)))
    for y in (12, 30, 44):
        m.add(lathe(i, [(2.2, 0), (2.9, 0.4), (2.9, 2.2), (2.2, 2.6)], 10), (0, y, 0))
    m.add(lathe(i, [(2.0, 44), (4.6, 47), (7.4, 52), (8.2, 55), (7.2, 55.2), (6.4, 53)], 13, uv=(3, 1)))
    m.add(lathe(Mat(0xff8030, 0x702008, 'veins', glow=True), [(7, 53.4), (0, 54.6)], 11))
    for k in range(6):
        a = tau * k / 6
        m.add(loft(i, [((8 * cos(a), 54, 8 * sin(a)), 0.9, 0.9), ((9.2 * cos(a), 58, 9.2 * sin(a)), 0, 0)], 5, up=(0, 0, 1)))
    return m


def scare_face():
    """...and what isn't there: a pale face, 30 across, facing +z, its middle at the origin: long hair, hollow eyes, a mouth far too wide"""
    skin, dark = Mat(0xd8dcd0, 0x687068, 'clay'), Mat(0x100808)
    hair = Mat(0x201c24, 0x08060c, 'hair', two=True)
    m = ball(skin, (12.6, 17.6, 10), 17, 12, uv=(3, 2), shape=None)
    m.bend(lambda x, y, z: (x * (1 - 0.012 * max(0, -y)), y * (1.12 if y < 0 else 1), z))
    for s in (-1, 1):
        m.add(ball(dark, (4.2, 5.0, 3), 11, 7), (s * 5.0, 3.6, 7.6), (0, s * 14, s * -10))
        m.add(ball(Mat(0xffffff, glow=True), 0.9, 6, 4), (s * 4.8, 3.0, 10.4))
        # What ran down from them
        m.add(loft(Mat(0x401010, 0x200404), [((s * 4.8, 0, 9.0), 0.9, 0.5), ((s * 5.2, -6, 8.4), 0.6, 0.5), ((s * 5.0, -11, 7.4), 0, 0)], 5, up=(0, 0, 1)))
    m.add(ball(dark, (6.6, 6.4, 3.4), 13, 8), (0, -9.4, 6.8), (-14, 0, 0))
    for k in range(7):
        a = -1.1 + 2.2 * k / 6
        for y, up, l in ((-4.4, -1, 3.2), (-14.6, 1, 2.8)):
            m.add(loft(Mat(0xe8e0b8, 0x988c60), [((5.6 * sin(a), y - 0.6 * up * (1 - cos(a)) * 4, 6.4 + 3.4 * cos(a)), 0.9, 0.6), ((5.3 * sin(a), y + up * l, 6.8 + 3.2 * cos(a)), 0, 0)], 4, up=(0, 0, 1)))
    m.add(loft(skin, [((0, 4, 9.2), 1.2, 1.0), ((0, -1, 11.2), 1.7, 1.2), ((0, -2.4, 9.8), 1.2, 0.6)], 7, up=(0, 0, 1)))
    # Hair in strands down both sides, over the brow
    for k in range(21):
        a = -pi + tau * k / 21
        x, z = 13.6 * sin(a), 10.4 * cos(a)
        long = 26 + 9 * sin(k * 3.1)
        if abs(a) < 0.75:
            long = 7 + 3 * sin(k * 5)
        m.add(loft(hair, [((x * 0.3, 19, z * 0.3), 2.4, 1.6), ((x * 0.95, 13, z * 0.95), 3.2, 1.2), ((x * 1.1, 4, z * 1.02), 2.8, 1.0), ((x * 1.12 + sin(k * 2), 13 - long, z * 0.9), 0, 0)], 4, uv=(1, 2)))
    return m


def silence_sign():
    """Library Rules: a sign on a stick, its board 40 up facing +z: SILENCE"""
    return picket('silence')


def soul_heart():
    """Soul Chain: a heart 10 across, its middle at the origin, facing +z, round all over; the color given: it"""
    n = 26

    def rim(u):
        t = tau * u
        return 0.31 * 16 * sin(t) ** 3, 0.31 * (13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t)) + 0.6
    m = Mesh()
    line = [0, 0.4, 0.72, 0.92, 1.0]
    for s in (1, -1):
        def f(u, v, s=s):
            w = line[int(round(v * 4))]
            x, y = rim(u)
            return x * w, 0.7 + (y - 0.7) * w, s * 2.5 * (1 - w ** 2.6) ** 0.62
        q = sheet(Mat(None, shine=0xffc0d0), f, n, 4)
        m.tris += [(mt, 0, c) for mt, _, c in (q if s < 0 else q.flip()).tris]
    m.add(torus(GOLD, 0.7, 0.22, 10, 5), (0, 3.7, 0), (90, 0, 0))
    return m


def idol():
    """Cursed Idol: a squat golden idol 22 tall, standing at the origin, facing +z: a wide grin, ruby eyes, hands on its belly"""
    g = Mat(0xd89818, 0x8c5808, 'worn', shine=0xffe080)
    m = lathe(g, [(6.4, 0), (6.8, 0.8), (6.8, 2.2), (5.6, 3.2), (4.4, 3.4)], 13)
    m.add(loft(g, [((0, 2.6, 0), 5.0, 4.2), ((0, 5, 0.4), 6.0, 5.2), ((0, 8, 0.2), 5.0, 4.2), ((0, 10.4, 0), 3.6, 3.2)], 11, up=(0, 0, 1), uv=(3, 1), closed=(True, False)))
    # The head, half of it
    m.add(loft(g, [((0, 9.2, 0.2), 5.0, 4.2), ((0, 11, 0.4), 6.8, 5.2), ((0, 14, 0.4), 7.2, 5.4), ((0, 17.4, 0), 6.4, 5.0), ((0, 19.2, 0), 4.6, 3.8)], 12, up=(0, 0, 1), closed=(True, False)))
    m.add(lathe(g, [(5.0, 18.6), (5.6, 19.4), (4.0, 20.2), (1.8, 21.6), (0, 23)], 11))
    for k in range(5):
        a = tau * (k - 2) / 11
        m.add(ball(Mat(0x30c8b0, shine=0xb0fff0), 0.8, 5, 2), (5.4 * sin(a), 19.3, 5.2 * cos(a) * 0.86))
    # The grin: teeth and all
    m.add(loft(Mat(0x381004), [((-4.6, 13.2, 4.6), 0, 0), ((-3.4, 12.2, 5.2), 1.3, 0.7), ((0, 11.6, 5.7), 1.9, 0.7), ((3.4, 12.2, 5.2), 1.3, 0.7), ((4.6, 13.2, 4.6), 0, 0)], 7))
    for k in range(5):
        x = -2.8 + 1.4 * k
        m.add(box(Mat(0xfff4d0), 1.15, 1.3, 0.5), (x, 12.55 - 0.045 * (9 - x * x), 6.35 - 0.05 * x * x))
        m.add(box(Mat(0xfff4d0), 1.15, 1.1, 0.5), (x, 11.05 - 0.045 * (9 - x * x) + 0.1, 6.3 - 0.05 * x * x))
    for s in (-1, 1):
        # Eyes in heavy lids, ears with rings, arms
        m.add(torus(g, 1.7, 0.55, 9, 4), (s * 2.9, 15.6, 5.0), (80, s * 22, 0))
        m.add(ball(Mat(0xe81830, shine=0xffa0a0, glow=False), (1.4, 1.4, 1.0), 7, 4), (s * 2.9, 15.6, 5.2), (0, s * 22, 0))
        m.add(ball(BLACK, (0.35, 1.0, 0.4), 5, 3), (s * 3.05, 15.6, 6.1))
        m.add(loft(g, [((s * 1.0, 16.7, 5.9), 0.4, 0.4), ((s * 3, 17.9, 5.4), 0.7, 0.7), ((s * 5.2, 18.2, 3.6), 0.3, 0.3)], 5))
        m.add(ball(g, (1.1, 3.2, 1.9), 7, 4), (s * 7.4, 13.6, 0.2))
        m.add(torus(Mat(0xf8d060, shine=0xfff0b0), 1.3, 0.35, 8, 3), (s * 7.9, 9.8, 0.4), (90, 0, 0))
        m.add(tube(g, [(s * 4.4, 9.2, 1.0), (s * 6.8, 7.4, 2.4), (s * 5.2, 5.4, 4.6), (s * 2.0, 5.2, 5.6)], [1.5, 1.4, 1.2, 1.1], 6, closed=(True, True)))
        for k in range(3):
            m.add(ball(g, (0.5, 0.45, 0.8), 5, 2), (s * (1.4 - 0.1 * k), 4.6 + 0.8 * k, 6.1))
        m.add(ball(g, (2.2, 1.1, 2.8), 7, 4), (s * 3.2, 3.2, 4.4))
    m.add(loft(g, [((0, 16.2, 5.6), 0.7, 0.5), ((0, 14.4, 6.8), 1.5, 0.9), ((0, 13.8, 6.0), 1.0, 0.4)], 7, up=(0, 0, 1), closed=(True, True)))
    return m


def pedestal():
    """...its pedestal, 30 tall and 34 across, on y 0, a dent on top for its foot"""
    s, d = Mat(0xa09884, 0x5c5444, 'stone'), Mat(0x807864, 0x403c30, 'stone')
    m = box(d, 34, 4, 34, 0.9, uv=0.05)
    m = Mesh().add(m, (0, 2, 0))
    m.add(box(s, 28, 4, 28, 0.9, uv=0.05), (0, 5.6, 0))
    m.add(loft(s, [((0, 7, 0), 11, 11), ((0, 9, 0), 9.4, 9.4), ((0, 22, 0), 8.6, 8.6), ((0, 24, 0), 11, 11)], 4, up=(1, 0, 1), uv=(5, 2)))
    m.add(box(s, 25, 3.4, 25, 0.8, uv=0.05), (0, 25.4, 0))
    m.add(lathe(d, [(9.4, 26.8), (9.2, 29.4), (8.2, 30), (7.2, 30), (6.8, 28.6), (0, 28.6)], 18, uv=(4, 1)))
    m.add(torus(GOLD, 8.7, 0.45, 20, 5), (0, 29.7, 0))
    # What goes on it, carved into each side
    e = Mat(0xf0c040, shine=0xfff0b0)
    for k in range(4):
        a = 90 * k
        c, n = cos(tau * k / 4), sin(tau * k / 4)
        for x, y, r in ((-2.2, 17.4, 1.1), (2.2, 17.4, 1.1)):
            m.add(ball(e, (r, r, 0.6), 8, 4), (x * c + 6.4 * n, y, -x * n + 6.4 * c), (0, a, 0))
        m.add(tube(e, [(-3.2 * c + 6.5 * n, 14.4, 3.2 * n + 6.5 * c), (-1.6 * c + 6.6 * n, 13.0, 1.6 * n + 6.6 * c), (1.6 * c + 6.6 * n, 13.0, -1.6 * n + 6.6 * c), (3.2 * c + 6.5 * n, 14.4, -3.2 * n + 6.5 * c)], 0.5, 5, closed=(True, True)))
    return m


def step_meter():
    """Pay per Step: a meter with a coin slot 7 wide, its back at the origin, facing +z, up +y, on a strap"""
    r = Mat(0xe03028, shine=0x905858)
    m = Mesh().add(plate(r, [(-3.5, -1.9), (-2.6, -2.8), (2.6, -2.8), (3.5, -1.9), (3.5, 1.4), (2.4, 2.8), (-2.4, 2.8), (-3.5, 1.4)], 3.0, 0.6), (0, 0, 1.4))
    m.add(plate(CHROME, [(-2.9, -0.35), (2.9, -0.35), (2.9, 2.0), (-2.9, 2.0)], 0.5, 0.18), (0, 0, 2.95))
    m.add(box(Mat(0x181c14), 5.2, 1.8, 0.2), (0, 0.84, 3.15))
    lit_ = Mat(0xffd040, glow=True)
    # Its digits, of lights: 0 2 5
    for x, on in ((-1.7, 'abcdef'), (0, 'abged'), (1.7, 'afgcd')):
        for c, (dx, dy, w, h) in {'a': (0, 0.62, 0.62, 0.16), 'g': (0, 0, 0.62, 0.16), 'd': (0, -0.62, 0.62, 0.16), 'b': (0.38, 0.31, 0.16, 0.5), 'c': (0.38, -0.31, 0.16, 0.5), 'f': (-0.38, 0.31, 0.16, 0.5), 'e': (-0.38, -0.31, 0.16, 0.5)}.items():
            if c in on:
                m.add(plate(lit_, [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], 0.1), (x + dx, 0.84 + dy, 3.28))
    m.add(plate(CHROME, [(-1.7, -0.7), (1.7, -0.7), (1.7, 0.7), (-1.7, 0.7)], 0.5, 0.2), (0, -1.5, 2.95))
    m.add(box(BLACK, 2.2, 0.36, 0.3), (0, -1.4, 3.12))
    m.both(lathe(BRASS, [(0.36, 0), (0.22, 0.2), (0, 0.24)], 7), (2.7, -1.7, 2.95), (90, 0, 0))
    m.add(tube(CHROME, [(3.4, 1.2, 1.4), (4.4, 1.2, 1.4), (4.8, 1.7, 1.4), (4.9, 3.8, 1.4)], 0.34, 8, closed=(True, True)))
    m.add(ball(Mat(0x30d058, shine=0x90c0a0), 0.85, 10, 7), (4.9, 4.3, 1.4))
    m.add(torus(Mat(0x6c4420, 0x24140a, 'leather'), 3.4, 0.8, 18, 6, squash=2.0), (0, 0, -4.7))
    return m


def firework():
    """Hold Your Fire: a rocket along +x, 22 long from its nozzle at the origin, its stick along it, tied on"""
    m = loft(Mat(0xe82c34, 0xfff4e0, 'stripe'), [((0, 0, 0), 2.6, 2.6), ((14, 0, 0), 2.6, 2.6)], 14, uv=(4, 3))
    for x in (0.4, 13.6):
        m.add(loft(GOLD, [((x - 0.6, 0, 0), 2.8, 2.8), ((x + 0.6, 0, 0), 2.8, 2.8)], 14, closed=(True, True)))
    m.add(loft(Mat(0x2858d8, shine=0x90b0ff), [((14, 0, 0), 3.8, 3.8), ((18, 0, 0), 2.0, 2.0), ((22, 0, 0), 0, 0)], 14, closed=(True, False)))
    for k in range(3):
        a = tau * k / 3 + 0.4
        m.add(plate(Mat(0x2858d8, shine=0x90b0ff), [(-2.4, 2.2), (-1.4, 5.0), (1.4, 5.0), (4.4, 2.2)], 0.5, 0.1), (0, 0, 0), (360 * a / tau, 0, 0))
    m.add(loft(Mat(0x282020), [((-1.2, 0, 0), 1.7, 1.7), ((0.2, 0, 0), 1.2, 1.2)], 10, closed=(True, False)))
    m.add(ball(Mat(0xffe070, glow=True), 1.0, 7, 5), (18.6, 2.0, 0))
    m.add(tube(Mat(0xc89458, 0x8c5c2c, 'wood'), [(-14, -3.0, 0), (9, -3.0, 0)], 0.5, 6, closed=(True, True)))
    m.add(tube(Mat(0xd8c8a0, 0x907850, 'stripe'), [(2.8, -3.6, 0), (3.2, 0, 3.0), (3.6, 2.9, 0), (4.0, 0, -3.0), (4.4, -3.6, 0)], 0.4, 5))
    return m


def shower_stall():
    """Hot Shower: a tray 44 across on y 0 with a drain, a pipe up its back (-z) with a red and a blue tap, a rubber duck; the head goes on at (0, 92, -2)"""
    w = Mat(0xf4f4f8, 0xb8c0d0, 'ramp', shine=0x404048)
    m = lathe(w, [(20.4, 0), (22, 0.8), (22.4, 3.2), (21.4, 4.2), (20, 3.4), (19, 1.4), (0, 1.0)], 24, uv=(3, 1))
    m.add(lathe(CHROME, [(3, 1.1), (2.4, 1.6), (0, 1.5)], 12), (0, 0, 5))
    for k in range(5):
        a = tau * k / 5
        m.add(ball(BLACK, (0.5, 0.2, 0.5), 5, 3), (1.4 * cos(a), 1.65, 5 + 1.4 * sin(a)))
    m.add(tube(CHROME, [(0, 1, -20.4), (0, 40, -20.4), (0, 84, -20.4), (0, 94, -17), (0, 97, -10), (0, 96, -3.4), (0, 92.4, -2)], 1.5, 9))
    for y in (24, 60):
        m.add(torus(CHROME, 1.9, 0.6, 10, 5), (0, y, -20.4))
    m.add(box(CHROME, 17, 3.4, 3.4, 1.2), (0, 40, -20.4))
    for s, c in ((-1, 0xe02828), (1, 0x2868e8)):
        m.add(tube(CHROME, [(s * 6.4, 40, -20.4), (s * 6.4, 40, -15.4)], 1.0, 7))
        t = Mat(c, shine=0xc0c0d0)
        for k in range(4):
            a = tau * k / 4 + 0.4
            m.add(ball(t, (1.2, 1.2, 0.9), 6, 4), (s * 6.4 + 2.3 * cos(a), 40 + 2.3 * sin(a), -15.0))
        m.add(ball(t, (2.0, 2.0, 1.0), 9, 5), (s * 6.4, 40, -15.0))
    # The duck
    y = Mat(0xffd028, 0xe09810, 'ramp', shine=0x504020)
    m.add(loft(y, [((13.6, 6.4, 9.6), 0, 0), ((13.8, 5.4, 11), 2.0, 1.6), ((13.4, 4.8, 13.4), 2.8, 2.0), ((12.8, 5.0, 15.6), 2.0, 1.8), ((12.6, 5.6, 16.6), 0, 0)], 9))
    m.add(ball(y, 1.9, 9, 6), (12.9, 8.2, 14.8))
    m.add(ball(Mat(0xf87020), (1.0, 0.45, 1.1), 7, 4), (12.6, 7.8, 16.8))
    for x in (-0.9, 0.9):
        m.add(ball(BLACK, 0.35, 5, 3), (12.7 + x, 8.8, 16.3))
    return m


def shower_head():
    """...the head: its joint at the origin, the water comes out 7 lower"""
    m = Mesh().add(ball(CHROME, 1.9, 12, 8))
    m.add(lathe(CHROME, [(7.4, -7.1), (7.9, -6.8), (7.9, -6.1), (7.2, -5.5), (5.6, -4.6), (3.4, -3.5), (2.1, -2.6), (1.9, -1.9), (2.3, -1.5), (1.9, -1.1)], 22))
    m.add(lathe(Mat(0x3c4048, shine=0x505864), [(0, -6.9), (6.9, -6.9), (7.4, -7.1)], 22))
    for r, n in ((5.7, 11), (3.6, 7), (1.4, 3)):
        for k in range(n):
            a = tau * k / n + r
            m.add(lathe(Mat(0xe8f0f8), [(0, -0.5), (0.4, -0.35), (0.6, 0)], 6), (r * cos(a), -6.9, r * sin(a)))
    return m


def wheel_heart(s):
    o = []
    for k in range(16):
        t = tau * k / 16
        o.append((s * 16 * sin(t) ** 3, s * (13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t))))
    return o[::-1]


def fortune_wheel():
    """Wheel of Misfortune: a wheel 88 across facing +z, its hub at the origin: eight slices, the first at its top"""
    m = Mesh()
    colors = ((0x188c48, 0x0c5428), (0xb01838, 0x680c20), (0x2850b8, 0x142c70), (0xd87818, 0x8c4008))
    for k in range(8):
        c, d = colors[k % 4]
        if k > 3:
            c = sum(int(((c >> s) & 255) * 0.72) << s for s in (0, 8, 16))
        mid = tau * k / 8
        f = lambda u, v: ((40 - 33 * v) * sin(mid + tau / 8 * (u - 0.5)), (40 - 33 * v) * cos(mid + tau / 8 * (u - 0.5)), 1.4)
        m.add(sheet(Mat(c, d, 'clay'), f, 4, 2, (1, 1)))
        # A bar between two slices, a peg at its end
        a = mid + tau / 16
        m.add(tube(GOLD, [(7 * sin(a), 7 * cos(a), 1.6), (40 * sin(a), 40 * cos(a), 1.6)], 0.5, 5))
        m.add(tube(CHROME, [(38 * sin(a), 38 * cos(a), 1.4), (38 * sin(a), 38 * cos(a), 5.4)], 0.8, 6, closed=(False, True)))
    # The rim, its lamps, the hub, the back
    m.add(torus(Mat(0xa01c28, 0x500c10, 'worn', shine=0x604040), 41.6, 2.6, 32, 7), (0, 0, 0.6), (90, 0, 0))
    for k in range(16):
        a = tau * (k + 0.5) / 16
        m.add(ball(Mat(0xfff0a0 if k & 1 else 0xffffff, glow=True), 1.3, 6, 4), (41.8 * sin(a), 41.8 * cos(a), 3.0))
    m.add(lathe(GOLD, [(0, 0), (7.6, 0), (7.6, 3), (5.4, 5), (2.8, 6), (2.4, 8), (0, 8.6)], 16), (0, 0, 0.6), (90, 0, 0))
    m.add(lathe(Mat(0x5c3414, 0x301808, 'wood'), [(41, 0), (0, 0)], 24, uv=(1, 4)), (0, 0, -1.2), (-90, 0, 0))
    return m


def wheel_stand():
    """...its stand: two legs behind the wheel, a foot at y -62, a pointer at its top (0, 47)"""
    w, d = Mat(0x8c5c2c, 0x5c3414, 'wood'), Mat(0x986030, 0x5c3414, 'wood')
    m = Mesh()
    for s in (-1, 1):
        m.add(tube(w, [(s * 2, 50, -5), (s * 30, -60, -5)], 2.8, 7, closed=(True, True)))
        m.add(box(d, 9, 5, 30, 1.2, uv=0.06), (s * 30, -61, -2))
    m.add(box(d, 56, 5, 4, 1, uv=0.06), (0, -50, -5))
    m.add(box(w, 11, 8, 12, 1.5, uv=0.06), (0, 51, -1))
    m.add(loft(Mat(0xf8d030, shine=0xfff0a0), [((0, 53, 6), 3.4, 1.4), ((0, 48, 6.6), 3.0, 1.4), ((0, 39.6, 6.6), 0.5, 0.7)], 9, up=(0, 0, 1), closed=(True, True)))
    m.add(ball(Mat(0xe02838, shine=0xffb0b0), 2.0, 9, 6), (0, 51.6, 7.2))
    return m


def judge_bench():
    """Order in the Court: the judge's bench, 96 wide and 46 tall, on y 0, its front facing +z; he sits behind it"""
    w, d = Mat(0x7c4824, 0x441f0c, 'wood'), Mat(0x9c6434, 0x5c3414, 'wood')
    m = Mesh()
    m.add(box(w, 92, 38, 20, 1.2, uv=0.04), (0, 21, 0))
    m.add(box(d, 100, 4, 28, 1.4, uv=0.04), (0, 42, 1))
    m.add(box(d, 97, 4, 25, 1.2, uv=0.04), (0, 2, 0.8))
    m.add(box(d, 50, 5, 8, 1.4, uv=0.05), (0, 46.4, 10))
    for x in (-34, 34):
        m.add(box(d, 21, 27, 2, 0.8, uv=0.05), (x, 22, 10.2))
        m.add(box(w, 16, 22, 2, 0.6, uv=0.05), (x, 22, 11.2))
    for x in (-47, -21, 21, 47):
        m.add(loft(d, [((x, 3.6, 9.6), 2.4, 2.4), ((x, 7, 9.6), 1.9, 1.9), ((x, 35, 9.6), 1.7, 1.7), ((x, 40.4, 9.6), 2.6, 2.6)], 8, up=(0, 0, 1), uv=(2, 3)))
    # The seal: a pot, whole, between two branches
    m.add(lathe(GOLD, [(0, 0), (14, 0), (14.4, 1), (13.2, 1.8), (12.4, 1.2), (0, 1.2)][::1], 22), (0, 22, 10), (90, 0, 0))
    p = lathe(Mat(0xc87848, 0x7c3c20, 'clay'), [(0, 0), (3, 0), (5.2, 4), (5.0, 7), (3.0, 10), (3.6, 11.6), (0, 11.6)], 12, uv=(2, 1))
    m.add(p.bend(lambda x, y, z: (x, y, z * 0.3)), (0, 16.4, 11.4))
    for s in (-1, 1):
        for k in range(5):
            a = 0.6 + 0.42 * k
            m.add(ball(Mat(0x2c9040), (0.9, 1.8, 0.6), 6, 4), (s * 9.6 * sin(a), 22 - 9.6 * cos(a), 11.6), (0, 0, s * (90 - 57.3 * (tau / 4 - a))))
    m.add(lathe(d, [(0, 0), (5, 0), (5, 1.6), (0, 1.8)], 14), (30, 44, 6))
    m.add(box(Mat(0xf8f0dc, 0xd0c0a0, 'worn'), 13, 1.6, 9, 0.3, uv=0.1), (-29, 45, 5), (0, 14, 0))
    return m


def judge_pot():
    """...the judge: a big pot in a robe and a wig, half-moon glasses, facing +z, 54 tall, on y 0"""
    c, r = Mat(0xc87848, 0x7c3c20, 'clay'), Mat(0x241c30, 0x100c18, 'cloth')
    m = loft(r, [((0, 0, 0), 19, 13), ((0, 9, 0), 18, 12.4), ((0, 17, 0), 14, 10), ((0, 21.4, 0), 8, 7)], 12, up=(0, 0, 1), uv=(4, 2), shape=lambda a, i: 1 + (0.05 * cos(8 * a) if i < 2 else 0))
    for s in (-1, 1):
        m.add(loft(Mat(0xffffff, 0xd8d8e8, 'cloth'), [((s * 1.4, 21, 8.0), 1.4, 0.6), ((s * 3.2, 12, 11.6), 2.4, 0.6)], 6, up=(0, 0, 1), closed=(True, True)))
    m.add(lathe(c, [(0, 18), (8, 18), (9, 19.4), (13, 26), (14.6, 33), (13.8, 39), (10.8, 44), (9, 46), (11, 48.6)], 13, uv=(4, 2)))
    m.add(lathe(Mat(0xd09048, 0x7c3020, 'clay'), [(14.3, 28.6), (15, 31), (14.9, 32.6)], 13, uv=(9, 0.5)))
    # A face that has seen it all
    for s in (-1, 1):
        m.add(ball(FOLK_WHITE, (2.9, 2.7, 1.2), 8, 4), (s * 4.7, 37.4, 12.8), (-8, s * 20, 0))
        m.add(ball(BLACK, (1.1, 1.2, 0.7), 6, 3), (s * 4.4, 36.6, 13.9))
        m.add(loft(c, [((s * 1.6, 38.4, 13.6), 0.6, 0.8), ((s * 4.8, 39.7, 13.2), 1.3, 1.2), ((s * 8.0, 38.8, 11.4), 0.5, 0.7)], 6))
        m.add(loft(Mat(0xf0f0f4, 0xb8b8c8, 'hair'), [((s * 1.6, 39.8, 14.0), 0.7, 0.7), ((s * 5, 42.4, 13.2), 1.3, 1.1), ((s * 9, 41.8, 10.4), 0, 0)], 6))
        m.add(torus(GOLD, 3.0, 0.4, 11, 3), (s * 4.4, 34.0, 14.6), (84, s * 14, 0))
        # The wig: rolls down both sides
        for k in range(5):
            w = Mat(0xf8f8fc, 0xb8bccc, 'hair')
            m.add(loft(w, [((s * 14.2, 42 - 4.6 * k, 5.4 - 0.4 * k), 1.2, 1.2), ((s * 15.4, 42 - 4.6 * k, 1), 2.6, 2.6), ((s * 14.6, 42 - 4.6 * k, -3.6), 1.2, 1.2)], 7, uv=(2, 1), closed=(True, False)))
    m.add(tube(GOLD, [(-1.5, 34.2, 15.2), (1.5, 34.2, 15.2)], 0.3, 5))
    m.add(ball(c, (1.9, 2.4, 2.2), 7, 5), (0, 34.4, 14.6))
    m.add(tube(Mat(0x4c1c0c), [(-4.4, 27.2, 13.4), (-2, 28.8, 14.4), (2, 28.8, 14.4), (4.4, 27.2, 13.4)], 0.7, 5, closed=(True, True)))
    w = Mat(0xf8f8fc, 0xb8bccc, 'hair')
    m.add(loft(w, [((0, 43, 9.6), 8, 2), ((0, 47, 8.6), 12.4, 4.0), ((0, 51.6, 3), 13, 6), ((0, 52.4, -3), 13, 6), ((0, 46, -10), 13, 5), ((0, 32, -13), 12, 3), ((0, 22, -13), 9, 2)], 11, up=(0, 1, 0.4), uv=(5, 4), closed=(True, True)))
    return m


def gavel():
    """...his gavel: its handle's end at the origin, 17 along +x, the head across y"""
    w, d = Mat(0x7c4824, 0x441f0c, 'wood'), Mat(0x9c6434, 0x5c3414, 'wood')
    m = tube(d, [(0, 0, 0), (3, 0, 0), (14, 0, 0)], [1.3, 0.9, 0.8], 8, closed=(True, True))
    m.add(loft(w, [((16, -5.4, 0), 3.2, 3.2), ((16, -3.6, 0), 3.4, 3.4), ((16, -3, 0), 2.8, 2.8), ((16, 3, 0), 2.8, 2.8), ((16, 3.6, 0), 3.4, 3.4), ((16, 5.4, 0), 3.2, 3.2)], 13, up=(0, 0, 1), uv=(3, 2), closed=(True, True)))
    for y in (-3, 3):
        m.add(torus(GOLD, 3.1, 0.4, 13, 4), (16, y, 0))
    return m


def pot_juror():
    """...one of the jury: a small pot 20 tall with a stern face, on y 0, facing +z; the color given: its clay"""
    c = Mat(None, tex='clay')
    m = lathe(c, [(0, 0), (4.6, 0), (6.4, 3), (7.8, 8), (7.6, 12), (5.2, 16), (4.6, 17.4), (5.8, 19.4), (4.6, 20)], 14, uv=(3, 1.5))
    m.add(lathe(Mat(0x1c0c08), [(0, 18.4), (4.8, 19.4)], 10))
    for s in (-1, 1):
        m.add(ball(FOLK_WHITE, (1.7, 1.9, 0.8), 9, 5), (s * 2.6, 11.6, 6.9), (0, s * 18, 0))
        m.add(ball(BLACK, (0.7, 0.9, 0.5), 6, 4), (s * 2.3, 11.4, 7.7))
        m.add(loft(Mat(0x50200c), [((s * 0.8, 13.0, 7.5), 0.5, 0.5), ((s * 2.6, 14.2, 7.0), 0.6, 0.5), ((s * 4.6, 14.6, 5.6), 0.3, 0.3)], 5, closed=(True, True)))
    m.add(tube(Mat(0x50200c), [(-1.8, 7.0, 7.7), (0, 7.7, 8.0), (1.8, 7.0, 7.7)], 0.45, 5, closed=(True, True)))
    return m


def jury_box():
    """...where the jury stands: a bench 84 wide, 20 tall, on y 0, a rail before it at +z"""
    w, d = Mat(0x7c4824, 0x441f0c, 'wood'), Mat(0x9c6434, 0x5c3414, 'wood')
    m = Mesh()
    m.add(box(d, 82, 16, 20, 1, uv=0.05), (0, 8, -3))
    m.add(box(w, 86, 20, 2.4, 0.7, uv=0.05), (0, 10, 10))
    m.add(box(d, 90, 3, 5, 1, uv=0.05), (0, 21, 10))
    for k in range(5):
        m.add(box(d, 13, 12, 1.6, 0.5, uv=0.06), (-34 + 17 * k, 10, 11.2))
    return m


def dock():
    """...where he stands: a rail around him, 60 across, 26 tall, open behind (-z)"""
    w, d = Mat(0x7c4824, 0x441f0c, 'wood'), Mat(0x9c6434, 0x5c3414, 'wood')
    m = Mesh()
    p = [(30 * sin(a), 30 * cos(a)) for a in [mix(-2.2, 2.2, k / 10) for k in range(11)]]
    m.add(tube(d, [(x, 26, z) for x, z in p], 1.9, 8, closed=(True, True)))
    m.add(tube(w, [(x, 2, z) for x, z in p], 1.5, 7, closed=(True, True)))
    for x, z in p:
        m.add(loft(w, [((x, 2, z), 1.0, 1.0), ((x, 8, z), 1.7, 1.7), ((x, 13, z), 0.9, 0.9), ((x, 19, z), 1.5, 1.5), ((x, 25, z), 0.9, 0.9)], 7, up=(0, 0, 1), uv=(1, 2)))
    for x, z in (p[0], p[10]):
        m.add(ball(GOLD, 2.4, 9, 6), (x, 28.6, z))
    return m


def choice_desk():
    """Two Buttons: a control desk 172 wide, its top's middle at the origin, a front 24 high for what is written; the buttons go on at (+-42, 0, 0)"""
    s, d = Mat(0x8c96a8, 0x3c4048, 'worn'), Mat(0x5c6274, 0x24262c, 'worn')
    m = Mesh()
    m.add(box(s, 168, 7, 62, 2.4, uv=0.025), (0, -3.6, 0))
    m.add(box(d, 172, 26, 6, 2, uv=0.025), (0, -12, 31))
    # A frame for the writing, its corners riveted
    for y in (-1.2, -22.8):
        m.add(box(CHROME, 166, 1.6, 1.0), (0, y, 34.2))
    m.both(box(CHROME, 1.6, 21, 1.0), (82.2, -12, 34.2))
    m.add(box(Mat(0xf8d030, 0x201c18, 'stripe'), 164, 1.0, 5, uv=0.05), (0, 0.3, 25))
    for x in (-80, -27, 27, 80):
        for z in (-26, 18):
            m.add(lathe(CHROME, [(2.0, 0), (1.5, 0.9), (0, 1.2)], 7), (x, 0, z))
    for k in (-1, 1):
        m.add(lathe(d, [(24.6, -0.4), (24.0, 1.2), (22.2, 1.9), (20.4, 0.2)], 20, uv=(6, 1)), (k * 42, 0, 0))
    # Between them: a little screen, lamps, a dial, a vent
    m.add(box(d, 22, 2.4, 13, 0.8, uv=0.04), (0, 0.6, -12))
    m.add(flat(Mat(0x186028, glow=True), bar_(18, 9)), (0, 1.9, -12), (-90, 0, 0))
    for k in range(4):
        m.add(flat(Mat(0x60ff80, glow=True), bar_((14, 9, 12, 6)[k], 1.0)), (-7 + (14, 9, 12, 6)[k] / 2, 2.05, -15 + 2 * k), (-90, 0, 0))
    for k, c in enumerate((0xff4030, 0xffc830, 0x40e060)):
        m.add(ball(Mat(c, glow=True), (1.8, 1.3, 1.8), 8, 4), (-7 + 7 * k, 0.6, 2))
    m.add(lathe(CHROME, [(4.4, 0), (4.4, 1.2), (3.4, 2.2), (0, 2.4)], 14), (0, 0, 12))
    m.add(box(Mat(0xe03020), 0.9, 0.6, 3.6), (0, 2.6, 10.4))
    for k in range(5):
        m.both(flat(BLACK, bar_(1.4, 12)), (72.4 + 2.6 * k - 4, 0.12, -8), (-90, 0, 0))
    return m


def point_hand():
    """...a hand in a brown glove, one finger down, its tip at the origin, the sleeve up 44"""
    g, skin = Mat(0x8c5428, 0x54300f, 'leather'), FOLK_SKIN
    m = loft(skin, [((0, 0, 0), 0, 0), ((0, 0.6, 0), 1.5, 1.5), ((0, 3, 0), 2.1, 2.1), ((0, 8, 0), 2.2, 2.2), ((0, 11, -0.4), 2.5, 2.5)], 10, up=(0, 0, 1))
    m.add(sheet(Mat(0xffe0c8, shine=0x404040), lambda u, v: (-1.0 + 2.0 * u, 3.4 - 2.4 * v, 2.12 - 0.5 * (2 * u - 1) ** 2), 3, 2))
    m.add(loft(g, [((0, 9, -0.4), 2.7, 2.7), ((0, 13, -1.2), 3.0, 3.0), ((0, 16, -2), 3.2, 3.2)], 10, up=(0, 0, 1), uv=(1, 1), closed=(True, False)))
    # The fist
    m.add(blob(g, [(0, 18, -3, 5.4), (-4.6, 18, -3.4, 4.8), (-7.4, 19, -3, 4.0), (-3, 23, -3.4, 5.6)], 13, 9, mid=(-3, 20, -3.2)))
    for k in range(3):
        m.add(loft(skin, [((-3.4 - 2.9 * k, 14.8 + 0.5 * k, 1.6), 1.6, 1.5), ((-3.4 - 2.9 * k, 12.6 + 0.6 * k, 0), 1.7, 1.6), ((-3.4 - 2.9 * k, 13.2 + 0.6 * k, -2.8), 1.3, 1.3)], 8, up=(1, 0, 0), closed=(True, True)))
        m.add(loft(g, [((-3.4 - 2.9 * k, 19.6 + 0.3 * k, 1.2), 1.8, 1.7), ((-3.4 - 2.9 * k, 16.6 + 0.4 * k, 2.2), 1.8, 1.7), ((-3.4 - 2.9 * k, 14.6 + 0.5 * k, 1.6), 1.6, 1.5)], 8, up=(1, 0, 0), closed=(True, True)))
    m.add(loft(skin, [((3.6, 19, 0), 2.0, 1.8), ((2.6, 15.6, 2.8), 1.7, 1.6), ((-1.0, 13.4, 3.8), 1.4, 1.3), ((-2.2, 13.0, 3.6), 0, 0)], 8, closed=(True, False)))
    # The cuff, the arm
    m.add(loft(g, [((-2.6, 25, -3.4), 5.0, 4.6), ((-2.2, 31, -3.6), 5.6, 5.2), ((-2.0, 33, -3.6), 6.2, 5.8)], 12, up=(0, 0, 1), uv=(3, 1)))
    m.add(loft(Mat(0xf0ead8, 0xc8bca0, 'leather'), [((-2.0, 31, -3.6), 4.8, 4.4), ((-1.4, 46, -4), 5.2, 4.8)], 12, up=(0, 0, 1), uv=(3, 2), closed=(False, True)))
    return m


def wheel_pictures():
    """...what is on half of its slices, from the top on, clockwise: a rupee, two hearts, a sword, a flame"""
    m = Mesh()
    for k in range(4):
        mid = tau * k / 8
        p = Mesh()
        if k == 0:
            # Its slants, each with a light of its own, and its table
            o = [(0, 8.6), (-4.7, 4.3), (-4.7, -4.3), (0, -8.6), (4.7, -4.3), (4.7, 4.3)]
            p.add(plate(Mat(0x28d868, shine=0xb0f0c8), o, 3.0, 1.5))
        elif k == 1:
            h = Mat(0xf83860, shine=0xe0b0b8)
            for x, y, s, z in ((-4.2, 3.0, 0.29, 0), (4.4, -2.4, 0.25, 0.4)):
                p.add(plate(h, wheel_heart(s), 3.0, 1.3), (x, y, z))
                p.add(spot(Mat(0xffe8f0, glow=True), 0.8, 1.1, 7), (x - 6.4 * s, y + 6.4 * s, z + 1.4), (0, 0, -30))
        elif k == 2:
            for s, c in ((1, 0xb4c4dc), (-1, 0xf0f8ff)):
                # Two slants that meet in a ridge
                q = [(0, -2.4), (s * 1.6, -2.4), (s * 1.6, 7.4), (0, 10.2)]
                z = lambda x: 1.5 - abs(x) * 0.8
                f = [((x, y, z(x)), (0, 0)) for x, y in q]
                p.next().quad(Mat(c, shine=0x303030), *(f if s > 0 else f[::-1]))
            p.add(loft(GOLD, [((-5.2, -2.0, 0.4), 0, 0), ((-4.6, -2.2, 0.4), 1.0, 1.0), ((-2, -3.0, 0.5), 1.0, 1.2), ((2, -3.0, 0.5), 1.0, 1.2), ((4.6, -2.2, 0.4), 1.0, 1.0), ((5.2, -2.0, 0.4), 0, 0)], 7))
            p.add(dome(Mat(0xe03040, shine=0x807070), 1.1, 1.1, 0.8, 8), (0, -3.0, 1.6))
            p.add(tube(Mat(0x7048b8, 0x302060, 'stripe'), [(0, -3.6, 0.4), (0, -7.8, 0.4)], 1.0, 8, uv=(1, 2)))
            p.add(ball(GOLD, 1.5, 8, 6), (0, -8.6, 0.4))
        else:
            for w, h, c, z in ((1.0, 1.0, 0xff7818, 0), (0.74, 0.74, 0xffc020, 0.9), (0.42, 0.5, 0xfff8c8, 1.7)):
                o = [(0, -7), (3.0, -6.4), (5.0, -3.8), (5.4, -0.4), (4.0, 2.6), (3.8, 5.4), (2.4, 3.4), (1.2, 6.0), (-0.2, 9.2), (-1.0, 5.4), (-3.0, 2.6), (-3.8, 4.6), (-5.0, 1.0), (-5.2, -3.0), (-3.4, -6.0)]
                p.add(plate(Mat(c, glow=True), [(x * w, -6.6 + (y + 7) * h) for x, y in o], 1.4, 0), (0, 0, z))
        m.add(p, (26 * sin(mid), 26 * cos(mid), 2.4), (0, 0, -45 * k))
    return m


def vote_paddle(face, dark):
    m = tube(Mat(0xc89458, 0x8c5c2c, 'wood'), [(0, 0, 0), (0, 9, 0)], 0.7, 6, closed=(True, False))
    m.add(lathe(Mat(face, dark, 'worn'), [(5.2, -0.6), (5.6, 0), (5.2, 0.6), (0, 0.6)], 16), (0, 13.4, 0), (90, 0, 0))
    m.add(lathe(Mat(face, dark, 'worn'), [(5.2, 0.6), (0, 0.6)], 16), (0, 13.4, 0), (-90, 0, 0))
    return m


def vote_free():
    """Order in the Court: a juror's paddle, 19 tall, held at the origin, facing +z: a white tick on green"""
    m = vote_paddle(0x28a048, 0x105c24)
    m.add(tube(FOLK_WHITE, [(-2.8, 13.6, 0.8), (-0.8, 11.0, 0.9), (3.0, 16.4, 0.8)], 0.8, 5, closed=(True, True)))
    return m


def vote_guilty():
    """...and a white cross on red"""
    m = vote_paddle(0xd02830, 0x700c14)
    m.add(tube(FOLK_WHITE, [(-2.5, 10.9, 0.8), (2.5, 15.9, 0.9)], 0.8, 5, closed=(True, True)))
    m.add(tube(FOLK_WHITE, [(-2.5, 15.9, 0.8), (2.5, 10.9, 0.9)], 0.8, 5, closed=(True, True)))
    return m


def fire_shell(c, r, tall, tips, seg, turn, back, rows=4, curl=0.0):
    """
    One layer of a fire: open at the top, where it ends in `tips` tongues of
    their own heights; back: only its far side is seen; curl: how much each
    tongue winds on its way up
    """
    def f(u, v):
        a = tau * u + turn
        k = u * tips
        i, w = int(k) % tips, abs(k % 1 - 0.5) * 2
        h = tall * (0.40 + (0.36 + 0.24 * ((i * 7 + 3) % 5) / 4) * (1 - w) ** 1.25)
        # Out over the embers, in again, and leaning as it goes up
        q = r * (0.62 + 0.5 * sin(pi * min(1, v * 1.35)) - 0.42 * v * v)
        lean = 0.5 * v * v * sin(i * 2.3 + 1) + curl * v * sin(v * 5 + i * 1.9)
        return q * cos(a + lean), h * v, q * sin(a + lean)
    m = Mesh()
    line = [[f(i / seg, j / rows) for i in range(seg)] for j in range(rows + 1)]
    for j in range(rows):
        for i in range(seg):
            n = (i + 1) % seg
            q = [(line[j][i], (i / seg * 3, j / rows)), (line[j][n], ((i + 1) / seg * 3, j / rows)), (line[j + 1][n], ((i + 1) / seg * 3, (j + 1) / rows)), (line[j + 1][i], (i / seg * 3, (j + 1) / rows))]
            m.quad(c, *(q if back else q[::-1]))
    return m


def googly_eye():
    """Googly Eyes: one, 10 across, its middle at the origin, looking to +z: turned as a whole, its pupil rolls"""
    return eyeball(5, (0, 0), None, 27, 0xffffff, 13)


def big_fire():
    """A fire on the ground, at the origin: 30 wide and 54 tall, red outside, yellow and white within, licks and sparks that come off it"""
    red = Mat(0xffa428, 0xc81404, 'ramp', glow=True)
    gold = Mat(0xffe860, 0xff7008, 'ramp', glow=True)
    m = fire_shell(red, 15, 54, 7, 28, 0, True, 5, 0.16)
    m.add(fire_shell(gold, 11, 43, 5, 15, 1.1, True, 4, 0.2))
    m.add(fire_shell(Mat(0xfffbe0, 0xffc428, 'ramp', glow=True), 6.6, 29, 4, 12, 0.4, False, 3, 0.12))
    # Licks around its foot: a drop drawn out upward, winding
    for k, (a, h, w) in enumerate(((0.3, 21, 3.2), (1.5, 15, 2.6), (2.5, 23, 3.0), (3.7, 17, 2.8), (4.6, 24, 3.3), (5.7, 14, 2.4))):
        x, z = 13.5 * cos(a), 13.5 * sin(a)
        way = [((x * (1 + 0.10 * sin(t * 4 + k)) + 1.4 * sin(t * 5 + k * 2), h * t, z * (1 + 0.10 * sin(t * 4 + k)) + 1.2 * cos(t * 5 + k)), w * r, w * r) for t, r in ((0, 0), (0.2, 1), (0.5, 0.76), (0.76, 0.34), (1, 0))]
        m.add(loft(red if k % 2 else gold, way, 5, uv=(0, 0.95)))
    # One that tore off, and sparks above
    m.add(loft(gold, [((3, 47, 2), 0, 0), ((3.6, 49, 2.2), 1.5, 1.5), ((3.2, 51.6, 2.4), 1.2, 1.2), ((2.2, 55, 2.2), 0, 0)], 6, uv=(0, 0.95)))
    for x, y, z, r in ((-7, 41, 3, 0.8), (8, 45, -3, 0.65), (-3, 53, -4, 0.6), (5, 38, 7, 0.7), (-9, 32, -6, 0.75)):
        m.add(ball(Mat(0xffe890, glow=True), (r, r * 1.7, r), 5, 4), (x, y, z))
    return m


# ---------------------------------------------------------------------------
# The ninth list
# ---------------------------------------------------------------------------

def detonator():
    """Dead Man's Switch: held in a fist at the origin, 11 tall, its button up (+x is up, as in his hand); the color given: its button"""
    m = Mesh()
    m.add(tube(RUBBER, [(-4, 0, 0), (-3.4, 0, 0), (3.4, 0, 0), (4, 0, 0)], [1.5, 1.9, 1.9, 1.5], 9, closed=(True, True)))
    for x in (-2, 0, 2):
        m.add(torus(Mat(0x181820), 1.95, 0.24, 10, 4), (x, 0, 0), (0, 0, 90))
    m.add(tube(STEEL, [(3.8, 0, 0), (5.0, 0, 0)], [2.1, 2.1], 10, closed=(True, True)))
    m.add(tube(Mat(None, shine=0x806060), [(5.0, 0, 0), (6.4, 0, 0), (6.9, 0, 0)], [1.5, 1.5, 0.9], 9, closed=(False, True)))
    m.add(tube(CHROME, [(3.6, 0, -1.7), (5.4, 0, -2.4), (11, 0, -3.2)], 0.22, 4))
    m.add(ball(Mat(0xf0f0f0), 0.6, 6, 4), (11, 0, -3.2))
    return m


def bar_cap():
    """Runaway Bar: its gilded right end, from x 0 (the glass) out to 9, a curl on it"""
    m = tube(GOLD, [(-2, 0, 0), (-1.6, 0, 0), (0.6, 0, 0), (1.2, 0, 0), (1.5, 0, 0), (2.6, 0, 0), (3.4, 0, 0), (4.2, 0, 0), (5.6, 0, 0), (6.6, 0, 0), (7.6, 0, 0)], [6.8, 7.6, 7.6, 7.0, 5.6, 5.4, 6.0, 5.2, 4.2, 3.2, 2.4], 20, closed=(True, True))
    for k in range(8):
        a = tau * k / 8
        m.add(ball(GOLD, 0.62, 7, 4), (-0.4, 7.7 * cos(a), 7.7 * sin(a)))
    # A curl like a scroll's
    curl = [(4.4, 4.0, 0)]
    for k in range(8):
        a = math.radians(150 - 52 * k)
        r = 3.3 - 0.34 * k
        curl.append((8.2 + r * cos(a), 4.6 + r * sin(a), 0))
    m.add(tube(GOLD, curl, [0.6, 0.8, 0.9, 0.95, 0.95, 0.9, 0.8, 0.7, 0.9], 7, up=(0, 0, 1), closed=(True, True)))
    m.add(ball(Mat(0xb040f8, shine=0xd0b0f0), 2.1, 12, 8), (8.4, 0, 0))
    return m


def bar_leg():
    """Its left leg, 17 long from the hip at the origin down: striped stockings and a big boot with a buckle, its toe to +z"""
    a, b = Mat(0xfcf8ff, 0xb0a8d0, 'cloth'), Mat(0x9038e8, 0x481490, 'cloth')
    m = Mesh()
    r = (1.75, 1.75, 1.6, 1.72, 1.55, 1.45)
    for k in range(5):
        y0, y1 = 1.0 - k * 2.6, 1.0 - (k + 1) * 2.6
        m.add(loft(b if k & 1 else a, [((0, y0, 0), r[k], r[k]), ((0, (y0 + y1) / 2, 0.06), (r[k] + r[k + 1]) / 2 + 0.12, (r[k] + r[k + 1]) / 2 + 0.12), ((0, y1, 0), r[k + 1], r[k + 1])], 11, up=(0, 0, 1)))
    boot, trim = Mat(0xa86018, shine=0x806848), Mat(0xffd048, shine=0x90805c)
    m.add(loft(boot, [((0, -11.0, 0), 1.6, 1.6), ((0, -11.0, 0), 2.7, 2.7), ((0, -12.2, 0), 2.5, 2.5), ((0, -13.6, 0.1), 2.2, 2.4), ((0, -15.2, 0.8), 2.5, 2.9)], 12, up=(0, 0, 1)))
    m.add(loft(trim, [((0, -10.4, 0), 2.4, 2.4), ((0, -10.6, 0), 2.95, 2.95), ((0, -11.4, 0), 2.95, 2.95), ((0, -11.6, 0), 2.5, 2.5)], 12, up=(0, 0, 1), closed=(True, False)))
    m.add(loft(boot, [((0, -15.2, -3.0), 0, 0), ((0, -15.0, -2.5), 1.6, 1.5), ((0, -14.8, 0), 2.6, 2.3), ((0, -15.0, 2.6), 2.8, 2.0), ((0, -15.0, 5.4), 3.1, 2.2), ((0, -15.0, 7.4), 2.5, 1.9), ((0, -15.2, 8.8), 1.1, 1.0), ((0, -15.3, 9.1), 0, 0)], 12))
    m.add(loft(Mat(0x38200c), [((0, -16.9, -2.9), 1.5, 0.35), ((0, -16.9, 0), 2.6, 0.4), ((0, -16.9, 5.4), 3.1, 0.4), ((0, -16.9, 8.4), 1.7, 0.35)], 6, closed=(True, True)))
    m.add(tube(trim, [(-2.6, -14.2, 2.2), (0, -12.85, 2.9), (2.6, -14.2, 2.2)], 0.45, 5))
    m.add(plate(trim, [(-0.9, -0.8), (0.9, -0.8), (0.9, 0.8), (-0.9, 0.8)], 0.5, 0.15), (0, -12.75, 3.2), (-60, 0, 0))
    return m


def kill_switch():
    """Kill Switch: an iron cabinet 58 tall on y 0, hazard stripes around its foot, a slot in its front (+z) for kill_lever's hinge at (0, 42, 9), a lamp on top"""
    m = Mesh()
    red, dark = Mat(0xc82820, 0x981810, 'worn'), Mat(0x3c4048, shine=0x707888)
    haz = Mat(0xf0c020, 0x181818, 'stripe')
    m.add(box(haz, 40, 9, 26, 1.4, uv=0.09), (0, 4.5, 0))
    m.add(box(red, 32, 46, 17, 2.2, uv=0.05), (0, 32, 0))
    m.add(box(dark, 25, 38, 3, 0.9), (0, 32, 8.4))
    m.add(box(BLACK, 5, 30, 1.6, 0.3), (0, 32, 10.0))
    for x, y in ((-10, 16), (10, 16), (-10, 48), (10, 48)):
        m.add(ball(CHROME, (1.5, 1.5, 0.8), 7, 4), (x, y, 10))
    # Contacts the arm goes between
    for y in (22, 45):
        m.both(box(BRASS, 3, 6, 4, 0.5), (6, y, 11))
    m.add(lathe(dark, [(5.4, 54.6), (5.4, 57), (4.4, 57.6)], 12, closed=(False, True)))
    m.add(ball(Mat(0xff4030, shine=0xffc0b0), (4.0, 4.6, 4.0), 10, 6), (0, 58.6, 0))
    for a in (0, 90):
        m.add(tube(STEEL, [(-5, 57, 0), (-4.8, 62, 0), (0, 64.4, 0), (4.8, 62, 0), (5, 57, 0)], 0.4, 5), rot=(0, a, 0))
    return m


def kill_lever():
    """...its arm, from the hinge at the origin 26 to -y, a red grip across its end"""
    m = Mesh()
    m.both(plate(BRASS, [(1.7, 2.2), (2.6, 3.0), (3.5, 2.2), (3.6, -1.6), (3.1, -5), (3.1, -20), (2.1, -20), (2.1, -5), (1.6, -1.6)], 2.0, 0.4))
    m.add(tube(BRASS, [(-2.6, -12, 0), (2.6, -12, 0)], 0.7, 7))
    m.add(tube(STEEL, [(-5.4, 0, 0), (-5, 0, 0), (5, 0, 0), (5.4, 0, 0)], [1.0, 1.4, 1.4, 1.0], 10, closed=(True, True)))
    m.both(tube(STEEL, [(3.9, 0, 0), (4.7, 0, 0)], 2.2, 6, closed=(True, True)))
    red = Mat(0xe02018, shine=0xa07870)
    grip = [(-9.6, 1.2), (-9.2, 2.3), (-8.2, 2.9), (-7.2, 2.5)]
    for x in (-5.2, -1.8, 1.8, 5.2):
        grip += [(x - 0.9, 2.2), (x, 2.5), (x + 0.9, 2.2)]
    grip += [(7.2, 2.5), (8.2, 2.9), (9.2, 2.3), (9.6, 1.2)]
    m.add(tube(red, [(x, -21, 0) for x, _ in grip], [r for _, r in grip], 12, closed=(True, True)))
    return m


def race_flag():
    """Deadline: a checkered flag that waves toward +x on a white pole 100 tall, its weighted foot at the origin"""
    m = lathe(Mat(0x30343e, shine=0x606878), [(15, 0), (15, 1.6), (12, 4.6), (3, 6.6)], 14, closed=(True, True))
    m.add(tube(Mat(0xf4f4f4, 0xb0b4c0, 'worn'), [(0, 5, 0), (0, 98, 0)], 1.3, 7))
    m.add(ball(GOLD, 3.0, 9, 6), (0, 100, 0))
    # Its squares, each a piece of the wave
    f = lambda u, v: (1.2 + 50 * u, 96 - 34 * v - 4 * u, 5.0 * math.sin(u * 5.4 + v * 0.7) * u ** 0.6)
    w, b = Mat(0xffffff, 0xd8dce8, 'cloth', two=True), Mat(0x202028, 0x101014, 'cloth', two=True)
    for j in range(4):
        for i in range(6):
            m.add(sheet(w if (i + j) & 1 else b, lambda u, v, i=i, j=j: f((i + u) / 6, (j + v) / 4), 2, 1, (0.4, 0.4)))
    return m


def generator():
    """Chaos Generator: 70 wide, 82 tall on y 0, facing +z: a riveted boiler with a window (the color given: what boils in it), a funnel, pipes, dials, skids; fly_wheel goes on at (34, 34, 0)"""
    m = Mesh()
    shell, cop = Mat(0x707a88, 0x3c444e, 'worn'), Mat(0xc07838, shine=0xffc090)
    for s in (-1, 1):
        m.add(tube(IRON, [(s * 22, 9, 28), (s * 22, 2.4, 22), (s * 22, 2, -22), (s * 22, 9, -28)], 2.4, 6, closed=(True, True)))
        for z in (-14, 14):
            m.add(tube(IRON, [(s * 22, 3, z), (s * 17, 16, z * 0.8)], 2.0, 5))
    # A lying boiler, bands around it
    prof = [((-29, 34, 0), 0, 0), ((-28, 34, 0), 12, 12), ((-23, 34, 0), 20, 20), ((23, 34, 0), 20, 20), ((28, 34, 0), 12, 12), ((29, 34, 0), 0, 0)]
    m.add(loft(shell, prof, 12, uv=(3, 2)))
    for x in (-21, 21):
        m.add(torus(cop, 20, 1.5, 12, 4), (x, 34, 0), (0, 0, 90))
    # The window
    m.add(torus(cop, 11.6, 2.0, 12, 5), (0, 36, 17.6), (90, 0, 0))
    m.add(ball(Mat(None, shine=0xf0e0ff), (10.8, 10.8, 5.0), 11, 5), (0, 36, 16.6))
    # The funnel it comes out of
    m.add(lathe(cop, [(7, 50), (6.4, 58), (7.2, 62), (13.6, 78), (15.4, 80), (15.4, 82), (13, 82), (6, 64)], 11))
    m.add(torus(BRASS, 7.2, 1.2, 10, 4), (0, 62, 0))
    # A bent pipe that smokes, two dials, a lever
    m.add(tube(cop, [(-17, 48, -6), (-19, 62, -8), (-25, 68, -9), (-27, 74, -9)], [3.4, 3.2, 3.2, 3.8], 7, closed=(False, True)))
    for x, y in ((-18, 40), (18, 40)):
        m.add(ball(BRASS, (5.0, 5.0, 2.2), 8, 4), (x, y, 17.4), (0, 14 if x > 0 else -14, 0))
        m.add(ball(Mat(0xfff8e8), (3.8, 3.8, 1.2), 8, 4), (x * 1.02, y, 18.9), (0, 14 if x > 0 else -14, 0))
        m.add(tube(Mat(0xd02018), [(x * 1.02, y, 20.2), (x * 1.02 + 2, y + 2, 20.2)], 0.45, 4))
    return m


def fly_wheel():
    """...its flywheel, 34 across, turning around x at the origin: six curved spokes, a grooved rim, a handle"""
    m = Mesh()
    iron, red = Mat(0x3c424e, shine=0x808894), Mat(0xd02c20, shine=0x806058)
    m.add(lathe(iron, [(13.8, -1.6), (15.4, -2.2), (17, -1.9), (17.2, -1.0), (16.6, -0.5), (16.6, 0.5), (17.2, 1.0), (17, 1.9), (15.4, 2.2), (13.8, 1.6), (13.8, -1.6)], 26), (0, 0, 0), (0, 0, 90))
    for k in range(6):
        a = tau * k / 6
        p = lambda r, t: (0, r * cos(a + t), r * sin(a + t))
        m.add(tube(red, [p(2, 0), p(6, 0.22), p(10.4, 0.16), p(14.4, 0)], [1.35, 0.95, 0.9, 1.3], 6, up=(1, 0, 0)))
    m.add(tube(BRASS, [(-5, 0, 0), (-4.6, 0, 0), (-2.6, 0, 0), (-2.2, 0, 0), (2.2, 0, 0), (2.6, 0, 0)], [1.8, 2.3, 2.3, 3.2, 3.2, 2.4], 14, closed=(True, True)))
    m.add(tube(STEEL, [(0.6, 11, 0), (2.4, 11, 0)], 1.0, 8))
    m.add(tube(Mat(0x2c2830, shine=0x585460), [(2.2, 11, 0), (2.6, 11, 0), (4.6, 11, 0), (6.4, 11, 0), (7, 11, 0)], [0.9, 1.4, 1.2, 1.6, 0.9], 10, closed=(True, True)))
    return m


def wire_post():
    """Tripwires: a steel stake 14 tall at the origin, the eye its wire goes through at y 9 toward +z, a lamp in a cage; the color given: its lamp"""
    m = lathe(STEEL, [(3.6, 0), (3.6, 0.5), (3.0, 1.1), (1.7, 1.6), (1.3, 2.4), (1.1, 3.0), (1.1, 7.6), (1.5, 8.0), (1.5, 9.8), (1.1, 10.2), (1.1, 11), (2.0, 11.4), (2.0, 12.0), (1.5, 12.3)], 12, closed=(False, True))
    m.add(lathe(Mat(0xf8d030, 0x201c18, 'stripe'), [(1.16, 3.6), (1.16, 7.0)], 12, uv=(2, 1)))
    m.add(ball(Mat(None, glow=True), (1.25, 1.6, 1.25), 10, 6), (0, 13.4, 0))
    for k in range(2):
        q = [(1.6 * sin(t) * (1 if k else 0), 13.0 + 2.2 * cos(t), 1.6 * sin(t) * (0 if k else 1)) for t in (-1.9, -1.0, 0, 1.0, 1.9)]
        m.add(tube(IRON, q, 0.2, 4))
    m.add(torus(CHROME, 1.05, 0.32, 12, 5), (0, 9, 2.0), (0, 0, 90))
    for k in range(3):
        a = tau * k / 3 + 0.5
        m.add(lathe(IRON, [(0.55, 0), (0.4, 0.4), (0, 0.45)], 6), (2.7 * sin(a), 0.9, 2.7 * cos(a)))
    return m


def vending():
    """Vending Machine: 48 wide, 92 tall on y 0, its front +z: a lit window (the color given) with rows of cans, a coin slot, buttons, a flap at the bottom"""
    m = Mesh()
    body, trim = Mat(0xc02038, 0x901020, 'worn'), Mat(0xf0f0f4, shine=0x808898)
    m.add(box(body, 48, 86, 34, 2.4, uv=0.04), (0, 46, 0))
    m.both(box(IRON, 8, 4, 28), (18, 2, 0))
    m.add(box(trim, 50, 13, 36, 2.0), (0, 86, 0))
    m.add(plate(Mat(0xffe040), [(-1, 6), (9, 6), (2, 1), (7, 1), (-6, -7), (-2, -1), (-7, -1)], 1.0, 0.2), (0, 86, 18.4))
    # The window, its shelves, the cans on them
    m.add(box(Mat(None, glow=True), 29, 46, 1.0), (-6, 54, 16.8))
    for y in (33.6, 48.6, 63.6):
        m.add(box(CHROME, 30, 1.4, 5), (-6, y, 18.4))
        for k, x in enumerate((-15.5, -6, 3.5)):
            c = (0x40a0f0, 0xf0a020, 0x50c860, 0xe050b0)[(k + int(y)) % 4]
            m.add(tube(Mat(c, shine=0xa0a0a0), [(x, y + 0.8, 18.8), (x, y + 8.6, 18.8), (x, y + 10, 18.8)], [2.7, 2.7, 1.9], 7, closed=(False, True)))
    m.add(box(trim, 32, 3, 3), (-6, 78, 17.4))
    m.add(box(trim, 32, 3, 3), (-6, 30, 17.4))
    for x in (-21.6, 9.6):
        m.add(box(trim, 3, 50, 3), (x, 54, 17.4))
    # At the right: the slot, a display, six buttons
    m.add(box(BLACK, 9.4, 40, 1.6), (17, 56, 17))
    m.add(box(Mat(0x60ff70, glow=True), 7.4, 4, 0.8), (17, 71.4, 18))
    for k in range(6):
        m.add(box(Mat((0xf0d040, 0xf0f0f0)[k & 1], shine=0x808080), 2.8, 2.8, 1.4), (15 + 4 * (k & 1), 64.6 - 4.2 * (k // 2), 18.2))
    m.add(box(CHROME, 1.4, 6, 1.4), (17, 46, 18.4))
    # The flap
    m.add(box(BLACK, 34, 13, 1.6), (-4, 17.6, 17))
    m.add(box(CHROME, 31, 10, 1.4), (-4, 18.4, 18), (14, 0, 0))
    return m


def pop_can():
    """...a can lying along x, 12 long, its middle at the origin, dented; the color given: its label"""
    dent = lambda x, y, z: (x, y, z) if (x - 1.4) ** 2 + (y - 2.6) ** 2 + (z - 2.4) ** 2 > 4 else (x, y * 0.86, z * 0.86)
    m = tube(Mat(None, shine=0xc0a0a0), [(-4.4, 0, 0), (-2, 0, 0), (0.4, 0, 0), (2.4, 0, 0), (4.4, 0, 0)], 3.5, 18, uv=(2, 1)).bend(dent)
    for s in (-1, 1):
        m.add(tube(CHROME, [(s * 4.4, 0, 0), (s * 5.3, 0, 0), (s * 5.7, 0, 0), (s * 5.9, 0, 0), (s * 5.7, 0, 0), (s * 5.4, 0, 0)], [3.5, 3.0, 3.1, 2.95, 2.75, 2.6], 18, closed=(False, True)))
    wave = [(-3.8, 0.4), (-2.2, 1.7), (-0.6, 1.5), (1.0, 0.5), (2.6, 0.5), (3.8, 1.4), (3.8, -0.2), (2.6, -1.0), (1.0, -0.9), (-0.6, 0.1), (-2.2, 0.3), (-3.8, -1.0)]
    for t in (0, 180):
        m.add(plate(Mat(0xffffff), wave, 0.3).bend(lambda x, y, z: (x, y, z + 3.5 * cos(y / 3.5))), (0, 0, 0), (t, 0, 0))
    m.add(plate(CHROME, [(-1.5, -0.5), (0.4, -0.8), (1.2, 0), (0.4, 0.8), (-1.5, 0.5)], 0.25), (5.65, 0, 0), (0, 90, 0))
    m.add(flat(BLACK, [(0.7, -0.6), (1.7, -0.7), (2.0, 0), (1.7, 0.7), (0.7, 0.6)]), (5.5, 0, 0), (0, 90, 0))
    return m


def popcorn():
    """Popcorn Belly: one, 7 across, its middle at the origin: white puffs burst out of a brown hull, butter on them"""
    w = Mat(0xfffbe8, shine=0x000410)
    m = Mesh()
    m.add(blob(w, [(1.7, 0.7, 0.4, 1.7), (-1.5, 1.1, -0.6, 1.6), (0.2, -0.6, 1.8, 1.55), (-0.2, -0.9, -1.6, 1.5), (0.3, 2.2, 0.8, 1.35), (0.6, 1.6, -1.4, 1.2)], 14, 9))
    m.add(lathe(Mat(0xb87028, 0x643008, 'clay'), [(0, -2.9), (1.1, -2.6), (1.5, -1.9), (1.2, -1.4)], 8, lambda a, i: 1 + 0.2 * sin(3 * a) * (i > 1)), (0, 0.2, 0.2))
    for x, y, z, r in ((1.6, 2.2, 1.2, 0.7), (-1.9, 2.4, -0.2, 0.6), (0.2, 0.7, 3.1, 0.55)):
        m.add(dome(Mat(0xffd858, shine=0x005060), r * 1.2, r, 0.3, 7), (x, y, z), (-60 if z < 2 else -20, 20 * x, 0))
    return m


def moth_feeler():
    """Moth Brain: a moth's left feeler, 13 long from the origin up and out (+x), combed on both sides"""
    c = Mat(0xd8b888, 0x906840, 'hair')
    line = [(0, 0, 0), (1.4, 4, 0.4), (4.0, 8.4, 0.4), (8.0, 11.6, -0.4)]
    m = tube(c, line, [0.55, 0.5, 0.42, 0.2], 5)
    for k in range(9):
        t = 0.16 + k * 0.095
        i = min(2, int(t * 3))
        p = [mix(line[i][q], line[i + 1][q], t * 3 - i) for q in range(3)]
        l = 3.4 * sin(pi * min(1, 0.2 + t * 0.85))
        for s in (-1, 1):
            m.add(loft(c, [(tuple(p), 0.3, 0.2), ((p[0] + s * l * 0.8, p[1] + l * 0.6, p[2] + l * 0.3), 0, 0)], 3))
    return m


def sponge_body():
    """Sponge Link: a block of sponge 17 wide, 20 tall, 11 deep around his chest at the origin (x is up his body, as in LIMB_UPPER's frame; +z his back): soft edges, holes all over, a scrubbing side in front, suds on its shoulders; the color given"""
    s = Mat(None, tex='clay')
    m = pillow(s, 20, 17, 9.4, 16, 2.4, 5.0, 0.02).bend(lambda x, y, z: (x, y, z + 0.7))
    m.add(pillow(Mat(0x46a854, 0x1c6030, 'fur'), 19.4, 16.4, 3.0, 12, 1.2, 6.0, 0.015, (6, 3)), (0, 0, -5.2))
    hole, lip = Mat(0x7c5408, 0x3c2404, 'ramp'), Mat(0xe0a828, 0xa87010, 'ramp')

    def pore(x, y, z, r, rot=(0, 0, 0)):
        p = lathe(lip, [(r * 1.25, -0.1), (r, 0.3)], 8).bend(lambda u, v, w: (u, -w * 0.9, v))
        p.add(lathe(hole, [(r, 0.3), (0, 0.12)], 8).bend(lambda u, v, w: (u, -w * 0.9, v)))
        m.add(p, (x, y, z), rot)

    for x, y, r in ((-6.6, 4.4, 1.6), (-2.6, -5.0, 1.3), (1.6, 3.4, 2.0), (6.2, -3.2, 1.7), (6.4, 5.4, 1.1), (-7.2, -4.8, 1.0), (0.2, -1.4, 1.1), (-3.4, 0.4, 0.9), (-0.8, 6.4, 0.9)):
        pore(x, y, 5.4, r)
    for x, z, r in ((-6, 1.2, 1.4), (-1.4, 2.6, 0.9), (1.4, 0, 1.7), (6.4, 2.0, 1.2)):
        for q in (-1, 1):
            pore(x, q * 8.5, z, r, (-90 * q, 0, 0))
    for y, z, r in ((-6, 2.0, 1.2), (5.6, 0, 1.4)):
        pore(10.0, y, z, r, (0, 90, 0))
    foam = Mat(0xf4faff, 0xb0c8e8, 'ramp', shine=0x606870)
    for x, y, z, r in ((9.8, 6.4, 3.4, 1.7), (10.4, 5.2, 1.8, 1.1), (9.6, -6.8, 2.6, 1.5), (7.4, 8.8, 3.8, 0.9), (10.2, -5.4, 4.2, 0.9)):
        m.add(ball(foam, (r, r, r), 7, 4), (x, y, z))
    return m


def cuckoo_door():
    """Cuckoo Clock: a carved door leaf 5 wide, 8 tall, hinged along the origin's y, reaching +x: a raised frame, a heart cut in it, iron straps"""
    w, d = Mat(0xb06c30, 0x64340f, 'wood'), Mat(0x8c5020, 0x4c2408, 'wood')
    m = Mesh().add(box(d, 4.6, 7.6, 0.6, 0.1, uv=0.2), (2.5, 0, 0))
    for y, h in ((3.5, 1.0), (-3.5, 1.0)):
        m.add(box(w, 5, h, 1.0, 0.2, uv=0.2), (2.5, y, 0.1))
    for x in (0.45, 4.55):
        m.add(box(w, 0.9, 8, 1.02, 0.2, uv=0.2), (x, 0, 0.1))
    heart = [(0, -1.5), (1.5, 0.2), (1.6, 1.0), (1.1, 1.5), (0.5, 1.4), (0, 0.9), (-0.5, 1.4), (-1.1, 1.5), (-1.6, 1.0), (-1.5, 0.2)]
    m.add(plate(w, [(x * 1.18, y * 1.18) for x, y in heart], 0.5, 0.18), (2.5, 0.3, 0.3))
    m.add(flat(Mat(0x200c04), [(x * 0.82, y * 0.82) for x, y in heart]), (2.5, 0.3, 0.68))
    for y in (-2.5, 2.5):
        m.add(plate(BRASS, [(-0.2, -0.36), (1.8, -0.3), (2.3, -0.6), (3.0, 0), (2.3, 0.6), (1.8, 0.3), (-0.2, 0.36)], 0.3, 0.1), (0, y, 0.72))
        m.add(tube(BRASS, [(0, y - 0.6, 0.4), (0, y + 0.6, 0.4)], 0.3, 7, closed=(True, True)))
    m.add(ball(BRASS, 0.4, 9, 6), (4.5, -0.6, 0.9))
    return m


def clock_face():
    """Cuckoo Clock: the clock on his chest, 13 across, facing +z: a carved ring, a cream dial with a brass rim, twelve marks, its hour hand, a wreath of leaves with two cones"""
    w = Mat(0x8c5020, 0x4c2408, 'wood', shine=0x604028)
    front = lambda x, y, z: (x, -z, y)
    m = lathe(w, [(0, -1.2), (6.2, -1.2), (7.0, 0.2), (6.6, 1.1), (5.8, 1.2), (5.3, 0.6)], 18, uv=(4, 1)).bend(front)
    m.add(lathe(Mat(0xfff8e4, 0xe0d0a8, 'clay'), [(5.5, 0.6), (0, 0.75)], 18).bend(front))
    m.add(torus(BRASS, 5.4, 0.34, 18, 4), (0, 0, 1.0), (90, 0, 0))
    m.add(torus(Mat(0x704010), 3.0, 0.12, 12, 3), (0, 0, 0.8), (90, 0, 0))
    for k in range(12):
        a = tau * k / 12
        m.add(box(BLACK, 0.55 if k % 3 == 0 else 0.4, 1.3 if k % 3 == 0 else 0.8, 0.25), (4.3 * sin(a), 4.3 * cos(a), 0.85), (0, 0, -k * 30))
    m.add(plate(BLACK, [(-0.22, -0.8), (0.22, -0.8), (0.22, 1.3), (0.8, 1.9), (0, 3.2), (-0.8, 1.9), (-0.22, 1.3)], 0.25), (0, 0, 1.05), (0, 0, 52))
    m.add(ball(BRASS, (0.6, 0.6, 0.35), 8, 4), (0, 0, 1.3))
    # The wreath
    for k in range(11):
        a = -125 + 25 * k
        big = 1.0 if k % 2 else 0.78
        leaf = Mat(0xa06428 if k % 2 else 0x5c8030, 0x502808 if k % 2 else 0x284010, 'leaves')
        m.add(loft(leaf, [((0, 5.8, -0.2), 0.6, 0.3), ((0.2, 7.2, 0.5 + 0.3 * (k % 2)), 2.3 * big, 0.4), ((0.1, 8.6, 0.5), 1.7 * big, 0.35), ((-0.3, 6.6 + 4 * big, 0), 0, 0)], 5, up=(0, 0, 1)), rot=(0, 0, a))
    for s in (1, -1):
        m.add(ball(Mat(0x784018, 0x3c1c08, 'ridges'), (1.2, 1.7, 1.2), 7, 5, uv=(3, 3)), (s * 1.6, 7.4, 1.3), (0, 0, s * -24))
    return m


def brown_owl():
    """Night Owl: a tawny owl 19 tall, facing +z, its feet at the origin: a speckled breast, a short tail behind; without its head (brown_owl_head at (0, 14, 0.4)) and wings (owl_wing from (+-4.6, 12, 0))"""
    f, b = Mat(0x8c6440, 0x503418, 'feather'), Mat(0xe8d4a8, 0xa88050, 'feather')
    m = loft(f, [((0, 1.4, -0.6), 0, 0), ((0, 2.6, -0.4), 3.6, 3.4), ((0, 6, 0), 5.2, 4.9), ((0, 10, 0.2), 5.1, 4.7), ((0, 13, 0.4), 4.2, 3.9), ((0, 15, 0.4), 0, 0)], 13, up=(0, 0, 1), uv=(4, 4))
    m.add(loft(b, [((0, 1.9, 2.2), 0, 0), ((0, 3.6, 3.0), 2.9, 1.7), ((0, 7, 3.4), 3.9, 2.4), ((0, 11, 3.3), 3.4, 2.1), ((0, 14.2, 3.0), 0, 0)], 10, up=(0, 0, 1), uv=(2, 3)))
    for x, y, r in ((-1.8, 5.2, 0.5), (0.4, 4.6, 0.45), (2.0, 6.0, 0.5), (-0.6, 7.2, 0.55), (-2.4, 8.4, 0.45), (1.4, 8.6, 0.5), (0, 10.2, 0.45), (2.4, 10.4, 0.4), (-1.6, 10.8, 0.4)):
        m.add(ball(Mat(0x7c5430), (r * 0.7, r * 1.5, 0.3), 5, 3), (x, y, 3.35 + 2.4 * math.sqrt(max(0.05, 1 - (x / 3.9) ** 2)) * (1.0 if y < 10 else 0.86)))
    for k in range(5):
        x = (k - 2) * 1.3
        m.add(loft(f, [((x * 0.7, 4.6, -3.4), 1.0, 0.4), ((x, 1.6, -5.6), 1.2, 0.35), ((x * 1.2, -1.6, -7.2), 0, 0)], 5, up=(0, 0.4, 1)))
    foot = Mat(0xd89028, 0x906010, shine=0x806020)
    for s in (1, -1):
        m.add(tube(foot, [(s * 2, 2.6, 0.8), (s * 2, 0.8, 1.2)], 0.7, 5))
        for a in (-0.5, 0, 0.5):
            m.add(tube(foot, [(s * 2, 0.8, 1.2), (s * 2 + 1.6 * sin(a), 0.7, 1.2 + 1.7 * cos(a)), (s * 2 + 2.2 * sin(a), 0, 1.2 + 2.6 * cos(a))], [0.5, 0.45, 0.1], 4))
    return m


def brown_owl_head():
    """...its head, 11 across, sitting on the origin: a pale mask around each eye, eyes (the color given), a hooked beak, two tufts"""
    f, b = Mat(0x8c6440, 0x503418, 'feather'), Mat(0xf0e0b8, 0xb89060, 'feather')
    m = ball(f, (5.6, 4.7, 4.8), 14, 8, uv=(4, 3)).bend(lambda x, y, z: (x, y + 3.4, z))
    for s in (1, -1):
        m.add(ball(b, (2.9, 3.2, 1.2), 12, 5, uv=(3, 1)), (s * 2.35, 3.6, 3.7), (0, s * 16, 0))
        m.add(ball(Mat(None, shine=0xffffff), (1.9, 1.9, 0.9), 11, 5), (s * 2.3, 3.7, 4.5), (0, s * 14, 0))
        m.add(ball(Mat(0x080808, shine=0xffffff), (0.95, 0.95, 0.5), 8, 4), (s * 2.25, 3.7, 5.15), (0, s * 14, 0))
        m.add(loft(f, [((s * 3.0, 6.6, 1.6), 1.7, 1.2), ((s * 4.2, 8.8, 1.4), 1.0, 0.8), ((s * 5.6, 11, 0.8), 0, 0)], 6, up=(0, 0, 1)))
        m.add(loft(Mat(0x4c3018, 0x2c1a0c, 'feather'), [((s * 0.5, 4.9, 5.5), 0, 0), ((s * 2.2, 6.6, 5.0), 0.7, 0.5), ((s * 4.8, 7.6, 3.4), 0, 0)], 5))
    m.add(loft(Mat(0xe8a030, 0x986010, 'ramp', shine=0xffe8b0), [((0, 3.6, 4.9), 0.8, 0.5), ((0, 2.8, 5.9), 0.8, 0.8), ((0, 1.6, 6.1), 0.5, 0.5), ((0, 0.7, 5.6), 0, 0)], 7, up=(0, 0, 1)))
    return m


def owl_lids():
    """...its eyes shut: two lids over them, lashes where they meet the cheek"""
    m = Mesh()
    f = Mat(0xd8a870, 0x744c28, 'feather')
    for s in (1, -1):
        m.add(ball(f, (2.15, 2.15, 1.15), 14, 7, uv=(3, 1)), (s * 2.3, 3.7, 4.6), (0, s * 14, 0))
        dark = Mat(0x2c1a0c)
        line = [(s * 0.5, 3.4, 5.5), (s * 1.3, 2.75, 5.8), (s * 2.3, 2.45, 5.85), (s * 3.2, 2.7, 5.5), (s * 4.0, 3.4, 4.85)]
        m.add(tube(dark, line, [0.08, 0.26, 0.3, 0.26, 0.08], 5))
        for (x, y, z), (dx, dy) in zip(line[1:4], ((-0.4, -0.8), (0.1, -0.95), (0.6, -0.8))):
            m.add(loft(dark, [((x, y, z), 0.16, 0.16), ((x + s * dx, y + dy, z + 0.35), 0, 0)], 4))
        m.add(tube(Mat(0x9c6c3c), [(s * 0.7, 4.6, 5.55), (s * 2.3, 5.2, 5.6), (s * 3.8, 4.6, 4.95)], [0.05, 0.2, 0.05], 4))
    return m


def owl_wing():
    """...its left wing, from its shoulder at the origin 17 along +x, three rows of feathers over each other, its front edge to +z"""
    a, b, c = Mat(0x8c6440, 0x503418, 'feather'), Mat(0xb08858, 0x6c4828, 'feather'), Mat(0xe0c89c, 0xa07c50, 'feather')
    m = loft(a, [((-0.6, 0, 0.6), 1.2, 1.4), ((3, 0.6, 1.6), 1.0, 1.9), ((8, 1.0, 2.2), 0.8, 1.6), ((13, 0.6, 1.2), 0.5, 1.1), ((16, 0, -0.4), 0, 0)], 7, up=(0, 0, 1), uv=(1, 2), closed=(True, False))
    for k in range(6):
        t = k / 5
        x, z = 1.5 + 11.5 * t, 1.0 + 0.8 * sin(3 * t)
        m.add(loft(b, [((x, 0.4, z), 0.9, 0.35), ((x + 0.6 + t * 1.4, 0.3, z - 3), 1.5, 0.3), ((x + 1 + t * 2.4, 0, z - 5.6), 0, 0)], 5, up=(0, 1, 0)))
    for k in range(7):
        t = k / 6
        x, z = 1.0 + 12.5 * t, 0.4 + 0.6 * sin(3 * t)
        m.add(loft(c if k % 2 else a, [((x, 0, z), 0.9, 0.3), ((x + 0.6 + t * 2.6, -0.2, z - 5), 1.45, 0.25), ((x + 1.0 + t * 4.6, -0.5, z - 9.4 + 2.4 * t), 0, 0)], 5, up=(0, 1, 0)))
    return m


def owl_folded():
    """...its left wing at rest: from the shoulder at the origin down along its side, the tips crossed over the tail"""
    a, b, c = Mat(0x7c5434, 0x442c14, 'feather'), Mat(0xc09c6c, 0x7c5834, 'feather'), Mat(0xf0dcb0, 0xb08c5c, 'feather')
    bone = [(1.2, -0.6, 0.2, 0, 0), (0, 0.2, 0.4, 2.6, 1.0), (-3.4, 1.0, -0.2, 3.9, 1.1), (-7.2, 0.6, -1.8, 3.5, 1.0), (-11, -1.6, -4.8, 2.0, 0.8), (-14.4, -4.0, -7.4, 0, 0)]
    m = loft(a, [((x, y, z), w, d) for y, x, z, w, d in bone], 9, up=(1, 0, 0), uv=(2, 3))

    def on(y, across, lift):
        """A point on its outside: this high, this far across it (-1 to 1)"""
        for p, q in zip(bone, bone[1:]):
            if y >= q[0]:
                t = (p[0] - y) / (p[0] - q[0])
                x, z, w, d = (p[k] + t * (q[k] - p[k]) for k in range(1, 5))
                return (x + d * math.sqrt(max(0, 1 - across * across)) + lift, y, z + w * across)
    for mat, top, n in ((b, -1.6, 5), (c, -5.0, 5), (b, -8.4, 3)):
        for k in range(n):
            q = 0.72 - 1.44 * k / (n - 1)
            m.add(loft(mat, [(on(top - 0.3 * k, q, -0.1), 0.7, 0.25), (on(top - 2.0 - 0.3 * k, q * 0.94, 0.15), 0.85, 0.3), (on(top - 3.9 - 0.3 * k, q * 0.8, 0.1), 0, 0)], 5, up=(1, 0, 0)))
    return m


def kick_boot():
    """Kick Him When He's Down: a big old boot 17 long, its toe to +z, its sole at y 0, its shaft up to 17: laces, a heel, a turned-down top"""
    l, s = Mat(0x985830, 0x542c10, 'leather', shine=0x907050), Mat(0x382818, 0x1c120a, 'ramp', shine=0x504840)
    m = loft(l, [((0, 3.0, -6.0), 0, 0), ((0, 4.0, -5.2), 2.8, 2.6), ((0, 5.0, -2), 3.5, 3.9), ((0, 4.7, 2), 3.5, 3.4), ((0, 4.0, 5.6), 3.9, 2.8), ((0, 3.7, 8.8), 3.6, 2.5), ((0, 3.3, 11.0), 2.2, 1.7), ((0, 3.1, 11.9), 0, 0)], 12, uv=(2, 2))
    m.add(loft(l, [((0, 5, -1.8), 3.4, 3.9), ((0, 9, -2.2), 3.3, 3.5), ((0, 13, -2.4), 3.6, 3.8), ((0, 16.4, -2.4), 4.1, 4.3)], 12, up=(0, 0, 1), uv=(2, 1)))
    m.add(lathe(Mat(0xc89058, 0x7c5028, 'leather'), [(3.7, 17.4), (4.6, 17.4), (5.0, 15.8), (4.4, 14.4)], 14), (0, 0, -2.4))
    m.add(lathe(Mat(0x201008), [(4.0, 16.8), (0, 15.6)], 12), (0, 0, -2.4))
    flat = lambda a, i: (abs(sin(a)) ** 6 + abs(cos(a)) ** 6) ** (-1 / 6)
    m.add(loft(s, [((0, 1.8, -6.2), 2.2, 0.6), ((0, 1.8, -5.4), 3.2, 0.7), ((0, 1.8, -1), 3.3, 0.7), ((0, 1.6, 2), 3.2, 0.7), ((0, 1.3, 5.6), 4.0, 0.8), ((0, 1.3, 9), 3.8, 0.8), ((0, 1.5, 11.4), 2.6, 0.7), ((0, 1.7, 12.5), 1.2, 0.5)], 12, shape=flat, closed=(True, True)))
    m.add(loft(s, [((0, 0.6, -6.2), 2.4, 0.7), ((0, 0.6, -5.2), 3.2, 0.8), ((0, 0.6, -1.4), 3.2, 0.8)], 12, shape=flat, closed=(True, True)))
    lace = Mat(0xf0e4c8, 0xb0a078)
    for k in range(4):
        y, z = 7.3 + 2.0 * k, 2.7 - 0.85 * k
        for d in (1, -1):
            m.add(tube(lace, [(-1.8 * d, y - 0.8, z - 0.7), (0, y, z + 0.1), (1.8 * d, y + 0.8, z - 0.9)], 0.32, 4))
    m.both(tube(lace, [(0.2, 13.8, 1.4), (2.4, 14.8, 2.6), (3.0, 12.4, 2.8), (0.4, 13.6, 1.6)], 0.3, 4))
    m.both(tube(lace, [(0.2, 13.6, 1.5), (1.6, 10.8, 2.8), (2.0, 9.0, 3.2)], 0.28, 4))
    return m


def trophy():
    """One-Upper: a cup of gold 24 tall from the origin up: a stone foot with a plate, a knot, two big ears, a star in front, wine-dark inside"""
    g = Mat(0xe0a020, 0x9c6408, 'ramp', shine=0xfff0a0)
    m = Mesh().add(box(Mat(0x38303c, 0x1c181f, 'stone', shine=0x706878), 10, 4, 10, 0.6), (0, 2, 0))
    m.add(box(g, 6, 2, 0.6, 0.15), (0, 2, 5))
    m.add(lathe(g, [(3.6, 4), (3.6, 4.6), (2.2, 5.4), (1.1, 6.8), (1.0, 8), (1.8, 8.8), (1.0, 9.6), (1.4, 10.4), (4.2, 12), (5.8, 14.6), (6.4, 18), (6.6, 21.4), (7.2, 22.4), (6.4, 22.6)], 18, uv=(1, 1)))
    m.add(lathe(Mat(0x7c4808, 0x3c1c04, 'ramp'), [(6.4, 22.6), (5.6, 17), (0, 13)], 14))
    m.both(tube(g, [(6.2, 20.6, 0), (8.8, 21.6, 0), (10.6, 19.6, 0), (10.2, 16.4, 0), (7.8, 14.4, 0), (5.2, 13.8, 0)], [0.8, 0.9, 0.9, 0.9, 0.8, 0.7], 6))
    star = [((3.0 if k % 2 == 0 else 1.25) * sin(k * pi / 5), (3.0 if k % 2 == 0 else 1.25) * cos(k * pi / 5)) for k in range(10)]
    m.add(plate(Mat(0xfff4c0, shine=0xffffff), star, 1.0, 0.5), (0, 17.4, 6.4), (-5, 0, 0))
    m.add(plate(Mat(0xd03028, shine=0xff9080), star, 1.0, 0.5), (0, 17.4, -6.4), (5, 180, 0))
    return m


def clock_hand():
    """...its minute hand, from the origin 5 along +y: a pierced blade of brass"""
    m = Mesh()
    m.add(plate(BRASS, [(-0.3, 0.5), (0.3, 0.5), (0.2, 2.6), (-0.2, 2.6)], 0.32, 0.1))
    # A ring in it, the point, a tail with a crescent
    m.add(torus(BRASS, 0.62, 0.17, 14, 5), (0, 3.25, 0), (90, 0, 0))
    m.add(plate(BRASS, [(-0.34, 3.8), (0.34, 3.8), (0.62, 4.15), (0, 5.4), (-0.62, 4.15)], 0.3, 0.1))
    m.add(plate(BRASS, [(-0.24, -0.5), (0.24, -0.5), (0.3, -1.0), (0.75, -1.2), (0, -1.75), (-0.75, -1.2), (-0.3, -1.0)], 0.3, 0.08))
    m.add(lathe(BRASS, [(0.75, -0.2), (0.75, 0.2), (0.55, 0.42), (0.3, 0.44), (0.24, 0.62), (0, 0.66)], 14), (0, 0, 0), (90, 0, 0))
    return m


def clock_swing():
    """...the pendulum, hanging from the origin 24 down (-y): a wooden rod, a brass disc with a sun on it, a leaf over it"""
    w = Mat(0x8c5020, 0x4c2408, 'wood', shine=0x604028)
    m = tube(w, [(0, 0.8, 0), (0, -18, 0)], [0.55, 0.45], 6, closed=(True, False))
    m.add(torus(BRASS, 0.8, 0.25, 8, 4), (0, 1.2, 0), (90, 0, 0))
    m.add(lathe(BRASS, [(0, 1.0), (2.4, 0.8), (3.7, 0.25), (3.9, 0), (3.7, -0.25), (2.4, -0.8), (0, -1.0)], 18), (0, -20.4, 0), (90, 0, 0))
    for s in (1, -1):
        for k in range(8):
            m.add(ball(Mat(0xffe088, shine=0xfff8d0), (0.35, 0.9, 0.2), 5, 3), (2.0 * sin(k * tau / 8), -20.4 + 2.0 * cos(k * tau / 8), s * 0.85), (0, 0, -k * 45))
        m.add(ball(Mat(0xffe088, shine=0xfff8d0), (0.9, 0.9, 0.3), 9, 4), (0, -20.4, s * 0.95))
    for s in (1, -1):
        m.add(loft(Mat(0x5c8030, 0x284010, 'leaves'), [((0, -13.6, 0), 0.3, 0.2), ((s * 1.6, -14.8, 0.2), 1.3, 0.3), ((s * 3.4, -14.0, 0), 0, 0)], 7, up=(0, 0, 1)))
    return m


def clock_weight():
    """...a weight on its chain: an iron fir cone, hanging from the origin 20 down (-y)"""
    m = Mesh()
    for k in range(6):
        m.add(torus(BRASS, 0.62, 0.2, 7, 3, squash=1.0), (0, -0.9 - k * 1.7, 0), (90, 90 * (k % 2), 0))
    c = Mat(0x6c4428, 0x2c1810, 'ridges', shine=0x806850)
    m.add(lathe(c, [(0.4, -10.4), (1.5, -11.2), (2.4, -13.2), (2.5, -15), (1.8, -17.6), (0.8, -19.4), (0, -20)], 12, shape=lambda a, i: 1 + 0.12 * cos(6 * a + i * pi), uv=(3, 5)))
    return m


def beehive():
    """Beehive Hat: a straw hive 26 across and 24 tall, its rim at the origin, its door toward +z, honey running out"""
    s = Mat(0xe8b848, 0x9c6818, 'hair')
    m = Mesh()
    rs = [11.6, 13.0, 12.6, 11.2, 8.8, 5.4]
    for k, r in enumerate(rs):
        m.add(torus(s, r - 2.3, 2.7, 13, 5, uv=(6, 1)), (0, 1.8 + 3.9 * k, 0))
    m.add(ball(s, (4.4, 2.6, 4.4), 10, 5), (0, 23.4, 0))
    m.add(ball(Mat(0x241004), (3.4, 3.6, 1.6), 10, 5), (0, 6.6, 12.2), (-6, 0, 0))
    honey = Mat(0xf0a010, shine=0xfff0a0)
    for x, l in ((-2.0, 4.6), (0.4, 6.4), (2.4, 3.4)):
        m.add(tube(honey, [(x, 4.6, 13.0), (x * 1.05, 4.6 - l * 0.6, 13.6), (x * 1.05, 4.6 - l, 13.4)], [0.8, 0.9, 1.3], 6, closed=(False, True)))
    return m


def claw_base():
    """Lobster Hands: a claw from the wrist at the origin along +x, 21 long: its joint, the swollen palm and the fixed finger (below, -y), blunt teeth along its edge, thorns outside"""
    r, d = Mat(0xe04018, 0x90180c, 'clay', shine=0x904838), Mat(0x481008, 0x200404, 'ramp', shine=0x805048)
    m = loft(Mat(0xc83010, 0x701008, 'clay', shine=0x804030), [((-4.4, 0, 0), 1.9, 1.9), ((-3.2, 0, 0), 2.9, 2.9), ((-1.4, 0.1, 0), 3.1, 3.1), ((-0.4, 0, 0), 2.2, 2.2)], 10, closed=(True, False))
    m.add(loft(r, [((-1.0, 0, 0), 2.2, 2.4), ((0.8, 0.2, 0), 3.7, 4.2), ((3.4, 0.4, 0), 4.7, 6.2), ((6.2, 0.2, 0), 5.0, 7.0), ((8.8, -0.8, 0), 4.7, 6.4), ((11.0, -2.9, 0), 3.8, 4.5), ((13.4, -4.5, 0), 3.1, 3.3), ((16.2, -5.0, 0), 2.4, 2.5), ((18.6, -4.4, 0), 1.7, 1.7)], 14, uv=(3, 2), closed=(True, False)))
    m.add(loft(d, [((18.4, -4.5, 0), 1.72, 1.72), ((20.2, -3.4, 0), 1.0, 1.0), ((21.4, -1.8, 0), 0, 0)], 9))
    ivory = Mat(0xffe8c8, 0xd09860, 'ramp', shine=0x605040)
    for k, (x, y, s) in enumerate(((10.4, 1.4, 1.35), (12.2, -0.3, 1.2), (13.9, -1.4, 1.35), (15.6, -2.1, 1.05), (17.2, -2.5, 0.95))):
        m.add(ball(ivory, (s, s * 0.9, s), 7, 4), (x, y, 0))
    # Thorns along its back and under it
    for x, y, a in ((1.6, 4.4, 24), (4.6, 6.7, 12), (7.6, 6.4, -14), (3.4, -5.8, 160), (7.4, -6.9, 180), (11, -7.0, 200)):
        m.add(tooth(2.4, 1.1, r), (x, y, 0), (0, 0, a))
    # Lighter below, spots on its sides
    for s in (1, -1):
        for x, y, q in ((3.4, 2.0, 1.1), (6.4, 3.0, 0.9), (6.2, -1.6, 1.3), (9.6, -3.0, 0.9)):
            m.add(ball(Mat(0xff8850, 0xe04818, 'ramp'), (q, q, 0.35), 7, 3), (x, y, s * (4.5 if x > 4 else 4.0) * (0.93 if y > 2 else 1)))
    return m


def claw_thumb():
    """...its other finger, hinged at the origin, 14 along +x, curving down, its tip dark"""
    r, d = Mat(0xe84820, 0x98200c, 'clay', shine=0x904838), Mat(0x481008, 0x200404, 'ramp', shine=0x805048)
    m = ball(Mat(0xc83010, 0x701008, 'clay', shine=0x804030), (2.3, 2.3, 3.0), 10, 6)
    m.add(loft(r, [((-0.8, 0, 0), 2.0, 2.0), ((1.4, 0.8, 0), 3.2, 3.3), ((4.4, 1.9, 0), 3.0, 3.1), ((7.6, 1.8, 0), 2.4, 2.5), ((10.4, 0.6, 0), 1.7, 1.8)], 12, uv=(3, 1), closed=(True, False)))
    m.add(loft(d, [((10.2, 0.7, 0), 1.75, 1.85), ((12.2, -0.9, 0), 1.0, 1.0), ((13.6, -3.0, 0), 0, 0)], 8))
    ivory = Mat(0xffe8c8, 0xd09860, 'ramp', shine=0x605040)
    for x, y, s in ((3.0, -1.3, 1.2), (5.0, -1.0, 1.1), (6.9, -0.7, 1.15), (8.7, -0.8, 0.9)):
        m.add(ball(ivory, (s, s * 0.9, s), 7, 4), (x, y, 0))
    for x, y, a in ((2.4, 3.8, 20), (5.4, 4.7, 4), (8.4, 3.8, -20)):
        m.add(tooth(2.0, 0.9, r), (x, y, 0), (0, 0, a))
    return m


def flea():
    """Fleas: one, 6 long, facing +z, crouched to jump: a shiny ringed brown back, big hind legs, six legs in all, a snout"""
    b, d = Mat(0x7c3818, 0x401808, 'ridges', shine=0xc08050), Mat(0x582410, shine=0x906040)
    m = loft(b, [((0, 2.6, -3.6), 0, 0), ((0, 3.0, -3.0), 1.0, 1.4), ((0, 3.6, -1.6), 1.5, 2.1), ((0, 3.6, 0.2), 1.35, 1.9), ((0, 3.0, 1.6), 0.95, 1.2), ((0, 2.6, 2.2), 0.8, 0.9)], 9, uv=(1, 3))
    m.add(ball(d, (0.95, 1.05, 1.0), 8, 5), (0, 2.4, 2.6))
    m.add(loft(d, [((0, 1.9, 3.2), 0.3, 0.3), ((0, 0.8, 3.7), 0, 0)], 4))
    m.both(ball(Mat(0xffffff), 0.52, 6, 4), (0.62, 2.8, 3.2))
    m.both(ball(BLACK, 0.26, 5, 3), (0.78, 2.8, 3.62))
    m.both(tube(d, [(0.3, 3.2, 3.2), (0.7, 4.2, 4.0), (1.0, 4.5, 5.0)], [0.14, 0.11, 0.05], 3))
    # The jumpers, folded; four small ones
    m.both(loft(d, [((0.9, 2.6, -1.6), 0.7, 0.8), ((2.0, 4.6, -0.4), 0.7, 0.8), ((2.4, 4.7, -0.4), 0.4, 0.5), ((2.6, 1.6, -3.4), 0.32, 0.34), ((2.7, 0.2, -2.6), 0.2, 0.2), ((2.9, 0, -1.2), 0, 0)], 5))
    for z, t in ((0.4, 0.2), (1.4, 1.6)):
        m.both(tube(d, [(0.8, 2.0, z), (2.0, 2.1, z + t * 0.6), (2.4, 0, z + t)], [0.32, 0.26, 0.1], 4))
    return m


def hungry_hat():
    """Hungry Hat: his cap turned into a mouth: the upper half, its hinge behind the origin, its brow over +z, 15 across: heavy-lidded eyes, gums and teeth down, the tail of the cap to -z; the color given: its cloth"""
    c = Mat(None, tex='cloth')
    m = loft(c, [((0, 0.6, 8.2), 6.2, 0.5), ((0, 2.6, 8.0), 7.4, 2.4), ((0, 4.6, 5.4), 8.1, 4.4), ((0, 5.6, 1.0), 8.3, 5.2), ((0, 5.6, -4), 7.4, 4.9), ((0, 4.8, -9), 5.7, 3.9), ((0, 3.0, -14.4), 4.0, 2.8), ((0, -0.4, -19.4), 2.6, 1.9), ((0, -5.0, -23), 1.3, 1.0), ((0.4, -9.0, -24), 0, 0)], 14, uv=(3, 3), closed=(True, False))
    # A rolled hem for a lip
    rim = [(7.7 * sin(a), 0.9 + 0.5 * cos(a), 1.0 + 7.6 * cos(a)) for a in [(k - 5) * 0.36 for k in range(11)]]
    m.add(tube(c, rim, 1.1, 6, uv=(1, 4), closed=(True, True)))
    m.add(tube(Mat(0xc03858, 0x701828, 'veins', shine=0x804048), [(x * 0.86, y - 0.7, z * 0.88) for x, y, z in rim], 1.0, 5, closed=(True, True)))
    ivory = Mat(0xfffbe8, 0xc8b480, 'ramp', shine=0x605840)
    for k in range(9):
        a = (k - 4) * 0.36
        big = k in (2, 6)
        m.add(tooth(4.4 if big else 2.7 + 0.5 * (k % 2), 1.25 if big else 0.95, ivory), (6.6 * sin(a), 0.6, 1.0 + 6.6 * cos(a)), (180, 0, 0))
    # Eyes sunk into the brow, angry lids over them
    for s in (1, -1):
        m.add(ball(Mat(0xfffbe8, shine=0x606058), (2.5, 2.8, 2.2), 11, 7), (s * 3.2, 7.4, 5.6))
        m.add(ball(Mat(0xe8a010, 0xa04808, 'ramp', shine=0xffe080), (1.3, 1.6, 0.6), 9, 4), (s * 2.7, 7.3, 7.5))
        m.add(ball(BLACK, (0.55, 1.3, 0.5), 6, 4), (s * 2.6, 7.3, 7.95))
        m.add(lathe(c, [(0, 3.1), (1.7, 2.6), (2.7, 1.2), (3.0, 0), (2.7, -0.3)], 11), (s * 3.2, 7.7, 5.5), (26, 0, -s * 24))
    m.add(loft(Mat(0x581018, 0x300810, 'ramp'), [((0, 0.9, 6.4), 6.2, 0.3), ((0, 1.2, 0), 7.0, 0.5), ((0, 1.4, -6), 5.4, 0.4)], 8, closed=(True, True)))
    return m


def hungry_jaw():
    """...the lower half: the brim, a lip and gums around it, teeth up, a long tongue"""
    c = Mat(None, tex='cloth')
    m = loft(c, [((0, -1.3, 8.4), 5.2, 0.5), ((0, -1.9, 6.6), 7.4, 1.3), ((0, -2.1, 2), 8.3, 1.8), ((0, -1.8, -3.6), 8.0, 1.8), ((0, -1.2, -8), 5.6, 1.3)], 14, uv=(3, 2), closed=(True, True))
    rim = [(7.6 * sin(a), -1.0, 1.4 + 7.2 * cos(a)) for a in [(k - 5) * 0.36 for k in range(11)]]
    m.add(tube(c, rim, 1.05, 6, uv=(1, 4), closed=(True, True)))
    m.add(tube(Mat(0xc03858, 0x701828, 'veins', shine=0x804048), [(x * 0.86, y + 0.7, z * 0.88) for x, y, z in rim], [0.2, 0.6] + [0.8] * 7 + [0.6, 0.2], 5, closed=(True, True)))
    for k in range(8):
        a = (k - 3.5) * 0.38
        m.add(tooth(3.8 if k in (1, 6) else 2.4 + 0.5 * (k % 2), 1.0, Mat(0xfffbe8, 0xc8b480, 'ramp', shine=0x605840)), (6.4 * sin(a), -0.4, 1.4 + 6.2 * cos(a)))
    # Two humps with a groove between them, out over the lip
    groove = lambda a, i: 1 - 0.34 * max(0.0, cos(a)) ** 6
    m.add(loft(Mat(0xf46880, 0xb02848, 'ramp', shine=0xa06068), [((0, -0.4, -4), 2.6, 1.0), ((0, 0.6, 0), 3.2, 1.3), ((0, 0.9, 4), 3.4, 1.3), ((0, 0.4, 8), 3.2, 1.1), ((0.3, -1.8, 11), 2.9, 1.0), ((0.8, -5, 12), 2.2, 0.8), ((1.0, -7.4, 11.4), 0, 0)], 12, shape=groove))
    return m


def arm_knot():
    """Knotted Arms: two sleeves tied into a pretzel in front of his chest, 18 wide in the plane of x and y around the origin, both hands sticking out; the color given: the sleeves"""
    c, s = Mat(None, tex='cloth'), Mat(0xf0c090, 0xd89868, 'ramp')
    pts = []
    for k in range(25):
        t = tau * k / 24
        pts.append((3.1 * (sin(t) + 2 * sin(2 * t)) * 0.95, 3.1 * (cos(t) - 2 * cos(2 * t)) * 0.85, 2.3 * sin(3 * t)))
    m = tube(c, pts, 1.75, 8, uv=(1, 6))
    m.both(tube(c, [(4.6, 5.0, 1.4), (7.4, 7.6, 0.4), (9.4, 9.4, -2.0)], [1.8, 1.9, 2.0], 7))
    for x in (1, -1):
        m.add(tube(s, [(x * 2.0, -6.0, 2.0), (x * 3.6, -8.4, 3.0)], [1.3, 1.4], 7), (0, 0, 0))
        for a in (-0.9, -0.3, 0.3, 0.9):
            m.add(tube(s, [(x * 3.6, -8.4, 3.0), (x * 4.4 + a * 1.4, -11.4, 3.6)], [0.7, 0.5], 5, closed=(False, True)))
    return m


def yoyo_half():
    """Yo-Yo Link: its half toward +z, 46 across, the axle's end at the origin; the color given: its shell, a gold star on it"""
    m = tube(Mat(None, shine=0xd0a0a0), [(0, 0, 0.6), (0, 0, 1.0), (0, 0, 2.0), (0, 0, 4.4), (0, 0, 6.8), (0, 0, 8.2), (0, 0, 8.6)], [4, 20, 22.4, 23, 21.2, 17.6, 15.4], 28, closed=(True, False))
    m.add(tube(GOLD, [(0, 0, 8.5), (0, 0, 9.2), (0, 0, 9.2), (0, 0, 8.6)], [15.6, 14.8, 14.0, 13.4], 28))
    m.add(lathe(Mat(0xfff4d8, shine=0x000b27), [(13.6, 0), (0, 0.6)], 24), (0, 0, 8.6), (90, 0, 0))
    # A star whose arms are folded along their middles
    for k in range(10):
        a, b = [((11.4 if j % 2 == 0 else 4.9) * sin(pi * j / 5), (11.4 if j % 2 == 0 else 4.9) * cos(pi * j / 5)) for j in (k, k + 1)]
        m.next().tri(GOLD, ((*b, 9.0), (0, 0)), ((*a, 9.0), (0, 0)), ((0, 0, 11.4), (0, 0)))
    for k in range(5):
        t = tau * (k + 0.5) / 5
        m.add(lathe(GOLD, [(0.8, 0), (0, 0.5)], 7), (11 * sin(t), 11 * cos(t), 8.8), (90, 0, 0))
    return m


def hamster_ball():
    """Hamster Ball: 80 across around the origin: two ribs that cross, rivets on them, a round door in its side (+x) with hinges and a latch, a paw on the other side: the clear plastic itself is air_bubble's"""
    m = Mesh()
    p, o, w = Mat(0x40a0f0, shine=0xc0e8ff), Mat(0xf08020, shine=0xffd0a0), Mat(0xf8fcff, shine=0xffffff)
    m.add(torus(p, 40, 1.7, 26, 5))
    m.add(torus(p, 40, 1.7, 26, 5), rot=(90, 0, 0))
    for k in range(8):
        if k % 4 == 2:
            continue
        a = tau * k / 8
        m.add(ball(w, (1.3, 1.3, 1.3), 5, 3), (41.2 * sin(a), 0, 41.2 * cos(a)))
        m.add(ball(w, (1.3, 1.3, 1.3), 5, 3), (41.2 * sin(a), 41.2 * cos(a), 0))
    m.add(torus(o, 15, 2.0, 18, 5), (37.0, 0, 0), (0, 0, 90))
    m.add(torus(w, 12.4, 0.8, 16, 4), (38.0, 0, 0), (0, 0, 90))
    for z in (-5, 5):
        m.add(tube(CHROME, [(36.6, -15.6, z - 2), (36.6, -15.6, z + 2)], 1.6, 8, closed=(True, True)))
    m.add(box(o, 3, 7, 5, 0.8), (38, 17, 0), (0, 0, 24))
    m.add(ball(CHROME, (1.4, 1.4, 1.8), 8, 5), (39.8, 17, 0))
    # A hamster was here
    paw = Mesh()
    paw.add(ball(o, (1.4, 5.0, 5.6), 10, 5))
    for y, z, r in ((6.6, -5.0, 2.0), (8.4, -1.7, 2.2), (8.4, 1.9, 2.2), (6.6, 5.2, 2.0)):
        paw.add(ball(o, (1.1, r * 1.2, r), 7, 4), (0, y, z), (0, 0, 0))
    m.add(paw, (-40.6, -2, 0))
    return m


def tutu():
    """Ballet: a tutu around his waist, 36 across, flat around the origin (y up): four ruffled layers of tulle, light from below, beads around the edge, a satin sash with a bow behind"""
    m = Mesh()
    for k, (r, y, c, d) in enumerate(((18, -2.0, 0xff70b4, 0xf04898), (17, -0.6, 0xff98cc, 0xff70b4), (15.4, 0.9, 0xffc0e0, 0xff90c8), (13, 2.0, 0xffe4f4, 0xffb0d8))):
        t = Mat(c, d, 'hair', glow=True, two=True)
        wave = lambda a, i, k=k: 1 + 0.035 * i * cos(8 * a + k * 1.7)
        l = lathe(t, [(4.4, 2.2), (r * 0.45, y + 1.3), (r * 0.75, y + 0.9), (r, y - 0.4)], 24, shape=wave, uv=(8, 1))
        m.add(l.bend(lambda x, h, z, r=r, k=k: (x, h + 0.09 * max(0.0, math.hypot(x, z) - 6) * sin(8 * math.atan2(z, x) + k * 2.1), z)))
    for k in range(12):
        a = tau * k / 12
        m.add(ball(Mat(0xffffff, shine=0xffffff), (0.5, 0.5, 0.5), 5, 3), (12.4 * sin(a), 2.5, 12.4 * cos(a)))
    s = Mat(0xf03890, 0xb01860, 'cloth', shine=0xc06090)
    m.add(lathe(s, [(4.7, 0.6), (5.7, 1.2), (5.8, 2.6), (5.2, 4.0), (4.6, 4.2)], 14, uv=(3, 1)))
    m.both(loft(s, [((0.4, 3.0, -5.8), 0.8, 0.9), ((2.6, 4.4, -6.8), 1.3, 2.2), ((5.4, 5.6, -7.2), 1.3, 2.8), ((7.2, 5.2, -6.8), 0.7, 1.9), ((7.6, 4.8, -6.6), 0, 0)], 10, up=(0, 1, 0.2)))
    m.add(ball(s, (1.3, 1.5, 1.1), 9, 5), (0, 3.0, -6.4))
    m.both(loft(s, [((0.6, 2.6, -6.4), 0.7, 0.4), ((1.8, 0.4, -9.0), 1.7, 0.35), ((2.8, -2.4, -12), 1.9, 0.3), ((3.8, -6.4, -14.6), 2.2, 0.3)], 8, closed=(False, True)))
    return m


def horse_body():
    """Dragged Along: a horse 56 at the shoulder, galloping to +z, without legs (horse_leg at (+-7, 34, 20) and (+-7, 34, -20)): wild eyes, a flying mane, a saddle with a rope ring behind"""
    h, mane = Mat(0x8c5028, 0x5c3014, 'fur'), Mat(0x281810, 0x100804, 'hair')
    m = loft(h, [((0, 42, -28), 0, 0), ((0, 42, -26), 7, 8), ((0, 41, -16), 10.6, 11.4), ((0, 38, 0), 10, 10.6), ((0, 40, 14), 9.4, 11.6), ((0, 45, 23), 6.4, 9.4)], 12, uv=(3, 3))
    m.add(loft(h, [((0, 42, 18), 6.4, 9.0), ((0, 53, 29), 4.6, 7.4), ((0, 63, 37), 3.9, 5.6), ((0, 67, 40), 3.6, 4.6)], 11, up=(0, 1, -1), uv=(2, 2)))
    m.add(loft(h, [((0, 71, 35), 0, 0), ((0, 69.4, 37), 4.0, 4.4), ((0, 66, 44), 4.2, 5.0), ((0, 60, 53), 3.0, 3.4), ((0, 57, 57), 3.2, 3.0), ((0, 56, 59), 0, 0)], 11, uv=(2, 2)))
    m.both(loft(h, [((2.4, 70, 36), 1.3, 1.0), ((3.2, 75.4, 34.6), 0, 0)], 5))
    m.both(ball(Mat(0xffffff), (0.9, 1.9, 1.9), 8, 4), (3.7, 66.6, 44.6), (0, 14, 0))
    m.both(ball(BLACK, (0.6, 0.9, 0.9), 6, 4), (4.4, 66.6, 45.2))
    m.both(ball(Mat(0x301008), (0.6, 1.0, 1.0), 6, 3), (2.6, 58.4, 57.4))
    m.add(loft(Mat(0xfff8e8), [((-2.0, 55.6, 57.6), 0.3, 0.6), ((0, 55.0, 58.8), 0.6, 1.0), ((2.0, 55.6, 57.6), 0.3, 0.6)], 5))
    # The mane, blown back
    for k in range(7):
        t = k / 6
        x, y, z = 0, mix(54, 74.6, t), mix(21, 34.4, t)
        m.add(loft(mane, [((x, y, z), 1.4, 2.6), ((x + (1 if k & 1 else -1) * 1.4, y + 2.4, z - 6), 1.2, 2.0), ((x, y + 1.0, z - 12), 0, 0)], 5))
    m.add(loft(mane, [((0, 46, -26.4), 1.8, 1.8), ((0, 49, -34), 3.4, 3.0), ((0, 46, -44), 3.0, 2.6), ((0, 41, -54), 0, 0)], 7, uv=(2, 1)))
    # Bridle, saddle, the ring
    m.add(torus(Mat(0xb02020), 4.0, 0.7, 12, 4), (0, 60.8, 51.4), (52, 0, 0))
    m.add(loft(Mat(0xb02020, 0x701010, 'leather'), [((0, 48.6, -11), 8.4, 2.4), ((0, 49.4, -4), 8.8, 2.6), ((0, 49.6, 6), 7.6, 2.8)], 10, closed=(True, True)))
    m.add(torus(Mat(0x603010), 11.2, 0.8, 16, 4), (0, 39.4, -2), (90, 0, 0))
    m.add(torus(CHROME, 2.4, 0.7, 9, 5), (0, 50.4, -14), (30, 0, 0))
    return m


def horse_leg():
    """...a leg of its, 34 long from the hip at the origin down, its hoof toward +z: a strong thigh, a knee, a feathered fetlock"""
    h = Mat(0x9c5a2c, 0x5c3014, 'fur')
    m = loft(h, [((0, 6, -0.6), 0, 0), ((0, 4, -0.4), 3.4, 5.2), ((0, -3, 0), 3.5, 5.4), ((0, -10, 0.6), 2.5, 3.4), ((0, -14, 1.0), 2.0, 2.4), ((0, -16.4, 1.2), 2.5, 3.0), ((0, -19, 0.6), 1.8, 2.0), ((0, -25, -0.4), 1.5, 1.7), ((0, -28, -0.6), 1.7, 2.0)], 10, up=(0, 0, 1), uv=(2, 3))
    m.add(loft(Mat(0xf4ece0, 0xb0a490, 'hair'), [((0, -24.6, -0.4), 1.6, 1.8), ((0, -27.6, -0.6), 2.2, 2.6), ((0, -30.6, -0.2), 3.0, 3.6)], 10, up=(0, 0, 1), uv=(3, 1)))
    for k in (-1.4, 0, 1.4):
        m.add(loft(Mat(0xf4ece0, 0xb0a490, 'hair'), [((k * 0.7, -27, -2.2), 1.0, 0.8), ((k, -31.6, -4.6), 0, 0)], 4))
    m.add(loft(Mat(0x282020, shine=0x605868), [((0, -30.0, 0.2), 2.4, 2.8), ((0, -34, 1.2), 3.2, 4.0)], 11, up=(0, 0, 1), closed=(False, True)))
    return m


def fishing_rod():
    """Gone Fishing: a rod 60 long, its cork grip at the origin, bending up and away along +z, a reel under it, its tip at (0, 34, 46)"""
    m = tube(Mat(0xc89858, 0x906030, 'clay'), [(0, -3, -6), (0, 0, -1), (0, 4, 5)], [1.3, 1.5, 1.2], 7, closed=(True, True))
    m.add(tube(Mat(0x603018, shine=0x806040), [(0, 4, 5), (0, 15, 20), (0, 26, 34), (0, 34, 46)], [0.95, 0.75, 0.5, 0.25], 5))
    m.add(tube(STEEL, [(-1.8, -0.4, 5.4), (1.8, -0.4, 5.4)], [2.6, 2.6], 10, closed=(True, True)))
    m.add(tube(STEEL, [(1.8, -0.4, 5.4), (3.4, -0.4, 5.4), (3.4, -3.4, 5.4), (4.8, -3.4, 5.4)], 0.45, 4))
    for t in (0.3, 0.62, 0.95):
        m.add(torus(CHROME, 0.9, 0.22, 7, 3), (0, 4 + 30 * t - 1.2, 5 + 41 * t), (60, 0, 0))
    return m


def rocket_pack():
    """Rocket Packs: two rockets side by side, 26 tall, their nozzles down at y -13, straps to +z; the color given: their noses and fins"""
    c = Mat(None, shine=0xa09090)
    m = Mesh()
    m.both(lathe(Mat(0xe8ecf4, shine=0x707888), [(3.2, -8), (4.0, -4), (4.0, 5)], 10), (4.4, 0, 0))
    m.both(lathe(c, [(4.0, 5), (3.4, 9), (1.8, 12.4), (0, 14)], 10), (4.4, 0, 0))
    m.both(lathe(IRON, [(3.0, -12.4), (1.8, -8.6), (3.2, -8)], 9), (4.4, 0, 0))
    for a in (70, 180, 290):
        m.both(plate(c, [(3.4, -3), (3.4, -9), (6.8, -12), (6.4, -8)], 0.6), (4.4, 0, 0), (0, a, 0))
    m.add(box(IRON, 4, 8, 3, 0.6), (0, -1, 0))
    m.both(tube(Mat(0x503020, 0x301810, 'leather'), [(4.4, 6, 3.4), (4.8, 8, 8), (4.8, 0, 11), (4.4, -6, 4)], 0.7, 4))
    return m


def war_drum():
    """On the Beat: a great war drum 60 across and 44 tall on y 0, a pale skin on top, rope laced around it, red and gold"""
    m = lathe(Mat(0xa82020, 0x681010, 'wood'), [(24, 3), (28, 12), (29.6, 22), (28, 33), (25, 41)], 16, uv=(5, 1))
    m.add(lathe(Mat(0xf0e0b8, 0xc8a870, 'leather'), [(26.6, 38), (27.0, 41.6), (25.4, 42.8), (0, 43.4)], 16))
    m.add(torus(GOLD, 26.6, 1.5, 16, 5), (0, 38, 0))
    m.add(torus(GOLD, 24.6, 1.6, 16, 5), (0, 3, 0))
    rope = Mat(0xe8d8b0, 0xa08850, 'bands')
    for k in range(8):
        a, b = tau * k / 8, tau * (k + 0.5) / 8
        p = lambda q, r, y: (r * sin(q), y, r * cos(q))
        m.add(tube(rope, [p(a, 27.6, 38), p((a + b) / 2, 30.4, 21), p(b, 25.6, 4)], 0.7, 3))
        m.add(tube(rope, [p(a, 27.6, 38), p(a - (b - a) / 2, 30.4, 21), p(a - (b - a), 25.6, 4)], 0.7, 3))
    return m


def drum_stick():
    """...what beats it: a stick from the origin along +z, 34 long, its felt head at the end"""
    m = tube(Mat(0xc89048, 0x885820, 'wood'), [(0, 0, -6), (0, 0, 26)], [1.2, 1.0], 6, closed=(True, False))
    m.add(ball(Mat(0xfff4e0, 0xd0b890, 'fur'), (5, 5, 6.4), 9, 6), (0, 0, 29))
    return m


def mover_cap():
    """Moving Day: a mover's cap on a folk's head (its frame: feet at the origin): blue, a peak to +z, a button, a badge"""
    c, d = Mat(0x3468c8, 0x142c60, 'cloth'), Mat(0x1c3878, shine=0x607090)
    six = lambda a, i: 1 + 0.02 * abs(cos(3 * a)) * (i > 0)
    m = loft(c, [((0, 44.0, 0), 6.1, 6.3), ((0, 45.6, 0), 6.7, 6.9), ((0, 47.2, -0.2), 6.6, 6.8), ((0, 48.6, -0.5), 5.0, 5.2), ((0, 49.3, -0.6), 2.4, 2.5), ((0, 49.5, -0.6), 0, 0)], 18, up=(0, 0, 1), uv=(4, 1), shape=six)
    m.add(loft(d, [((0, 42.9, 0), 6.0, 6.2), ((0, 42.9, 0), 6.35, 6.55), ((0, 44.2, 0), 6.4, 6.6), ((0, 44.2, 0), 6.0, 6.2)], 18, up=(0, 0, 1)))
    m.add(ball(d, (0.9, 0.5, 0.9), 8, 4), (0, 49.6, -0.6))
    peak = lambda u, v: (5.6 * sin(2.4 * (u - 0.5)) * (1 + 0.05 * v), 43.7 - 0.5 * v - 1.5 * v * v * abs(2 * u - 1) ** 1.5 - 0.7 * v ** 2, 5.8 * cos(2.4 * (u - 0.5)) + 4.8 * v * cos(1.7 * (u - 0.5)))
    m.add(sheet(d, peak, 10, 4).add(sheet(d, lambda u, v: tuple(np.array(peak(1 - u, v)) - (0, 0.35, 0)), 10, 4)))
    m.add(lathe(GOLD, [(1.7, 0), (1.5, 0.4), (0, 0.5)], 14), (0, 46.0, 6.6), (84, 0, 0))
    m.add(flat(Mat(0x7c4c10), [(-0.9, -0.7), (0.9, -0.7), (0.9, 0.2), (0, 0.9), (-0.9, 0.2)]), (0, 46.0, 7.18), (-6, 0, 0))
    return m


def roo_body():
    """Boxing Kangaroo: 64 tall, facing +z, a pouch in front, a heavy tail down to the ground behind, ears up; without its legs (roo_leg at (+-7, 17, -2)) and arms (from (+-7, 41, 4))"""
    f, p = Mat(0xc07c48, 0x804c28, 'fur'), Mat(0xf0d8b8, 0xc8a078, 'fur')
    m = loft(f, [((0, 10, -4), 0, 0), ((0, 12, -4), 7.4, 7.4), ((0, 19, -3), 10.8, 10.4), ((0, 28, -0.6), 9.8, 9.2), ((0, 38, 1.6), 7.6, 7.0), ((0, 45, 2.6), 4.8, 4.8), ((0, 50, 3.4), 3.8, 3.8)], 12, up=(0, 0, 1), uv=(3, 2))
    m.add(loft(p, [((0, 15, 5.8), 0, 0), ((0, 18, 5.4), 5.8, 2.6), ((0, 27, 5.6), 6.4, 3.4), ((0, 38, 6.0), 4.0, 2.8), ((0, 42, 5.4), 0, 0)], 9, up=(0, 0, 1)))
    # The pouch
    m.add(loft(f, [((0, 15.4, 7), 0, 0), ((0, 17, 7.4), 5.4, 3.6), ((0, 22, 8.2), 6.6, 4.4), ((0, 26, 8.0), 6.4, 4.6)], 10, up=(0, 0, 1)))
    m.add(torus(p, 5.6, 1.0, 12, 4, squash=0.62), (0, 26.2, 8.4))
    # Head
    m.add(loft(f, [((0, 57.4, -0.6), 0, 0), ((0, 56.8, 0.6), 3.8, 3.8), ((0, 54.8, 4), 4.6, 5.0), ((0, 52.4, 9), 3.2, 3.6), ((0, 50.8, 13), 2.4, 2.6), ((0, 50.4, 14.4), 0, 0)], 11))
    m.add(ball(BLACK, (1.5, 1.2, 1.0), 7, 4), (0, 51.8, 13.8))
    m.both(ball(Mat(0xffffff), (0.8, 1.5, 1.4), 7, 4), (3.9, 55.8, 5.6), (0, 18, 0))
    m.both(ball(BLACK, (0.6, 1.0, 0.9), 6, 4), (4.4, 55.8, 6.2), (0, 18, 0))
    m.both(loft(Mat(0x603818), [((1.6, 58.6, 6.8), 0, 0), ((3.6, 58.0, 6.2), 0.8, 0.6), ((5.0, 56.8, 4.8), 0, 0)], 4))
    m.both(loft(f, [((2.4, 57.4, 0), 1.7, 1.0), ((4.0, 63, -0.8), 2.1, 0.8), ((4.8, 68.6, -1.4), 0, 0)], 7, up=(0, 0, 1)))
    # Tail
    m.add(loft(f, [((0, 15, -8), 5.6, 5.6), ((0, 8, -16), 4.4, 4.4), ((0, 3.4, -26), 3.0, 3.0), ((0, 3, -38), 1.6, 1.6), ((0, 4, -44), 0, 0)], 9))
    return m


def roo_leg():
    """Boxing Kangaroo: its left leg, from the hip at the origin down to 17: a heavy thigh, a thin shank back to the heel, a long foot to +z with two claws"""
    f, d = Mat(0xc07c48, 0x804c28, 'fur'), Mat(0x2c1c14, shine=0x806858)
    m = loft(f, [((-0.6, 5.4, -0.4), 1.4, 2.0), ((0.4, 3.0, 0.2), 3.8, 5.6), ((1.2, -0.6, 1.4), 4.6, 6.8), ((1.4, -4.2, 3.2), 4.0, 5.4), ((1.2, -7.4, 4.0), 2.9, 3.6), ((0.9, -9.4, 1.6), 2.2, 2.6), ((0.7, -11.6, -2.0), 1.7, 1.9), ((0.6, -14.0, -5.6), 1.6, 1.8), ((0.6, -15.4, -7.2), 1.5, 1.5)], 12, up=(0, 0, 1), uv=(3, 3), closed=(True, True))
    m.add(loft(f, [((0.6, -14.4, -8.6), 0, 0), ((0.6, -14.8, -7.6), 1.6, 1.7), ((0.6, -15.0, -3), 1.9, 1.6), ((0.6, -15.0, 3), 2.2, 1.7), ((0.6, -15.3, 9), 2.4, 1.5), ((0.6, -15.7, 12.4), 1.8, 1.1), ((0.6, -16, 14), 0, 0)], 11, uv=(2, 3)))
    for x in (-0.6, 1.8):
        m.add(loft(d, [((x, -15.4, 12), 0.8, 0.8), ((x * 1.05, -15.8, 14.4), 0.6, 0.6), ((x * 1.1, -17, 16.4), 0, 0)], 6))
    return m


def kick_sign():
    """Kick Me: a sheet of paper 13 wide, 13 tall, facing +z, its middle at the origin, two strips of tape: KICK ME!"""
    m = Mesh()
    f = lambda u, v: (13 * (u - 0.5), 13 * (0.5 - v), 0.5 * math.sin(u * 3 + v * 4))
    m.add(sheet(Mat(0xfffdf0, 0x282020, 'kickme', two=True), f, 4, 4))
    for x in (-5.4, 5.4):
        m.add(box(Mat(0xe8dca0), 4, 1.7, 0.2), (x, 6.0, 0.6), (0, 0, 30 if x > 0 else -30))
    return m


def ant():
    """Ant Colony: one, 13 long, facing +z, walking: three parts and a waist, jointed legs, pincers, two bent feelers"""
    b, d = Mat(0x3c1c12, 0x200c08, 'ramp', shine=0xa07860), Mat(0x28120c, shine=0x705040)
    m = Mesh()
    m.add(loft(b, [((0, 3.0, -1.7), 0.5, 0.5), ((0, 3.3, -2.9), 1.9, 1.7), ((0, 3.5, -4.6), 2.3, 2.1), ((0, 3.2, -6.4), 1.5, 1.4), ((0, 2.8, -7.6), 0, 0)], 8))
    m.add(loft(b, [((0, 2.8, -1.8), 0.5, 0.5), ((0, 3.0, -0.6), 1.2, 1.2), ((0, 3.1, 0.7), 1.2, 1.2), ((0, 3.1, 1.6), 0.6, 0.6)], 7))
    m.add(loft(b, [((0, 3.2, 1.5), 0.6, 0.6), ((0, 3.5, 2.4), 1.7, 1.4), ((0, 3.3, 3.6), 1.6, 1.3), ((0, 2.8, 4.8), 0.8, 0.6)], 8, closed=(False, True)))
    m.both(ball(Mat(0x080808, shine=0xffffff), (0.4, 0.5, 0.5), 5, 3), (1.4, 3.9, 3.2))
    for z, a in ((-0.7, -2.2), (0.2, 0.2), (1.0, 2.4)):
        m.both(tube(d, [(0.8, 2.8, z), (2.5, 4.3, z + a * 0.4), (3.8, 1.6, z + a * 0.9), (4.7, 0, z + a * 1.2)], [0.34, 0.3, 0.22, 0.12], 3))
    m.both(tube(d, [(0.5, 4.4, 3.8), (1.3, 6.0, 4.6), (2.0, 5.0, 6.8)], [0.2, 0.18, 0.24], 3))
    m.both(tube(d, [(0.6, 2.7, 4.5), (1.2, 2.5, 5.5), (0.2, 2.3, 6.2)], [0.35, 0.26, 0.0001], 3))
    return m


def vacuum():
    """Vacuum Cleaner: worn on his back (the origin: his waist, he faces +z): a red canister 24 tall with a chrome band, a motor cap with vents, a quilted dust bag (its color given) with a white badge, a gauge, two wheels with hubs, straps; the hose goes on at (-7, 12, -8)"""
    r = Mat(0xd82838, shine=0xffa0a0)
    m = lathe(r, [(0, 1), (4.6, 1.2), (6.4, 2.6), (7.0, 5), (7.0, 17), (6.2, 19)], 14).bend(lambda x, y, z: (x * 1.08, y, z - 10))
    m.add(lathe(Mat(0x30343c, 0x181a20, 'ridges', shine=0x8890a0), [(6.6, 18.4), (6.7, 20.4), (5.2, 22.6), (2.4, 23.8), (0, 24)], 14, uv=(8, 1)).bend(lambda x, y, z: (x * 1.08, y, z - 10)))
    for y in (6.4, 16.2):
        m.add(lathe(CHROME, [(7.5, y), (7.9, y + 0.6), (7.9, y + 1.2), (7.5, y + 1.8)], 14), (0, 0, -10))
    # The bag: seams that pull it in
    quilt = lambda a, i: 1 + 0.05 * cos(7 * a)
    m.add(loft(Mat(None, tex='cloth'), [((0, 3.6, -13), 1.6, 1.2), ((0, 5.0, -15.4), 4.4, 3.0), ((0, 8.4, -17.4), 6.0, 4.3), ((0, 13, -18.2), 6.7, 5.0), ((0, 17.4, -17.6), 6.0, 4.4), ((0, 21.0, -15.6), 3.8, 2.8), ((0, 22.8, -12.6), 2.0, 1.6)], 14, up=(0, 0, 1), uv=(5, 4), shape=quilt))
    m.add(torus(CHROME, 2.2, 0.6, 12, 5), (0, 22.4, -12.6), (50, 0, 0))
    m.add(ball(Mat(0xfff8e8, 0xd8d0b8, 'ramp', shine=0x606060), (3.0, 2.2, 0.8), 11, 4), (0, 13.4, -22.8))
    m.add(plate(Mat(0xd82838), [(-1.7, 0.9), (-0.5, -0.9), (0.3, 0.4), (1.1, -0.9), (1.8, 0.9), (1.1, 0.9), (0.9, 0.1), (0.3, 1.2), (-0.4, 0.1), (-0.9, 0.9)], 0.3), (0, 13.4, -23.6), (0, 180, 0))
    # A gauge on its side, the socket of the hose
    m.add(lathe(CHROME, [(2.2, 0), (2.2, 1.0), (1.7, 1.3)], 12), (7.0, 12, -8), (0, 0, -90))
    m.add(ball(Mat(0xfff8e8), (0.4, 1.7, 1.7), 10, 4), (8.0, 12, -8))
    m.add(box(Mat(0xd02020), 0.3, 1.6, 0.35), (8.5, 12.6, -8), (28, 0, 0))
    m.add(tube(BLACK, [(-6.6, 12, -8), (-8.6, 12, -8)], [2.0, 1.7], 8, closed=(True, True)))
    m.both(tube(Mat(0x583420, 0x301810, 'leather'), [(4.0, 21, -5.4), (4.6, 23.4, -1.6), (5.0, 22.0, 3.6), (5.0, 15, 5.8), (5.0, 8, 5.6), (5.0, 3, -5)], 0.95, 5, uv=(1, 6)))
    m.both(box(BRASS, 2.4, 1.8, 0.6, 0.2), (5.0, 13.6, 6.5))
    m.both(tube(BLACK, [(5.2, 1.8, -13.4), (5.6, 1.8, -13.4), (7.4, 1.8, -13.4), (7.8, 1.8, -13.4)], [2.4, 3.0, 3.0, 2.4], 10, closed=(True, True)))
    m.both(ball(CHROME, (0.7, 1.5, 1.5), 8, 3), (7.8, 1.8, -13.4))
    return m


def vac_nozzle():
    """...its pipe, from the hand at the origin along +x to a wide mouth at 26, bristles in it"""
    m = tube(CHROME, [(-4, 0, 0), (18, 0, 0)], [1.1, 1.1], 8, closed=(True, False))
    m.add(tube(BLACK, [(-1.6, 0, 0), (3.4, 0, 0)], [1.6, 1.6], 7, closed=(True, True)))
    m.add(loft(Mat(0xd02838, shine=0xf09090), [((17, 0, 0), 1.5, 1.5), ((20, 0, 0), 3.6, 2.4), ((24, 0, 0), 7.0, 2.6), ((26, 0, 0), 7.2, 2.8)], 10, closed=(True, False)))
    m.add(loft(BLACK, [((25.6, 0, 0), 6.6, 2.2), ((25.7, 0, 0), 6.4, 2.0)], 10, closed=(False, True)))
    return m


def bomb_egg():
    """Egg Bombs: an egg 20 tall standing around the origin (its middle), speckled, a lit fuse's stub on top; the color given: its shell"""
    m = lathe(Mat(None, tex='clay'), [(0, -9.4), (3.6, -8.8), (6.4, -5.8), (7.4, -1.6), (6.6, 3.0), (4.2, 7.2), (1.8, 9.4), (0, 10)], 13, uv=(3, 2))
    for k in range(9):
        a, y = k * 2.4, -5 + (k * 5) % 12
        r = 7.3 * math.sqrt(max(0.05, 1 - ((y + 1.4) / 10.6) ** 2))
        m.add(ball(Mat(0x6c5034), (0.9, 0.7, 0.35), 6, 3), (r * sin(a), y, r * cos(a)), (0, math.degrees(a), 0))
    m.add(tube(BRASS, [(0, 9.2, 0), (0, 11, 0)], [1.7, 1.6], 8, closed=(False, True)))
    m.add(tube(Mat(0xe8d8b0, 0xa08850, 'bands'), [(0, 11, 0), (0.6, 13, 0), (2.0, 14.4, 0)], 0.5, 4))
    return m


def chick():
    """...what hatches: a chick 11 tall on y 0, facing +z, fat and yellow, an egg shell for a hat with a fuse"""
    y = Mat(0xffdc40, 0xe0a010, 'fur')
    m = loft(y, [((0, 1.8, 0), 0, 0), ((0, 2.2, 0), 2.4, 2.4), ((0, 4.6, 0), 3.8, 4.2), ((0, 7.0, 0.4), 3.2, 3.2), ((0, 8.8, 0.8), 2.4, 2.4), ((0, 9.8, 0.8), 0, 0)], 10, up=(0, 0, 1))
    m.both(ball(y, (0.8, 1.7, 1.9), 6, 4), (3.6, 4.8, -0.4), (-20, 0, 12))
    m.both(ball(BLACK, (0.4, 0.6, 0.5), 6, 4), (1.6, 7.6, 3.2))
    m.add(loft(Mat(0xf08018), [((0, 6.8, 3.0), 0.9, 0.7), ((0, 6.5, 4.8), 0, 0)], 5))
    m.both(tube(Mat(0xf08018), [(1.4, 2.4, 0), (1.5, 0.3, 0.2), (1.5, 0.2, 1.8)], [0.35, 0.35, 0.5], 4))
    m.add(lathe(Mat(0xfff8e8, 0xe0d0b0, 'clay', two=True), [(3.0, 8.0), (2.7, 9.6), (1.4, 10.8), (0, 11.2)], 9, shape=lambda a, i: 1 + (0.12 * cos(5 * a) if i == 0 else 0)), (0, 0, 0.6))
    m.add(tube(Mat(0x403830), [(0, 11, 0.6), (0.4, 12.4, 0.6)], 0.35, 4))
    return m


def guitar():
    """Power Chord: an electric guitar 46 long along +x, held by its neck near the origin, its body from 22 on: a flying V in red, white edges, strings toward +z"""
    red, w = Mat(0xd81428, shine=0xd0a0a0), Mat(0xfcf8f0, shine=0x030707)
    out = [(20, 2.4), (24, 5.4), (33, 11.4), (43, 14.6), (46.6, 13.4), (45.6, 9.8), (39, 4.6), (35, 0), (39, -4.6), (45.6, -9.8), (46.6, -13.4), (43, -14.6), (33, -11.4), (24, -5.4), (20, -2.4)]
    m = plate(red, out, 2.6, 0.7, edge=w)
    guard = [(22, 2.0), (28, 5.6), (36, 9.2), (37.4, 7.4), (33.4, 2.0), (33.4, -2.0), (30, -4.0), (24, -3.4), (22, -2.0)]
    m.add(plate(w, guard, 0.3, 0), (0, 0, 1.45))
    m.add(box(Mat(0x7c4420, 0x3c1c08, 'wood'), 1.9, 32, 1.5, 0.45, uv=0.08).bend(lambda x, y, z: (y, x, z)), (7.6, 0, 0.6))
    for x in (-5, -1.6, 1.6, 4.6, 7.4, 10, 12.4, 14.6, 16.6, 18.4, 20.2):
        m.add(box(CHROME, 0.3, 1.9, 0.25), (x, 0, 1.45))
    for x in (0, 6, 11.2, 15.6):
        m.add(spot(Mat(0xf8f8ff), 0.42, 0.42, 7), (x, 0, 1.4))
    for y in (-0.66, -0.22, 0.22, 0.66):
        m.add(tube(CHROME, [(-8, y, 1.7), (36, y, 2.1)], 0.08, 3))
    for x in (24.6, 28.4):
        m.add(plate(BLACK, bar_(2.0, 4.6), 1.0, 0.3), (x, 0, 1.6))
        for y in (-1.35, -0.45, 0.45, 1.35):
            m.add(spot(Mat(0xe8f0f8), 0.3, 0.3, 5), (x, y, 2.12))
    m.add(plate(CHROME, bar_(1.8, 5.2), 1.2, 0.4), (35, 0, 1.6))
    m.add(tube(CHROME, [(35.4, -1.8, 2.0), (36.6, -3.4, 3.4), (33, -5.6, 3.6), (29, -6.2, 3.2)], [0.3, 0.3, 0.3, 0.42], 5))
    m.add(plate(red, [(-5.6, 1.3), (-7.6, 2.8), (-13.6, 4.8), (-15.2, 3.6), (-12.4, 0.4), (-15.6, -3.2), (-13.4, -3.8), (-7.6, -2.4), (-5.6, -1.3)], 1.5, 0.35, edge=w))
    for x, y in ((-8.6, 2.6), (-11.8, 3.8), (-8.6, -2.3), (-12, -3.0)):
        m.add(tube(CHROME, [(x, y, 0), (x, y * 1.5, 0)], 0.25, 4))
        m.add(ball(CHROME, (0.65, 0.5, 0.75), 6, 4), (x, y * 1.62, 0))
        m.add(spot(CHROME, 0.45, 0.45, 6), (x, y * 0.72, 0.8))
    for x, y in ((38.6, 9.8), (41.4, 11.0)):
        m.add(lathe(GOLD, [(1.0, 0), (1.0, 0.7), (0.75, 1.1), (0, 1.15)], 10), (x, y, 1.3), (90, 0, 0))
    return m


def _note_head(m, x, y, flip=1):
    m.add(ball(Mat(None, shine=0xffffff), (2.8, 2.0, 1.4), 14, 8), (x, y, 0), (0, 0, 22 * flip))


def music_note():
    """Power Chord: a note 14 tall, facing +z, its middle at the origin, the color given: a head, a stem, a flag"""
    m = Mesh()
    c = Mat(None, shine=0xffffff)
    _note_head(m, -1.6, -5.4)
    m.add(tube(c, [(0.75, -5, 0), (0.75, 7.0, 0), (0.75, 7.4, 0)], [0.5, 0.55, 0.3], 8, closed=(False, True)))
    m.add(loft(c, [((0.75, 7.0, 0), 0.6, 1.0), ((1.3, 5.2, 0), 0.7, 1.35), ((3.0, 3.4, 0), 0.7, 1.15), ((4.7, 1.6, 0), 0.6, 0.85), ((5.1, -0.4, 0), 0.45, 0.6), ((4.5, -2.2, 0), 0.3, 0.35), ((3.8, -3.2, 0), 0, 0)], 8, closed=(True, False)))
    return m


def music_notes():
    """...two of them 14 tall under one beam"""
    m = Mesh()
    c = Mat(None, shine=0xffffff)
    for x, y in ((-5.0, -5.8), (2.6, -4.4)):
        _note_head(m, x, y)
        m.add(tube(c, [(x + 2.35, y + 0.4, 0), (x + 2.35, y + 11.6, 0)], 0.5, 8, closed=(False, True)))
    beam = [(-3.2, 4.6), (5.5, 6.0), (5.5, 8.2), (-3.2, 6.8)]
    m.add(plate(c, beam, 1.6, 0.4))
    m.add(plate(c, [(-2.7, 2.4), (5.0, 3.7), (5.0, 4.9), (-2.7, 3.6)], 1.2, 0.3))
    return m


def spear_head():
    """Get Over Here: a barbed kunai 22 long flying to +z, a ring for its rope at -z"""
    m = Mesh()
    s, e = Mat(0x586478, shine=0xb8c8e0), CHROME
    # A blade with a ridge down its middle, each side lighter toward its edge
    for k in (-1, 1):
        rim = [(0.9, 0.2), (3.9, 3.4), (3.0, 7.6), (0, 14.6)]
        for (x0, z0), (x1, z1) in zip(rim, rim[1:]):
            mid = lambda z: (0, k * (1.35 if z < 9 else 1.35 * (14.6 - z) / 5.6), z)
            for side in (-1, 1):
                q = [((side * x0, 0, z0), (0, 0)), ((side * x1, 0, z1), (0, 0)), (mid(z1), (0, 0)), (mid(z0), (0, 0))]
                if side * k > 0:
                    q = [q[0], q[1], q[2], q[3]]
                else:
                    q = [q[3], q[2], q[1], q[0]]
                if x1 == 0:
                    m.tri(e, *[p for p in q if p is not q[2]]) if False else m.quad(e, *q)
                else:
                    m.quad(e, *q)
                m.next()
    # Barbs that point back
    m.both(loft(s, [((1.2, 0, 3.6), 1.1, 0.9), ((4.4, 0, 2.2), 0.9, 0.7), ((6.6, 0, -2.2), 0, 0)], 5))
    m.add(loft(GOLD, [((0, 0, 1.6), 1.9, 1.7), ((0, 0, 0.2), 1.9, 1.7)], 8, closed=(True, True)))
    m.add(tube(Mat(0xe0b020, 0x805010, 'bands'), [(0, 0, 0.6), (0, 0, -2.6), (0, 0, -5.8)], [1.15, 1.35, 1.1], 8, uv=(1, 4)))
    m.add(torus(s, 2.0, 0.55, 12, 5), (0, 0, -7.6), (0, 0, 90))
    return m


def gravity_gun():
    """Gravity Gun: 34 long along +x from its grips at the origin: a ribbed gray drum, an orange housing with vents, a coil and a glowing core (the color given), three jointed claws around its muzzle, cables, a dial"""
    o, g, d = Mat(0xe87c18, 0xa84808, 'worn', shine=0xffd8a0), Mat(0x606878, 0x343840, 'worn', shine=0x9098a8), Mat(0x24262c, shine=0x606878)
    glow = Mat(None, glow=True)
    m = tube(g, [(-10.4, 2, 0), (-9.6, 2, 0), (-8.4, 2, 0), (1.6, 2, 0), (2.6, 2, 0)], [2.2, 3.6, 4.4, 4.7, 3.8], 11, uv=(3, 1), closed=(True, True))
    for x in (-7, -2.4):
        m.add(tube(d, [(x - 0.5, 2, 0), (x - 0.3, 2, 0), (x + 0.3, 2, 0), (x + 0.5, 2, 0)], [4.6, 5.0, 5.0, 4.6], 11))
    m.add(tube(o, [(2.2, 2, 0), (3.2, 2, 0), (6, 2, 0), (10, 2, 0), (12.2, 2, 0), (12.8, 2, 0)], [4.0, 5.6, 6.0, 5.4, 4.2, 3.4], 12, uv=(3, 1), closed=(True, True)))
    # Vents that glow, all around
    for k in range(5):
        a = 72 * k + 36
        v = Mesh()
        v.add(box(d, 4.6, 0.7, 1.9), (6.6, 5.7, 0))
        v.add(box(glow, 3.6, 0.5, 0.9, 0.0), (6.6, 6.0, 0))
        m.add(v, (0, 2, 0), (a, 0, 0))
    # The coil and what it holds in
    m.add(tube(d, [(12.4, 2, 0), (14.4, 2, 0)], [2.8, 2.4], 10, closed=(False, True)))
    for x, r in ((13.8, 3.0), (15.6, 2.6)):
        m.add(torus(Mat(0xc87830, shine=0xffd8a0), r, 0.42, 9, 3), (x, 2, 0), (0, 0, 90))
    m.add(ball(glow, (2.0, 1.7, 1.7), 8, 5), (16.8, 2, 0))
    m.add(tube(g, [(-4, -1.6, 0), (-4.6, -4.4, 0), (-5.4, -7.6, 0)], [1.5, 1.3, 1.7], 8, closed=(True, True)))
    m.add(tube(d, [(-4.3, -3.0, 0), (-5.2, -6.8, 0)], [1.75, 1.75], 8, closed=(True, True)))
    m.add(tube(g, [(6, -2.6, 0), (6.4, -7.4, 0)], [1.5, 1.7], 8, closed=(True, True)))
    m.add(tube(d, [(6.1, -4.2, 0), (6.4, -6.9, 0)], [1.8, 1.8], 8, closed=(True, True)))
    for a in (90, 210, 330):
        c = Mesh()
        c.add(tube(o, [(10.4, 5.0, 0), (13.4, 8.2, 0), (17, 9.2, 0)], [1.5, 1.7, 1.2], 6, closed=(True, True)))
        c.add(ball(g, (1.7, 1.7, 1.9), 9, 5), (17.2, 9.0, 0))
        c.add(tube(o, [(17.2, 9.0, 0), (21.4, 7.6, 0), (24.2, 4.2, 0), (24.6, 2.6, 0)], [1.2, 1.3, 0.8, 0.0001], 6))
        m.add(c, (0, 2, 0), (a - 90, 0, 0))
    for z, k in ((1.2, 0xd82018), (0, 0xf0c020), (-1.2, 0x2058d0)):
        m.add(tube(Mat(k, shine=0xa0a0a0), [(-8, 6.0, z), (-4, 8.4 + 0.3 * z, z * 1.5), (1, 8.8, z * 1.2), (5, 7.0, z * 0.8)], 0.42, 4))
    m.add(ball(Mat(0xf0f4e0, shine=0xffffff), (1.3, 1.3, 0.4), 7, 3), (-0.4, 4.4, 4.0), (-30, 0, 0))
    return m


def pillow(mat, w, h, d, seg=20, rim=2.2, hard=5.0, dent=0.0, uv=(4, 2)):
    """A block with soft edges, w along x, h along y, d along z, its cut a rounded square; dent: how much its faces swell and sink"""
    def cut(a, i):
        k = (abs(sin(a)) ** hard + abs(cos(a)) ** hard) ** (-1 / hard)
        return k * (1 + dent * sin(3 * a + i * 1.9) * sin(i * 1.3 + 2 * a))
    x = w / 2
    line = [(-x, 0.82), (-x + rim * 0.35, 0.93), (-x + rim, 1.0), (-x * 0.42, 1.0), (0, 0.99), (x * 0.42, 1.0), (x - rim, 1.0), (x - rim * 0.35, 0.93), (x, 0.82)]
    # (A loft along x has its width along -z and its height along y)
    return loft(mat, [((p, 0, 0), d / 2 * k, h / 2 * k) for p, k in line], seg, uv=uv, shape=cut, closed=(True, True))


def spider_body():
    """Down Came the Spider: a giant spider, its head toward +y (the way it hangs is up to the frame), 70 long, its back to -z: a fat striped abdomen, eight eyes, fangs; its legs: spider_leg"""
    f, d = Mat(0x48304c, 0x181018, 'fur'), Mat(0xe85028, 0x801808, 'fur')
    # The abdomen is widest at two thirds of its length; rings of orange fur across its back, spinnerets at its end
    m = loft(f, [((0, -47, -3), 0, 0), ((0, -45, -3), 4, 4), ((0, -40, -4), 11, 11), ((0, -32, -6), 17, 17), ((0, -22, -7), 19, 18.4), ((0, -12, -5), 15, 14), ((0, -5, -1), 8, 8), ((0, -2, 0), 4.4, 4.4)], 16, up=(0, 0, 1), uv=(5, 4))
    m.both(loft(BLACK, [((1.4, -45, -2), 1.3, 1.3), ((2.0, -50, -1), 0, 0)], 5))
    for y, rx, rz, cz, w in ((-37, 14.4, 14.4, -5, 1.7), (-28, 18.0, 17.8, -6.4, 2.3), (-18, 17.6, 16.8, -6.2, 2.0)):
        # (Chevrons, on the skin)
        m.add(loft(d, [((x * rx, y + 3.0 - 5.4 * abs(x), cz - rz * math.sqrt(1 - x * x)), 1.6 * (1 - 1.1 * x * x), w * (1 - 1.1 * x * x) if abs(x) < 0.9 else 0) for x in (-0.86, -0.6, -0.3, 0, 0.3, 0.6, 0.86)], 7, up=(0, 1, 0), uv=(1, 4)))
    # The red hourglass below
    m.add(loft(Mat(0xff3018, 0xa81008, 'fur'), [((0, -34, 10.4), 3.6, 1.4), ((0, -26, 11.6), 1.0, 1.2), ((0, -18, 9.4), 3.4, 1.4)], 6, up=(0, 0, 1), closed=(True, True)))
    m.add(loft(f, [((0, -7, -1), 4, 4), ((0, -2, 0), 7, 6), ((0, 6, 0), 12, 9.6), ((0, 14, 0), 11, 9.4), ((0, 21, 1), 8, 7.4), ((0, 25.4, 1.6), 4, 4), ((0, 27, 2), 0, 0)], 14, up=(0, 0, 1), uv=(4, 2)))
    for x, y, z, r in ((3.2, 23.6, 6.2, 2.7), (7.4, 19.6, 5.6, 2.0), (2.6, 27.0, 2.6, 1.5), (6.2, 23.8, 0.6, 1.5)):
        m.both(ball(Mat(0xff3020, shine=0xffc0b0), r, 9, 6), (x, y, z))
    m.both(loft(f, [((2.8, 19, 6.6), 2.6, 2.6), ((4.0, 23, 11.4), 2.6, 2.4), ((3.8, 26, 13.4), 1.8, 1.8)], 8, uv=(1, 1)))
    m.both(loft(Mat(0x201820, shine=0x908090), [((3.8, 25, 13.0), 1.7, 1.7), ((3.4, 30, 14.6), 1.1, 1.1), ((1.4, 34, 13.0), 0, 0)], 7))
    # Feelers
    m.both(tube(f, [(6.4, 18, 5), (10, 26, 9), (8, 33, 10)], [1.5, 1.5, 0.8], 6, closed=(False, True)))
    return m


def spider_leg():
    """...a leg, from its body at the origin out along +x, up at the knee and down: 62 wide, 34 below"""
    f, d = Mat(0x48304c, 0x181018, 'fur'), Mat(0xe85028, 0x801808, 'fur')
    m = loft(f, [((0, 0, 0), 2.4, 2.6), ((9, 7.4, 0), 3.2, 3.4), ((20, 15.4, 0), 2.8, 3.0), ((28, 18.4, 0), 2.7, 2.7), ((34, 13, 0), 2.6, 2.7), ((43, -2, 0), 2.0, 2.0), ((52, -18, 0), 1.6, 1.6), ((60, -31, 0), 1.0, 1.0), ((62, -34, 0), 0, 0)], 7, uv=(1, 5))
    for x, y, a, r in ((26.6, 18.2, 74, 2.9), (45.4, -6.4, 28, 2.1)):
        m.add(torus(d, r, 0.9, 10, 5, uv=(4, 1)), (x, y, 0), (0, 0, a))
    # Bristles
    for x, y, k in ((14, 12.6, 1), (22, 18.4, 1), (37, 9, 1), (41, 2, -1), (49, -12, 1), (54, -21, -1)):
        m.add(loft(Mat(0x281828), [((x, y, 0), 0.5, 0.5), ((x + k * 3.2, y + 3.4, k * 1.0), 0, 0)], 3))
    return m


def cocoon():
    """...Link in its silk: a white bundle 50 tall around the origin's y, from y 0 to 50, wound around and around, his face free at (0, 40, 9)"""
    s, t = Mat(0xf8f8ff, 0xa8a8c0, 'hair'), Mat(0xffffff, 0xc8c8dc, 'hair')
    m = lathe(s, [(0, -1), (3.6, 0), (6.4, 3), (8.8, 9), (10.2, 17), (10.8, 25), (10.0, 31), (8.4, 35), (7.4, 38)], 15, uv=(6, 3), shape=lambda a, i: 1 + 0.03 * sin(3 * a + i * 1.9))
    # Strands across each other, none level
    for y, r, a, b in ((5, 7.8, 16, 6), (11, 9.5, -18, 10), (16, 10.3, 12, -20), (21, 10.8, -14, -12), (26, 10.9, 18, 14), (31, 10.2, -10, 16), (35, 8.8, 8, -14)):
        m.add(torus(t, r, 0.75, 16, 5, uv=(3, 1)), (0, y, 0), (a, 0, b))
    # A loose end
    m.add(tube(Mat(0xffffff, two=True), [(6.4, 3, 2), (9.4, -1, 4), (8.6, -6, 6)], [0.8, 0.5, 0.2], 4))
    return m


def tumbleweed():
    """Tumbleweeds: a ball of dry thorny twigs 80 across around the origin"""
    a, b = Mat(0xb08848, 0x684820, 'wood'), Mat(0x8c6830, 0x503818, 'wood')
    m = Mesh()
    for k in range(11):
        t, r = k * 137.5, 36 + (k * 7) % 5
        pts = []
        for i in range(8):
            q = tau * i / 7
            wob = r * (1 + 0.09 * sin(q * 3 + k))
            pts.append((wob * cos(q), wob * sin(q), 7 * sin(q * 2 + k * 1.3)))
        m.add(tube(a if k & 1 else b, pts, 1.5, 4, uv=(1, 6)), (0, 0, 0), (t, k * 53, 0))
    for k in range(26):
        y = 1 - 2 * (k + 0.5) / 26
        q = k * 2.39996
        s = math.sqrt(1 - y * y)
        d = (s * cos(q), y, s * sin(q))
        m.add(loft(a, [(tuple(34 * v for v in d), 1.3, 1.3), (tuple((44 + k % 3 * 3) * v for v in d), 0, 0)], 3))
    return m


def beach_ball():
    """Beach Ball: 100 across around the origin: six bright stripes, white caps, a valve"""
    m = Mesh()
    cs = (0xf03838, 0xffffff, 0x3080f0, 0xffffff, 0xffc820, 0xffffff)
    for k, c in enumerate(cs):
        a0 = tau * k / 6
        mt = Mat(c, shine=0x706868)
        m.add(sheet(mt, lambda u, v, a0=a0: (50 * sin(pi * (0.09 + 0.82 * v)) * sin(a0 + tau * u / 6), 50 * cos(pi * (0.09 + 0.82 * v)), 50 * sin(pi * (0.09 + 0.82 * v)) * cos(a0 + tau * u / 6)), 4, 9))
    for s in (1, -1):
        m.add(lathe(Mat(0xf4f4ff, shine=0x707078), [(14.4, 47.9), (7.6, 49.6), (0, 50.4)], 14), (0, 0, 0), (0 if s > 0 else 180, 0, 0))
    m.add(tube(Mat(0xf4f4ff, shine=0x707078), [(0, 50, 0), (0, 52, 0)], [2.4, 2.0], 8, closed=(False, True)))
    return m


def gravestone():
    """Open Grave: a mossy headstone 44 tall, 34 wide, 8 deep on y 0, facing +z: RIP LINK, a crack, grass at its foot"""
    st = Mat(0x9098a0, 0x586068, 'stone')
    out = [(-17, 0), (17, 0), (17, 27), (14.6, 34), (9, 40), (0, 43), (-9, 40), (-14.6, 34), (-17, 27)]
    m = plate(st, out, 8, 1.2, uv=0.04)
    m.add(sheet(Mat(0xa0a8b0, 0x303840, 'rip'), lambda u, v: (-12.6 + 25.2 * u, 35 - 25.2 * v, 4.12), 2, 2))
    m.add(box(st, 42, 5, 14, 1.2, uv=0.05), (0, 2.4, 0))
    moss = Mat(0x5c8c38, 0x304c1c, 'leaves')
    for x, y, z, r in ((-13, 5.6, 4, (6, 2.2, 3)), (12, 34.4, 1, (5, 2.4, 4.4)), (-8, 40.4, 0, (5.4, 1.4, 4.4)), (15, 5.4, 4, (4, 2.0, 2.6))):
        m.add(ball(moss, r, 7, 4), (x, y, z))
    for x in (-19, -9, 6, 18):
        for a in (-16, 6, 22):
            m.add(loft(Mat(0x68a040, 0x3c6820, 'veins'), [((x, 0, 8), 0.7, 0.3), ((x + a * 0.16, 7 + (x + a) % 3, 8.6), 0, 0)], 3, up=(0, 0, 1)))
    return m


def grave_pit():
    """...the grave before it: a hole 34 wide, 68 long (its head at z -34) seen from above, flat on y 0: dark walls, earth heaped along its edges"""
    m = Mesh()
    e, d = Mat(0x7c5430, 0x402814, 'stone'), Mat(0x1c1008)
    m.add(sheet(d, lambda u, v: (-16 + 32 * u, 0.4, -33 + 66 * v), 1, 1))
    wall = Mat(0x4c301a, 0x24140a, 'stone')
    for s in (-1, 1):
        m.add(loft(wall, [((s * 15.4, 0.5, -33), 3.4, 0.5), ((s * 15.4, 0.6, 33), 3.4, 0.5)], 6))
    m.add(loft(wall, [((-16, 0.5, -32), 0.6, 3.4), ((16, 0.5, -32), 0.6, 3.4)], 6, up=(0, 0, 1)))
    for k in range(17):
        t = k / 17
        q = t * 4
        x, z = ((-19, -34 + 68 * q) if q < 1 else (-19 + 38 * (q - 1), 36) if q < 2 else (19, 34 - 68 * (q - 2)) if q < 3 else (19 - 38 * (q - 3), -36))
        r = 5.4 + (k * 7) % 4
        m.add(ball(e, (r, 3.2 + (k * 5) % 3, r * 1.15), 7, 4, uv=(1, 1)), (x, 0.8, z), (0, k * 40, 0))
    return m


def sprinkler():
    """Sprinklers: a lawn sprinkler's head 15 tall from the origin up: a flange with bolts in torn-up turf, a ribbed riser, a brass hub with a spring, two bent arms along x with nozzles"""
    m = lathe(Mat(0x4c7c28, 0x5c3c18, 'fur'), [(7.4, -0.6), (6.4, 0.9), (4.6, 1.4), (4.0, 0.8)], 14, shape=lambda a, i: 1 + 0.10 * sin(5 * a + i), uv=(6, 1))
    m.add(lathe(STEEL, [(4.4, 0.4), (4.4, 1.8), (3.8, 2.2), (2.2, 2.5)], 14))
    for k in range(6):
        m.add(ball(CHROME, (0.6, 0.5, 0.6), 6, 3), (3.4 * sin(k * tau / 6), 2.2, 3.4 * cos(k * tau / 6)))
    m.add(lathe(Mat(0x587890, 0x304858, 'ridges', shine=0xc0e0ff), [(2.3, 2.4), (1.8, 3.2), (1.8, 8.4), (2.3, 9)], 12, uv=(1, 6)))
    m.add(lathe(BRASS, [(2.4, 8.8), (3.0, 9.6), (3.0, 11.2), (2.2, 12.4), (1.1, 12.8), (1.1, 14.0), (0.9, 14.8), (0, 15)], 14))
    for y in (13.0, 13.5, 14.0):
        m.add(torus(STEEL, 1.35, 0.2, 9, 3), (0, y, 0))
    for s in (1, -1):
        m.add(tube(BRASS, [(s * 2, 10.4, 0), (s * 5, 10.6, 0), (s * 7.6, 11.6, s * 0.5), (s * 9.6, 13.4, s * 1.4)], [1.2, 1.0, 1.0, 1.0], 9))
        m.add(tube(Mat(0xd83020, shine=0xffa090), [(s * 9.0, 12.9, s * 1.1), (s * 9.4, 13.2, s * 1.3), (s * 10.8, 14.4, s * 2.0)], [1.2, 1.5, 1.0], 9, closed=(True, True)))
        m.add(tube(STEEL, [(s * 6.4, 11.4, 0), (s * 6.4, 14.0, 0), (s * 9.6, 15.0, s * 1.2)], 0.35, 4))
    return m


def shark():
    """Shark in the Grass: 110 long, its nose toward +z, its middle at the origin: gray over white, its mouth open with two rows of teeth, small black eyes; its fin is on it"""
    g, w = Mat(0x687888, 0x404c58, 'leather'), Mat(0xf0f4f8, 0xc0ccd8, 'ramp')
    m = loft(g, [((0, 6, 58), 0, 0), ((0, 6, 54), 7, 5), ((0, 6, 40), 13, 9.6), ((0, 5, 20), 16, 12.4), ((0, 4, -4), 15.4, 13), ((0, 4, -26), 9.6, 9.4), ((0, 5, -44), 4.4, 5), ((0, 6, -54), 2.4, 3.4)], 13, uv=(3, 3))
    m.add(loft(w, [((0, -8, 34), 0, 0), ((0, -5.6, 30), 10, 4), ((0, -4, 16), 13.6, 6.4), ((0, -4.4, -4), 12.6, 7), ((0, -2, -24), 6.6, 5.4), ((0, 1, -40), 0, 0)], 10))
    # The mouth, the teeth around it
    m.add(ball(Mat(0x701820, 0x300810, 'ramp'), (9.6, 5.4, 9.0), 10, 5), (0, -2.6, 38))
    m.add(loft(w, [((-9.4, -6.6, 32), 1.6, 1.3), ((-6.6, -9.6, 41), 2.2, 1.5), ((0, -10.6, 45), 2.6, 1.5), ((6.6, -9.6, 41), 2.2, 1.5), ((9.4, -6.6, 32), 1.6, 1.3)], 6))
    t = Mat(0xffffff, shine=0x404040)
    for k in range(7):
        a = (k - 3) * 0.44
        m.add(tooth(4.6, 1.3, t), (9.0 * sin(a), 0.4, 38 + 9.0 * cos(a)), (180, 0, 0))
        m.add(tooth(3.8, 1.2, t), (7.4 * sin(a), -9.4, 37 + 7.4 * cos(a)))
    m.both(ball(BLACK, (1.3, 1.9, 1.9), 7, 5), (12.2, 8.4, 40))
    # Fins, gills, tail
    m.add(plate(g, [(-14, 0), (12, 0), (4, 6), (-6, 20), (-13, 23), (-10, 10)], 2.6, 0.8), (0, 14.4, 4), (0, -90, 0))
    m.both(loft(g, [((13, -2, 16), 2, 8), ((26, -8, 6), 1.4, 5.6), ((36, -13, -4), 0, 0)], 6, up=(0, 0, 1)))
    m.add(plate(g, [(-2, -3), (4, 3), (-4, 12), (-14, 24), (-10, 6), (-9, 0), (-13, -14), (-4, -6)], 2.4, 0.8), (0, 6, -50), (0, -90, 0))
    return m


def shark_fin():
    """...its fin alone, as it cuts through the ground: 24 tall from y 0, 28 long, its slant to -z, torn earth in front of it"""
    g = Mat(0x687888, 0x404c58, 'leather')
    m = plate(g, [(-13, -2), (14, -2), (5, 7), (-5, 21), (-12, 25), (-9, 11)], 3.0, 1.0).bend(lambda x, y, z: (z, y, x))
    e = Mat(0x7c5430, 0x402814, 'stone')
    for x, z, r in ((4.4, 11, 4.0), (-4.4, 11, 4.2), (6.6, 3, 3.4), (-6.8, 2, 3.2), (6.0, -7, 2.8), (-6.0, -8, 3.0), (0, 16, 3.4)):
        m.add(ball(e, (r, r * 0.7, r * 1.2), 6, 4), (x, 0.4, z), (0, x * 20, 0))
    return m


def well_hole():
    """This Is Hyrule!: a round well level with the ground, 84 across: a rim of worn blocks, the shaft going dark"""
    m = Mesh()
    s = Mat(0xc8b890, 0x807050, 'stone')
    n = 14
    for k in range(n):
        a = tau * (k + 0.5) / n
        m.add(box(s, 16.6, 4.4, 9.4, 1.0, uv=0.06), (37 * sin(a), 1.2 + (k * 3) % 2 * 0.5, 37 * cos(a)), (0, math.degrees(a), 0))
    m.add(lathe(Mat(0x584c38, 0x282014, 'stone', two=True), [(24, 0.5), (32.6, 1.0), (33.4, 1.8)], 18, uv=(6, 1)))
    m.add(lathe(Mat(0x281e12), [(24.2, 0.5), (14, 0.5)], 18))
    m.add(lathe(Mat(0x080604), [(14, 0.5), (0, 0.5)], 14))
    return m


def folk_boss():
    """Speak to the Manager: a furious customer: blonde hair cut short behind and long in front, big sunglasses up on it, a white blouse, a pearl necklace, her mouth wide open"""
    c = Mat(0xf8f0f4, 0xd8c8d0, 'cloth')
    m = folk_torso(c, 0.92)
    folk_head(m, Mat(0xf0b898, 0xd89070, shine=0x181410), 0x305080, 0x906020, -1.0)
    h = Mat(0xf0d070, 0xb08838, 'hair')
    m.add(loft(h, [((0, 49.4, 0), 0, 0), ((0, 48.2, 0.2), 5.6, 5.8), ((0, 45.4, -0.6), 7.6, 7.6), ((0, 42.4, -2.0), 7.0, 6.4), ((0, 40.0, -3.4), 5.0, 4.0), ((0, 39.0, -4), 0, 0)], 12, up=(0, 0, 1), uv=(4, 1)))
    m.both(loft(h, [((2.4, 47.4, 5.0), 2.6, 2.0), ((6.2, 44, 4.4), 2.0, 2.8), ((7.2, 39, 3.6), 1.7, 2.8), ((6.2, 34.6, 4.2), 0, 0)], 7, up=(0, 0, 1)))
    m.both(ball(BLACK, (2.8, 2.0, 1.0), 9, 5), (3.0, 47.8, 6.2), (-40, 10, 0))
    m.add(tube(BLACK, [(-1.2, 48, 6.8), (1.2, 48, 6.8)], 0.4, 4))
    m.add(ball(Mat(0x601018), (2.0, 1.8, 1.0), 9, 5), (0, 36.8, 5.4))
    m.add(torus(Mat(0xe02850, shine=0xa06070), 1.9, 0.45, 10, 4), (0, 36.8, 5.9), (80, 0, 0))
    for k in range(9):
        a = (k - 4) * 0.36
        m.add(ball(Mat(0xfffcf0, shine=0x606060), 0.75, 5, 4), (4.4 * sin(a), 31.6 - 1.8 * cos(a), 3.4 * cos(a) + 0.8))
    return m


def iron_body():
    """...the manager: an armored knight 84 tall without his arms (from (+-17, 60, 0)) and legs (from (+-7, 28, 0)), facing +z: a horned helmet with red eyes, a breastplate, a shirt collar and a red tie, a name tag, a mug's ring of keys"""
    a, dark, g = Mat(0x586478, shine=0xb0c4e8), Mat(0x343c4c, shine=0x8090a8), GOLD
    m = loft(a, [((0, 25, 0), 9, 8), ((0, 30, 0), 11.4, 9.6), ((0, 36, 0), 10.6, 9.0), ((0, 42, 0), 12.4, 10.4), ((0, 52, 0.8), 16.0, 12.8), ((0, 60, 0.2), 16.4, 11.8), ((0, 65, 0), 11, 9), ((0, 67.4, 0), 7.6, 6.8)], 13, up=(0, 0, 1), closed=(True, True))
    # Belt, its buckle; plates over his hips
    m.add(torus(g, 11.0, 1.5, 13, 5, squash=0.86), (0, 33, 0))
    m.add(box(g, 6.4, 5, 2, 0.8), (0, 33, 10.2))
    for q in (-2.6, -1.57, -0.5, 0.5, 1.57, 2.6):
        x, z = sin(q), cos(q)
        m.add(loft(dark, [((10.6 * x, 32.4, 9.2 * z), 5.0, 1.0), ((12.6 * x, 26, 11.2 * z), 4.4, 1.0), ((13.4 * x, 21, 12 * z), 0, 0)], 5, up=(x, 0, z)))
    # Shoulders in layers, a spike on each
    m.both(ball(a, (7.8, 6.4, 8.4), 10, 6), (17.6, 62.6, 0), (0, 0, -16))
    m.both(torus(g, 7.8, 1.0, 11, 4), (18.0, 59.6, 0), (0, 0, -16))
    m.both(ball(dark, (6.6, 4.6, 7.2), 9, 4), (18.8, 57.6, 0), (0, 0, -16))
    m.both(loft(Mat(0xf4e8c8, 0xb8a078, 'ramp'), [((21.6, 67, 0), 2.0, 2.0), ((26, 75, 0), 0, 0)], 6))
    # Helmet: a dome, a face guard with a slit, a crest
    m.add(loft(a, [((0, 64, 0.6), 6.6, 6.6), ((0, 70, 0.8), 7.8, 8.0), ((0, 77, 0.2), 7.4, 7.8), ((0, 81, -0.4), 5.2, 5.6), ((0, 83.4, -0.8), 2.4, 2.6), ((0, 84, -0.8), 0, 0)], 12, up=(0, 0, 1)))
    m.add(loft(BLACK, [((-7.0, 74.6, 3.8), 0.6, 1.5), ((-4, 74.6, 7.2), 0.8, 1.7), ((0, 74.6, 8.4), 0.8, 1.7), ((4, 74.6, 7.2), 0.8, 1.7), ((7.0, 74.6, 3.8), 0.6, 1.5)], 6, closed=(True, True)))
    m.both(ball(Mat(0xff3818, glow=True), (1.5, 0.95, 0.6), 8, 4), (2.9, 74.6, 8.3), (0, 18, 0))
    m.both(box(BLACK, 3.0, 0.8, 0.8), (2.9, 69.6, 8.3), (0, 24, 0))
    m.add(loft(g, [((0, 80, -8.0), 0, 0), ((0, 85.0, -4), 1.0, 1.8), ((0, 85.0, 2), 1.1, 1.8), ((0, 78, 8.2), 1.2, 1.3), ((0, 71.6, 9.0), 0.9, 0.9), ((0, 66, 8.0), 0, 0)], 5))
    m.both(loft(Mat(0xf4e8c8, 0xb8a078, 'ramp'), [((6.2, 77.6, 0), 2.3, 2.3), ((10.6, 79.6, 0), 2.1, 2.1), ((14.0, 84, 0.4), 1.6, 1.6), ((15, 91, 0.8), 0, 0)], 7))
    # Shirt collar, a tie with its knot, a name tag
    m.both(plate(Mat(0xffffff), [(0.2, 0), (6.6, 4.4), (7.0, -0.8), (2.6, -5.2)], 1.0, 0.3), (0, 64.6, 11.2), (-18, 0, 0))
    m.add(loft(Mat(0xe02030, 0x901020, 'cloth'), [((0, 64.6, 11.8), 1.9, 1.3), ((0, 61.4, 12.8), 1.3, 1.1)], 7, up=(0, 0, 1), closed=(True, True)))
    m.add(loft(Mat(0xe02030, 0x901020, 'cloth'), [((0, 61.6, 13.0), 1.2, 0.7), ((0, 55, 14.0), 2.2, 0.8), ((0, 47, 14.2), 3.3, 0.8), ((0, 41.6, 13.6), 3.8, 0.8), ((0, 37.6, 12.8), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2)))
    m.add(box(Mat(0xf8f8f0), 7.6, 4.4, 0.8, 0.2), (-8.6, 55.4, 12.6), (4, -22, 0))
    m.add(box(Mat(0x2040a0), 7.6, 1.4, 1.0), (-8.6, 56.9, 12.65), (4, -22, 0))
    m.add(box(BLACK, 5, 0.6, 1.0), (-8.6, 55.0, 12.65), (4, -22, 0))
    return m


def iron_arm():
    """...his right arm from the shoulder at the origin down, 30 long, in its fist a great double axe, its shaft along z, its blades at z 34"""
    a, dark = Mat(0x586478, shine=0xb0c4e8), Mat(0x343c4c, shine=0x8090a8)
    m = loft(dark, [((0, 2, 0), 4.2, 4.2), ((0, -8, 0), 4.0, 4.0), ((0, -13, 0), 3.2, 3.2), ((0, -17, 0.6), 3.4, 3.6)], 10, up=(0, 0, 1), closed=(True, True))
    # Elbow guard, a flared gauntlet with a gold hem, knuckles around the shaft
    m.add(ball(a, (4.4, 3.8, 4.8), 11, 7), (0, -13.4, -0.8))
    m.add(loft(a, [((0, -13, -4), 1.6, 1.6), ((0, -12, -9), 0, 0)], 6))
    m.add(loft(a, [((0, -16, 0.6), 5.6, 5.8), ((0, -18.4, 0.8), 4.6, 4.8), ((0, -25, 1.4), 3.8, 4.0)], 11, up=(0, 0, 1), closed=(True, True)))
    m.add(torus(GOLD, 5.5, 0.8, 12, 5), (0, -16, 0.6))
    m.add(ball(a, (4.4, 4.0, 4.8), 10, 6), (0, -28.0, 1.6))
    for z in (-1.8, 0.5, 2.8, 5.1):
        m.add(loft(dark, [((-4.2, -27, z), 1.1, 1.1), ((-3.4, -31.4, z), 1.3, 1.3), ((0.6, -32.6, z), 1.2, 1.2), ((3.6, -30.6, z), 0.9, 0.9)], 6, up=(0, 0, 1), closed=(True, True)))
    m.add(tube(Mat(0x6c3818, 0x381c08, 'wood'), [(0, -28.4, -18), (0, -28.4, 42)], 1.6, 8, closed=(True, True)))
    m.add(ball(GOLD, 2.6, 8, 5), (0, -28.4, -18.6))
    m.add(loft(GOLD, [((0, -28.4, 40), 2.2, 2.2), ((0, -28.4, 43), 2.0, 2.0), ((0, -28.4, 50), 0, 0)], 7))
    # Two blades: thick at the shaft, their edges ground bright
    for s in (-1, 1):
        body = [(1.4, 5), (6, 5.4), (11, 11), (15, 14.4), (17.4, 8), (18.4, 0), (17.4, -8), (15, -14.4), (11, -11), (6, -5.4), (1.4, -5)]
        edge = [(15.4, 14.6), (17.6, 15.6), (21, 8.4), (22, 0), (21, -8.4), (17.6, -15.6), (15.4, -14.6), (17.6, -8), (18.6, 0), (17.6, 8)]
        m.add(plate(Mat(0x707c90, shine=0xc8d8f0), body, 2.6, 0.8), (0, -28.4, 34), (0, 90, 90 * s))
        m.add(plate(CHROME, edge, 1.5, 0.6), (0, -28.4, 34), (0, 90, 90 * s))
    m.add(ball(GOLD, (3.0, 3.0, 4.4), 10, 6), (0, -28.4, 34))
    return m


def hex_tile():
    """Disappearing Tiles: a six-sided tile 66 across its corners (they point along x), 6 high, its top at y 0: a slanted edge, a sunken groove, a raised middle with a light ring; the color given: its top"""
    ring = lambda r: [(r * cos(tau * k / 6), r * sin(tau * k / 6)) for k in range(6)]
    lie = lambda p, y: p.bend(lambda x, h, z: (x, z + y, -h))
    c, light = Mat(None, shine=0x484848), Mat(0xffffff, glow=True)
    m = Mesh()

    def step(r0, y0, r1, y1, mat):
        """The band between two six-sided rings"""
        m.next()
        a, b = ring(r0), ring(r1)
        for k in range(6):
            j = (k + 1) % 6
            m.next().quad(mat, *(((x, y, -z), (0, 0)) for (x, z), y in ((a[k], y0), (a[j], y0), (b[j], y1), (b[k], y1))))
    step(32.0, -6, 32.6, -4.4, c)
    step(32.6, -4.4, 32.6, -2.0, c)
    step(32.6, -2.0, 30.2, 0, c)
    step(30.2, 0, 25.0, 0, c)
    step(25.0, 0, 24.2, -1.0, Mat(0x303040))
    step(24.2, -1.0, 22.4, -1.0, light)
    step(22.4, -1.0, 21.0, 1.2, c)
    step(21.0, 1.2, 9.4, 1.8, c)
    step(9.4, 1.8, 8.6, 1.2, Mat(0x303040))
    step(8.6, 1.2, 6.6, 1.2, light)
    step(6.6, 1.2, 5.6, 2.4, c)
    m.add(lie(flat(c, ring(5.6)), 2.4))
    m.add(lie(flat(Mat(0x282830), ring(32.0)), 0).flip(), (0, -6, 0))
    for k in range(6):
        a = tau * k / 6
        m.add(lathe(CHROME, [(1.3, 0), (0.9, 0.7), (0, 0.9)], 7), (27.6 * cos(a), 0, 27.6 * sin(a)))
    return m


def piranha_top():
    """Piranha Pots: a plant's upper jaw, hinged at the origin, 24 to +z, opening up: magenta with cream spots, a white lip, teeth down"""
    return _piranha(1)


def _piranha(s):
    r, w = Mat(0xe02880, 0x801050, 'leather'), Mat(0xfffaf0, 0xe0d8c8, 'ramp')
    m = loft(r, [((0, 0.4 * s, -9.6), 0, 0), ((0, 1.6 * s, -8.8), 4, 3), ((0, 3.6 * s, -5), 9, 6.0), ((0, 4.6 * s, 1), 11.6, 7.8), ((0, 4.6 * s, 9), 11.8, 7.8), ((0, 3.6 * s, 15.6), 9.4, 6.2), ((0, 2.0 * s, 20.6), 5.6, 3.6), ((0, 0.9 * s, 23), 0, 0)], 14, uv=(3, 2))
    m = Mesh().add(m)
    # Cut flat where it meets the other: its lip goes over that
    m.bend(lambda x, y, z: (x, y if y * s > 0 else y * 0.12, z))
    # The mouth's inside, dark; its lip, thicker in front
    m.add(ball(Mat(0x500828), (10.4, 0.9, 13.4), 12, 4), (0, 0, 6.6))
    qs = (-2.4, -1.9, -1.4, -0.95, -0.5, 0, 0.5, 0.95, 1.4, 1.9, 2.4)
    m.add(tube(w, [(12.0 * sin(q), 0.9 * s, 6 + 17.4 * cos(q)) for q in qs], [1.3, 1.7, 1.9, 2.1, 2.3, 2.4, 2.3, 2.1, 1.9, 1.7, 1.3], 7, uv=(1, 6), closed=(True, True)))
    # Spots, on its skin
    for q, t, k in ((0.0, 0.9, 2.9), (1.0, 0.75, 2.4), (-1.05, 0.7, 2.6), (2.2, 0.8, 2.3), (-2.3, 0.75, 2.1), (3.1, 0.35, 2.4), (0.5, 0.2, 2.2), (-0.75, 0.3, 2.0)):
        a = t * 1.15
        n = (sin(a) * sin(q), cos(a), sin(a) * cos(q))
        m.add(ball(w, (k, 1.0, k), 9, 4), (11.6 * n[0], s * (4.6 + 7.6 * n[1]), 5.6 + 15.4 * n[2] * 0.96), (math.degrees(a * cos(q)) * s, 0, -math.degrees(a * sin(q)) * s))
    for k, q in enumerate((-1.75, -1.25, -0.75, -0.25, 0.25, 0.75, 1.25, 1.75)):
        m.add(tooth(5.4 if k in (3, 4) else 4.4, 1.4, Mat(0xffffff, shine=0x404040)), (10.8 * sin(q), 0, 6 + 16 * cos(q)), (180 if s > 0 else 0, 0, 0))
    return m


def piranha_jaw():
    """...its lower one, a tongue in it"""
    m = _piranha(-1)
    m.add(loft(Mat(0xf890a8, 0xc04060, 'ramp'), [((0, 0.6, -5), 3.0, 0.8), ((0, 1.8, 2), 4.0, 1.2), ((0, 2.0, 9), 4.2, 1.2), ((0, 1.2, 15), 3.0, 0.9), ((0, 0.8, 18), 0, 0)], 9))
    m.add(loft(Mat(0xc04060), [((0, 2.0, -3), 0.4, 0.3), ((0, 3.1, 4), 0.5, 0.3), ((0, 2.6, 12), 0, 0)], 4))
    return m


def spiny():
    """Cloud Rider: what he throws: a violet shell full of spikes, 20 across, on y 0, facing +z, small feet and a yellow face"""
    m = loft(Mat(0x6848d0, 0x342080, 'leather'), [((0, 3, 0), 8.6, 9.0), ((0, 6, 0), 8.8, 9.2), ((0, 10.4, 0), 6.6, 7), ((0, 13, 0), 0, 0)], 11, up=(0, 0, 1), uv=(3, 1))
    m.add(torus(Mat(0xfff4e0), 8.4, 1.2, 13, 4), (0, 3.6, 0))
    for a, r, y in [(k * 72, 7.0, 7.6) for k in range(5)] + [(k * 120 + 30, 3.4, 11.0) for k in range(3)]:
        q = math.radians(a)
        m.add(loft(Mat(0xfff4d8, 0xd0b888, 'ramp'), [((r * sin(q), y, r * cos(q)), 1.6, 1.6), ((r * 1.6 * sin(q), y + 5, r * 1.6 * cos(q)), 0, 0)], 5))
    s = Mat(0xf8c840, 0xd09018, 'leather')
    m.add(ball(s, (3.6, 3.0, 3.4), 8, 5), (0, 4.0, 9.4))
    m.both(ball(BLACK, (0.6, 1.0, 0.5), 6, 4), (1.4, 5.0, 12.2))
    for z in (-5, 5):
        m.both(ball(s, (2.2, 1.4, 2.8), 7, 4), (6, 1.2, z))
    return m


def weeper():
    """Don't Disturb Her: she sits on the ground, 34 tall, facing +z, her long pale hair over her face, a torn dress, her knees up, bony arms around them"""
    d, s, _ = _WEEPER
    m = loft(d, [((0, 0, -4), 10, 9), ((0, 3, -5), 9.4, 8.4), ((0, 9, -6), 7.0, 6.2), ((0, 15, -5), 5.8, 4.8), ((0, 20, -2.4), 6.8, 4.6), ((0, 23, 0), 3, 2.6)], 11, up=(0, 0, 1), closed=(True, True), uv=(2, 2))
    # Her dress over her knees, its hem in rags on the ground
    m.both(loft(d, [((3.4, 6, -4), 4.0, 4.0), ((4.4, 12, 3), 3.6, 3.4), ((4.6, 15.2, 8.4), 3.0, 2.8), ((4.5, 11, 10.6), 2.6, 1.6)], 9, uv=(1, 1)))
    for k in range(9):
        a = tau * (k + 0.5) / 9
        m.add(loft(d, [((8.6 * sin(a), 1.6, -4 + 7.6 * cos(a)), 2.6, 0.8), ((12.4 * sin(a), 0.4, -4 + 11 * cos(a)), 1.8, 0.4), ((15.4 * sin(a), 0.2, -4 + (13 + k * 7 % 4) * cos(a)), 0, 0)], 4))
    # Shins, bare feet
    m.both(loft(s, [((4.5, 13.4, 9.6), 1.9, 2.1), ((4.5, 9, 10.4), 1.9, 2.2), ((4.4, 2.4, 10.8), 1.2, 1.3), ((4.4, 1.0, 11.4), 1.4, 1.3)], 8, up=(0, 0, 1)))
    m.both(loft(s, [((4.4, 1.2, 10), 1.2, 1.1), ((4.6, 1.1, 13), 1.7, 1.0), ((4.8, 0.7, 16), 1.5, 0.7), ((4.8, 0.5, 17), 0, 0)], 7))
    # Thin arms, an elbow each, long fingers with red nails
    m.both(loft(s, [((6.4, 20.4, -1.4), 1.8, 1.8), ((8.2, 17, 1.6), 1.2, 1.3), ((9.0, 13.4, 5.0), 1.4, 1.4), ((6.4, 13.2, 9.6), 1.0, 1.0), ((3.0, 12.8, 13.0), 1.0, 0.8)], 7))
    for x, y in ((-3.8, 12.4), (-2.6, 11.8), (-1.4, 11.6), (1.4, 12.2), (2.6, 11.8), (3.8, 12.2)):
        m.add(tube(s, [(x, y + 0.6, 12.6), (x * 0.84, y - 0.2, 14.4), (x * 0.76, y - 2.6, 14.8)], [0.62, 0.52, 0.42], 4))
        m.add(loft(Mat(0xa01818, shine=0x604040), [((x * 0.76, y - 2.4, 14.8), 0.46, 0.4), ((x * 0.72, y - 5.0, 14.4), 0, 0)], 3))
    return _weeper_head(m)


_WEEPER = Mat(0x8890a0, 0x505868, 'cloth'), Mat(0xc8d0c8, 0x8c9890, 'ramp'), Mat(0xd8dce0, 0x8890a0, 'hair')


def _weeper_head(m):
    _, s, h = _WEEPER
    m.add(ball(s, (4.8, 5.8, 5.2), 12, 8), (0, 25.8, 4))
    # Hollow eyes that glow, a small mouth
    m.both(ball(Mat(0x281820), (1.7, 1.5, 0.8), 8, 5), (1.9, 26.4, 8.3), (0, 16, 0))
    m.both(ball(Mat(0xff4020, glow=True), (0.85, 0.7, 0.5), 7, 4), (1.9, 26.4, 8.9))
    m.add(loft(h, [((0, 33.4, 2), 0, 0), ((0, 32.6, 2.2), 3.6, 3.8), ((0, 30.4, 2.0), 6.0, 6.0), ((0, 26, 0.8), 6.8, 6.2), ((0, 20, -0.4), 7.0, 5.4), ((0, 12, -3), 6.6, 4.8), ((0, 5, -6), 5.0, 3.6), ((0, 0, -8), 0, 0)], 13, up=(0, 0, 1), uv=(6, 2), shape=lambda a, i: 1 + (0.05 * (i & 1) + 0.03 * i / 4) * sin(5 * a)))
    # Strands over her face, thick at the parting, none alike
    for x, a, y, z, w in ((-4.6, -7.0, 13, 6.4, 1.7), (-2.9, -4.6, 9.6, 9.6, 1.6), (3.0, 4.2, 11.0, 9.8, 1.7), (4.7, 6.8, 7.4, 6.6, 1.8), (0.3, -0.9, 19.6, 10.4, 0.9)):
        m.add(loft(h, [((x * 0.4, 32.2, 4.6), w * 0.8, 0.9), ((x * 0.8, 29.6, 8.0), w, 0.9), ((x, 24, 9.4), w * 0.95, 0.8), ((a, (24 + y) / 2, z + 0.6), w * 0.7, 0.7), ((a * 0.9, y, z), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2)))
    return m


def weeper_up():
    """...the same, up and after him: head and torn dress, without arms (from (+-6.4, 36, 0)) and legs (from (+-3.4, 17, 0)), 50 tall"""
    d, s, _ = _WEEPER
    m = _weeper_head(Mesh())
    # She screams: a long jaw, teeth
    m.add(loft(s, [((-2.8, 24, 6.4), 0.9, 0.9), ((-2.2, 19.4, 7.6), 0.9, 0.9), ((0, 17.6, 8.2), 1.0, 1.0), ((2.2, 19.4, 7.6), 0.9, 0.9), ((2.8, 24, 6.4), 0.9, 0.9)], 6))
    m.add(ball(Mat(0x300808), (2.3, 3.4, 1.2), 9, 6), (0, 21.6, 7.8))
    for x in (-1.2, -0.4, 0.4, 1.2):
        m.add(loft(Mat(0xf0ecd8), [((x, 24.4, 8.8), 0.4, 0.3), ((x, 23.0, 9.0), 0, 0)], 4))
    m = m.bend(lambda x, y, z: (x, y + 16, z - 1))
    m.add(loft(d, [((0, 15, 0), 7.0, 5.8), ((0, 21, 0), 5.8, 4.6), ((0, 28, 0), 4.6, 3.6), ((0, 34, 0), 6.0, 4.0), ((0, 38, 0), 6.6, 3.8), ((0, 40.6, 1), 2.6, 2.4)], 13, up=(0, 0, 1), closed=(False, True), uv=(2, 2)))
    # Its hem in rags, longer and shorter
    for k in range(11):
        a = tau * k / 11
        x, z, y = 6.6 * sin(a), 5.4 * cos(a), 3 + (k * 5) % 7
        m.add(loft(d, [((x, 16.4, z), 2.3, 0.7), ((x * 1.2, 11, z * 1.24), 2.0, 0.5), ((x * 1.5, y, z * 1.5), 0, 0)], 4, up=(sin(a), 0, cos(a))))
    # Ribs show through a tear
    for y in (30.4, 32.4, 34.4):
        m.add(tube(s, [(-3.4, y, 3.0), (0, y - 0.8, 4.6), (3.4, y, 3.0)], 0.5, 5))
    return m


def weeper_arm():
    """...her left arm from the shoulder at the origin down, 21 long, long red claws at its end: bent a little"""
    _, s, _ = _WEEPER
    m = loft(s, [((0, 1.4, 0), 0, 0), ((0, 0.6, 0), 1.6, 1.6), ((0.4, -4, -0.8), 1.1, 1.2), ((0.8, -8, -1.4), 1.45, 1.4), ((0.6, -10, -1.0), 1.1, 1.1), ((0, -15.6, 0.6), 0.85, 0.85)], 8, up=(0, 0, 1))
    m.add(loft(s, [((0, -15, 0.5), 0.9, 0.9), ((0, -16.6, 0.8), 1.9, 1.0), ((0, -18.4, 1.0), 1.9, 0.9)], 8, up=(0, 0, 1), closed=(False, True)))
    # Three joints to a finger, a thumb
    for x, k in ((-1.5, 0.9), (-0.5, 1.0), (0.5, 1.0), (1.5, 0.92)):
        m.add(tube(s, [(x, -18, 1.0), (x * 1.3, -18 - 2.6 * k, 0.6), (x * 1.4, -18 - 4.8 * k, 2.0)], [0.55, 0.5, 0.42], 5))
        m.add(loft(Mat(0xb01818, shine=0x805050), [((x * 1.4, -18 - 4.4 * k, 1.8), 0.5, 0.45), ((x * 1.45, -18 - 6.4 * k, 3.0), 0.34, 0.32), ((x * 1.3, -18 - 8.0 * k, 4.8), 0, 0)], 5))
    m.add(tube(s, [(1.6, -16.2, 1.2), (2.8, -17.6, 2.4), (2.6, -19.4, 3.4)], [0.6, 0.5, 0.2], 5))
    return m


def melon_half():
    """Fruit Slicer: half a melon, 34 across, cut flat at z 0 (its flesh to +z), its rind behind"""
    m = _fruit(17, 15.4, Mat(0x48a038, 0x205c20, 'stripe'), 0xf04050, 0xe8f8d0)
    for k in range(9):
        a, r = k * 2.4, 4 + (k * 5) % 7
        m.add(ball(BLACK, (0.8, 1.3, 0.4), 5, 3), (r * sin(a), r * cos(a), 0.4), (0, 0, -math.degrees(a)))
    return m


def _fruit(r, core, rind, flesh, pith):
    m = lathe(rind, [(0, -r), (r * 0.38, -r * 0.925), (r * 0.71, -r * 0.71), (r * 0.925, -r * 0.38), (r, 0)], 22, uv=(4, 1)).bend(lambda x, y, z: (x, -z, y))
    m.add(lathe(Mat(pith), [(r, 0), (core, 0.15)], 22).bend(lambda x, y, z: (x, -z, y)))
    m.add(lathe(Mat(flesh, shine=0x303020), [(core, 0.15), (0, 0.3)], 22).bend(lambda x, y, z: (x, -z, y)))
    return m


def citrus_half():
    """...half an orange, 26 across, cut the same: ten segments full of juice, two pips"""
    m = _fruit(13, 11.4, Mat(0xf89420, 0xb85c08, 'leather'), 0xffe8c0, 0xfff4e0)
    n = 10
    for k in range(n):
        a = tau * k / n
        p = lambda r, q: (r * sin(a + q), r * cos(a + q))
        m.add(plate(Mat(0xff9818, shine=0x006858), [p(1.4, 0), p(8.6, 0.25), p(10.4, 0.21), p(10.9, 0), p(10.4, -0.21), p(8.6, -0.25)], 1.0, 0.35), (0, 0, 0.35))
        # Threads of it, lighter
        m.add(flat(Mat(0xffd070), [p(3.4, 0.03), p(3.4, -0.03), p(9.4, -0.05), p(9.4, 0.05)][::1]), (0, 0, 0.9))
    for a in (0.95, 3.5):
        m.add(ball(Mat(0xfff8d8, shine=0x000720), (0.6, 1.1, 0.5), 7, 4), (3.6 * sin(a), 3.6 * cos(a), 0.9), (0, 0, -math.degrees(a)))
    return m


def apple_half():
    """...half an apple, 26 across, cut the same: its core, two pips, a stalk with a leaf"""
    m = _fruit(13, 12.0, Mat(0xd81828, shine=0xe0a0a0), 0xfff4d0, 0xf0d898)
    m.bend(lambda x, y, z: (x * (1 - 0.10 * clamp(-y / 13)), y * 0.92 + (abs(x) * 0.13 if y > 0 else abs(x) * 0.05 * (y < -9)), z))
    core = [(0, 6.6), (2.6, 4.0), (3.6, 0.6), (2.6, -3.4), (0, -6.4), (-2.6, -3.4), (-3.6, 0.6), (-2.6, 4.0)]
    m.add(flat(Mat(0xe0c880), core), (0, 0, 0.42))
    m.add(flat(Mat(0xf8ecc0), [(x * 0.78, y * 0.86) for x, y in core]), (0, 0, 0.52))
    m.both(flat(Mat(0xc8a860), [(0.3, -2.2), (1.7, -1.0), (2.0, 0.8), (1.2, 2.4), (0.3, 1.2)][::1]), (0, 0, 0.6))
    m.both(ball(Mat(0x5c2c10, shine=0x707068), (0.7, 1.4, 0.55), 9, 5), (1.15, 0, 0.8), (0, 0, 14))
    m.add(tube(Mat(0x7c4c1c, 0x402008, 'wood'), [(0, 8.4, -0.6), (0.2, 12, -1), (1.4, 16, -1.2)], [0.6, 0.6, 0.95], 7, closed=(False, True)))
    leaf = Mat(0x68b838, 0x2c641c, 'veins', two=True)
    m.add(sheet(leaf, lambda u, v: (1 + 8.4 * v, 13.6 + 2.2 * sin(pi * v * 0.8) + (u - 0.5) * 5.4 * sin(pi * min(1, v * 0.96 + 0.04)) ** 0.8, -1 + 1.0 * abs(2 * u - 1) - 1.4 * v * v), 4, 6, uv=(0.5, 1)))
    return m


def school_desk():
    """Detention: a desk with its chair in one piece, around who sits there (his hips at (0, 17, 0), facing +z): the top 26 up in front of him, a book, a groove, steel tubes, carved: 44 wide"""
    w, d, s = Mat(0xd8a058, 0x906028, 'wood'), Mat(0xc08038, 0x784810, 'wood'), STEEL
    m = box(w, 40, 2.2, 24, 0.7, uv=0.05).bend(lambda x, y, z: (x, y + 27, z + 20))
    m.add(box(s, 38, 7, 20, 0.6), (0, 22.4, 20))
    m.add(box(d, 22, 2, 18, 0.7, uv=0.06), (0, 14.6, -2))
    m.add(box(d, 22, 11, 1.8, 0.7, uv=0.06), (0, 30, -13), (-8, 0, 0))
    m.both(tube(s, [(9, 34, -14), (9, 15, -11), (9, 14, 6), (16, 20, 24)], 1.1, 6))
    m.both(tube(s, [(9, 14, -8), (12, 1, -13)], 1.1, 6, closed=(False, True)))
    m.both(tube(s, [(16, 20, 26), (17, 1, 29)], 1.1, 6, closed=(False, True)))
    m.add(box(Mat(0x2858a8, 0x183468, 'cloth'), 11, 1.6, 14, 0.3), (-8, 28.9, 20), (0, 12, 0))
    m.add(box(Mat(0xfff8e8), 10.4, 0.9, 13.4), (-7.8, 28.9, 20.1), (0, 12, 0))
    m.add(tube(Mat(0xf0c020), [(6, 28.7, 14), (13, 28.7, 19)], 0.5, 6))
    return m


def ruler():
    """...a wooden ruler 30 long along +z from the hand at the origin, flat: a brass edge let in, marks long and short, a hole at its end"""
    m = Mesh().add(box(Mat(0xe8b860, 0xb07c30, 'wood', shine=0x806840), 4.4, 32, 0.8, 0.15, uv=0.12), (0, 14, 0))
    m.add(box(BRASS, 0.35, 31.4, 0.95, 0.05), (2.15, 14, 0))
    for s in (1, -1):
        for k in range(15):
            w = 2.4 if k % 4 == 0 else 1.5 if k % 2 == 0 else 1.0
            m.add(box(BLACK, w, 0.28, 0.1), (1.9 - w / 2, 1.0 + k * 1.95, s * 0.42))
        m.add(ball(Mat(0x503010, 0x281404, 'ramp'), (0.7, 0.7, 0.12), 9, 3), (-0.4, 28.6, s * 0.4))
    return m.bend(lambda x, y, z: (x, -z, y))


def bare_hair():
    """What is under Link's hat, on his head (Loony_OnHead): blond hair pressed flat, tufts at his neck, one standing up on top"""
    h = Mat(0xf0c050, 0xcc9434, 'hair')
    m = Mesh()
    m.add(ball(h, (6.0, 5.8, 5.8), 11, 7, uv=(5, 1)), (0, 4.3, -0.4))
    for k in range(7):
        a = (k - 3) * 0.44
        x, z = 5.4 * sin(a), -5.0 * cos(a)
        m.add(loft(h, [((x * 0.8, 3.6, z * 0.8), 2.2, 1.6), ((x, 0.6, z), 1.7, 1.1), ((x * 1.12, -1.6 - 0.7 * (k % 2), z * 1.25), 0, 0)], 6, up=(0, 0, 1)))
    m.add(loft(h, [((0.4, 9.2, -1.6), 1.2, 1.0), ((0.9, 11.2, -2.4), 0.8, 0.6), ((0.2, 12.8, -4.0), 0, 0)], 5, up=(0, 0, 1)))
    return m


def ice_floe():
    """Thin Ice: a sheet of lake ice, 6-sided, 104 across its corners (along x), 90 across its sides, flat on y 0: frost along its edge, old cracks, bubbles under it"""
    m = Mesh()
    n = 6
    clear, frost = Mat(0x9cd4f0, 0x5894c8, 'clay'), Mat(0xeef8ff, 0xb0d8f0, 'clay')
    at = lambda k, r: (r * cos(tau * k / n), r * sin(tau * k / n))
    v = lambda p, y=0.5: ((p[0], y, p[1]), (p[0] * 0.03, p[1] * 0.03))
    for k in range(n):
        a, b = at(k, 51.5), at(k + 1, 51.5)
        c, d = at(k, 45 + 2.5 * sin(k * 2.3)), at(k + 1, 45 + 2.5 * sin(((k + 1) % n) * 2.3))
        m.quad(frost, v(d, 0.9), v(b, 0.4), v(a, 0.4), v(c, 0.9))
        m.tri(clear, v((0, 0), 0.9), v(d, 0.9), v(c, 0.9))
    line = Mat(0xf4fcff, glow=True)
    for pts in ([(-40, -12), (-18, -4), (-6, -14), (14, -8), (38, -22)], [(-6, -14), (-10, -34)], [(6, 38), (2, 20), (16, 8)], [(2, 20), (-16, 24)]):
        for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
            l = math.hypot(x1 - x0, z1 - z0)
            nx, nz = -(z1 - z0) / l * 0.45, (x1 - x0) / l * 0.45
            m.quad(line, v((x0 + nx, z0 + nz), 1.2), v((x1 + nx, z1 + nz), 1.2), v((x1 - nx, z1 - nz), 1.2), v((x0 - nx, z0 - nz), 1.2))
    for x, z, r in ((24, 24, 2.4), (29, 18, 1.4), (-28, 14, 2.0), (18, -30, 1.7)):
        m.add(ball(Mat(0xd8f0ff, glow=True), (r, 0.3, r), 6, 2), (x, 1.0, z))
    return m


def ice_cracks():
    """...it cracks: white cracks 80 across, flat on y 0, chips of ice come up"""
    c = Mat(0xffffff, glow=True)
    m = Mesh()
    seed = lambda k: (math.sin(k * 12.9898) * 43758.5453) % 1
    v = lambda x, z: ((x, 1.8, z), (0, 0))
    bends = []
    for k in range(9):
        a = tau * k / 9 + 0.3 * seed(k)
        p, r = [(0, 0)], 0
        for s in range(3):
            r += 9 + 6 * seed(k * 7 + s)
            a += 0.8 * (seed(k * 3 + s * 5) - 0.5)
            p.append((r * cos(a), r * sin(a)))
        bends.append(p)
        for s in range(3):
            (x0, z0), (x1, z1) = p[s], p[s + 1]
            l = math.hypot(x1 - x0, z1 - z0)
            nx, nz = -(z1 - z0) / l, (x1 - x0) / l
            w0, w1 = 1.5 * (1 - s / 3) + 0.2, 1.5 * (1 - (s + 1) / 3) + 0.1
            m.quad(c, v(x0 + nx * w0, z0 + nz * w0), v(x1 + nx * w1, z1 + nz * w1), v(x1 - nx * w1, z1 - nz * w1), v(x0 - nx * w0, z0 - nz * w0))
    # From crack to crack, as in glass
    for j in (1, 2):
        for k in range(9):
            if (k + j) % 4 == 3:
                continue
            (x0, z0), (x1, z1) = bends[k][j], bends[(k + 1) % 9][j]
            l = math.hypot(x1 - x0, z1 - z0)
            nx, nz = -(z1 - z0) / l * 0.6, (x1 - x0) / l * 0.6
            m.quad(c, v(x0 + nx, z0 + nz), v(x1 + nx, z1 + nz), v(x1 - nx, z1 - nz), v(x0 - nx, z0 - nz))
    e = Mat(0xc8ecff, shine=0xffffff)
    for k in range(5):
        a = tau * k / 5 + 0.4
        m.add(plate(e, [(-5, -3), (4, -4), (5, 3), (-4, 4)], 1.8, bevel=0.5), (13 * cos(a), 1.6, 13 * sin(a)), (-90 + 16 * cos(a * 3), math.degrees(a), 9))
    return m


def ice_hole():
    """...it broke: a hole 76 across, dark water in it, broken ice around and floes afloat"""
    m = Mesh()
    n = 16
    ring = [(38, 0x9cd4f0), (33, 0x3c78a8), (28, 0x184878), (17, 0x0c2c54)]
    wob = lambda k, r: r * (1 + 0.07 * sin(k * 2.9) + 0.05 * cos(k * 5.1))
    for i in range(len(ring)):
        r0, c = ring[i]
        r1 = ring[i + 1][0] if i + 1 < len(ring) else 0
        mat = Mat(c, glow=True)
        for k in range(n):
            a, b = tau * k / n, tau * (k + 1) / n
            v = lambda t, j, r: ((wob(j % n, r) * cos(t), 1.4 + i * 0.12, wob(j % n, r) * sin(t)), (0, 0))
            if r1:
                m.quad(mat, v(b, k + 1, r1), v(b, k + 1, r0), v(a, k, r0), v(a, k, r1))
            else:
                m.tri(mat, ((0, 1.4 + i * 0.12, 0), (0, 0)), v(b, k + 1, r0), v(a, k, r0))
    e = Mat(0xd0f0ff, shine=0xffffff)
    for k in range(9):
        a = tau * k / 9 + 0.2 * sin(k * 4)
        s = 1 + 0.35 * sin(k * 5.3)
        m.add(plate(e, [(-8 * s, -4), (8 * s, -4.4), (6 * s, 4), (0, 7 * s), (-6 * s, 4)], 2.6, bevel=0.7), (38 * cos(a), 2.4, 38 * sin(a)), (-90 + 26 * sin(k * 2.0), 90 - math.degrees(a), 18 * cos(k * 3.0)))
    for x, z, t in ((13, 6, 20), (-15, 9, 70), (2, -17, 140)):
        m.add(plate(e, [(-6, -4), (5, -5), (7, 3), (0, 6), (-6, 4)], 2.0, bevel=0.5), (x, 2.2, z), (-90 + 7 * sin(t), t, 0))
    return m


def loose_polygon():
    """Moving Day: one polygon of the ground, half of a square 60 wide around the origin (its square corner at (-30, 0, -30)), flat on y 0, seen from both sides, its edges and corners marked; the color given: it"""
    m = Mesh()
    c = [(-30, 0, -30), (30, 0, -30), (-30, 0, 30)]
    m.tri(Mat(None, two=True), *((p, (0, 0)) for p in (c[0], c[2], c[1])))
    line, dot = Mat(0xd8e8ff, glow=True), Mat(0x40a0ff, glow=True)
    for k in range(3):
        m.add(tube(line, [c[k], c[(k + 1) % 3]], 0.6, 4))
        m.add(lathe(dot, [(0, -2.6), (2.6, 0), (0, 2.6)], 6), c[k])
        # A handle in the middle of each edge
        a, b = c[k], c[(k + 1) % 3]
        m.add(lathe(Mat(0xffffff, glow=True), [(0, -1.4), (1.4, 0), (0, 1.4)], 4), tuple((x + y) / 2 for x, y in zip(a, b)))
    return m


def alley_cat():
    """Underfoot: a cat 13 to its ears without its legs (alley_legs at (0, 6, 4.6) and (0, 6, -4.6)) and tail (alley_tail at (0, 8.6, -6.4)), facing +z; the color given: its fur, striped"""
    fur, white = Mat(None, 0x382818, 'stripe'), Mat(0xfffaf0, 0xc8b8a4, 'fur')
    head = Mat(None, 0x685848, 'fur')
    m = loft(fur, [((0, 7.4, -7.7), 0, 0), ((0, 7.7, -7.0), 1.9, 2.1), ((0, 7.4, -5.4), 2.9, 3.1), ((0, 7.4, -3.4), 2.9, 3.0), ((0, 7.7, -0.4), 2.45, 2.55), ((0, 7.6, 2.6), 2.75, 3.0), ((0, 8.4, 4.8), 2.4, 2.8), ((0, 9.8, 6.4), 1.5, 1.8), ((0, 10.6, 6.9), 0, 0)], 11, uv=(2, 2))
    # A round head with cheeks, a blunt muzzle, a white bib
    m.add(blob(head, [(0, 11.3, 7.2, 2.9), (1.8, 10.5, 7.9, 1.9), (-1.8, 10.5, 7.9, 1.9)], 13, 8, uv=(3, 1), mid=(0, 11, 7.4)))
    m.both(ball(white, (1.05, 0.85, 0.95), 8, 5), (0.72, 10.1, 9.7))
    m.add(dome(white, 0.8, 0.5, 0.7, 7), (0, 9.4, 9.4), (30, 0, 0))
    m.add(loft(white, [((0, 9.4, 8.2), 0, 0), ((0, 8.2, 7.4), 1.7, 0.9), ((0, 6.2, 5.8), 1.6, 0.9), ((0, 5.0, 3.6), 0, 0)], 7, up=(0, 0, 1)))
    m.add(loft(Mat(0xf890a0, shine=0x071018), [((0, 10.95, 10.35), 0.5, 0.25), ((0, 10.7, 10.75), 0.42, 0.25), ((0, 10.4, 10.6), 0, 0)], 6, up=(0, 0, 1), closed=(True, False)))
    for s in (-1, 1):
        ear = sheet(head, lambda u, v, s=s: ((u - 0.5) * 2.7 * (1 - v) + s * 0.7 * v, -0.5 + 3.8 * v, 0.7 - 1.1 * (2 * u - 1) ** 2 * (1 - v) - 0.8 * v), 4, 3)
        m.add(ear.flip().bend(lambda x, y, z: (x, y, z - 0.5)), (s * 1.75, 13, 7.0), (0, s * 16, 0))
        m.add(sheet(Mat(0xf8a0a8), lambda u, v, s=s: ((0.5 - u) * 2.2 * (1 - v) + s * 0.6 * v, -0.4 + 3.2 * v, 0.55 - 0.7 * (2 * u - 1) ** 2 * (1 - v) - 0.7 * v), 3, 2).flip(), (s * 1.75, 13, 6.9), (0, s * 16, 0))
        m.add(dome(Mat(0x283018), 0.92, 0.95, 0.3, 9), (s * 1.3, 11.9, 9.5), (0, s * 22, 0))
        m.add(dome(Mat(0xd0f858, glow=True), 0.76, 0.8, 0.35, 9), (s * 1.3, 11.9, 9.62), (0, s * 22, 0))
        m.add(spot(Mat(0x101010, glow=True), 0.2, 0.66, 6), (s * 1.38, 11.9, 9.98))
        m.add(spot(Mat(0xffffff, glow=True), 0.17, 0.2, 5), (s * 1.38 + 0.3, 12.25, 10.02))
        for y in (10.3, 9.9):
            m.add(tube(Mat(0xffffff, two=True), [(s * 1.0, y - 0.1, 10.1), (s * 4.2, y * 2 - 10.1, 9.6)], [0.10, 0.03], 3))
    return m


def alley_legs():
    """...two of its legs, side by side, from the origin 6 down to white paws"""
    fur, white = Mat(None, 0x685848, 'fur'), Mat(0xfffaf0, 0xc8b8a4, 'fur')
    m = Mesh()
    m.both(loft(fur, [((1.7, 1.4, 0), 0, 0), ((1.75, 0.6, 0), 1.2, 1.55), ((1.75, -0.6, -0.1), 1.25, 1.6), ((1.7, -2.4, -0.45), 0.9, 1.05), ((1.7, -4.4, 0), 0.8, 0.8)], 8, up=(0, 0, 1)))
    m.both(loft(white, [((1.7, -3.8, 0), 0.75, 0.75), ((1.7, -4.0, 0), 0.92, 0.92), ((1.7, -5.0, 0.25), 0.98, 1.2), ((1.7, -5.7, 0.55), 1.12, 1.6), ((1.7, -6.0, 0.6), 0.9, 1.4)], 8, up=(0, 0, 1), closed=(False, True)))
    for x in (-0.45, 0, 0.45):
        m.both(tube(Mat(0x9c8c78), [(1.7 + x, -5.3, 1.95 - abs(x) * 0.4), (1.7 + x, -5.9, 2.1 - abs(x) * 0.4)], 0.07, 3))
    return m


def alley_tail():
    """...its tail, from the origin back toward -z and up, 11 tall, a white tip"""
    fur, white = Mat(None, 0x382818, 'stripe'), Mat(0xfffaf0, 0xe0d4c4, 'fur')
    m = tube(fur, [(0, -0.6, 1.0), (0, 0.4, -1.4), (0, 3.0, -2.8), (0, 5.8, -2.6), (0, 8.2, -2.2)], [0.9, 0.95, 0.95, 1.0, 0.95], 6, uv=(1, 1))
    m.add(loft(white, [((0, 7.8, -2.2), 1.0, 1.0), ((0, 9.8, -2.5), 0.8, 0.8), ((0, 11.4, -3.4), 0, 0)], 6, up=(0, 0, 1)))
    return m


def dish():
    """Tower of Plates: a china plate 20 across, 2.4 high, its foot at the origin, blue rings, a gold rim"""
    c = Mat(0xf8f8ff, shine=0x070700)
    m = lathe(c, [(0, 0.1), (4.8, 0.1), (5.0, 0), (5.5, 0.05), (6.2, 0.7), (8.4, 1.6), (9.9, 2.2)], 20)
    m.add(lathe(Mat(0xf0c850, shine=0x0f3870), [(9.9, 2.15), (10.05, 2.4), (9.7, 2.5)], 20))
    m.add(lathe(c, [(9.7, 2.5), (8.7, 2.22), (8.7, 2.22, Mat(0x3868d0)), (8.0, 2.0), (6.3, 1.4)], 20))
    m.add(lathe(c, [(6.3, 1.4), (5.2, 0.9), (0, 0.8)], 20))
    return m


MODELS = [bomb, hen, hen_wing, hen_head, carton, pogo, coil, rubber_foot, balloon, party_hat, mustache, shades, bulwark, mine,
          emitter, banana, conch, howitzer, hissbulb, hiss_root, skiff, bee, bee_wing, wraith, wraith_arm, thundercloud,
          iron_ball, chain_link, shackle, puppet_cross, rift_orb, clay_pot, grapnel, flame, jaw, boulder,
          wish_star, fairy_wing, antenna, disc,
          bellows, puddle, link_cap, flesh_gag, nose_pole, beard, cane, pacifier,
          snowball, stilt, crate, bedroll, chest, lantern, paper_plane, office_chair, bucket, great_pot,
          stake, belt, golf_hole, golf_flag, golf_ball, tile_ice, tile_mud, tile_spring, tile_speed, big_cannon,
          windup_key,
          ring_post, parachute,
          dirt_mound, picket_pay, picket_hits, picket_day, picket_hp, hide_bush,
          dog, dog_leg, dog_tail, angry_sun, sun_rays, invader_a, invader_b, die, board_space, fly_swatter,
          fish_tail, fish_front, big_arrow, bomb_leaves,
          wave_body, wave_foam, water_sheet, spike_wall, bare_foot, cobweb, giant_weed, thorn_vine,
          wall_eye, eye_iris, crack, crack_glow, twister, air_bubble,
          coffin, suit_front, neck, cage, dove, dove_wing, goron_ball, rail, switch_lever, ben_statue,
          fly, fly_wing, wiper, mud_splat, mud_smear, seaweed, tank_castle, tank_fish, tank_gravel,
          toll_booth, toll_arm, poison_skull,
          bar_head, bar_jaw, bar_piece, bar_tail,
          slinky_ring, toy_head, toy_chest, toy_hips, toy_leg, toy_arm, toy_hand, toy_brick, bone_skull, bone_ribs,
          bone_hips, bone_long, bone_foot, bone_hand, glass_head, glass_chest, glass_hips, glass_limb, glass_foot,
          glass_crack, snail_shell, snail_stalk,
          gum_face, hot_tongue, rubber_arm, kite, kite_bow, rope_loop,
          bounce_tile, firecracker, giant_log, carpet_strip, carpet_end, rope_piece, puck, record_label, record_wedge,
          record_arm,
          mimic_teeth, mimic_lid, cream_pie, tomato, thrown_fish, cream_splat, tomato_splat, hen_reins, imp_body,
          imp_arm, imp_leg, imp_club, imp_lance, shadow_arm, shadow_hand, jack_box, jack_lid, jack_crank,
          boxing_glove, straw_roll, sumo_belt,
          folk_arm, folk_hand, folk_leg, folk_mime, mime_glove, folk_gran, slipper, folk_kid, megaphone, folk_post,
          parcel, folk_sale, folk_man, bowler, briefcase, cow, cow_leg, cow_tail, skunk, skunk_tail,
          toy_hammer, rubber_hilt, rubber_blade, rubber_tip, prop_broom, prop_ladder, prop_torch, prop_meat,
          frying_pan, plunger, leaf_blower, dead_leaf, haunted_bow, haunted_hook,
          cat_paw, cat_leg, fish_hook, bait_rupee, weigh_dial, magnify_glass, giant_fork, giant_knife, axe_gate,
          pendulum_axe, icicle, frost_cap, stone_face, stone_brows,
          geyser_vent, steam_plume, volcano, lava_pool, lava_rock, hole_cracks, sink_hole, roller_body, roller_drum,
          roller_wheel, powder_keg, portal_ring, portal_swirl, fog_claw, fog_claw_open, ball_patch, ball_patch_far,
          cat_body, cat_sit, cat_head, cat_limb, cat_tail, crank_lamp, crank_arm,
          tea_table, tea_chair, tea_cup, shake_cup, loose_sign, garden_rake, flower_pot, grand_piano, toast,
          rainbow_piece, hot_pepper, red_button, button_cap, press_sign, butter_wing, butter_body,
          tyrant_body, tyrant_arm, tyrant_leg, owl_body, owl_head, maze_ghost, ghost_eyes, ghost_fright,
          big_slingshot, bone_fire, tall_torch, scare_face,
          silence_sign, soul_heart, idol, pedestal, step_meter, firework, shower_stall, shower_head, fortune_wheel,
          wheel_stand, judge_bench, judge_pot, gavel, pot_juror, jury_box, dock, choice_desk, point_hand,
          wheel_pictures,
          vote_free, vote_guilty,
          big_fire, googly_eye,
          ice_block, plank, quicksand, hailstone,
          brown_owl, brown_owl_head, owl_lids, owl_wing, owl_folded, kick_boot, trophy, rubber_stamp, contract, spent_shell, detonator, bar_cap, bar_leg, kill_switch, kill_lever, race_flag, generator, fly_wheel, wire_post,
          vending, pop_can, popcorn, moth_feeler, sponge_body, cuckoo_door, clock_face, clock_hand, clock_swing, clock_weight, beehive, claw_base,
          claw_thumb, flea, hungry_hat, hungry_jaw, arm_knot, yoyo_half, hamster_ball, tutu, horse_body,
          horse_leg,
          fishing_rod, rocket_pack, war_drum, drum_stick, mover_cap, roo_body, roo_leg, kick_sign, ant,
          vacuum, vac_nozzle, bomb_egg, chick, guitar, music_note, music_notes, spear_head, gravity_gun, spider_body, spider_leg,
          cocoon, tumbleweed, beach_ball, gravestone, grave_pit, sprinkler, shark, shark_fin, well_hole,
          folk_boss, iron_body, iron_arm, hex_tile, piranha_top, piranha_jaw, spiny, weeper, weeper_up,
          weeper_arm, melon_half, citrus_half, apple_half, school_desk, ruler, dish, loose_polygon, alley_cat,
          alley_legs, alley_tail, bare_hair, ice_floe, ice_cracks, ice_hole]


# ---------------------------------------------------------------------------
# Written: F3DEX2's commands, two words each
# ---------------------------------------------------------------------------

CULL_BOTH = 0x600
TEXTURE_GEN = 0x40000
COMBINED, TEXEL0, PRIM, SHADE, ENV, ZERO = 0, 1, 3, 4, 5, 31


def combine(c0, c1):
    """Two cycles of (a - b) * c + d; the alpha is the color's own"""
    a0, b0, m0, d0 = c0
    a1, b1, m1, d1 = c1
    w0 = 0xfc << 24 | (a0 & 15) << 20 | m0 << 15 | 7 << 12 | 7 << 9 | (a1 & 15) << 5 | m1
    w1 = (b0 & 15) << 28 | (d0 & 7) << 15 | 7 << 12 | PRIM << 9 | (b1 & 15) << 24 | 7 << 21 | 7 << 18 | (d1 & 7) << 6 | 7 << 3 | COMBINED
    return w0, w1


SYNC = (0xe7000000, 0)
TEXTURE_OFF = (0xd7000000, 0)
SET = lambda bits: (0xd9ffffff, bits)
CLEAR = lambda bits: (0xd9000000 | (~bits & 0xffffff), 0)
# The color times the light (how K3_Begin leaves it); the color alone; from
# one color to another along a texture, by itself or times the light: the
# texture where the mesh says, or where what is around it would be reflected
PLAIN = [combine((PRIM, ZERO, SHADE, ZERO), (ZERO, ZERO, ZERO, COMBINED)), TEXTURE_OFF, CLEAR(TEXTURE_GEN)]
GLOW = [combine((ZERO, ZERO, ZERO, PRIM), (ZERO, ZERO, ZERO, COMBINED)), TEXTURE_OFF, CLEAR(TEXTURE_GEN)]
TEXTURED = [combine((PRIM, ENV, TEXEL0, ENV), (COMBINED, ZERO, SHADE, ZERO)), (0xd7000002, 0xffffffff), CLEAR(TEXTURE_GEN)]
GLOWING = [combine((PRIM, ENV, TEXEL0, ENV), (ZERO, ZERO, ZERO, COMBINED)), (0xd7000002, 0xffffffff), CLEAR(TEXTURE_GEN)]
SHINING = [TEXTURED[0], (0xd7000002, 0x07c007c0), SET(TEXTURE_GEN)]
JEWEL = [GLOWING[0], *SHINING[1:]]

# 32x32 I4, repeating (gsDPLoadTextureBlock_4b): its address is added to the first
LOAD_TEXTURE = [(0xfd900000, 0), (0xf5900000, 7 << 24 | 5 << 14 | 5 << 4), (0xe6000000, 0), (0xf3000000, 7 << 24 | 255 << 12 | 1024),
                SYNC, (0xf5800000 | 2 << 9, 5 << 14 | 5 << 4), (0xf2000000, 124 << 12 | 124)]
# 64x64: its places are those of a small one, twice as far apart (a shift of 15)
LOAD_BIG = [(0xfd900000, 0), (0xf5900000, 7 << 24 | 6 << 14 | 6 << 4), (0xe6000000, 0), (0xf3000000, 7 << 24 | 1023 << 12 | 512),
            SYNC, (0xf5800000 | 4 << 9, 6 << 14 | 15 << 10 | 6 << 4 | 15), (0xf2000000, 252 << 12 | 252)]

# What a model's display list is made of: each of these is one byte in it, a
# K3M_DL_... for the game. Those that say the same every time are written out
# in chaos_models.h; the others are followed by what they need (Reader_Model)
SAME = {'PLAIN': PLAIN, 'GLOW': GLOW, 'TEXTURED': TEXTURED, 'GLOWING': GLOWING, 'SHINING': SHINING, 'JEWEL': JEWEL,
        'SYNC': [SYNC], 'BOTH_SIDES': [CLEAR(CULL_BOTH)], 'TEXTURE': LOAD_TEXTURE, 'TEXTURE_BIG': LOAD_BIG,
        'END': [SYNC, *PLAIN, CLEAR(CULL_BOTH), (0xdf000000, 0)]}
DL = [*SAME, 'PRIM', 'ENV', 'PART']
MODEL_TEXTURES = 6      # At most, in one
MODEL_QUESTIONS = 80000 # At most, to read one


def bright(mat):
    """A polished thing where it catches the light: its color and the light's"""
    return sum(min(255, (mat.color >> k & 255) + (mat.shine >> k & 255)) << k for k in (16, 8, 0))


def units(tex):
    return 4 if hasattr(globals()[tex], 'size') else 1


def write_model(name, parts):
    """What the game makes it from (questions in chaos_pack.py), its textures, how much memory it takes and where in that
    its list starts (textures, vertices and list: 512, 16 and 8 bytes each)"""
    order = []
    for mat, _, _ in parts:
        t = mat.picture()
        if t and t not in order:
            order.append(t)
    if len(order) > MODEL_TEXTURES:
        sys.exit('%s: over %d textures' % (name, MODEL_TEXTURES))

    def color(c):
        return c >> 16, c >> 8 & 255, c & 255

    look = loaded = None
    two = False
    out = []
    for mat, verts, tris in parts:
        ops = []
        if mat.two and not two:
            # (K3_ModelR hides the backs, or mirrored the fronts, before the list)
            two = True
            ops.append(('BOTH_SIDES',))
        ops.append(('SYNC',))
        tex = mat.picture()
        if tex and tex != loaded:
            large = hasattr(globals()[tex], 'size')
            ops.append(('TEXTURE_BIG' if large else 'TEXTURE', sum(units(t) for t in order[:order.index(tex)])))
            loaded = tex
        want = ('JEWEL' if mat.glow else 'SHINING') if mat.shine is not None else 'GLOWING' if mat.tex and mat.glow else 'TEXTURED' if mat.tex else 'GLOW' if mat.glow else 'PLAIN'
        if want != look:
            ops.append((want,))
            look = want
        if mat.color is not None:
            ops.append(('PRIM', *color(mat.color if mat.shine is None else bright(mat))))
        env = mat.dark if mat.shine is None else mat.color
        if env is not None:
            ops.append(('ENV', *color(env)))
        out.append((ops, verts, tris))
    end = [('END',)]
    commands = lambda ops: [(DL.index(op), *more) for op, *more in ops]
    shift, out = prepare([(commands(ops), verts, tris) for ops, verts, tris in out])
    asked, read = questions(shift, out, commands(end))
    sent = size = 0
    for (ops, *_), tris in zip([*out, (commands(end),)], [*read, []]):
        size += sum(len(SAME[DL[op]]) if DL[op] in SAME else 1 for op, *_ in ops)
        for _, load, local in batches(tris):
            sent += len(load)
            size += (1 if load else 0) + (len(local) + 1) // 2
    listed = sum(units(t) for t in order) * TEX * TEX // 2 + sent * 16
    size = listed + size * 8 + 15 & ~15
    if size > 0x9000:
        sys.exit('%s: %d bytes, over 36 KB' % (name, size))
    if len(asked) > MODEL_QUESTIONS:
        sys.exit('%s: %d questions, over %d: it would take the game too long' % (name, len(asked), MODEL_QUESTIONS))
    print('%-14s %4d triangles %4d vertices (%4d sent) %6d questions %6d bytes  %s' % (name, sum(len(p[2]) for p in out), sum(len(p[1]) for p in out), sent, len(asked), size, ' '.join(order)))
    return asked, order, size, listed


def pack(nibbles):
    return bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))


# Drawn by the dozen: not many more triangles than they were made with
MANY = ('ice_block hailstone plank crack crack_glow neck wall_eye eye_iris cow_leg puddle flame dirt_mound frost_cap ball_patch ball_patch_far dove dove_wing butter_wing '
        'butter_body mud_splat boulder steam_plume straw_roll icicle slinky_ring chain_link spike_wall cobweb wave_foam '
        'spent_shell music_note music_notes loose_polygon alley_cat alley_legs alley_tail ant dish hex_tile popcorn flea ice_floe '
        'rubber_arm rope_piece record_wedge carpet_strip rainbow_piece bounce_tile plume').split()


def sculpt(name):
    """As round as there is room for, and with a sheen where that isn't a texture too many"""
    made = globals()[name]()
    least, grow = (0, 1.2) if name in MANY else (900, 1.9)
    count = lambda parts: len({m.picture() for m, *_ in parts} - {None})
    parts = finish(made)
    if count(parts) > MODEL_TEXTURES:
        parts = finish(made, sheens=False)
    while True:
        done = shaded(rounded(parts, least, grow))
        try:
            return name, done, write_model(name, done)
        except SystemExit as why:
            if grow <= 1.1:
                raise ValueError(why)       # (Pool waits forever for one that has left)
        least, grow = least * 0.88, grow * 0.92


def main():
    only = sys.argv[2:]
    tex = {f.__name__: texels(f) for f in TEXTURES}
    # (As many at once as there are processors: the shading takes a while)
    with Pool() as pool:
        made = pool.map(sculpt, [f.__name__ for f in MODELS if not only or f.__name__ in only], 4)
        parts = {name: p for name, p, _ in made}
        start = likely([w[0] for *_, w in made])
        packed = pool.starmap(write, [(w[0], start) for *_, w in made], 4)
    done = [(globals()[name], raw, len(w[0]), *w[1:]) for (name, _, w), raw in zip(made, packed)]
    if not only:
        shelf, shelves = bank()
        if shelves > 127:
            sys.exit('%d textures of 512 bytes (a big one is four): over 127, more than a row has bits for' % shelves)
        table, blob = b'', b''.join(pack(tex[name]) for name in shelf) + start
        at = len(MODELS) * 32
        for f, raw, w, order, size, listed in done:
            p = np.array([v[0] for _, vs, _ in parts[f.__name__] for v in vs])
            lo, hi = p.min(0), p.max(0)
            # Its color: the one most of its triangles have
            mat = max(parts[f.__name__], key=lambda q: len(q[2]))[0]
            shiny = parts[f.__name__][0][0].shine is not None
            table += struct.pack('>IHH3h3HIH6B', at + len(blob), size, listed, *(int(k) for k in (lo + hi) // 2), *(int(k) for k in hi - lo),
                                 (1 if shiny else 0) if mat.color is None else mat.color << 8 | 255, w >> 4,
                                 *(shelf[t] + 1 | (0x80 if units(t) > 1 else 0) for t in order), *[0] * (MODEL_TEXTURES - len(order)))
            blob += raw
        open(OUT, 'wb').write(table + blob)
        lines = ['#ifndef CUSTOM_CHAOS_MODELS_H', '#define CUSTOM_CHAOS_MODELS_H', '',
                 '/* Fork: Chaos Mode, the models in chaos_models.bin (K3_Model): made by', ' * scripts/chaos-models.py, do not edit, run it again */', 'enum', '{']
        for f, *_ in done:
            lines.append('    %-20s /* %s */' % ('K3M_%s,' % f.__name__.upper(), ' '.join(f.__doc__.split()).rstrip('.')))
        lines += ['    K3M_MAX,', '};', '', '/* The textures they share, 512 bytes each (a big one is four) */', '#define K3M_TEXTURES %d' % shelves, '', '/* What their display lists are made of (write_model, Reader_Model in Custom_Chaos_Reader/model.c) */', 'enum', '{']
        lines += ['    K3M_DL_%s,' % k for k in DL] + ['};', '', '/* The commands of those that are always the same, up to K3M_DL_END: how many, and them */']
        lines += ['#define K3M_DL_COMMANDS \\'] + ['    %d, %s, \\' % (len(v), ', '.join('0x%08x' % w for c in v for w in c)) for v in SAME.values()]
        lines += ['', '#endif', '']
        open(HEADER, 'w').write('\n'.join(lines))
        print('%s: %d bytes, %d of them the models, %d in memory' % (os.path.normpath(OUT), len(table + blob), sum(len(d[1]) for d in done), sum(d[4] for d in done)))
    if len(sys.argv) > 1:
        preview(sys.argv[1], parts, tex)


def preview(path, parts, tex):
    from PIL import Image, ImageDraw
    keys = {'ice_block': 0xa0e0ff, 'bomb': 0x2c3670, 'hen': 0xfff8f0, 'hen_wing': 0xfff8f0, 'hissbulb': 0xb04890, 'thundercloud': 0xa4a8bc, 'rift_orb': 0x50c8f0,
            'party_hat': 0x3070e8, 'flame': 0xff7020, 'wish_star': 0xffd030, 'fairy_wing': 0xffb0f0, 'puddle': 0x48c060, 'link_cap': 0x2c9040,
            'big_fire': 0xff7020, 'pot_juror': 0xc87848, 'soul_heart': 0xff4070, 'maze_ghost': 0xff3030, 'button_cap': 0xe02020,
            'hot_pepper': 0xe02818, 'butter_wing': 0xf0a030, 'rainbow_piece': 0xffffff, 'crank_lamp': 0xfff0a0, 'portal_swirl': 0xff8020,
            'portal_ring': 0xff8020, 'steam_plume': 0xd8f0ff, 'stone_face': 0xffd060, 'bait_rupee': 0x30d850, 'dead_leaf': 0xd06820,
            'folk_man': 0xc84838, 'folk_leg': 0x404868, 'folk_hand': 0xf0c090, 'folk_arm': 0x3870c0, 'jack_lid': 0x3070e0, 'jack_box': 0x3070e0,
            'shadow_hand': 0x201030, 'shadow_arm': 0x201030, 'imp_club': 0xd84838, 'imp_leg': 0xd84838, 'imp_arm': 0xd84838, 'imp_body': 0xd84838,
            'bounce_tile': 0xf04060, 'kite_bow': 0xffd030, 'gum_face': 0xff70b0, 'glass_foot': 0x90e0e8, 'glass_limb': 0x90e0e8,
            'glass_hips': 0x90e0e8, 'glass_chest': 0x90e0e8, 'glass_head': 0x90e0e8, 'toy_brick': 0xe03030, 'toy_arm': 0x2c9040,
            'toy_chest': 0x2c9040, 'slinky_ring': 0x50b0ff, 'bar_tail': 0xa850ff, 'bar_piece': 0xa850ff, 'tank_fish': 0xf87820, 'neck': 0xf0b890,
            'air_bubble': 0xb0e8ff, 'twister': 0xc8b898, 'crack_glow': 0xff7018, 'water_sheet': 0x3080c0,
            'wave_body': 0x3888d0, 'board_space': 0x3878f0, 'invader_b': 0x50e0ff, 'invader_a': 0xff50c0}
    size = 260
    turns = (28, 205) if len(parts) > 6 else (28, 118, 208, 298)
    cols = (8 if len(parts) > 6 else 4) // len(turns)
    out = Image.new('RGB', (cols * len(turns) * size, -(-len(parts) // cols) * (size + 14)))
    d = ImageDraw.Draw(out)
    views = []
    for i, (name, p) in enumerate(parts.items()):
        if name in ('hen_head', 'mustache', 'shades', 'jaw', 'flesh_gag', 'nose_pole', 'beard', 'pacifier', 'hot_tongue', 'gum_face', 'glass_head', 'bone_skull', 'toy_head', 'bucket'):
            # Out of the head's frame again
            back = lambda v: (v[2], -v[1], v[0])
            p = [(m, [(back(v[0]), back(v[1]), v[2]) for v in vs], t) for m, vs, t in p]
        views += [(p, tex, keys.get(name, 0xe04040), size, turn, 16) for turn in turns]
        d.text((i % cols * len(turns) * size + 4, i // cols * (size + 14) + 1), name, fill=(255, 255, 255))
    with Pool() as pool:
        for i, im in enumerate(pool.starmap(render, views, 4)):
            out.paste(Image.fromarray(im), (i % (cols * len(turns)) * size, i // (cols * len(turns)) * (size + 14) + 14))
    out.save(path)


if __name__ == '__main__':
    main()
