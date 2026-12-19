/* Fork: Chaos Mode (docs/custom/chaos-mode.md) */
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { CUSTOM_SETTINGS, DEFAULT_SETTINGS } from '@ootmm/core';

const generator = fileURLToPath(new URL('../../../generator/', import.meta.url));
const read = (path: string) => readFileSync(generator + path, 'utf8');

const snake = (name: string) => name.replace(/([A-Z])/g, '_$1').toUpperCase();

/* The effects as the game numbers them (CHAOS_* in include/combo/chaos.h) */
function headerEffects() {
  const header = read('include/combo/chaos.h');
  const defines = [...header.matchAll(/^#define CHAOS_([A-Z_]+)\s+(\d+)\s*$/gm)].map(m => ({ name: m[1], value: Number(m[2]) }));
  const max = defines.find(d => d.name === 'MAX')!.value;
  const effects = defines.filter(d => d.name !== 'MAX').sort((a, b) => a.value - b.value);
  return { max, effects };
}

/* CHAOS_EFFECTS in the generator, which writes the effects' bits */
function generatorEffects() {
  const source = read('lib/combo/randomizer/custom-chaos.ts');
  const list = source.match(/export const CHAOS_EFFECTS = \[([^\]]*)\]/)![1];
  return [...list.matchAll(/'([A-Za-z]+)'/g)].map(m => m[1]);
}

const settingValues = () => (CUSTOM_SETTINGS as ReadonlyArray<any>).find(s => s.key === 'chaosEffects').values.map((v: any) => v.value) as string[];

test('The app, the generator and the game number the chaos effects the same way', () => {
  const { max, effects } = headerEffects();
  expect(effects.map(e => e.value)).toEqual([...Array(max).keys()]);
  expect(max).toBeLessThanOrEqual(64);

  const values = settingValues();
  expect(values.map(snake)).toEqual(effects.map(e => e.name));
  expect(generatorEffects()).toEqual(values);
});

test('Every chaos effect has a name and a kind in the module', () => {
  const module = read('src/common/ovl/actors/Custom_Pranks/chaos.c');
  for (const { name } of headerEffects().effects) {
    expect(module, `CHAOS_${name} has no entry in kEffects`).toMatch(new RegExp(`\\[CHAOS_${name}\\]\\s*=\\s*\\{ "`));
  }
});

test('Chaos Mode is off by default, with every effect allowed', () => {
  expect((DEFAULT_SETTINGS as any).chaosMode).toBe(false);
  expect((DEFAULT_SETTINGS as any).chaosEffects).toEqual({ type: 'all' });
  expect((DEFAULT_SETTINGS as any).chaosInterval).toBe(30);
  expect((DEFAULT_SETTINGS as any).chaosDuration).toBe(45);
});
