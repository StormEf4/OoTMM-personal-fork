#!/usr/bin/env python3
"""
Fork: Chaos Mode's own models (packages/generator/data/static/chaos_models.bin,
in the ROM at CHAOS_MODELS_VROM): what an effect puts in the world when
the 3D kit's plain shapes (chaos_3d.h) are not enough. Each is one mesh,
sculpted here with chaos_mesh.py: smooth, with textures (wood, feathers,
cardboard...) and polished metal. K3_Model draws one by its number (K3M_BOMB...,
in Custom_Chaos/chaos_models.h, written here too): it is read from the ROM
when it is first drawn, and its memory given back once it no longer is.

The file: for each model 24 bytes, where it is and how long, its middle and
size, and a color (what is drawn in its place with no memory left; 0 or 1: the
one K3_Model is given, 1 when that is polished); then each one's textures,
vertices and display list, that at its end. Addresses in the list are offsets
in the model until it is loaded. The generator makes a compressed file in the
ROM of each model (lib/combo/randomizer/custom-chaos.ts).

    python3 scripts/chaos-models.py [preview.png [name...]]

With a file name: a picture of the models too (all, or those named).
Notes: docs/custom/chaos-art.md.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chaos_mesh import *

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'packages', 'generator')
OUT = os.path.join(ROOT, 'data', 'static', 'chaos_models.bin')
HEADER = os.path.join(ROOT, 'src', 'common', 'ovl', 'actors', 'Custom_Chaos', 'chaos_models.h')
sin, cos, pi, tau = math.sin, math.cos, math.pi, math.tau


# ---------------------------------------------------------------------------
# Textures: 32x32, how much of the color (0 to 1) at (u, v); they repeat
# ---------------------------------------------------------------------------

def shine(u, v):
    """What polished things reflect: a window of light up left, the horizon, a rim from below"""
    x, y = u * 2 - 1, v * 2 - 1
    lamp = clamp(1.25 - math.hypot((x + 0.3) * 1.5, (y + 0.42) * 2.1) * 1.7)
    sky = clamp(0.42 - abs(y + 0.12) * 1.3) * 0.5
    rim = clamp((math.hypot(x, y) - 0.72) * 2.4) * clamp(0.5 + y * 0.9) * 0.55
    return clamp(lamp ** 1.5 + sky + rim)


def feather(u, v):
    """Rows of small overlapping feathers"""
    row = v * 4
    k = math.floor(row)
    x = (u * 4 + 0.5 * (k & 1)) % 1 - 0.5
    y = row - k
    edge = 0.95 - 1.5 * x * x
    tip = clamp(1 - abs(y - edge) * 7)
    return clamp(0.94 - 0.5 * tip - 0.2 * clamp((y - edge) * 5) - 0.1 * clamp(1 - abs(x) * 14))


def hair(u, v):
    """Strands along v"""
    w = 0.55 + 0.26 * sin(tau * (4 * u + 0.12 * sin(tau * v))) + 0.18 * sin(tau * (7 * u + 0.1 * sin(tau * v + 2)) + 1)
    return clamp(w + 0.22 * (soft_noise(u * 1, v, 8, 3) - 0.5))


def wood(u, v):
    """Grain along v"""
    w = u + 0.035 * sin(tau * v) + 0.02 * sin(tau * 2 * v + 1)
    g = 0.5 + 0.5 * sin(tau * (5 * w + 0.6 * sin(tau * w)))
    return clamp(0.55 + 0.4 * g ** 0.7 - 0.25 * (noise(int(u * 32), int(v * 4), 5) - 0.4))


def card(u, v):
    """Cardboard: its flutes just showing, flecks"""
    return clamp(0.86 + 0.07 * sin(tau * 8 * u) - 0.22 * (soft_noise(u, v, 4, 9) - 0.4) - 0.2 * (noise(int(u * 32), int(v * 32), 1) > 0.93))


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


def stripe(u, v):
    """Slanted stripes, smooth edges"""
    x = (u + v) * 2 % 1
    return clamp(0.5 + (0.25 - abs(x - 0.5)) * 9)


def bands(u, v):
    """Rings along v, two of each"""
    x = v * 2 % 1
    return clamp(0.5 + (0.27 - abs(x - 0.5)) * 9 + 0.35 * (noise(int(u * 32), int(v * 32), 4) - 0.5))


def ramp(u, v):
    """Light at the top, dark at the bottom, with soft lumps"""
    return clamp(1.02 - v * 1.02 + 0.16 * (soft_noise(u, v, 8, 6) - 0.5))


def worn(u, v):
    """Brushed metal: fine lines, a few scratches and spots"""
    s = 0.76 + 0.18 * (noise(int(v * 32), 3, 7) - 0.5) + 0.2 * (soft_noise(u, v, 4, 8) - 0.5)
    a = abs((u * 1.0 + v * 0.45) % 1 - 0.3)
    b = abs((u * 0.6 - v * 1.0) % 1 - 0.62)
    if a < 0.018 and 0.2 < v < 0.75:
        s += 0.24
    if b < 0.018 and 0.35 < u < 0.8:
        s -= 0.25
    return clamp(s - 0.2 * (noise(int(u * 32), int(v * 32), 11) > 0.96))


def ridges(u, v):
    """A shell's growth lines across v, paler bands between"""
    a = 0.5 + 0.5 * sin(tau * (6 * v + 0.12 * sin(tau * 2 * u)))
    b = 0.5 + 0.5 * sin(tau * (2 * v + 0.1 * sin(tau * u)))
    return clamp(0.18 + 0.4 * b + 0.42 * a ** 2)


def veins(u, v):
    """A leaf's or a bulb's: a middle vein, side ones slanting up"""
    x = abs((u * 2) % 1 - 0.5)
    mid = clamp(1 - x * 16)
    side = clamp(1 - abs(((v * 4 + x * 1.7) % 1) - 0.5) * 9) * 0.55
    return clamp(0.95 - 0.75 * max(mid, side) - 0.16 * soft_noise(u, v, 8, 12))


def cloth(u, v):
    """Folds down v, a weave over them"""
    f = 0.62 + 0.24 * sin(tau * (3 * u + 0.12 * sin(tau * v))) + 0.12 * sin(tau * (5 * u) + 2)
    return clamp(f + (0.05 if (int(u * 32) + int(v * 32)) & 1 else -0.05))


LETTERS = {'F': '111100110100100', 'A': '010101111101101', 'I': '111010010010111', 'R': '110101110101101', 'P': '111101111100100', 'Y': '101101010010010', 'N': '101111111111101',
           'O': '111101101101111', 'H': '101101111101101', 'T': '111010010010010', 'S': '111100111001111', 'D': '110101101101110', 'M': '101111111101101', 'E': '111100110100111', '!': '010010010000010'}


def painted(u, v, *lines):
    """Two lines in thick letters, a frame around them: a picket sign"""
    x, y = int(u * 32), int(v * 32)
    if x in (0, 31) or y in (0, 31):
        return 0.3
    for n, line in enumerate(lines):
        wide = len(line) * 7 - 1
        cx, cy = x - (32 - wide) // 2, y - (4 + n * 13)
        if 0 <= cy < 10 and 0 <= cx < wide and cx % 7 < 6 and LETTERS[line[cx // 7]][cy // 2 * 3 + cx % 7 // 2] == '1':
            return 0.0
    return clamp(0.95 + 0.1 * (noise(x, y, 7) - 0.5))


def pay(u, v):
    return painted(u, v, 'FAIR', 'PAY')


def hits(u, v):
    return painted(u, v, 'NO', 'HITS')


def day(u, v):
    return painted(u, v, 'DAY', 'OFF')


def hp(u, v):
    return painted(u, v, 'MORE', 'HP!')


TEXTURES = [shine, feather, hair, wood, card, stamp, stripe, bands, ramp, worn, ridges, veins, cloth, pay, hits, day, hp]


def texels(f):
    out = []
    for y in range(TEX):
        for x in range(TEX):
            s = sum(f((x + 0.25 + 0.5 * (k & 1)) / TEX, (y + 0.25 + 0.5 * (k >> 1)) / TEX) for k in range(4)) / 4
            out.append(int(clamp(s) * 15 + 0.5))
    return out


# ---------------------------------------------------------------------------
# Models
# ---------------------------------------------------------------------------

STEEL = Mat(0x5a606c, shine=0xb8c4d8)
IRON = Mat(0x30343e, shine=0x8c98b0)
CHROME = Mat(0x8c94a4, shine=0xe8f0ff)
GOLD = Mat(0xc88c20, shine=0xffe890)
BRASS = Mat(0xb8862c, shine=0xffe4a0)
RUBBER = Mat(0x24242c, shine=0x484c58)
BLACK = Mat(0x0c0c10, shine=0x9098a8)


def to_head(m):
    """Into the frame of Link's head (Pack_HeadFrame): +x ahead, -y up, z across"""
    return m.bend(lambda x, y, z: (z, -y, x))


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
    """The left one (+x), from its shoulder at the origin, folded back"""
    f = Mat(None, tex='feather')
    m = Mesh()
    m.add(loft(f, [((0.2, 0, 4.2), 0, 0), ((1.0, -0.2, 2.6), 0.9, 2.8), ((1.5, -0.8, -1), 1.1, 4.1), ((1.2, -1.0, -5), 0.9, 3.7), ((0.8, -0.2, -8.6), 0.6, 2.3), ((0.6, 0.9, -11), 0, 0)], 8, uv=(2, 2)))
    for y, z in ((-3.0, -7.4), (-1.6, -9.4)):
        m.add(loft(f, [((0.9, y + 1.0, z + 4), 0.5, 1.3), ((0.9, y, z), 0.4, 1.1), ((0.8, y - 0.2, z - 2.6), 0, 0)], 5))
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
    pts = [(2.5 * sin(tau * t * 3.5), 10 * t, 2.5 * cos(tau * t * 3.5)) for t in [i / 28 for i in range(29)]]
    return tube(CHROME, pts, 0.6, 3, uv=(1, 1))


def rubber_foot():
    """What a pogo stick lands on, its bottom at the origin"""
    return lathe(RUBBER, [(0, 0), (2.2, 0), (2.7, 0.5), (2.7, 1.5), (2.2, 2.0), (2.2, 2.0), (1.4, 2.4), (0, 2.4)], 9)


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
    m.add(ball(Mat(0xf0b020, 0xa86810, 'hair'), (2.9, 2.8, 2.6), 8, 4), (0, 0.8, 1.8))
    m.add(ball(Mat(0x2c1c10, 0x0c0604, 'hair'), (2.5, 2.4, 2.1), 8, 4), (0, 0.4, 4.9))
    m.both(ball(BLACK, (1.1, 1.6, 1.4), 6, 4), (1.9, 0.9, 5.7), (0, 26, 0))
    m.add(loft(IRON, [((0, -1.0, -9.2), 0.6, 0.6), ((0, -1.5, -12.4), 0, 0)], 4))
    m.both(tube(BLACK, [(0.8, 2.2, 5.9), (1.4, 3.9, 7.1), (2.0, 4.2, 8.6)], [0.25, 0.2, 0.0], 3))
    for z in (-1.0, 1.8):
        m.both(tube(BLACK, [(1.8, -1.6, z), (3.2, -3.2, z - 0.4), (3.0, -5.0, z - 1.4)], [0.35, 0.3, 0.0], 3))
    return m


def bee_wing():
    """The left ones (+x), from its back at the origin"""
    m = Mesh()
    w = Mat(0xe4f0ff, 0x90a8c8, 'veins', two=True)
    for reach, wide, back in ((9.5, 2.3, -1.6), (6.4, 1.7, -4.4)):
        m.add(sheet(w, lambda u, v: (reach * v, 0.8 * sin(pi * v), back * v + (u * 2 - 1) * wide * sin(pi * clamp(v * 0.88 + 0.1)) ** 0.7), 2, 4, uv=(0.5, 1)))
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
    """The left one (+x), from its shoulder at the origin, reaching to +z: a wide sleeve, bony fingers"""
    m = Mesh()
    c = Mat(0x8c90b4, 0x2c2c48, 'cloth')
    bone = Mat(0xe8e4cc, 0x8c8468, 'hair')
    m.add(loft(c, [((-3, 1, -3), 5.4, 6), ((2, -1, 8), 5.6, 6.4), ((2.5, -2, 17), 6.4, 8.4), ((1.5, -3.4, 25), 7.2, 11.4)], 9, uv=(2, 2)))
    m.add(loft(Mat(0x080610), [((1.5, -3.4, 24.8), 6.9, 11), ((2.2, -2, 16), 0, 0)], 9, inside=True))
    m.add(loft(bone, [((1.6, -0.6, 22), 1.6, 1.6), ((1.2, -0.8, 28), 1.9, 1.5), ((0.8, -1.0, 31.5), 2.8, 1.5)], 6))
    for k, (x, l) in enumerate(((-2.0, 6), (-0.2, 7.4), (1.6, 7.2), (3.2, 5.6))):
        m.add(tube(bone, [(x, -1.0, 31), (x * 1.5 - 0.2, 0.4, 31 + l * 0.55), (x * 1.7 - 0.4, -2.2, 31 + l)], [0.85, 0.7, 0.1], 4))
    return m


def thundercloud():
    """90 wide, lumpy, dark underneath. The color given: its lit top"""
    balls = [(-26, -2, 0, 15), (25, -3, 2, 14), (-12, 6, 7, 18), (12, 7, -5, 19), (0, 13, 0, 17), (-37, -5, -2, 10), (37, -6, 0, 9.5), (4, -3, 12, 14), (-6, -4, -12, 14), (20, 4, 10, 11), (-22, 6, -9, 11)]
    return blob(Mat(None, tex='ramp'), balls, 24, 13, uv=(3, 1), mid=(0, 1, 0))


def iron_ball():
    """Fifteen wide, the ring for its chain on top"""
    m = Mesh()
    m.add(ball(IRON, 7.5, 13, 8))
    # Its seam, and the ring the chain is on (up)
    m.add(lathe(IRON, [(7.4, -0.7), (7.9, -0.3), (7.9, 0.3), (7.4, 0.7)], 13), (0, 0, 0), (90, 0, 0))
    m.add(lathe(STEEL, [(2.8, 6.4), (2.8, 7.6), (2.0, 8.2), (0, 8.4)], 8))
    m.add(torus(STEEL, 1.7, 0.5, 8, 4), (0, 9.6, 0), (90, 0, 0))
    return m


def chain_link():
    """Five units along z, lying flat"""
    return torus(CHROME, 1.7, 0.5, 10, 4).bend(lambda x, y, z: (x * 0.85, y, z * 1.55))


def shackle():
    """Around an ankle, its hinge behind, a lock in front"""
    m = Mesh()
    m.add(lathe(STEEL, [(4.4, -1.7), (4.9, -1.9), (4.9, -1.9), (4.9, 1.9), (4.9, 1.9), (4.4, 1.7)], 12))
    m.add(lathe(IRON, [(4.95, -0.7), (5.3, -0.4), (5.3, 0.4), (4.95, 0.7)], 12))
    m.add(box(BRASS, 3.0, 3.2, 1.8, 0.4), (0, 0, 5.6))
    m.add(tube(STEEL, [(-0.9, 1.4, 5.8), (-0.9, 2.8, 5.8), (0.9, 2.8, 5.8), (0.9, 1.4, 5.8)], 0.32, 4, up=(0, 0, 1)))
    m.add(lathe(STEEL, [(0.8, -2.2), (0.8, 2.2), (0, 2.6)], 6), (0, 0, -5.2))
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
    clay = Mat(0xc87848, 0x7c3c20, 'worn')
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
    out = Mat(None, tex='ramp', glow=True, two=True)
    # Tongues around it, each longer or shorter and leaning its own way
    tips = (22, 14, 19, 12, 17, 15)
    for i, l in enumerate(tips):
        r = rotation((0, 0, 360 * i / len(tips) + 8 * (i % 2)))
        pts = [((0, 2.6, 0), 1.7, 0.8), ((0, 3.9, -l * 0.22), 1.9, 0.9), ((0.5, 4.0, -l * 0.48), 1.4, 0.7), ((1.3, 3.0, -l * 0.76), 0.8, 0.5), ((1.6, 2.6 - 1.6 * (i % 2), -l), 0, 0)]
        m.add(loft(out, [(tuple(r @ np.array(q)), w, h) for q, w, h in pts], 4, up=tuple(r @ np.array((0, 1, 0))), uv=(0, 0.95)))
    m.add(loft(Mat(0xffffff, 0xffe88c, 'ramp', glow=True), [((0, 0, 0.8), 0, 0), ((0, 0, 0), 2.7, 2.7), ((0, 0, -4), 3.5, 3.5), ((0, 0, -10), 2.0, 2.0), ((0, 0, -16), 0, 0)], 7, uv=(0, 0.95)))
    return m


def jaw():
    """Gigachad's, over Link's own, in his head's frame: wide at the corners, a square chin with a cleft"""
    m = Mesh()
    skin = Mat(0xf4cca4, 0xdcac84, 'cloth')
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
    m = Mesh()
    rock = Mat(0xa09078, 0x54483c, 'worn')
    b = ball(rock, (10, 8.4, 9.2), 8, 5, uv=(3, 2))
    # Each of its corners pushed in or out, then every face flat
    push = lambda x, y, z: 0.78 + 0.36 * noise(round(x * 3), round(y * 3) * 7 + round(z * 3), 5)
    b.bend(lambda x, y, z: tuple(k * push(x, y, z) for k in (x, y, z)))
    for i, (mat, g, c) in enumerate(b.tris):
        m.group = i
        m.tri(mat, *c)
    return m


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
    edge = []
    for i in range(17):
        a = mix(-0.62, 1.02, i / 16)
        # An upper lobe and a lower one
        r = 17.4 * max(0.0, cos((a - 0.44) * 1.5)) ** 0.5 if a > 0.02 else 13.8 * max(0.0, cos((a + 0.34) * 2.6)) ** 0.5
        edge.append((max(r, 5) * cos(a), max(r, 5) * sin(a)))
    z = lambda x, y: 1.6 * sin(min(1, math.hypot(x, y) / 17) * math.pi)
    pt = lambda k, e: ((k * e[0], k * e[1], z(k * e[0], k * e[1])), (0, 0.05 + 0.9 * (1 - k)))
    for a, b in zip(edge, edge[1:]):
        m.tri(skin, pt(0, a), pt(0.55, a), pt(0.55, b))
        m.quad(skin, pt(0.55, a), pt(0.93, a), pt(0.93, b), pt(0.55, b))
        m.quad(white, pt(0.93, a), pt(1, a), pt(1, b), pt(0.93, b))
    for a, l in ((0.72, 15), (0.36, 15.6), (-0.3, 12)):
        x, y = l * cos(a), l * sin(a)
        n = (-sin(a) * 0.35, cos(a) * 0.35)
        for o in (0.25, -0.25):
            m.tri(white, ((n[0], n[1], o), (0, 0)), ((-n[0], -n[1], o), (0, 0)), ((x, y, z(x, y) + o), (0, 0)))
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
    goo = Mat(None, shine=0x90ffb0)
    edge = lambda a, i: 1 + (0.13 * sin(3 * a + 0.5) + 0.09 * sin(5 * a + 2) + 0.05 * sin(8 * a)) * (1 if i < 4 else 0.5)
    m = lathe(goo, [(30, 0), (30.6, 1.1), (28.5, 2.1), (22, 1.9), (13, 2.7), (5, 3.3), (0, 3.4)], 20, edge)
    for x, z, r in ((14, 9, 4.2), (-17, 4, 3.4), (4, -18, 3.8), (-7, 15, 2.6), (20, -9, 2.4)):
        m.add(ball(goo, (r, r * 0.62, r), 8, 4), (x, 1.6, z))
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
    """Baby Link's, in his head's frame"""
    m = Mesh()
    m.add(lathe(Mat(0x58b0f0, shine=0x5078a0), [(0, -14), (150, -14), (172, 0), (150, 14), (150, 14), (0, 14)], 14, lambda a, i: 1 + 0.12 * cos(2 * a)), (0, 10, 800), (90, 0, 90))
    m.add(ball(Mat(0xf8f0e0, shine=0x505050), (62, 62, 40), 8, 4), (0, 10, 824))
    m.add(torus(Mat(0xf8d040, shine=0x807040), 105, 19, 12, 5), (0, -40, 872), (100, 0, 0))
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
    cloth_ = Mat(0x3c4458, 0x20242f, 'cloth')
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
    clay = Mat(0xc87440, 0x90481c, 'ramp')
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
    """Around Link's waist, a ring behind for a band or a chain"""
    m = lathe(Mat(0x7c4c24, 0x482810, 'cloth'), [(7.4, -1.4), (7.9, -1.1), (7.9, 1.1), (7.4, 1.4)], 12, lambda a, i: 1 - 0.14 * abs(cos(a)), uv=(6, 1))
    m.add(box(BRASS, 3.4, 3.4, 1.0, 0.4), (0, 0, 7))
    m.add(torus(CHROME, 1.9, 0.5, 10, 4), (0, 0, -8.6), (90, 0, 0))
    return m


def golf_hole():
    """Golf Link's cup, 24 around, lying at the origin: cut grass, a white rim, dark inside, the flag's stick"""
    green = Mat(0x58b040, 0x3c8428, 'cloth')
    m = lathe(green, [(33, 0), (31, 1.2), (24.5, 1.5), (24.5, 1.5, Mat(0xf8f8f0)), (22.5, 1.7, Mat(0xc8c8c0)), (21.5, 0.6, Mat(0x101408)), (0, 0.5)], 18, lambda a, i: 1 + (0.05 * sin(5 * a) if i < 2 else 0), uv=(6, 1))
    m.add(lathe(Mat(0xf0f0f0, 0xd03028, 'bands'), [(0.9, 0), (0.9, 76), (0, 77)], 6, uv=(1, 3)))
    m.add(ball(GOLD, 1.8, 7, 4), (0, 78, 0))
    return m


def golf_flag():
    """The flag on it, from the stick (the origin's line) to +x, 76 up"""
    c = Mat(0xe03028, 0xa01c18, 'cloth', two=True)
    m = sheet(c, lambda u, v: (0.8 + 25 * u, 75 - v * 17 * (1 - u) - 8.5 * u, 2.4 * sin(u * 5.5) * u), 6, 2, uv=(2, 1))
    m.add(ball(Mat(0xf8f8f0, two=True), (2.6, 2.6, 0.5), 8, 4), (8.5, 66.5, 0.9))
    return m


def golf_ball():
    """Golf Link himself, 26 across: dimples, his eyes and his cap"""
    white = Mat(0xf8f8f4, 0xc8ccd4, 'feather')
    m = ball(white, 13, 14, 9, uv=(4, 3)).bend(lambda x, y, z: (x, y if y < 5.5 else 5.5 + (y - 5.5) * 0.3, z))
    m.both(ball(Mat(0xffffff), (2.6, 3.5, 1.2), 8, 4), (4, 2, 11.8), (0, 18, 0))
    m.both(ball(Mat(0x2050a8), (1.5, 2.4, 0.8), 7, 4), (4.0, 1.7, 12.9), (0, 18, 0))
    m.add(ball(Mat(0xf0c098), (1.4, 1.2, 1.6), 6, 4), (0, -1.4, 13.0))
    m.add(tube(Mat(0x803020), [(-2.4, -5, 11.8), (0, -5.9, 11.6), (2.4, -5, 11.8)], 0.5, 4))
    cap = Mat(0x2c9040, 0x145020, 'cloth')
    m.add(loft(cap, [((0, 5.5, 0), 12.6, 12.6), ((0, 9.5, -0.8), 11.6, 11.8), ((0, 14.0, -3), 8.6, 8.6), ((0, 15.6, -8), 5.4, 5), ((0, 13.4, -14), 3, 2.8), ((0, 9.0, -18.5), 0, 0)], 11, up=(0, 0, 1), uv=(4, 3)))
    m.add(torus(cap, 12.4, 1.1, 14, 5), (0, 5.7, 0))
    # His hair, out under it
    for a in (-0.75, -0.3, 0.2, 0.62):
        m.add(loft(Mat(0xf0c850, 0xb08020, 'hair'), [((sin(a) * 11.6, 6, cos(a) * 11.6), 2.2, 1.2), ((sin(a) * 13.2, 3.6, cos(a) * 13.2), 1.5, 0.9), ((sin(a) * 13.2 + 1, 1.8, cos(a) * 13.2), 0, 0)], 5))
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
    m = patch(Mat(0x7c5830, 0x4c3418, 'cloth'), Mat(0x503818), Mat(0xc8a868))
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
    """Patchwork Floor: speed, 98 across, lying at the origin, its lightning"""
    m = patch(Mat(0xf07028, 0xc84c18, 'stripe'), Mat(0x90300c), Mat(0xfff0c0))
    bolt = [(-9, -31), (17, 4), (4, 4), (14, 31), (-6, 31), (-17, -4), (-3, -4)]
    m.add(plate(Mat(0xffe838, glow=True), bolt, 1.6, 0.3), (0, 4.2, 0), (-90, 0, 0))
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
    d = Mat(0x8c6034, 0x5c3c1c, 'cloth')
    lump = lambda a, i: 1 + 0.16 * (soft_noise(a / tau, i / 6, 5, 8) - 0.5) + 0.05 * sin(5 * a + i)
    m = lathe(d, [(23, -1), (19.5, 3.4), (14.5, 9), (9, 13.6), (4, 16.4), (0, 17)], 14, lump, uv=(5, 2))
    for a, r, s in ((0.4, 17, 3.4), (1.7, 19, 2.6), (2.9, 15, 4), (4.1, 18, 3), (5.4, 16, 3.6), (3.5, 9, 3)):
        m.add(ball(Mat(0x9c9080, 0x685c4c, 'worn'), (s, s * 0.8, s), 7, 4), (sin(a) * r, max(1.5, 14 - r * 0.7), cos(a) * r))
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
    """Hide and Seek: a bush to hide behind, 46 wide, 40 high, at the origin, a few flowers on it"""
    leaf = Mat(0x4c9c34, 0x2c6420, 'feather')
    m = blob(leaf, [(0, 16, 0, 15), (-13, 12, 3, 10), (13, 13, -2, 11), (-5, 28, -2, 10), (8, 26, 3, 9), (0, 10, 9, 9)], 16, 10, uv=(5, 4), mid=(0, 16, 0))
    for x, y, z in ((-9, 20, 11), (6, 14, 15), (11, 27, 8), (-14, 10, 9), (0, 32, 7)):
        m.add(ball(Mat(0xf8e8f0), (2.2, 2.2, 1.0), 6, 3), (x, y, z))
        m.add(ball(Mat(0xf8c030), (0.9, 0.9, 0.9), 5, 3), (x, y, z + 0.8))
    return m


def dog():
    """Walk the Dog: 34 tall, facing +z, its legs' places at the origin's height; its legs: dog_leg, its tail: dog_tail"""
    fur = Mat(0xc88850, 0x8c5428, 'hair')
    light = Mat(0xf0dcb8, 0xc8a878, 'hair')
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
    m.both(loft(Mat(0x8c5428, 0x5c3414, 'hair'), [((4.6, 42, 19), 2.8, 1.2), ((8.6, 40, 19), 3.2, 1.2), ((9.8, 34, 20), 2.9, 1.1), ((9.4, 30.4, 20.6), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2)))
    # The collar and its tag
    m.add(torus(Mat(0xd02828, shine=0x602020), 6.4, 1.1, 14, 5), (0, 28.6, 15.8), (48, 0, 0))
    m.add(ball(GOLD, (1.5, 1.5, 0.6), 7, 4), (0, 24.6, 21.6))
    # A patch on its back
    m.add(ball(Mat(0x8c5428, 0x5c3414, 'hair'), (6, 2.4, 7), 10, 5), (3, 28.2, -5), (0, 0, -20))
    return m


def dog_leg():
    """One leg, from its hip at the origin, 14 down to the paw"""
    fur = Mat(0xc88850, 0x8c5428, 'hair')
    m = loft(fur, [((0, 4, 0), 0, 0), ((0, 2.5, 0), 3.4, 4.0), ((0, -3, 0.4), 2.7, 3.0), ((0, -8, -0.4), 1.9, 2.1), ((0, -11.5, 0), 2.0, 2.2)], 7, up=(0, 0, 1), uv=(2, 1))
    m.add(ball(Mat(0xf0dcb8, 0xc8a878, 'hair'), (2.7, 1.8, 3.4), 8, 4), (0, -12.4, 1.0))
    return m


def dog_tail():
    """From its root at the origin, up and to -z"""
    return loft(Mat(0xc88850, 0x8c5428, 'hair'), [((0, 0, 0), 1.7, 1.7), ((0, 4, -4), 2.0, 2.0), ((0, 9, -6), 2.2, 2.2), ((0, 14, -5), 1.7, 1.7), ((0, 17, -3), 0, 0)], 7, uv=(2, 2))


def angry_sun():
    """The sun with a face, 46 across, facing +z: brows down, teeth shown. Its rays: sun_rays"""
    sun = Mat(0xffc028, 0xf08010, 'ramp')
    m = ball(sun, (22, 22, 14), 18, 10, uv=(3, 1))
    m.both(ball(Mat(0xffffff, glow=True), (5.2, 5.6, 2.4), 10, 6), (7.4, 3.6, 11.4), (-6, 24, 0))
    m.both(ball(Mat(0x181008), (1.9, 2.6, 1.4), 7, 5), (6.2, 2.4, 13.8), (0, 20, 0))
    m.both(loft(Mat(0xa03008), [((1.6, 5.0, 14.8), 0, 0), ((5, 7.6, 14.2), 2.2, 1.6), ((11, 11.6, 11.2), 2.4, 1.8), ((14.8, 12.4, 8.6), 0, 0)], 6, up=(0, 0, 1)))
    m.add(loft(Mat(0x701008), [((-10.4, -4.6, 11.4), 0, 0), ((-7, -8.4, 12.2), 3.0, 1.2), ((0, -9.6, 13.0), 3.8, 1.4), ((7, -8.4, 12.2), 3.0, 1.2), ((10.4, -4.6, 11.4), 0, 0)], 7, up=(0, 0, 1)))
    for k in range(6):
        x = -6.6 + k * 2.64
        m.add(box(Mat(0xfff8e8), 2.3, 2.6, 0.9, 0.3), (x, -8.3 - 0.9 * (1 - (x / 7) ** 2), 14.0 - abs(x) * 0.12))
    m.add(ball(Mat(0xff9030), (3.2, 2.6, 2.6), 8, 5), (0, -1.8, 14.4))
    m.both(ball(Mat(0xf86820), (3.6, 2.8, 1.4), 8, 4), (12.6, -2.6, 9.6), (0, 44, 0))
    return m


def sun_rays():
    """Twelve flames around it, in turn long and short; they turn around z"""
    m = Mesh()
    a, b = Mat(0xff8818, 0xf04808, 'ramp'), Mat(0xffb020, 0xf87010, 'ramp')
    for k in range(12):
        t = tau * k / 12
        r = 36 if k % 2 == 0 else 30
        p = lambda d, w: (sin(t + w) * d, cos(t + w) * d, -1)
        m.add(loft(a if k % 2 == 0 else b, [(p(19, 0), 5.0, 3.4), (p(25, 0.05), 4.2, 2.6), (p(r - 4, 0.12), 2.0, 1.4), (p(r, 0.2), 0, 0)], 6, up=(0, 0, 1)))
    return m


def pixels(mat, rows, size, deep):
    """Blocks, from a picture in letters: runs of them joined"""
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
            c = mat if row[i] == '#' else Mat(0x101018)
            m.add(box(c, (k - i) * size, size, deep if row[i] == '#' else deep * 0.7), (((i + k) / 2 - w / 2) * size, (h / 2 - j - 0.5) * size, 0))
            i = k
    return m


def invader_a():
    """Sky Invaders: a crab of blocks, 33 wide, facing +z; the color given: all of it"""
    return pixels(Mat(None), ['  #     #  ', '   #   #   ', '  #######  ', ' ##o###o## ', '###########', '# ####### #', '# #     # #', '   ## ##   '], 3.0, 6)


def invader_b():
    """Another: a squid of blocks, 24 wide"""
    return pixels(Mat(None), ['   ##   ', '  ####  ', ' ###### ', '##o##o##', '########', '  #  #  ', ' # ## # ', '# #  # #'], 3.0, 6)


def die():
    """A die 20 wide, its corners rounded: 1 to +z, 6 to -z, 2 to +x, 5 to -x, 3 up, 4 down"""
    white = Mat(0xf8f4ec, shine=0x383838)
    m = box(white, 20, 20, 20, 2.6)
    pips = {1: [(0, 0)], 2: [(-1, 1), (1, -1)], 3: [(-1, 1), (0, 0), (1, -1)], 4: [(-1, 1), (1, 1), (-1, -1), (1, -1)], 5: [(-1, 1), (1, 1), (0, 0), (-1, -1), (1, -1)], 6: [(-1, 1), (1, 1), (-1, 0), (1, 0), (-1, -1), (1, -1)]}
    for n, turn in ((1, (0, 0, 0)), (6, (0, 180, 0)), (2, (0, 90, 0)), (5, (0, -90, 0)), (3, (-90, 0, 0)), (4, (90, 0, 0))):
        side = Mesh()
        for x, y in pips[n]:
            k = 3.4 if n == 1 else 2.1
            side.add(lathe(Mat(0xe02828) if n == 1 else BLACK, [(k, 0), (k * 0.6, 0.5), (0, 0.6)], 8), (x * 4.8, y * 4.8, 9.95), (90, 0, 0))
        m.add(side, (0, 0, 0), turn)
    return m


def board_space():
    """Board Game: a space 44 across, 3 high, at the origin, a white rim and a star; the color given: its middle"""
    m = lathe(Mat(None), [(17, 3.0), (0, 3.4)], 16)
    m.add(lathe(Mat(0xf8f8f0), [(22, 0), (22, 1.8), (20.5, 3.2), (17, 3.2), (17, 2.8)], 16))
    star = [((9 if k % 2 == 0 else 4) * -sin(pi * k / 5), (9 if k % 2 == 0 else 4) * cos(pi * k / 5)) for k in range(10)]
    m.add(plate(Mat(0xfff8d8), star, 1.4, 0.3), (0, 3.7, 0), (-90, 0, 0))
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
    skin = Mat(0x4888b8, 0xc8dce8, 'ramp', shine=0x304858)
    fin = Mat(0xe07840, 0xa84420, 'ridges', two=True)
    m = Mesh()
    m.add(loft(skin, [((-1, 0, 0), 0, 0), ((0, 0, 0), 1.8, 2.6), ((5, 0, 0), 2.2, 3.4), ((12, 0, 0), 4.0, 7.0), ((20, 0, 0), 5.4, 9.8), ((22, 0, 0), 5.0, 9.4)], 10, up=(0, 1, 0), uv=(1, 1)))
    m.add(plate(fin, [(2, 0), (-4, 9), (-11, 11), (-7, 0), (-11, -11), (-4, -9)], 0.9, 0.3))
    m.add(plate(fin, [(12, 5.5), (20, 8.6), (13, 12), (9, 9)], 0.8, 0.2))
    return m


def fish_front():
    """Its front half, 24 along +x from where it bends at the origin: a round eye, an open mouth"""
    skin = Mat(0x4888b8, 0xc8dce8, 'ramp', shine=0x304858)
    fin = Mat(0xe07840, 0xa84420, 'ridges', two=True)
    m = Mesh()
    m.add(loft(skin, [((-2, 0, 0), 5.0, 9.2), ((0, 0, 0), 5.4, 9.8), ((7, 0, 0), 5.8, 10.2), ((15, 0.4, 0), 5.2, 8.6), ((21, 0.8, 0), 3.8, 5.6), ((23.6, 1.0, 0), 2.8, 3.8)], 11, up=(0, 1, 0), uv=(1, 1)))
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
        return ((0.5 - u) * 120, y * (1 + 0.03 * cos(tau * u)), z + 3 * cos(tau * u) * y / 104)
    return sheet(Mat(None, tex='ridges', two=True, shine=0x506878), f, 5, 13, (3, 3))


def wave_foam():
    """Its foam: along the curl and where it breaks on the ground"""
    foam = Mat(0xf8fcff, 0xb8dcf0, 'cloth')
    m = Mesh()
    for k in range(5):
        x = -48 + k * 24
        r = 8.0 + 2.6 * sin(k * 2.4)
        m.add(ball(foam, (r * 1.8, r, r), 6, 4), (x, 96 + 3 * sin(k * 1.7), 25 + 2 * cos(k * 2.1)))
        r = 7.0 + 2.4 * sin(k * 1.9 + 1)
        m.add(ball(foam, (r * 1.9, r * 0.9, r * 1.2), 6, 4), (x + 5, 3, 16 + 4 * cos(k * 1.3)))
    return m


def water_sheet():
    """Rising Flood: 100 across, flat with small waves, to be laid out much bigger; the color given: the water"""
    def f(u, v):
        return ((u - 0.5) * 100, 0.012 * (sin(u * tau * 5) + cos(v * tau * 4)), (0.5 - v) * 100)
    return sheet(Mat(None, tex='ridges', two=True, shine=0x405868), f, 10, 10, (22, 22))


def spike_wall():
    """Crushing Walls: a slab 80 wide, 110 tall and 16 deep, its face at z 0 toward +z, nine iron spikes 22 long on it"""
    stone = Mat(0x8c8478, 0x585048, 'worn')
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
    lid = Mat(0x7c5448, 0x4c2c28, 'worn')
    m = Mesh()
    m.add(ball(Mat(0xf8f4e8, 0xe0b8a8, shine=0x505050), (14.5, 9.8, 5.0), 14, 7), (0, 0, 0))
    up = [((-17, 0, 0), 0.6, 0.6), ((-12, 6.4, 1.6), 3.2, 3.6), ((0, 9.8, 3.2), 3.8, 4.4), ((12, 6.4, 1.6), 3.2, 3.6), ((17, 0, 0), 0.6, 0.6)]
    m.add(loft(lid, up, 7, up=(0, 0, 1), uv=(1, 3)))
    m.add(loft(lid, [((x, -y * 0.92, z), w * 0.85, h * 0.85) for (x, y, z), w, h in up], 7, up=(0, 0, 1), uv=(1, 3)))
    for k in range(5):
        x = -10 + 5 * k
        y = 9.6 - 0.032 * x * x
        m.add(loft(BLACK, [((x, y + 1.6, 4), 0.8, 0.8), ((x * 1.35, y + 7.5, 7), 0, 0)], 4, up=(0, 0, 1)))
    for side in (1, -1):
        m.add(tube(Mat(0xd84840), [(side * 13.6, 1.2, 1.9), (side * 10.4, 2.4, 3.6), (side * 8.2, 1.2, 4.3)], 0.34, 3))
        m.add(tube(Mat(0xd84840), [(side * 13.2, -1.8, 1.9), (side * 10.0, -2.6, 3.7)], 0.3, 3))
    return m


def eye_iris():
    """Its iris, 9 across, laid on the ball at z 0"""
    m = lathe(Mat(0xd8a020, 0x883808, 'ridges'), [(4.8, 0), (4.6, 0.7), (2.0, 1.1)], 12, uv=(6, 1))
    m.add(lathe(BLACK, [(2.3, 1.0), (1.4, 1.3), (0, 1.35)], 10))
    m.add(ball(Mat(0xffffff, glow=True), (1.0, 1.0, 0.4), 6, 4), (-1.7, 1.3, -1.7), (90, 0, 0))
    r = Mesh()
    r.add(m, (0, 0, 0), (90, 0, 0))
    return r


def crack():
    """Fault Line: 30 of it along z, split open: broken slabs that stand up along both edges; crack_glow lies between"""
    rock = Mat(0x70604c, 0x40342c, 'worn')
    m = Mesh()
    for side in (1, -1):
        for k, (z, w, h, t) in enumerate(((-11, 10, 5.5, 18), (-1, 12, 8, -10), (9, 11, 6.5, 14))):
            if side < 0:
                h, t = h * 0.8 + 1.4, -t * 1.3
            m.add(plate(rock, [(-6.2, -4), (6.2, -5), (5.0, h * 0.6), (1.5, h), (-5.0, h * 0.7)], 5.2, 0.8, uv=0.08), (side * w * 0.95, 0, z), (0, 90 + t, side * 22))
        for z, r in ((-6, 2.6), (4, 2.0), (13, 2.4)):
            m.add(ball(rock, (r, r * 0.7, r * 1.2), 6, 4), (side * 17, 0.8, z), (0, z * 9, 0))
    return m


def crack_glow():
    """The lava in it; the color given: its light"""
    m = plate(Mat(None, glow=True), [(-5, -16), (2, -12), (6, -16), (8, -5), (4.5, 1), (8.5, 8), (3.5, 16), (-4, 16), (-8, 9), (-4, 2), (-8.4, -6)], 0.6, 0.1)
    m2 = plate(Mat(0xfff0a0, glow=True), [(-1.6, -16), (1.2, -12), (2.4, -16), (3.4, -5), (1.4, 1), (3.6, 8), (0.8, 16), (-1.4, 16), (-3.4, 9), (-1.2, 2), (-3.4, -6)], 0.8, 0.1)
    r = Mesh()
    r.add(m, (0, 1.4, 0), (-90, 0, 0))
    r.add(m2, (0, 1.9, 0), (-90, 0, 0))
    return r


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


def light_cone():
    """A beam from a lamp: 100 tall from the ground at the origin (100 across) up to the lamp (6 across), open; the color given: its light"""
    def f(u, v):
        t = tau * u
        r = 50 - 47 * v
        return (cos(t) * r, v * 100, sin(t) * r)
    return sheet(Mat(None, two=True, glow=True), f, 18, 1, (1, 1))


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
    """What makes a suit of a tunic: a white shirt between black lapels, a bow tie, two buttons; 14 wide, 16 tall, its middle at the origin, facing +z"""
    black = Mat(0x18181e, 0x08080c, 'cloth')
    m = Mesh()
    m.add(loft(Mat(0xfcfcfc, 0xc8ccd8), [((0, -7, 0.4), 0.8, 0.9), ((0, -2, 1.3), 2.6, 1.1), ((0, 4, 1.4), 4.0, 1.3), ((0, 7.6, 0.4), 4.2, 1.2)], 8, up=(0, 0, 1)))
    for side in (1, -1):
        m.add(loft(black, [((side * 1.0, -8, 0.8), 1.2, 0.8), ((side * 3.4, -2, 1.8), 2.0, 0.9), ((side * 5.8, 3.4, 1.4), 2.4, 1.0), ((side * 5.0, 7.8, 0.2), 1.4, 0.8)], 6, up=(0, 0, 1), uv=(1, 2)))
        m.add(loft(Mat(0xc81828, 0x780c18), [((0, 6.4, 2.6), 0.7, 0.7), ((side * 2.0, 6.5, 2.7), 1.5, 0.8), ((side * 3.6, 6.5, 2.2), 1.8, 0.8), ((side * 3.8, 6.5, 2.1), 0, 0)], 6, up=(0, 0, 1)))
    m.add(ball(Mat(0xe02838), (1.0, 1.0, 0.9), 7, 4), (0, 6.4, 3.1))
    for y in (2.6, -1.4):
        m.add(ball(BLACK, (0.6, 0.6, 0.4), 6, 3), (0, y, 2.8))
    return m


def neck():
    """Skibidi Pots: ten units of a long neck, from the origin up, ringed; the color given: its skin"""
    return lathe(Mat(None, tex='ramp'), [(3.3, 0), (3.9, 1.6), (3.3, 3.3), (3.9, 5.0), (3.3, 6.7), (3.9, 8.3), (3.3, 10)], 8)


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
    white = Mat(0xffffff, 0xc8ccd8, 'feather')
    m = Mesh()
    m.add(loft(white, [((0, 0.4, -10), 3.4, 0.4), ((0, 0.4, -6), 1.6, 1.1), ((0, 0, -1), 3.0, 3.2), ((0, 0.6, 4), 2.6, 2.9), ((0, 2.6, 6.6), 1.7, 1.8)], 9, uv=(2, 2)))
    m.add(ball(white, (1.9, 1.9, 2.2), 8, 5), (0, 3.6, 7.6))
    m.add(loft(Mat(0xe89048), [((0, 3.4, 9.2), 0.7, 0.6), ((0, 3.0, 11), 0, 0)], 5))
    m.both(ball(BLACK, 0.42, 5, 3), (1.6, 4.1, 8.4))
    return m


def dove_wing():
    """The left one (+x), from its shoulder at the origin"""
    white = Mat(0xffffff, 0xb8c0d0, 'feather', two=True)
    return loft(white, [((0, 0, 0.6), 0.5, 2.6), ((5, 0.8, 1.0), 0.5, 3.6), ((10, 0.8, -0.4), 0.4, 3.4), ((15, 0.2, -3.4), 0.3, 2.0), ((18, -0.2, -5.6), 0, 0)], 6, up=(0, 0, 1), uv=(1, 2))


def goron_ball():
    """Trolley Problem: a Goron rolled up, 60 across, rolling around x: a rocky back all around, spikes of stone, his arms and his face tucked in at the side"""
    skin = Mat(0xd8a058, 0x8c5c28, 'worn')
    rock = Mat(0x7c6858, 0x483c34, 'worn')
    m = Mesh()
    m.add(ball(skin, (24, 28, 28), 16, 10, uv=(5, 3)))
    for k in range(11):
        t = tau * k / 11
        c, s = cos(t), sin(t)
        m.add(ball(rock, (12.5, 6.0, 7.4), 7, 5), (0, c * 27.5, s * 27.5), (t * 180 / pi, 0, 0))
        for x in (-8, 8):
            m.add(loft(rock, [((x, c * 28, s * 28), 4.0, 4.0), ((x * 1.35, c * 37, s * 37), 0, 0)], 5, up=(1, 0, 0)))
    m.both(loft(skin, [((20, -14, 8), 5, 5), ((25, -4, 12), 5.4, 5.4), ((26, 8, 8), 5.0, 5.0), ((24, 14, -2), 5.6, 5.0), ((22, 16, -6), 0, 0)], 8, uv=(2, 2)))
    m.both(ball(Mat(0xffffff), (1.4, 3.0, 3.0), 8, 5), (23.6, -2, -6))
    m.both(ball(BLACK, (1.0, 1.5, 1.5), 6, 4), (24.8, -2, -5.4))
    m.both(tube(Mat(0xf8f8f0), [(23.8, -10, -10), (25.0, -11.5, -5), (24.6, -10, 0)], 1.1, 5))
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
    body = Mat(0xb8a07c, 0x7c6448, 'worn')
    tunic = Mat(0x889060, 0x545c38, 'worn')
    hair = Mat(0xc8b070, 0x8c7440, 'worn')
    dark = Mat(0x201410)
    m = Mesh()
    m.add(lathe(body, [(11, 0), (11, 2), (9, 3.2), (0, 3.4)], 10, uv=(3, 1)))
    m.both(loft(Mat(0x7c5438, 0x4c3020, 'worn'), [((3.2, 3.2, 1), 2.6, 3.8), ((3.2, 5.4, 0.6), 2.4, 3.2), ((3.0, 9, 0), 2.1, 2.2)], 7, up=(0, 0, 1)))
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
    grey = Mat(0x586070, 0x20242c, 'hair', shine=0x405060)
    belly = Mat(0x3c7058, 0x10241c, 'bands', shine=0x60a890)
    eye = Mat(0xc82020, shine=0xe09080)
    leg = Mat(0x181818, shine=0x303030)
    m = Mesh()
    m.add(loft(belly, [((0, 2, 4), 4, 4), ((0, -3, 4.4), 8.6, 7.4), ((0, -11, 4.2), 9.6, 8), ((0, -19, 3.4), 6.6, 5.6), ((0, -23.5, 2.6), 2.4, 2.2), ((0, -24.6, 2.4), 0, 0)], 11, up=(0, 0, 1), uv=(2, 3)))
    m.add(ball(grey, (8.4, 8.8, 7.4), 11, 7), (0, 5, 4.8))
    m.add(ball(grey, (5.4, 4.4, 4.6), 9, 5), (0, 15, 4.4))
    for side in (1, -1):
        m.add(ball(eye, (4.2, 5.0, 4.4), 10, 6), (side * 4.4, 17, 5.4), (0, 0, side * -18))
        m.add(tube(leg, [(side * 1.2, 19, 6), (side * 2.2, 22.5, 7)], 0.5, 4))
        for y, a in ((10, 34), (4, 4), (-1, -36)):
            c, s = cos(math.radians(a)), sin(math.radians(a))
            m.add(tube(leg, [(side * 6, y, 2.6), (side * (6 + 8 * c), y + 8 * s, 6.4), (side * (6 + 15 * c), y + 17 * s, 0.4), (side * (6 + 19 * c), y + 20 * s, 0)], 0.85, 5))
    m.add(lathe(leg, [(0.8, 0), (0.7, 5), (1.9, 6), (0, 6.6)], 6), (0, 17, 1.6), (25, 0, 0))
    return m


def fly_wing():
    """Its right wing (+x), from the shoulder at the origin back along -y, 27 long"""
    w = Mat(0xd8e4f0, 0x8898b0, 'veins', two=True)
    return sheet(w, lambda u, v: (1 + 8 * v + (u * 2 - 1) * 6.6 * sin(pi * clamp(v * 0.86 + 0.1)) ** 0.7, -27 * v, 1.2 * sin(pi * u) + 1.6 * v), 4, 6, uv=(1, 1))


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
    """Windshield: wet mud on the glass, some 40 across, in the plane of x and y: a lump with arms, four drops beside it"""
    mud = Mat(0x7c5430, 0x3c2410, 'worn', shine=0x504030)
    m = Mesh()
    n = 30

    def f(u, v):
        a = tau * u
        r = 14.5 + 3.6 * sin(3 * a + 0.4) + 2.8 * sin(5 * a + 1.3) + 1.7 * cos(8 * a)
        return (cos(a) * r * v, sin(a) * r * v, 5.4 * (1 - v ** 4) + 0.9 * sin(3 * a) * v * (1 - v))
    m.add(sheet(mud, f, n, 5, (3, 1)))
    for x, y, r in ((24, 9, 2.8), (-21, 14, 3.4), (-17, -20, 2.4), (15, -22, 3.6)):
        m.add(ball(mud, (r, r * 1.2, 1.8), 8, 4), (x, y, 0.4))
    return m


def mud_smear():
    """What the blade leaves of it: 60 long along x, thin, streaked"""
    mud = Mat(0x8c6440, 0x4c3018, 'worn', shine=0x302010)
    m = Mesh()
    for y, a, b, w in ((9, -26, 20, 2.2), (4.4, -30, 28, 2.8), (-0.6, -22, 30, 2.2), (-5.4, -30, 16, 2.6), (-9.6, -18, 26, 1.6)):
        m.add(loft(mud, [((a, y, 0.3), 0, 0), ((a + 6, y + 0.4, 0.3), w, 0.8), ((0, y - 0.4, 0.3), w * 0.8, 0.8), ((b - 8, y + 0.3, 0.3), w * 0.7, 0.6), ((b, y, 0.2), 0, 0)], 5, up=(0, 0, 1), uv=(1, 4)))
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
    stone = Mat(0xd8b8a8, 0x907468, 'worn')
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
    m.add(plate(Mat(0xb89888, 0x705848, 'worn'), [(x * 1.32, y * 1.16) for x, y in gate], 2, 0.4), (0, 0, 10.4))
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
    """Fish Tank: its bottom: 344 wide along x, a bed 12 high in front of the picture's lower edge, with round pebbles"""
    m = Mesh()
    bed = Mat(0xc8b088, 0x785c40, 'worn')
    m.add(loft(bed, [((-172, 0, 0), 9, 9), ((-110, 1, 0), 9, 10), ((-40, 0, 0), 9, 8.4), ((40, 1, 0), 9, 10.4), ((110, 0, 0), 9, 8.8), ((172, 0, 0), 9, 10)], 6, uv=(1, 14), closed=(True, True)))
    colors = (0x58a8d8, 0xe8e4d8, 0xe87870, 0x8c98a8, 0xf0c050)
    for k in range(30):
        x = -166 + k * 11.4 + noise(k, 1, 5) * 5
        r = 4 + 3.4 * noise(k, 2, 5)
        m.add(ball(Mat(colors[k * 7 % 5], shine=0x282828), (r * 1.2, r * 0.8, r), 6, 3), (x, 7.4 + 2 * noise(k, 3, 5), 3 + 4 * noise(k, 4, 5)))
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
    m.add(plate(wood, [(-16, -7), (16, -7), (16, 7), (-16, 7)], 2, 0.4), (0, 76, 23))
    m.add(plate(white, [(-14.4, -5.6), (14.4, -5.6), (14.4, 5.6), (-14.4, 5.6)], 1), (0, 76, 24.4))
    m.add(plate(Mat(0x28c840, shine=0x90f0a0), [(0, -5), (3, -2.6), (3, 2.6), (0, 5), (-3, 2.6), (-3, -2.6)], 1.6, 0.8), (0, 76, 25.4))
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
    bone = Mat(None)
    dark = Mat(0x102008)
    m = Mesh()
    m.add(ball(bone, (7.4, 6.6, 7), 12, 8), (0, 2, 0))
    m.add(box(bone, 8, 5, 7, 1.2), (0, -4.6, 1))
    for side in (1, -1):
        m.add(ball(dark, (2.3, 2.5, 1.4), 8, 5), (side * 3.1, 1.6, 6.0))
        m.add(box(dark, 0.5, 3, 0.6), (side * 1.4, -5.4, 4.7))
    m.add(plate(dark, [(-1.1, -1.6), (1.1, -1.6), (0, 0.8)], 0.8), (0, -1.2, 6.8))
    m.add(box(dark, 0.5, 3, 0.6), (0, -5.4, 4.7))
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
          light_cone, coffin, suit_front, neck, cage, dove, dove_wing, goron_ball, rail, switch_lever, ben_statue,
          fly, fly_wing, wiper, mud_splat, mud_smear, seaweed, tank_castle, tank_fish, tank_gravel,
          toll_booth, toll_arm, poison_skull]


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


def bright(mat):
    """A polished thing where it catches the light: its color and the light's"""
    return sum(min(255, (mat.color >> k & 255) + (mat.shine >> k & 255)) << k for k in (16, 8, 0))


def load_texture(at):
    """gsDPLoadTextureBlock_4b: 32x32 I4, repeating"""
    return [(0xfd900000, at), (0xf5900000, 7 << 24 | 5 << 14 | 5 << 4), (0xe6000000, 0), (0xf3000000, 7 << 24 | 255 << 12 | 1024),
            SYNC, (0xf5800000 | 2 << 9, 5 << 14 | 5 << 4), (0xf2000000, 124 << 12 | 124)]


def write_model(f, parts, textures):
    """Its textures, vertices, then list; and where the list starts"""
    order = []
    for mat, _, _ in parts:
        t = 'shine' if mat.shine is not None else mat.tex
        if t and t not in order:
            order.append(t)
    vtx, cmds = [], []
    base = len(order) * TEX * TEX // 2
    look = loaded = None
    two = False
    for mat, verts, tris in parts:
        if mat.two and not two:
            # (K3_ModelR hides the backs, or mirrored the fronts, before the list)
            two = True
            cmds.append(CLEAR(CULL_BOTH))
        cmds.append(SYNC)
        tex = 'shine' if mat.shine is not None else mat.tex
        if tex and tex != loaded:
            cmds += load_texture(order.index(tex) * TEX * TEX // 2)
            loaded = tex
        want = (JEWEL if mat.glow else SHINING) if mat.shine is not None else GLOWING if mat.tex and mat.glow else TEXTURED if mat.tex else GLOW if mat.glow else PLAIN
        if want is not look:
            cmds += want
            look = want
        if mat.color is not None:
            cmds.append((0xfa000000, (mat.color if mat.shine is None else bright(mat)) << 8 | 255))
        env = mat.dark if mat.shine is None else mat.color
        if env is not None:
            cmds.append((0xfb000000, env << 8 | 255))
        for pos, load, local in batches(order_tris(tris)):
            if load:
                cmds.append((0x01 << 24 | len(load) << 12 | (pos + len(load)) << 1, base + len(vtx) * 16))
            for v in load:
                (x, y, z), n, (s, t) = verts[v]
                s, t = ((k + 32768) % 65536 - 32768 for k in (s, t))
                vtx.append(struct.pack('>hhhHhhbbbB', int(x), int(y), int(z), 0, s, t, *n, 255))
            word = lambda t: t[0] * 2 << 16 | t[1] * 2 << 8 | t[2] * 2
            for i in range(0, len(local) - 1, 2):
                cmds.append((0x06 << 24 | word(local[i]), word(local[i + 1])))
            if len(local) % 2:
                cmds.append((0x05 << 24 | word(local[-1]), 0))
    cmds += [SYNC] + PLAIN + [CLEAR(CULL_BOTH), (0xdf000000, 0)]
    data = b''.join(pack(textures[t]) for t in order) + b''.join(vtx)
    listed = len(data)
    data += b''.join(struct.pack('>II', *c) for c in cmds)
    data += bytes(-len(data) % 16)
    print('%-14s %4d triangles %4d vertices (%4d sent) %6d bytes  %s' % (f.__name__, sum(len(p[2]) for p in parts), sum(len(p[1]) for p in parts), len(vtx), len(data), ' '.join(order)))
    return data, listed


def pack(nibbles):
    return bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))


def main():
    only = sys.argv[2:]
    tex = {f.__name__: texels(f) for f in TEXTURES}
    parts = {f.__name__: finish(f()) for f in MODELS if not only or f.__name__ in only}
    done = [(f, *write_model(f, parts[f.__name__], tex)) for f in MODELS if f.__name__ in parts]
    if not only:
        table, blob, at = b'', b'', len(MODELS) * 24
        at += -at % 16
        for f, data, listed in done:
            p = np.array([v[0] for _, vs, _ in parts[f.__name__] for v in vs])
            lo, hi = p.min(0), p.max(0)
            # Its color: the one most of its triangles have
            mat = max(parts[f.__name__], key=lambda q: len(q[2]))[0]
            shiny = parts[f.__name__][0][0].shine is not None
            table += struct.pack('>IHH3h3HI', at + len(blob), len(data), listed, *(int(k) for k in (lo + hi) // 2), *(int(k) for k in hi - lo),
                                 (1 if shiny else 0) if mat.color is None else mat.color << 8 | 255)
            blob += data
        table += bytes(-len(table) % 16)
        open(OUT, 'wb').write(table + blob)
        lines = ['#ifndef CUSTOM_CHAOS_MODELS_H', '#define CUSTOM_CHAOS_MODELS_H', '',
                 '/* Fork: Chaos Mode, the models in chaos_models.bin (K3_Model): made by', ' * scripts/chaos-models.py, do not edit, run it again */', 'enum', '{']
        for f, data, _ in done:
            lines.append('    %-20s /* %s */' % ('K3M_%s,' % f.__name__.upper(), ' '.join(f.__doc__.split()).rstrip('.')))
        lines += ['    K3M_MAX,', '};', '', '#endif', '']
        open(HEADER, 'w').write('\n'.join(lines))
        print('%s: %d bytes' % (os.path.normpath(OUT), len(table + blob)))
    if len(sys.argv) > 1:
        preview(sys.argv[1], parts, tex)


def preview(path, parts, tex):
    from PIL import Image, ImageDraw
    keys = {'bomb': 0x2c3670, 'hen': 0xfff8f0, 'hen_wing': 0xfff8f0, 'hissbulb': 0xb04890, 'thundercloud': 0xa4a8bc, 'rift_orb': 0x50c8f0, 'party_hat': 0x3070e8, 'flame': 0xff7020, 'wish_star': 0xffd030, 'fairy_wing': 0xffb0f0, 'puddle': 0x48c060, 'link_cap': 0x2c9040, 'tank_fish': 0xf87820, 'neck': 0xf0b890, 'light_cone': 0xfff4c8, 'air_bubble': 0xb0e8ff, 'twister': 0xc8b898, 'crack_glow': 0xff7018, 'water_sheet': 0x3080c0, 'wave_body': 0x3888d0, 'board_space': 0x3878f0, 'invader_b': 0x50e0ff, 'invader_a': 0xff50c0}
    size = 260
    turns = (28, 205) if len(parts) > 6 else (28, 118, 208, 298)
    cols = (8 if len(parts) > 6 else 4) // len(turns)
    out = Image.new('RGB', (cols * len(turns) * size, -(-len(parts) // cols) * (size + 14)))
    d = ImageDraw.Draw(out)
    for i, (name, p) in enumerate(parts.items()):
        if name in ('hen_head', 'mustache', 'shades', 'jaw', 'flesh_gag', 'nose_pole', 'beard', 'pacifier', 'bucket'):
            # Out of the head's frame again
            back = lambda v: (v[2], -v[1], v[0])
            p = [(m, [(back(v[0]), back(v[1]), v[2]) for v in vs], t) for m, vs, t in p]
        for k, turn in enumerate(turns):
            im = render(p, tex, keys.get(name, 0xe04040), size, turn, 16)
            out.paste(Image.fromarray(im), ((i % cols * len(turns) + k) * size, i // cols * (size + 14) + 14))
        d.text((i % cols * len(turns) * size + 4, i // cols * (size + 14) + 1), name, fill=(255, 255, 255))
    out.save(path)


main()
