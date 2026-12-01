/*
 * Fork: Elegy Statue Hints (Custom > General, docs/custom/elegy-hints.md).
 *
 * Writes the table the Elegy statues read (src/common/ovl/actors/
 * Custom_Elegy_Hint): the items of this player's pool, grouped by game and
 * kind, each with up to four regions that hold it. Layout, big endian, the
 * same as ElegyHints* in include/combo/elegy_hints.h:
 *
 *   header   (16 bytes)  u16 itemCount, u16 categoryCount, u16 itemsOffset, pad
 *   category (8 bytes)   u8 category (game << 4 | kind), pad, u16 first, u16 count, pad
 *   item     (16 bytes)  s16 gi, u8 category, u8 regionCount (all of them, up to 255),
 *                        u8 region[4], u8 world[4] (1-based), pad
 */
import type { Settings } from '@ootmm/core';
import type { LogicResult } from '@ootmm/logic';

import { REGIONS } from '@ootmm/data';
import { elegyHintEntries } from '@ootmm/logic';

import { Patchfile } from '../patch-build/patchfile';
import { itemName } from '../names';
import { bufWriteU16BE, bufWriteU8 } from '../util/buffer';
import { gi } from './util';

/* Same as ELEGY_HINTS_VROM in include/combo/elegy_hints.h */
export const ELEGY_HINTS_VROM = 0xf1300000;
export const ELEGY_HINTS_HEADER_SIZE = 16;
export const ELEGY_HINTS_CATEGORY_SIZE = 8;
export const ELEGY_HINTS_ITEM_SIZE = 16;
export const ELEGY_HINTS_REGIONS = 4;

type Row = {
  gi: number;
  category: number;
  name: string;
  regions: { id: number, world: number }[];
};

export function elegyHintsBuffer(worldId: number, logic: LogicResult, settings: Settings): Uint8Array {
  const rows: Row[] = [];
  for (const entry of elegyHintEntries(logic, worldId)) {
    const regions = entry.regions
      .map(r => ({ id: (REGIONS as Record<string, number>)[r.region], world: r.world + 1 }))
      .filter(r => r.id !== undefined && r.id !== 0);
    if (!regions.length)
      continue;
    rows.push({
      gi: gi(settings, 'oot', entry.item, false),
      category: (entry.game << 4) | entry.kind,
      name: itemName(entry.item.id),
      regions,
    });
  }

  /* Groups keep the order elegyHintEntries gives them, names are sorted inside a group */
  rows.sort((a, b) => (a.category - b.category) || (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));

  const categories: { category: number, first: number, count: number }[] = [];
  rows.forEach((row, i) => {
    const last = categories[categories.length - 1];
    if (last && last.category === row.category)
      last.count++;
    else
      categories.push({ category: row.category, first: i, count: 1 });
  });

  const itemsOffset = (ELEGY_HINTS_HEADER_SIZE + categories.length * ELEGY_HINTS_CATEGORY_SIZE + 15) & ~15;
  const data = new Uint8Array(itemsOffset + rows.length * ELEGY_HINTS_ITEM_SIZE);
  bufWriteU16BE(data, 0, rows.length);
  bufWriteU16BE(data, 2, categories.length);
  bufWriteU16BE(data, 4, itemsOffset);
  categories.forEach((c, i) => {
    const o = ELEGY_HINTS_HEADER_SIZE + i * ELEGY_HINTS_CATEGORY_SIZE;
    bufWriteU8(data, o, c.category);
    bufWriteU16BE(data, o + 2, c.first);
    bufWriteU16BE(data, o + 4, c.count);
  });
  rows.forEach((row, i) => {
    const o = itemsOffset + i * ELEGY_HINTS_ITEM_SIZE;
    bufWriteU16BE(data, o, row.gi);
    bufWriteU8(data, o + 2, row.category);
    bufWriteU8(data, o + 3, Math.min(row.regions.length, 255));
    for (let j = 0; j < ELEGY_HINTS_REGIONS; ++j) {
      const r = row.regions[j];
      bufWriteU8(data, o + 4 + j, r ? r.id : 0);
      bufWriteU8(data, o + 8 + j, r ? r.world : 0);
    }
  });
  return data;
}

export function patchElegyHints(worldId: number, logic: LogicResult, settings: Settings, patchfile: Patchfile) {
  if (!settings.elegyHints)
    return;
  patchfile.addNewFile({ name: 'custom/elegy-hints', vrom: ELEGY_HINTS_VROM, data: elegyHintsBuffer(worldId, logic, settings), compressed: false });
}
