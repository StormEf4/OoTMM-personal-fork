/*
 * Fork: Chaos Mode's effect packs, compressed when the app is built and not with every seed (docs/custom/code-space.md).
 * Deflate, as in a zip, takes about a quarter less room than the ROM's own way (Yaz0). And both games' packs are the
 * same code, built twice: one for Majora's Mask is written as what differs from the same one for Ocarina of Time, which
 * takes less than a third of the room. The game reads them with Custom_Chaos/unpack.c.
 */
import { promises as fs } from 'fs';
import path from 'path';
import zlib from 'zlib';

import { bufReadU32BE, bufWriteU32BE } from '../combo/util/buffer';

/* The header of an overlay's file, for the generator (packages/tools/src/zovlc.c), and an effect pack's type in it */
const HEADER_SIZE = 64;
const OVL_TYPE_CHAOS_PACK = 0x12;

/* How far back deflate can see */
const DEFLATE_WINDOW = 0x8000;

/* The file, its header left as it is: how long the rest was (4 bytes), then the rest, compressed */
export function packChaosFile(file: Uint8Array, known?: Uint8Array): Uint8Array {
  const raw = file.subarray(HEADER_SIZE);
  const dictionary = known?.subarray(Math.max(HEADER_SIZE, known.length - DEFLATE_WINDOW));
  const packed = zlib.deflateRawSync(raw, { level: 9, memLevel: 9, dictionary });
  const out = new Uint8Array(HEADER_SIZE + 4 + packed.length);
  out.set(file.subarray(0, HEADER_SIZE));
  bufWriteU32BE(out, HEADER_SIZE, raw.length);
  out.set(packed, HEADER_SIZE + 4);
  return out;
}

export async function packChaos(binDir: string) {
  const read = async (game: string) => {
    const dir = path.join(binDir, 'ovl', game);
    const names = (await fs.readdir(dir)).filter(name => name.endsWith('.zovlc'));
    const files = await Promise.all(names.map(async name => ({ path: path.join(dir, name), data: new Uint8Array(await fs.readFile(path.join(dir, name))) })));
    return files.filter(file => bufReadU32BE(file.data, 0x08) === OVL_TYPE_CHAOS_PACK);
  };
  const id = (file: { data: Uint8Array }) => bufReadU32BE(file.data, 0x0c);
  const [oot, mm] = await Promise.all([read('oot'), read('mm')]);

  for (const file of mm) {
    const known = oot.find(o => id(o) === id(file));
    if (!known)
      throw new Error(`${file.path}: Ocarina of Time has no Chaos pack ${id(file)}`);
    await fs.writeFile(file.path, packChaosFile(file.data, known.data));
  }
  for (const file of oot)
    await fs.writeFile(file.path, packChaosFile(file.data));
}
