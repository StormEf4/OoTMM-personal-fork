/* Fork: Elegy Statue Hints (docs/custom/elegy-hints.md) */
import { expect, test } from 'vitest';

import type { ItemPlacement } from '../../src/types';
import { Items, makePlayerItem } from '../../src/items';
import { makeLocation } from '../../src/locations';
import { elegyHintEntries, isElegyHintJunk } from '../../src/elegy-hints';
import { makeTestSeed } from '../helpers';

/* Two worlds; the locations are made up, only their regions matter */
function source(placements: [string, number, keyof typeof Items, number | 'all'][]) {
  const items: ItemPlacement = new Map();
  const worlds = [{ regions: {} as { [k: string]: string } }, { regions: {} as { [k: string]: string } }];
  for (const [region, world, item, player] of placements) {
    const id = `Elegy Test ${items.size}`;
    worlds[world].regions[id] = region;
    items.set(makeLocation(id, world), makePlayerItem(Items[item], player));
  }
  return { items, worlds };
}

test('Lists every item of one player except junk, with the regions that hold it', () => {
  const s = source([
    ['OOT_KOKIRI_FOREST', 0, 'OOT_HOOKSHOT', 0],
    ['OOT_LOST_WOODS', 0, 'OOT_HOOKSHOT', 0],
    ['OOT_LOST_WOODS', 0, 'OOT_HOOKSHOT', 0],
    ['MM_CLOCK_TOWN_SOUTH', 1, 'OOT_HOOKSHOT', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_RUPEE_GREEN', 0],
    ['OOT_KOKIRI_FOREST', 0, 'MM_RECOVERY_HEART', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_ARROWS_10', 0],
    ['OOT_KOKIRI_FOREST', 0, 'MM_MASK_DEKU', 1],
    ['OOT_HYRULE_FIELD', 1, 'MM_MASK_BLAST', 'all'],
  ]);

  const entries = elegyHintEntries(s, 0);
  expect(entries.map(e => e.item.id)).toEqual(['OOT_HOOKSHOT', 'MM_MASK_BLAST']);
  expect(entries[0].regions).toEqual([
    { region: 'OOT_KOKIRI_FOREST', world: 0 },
    { region: 'OOT_LOST_WOODS', world: 0 },
    { region: 'MM_CLOCK_TOWN_SOUTH', world: 1 },
  ]);
  expect(entries[1].regions).toEqual([{ region: 'OOT_HYRULE_FIELD', world: 1 }]);

  /* The other player sees their own items */
  expect(elegyHintEntries(s, 1).map(e => e.item.id)).toEqual(['MM_MASK_DEKU', 'MM_MASK_BLAST']);
});

test('Groups items by game, then kind', () => {
  const s = source([
    ['OOT_KOKIRI_FOREST', 0, 'MM_SOUL_BOSS_GOHT', 0],
    ['OOT_KOKIRI_FOREST', 0, 'SHARED_BOW', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_SMALL_KEY_FOREST', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_STONE_EMERALD', 0],
    ['OOT_KOKIRI_FOREST', 0, 'MM_MASK_DEKU', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_SONG_ZELDA', 0],
    ['OOT_KOKIRI_FOREST', 0, 'OOT_HOOKSHOT', 0],
  ]);

  const entries = elegyHintEntries(s, 0);
  expect(entries.map(e => [e.item.id, e.game, e.kind])).toEqual([
    ['OOT_HOOKSHOT', 0, 0],
    ['OOT_SONG_ZELDA', 0, 1],
    ['OOT_STONE_EMERALD', 0, 3],
    ['OOT_SMALL_KEY_FOREST', 0, 4],
    ['MM_MASK_DEKU', 1, 2],
    ['MM_SOUL_BOSS_GOHT', 1, 5],
    ['SHARED_BOW', 2, 0],
  ]);
});

test('A real seed lists every non-junk item of the pool', async () => {
  const ws = await makeTestSeed('ELEGY', {});
  const entries = elegyHintEntries(ws, 0);

  const expected = new Set<string>();
  for (const playerItem of ws.items.values()) {
    if (!isElegyHintJunk(playerItem.item))
      expected.add(playerItem.item.id);
  }
  expect(new Set(entries.map(e => e.item.id))).toEqual(expected);
  for (const e of entries) {
    expect(e.regions.length).toBeGreaterThan(0);
  }

  /* Sorted by game, then kind */
  const keys = entries.map(e => e.game * 16 + e.kind);
  expect([...keys].sort((a, b) => a - b)).toEqual(keys);
}, 120000);
