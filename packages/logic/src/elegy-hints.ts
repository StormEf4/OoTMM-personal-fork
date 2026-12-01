/*
 * Fork: Elegy Statue Hints (Custom > General, docs/custom/elegy-hints.md).
 *
 * The list of items an Elegy of Emptiness statue can be asked about: every
 * item of one player's pool except junk, grouped by game and kind, with the
 * regions that hold it. The generator turns it into the table the statue
 * reads (packages/generator/lib/combo/randomizer/elegy-hints.ts).
 */
import type { Item } from './items';
import type { ItemPlacement } from './types';

import { ItemGroups, ItemHelpers } from './items';
import { locationData } from './locations';

/* Same order as the names in src/common/ovl/actors/Custom_Elegy_Hint */
export const ELEGY_HINT_GAMES = ['oot', 'mm', 'shared'] as const;
export const ELEGY_HINT_KINDS = ['items', 'songs', 'masks', 'quest', 'dungeon', 'souls'] as const;

export type ElegyHintRegion = { region: string, world: number };

export type ElegyHintEntry = {
  item: Item;
  game: number;
  kind: number;
  /* Distinct regions that hold a copy, in location order */
  regions: ElegyHintRegion[];
};

type ElegyHintsSource = {
  items: ItemPlacement;
  worlds: ReadonlyArray<{ regions: { [k: string]: string } }>;
};

export function isElegyHintJunk(item: Item) {
  return ItemGroups.JUNK.has(item) || ItemGroups.CONSUMABLES.has(item) || ItemGroups.RUPEES.has(item) || ItemGroups.TRAPS.has(item);
}

export function elegyHintGame(item: Item) {
  if (item.id.startsWith('OOT_'))
    return 0;
  if (item.id.startsWith('MM_'))
    return 1;
  return 2;
}

export function elegyHintKind(item: Item) {
  if (ItemHelpers.isSong(item) || ItemHelpers.isSongNote(item))
    return 1;
  if (ItemGroups.MASKS_REGULAR.has(item) || ItemGroups.MASKS_TRANSFORM.has(item) || ItemGroups.MASKS_OOT.has(item) || /(^|_)MASK(_|$)/.test(item.id))
    return 2;
  if (ItemHelpers.isDungeonReward(item) || ItemHelpers.isTriforcePiece(item) || ItemHelpers.isNamedTriforce(item))
    return 3;
  if (ItemHelpers.isDungeonItem(item))
    return 4;
  if (item.id.includes('SOUL'))
    return 5;
  return 0;
}

/*
 * The entries for one player (0-based), sorted by game then kind. Items in
 * other players' worlds count too (their region says which world). The order
 * inside a group is left to the caller, which knows the items' names.
 */
export function elegyHintEntries(source: ElegyHintsSource, player: number): ElegyHintEntry[] {
  const byItem = new Map<Item, ElegyHintEntry>();

  for (const [loc, playerItem] of source.items) {
    if (playerItem.player !== player && playerItem.player !== 'all')
      continue;
    const item = playerItem.item;
    if (isElegyHintJunk(item))
      continue;
    const locD = locationData(loc);
    if (!locD)
      continue;
    const world = locD.world as number;
    const region = source.worlds[world]?.regions[locD.id];
    if (!region)
      continue;

    let entry = byItem.get(item);
    if (!entry) {
      entry = { item, game: elegyHintGame(item), kind: elegyHintKind(item), regions: [] };
      byItem.set(item, entry);
    }
    if (!entry.regions.some(r => r.region === region && r.world === world))
      entry.regions.push({ region, world });
  }

  return [...byItem.values()].sort((a, b) => (a.game - b.game) || (a.kind - b.kind));
}
