/* Fork: Chaos Mode and its Custom > Chaos page (docs/custom/chaos-mode.md) */
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import type { Settings } from '@ootmm/core';
import { CHAOS_EFFECTS, CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS, DEFAULT_SETTINGS, chaosLengthKey, chaosToggleKey, chaosUnchanged } from '@ootmm/core';
import { chaosContext, packChaosPacks } from '../../../generator/lib/build/pack-chaos';
import { chaosNames, chaosPacks } from '../../../generator/lib/combo/randomizer/custom-chaos';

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

/* The effects' kinds in the module (kChaosEffects in Custom_Chaos/chaos.c). Their names are only in
 * the app (CHAOS_EFFECTS), which writes them to the ROM for the module. meta: it is about Chaos Mode
 * itself, on the meta timer */
function moduleEffects() {
  const module = read('src/common/ovl/actors/Custom_Chaos/chaos.c');
  const table = module.match(/kChaosEffects\[CHAOS_MAX\] = \{([\s\S]*?)\n\};/)![1];
  return new Map([...table.matchAll(/\[CHAOS_([A-Z0-9_]+)\]\s*=\s*([^,\[]+),/g)].map(m => [m[1], { timed: m[2].includes('F_TIMED'), meta: m[2].includes('F_META') }]));
}

/* What each effect takes for itself (kClaims in Custom_Chaos/claims.c): for each group, those that have it ALONE and
 * those that SHARE it */
function moduleClaims() {
  const code = read('src/common/ovl/actors/Custom_Chaos/claims.c').replace(/\/\*[\s\S]*?\*\//g, '');
  const listed = [...code.match(/enum\s*\{([^}]*)\}/)![1].matchAll(/\bG_[A-Z_]+\b/g)].map(m => m[0]).filter(g => g !== 'G_MAX');
  const groups = new Map<string, { alone: string[]; share: string[] }>(listed.map(g => [g, { alone: [], share: [] }]));
  let into: string[] = [];
  const heads: string[] = [];
  for (const m of code.match(/kClaims\[\] = \{([\s\S]*?)\n\};/)![1].matchAll(/(ALONE|SHARE)\((G_[A-Z_]+)\)|CHAOS_([A-Z0-9_]+)/g)) {
    if (m[1]) {
      heads.push(m[0]);
      into = groups.get(m[2])![m[1] === 'ALONE' ? 'alone' : 'share'];
    } else {
      into.push(m[3]);
    }
  }
  return { groups, heads };
}

/* Gone through, and they take nothing that another needs: they only add to what is there (something that falls, chases,
 * pushes, pops up...), are over at once, or wait for Link to be free (Pack_Free). An effect is here or in claims.c: one
 * that is new belongs here only once it is clear that no other effect changes the same thing */
const TAKES_NOTHING = `
  GALE_FORCE HEY_LISTEN LOW_HEALTH_ALARM ICE_TRAP SHOCK FIRE KNOCKBACK ANTI_MAGIC BOMB_RAIN AMBUSH RUPEE_RAIN RUPEE_TAX OUCH DOUBLE_TROUBLE
  INPUT_LAG CONVEYOR WHIRLPOOL REWIND RANDOM_BONKS SPIN_CYCLE JELLY_LINK LETTERBOX FLASHBANG BLINK NAVI_TIPS MAGIC_DRAIN RUPEE_DRAIN
  JACKPOT FREE_FAIRY AMMO_SPILL BOMBCHU_PANIC DEKU_FLASH CUCCO_STORM ARWING ENEMY_HEAL LIKE_LIKE REDEAD STALCHILD DAY_NIGHT_FLIP TIME_SKIP
  RUDE_NAVI TRIPLE_TROUBLE INSTANT_CHAOS ENCORE EXTEND CLEAN_SLATE HIDDEN_CHAOS REROLL SUDDEN_DEATH EXPLOSIVE_COMBAT AIMBOT_ENEMIES
  EXPLOSIVE_KILLS MIDAS_TOUCH STUCK_DIRECTION LAUNCH U_TURN UNTIED_SHOES TELEPORTER LAG SMOKE_TRAIL BLACK_HOLE SKYFALL WANTED
  SPINNING_ENEMIES SLIDY_ENEMIES DOGGO DANCE_TROUPE FISH_RAIN AIRSTRIKE FIREWORKS BEES SHATTERED_SCREEN TV_STATIC DVD_SCREENSAVER
  ROLL_CREDITS RE_INVOKE PANCAKE_LANDING SNEEZES CARTOON_LEDGE PARTY_HATS GOOGLY_EYES MUSTACHE_DAY PANCAKE_ENEMIES HUGE_NAVI TICKING_HEAD
  RUPEE_SPLASH SHY_ITEMS PARTY_POPPERS EXPLOSIVE_LANDING ROCKET_JUMP EXPLODING_RUPEES ACHIEVEMENTS COMMENTATOR DAMAGE_NUMBERS POPUP_ADS
  FAKE_CHAT MEME_TEXT CENSORED RATE_ROOM SLOW_TALKER EMOJI PINBALL TRAMPOLINE_WALLS HIT_STOP SPEED_LINES CONFETTI_RAIN BUBBLES
  GIANT_FOOTSTEPS SLIP_N_SLIDE FIRE_TRAIL DINS_HICCUPS LENS_LOCK HOOKSHOT_YANK MEGATON_STEPS LEAKY_BOMB_BAG ARROW_RAIN STORM_CLOUD
  HEAT_WAVE REWIND_HOUR HAILSTORM METEOR_SHOWER SNEAKY_BOMB FALLING_CRATE YOU_DIED STAMINA_BAR GLASS_ANKLES NOTHING_PERSONAL SWAP_PLACES
  STOP_MOTION SLIPPERY_GRIP STICKY_WALLS HUMAN_CANNONBALL HEALTH_BARS ENEMY_PINATA ENEMY_SWAP EXPLODING_POTS GRASS_BOMBS LIVING_BUSHES
  DROP_IN CRT_SCANLINES MOUSE_CURSOR INK_SPLATS RAINDROPS SEARCHLIGHT AMMO_CRATE MAGIC_REFILL BODYGUARD_FAIRY TO_BE_CONTINUED MUCH_WOW
  STONKS POWER_LEVEL BLUE_SHELL BANANA_PEELS BULLET_BILL KATAMARI WILD_ENCOUNTER INVASION COMIC_BOOK DIGITAL_RAIN CAMCORDER SPEEDING_TICKET
  HYDRA BULLET_HELL PICKPOCKETS TRASH_TALK TINY_ARMY BLOOD_MAGIC HOT_POTATO ELECTRIC_WALLS SNIPER_DOT CURSED_TRAIL MINE_FIELD MEDUSA
  STALKER SUS ONLY_IN_OHIO POV CLICKBAIT CREEPER TETRIS GRUNT_BIRTHDAY SMASH_BALL STUDIO_AUDIENCE VILLAIN_MONOLOGUE OPENING_CREDITS
  JUMPSCARE ENEMY_SHIELDS TWINS SORE_LOSERS BOUNTY_TARGET GRUDGE_HOLDER HEALERS ADAPTIVE_ENEMIES REVENGE FRONT_ARMOR ELEMENTAL_ENEMIES
  MIRROR_DAMAGE EXPLODING_DOORS LASER_GRID NO_PAUSE SWEATY_LINK OVERPACKED BAD_BEANS WRECKING_BALL GRAND_ENTRANCE SLIME_TRAILS
  REINFORCEMENTS TIME_BOMB_ENEMIES VENGEFUL_GHOSTS SHAPESHIFTERS GIANT_CUCCO WALK_THE_DOG BOMB_GARDEN TIDAL_WAVE CRUSHING_WALLS GIANT_FOOT
  OVERGROWN EYES_EVERYWHERE FAULT_LINE DUST_DEVILS SKY_INVADERS FLY_SWATTER BEN WINDSHIELD FLY_ON_THE_SCREEN DOUBLE_VISION KARMA
  CHAIN_REACTION CHANNEL_SURFING FIGHT_IT_OFF ANGRY_PARENTS FOOD_FIGHT SUBSTITUTION JACK_IN_THE_BOX COW_STAMPEDE MIME_ATTACK STRICT_GRANDMA
  SPECIAL_DELIVERY HAUNTED_BACKPACK MAGNIFYING_GLASS GEYSERS VOLCANO SWINGING_AXES STEAMROLLER GAS_LEAK LIT_FUSE TURNTABLE LOOSE_PORTALS
  ICICLES FREAK_ACCIDENTS TOAST_CAT TYRANT POWER_PELLET ANGRY_CUCCOS THWOMPS SANITY_METER SOUL_CHAIN PAY_PER_STEP BUTTERFLY_EFFECT
  HOT_SHOWER DAM_BREAK AFTERSHOCKS NEW_ROOM_NEW_RULES LATE_NOTICE SALT_IN_THE_WOUND NO_REST CHAOS_FORECAST STUCK_ON_REPEAT MUSICAL_CHAIRS
  RAINING_CHAOS CUT_OFF_ONE_HEAD SLEEPER_AGENTS PERFECT_PAIRS SNOWBALL_EFFECT TRIPWIRES SIDE_EFFECTS FALSE_ALARMS POPCORN_BELLY MOTH_BRAIN
  CUCKOO_CLOCK FLEAS BAD_BREATH UNDERFOOT DOWN_CAME_THE_SPIDER TUMBLEWEEDS SPRING_CLEANING BEACH_BALL SPRINKLERS SHARK_IN_THE_GRASS
  ITS_RAINING_LINKS SPEAK_TO_THE_MANAGER CLOUD_RIDER DONT_DISTURB_HER
`.trim().split(/\s+/);

test('The app and the game number the chaos effects the same way', () => {
  const { max, effects } = headerEffects();
  expect(effects.map(e => e.value)).toEqual([...Array(max).keys()]);
  expect(max, 'ChaosSlot.effect, lastEffect and history are a u16, 0xffff (CHAOS_NONE) meaning none').toBeLessThan(0xffff);
  expect(CHAOS_EFFECTS.map(e => snake(e.key)), 'CHAOS_EFFECTS in core/src/settings/custom.ts must list every CHAOS_* of chaos.h, in its order').toEqual(effects.map(e => e.name));
  expect(read('lib/combo/randomizer/custom-chaos.ts')).toMatch(/import \{[^}]*CHAOS_EFFECTS[^}]*\} from '@ootmm\/core'/);
});

test('Every chaos effect has the same kind in the app and the module, and a name the game can show', () => {
  const module = moduleEffects();
  expect(module.size, 'kChaosEffects has one entry per effect').toBe(CHAOS_EFFECTS.length);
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
  const file = readFileSync(generatorPath + 'data/static/chaos_models.bin');
  const textures = Number(header.match(/#define K3M_TEXTURES (\d+)/)![1]);

  /* The kinds of questions about a model (KINDS in chaos_pack.py, ASK_... in model.c): the same, as many, in the same order */
  const kinds = [...readFileSync(generatorPath + '../../scripts/chaos_pack.py', 'utf8').match(/KINDS = \[([\s\S]*?)\n\]/)![1].matchAll(/\('(\w+)', ([\d* ]+)\)/g)];
  let contexts = 0;
  const size = (product: string) => product.split('*').reduce((n, factor) => n * Number(factor), 1);
  const asked = [...read('src/common/ovl/actors/Custom_Chaos_Reader/model.c').matchAll(/^ {4}ASK_(\w+)\s+= (?:ASK_(\w+) \+ ([\d* ]+)|0),$/gm)];
  expect(asked.map(a => a[1])).toEqual(kinds.map(k => k[1]));
  kinds.forEach((kind, i) => {
    contexts += size(kind[2]);
    if (i + 1 < kinds.length)
      expect([asked[i + 1][2], size(asked[i + 1][3])], `ASK_${asked[i + 1][1]}`).toEqual([kind[1], size(kind[2])]);
  });

  /* A row of 32 bytes each, the textures (0x80: four times as big a one), how likely each answer is, then the models */
  expect(file.readUInt32BE(0), 'run scripts/chaos-models.py again').toBe(names.length * 32 + textures * 512 + ((contexts + 15) & ~15));
  names.forEach((name, i) => {
    const row = file.subarray(i * 32, (i + 1) * 32);
    const end = i + 1 < names.length ? file.readUInt32BE((i + 1) * 32) : file.length;
    expect(end, `${name}: something is there`).toBeGreaterThan(row.readUInt32BE(0));
    expect(row.readUInt16BE(6), `${name}: its display list starts inside it`).toBeLessThan(row.readUInt16BE(4));
    expect(row.readUInt16BE(24), `${name}: it takes a while to read`).toBeGreaterThan(0);
    [...row.subarray(26)].forEach(t => expect(t & 0x7f, `${name}: a texture that isn't there`).toBeLessThanOrEqual(textures));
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

  /* What reads the packs and the models */
  const readers = [...header.matchAll(/# define CHAOS_READER_VROM\s+(0x[0-9a-f]+)/g)].map(m => m[1]);
  expect(generator).toContain(`CHAOS_READER_VROM: Record<Game, number> = { oot: ${readers[0]}, mm: ${readers[1]} };`);
  expect(generator).toContain(`const OVL_TYPE_CHAOS_READER = ${/__meta = \{ \{ (0x[0-9a-f]+) \}, 0,/.exec(read('src/common/ovl/actors/Custom_Chaos_Reader/reader.c'))![1]};`);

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

  /* What the packs are written with, the textures and the models */
  const codes = inGame(/#define CHAOS_CODES_VROM\s+(0x[0-9a-f]+)/);
  expect(inGenerator(/CHAOS_CODES_VROM = (0x[0-9a-f]+);/)).toBe(codes);
  const art = inGame(/#define CHAOS_ART_VROM\s+(0x[0-9a-f]+)/);
  const models = inGame(/#define CHAOS_MODELS_VROM\s+(0x[0-9a-f]+)/);
  expect(inGenerator(/CHAOS_ART_VROM = (0x[0-9a-f]+);/)).toBe(art);
  expect(inGenerator(/CHAOS_MODELS_VROM = (0x[0-9a-f]+);/)).toBe(models);

  /* None over another (Chaos Test Mode's picker is one pack more) */
  const packsSize = packsAt + (inGame(/^#define CHAOS_PACKS\s+(\d+)/m) + 1) * packRoom;
  expect(module.oot + packsSize).toBeLessThanOrEqual(module.mm);
  expect(module.mm + packsSize).toBeLessThanOrEqual(art);
  expect(art + readFileSync(generatorPath + 'data/static/chaos_art.bin').length).toBeLessThanOrEqual(codes);
  expect(codes + 0x4000).toBeLessThanOrEqual(models);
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

/* What Unpack_Codes and Unpack_Pack do (Custom_Chaos_Reader/reader.c). known: the other game's pack, before this one */
function unpackChaos(codes: Uint8Array, packed: Uint8Array, known: Uint8Array): Uint8Array {
  const reader = (file: Uint8Array, from: number) => {
    let at = from * 8;
    return (n: number) => {
      let v = 0;
      for (; n; n--, at++)
        v = v << 1 | (file[at >> 3] >> (7 - (at & 7)) & 1);
      return v >>> 0;
    };
  };
  type Bits = ReturnType<typeof reader>;
  /* A code, from how long each symbol's is */
  const code = (lengths: number[]) => {
    const symbols = new Map<string, number>();
    let next = 0;
    for (let n = 1; n <= 13; n++, next <<= 1)
      lengths.forEach((length, symbol) => { if (length === n) symbols.set((next++).toString(2).padStart(n, '0'), symbol); });
    return (bits: Bits) => {
      for (let read = ''; read.length < 14;) {
        read += bits(1);
        if (symbols.has(read))
          return symbols.get(read)!;
      }
      throw new Error('no such code');
    };
  };

  let bits = reader(codes, 4);
  const codeOf = Array.from({ length: 1024 }, () => bits(8));
  const lengthCode = code(Array.from({ length: 16 }, () => bits(4)));
  const lengths: number[] = [];
  while (lengths.length < 64 * 328 + 4 * 96) {
    const token = lengthCode(bits);
    lengths.push(...token === 14 ? Array(3 + bits(3)).fill(0) : token === 15 ? Array(11 + bits(7)).fill(0) : [token]);
  }
  const symbolCodes = Array.from({ length: 64 }, (_, i) => code(lengths.slice(i * 328, (i + 1) * 328)));
  const distanceCodes = Array.from({ length: 4 }, (_, i) => code(lengths.slice(64 * 328 + i * 96, 64 * 328 + (i + 1) * 96)));

  bits = reader(packed, 0);
  const [size, text, image] = [bits(32), bits(16), bits(16)];
  const out = new Uint8Array(known.length + size);
  out.set(known);
  const more = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8];
  const least = [1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 13, 17, 21, 29, 37, 53, 85, 149];
  const lasts = [known.length || 4, 8, 12];
  let after = 0;
  for (let o = known.length; o < out.length;) {
    const symbol = symbolCodes[codeOf[after + chaosContext(out, known.length, o, text, image, size - 16)]](bits);
    after = symbol < 256 ? 0 : 512;
    if (symbol < 256) {
      out[o++] = symbol;
      continue;
    }
    const [which, kind] = [Math.floor((symbol - 256) / 18), (symbol - 256) % 18];
    const length = least[kind] + bits(more[kind]);
    let distance: number;
    if (which) {
      [distance] = lasts.splice(which - 1, 1);
    } else {
      const slot = distanceCodes[length < 3 ? 0 : length < 4 ? 1 : length < 8 ? 2 : 3](bits);
      const extra = (slot % 48 >> 1) - 1;
      distance = slot % 48 < 4 ? slot % 48 : (2 + (slot & 1) << extra) + bits(extra);
      if (slot >= 48)
        distance *= 4;
      lasts.pop();
    }
    lasts.unshift(distance);
    for (let i = 0; i < length; i++, o++)
      out[o] = out[o - distance];
  }
  return out.subarray(known.length);
}

test("The packs come out of their files as they went in, Majora's Mask's after Ocarina of Time's", () => {
  /* Something like code: a few instructions again and again, a table, relocations, where it all is (ChaosModuleEnd) */
  let state = 1;
  const random = (n: number) => (state = Math.imul(state, 1103515245) + 12345 >>> 0) / 0x100000000 * n | 0;
  const ops = [0x8fbf0014, 0x27bdffe8, 0x3c028010, 0x24420000, 0x0c000000, 0x44812000, 0x46062032, 0x00000000, 0x10400000];
  const file = (words: number) => {
    const data = new DataView(new ArrayBuffer(4 * words + 1200 + 200 + 16));
    for (let i = 0; i < words; i++)
      data.setUint32(4 * i, i === words - 2 ? 0x03e00008 : ops[random(ops.length)] + (random(3) ? 0 : random(0x4000)));
    for (let i = 0; i < 1400; i += 2)
      data.setUint16(4 * words + i, i < 1200 ? random(5) * 0x111 : 0x2000 * random(4) + random(20));
    data.setUint32(data.byteLength - 16, 4 * words + 1200);
    return new Uint8Array(data.buffer);
  };
  /* The other game's: the same with things in it changed, and a little more */
  const other = (raw: Uint8Array) => {
    const data = Uint8Array.from([...raw.subarray(0, 400), 0x8c, 0x82, 0x00, 0x10, ...raw.subarray(400)]);
    for (let i = 0; i < 60; i++)
      data[8 * random(300) + 3] ^= 0x44;
    new DataView(data.buffer).setUint32(data.length - 16, raw.length - 216 + 4);
    return data;
  };
  const raws = [900, 1500, 2200].map(words => file(words)).map(oot => ({ oot, mm: other(oot) }));
  const { codes, packs } = packChaosPacks(raws, 3);
  raws.forEach(({ oot, mm }, i) => {
    expect(unpackChaos(codes, packs[i].oot, new Uint8Array(0))).toEqual(oot);
    expect(unpackChaos(codes, packs[i].mm, oot)).toEqual(mm);
    expect(packs[i].oot.length).toBeLessThan(oot.length / 2);
    expect(packs[i].mm.length).toBeLessThan(packs[i].oot.length / 2);
  });

  /* What both sides have to agree on */
  const header = read('src/common/ovl/actors/Custom_Chaos_Reader/reader.h');
  const packer = read('lib/build/pack-chaos.ts');
  for (const [inGame, inPacker] of [['CODE_BITS', 'CODE_BITS'], ['LASTS', 'LASTS'], ['WORDS', 'DISTANCE_WORDS'], ['CODES', 'CODES'], ['CONTEXTS', 'CONTEXTS'], ['DISTANCE_CODES', 'DISTANCE_CODES']])
    expect(packer, inGame).toContain(`const ${inPacker} = ${new RegExp(`#define UNPACK_${inGame}\\s+(\\d+)`).exec(header)![1]};`);
});

test('Each effect has its icon, its name and its hint where the module looks for them', () => {
  const names = Buffer.from(chaosNames({ ...DEFAULT_SETTINGS, chaosMode: true, chaosHints: true, chaosSounds: true } as Settings));
  CHAOS_EFFECTS.forEach((e, i) => {
    const at = names.readUInt16BE(4 * i);
    const end = names.indexOf(0, at + 1);
    expect(at % 2, `${e.key}: the game can only read from an even place`).toBe(0);
    expect(names[at], `${e.key}: its icon`).toBeLessThan(16);
    expect(names.toString('latin1', at + 1, end)).toBe(e.name);
    expect(names.indexOf(0, end + 1) - end - 1, `${e.key}: its hint`).toBe('hint' in e ? e.hint.replace(/\{\w+\}/g, '*').length : 0);
  });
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

  /* Nor two that can't run together: one would end the other */
  const { groups } = moduleClaims();
  for (const [a, b] of pairs) {
    for (const [name, g] of groups)
      expect((g.alone.includes(a) && [...g.alone, ...g.share].includes(b)) || (g.alone.includes(b) && g.share.includes(a)), `${a} and ${b} both want ${name}`).toBe(false);
  }
});

test("Every effect says what it takes for itself, so that two that change the same thing don't run together", () => {
  const { groups, heads } = moduleClaims();
  const names = new Set(headerEffects().effects.map(e => e.name));
  expect(new Set(heads).size, 'each group has its effects in one place').toBe(heads.length);
  const claimed = new Set<string>();
  for (const [name, { alone, share }] of groups) {
    const all = [...alone, ...share];
    expect(alone.length > 0 && all.length > 1, `${name}: two effects, at least, and not all of them sharing it`).toBe(true);
    expect(new Set(all).size, `${name} has each effect once`).toBe(all.length);
    for (const effect of all) {
      expect(names.has(effect), `${name}: there is no CHAOS_${effect}`).toBe(true);
      claimed.add(effect);
    }
  }
  expect(new Set(TAKES_NOTHING).size).toBe(TAKES_NOTHING.length);
  for (const effect of TAKES_NOTHING)
    expect(names.has(effect) && !claimed.has(effect), `${effect} is an effect, and not in claims.c`).toBe(true);
  const nothing = new Set(TAKES_NOTHING);
  expect([...names].filter(n => !claimed.has(n) && !nothing.has(n)), 'look up what these change, and put them in the groups of it in Custom_Chaos/claims.c (or in TAKES_NOTHING, if it is nothing another effect changes)').toEqual([]);

  /* Which of the two stays is up to the player (CFG_CUSTOM_CHAOS_CLASH_WAIT) */
  expect(setting('chaosClash').values.map((v: any) => v.value)).toEqual(['replace', 'wait']);
  expect((DEFAULT_SETTINGS as any).chaosClash).toBe('replace');
  expect(setting('chaosClash').cond({ ...DEFAULT_SETTINGS, chaosMode: false })).toBe(false);
});

test('The spoiler log only names the effects that were changed', () => {
  const settings: any = { ...DEFAULT_SETTINGS, chaosMode: true, chaosGaleForce: false, chaosGiantLinkLength: 99 };
  const unchanged = chaosUnchanged(settings);
  const shown = CHAOS_EFFECTS
    .flatMap(e => 'length' in e ? [chaosToggleKey(e.key), chaosLengthKey(e.key)] : [chaosToggleKey(e.key)])
    .filter(key => !unchanged.has(key));
  expect(shown.sort()).toEqual(['chaosGaleForce', 'chaosGiantLinkLength']);
});
