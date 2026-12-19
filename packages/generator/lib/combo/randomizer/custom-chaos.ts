/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode").
 *
 * The game reads the interval, the duration and which effects it can pick
 * from CHAOS_CONFIG (ChaosConfig in include/combo/chaos.h). The effects run
 * in the Versus module (src/common/ovl/actors/Custom_Pranks/chaos.c).
 * See docs/custom/chaos-mode.md.
 */
import type { Settings } from '@ootmm/core';

import { Patchfile } from '../patch-build/patchfile';
import { bufWriteU16BE, bufWriteU32BE } from '../util/buffer';

/* Same order as CHAOS_* in include/combo/chaos.h: only add at the end */
export const CHAOS_EFFECTS = [
  'reverseControls', 'mirrorControls', 'drunkControls', 'noB', 'noZ', 'phantomButtons',
  'moonGravity', 'heavyGravity', 'galeForce', 'giantLink', 'tinyLink', 'paperLink', 'invincible',
  'disco', 'lightsOut', 'fog', 'fisheye', 'tunnelVision', 'upsideDown', 'drunkCamera', 'noHud',
  'heyListen', 'lowHealthAlarm', 'overdrive',
  'iceTrap', 'shock', 'fire', 'knockback', 'antiMagic', 'bombRain', 'ambush', 'rupeeRain', 'rupeeTax',
  'fullHeal', 'ouch', 'doubleTrouble',
] as const;

type SetValue = { type: string, values?: readonly string[], set?: readonly string[] };

export function chaosEffects(settings: Settings): string[] {
  const value = (settings as any).chaosEffects as SetValue | undefined;
  switch (value?.type) {
  case 'none':
    return [];
  case 'specific':
    return CHAOS_EFFECTS.filter(e => value.values?.includes(e));
  case 'random-mixed':
    return CHAOS_EFFECTS.filter(e => value.set?.includes(e));
  default:
    return [...CHAOS_EFFECTS];
  }
}

export function patchChaos(settings: Settings, patchfile: Patchfile) {
  if (!settings.chaosMode)
    return;

  const enabled = chaosEffects(settings);
  const masks = [0, 0];
  CHAOS_EFFECTS.forEach((e, i) => { if (enabled.includes(e)) masks[i >> 5] |= (1 << (i & 31)); });

  const config = new Uint8Array(12); /* ChaosConfig */
  bufWriteU16BE(config, 0, settings.chaosInterval);
  bufWriteU16BE(config, 2, settings.chaosDuration);
  bufWriteU32BE(config, 4, masks[0] >>> 0);
  bufWriteU32BE(config, 8, masks[1] >>> 0);
  patchfile.addSymbolPatch('CHAOS_CONFIG', config);
}
