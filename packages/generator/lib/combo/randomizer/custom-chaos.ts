/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode", and the Custom > Chaos
 * page with a switch and a length for each effect).
 *
 * The effects run in their own module (src/common/ovl/actors/Custom_Chaos/),
 * which the payload loads in seeds with Chaos Mode on: patchChaosModule tells
 * the payload where it is (ChaosInfo in include/combo/chaos.h). The interval,
 * which effects can be picked and how long each one lasts are a file in the
 * ROM (ChaosConfig, at CHAOS_CONFIG_VROM), read by the module.
 * See docs/custom/chaos-mode.md.
 */
import type { Settings } from '@ootmm/core';
import { CHAOS_EFFECTS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';

import type { Game } from '@ootmm/data';
import { Patchfile } from '../patch-build/patchfile';
import { bufWriteU16BE, bufWriteU32BE } from '../util/buffer';

/* The module's overlay type (__meta in Custom_Chaos/chaos.c) */
export const OVL_TYPE_CHAOS = 0x11;

/* The effect packs' overlay type (__meta in Custom_Chaos_<Name>/), their id being their number */
export const OVL_TYPE_CHAOS_PACK = 0x12;

/* CHAOS_PACKS in include/combo/chaos.h: room for that many in the payload (gChaosPacks) */
const CHAOS_PACKS = 27;

/* CHAOS_CONFIG_VROM in include/combo/chaos.h */
const CHAOS_CONFIG_VROM = 0xf1600000;

/* CHAOS_NAMES_VROM, CHAOS_NAME_SIZE and CHAOS_HINT_SIZE in include/combo/chaos.h */
const CHAOS_NAMES_VROM = 0xf1700000;
const CHAOS_NAME_SIZE = 24;
const CHAOS_HINT_SIZE = 16;

/* What each {name} in an effect's hint is in the game: a button icon of its font
 * (ART_A... in Custom_Chaos/chaos_lib.h), a badge (CHAOS_HINT_BADGE) or the stick */
const CHAOS_HINT_ICONS: Record<string, number> = {
  A: 0x01, B: 0x02, C: 0x03, L: 0x04, R: 0x05, Z: 0x06, CU: 0x07, CD: 0x08, CL: 0x09, CR: 0x0e,
  heart: 0x10, rupee: 0x11, star: 0x12, skull: 0x13, pad: 0x14,
};

/* CHAOS_WORDS in include/combo/chaos.h: one bit per effect */
const CHAOS_WORDS = Math.ceil(CHAOS_EFFECTS.length / 32);

/* The effects the settings allow (keys of CHAOS_EFFECTS, in its order) */
export function chaosEffects(settings: Settings): string[] {
  return CHAOS_EFFECTS.filter(e => (settings as any)[chaosToggleKey(e.key)]).map(e => e.key);
}

/* How long an effect lasts, in seconds (0: it happens once) */
export function chaosLength(settings: Settings, key: string): number {
  const effect = CHAOS_EFFECTS.find(e => e.key === key);
  if (!effect || !('length' in effect))
    return 0;
  const value = Number((settings as any)[chaosLengthKey(effect.key)] ?? effect.length);
  return Math.max(1, Math.min(600, Math.round(value) || effect.length));
}

/* Where the module is: vromStart, vromEnd, vramStart, vramEnd and its ChaosApi (ChaosInfo) */
export function patchChaosModule(patchfile: Patchfile, game: Game, addrs: [number, number, number, number, number]) {
  const info = new Uint8Array(20);
  addrs.forEach((x, i) => bufWriteU32BE(info, i * 4, x));
  patchfile.addSymbolPatch(`CHAOS_INFO_${game.toUpperCase()}`, info);
}

/* Where the effect packs are (gChaosPacks): for each, vromStart, vromEnd, vramStart, vramEnd and its ChaosPackApi */
export function patchChaosPacks(patchfile: Patchfile, game: Game, packs: Map<number, [number, number, number, number, number]>) {
  const info = new Uint8Array(20 * CHAOS_PACKS);
  for (const [id, addrs] of packs) {
    if (id >= CHAOS_PACKS)
      throw new Error(`Chaos effect pack ${id} has no room in gChaosPacks (CHAOS_PACKS)`);
    addrs.forEach((x, i) => bufWriteU32BE(info, id * 20 + i * 4, x));
  }
  /* A pack missing from the build would leave its effects doing nothing */
  for (let id = 0; id < CHAOS_PACKS; ++id) {
    if (!packs.has(id))
      throw new Error(`Chaos effect pack ${id} is missing from the ${game} overlays`);
  }
  patchfile.addSymbolPatch(`CHAOS_PACKS_${game.toUpperCase()}`, info);
}

/* ChaosConfig: effects[CHAOS_WORDS], interval, length[CHAOS_MAX], padded to the struct's size */
export function chaosConfig(settings: Settings): Uint8Array {
  const enabled = chaosEffects(settings);
  const masks = new Array<number>(CHAOS_WORDS).fill(0);
  CHAOS_EFFECTS.forEach((e, i) => { if (enabled.includes(e.key)) masks[i >> 5] |= (1 << (i & 31)); });

  const lengths = 4 * CHAOS_WORDS + 2;
  const size = (lengths + 2 * CHAOS_EFFECTS.length + 3) & ~3;
  const config = new Uint8Array(size);
  masks.forEach((m, i) => bufWriteU32BE(config, 4 * i, m >>> 0));
  bufWriteU16BE(config, 4 * CHAOS_WORDS, settings.chaosInterval);
  CHAOS_EFFECTS.forEach((e, i) => bufWriteU16BE(config, lengths + 2 * i, chaosLength(settings, e.key)));
  return config;
}

/* What kind of effect it is, shown as a small icon before its name: the GLYPH_* of
 * Custom_Chaos/chaos_lib.h for each group of the Chaos page */
const CHAOS_GLYPHS: Record<string, number> = {
  meta: 0,
  link: 1, movement: 1, antics: 1,
  look: 2, dressup: 2, people: 2,
  screen: 3, camera: 3, cutscenes: 3,
  combat: 4, gear: 4,
  traps: 5, spawns: 5, world: 5, props: 5, objects: 5,
  weather: 6,
  time: 7,
  fakes: 8, gags: 8, text: 8, memes: 8,
  games: 9,
  controls: 10,
  health: 12,
  enemies: 13, dares: 13, challenges: 13,
  borrowed: 14, lucky: 14,
};

/* An effect's hint, as the game reads it */
export function chaosHint(hint: string): number[] {
  if (!/^(\{\w+\}|[ -z])*$/.test(hint))
    throw new Error(`Chaos hint "${hint}": plain characters and {icons} only`);
  const bytes = (hint.match(/\{\w+\}|./g) ?? []).map(c => c.length > 1 ? CHAOS_HINT_ICONS[c.slice(1, -1)] : c.charCodeAt(0));
  if (bytes.some(b => b === undefined) || bytes.length >= CHAOS_HINT_SIZE)
    throw new Error(`Chaos hint "${hint}": an icon the game doesn't have, or over ${CHAOS_HINT_SIZE - 1} characters`);
  return bytes;
}

/* The effects' names, CHAOS_NAME_SIZE bytes each in CHAOS_EFFECTS' order, each with its hint after
 * it (CHAOS_HINT_SIZE), whose last byte is its icon: the module reads one only when it shows it (its list, Chaos Test Mode) */
export function chaosNames(settings: Settings): Uint8Array {
  const size = CHAOS_NAME_SIZE + CHAOS_HINT_SIZE;
  const names = new Uint8Array(size * CHAOS_EFFECTS.length);
  CHAOS_EFFECTS.forEach((e, i) => {
    if (!/^[ -~]*$/.test(e.name) || e.name.length >= CHAOS_NAME_SIZE)
      throw new Error(`Chaos effect name "${e.name}": the game shows ${CHAOS_NAME_SIZE - 1} plain characters at most`);
    for (let k = 0; k < e.name.length; ++k)
      names[i * size + k] = e.name.charCodeAt(k);
    if (settings.chaosHints && 'hint' in e)
      names.set(chaosHint(e.hint), i * size + CHAOS_NAME_SIZE);
    /* The last byte, past any hint */
    const glyph = CHAOS_GLYPHS[e.section.split('.')[2]];
    if (glyph === undefined)
      throw new Error(`Chaos effect group "${e.section}": no icon for it`);
    names[(i + 1) * size - 1] = glyph;
  });
  return names;
}

export function patchChaos(settings: Settings, patchfile: Patchfile) {
  if (!settings.chaosMode)
    return;
  patchfile.addNewFile({ name: 'custom/chaos', vrom: CHAOS_CONFIG_VROM, data: chaosConfig(settings), compressed: false });
  patchfile.addNewFile({ name: 'custom/chaos-names', vrom: CHAOS_NAMES_VROM, data: chaosNames(settings), compressed: false });
}
