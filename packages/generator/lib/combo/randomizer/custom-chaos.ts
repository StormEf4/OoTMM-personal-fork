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
const CHAOS_PACKS = 17;

/* CHAOS_CONFIG_VROM in include/combo/chaos.h */
const CHAOS_CONFIG_VROM = 0xf1600000;

/* CHAOS_NAMES_VROM and CHAOS_NAME_SIZE in include/combo/chaos.h */
const CHAOS_NAMES_VROM = 0xf1700000;
const CHAOS_NAME_SIZE = 24;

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

/* The effects' names, CHAOS_NAME_SIZE bytes each in CHAOS_EFFECTS' order: the
 * module reads one only when it shows it (its list, Chaos Test Mode) */
export function chaosNames(): Uint8Array {
  const names = new Uint8Array(CHAOS_NAME_SIZE * CHAOS_EFFECTS.length);
  CHAOS_EFFECTS.forEach((e, i) => {
    if (!/^[ -~]*$/.test(e.name) || e.name.length >= CHAOS_NAME_SIZE)
      throw new Error(`Chaos effect name "${e.name}": the game shows ${CHAOS_NAME_SIZE - 1} plain characters at most`);
    for (let k = 0; k < e.name.length; ++k)
      names[i * CHAOS_NAME_SIZE + k] = e.name.charCodeAt(k);
  });
  return names;
}

export function patchChaos(settings: Settings, patchfile: Patchfile) {
  if (!settings.chaosMode)
    return;
  patchfile.addNewFile({ name: 'custom/chaos', vrom: CHAOS_CONFIG_VROM, data: chaosConfig(settings), compressed: false });
  patchfile.addNewFile({ name: 'custom/chaos-names', vrom: CHAOS_NAMES_VROM, data: chaosNames(), compressed: false });
}
