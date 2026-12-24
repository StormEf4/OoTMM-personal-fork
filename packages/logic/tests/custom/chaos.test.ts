/* Fork: Chaos Mode and its Custom > Chaos page (docs/custom/chaos-mode.md) */
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { CHAOS_EFFECTS, CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS, DEFAULT_SETTINGS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';

const generator = fileURLToPath(new URL('../../../generator/', import.meta.url));
const read = (path: string) => readFileSync(generator + path, 'utf8');

/* Asked for once, these go on until the scene ends (heard in the emulator, in at least one of the games): a bomb's fuse,
 * the hookshot's chain, a boomerang in the air, an earthquake, a wind... */
const LOOPING_SOUNDS = [
  0x180b, 0x180d, 0x1810, 0x1831, 0x1833, 0x1834, 0x2821, 0x2825, 0x2826, 0x2833, 0x2847, 0x2854, 0x2857, 0x2886, 0x2898, 0x289a,
  0x289d, 0x28b2, 0x28bd, 0x28d5, 0x389a, 0x38a0, 0x38e1, 0x3911, 0x3912, 0x3971, 0x3972, 0x3984, 0x5805,
];

const settings = CUSTOM_SETTINGS as ReadonlyArray<any>;
const setting = (key: string) => settings.find(s => s.key === key);
const snake = (name: string) => name.replace(/([A-Z])/g, '_$1').toUpperCase();

/* The effects as the game numbers them (CHAOS_* in include/combo/chaos.h) */
function headerEffects() {
  const header = read('include/combo/chaos.h');
  const defines = [...header.matchAll(/^#define CHAOS_([A-Z_]+)\s+(\d+)\s*$/gm)].map(m => ({ name: m[1], value: Number(m[2]) }));
  const max = defines.find(d => d.name === 'MAX')!.value;
  /* Not effects: CHAOS_MAX, CHAOS_NAME_SIZE, CHAOS_HINT_SIZE, and the effect packs' count and numbers (each says which
   * Custom_Chaos_ module it is; an effect may still be named PACK_..., like Pack Tactics) */
  const packs = new Set([...header.matchAll(/^#define CHAOS_(PACK_[A-Z_]+)\s+\d+\s*\/\*\s*Custom_Chaos_/gm)].map(m => m[1]));
  const effects = defines.filter(d => !/^(MAX|PACKS|NAME_SIZE|HINT_SIZE)$/.test(d.name) && !packs.has(d.name)).sort((a, b) => a.value - b.value);
  return { max, effects };
}

/* The effects' kinds in the module (kChaosEffects in Custom_Chaos/chaos.c: { flags, group }). Their
 * names are only in the app (CHAOS_EFFECTS), which writes them to the ROM for the module */
function moduleEffects() {
  const module = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  return new Map([...module.matchAll(/\[CHAOS_([A-Z0-9_]+)\]\s*=\s*\{\s*([^,{}\[]+),\s*G_[A-Z_]+\s*\}/g)].map(m => [m[1], { timed: m[2].includes('F_TIMED') }]));
}

test('The app and the game number the chaos effects the same way', () => {
  const { max, effects } = headerEffects();
  expect(effects.map(e => e.value)).toEqual([...Array(max).keys()]);
  expect(max, 'ChaosSlot.effect, lastEffect and history are a u16, 0xffff (CHAOS_NONE) meaning none').toBeLessThan(0xffff);
  expect(CHAOS_EFFECTS.map(e => snake(e.key)), 'CHAOS_EFFECTS in core/src/settings/custom.ts must list every CHAOS_* of chaos.h, in its order').toEqual(effects.map(e => e.name));
  expect(read('lib/combo/randomizer/custom-chaos.ts')).toMatch(/import \{[^}]*CHAOS_EFFECTS[^}]*\} from '@ootmm\/core'/);
});

test('Every chaos effect has the same kind in the app and the module, and a name the game can show', () => {
  const module = moduleEffects();
  expect(module.size, 'kChaosEffects has one { flags, group } entry per effect').toBe(CHAOS_EFFECTS.length);
  for (const effect of CHAOS_EFFECTS) {
    const entry = module.get(snake(effect.key));
    expect(entry, `CHAOS_${snake(effect.key)} has no entry in kChaosEffects`).toBeDefined();
    expect(entry!.timed, `${effect.key}: an effect has a length on the Chaos page exactly when the game makes it last (F_TIMED)`).toBe('length' in effect);
    expect(effect.name, `${effect.key}: plain characters only, at most 23 (CHAOS_NAME_SIZE)`).toMatch(/^[ -~]{1,23}$/);
  }
});

test('Every hint fits next to its effect, with icons the game has', () => {
  const icons = [...read('lib/combo/randomizer/custom-chaos.ts').match(/CHAOS_HINT_ICONS[^{]*\{([^}]*)\}/)![1].matchAll(/(\w+): 0x/g)].map(m => m[1]);
  for (const effect of CHAOS_EFFECTS) {
    if (!('hint' in effect))
      continue;
    const used = [...effect.hint.matchAll(/\{(\w+)\}/g)].map(m => m[1]);
    expect(icons, `${effect.key}: ${effect.hint}`).toEqual(expect.arrayContaining(used));
    expect(effect.hint.replace(/\{\w+\}/g, '*'), `${effect.key}: at most 15 characters (CHAOS_HINT_SIZE)`).toMatch(/^[ -z]{1,15}$/);
  }
  expect((DEFAULT_SETTINGS as any).chaosHints).toBe(true);
});

test('Every sound an effect starts with is in the names file once, for an effect there is', () => {
  const table = read('lib/combo/randomizer/custom-chaos.ts').match(/const CHAOS_SOUNDS[^=]*= \[([\s\S]*?)\n\];/)![1];
  const rows = [...table.matchAll(/\[(0x[0-9a-f]+), \[([^\]]*)\]\]/g)].map(m => ({ sound: Number(m[1]), keys: [...m[2].matchAll(/'(\w+)'/g)].map(k => k[1]) }));
  expect(rows.length).toBe(table.match(/^ {2}\[/gm)!.length);
  expect(new Set(rows.map(r => r.sound)).size, 'one row for each sound').toBe(rows.length);
  const keys = rows.flatMap(r => r.keys);
  expect(new Set(keys).size, 'an effect starts with one sound').toBe(keys.length);
  expect(CHAOS_EFFECTS.map(e => e.key as string)).toEqual(expect.arrayContaining(keys));
  for (const loop of LOOPING_SOUNDS)
    expect(rows.map(r => r.sound)).not.toContain(loop);
  expect((DEFAULT_SETTINGS as any).chaosSounds).toBe(true);
  expect(setting('chaosSounds').confvar, 'the sounds are in the names file, no flag in the game').toBe(false);
});

test('A sound that never stops by itself is only asked for frame by frame', () => {
  /* SFX_LOOP takes the bit off its number that makes the game play it to its end, which these don't have */
  const dir = 'src/common/ovl/actors/';
  const modules = readdirSync(generator + dir).filter(d => d.startsWith('Custom_Chaos'));
  let loops = 0;
  for (const file of modules.flatMap(d => readdirSync(generator + dir + d).map(f => `${d}/${f}`)).filter(f => /\.(c|h|inc)$/.test(f))) {
    const code = read(dir + file);
    expect(code, `${file}: SFX_LOOP(...) around it`).not.toMatch(/(?<!SFX_LOOP\(|\* )NA_SE_(IT_BOMB_IGNIT|IT_HOOKSHOT_CHAIN|IT_BOOMERANG_FLY|IT_BOMBCHU_MOVE|EV_WIND_TRAP|EV_EARTHQUAKE|EV_GOTO_HEAVEN|PL_SLIP)\b/);
    for (const m of code.matchAll(/(SFX_LOOP\()?\b(0x[0-9a-f]{4})\b/gi)) {
      if (LOOPING_SOUNDS.includes(Number(m[2])) && /sfx|sound/i.test(code.slice(code.lastIndexOf('\n', m.index) + 1, m.index))) {
        expect(m[1], `${file}: ${m[2]} never stops, SFX_LOOP(${m[2]}) does`).toBe('SFX_LOOP(');
        loops++;
      }
    }
  }
  expect(loops).toBeGreaterThan(5);
});

test('Every group of effects has its icon, one the game has', () => {
  const table = read('lib/combo/randomizer/custom-chaos.ts').match(/CHAOS_GLYPHS[^{]*\{([^}]*)\}/)![1];
  const glyphs = new Map([...table.matchAll(/(\w+): (\d+)/g)].map(m => [m[1], Number(m[2])]));
  const names = [...read('src/common/ovl/actors/Custom_Chaos/chaos_lib.h').match(/GLYPH_SWIRL,[^}]*GLYPH_MAX/)![0].matchAll(/GLYPH_[A-Z]+/g)];
  for (const effect of CHAOS_EFFECTS)
    expect(glyphs.get(effect.section.split('.')[2]), `${effect.section}: no icon in CHAOS_GLYPHS`).toBeLessThan(names.length - 1);
});

test('The models in the ROM file are the ones the game asks for', () => {
  const header = read('src/common/ovl/actors/Custom_Chaos/chaos_models.h');
  const names = [...header.matchAll(/^ +K3M_([A-Z_]+),/gm)].map(m => m[1]).filter(n => n !== 'MAX');
  const file = readFileSync(generator + 'data/static/chaos_models.bin');
  let end = names.length * 24;
  names.forEach((name, i) => {
    const offset = file.readUInt32BE(i * 24);
    const size = file.readUInt16BE(i * 24 + 4);
    expect(offset, `${name}: run scripts/chaos-models.py again`).toBe((end + 15) & ~15);
    expect(file.readUInt16BE(i * 24 + 6), `${name}: its display list starts inside it`).toBeLessThan(size);
    end = offset + size;
  });
  expect(file.length).toBe(end);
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

  /* The names file */
  const namesVrom = /#define CHAOS_NAMES_VROM\s+(0x[0-9a-f]+)/.exec(header)![1];
  const nameSize = /#define CHAOS_NAME_SIZE\s+(\d+)/.exec(header)![1];
  expect(generator).toContain(`const CHAOS_NAMES_VROM = ${namesVrom};`);
  expect(generator).toContain(`const CHAOS_NAME_SIZE = ${nameSize};`);
  const hintSize = /#define CHAOS_HINT_SIZE\s+(\d+)/.exec(header)![1];
  expect(generator).toContain(`const CHAOS_HINT_SIZE = ${hintSize};`);

  /* The module's overlay type, which tells the generator where it is (CHAOS_INFO_OOT, CHAOS_INFO_MM) */
  const meta = /__meta = \{ \{ (0x[0-9a-f]+) \}/.exec(read('src/common/ovl/actors/Custom_Chaos/chaos.c'))![1];
  expect(generator).toContain(`export const OVL_TYPE_CHAOS = ${meta};`);
  expect(read('src/common/chaos.c')).toMatch(/EXPORT_SYMBOL\(CHAOS_INFO_OOT, gChaosInfo\)[\s\S]*EXPORT_SYMBOL\(CHAOS_INFO_MM, gChaosInfo\)/);
});

test('The generator, the Chaos module and each effect pack agree on the packs', () => {
  const header = read('include/combo/chaos.h');
  const packs = Number(header.match(/^#define CHAOS_PACKS\s+(\d+)/m)![1]);
  const generatorTs = read('lib/combo/randomizer/custom-chaos.ts');
  expect(generatorTs, 'CHAOS_PACKS in custom-chaos.ts is the one in chaos.h').toMatch(new RegExp(`const CHAOS_PACKS = ${packs};`));
  expect(generatorTs).toMatch(/OVL_TYPE_CHAOS_PACK = 0x12;/);

  /* The packs: numbers 0 to CHAOS_PACKS - 1, each with its folder (CHAOS_PACK_X  n  / * Custom_Chaos_X: ...) */
  const defs = [...header.matchAll(/^#define (CHAOS_PACK_[A-Z_]+)\s+(\d+)\s*\/\*\s*(Custom_Chaos_\w+):/gm)].map(m => ({ name: m[1], id: Number(m[2]), dir: m[3] }));
  expect(defs.map(d => d.id).sort((a, b) => a - b)).toEqual([...Array(packs).keys()]);

  /* The pack each effect is in (Custom_Chaos/chaos_packs.h, kPackOf in chaos.c): all of them, in order;
   * CHAOS_PACK_NONE for the few the module does itself (Custom_Chaos/base.c, chaos.c) */
  const table = [...read('src/common/ovl/actors/Custom_Chaos/chaos_packs.h').matchAll(/PACK_OF\((CHAOS_[A-Z0-9_]+),\s*(CHAOS_PACK_[A-Z_]+)\)/g)].map(m => ({ effect: m[1], pack: m[2] }));
  const { effects } = headerEffects();
  expect(table.map(t => t.effect), 'chaos_packs.h lists every effect, in order').toEqual(effects.map(e => `CHAOS_${e.name}`));
  const packOf = new Map(table.map(t => [t.effect, t.pack]));
  const chaosC = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  expect(chaosC).toMatch(/kPackOf\[CHAOS_MAX\] = \{\s*#include "chaos_packs.h"/);
  expect(read('src/common/ovl/actors/Custom_Chaos/chaos_local.h')).toMatch(/#define CHAOS_PACK_NONE\s+0xff/);

  /* The module's own: named in base.c, or in chaos.c past its table of kinds (kChaosEffects) */
  const moduleCode = read('src/common/ovl/actors/Custom_Chaos/base.c') + chaosC.slice(chaosC.indexOf('\n};', chaosC.indexOf('kChaosEffects[CHAOS_MAX]')));
  for (const t of table.filter(t => t.pack === 'CHAOS_PACK_NONE'))
    expect(moduleCode, `${t.effect} is done in the Chaos module`).toMatch(new RegExp(`\\b${t.effect}\\b`));

  /* An effect another pack does in one game, which has nothing of its own for it (PACK_BORROWED in chaos.c) */
  const borrowed = [...chaosC.matchAll(/#\s*define PACK_BORROWED\s+(CHAOS_[A-Z0-9_]+)/g)].map(m => m[1]);
  expect(borrowed).toHaveLength(2);
  expect(chaosC).toMatch(/if \(effect == PACK_BORROWED\)\s*return CHAOS_PACK_DARE_GEAR;/);

  for (const def of defs) {
    const dir = `src/common/ovl/actors/${def.dir}/`;
    const entry = def.dir.replace('Custom_Chaos_', '').toLowerCase() + '.c';
    const files = readdirSync(generator + dir).filter(f => f.endsWith('.c'));
    expect(files, `${def.dir} has its main file`).toContain(entry);

    /* Its overlay: type 0x12, its number as its id */
    expect(read(dir + entry), `${def.dir} is pack ${def.name}`).toMatch(new RegExp(`#\\s*define [A-Z]+_PACK\\s+${def.name}\\n`));

    /* Every effect its files name is listed as in this pack (the module loads that pack for it) */
    const named = new Set<string>();
    for (const file of files.filter(f => f !== entry)) {
      for (const [, effect] of read(dir + file).matchAll(/\b(CHAOS_[A-Z0-9_]+)\b/g)) {
        named.add(effect);
        if (!packOf.has(effect) || (def.name === 'CHAOS_PACK_DARE_GEAR' && file === 'crossover.c' && borrowed.includes(effect)))
          continue;
        expect(packOf.get(effect), `${effect} is done in ${def.dir}/${file}`).toBe(def.name);
      }
    }

    /* And every effect listed as in this pack is done there (one named nowhere does nothing) */
    for (const t of table.filter(t => t.pack === def.name))
      expect(named.has(t.effect), `${t.effect} is listed in ${def.dir} but none of its files names it`).toBe(true);
  }
});
