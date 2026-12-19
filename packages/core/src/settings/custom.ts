/*
 * Custom settings for this fork.
 *
 * Every setting in CUSTOM_SETTINGS shows up in the generator under the
 * "Custom" page, grouped by its category (see CUSTOM_CATEGORIES), or in a
 * titled group inside a page when its category is a section (see
 * CUSTOM_SECTIONS). `spoiler: false` keeps a setting out of the spoiler log.
 *
 * Boolean and enum settings are also passed to the game automatically as
 * config flags, so C code can read them without any extra wiring:
 *   boolean `myToggle`              -> Config_Flag(CFG_CUSTOM_MY_TOGGLE)
 *   enum `myChoice` = 'someValue'   -> Config_Flag(CFG_CUSTOM_MY_CHOICE_SOME_VALUE)
 *
 * The easiest way to add one is `pnpm custom:add`, which edits this file and
 * logs the change in CUSTOM_CHANGES.md. You can also edit this file by hand;
 * new entries go above the "@custom-settings-end" marker. Always give each
 * setting a `description` (it can be empty), as the app expects one.
 */

const hasOoT = (x: any) => x.games === 'oot' || x.games === 'ootmm';
const hasMM = (x: any) => x.games === 'mm' || x.games === 'ootmm';
const hasOoTMM = (x: any) => x.games === 'ootmm';

/* Avoid unused warnings when no setting uses a helper yet */
void hasOoT; void hasMM; void hasOoTMM;

/*
 * A page of the Custom tab. `description` is a line shown at the top of the
 * page. With `cond`, the page is only in the tab while it is true (like the
 * Chaos page, shown while Chaos Mode is on).
 */
export type CustomCategory = {
  key: string;
  name: string;
  description?: string;
  cond?: (settings: any) => boolean;
};

/*
 * A titled group of settings inside a Custom page (`parent` is the page's
 * key) or inside a group of the page (`parent` is that group's key). Only
 * that one level: the app has no look for a group nested deeper.
 * `toggle` is the key of the group's own on/off setting: the app shows it as
 * the group's title instead of `name`, with the other settings below it.
 * `description` is a line shown under the title.
 */
export type CustomSection = {
  key: string;
  parent: string;
  name: string;
  toggle?: string;
  description?: string;
};

export const CUSTOM_CATEGORIES: ReadonlyArray<CustomCategory> = [
  { key: 'custom.general', name: 'General' },
  { key: 'custom.oot', name: 'Ocarina of Time' },
  { key: 'custom.mm', name: "Majora's Mask" },
  {
    key: 'custom.versus',
    name: 'Versus',
    description: 'Ways for players to mess with each other, made for 1v1 races. Everything here works through the OoTMM multiplayer client: every player needs Project64-EM and the client connected, like for Multiworld.',
  },
  {
    key: 'custom.chaos',
    name: 'Chaos',
    description: 'Every effect Chaos Mode can pick (General > Chaos Mode). Switch each one on or off, and set how long the ones that last a while stay on. The effects in "Traps" and "Bombs, Enemies and Rupees" happen once, so they have no length.',
    cond: (s: any) => !!s.chaosMode,
  },
];

/*
 * The groups inside the Custom pages. A setting goes in a group by using the
 * group's key as its category. On the Versus page each feature is a group
 * with its on/off setting as the title, and the pranks have one group per
 * kind inside it (Comedy now, Unsettling later), so each kind keeps its own
 * list of toggles.
 */
export const CUSTOM_SECTIONS: ReadonlyArray<CustomSection> = [
  {
    key: 'custom.versus.shop',
    parent: 'custom.versus',
    name: 'Rupee Sabotage Shop',
    toggle: 'sabotageShop',
    description: 'A pause menu shop where players spend rupees to send traps and enemies to each other.',
  },
  {
    key: 'custom.versus.pranks',
    parent: 'custom.versus',
    name: 'Host Pranks',
    toggle: 'pranks',
    description: 'A hidden host menu that plays harmless pranks on the other player. Nothing about the pranks is written to the spoiler log.',
  },
  { key: 'custom.versus.pranks.comedy', parent: 'custom.versus.pranks', name: 'Comedy' },
  {
    key: 'custom.general.gun',
    parent: 'custom.general',
    name: 'Gun',
    toggle: 'gun',
    description: 'A flintlock pistol for Link in both games.',
  },
  {
    key: 'custom.general.chaos',
    parent: 'custom.general',
    name: 'Chaos Mode',
    toggle: 'chaosMode',
    description: 'A random effect hits you every few seconds, like the chaos mods of other games. A bar at the top of the screen fills up to the next one. Pick the effects and how long each lasts on the Chaos page, shown while this is on.',
  },
  /* The Chaos page: one group per kind of effect (CHAOS_EFFECTS below) */
  { key: 'custom.chaos.controls', parent: 'custom.chaos', name: 'Controls' },
  { key: 'custom.chaos.link', parent: 'custom.chaos', name: 'Link and Gravity' },
  { key: 'custom.chaos.movement', parent: 'custom.chaos', name: 'Movement' },
  { key: 'custom.chaos.look', parent: 'custom.chaos', name: 'Link\'s Look', description: 'Only how Link is drawn: his reach and hitbox stay the same.' },
  { key: 'custom.chaos.screen', parent: 'custom.chaos', name: 'Screen and Sound' },
  { key: 'custom.chaos.camera', parent: 'custom.chaos', name: 'Camera' },
  { key: 'custom.chaos.health', parent: 'custom.chaos', name: 'Health, Magic and Items' },
  { key: 'custom.chaos.traps', parent: 'custom.chaos', name: 'Traps', description: 'These happen once.' },
  { key: 'custom.chaos.world', parent: 'custom.chaos', name: 'Bombs, Enemies and Rupees', description: 'These happen once, as soon as Link is free to get an item.' },
  { key: 'custom.chaos.spawns', parent: 'custom.chaos', name: 'Things That Appear', description: 'These happen once, as soon as Link is free to get an item. An enemy or a cucco only appears where the game already has its model loaded: those effects are only picked there.' },
  { key: 'custom.chaos.enemies', parent: 'custom.chaos', name: 'Enemies', description: 'Picked only while there are enemies around (bosses are left alone).' },
  { key: 'custom.chaos.time', parent: 'custom.chaos', name: 'Time' },
  { key: 'custom.chaos.fakes', parent: 'custom.chaos', name: 'Fake-Outs and Fairy Talk' },
  { key: 'custom.chaos.meta', parent: 'custom.chaos', name: 'Chaos Itself' },
];

/* Settings with `spoiler: false` are left out of the spoiler log, its settings string included */
export const customSpoilerHidden = (): string[] => (CUSTOM_SETTINGS as ReadonlyArray<any>).filter(s => s.spoiler === false).map(s => s.key);

/* How many sky images the "Custom Sky" prank can hold (cosmetics `prankSky1`...) */
export const PRANK_SKY_MAX = 4;

/*
 * Chaos Mode's effects (docs/custom/chaos-mode.md). Each one gets two settings
 * on the Chaos page, in the group `section`: an on/off switch
 * `chaos<Key>` (on by default) and, for an effect that lasts a while, its
 * length in seconds `chaos<Key>Length` (default `length`). An effect without
 * `length` happens once.
 *
 * The order is the game's: entry i is CHAOS_* number i in
 * packages/generator/include/combo/chaos.h. Only add at the end, and give
 * every new effect a row here (packages/logic/tests/custom/chaos.test.ts
 * checks that the app, the generator and the game agree).
 */
export type ChaosEffect = {
  readonly key: string;
  readonly name: string;
  readonly section: string;
  readonly description: string;
  readonly length?: number;
};

export const CHAOS_EFFECTS = [
  { key: 'reverseControls', name: 'Reverse Controls', section: 'custom.chaos.controls', length: 30, description: 'The control stick is reversed.' },
  { key: 'mirrorControls', name: 'Mirror Controls', section: 'custom.chaos.controls', length: 30, description: 'Left and right on the control stick are swapped.' },
  { key: 'drunkControls', name: 'Drunk Controls', section: 'custom.chaos.controls', length: 45, description: 'The control stick slowly turns one way, then the other.' },
  { key: 'noB', name: 'No B Button', section: 'custom.chaos.controls', length: 30, description: 'The B button does nothing: no sword.' },
  { key: 'noZ', name: 'No Z-Targeting', section: 'custom.chaos.controls', length: 45, description: 'The Z button does nothing.' },
  { key: 'phantomButtons', name: 'Phantom Buttons', section: 'custom.chaos.controls', length: 30, description: 'Every second or two, A, B, R or Z presses itself.' },
  { key: 'moonGravity', name: 'Moon Gravity', section: 'custom.chaos.link', length: 45, description: 'Link falls three times slower: higher, longer jumps.' },
  { key: 'heavyGravity', name: 'Heavy Gravity', section: 'custom.chaos.link', length: 45, description: 'Link falls two and a half times faster.' },
  { key: 'galeForce', name: 'Gale Force Winds', section: 'custom.chaos.link', length: 30, description: 'A wind pushes Link, from a new direction every 4 seconds.' },
  { key: 'giantLink', name: 'Giant Link', section: 'custom.chaos.link', length: 60, description: 'Link is drawn twice as big (his reach and hitbox stay the same).' },
  { key: 'tinyLink', name: 'Tiny Link', section: 'custom.chaos.link', length: 60, description: 'Link is drawn tiny.' },
  { key: 'paperLink', name: 'Paper Link', section: 'custom.chaos.link', length: 60, description: 'Link is flat as paper.' },
  { key: 'invincible', name: 'Invincible', section: 'custom.chaos.link', length: 30, description: 'Nothing can hurt Link.' },
  { key: 'disco', name: 'Disco Fever', section: 'custom.chaos.screen', length: 60, description: 'The lights cycle through the colors of the rainbow.' },
  { key: 'lightsOut', name: 'Lights Out', section: 'custom.chaos.screen', length: 30, description: 'Everything gets much darker.' },
  { key: 'fog', name: 'Pea Soup Fog', section: 'custom.chaos.screen', length: 45, description: 'A thick, pale fog rolls in.' },
  { key: 'fisheye', name: 'Fisheye', section: 'custom.chaos.screen', length: 45, description: 'A very wide camera angle.' },
  { key: 'tunnelVision', name: 'Tunnel Vision', section: 'custom.chaos.screen', length: 30, description: 'A very narrow, zoomed-in camera angle.' },
  { key: 'upsideDown', name: 'Upside Down', section: 'custom.chaos.screen', length: 20, description: 'The camera is upside down.' },
  { key: 'drunkCamera', name: 'Drunk Camera', section: 'custom.chaos.screen', length: 30, description: 'The camera sways from side to side.' },
  { key: 'noHud', name: 'No HUD', section: 'custom.chaos.screen', length: 60, description: 'Hearts, buttons, rupees and the map are hidden.' },
  { key: 'heyListen', name: 'Hey! Listen!', section: 'custom.chaos.screen', length: 30, description: 'Navi (Tatl in Majora\'s Mask) keeps calling.' },
  { key: 'lowHealthAlarm', name: 'Low Health Panic', section: 'custom.chaos.screen', length: 20, description: 'The low health alarm beeps, whatever your health.' },
  { key: 'overdrive', name: 'Chaos Overdrive', section: 'custom.chaos.meta', length: 30, description: 'The chaos timer runs three times faster.' },
  { key: 'iceTrap', name: 'Ice Trap', section: 'custom.chaos.traps', description: 'Link is frozen in ice.' },
  { key: 'shock', name: 'Shocking!', section: 'custom.chaos.traps', description: 'Link is electrocuted (no damage).' },
  { key: 'fire', name: 'On Fire!', section: 'custom.chaos.traps', description: 'Link catches fire (the Goron Tunic protects).' },
  { key: 'knockback', name: 'Knockback', section: 'custom.chaos.traps', description: 'Link is knocked over.' },
  { key: 'antiMagic', name: 'Anti-Magic', section: 'custom.chaos.traps', description: 'The magic meter is emptied.' },
  { key: 'bombRain', name: 'Bomb Rain', section: 'custom.chaos.world', description: 'Five lit bombs fall around Link.' },
  { key: 'ambush', name: 'Ambush!', section: 'custom.chaos.world', description: 'Three Keese or a Wallmaster attack. Where those can\'t appear (cleared rooms, missing enemy souls, or in Majora\'s Mask a place without them), it is a Bomb Rain instead.' },
  { key: 'rupeeRain', name: 'Rupee Rain', section: 'custom.chaos.world', description: 'Twelve rupees pop out around Link.' },
  { key: 'rupeeTax', name: 'Rupee Tax', section: 'custom.chaos.world', description: 'A quarter of your rupees are gone.' },
  { key: 'fullHeal', name: 'Full Heal', section: 'custom.chaos.world', description: 'Health is refilled.' },
  { key: 'ouch', name: 'Ouch!', section: 'custom.chaos.traps', description: 'Link loses one and a half hearts, never below a quarter heart, and is knocked over.' },
  { key: 'doubleTrouble', name: 'Double Trouble', section: 'custom.chaos.meta', description: 'Two more effects at once.' },
  { key: 'noA', name: 'No A Button', section: 'custom.chaos.controls', length: 30, description: 'The A button does nothing.' },
  { key: 'noShield', name: 'No Shield', section: 'custom.chaos.controls', length: 30, description: 'The R button does nothing: no shield.' },
  { key: 'noItems', name: 'No Items', section: 'custom.chaos.controls', length: 30, description: 'The C buttons and the D-pad do nothing.' },
  { key: 'abSwap', name: 'A/B Swap', section: 'custom.chaos.controls', length: 30, description: 'A swings the sword, B does the action.' },
  { key: 'buttonShuffle', name: 'Button Shuffle', section: 'custom.chaos.controls', length: 30, description: 'A, B, R and Z are mixed up.' },
  { key: 'inputLag', name: 'Input Lag', section: 'custom.chaos.controls', length: 20, description: 'Everything you press happens half a second late.' },
  { key: 'stickyStick', name: 'Sticky Stick', section: 'custom.chaos.controls', length: 30, description: 'Let go of the control stick and Link keeps going for a second.' },
  { key: 'snailPace', name: 'Snail Pace', section: 'custom.chaos.movement', length: 30, description: 'Link can only walk slowly.' },
  { key: 'tankControls', name: 'Tank Controls', section: 'custom.chaos.controls', length: 30, description: 'Left and right turn Link, up and down walk him forward and back, wherever the camera looks.' },
  { key: 'forcedZ', name: 'Forced Z', section: 'custom.chaos.controls', length: 30, description: 'Z is held down the whole time.' },
  { key: 'rollAddict', name: 'Roll Addict', section: 'custom.chaos.movement', length: 20, description: 'Link rolls nonstop while he moves.' },
  { key: 'cCarousel', name: 'C-Button Carousel', section: 'custom.chaos.health', length: 30, description: 'The items on the C buttons move one button over every 3 seconds. They are back in place when it ends, and whenever the game is paused.' },
  { key: 'superSpeed', name: 'Super Speed', section: 'custom.chaos.movement', length: 30, description: 'Link runs twice as fast.' },
  { key: 'slowMotion', name: 'Slow Motion Link', section: 'custom.chaos.movement', length: 20, description: 'Link moves at half speed, the world doesn\'t.' },
  { key: 'iceFloors', name: 'Ice Floors', section: 'custom.chaos.movement', length: 30, description: 'Every floor is slippery.' },
  { key: 'superJump', name: 'Super Jump', section: 'custom.chaos.movement', length: 45, description: 'Link jumps much higher and farther.' },
  { key: 'pogo', name: 'Pogo Link', section: 'custom.chaos.movement', length: 20, description: 'Link keeps bouncing.' },
  { key: 'floorIsLava', name: 'Floor Is Lava', section: 'custom.chaos.movement', length: 30, description: 'Stand still for a second and Link catches fire.' },
  { key: 'conveyor', name: 'Conveyor Belt', section: 'custom.chaos.movement', length: 30, description: 'The ground slowly pushes Link one way.' },
  { key: 'whirlpool', name: 'Whirlpool', section: 'custom.chaos.movement', length: 20, description: 'Link is pushed around in circles.' },
  { key: 'enemyMagnet', name: 'Enemy Magnet', section: 'custom.chaos.movement', length: 30, description: 'Link is pulled toward the nearest enemy.' },
  { key: 'repulsor', name: 'Repulsor', section: 'custom.chaos.movement', length: 30, description: 'Enemies push Link away when he gets close.' },
  { key: 'rewind', name: 'Rewind', section: 'custom.chaos.movement', description: 'Link is sent back to where he stood 5 seconds ago, in the same room.' },
  { key: 'randomBonks', name: 'Random Bonks', section: 'custom.chaos.movement', length: 30, description: 'Every few seconds, Link bonks into an invisible wall.' },
  { key: 'featherweight', name: 'Featherweight', section: 'custom.chaos.movement', length: 45, description: 'Link flies far when he is hit.' },
  { key: 'spinCycle', name: 'Spin Cycle', section: 'custom.chaos.movement', length: 30, description: 'Link spins around whenever he stands still.' },
  { key: 'invisibleLink', name: 'Invisible Link', section: 'custom.chaos.look', length: 30, description: 'Link can\'t be seen.' },
  { key: 'bigHead', name: 'Big Head Mode', section: 'custom.chaos.look', length: 60, description: 'Link\'s head is three times as big.' },
  { key: 'stretchedLink', name: 'Stretched Link', section: 'custom.chaos.look', length: 60, description: 'Link is tall and thin.' },
  { key: 'headstand', name: 'Headstand', section: 'custom.chaos.look', length: 30, description: 'Link is upside down.' },
  { key: 'moonwalk', name: 'Moonwalk', section: 'custom.chaos.look', length: 45, description: 'Link faces backward while he walks.' },
  { key: 'rainbowTunic', name: 'Rainbow Tunic', section: 'custom.chaos.look', length: 60, description: 'Link\'s tunic cycles through the colors of the rainbow.' },
  { key: 'shadowLink', name: 'Shadow Link', section: 'custom.chaos.look', length: 60, description: 'Link turns pitch black.' },
  { key: 'jellyLink', name: 'Jelly Link', section: 'custom.chaos.look', length: 45, description: 'Link wobbles like jelly.' },
  { key: 'barrelRoll', name: 'Barrel Roll', section: 'custom.chaos.camera', length: 30, description: 'The camera does a full roll every 5 seconds.' },
  { key: 'dutchAngle', name: 'Dutch Angle', section: 'custom.chaos.camera', length: 45, description: 'The camera is tilted.' },
  { key: 'cameraShake', name: 'Camera Shake', section: 'custom.chaos.camera', length: 20, description: 'The camera shakes.' },
  { key: 'earthquake', name: 'Earthquake', section: 'custom.chaos.camera', length: 15, description: 'The ground rumbles hard and Link stumbles.' },
  { key: 'wobbleVision', name: 'Wobble Vision', section: 'custom.chaos.camera', length: 30, description: 'The view zooms in and out.' },
  { key: 'birdsEye', name: 'Bird\'s Eye', section: 'custom.chaos.camera', length: 20, description: 'The camera looks down from high above Link.' },
  { key: 'farCamera', name: 'Far Camera', section: 'custom.chaos.camera', length: 30, description: 'The camera is far away from Link.' },
  { key: 'orbitCam', name: 'Orbit Cam', section: 'custom.chaos.camera', length: 30, description: 'The camera keeps circling around Link.' },
  { key: 'laggyCamera', name: 'Laggy Camera', section: 'custom.chaos.camera', length: 30, description: 'The camera shows where it was a second ago.' },
  { key: 'letterbox', name: 'Letterbox', section: 'custom.chaos.screen', length: 60, description: 'Thick black bars at the top and bottom of the screen.' },
  { key: 'flashbang', name: 'Flashbang', section: 'custom.chaos.screen', length: 4, description: 'A blinding white flash that slowly fades.' },
  { key: 'blink', name: 'Blink', section: 'custom.chaos.screen', length: 30, description: 'The screen goes black for half a second every 3 seconds.' },
  { key: 'nightVision', name: 'Night Vision', section: 'custom.chaos.screen', length: 45, description: 'Everything is green, like through night vision goggles.' },
  { key: 'sepia', name: 'Sepia', section: 'custom.chaos.screen', length: 60, description: 'Old photo colors.' },
  { key: 'bloodMoon', name: 'Blood Moon', section: 'custom.chaos.screen', length: 45, description: 'Everything is lit red.' },
  { key: 'naviTips', name: 'Navi Tips', section: 'custom.chaos.fakes', length: 60, description: 'Navi (Tatl in Majora\'s Mask) keeps stopping Link to give useless tips.' },
  { key: 'blackAndWhite', name: 'Black and White', section: 'custom.chaos.screen', length: 60, description: 'No colors.' },
  { key: 'heartDrain', name: 'Heart Drain', section: 'custom.chaos.health', length: 30, description: 'Lose a quarter heart every 5 seconds, never below one heart.' },
  { key: 'regeneration', name: 'Regeneration', section: 'custom.chaos.health', length: 30, description: 'Gain a quarter heart every 2 seconds.' },
  { key: 'doubleDamage', name: 'Double Damage', section: 'custom.chaos.health', length: 30, description: 'Link takes twice the damage. The extra never takes his last quarter heart.' },
  { key: 'oneHeart', name: 'One Heart Wonder', section: 'custom.chaos.health', length: 30, description: 'Link is down to one heart. The rest come back when it ends, unless he died.' },
  { key: 'magicDrain', name: 'Magic Drain', section: 'custom.chaos.health', length: 30, description: 'The magic meter slowly empties.' },
  { key: 'rupeeDrain', name: 'Rupee Drain', section: 'custom.chaos.health', length: 30, description: 'Lose a rupee every second.' },
  { key: 'jackpot', name: 'Jackpot', section: 'custom.chaos.spawns', description: 'A 200 rupee rupee pops out.' },
  { key: 'heartRain', name: 'Heart Rain', section: 'custom.chaos.spawns', description: 'Six recovery hearts fall around Link.' },
  { key: 'freeFairy', name: 'Free Fairy', section: 'custom.chaos.spawns', description: 'A healing fairy appears.' },
  { key: 'ammoSpill', name: 'Ammo Spill', section: 'custom.chaos.health', description: 'Half of your bombs, Bombchus, arrows and seeds are gone.' },
  { key: 'bombchuPanic', name: 'Bombchu Panic', section: 'custom.chaos.spawns', description: 'Three lit Bombchus scurry off around Link.' },
  { key: 'noSword', name: 'No Sword', section: 'custom.chaos.health', length: 30, description: 'The sword on B can\'t be used.' },
  { key: 'itemRoulette', name: 'Item Roulette', section: 'custom.chaos.health', length: 45, description: 'The C buttons get random items you own, new ones every 5 seconds. Yours are back when it ends, and whenever the game is paused.' },
  { key: 'dekuFlash', name: 'Deku Flash', section: 'custom.chaos.enemies', description: 'A Deku Nut flash stuns every enemy nearby for 3 seconds.' },
  { key: 'cuccoStorm', name: 'Cucco Storm', section: 'custom.chaos.spawns', description: 'Six angry cuccos swoop in. Only where the scene has a cucco.' },
  { key: 'arwing', name: 'Arwing Attack', section: 'custom.chaos.spawns', description: 'Ocarina of Time only. An Arwing, Ocarina of Time\'s hidden Star Fox ship, flies in and shoots at Link.' },
  { key: 'giantEnemies', name: 'Giant Enemies', section: 'custom.chaos.enemies', length: 60, description: 'Every enemy is drawn twice as big (their reach and hitbox stay the same).' },
  { key: 'tinyEnemies', name: 'Tiny Enemies', section: 'custom.chaos.enemies', length: 60, description: 'Every enemy is drawn tiny (their reach and hitbox stay the same).' },
  { key: 'ironEnemies', name: 'Iron Enemies', section: 'custom.chaos.enemies', length: 20, description: 'Enemies can\'t be hurt.' },
  { key: 'enemyHeal', name: 'Enemy Heal', section: 'custom.chaos.enemies', description: 'Every hurt enemy\'s health refills.' },
  { key: 'freezeTag', name: 'Freeze Tag', section: 'custom.chaos.enemies', length: 10, description: 'Every enemy freezes in place, and can\'t be hit while frozen.' },
  { key: 'likeLike', name: 'Like Like Hug', section: 'custom.chaos.spawns', description: 'A Like Like appears in front of Link. Only where the scene has Like Likes.' },
  { key: 'redead', name: 'ReDead Stare', section: 'custom.chaos.spawns', description: 'A ReDead appears behind Link. Only where the scene has ReDeads or Gibdos.' },
  { key: 'stalchild', name: 'Stalchild Rise', section: 'custom.chaos.spawns', description: 'Ocarina of Time only. Three Stalchildren rise around Link. Only where they already appear (Hyrule Field at night).' },
  { key: 'fastClock', name: 'Fast Clock', section: 'custom.chaos.time', length: 30, description: 'Time runs ten times faster in Ocarina of Time, four times in Majora\'s Mask (never past 6:00 AM there). Only where time goes by.' },
  { key: 'frozenClock', name: 'Frozen Clock', section: 'custom.chaos.time', length: 60, description: 'Time stops.' },
  { key: 'dayNightFlip', name: 'Day/Night Flip', section: 'custom.chaos.time', description: 'Ocarina of Time only. Day becomes night, or night becomes day. Only where time goes by.' },
  { key: 'moonTremors', name: 'Moon Tremors', section: 'custom.chaos.time', length: 30, description: 'Majora\'s Mask only. Every few seconds the ground shakes and the moon cries out.' },
  { key: 'timeSkip', name: 'Time Skip', section: 'custom.chaos.time', description: 'Majora\'s Mask only. The clock jumps one hour ahead (never past 6:00 AM).' },
  { key: 'fakeCrash', name: 'Fake Crash', section: 'custom.chaos.fakes', length: 3, description: 'The game seems to crash. It doesn\'t.' },
  { key: 'fakeGameOver', name: 'Fake Game Over', section: 'custom.chaos.fakes', length: 5, description: 'A Game Over screen... just kidding.' },
  { key: 'rudeNavi', name: 'Rude Navi', section: 'custom.chaos.fakes', description: 'Navi (Tatl in Majora\'s Mask) pops up with an insult.' },
  { key: 'tripleTrouble', name: 'Triple Trouble', section: 'custom.chaos.meta', description: 'Three more effects at once.' },
  { key: 'slowdown', name: 'Chaos Slowdown', section: 'custom.chaos.meta', length: 60, description: 'The chaos timer runs at half speed.' },
  { key: 'instantChaos', name: 'Instant Chaos', section: 'custom.chaos.meta', description: 'The next effect comes right away.' },
  { key: 'encore', name: 'Encore', section: 'custom.chaos.meta', description: 'The last effect happens again.' },
  { key: 'extend', name: 'Extend', section: 'custom.chaos.meta', description: 'Every running effect lasts 30 seconds longer.' },
  { key: 'cleanSlate', name: 'Clean Slate', section: 'custom.chaos.meta', description: 'Every running effect ends.' },
  { key: 'hiddenChaos', name: 'Hidden Chaos', section: 'custom.chaos.meta', length: 60, description: 'The chaos bar and the list of effects are hidden.' },
  { key: 'reroll', name: 'Reroll', section: 'custom.chaos.meta', description: 'Every running effect ends, and as many new ones start.' },
  { key: 'suddenDeath', name: 'Sudden Death', section: 'custom.chaos.meta', length: 30, description: 'One more 5-second effect every 5 seconds.' },
] as const satisfies ReadonlyArray<ChaosEffect>;

const capitalize = <K extends string>(key: K) => (key.charAt(0).toUpperCase() + key.slice(1)) as Capitalize<K>;

/* The settings of an effect: its switch, and its length when it lasts a while */
export const chaosToggleKey = <K extends string>(key: K) => `chaos${capitalize(key)}` as const;
export const chaosLengthKey = <K extends string>(key: K) => `chaos${capitalize(key)}Length` as const;

/* Literal keys, names and categories, as for the settings written out (a plain `string` would swallow every other setting's in the app's types) */
type ChaosToggleSetting<E> = E extends { readonly key: infer K extends string; readonly name: infer N extends string; readonly section: infer S extends string } ? {
  readonly key: `chaos${Capitalize<K>}`;
  readonly name: N;
  readonly category: S;
  readonly type: 'boolean';
  readonly description: string;
  readonly default: boolean;
  readonly confvar: false;
  readonly cond: (s: any) => boolean;
} : never;

type ChaosLengthSetting<E> = E extends { readonly key: infer K extends string; readonly name: infer N extends string; readonly section: infer S extends string; readonly length: number } ? {
  readonly key: `chaos${Capitalize<K>}Length`;
  readonly name: `${N} Length (seconds)`;
  readonly category: S;
  readonly type: 'number';
  readonly description: string;
  readonly default: number;
  readonly min: number;
  readonly max: number;
  readonly cond: (s: any) => boolean;
} : never;

/*
 * The switches don't become C flags (`confvar: false`): the game reads the
 * effects from CHAOS_CONFIG (lib/combo/randomizer/custom-chaos.ts), and the
 * config block only has room for 512 flags.
 */
function chaosEffectSettings<const T extends ReadonlyArray<ChaosEffect>>(effects: T): ReadonlyArray<ChaosToggleSetting<T[number]> | ChaosLengthSetting<T[number]>> {
  return effects.flatMap((e): any[] => {
    const toggle = chaosToggleKey(e.key);
    const settings: any[] = [{
      key: toggle,
      name: e.name,
      category: e.section,
      type: 'boolean',
      description: e.description,
      default: true,
      confvar: false,
      cond: (s: any) => !!s.chaosMode,
    }];
    if (e.length !== undefined) {
      settings.push({
        key: chaosLengthKey(e.key),
        name: `${e.name} Length (seconds)`,
        category: e.section,
        type: 'number',
        description: `How long ${e.name} lasts, in seconds.`,
        default: e.length,
        min: 1,
        max: 600,
        cond: (s: any) => !!s.chaosMode && !!s[toggle],
      });
    }
    return settings;
  }) as any;
}

export const CUSTOM_SETTINGS = [
  {
    key: 'giantMaskAnywhere',
    name: 'Giant\'s Mask Anywhere',
    category: 'custom.mm',
    type: 'boolean',
    description: 'Allows the Giant\'s Mask to be used outside of Twinmold\'s Lair, as long as there is enough room above Link. The mask is removed when leaving the area. No logical applications',
    default: false,
    cond: hasMM,
  },
  {
    key: 'giantMaskOot',
    name: "Giant's Mask (OoT)",
    category: 'items.extensions.crossGame.masks',
    game: 'oot',
    group: "Giant's Mask",
    type: 'boolean',
    description: "Add the Giant's Mask in Ocarina of Time. Wearing it makes Link grow, like Giant's Mask Anywhere does in Majora's Mask, as long as there is enough room above him. It drains magic and comes off when leaving the area.",
    default: false,
    cond: hasOoT,
  },
  {
    key: 'sharedMaskGiant',
    name: "Shared Giant's Mask",
    category: 'items.extensions.crossGame.masks',
    game: 'shared',
    group: "Giant's Mask",
    type: 'boolean',
    description: "Combines the Giant's Masks from OoT and MM into one item for both games",
    default: false,
    cond: (s: any) => hasOoTMM(s) && s.giantMaskOot,
  },
  {
    key: 'magicHookshotOot',
    name: 'Magic Hookshot (OoT)',
    category: 'custom.oot',
    type: 'enum',
    description: 'Adds a Magic Hookshot to the item pool. It works like your Hookshot or Longshot but can latch onto any surface, for 2 magic each time it latches onto a surface the normal hookshot cannot (latching onto normal hookshot targets stays free). Once found, press L or C-Up on the Hookshot in the pause menu to switch between the normal and magic modes (the cursor changes colour in magic mode). It needs a Hookshot to use. "Logical" lets the logic expect hookshotting anywhere once you have it.',
    values: [
      { value: 'off', name: 'Off' },
      { value: 'on', name: 'On' },
      { value: 'logical', name: 'Logical' },
    ],
    default: 'off',
    cond: hasOoT,
  },
  {
    key: 'magicHookshotMm',
    name: 'Magic Hookshot (MM)',
    category: 'custom.mm',
    type: 'enum',
    description: 'Adds a Magic Hookshot to the item pool. It works like your Hookshot or Longshot but can latch onto any surface, for 2 magic each time it latches onto a surface the normal hookshot cannot (latching onto normal hookshot targets stays free). Once found, press L or C-Up on the Hookshot in the pause menu to switch between the normal and magic modes (the cursor changes colour in magic mode). It needs a Hookshot to use. "Logical" lets the logic expect hookshotting anywhere once you have it.',
    values: [
      { value: 'off', name: 'Off' },
      { value: 'on', name: 'On' },
      { value: 'logical', name: 'Logical' },
    ],
    default: 'off',
    cond: hasMM,
  },
  {
    key: 'infiniteMagic',
    name: 'Infinite Magic',
    category: 'custom.general',
    type: 'enum',
    description: 'Adds Infinite Magic to the item pool. Once you have it, using magic never empties your meter (it turns blue, like after drinking Chateau Romani), so spells, magic arrows, the Lens of Truth and the Magic Hookshot cost nothing. It only works once you have a magic meter. "Progressive" makes it a third Magic Upgrade after the Larger Magic Upgrade. "Separate" makes it its own item that can be found at any time. With Shared Magic it works in both games.',
    values: [
      { value: 'off', name: 'Off' },
      { value: 'progressive', name: 'Progressive', description: 'Infinite Magic is the third Magic Upgrade: Magic Meter -> Larger Magic Meter -> Infinite Magic.' },
      { value: 'separate', name: 'Separate', description: 'Infinite Magic is its own item, independent of the Magic Upgrades.' },
    ],
    default: 'off',
  },
  {
    key: 'potGod',
    name: 'Pot God',
    category: 'custom.oot',
    type: 'boolean',
    description: 'Adds the Pot God, a mini boss hiding in the Market Pot House. As child, break every pot in the room: the guard screams "OH GOD!", collapses and sinks into the floor, and the Pot God bursts out of the ground: a giant bleeding pot with Dead Hand\'s arms writhing out of it. With the Hellfire Arena (see "Pot God Fight"), the guard grabs Link and drags him down with him first. Defeat it (sword or Deku Sticks) and 20 pots appear all over Hyrule Field, each holding a randomized check. The 20 pots are added to the pool whatever the pot shuffle setting is.',
    default: false,
    cond: hasOoT,
  },
  {
    key: 'potGodWarpSong',
    name: 'Pot Room Warp Song',
    category: 'custom.oot',
    type: 'boolean',
    description: "A new song, A, C-Up, A, C-Up, C-Left, C-Right, that warps you to the Market Pot House from anywhere in Ocarina of Time where warp songs work. It asks before warping. It only needs the Ocarina (and those buttons, with ocarina buttons shuffled), and no other song in either game ends with these notes, so it doesn't touch the Song of Healing or any other song. It works when you play the ocarina freely, not when something asks you for a song. Logic can use the warp.",
    default: false,
    cond: hasOoT,
  },
  {
    key: 'potGodArena',
    name: 'Pot God Fight',
    category: 'custom.oot',
    type: 'enum',
    description: 'Where the Pot God is fought once it wakes up.',
    values: [
      { value: 'arena', name: 'Hellfire Arena', description: 'The guard drags Link down with him into a hellfire arena (Volvagia\'s lair, without Volvagia or the heat), where the Pot God bursts out of the ground. Dying there restarts the fight; winning sends Link back to the Pot House.' },
      { value: 'room', name: 'Pot House', description: 'The Pot God bursts out of the floor of the Pot House and is fought right there.' },
    ],
    default: 'arena',
    cond: (s: any) => hasOoT(s) && s.potGod,
  },
  {
    key: 'bossKitHealthBar',
    name: 'Boss Kit: Health Bars',
    category: 'custom.oot',
    type: 'boolean',
    description: 'Shows a health bar at the bottom of the screen while fighting the fork\'s custom bosses (the Pot God, and any future boss made with the boss kit).',
    default: false,
    cond: hasOoT,
  },
  {
    key: 'sabotageShop',
    name: 'Rupee Sabotage Shop',
    category: 'custom.versus.shop',
    type: 'boolean',
    description: 'For two (or more) players connected through the OoTMM multiplayer client: spend your rupees to mess with your rival. Pause, go to the Map page and press L (or C-Up) to open the "Sabotage Shop". Pick an effect with the stick and press A to buy it: the rupees are taken and the effect hits your rival a moment later, with a message saying who sent it. Works on a Singleplayer seed that both players race (one person generates it and the other builds their ROM from the same .ootmm file in Patch mode) and on Multiworld seeds (it hits every other player). Both players need Project64-EM and the OoTMM client running, like for Multiworld. Purchases only go through while the client is connected.',
    default: false,
  },
  {
    key: 'sabotageEffects',
    name: 'Sabotage Effects',
    category: 'custom.versus.shop',
    type: 'set',
    description: 'Which effects the Sabotage Shop sells. Prices are for "Sabotage Prices" at 100%.',
    values: [
      { value: 'ice', name: 'Ice Trap (30)', description: 'Freezes the rival in ice.' },
      { value: 'fire', name: 'Fire Trap (40)', description: 'Sets the rival on fire (the Goron Tunic protects).' },
      { value: 'shock', name: 'Shock Trap (40)', description: 'Electrocutes the rival.' },
      { value: 'knockback', name: 'Knockback Trap (20)', description: 'Knocks the rival over in a random direction.' },
      { value: 'antiMagic', name: 'Anti-Magic Trap (30)', description: 'Empties the rival\'s magic meter.' },
      { value: 'rupeeThief', name: 'Rupee Thief (30)', description: 'The rival loses 50 rupees (five Rupoors).' },
      { value: 'bombs', name: 'Bomb Drop (50)', description: 'Three lit bombs land around the rival.' },
      { value: 'reverse', name: 'Reverse Controls (60)', description: 'The rival\'s control stick is reversed for 20 seconds.' },
      { value: 'ambush', name: 'Enemy Ambush (80)', description: 'A Wallmaster drops on the rival or a swarm of Keese attacks them. Where those enemies can\'t appear (cleared rooms, missing enemy souls, or in Majora\'s Mask a place without them), the rival gets a Bomb Drop instead.' },
      { value: 'drain', name: 'Drain Trap (99)', description: 'Drops the rival to almost no health.' },
    ],
    default: 'all',
    cond: (s: any) => s.sabotageShop,
  },
  {
    key: 'sabotagePrices',
    name: 'Sabotage Prices (%)',
    category: 'custom.versus.shop',
    type: 'number',
    description: 'Scales every Sabotage Shop price. 100 uses the prices listed in "Sabotage Effects", 50 halves them, 200 doubles them. Prices are capped at 999 rupees.',
    default: 100,
    min: 0,
    max: 1000,
    cond: (s: any) => s.sabotageShop,
  },
  {
    key: 'sabotageCooldown',
    name: 'Sabotage Cooldown (seconds)',
    category: 'custom.versus.shop',
    type: 'number',
    description: 'How long a player has to wait after buying something in the Sabotage Shop before they can buy again.',
    default: 30,
    min: 0,
    max: 600,
    cond: (s: any) => s.sabotageShop,
  },
  {
    key: 'pranks',
    name: 'Host Pranks',
    category: 'custom.versus.pranks',
    type: 'boolean',
    description: 'For two (or more) players connected through the OoTMM multiplayer client: a hidden host menu that plays harmless pranks on the other player. To become a host, press Up, Up, Down, Down, Left, Right, Left, Right on the D-pad and then Start three times, at any time while playing (a chime plays; Start still pauses and unpauses as usual, and outside the pause menu the D-pad still uses its items, so the D-pad part is easiest on the pause menu). The host then finds a "Host Pranks" page on the pause menu: Map page, L or C-Up. Pick a prank with the stick and press A to send it. The game never shows the other player who sent it, and nothing about the pranks is written to the spoiler log. Pranks are temporary and never touch the save. Works on a Singleplayer seed that both players race (the other player builds their ROM from the same .ootmm file in Patch mode) and on Multiworld seeds. Both players need Project64-EM and the OoTMM client, like for Multiworld.',
    default: false,
    spoiler: false,
  },
  {
    key: 'prankDuration',
    name: 'Prank Duration (seconds)',
    category: 'custom.versus.pranks',
    type: 'number',
    description: 'How long the pranks that last (the voice and the sky) stay on the other player.',
    default: 60,
    min: 5,
    max: 600,
    cond: (s: any) => s.pranks,
    spoiler: false,
  },
  {
    key: 'prankVoice',
    name: 'Hey! Listen! Sounds',
    category: 'custom.versus.pranks.comedy',
    type: 'boolean',
    description: 'Every sound effect in the other player\'s game becomes Navi\'s "Hey!" and "Listen!": steps, sword swings, enemies, menus, Link\'s voice... One at a time, so the words stay whole. Music and the ocarina\'s notes stay. Majora\'s Mask has no Navi voice, so everything chimes like Tatl there.',
    default: true,
    cond: (s: any) => s.pranks,
    spoiler: false,
  },
  {
    key: 'prankSky',
    name: 'Custom Sky',
    category: 'custom.versus.pranks.comedy',
    type: 'boolean',
    description: 'The other player\'s sky becomes one of your pictures. Add up to 4 pictures below before generating: they are stored in the .ootmm file, and the host picks which one to send in the host menu. Shows wherever the player is under an open sky, also where the game itself draws none (Kokiri Forest, the Lost Woods, the snowy mountains of Majora\'s Mask...). Indoors it waits, and shows for its full time once the player is outside.',
    default: true,
    cond: (s: any) => s.pranks,
    spoiler: false,
  },
  {
    key: 'prankNavi',
    name: 'Navi Message',
    category: 'custom.versus.pranks.comedy',
    type: 'boolean',
    description: 'The host types a message (up to 48 characters) on an on-screen keyboard. The other player\'s Navi (Tatl in Majora\'s Mask) stops them and says it, like one of her own messages.',
    default: true,
    cond: (s: any) => s.pranks,
    spoiler: false,
  },
  {
    key: 'gun',
    name: 'Gun',
    category: 'custom.general.gun',
    type: 'boolean',
    description: 'Adds the Gun, a Hylian flintlock pistol, to the item pool of each game. It shares the Slingshot\'s place in Ocarina of Time and the Bow\'s place in Majora\'s Mask (press L or C-Up on it in the pause menu to switch). Aim and fire it like the Slingshot, as child or adult Link in Ocarina of Time and human Link in Majora\'s Mask. It hits everything an arrow or a slingshot seed can, and kills any enemy in one shot, except bosses; Iron Knuckles ignore it. Each game has its own pouch of up to 20 bullets, and the Gun comes empty. Bullets are only sold, always 10 for 80 Rupees: by the kneeling beggar in the Castle Town Market (Ocarina of Time) and by the Clock Town bank man, as a choice next to Deposit and Withdraw (Majora\'s Mask). Majora\'s Mask bullets are lost on the 3-day reset. The logic never needs the Gun.',
    default: false,
  },
  {
    key: 'elegyHints',
    name: 'Elegy Statue Hints',
    category: 'custom.general',
    type: 'boolean',
    description: 'Elegy of Emptiness statues can tell you where an item is. Face a statue and press A, pick any item of your pool (except junk like rupees, ammo and recovery hearts) from lists grouped by game and kind, and pay 500 Rupees: the statue names the region(s) that hold it. Each save file can do this only once per seed, so in Co-op or Multiworld every player gets one use. It works on the statues of both games (in Ocarina of Time with "Elegy of Emptiness (OoT)"), and the 500 Rupees come from the wallet of the game you are in, so it needs a wallet that holds 500 there.',
    default: false,
    cond: (s: any) => hasMM(s) || (hasOoT(s) && s.elegyOot),
  },
  {
    key: 'chaosMode',
    name: 'Chaos Mode',
    category: 'custom.general.chaos',
    type: 'boolean',
    description: 'Every few seconds a random effect hits Link, in both games, like GTA V\'s Chaos Mod or Super Mario 64 Chaos Edition: reversed controls, moon gravity, a giant or tiny Link, an upside-down camera, disco lights, ice traps, falling bombs, rupee rain and more (pick them and how long each lasts on the Chaos page, shown while this is on). A bar at the top of the screen fills up to the next effect, and the effects in play are listed on the right with the time they have left. The timer only runs while you have control of Link: not on the pause screen, in cutscenes or text boxes. Effects never touch the save beyond what can happen in play (health, rupees, magic), and the rest is undone when they end; a reset or a switch to the other game ends them all. Works on its own, no multiplayer client needed.',
    default: false,
  },
  {
    key: 'chaosInterval',
    name: 'Chaos Interval (seconds)',
    category: 'custom.general.chaos',
    type: 'number',
    description: 'Seconds between two effects.',
    default: 30,
    min: 5,
    max: 600,
    cond: (s: any) => s.chaosMode,
  },
  /* The Chaos page: a switch and a length for each effect */
  ...chaosEffectSettings(CHAOS_EFFECTS),
  // @custom-settings-end
] as const;
