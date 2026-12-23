"""
Draws the icons of the Versus pages in the pause menu (Rupee Sabotage Shop, Host Pranks).

    python3 docs/custom/tools/versus-icons.py [preview.png]

Writes packages/generator/src/common/ovl/actors/Custom_Pranks/page_icons.inc: 16x16, 16 colors
each with its own colors (RGBA16, the first one see-through), in the order of PAGE_ICON_* (page.h).
"""
import math, os, sys
from PIL import Image, ImageDraw

S = 16
SS = 16
OUT = os.path.join(os.path.dirname(__file__), '../../../packages/generator/src/common/ovl/actors/Custom_Pranks/page_icons.inc')
INK = (18, 12, 28)


class Icon:
    def __init__(self):
        self.img = Image.new('RGBA', (S * SS, S * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.img)

    def poly(self, pts, col):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=col + (255,))

    def oval(self, cx, cy, rx, ry, col):
        self.d.ellipse([(cx - rx) * SS, (cy - ry) * SS, (cx + rx) * SS, (cy + ry) * SS], fill=col + (255,))

    def line(self, pts, col, w):
        self.d.line([(x * SS, y * SS) for x, y in pts], fill=col + (255,), width=int(w * SS), joint='curve')
        for x, y in pts:
            self.oval(x, y, w / 2, w / 2, col)

    def arc(self, cx, cy, r, a0, a1, col, w):
        self.d.arc([(cx - r) * SS, (cy - r) * SS, (cx + r) * SS, (cy + r) * SS], a0, a1, fill=col + (255,), width=int(w * SS))

    def inked(self, w=1.0):
        """An outline around everything drawn so far"""
        a = self.img.getchannel('A')
        rim = Image.new('RGBA', self.img.size, (0, 0, 0, 0))
        ink = Image.new('RGBA', self.img.size, INK + (255,))
        for i in range(20):
            t = i * math.pi / 10
            rim.paste(ink, (int(math.cos(t) * w * SS), int(math.sin(t) * w * SS)), a)
        rim.alpha_composite(self.img)
        self.img = rim
        self.d = ImageDraw.Draw(self.img)


def star(cx, cy, r, inner, n, turn=0.0):
    return [(cx + math.sin(turn + i * math.pi / n) * (r if i % 2 == 0 else inner), cy - math.cos(turn + i * math.pi / n) * (r if i % 2 == 0 else inner)) for i in range(n * 2)]


def heart(cx, cy, r):
    pts = []
    for i in range(60):
        t = i / 60 * 2 * math.pi
        pts.append((cx + r * math.sin(t) ** 3, cy - r * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) / 16))
    return pts


def gem(i, cx, cy, w, h, dark, mid, light, white):
    i.poly([(cx, cy - h), (cx + w, cy - h * 0.5), (cx + w, cy + h * 0.5), (cx, cy + h), (cx - w, cy + h * 0.5), (cx - w, cy - h * 0.5)], mid)
    i.poly([(cx + w, cy - h * 0.5), (cx + w, cy + h * 0.5), (cx, cy + h), (cx + w * 0.4, cy + h * 0.35), (cx + w * 0.4, cy - h * 0.35)], dark)
    i.poly([(cx, cy - h), (cx - w, cy - h * 0.5), (cx - w * 0.4, cy - h * 0.35), (cx + w * 0.4, cy - h * 0.35)], white)
    i.poly([(cx - w * 0.4, cy - h * 0.35), (cx + w * 0.4, cy - h * 0.35), (cx + w * 0.4, cy + h * 0.35), (cx - w * 0.4, cy + h * 0.35)], light)


def ice():
    i = Icon()
    for k in range(3):
        a = k * math.pi / 3
        dx, dy = math.sin(a), math.cos(a)
        i.line([(8 - dx * 6.2, 8 - dy * 6.2), (8 + dx * 6.2, 8 + dy * 6.2)], (130, 210, 255), 1.9)
        for s in (-1, 1):
            for b in (-0.75, 0.75):
                x, y = 8 + s * dx * 3.9, 8 + s * dy * 3.9
                i.line([(x, y), (x + s * math.sin(a + b) * 2.3, y + s * math.cos(a + b) * 2.3)], (190, 236, 255), 1.1)
    i.oval(8, 8, 1.8, 1.8, (255, 255, 255))
    i.inked(0.9)
    return i


def fire():
    i = Icon()
    i.poly([(8.6, 0.9), (11.2, 4.6), (12, 6.2), (12.9, 4.8), (14, 9), (12.6, 13), (8.4, 15), (4, 13.4), (2.2, 9.6), (3.6, 6), (4.8, 7.4), (6, 4.4)], (238, 60, 20))
    i.poly([(8.6, 4.6), (10.8, 8), (11.8, 9.6), (11, 13), (8, 14.6), (5, 13), (4.4, 10), (6, 8.8), (7, 6.6)], (255, 146, 24))
    i.poly([(8.2, 8.4), (9.8, 11), (9.6, 13.4), (8, 14.4), (6.2, 13.2), (6.2, 11.2)], (255, 236, 120))
    i.inked(0.8)
    return i


def shock():
    i = Icon()
    i.poly([(9.8, 1.2), (3.2, 8.6), (7.0, 8.8), (5.4, 14.8), (12.8, 6.8), (8.8, 6.6)], (255, 214, 30))
    i.poly([(9.2, 2.4), (4.8, 7.8), (7.6, 8)], (255, 250, 190))
    i.inked(1.0)
    return i


def knock():
    i = Icon()
    i.poly(star(8, 8, 7, 3.8, 8, 0.2), (255, 90, 30))
    i.poly(star(8, 8, 5.2, 2.8, 8, 0.2), (255, 206, 60))
    i.poly(star(8, 8, 2.8, 1.6, 8, 0.2), (255, 255, 230))
    i.inked(0.8)
    return i


def antimagic():
    i = Icon()
    i.poly([(6.2, 1.6), (9.8, 1.6), (9.8, 4.4), (6.2, 4.4)], (180, 130, 80))
    i.oval(8, 9.6, 5, 5, (210, 235, 240))
    i.d.chord([3.6 * SS, 5.2 * SS, 12.4 * SS, 14 * SS], 0, 180, fill=(50, 200, 80, 255))
    i.oval(6.2, 8, 1.1, 1.5, (255, 255, 255))
    i.inked(0.8)
    i.line([(2.6, 2.6), (13.4, 13.4)], INK, 3.0)
    i.line([(13.4, 2.6), (2.6, 13.4)], INK, 3.0)
    i.line([(2.6, 2.6), (13.4, 13.4)], (240, 44, 44), 1.7)
    i.line([(13.4, 2.6), (2.6, 13.4)], (240, 44, 44), 1.7)
    return i


def thief():
    i = Icon()
    gem(i, 6, 8, 3.8, 6.4, (20, 130, 40), (60, 200, 70), (130, 240, 130), (220, 255, 210))
    i.inked(0.8)
    i.poly([(9.4, 6.4), (12.2, 6.4), (12.2, 4), (15.8, 8), (12.2, 12), (12.2, 9.6), (9.4, 9.6)], INK)
    i.poly([(10, 7.1), (12.9, 7.1), (12.9, 5.7), (14.8, 8), (12.9, 10.3), (12.9, 8.9), (10, 8.9)], (250, 70, 60))
    return i


def bomb():
    i = Icon()
    i.line([(10.4, 4.6), (11.6, 2.8), (13.4, 3)], (200, 150, 90), 1.3)
    i.oval(7.2, 9.4, 5.4, 5.4, (46, 56, 104))
    i.poly([(9, 3.6), (12, 5.8), (10.8, 7.4), (7.8, 5.2)], (120, 130, 170))
    i.oval(6, 7.6, 2.6, 2.2, (110, 130, 200))
    i.oval(5.4, 7, 1.1, 0.9, (235, 240, 255))
    i.inked(0.8)
    i.poly(star(13.4, 2.9, 2.6, 1.1, 4), (255, 150, 30))
    i.oval(13.4, 2.9, 1.1, 1.1, (255, 246, 170))
    return i


def reverse():
    i = Icon()
    for s, col in ((1, (90, 190, 255)), (-1, (255, 120, 200))):
        y = 8 - s * 3.2
        i.poly([(8 - s * 5.6, y - 1.3), (8 + s * 1.4, y - 1.3), (8 + s * 1.4, y - 3.4), (8 + s * 6.6, y), (8 + s * 1.4, y + 3.4), (8 + s * 1.4, y + 1.3), (8 - s * 5.6, y + 1.3)], col)
    i.inked(0.8)
    return i


def ambush():
    i = Icon()
    for s in (-1, 1):
        i.poly([(8 + s * 1.5, 7), (8 + s * 4.4, 3.2), (8 + s * 7, 5.4), (8 + s * 6.6, 10.6), (8 + s * 5.2, 8.8), (8 + s * 3.8, 11), (8 + s * 2.6, 9.4), (8 + s * 1.4, 11)], (120, 84, 170))
        i.line([(8 + s * 2, 7.4), (8 + s * 4.4, 4.4), (8 + s * 5.2, 8.4)], (168, 128, 214), 0.7)
        i.poly([(8 + s * 0.6, 5.4), (8 + s * 2.6, 2.6), (8 + s * 2.8, 6.4)], (120, 84, 170))
    i.oval(8, 8.4, 3, 3.6, (86, 56, 130))
    i.inked(0.8)
    for s in (-1, 1):
        i.oval(8 + s * 1.3, 7.6, 0.9, 0.9, (255, 230, 60))
        i.poly([(8 + s * 1.5, 10), (8 + s * 0.5, 10), (8 + s * 1, 11.6)], (255, 255, 255))
    return i


def drain():
    i = Icon()
    i.poly(heart(8, 7.8, 6.2), (226, 32, 52))
    i.oval(5, 5.4, 1.6, 1.4, (255, 170, 180))
    i.inked(0.8)
    i.line([(8.4, 2.8), (6.8, 6), (9.4, 8), (7.2, 10.8), (8.2, 14)], INK, 1.5)
    return i


def rupee():
    i = Icon()
    gem(i, 8, 8, 4.2, 6.8, (20, 130, 40), (60, 200, 70), (130, 240, 130), (220, 255, 210))
    i.inked(0.8)
    return i


def voice():
    i = Icon()
    i.poly([(1.8, 6), (4.6, 6), (8.6, 2.4), (8.6, 13.6), (4.6, 10), (1.8, 10)], (255, 200, 60))
    i.poly([(4.6, 6), (8.6, 2.4), (8.6, 8), (4.6, 8)], (255, 240, 160))
    i.arc(8.6, 8, 3.6, -50, 50, (150, 220, 255), 1.4)
    i.arc(8.6, 8, 6.2, -50, 50, (150, 220, 255), 1.4)
    i.inked(0.8)
    return i


def sky():
    i = Icon()
    i.poly(star(10.6, 5.6, 5, 3.2, 8), (255, 190, 40))
    i.oval(10.6, 5.6, 2.9, 2.9, (255, 240, 130))
    for x, y, r in ((4.8, 10.6, 2.9), (8, 9, 3.4), (11.2, 10.8, 2.8)):
        i.oval(x, y, r, r, (255, 255, 255))
    i.poly([(4.8, 10), (11.2, 10), (11.2, 13.6), (4.8, 13.6)], (205, 222, 245))
    i.inked(0.8)
    return i


def letter():
    i = Icon()
    i.poly([(1.8, 3.6), (14.2, 3.6), (14.2, 12.8), (1.8, 12.8)], (244, 232, 204))
    i.line([(2.6, 12), (6.6, 8), (9.4, 8), (13.4, 12)], (196, 172, 130), 0.8)
    i.poly([(1.8, 3.6), (14.2, 3.6), (8, 9.2)], (255, 250, 236))
    i.line([(2, 3.9), (8, 9.3), (14, 3.9)], (170, 140, 100), 0.8)
    i.oval(8, 8.8, 1.7, 1.7, (214, 40, 50))
    i.inked(0.8)
    return i


def skull():
    i = Icon()
    i.oval(8, 6.8, 5.8, 5.4, (240, 236, 220))
    i.poly([(4.8, 9.4), (11.2, 9.4), (10.8, 14.2), (5.2, 14.2)], (240, 236, 220))
    i.oval(6.2, 5, 2, 1.4, (255, 255, 250))
    i.inked(0.8)
    for s in (-1, 1):
        i.oval(8 + s * 2.5, 7.4, 1.7, 1.8, INK)
        i.oval(8 + s * 2.5, 7.5, 0.8, 0.8, (255, 60, 50))
    i.poly([(8, 8.8), (7.1, 10.6), (8.9, 10.6)], INK)
    for x in (6.6, 8, 9.4):
        i.line([(x, 12), (x, 14)], INK, 0.5)
    return i


ICONS = [ice, fire, shock, knock, antimagic, thief, bomb, reverse, ambush, drain, rupee, voice, sky, letter, skull]


def shrink(img):
    pm = Image.composite(img, Image.new('RGBA', img.size, (0, 0, 0, 0)), img.getchannel('A'))
    small = [c.resize((S, S), Image.BOX) for c in pm.split()]
    out = []
    for y in range(S):
        for x in range(S):
            r, g, b, a = (c.getpixel((x, y)) for c in small)
            out.append(tuple(min(255, c * 255 // a) for c in (r, g, b)) if a >= 110 else None)
    return out


def main():
    lines = ['/* Made by docs/custom/tools/versus-icons.py */', '']
    sheet = Image.new('RGBA', (len(ICONS) * S, S), (34, 26, 60, 255))
    colors = []
    rows = []
    for n, make in enumerate(ICONS):
        px = shrink(make().img)
        solid = [p for p in px if p]
        strip = Image.new('RGB', (len(solid), 1))
        strip.putdata(solid)
        raw = (strip.quantize(15, method=Image.MAXCOVERAGE, kmeans=6).getpalette() + [0] * 45)[:45]
        pal = [tuple(raw[k:k + 3]) for k in range(0, 45, 3)]
        idx = [1 + min(range(15), key=lambda k: sum((a - b) ** 2 for a, b in zip(pal[k], p))) if p else 0 for p in px]
        for k, i in enumerate(idx):
            if i:
                sheet.putpixel((n * S + k % S, k // S), pal[i - 1] + (255,))
        colors.append([0] + [(r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1 for r, g, b in pal])
        rows.append((make.__name__, [''.join('%x' % i for i in idx[y * S:y * S + S]) for y in range(S)]))
    lines.append('static const u16 __attribute__((aligned(8))) kPageIconColors[][16] = {')
    for c, (name, _) in zip(colors, rows):
        lines.append('    { %s }, /* %s */' % (', '.join('0x%04x' % v for v in c), name))
    lines += ['};', '', 'static const u64 __attribute__((aligned(8))) kPageIcons[][16] = {']
    for name, r in rows:
        lines.append('    { /* %s */' % name)
        for y in range(0, S, 4):
            lines.append('        %s,' % ', '.join('0x%s' % v for v in r[y:y + 4]))
        lines.append('    },')
    lines += ['};', '']
    with open(OUT, 'w') as f:
        f.write('\n'.join(lines))
    if len(sys.argv) > 1:
        sheet.resize((sheet.width * 5, sheet.height * 5), Image.NEAREST).save(sys.argv[1])


main()
