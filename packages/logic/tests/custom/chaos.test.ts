/* Fork: Chaos Mode and its Custom > Chaos page (docs/custom/chaos-mode.md) */
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { CHAOS_EFFECTS, CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS, DEFAULT_SETTINGS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';

const generator = fileURLToPath(new URL('../../../generator/', import.meta.url));
const read = (path: string) => readFileSync(generator + path, 'utf8');

const settings = CUSTOM_SETTINGS as ReadonlyArray<any>;
const setting = (key: string) => settings.find(s => s.key === key);
const snake = (name: string) => name.replace(/([A-Z])/g, '_$1').toUpperCase();

/* The effects as the game numbers them (CHAOS_* in include/combo/chaos.h) */
function headerEffects() {
  const header = read('include/combo/chaos.h');
  const defines = [...header.matchAll(/^#define CHAOS_([A-Z_]+)\s+(\d+)\s*$/gm)].map(m => ({ name: m[1], value: Number(m[2]) }));
  const max = defines.find(d => d.name === 'MAX')!.value;
  /* Not effects: CHAOS_MAX, and the effect packs' count and numbers (each says which
   * Custom_Chaos_ module it is; an effect may still be named PACK_..., like Pack Tactics) */
  const packs = new Set([...header.matchAll(/^#define CHAOS_(PACK_[A-Z_]+)\s+\d+\s*\/\*\s*Custom_Chaos_/gm)].map(m => m[1]));
  const effects = defines.filter(d => !/^(MAX|PACKS)$/.test(d.name) && !packs.has(d.name)).sort((a, b) => a.value - b.value);
  return { max, effects };
}

/* The effects' names and kinds in the module (kChaosEffects in Custom_Chaos/chaos.c). A name
 * can use FAIRY_NAME, "Navi" in Ocarina of Time ("Tatl" in Majora's Mask): the app says Navi */
function moduleEffects() {
  const module = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  const name = (expr: string) => [...expr.matchAll(/"([^"]*)"|FAIRY_NAME/g)].map(m => m[1] ?? 'Navi').join('');
  return new Map([...module.matchAll(/\[CHAOS_([A-Z_]+)\]\s*=\s*\{\s*((?:"[^"]*"|FAIRY_NAME|\s)+),\s*([^,]+),/g)].map(m => [m[1], { name: name(m[2]), timed: m[3].includes('F_TIMED') }]));
}

test('The app and the game number the chaos effects the same way', () => {
  const { max, effects } = headerEffects();
  expect(effects.map(e => e.value)).toEqual([...Array(max).keys()]);
  expect(max, 'ChaosSlot.effect, lastEffect and history are a u16, 0xffff (CHAOS_NONE) meaning none').toBeLessThan(0xffff);
  expect(CHAOS_EFFECTS.map(e => snake(e.key)), 'CHAOS_EFFECTS in core/src/settings/custom.ts must list every CHAOS_* of chaos.h, in its order').toEqual(effects.map(e => e.name));
  expect(read('lib/combo/randomizer/custom-chaos.ts')).toMatch(/import \{[^}]*CHAOS_EFFECTS[^}]*\} from '@ootmm\/core'/);
});

test('Every chaos effect has the same name and kind in the app and the module', () => {
  const module = moduleEffects();
  for (const effect of CHAOS_EFFECTS) {
    const entry = module.get(snake(effect.key));
    expect(entry, `CHAOS_${snake(effect.key)} has no entry in kEffects`).toBeDefined();
    expect(entry!.name, `${effect.key}: the game lists it as`).toBe(effect.name);
    expect(entry!.timed, `${effect.key}: an effect has a length on the Chaos page exactly when the game makes it last (F_TIMED)`).toBe('length' in effect);
  }
});

test('Every chaos effect has its switch, and its length when it lasts, in a group of the Chaos page', () => {
  const groups = new Set(CUSTOM_SECTIONS.filter(s => s.parent === 'custom.chaos').map(s => s.key));
  for (const effect of CHAOS_EFFECTS) {
    expect(groups.has(effect.section), `${effect.key}: ${effect.section} is not a group of the Chaos page`).toBe(true);

    const toggle = setting(chaosToggleKey(effect.key));
    expect(toggle?.type, `${effect.key} needs its switch`).toBe('boolean');
    expect(toggle.category).toBe(effect.section);
    expect(toggle.name).toBe(effect.name);
    expect(toggle.description).toBe(effect.description);
    expect(toggle.confvar, 'the game reads the switches from CHAOS_CONFIG, not from config flags').toBe(false);
    expect((DEFAULT_SETTINGS as any)[toggle.key]).toBe(true);

    const length = setting(chaosLengthKey(effect.key));
    if ('length' in effect) {
      expect(length?.type, `${effect.key} needs its length`).toBe('number');
      expect(length.category).toBe(effect.section);
      expect(length.min).toBe(1);
      expect(length.max).toBe(600);
      expect((DEFAULT_SETTINGS as any)[length.key]).toBe(effect.length);
      expect(length.cond({ ...DEFAULT_SETTINGS, chaosMode: true, [toggle.key]: false }), `${length.key} is grayed out while ${effect.name} is off`).toBe(false);
      expect(length.cond({ ...DEFAULT_SETTINGS, chaosMode: true })).toBe(true);
    } else {
      expect(length, `${effect.key} happens once and has no length`).toBeUndefined();
    }
  }
});

test('The Chaos page is only shown while Chaos Mode is on, and so are its settings', () => {
  const page = CUSTOM_CATEGORIES.find(c => c.key === 'custom.chaos');
  expect(page?.cond).toBeTypeOf('function');
  expect(page!.cond!({ ...DEFAULT_SETTINGS, chaosMode: false })).toBe(false);
  expect(page!.cond!({ ...DEFAULT_SETTINGS, chaosMode: true })).toBe(true);

  const groups = CUSTOM_SECTIONS.filter(s => s.parent === 'custom.chaos').map(s => s.key);
  const onPage = settings.filter(s => s.category === 'custom.chaos' || groups.includes(s.category));
  expect(onPage.length).toBe(CHAOS_EFFECTS.length + CHAOS_EFFECTS.filter(e => 'length' in e).length);
  const allOn = { ...DEFAULT_SETTINGS, ...Object.fromEntries(settings.filter(s => s.type === 'boolean').map(s => [s.key, true])), chaosMode: false };
  for (const s of onPage) {
    expect(s.cond(allOn), `${s.key} must be unavailable while Chaos Mode is off`).toBe(false);
  }
  for (const group of groups) {
    expect(CHAOS_EFFECTS.some(e => e.section === group), `${group} has no effect`).toBe(true);
  }
});

test('Chaos Mode is off by default, every effect on, with its own default length', () => {
  expect((DEFAULT_SETTINGS as any).chaosMode).toBe(false);
  expect((DEFAULT_SETTINGS as any).chaosInterval).toBe(30);
  expect(setting('chaosDuration')).toBeUndefined();
  expect(setting('chaosEffects')).toBeUndefined();
});

test('ChaosConfig in the game fits what the generator writes', () => {
  const header = read('include/combo/chaos.h');
  expect(header).toMatch(/u32 effects\[CHAOS_WORDS\];\s*\/\*[^*]*\*\/\s*u16 interval;\s*\/\*[^*]*\*\/\s*u16 length\[CHAOS_MAX\];/);
  expect(header).toMatch(/#define CHAOS_WORDS\s+\(\(CHAOS_MAX \+ 31\) \/ 32\)/);

  /* The settings file: where the generator puts it and where the module reads it */
  const generator = read('lib/combo/randomizer/custom-chaos.ts');
  const vrom = /#define CHAOS_CONFIG_VROM\s+(0x[0-9a-f]+)/.exec(header)![1];
  expect(generator).toContain(`const CHAOS_CONFIG_VROM = ${vrom};`);
  expect(generator).toContain('const CHAOS_WORDS = Math.ceil(CHAOS_EFFECTS.length / 32);');

  /* The module's overlay type, which tells the generator where it is (CHAOS_INFO_OOT, CHAOS_INFO_MM) */
  const meta = /__meta = \{ \{ (0x[0-9a-f]+) \}/.exec(read('src/common/ovl/actors/Custom_Chaos/chaos.c'))![1];
  expect(generator).toContain(`export const OVL_TYPE_CHAOS = ${meta};`);
  expect(read('src/common/chaos.c')).toMatch(/EXPORT_SYMBOL\(CHAOS_INFO_OOT, gChaosInfo\)[\s\S]*EXPORT_SYMBOL\(CHAOS_INFO_MM, gChaosInfo\)/);
});

test('The generator, the Chaos module and each effect pack agree on the packs', () => {
  const packs = Number(read('include/combo/chaos.h').match(/^#define CHAOS_PACKS\s+(\d+)/m)![1]);
  const generator = read('lib/combo/randomizer/custom-chaos.ts');
  expect(generator, 'CHAOS_PACKS in custom-chaos.ts is the one in chaos.h').toMatch(new RegExp(`const CHAOS_PACKS = ${packs};`));
  expect(generator).toMatch(/OVL_TYPE_CHAOS_PACK = 0x12;/);

  /* Each pack's effects: from kPackFirst[i] to kPackFirst[i + 1], the last one ending at CHAOS_MAX */
  const first = read('src/common/ovl/actors/Custom_Chaos/chaos.c').match(/kPackFirst\[CHAOS_PACKS \+ 1\] = \{([^}]*)\}/)![1].split(',').map(s => s.trim());
  expect(first).toHaveLength(packs + 1);
  expect(first[packs]).toBe('CHAOS_MAX');

  /* The pack's overlay: type 0x12, its number as its id */
  expect(read('src/common/ovl/actors/Custom_Chaos_Fun/fun.c')).toMatch(/OvlInfoMetaActor __meta = \{ \{ 0x12 \}, CHAOS_PACK_FUN, /);
});
