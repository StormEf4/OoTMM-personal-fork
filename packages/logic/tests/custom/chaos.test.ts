/* Fork: Chaos Mode and its Custom > Chaos page (docs/custom/chaos-mode.md) */
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { inflateRawSync } from 'node:zlib';
import { expect, test } from 'vitest';
import type { Settings } from '@ootmm/core';
import { CHAOS_EFFECTS, CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS, DEFAULT_SETTINGS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';
import { packChaosFile } from '../../../generator/lib/build/pack-chaos';
import { chaosPacks } from '../../../generator/lib/combo/randomizer/custom-chaos';

const generatorPath = fileURLToPath(new URL('../../../generator/', import.meta.url));
const read = (path: string) => readFileSync(generatorPath + path, 'utf8');

/* Asked for once, these go on until the scene ends (heard in the emulator, in at least one of the games): a bomb's fuse,
 * the hookshot's chain, a boomerang in the air, an earthquake, a wind... */
const LOOPING_SOUNDS = [
  0x180b, 0x180d, 0x1810, 0x1831, 0x1833, 0x1834, 0x2807, 0x280a, 0x2821, 0x2825, 0x2826, 0x2833, 0x2847, 0x2854, 0x2857, 0x285c,
  0x2863, 0x2867, 0x2876, 0x2886, 0x2898, 0x289a, 0x289d, 0x28b2, 0x28bd, 0x28cd, 0x28d5, 0x389a, 0x38a0, 0x38e1, 0x3911, 0x3912,
  0x3971, 0x3972, 0x3984, 0x5805,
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
 * names are only in the app (CHAOS_EFFECTS), which writes them to the ROM for the module. meta: it is
 * about Chaos Mode itself, on the meta timer */
function moduleEffects() {
  const module = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  return new Map([...module.matchAll(/\[CHAOS_([A-Z0-9_]+)\]\s*=\s*\{\s*([^,{}\[]+),\s*G_[A-Z_]+\s*\}/g)].map(m => [m[1], { timed: m[2].includes('F_TIMED'), meta: m[2].includes('F_META') }]));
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

test('The effects about Chaos Mode itself are the ones on the meta timer', () => {
  const module = moduleEffects();
  for (const effect of CHAOS_EFFECTS)
    expect(module.get(snake(effect.key))!.meta, `${effect.key}: F_META in kChaosEffects exactly when it is in the group custom.chaos.meta`).toBe(effect.section === 'custom.chaos.meta');
  expect(CHAOS_EFFECTS.filter(e => e.section === 'custom.chaos.meta').length).toBeGreaterThan(10);
  expect((DEFAULT_SETTINGS as any).chaosMeta).toBe(true);
  expect((DEFAULT_SETTINGS as any).chaosMetaInterval).toBe(300);
  expect(setting('chaosMetaInterval').cond({ ...DEFAULT_SETTINGS, chaosMode: true, chaosMeta: false })).toBe(false);
  expect(setting('chaosMetaInterval').cond({ ...DEFAULT_SETTINGS, chaosMode: true })).toBe(true);
  expect(setting('chaosMeta').cond({ ...DEFAULT_SETTINGS, chaosMode: false })).toBe(false);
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
  const modules = readdirSync(generatorPath + dir).filter(d => d.startsWith('Custom_Chaos'));
  let loops = 0;
  for (const file of modules.flatMap(d => readdirSync(generatorPath + dir + d).map(f => `${d}/${f}`)).filter(f => /\.(c|h|inc)$/.test(f))) {
    const code = read(dir + file);
    expect(code, `${file}: SFX_LOOP(...) around it`).not.toMatch(/(?<!SFX_LOOP\(|\* )NA_SE_(IT_BOMB_IGNIT|IT_HOOKSHOT_CHAIN|IT_BOOMERANG_FLY|IT_BOMBCHU_MOVE|EV_WIND_TRAP|EV_EARTHQUAKE|EV_GOTO_HEAVEN|PL_SLIP|EV_WATER_WALL_BIG|EV_ROCK_SLIDE|EV_BLOCKSINK|EV_ROLL_STAND|EV_METALGATE_OPEN|EV_WOOD_GEAR|EV_WATER_CONVECTION|EV_SHIP_BELL)\b/);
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
  const names = [...header.matchAll(/^ +K3M_([A-Z_]+),/gm)].map(m => m[1]).filter(n => n !== 'MAX' && !n.startsWith('DL_'));
  const listEnd = [...header.matchAll(/^ +K3M_DL_([A-Z_]+),/gm)].findIndex(m => m[1] === 'END');
  const file = readFileSync(generatorPath + 'data/static/chaos_models.bin');
  /* A row of 32 bytes each, the textures, then the models */
  const texturesAt = names.length * 32;
  const textures = (file.readUInt32BE(0) - texturesAt) / 512;
  expect(textures, 'run scripts/chaos-models.py again').toSatisfy(Number.isInteger);
  names.forEach((name, i) => {
    const row = file.subarray(i * 32, (i + 1) * 32);
    const offset = row.readUInt32BE(0);
    const end = i + 1 < names.length ? file.readUInt32BE((i + 1) * 32) : file.length;
    const list = row.readUInt16BE(6);
    expect(list, `${name}: its display list starts inside it`).toBeLessThan(row.readUInt16BE(4));
    const used = [...row.subarray(26)].filter(t => t);
    used.forEach(t => expect(t, `${name}: a texture that isn't there`).toBeLessThanOrEqual(textures));

    /* What it unpacks to: at least 8 bytes for each vertex, then its display list, whose last byte ends it */
    const raw = inflateRawSync(file.subarray(offset, end));
    expect(raw.length, `${name}: run scripts/chaos-models.py again`).toBe(row.readUInt16BE(24));
    expect(raw.length).toBeGreaterThan(((list - used.length * 512) / 16) * 8);
    expect(raw[raw.length - 1]).toBe(listEnd);
  });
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
  expect(header).toMatch(/u32 effects\[CHAOS_WORDS\];\s*\/\*[^*]*\*\/\s*u16 interval;\s*\/\*[^*]*\*\/\s*u16 metaInterval;\s*\/\*[^*]*\*\/\s*u16 length\[CHAOS_MAX\];/);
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

  /* The module's overlay type, which tells the generator which file it is, and its id: where it has the pack of each effect */
  const meta = /__meta = \{ \{ (0x[0-9a-f]+) \}, \(u32\)kPackOf,/.exec(read('src/common/ovl/actors/Custom_Chaos/chaos.c'))![1];
  expect(generator).toContain(`const OVL_TYPE_CHAOS = ${meta};`);
});

test('The generator puts the files of Chaos Mode where the game reads them', () => {
  const header = read('include/combo/chaos.h');
  const generator = read('lib/combo/randomizer/custom-chaos.ts');
  const inGame = (pattern: RegExp) => Number(pattern.exec(header)![1]);
  const inGenerator = (pattern: RegExp) => Number(pattern.exec(generator)![1]);

  /* The module of each game, then its packs */
  const module = {
    oot: inGame(/#if defined\(GAME_OOT\)\n# define CHAOS_MODULE_VROM\s+(0x[0-9a-f]+)/),
    mm: inGame(/#else\n# define CHAOS_MODULE_VROM\s+(0x[0-9a-f]+)/),
  };
  expect(inGenerator(/CHAOS_MODULE_VROM[^=]*= \{ oot: (0x[0-9a-f]+)/)).toBe(module.oot);
  expect(inGenerator(/CHAOS_MODULE_VROM[^=]*= \{ oot: 0x[0-9a-f]+, mm: (0x[0-9a-f]+)/)).toBe(module.mm);
  const packsAt = inGame(/CHAOS_PACK_VROM\(pack\)\s+\(CHAOS_MODULE_VROM \+ (0x[0-9a-f]+) \+/);
  const packRoom = inGame(/CHAOS_PACK_VROM\(pack\)\s+\(CHAOS_MODULE_VROM \+ 0x[0-9a-f]+ \+ \(pack\) \* (0x[0-9a-f]+)\)/);
  expect(inGenerator(/CHAOS_PACKS_AT = (0x[0-9a-f]+);/)).toBe(packsAt);
  expect(inGenerator(/CHAOS_PACK_ROOM = (0x[0-9a-f]+);/)).toBe(packRoom);

  /* Majora's Mask's are read after Ocarina of Time's */
  expect(inGame(/CHAOS_PACK_OOT_VROM\(pack\)\s+\((0x[0-9a-f]+) \+/)).toBe(module.oot);

  /* The textures and the models */
  const art = inGame(/#define CHAOS_ART_VROM\s+(0x[0-9a-f]+)/);
  const models = inGame(/#define CHAOS_MODELS_VROM\s+(0x[0-9a-f]+)/);
  expect(inGenerator(/CHAOS_ART_VROM = (0x[0-9a-f]+);/)).toBe(art);
  expect(inGenerator(/CHAOS_MODELS_VROM = (0x[0-9a-f]+);/)).toBe(models);

  /* None over another (Chaos Test Mode's picker is one pack more) */
  const packsSize = packsAt + (inGame(/^#define CHAOS_PACKS\s+(\d+)/m) + 1) * packRoom;
  expect(module.oot + packsSize).toBeLessThanOrEqual(module.mm);
  expect(module.mm + packsSize).toBeLessThanOrEqual(art);
  expect(art + readFileSync(generatorPath + 'data/static/chaos_art.bin').length).toBeLessThanOrEqual(models);
});

test('A seed only has the packs of the effects that can be picked', () => {
  const none = Object.fromEntries(CHAOS_EFFECTS.map(e => [chaosToggleKey(e.key), false]));
  const with_ = (more: object) => ({ ...DEFAULT_SETTINGS, chaosMode: true, ...none, ...more }) as Settings;
  /* The packs as if by the tens of the effects' numbers: effects 0 to 9 are the module's own, 10 to 19 in pack 0... */
  const packOf = Uint8Array.from(CHAOS_EFFECTS, (_, i) => i < 10 ? 0xff : Math.min(Math.floor(i / 10) - 1, 66));
  const toggle = (i: number) => chaosToggleKey(CHAOS_EFFECTS[i].key);

  expect(chaosPacks(with_({}), packOf)).toEqual([]);
  expect(chaosPacks(with_({ [toggle(3)]: true }), packOf), 'the module does these itself').toEqual([]);
  expect(chaosPacks(with_({ [toggle(3)]: true, [toggle(55)]: true, [toggle(51)]: true, [toggle(12)]: true }), packOf)).toEqual([0, 4]);
  expect(chaosPacks({ ...DEFAULT_SETTINGS, chaosMode: true } as Settings, packOf)).toEqual([...Array(67).keys()]);
  expect(chaosPacks(with_({ chaosTestMode: true }), packOf), 'Chaos Test Mode runs every effect, and has its own').toEqual([...Array(68).keys()]);

  const other = packOf.map((pack, i) => i === 55 ? 20 : pack);
  expect(chaosPacks(with_({ [toggle(55)]: true }), packOf, other), 'an effect in another pack in the other game: both games get both').toEqual([4, 20]);
});

test("A pack is compressed, and one for Majora's Mask follows Ocarina of Time's", () => {
  /* Something like code: the same words again and again, others in the other game */
  const file = (seed: number) => Uint8Array.from({ length: 64 + 20000 }, (_, i) => i < 64 ? i : (i * i >> 7) ^ (i % 97 === seed ? 0x55 : 0));
  const [oot, mm] = [file(3), file(5)];
  const [packedOot, packedMm] = [packChaosFile(oot), packChaosFile(mm, oot)];
  for (const [packed, raw, dictionary] of [[packedOot, oot, undefined], [packedMm, mm, oot.subarray(64)]] as const) {
    expect(packed.subarray(0, 64), 'the header stays').toEqual(raw.subarray(0, 64));
    expect(Buffer.from(packed).readUInt32BE(64), 'how long it is, first').toBe(20000);
    expect(new Uint8Array(inflateRawSync(packed.subarray(68), { dictionary }))).toEqual(raw.subarray(64));
  }
  expect(packedMm.length).toBeLessThan(packedOot.length);
});

test('A pack that says when Link is drawn through it says so for every effect it draws in the world', () => {
  /* Without wantsLink, drawWorld always runs; with it, what it leaves out is never seen (Base_Wants in base.c) */
  const dir = 'src/common/ovl/actors/';
  let parts = 0;
  for (const file of readdirSync(generatorPath + dir).filter(d => d.startsWith('Custom_Chaos_')).flatMap(d => readdirSync(generatorPath + dir + d).map(f => `${d}/${f}`)).filter(f => f.endsWith('.c'))) {
    const code = read(dir + file);
    const body = (name: string) => code.match(new RegExp(`\\b${name}\\([^;{]*\\)\\n\\{([\\s\\S]*?)\\n\\}`))?.[1] ?? '';
    const effects = (text: string) => text.match(/\bCHAOS_[A-Z0-9_]+\b/g) ?? [];
    /* Each part of the pack answers for itself: a file can have one that turns Link and another that draws */
    for (const [, name, hooks] of code.matchAll(/^const ChaosPart (\w+) = \{([\s\S]*?)\n\};/gm)) {
      const wants = hooks.match(/\.wantsLink\s*= (\w+)/);
      const draws = hooks.match(/\.drawWorld\s*= (\w+)/);
      if (!wants || !draws)
        continue;
      const when = body(wants[1]);
      const said = new Set(effects(when + [...when.matchAll(/\b(\w+)\(/g)].map(m => body(m[1])).join('')));
      /* Hookshot Yank only draws while its chain is out, which is what wantsLink asks */
      const missing = effects(body(draws[1])).filter(e => !said.has(e) && e !== 'CHAOS_HOOKSHOT_YANK');
      expect(missing, `${file}, ${name}: ${wants[1]} doesn't know these`).toEqual([]);
      parts++;
    }
  }
  expect(parts).toBeGreaterThan(10);
});

test('The generator, the Chaos module and each effect pack agree on the packs', () => {
  const header = read('include/combo/chaos.h');
  const packs = Number(header.match(/^#define CHAOS_PACKS\s+(\d+)/m)![1]);
  const generatorTs = read('lib/combo/randomizer/custom-chaos.ts');
  expect(generatorTs, 'CHAOS_PACKS in custom-chaos.ts is the one in chaos.h').toMatch(new RegExp(`const CHAOS_PACKS = ${packs};`));
  expect(generatorTs).toMatch(/OVL_TYPE_CHAOS_PACK = 0x12;/);
  expect(read('src/common/ovl/actors/Custom_Chaos/chaos_pack.h')).toMatch(/#define CHAOS_PACK\(pack, \.\.\.\)[\s\S]*__meta = \{ \{ 0x12 \}, \(pack\),/);

  /* The packs: numbers 0 to CHAOS_PACKS - 1, each with its folder (CHAOS_PACK_X  n  / * Custom_Chaos_X: ...) */
  const defs = [...header.matchAll(/^#define (CHAOS_PACK_[A-Z_]+)\s+(\d+)\s*\/\*\s*(Custom_Chaos_\w+):/gm)].map(m => ({ name: m[1], id: Number(m[2]), dir: m[3] }));
  expect(defs.map(d => d.id).sort((a, b) => a - b)).toEqual([...Array(packs).keys()]);

  /* One more without effects, Chaos Test Mode's picker */
  expect(header).toMatch(/^#define CHAOS_PACK_TEST\s+CHAOS_PACKS\s*\/\*\s*Custom_Chaos_Test:/m);
  expect(generatorTs).toMatch(/const CHAOS_PACK_TEST = CHAOS_PACKS;/);
  expect(read('src/common/ovl/actors/Custom_Chaos_Test/picker.c')).toMatch(/^CHAOS_PACK\(CHAOS_PACK_TEST, &\w+\);/m);

  /* The pack each effect is in (Custom_Chaos/chaos_packs.h, kPackOf in chaos.c): all of them, in order;
   * CHAOS_PACK_NONE for the few the module does itself (Custom_Chaos/base.c, chaos.c) */
  const table = [...read('src/common/ovl/actors/Custom_Chaos/chaos_packs.h').matchAll(/PACK_OF\((CHAOS_[A-Z0-9_]+),\s*(CHAOS_PACK_[A-Z_]+)\)/g)].map(m => ({ effect: m[1], pack: m[2] }));
  const { effects } = headerEffects();
  expect(table.map(t => t.effect), 'chaos_packs.h lists every effect, in order').toEqual(effects.map(e => `CHAOS_${e.name}`));
  const packOf = new Map(table.map(t => [t.effect, t.pack]));
  const chaosC = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  expect(chaosC).toMatch(/kPackOf\[CHAOS_MAX\] = \{\s*#include "chaos_packs.h"\s*\[PACK_BORROWED\] = CHAOS_PACK_DARE_GEAR,\s*\};/);
  expect(read('src/common/ovl/actors/Custom_Chaos/chaos_local.h')).toMatch(/#define CHAOS_PACK_NONE\s+0xff/);

  /* The module's own: named in base.c, or in chaos.c past its table of kinds (kChaosEffects) */
  const moduleCode = read('src/common/ovl/actors/Custom_Chaos/base.c') + chaosC.slice(chaosC.indexOf('\n};', chaosC.indexOf('kChaosEffects[CHAOS_MAX]')));
  for (const t of table.filter(t => t.pack === 'CHAOS_PACK_NONE'))
    expect(moduleCode, `${t.effect} is done in the Chaos module`).toMatch(new RegExp(`\\b${t.effect}\\b`));

  /* An effect another pack does in one game, which has nothing of its own for it (PACK_BORROWED in chaos.c) */
  const borrowed = [...chaosC.matchAll(/#\s*define PACK_BORROWED\s+(CHAOS_[A-Z0-9_]+)/g)].map(m => m[1]);
  expect(borrowed).toHaveLength(2);

  for (const def of defs) {
    const dir = `src/common/ovl/actors/${def.dir}/`;
    const entry = def.dir.replace('Custom_Chaos_', '').toLowerCase() + '.c';
    const files = readdirSync(generatorPath + dir).filter(f => f.endsWith('.c'));
    expect(files, `${def.dir} has its main file`).toContain(entry);

    /* Its overlay has its number: CHAOS_PACK(CHAOS_PACK_X, ...), or in a family (one main file for a few packs) #define FAMILY_PACK CHAOS_PACK_X */
    expect(read(dir + entry), `${def.dir} is pack ${def.name}`).toMatch(new RegExp(`^(CHAOS_PACK\\(${def.name}, &|#\\s*define [A-Z]+_PACK\\s+${def.name}\\n)`, 'm'));

    /* Every effect its files name is listed as in this pack (the module loads that pack for it) */
    const named = new Set<string>();
    for (const file of files.filter(f => f !== entry)) {
      /* (Perfect Pairs starts others, two that make each other worse: a table of them, checked below) */
      const code = read(dir + file).replace(/kPairs\[\]\[2\] = \{[^;]*\};/, '');
      for (const [, effect] of code.matchAll(/\b(CHAOS_[A-Z0-9_]+)\b/g)) {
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

test("Perfect Pairs' effects: main ones, and never the same pair twice", () => {
  const rules = read('src/common/ovl/actors/Custom_Chaos_LoonyMeta/rules.c');
  const pairs = [...rules.match(/kPairs\[\]\[2\] = \{([^;]*)\};/)![1].matchAll(/\{ CHAOS_([A-Z0-9_]+), CHAOS_([A-Z0-9_]+) \}/g)].map(m => [m[1], m[2]]);
  expect(pairs.length).toBeGreaterThan(20);
  const module = moduleEffects();
  for (const effect of pairs.flat())
    expect(module.get(effect), `CHAOS_${effect} is a main effect`).toMatchObject({ meta: false });
  expect(new Set(pairs.map(p => [...p].sort().join())).size).toBe(pairs.length);
});
