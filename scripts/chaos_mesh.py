"""
Fork: Chaos Mode, the tools scripts/chaos-models.py sculpts with: shapes that
bend, taper and twist (turned, drawn along a line, cut from an outline...),
their materials and little textures, and how a model is written as a display
list. With a renderer of its own, so that a model can be looked at without
building a ROM.

A model is in world units, facing +z, up +y. In the game its vertices are
SCALE times that, and K3_Model (chaos_3d.inc) draws them SCALE times smaller.
"""
import math
import os

# (One each: chaos-models.py has a process on every processor)
os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')
import numpy as np

SCALE = 16
TEX = 32


def clamp(v, lo=0.0, hi=1.0):
    return min(hi, max(lo, v))


def norm(v):
    v = np.asarray(v, float)
    l = np.linalg.norm(v)
    return v / l if l > 1e-9 else v


def mix(a, b, t):
    return a + (b - a) * t


def smooth(t):
    t = clamp(t)
    return t * t * (3 - 2 * t)


def noise(x, y, seed=0):
    """From 0 to 1, the same every time"""
    h = (int(x) * 374761393 + int(y) * 668265263 + seed * 974711) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return ((h >> 8) & 0xffff) / 65535.0


def soft_noise(u, v, n, seed=0):
    """Smooth, over an n by n grid that repeats"""
    x, y = u * n, v * n
    x0, y0 = math.floor(x), math.floor(y)
    fx, fy = smooth(x - x0), smooth(y - y0)
    g = lambda i, j: noise((x0 + i) % n, (y0 + j) % n, seed)
    return mix(mix(g(0, 0), g(1, 0), fx), mix(g(0, 1), g(1, 1), fx), fy)


# ---------------------------------------------------------------------------
# Materials: a color (hex, 0xRRGGBB), or two with a texture between them
# ---------------------------------------------------------------------------

class Mat:
    """
    color: the color, or None: the one K3_Model is given.
    tex:   a texture's name: from `dark` (where it is 0) to the color.
    shine: polished: the light of its surroundings slides over it as it
           turns, this strong a color.
    env:   ...which surroundings, a texture's name: 'shine' (a window and the
           sky: paint, plastic, glass, skin that is wet) or 'metal' (a bright
           horizon over dark ground).
    glow:  not shaded at all.
    two:   seen from both sides (a leaf, cloth, a flap).
    A plain color that is none of these gets a faint sheen (sheen, below).
    """
    def __init__(self, color, dark=None, tex=None, shine=None, glow=False, two=False, env='shine'):
        self.color, self.dark, self.tex, self.shine, self.glow, self.two, self.env = color, dark, tex, shine, glow, two, env

    def key(self):
        return (self.color, self.dark, self.tex, self.shine, self.glow, self.two, self.shine is not None and self.env)

    def picture(self):
        """The texture it is drawn with, or None"""
        return self.tex if self.shine is None else self.env


def sheen(mat):
    """A plain color, unless it is nearly black (a hole, the inside of a mouth): the surroundings show on it too, just"""
    if mat.color is None or mat.tex or mat.glow or mat.shine is not None:
        return mat
    c = [mat.color >> k & 255 for k in (16, 8, 0)]
    if max(c) < 0x30:
        return mat
    return Mat(mat.color, mat.dark, None, sum(int(14 + (255 - v) * 0.2) << k for v, k in zip(c, (16, 8, 0))), False, mat.two)


class Mesh:
    """Triangles, each with its material; three corners of (point, (s, t))"""

    def __init__(self):
        self.tris = []      # (mat, smoothing group, [(p, uv)] * 3)
        self.group = 0

    def tri(self, mat, a, b, c):
        self.tris.append((mat, self.group, [a, b, c]))

    def quad(self, mat, a, b, c, d):
        """Cut along its shorter diagonal"""
        if np.linalg.norm(np.subtract(a[0], c[0])) <= np.linalg.norm(np.subtract(b[0], d[0])) + 1e-6:
            self.tri(mat, a, b, c)
            self.tri(mat, a, c, d)
        else:
            self.tri(mat, a, b, d)
            self.tri(mat, b, c, d)

    def next(self):
        """What follows doesn't share its shading with what came before"""
        self.group += 1
        return self

    def add(self, other, at=(0, 0, 0), rot=(0, 0, 0), scale=1.0, mirror=False):
        """Another mesh in this one: sized, turned (degrees, around x then y then z), moved; mirrored left to right"""
        r = rotation(rot)
        s = np.array(scale if hasattr(scale, '__len__') else (scale,) * 3, float)
        flip = np.prod(np.sign(s)) < 0
        base = self.group + 1
        for mat, g, c in other.tris:
            pts = []
            for p, uv in c:
                q = r @ (np.asarray(p, float) * s) + np.asarray(at, float)
                if mirror:
                    q = q * (-1, 1, 1)
                pts.append((tuple(q), uv))
            if flip != mirror:
                pts = [pts[0], pts[2], pts[1]]
            self.tris.append((mat, base + g, pts))
        self.group = base + other.group + 1
        return self

    def both(self, other, at=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
        """On the right, and mirrored on the left"""
        return self.add(other, at, rot, scale).add(other, at, rot, scale, mirror=True)

    def bend(self, f):
        """Every point moved by f(x, y, z)"""
        self.tris = [(m, g, [(tuple(f(*p)), uv) for p, uv in c]) for m, g, c in self.tris]
        return self

    def flip(self):
        """Inside out"""
        self.tris = [(m, g, c[::-1]) for m, g, c in self.tris]
        return self


def rotation(deg):
    a, b, c = (math.radians(d) for d in deg)
    rx = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    ry = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
    rz = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return rz @ ry @ rx


# ---------------------------------------------------------------------------
# Shapes
# ---------------------------------------------------------------------------

def lathe(mat, profile, seg, shape=None, uv=(2, 1), closed=(False, False)):
    """
    Turned around y. profile: (radius, y) from the bottom up, or (radius, y,
    material) where the band above it has its own; a point named twice is a
    hard edge. shape(angle, i): how far out, times the radius. uv: how many
    times the texture goes around, and up.
    """
    m = Mesh()
    mats = [p[2] if len(p) > 2 else mat for p in profile]
    length = [0.0]
    for a, b in zip(profile, profile[1:]):
        length.append(length[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    total = length[-1] or 1

    def pt(i, j):
        r, y = profile[i][:2]
        a = 2 * math.pi * j / seg
        k = r * (shape(a, i) if shape else 1)
        return (k * math.sin(a), y, k * math.cos(a)), (uv[0] * j / seg, uv[1] * (1 - length[i] / total))

    for end, i, up in ((0, 0, -1), (1, len(profile) - 1, 1)):
        if closed[end]:
            mid = ((0, profile[i][1], 0), (0.5, 0.5))
            for j in range(seg):
                a, b = pt(i, j), pt(i, j + 1)
                m.tri(mats[i], mid, *((b, a) if up < 0 else (a, b)))
            m.next()
    for i in range(len(profile) - 1):
        if profile[i][:2] == profile[i + 1][:2]:
            m.next()
            continue
        for j in range(seg):
            a, b, c, d = pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)
            if profile[i][0] < 1e-6:
                m.tri(mats[i], a, c, d)
            elif profile[i + 1][0] < 1e-6:
                m.tri(mats[i], a, b, d)
            else:
                m.quad(mats[i], a, b, c, d)
    return m


def loft(mat, line, seg, up=(0, 1, 0), uv=(1, 1), shape=None, closed=(False, False), mats=None, inside=False):
    """
    Drawn along a line: (point, half width, half height) at each step, the
    height toward `up`. Width 0 at an end: a point. shape(angle, i): the cut's
    own form (angle 0 up). mats: the material of each step's band. inside:
    seen from within (a hood, a sleeve).
    """
    m = Mesh()
    pts = [np.asarray(p[0], float) for p in line]
    rings = []
    n = len(line)
    length = [0.0]
    for a, b in zip(pts, pts[1:]):
        length.append(length[-1] + np.linalg.norm(b - a))
    total = length[-1] or 1
    u = np.asarray(up, float)
    for i in range(n):
        way = pts[min(n - 1, i + 1)] - pts[max(0, i - 1)]
        if np.linalg.norm(way) < 1e-9:
            way = pts[-1] - pts[0]      # (Steps at one place: a hard edge)
        ahead = norm(way)
        if i and np.dot(ahead, was) < -0.7:
            ahead = -ahead              # (A rim turned in: back along the same line, not turned around)
        was = ahead
        side = np.cross(u, ahead)
        if np.linalg.norm(side) < 1e-3:
            side = np.cross(u + (0.01, 0.02, 0.03), ahead)
        side = norm(side)
        top = np.cross(ahead, side)
        u = top         # Carried along: no sudden turn
        _, w, h = line[i]
        ring = []
        for j in range(seg + 1):
            a = 2 * math.pi * j / seg
            k = shape(a, i) if shape else 1
            p = pts[i] + side * (math.sin(a) * w * k) + top * (math.cos(a) * h * k)
            ring.append((tuple(p), (uv[0] * j / seg, uv[1] * length[i] / total)))
        rings.append(ring)
    for i in range(n - 1):
        mt = mats[i] if mats else mat
        for j in range(seg):
            a, b, c, d = rings[i][j + 1], rings[i][j], rings[i + 1][j], rings[i + 1][j + 1]
            if inside:
                a, b, c, d = b, a, d, c
            if line[i][1] < 1e-6:
                m.tri(mt, a, c, d)
            elif line[i + 1][1] < 1e-6:
                m.tri(mt, a, b, d)
            else:
                m.quad(mt, a, b, c, d)
    m.next()
    for end, i in ((0, 0), (1, n - 1)):
        if closed[end] and line[i][1] > 1e-6:
            mid = (tuple(pts[i]), (0.5, 0.5))
            mt = (mats[0] if end == 0 else mats[-1]) if mats else mat
            for j in range(seg):
                a, b = rings[i][j + 1], rings[i][j]
                m.tri(mt, mid, *((b, a) if end == 0 else (a, b)))
            m.next()
    return m


def ball(mat, r, seg=10, bands=6, uv=(2, 1), shape=None):
    """r: one radius, or three"""
    rx, ry, rz = r if hasattr(r, '__len__') else (r,) * 3
    prof = [(math.sin(math.pi * i / bands), -math.cos(math.pi * i / bands)) for i in range(bands + 1)]
    prof[0], prof[-1] = (0, -1), (0, 1)
    m = lathe(mat, prof, seg, shape, uv)
    return m.bend(lambda x, y, z: (x * rx, y * ry, z * rz))


def tube(mat, pts, r, seg=6, up=(0, 1, 0), uv=(1, 1), closed=(False, False)):
    """A wire: r its radius, or one for each point"""
    rs = r if hasattr(r, '__len__') else [r] * len(pts)
    return loft(mat, [(p, k, k) for p, k in zip(pts, rs)], seg, up, uv, closed=closed)


def torus(mat, big, r, seg=12, sides=6, uv=(4, 1), squash=1.0):
    """A ring in the x-z plane"""
    m = Mesh()

    def pt(i, j):
        a, b = 2 * math.pi * i / seg, 2 * math.pi * j / sides
        k = big + r * math.cos(b)
        return (k * math.sin(a), r * math.sin(b), k * math.cos(a) * squash), (uv[0] * i / seg, uv[1] * j / sides)

    for i in range(seg):
        for j in range(sides):
            m.quad(mat, pt(i, j), pt(i + 1, j), pt(i + 1, j + 1), pt(i, j + 1))
    return m


def ears(poly):
    """A flat outline (counterclockwise) cut into triangles"""
    idx = list(range(len(poly)))
    out = []
    cross = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    while len(idx) > 3:
        best = None
        for k in range(len(idx)):
            i, j, l = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = poly[i], poly[j], poly[l]
            if cross(a, b, c) <= 1e-9:
                continue
            if any(cross(a, b, poly[q]) >= 0 and cross(b, c, poly[q]) >= 0 and cross(c, a, poly[q]) >= 0
                   for q in idx if q not in (i, j, l)):
                continue
            size = max(math.dist(a, b), math.dist(b, c), math.dist(a, c))
            if best is None or size < best[0]:
                best = (size, k, (i, j, l))
        if best is None:
            break
        out.append(best[2])
        idx.pop(best[1])
    out.append(tuple(idx))
    return out


def plate(mat, outline, thick, bevel=0.0, edge=None, uv=0.1):
    """
    Cut from an outline (x, y, either way around), facing +z, its middle at z 0; bevel: its edges slanted off, inward as far as back.
    uv: how many times the texture repeats in a unit.
    """
    m = Mesh()
    pts = [np.array(p, float) for p in outline]
    n = len(pts)
    if sum(a[0] * b[1] - a[1] * b[0] for a, b in zip(pts, pts[1:] + pts[:1])) < 0:
        pts.reverse()
    inner = []
    for i in range(n):
        a, b, c = pts[i - 1], pts[i], pts[(i + 1) % n]
        d1, d2 = norm(b - a), norm(c - b)
        n1, n2 = np.array((-d1[1], d1[0])), np.array((-d2[1], d2[0]))
        k = norm(n1 + n2)
        inner.append(b + k * bevel / max(0.4, float(np.dot(k, n1))))
    h = thick / 2
    t = lambda p: (uv * p[0], -uv * p[1])
    sharp = lambda i: np.dot(norm(pts[i] - pts[i - 1]), norm(pts[(i + 1) % n] - pts[i])) < 0.75
    for side in (1, -1):
        for i, j, k in ears([tuple(p) for p in pts]):
            c = [((inner[q][0], inner[q][1], side * h), t(inner[q])) for q in (i, j, k)]
            m.tri(mat, *(c if side > 0 else c[::-1]))
        m.next()
        if bevel:
            for i in range(n):
                if sharp(i):
                    m.next()
                j = (i + 1) % n
                o = [((pts[q][0], pts[q][1], side * (h - bevel)), t(pts[q])) for q in (i, j)]
                q = [((inner[q][0], inner[q][1], side * h), t(inner[q])) for q in (i, j)]
                if side > 0:
                    m.quad(edge or mat, o[0], o[1], q[1], q[0])
                else:
                    m.quad(edge or mat, o[1], o[0], q[0], q[1])
            m.next()
    if h - bevel > 1e-6:
        for i in range(n):
            if sharp(i):
                m.next()
            j = (i + 1) % n
            z = h - bevel
            a, b = pts[i], pts[j]
            m.quad(edge or mat, ((a[0], a[1], -z), t(a)), ((b[0], b[1], -z), t(b)), ((b[0], b[1], z), t(b)), ((a[0], a[1], z), t(a)))
    return m.next()


def box(mat, w, h, d, bevel=0.0, uv=0.1):
    x, y = w / 2, h / 2
    return plate(mat, [(-x, -y), (x, -y), (x, y), (-x, y)], d, bevel, uv=uv)


def sheet(mat, f, nu, nv, uv=(1, 1)):
    """A surface: f(u, v) from 0 to 1 gives its points; seen from the side where u goes right and v goes down"""
    m = Mesh()
    pt = lambda i, j: (tuple(f(i / nu, j / nv)), (uv[0] * i / nu, uv[1] * j / nv))
    for j in range(nv):
        for i in range(nu):
            m.quad(mat, pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j), pt(i, j))
    return m


def blob(mat, balls, seg=16, bands=10, uv=(3, 1), mid=(0, 0, 0)):
    """
    Balls grown together, (x, y, z, radius) each: a ball around `mid` pushed
    out to their common skin (what can be seen from there: no holes)
    """
    m = Mesh()
    c = np.array([b[:3] for b in balls], float)
    r = np.array([b[3] for b in balls], float)
    mid = np.array(mid, float)

    def field(p):
        d = np.sum((c - p) ** 2, axis=1)
        return np.sum(np.exp(-7 * (d / (r * r) - 1)))

    def out(i, j):
        th, ph = math.pi * i / bands, 2 * math.pi * j / seg
        way = np.array((math.sin(th) * math.sin(ph), -math.cos(th), math.sin(th) * math.cos(ph)))
        lo, hi = 0.0, float(np.max(np.linalg.norm(c - mid, axis=1) + r) * 1.4)
        # From outside in: the first skin met
        for k in range(40):
            t = hi * (1 - k / 40)
            if field(mid + way * t) >= 1:
                lo, hi = t, min(hi, t + hi / 40)
                break
        for _ in range(12):
            t = (lo + hi) / 2
            if field(mid + way * t) >= 1:
                lo = t
            else:
                hi = t
        return tuple(mid + way * lo)

    pts = {}
    for i in range(bands + 1):
        for j in range(seg):
            pts[i, j] = out(i, 0 if i in (0, bands) else j)
    ys = [p[1] for p in pts.values()]
    y0, y1 = min(ys), max(ys)
    pt = lambda i, j: (pts[i, j % seg], (uv[0] * j / seg, uv[1] * (1 - (pts[i, j % seg][1] - y0) / (y1 - y0))))
    for i in range(bands):
        for j in range(seg):
            a, b, d, e = pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)
            if i == 0:
                m.tri(mat, a, d, e)
            elif i == bands - 1:
                m.tri(mat, a, b, e)
            else:
                m.quad(mat, a, b, d, e)
    return m


# ---------------------------------------------------------------------------
# Finished: normals, then vertices
# ---------------------------------------------------------------------------

def finish(mesh, crease=100, sheens=True):
    """[(mat, [(p, normal, uv)], [(a, b, c)])]: normals smooth within a smoothing group, up to `crease` degrees"""
    tris = []
    dressed = {}
    for mat, g, c in mesh.tris:
        mat = dressed.setdefault(id(mat), sheen(mat) if sheens else mat)
        p = [np.array([round(x * SCALE) for x in q[0]], float) for q in c]
        n = np.cross(p[1] - p[0], p[2] - p[0])
        if np.linalg.norm(n) < 1e-6:
            continue
        tris.append((mat, g, p, [q[1] for q in c], n))
    near = {}
    for i, (_, g, p, _, _) in enumerate(tris):
        for q in p:
            near.setdefault((g, tuple(q)), []).append(i)
    lim = math.cos(math.radians(crease))
    mats, groups = [], {}
    for i, (mat, g, p, uv, n) in enumerate(tris):
        k = mat.key()
        if k not in groups:
            groups[k] = (mat, [], [], {})
            mats.append(k)
        _, verts, faces, seen = groups[k]
        me = norm(n)
        face = []
        for q, t in zip(p, uv):
            acc = np.zeros(3)
            for o in near[(g, tuple(q))]:
                if np.dot(norm(tris[o][4]), me) >= lim:
                    # By the corner's angle: a fan's thin triangles don't pull it
                    r = [x for x in tris[o][2]]
                    w = next(z for z in range(3) if tuple(r[z]) == tuple(q))
                    a, b = norm(r[(w + 1) % 3] - r[w]), norm(r[(w + 2) % 3] - r[w])
                    acc += norm(tris[o][4]) * math.acos(clamp(float(np.dot(a, b)), -1, 1))
            nn = norm(acc)
            # Only what is seen, and no finer than that: normals (what shines
            # by itself has none) in 63 steps, texture places in 1/8 texels
            tex = mat.tex is not None and mat.shine is None
            lit = not mat.glow or mat.shine is not None
            key = (tuple(q), tuple(int(round(z * 63)) * 2 for z in nn) if lit else (0, 0, 126), tuple(int(round(z * TEX * 8)) * 4 for z in t) if tex else (0, 0))
            if key not in seen:
                seen[key] = len(verts)
                verts.append(key)
            face.append(seen[key])
        if len(set(face)) == 3:
            faces.append(tuple(face))
    # What is given its color first: K3_Model sets it before the list
    # (and of the rest, what is seen from both sides last: nothing after it hides its back)
    order = sorted(mats, key=lambda k: (groups[k][0].color is not None, groups[k][0].two, groups[k][0].picture() or '', groups[k][0].shine is not None))
    return [groups[k][:3] for k in order]


def ways(n):
    """Directions, evenly all around, the same every time"""
    y = 1 - (np.arange(n) + 0.5) * 2 / n
    a = np.arange(n) * 2.399963
    r = np.sqrt(1 - y * y)
    return np.stack((r * np.cos(a), y, r * np.sin(a)), 1).astype(np.float32)


class Shade:
    """
    How much light gets to a place on a model: less where parts meet, under a
    chin, in a fold, inside a pot. Looked at from there along `ways`, those
    straight out counting most; reach: how far away something still casts a
    shade, in sizes of the model.
    """

    def __init__(self, parts, reach=0.42):
        # (What shines hides nothing)
        tri = np.array([[vs[i][0] for i in t] for mat, vs, ts in parts if not mat.glow for t in ts], np.float32).reshape(-1, 3, 3)
        self.a, self.e1, self.e2 = tri[:, 0], tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]
        self.n = np.cross(self.e1, self.e2)
        p = np.array([v[0] for _, vs, _ in parts for v in vs], np.float32)
        self.size = float(np.linalg.norm(p.max(0) - p.min(0)))
        self.far = self.size * reach

    def at(self, p, n, toward, count):
        """p: points, n: which way they face, toward: the middle of the triangles around each. From 0 to 1"""
        p, n = np.asarray(p, np.float32), np.asarray(n, np.float32)
        start = p + (np.asarray(toward, np.float32) - p) * 0.08 + n * self.far * 0.012
        light, weight = np.zeros(len(p)), np.zeros(len(p))
        for d in ways(count):
            face = n @ d
            on = np.nonzero(face > 0)[0]
            if not len(on):
                continue
            # Where the way out crosses each triangle: as every point goes the
            # same way, each of these is one product of matrices
            h, g = np.cross(d, self.e2), np.cross(self.e1, d)
            det = np.einsum('ij,ij->i', h, self.e1)
            inv = np.where(np.abs(det) < 1e-9, 0, 1 / np.where(det == 0, 1, det)).astype(np.float32)
            along = lambda k: (start[on] @ k.T - np.einsum('ij,ij->i', self.a, k)) * inv
            u, v, w = along(h), along(g), along(self.n)
            w[(u < 0) | (v < 0) | (u + v > 1) | (w <= 1e-3) | (inv == 0)] = self.far
            light[on] += face[on] * np.minimum(w.min(1, initial=self.far) / self.far, 1)
            weight[on] += face[on]
        return light / np.maximum(weight, 1e-6)


def lit(mat):
    return not mat.glow


def rounded(parts, most=900, grow=1.9):
    """
    Rounder, where it shows: the edges that cut the most off a curved surface
    get a corner more in their middle, on the curve that the shading already
    shows, and so do those a shade falls across. Up to `grow` times the
    triangles, or `most` of them.
    """
    total = sum(len(ts) for _, _, ts in parts)
    room = int(min(total * grow, max(most, total))) - total
    if room < 4:
        return parts
    edges = {}
    for k, (mat, vs, ts) in enumerate(parts):
        for t in ts:
            for i in range(3):
                a, b = vs[t[i]], vs[t[(i + 1) % 3]]
                if a[0] != b[0]:
                    edges.setdefault(frozenset((a[0], b[0])), []).append((k, a, b, vs[t[(i + 2) % 3]]))
    shade = Shade(parts)
    ask = []
    middle, score = {}, {}
    for e, sides in edges.items():
        best, way, most_out = 0.0, np.zeros(3), 1e9
        for k, a, b, c in sides:
            pa, pb = np.array(a[0], float), np.array(b[0], float)
            m = (pa + pb) / 2
            long = np.linalg.norm(pa - pb)
            # (Along something long and thin the ends of the curve say nothing about its middle)
            high = np.linalg.norm(np.cross(pb - pa, np.array(c[0], float) - pa)) / long
            most_out = min(most_out, long * 0.16, high * 0.3 * min(1, 4 * high / long))
            if parts[k][0].glow and parts[k][0].shine is None:
                continue
            na, nb = norm(a[1]), norm(b[1])
            d = -(np.dot(m - pa, na) * na + np.dot(m - pb, nb) * nb) / 2 * 0.8
            l = np.linalg.norm(d)
            if l > best:
                best, way = l, d
            if lit(parts[k][0]):
                ask.append((e, m, norm(na + nb), (pa + pb + np.array(c[0], float)) / 3, a, b))
        if best > most_out:
            way = way * (most_out / best)
        middle[e] = tuple(int(z) for z in np.round((pa + pb) / 2 + way))
        score[e] = min(best, most_out) / shade.size
        if middle[e] in e:
            score[e] = -1
    if ask:
        # A shade across an edge: its middle is darker, or lighter, than its ends say
        both = [shade.at([q[4 + z][0] for q in ask], [norm(q[4 + z][1]) for q in ask], [q[3] for q in ask], 32) for z in (0, 1)]
        half = shade.at([q[1] for q in ask], [q[2] for q in ask], [q[3] for q in ask], 32)
        for q, x, y, z in zip(ask, *both, half):
            long = math.dist(q[4][0], q[5][0]) / shade.size
            if score[q[0]] >= 0 and long > 0.06:
                score[q[0]] += max(0.0, abs((x + y) / 2 - z) - 0.12) * min(long, 0.3) * 0.12
    split = set()
    for e in sorted(score, key=lambda e: (-score[e], sorted(e))):
        if score[e] < 0.0042 or room < len(edges[e]):
            break
        split.add(e)
        room -= len(edges[e])
    out = []
    for mat, vs, ts in parts:
        verts, faces, seen = list(vs), [], {v: i for i, v in enumerate(vs)}

        def cut(i, j):
            a, b = verts[i], verts[j]
            e = frozenset((a[0], b[0]))
            if e not in split:
                return None
            n = norm(norm(a[1]) + norm(b[1]))
            v = (middle[e], tuple(int(round(z * 63)) * 2 for z in n), tuple(int(round((x + y) / 8)) * 4 for x, y in zip(a[2], b[2])))
            if v not in seen:
                seen[v] = len(verts)
                verts.append(v)
            return seen[v]

        for t in ts:
            m = [cut(t[i], t[(i + 1) % 3]) for i in range(3)]
            n = 3 - m.count(None)
            if n == 0:
                faces.append(t)
            elif n == 1:
                i = next(i for i in range(3) if m[i] is not None)
                a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
                faces += [(a, m[i], c), (m[i], b, c)]
            elif n == 2:
                i = next(i for i in range(3) if m[i] is None)
                a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
                p, q = m[(i + 1) % 3], m[(i + 2) % 3]
                faces.append((q, p, c))
                if math.dist(verts[a][0], verts[p][0]) < math.dist(verts[b][0], verts[q][0]):
                    faces += [(a, b, p), (a, p, q)]
                else:
                    faces += [(a, b, q), (b, p, q)]
            else:
                faces += [(t[0], m[0], m[2]), (m[0], t[1], m[1]), (m[2], m[1], t[2]), (m[0], m[1], m[2])]
        out.append((mat, verts, [f for f in faces if len({verts[i][0] for i in f}) == 3]))
    return out


def edges(parts):
    """How much light the shape itself gives each place: all of it on what sticks out (an edge, a knuckle), less where it is flat, least in a crease"""
    at = {}
    for mat, vs, ts in parts:
        for t in ts:
            for i in range(3):
                p, q = np.array(vs[t[i]][0], float), [np.array(vs[t[(i + k) % 3]][0], float) for k in (1, 2)]
                n, count, out = at.setdefault(vs[t[i]][0], [np.zeros(3), 0, np.zeros(3)])
                n += norm(np.cross(q[0] - p, q[1] - p))
                out += norm(q[0] - p) + norm(q[1] - p)
                at[vs[t[i]][0]][1] += 2
    return {p: clamp(0.88 - 0.42 * float(np.dot(norm(n), out / count)), 0.72, 1.0) for p, (n, count, out) in at.items()}


def shaded(parts, least=0.25):
    """
    Darker where less light gets to it (Shade): its normals are made shorter
    there. The RSP multiplies a light by the normal as it is, so this costs
    nothing in the game: the scene's lights come out weaker, and what is all
    around (its ambient light) stays. least: how much always gets there.
    """
    shade = Shade(parts)
    worn = edges(parts)
    out = []
    for mat, vs, ts in parts:
        # (What is polished finds what it reflects with its normals too: a
        # shorter one, nearer to the middle, where there is the least of it)
        if lit(mat):
            p = np.array([v[0] for v in vs], float)
            mid, count = np.zeros_like(p), np.zeros((len(p), 1))
            for t in ts:
                for i in t:
                    mid[i] += (p[t[0]] + p[t[1]] + p[t[2]]) / 3
                    count[i] += 1
            light = shade.at(p, [norm(v[1]) for v in vs], mid / np.maximum(count, 1), 128)
            light = least + (1 - least) * np.clip(light * 1.05, 0, 1) ** 1.7
            light = light * np.array([worn.get(v[0], 0.9) for v in vs])
            vs = [(v[0], tuple(int(round(z * k / 2)) * 2 for z in v[1]), v[2]) for v, k in zip(vs, light)]
        out.append((mat, vs, ts))
    return out


def order_tris(tris):
    """Neighbors after each other, so that loads share their vertices"""
    left = set(range(len(tris)))
    of = {}
    for i, t in enumerate(tris):
        for v in t:
            of.setdefault(v, []).append(i)
    out = []
    recent = []
    while left:
        best = None
        cand = {i for v in recent[-24:] for i in of[v] if i in left} or {min(left)}
        for i in cand:
            s = sum(recent[::-1].index(v) if v in recent else 40 for v in tris[i])
            if best is None or (s, i) < best:
                best = (s, i)
        i = best[1]
        left.discard(i)
        out.append(tris[i])
        for v in tris[i]:
            if v in recent:
                recent.remove(v)
            recent.append(v)
        recent = recent[-30:]
    return out


def batches(tris):
    """Into loads of the RSP's 32 vertices: (first slot, vertices, triangles in slots)"""
    out = []
    i = 0
    prev = {}
    while i < len(tris):
        # What the last load left and this one still uses stays where it is
        want, batch = [], []
        k = i
        while k < len(tris):
            new = [v for v in dict.fromkeys(tris[k]) if v not in want]
            if len(want) + len(new) > 32:
                break
            want += new
            batch.append(tris[k])
            k += 1
        keep = {v: prev[v] for v in want if v in prev}
        free = [s for s in range(32) if s not in keep.values()]
        load = [v for v in want if v not in keep]
        # One gap long enough for the new ones, or all of them again
        run = next((s for s in range(33 - len(load)) if all(s + z in free for z in range(len(load)))), None) if load else 0
        if run is None:
            keep, load, run = {}, want, 0
        slots = dict(keep)
        for z, v in enumerate(load):
            slots[v] = run + z
        out.append((run, load, [tuple(slots[v] for v in t) for t in batch]))
        prev = slots
        i = k
    return out


# ---------------------------------------------------------------------------
# A look at it, without the game
# ---------------------------------------------------------------------------

def rgb(c):
    return np.array([(c >> 16) & 255, (c >> 8) & 255, c & 255], float) / 255


def filtered(tex, s, t):
    """A texture between its texels; s and t in texels of a 32x32 one"""
    n = tex.shape[0]
    s, t = s * n / TEX - 0.5, t * n / TEX - 0.5
    a, b = np.floor(s).astype(int), np.floor(t).astype(int)
    x, y = s - a, t - b
    at = lambda i, j: tex[(b + j) % n, (a + i) % n]
    return (at(0, 0) * (1 - x) + at(1, 0) * x) * (1 - y) + (at(0, 1) * (1 - x) + at(1, 1) * x) * y


def render(parts, textures, key=0xd04040, size=260, turn=30, tilt=18, back=(66, 74, 84)):
    """The model turned `turn` degrees, as the game would shade it: a light, the one behind it (K3_BindLights), what is all around"""
    n2 = size * 2
    img = np.empty((n2, n2, 3))
    img[:] = np.array(back) / 255.0
    img *= np.linspace(1.12, 0.78, n2)[:, None, None]
    depth = np.full((n2, n2), -1e9)
    r = rotation((tilt, 0, 0)) @ rotation((0, turn, 0))
    allp = np.array([v[0] for _, vs, _ in parts for v in vs], float)
    lo, hi = (allp @ r.T).min(0), (allp @ r.T).max(0)
    k = n2 * 0.88 / max(hi[0] - lo[0], hi[1] - lo[1])
    mid = (lo + hi) / 2
    light, rim = norm((-0.4, 0.75, 0.7)), norm((0.25, 0.75, -0.62))
    for mat, vs, tris in parts:
        p = (np.array([v[0] for v in vs], float) @ r.T - mid) * k
        x, y, z = p[:, 0] + size, size - p[:, 1], p[:, 2]
        n = np.array([v[1] for v in vs], float) @ r.T / 126
        lit = 0.42 + 0.66 * np.clip(n @ light, 0, 1) + 0.4 * np.clip(n @ rim, 0, 1)
        uv = np.array([v[2] for v in vs], float) / 32
        col = rgb(key if mat.color is None else mat.color)
        dark = rgb(mat.dark) if mat.dark is not None else col * 0.6
        tex = np.array(textures[mat.picture() or 'shine'], float) / 15
        tex = tex.reshape((int(len(tex) ** 0.5),) * 2)
        for a, b, c in tris:
            area = (x[b] - x[a]) * (y[c] - y[a]) - (x[c] - x[a]) * (y[b] - y[a])
            if abs(area) < 1e-6 or (area > 0 and not mat.two):
                continue
            x0, x1 = max(0, int(min(x[a], x[b], x[c]))), min(n2 - 1, int(max(x[a], x[b], x[c])) + 1)
            y0, y1 = max(0, int(min(y[a], y[b], y[c]))), min(n2 - 1, int(max(y[a], y[b], y[c])) + 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            w1 = ((gx - x[a]) * (y[c] - y[a]) - (x[c] - x[a]) * (gy - y[a])) / area
            w2 = ((x[b] - x[a]) * (gy - y[a]) - (gx - x[a]) * (y[b] - y[a])) / area
            w0 = 1 - w1 - w2
            at = lambda q: w0 * q[a] + w1 * q[b] + w2 * q[c]
            zz = at(z)
            d = depth[y0:y1 + 1, x0:x1 + 1]
            ok = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4) & (zz > d)
            if not ok.any():
                continue
            shade = np.ones_like(zz) if mat.glow else np.minimum(at(lit), 1)
            if mat.shine is not None:
                # As in the game: toward the brighter color, then the light
                s = filtered(tex, (at(n[:, 0]) + 1) / 2 * (TEX - 1) + 0.5, (1 - at(n[:, 1])) / 2 * (TEX - 1) + 0.5)
                out = (col + (np.minimum(1, col + rgb(mat.shine)) - col) * s[..., None]) * shade[..., None]
            elif mat.tex:
                out = (dark + (col - dark) * filtered(tex, at(uv[:, 0]), at(uv[:, 1]))[..., None]) * shade[..., None]
            else:
                out = col * shade[..., None]
            d[ok] = zz[ok]
            img[y0:y1 + 1, x0:x1 + 1][ok] = np.clip(out, 0, 1)[ok]
    img = (img[::2, ::2] + img[1::2, ::2] + img[::2, 1::2] + img[1::2, 1::2]) / 4
    return (np.clip(img, 0, 1) * 255).astype(np.uint8)
