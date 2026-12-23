#!/usr/bin/env python3
"""
Fork: Chaos Mode's 3D kit, its shapes (Custom_Chaos/chaos_3d_shapes.inc).

Writes each shape of chaos_3d.h (K3_CUBE...) twice: a detailed one (rounded
edges, more sides) for what is big on the screen, and a light one for what
is small or far. Their vertices carry normals: the kit lights them with the
scene's own lights, as the game's actors are.

A shape is a display list (gsSPVertex then its triangles, in batches of at
most 32 vertices, what the RSP holds), its vertices given as offsets into
kK3Vtx: K3_Init adds the array's address once.

    python3 scripts/chaos-shapes.py
"""
import math
import os

OUT = os.path.join(os.path.dirname(__file__), '..', 'packages', 'generator', 'src', 'common',
                   'ovl', 'actors', 'Custom_Chaos', 'chaos_3d_shapes.inc')


def norm(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / l for c in v)


class Mesh:
    def __init__(self):
        self.v = []     # ((x, y, z), normal)
        self.t = []

    def vert(self, p, n):
        self.v.append((tuple(int(round(c)) for c in p), norm(n)))
        return len(self.v) - 1

    def tri(self, a, b, c):
        self.t.append((a, b, c))

    def quad(self, a, b, c, d):
        self.tri(a, b, c)
        self.tri(a, c, d)


def ring_pt(r, y, j, seg, off=0.0):
    ph = 2 * math.pi * (j + off) / seg
    return (r * math.sin(ph), y, r * math.cos(ph)), ph


def cap(m, r, y, seg, up):
    mid = m.vert((0, y, 0), (0, up, 0))
    ring = [m.vert(ring_pt(r, y, j, seg)[0], (0, up, 0)) for j in range(seg)]
    for j in range(seg):
        if up < 0:
            m.tri(mid, ring[(j + 1) % seg], ring[j])
        else:
            m.tri(mid, ring[j], ring[(j + 1) % seg])


def cube(bevel):
    """A box 100 units wide; with a bevel, its edges and corners rounded off"""
    m = Mesh()
    h = 50.0
    if not bevel:
        for axis in range(3):
            for sgn in (1, -1):
                o = [a for a in range(3) if a != axis]
                n = [0, 0, 0]
                n[axis] = sgn
                ids = []
                for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    p = [0, 0, 0]
                    p[axis] = sgn * h
                    p[o[0]] = su * h
                    p[o[1]] = sv * h
                    ids.append(m.vert(p, n))
                if sgn > 0:
                    m.quad(*ids)
                else:
                    m.quad(ids[3], ids[2], ids[1], ids[0])
        return m
    c = bevel
    idx = {}
    for axis in range(3):
        for sgn in (1, -1):
            o = [a for a in range(3) if a != axis]
            n = [0, 0, 0]
            n[axis] = sgn
            for su in (-1, 1):
                for sv in (-1, 1):
                    p = [0, 0, 0]
                    p[axis] = sgn * h
                    p[o[0]] = su * (h - c)
                    p[o[1]] = sv * (h - c)
                    k = [0, 0, 0]
                    k[axis] = sgn
                    k[o[0]] = su
                    k[o[1]] = sv
                    idx[(axis, tuple(k))] = m.vert(p, n)
            def key(su, sv):
                k = [0, 0, 0]
                k[axis] = sgn
                k[o[0]] = su
                k[o[1]] = sv
                return idx[(axis, tuple(k))]
            m.quad(key(-1, -1), key(1, -1), key(1, 1), key(-1, 1))
    for a in range(3):
        for b in range(a + 1, 3):
            t = 3 - a - b
            for sa in (-1, 1):
                for sb in (-1, 1):
                    ks = []
                    for st in (-1, 1):
                        k = [0, 0, 0]
                        k[a] = sa
                        k[b] = sb
                        k[t] = st
                        ks.append(tuple(k))
                    m.quad(idx[(a, ks[0])], idx[(a, ks[1])], idx[(b, ks[1])], idx[(b, ks[0])])
    for k in [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]:
        m.tri(idx[(0, k)], idx[(1, k)], idx[(2, k)])
    return m


def ball(seg, bands):
    m = Mesh()
    top = m.vert((0, 50, 0), (0, 1, 0))
    rings = []
    for i in range(1, bands):
        th = math.pi * i / bands
        ring = []
        for j in range(seg):
            ph = 2 * math.pi * j / seg
            n = (math.sin(th) * math.sin(ph), math.cos(th), math.sin(th) * math.cos(ph))
            ring.append(m.vert(tuple(50 * c for c in n), n))
        rings.append(ring)
    bot = m.vert((0, -50, 0), (0, -1, 0))
    for j in range(seg):
        m.tri(top, rings[0][j], rings[0][(j + 1) % seg])
    for r in range(len(rings) - 1):
        for j in range(seg):
            m.quad(rings[r][j], rings[r + 1][j], rings[r + 1][(j + 1) % seg], rings[r][(j + 1) % seg])
    for j in range(seg):
        m.tri(bot, rings[-1][(j + 1) % seg], rings[-1][j])
    return m


def lathe(profile, seg, caps=(True, False)):
    """Turned around y: profile is (radius, y) from the bottom up"""
    m = Mesh()
    rings = []
    for i, (r, y) in enumerate(profile):
        a = profile[max(0, i - 1)]
        b = profile[min(len(profile) - 1, i + 1)]
        dr, dy = b[0] - a[0], b[1] - a[1]
        ring = []
        for j in range(seg):
            p, ph = ring_pt(r, y, j, seg)
            ring.append(m.vert(p, (dy * math.sin(ph), -dr, dy * math.cos(ph))))
        rings.append(ring)
    for r in range(len(rings) - 1):
        for j in range(seg):
            m.quad(rings[r][j], rings[r][(j + 1) % seg], rings[r + 1][(j + 1) % seg], rings[r + 1][j])
    if caps[0] and profile[0][0] > 0:
        cap(m, profile[0][0], profile[0][1], seg, -1)
    if caps[1] and profile[-1][0] > 0:
        cap(m, profile[-1][0], profile[-1][1], seg, 1)
    return m


def cyl(seg, bevel):
    if bevel:
        return lathe([(50 - bevel, -50), (50, -50 + bevel), (50, 50 - bevel), (50 - bevel, 50)], seg, (True, True))
    # Straight sides: their normals straight out
    m = Mesh()
    lo, hi = [], []
    for j in range(seg):
        p, ph = ring_pt(50, -50, j, seg)
        n = (math.sin(ph), 0, math.cos(ph))
        lo.append(m.vert(p, n))
        hi.append(m.vert((p[0], 50, p[2]), n))
    for j in range(seg):
        m.quad(lo[j], lo[(j + 1) % seg], hi[(j + 1) % seg], hi[j])
    cap(m, 50, -50, seg, -1)
    cap(m, 50, 50, seg, 1)
    return m


def cone(seg):
    m = Mesh()
    slope = norm((100, 50))
    base, tips = [], []
    for j in range(seg):
        p, ph = ring_pt(50, -50, j, seg)
        base.append(m.vert(p, (slope[0] * math.sin(ph), slope[1], slope[0] * math.cos(ph))))
        ph2 = 2 * math.pi * (j + 0.5) / seg
        tips.append(m.vert((0, 50, 0), (slope[0] * math.sin(ph2), slope[1], slope[0] * math.cos(ph2))))
    for j in range(seg):
        m.tri(tips[j], base[j], base[(j + 1) % seg])
    cap(m, 50, -50, seg, -1)
    return m


def star():
    """Five points, flat, facing +z, puffed out front and back"""
    m = Mesh()
    pts = []
    for k in range(10):
        ang = math.pi / 2 + 2 * math.pi * k / 10
        r = 50 if k % 2 == 0 else 21
        pts.append((r * math.cos(ang), r * math.sin(ang)))
    for side in (1, -1):
        mid = m.vert((0, 0, 14 * side), (0, 0, side))
        ring = [m.vert((x, y, 0), (x / 50, y / 50, 1.1 * side)) for (x, y) in pts]
        for k in range(10):
            a, b = ring[k], ring[(k + 1) % 10]
            if side > 0:
                m.tri(mid, a, b)
            else:
                m.tri(mid, b, a)
    return m


POT = [(30, -50), (44, -32), (50, -8), (42, 18), (24, 34), (22, 42), (29, 50)]
POT_LO = [(30, -50), (50, -10), (36, 24), (22, 40), (29, 50)]


def batches(mesh):
    """Into loads of the RSP's 32 vertex slots: each load fills slots from
    where the last one ended (back to 0 at the end), keeping what the next
    triangles still use, so that a ring shared by two bands is sent once"""
    out = []
    cache = [None] * 32
    pos = 0
    tris = list(mesh.t)
    i = 0
    while i < len(tris):
        if pos + 3 > 32:
            pos = 0
        batch = []
        load = []
        while i < len(tris):
            t = tris[i]
            want = [v for v in dict.fromkeys(t) if v not in load and v not in cache]
            if pos + len(load) + len(want) > 32:
                break
            # Loading must not overwrite what this batch's triangles use
            span = set(cache[pos:pos + len(load) + len(want)])
            used = set(v for bt in batch + [t] for v in bt if v not in load and v not in want)
            if span & used:
                break
            load += want
            batch.append(t)
            i += 1
        if not batch:
            if pos == 0:
                raise Exception('no room')
            pos = 0
            continue
        for k, v in enumerate(load):
            cache[pos + k] = v
        slots = {}
        for k, v in enumerate(cache):
            if v is not None:
                slots[v] = k
        # A vertex in two slots: the newest one
        for k, v in enumerate(load):
            slots[v] = pos + k
        out.append((pos, load, [tuple(slots[v] for v in t) for t in batch]))
        pos += len(load)
    return out


def s8(f):
    return int(round(max(-1.0, min(1.0, f)) * 127)) & 0xff


SHAPES = ['CUBE', 'BALL', 'STAR', 'CONE', 'CYL', 'POT']


def main():
    levels = [
        ('light', {'CUBE': cube(0), 'BALL': ball(8, 5), 'STAR': star(), 'CONE': cone(8),
                   'CYL': cyl(8, 0), 'POT': lathe(POT_LO, 8)}),
        ('detailed', {'CUBE': cube(9), 'BALL': ball(12, 6), 'STAR': None, 'CONE': cone(12),
                      'CYL': cyl(12, 6), 'POT': lathe(POT, 12)}),
    ]
    vtx, gfx = [], []
    starts = []
    tris_of = []
    report = []
    for lname, shapes in levels:
        row, trow = [], []
        for name in SHAPES:
            mesh = shapes[name]
            if mesh is None:
                # The same as the light one: drawn from there
                row.append(starts[0][SHAPES.index(name)])
                trow.append(tris_of[0][SHAPES.index(name)])
                continue
            row.append(len(gfx))
            trow.append(len(mesh.t))
            gfx.append('    /* %s, %s: %d triangles */' % (name.lower(), lname, len(mesh.t)))
            nv = 0
            for pos, vs, local in batches(mesh):
                if vs:
                    gfx.append('    gsSPVertex(%d * sizeof(Vtx), %d, %d),' % (len(vtx), len(vs), pos))
                for v in vs:
                    (x, y, z), n = mesh.v[v]
                    vtx.append('    { { { %d, %d, %d }, 0, { 0, 0 }, { %d, %d, %d, 255 } } },' % (x, y, z, s8(n[0]), s8(n[1]), s8(n[2])))
                nv += len(vs)
                for i in range(0, len(local) - 1, 2):
                    gfx.append('    gsSP2Triangles(%d, %d, %d, 0, %d, %d, %d, 0),' % (local[i] + local[i + 1]))
                if len(local) % 2:
                    gfx.append('    gsSP1Triangle(%d, %d, %d, 0),' % local[-1])
            gfx.append('    gsSPEndDisplayList(),')
            report.append('%s %s: %d vertices (%d sent), %d triangles' % (name, lname, len(mesh.v), nv, len(mesh.t)))
        starts.append(row)
        tris_of.append(trow)
    lines = [
        '/*',
        ' * Fork: Chaos Mode, the 3D kit\'s shapes (chaos_3d.h), made by',
        ' * scripts/chaos-shapes.py: do not edit, run it again.',
        ' *',
        ' * Each shape twice (K3_LIGHT, then K3_DETAILED): a display list in',
        ' * kK3Gfx, from kK3Start. Its vertices carry normals; their addresses',
        ' * are offsets into kK3Vtx until K3_Init adds the array\'s own.',
        ' */',
        '',
        '#define K3_LIGHT    0',
        '#define K3_DETAILED 1',
        '',
        'static const Vtx kK3Vtx[%d] = {' % len(vtx),
    ] + vtx + [
        '};',
        '',
        'static Gfx kK3Gfx[%d] = {' % sum(1 for g in gfx if not g.strip().startswith('/*')),
    ] + gfx + [
        '};',
        '',
        'static const u16 kK3Start[2][K3_SHAPES] = {',
    ] + ['    { %s },' % ', '.join(str(s) for s in row) for row in starts] + [
        '};',
        '',
        '/* Triangles in each, for the frame\'s budget */',
        'static const u8 kK3Tris[2][K3_SHAPES] = {',
    ] + ['    { %s },' % ', '.join(str(s) for s in row) for row in tris_of] + [
        '};',
        '',
    ]
    # kK3Start counts Gfx commands: the comment lines are not commands
    fixed = []
    count = 0
    remap = {}
    for g in gfx:
        if g.strip().startswith('/*'):
            remap[len(fixed)] = count
        else:
            count += 1
        fixed.append(g)
    starts_cmd = []
    for row in starts:
        starts_cmd.append([remap[s] for s in row])
    i = lines.index('static const u16 kK3Start[2][K3_SHAPES] = {')
    lines[i + 1] = '    { %s },' % ', '.join(str(s) for s in starts_cmd[0])
    lines[i + 2] = '    { %s },' % ', '.join(str(s) for s in starts_cmd[1])
    open(OUT, 'w').write('\n'.join(lines))
    print('\n'.join(report))
    print('vertices %d (%d bytes), commands %d (%d bytes)' % (len(vtx), len(vtx) * 16, count, count * 8))


main()
