/*
 * Fork: Host Pranks, "Custom Sky" (docs/custom/pranks.md).
 *
 * Turns a picture into the game's own sky format, so the game can draw it
 * with its normal sky code: four 128x64 sides and a 128x128 top, one byte
 * (color number) per pixel, followed by 256 RGBA16 colors.
 *
 * Every side shows the picture, cut to 2:1 around its center. The top shows
 * its center square. The game only draws the first 125 columns and 63 (125
 * for the top) rows of each face. It draws each side from 45 degrees up down
 * to eye level, then once more upside down below that: row 62 of a side is
 * the horizon.
 *
 * Colors 0, 1, 128 and 129 are markers and colors 252-255 belong to the
 * first four pixels (see include/combo/pranks.h), which leaves 248 colors
 * for the picture.
 */

export const PRANK_SKY_TEX_SIZE = 0xc000;
export const PRANK_SKY_SIZE = 0xc200;

const MARK_A = 0x1235;
const MARK_B = 0xedcb;
const MARK_INDICES = [0, 1, 128, 129];
const HEAD_INDEX = 252;
const COLORS = 248;

const FACE_W = 128;
const SIDE_H = 64;
const TOP_H = 128;
const SIDE_COUNT = 4;
const DRAWN_W = 125;
const DRAWN_SIDE_H = 63;
const DRAWN_TOP_H = 125;

type Pixels = ArrayLike<number>;

/* Checks that a file is a sky image made by makePrankSky */
export function isPrankSky(data: Uint8Array): boolean {
  if (data.length !== PRANK_SKY_SIZE)
    return false;
  for (let i = 0; i < 4; ++i) {
    if (data[i] !== HEAD_INDEX + i)
      return false;
  }
  for (const i of MARK_INDICES) {
    const color = (data[PRANK_SKY_TEX_SIZE + i * 2] << 8) | data[PRANK_SKY_TEX_SIZE + i * 2 + 1];
    if (color !== ((i & 1) ? MARK_B : MARK_A))
      return false;
  }
  return true;
}

/* Scales the center of the picture, cut to dw:dh, down (or up) to dw x dh. Returns RGB bytes. */
function scaleCover(rgba: Pixels, width: number, height: number, dw: number, dh: number): Uint8Array {
  const out = new Uint8Array(dw * dh * 3);
  let cw = width;
  let ch = width * dh / dw;
  if (ch > height) {
    ch = height;
    cw = height * dw / dh;
  }
  const cx = (width - cw) / 2;
  const cy = (height - ch) / 2;
  const sx = cw / dw;
  const sy = ch / dh;
  const nx = Math.min(16, Math.max(1, Math.ceil(sx)));
  const ny = Math.min(16, Math.max(1, Math.ceil(sy)));

  for (let y = 0; y < dh; ++y) {
    for (let x = 0; x < dw; ++x) {
      let r = 0, g = 0, b = 0;
      for (let j = 0; j < ny; ++j) {
        const py = Math.min(height - 1, Math.max(0, Math.floor(cy + (y + (j + 0.5) / ny) * sy)));
        for (let i = 0; i < nx; ++i) {
          const px = Math.min(width - 1, Math.max(0, Math.floor(cx + (x + (i + 0.5) / nx) * sx)));
          const o = (py * width + px) * 4;
          const a = rgba[o + 3] / 255; /* Over black */
          r += rgba[o + 0] * a;
          g += rgba[o + 1] * a;
          b += rgba[o + 2] * a;
        }
      }
      const n = nx * ny;
      const o = (y * dw + x) * 3;
      out[o + 0] = Math.round(r / n);
      out[o + 1] = Math.round(g / n);
      out[o + 2] = Math.round(b / n);
    }
  }
  return out;
}

type Box = { colors: number[], count: number, range: number, axis: number };

function makeBox(colors: number[], counts: Uint32Array): Box {
  const min = [31, 31, 31];
  const max = [0, 0, 0];
  let count = 0;
  for (const c of colors) {
    count += counts[c];
    for (let k = 0; k < 3; ++k) {
      const v = (c >> (10 - 5 * k)) & 31;
      if (v < min[k]) min[k] = v;
      if (v > max[k]) max[k] = v;
    }
  }
  let axis = 0;
  for (let k = 1; k < 3; ++k) {
    if (max[k] - min[k] > max[axis] - min[axis])
      axis = k;
  }
  return { colors, count, range: max[axis] - min[axis], axis };
}

/* Median cut over 15-bit colors. Returns at most `max` colors, as [r, g, b] of 5 bits each. */
function quantize(pixels: Uint16Array, max: number): number[][] {
  const counts = new Uint32Array(0x8000);
  for (const p of pixels)
    counts[p]++;
  const all: number[] = [];
  for (let c = 0; c < 0x8000; ++c) {
    if (counts[c])
      all.push(c);
  }

  const boxes = [makeBox(all, counts)];
  while (boxes.length < max) {
    /* Split the box that holds the most pixels among the widest ones */
    let best = -1;
    let bestScore = 0;
    for (let i = 0; i < boxes.length; ++i) {
      const b = boxes[i];
      if (b.colors.length < 2)
        continue;
      const score = b.count * (b.range + 1);
      if (score > bestScore) {
        best = i;
        bestScore = score;
      }
    }
    if (best < 0)
      break;
    const box = boxes[best];
    const shift = 10 - 5 * box.axis;
    box.colors.sort((a, b) => ((a >> shift) & 31) - ((b >> shift) & 31) || a - b);
    let half = 0;
    let cut = 0;
    while (cut < box.colors.length - 1) {
      half += counts[box.colors[cut++]];
      if (half * 2 >= box.count)
        break;
    }
    boxes[best] = makeBox(box.colors.slice(0, cut), counts);
    boxes.push(makeBox(box.colors.slice(cut), counts));
  }

  return boxes.map(box => {
    const sum = [0, 0, 0];
    for (const c of box.colors) {
      for (let k = 0; k < 3; ++k)
        sum[k] += ((c >> (10 - 5 * k)) & 31) * counts[c];
    }
    return sum.map(v => Math.round(v / box.count));
  });
}

/*
 * Makes a sky image from a picture.
 * `rgba` holds `width` x `height` pixels of 4 bytes (red, green, blue, alpha).
 */
export function makePrankSky(rgba: Pixels, width: number, height: number): Uint8Array {
  if (width < 1 || height < 1 || rgba.length < width * height * 4)
    throw new Error('Invalid picture');

  const side = scaleCover(rgba, width, height, DRAWN_W, DRAWN_SIDE_H);
  const top = scaleCover(rgba, width, height, DRAWN_W, DRAWN_TOP_H);

  /* The colors, from both pictures */
  const sideCount = DRAWN_W * DRAWN_SIDE_H;
  const topCount = DRAWN_W * DRAWN_TOP_H;
  const pixels = new Uint16Array(sideCount + topCount);
  const to15 = (src: Uint8Array, i: number) => ((src[i * 3] >> 3) << 10) | ((src[i * 3 + 1] >> 3) << 5) | (src[i * 3 + 2] >> 3);
  for (let i = 0; i < sideCount; ++i)
    pixels[i] = to15(side, i);
  for (let i = 0; i < topCount; ++i)
    pixels[sideCount + i] = to15(top, i);
  const colors = quantize(pixels, COLORS);

  /* Their places in the palette: everything but the markers and the last four */
  const slots: number[] = [];
  for (let i = 0; i < HEAD_INDEX; ++i) {
    if (!MARK_INDICES.includes(i))
      slots.push(i);
  }

  const nearest = new Int16Array(0x8000).fill(-1);
  const find = (c: number) => {
    let found = nearest[c];
    if (found < 0) {
      const r = (c >> 10) & 31, g = (c >> 5) & 31, b = c & 31;
      let bestDist = Infinity;
      for (let i = 0; i < colors.length; ++i) {
        const dr = colors[i][0] - r, dg = colors[i][1] - g, db = colors[i][2] - b;
        const dist = dr * dr * 2 + dg * dg * 4 + db * db;
        if (dist < bestDist) {
          bestDist = dist;
          found = i;
        }
      }
      nearest[c] = found;
    }
    return found;
  };

  const out = new Uint8Array(PRANK_SKY_SIZE);
  const face = (base: number, h: number, drawnH: number, first: number) => {
    for (let y = 0; y < h; ++y) {
      const sy = Math.min(y, drawnH - 1);
      for (let x = 0; x < FACE_W; ++x) {
        const sx = Math.min(x, DRAWN_W - 1);
        out[base + y * FACE_W + x] = slots[find(pixels[first + sy * DRAWN_W + sx])];
      }
    }
  };
  for (let i = 0; i < SIDE_COUNT; ++i)
    face(i * FACE_W * SIDE_H, SIDE_H, DRAWN_SIDE_H, 0);
  face(SIDE_COUNT * FACE_W * SIDE_H, TOP_H, DRAWN_TOP_H, sideCount);

  /* The palette */
  const setColor = (index: number, color: number) => {
    out[PRANK_SKY_TEX_SIZE + index * 2] = color >> 8;
    out[PRANK_SKY_TEX_SIZE + index * 2 + 1] = color & 0xff;
  };
  const rgba16 = (c: number[]) => (c[0] << 11) | (c[1] << 6) | (c[2] << 1) | 1;
  for (let i = 0; i < 256; ++i)
    setColor(i, 0x0001);
  colors.forEach((c, i) => setColor(slots[i], rgba16(c)));
  for (const i of MARK_INDICES)
    setColor(i, (i & 1) ? MARK_B : MARK_A);

  /* The first four pixels get the last four colors */
  for (let i = 0; i < 4; ++i) {
    setColor(HEAD_INDEX + i, rgba16(colors[find(pixels[i])]));
    out[i] = HEAD_INDEX + i;
  }

  return out;
}

/* One side of a sky image as RGBA bytes, for a preview */
export function prankSkyPreview(data: Uint8Array): { width: number, height: number, rgba: Uint8Array } {
  const rgba = new Uint8Array(DRAWN_W * DRAWN_SIDE_H * 4);
  for (let y = 0; y < DRAWN_SIDE_H; ++y) {
    for (let x = 0; x < DRAWN_W; ++x) {
      const index = data[y * FACE_W + x];
      const color = (data[PRANK_SKY_TEX_SIZE + index * 2] << 8) | data[PRANK_SKY_TEX_SIZE + index * 2 + 1];
      const o = (y * DRAWN_W + x) * 4;
      const r = (color >> 11) & 31, g = (color >> 6) & 31, b = (color >> 1) & 31;
      rgba[o + 0] = (r << 3) | (r >> 2);
      rgba[o + 1] = (g << 3) | (g >> 2);
      rgba[o + 2] = (b << 3) | (b >> 2);
      rgba[o + 3] = 255;
    }
  }
  return { width: DRAWN_W, height: DRAWN_SIDE_H, rgba };
}
