import { promises as fs } from 'fs';
import path from 'path';

import { PAYLOAD_LAYOUT } from '../combo/config';

/*
 * Fork: checks the size of the C payloads right after they are built.
 *
 * The limits are the ones `buildPatchfiles` (lib/combo/patch-build/index.ts) enforces when a
 * seed is made: a payload over them makes every seed fail with "Payload too large". Checking at
 * build time makes the app build fail instead, and the log shows how much room is left, so the
 * fork's custom code never ships an app that can't make seeds.
 *
 * Only production builds (the app) fail. Debug builds (pnpm local) are bigger and only warn.
 */
/* Upstream's own limits (PAYLOAD_SIZE in include/combo/defs.h): since the 2026-12 enemy shuffle preview, OoT's
 * payload also gets the audio memory upstream reclaims, so its limit is above 512 KiB. */
const PAYLOAD_LIMITS = {
  oot: PAYLOAD_LAYOUT.oot.maxSize,
  mm: PAYLOAD_LAYOUT.mm.maxSize,
} as const;

export async function checkPayloadSizes(binDir: string, isProd: boolean) {
  const errors: string[] = [];

  for (const [game, limit] of Object.entries(PAYLOAD_LIMITS)) {
    const stat = await fs.stat(path.join(binDir, `${game}_payload.bin`));
    const free = limit - stat.size;
    console.log(`Payload ${game}: ${stat.size} / ${limit} bytes (${free} free)`);
    if (free < 0) {
      errors.push(`Payload too large ${game}: ${stat.size} bytes, limit ${limit} (${-free} over)`);
    }
  }

  if (errors.length) {
    if (isProd) {
      throw new Error(errors.join('\n'));
    }
    for (const e of errors) {
      console.warn(`warning: ${e} (not a production build, so only a warning)`);
    }
  }
}
