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
  { key: 'custom.chaos.combat', parent: 'custom.chaos', name: 'Combat and Weapons' },
  { key: 'custom.chaos.traps', parent: 'custom.chaos', name: 'Traps', description: 'These happen once.' },
  { key: 'custom.chaos.world', parent: 'custom.chaos', name: 'Bombs, Enemies and Rupees', description: 'These happen once, as soon as Link is free to get an item.' },
  { key: 'custom.chaos.spawns', parent: 'custom.chaos', name: 'Things That Appear', description: 'These happen once, as soon as Link is free to get an item. An enemy or a cucco only appears where the game already has its model loaded: those effects are only picked there.' },
  { key: 'custom.chaos.enemies', parent: 'custom.chaos', name: 'Enemies', description: 'Picked only while there are enemies around (bosses are left alone).' },
  { key: 'custom.chaos.people', parent: 'custom.chaos', name: 'People and Animals', description: 'An animal only shows up where the game already has its model loaded: those effects are only picked there.' },
  { key: 'custom.chaos.props', parent: 'custom.chaos', name: 'Pots and Crates', description: 'Only how they are drawn: they stay where they are.' },
  { key: 'custom.chaos.time', parent: 'custom.chaos', name: 'Time' },
  { key: 'custom.chaos.fakes', parent: 'custom.chaos', name: 'Fake-Outs and Fairy Talk' },
  { key: 'custom.chaos.meta', parent: 'custom.chaos', name: 'Chaos Itself' },
  { key: 'custom.chaos.antics', parent: 'custom.chaos', name: 'Link\'s Antics' },
  { key: 'custom.chaos.dressup', parent: 'custom.chaos', name: 'Dress-Up', description: 'Only how things are drawn.' },
  { key: 'custom.chaos.gags', parent: 'custom.chaos', name: 'On-Screen Gags' },
  { key: 'custom.chaos.text', parent: 'custom.chaos', name: 'Text Boxes' },
  { key: 'custom.chaos.games', parent: 'custom.chaos', name: 'Mini-Games', description: 'A little game in the middle of the screen: everything else waits while it plays.' },
  { key: 'custom.chaos.gear', parent: 'custom.chaos', name: 'Zelda\'s Items and Magic' },
  { key: 'custom.chaos.weather', parent: 'custom.chaos', name: 'Places and Weather' },
  { key: 'custom.chaos.borrowed', parent: 'custom.chaos', name: 'Borrowed from Other Games' },
  { key: 'custom.chaos.objects', parent: 'custom.chaos', name: 'Pots, Grass and Bushes' },
  { key: 'custom.chaos.challenges', parent: 'custom.chaos', name: 'Challenges' },
  { key: 'custom.chaos.lucky', parent: 'custom.chaos', name: 'Lucky Breaks', description: 'Effects that help Link for once.' },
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
  { key: 'pacifist', name: 'Pacifist', section: 'custom.chaos.combat', length: 20, description: 'Link\'s sword, items and spells do no damage to enemies (like Iron Enemies, which it replaces while it runs).' },
  { key: 'explosiveCombat', name: 'Explosive Combat', section: 'custom.chaos.combat', length: 30, description: 'Every hit on an enemy sets off an explosion that can hurt Link too.' },
  { key: 'explosiveArrows', name: 'Explosive Arrows', section: 'custom.chaos.combat', length: 30, description: 'Arrows and slingshot seeds explode where they land.' },
  { key: 'flamethrower', name: 'Flamethrower', section: 'custom.chaos.combat', length: 20, description: 'Each B swing also shoots a burst of fire forward. No magic needed.' },
  { key: 'rapidFire', name: 'Rapid Fire', section: 'custom.chaos.combat', length: 20, description: 'Every arrow or seed comes out as a burst of three, and ammo never runs out.' },
  { key: 'oneBullet', name: 'One Bullet', section: 'custom.chaos.combat', length: 90, description: 'Bombs, Bombchus, arrows and seeds are down to one at a time. The rest comes back when it ends.' },
  { key: 'autoAim', name: 'Auto-Aim', section: 'custom.chaos.combat', length: 30, description: 'Arrows and seeds curve toward the nearest enemy.' },
  { key: 'aimbotEnemies', name: 'Aimbot Enemies', section: 'custom.chaos.combat', length: 30, description: 'Enemies\' rocks and nuts curve toward Link.' },
  { key: 'itchyTrigger', name: 'Itchy Trigger Finger', section: 'custom.chaos.controls', length: 30, description: 'C-Down presses itself every few seconds.' },
  { key: 'heavyRecoil', name: 'Heavy Recoil', section: 'custom.chaos.combat', length: 30, description: 'Every arrow or slingshot seed shoves Link backward.' },
  { key: 'oneHitKo', name: 'One Hit KO', section: 'custom.chaos.combat', length: 20, description: 'Any hit takes all of Link\'s hearts. A fairy in a bottle still saves him.' },
  { key: 'useTheForce', name: 'Use the Force', section: 'custom.chaos.combat', length: 30, description: 'Holding R pushes the enemies in front of Link away.' },
  { key: 'ignite', name: 'Ignite', section: 'custom.chaos.combat', description: 'Every enemy near Link is hit by fire, as by a Fire Arrow.' },
  { key: 'smartBomb', name: 'Smart Bomb', section: 'custom.chaos.combat', description: 'Every small enemy near Link is hit by light, as by a Light Arrow. Bosses and tough enemies are spared.' },
  { key: 'explosiveKills', name: 'Explosive Kills', section: 'custom.chaos.combat', length: 30, description: 'Enemies explode when they die.' },
  { key: 'ragdoll', name: 'Ragdoll Everyone', section: 'custom.chaos.combat', length: 5, description: 'Every enemy falls over and can\'t move. Link trips and falls over too when it starts.' },
  { key: 'cuccoCannon', name: 'Cucco Cannon', section: 'custom.chaos.combat', length: 20, description: 'Arrows and seeds turn into cuccos. Only where cuccos live.' },
  { key: 'rainbowSword', name: 'Rainbow Sword', section: 'custom.chaos.combat', length: 30, description: 'Sword swings leave a rainbow trail.' },
  { key: 'midasTouch', name: 'Midas Touch', section: 'custom.chaos.combat', length: 30, description: 'Enemies Link hits sparkle gold and drop rupees.' },
  { key: 'stuckDirection', name: 'Stuck Direction', section: 'custom.chaos.controls', length: 30, description: 'One direction of the control stick (up, down, left or right) stops working.' },
  { key: 'launch', name: 'Launch', section: 'custom.chaos.movement', description: 'Link is flung high into the air. No fall damage from it.' },
  { key: 'uTurn', name: 'U-Turn', section: 'custom.chaos.movement', description: 'Link turns around on the spot, keeping his speed.' },
  { key: 'autopilot', name: 'Autopilot', section: 'custom.chaos.controls', length: 8, description: 'Link walks by himself toward random spots.' },
  { key: 'afk', name: 'AFK', section: 'custom.chaos.controls', length: 6, description: 'Link ignores the controller.' },
  { key: 'soTired', name: 'I\'m So Tired', section: 'custom.chaos.movement', length: 30, description: 'Link drags his feet and keeps stopping. A roll wakes him up for a moment.' },
  { key: 'untiedShoes', name: 'Untied Shoes', section: 'custom.chaos.movement', length: 30, description: 'Link trips and falls flat every few seconds while running.' },
  { key: 'cruiseControl', name: 'Cruise Control', section: 'custom.chaos.movement', length: 20, description: 'Once Link runs, he keeps going until he hits a wall or you point the stick elsewhere.' },
  { key: 'kickflip', name: 'Kickflip', section: 'custom.chaos.movement', length: 30, description: 'Link does a backflip by himself every few seconds.' },
  { key: 'sensitiveTouch', name: 'Sensitive Touch', section: 'custom.chaos.movement', length: 30, description: 'Any hit sends Link flying (stronger than Featherweight, which it replaces while it runs).' },
  { key: 'teleporter', name: 'Teleporter Malfunction', section: 'custom.chaos.movement', length: 30, description: 'Every few seconds Link blinks a few steps away, never into a wall or a pit.' },
  { key: 'lag', name: 'Lag', section: 'custom.chaos.movement', length: 30, description: 'Now and then Link snaps back to where he was half a second ago.' },
  { key: 'hyperLink', name: 'Hyper Link', section: 'custom.chaos.movement', length: 20, description: 'Link\'s moves play twice as fast: swings, rolls, climbing, items.' },
  { key: 'randomGravity', name: 'Random Gravity', section: 'custom.chaos.link', length: 30, description: 'Gravity switches between floaty, normal and heavy every few seconds.' },
  { key: 'smokeTrail', name: 'Smoke Trail', section: 'custom.chaos.look', length: 30, description: 'Link leaves puffs of smoke wherever he goes.' },
  { key: 'blackHole', name: 'Black Hole', section: 'custom.chaos.link', length: 15, description: 'A dark orb near Link pulls in enemies, pots, rupees and bombs, but not Link.' },
  { key: 'skyfall', name: 'Skyfall', section: 'custom.chaos.movement', description: 'Link is lifted high above where he stands and drops back down. No fall damage from it. Not under a low ceiling.' },
  { key: 'noOcarina', name: 'No Ocarina', section: 'custom.chaos.controls', length: 30, description: 'The ocarina can\'t be played, from a C button or D-pad down.' },
  { key: 'noMasks', name: 'No Masks', section: 'custom.chaos.controls', length: 30, description: 'Masks can\'t be put on, and a worn mask comes off (one put on from the D-pad comes right back off). Transformation masks are left alone.' },
  { key: 'ghostTown', name: 'Ghost Town', section: 'custom.chaos.people', length: 30, description: 'Every person and animal in the area vanishes. Shops and quests come back when it ends.' },
  { key: 'riot', name: 'Riot', section: 'custom.chaos.people', length: 20, description: 'People hurt Link when he touches them.' },
  { key: 'scaredyCats', name: 'Scaredy Cats', section: 'custom.chaos.enemies', length: 20, description: 'Enemies near Link are pushed away from him and turn their backs.' },
  { key: 'stopAndStare', name: 'Stop and Stare', section: 'custom.chaos.enemies', length: 6, description: 'Every enemy and person stops and turns to face Link.' },
  { key: 'wanted', name: 'Wanted', section: 'custom.chaos.enemies', length: 60, description: 'Wanted stars fill up one by one. Each star makes enemies faster and hit harder and brings more of them around Link. After the fifth it lasts a while, then ends.' },
  { key: 'spinningEnemies', name: 'Spinning Enemies', section: 'custom.chaos.enemies', length: 20, description: 'Every enemy spins in place.' },
  { key: 'jumpJump', name: 'Jump! Jump!', section: 'custom.chaos.enemies', length: 20, description: 'Every enemy hops up and down nonstop.' },
  { key: 'slidyEnemies', name: 'Slidy Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies slide around as if on ice.' },
  { key: 'invisibleEnemies', name: 'Invisible Enemies', section: 'custom.chaos.enemies', length: 20, description: 'Enemies are still there and still attack, but can\'t be seen.' },
  { key: 'propHunt', name: 'Prop Hunt', section: 'custom.chaos.enemies', length: 20, description: 'Every enemy looks like a pot. Only where there are pots.' },
  { key: 'doggo', name: 'Companion Doggo', section: 'custom.chaos.people', length: 60, description: 'A dog follows Link around. Only where dogs live.' },
  { key: 'danceTroupe', name: 'Dance Troupe', section: 'custom.chaos.people', length: 20, description: 'A ring of cuccos dances around Link. Only where cuccos live.' },
  { key: 'famous', name: 'You Are Famous', section: 'custom.chaos.people', length: 20, description: 'Every person in the area comes over and follows Link around. They go back when it ends.' },
  { key: 'fishRain', name: 'Fish Rain', section: 'custom.chaos.spawns', description: 'Fish fall from the sky and flop around.' },
  { key: 'stormyWeather', name: 'Stormy Weather', section: 'custom.chaos.screen', length: 45, description: 'Dark clouds, rain and thunder, with lightning that strikes near Link.' },
  { key: 'airstrike', name: 'Airstrike', section: 'custom.chaos.world', description: 'A line of explosions marches across the ground toward Link.' },
  { key: 'fireworks', name: 'Fireworks', section: 'custom.chaos.screen', length: 20, description: 'Colorful sparkles burst in the air around Link.' },
  { key: 'bees', name: 'Bees', section: 'custom.chaos.spawns', description: 'A swarm of bees chases Link. Majora\'s Mask only, where there are beehives.' },
  { key: 'snow', name: 'Snow', section: 'custom.chaos.screen', length: 45, description: 'Snow falls everywhere and the world turns cold and white.' },
  { key: 'jumpyPots', name: 'Jumpy Pots', section: 'custom.chaos.props', length: 20, description: 'Pots, crates and rocks hop around.' },
  { key: 'flyingPots', name: 'Flying Pots', section: 'custom.chaos.props', length: 20, description: 'Pots, crates and rocks float up into the air.' },
  { key: 'simonSays', name: 'Simon Says', section: 'custom.chaos.fakes', length: 3, description: 'A button shows on screen: press it before its time runs out, or Link loses all his hearts. Its length is the time to press it.' },
  { key: 'heatVision', name: 'Heat Vision', section: 'custom.chaos.screen', length: 20, description: 'The world goes dark blue while Link and enemies glow red.' },
  { key: 'lowRender', name: 'Low Render Distance', section: 'custom.chaos.screen', length: 30, description: 'Anything a short way off fades into darkness.' },
  { key: 'fullbright', name: 'Fullbright', section: 'custom.chaos.screen', length: 30, description: 'Lighting is off: everything is drawn at full brightness.' },
  { key: 'noSky', name: 'No Sky', section: 'custom.chaos.screen', length: 30, description: 'The sky is gone.' },
  { key: 'shatteredScreen', name: 'Shattered Screen', section: 'custom.chaos.screen', length: 30, description: 'Cracks spread over the screen as if the TV broke, worse and worse until the game is barely visible.' },
  { key: 'tvStatic', name: 'Static', section: 'custom.chaos.screen', length: 20, description: 'TV static flickers over the picture.' },
  { key: 'portraitMode', name: 'Portrait Mode', section: 'custom.chaos.screen', length: 30, description: 'Black bars on the left and right squeeze the view into a tall strip.' },
  { key: 'autoRotate', name: 'Auto-Rotate', section: 'custom.chaos.camera', length: 30, description: 'Every few seconds the screen turns sideways, like a phone, and back.' },
  { key: 'binoculars', name: 'Binoculars', section: 'custom.chaos.camera', length: 20, description: 'The view zooms in hard, inside a binocular frame.' },
  { key: 'lockCamera', name: 'Lock Camera', section: 'custom.chaos.camera', length: 15, description: 'The camera stays where it is and only turns to follow Link.' },
  { key: 'noMinimap', name: 'No Minimap', section: 'custom.chaos.screen', length: 60, description: 'The minimap is gone.' },
  { key: 'needGlasses', name: 'I Need Glasses', section: 'custom.chaos.screen', length: 20, description: 'The picture goes blurry. Majora\'s Mask only.' },
  { key: 'dvdScreensaver', name: 'DVD Screensaver', section: 'custom.chaos.meta', length: 30, description: 'The list of effects bounces around the screen.' },
  { key: 'rollCredits', name: 'Roll Credits', section: 'custom.chaos.screen', length: 30, description: 'Credits scroll over the screen while you keep playing.' },
  { key: 'bulletTime', name: 'Bullet Time', section: 'custom.chaos.time', length: 15, description: 'Everything moves at half speed, Link included.' },
  { key: 'fakeTeleport', name: 'Fake Teleport', section: 'custom.chaos.fakes', length: 4, description: 'The screen fades out as if Link is warping, then fades back in where he was.' },
  { key: 'pause', name: 'Pause', section: 'custom.chaos.fakes', description: 'The game opens the pause menu by itself.' },
  { key: 'noChaos', name: 'No Chaos', section: 'custom.chaos.meta', length: 30, description: 'The bar stops: no new effects while it lasts.' },
  { key: 'halfDuration', name: 'Half Duration', section: 'custom.chaos.meta', length: 60, description: 'Effects that start while it runs last half as long.' },
  { key: 'doubleDuration', name: 'Double Duration', section: 'custom.chaos.meta', length: 60, description: 'Effects that start while it runs last twice as long.' },
  { key: 'doomsday', name: 'Doomsday', section: 'custom.chaos.meta', length: 30, description: 'Storm, earthquake, darkness and falling bombs, all at once.' },
  { key: 'reInvoke', name: 'Re-Invoke', section: 'custom.chaos.meta', description: 'The last three effects happen again.' },
  /* The effect pack Custom_Chaos_Fun: loaded only while one of these is on */
  { key: 'tPose', name: 'T-Pose', section: 'custom.chaos.antics', length: 20, description: 'Link is stuck in a T-pose, arms out, but still slides wherever you steer him (his sword stays out where his arm is).' },
  { key: 'tinyLegs', name: 'Tiny Legs', section: 'custom.chaos.look', length: 30, description: 'Link\'s legs shrink to stubs and he waddles.' },
  { key: 'noodleArms', name: 'Noodle Arms', section: 'custom.chaos.look', length: 30, description: 'Link\'s arms stretch long and floppy.' },
  { key: 'bobblehead', name: 'Bobblehead', section: 'custom.chaos.look', length: 30, description: 'Link\'s big head wobbles on a spring as he moves.' },
  { key: 'owlHead', name: 'Owl Head', section: 'custom.chaos.look', length: 20, description: 'Link\'s head slowly turns all the way around, again and again.' },
  { key: 'longNeck', name: 'Long Neck', section: 'custom.chaos.look', length: 20, description: 'Link\'s neck stretches until his head floats high above his body.' },
  { key: 'pancakeLanding', name: 'Pancake Landing', section: 'custom.chaos.antics', length: 30, description: 'Every landing squashes Link flat for a second, then he pops back up.' },
  { key: 'balloonLink', name: 'Balloon Link', section: 'custom.chaos.antics', length: 20, description: 'Link puffs up round and drifts slowly upward after every jump, then floats down (no fall damage).' },
  { key: 'hiccups', name: 'Hiccups', section: 'custom.chaos.antics', length: 30, description: 'Every few seconds Link hops by himself with a hiccup.' },
  { key: 'sneezes', name: 'Sneezes', section: 'custom.chaos.antics', length: 30, description: 'Now and then Link sneezes so hard he is pushed back a few steps.' },
  { key: 'dizzyRolls', name: 'Dizzy Rolls', section: 'custom.chaos.antics', length: 30, description: 'After every roll Link staggers around for a second, stars circling his head.' },
  { key: 'dramaQueen', name: 'Drama Queen', section: 'custom.chaos.antics', length: 30, description: 'Every hit, even from a Keese, makes Link flop to the ground and roll around dramatically before he gets up.' },
  { key: 'victoryPose', name: 'Victory Pose', section: 'custom.chaos.antics', length: 40, description: 'Every 10 seconds Link stops and strikes his item-get pose, to a chime and confetti (Goron, Zora and Deku Link hop instead).' },
  { key: 'breakdance', name: 'Breakdance', section: 'custom.chaos.antics', length: 30, description: 'Keep moving: standing still for two seconds (a warning counts down) makes Link spin on his head until the effect ends.' },
  { key: 'glitchyLink', name: 'Glitchy Link', section: 'custom.chaos.antics', length: 20, description: 'Link\'s arms, legs and head twitch in random directions, like a broken model (his sword twitches with his arm).' },
  { key: 'cartoonLedge', name: 'Cartoon Ledge', section: 'custom.chaos.antics', length: 40, description: 'Walk off a ledge and Link hangs in midair for a second, looks down, then falls like in a cartoon.' },
  { key: 'partyHats', name: 'Party Hats', section: 'custom.chaos.dressup', length: 30, description: 'Every enemy and person wears a little party hat.' },
  { key: 'googlyEyes', name: 'Googly Eyes', section: 'custom.chaos.dressup', length: 30, description: 'Big googly eyes are stuck on every enemy.' },
  { key: 'mustacheDay', name: 'Mustache Day', section: 'custom.chaos.dressup', length: 30, description: 'Everyone, Link included, grows a big mustache.' },
  { key: 'upsideDownWorld', name: 'Upside-Down World', section: 'custom.chaos.dressup', length: 20, description: 'Every enemy and person is drawn upside down.' },
  { key: 'moonwalkingEnemies', name: 'Moonwalking Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies are drawn facing backward while they chase Link.' },
  { key: 'flatEnemies', name: 'Flat Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies are drawn flat as paper.' },
  { key: 'noodleEnemies', name: 'Noodle Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies are drawn stretched tall and thin.' },
  { key: 'jellyEnemies', name: 'Jelly Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies wobble like jelly.' },
  { key: 'homeRun', name: 'Home Run', section: 'custom.chaos.enemies', length: 30, description: 'Every sword hit sends the enemy flying high into the air and far away (bosses stay put).' },
  { key: 'pancakeEnemies', name: 'Pancake Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies are squashed flat like cartoon pancakes when hit, stay flat for a second, then pop back up.' },
  { key: 'hugeNavi', name: 'Huge Navi', section: 'custom.chaos.dressup', length: 30, description: 'Navi (Tatl in Majora\'s Mask) is drawn ten times bigger.' },
  { key: 'clingyFairy', name: 'Clingy Fairy', section: 'custom.chaos.dressup', length: 20, description: 'Navi (Tatl in Majora\'s Mask) hovers right in front of the camera.' },
  { key: 'kamikaze', name: 'Kamikaze', section: 'custom.chaos.enemies', length: 20, description: 'Enemies and people run straight at Link and explode when they reach him, then are sent back where they came from for a few seconds.' },
  { key: 'tinySword', name: 'Tiny Sword', section: 'custom.chaos.look', length: 30, description: 'Link\'s sword, and the hand holding it, are drawn tiny; its reach stays the same.' },
  { key: 'giantSword', name: 'Giant Sword', section: 'custom.chaos.look', length: 30, description: 'Link\'s sword, and the hand holding it, are drawn huge; its reach stays the same.' },
  { key: 'swordBeam', name: 'Sword Beam', section: 'custom.chaos.combat', length: 20, description: 'Every swing shoots a sword beam (a beam of light), like the first Zelda.' },
  { key: 'balloonBombs', name: 'Balloon Bombs', section: 'custom.chaos.combat', length: 30, description: 'Bombs float upward like balloons until they explode.' },
  { key: 'bouncyBombs', name: 'Bouncy Bombs', section: 'custom.chaos.combat', length: 30, description: 'Bombs bounce around like rubber balls before they blow.' },
  { key: 'giantBombs', name: 'Giant Bombs', section: 'custom.chaos.combat', length: 30, description: 'Bombs are drawn huge (the blast stays the same).' },
  { key: 'tickingHead', name: 'Ticking Head', section: 'custom.chaos.combat', length: 15, description: 'A lit bomb sits on Link\'s head, ticking, and goes off with a small blast (half a heart) when the effect ends.' },
  { key: 'ocarinaSolo', name: 'Ocarina Solo', section: 'custom.chaos.antics', length: 30, description: 'Every few seconds Link takes out the ocarina by himself and plays random notes very, very fast (never a song). Only with the ocarina on a C button.' },
  { key: 'rupeeSplash', name: 'Rupee Splash', section: 'custom.chaos.health', length: 30, description: 'Every hit knocks 5 to 10 rupees out of Link, which he can grab back.' },
  { key: 'shyItems', name: 'Shy Items', section: 'custom.chaos.health', length: 30, description: 'Rupees and hearts slide away when Link gets close (they go back where they were when the effect ends).' },
  { key: 'confettiSword', name: 'Confetti Sword', section: 'custom.chaos.combat', length: 30, description: 'Every sword swing shoots out confetti.' },
  { key: 'partyPoppers', name: 'Party Poppers', section: 'custom.chaos.combat', length: 30, description: 'Enemies burst into confetti when they die.' },
  { key: 'explosiveLanding', name: 'Explosive Landing', section: 'custom.chaos.combat', length: 30, description: 'Every landing from a jump or a fall sets off an explosion that hurts enemies but not Link.' },
  { key: 'rocketJump', name: 'Rocket Jump', section: 'custom.chaos.combat', length: 30, description: 'Explosions near Link, and his Megaton Hammer, launch him high into the air without hurting him.' },
  { key: 'explodingRupees', name: 'Exploding Rupees', section: 'custom.chaos.health', length: 30, description: 'Picking up rupees sets off a small explosion (a quarter heart).' },
  { key: 'achievements', name: 'Achievement Unlocked', section: 'custom.chaos.gags', length: 40, description: 'Silly achievements pop up for every little thing Link does: "Walked Forward", "Took Damage", "Opened a Door"...' },
  { key: 'commentator', name: 'Sports Commentator', section: 'custom.chaos.gags', length: 40, description: 'Commentary pops up on hits, falls and kills: "What a swing!", "Oh, that\'s gotta hurt!"' },
  { key: 'damageNumbers', name: 'Damage Numbers', section: 'custom.chaos.gags', length: 30, description: 'Huge, wildly inflated numbers fly out of every hit: "9,999!", "CRIT!"' },
  { key: 'popupAds', name: 'Pop-Up Ads', section: 'custom.chaos.gags', length: 30, description: 'Fake ads pop up in boxes: "Deku Sticks, 50% off!", "Local Gorons want to roll with you!"' },
  { key: 'fakeChat', name: 'Fake Chat', section: 'custom.chaos.gags', length: 40, description: 'A stream chat scrolls up the side of the screen, reacting to everything Link does.' },
  { key: 'memeText', name: 'Top Text, Bottom Text', section: 'custom.chaos.gags', length: 15, description: 'Big white meme captions appear over the picture.' },
  { key: 'censored', name: 'Censored', section: 'custom.chaos.gags', length: 20, description: 'A black "CENSORED" bar covers Link.' },
  { key: 'rateRoom', name: 'Rate This Room', section: 'custom.chaos.gags', length: 60, description: 'A star rating box pops up after every door or loading zone: "How was your stay?"' },
  { key: 'translationError', name: 'Translation Error', section: 'custom.chaos.text', length: 60, description: 'Every text box comes out garbled, as if badly translated: the letters of each word shuffled.' },
  { key: 'slowTalker', name: 'Slow Talker', section: 'custom.chaos.text', length: 60, description: 'Text boxes print one letter at a time, very slowly, and can\'t be skipped.' },
  { key: 'wingdings', name: 'Wingdings', section: 'custom.chaos.text', length: 60, description: 'Every text box shows symbols instead of letters.' },
  { key: 'loadingScreen', name: 'Loading Screen', section: 'custom.chaos.fakes', length: 3, description: 'A fake "Loading..." screen with a spinner and a useless tip. Everything stops while it shows.' },
  { key: 'buffering', name: 'Buffering', section: 'custom.chaos.fakes', length: 2, description: 'The game freezes under a spinning buffering wheel.' },
  { key: 'emoji', name: 'Emoji Reactions', section: 'custom.chaos.gags', length: 30, description: 'Big cartoon faces pop over Link\'s head when he gets hit, defeats an enemy or falls.' },
  { key: 'captcha', name: 'Captcha', section: 'custom.chaos.games', length: 6, description: '"Prove you\'re not a robot": press the buttons shown, in order, before time runs out. A wrong button or running out of time gives Link a big, painful zap.' },
  { key: 'slotMachine', name: 'Slot Machine', section: 'custom.chaos.games', length: 5, description: 'Three reels spin on screen: three of a kind wins a prize (or a penalty), two of a kind a few rupees.' },
  { key: 'coinFlip', name: 'Coin Flip', section: 'custom.chaos.games', length: 3, description: 'A coin flips on screen: heads heals Link two hearts, tails hurts him one.' },
  { key: 'areYouSure', name: 'Are You Sure?', section: 'custom.chaos.games', length: 30, description: 'Every few seconds a box asks "Are you sure?" and Link waits for an answer: A says Yes, B says No, either closes it (and does nothing else).' },
  { key: 'pinball', name: 'Pinball', section: 'custom.chaos.movement', length: 30, description: 'Link bounces off enemies like a pinball, with points.' },
  { key: 'trampolineWalls', name: 'Trampoline Walls', section: 'custom.chaos.movement', length: 30, description: 'Running into a wall bounces Link back hard.' },
  { key: 'helicopter', name: 'Helicopter', section: 'custom.chaos.movement', length: 30, description: 'Charging a spin attack lifts Link off the ground, spinning like a helicopter; letting go sends him up for real (no fall damage).' },
  { key: 'jetpack', name: 'Jetpack', section: 'custom.chaos.movement', length: 20, description: 'Holding A makes Link fly upward with a trail of smoke, a few seconds at a time (it refuels on the ground).' },
  { key: 'tornado', name: 'Tornado', section: 'custom.chaos.movement', length: 30, description: 'Every spin attack whirls Link up into the air (no fall damage).' },
  { key: 'bubbleLink', name: 'Bubble Link', section: 'custom.chaos.movement', length: 15, description: 'Link floats inside a giant bubble: he falls very slowly and bounces off walls, drifting over gaps.' },
  { key: 'rubberLink', name: 'Rubber Link', section: 'custom.chaos.movement', length: 30, description: 'Falls from a height bounce Link back up like a rubber ball, with no fall damage.' },
  { key: 'killCam', name: 'Kill Cam', section: 'custom.chaos.camera', length: 30, description: 'Every enemy defeat plays in slow motion with a dramatic zoom.' },
  { key: 'hitStop', name: 'Hit Stop', section: 'custom.chaos.combat', length: 30, description: 'Every hit freezes everything for half a second with a flash, anime style.' },
  { key: 'dramaticZoom', name: 'Dramatic Zoom', section: 'custom.chaos.camera', length: 30, description: 'Now and then the camera zooms right into Link\'s face.' },
  { key: 'speedLines', name: 'Speed Lines', section: 'custom.chaos.screen', length: 30, description: 'Anime speed lines streak across the screen while Link runs.' },
  { key: 'confettiRain', name: 'Confetti Rain', section: 'custom.chaos.screen', length: 20, description: 'Confetti falls from the sky everywhere.' },
  { key: 'bubbles', name: 'Bubbles', section: 'custom.chaos.screen', length: 20, description: 'Soap bubbles float up all around Link.' },
  { key: 'giantFootsteps', name: 'Giant Footsteps', section: 'custom.chaos.movement', length: 30, description: 'Every step Link takes shakes the camera with a thud, like a giant walking.' },
  { key: 'slipNSlide', name: 'Slip \'n Slide', section: 'custom.chaos.movement', length: 30, description: 'Every slope becomes a slide: Link slips down and can\'t walk up.' },
  /* The effect pack Custom_Chaos_Plus: the fourth list */
  { key: 'fireTrail', name: 'Fire Trail', section: 'custom.chaos.gear', length: 30, description: 'Link leaves a trail of small flames that burn enemies but not him.' },
  { key: 'frostTouch', name: 'Frost Touch', section: 'custom.chaos.gear', length: 30, description: 'Every sword hit freezes the enemy in a block of ice for a few seconds.' },
  { key: 'dinsHiccups', name: 'Din\'s Fire Hiccups (OoT)', section: 'custom.chaos.gear', length: 30, description: 'Din\'s Fire bursts out of Link every few seconds, with no magic used. Ocarina of Time only.' },
  { key: 'lensLock', name: 'Lens Lock', section: 'custom.chaos.gear', length: 30, description: 'The Lens of Truth turns on by itself, uses no magic, and can\'t be turned off.' },
  { key: 'hookshotYank', name: 'Hookshot Yank', section: 'custom.chaos.gear', length: 30, description: 'Every few seconds Link is yanked toward the nearest wall, as if hookshotted.' },
  { key: 'megatonSteps', name: 'Megaton Steps', section: 'custom.chaos.gear', length: 30, description: 'Every few steps Link pounds the ground like the Megaton Hammer, stunning enemies nearby.' },
  { key: 'spinToWin', name: 'Spin to Win', section: 'custom.chaos.gear', length: 30, description: 'Every B press with a sword is a full spin attack, with no charging and no magic (the game\'s quick spin: Link\'s stick spins for him for a moment first).' },
  { key: 'jumpAttackOnly', name: 'Jump Attack Only', section: 'custom.chaos.gear', length: 30, description: 'Every B press with a sword is a jump attack (pressed for him as Z and A).' },
  { key: 'leakyBombBag', name: 'Leaky Bomb Bag', section: 'custom.chaos.gear', length: 30, description: 'A lit bomb drops out of Link\'s pocket every few seconds. It costs no bombs.' },
  { key: 'arrowRain', name: 'Arrow Rain', section: 'custom.chaos.gear', length: 20, description: 'Arrows fall from the sky all around Link and hit the enemies below.' },
  { key: 'owlAdvice', name: 'Owl Advice', section: 'custom.chaos.gear', description: 'A wise owl\'s text box gives useless advice, then asks "Do you want to hear what I said again?" Yes repeats it.' },
  { key: 'statueLink', name: 'Statue Link', section: 'custom.chaos.gear', length: 8, description: 'Link turns to stone: he can\'t move, but nothing hurts him.' },
  { key: 'stormCloud', name: 'Personal Storm Cloud', section: 'custom.chaos.weather', length: 30, description: 'A little rain cloud follows Link and rains only on him, with the odd lightning zap (a quarter heart).' },
  { key: 'heatWave', name: 'Heat Wave', section: 'custom.chaos.weather', length: 40, description: 'A 15-second hot-room countdown starts wherever Link is; at zero he catches fire, and it starts over. A Goron Tunic or the Goron form keeps him safe, and water cools him off.' },
  { key: 'quicksand', name: 'Quicksand', section: 'custom.chaos.weather', length: 30, description: 'Standing still makes Link slowly sink into the floor and slows him down; walking pulls him back out.' },
  { key: 'northernLights', name: 'Northern Lights', section: 'custom.chaos.weather', length: 45, description: 'The sky and fog slowly cycle through aurora colors.' },
  { key: 'eclipse', name: 'Eclipse', section: 'custom.chaos.weather', length: 30, description: 'The light fades to a dim orange glow, as if the sun went out, then slowly comes back.' },
  { key: 'rewindHour', name: 'Rewind Hour (MM)', section: 'custom.chaos.time', description: 'The three-day clock goes back one hour (never into the day before, nor back over 6 PM). Majora\'s Mask only.' },
  { key: 'hauntedRoom', name: 'Haunted Room', section: 'custom.chaos.weather', length: 30, description: 'The lights flicker, a cold fog rolls in, ghosts laugh and every pot in the room trembles.' },
  { key: 'hailstorm', name: 'Hailstorm', section: 'custom.chaos.weather', length: 30, description: 'Hail pours down; standing in the open costs a quarter heart now and then, unless Link holds up his shield. Only outdoors.' },
  { key: 'meteorShower', name: 'Meteor Shower', section: 'custom.chaos.weather', length: 30, description: 'Shooting stars streak across the sky; every so often one lands nearby with a harmless boom and leaves rupees. Only outdoors.' },
  { key: 'sneakyBomb', name: 'Sneaky Bomb', section: 'custom.chaos.borrowed', description: 'A lit bomb quietly appears right behind Link (Minecraft\'s creepers).' },
  { key: 'fallingCrate', name: 'Falling Crate', section: 'custom.chaos.borrowed', description: 'A crate drops onto Link\'s head and squashes him flat for a second (cartoon anvils). It doesn\'t hurt.' },
  { key: 'shadowHand', name: 'Shadow Hand', section: 'custom.chaos.borrowed', length: 30, description: 'A dark shadow grows under Link; if he stands still for 4 seconds, he is grabbed back to where he came into the area (Zelda\'s Wallmasters).' },
  { key: 'youDied', name: 'YOU DIED', section: 'custom.chaos.borrowed', length: 30, description: 'A huge red "YOU DIED" fills the screen after every hit, though Link is fine (Dark Souls).' },
  { key: 'staminaBar', name: 'Stamina Bar', section: 'custom.chaos.borrowed', length: 45, description: 'Running, rolling and swinging drain a stamina bar; when it runs out, Link stops to catch his breath (Dark Souls, Breath of the Wild).' },
  { key: 'dodgeMaster', name: 'Dodge Master', section: 'custom.chaos.borrowed', length: 30, description: 'Link takes no damage while rolling, and double damage the rest of the time (Dark Souls\' dodge rolls).' },
  { key: 'glassAnkles', name: 'Glass Ankles', section: 'custom.chaos.borrowed', length: 45, description: 'Even small drops hurt Link, like long falls do (Super Mario 64\'s fall damage).' },
  { key: 'jumpButton', name: 'Jump Button', section: 'custom.chaos.borrowed', length: 30, description: 'A makes Link hop in place like a platformer hero, whenever A has nothing else to do (Super Mario 64).' },
  { key: 'goombaStomp', name: 'Goomba Stomp', section: 'custom.chaos.borrowed', length: 45, description: 'Landing on an enemy defeats it and bounces Link back up (Super Mario Bros.). Enemies that arrows can\'t hurt shrug it off.' },
  { key: 'starPower', name: 'Star Power', section: 'custom.chaos.borrowed', length: 15, description: 'Link flashes rainbow colors, runs fast, can\'t be hurt and defeats any enemy he touches (Super Mario\'s Starman).' },
  { key: 'lightningBolt', name: 'Lightning Bolt', section: 'custom.chaos.borrowed', length: 10, description: 'A flash of lightning shrinks every enemy for a while and stuns them for the first few seconds (Mario Kart).' },
  { key: 'stormCircle', name: 'Storm Circle', section: 'custom.chaos.borrowed', length: 45, description: 'A glowing ring closes in around the spot Link stood on; outside it, he loses a quarter heart every second (battle royale games).' },
  { key: 'hunger', name: 'Hunger', section: 'custom.chaos.borrowed', length: 60, description: 'A hunger bar empties over time; any health Link gets refills it, and an empty bar costs a quarter heart every few seconds (Minecraft).' },
  { key: 'nothingPersonal', name: 'Nothing Personal', section: 'custom.chaos.enemies', length: 30, description: 'An enemy teleports right behind Link every few seconds (the "teleports behind you" meme).' },
  { key: 'swapPlaces', name: 'Swap Places', section: 'custom.chaos.movement', length: 30, description: 'Every few seconds Link swaps places with a random enemy standing on the ground.' },
  { key: 'stopMotion', name: 'Stop Motion', section: 'custom.chaos.look', length: 30, description: 'Link is drawn at a few frames a second, like clay animation, while the world runs smoothly (not while he swings his sword).' },
  { key: 'gridWalk', name: 'Grid Walk', section: 'custom.chaos.movement', length: 30, description: 'Link only walks in eight directions and snaps from one to the next.' },
  { key: 'orbit', name: 'Orbit', section: 'custom.chaos.movement', length: 20, description: 'Link circles the nearest enemy, whatever the stick says (the stick only picks the way round).' },
  { key: 'rollingStone', name: 'Rolling Stone', section: 'custom.chaos.movement', length: 30, description: 'Once Link rolls, he keeps rolling until he hits something.' },
  { key: 'lunge', name: 'Lunge', section: 'custom.chaos.movement', length: 30, description: 'Every sword swing throws Link a few steps forward.' },
  { key: 'bellyFlop', name: 'Belly Flop', section: 'custom.chaos.movement', length: 30, description: 'Every jump ends in a belly flop that knocks back the enemies nearby.' },
  { key: 'slipperyGrip', name: 'Slippery Grip', section: 'custom.chaos.movement', length: 30, description: 'Link slides back down ladders and vines and lets go of ledges after a moment.' },
  { key: 'stickyWalls', name: 'Sticky Walls', section: 'custom.chaos.movement', length: 30, description: 'Running into a wall sticks Link to it for a second.' },
  { key: 'humanCannonball', name: 'Human Cannonball', section: 'custom.chaos.movement', length: 20, description: 'Every few seconds Link is fired forward like a cannonball, with no fall damage.' },
  { key: 'gluedFeet', name: 'Glued Feet', section: 'custom.chaos.movement', length: 30, description: 'Link\'s feet stick to the floor: no jumping, and he won\'t walk off ledges.' },
  { key: 'healthBars', name: 'Health Bars', section: 'custom.chaos.enemies', length: 60, description: 'Every enemy shows a health bar over its head.' },
  { key: 'eliteEnemy', name: 'Elite Enemy', section: 'custom.chaos.enemies', length: 60, description: 'One enemy nearby turns huge, sparkles gold, and gets triple health and a big health bar at the bottom of the screen. Defeating it leaves a reward.' },
  { key: 'booRules', name: 'Boo Rules', section: 'custom.chaos.enemies', length: 30, description: 'Enemies freeze while Link looks at them and creep closer when he turns away.' },
  { key: 'shrinkingEnemies', name: 'Shrinking Enemies', section: 'custom.chaos.enemies', length: 45, description: 'Every hit shrinks an enemy, and the very small ones pop.' },
  { key: 'growingEnemies', name: 'Growing Enemies', section: 'custom.chaos.enemies', length: 45, description: 'Enemies are drawn bigger the longer they stay alive.' },
  { key: 'enemyPinata', name: 'Enemy Pinata', section: 'custom.chaos.enemies', length: 60, description: 'Defeated enemies burst into a shower of rupees and hearts.' },
  { key: 'enemySwap', name: 'Enemy Swap', section: 'custom.chaos.enemies', length: 30, description: 'Enemies swap places with each other every few seconds.' },
  { key: 'explodingPots', name: 'Exploding Pots', section: 'custom.chaos.objects', length: 45, description: 'Pots and crates blow up when they break or Link picks them up.' },
  { key: 'grassBombs', name: 'Grass Bombs', section: 'custom.chaos.objects', length: 45, description: 'Cutting a bush or a tuft of grass sets off a bomb (not Majora\'s Mask\'s big fields of grass).' },
  { key: 'livingBushes', name: 'Living Bushes', section: 'custom.chaos.objects', length: 30, description: 'Bushes and tufts of grass slowly shuffle toward Link.' },
  { key: 'dropIn', name: 'Drop In', section: 'custom.chaos.enemies', description: 'Every enemy nearby is lifted high above Link and falls toward him (the ones that fly stay up there a while).' },
  { key: 'respectfulEnemies', name: 'Respectful Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies bow deeply every time Link swings his sword.' },
  { key: 'clumsyEnemies', name: 'Clumsy Enemies', section: 'custom.chaos.enemies', length: 30, description: 'Enemies trip and fall flat every few seconds.' },
  { key: 'crtScanlines', name: 'CRT Scanlines', section: 'custom.chaos.screen', length: 45, description: 'Dark lines run across the picture, like an old TV.' },
  { key: 'silentFilm', name: 'Silent Film', section: 'custom.chaos.screen', length: 30, description: 'Black and white with film flicker and dust, plus title cards like "Link rolls!"' },
  { key: 'enemyCam', name: 'Enemy Cam', section: 'custom.chaos.camera', length: 20, description: 'The camera follows the nearest enemy instead of Link.' },
  { key: 'survivalHorror', name: 'Survival Horror', section: 'custom.chaos.camera', length: 30, description: 'The camera sits in fixed spots around the room and cuts between them as Link moves.' },
  { key: 'selfieCam', name: 'Selfie Cam', section: 'custom.chaos.camera', length: 20, description: 'The camera looks at Link\'s face from the front while he runs.' },
  { key: 'ankleCam', name: 'Ankle Cam', section: 'custom.chaos.camera', length: 30, description: 'The camera sits down at Link\'s ankles.' },
  { key: 'sideScroller', name: 'Side-Scroller', section: 'custom.chaos.camera', length: 30, description: 'The camera locks to Link\'s side, like a 2D game.' },
  { key: 'dollyZoom', name: 'Dolly Zoom', section: 'custom.chaos.camera', length: 20, description: 'The background stretches away and rushes back while Link stays the same size, the dizzy movie shot.' },
  { key: 'mouseCursor', name: 'Mouse Cursor', section: 'custom.chaos.screen', length: 30, description: 'A computer mouse cursor wanders over the screen and "clicks" on things.' },
  { key: 'inkSplats', name: 'Ink Splats', section: 'custom.chaos.screen', length: 45, description: 'Every hit splats ink over part of the screen, which slowly drips away.' },
  { key: 'raindrops', name: 'Raindrops on the Lens', section: 'custom.chaos.screen', length: 30, description: 'Water drops run down the screen, as if the camera were out in the rain.' },
  { key: 'dealWithIt', name: 'Deal With It', section: 'custom.chaos.screen', length: 15, description: 'Pixel sunglasses drop onto Link\'s face. Then an obnoxious, over-the-top classic MLG edit of Link plays for a few seconds and can\'t be skipped.' },
  { key: 'buttonMash', name: 'Button Mash', section: 'custom.chaos.games', length: 10, description: 'Mash A to fill a bar before the time runs out, or Link takes a hit.' },
  { key: 'redLight', name: 'Red Light, Green Light', section: 'custom.chaos.challenges', length: 30, description: 'When the light turns red, any movement costs a heart.' },
  { key: 'searchlight', name: 'Searchlight', section: 'custom.chaos.challenges', length: 30, description: 'A spotlight sweeps the area; each time it catches Link, he loses a heart.' },
  { key: 'balanceBeam', name: 'Balance Beam', section: 'custom.chaos.games', length: 15, description: 'Link keeps tipping to one side; push the stick against it or he falls over (a heart each time).' },
  { key: 'quickDraw', name: 'Quick Draw', section: 'custom.chaos.games', length: 10, description: '"DRAW!" flashes after a random wait: press B first or take a hit. Pressing too early hurts too.' },
  { key: 'bombDefuse', name: 'Bomb Defuse', section: 'custom.chaos.games', length: 15, description: 'A bomb ticks on screen with an 8-button code on it; enter the code before it goes off. A wrong button starts the code over.' },
  { key: 'staringContest', name: 'Staring Contest', section: 'custom.chaos.games', length: 8, description: 'A face appears and stares: press nothing for 5 seconds or go back to where Link came into the area.' },
  { key: 'thickSkin', name: 'Thick Skin', section: 'custom.chaos.lucky', length: 30, description: 'Link takes half damage.' },
  { key: 'goldenHour', name: 'Golden Hour', section: 'custom.chaos.lucky', length: 45, description: 'Every rupee Link picks up is worth double.' },
  { key: 'ammoCrate', name: 'Ammo Crate', section: 'custom.chaos.lucky', description: 'Bombs, Bombchus, arrows, seeds and Deku Nuts Link has refill to full.' },
  { key: 'magicRefill', name: 'Magic Refill', section: 'custom.chaos.lucky', description: 'Magic refills to full (once Link has magic).' },
  { key: 'sharpSword', name: 'Sharp Sword', section: 'custom.chaos.lucky', length: 30, description: 'Link\'s sword does double damage.' },
  { key: 'freeShopping', name: 'Free Shopping', section: 'custom.chaos.lucky', length: 60, description: 'Everything on shop shelves is free while it lasts.' },
  { key: 'bodyguardFairy', name: 'Bodyguard Fairy', section: 'custom.chaos.lucky', length: 30, description: 'A fairy circles Link and zaps any enemy that comes close.' },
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
