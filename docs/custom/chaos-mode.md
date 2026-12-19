# Chaos Mode

Custom > General > **Chaos Mode** (added 2026-12-19). Elijah asked for a chaos mode "using other chaos mods from other
games as inspiration". It plays like those mods: a bar at the top of the screen fills up, and each time it is full a
random effect hits Link. It is for one player and needs no multiplayer client; it works in both games and carries on
across game switches (effects that were running end at the switch).

It started with 36 effects. On 2026-12-19 Elijah marked a list of 140 pitched effects (98 Yes) and 92 of them were
added, for 128. The same day he marked a second list of 106, based on the GTA V Chaos Mod (91 Yes, some reworded in
his comments), and 82 of those were added, for 210 effects. The lists he marks are Claude Docs; which list each effect
came from is in the change log.

## Inspirations

- **GTA V Chaos Mod** (gta5-mods.com, "Chaos Mod V"): the timer bar across the top of the screen, a new effect every
  30 seconds by default, timed effects listed on the right with a bar for the time they have left, effects that change
  the mod itself (Chaos Overdrive, Double and Triple Trouble, Encore, Extend, Reroll...).
- **Super Mario 64 Chaos Edition**: random codes switched on and off while you play (controls, gravity, camera).
- **Ship of Harkinian** (the OoT PC port) Crowd Control effects: Link's size, gravity, wind, reversed controls, no HUD,
  random traps, enemies and rupees. The first 36 effects borrow most of their ideas and some numbers (wind speed,
  Link's scale for Giant/Tiny/Paper Link, when the size must go back to normal).

## Settings

On Custom > General, the **Chaos Mode** card:

| Setting | Key | Default | What it does |
| --- | --- | --- | --- |
| Chaos Mode | `chaosMode` | off | Turns it on. The card's title toggle. Also shows the Chaos page |
| Chaos Interval (seconds) | `chaosInterval` | 30 s (5 to 600) | How long the bar takes to fill |

On Custom > **Chaos** (Elijah's ask, 2026-12-19: a page only there while Chaos Mode is on, with every effect, a switch
for each and its length): one card per kind of effect, one row per effect with its switch (on by default) and, for an
effect that lasts a while, its length in seconds (its own default, 1 to 600; grayed out while the effect is off).
Effects that happen once say "once". At the top: how many effects are on, All On, All Off and Default Lengths. With
every effect off the page says Chaos Mode does nothing (the bar fills and nothing happens).

Where it comes from: `CHAOS_EFFECTS` in `packages/core/src/settings/custom.ts`, one row per effect (key, name, group,
description, `length` for one that lasts). `chaosEffectSettings` there turns each row into the settings
`chaos<Key>` (switch) and `chaos<Key>Length` (number), with literal types so `settings.chaosGiantLinkLength` is
typed. The switches have `confvar: false`, so they don't take config flags (`lib/combo/confvars.ts` skips them). The
page is `custom.chaos` in `CUSTOM_CATEGORIES`, with a `cond` (a page with a `cond` only shows while it is true), and
its cards are the `custom.chaos.*` groups in `CUSTOM_SECTIONS`. The app draws the rows with
`packages/gui/src/app/components/custom/ChaosEffects.tsx` (wired in `GeneratorCustom.tsx`), so a new row in
`CHAOS_EFFECTS` shows up on the page by itself.

The settings are in the spoiler log's settings like other customs, only while Chaos Mode is on. The generator
(`lib/combo/randomizer/custom-chaos.ts`) writes them to a file of their own in the ROM, `custom/chaos` at vrom
`0xf1600000` (`ChaosConfig` in `include/combo/chaos.h`: four u32 effect masks, u16 interval, a u16 length per effect,
276 bytes), which the module reads the first time it runs.

## How it plays

- The bar only runs while Link is free: not paused, no cutscene, no text box, no scene change, no game over, not dying.
  Timed effects count down on the same clock, so a long text box doesn't eat them.
- Up to 10 effects at once; the list shows the newest 7 (yellow for their first second). An effect that happens once
  stays listed for 3 seconds (blue).
- Effects that change the same thing (stick, gravity, size, lights, field of view, camera roll, buttons, the C items,
  tints, shakes, enemy size, the clock, Link's pose, health over time, speed, the bar's speed, fake-outs) don't stack:
  picking one ends the other. An effect that is already running is not picked again.
- Effects that need Link to be free (bombs, enemies, rupees, things that appear, Ouch!) wait for the moment the Sabotage
  Shop also waits for (`Item_SafeToReceive`, not climbing or talking). Traps use the game's trap queue, which waits too.
- An effect that can't do anything is not picked: Anti-Magic without magic, Rupee Tax under 4 rupees, Full Heal at full
  health, an enemy effect with no enemies around, a cucco storm where there is no cucco, Carousel with fewer than 2
  items on the C buttons, and so on (each effect's `CanPick` rule in its file).
- Ocarina of Time only: Arwing Attack, Stalchild Rise, Day/Night Flip. Majora's Mask only: Moon Tremors, Time Skip.
  The other game never picks them (they still have their switch).

### Effects (210)

Lengths are the defaults; each can be changed on the Chaos page.

**Controls** (21)

| Effect | Length | What it does |
| --- | --- | --- |
| Reverse Controls | 30 s | The control stick is reversed. |
| Mirror Controls | 30 s | Left and right on the control stick are swapped. |
| Drunk Controls | 45 s | The control stick slowly turns one way, then the other. |
| No B Button | 30 s | The B button does nothing: no sword. |
| No Z-Targeting | 45 s | The Z button does nothing. |
| Phantom Buttons | 30 s | Every second or two, A, B, R or Z presses itself. |
| No A Button | 30 s | The A button does nothing. |
| No Shield | 30 s | The R button does nothing: no shield. |
| No Items | 30 s | The C buttons and the D-pad do nothing. |
| A/B Swap | 30 s | A swings the sword, B does the action. |
| Button Shuffle | 30 s | A, B, R and Z are mixed up. |
| Input Lag | 20 s | Everything you press happens half a second late. |
| Sticky Stick | 30 s | Let go of the control stick and Link keeps going for a second. |
| Tank Controls | 30 s | Left and right turn Link, up and down walk him forward and back, wherever the camera looks. |
| Forced Z | 30 s | Z is held down the whole time. |
| Itchy Trigger Finger | 30 s | C-Down presses itself every few seconds. |
| Stuck Direction | 30 s | One direction of the control stick (up, down, left or right) stops working. |
| Autopilot | 8 s | Link walks by himself toward random spots. |
| AFK | 6 s | Link ignores the controller. |
| No Ocarina | 30 s | The ocarina can't be played, from a C button or D-pad down. |
| No Masks | 30 s | Masks can't be put on, and a worn mask comes off (one put on from the D-pad comes right back off). Transformation masks are left alone. |

**Link and Gravity** (9)

| Effect | Length | What it does |
| --- | --- | --- |
| Moon Gravity | 45 s | Link falls three times slower: higher, longer jumps. |
| Heavy Gravity | 45 s | Link falls two and a half times faster. |
| Gale Force Winds | 30 s | A wind pushes Link, from a new direction every 4 seconds. |
| Giant Link | 60 s | Link is drawn twice as big (his reach and hitbox stay the same). |
| Tiny Link | 60 s | Link is drawn tiny. |
| Paper Link | 60 s | Link is flat as paper. |
| Invincible | 30 s | Nothing can hurt Link. |
| Random Gravity | 30 s | Gravity switches between floaty, normal and heavy every few seconds. |
| Black Hole | 15 s | A dark orb near Link pulls in enemies, pots, rupees and bombs, but not Link. |

**Movement** (27)

| Effect | Length | What it does |
| --- | --- | --- |
| Snail Pace | 30 s | Link can only walk slowly. |
| Roll Addict | 20 s | Link rolls nonstop while he moves. |
| Super Speed | 30 s | Link runs twice as fast. |
| Slow Motion Link | 20 s | Link moves at half speed, the world doesn't. |
| Ice Floors | 30 s | Every floor is slippery. |
| Super Jump | 45 s | Link jumps much higher and farther. |
| Pogo Link | 20 s | Link keeps bouncing. |
| Floor Is Lava | 30 s | Stand still for a second and Link catches fire. |
| Conveyor Belt | 30 s | The ground slowly pushes Link one way. |
| Whirlpool | 20 s | Link is pushed around in circles. |
| Enemy Magnet | 30 s | Link is pulled toward the nearest enemy. |
| Repulsor | 30 s | Enemies push Link away when he gets close. |
| Rewind | once | Link is sent back to where he stood 5 seconds ago, in the same room. |
| Random Bonks | 30 s | Every few seconds, Link bonks into an invisible wall. |
| Featherweight | 45 s | Link flies far when he is hit. |
| Spin Cycle | 30 s | Link spins around whenever he stands still. |
| Launch | once | Link is flung high into the air. No fall damage from it. |
| U-Turn | once | Link turns around on the spot, keeping his speed. |
| I'm So Tired | 30 s | Link drags his feet and keeps stopping. A roll wakes him up for a moment. |
| Untied Shoes | 30 s | Link trips and falls flat every few seconds while running. |
| Cruise Control | 20 s | Once Link runs, he keeps going until he hits a wall or you point the stick elsewhere. |
| Kickflip | 30 s | Link does a backflip by himself every few seconds. |
| Sensitive Touch | 30 s | Any hit sends Link flying (stronger than Featherweight, which it replaces while it runs). |
| Teleporter Malfunction | 30 s | Every few seconds Link blinks a few steps away, never into a wall or a pit. |
| Lag | 30 s | Now and then Link snaps back to where he was half a second ago. |
| Hyper Link | 20 s | Link's moves play twice as fast: swings, rolls, climbing, items. |
| Skyfall | once | Link is lifted high above where he stands and drops back down. No fall damage from it. Not under a low ceiling. |

**Link's Look** (9)

| Effect | Length | What it does |
| --- | --- | --- |
| Invisible Link | 30 s | Link can't be seen. |
| Big Head Mode | 60 s | Link's head is three times as big. |
| Stretched Link | 60 s | Link is tall and thin. |
| Headstand | 30 s | Link is upside down. |
| Moonwalk | 45 s | Link faces backward while he walks. |
| Rainbow Tunic | 60 s | Link's tunic cycles through the colors of the rainbow. |
| Shadow Link | 60 s | Link turns pitch black. |
| Jelly Link | 45 s | Link wobbles like jelly. |
| Smoke Trail | 30 s | Link leaves puffs of smoke wherever he goes. |

**Screen and Sound** (30)

| Effect | Length | What it does |
| --- | --- | --- |
| Disco Fever | 60 s | The lights cycle through the colors of the rainbow. |
| Lights Out | 30 s | Everything gets much darker. |
| Pea Soup Fog | 45 s | A thick, pale fog rolls in. |
| Fisheye | 45 s | A very wide camera angle. |
| Tunnel Vision | 30 s | A very narrow, zoomed-in camera angle. |
| Upside Down | 20 s | The camera is upside down. |
| Drunk Camera | 30 s | The camera sways from side to side. |
| No HUD | 60 s | Hearts, buttons, rupees and the map are hidden. |
| Hey! Listen! | 30 s | Navi (Tatl in Majora's Mask) keeps calling. |
| Low Health Panic | 20 s | The low health alarm beeps, whatever your health. |
| Letterbox | 60 s | Thick black bars at the top and bottom of the screen. |
| Flashbang | 4 s | A blinding white flash that slowly fades. |
| Blink | 30 s | The screen goes black for half a second every 3 seconds. |
| Night Vision | 45 s | Everything is green, like through night vision goggles. |
| Sepia | 60 s | Old photo colors. |
| Blood Moon | 45 s | Everything is lit red. |
| Black and White | 60 s | No colors. |
| Stormy Weather | 45 s | Dark clouds, rain and thunder, with lightning that strikes near Link. |
| Fireworks | 20 s | Colorful sparkles burst in the air around Link. |
| Snow | 45 s | Snow falls everywhere and the world turns cold and white. |
| Heat Vision | 20 s | The world goes dark blue while Link and enemies glow red. |
| Low Render Distance | 30 s | Anything a short way off fades into darkness. |
| Fullbright | 30 s | Lighting is off: everything is drawn at full brightness. |
| No Sky | 30 s | The sky is gone. |
| Shattered Screen | 30 s | Cracks spread over the screen as if the TV broke, worse and worse until the game is barely visible. |
| Static | 20 s | TV static flickers over the picture. |
| Portrait Mode | 30 s | Black bars on the left and right squeeze the view into a tall strip. |
| No Minimap | 60 s | The minimap is gone. |
| I Need Glasses | 20 s | The picture goes blurry. Majora's Mask only. |
| Roll Credits | 30 s | Credits scroll over the screen while you keep playing. |

**Camera** (12)

| Effect | Length | What it does |
| --- | --- | --- |
| Barrel Roll | 30 s | The camera does a full roll every 5 seconds. |
| Dutch Angle | 45 s | The camera is tilted. |
| Camera Shake | 20 s | The camera shakes. |
| Earthquake | 15 s | The ground rumbles hard and Link stumbles. |
| Wobble Vision | 30 s | The view zooms in and out. |
| Bird's Eye | 20 s | The camera looks down from high above Link. |
| Far Camera | 30 s | The camera is far away from Link. |
| Orbit Cam | 30 s | The camera keeps circling around Link. |
| Laggy Camera | 30 s | The camera shows where it was a second ago. |
| Auto-Rotate | 30 s | Every few seconds the screen turns sideways, like a phone, and back. |
| Binoculars | 20 s | The view zooms in hard, inside a binocular frame. |
| Lock Camera | 15 s | The camera stays where it is and only turns to follow Link. |

**Health, Magic and Items** (10)

| Effect | Length | What it does |
| --- | --- | --- |
| C-Button Carousel | 30 s | The items on the C buttons move one button over every 3 seconds. They are back in place when it ends, and whenever the game is paused. |
| Heart Drain | 30 s | Lose a quarter heart every 5 seconds, never below one heart. |
| Regeneration | 30 s | Gain a quarter heart every 2 seconds. |
| Double Damage | 30 s | Link takes twice the damage. The extra never takes his last quarter heart. |
| One Heart Wonder | 30 s | Link is down to one heart. The rest come back when it ends, unless he died. |
| Magic Drain | 30 s | The magic meter slowly empties. |
| Rupee Drain | 30 s | Lose a rupee every second. |
| Ammo Spill | once | Half of your bombs, Bombchus, arrows and seeds are gone. |
| No Sword | 30 s | The sword on B can't be used. |
| Item Roulette | 45 s | The C buttons get random items you own, new ones every 5 seconds. Yours are back when it ends, and whenever the game is paused. |

**Combat and Weapons** (18)

| Effect | Length | What it does |
| --- | --- | --- |
| Pacifist | 20 s | Link's sword, items and spells do no damage to enemies (like Iron Enemies, which it replaces while it runs). |
| Explosive Combat | 30 s | Every hit on an enemy sets off an explosion that can hurt Link too. |
| Explosive Arrows | 30 s | Arrows and slingshot seeds explode where they land. |
| Flamethrower | 20 s | Each B swing also shoots a burst of fire forward. No magic needed. |
| Rapid Fire | 20 s | Every arrow or seed comes out as a burst of three, and ammo never runs out. |
| One Bullet | 90 s | Bombs, Bombchus, arrows and seeds are down to one at a time. The rest comes back when it ends. |
| Auto-Aim | 30 s | Arrows and seeds curve toward the nearest enemy. |
| Aimbot Enemies | 30 s | Enemies' rocks and nuts curve toward Link. |
| Heavy Recoil | 30 s | Every arrow or slingshot seed shoves Link backward. |
| One Hit KO | 20 s | Any hit takes all of Link's hearts. A fairy in a bottle still saves him. |
| Use the Force | 30 s | Holding R pushes the enemies in front of Link away. |
| Ignite | once | Every enemy near Link is hit by fire, as by a Fire Arrow. |
| Smart Bomb | once | Every small enemy near Link is hit by light, as by a Light Arrow. Bosses and tough enemies are spared. |
| Explosive Kills | 30 s | Enemies explode when they die. |
| Ragdoll Everyone | 5 s | Every enemy falls over and can't move. Link trips and falls over too when it starts. |
| Cucco Cannon | 20 s | Arrows and seeds turn into cuccos. Only where cuccos live. |
| Rainbow Sword | 30 s | Sword swings leave a rainbow trail. |
| Midas Touch | 30 s | Enemies Link hits sparkle gold and drop rupees. |

**Traps** (6)

| Effect | Length | What it does |
| --- | --- | --- |
| Ice Trap | once | Link is frozen in ice. |
| Shocking! | once | Link is electrocuted (no damage). |
| On Fire! | once | Link catches fire (the Goron Tunic protects). |
| Knockback | once | Link is knocked over. |
| Anti-Magic | once | The magic meter is emptied. |
| Ouch! | once | Link loses one and a half hearts, never below a quarter heart, and is knocked over. |

**Bombs, Enemies and Rupees** (6)

| Effect | Length | What it does |
| --- | --- | --- |
| Bomb Rain | once | Five lit bombs fall around Link. |
| Ambush! | once | Three Keese or a Wallmaster attack. Where those can't appear (cleared rooms, missing enemy souls, or in Majora's Mask a place without them), it is a Bomb Rain instead. |
| Rupee Rain | once | Twelve rupees pop out around Link. |
| Rupee Tax | once | A quarter of your rupees are gone. |
| Full Heal | once | Health is refilled. |
| Airstrike | once | A line of explosions marches across the ground toward Link. |

**Things That Appear** (11)

| Effect | Length | What it does |
| --- | --- | --- |
| Jackpot | once | A 200 rupee rupee pops out. |
| Heart Rain | once | Six recovery hearts fall around Link. |
| Free Fairy | once | A healing fairy appears. |
| Bombchu Panic | once | Three lit Bombchus scurry off around Link. |
| Cucco Storm | once | Six angry cuccos swoop in. Only where the scene has a cucco. |
| Arwing Attack | once | Ocarina of Time only. An Arwing, Ocarina of Time's hidden Star Fox ship, flies in and shoots at Link. |
| Like Like Hug | once | A Like Like appears in front of Link. Only where the scene has Like Likes. |
| ReDead Stare | once | A ReDead appears behind Link. Only where the scene has ReDeads or Gibdos. |
| Stalchild Rise | once | Ocarina of Time only. Three Stalchildren rise around Link. Only where they already appear (Hyrule Field at night). |
| Fish Rain | once | Fish fall from the sky and flop around. |
| Bees | once | A swarm of bees chases Link. Majora's Mask only, where there are beehives. |

**Enemies** (14)

| Effect | Length | What it does |
| --- | --- | --- |
| Deku Flash | once | A Deku Nut flash stuns every enemy nearby for 3 seconds. |
| Giant Enemies | 60 s | Every enemy is drawn twice as big (their reach and hitbox stay the same). |
| Tiny Enemies | 60 s | Every enemy is drawn tiny (their reach and hitbox stay the same). |
| Iron Enemies | 20 s | Enemies can't be hurt. |
| Enemy Heal | once | Every hurt enemy's health refills. |
| Freeze Tag | 10 s | Every enemy freezes in place, and can't be hit while frozen. |
| Scaredy Cats | 20 s | Enemies near Link are pushed away from him and turn their backs. |
| Stop and Stare | 6 s | Every enemy and person stops and turns to face Link. |
| Wanted | 60 s | Wanted stars fill up one by one. Each star makes enemies faster and hit harder and brings more of them around Link. After the fifth it lasts a while, then ends. |
| Spinning Enemies | 20 s | Every enemy spins in place. |
| Jump! Jump! | 20 s | Every enemy hops up and down nonstop. |
| Slidy Enemies | 30 s | Enemies slide around as if on ice. |
| Invisible Enemies | 20 s | Enemies are still there and still attack, but can't be seen. |
| Prop Hunt | 20 s | Every enemy looks like a pot. Only where there are pots. |

**People and Animals** (5)

| Effect | Length | What it does |
| --- | --- | --- |
| Ghost Town | 30 s | Every person and animal in the area vanishes. Shops and quests come back when it ends. |
| Riot | 20 s | People hurt Link when he touches them. |
| Companion Doggo | 60 s | A dog follows Link around. Only where dogs live. |
| Dance Troupe | 20 s | A ring of cuccos dances around Link. Only where cuccos live. |
| You Are Famous | 20 s | Every person in the area comes over and follows Link around. They go back when it ends. |

**Pots and Crates** (2)

| Effect | Length | What it does |
| --- | --- | --- |
| Jumpy Pots | 20 s | Pots, crates and rocks hop around. |
| Flying Pots | 20 s | Pots, crates and rocks float up into the air. |

**Time** (6)

| Effect | Length | What it does |
| --- | --- | --- |
| Fast Clock | 30 s | Time runs ten times faster in Ocarina of Time, four times in Majora's Mask (never past 6:00 AM there). Only where time goes by. |
| Frozen Clock | 60 s | Time stops. |
| Day/Night Flip | once | Ocarina of Time only. Day becomes night, or night becomes day. Only where time goes by. |
| Moon Tremors | 30 s | Majora's Mask only. Every few seconds the ground shakes and the moon cries out. |
| Time Skip | once | Majora's Mask only. The clock jumps one hour ahead (never past 6:00 AM). |
| Bullet Time | 15 s | Everything moves at half speed, Link included. |

**Fake-Outs and Fairy Talk** (7)

| Effect | Length | What it does |
| --- | --- | --- |
| Navi Tips | 60 s | Navi (Tatl in Majora's Mask) keeps stopping Link to give useless tips. |
| Fake Crash | 3 s | The game seems to crash. It doesn't. |
| Fake Game Over | 5 s | A Game Over screen... just kidding. |
| Rude Navi | once | Navi (Tatl in Majora's Mask) pops up with an insult. |
| Simon Says | 3 s | A button shows on screen: press it before its time runs out, or Link loses all his hearts. Its length is the time to press it. |
| Fake Teleport | 4 s | The screen fades out as if Link is warping, then fades back in where he was. |
| Pause | once | The game opens the pause menu by itself. |

**Chaos Itself** (17)

| Effect | Length | What it does |
| --- | --- | --- |
| Chaos Overdrive | 30 s | The chaos timer runs three times faster. |
| Double Trouble | once | Two more effects at once. |
| Triple Trouble | once | Three more effects at once. |
| Chaos Slowdown | 60 s | The chaos timer runs at half speed. |
| Instant Chaos | once | The next effect comes right away. |
| Encore | once | The last effect happens again. |
| Extend | once | Every running effect lasts 30 seconds longer. |
| Clean Slate | once | Every running effect ends. |
| Hidden Chaos | 60 s | The chaos bar and the list of effects are hidden. |
| Reroll | once | Every running effect ends, and as many new ones start. |
| Sudden Death | 30 s | One more 5-second effect every 5 seconds. |
| DVD Screensaver | 30 s | The list of effects bounces around the screen. |
| No Chaos | 30 s | The bar stops: no new effects while it lasts. |
| Half Duration | 60 s | Effects that start while it runs last half as long. |
| Double Duration | 60 s | Effects that start while it runs last twice as long. |
| Doomsday | 30 s | Storm, earthquake, darkness and falling bombs, all at once. |
| Re-Invoke | once | The last three effects happen again. |

### Not built yet

From the first list (Elijah's Yes picks), left for later:

| Effect | Why it waits |
| --- | --- |
| HUD Drift | Each game draws its hearts, buttons, magic and map in many places of its interface code; moving all of them needs hooks in both games' HUD drawing, and MM's payload has about 4.6 KB left |
| Mirror World | Flipping the whole picture means flipping the view, which turns every triangle inside out for the game's culling, or copying the frame through a texture; either needs testing in game before it ships |
| Slideshow | Showing one frame a second means not drawing the others, and some actors only move their parts while they are drawn |
| Falling Rocks | Neither game has a rock that falls on Link everywhere; its model is only loaded in a few places (Death Mountain), so it needs a model of its own |
| Random Warp | Elijah asked that it follow the game's warp song rules (where a warp song works, the entrance shuffle's destinations, MM's Song of Soaring); that is a scene change the module starts on its own, the riskiest kind to ship untested |
| Fake Boss | A boss's title card is a texture in that boss's own object, which isn't loaded outside its room; it needs a title card drawn another way and the boss music |

From the second list (Elijah's Yes picks), left for later:

| Effect | Why it waits |
| --- | --- |
| Wizard (OoT) | Elijah asked for a witch hat and a broomstick of their own: both need custom models made first |
| Walk on Water | Link sinks because of his own floor check; standing on water needs a hook in the player's collision in both games |
| Blind Enemies | Each enemy looks for Link in its own code; making them all lose him needs a hook in how every enemy targets |
| Friendly Neighborhood | Same as Blind Enemies: turning enemies friendly needs a hook in every enemy's attack choice |
| Juggernaut (OoT) | An armored Iron Knuckle only has its model loaded in the Spirit Temple, and loading it mid-scene isn't safe |
| Boulder Chase | The rolling boulders follow paths set in their rooms and their models are only loaded there; a boulder that chases Link needs one of its own |
| Inverted Colors | Inverting the picture means a pass over the whole frame after it is drawn, which neither game has a hook for yet |
| Textureless | Taking the textures off means changing how every model is drawn; it needs a hook in the game's drawing |
| Fake Fake Teleport | It ends with a real warp, the same scene change from the module as Random Warp |

## How it is built

- **Payload** (about 600 bytes in each game): `src/common/chaos.c`. It loads the module, calls it, and holds the one
  hook an effect needs inside Link's drawing:
  - `Chaos_Update` every frame of play, pause included (from `Multi_Update`, after `Pranks_Update`).
  - `Chaos_PreDraw` between a frame's update and its drawing, and `Chaos_PostDraw` right after the drawing: OoT
    `PATCH_CALL(0x8009caf0, Chaos_PlayDraw)` (the call from `Play_Main` to `Play_Draw` 0x8009c0a8); MM two lines in
    `Play_DrawMainWrapper` (`src/mm/play/play.c`, upstream file). In MM the HUD is not drawn while the Pictograph Box
    takes a picture.
  - `Chaos_BigHead` (Big Head Mode), called from each game's `Player.c` limb hook (`src/oot/actors/Player.c`
    `Player_OverrideLimbDrawGameplayDefaultWrapper`, `src/mm/actors/Player.c` `Player_OverrideLimbWrapper`) on the head
    limb while `gChaosInfo.bigHead` is set: scales the head 3 times and moves it back to its joint.
  - In MM, `sTunicColors` in `src/mm/actors/Player.c` is no longer `static`: Rainbow Tunic changes it while Link is
    drawn (OoT's table is the vanilla one at 0x800f7ad8).
- **The Chaos module** (`src/common/ovl/actors/Custom_Chaos/`): everything else, about 68 KB in each game. Built like
  an actor overlay but not an actor: `.meta` type 0x11 (`OVL_TYPE_CHAOS`), its `__meta` points at `kChaosApi` (update,
  draw, postDraw). The generator (`patchChaosModule` in `lib/combo/randomizer/custom-chaos.ts`, called from
  `lib/combo/patch-build/index.ts`) puts it in every seed and writes its ROM and link addresses and the address of its
  `ChaosApi` to `CHAOS_INFO_OOT` / `CHAOS_INFO_MM` (`ChaosInfo`). The payload loads it into the fork's heap with the
  game's `Overlay_Load` the first time Chaos Mode runs (never when it is off), like the Versus module (`pranks.md`).
  The fork's heap is 1 MB in OoT and 256 KB in MM; MM's enemy randomizer also grows its arena there (up to 192 KB,
  keeping 32 KB free), so in MM Chaos Mode leaves it about 68 KB less room: with both on, a room full of shuffled
  enemies can be left with fewer of them. If that shows up in play, the module can be split so only the running
  effects' code takes memory.
  - `chaos.c`: the timer, picking, starting and ending effects (`kChaosEffects`: name, kind, group), the effects about
    chaos itself, and the bar and list on screen.
  - `controls.c`: the pad (`play->state.input[0]`: cur, press, rel), changed before the game reads it. In order: Input
    Lag replays the pad of half a second ago, then buttons are swapped, held or pressed, then taken away, then the stick
    is changed.
  - `link.c`: Link's size (`actor.scale`, only when it is normal or ours, so the Giant's Mask and the forms keep
    theirs), gravity, pushes (wind, conveyor, magnets, ice... all through the player's own "pushed" speed, the one
    water currents use), and how he is drawn (while one of those effects runs Link's draw function is the module's,
    around the game's own).
  - `screen.c`: lights and fog (the environment's adjustment colors, saved and put back), the camera (`play->view`
    after the game's camera wrote it; put back the next frame if nothing wrote it again), tints (the game's own black
    and white filter, VisMono, with a color), quakes, and what is drawn over the picture.
  - `world.c`: the items on the C buttons (Carousel and Roulette are the only effects that change the save for a while:
    what was there is put back whenever the player doesn't have control, since the pause menu and some text boxes can
    save, and when the effect ends), health, magic, rupees and ammo, what appears around Link (only where the game
    already loaded its object: loading one mid-scene isn't safe), the enemies (size, iron skin, freeze tag, heal), the
    clock, and the fairy's texts.
  - `combat.c` (second list): Link's shots (arrows and seeds are found as they appear and changed: explosive, burst
    of three, curving, cuccos, recoil), ammo (Rapid Fire keeps it full; One Bullet holds the rest back and puts it
    back whenever the player doesn't have control and when it ends), enemies' health watched from frame to frame
    (Explosive Combat, Explosive Kills, Midas Touch), the sword trail's colors (saved and put back) and Airstrike.
  - `crowd.c` (second list): how people, animals, enemies and pots are drawn (each actor's position, rotation and draw
    function are saved before the drawing and put back right after, so nothing really moves), Wanted's stars, the
    people of Ghost Town and Famous, Doggo, Dance Troupe, Black Hole and Prop Hunt.
  - Each of the last six has the same hooks, called by `chaos.c` for every effect: `CanPick`, `Start`, `End`, `Fire`
    (an effect that happens once: 1 done, 0 try again next frame, -1 not mine), `Update`, `NewScene`.
- **Timer and list on screen**: drawn into `POLY_OPA` with `Gfx_Open`/`Gfx_Close` and called from `OVERLAY` (as
  `multi_pos.c` does), because OoT's overlay buffer is small. Uses the fork's `FontCustom` text.

### Upstream bug found here

MM's `src/link_mm.in` had `Quake_SetPerturbations` and `Quake_SetDuration` at each other's address. Checked in the
ROM: 0x8012a8f0 stores its second argument as the duration, 0x8012a978 takes five arguments (the perturbations), as in
the MM decomp. Fixed in the fork (with `Quake_GetTimeLeft` 0x8012a940 added). Upstream's own MM quakes
(`src/mm/enemy_effect.c`, En_Goroiwa, En_Bigpamet) called the wrong function before; they get the right one now.

## Checked

- Both games build with the app's compiler (`scripts/cloud-toolchain.sh`, `NODE_ENV=production`). MM payload 4,600
  bytes free (the payload part grew from 240 to about 600 bytes: the loader moved here from the Versus module, and
  Big Head Mode's hook). The module was 39 KB in each game with 128 effects and is 68 KB with 210 (the payload didn't
  grow: MM still has 4,600 bytes free).
- A seed with the ROMs with 7 effects switched off and 5 lengths changed (2 of each from the second list): the
  452-byte settings file is in the ROM exactly as expected, once (with 128 effects: 276 bytes, also checked), and `CHAOS_INFO_OOT` / `CHAOS_INFO_MM` hold the module's addresses in both games.
- `pnpm typecheck`, `pnpm test` (261 tests). `packages/logic/tests/custom/chaos.test.ts`: the header, the module's
  names and kinds and `CHAOS_EFFECTS` match; every effect has its switch (and its length when it lasts) on the Chaos
  page, which only shows while Chaos Mode is on; the settings file's layout matches on both sides.
- The first 36 effects: the update and pick code compiled natively with sanitizers (stubbed game structs) and run
  36,000 frames in 4 setups; the Chaos page in the app with Playwright.
- **Not played in game.** The 92 effects of the first list and the 82 of the second are the least tested: the ones
  that change Link's drawing, the camera, the C buttons, the clock, enemies' drawing, ammo and the shots are the
  likeliest to need a fix after a first play.

## Known limits and ideas

- A reset or a game switch ends every effect (the module state is not saved).
- Things that appear spawn regular actors: rooms with many actors may spawn fewer.
- Second-list choices made while building (Elijah can change any of them):
  - Pacifist works like Iron Enemies (enemies take no damage), so the two never run together.
  - AFK leaves out "Link sits down": Link just stands still and ignores the controller.
  - Prop Hunt only happens where the room has pots (it draws enemies with that room's pot model).
  - No Ocarina also blocks D-pad down, and No Masks takes a mask put on from the D-pad right back off.
  - Heat Vision makes the bodies glow red (the game's own damage tint), not orange.
  - Simon Says: its length on the Chaos page is the time to press the button (3 s by default, as asked).
  - Midas Touch: enemies sparkle gold rather than turning gold, since recoloring every enemy's model isn't possible
    from outside its code.
- Ideas for later: a Versus version where effects hit the rival (through the Sabotage Shop's path), a Twitch-style
  vote. The third list of pitches (110 funny effects) waits for Elijah's marks.

## Adding an effect

Elijah's rule (2026-12-19): every new effect also goes on the Chaos page, with its switch and, if it lasts, its length.
The row in step 3 does that; the test fails without it.

1. Add `CHAOS_<NAME>` before `CHAOS_MAX` in `include/combo/chaos.h` and raise `CHAOS_MAX` by one (it is the number
   of effects, 210 now; the test checks it). It must stay under 255 because slots keep the effect in a u8.
   `CHAOS_WORDS` and the settings file grow with it; the generator pads it the same way.
2. Add it to `kChaosEffects` in the module's `chaos.c` (name, `F_TIMED` or `F_SAFE`, `F_OOT`/`F_MM` for one game only,
   `F_TOP` if another effect must never pick it, group) and do its work in the file of its kind (`controls.c`,
   `link.c`, `screen.c`, `world.c`, `combat.c`, `crowd.c`): `Start`/`End`/`Update` for a timed effect, `Fire` for one that happens once, and a
   `CanPick` rule if it can't always do something.
3. Add its row at the end of `CHAOS_EFFECTS` in `packages/core/src/settings/custom.ts`: same name as in `kChaosEffects`
   (`FAIRY_NAME` counts as "Navi"), a group of the Chaos page (`custom.chaos.*`, or a new group in `CUSTOM_SECTIONS`),
   a description, and `length` (its default in seconds) exactly when it is `F_TIMED`. That adds its switch and length
   to the Chaos page and to the settings file. `packages/logic/tests/custom/chaos.test.ts` checks the header, the
   module and the table agree.
4. Add it to the effect tables above and to the change log.
