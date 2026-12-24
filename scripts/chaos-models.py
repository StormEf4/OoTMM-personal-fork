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


TEXTURES = [shine, feather, hair, wood, card, stamp, stripe, bands, ramp, worn, ridges, veins, cloth]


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


MODELS = [bomb, hen, hen_wing, hen_head, carton, pogo, coil, rubber_foot, balloon, party_hat, mustache, shades, bulwark, mine,
          emitter, banana, conch, howitzer, hissbulb, hiss_root, skiff, bee, bee_wing, wraith, wraith_arm, thundercloud,
          iron_ball, chain_link, shackle, puppet_cross, rift_orb, clay_pot, grapnel, flame, jaw, boulder,
          wish_star, fairy_wing, antenna, disc]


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
    keys = {'bomb': 0x2c3670, 'hen': 0xfff8f0, 'hen_wing': 0xfff8f0, 'hissbulb': 0xb04890, 'thundercloud': 0xa4a8bc, 'rift_orb': 0x50c8f0, 'party_hat': 0x3070e8, 'flame': 0xff7020, 'wish_star': 0xffd030, 'fairy_wing': 0xffb0f0}
    size = 260
    turns = (28, 205) if len(parts) > 6 else (28, 118, 208, 298)
    cols = (8 if len(parts) > 6 else 4) // len(turns)
    out = Image.new('RGB', (cols * len(turns) * size, -(-len(parts) // cols) * (size + 14)))
    d = ImageDraw.Draw(out)
    for i, (name, p) in enumerate(parts.items()):
        if name in ('hen_head', 'mustache', 'shades', 'jaw'):
            # Out of the head's frame again
            back = lambda v: (v[2], -v[1], v[0])
            p = [(m, [(back(v[0]), back(v[1]), v[2]) for v in vs], t) for m, vs, t in p]
        for k, turn in enumerate(turns):
            im = render(p, tex, keys.get(name, 0xe04040), size, turn, 16)
            out.paste(Image.fromarray(im), ((i % cols * len(turns) + k) * size, i // cols * (size + 14) + 14))
        d.text((i % cols * len(turns) * size + 4, i // cols * (size + 14) + 1), name, fill=(255, 255, 255))
    out.save(path)


main()
