/*
 * Fork: Host Pranks (Custom > Versus (1v1) > "Host Pranks").
 *
 * The pranks are a module built like an overlay (src/common/ovl/actors/
 * Custom_Pranks/pranks.c) that the payload loads when PRANKS_INFO says where
 * it is. Seeds without pranks get neither the module nor its hooks.
 * See docs/custom/pranks.md.
 */
import type { Game } from '@ootmm/data';
import type { BufferPath, Options, Settings } from '@ootmm/core';

import { PRANK_SKY_MAX, isPrankSky, makePrankSky } from '@ootmm/core';
import { pngRgba, readCosmeticFile } from '#generator-platform';
import { Patchfile } from './patch-build/patchfile';
import { bufWriteU16BE, bufWriteU32BE } from './util/buffer';

/* .meta type of the module (OvlInfoMeta) */
export const OVL_TYPE_PRANKS = 0x10;

/* Same as PRANK_SKY_VROM and PRANK_SKY_VROM_STEP in include/combo/pranks.h */
const SKY_VROM = 0xf1200000;
const SKY_VROM_STEP = 0x10000;

const PNG_MAGIC = [0x89, 0x50, 0x4e, 0x47];

async function readBuffer(path: BufferPath): Promise<Uint8Array> {
  if (typeof path === 'string')
    return readCosmeticFile(path);
  if (path instanceof Uint8Array)
    return path;
  return new Uint8Array(await path.arrayBuffer());
}

/*
 * The pictures of the "Custom Sky" prank, in the game's format.
 * The app converts them when they are picked (core/src/prank-sky.ts); the
 * command line also takes PNG files.
 */
export async function loadPrankSkies(opts: Options): Promise<Uint8Array[]> {
  const skies: Uint8Array[] = [];
  if (!opts.settings.pranks || !opts.settings.prankSky)
    return skies;

  for (let i = 1; i <= PRANK_SKY_MAX; ++i) {
    const path = (opts.cosmetics as any)[`prankSky${i}`] as BufferPath | null | undefined;
    if (!path)
      continue;
    let data = await readBuffer(path);
    if (!isPrankSky(data)) {
      if (!PNG_MAGIC.every((x, j) => data[j] === x))
        throw new Error(`Custom Sky picture ${i} is not a picture this build can read`);
      const picture = await pngRgba(data);
      data = makePrankSky(picture.data, picture.width, picture.height);
    }
    skies.push(data);
  }
  return skies;
}

/* Tells the payload where the module is */
export function patchPranksModule(patchfile: Patchfile, game: Game, settings: Settings, addrs: [number, number, number, number, number], skyCount: number) {
  const info = new Uint8Array(24); /* PranksInfo */
  addrs.forEach((x, i) => bufWriteU32BE(info, i * 4, x));
  bufWriteU16BE(info, 20, settings.prankDuration);
  info[22] = settings.prankSky ? skyCount : 0;
  patchfile.addSymbolPatch(`PRANKS_INFO_${game.toUpperCase()}`, info);
}

export function patchPrankSkies(patchfile: Patchfile, settings: Settings, skies: Uint8Array[]) {
  if (!settings.pranks || !settings.prankSky)
    return;
  skies.forEach((data, i) => {
    patchfile.addNewFile({ name: `custom/sky/${i}`, vrom: SKY_VROM + i * SKY_VROM_STEP, data, compressed: false });
  });
}
