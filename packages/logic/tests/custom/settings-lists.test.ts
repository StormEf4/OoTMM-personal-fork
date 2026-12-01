/* Fork: the item and location lists the app rebuilds after every settings change must not place enemies.
 * Placing them takes 30 seconds to minutes, and generating a seed waited behind every rebuild. */
import { expect, test, vi } from 'vitest';
import { merge } from 'lodash-es';
import { Monitor, DEFAULT_SETTINGS, makeRandomSettings, makeCosmetics } from '@ootmm/core';
import { FOREIGN_ENEMY_SOULS } from '@ootmm/data';
import { settingsListData } from '../../src/pipeline';

const planner = vi.hoisted(() => ({ calls: 0 }));

vi.mock('@ootmm/core', async (importOriginal) => {
  const core = await importOriginal<typeof import('@ootmm/core')>();
  return {
    ...core,
    makeEnemyPlan: (...args: Parameters<typeof core.makeEnemyPlan>) => {
      planner.calls++;
      return core.makeEnemyPlan(...args);
    },
  };
});

const ENEMIES = {
  enemyShuffleOot: true,
  enemyShuffleMm: true,
  enemyShuffleGoldSkulltulas: true,
  enemyShuffleMinibosses: true,
  enemyShuffleBari: true,
  enemyShuffleEeno: true,
  enemyShuffleLaggySpawns: true,
  crossGameEnemies: true,
};

const lists = async (settings: object) => {
  const monitor = new Monitor({ onLog: () => {} });
  const data = await settingsListData(monitor, {
    cosmetics: makeCosmetics({}),
    seed: '--- INTERNAL ---',
    settings: merge({}, DEFAULT_SETTINGS, settings),
    random: makeRandomSettings({}),
    mode: 'create',
  });
  const pool = [...data.pool].map(([pi, count]) => `${pi.player}:${pi.item.id}:${count}`).sort();
  return { locations: [...data.locations].sort(), fixed: data.fixedLocations.size, pool };
};

test('The settings lists place no enemies, even with every enemy option on', async () => {
  planner.calls = 0;
  const off = await lists({});
  const on = await lists(ENEMIES);
  expect(planner.calls).toBe(0);
  expect(on.locations.length).toBeGreaterThan(0);
  expect(on).toEqual(off);
});

test('The settings lists offer every soul the enemy randomizer can add', async () => {
  planner.calls = 0;
  const souls = { soulsEnemyOot: true, soulsEnemyMm: true };
  const has = (list: { pool: string[] }, id: string) => list.pool.includes(`0:${id}:1`);
  const foreign = FOREIGN_ENEMY_SOULS.map(({ sourceGame, soul }) => `${sourceGame === 'oot' ? 'MM' : 'OOT'}_${soul}`);

  /* The soul list depends on the settings only (upstream's rule), never on which enemies a seed places */
  const off = await lists(souls);
  for (const id of ['OOT_SOUL_ENEMY_STALFOS', 'OOT_SOUL_ENEMY_ARWING', 'MM_SOUL_ENEMY_ARWING', 'MM_SOUL_ENEMY_GIANT_BEE', 'MM_SOUL_ENEMY_MOTH', 'MM_SOUL_ENEMY_GARAHNA'])
    expect(has(off, id), id).toBe(true);
  for (const id of foreign) expect(has(off, id), id).toBe(false);

  /* Enemy randomizer without Cross-Game Enemies: the same souls */
  const shuffled = await lists({ enemyShuffleOot: true, enemyShuffleMm: true, ...souls });
  expect(shuffled).toEqual(off);

  /* Cross-Game Enemies or miniboss-only shuffle: the souls of the other game's enemies too */
  const cross = await lists({ ...ENEMIES, ...souls });
  const minibosses = await lists({ enemyShuffleOotMinibossOnly: true, enemyShuffleMmMinibossOnly: true, ...souls });
  for (const id of foreign) {
    expect(has(cross, id), id).toBe(true);
    expect(has(minibosses, id), id).toBe(true);
  }
  expect(cross.locations).toEqual(off.locations);
  expect(planner.calls).toBe(0);
});
