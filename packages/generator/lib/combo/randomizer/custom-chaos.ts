/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode", and the Custom > Chaos
 * page with a switch and a length for each effect).
 *
 * The game reads the interval, which effects it can pick and how long each
 * one lasts from CHAOS_CONFIG (ChaosConfig in include/combo/chaos.h). The
 * effects run in the Versus module (src/common/ovl/actors/Custom_Pranks/chaos.c).
 * See docs/custom/chaos-mode.md.
 */
import type { Settings } from '@ootmm/core';
import { CHAOS_EFFECTS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';

import { Patchfile } from '../patch-build/patchfile';
import { bufWriteU16BE, bufWriteU32BE } from '../util/buffer';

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

export function patchChaos(settings: Settings, patchfile: Patchfile) {
  if (!settings.chaosMode)
    return;

  const enabled = chaosEffects(settings);
  const masks = [0, 0];
  CHAOS_EFFECTS.forEach((e, i) => { if (enabled.includes(e.key)) masks[i >> 5] |= (1 << (i & 31)); });

  /* ChaosConfig: effects[2], interval, length[CHAOS_MAX] */
  const config = new Uint8Array(10 + 2 * CHAOS_EFFECTS.length);
  bufWriteU32BE(config, 0, masks[0] >>> 0);
  bufWriteU32BE(config, 4, masks[1] >>> 0);
  bufWriteU16BE(config, 8, settings.chaosInterval);
  CHAOS_EFFECTS.forEach((e, i) => bufWriteU16BE(config, 10 + 2 * i, chaosLength(settings, e.key)));
  patchfile.addSymbolPatch('CHAOS_CONFIG', config);
}
