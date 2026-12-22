"""
Draws the Talking Furbies' textures (Cosmetics > Fairy Companion).

    python3 docs/custom/tools/furby.py packages/generator/data/static docs/custom/furby-sprite.png

Writes, for the custom keep (forkAssetsKeep in lib/combo/custom/index.ts):
  fairy_furby.ci4.bin   the pieces, one after the other, 16 colors:
                        body 64x64, eyelids 64x32, open beak 32x16, ear 32x32
  fairy_furby.tlut.bin  their colors (RGBA16, the first one see-through)
  fairy_wing.i4.bin     32x32, a dragonfly wing's upper half
  fairy_glow.i4.bin     32x32, a soft round glow
and a preview of the pieces put together. The game puts them together the same
way: Custom_Pranks/fairy_companion.c.
"""
import math, os, random, sys
from PIL import Image, ImageDraw, ImageFilter

SS = 8  # Drawn this much bigger, then shrunk

OUTLINE = (44, 14, 74)
FUR_DARK = (92, 40, 150)
FUR = (146, 76, 214)
FUR_LIGHT = (196, 138, 250)
BELLY = (250, 190, 232)
BELLY_DARK = (222, 140, 200)
EAR_IN = (255, 142, 206)
EAR_DARK = (208, 88, 164)
WHITE = (255, 255, 255)
SKY = (120, 214, 255)
IRIS = (34, 116, 226)
PUPIL = (16, 12, 40)
BEAK = (255, 178, 48)
BEAK_DARK = (206, 104, 16)
MOUTH = (150, 24, 60)


class Art:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.img = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0))

    def draw(self):
        return ImageDraw.Draw(self.img)

    def oval(self, cx, cy, rx, ry, col):
        self.draw().ellipse([(cx - rx) * SS, (cy - ry) * SS, (cx + rx) * SS, (cy + ry) * SS], fill=col + (255,))

    def poly(self, pts, col):
        self.draw().polygon([(x * SS, y * SS) for x, y in pts], fill=col + (255,))

    def line(self, pts, col, width):
        self.draw().line([(x * SS, y * SS) for x, y in pts], fill=col + (255,), width=int(width * SS), joint='curve')

    def shade(self, mask, cx, cy, r, col, strength):
        """A soft blob of a color, only where the mask is"""
        blob = Image.new('L', self.img.size, 0)
        ImageDraw.Draw(blob).ellipse([(cx - r) * SS, (cy - r) * SS, (cx + r) * SS, (cy + r) * SS], fill=int(255 * strength))
        blob = blob.resize((self.w * 2, self.h * 2)).filter(ImageFilter.GaussianBlur(r * 0.8)).resize(self.img.size)
        both = Image.composite(blob, Image.new('L', self.img.size, 0), mask)
        layer = Image.new('RGBA', self.img.size, col + (255,))
        alpha = self.img.getchannel('A')
        self.img.paste(layer, (0, 0), both)
        self.img.putalpha(alpha)

    def small(self):
        """Shrunk without the see-through pixels' black bleeding in"""
        big = self.img
        pm = Image.composite(big, Image.new('RGBA', big.size, (0, 0, 0, 0)), big.getchannel('A'))
        a = pm.getchannel('A').resize((self.w, self.h), Image.BOX)
        rgb = Image.merge('RGB', [c.resize((self.w, self.h), Image.BOX) for c in pm.split()[:3]])
        out = Image.new('RGBA', (self.w, self.h), (0, 0, 0, 0))
        for y in range(self.h):
            for x in range(self.w):
                av = a.getpixel((x, y))
                if av >= 112:
                    out.putpixel((x, y), tuple(min(255, c * 255 // av) for c in rgb.getpixel((x, y))) + (255,))
        return out


def fur(art, mask, cx, cy, rx, ry, rnd):
    """Strands combed outward and down from the face"""
    d = ImageDraw.Draw(art.img)
    for _ in range(520):
        a = rnd.uniform(0, 2 * math.pi)
        r = math.sqrt(rnd.uniform(0.12, 1.0))
        x, y = cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r
        ln = rnd.uniform(2.0, 4.0)
        dx, dy = math.cos(a) * 0.6, math.sin(a) * 0.5 + 0.7
        lit = -(math.cos(a) * 0.5 + math.sin(a) * 0.85) * r + rnd.uniform(-0.5, 0.5)
        col = FUR_LIGHT if lit > 0.45 else FUR_DARK if lit < -0.35 else FUR
        if mask.getpixel((min(art.w * SS - 1, max(0, int(x * SS))), min(art.h * SS - 1, max(0, int(y * SS))))):
            d.line([(x * SS, y * SS), ((x + dx * ln) * SS, (y + dy * ln) * SS)], fill=col + (255,), width=int(0.7 * SS))


def ruffled(cx, cy, rx, ry, depth, n, phase=0.0):
    """An oval's edge in tufts"""
    pts = []
    for i in range(n * 2):
        a = (i + phase) * math.pi / n
        k = 1.0 if i % 2 else 1.0 - depth
        pts.append((cx + math.cos(a) * rx * k, cy + math.sin(a) * ry * k))
    return pts


def body():
    rnd = random.Random(7)
    art = Art(64, 64)
    # The tuft on its head
    for x, y, tip in ((28, 13, (24, 3)), (36, 13, (40, 3)), (32, 12, (32, 0.5))):
        art.poly([(x - 4, y), tip, (x + 4, y)], OUTLINE)
        art.poly([(x - 2.6, y), (tip[0], tip[1] + 2.6), (x + 2.6, y)], FUR_LIGHT if tip[0] == 32 else FUR)
    # Feet
    for s in (-1, 1):
        for t in (-1, 0, 1):
            art.oval(32 + s * 10 + t * 4, 59.6, 3.4, 3.6, BEAK_DARK)
        for t in (-1, 0, 1):
            art.oval(32 + s * 10 + t * 4, 59.0, 2.5, 2.6, BEAK)
    # The body, ruffled at its edge
    art.poly(ruffled(32, 35, 27.4, 26, 0.045, 34), OUTLINE)
    before = art.img.copy()
    art.poly(ruffled(32, 35, 25.4, 24, 0.05, 34), FUR)
    mask = Image.new('L', art.img.size, 0)
    ImageDraw.Draw(mask).polygon([(x * SS, y * SS) for x, y in ruffled(32, 35, 25.4, 24, 0.05, 34)], fill=255)
    fur(art, mask, 32, 35, 25, 23, rnd)
    keep = art.img.copy()
    art.img = Image.composite(keep, before, mask)
    art.shade(mask, 24, 18, 13, FUR_LIGHT, 0.75)
    art.shade(mask, 46, 54, 16, FUR_DARK, 0.75)
    # The belly
    art.poly(ruffled(32, 48, 16, 11.5, 0.09, 20), FUR_DARK)
    art.poly(ruffled(32, 48, 14.8, 10.6, 0.09, 20), BELLY)
    for x, y in ((24, 47), (30, 51), (36, 49), (41, 52), (27, 54), (34, 55)):
        art.line([(x, y), (x + 1, y + 2.4)], BELLY_DARK, 0.8)
    # Eyes: a ring, the white, a big iris lit from below, the shine
    for s in (-1, 1):
        cx = 32 + s * 10.4
        art.oval(cx, 29, 9.4, 10.2, OUTLINE)
        art.oval(cx, 29, 8.2, 9.0, WHITE)
        ix = cx - s * 0.9
        art.oval(ix, 30, 6.6, 7.4, OUTLINE)
        art.oval(ix, 30, 5.9, 6.7, IRIS)
        art.oval(ix, 33.4, 3.8, 2.8, SKY)
        art.oval(ix, 29.6, 3.3, 3.9, PUPIL)
        art.oval(ix - 2.3, 26.4, 2.2, 2.3, WHITE)
        art.oval(ix + 2.4, 32.4, 1.1, 1.1, WHITE)
        # Upper lid and brow
        art.draw().chord([(cx - 9.4) * SS, 18.8 * SS, (cx + 9.4) * SS, 39.2 * SS], 214 - s * 6, 326 - s * 6, fill=FUR_DARK + (255,))
        art.line([(cx - s * 7.4, 24.6 + 0.6), (cx + s * 0.5, 22.6), (cx + s * 8, 23.8)], OUTLINE, 1.1)
    # The beak, closed
    beak(art, 32, 37.4, False)
    return art.small()


def beak(art, cx, cy, is_open):
    if is_open:
        art.oval(cx, cy + 4.0, 5.6, 6.0, OUTLINE)
        art.oval(cx, cy + 4.2, 4.2, 4.6, MOUTH)
        art.oval(cx, cy + 6.4, 2.8, 1.9, EAR_IN)
        art.poly([(cx - 3.8, cy + 8.0), (cx + 3.8, cy + 8.0), (cx, cy + 11.4)], BEAK_DARK)
        cy -= 1
    else:
        art.poly([(cx - 6.4, cy + 1), (cx + 6.4, cy + 1), (cx, cy + 9.6)], OUTLINE)
        art.poly([(cx - 4.4, cy + 2), (cx + 4.4, cy + 2), (cx, cy + 8.0)], BEAK_DARK)
    art.poly([(cx - 7, cy + 1.6), (cx, cy - 3.6), (cx + 7, cy + 1.6), (cx, cy + 6.6)], OUTLINE)
    art.poly([(cx - 5.2, cy + 1.5), (cx, cy - 2.3), (cx + 5.2, cy + 1.5), (cx, cy + 5.2)], BEAK)
    art.poly([(cx - 3.2, cy + 0.6), (cx, cy - 1.8), (cx + 0.6, cy + 0.2)], (255, 232, 150))
    art.poly([(cx - 5.2, cy + 1.5), (cx, cy + 3.2), (cx + 5.2, cy + 1.5), (cx, cy + 5.2)], BEAK_DARK)


def lids():
    """The eyes shut, over the body's rows 16 to 47"""
    art = Art(64, 32)
    for s in (-1, 1):
        cx = 32 + s * 10.4
        art.oval(cx, 13, 9.4, 10.2, OUTLINE)
        art.oval(cx, 12.6, 8.4, 9.2, FUR)
        art.oval(cx - 1.4, 9, 5.4, 4.4, FUR_LIGHT)
        art.draw().chord([(cx - 8.4) * SS, 3.4 * SS, (cx + 8.4) * SS, 21.8 * SS], 20, 160, fill=FUR_DARK + (255,))
        art.draw().arc([(cx - 7.4) * SS, 6 * SS, (cx + 7.4) * SS, 19.4 * SS], 15, 165, fill=OUTLINE + (255,), width=int(1.4 * SS))
        for t in (-1, 0, 1):
            art.line([(cx + t * 4.6, 18.6 - abs(t)), (cx + t * 6, 21.4 - abs(t))], OUTLINE, 1.0)
    return art.small()


def mouth():
    """The beak open, over the body's middle, rows 32 to 47"""
    art = Art(32, 16)
    beak(art, 16, 4.4, True)
    return art.small()


def ear():
    """The right ear, leaning out from its foot at the bottom left"""
    art = Art(32, 32)

    def leaf(k, dx=0.0, dy=0.0):
        pts = []
        for i in range(41):
            t = i / 40
            w = math.sin(math.pi * min(1.0, t * 0.86 + 0.14)) ** 0.8 * 7.0 * k
            x, y = 7 + t * 20, 30 - t * 27 - math.sin(t * math.pi) * 1.5
            pts.append((x - w * 0.8 + dx, y - w * 0.6 + dy))
        back = []
        for i in range(41):
            t = i / 40
            w = math.sin(math.pi * min(1.0, t * 0.86 + 0.14)) ** 0.8 * 7.0 * k
            x, y = 7 + t * 20, 30 - t * 27 - math.sin(t * math.pi) * 1.5
            back.append((x + w * 0.8 + dx, y + w * 0.6 + dy))
        return pts + back[::-1]
    art.poly(leaf(1.0), OUTLINE)
    art.poly(leaf(0.8), FUR)
    art.poly(leaf(0.55, 0.4, 0.6), EAR_DARK)
    art.poly(leaf(0.42, 0.9, 1.2), EAR_IN)
    # A tuft at the tip
    for t in (-1, 0, 1):
        art.line([(25.4, 5.6), (27.6 + t * 2.2, 1.6 + abs(t) * 1.6)], FUR_LIGHT, 1.5)
    return art.small()


def wing():
    """White, as bright as it is solid: its foot at the bottom left"""
    s = 16
    big = Image.new('L', (32 * s, 32 * s), 0)
    d = ImageDraw.Draw(big)
    pts = []
    for i in range(61):
        a = i / 60 * 2 * math.pi
        r = 0.5 - 0.5 * math.cos(a)          # 0 at the foot, 1 at the tip
        w = math.sin(a) * (0.35 + 0.65 * r) * 8.4
        x, y = 2 + r * 26, 30 - r * 26
        pts.append(((x + w * 0.707) * s, (y + w * 0.707) * s))
    d.polygon(pts, fill=120)
    d.line(pts + [pts[0]], fill=235, width=int(1.3 * s), joint='curve')
    for k in (-0.55, -0.2, 0.2, 0.55):
        d.line([(3 * s, 29 * s), ((15 + k * 6) * s, (17 + k * 6) * s), ((24 + k * 7) * s, (8 + k * 7) * s)], fill=210, width=int(0.7 * s), joint='curve')
    return big.resize((32, 32), Image.LANCZOS)


def glow():
    img = Image.new('L', (32, 32))
    for y in range(32):
        for x in range(32):
            r = math.hypot(x - 15.5, y - 15.5) / 16
            img.putpixel((x, y), int(round(255 * max(0.0, 1.0 - r) ** 1.6)))
    return img


def pixels(img):
    return [img.getpixel((x, y)) for y in range(img.height) for x in range(img.width)]


def ci4(img, palette):
    """The nearest of the 15 colors; 0 is see-through"""
    out = bytearray()
    idx = []
    for r, g, b, a in pixels(img):
        if not a:
            idx.append(0)
            continue
        idx.append(1 + min(range(len(palette)), key=lambda i: (palette[i][0] - r) ** 2 * 2 + (palette[i][1] - g) ** 2 * 4 + (palette[i][2] - b) ** 2 * 3))
    for i in range(0, len(idx), 2):
        out.append(idx[i] << 4 | idx[i + 1])
    return bytes(out), idx


def i4(img):
    px = [min(15, (v + 8) // 17) for v in pixels(img)]
    return bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))


def main(folder, preview):
    pieces = [body(), lids(), mouth(), ear()]
    # The 15 colors that suit every piece best
    solid = [p[:3] for img in pieces for p in pixels(img) if p[3]]
    strip = Image.new('RGB', (len(solid), 1))
    strip.putdata(solid)
    quant = strip.quantize(15, method=Image.MAXCOVERAGE, kmeans=8)
    raw = quant.getpalette()[:45]
    palette = [tuple(raw[i:i + 3]) for i in range(0, 45, 3)]
    data = b''
    shown = []
    for img in pieces:
        b, idx = ci4(img, palette)
        data += b
        s = Image.new('RGBA', img.size)
        s.putdata([(palette[i - 1] + (255,)) if i else (0, 0, 0, 0) for i in idx])
        shown.append(s)
    tlut = [0] + [(r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1 for r, g, b in palette]
    files = {
        'fairy_furby.ci4.bin': data,
        'fairy_furby.tlut.bin': b''.join(v.to_bytes(2, 'big') for v in tlut),
        'fairy_wing.i4.bin': i4(wing()),
        'fairy_glow.i4.bin': i4(glow()),
    }
    for name, b in files.items():
        with open(os.path.join(folder, name), 'wb') as f:
            f.write(b)
        print(name, len(b))

    # The preview: at rest, talking, blinking
    sheet = Image.new('RGBA', (3 * 112, 112), (24, 30, 58, 255))
    for i in range(3):
        cell = Image.new('RGBA', (112, 112), (0, 0, 0, 0))
        g = glow().resize((112, 112))
        cell.paste((255, 150, 230, 255), (0, 0), g)
        w = Image.new('RGBA', (32, 32), (220, 240, 255, 255))
        w.putalpha(wing())
        w = w.resize((44, 44), Image.BILINEAR)
        for flip in (0, 1):
            cell.alpha_composite(w.transpose(Image.FLIP_LEFT_RIGHT) if flip else w, (6 if flip else 62, 18))
            e = shown[3].transpose(Image.FLIP_LEFT_RIGHT) if flip else shown[3]
            cell.alpha_composite(e, (56 - 38 if flip else 56 + 6, 12))
        cell.alpha_composite(shown[0], (24, 30))
        if i == 1:
            cell.alpha_composite(shown[2], (40, 62))
        if i == 2:
            cell.alpha_composite(shown[1], (24, 46))
        sheet.alpha_composite(cell, (i * 112, 0))
    sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(preview)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
