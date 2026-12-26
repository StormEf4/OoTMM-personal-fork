/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode", and the Custom > Chaos
 * page with a switch and a length for each effect).
 *
 * The effects run in their own module (src/common/ovl/actors/Custom_Chaos/),
 * which the payload loads, and in effect packs that the module loads. They,
 * and the pictures and models they draw, are files that only a seed with
 * Chaos Mode has (addChaosModules), where include/combo/chaos.h says. The
 * interval, which effects can be picked and how long each one lasts are a
 * file too (ChaosConfig, at CHAOS_CONFIG_VROM), read by the module.
 * See docs/custom/chaos-mode.md.
 */
import type { Settings } from '@ootmm/core';
import { CHAOS_EFFECTS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';
import { GAMES } from '@ootmm/data';
import type { Game } from '@ootmm/data';

import { FileResolver } from '../file-resolver';
import { Patchfile } from '../patch-build/patchfile';
import { bufReadU16BE, bufReadU32BE, bufWriteU16BE, bufWriteU32BE } from '../util/buffer';

/* The module's type (__meta in Custom_Chaos/chaos.c), its id being where its list of each effect's pack is (kPackOf) */
const OVL_TYPE_CHAOS = 0x11;

/* The effect packs' type (CHAOS_PACK in Custom_Chaos/chaos_pack.h), their id being their number */
const OVL_TYPE_CHAOS_PACK = 0x12;

/* CHAOS_PACKS in include/combo/chaos.h, and CHAOS_PACK_NONE in Custom_Chaos/chaos_local.h: an effect the module does itself */
const CHAOS_PACKS = 39;
const CHAOS_PACK_NONE = 0xff;

/* CHAOS_PACK_TEST in include/combo/chaos.h: Chaos Test Mode's picker */
const CHAOS_PACK_TEST = CHAOS_PACKS;

/* CHAOS_MODULE_VROM in include/combo/chaos.h, and how far from it the packs are (CHAOS_PACK_VROM), each this far from the last */
const CHAOS_MODULE_VROM: Record<Game, number> = { oot: 0xf1800000, mm: 0xf1a00000 };
const CHAOS_PACKS_AT = 0x20000;
const CHAOS_PACK_ROOM = 0x8000;

/* CHAOS_ART_VROM and CHAOS_MODELS_VROM in include/combo/chaos.h, and how far from it the models are (CHAOS_MODEL_VROM) */
const CHAOS_ART_VROM = 0xf1c00000;
const CHAOS_MODELS_VROM = 0xf1d00000;
const CHAOS_MODELS_AT = 0x10000;
const CHAOS_MODEL_ROOM = 0x8000;

/* K3ModelInfo in Custom_Chaos/chaos_3d.inc */
const CHAOS_MODEL_INFO_SIZE = 24;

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

/* The packs a seed needs, by number: those with an effect that can be picked. Chaos Test Mode runs any effect, and has
 * its picker in one more. packOf: the pack each effect is in, which is not always the same in both games */
export function chaosPacks(settings: Settings, packOf: Uint8Array): number[] {
  const enabled = new Set(chaosEffects(settings));
  const packs = CHAOS_EFFECTS.map((e, i) => settings.chaosTestMode || enabled.has(e.key) ? packOf[i] : CHAOS_PACK_NONE);
  if (settings.chaosTestMode)
    packs.push(CHAOS_PACK_TEST);
  return [...new Set(packs)].filter(pack => pack !== CHAOS_PACK_NONE).sort((a, b) => a - b);
}

/* A game's module and the effect packs the settings need. The build makes each one a file (packages/tools/src/zovlc.c):
 * where it was linked, then its type and id, 64 bytes in all, and what goes in the ROM */
async function addChaosCode(settings: Settings, patchfile: Patchfile, fileResolver: FileResolver, game: Game) {
  const names = await fileResolver.glob(new RegExp(`^ovl/${game}/.+\\.zovlc$`));
  const modules = await Promise.all(names.map(async name => {
    const raw = await fileResolver.fetch(name);
    return { name, vram: bufReadU32BE(raw, 0x00), type: bufReadU32BE(raw, 0x08), id: bufReadU32BE(raw, 0x0c), data: raw.subarray(64) };
  }));
  const add = (file: { name: string, data: Uint8Array } | undefined, what: string, vrom: number, room: number) => {
    if (!file)
      throw new Error(`${what} is missing from the ${game} overlays`);
    if (file.data.length > room)
      throw new Error(`${file.name} is over the ${room} bytes that include/combo/chaos.h keeps for it`);
    patchfile.addNewFile({ name: file.name, vrom, data: file.data, compressed: true });
  };

  const core = modules.find(m => m.type === OVL_TYPE_CHAOS);
  add(core, 'The Chaos module', CHAOS_MODULE_VROM[game], CHAOS_PACKS_AT);
  const packOf = core!.data.subarray(core!.id - core!.vram, core!.id - core!.vram + CHAOS_EFFECTS.length);
  for (const pack of chaosPacks(settings, packOf)) {
    add(modules.find(m => m.type === OVL_TYPE_CHAOS_PACK && m.id === pack), `Chaos Mode's pack ${pack}`,
      CHAOS_MODULE_VROM[game] + CHAOS_PACKS_AT + pack * CHAOS_PACK_ROOM, CHAOS_PACK_ROOM);
  }
}

/* Everything the effects need in the ROM, in seeds with Chaos Mode on */
export async function addChaosModules(settings: Settings, patchfile: Patchfile, fileResolver: FileResolver) {
  if (!settings.chaosMode)
    return;
  for (const game of GAMES)
    await addChaosCode(settings, patchfile, fileResolver, game);

  /* The little textures (scripts/chaos-art.py), which the module reads one at a time */
  const art = await fileResolver.fetch('chaos_art.bin');
  patchfile.addNewFile({ name: 'custom/chaos-art', vrom: CHAOS_ART_VROM, data: art, compressed: false });

  /* The models (scripts/chaos-models.py): the list of them, which the module reads a row at a time, and each one on its
   * own, read whole when it is first drawn. A row starts with where the model is in their file (u32) and its size (u16) */
  const models = await fileResolver.fetch('chaos_models.bin');
  const listSize = bufReadU32BE(models, 0);
  patchfile.addNewFile({ name: 'custom/chaos-models', vrom: CHAOS_MODELS_VROM, data: models.subarray(0, listSize), compressed: false });
  for (let i = 0; (i + 1) * CHAOS_MODEL_INFO_SIZE <= listSize; ++i) {
    const offset = bufReadU32BE(models, i * CHAOS_MODEL_INFO_SIZE);
    const size = bufReadU16BE(models, i * CHAOS_MODEL_INFO_SIZE + 4);
    if (size > CHAOS_MODEL_ROOM)
      throw new Error(`Chaos model ${i} is over ${CHAOS_MODEL_ROOM} bytes`);
    patchfile.addNewFile({
      name: `custom/chaos-models/${i}`, vrom: CHAOS_MODELS_VROM + CHAOS_MODELS_AT + i * CHAOS_MODEL_ROOM,
      data: models.subarray(offset, offset + size), compressed: true,
    });
  }
}

/* ChaosConfig: effects[CHAOS_WORDS], interval, metaInterval, length[CHAOS_MAX], padded to the struct's size */
export function chaosConfig(settings: Settings): Uint8Array {
  const enabled = chaosEffects(settings);
  const masks = new Array<number>(CHAOS_WORDS).fill(0);
  CHAOS_EFFECTS.forEach((e, i) => { if (enabled.includes(e.key)) masks[i >> 5] |= (1 << (i & 31)); });

  const lengths = 4 * CHAOS_WORDS + 4;
  const size = (lengths + 2 * CHAOS_EFFECTS.length + 3) & ~3;
  const config = new Uint8Array(size);
  masks.forEach((m, i) => bufWriteU32BE(config, 4 * i, m >>> 0));
  bufWriteU16BE(config, 4 * CHAOS_WORDS, settings.chaosInterval);
  bufWriteU16BE(config, 4 * CHAOS_WORDS + 2, settings.chaosMeta ? settings.chaosMetaInterval : 0);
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

/* What an effect that would start in silence starts with (Chaos Sounds): a sound of the game's, the same number in both
 * games (its name in their decompilations, NA_SE_...), and the effects that play it. One that plays once, never one that
 * the game repeats by itself. 0x6800 to 0x681f are Link's voice: said in the one he has (child, adult, or his form) */
const CHAOS_SOUNDS: [number, string[]][] = [
  [0x1801, ['dodgeMaster', 'paperPlane', 'golfLink', 'flySwatter']], /* IT_SWORD_SWING */
  [0x1802, ['noSword']], /* IT_SWORD_PUTAWAY */
  [0x1803, ['rainbowSword', 'honorableDuel']], /* IT_SWORD_PICKOUT */
  [0x1804, ['spreadShot']], /* IT_ARROW_SHOT */
  [0x1805, ['orbitCam', 'speedLines', 'yeet', 'boomerangThrows', 'rubberBand', 'shieldThrow']], /* IT_BOOMERANG_THROW */
  [0x1806, ['thickSkin', 'bombProof', 'bucketHead']], /* IT_SHIELD_BOUND */
  [0x180a, ['sensitiveTouch', 'gettingOverIt']], /* IT_HAMMER_HIT */
  [0x180c, ['unoReverse']], /* IT_SHIELD_REFLECT_MG */
  [0x180f, ['mineField', 'timeBombEnemies', 'chainReaction']], /* IT_BOMB_UNEXPLOSION */
  [0x1811, ['hitStop']], /* IT_SWORD_STRIKE */
  [0x1812, ['rocketJump', 'heavySword', 'bonkJail']], /* IT_HAMMER_SWING */
  [0x1818, ['giantSword']], /* IT_SWORD_SWING_HARD */
  [0x181a, ['rustySword', 'stuckSword']], /* IT_WALL_HIT_HARD */
  [0x181d, ['weaponDurability', 'wrongWayJoints']], /* IT_WOODSTICK_BROKEN */
  [0x1823, ['spinCycle']], /* IT_ROLLING_CUT */
  [0x1824, ['damageNumbers']], /* IT_SWORD_STRIKE_HARD */
  [0x1827, ['longestHookshot']], /* IT_HOOKSHOT_READY */
  [0x182e, ['helicopter']], /* IT_ROLLING_CUT_LV1 */
  [0x182f, ['spinDash']], /* IT_ROLLING_CUT_LV2 */
  [0x1830, ['itchyTrigger', 'megaArrows', 'rideTheArrow']], /* IT_BOW_FLICK */
  [0x1839, ['swordBeam']], /* IT_MAGIC_ARROW_SHOT */
  [0x1840, ['galeForce', 'dustDevils']], /* IT_DM_FLYING_GOD_PASS */
  [0x1841, ['upsideDown']], /* IT_DM_FLYING_GOD_DASH */
  [0x1847, ['superJump', 'cartoonLedge', 'doubleJump']], /* IT_KAKASHI_JUMP */
  [0x184d, ['famous', 'studioAudience', 'onStrike']], /* IT_HAND_CLAP */
  [0x2812, ['cuccoCannon', 'giantCucco']], /* EV_CHICKEN_CRY_A */
  [0x281a, ['slipNSlide', 'slipperyGrip']], /* EV_HORSE_SLIP */
  [0x2822, ['deepFried']], /* EV_FLAME_IGNITION */
  [0x282e, ['filmNoir', 'lightningRod']], /* EV_LIGHTNING */
  [0x2844, ['momentum', 'eponaMode']], /* EV_KID_HORSE_NEIGH */
  [0x2851, ['stuckDirection', 'stilts', 'crushingWalls']], /* EV_TRAP_BOUND */
  [0x2859, ['tankControls', 'officeChair', 'wreckingBall', 'flail', 'chainedTogether']], /* EV_METALDOOR_OPEN */
  [0x287f, ['invincible']], /* EV_GREAT_FAIRY_APPEAR */
  [0x2887, ['stuckInAPot', 'endlessPots']], /* EV_POT_BROKEN */
  [0x2896, ['bellyFlop', 'accordionLink', 'overpacked', 'fishSlap']], /* EV_HUMAN_BOUND */
  [0x28b1, ['headstand', 'crabWalk', 'sidehops', 'frogHops']], /* EV_FROG_JUMP */
  [0x28ba, ['disco']], /* EV_DIAMOND_SWITCH */
  [0x28c8, ['katamari', 'patchworkFloor', 'burrowers', 'bombGarden', 'overgrown']], /* EV_DIG_UP */
  [0x28d8, ['walkTheDog']], /* EV_SMALL_DOG_BARK */
  [0x28e1, ['tvStatic']], /* EV_ELECTRIC_EXPLOSION */
  [0x3874, ['fog', 'lag', 'hesAPhantom', 'ben']], /* EN_PO_DISAPPEAR */
  [0x3878, ['lightsOut', 'lowRender', 'fireflyNight']], /* EN_EXTINCT */
  [0x3879, ['heavyGravity', 'rollingEnemies']], /* EN_GOLON_LAND_BIG */
  [0x388b, ['oneHitKo']], /* EN_LAST_DAMAGE */
  [0x38e4, ['survivalHorror']], /* EN_REDEAD_CRY */
  [0x38ec, ['noHealing', 'vengefulGhosts', 'poltergeist']], /* EN_PO_LAUGH */
  [0x3926, ['birdsEye', 'ceilingCrawlers', 'angrySun', 'doveJump']], /* EN_OWL_FLUTTER */
  [0x3948, ['bubbles', 'slimeTrails', 'eyesEverywhere', 'fishTank', 'poisoned', 'runningOutOfAir']], /* EN_AWA_BOUND */
  [0x3949, ['confettiSword', 'snowballLink', 'badBeans', 'windshield']], /* EN_AWA_BREAK */
  [0x39ae, ['cameraShake', 'giantFoot']], /* EN_IRONNACK_HIT_GND */
  [0x4801, ['hiddenChaos', 'blankWorld']], /* SY_WIN_CLOSE */
  [0x4803, ['goldenHour', 'payToWin', 'tollBooth', 'bribe']], /* SY_GET_RUPY */
  [0x4804, ['fakeChat']], /* SY_MESSAGE_WOMAN */
  [0x4806, ['thatsIllegal']], /* SY_ERROR */
  [0x4807, ['gruntBirthday', 'shapeshifters', 'boardGame', 'damageDice', 'whoKnowsHowLong']], /* SY_TRE_BOX_APPEAR */
  [0x480f, ['noZ']], /* SY_LOCK_OFF */
  [0x4810, ['homingBombchus']], /* SY_LOCK_ON_HUMAN */
  [0x4813, ['tunnelVision', 'helmetCam', 'gettingCloser', 'yoYoCam']], /* SY_CAMERA_ZOOM_UP */
  [0x4814, ['fisheye', 'skyInvaders']], /* SY_CAMERA_ZOOM_DOWN */
  [0x4818, ['wingdings']], /* SY_MESSAGE_PASS */
  [0x4819, ['halfDuration', 'speedingTicket']], /* SY_WARNING_COUNT_N */
  [0x481a, ['instantChaos']], /* SY_WARNING_COUNT_E */
  [0x481b, ['heartbeat']], /* SY_HITPOINT_ALARM */
  [0x481d, ['letterbox', 'portraitMode']], /* SY_DEMO_CUT */
  [0x4823, ['rollCredits']], /* SY_PIECE_OF_HEART */
  [0x4825, ['buttonShuffle', 'longNose']], /* SY_WIN_SCROLL_LEFT */
  [0x4826, ['itemRoulette']], /* SY_WIN_SCROLL_RIGHT */
  [0x4827, ['inputLag', 'forbiddenButton']], /* SY_OCARINA_ERROR */
  [0x4828, ['camcorder', 'arrowCam']], /* SY_CAMERA_ZOOM_UP_2 */
  [0x4829, ['laggyCamera', 'clumsyCameraman']], /* SY_CAMERA_ZOOM_DOWN_2 */
  [0x482a, ['wobbleVision', 'nightVision', 'doubleVision']], /* SY_GLASSMODE_ON */
  [0x482b, ['magicDrain']], /* SY_GLASSMODE_OFF */
  [0x482c, ['stopAndStare', 'cageMatch', 'reinforcements', 'fightItOff']], /* SY_FOUND */
  [0x4830, ['forcedZ']], /* SY_LOCK_ON */
  [0x4834, ['fullbright', 'silhouette']], /* SY_WHITE_OUT_T */
  [0x4835, ['sideScroller', 'grandEntrance']], /* SY_START_SHOT */
  [0x4836, ['slowdown', 'windUpLink', 'karma', 'motionMeter']], /* SY_METRONOME */
  [0x4839, ['phantomButtons']], /* SY_FSEL_CURSOR */
  [0x483c, ['crtScanlines', 'spotlightHog']], /* SY_FSEL_CLOSE */
  [0x483d, ['glitchyLink', 'backwardsDay']], /* SY_FSEL_ERROR */
  [0x483e, ['heatVision', 'laserEyes']], /* SY_SET_FIRE_ARROW */
  [0x483f, ['snow']], /* SY_SET_ICE_ARROW */
  [0x4840, ['rainbowTunic']], /* SY_SET_LIGHT_ARROW */
  [0x4841, ['bloodMagic']], /* SY_SYNTH_MAGIC_ARROW */
  [0x4842, ['loadingScreen', 'buffering']], /* SY_METRONOME_2 */
  [0x4844, ['explodingRupees']], /* SY_FIVE_COUNT_LUPY */
  [0x4845, ['reInvoke', 'staminaBar', 'feedTheChaos']], /* SY_CARROT_RECOVER */
  [0x5801, ['blackHole', 'dollyZoom']], /* OC_ABYSS */
  [0x5803, ['squareOne']], /* OC_SECRET_WARP_IN */
  [0x5804, ['moonGravity']], /* OC_SECRET_WARP_OUT */
  [0x6808, ['dramaQueen']], /* VO_LI_FALL_L */
  [0x6809, ['soTired', 'sleepyLink', 'oldManLink']], /* VO_LI_BREATH_REST */
  [0x6816, ['everyoneIsLink', 'hideAndSeek']], /* VO_LI_SURPRISE */
  [0x6843, ['hugeNavi', 'hugItOut']], /* VO_NAVY_CALL */
  [0x6851, ['panicMode']], /* VO_TA_SURPRISE */
];

/* The sound an effect starts with (0: none, it makes its own) */
export function chaosSound(key: string): number {
  return CHAOS_SOUNDS.find(([, keys]) => keys.includes(key))?.[0] ?? 0;
}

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
 * it (CHAOS_HINT_SIZE), whose last byte is its icon: the module reads one only when it shows it (its list, Chaos Test
 * Mode). After them all, the sound each effect starts with, 2 bytes each: read when it starts */
export function chaosNames(settings: Settings): Uint8Array {
  const size = CHAOS_NAME_SIZE + CHAOS_HINT_SIZE;
  const sounds = size * CHAOS_EFFECTS.length;
  const names = new Uint8Array((sounds + 2 * CHAOS_EFFECTS.length + 0xf) & ~0xf);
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
    if (settings.chaosSounds)
      bufWriteU16BE(names, sounds + 2 * i, chaosSound(e.key));
  });
  return names;
}

export function patchChaos(settings: Settings, patchfile: Patchfile) {
  if (!settings.chaosMode)
    return;
  patchfile.addNewFile({ name: 'custom/chaos', vrom: CHAOS_CONFIG_VROM, data: chaosConfig(settings), compressed: false });
  patchfile.addNewFile({ name: 'custom/chaos-names', vrom: CHAOS_NAMES_VROM, data: chaosNames(settings), compressed: false });
}
