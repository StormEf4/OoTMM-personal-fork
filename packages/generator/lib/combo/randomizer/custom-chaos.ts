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

/* What an effect that would start in silence starts with (Chaos Sounds): a sound of the game's, the same number in both
 * games (its name in their decompilations, NA_SE_...), and the effects that play it. One that plays once, never one that
 * the game repeats by itself. 0x6800 to 0x681f are Link's voice: said in the one he has (child, adult, or his form) */
const CHAOS_SOUNDS: [number, string[]][] = [
  [0x1801, ['dodgeMaster']], /* IT_SWORD_SWING */
  [0x1802, ['noSword']], /* IT_SWORD_PUTAWAY */
  [0x1803, ['rainbowSword']], /* IT_SWORD_PICKOUT */
  [0x1804, ['spreadShot']], /* IT_ARROW_SHOT */
  [0x1805, ['orbitCam', 'speedLines', 'yeet', 'boomerangThrows']], /* IT_BOOMERANG_THROW */
  [0x1806, ['thickSkin', 'bombProof']], /* IT_SHIELD_BOUND */
  [0x180a, ['sensitiveTouch', 'gettingOverIt']], /* IT_HAMMER_HIT */
  [0x180c, ['unoReverse']], /* IT_SHIELD_REFLECT_MG */
  [0x180f, ['mineField']], /* IT_BOMB_UNEXPLOSION */
  [0x1811, ['hitStop']], /* IT_SWORD_STRIKE */
  [0x1812, ['rocketJump', 'heavySword']], /* IT_HAMMER_SWING */
  [0x1818, ['giantSword']], /* IT_SWORD_SWING_HARD */
  [0x181a, ['rustySword']], /* IT_WALL_HIT_HARD */
  [0x181d, ['weaponDurability']], /* IT_WOODSTICK_BROKEN */
  [0x1823, ['spinCycle']], /* IT_ROLLING_CUT */
  [0x1824, ['damageNumbers']], /* IT_SWORD_STRIKE_HARD */
  [0x1827, ['longestHookshot']], /* IT_HOOKSHOT_READY */
  [0x182e, ['helicopter']], /* IT_ROLLING_CUT_LV1 */
  [0x182f, ['spinDash']], /* IT_ROLLING_CUT_LV2 */
  [0x1830, ['itchyTrigger', 'megaArrows']], /* IT_BOW_FLICK */
  [0x1839, ['swordBeam']], /* IT_MAGIC_ARROW_SHOT */
  [0x1840, ['galeForce']], /* IT_DM_FLYING_GOD_PASS */
  [0x1841, ['upsideDown']], /* IT_DM_FLYING_GOD_DASH */
  [0x1847, ['superJump', 'cartoonLedge', 'doubleJump']], /* IT_KAKASHI_JUMP */
  [0x184d, ['famous', 'studioAudience']], /* IT_HAND_CLAP */
  [0x2812, ['cuccoCannon']], /* EV_CHICKEN_CRY_A */
  [0x281a, ['slipNSlide', 'slipperyGrip']], /* EV_HORSE_SLIP */
  [0x2822, ['deepFried']], /* EV_FLAME_IGNITION */
  [0x282e, ['filmNoir']], /* EV_LIGHTNING */
  [0x2844, ['momentum']], /* EV_KID_HORSE_NEIGH */
  [0x2851, ['stuckDirection']], /* EV_TRAP_BOUND */
  [0x2859, ['tankControls']], /* EV_METALDOOR_OPEN */
  [0x287f, ['invincible']], /* EV_GREAT_FAIRY_APPEAR */
  [0x2896, ['bellyFlop']], /* EV_HUMAN_BOUND */
  [0x28b1, ['headstand', 'crabWalk', 'sidehops']], /* EV_FROG_JUMP */
  [0x28ba, ['disco']], /* EV_DIAMOND_SWITCH */
  [0x28c8, ['katamari']], /* EV_DIG_UP */
  [0x28e1, ['tvStatic']], /* EV_ELECTRIC_EXPLOSION */
  [0x3874, ['fog', 'lag']], /* EN_PO_DISAPPEAR */
  [0x3878, ['lightsOut', 'lowRender']], /* EN_EXTINCT */
  [0x3879, ['heavyGravity']], /* EN_GOLON_LAND_BIG */
  [0x388b, ['oneHitKo']], /* EN_LAST_DAMAGE */
  [0x38e4, ['survivalHorror']], /* EN_REDEAD_CRY */
  [0x38ec, ['noHealing']], /* EN_PO_LAUGH */
  [0x3926, ['birdsEye']], /* EN_OWL_FLUTTER */
  [0x3948, ['bubbles']], /* EN_AWA_BOUND */
  [0x3949, ['confettiSword']], /* EN_AWA_BREAK */
  [0x39ae, ['cameraShake']], /* EN_IRONNACK_HIT_GND */
  [0x4801, ['hiddenChaos']], /* SY_WIN_CLOSE */
  [0x4803, ['goldenHour', 'payToWin']], /* SY_GET_RUPY */
  [0x4804, ['fakeChat']], /* SY_MESSAGE_WOMAN */
  [0x4806, ['thatsIllegal']], /* SY_ERROR */
  [0x4807, ['gruntBirthday']], /* SY_TRE_BOX_APPEAR */
  [0x480f, ['noZ']], /* SY_LOCK_OFF */
  [0x4810, ['homingBombchus']], /* SY_LOCK_ON_HUMAN */
  [0x4813, ['tunnelVision', 'helmetCam']], /* SY_CAMERA_ZOOM_UP */
  [0x4814, ['fisheye']], /* SY_CAMERA_ZOOM_DOWN */
  [0x4818, ['wingdings']], /* SY_MESSAGE_PASS */
  [0x4819, ['halfDuration', 'speedingTicket']], /* SY_WARNING_COUNT_N */
  [0x481a, ['instantChaos']], /* SY_WARNING_COUNT_E */
  [0x481b, ['heartbeat']], /* SY_HITPOINT_ALARM */
  [0x481d, ['letterbox', 'portraitMode']], /* SY_DEMO_CUT */
  [0x4823, ['rollCredits']], /* SY_PIECE_OF_HEART */
  [0x4825, ['buttonShuffle']], /* SY_WIN_SCROLL_LEFT */
  [0x4826, ['itemRoulette']], /* SY_WIN_SCROLL_RIGHT */
  [0x4827, ['inputLag', 'forbiddenButton']], /* SY_OCARINA_ERROR */
  [0x4828, ['camcorder']], /* SY_CAMERA_ZOOM_UP_2 */
  [0x4829, ['laggyCamera']], /* SY_CAMERA_ZOOM_DOWN_2 */
  [0x482a, ['wobbleVision', 'nightVision']], /* SY_GLASSMODE_ON */
  [0x482b, ['magicDrain']], /* SY_GLASSMODE_OFF */
  [0x482c, ['stopAndStare']], /* SY_FOUND */
  [0x4830, ['forcedZ']], /* SY_LOCK_ON */
  [0x4834, ['fullbright']], /* SY_WHITE_OUT_T */
  [0x4835, ['sideScroller']], /* SY_START_SHOT */
  [0x4836, ['slowdown']], /* SY_METRONOME */
  [0x4839, ['phantomButtons']], /* SY_FSEL_CURSOR */
  [0x483c, ['crtScanlines']], /* SY_FSEL_CLOSE */
  [0x483d, ['glitchyLink']], /* SY_FSEL_ERROR */
  [0x483e, ['heatVision']], /* SY_SET_FIRE_ARROW */
  [0x483f, ['snow']], /* SY_SET_ICE_ARROW */
  [0x4840, ['rainbowTunic']], /* SY_SET_LIGHT_ARROW */
  [0x4841, ['bloodMagic']], /* SY_SYNTH_MAGIC_ARROW */
  [0x4842, ['loadingScreen', 'buffering']], /* SY_METRONOME_2 */
  [0x4844, ['explodingRupees']], /* SY_FIVE_COUNT_LUPY */
  [0x4845, ['reInvoke', 'staminaBar']], /* SY_CARROT_RECOVER */
  [0x5801, ['blackHole', 'dollyZoom']], /* OC_ABYSS */
  [0x5803, ['squareOne']], /* OC_SECRET_WARP_IN */
  [0x5804, ['moonGravity']], /* OC_SECRET_WARP_OUT */
  [0x6808, ['dramaQueen']], /* VO_LI_FALL_L */
  [0x6809, ['soTired']], /* VO_LI_BREATH_REST */
  [0x6843, ['hugeNavi']], /* VO_NAVY_CALL */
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
