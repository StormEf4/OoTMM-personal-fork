"""
Fork: Chaos Mode, how a model is written in chaos_models.bin (chaos-models.py)
and read by the game (Custom_Chaos_Reader/model.c): in
half the room that its vertices take in a zip.

A model is its parts, each some commands (which texture, which color) and
its triangles. A triangle mostly shares an edge with one written shortly
before, so what's left to say is which edge, and what the third corner is: one
seen before, or a new vertex, and then about where the other triangle's last
corner would be, on the opposite side. Normals come last, when the game has all of
the triangles, as how far they are from what those say.

All of it is yes or no questions (bits), each with a number for what kind of
question it is (its context). An arithmetic coder writes the ones whose answer
is likely in much less than a bit: how likely, it learns as it goes, starting
from how it was in all of the models (the first CONTEXTS bytes of what `write`
gives).

Notes: docs/custom/code-space.md.
"""
import math

import numpy as np

# Kinds of questions: how many contexts each has. The same in model.c
KINDS = [
    ('OP', 16 * 16), ('TEXTURE', 32), ('COLOR', 3 * 16), ('SHIFT', 4), ('COUNT', 16), ('COUNT_TOP', 64), ('EDGE', 17 * 18),
    ('CORNER', 4 * 64), ('FAR', 16), ('FAR_TOP', 64), ('SEAM', 4), ('PLACE', 2 * 16), ('PLACE_TOP', 64), ('PLACE_SIGN', 1),
    ('NEW', 1), ('WHICH', 8), ('AT', 3 * 11 * 16), ('AT_TOP', 3 * 64), ('AT_SIGN', 3), ('UV', 2 * 2 * 11 * 3 * 16), ('UV_TOP', 2 * 64),
    ('UV_SIGN', 2), ('LONG', 4 * 16), ('LONG_TOP', 64), ('LONG_SIGN', 1), ('NORMAL', 3 * 4 * 16), ('NORMAL_TOP', 3 * 64), ('NORMAL_SIGN', 3),
]
AT = {}
CONTEXTS = 0
for _name, _size in KINDS:
    AT[_name] = CONTEXTS
    CONTEXTS += _size
CONTEXTS = CONTEXTS + 15 & ~15      # (Read in one go)

EDGES = 15          # How many edges back a triangle can be next to
EDGES_MOST = 64     # When there are this many, the older half is forgotten
CORNERS = 62        # How many corners back is said by how many; further, by their number
STEPS = 512         # Places are in this many steps at least, of its longest side
UV_STEP = 8         # Places on a texture: a quarter of a texel
NORMAL_STEP = 4     # Normals: 31 steps
OP_TEXTURE, OP_BIG, OP_END, OP_PRIM, OP_ENV, OP_PART = 8, 9, 10, 11, 12, 13


def step(v, size):
    return math.floor(v / size + 0.5)


class Questions:
    """The answers of a model, in order: context (-1: as likely as not) and bit"""

    def __init__(self):
        self.all = []

    def bit(self, context, b):
        self.all.append(context << 1 | (1 if b else 0))

    def even(self, bits, v):
        for i in range(bits - 1, -1, -1):
            self.all.append(-2 | (v >> i & 1))

    def tree(self, context, bits, v):
        """A small number, bit by bit from the top, each in the context of those before it"""
        node = 1
        for i in range(bits - 1, -1, -1):
            b = v >> i & 1
            self.all.append(context + node << 1 | b)
            node = node * 2 + b

    def number(self, kind, sub, top, v):
        """Any number up to 15 bits: how long it is (longer than 0, than 1...), its next two bits, the rest"""
        k = v.bit_length()
        assert k < 16, v
        for i in range(k + 1):
            self.bit(AT[kind] + sub * 16 + i, i < k)
        node = 1
        for j, i in enumerate(range(k - 2, -1, -1)):
            b = v >> i & 1
            if j < 2:
                self.all.append(AT[kind + '_TOP'] + (top * 16 + k) * 4 + node << 1 | b)
                node = node * 2 + b
            else:
                self.all.append(-2 | b)

    def signed(self, kind, sub, top, v):
        self.number(kind, sub, top, abs(v))
        if v:
            self.bit(AT[kind + '_SIGN'] + top, v < 0)


def angle(x):
    """acos, about, as the game does it"""
    y = x * x
    return 1.5707963 - x * (1 + y * (0.1666667 + y * 0.4041296))


def order(tris):
    """Triangles in an order that is short to write and that needs few loads of 32 vertices (batches in chaos_mesh.py)"""
    of = {}
    for i, t in enumerate(tris):
        for v in t:
            of.setdefault(v, []).append(i)
    live = {v: len(l) for v, l in of.items()}
    done = [False] * len(tris)
    loaded, want, edges, out = set(), [], [], []
    first = 0

    def put(i):
        t = tris[i]
        for v in t:
            if v not in loaded:
                loaded.add(v)
                want.append(v)
            live[v] -= 1
        done[i] = True
        out.append(t)
        shared = None
        for e in range(len(edges) - 1, max(-1, len(edges) - 1 - EDGES), -1):
            if edges[e] in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
                shared = edges.pop(e)
                break
        for r in range(3):
            back = (t[(r + 1) % 3], t[r])
            if back[::-1] != shared:
                edges.append(back)
        del edges[:-40]

    def pick(candidates, have, room):
        recent = {}
        for k, e in enumerate(edges[:-1 - EDGES:-1]):
            recent.setdefault(e, k)
        best, least = None, 1e18
        for i in candidates:
            a, b, c = tris[i]
            new = (a not in have) + (b not in have) + (c not in have)
            if new > room:
                continue
            s = new * 5 + min(recent.get((a, b), EDGES), recent.get((b, c), EDGES), recent.get((c, a), EDGES)) + (live[a] + live[b] + live[c]) * 0.3 + i * 1e-6
            if not new and room >= 0:
                s -= 5
            if s < least:
                best, least = i, s
        return best

    while len(out) < len(tris):
        candidates = {i for v in want for i in of[v] if not done[i]}
        best = pick(candidates, loaded, 32 - len(want))
        if best is None:
            while first < len(tris) and done[first]:
                first += 1
            if not candidates and len(want) <= 29:
                put(first)
                continue
            # The next load: from where most of it is still there
            old = set(want)
            loaded.clear()
            want.clear()
            best = pick(sorted(candidates), old, 3)
            if best is None:
                best = first
        put(best)
    return out


def prepare(parts):
    """
    Parts of (commands, vertices as (place, normal, uv), triangles), as they
    will be read: in steps, every vertex once, no triangle that has two
    corners in one place, and in order. Commands: (number, what comes with it...)
    """
    low = [min(v[0][k] for _, vs, _ in parts for v in vs) for k in range(3)]
    high = [max(v[0][k] for _, vs, _ in parts for v in vs) for k in range(3)]
    most = int(max(h - l for l, h in zip(low, high)))
    shift = 0
    while most >> shift + 1 >= STEPS and shift < 3:
        shift += 1
    out = []
    for ops, vs, ts in parts:
        number, verts, tris = {}, [], []
        place = []
        for p, n, uv in vs:
            v = (*(step(int(c), 1 << shift) for c in p), *(step((int(c) + 32768) % 65536 - 32768, UV_STEP) for c in uv), *(max(-31, min(31, step(int(c), NORMAL_STEP))) for c in n))
            place.append(v)
        for t in ts:
            if len({place[i][:3] for i in t}) < 3:
                continue
            for i in t:
                if place[i] not in number:
                    number[place[i]] = len(verts)
                    verts.append(place[i])
            tris.append(tuple(number[place[i]] for i in t))
        out.append((ops, verts, order(tris)))
    return shift, out


def questions(shift, parts, end):
    """All that is asked about a model (prepare), and each part's triangles as the game will have them. end: the commands after its last part"""
    q = Questions()
    verts = []          # (place, uv, normal), its normal's number: that of the first with the same one, there
    normal = []
    first = {}          # The first vertex at a place
    there = {}          # Those with a normal of their own there
    read = []
    place = 0
    seams = 0
    op = 0
    q.tree(AT['SHIFT'], 2, shift)

    def commands(ops):
        nonlocal op
        for o in ops:
            q.tree(AT['OP'] + op * 16, 4, o[0])
            op = o[0]
            if op in (OP_TEXTURE, OP_BIG):
                q.tree(AT['TEXTURE'], 5, o[1])
            elif op in (OP_PRIM, OP_ENV):
                for k in range(3):
                    q.tree(AT['COLOR'] + k * 16, 4, o[1 + k] >> 4)
                    q.even(4, o[1 + k] & 15)

    for ops, vs, ts in parts:
        commands([*ops, (OP_PART,)])
        q.number('COUNT', 0, 0, len(ts))
        number = {}
        read.append([])
        edges = []
        corners = []
        before = EDGES + 1
        last = verts[-1] if verts else (0,) * 8

        def new(v, across):
            nonlocal place, seams, last
            me = len(verts)
            number[v] = me
            at = first.get(vs[v][:3])
            seam = at is not None
            v = vs[v]
            q.bit(AT['SEAM'] + seams, seam)
            seams = (seams * 2 + seam) & 3
            size = [10, 10]
            guess = last
            if across:
                a, b, c = (verts[i] for i in across)
                guess = [a[k] + b[k] - c[k] for k in range(5)]
                size = [min(9, max(max(abs(a[k] - b[k]), abs(a[k] - c[k])) for k in r).bit_length()) for r in (range(3), range(3, 5))]
            if seam:
                q.signed('PLACE', 1 if across else 0, 0, at - place - 1)
                place = at
            else:
                for k in range(3):
                    q.signed('AT', k * 11 + size[0], k, v[k] - guess[k])
            near = 0
            for k in range(2):
                d = v[3 + k] - guess[3 + k]
                q.signed('UV', (k * 2 + seam) * 33 + size[1] * 3 + near, k, d)
                near = 2 if d else 1
            own = me
            if seam:
                same = next((i for i, o in enumerate(there[at][:8]) if verts[o][5:] == v[5:]), None)
                q.bit(AT['NEW'], same is None)
                if same is None:
                    there[at].append(me)
                else:
                    if len(there[at]) > 1:
                        q.tree(AT['WHICH'], 3, same)
                    own = there[at][same]
            else:
                first[v[:3]] = me
                there[me] = [me]
            verts.append(v)
            normal.append(own)
            last = v

        def corner(v, across, kind):
            context = AT['CORNER'] + kind * 64
            q.bit(context, v in number)
            if v not in number:
                new(v, across)
            elif v in corners:
                q.tree(context, 6, 1 + corners.index(v))
            else:
                q.tree(context, 6, 0)
                q.number('FAR', 0, 0, len(verts) - 1 - number[v])
            if v in corners:
                corners.remove(v)
            corners.insert(0, v)
            del corners[CORNERS:]

        for t in ts:
            shared = None
            for k, (a, b, c) in enumerate(edges[:-1 - EDGES:-1]):
                r = next((r for r in range(3) if t[r] == a and t[(r + 1) % 3] == b), None)
                if r is not None:
                    shared = k
                    break
            # Mostly one of the last two
            context = AT['EDGE'] + before * 18
            before = EDGES if shared is None else shared
            q.bit(context + 16, before > 0)
            if before > 0:
                q.bit(context + 17, before > 1)
            if before > 1:
                q.tree(context, 4, before)
            if shared is not None:
                del edges[len(edges) - 1 - shared]
                d = t[(r + 2) % 3]
                corner(d, (number[a], number[b], number[c]), 3)
                edges += [(d, b, a), (a, d, b)]
                t = (a, b, d)
            else:
                r = next((r for r in range(3) if t[r] in number), 0)
                a, b, c = t = t[r:] + t[:r]
                corner(a, None, 0)
                corner(b, None, 1)
                corner(c, (number[a], number[b], number[a]), 2)
                edges += [(b, a, c), (c, b, a), (a, c, b)]
            if len(edges) >= EDGES_MOST:
                del edges[:EDGES_MOST // 2]
            read[-1].append(tuple(number[v] for v in t))
    commands(end)

    # The normals: what the triangles around say, each by its angle there (the third is what the others leave)
    total = [[0.0, 0.0, 0.0] for _ in verts]
    for f in (f for faces in read for f in faces):
        p = [verts[i][:3] for i in f]
        a = [y - x for x, y in zip(p[0], p[1])]
        b = [y - x for x, y in zip(p[0], p[2])]
        up = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
        area = math.sqrt(sum(c * c for c in up))
        if not area:
            continue
        aa, bb, cc = (sum(c * c for c in side) for side in (a, b, [y - x for x, y in zip(a, b)]))
        wide = [angle((aa + bb - cc) * 0.5 / math.sqrt(aa * bb)), angle((aa + cc - bb) * 0.5 / math.sqrt(aa * cc))]
        for v, w in zip(f, (*wide, 3.1415927 - wide[0] - wide[1])):
            s = total[normal[v]]
            for i in range(3):
                s[i] += up[i] * w / area
    long = 31
    change = 0
    for i, v in enumerate(verts):
        if normal[i] != i:
            continue
        n = v[5:]
        s = total[i]
        size = math.sqrt(sum(c * c for c in s))
        now = math.floor(math.sqrt(sum(c * c for c in n)) + 0.5)
        q.signed('LONG', min(3, change.bit_length()), 0, now - long)
        change = abs(now - long)
        long = now
        off = 0
        for k in range(3):
            d = n[k] - (math.floor(s[k] / size * long + 0.5) if size else 0)
            q.signed('NORMAL', k * 4 + min(off, 3), k, d)
            off = max(off, abs(d).bit_length())
    return np.array(q.all, np.int32), read


def likely(every):
    """How likely a 0 is at the start, for each context, from all the models' questions: of 256. (Never so sure that an answer
    leaves less than 1/256 of the range: the game reads one more byte then, not two)"""
    count = np.zeros((CONTEXTS, 2))
    for q in every:
        q = q[q >= 0]
        count += np.bincount(q, minlength=2 * CONTEXTS).reshape(-1, 2)
    return bytes(min(254, max(1, int((zeros + 0.4) / (zeros + ones + 0.8) * 256))) for zeros, ones in count.tolist())


# How likely a 0 is, of 65536, goes an eighth of the way to one of these with every answer
SURE = 1024
FOLLOW = 3


def write(q, start):
    """The answers as bytes: a range coder, as LZMA's"""
    state = [s << 8 | 128 for s in start]
    out = bytearray()
    low, size, held, count = 0, 0xffffffff, 0, 1

    def shift():
        nonlocal low, held, count
        if low < 0xff000000 or low >= 1 << 32:
            carry = low >> 32
            out.append(held + carry & 255)
            out.extend([255 + carry & 255] * (count - 1))
            held = low >> 24 & 255
            count = 0
        count += 1
        low = (low & 0xffffff) << 8

    for a in q.tolist():
        b = a & 1
        if a < 0:
            size >>= 1
            if b:
                low += size
        else:
            p = state[a >> 1]
            zero = (size >> 16) * p
            if b:
                low += zero
                size -= zero
            else:
                size = zero
            state[a >> 1] = p + ((SURE if b else 65536 - SURE) - p >> FOLLOW)
        while size < 1 << 24:
            size = size << 8 & 0xffffffff
            shift()
    # Its end: as few bytes as say where in what is left, whatever follows them
    k = 32
    while True:
        k -= 1
        up = -(-low >> k) << k
        if up + (1 << k) <= low + size:
            break
    low = up
    for _ in range(5):
        shift()
    # (The first byte is always 0)
    return bytes(out[1:len(out) - k // 8])
