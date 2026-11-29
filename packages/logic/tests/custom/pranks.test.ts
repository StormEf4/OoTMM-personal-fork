/* Fork: Host Pranks (docs/custom/pranks.md) */
import { expect, test } from 'vitest';
import { DEFAULT_SETTINGS, PRANK_SKY_SIZE, PRANK_SKY_TEX_SIZE, customSpoilerHidden, exportSettings, isPrankSky, makePrankSky, prankSkyPreview } from '@ootmm/core';

function picture(width: number, height: number, color: (x: number, y: number) => [number, number, number]) {
  const rgba = new Uint8Array(width * height * 4);
  for (let y = 0; y < height; ++y) {
    for (let x = 0; x < width; ++x) {
      rgba.set([...color(x, y), 255], (y * width + x) * 4);
    }
  }
  return rgba;
}

const color = (sky: Uint8Array, index: number) => (sky[PRANK_SKY_TEX_SIZE + index * 2] << 8) | sky[PRANK_SKY_TEX_SIZE + index * 2 + 1];

test('A picture becomes a sky image the game code accepts', () => {
  const width = 320, height = 200;
  const sky = makePrankSky(picture(width, height, (x, y) => [x * 255 / width, y * 255 / height, (x * 7 + y * 3) & 255]), width, height);

  expect(sky.length).toBe(PRANK_SKY_SIZE);
  expect(isPrankSky(sky)).toBe(true);

  /* What Pranks_UpdateSky checks (src/common/ovl/actors/Custom_Pranks/pranks.c) */
  expect([...sky.subarray(0, 4)]).toEqual([0xfc, 0xfd, 0xfe, 0xff]);
  expect([0, 1, 128, 129].map(i => color(sky, i))).toEqual([0x1235, 0xedcb, 0x1235, 0xedcb]);

  /* No pixel uses a marker color, and every color is opaque */
  const used = new Set(sky.subarray(0, PRANK_SKY_TEX_SIZE));
  expect([0, 1, 128, 129].some(i => used.has(i))).toBe(false);
  for (const i of used) {
    expect(color(sky, i) & 1).toBe(1);
  }
});

test('A sky image keeps the colors of a simple picture', () => {
  /* Left half red, right half blue, on a picture of any shape */
  for (const [width, height] of [[64, 64], [300, 100], [50, 400]]) {
    const sky = makePrankSky(picture(width, height, x => x < width / 2 ? [255, 0, 0] : [0, 0, 255]), width, height);
    const { width: w, height: h, rgba } = prankSkyPreview(sky);
    expect([w, h]).toEqual([125, 63]);
    const at = (x: number, y: number) => [...rgba.subarray((y * w + x) * 4, (y * w + x) * 4 + 4)];
    expect(at(10, 30)).toEqual([255, 0, 0, 255]);
    expect(at(110, 30)).toEqual([0, 0, 255, 255]);
    /* The same on the top face (125 x 125 from 0x8000) */
    const top = (x: number, y: number) => color(sky, sky[0x8000 + y * 128 + x]);
    expect(top(10, 60)).toBe(0xf801);
    expect(top(110, 60)).toBe(0x003f);
  }
});

test('Other files are not sky images', () => {
  expect(isPrankSky(new Uint8Array(PRANK_SKY_SIZE))).toBe(false);
  expect(isPrankSky(new Uint8Array(16))).toBe(false);
  expect(() => makePrankSky(new Uint8Array(8), 4, 4)).toThrow();
});

test('Prank settings are marked to stay out of the spoiler log', () => {
  const hidden = customSpoilerHidden();
  expect(hidden).toEqual(expect.arrayContaining(['pranks', 'prankDuration', 'prankVoice', 'prankSky', 'prankNavi']));

  /* The spoiler log writes the settings string with the hidden settings at their defaults (lib/combo/spoiler.ts) */
  const settings: any = { ...DEFAULT_SETTINGS, pranks: true, prankDuration: 120, prankSky: false };
  expect(exportSettings(settings)).not.toBe(exportSettings(DEFAULT_SETTINGS));
  for (const key of hidden) {
    settings[key] = (DEFAULT_SETTINGS as any)[key];
  }
  expect(exportSettings(settings)).toBe(exportSettings(DEFAULT_SETTINGS));
});
