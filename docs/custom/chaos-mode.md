# Chaos Mode

Custom > General > **Chaos Mode** (added 2026-12-19). Elijah asked for a chaos mode "using other chaos mods from other
games as inspiration". It plays like those mods: a bar at the top of the screen fills up, and each time it is full a
random effect hits Link. It is for one player and needs no multiplayer client; it works in both games and carries on
across game switches (effects that were running end at the switch).

It started with 36 effects. On 2026-12-19 Elijah marked a list of 140 pitched effects (98 Yes) and 92 of them were
added, for 128. The same day he marked a second list of 106, based on the GTA V Chaos Mod (91 Yes, some reworded in
his comments), and 82 of those were added, for 210 effects. That evening he marked a third list of 110 funny effects
(80 Yes, 14 reworded), and 77 of those were added, for 287: they live in an effect pack, a module of their own that is
only loaded while one of them is on (see How it is built). On 2026-12-20 he marked a fourth list of 110 (Zelda's
items, places and weather, effects borrowed from other games, challenges, lucky breaks; 86 Yes, 3 reworded), and 85 of
those were added, for 372, in a second effect pack (Plus). Later that day he marked a fifth list of 110 (memes,
effects borrowed from other games, moves, enemies and people, items, the screen, dares and punishments, lucky breaks;
82 Yes, 15 reworded), and all 82 were added, for 454, in two more effect packs (Meme and Dare). That night he marked
the sixth and last list of 110 (memes, effects borrowed from other games, fake cutscenes, enemies and people, items,
the screen, dares, Link's body; 79 Yes, none reworded), and all 79 were added, for 533, in two more effect packs (Show
and Brawl). After it came rounds of fixing and polishing. On 2026-12-26 he marked a seventh list, of 200 (105 Yes, 12
reworded), and all 105 were added, for 638, in twelve more effect packs (Wild). The same day he marked an eighth, of 200
(111 Yes, 18 reworded, 10 of the Yes about the bar itself), and all 111 were added, for 749, in fifteen more effect packs
(Zany). On 2026-12-28 he marked a ninth, of 200 with 50 about Chaos Mode itself (95 Yes, 11 reworded, 25 of the Yes meta
effects), and all 95 were added, for 844, in thirteen more effect packs (Loony). The lists he marks are Claude Docs; which list each effect came from is in the change log.

Polish, first round (2026-12-20): Elijah asked to "make them as stated not simple", for the effects that had been
built simpler than pitched. Things the pitches put in the world are now real 3D objects drawn in the scene (a small
kit of shapes, see How it is built) instead of flat drawings on the screen; gold and orange tints really color the
enemies; Link sits down when AFK; Victory Pose works in every form; Helicopter really lifts him; Din's Fire Hiccups,
Invasion and Stuck Mask work in both games; Sword Toss throws Link's own sword; FINISH HIM! tears the enemy in two
halves. Trivia Time (third list), skipped at first, is built too, for 534 effects. (533 since 2026-12-22: Elijah had
Streamer Mode, from the sixth list, taken out, and Fake Chat kept.) The list of what changed is the
Claude Doc "Chaos Mode: effects not built or changed".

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
| Meta Effects | `chaosMeta` | on | Effects about Chaos Mode itself happen, on a timer of their own (below). Off: none of them do |
| Meta Interval (seconds) | `chaosMetaInterval` | 300 s (30 to 3600) | How long that timer takes |
| When Effects Clash | `chaosClash` | New One Takes Over | Two effects that want the same thing of the game never run together. New One Takes Over: the new one ends the old one. Running One Stays: nothing that clashes with a running effect is picked until it is over ([Effects that can't run together](#effects-that-cant-run-together)) |
| Save Before a Reset | `chaosResetSaves` | off | Get Out, and a wrong answer in Trivia Time, save the game as the pause menu does before they go to the file select screen, so only his place is lost. Off: everything since the last save is (`Chaos_Reset` in `chaos.c`) |
| Chaos Hints | `chaosHints` | on | A short hint next to the name of an effect that needs one (below) |
| Chaos Sounds | `chaosSounds` | on | An effect that would start in silence starts with a sound of the game that fits it (below) |
| Chaos Test Mode | `chaosTestMode` | off | For trying effects one at a time: the timer never picks one, and holding L in game opens a picker of every effect (below) |

**Meta Effects** (Elijah's ask, 2026-12-26: "have the effects that effect chaos mode or the bar itself as meta effects
separate from main effects on their own longer timer between activation", as the GTA V Chaos Mod has them): the effects
of the group "Chaos Itself (Meta)" on the Chaos page (`F_META` in `kChaosEffects`; the test checks that both are the same
effects). The bar never picks one. They have a timer of their own, 5 minutes by default, and a slot of their own beside
the 10 of the others, so there is one at a time and it never takes a place of theirs. It shows: a thin gold line under
the bar fills up with a star at its end, and the one that is on is first in the list, on a gold plate. The timer waits
while a timed one lasts, and only runs while Link is free, like the bar; it carries on in the other game
(`gComboCtx.prank` holds its seconds). One that does something once to the effects in play (Extend, Encore, Reroll...)
is only picked while it can do it, else the timer tries again a second later. In Chaos Test Mode they are picked by hand
like the others.

**Chaos Hints**: a small tag after an effect's name in the list that says what changed or what to do about it: "{B} off" with
the button's icon, "speed x2", "keep moving", or a small stick that shows where the effect points it next to where it is
held. It is an effect's `hint` in `CHAOS_EFFECTS` (15 characters at most; `{A}`, `{B}`, `{Z}`, `{CD}`..., `{heart}`,
`{rupee}`, `{star}`, `{skull}` and `{pad}` are pictures), written by the generator after its name in the names file.

**Chaos Sounds**: 116 effects made no sound of their own when they start, so only the list said that something had changed.
Each now starts with one of the game's sounds: a howl for Black Hole, a cucco for Cucco Cannon, a click for No Z-Targeting
(`CHAOS_SOUNDS` in `lib/combo/randomizer/custom-chaos.ts`: sound number, then the effects). The generator writes them into the
names file, next to where each name is, and the module reads one when its effect starts (`Chaos_Sound` in `chaos.c`). A sound must have
the same number in both games and play once: some go on until the game stops them (freezing ice, a rumble), and nothing here
would. An effect that makes its own sound when it starts has none there.

**Chaos Test Mode** (Elijah's ask, 2026-12-20: "an easy way for me to use each effect individually for testing in a
dev type mode"). While it is on, the bar never fills (Instant Chaos still fills it, so it can be tried too) and
"CHAOS TEST: hold L" shows under it. Holding L opens a list of every effect, numbered from 1 in the
Chaos page's order (the "Chaos Mode: every effect" doc uses the same numbers), the chosen one in the middle in yellow,
one switched off on the Chaos page in gray. It opens even while Link isn't free (knocked down, shocked, dead, in a
text box), so B can always end what's running; A only starts an effect while he is free:

| Button (L held) | Does |
| --- | --- |
| D-pad up / down | One effect back / on |
| D-pad left / right | Ten effects back / on (held, it scrolls; past the end it wraps around) |
| A | Runs the chosen effect at its length on the Chaos page, even if it is switched off there. It still has to be able to do something here and now (its rule: enemies around, a cucco in the scene...); if not, "Can't run here now" shows. One that happens once waits for Link to be free, as in a real run |
| B | Ends every effect in play (one waiting to happen never does) |

While L is held, L, A, B and the D-pad only work the list (so L doesn't toggle the minimap and the D-pad items wait).
Text boxes, cutscenes and the pause screen never open it. It is a config flag (`CFG_CUSTOM_CHAOS_TEST_MODE`), not
part of `ChaosConfig`; the code is a pack of its own (`Custom_Chaos_Test/picker.c`, `CHAOS_PACK_TEST`), in the ROM and
in memory only with the mode on (`Picker_Update` runs before the effects read the pad, `Picker_DrawHud` after the packs'
HUD). Turn it off for a real run.

On Custom > **Chaos** (Elijah's ask, 2026-12-19: a page only there while Chaos Mode is on, with every effect, a switch
for each and its length): one card per kind of effect, one row per effect with its switch (on by default) and, for an
effect that lasts a while, its length in seconds (its own default, 1 to 600; grayed out while the effect is off).
Effects that happen once say "once". At the top: how many effects are on, All On, All Off, Default Lengths and **Find an
effect**, a search by name or by what it does, whose results can be switched on or off all at once. Each group has its own
count and All On / All Off. With every effect off the page says Chaos Mode does nothing (the bar fills and nothing happens).
A length can be typed freely; it is brought within 1 to 600 when the field is left (`NumberInput.tsx`, which every number
setting uses now). There are over 840 rows: each only looks at its own two settings, so that a click draws one row again and
not all of them.

Where it comes from: `CHAOS_EFFECTS` in `packages/core/src/settings/custom.ts`, one row per effect (key, name, group,
description, `length` for one that lasts). `chaosEffectSettings` there turns each row into the settings
`chaos<Key>` (switch) and `chaos<Key>Length` (number), with literal types so `settings.chaosGiantLinkLength` is
typed. The switches have `confvar: false`, so they don't take config flags (`lib/combo/confvars.ts` skips them). The
page is `custom.chaos` in `CUSTOM_CATEGORIES`, with a `cond` (a page with a `cond` only shows while it is true), and
its cards are the `custom.chaos.*` groups in `CUSTOM_SECTIONS`. The app draws the rows with
`packages/gui/src/app/components/custom/ChaosEffects.tsx` (wired in `GeneratorCustom.tsx`), so a new row in
`CHAOS_EFFECTS` shows up on the page by itself.

The settings are in the spoiler log's settings like other customs, only while Chaos Mode is on; of the effects it says how
many are on, and then names only those with a switch or a length that was changed (`chaosUnchanged`). The generator
(`lib/combo/randomizer/custom-chaos.ts`) writes them to a file of their own in the ROM, `custom/chaos` at vrom
`0xf1600000` (`ChaosConfig` in `include/combo/chaos.h`: a u32 effect mask per 32 effects, u16 interval,
u16 meta interval (0: none), a u16 length
per effect, 1,800 bytes with 844 effects), which the module reads the first time it runs.

## How it plays

- The bar only runs while Link is free: not paused, no cutscene, no text box, no scene change, no game over, not dying.
  Out of hearts but still held by something (in the air, on a chair), he gets a second: then every effect ends, so that he can fall (`Chaos_LetDie`).
  Timed effects count down on the same clock, so a long text box doesn't eat them.
- Up to 10 effects at once, and a meta effect; the list shows the newest 7 (yellow for their first second). An effect that happens once
  stays listed for 3 seconds (blue).
- Effects that change the same thing (two cameras, two ways to get around, two things the sword turns into...) don't
  stack: picking one ends the other ([Effects that can't run together](#effects-that-cant-run-together)). An effect that
  is already running is not picked again.
- Effects that need Link to be free (bombs, enemies, rupees, things that appear, Ouch!) wait for the moment the Sabotage
  Shop also waits for (`Item_SafeToReceive`, not climbing or talking). Traps use the game's trap queue, which waits too.
  One that hasn't had its moment after 30 seconds (`WAIT_FRAMES`) gives its place back; before, several of them could
  pile up (Launch and Skyfall, while Link swam) and all go off at once.
- Nothing falls out of the world. What appears around Link is put where there is ground and no wall in between
  (`Pack_Place`, `Pack_Spot`), what comes from above starts under the ceiling (`Pack_Rise`), Link thrown over a wall stays above the
  ground he was thrown from (`Base_SafeFall`), and an enemy that is far below its place and Link all the same (2,500
  units, or 400 with a wall in between) is put back (`Chaos_Fallen`): otherwise the door of a "defeat them all" room would never open.
- A view that an effect makes can always be drawn: straight up or down, or from a place to itself, is turned into one that can
  before the game draws (`Chaos_KeepView`), and the lens flare of Ocarina of Time doesn't look for the sun off the screen
  (`Chaos_SunDepth`). Both froze the game, with Arrow Cam behind an arrow of Arrow Rain.
- An effect that can't do anything is not picked: Anti-Magic without magic, Rupee Tax under 4 rupees, Full Heal at full
  health, an enemy effect with no enemies around, a cucco storm where there is no cucco, Carousel with fewer than 2
  items on the C buttons, and so on (each effect's `CanPick` rule in its file).
- Every effect works in both games (since 2026-12-20; before, 9 were one game's only). Where one game has nothing of
  its own for an effect, it is built for it: Majora's Mask's Arwing Attack is a fighter ship of our own design and
  Ocarina of Time's Bees a swarm of our own (`Custom_Chaos_DareGear/crossover.c`); Moon Tremors in Ocarina of Time has
  Ganon roar in place of the moon. Ocarina of Time's clock effects (Time Skip, Rewind Hour, Day/Night Flip) only happen
  where time goes by.

### Effects that can't run together

Elijah asked on 2027-01-01 whether effects that change the same thing are kept apart, and then to go through all of them
and close the gaps, but to leave the combinations that are only funny together. Until then 296 effects were each in one of
36 groups, and two of a group never ran together (1,873 pairs). An effect that took two things could only name one of them,
and many had been added to none: Trivia Time over Simon Says, Sharp Sword with Rusty Sword, Super Speed with Snail Pace.

`Custom_Chaos/claims.c` has the rules now, 551 effects in 80 groups, 7,215 pairs:

- **A group is one thing of the game that an effect takes for itself**: what the stick means, how Link gets around, where
  the camera is, what his head looks like, how hard the sword hits, what an arrow is, what the floor is, and so on. An
  effect is in as many groups as things it takes (QWOP takes the stick, how he gets around, L and R).
- **Alone or shared.** Two effects that have a group `ALONE` can't run together. Those that `SHARE` it get along with each
  other, but not with one that has it alone: No Sword and Vacuum Cleaner both take the sword away, and Flamethrower,
  Lunge and Frost Touch each need one, so either of the first ends any of the others, while those three can run at once.
- **What is only funny together stays**: effects that add to each other (two winds, a lens over a tilted camera, giant
  enemies that are also invisible) or that make each other worse without breaking each other (Perfect Pairs' pairs, which
  the test checks against the groups).

What happens when two clash (`Chaos_CanPick` and `Chaos_Start` in `chaos.c`):

- The new one ends the old one, once that has had its first 10 seconds. Until then nothing that clashes with it is picked,
  nor anything that clashes with an effect that is about to start.
- With When Effects Clash set to Running One Stays, nothing that clashes with a running effect is picked until it is over.
- An effect that is over at once, and a meta effect, never ends another: they aren't picked while they clash with one.
  Nor does a main effect ever end a meta one.

**Link himself** is another matter. Dozens of effects now and then lift him, carry him off or stop everything to ask
something (a spider, a coffin, a fish hook, a quiz), and most of the time they don't. Those may run together, but
only one has him at a time: it calls `Pack_Hold()` in each frame that it does, and for the effects of every other file `Pack_Free(link)`
and `Pack_Standing(link)`, which such effects ask before they start, say no until it lets go. `Pack_Taken()` is only that
part of the question. `Zany_Carry`, `Brawl_Stop`, `Show_Stop` and the like call it by themselves. It can't tell two
effects of one file apart, so those are in a group of their file's own at the end of `claims.c` (`G_CARRY_...`).

### Effects (844)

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
| AFK | 6 s | Link ignores the controller, and sits down on the ground while he waits. |
| No Ocarina | 30 s | The ocarina can't be played, from a C button or D-pad down. |
| No Masks | 30 s | Masks can't be put on, and a worn mask comes off (one put on from the D-pad comes right back off). Transformation masks are left alone. |

**Link and Gravity** (12)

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
| Puddle Link | 40 s | Standing still melts Link into a green puddle with his hat floating in it. Nothing can hit the puddle, and moving slowly pulls him back together. |
| Old Man Link | 45 s | Link gets a long white beard, a bent back and a slow shuffle. Swinging his sword too fast throws his back out for a second. |
| Baby Link | 40 s | Link is tiny with a huge head and crawls on all fours. Any hit makes him sit down and cry fountains, which push enemies away. |

**Movement** (84)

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
| Pinball | 30 s | Link bounces off enemies like a pinball, with points. |
| Trampoline Walls | 30 s | Running into a wall bounces Link back hard. |
| Helicopter | 30 s | Charging a spin attack lifts Link off the ground, spinning like a helicopter; letting go sends him higher (no fall damage). |
| Jetpack | 20 s | Holding A makes Link fly upward with a trail of smoke, a few seconds at a time (it refuels on the ground). |
| Tornado | 30 s | Every spin attack whirls Link up into the air (no fall damage). |
| Bubble Link | 15 s | Link floats inside a giant bubble: he falls very slowly and bounces off walls, drifting over gaps. |
| Rubber Link | 30 s | Falls from a height bounce Link back up like a rubber ball, with no fall damage. |
| Giant Footsteps | 30 s | Every step Link takes shakes the camera with a thud, like a giant walking. |
| Slip 'n Slide | 30 s | Every slope becomes a slide: Link slips down and can't walk up. |
| Swap Places | 30 s | Every few seconds Link swaps places with a random enemy standing on the ground. |
| Grid Walk | 30 s | Link only walks in eight directions and snaps from one to the next. |
| Orbit | 20 s | Link circles the nearest enemy, whatever the stick says (the stick only picks the way round). |
| Rolling Stone | 30 s | Once Link rolls, he keeps rolling until he hits something. |
| Lunge | 30 s | Every sword swing throws Link a few steps forward. |
| Belly Flop | 30 s | Every jump ends in a belly flop that knocks back the enemies nearby. |
| Slippery Grip | 30 s | Link slides back down ladders and vines and lets go of ledges after a moment. |
| Sticky Walls | 30 s | Running into a wall sticks Link to it for a second. |
| Human Cannonball | 20 s | Every few seconds Link is fired forward like a cannonball, with no fall damage. |
| Glued Feet | 30 s | Link's feet stick to the floor: no jumping, and he won't walk off ledges. |
| Double Jump | 45 s | In the air, pressing A gives Link a second jump, once each time he leaves the ground. |
| Backwards Long Jump | 30 s | Backing up while Z-targeting builds more and more speed, like the famous Super Mario 64 glitch. |
| Momentum | 45 s | Link speeds up the longer he runs straight, up to triple speed, and trips if he turns sharply. |
| Wide Turns | 30 s | Link turns slowly, like someone steering a shopping cart. |
| Crab Walk | 20 s | Link only moves sideways: left and right sidestep, up and down only turn him. |
| Sidehops | 30 s | Link side-hops everywhere instead of running. |
| Snowball Link | 45 s | Rolling packs snow around Link. The ball grows as it goes and flattens enemies until it hits a wall and bursts. |
| Stilts | 45 s | Link walks on tall wooden stilts. Small enemies pass under him, but any hit topples him flat on his face, and it takes him a few seconds to climb back up. He is too tall for low places. |
| Overpacked | 45 s | Link carries everything he owns in a wobbling tower on his back. Turning too sharply tips it over and takes him down with it. |
| Paper Plane | 45 s | Every jump or fall folds Link into a paper plane that glides a long way. The stick steers it. |
| He's a Phantom | 15 s | Link becomes a ghostly version of himself that floats and goes through every wall (A: up, B: down). When it ends he is himself again, wherever he is. |
| Office Chair | 40 s | Link sits on a rolling office chair and pushes off with his feet. He glides, spins and bumps off walls. |
| Rubber Band | 40 s | Link is tied to the spot where it started by a giant rubber band. The farther he goes, the harder it pulls, and letting go of the stick slings him back past it. |
| Wrecking Ball | 45 s | A huge iron ball on a chain swings behind Link as he runs and turns. It smashes pots and enemies, and flattens Link if it catches up with him. |
| Frog Hops | 35 s | Link crouches and only moves in long frog leaps. The longer you hold the stick, the farther he jumps. |
| Grand Entrance | 120 s | Every door or loading zone shoots Link into the next room out of a cannon. |
| Epona Mode | 45 s | Link gallops like a horse with a row of carrots on screen. A spends one for a burst of speed, and running out leaves him wheezing. |
| Wind-Up Link | 45 s | Link is a wind-up toy with a key in his back. He slows down and stops when the spring runs out; mash R to wind him up again. |
| Snail Shell | 45 s | Link crawls on his belly under a giant snail shell. R pulls him inside, where nothing can hurt him but he rolls wherever the ground slopes. |
| Kite Link | 40 s | Link is a kite on a long string, and the nearest enemy or person holds the other end and runs. |
| Back to Back | 40 s | Link is stuck back to back with the nearest enemy, and they fight over which way to walk. |
| Bouncy Castle | 40 s | The whole ground is a bouncy castle. Link, enemies and pots bounce higher with every landing. |
| Firecracker Shoes | 40 s | Every step goes off like a firecracker. The longer Link runs, the higher he hops, until one step launches him. |
| Log Rolling | 40 s | Link balances on a huge rolling log that goes the opposite way he walks and flattens what it meets. |
| Flying Carpet | 35 s | Link stands on a flying carpet that never stops. It dips, swerves and dumps him off when it feels like it. |
| Rope Swing | 60 s | Every jump grabs a rope hanging from nowhere. Link swings on it until he lets go with A. |
| Shuffleboard | 45 s | Link stands still until you hold A for power, then slides across the area like a puck and knocks everything aside. |
| Falling Up | 45 s | Every 10 seconds gravity turns around for 3 seconds. Link, enemies and pots fall up, then all come down again. |
| Inchworm | 40 s | Link gets around like an inchworm: he folds up, stretches out flat and folds up again, one lurch at a time. |
| Mole Rolls | 45 s | Every roll takes Link underground. He digs on as a moving heap of dirt and pops up where he least wants to be. |
| Two Left Feet | 45 s | Both of Link's feet are left ones. He walks in curves and trips over himself whenever he turns right. |
| Buried to the Neck | 45 s | Only Link's head sticks out of the ground, plowing along. Every enemy wants to kick it. |
| Yo-Yo Link | 45 s | Link is on the end of a giant's yo-yo. He runs out as far as the string goes, spins on the spot and gets reeled back. |
| Hamster Ball | 45 s | Link runs inside a big clear ball. It picks up speed downhill, flattens enemies, and takes him around with it when he stops. |
| Skipping Stone | 45 s | Every jump and every fall skips Link across the ground like a flat stone, four or five bounces far. |
| Ballet | 45 s | Link gets around in twirls and leaps. They look lovely, take him too far and kick whoever is in the way. |
| Dragged Along | 40 s | A rope ties Link's ankle to a bolting horse that drags him around the area on his back until he cuts it. |
| Hopscotch | 45 s | A chalk court draws itself in front of Link wherever he goes. Stepping on a line trips him. |

**Link's Look** (28)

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
| Tiny Legs | 30 s | Link's legs shrink to stubs and he waddles. |
| Noodle Arms | 30 s | Link's arms stretch long and floppy. |
| Bobblehead | 30 s | Link's big head wobbles on a spring as he moves. |
| Owl Head | 20 s | Link's head slowly turns all the way around, again and again. |
| Long Neck | 20 s | Link's neck stretches until his head floats high above his body. |
| Tiny Sword | 30 s | Link's sword, and the hand holding it, are drawn tiny; its reach stays the same. |
| Giant Sword | 30 s | Link's sword, and the hand holding it, are drawn huge; its reach stays the same. |
| Stop Motion | 30 s | Link is drawn at a few frames a second, like clay animation, while the world runs smoothly (his sword still hits where it really is). |
| Accordion Link | 30 s | Link is wound up like an accordion: he waddles around squashed, his folds opening and closing with every step. |
| Wrong-Way Joints | 30 s | Link's knees and elbows bend the wrong way, whatever he does. |
| Hot Pants | 30 s | Living flesh spurts out of Link and morphs his body out of shape, like the Cream Starter in JoJo's Bizarre Adventure part 7. It covers his mouth too: no ocarina while it lasts. |
| Long Nose | 45 s | Link's nose keeps growing until it sticks out like a pole. It pokes enemies and stops him short of walls. |
| Spare Parts | 40 s | Every few seconds swaps two parts of Link's body, so a foot may end up where his head was. |
| Slinky Link | 40 s | Link's middle is a loose spring. His legs walk off first, his top half snaps after them, and on slopes he tumbles down end over end. |
| Toy Brick Link | 50 s | Link is a toy brick figure. A hit bursts him into bricks that snap back together, and stepping on a loose brick hurts. |
| Giant Hands | 45 s | Link's hands are as big as he is. They drag on the floor and slap enemies flat, but he can't use items or the ocarina with them. |
| Skeleton Link | 50 s | Link is nothing but bones. A hit scatters them all over, and he has to wait while they crawl back together. |
| Sponge Link | 50 s | Link is a sponge. Water swells him into a heavy, dripping block, and a hit squeezes it out in a jet that throws him backward. |
| Lobster Hands | 45 s | Link has claws instead of hands. He can't hold a thing, but whatever he pinches he won't let go of. |

**Screen and Sound** (68)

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
| Heat Vision | 20 s | The world goes dark blue while Link and enemies glow orange. |
| Low Render Distance | 30 s | Anything a short way off fades into darkness. |
| Fullbright | 30 s | Lighting is off: everything is drawn at full brightness. |
| No Sky | 30 s | The sky is gone. |
| Shattered Screen | 30 s | Cracks spread over the screen as if the TV broke, worse and worse until the game is barely visible. |
| Static | 20 s | TV static flickers over the picture. |
| Portrait Mode | 30 s | Black bars on the left and right squeeze the view into a tall strip. |
| No Minimap | 60 s | The minimap is gone. |
| I Need Glasses | 20 s | The picture goes blurry (misty in emulators that can't blur it). |
| Roll Credits | 30 s | Credits scroll over the screen while you keep playing. |
| Speed Lines | 30 s | Anime speed lines streak across the screen while Link runs. |
| Confetti Rain | 20 s | Confetti falls from the sky everywhere. |
| Bubbles | 20 s | Soap bubbles float up all around Link. |
| CRT Scanlines | 45 s | Dark lines run across the picture, like an old TV. |
| Silent Film | 30 s | Black and white with film flicker and dust, plus title cards like "Link rolls!" |
| Mouse Cursor | 30 s | A computer mouse cursor wanders over the screen and "clicks" on things. |
| Ink Splats | 45 s | Every hit splats ink over part of the screen, which slowly drips away. |
| Raindrops on the Lens | 30 s | Water drops run down the screen, as if the camera were out in the rain. |
| Deal With It | 15 s | Pixel sunglasses drop onto Link's face. Then an obnoxious, over-the-top classic MLG edit of Link plays for a few seconds and can't be skipped. |
| Heartbeat | 30 s | The view pulses like a heartbeat, faster as Link's hearts run low. |
| Comic Book | 45 s | "POW!", "BAM!" and "ZAP!" burst onto the screen with every hit, given or taken. |
| Digital Rain | 30 s | Green characters rain down over the screen. |
| Camcorder | 45 s | A blinking REC dot, a battery, a timestamp and viewfinder corners frame the screen. |
| Shrinking Screen | 30 s | The picture slowly shrinks into a small box in the middle, then grows back. |
| Giant HUD | 30 s | Hearts, rupees, magic and buttons are drawn three times bigger and cover much of the screen. |
| Speeding Ticket | 45 s | A speedometer shows Link's speed; going over the limit flashes "SPEEDING" and fines him 10 rupees and a quarter heart every 2 seconds. |
| Commercial Break | once | Everything stops for a fake commercial: "We'll be right back", then an ad for a made-up product from the world of Zelda. |
| Motion Blur | 30 s | Everything leaves a blurry smear behind it as it moves. Some emulators may not show it. |
| Flashlight | 30 s | Everything is dark except a beam of light in front of Link. |
| News Ticker | 45 s | A news ticker scrolls along the bottom with headlines about what Link is doing: "LOCAL HERO ROLLS INTO WALL". |
| Game Boy | 30 s | The picture turns shades of green, smaller, inside a chunky handheld's frame. |
| Photo Filters | 30 s | Photo-app filters change every few seconds, each with its name (Valencia, Clarendon, Juno...). |
| Helpful Assistant | 45 s | A paperclip assistant pops up with useless help ("It looks like you're trying to fight an enemy..."). Closing it with A only brings it back a few seconds later. |
| Film Noir | 45 s | Black and white, with blind shadows across the screen and a detective's narration in captions ("The rain fell like bad news."). |
| Bucket Head | 60 s | A bucket drops over Link's head and leaves only a slit to see through. Bonking into a wall three times knocks it off. |
| Blank World | 30 s | The ground, walls and sky vanish. Only Link, enemies and objects are left, floating in black. |
| Windshield | 45 s | Mud splats over the picture and a giant squeaky wiper smears it back and forth. |
| Fly on the Screen | 45 s | A big fly crawls around on the picture. A sword swing scares it off for a moment, then it brings a friend. |
| Fish Tank | 45 s | The picture is inside a fish tank, with fish swimming past the glass, seaweed at the bottom and a little castle in the corner. |
| Silhouette | 35 s | Everything is a black shape in front of a glowing sunset sky. |
| Double Vision | 40 s | Link, enemies and people are all drawn twice and drift apart and back together, so you can't tell which one is real. |
| Sliding Puzzle | 40 s | The picture is cut into nine tiles, and two of them trade places every few seconds. |
| Echolocation | 45 s | The picture is black. Every sword swing sends out a ring that shows the area for a second. |
| Cat in the Way | 45 s | A cat strolls in front of the picture, sits down and presses a button with its paw now and then. |
| Mosaic | 45 s | The picture breaks up into bigger and bigger squares until Link is four blobs, then clears up again. |
| Hand-Crank Lamp | 50 s | The picture keeps getting darker. Every roll cranks the light back up. |
| Kaleidoscope | 40 s | The picture breaks into six mirrored pieces that turn slowly. One of them is the real one. |
| Map Only | 40 s | The picture goes dark and only a hand-drawn map is left, with Link and the enemies as little crosses. |

**Camera** (35)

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
| Kill Cam | 30 s | Every enemy defeat plays in slow motion with a dramatic zoom. |
| Dramatic Zoom | 30 s | Now and then the camera zooms right into Link's face. |
| Enemy Cam | 20 s | The camera follows the nearest enemy instead of Link. |
| Survival Horror | 30 s | The camera sits in fixed spots around the room and cuts between them as Link moves. |
| Selfie Cam | 20 s | The camera looks at Link's face from the front while he runs. |
| Ankle Cam | 30 s | The camera sits down at Link's ankles. |
| Side-Scroller | 30 s | The camera locks to Link's side, like a 2D game. |
| Dolly Zoom | 20 s | The background stretches away and rushes back while Link stays the same size, the dizzy movie shot. |
| Over the Shoulder | 45 s | The camera sits close behind Link's shoulder, like a modern third-person game. |
| Jump Cuts | 30 s | The camera cuts to a new dramatic angle every 2 seconds. |
| Helmet Cam | 30 s | The camera is strapped to Link's head, just behind his eyes, and bobs with every step. |
| Arrow Cam | 60 s | The camera rides on every arrow or seed Link shoots and every bomb he throws until it lands. |
| Clumsy Cameraman | 45 s | Now and then the cameraman trips. The camera drops to the ground, lies there sideways and gets picked up again. |
| Getting Closer | 50 s | Every hit, given or taken, moves the camera a step closer, until Link's hat fills the screen. |
| Yo-Yo Cam | 35 s | The camera shoots up into the sky and drops back down to Link, over and over, like a yo-yo. |
| Sword Cam | 35 s | The camera sits on the tip of Link's sword, so every swing whips the picture around. |
| Wrong Hero | 45 s | The camera decides that a nearby pot, rock, bush or box is the hero and films that instead. Break it and it picks another one. |
| Fairy Cam | 40 s | You see through Navi's eyes as she flutters off to look at whatever is interesting. |
| Glass Floor | 35 s | The camera looks up from under the ground, so all you see are the soles of everyone's feet. |
| Swing Set | 45 s | The camera sits on a swing, going far out over Link and all the way back. |
| Stolen Camera | 45 s | An enemy or NPC grabs the camera and runs off with it, filming itself. Hit it to get the picture back. |
| Periscope | 45 s | Link is watched through a periscope. It turns whenever it likes and dips under water every few seconds. |
| Boring! | 60 s | If nothing happens for 5 seconds, the camera gets bored and flies off to watch something better. A fight brings it back. |

**Health, Magic and Items** (16)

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
| Rupee Splash | 30 s | Every hit knocks 5 to 10 rupees out of Link, which he can grab back. |
| Shy Items | 30 s | Rupees and hearts slide away when Link gets close (they go back where they were when the effect ends). |
| Exploding Rupees | 30 s | Picking up rupees sets off a small explosion (a quarter heart). |
| Poisoned | 90 s | Link's hearts turn green and he loses a quarter heart every 3 seconds until he finds a heart to pick up. |
| Sunburn | 45 s | Link is bright red. Everything he touches, walls, doors, pots and people, makes him scream and jump in the air. |
| Hearts for Ammo | 50 s | Every arrow, seed, bomb and nut Link uses comes out of his hearts instead, a heart at a time. |

**Combat and Weapons** (29)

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
| Midas Touch | 30 s | Enemies Link hits turn to gold (and stay gold while it lasts), sparkle and drop rupees. |
| Sword Beam | 20 s | Every swing shoots a sword beam (a beam of light), like the first Zelda. |
| Balloon Bombs | 30 s | Bombs float upward like balloons until they explode. |
| Bouncy Bombs | 30 s | Bombs bounce around like rubber balls before they blow. |
| Giant Bombs | 30 s | Bombs are drawn huge (the blast stays the same). |
| Ticking Head | 15 s | A lit bomb sits on Link's head, ticking, and goes off with a small blast (half a heart) when the effect ends. |
| Confetti Sword | 30 s | Every sword swing shoots out confetti. |
| Party Poppers | 30 s | Enemies burst into confetti when they die. |
| Explosive Landing | 30 s | Every landing from a jump or a fall sets off an explosion that hurts enemies but not Link. |
| Rocket Jump | 30 s | Explosions near Link, and his Megaton Hammer, launch him high into the air without hurting him. |
| Hit Stop | 30 s | Every hit freezes everything for half a second with a flash, anime style. |
| Damage Dice | 45 s | Every hit, on Link or on an enemy, rolls a die on screen. The number is how much it hurts. |

**Traps** (6)

| Effect | Length | What it does |
| --- | --- | --- |
| Ice Trap | once | Link is frozen in ice. |
| Shocking! | once | Link is electrocuted (no damage). |
| On Fire! | once | Link catches fire (the Goron Tunic protects). |
| Knockback | once | Link is knocked over. |
| Anti-Magic | once | The magic meter is emptied. |
| Ouch! | once | Link loses one and a half hearts, never below a quarter heart, and is knocked over. |

**Bombs, Enemies and Rupees** (28)

| Effect | Length | What it does |
| --- | --- | --- |
| Bomb Rain | once | Five lit bombs fall around Link. |
| Ambush! | once | Three Keese or a Wallmaster attack. Where those can't appear (cleared rooms, missing enemy souls, or in Majora's Mask a place without them), it is a Bomb Rain instead. |
| Rupee Rain | once | Twelve rupees pop out around Link. |
| Rupee Tax | once | A quarter of your rupees are gone. |
| Full Heal | once | Health is refilled. |
| Airstrike | once | A line of explosions marches across the ground toward Link. |
| Cat Toy | 40 s | A giant cat's paw reaches in from the edge of the area and bats Link around like a toy. |
| Catch of the Day | 60 s | A giant fishhook comes down from the sky with a rupee as bait. Touch it and Link is reeled up, weighed and thrown back. |
| Magnifying Glass | 40 s | A giant magnifying glass hovers above and chases Link with a burning spot of sunlight, like an ant. |
| Dinner Table | 40 s | A giant knife and fork come down out of the sky and try to pick Link up. |
| Geysers | 45 s | Jets of steam burst out of the ground. Standing on one shoots Link, enemies and pots sky-high. |
| Volcano | 50 s | A small volcano pushes out of the ground, spits burning rocks and pours out lava that spreads. |
| Sinkholes | 45 s | The ground cracks and falls away in round holes. Falling in costs a heart and drops Link back out of the sky. |
| Swinging Axes | 45 s | Giant axes swing back and forth across the area. |
| Steamroller | 45 s | A steamroller drives after Link. If it catches him, he is flat as paper for 5 seconds. |
| Gas Leak | 50 s | The area slowly fills with green gas. The first spark, a bomb, fire or a sword on stone, sets all of it off. |
| Lit Fuse | 30 s | A long fuse burns across the area toward a stack of powder kegs. Stamp it out in time, or run. |
| Turntable | 45 s | The ground turns like a record and carries Link, enemies and pots around, faster and faster. |
| Loose Portals | 45 s | Pairs of glowing portals open and close. Whatever goes in one comes out of the other: Link, enemies, bombs and arrows. |
| Something in the Fog | 50 s | A wall of fog creeps across the area. Inside it, something big and unseen grabs Link and throws him back out. |
| Ball Pit | 45 s | The area fills waist-deep with colored balls. Link wades through them, and he can't see what else is in there. |
| Down Came the Spider | 45 s | A giant spider lets itself down on a thread over Link, wraps him up and hangs him from the sky until he wriggles free. |
| Tumbleweeds | 45 s | Huge thorny tumbleweeds roll in on the wind. Whoever they hit sticks to them and rolls along. |
| Spring Cleaning | 50 s | A giant broom sweeps the area every 10 seconds. Everything ends up in a heap in the corner, Link included. |
| Thin Ice | 45 s | The ground is thin ice that cracks under Link when he stops. If it breaks he falls into freezing water. |
| Beach Ball | 45 s | A beach ball the size of a house bounces around the area and bowls over everything in its way. |
| Open Grave | 50 s | Graves with Link's name on the stone open up in front of him. If he falls in he gets buried and has to dig himself out. |
| Sprinklers | 45 s | Lawn sprinklers pop out of the ground, and their jets shove Link around. Now and then one sprays something green. |

**Things That Appear** (11)

| Effect | Length | What it does |
| --- | --- | --- |
| Jackpot | once | A 200 rupee rupee pops out. |
| Heart Rain | once | Six recovery hearts fall around Link. |
| Free Fairy | once | A healing fairy appears. |
| Bombchu Panic | once | Three lit Bombchus scurry off around Link. |
| Cucco Storm | once | Six angry cuccos swoop in. Only where the scene has a cucco. |
| Arwing Attack | once | In Ocarina of Time, its hidden Arwing flies in and shoots at Link. Majora's Mask has none: there a brass fighter ship of our own design makes strafing runs and fires twin lasers (half a heart a hit), outdoors only. Two hits from an arrow, the hookshot or the sword bring it down; after 20 seconds it flies off. |
| Like Like Hug | once | A Like Like appears in front of Link. Only where the scene has Like Likes. |
| ReDead Stare | once | A ReDead appears behind Link. Only where the scene has ReDeads or Gibdos. |
| Stalchild Rise | once | Three Stalchildren rise around Link. Only where they already appear (Hyrule Field at night in Ocarina of Time, Ikana Graveyard in Majora's Mask). |
| Fish Rain | once | Fish fall from the sky and flop around. |
| Bees | once | A swarm of bees chases Link and stings. In Majora's Mask the beehives' own bees, where there are beehives; Ocarina of Time has no bees, so five of our own chase him for 12 seconds (a quarter heart a sting; a sword swing or anything he shoots swats them). |

**Enemies** (77)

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
| Prop Hunt | 20 s | Every enemy looks like a pot: the area's own pot where there is one, a pot of Chaos Mode's own elsewhere. |
| Moonwalking Enemies | 30 s | Enemies are drawn facing backward while they chase Link. |
| Flat Enemies | 30 s | Enemies are drawn flat as paper. |
| Noodle Enemies | 30 s | Enemies are drawn stretched tall and thin. |
| Jelly Enemies | 30 s | Enemies wobble like jelly. |
| Home Run | 30 s | Every sword hit sends the enemy flying high into the air and far away (bosses stay put). |
| Pancake Enemies | 30 s | Enemies are squashed flat like cartoon pancakes when hit, stay flat for a second, then pop back up. |
| Kamikaze | 20 s | Enemies and people run straight at Link and explode when they reach him, then are sent back where they came from for a few seconds. |
| Nothing Personal | 30 s | An enemy teleports right behind Link every few seconds (the "teleports behind you" meme). |
| Health Bars | 60 s | Every enemy shows a health bar over its head. |
| Elite Enemy | 60 s | One enemy nearby turns huge and gold, and gets triple health and a big health bar at the bottom of the screen. Defeating it leaves a reward. |
| Boo Rules | 30 s | Enemies freeze while Link looks at them and creep closer when he turns away. |
| Shrinking Enemies | 45 s | Every hit shrinks an enemy, and the very small ones pop. |
| Growing Enemies | 45 s | Enemies are drawn bigger the longer they stay alive. |
| Enemy Pinata | 60 s | Defeated enemies burst into a shower of rupees and hearts. |
| Enemy Swap | 30 s | Enemies swap places with each other every few seconds. |
| Drop In | once | Every enemy nearby is lifted high above Link and falls toward him (the ones that fly stay up there a while). |
| Respectful Enemies | 30 s | Enemies bow deeply every time Link swings his sword. |
| Clumsy Enemies | 30 s | Enemies trip and fall flat every few seconds. |
| Hydra | 60 s | Every defeated enemy splits into two smaller copies of itself, once (only enemies the game can safely copy). |
| Bullet Hell | 30 s | Enemies fire slow rings of shots every few seconds; each shot that touches Link costs a quarter heart. |
| Pickpockets | 60 s | An enemy that hits Link steals some rupees and runs off; defeating it gives them back. |
| Trash Talk | 45 s | Enemies show taunting speech bubbles like "Is that all?" and "My grandma hits harder." |
| Tiny Army | once | Ten tiny copies of the nearest enemy swarm Link; one hit beats each (only enemies the game can safely copy). |
| Floating Enemies | 30 s | Enemies drift up off the ground and bob in the air like balloons, still attacking. |
| Magnetic Enemies | 30 s | Enemies are pulled toward each other and bump together into a pile. |
| Lovestruck | 30 s | Hearts pop over enemies and they follow Link without attacking, until he hits one: then they all turn angry and fast. |
| Enemy Shields | 45 s | A shining bubble around every enemy blocks the first hit it takes. |
| Twins | 30 s | Every enemy gets a shadow twin that copies its every move from the other side of Link. Hitting a twin hurts the real one. |
| Hungry Enemies | 45 s | Enemies race Link to dropped rupees and hearts, and grow bigger and tougher with every one they eat. |
| Sore Losers | 45 s | Every defeated enemy bursts into three angry cuccos that peck at Link. A sword swing shoos one away. |
| Bounty Target | 60 s | One enemy gets a "WANTED" poster over its head: it is faster and tougher, and defeating it pays 100 rupees. |
| Pack Tactics | 45 s | Enemies stop one by one and wait until they are all ready, then rush Link together. |
| Grudge Holder | 120 s | The first enemy Link hits follows him through every door and loading zone until he defeats it (where its kind can appear). |
| Healers | 45 s | One enemy glows green and heals the others; none of them can die while it stands. |
| Adaptive Enemies | 45 s | Every hit Link lands on an enemy makes that enemy faster and harder hitting. |
| Revenge | 45 s | When Link defeats an enemy, the nearest other one yells "You killed my brother!" and grows bigger and faster. |
| Hit and Run | 45 s | Enemies dash in one at a time, hit Link once and run far away before he can strike back. |
| Front Armor | 45 s | Enemies take no damage from the front; only hits from the side or behind count. |
| Elemental Enemies | 45 s | Every enemy is on fire or covered in ice: touching one sets Link on fire or freezes him solid. |
| Slime Trails | 45 s | Enemies leave a trail of glowing slime. Stepping in it slows Link to a crawl. |
| Reinforcements | 45 s | Every 10 seconds another enemy of a kind already in the area floats down under a parachute. |
| Time-Bomb Enemies | 40 s | Every enemy has a countdown over its head and blows up at zero. Beating it first defuses it. |
| Vengeful Ghosts | 60 s | Every defeated enemy leaves a ghost of itself that chases Link for 10 seconds and passes through walls. |
| Rolling Enemies | 35 s | Enemies curl up and roll at Link like bowling balls, bouncing off the walls when they miss. |
| Honorable Duel | 45 s | Only one enemy fights at a time. The others form a ring and watch, and the next one steps in when it falls. |
| Ceiling Crawlers | 40 s | Enemies wait high overhead, out of view. Only their shadows show where they will drop when Link walks under them. |
| Hug It Out | 45 s | Enemies cry and swords can't hurt them. Pressing A next to one hugs it, and it walks off happy. |
| Burrowers | 45 s | Enemies dive into the ground and burst out under Link. A moving mound of dirt shows where they are. |
| On Strike | 45 s | Enemies stop fighting and wave picket signs like "FAIR PAY". Hit one and every striker charges at once. |
| Shapeshifters | 45 s | Every hit turns an enemy into another kind that lives in the area. |
| Mimics | 60 s | Some of the pots and crates around are enemies with teeth. They bite when Link comes close and hop after him. |
| Angry Parents | 60 s | Every defeated enemy has a giant parent, which stomps in looking for whoever did it. |
| Substitution | 60 s | The first hit on an enemy leaves a wooden log in a puff of smoke, and the enemy is right behind Link. |
| Cucco Cavalry | 45 s | Enemies appear wherever Link is, ride giant cuccos and charge at him in turns. |
| Grabby Shadows | 45 s | Enemies' shadows stretch across the floor and hold Link's feet until he hits the shadow. |
| Jack-in-the-Box | 45 s | Striped boxes drop around Link and wind up with a little tune. Some hold an enemy, some a boxing glove, some nothing. |
| Tax Collectors | 60 s | Enemies don't hurt Link. Each touch takes a tenth of his rupees instead, and once he is broke, they take hearts. |
| Wrestlers | 50 s | Enemies grab Link, lift him over their heads, slam him into the ground and pose for the crowd. |
| Gone Fishing | 50 s | Enemies cast fishing lines at Link. They reel in his hat, his rupees or all of him. |
| Belly Floppers | 45 s | Enemies leap high into the air and come down on Link belly first. |
| Bad Breath | 50 s | A green cloud hangs in front of every enemy. Inside it Link coughs, staggers and walks the wrong way. |
| Rocket Packs | 40 s | Enemies strap rockets to their backs. They fly in wild loops trailing smoke, and blow up where they land. |
| On the Beat | 50 s | Enemies only move on the beat of a drum, all at once. The drum gets faster and faster. |

**People and Animals** (31)

| Effect | Length | What it does |
| --- | --- | --- |
| Ghost Town | 30 s | Every person and animal in the area vanishes. Shops and quests come back when it ends. |
| Riot | 20 s | People hurt Link when he touches them. |
| Companion Doggo | 60 s | A dog follows Link around. Only where dogs live. |
| Dance Troupe | 20 s | A ring of cuccos dances around Link. Only where cuccos live. |
| You Are Famous | 20 s | Every person in the area comes over and follows Link around. They go back when it ends. |
| Price Surge | 60 s | Shop prices jump up and down every few seconds (from half to three times the price). |
| Panic Mode | 30 s | Every person runs around in circles with "AAAH!" over their head. |
| Giant NPCs | 45 s | Every person is drawn three times bigger. |
| Hecklers | 45 s | People throw rocks at Link as he walks by (a quarter heart a hit) and laugh at him in speech bubbles. |
| Everyone Is Link | 45 s | Every enemy and person looks exactly like Link. Good luck telling them apart. |
| Backwards Day | 60 s | People walk backward and their text boxes print backward, last word first. |
| Hide and Seek | 45 s | Everyone nearby vanishes and hides behind something. Find them all before time runs out or they all throw rocks at once. |
| Will You Marry Me? | 60 s | The nearest person or enemy proposes. Say yes and it follows Link with hearts over its head, then takes half his rupees at the end. Say no and it slaps him. |
| Giant Cucco | 45 s | A cucco the size of a house wanders through the area. Its steps shake the ground and it pecks at anything that moves. |
| Walk the Dog | 45 s | Link holds a huge dog on a leash. It drags him toward every enemy, pot and person it spots. |
| Food Fight | 45 s | Enemies and people throw pies, tomatoes and fish. A pie in the face blinds Link until he wipes it off. |
| Conga Line | 45 s | Every person and enemy that sees Link joins a conga line behind him, hands on hips, and the line pulls him off course. |
| Cow Stampede | 50 s | A herd of cows thunders across the area every 15 seconds and tramples everything, Link included. |
| Dogpile | 30 s | Everyone nearby, enemies too, jumps on Link in one big heap. Mash A to dig him out. |
| Mime Attack | 45 s | A mime follows Link and builds invisible walls around him. Only the mime's hands show where they are. |
| Strict Grandma | 60 s | A tiny old lady follows Link and smacks him whenever he breaks a pot, cuts grass or draws his sword. |
| Loudmouth | 45 s | Someone follows Link and shouts "HE'S OVER HERE!" so every enemy in the area comes running. |
| Special Delivery | 50 s | A postman keeps running up with parcels. Open them and find rupees, a lit bomb, bees or an angry enemy. |
| Pushy Salesman | 50 s | A salesman pops up every few seconds. Every "No" makes the offer worse, "Yes" costs 50 rupees for a rock, and the two keep trading places. |
| Mistaken Identity | 50 s | Everyone takes Link for someone who owes them money. Each one asks for 20 rupees, or throws a punch. |
| Skunked | 50 s | A skunk got Link. People run from him, shops won't serve him, and a cloud of flies hides the view. |
| Moving Day | 60 s | Movers carry the area away piece by piece: pots, signs, chests, enemies, textures, polygons and finally Link. |
| Boxing Kangaroo | 50 s | A kangaroo in boxing gloves hops in, boxes Link around the area and stuffs him into its pouch. |
| Underfoot | 45 s | A dozen cats rub against Link's legs. If he treads on a tail, all of them go for his face. |
| Kick Me | 50 s | Someone has stuck a sign on Link's back. Everybody who can read it, enemies, townspeople and Cuccos, comes and kicks him. |
| Ant Colony | 50 s | A trail of ants carries off everything that lies on the ground, and Link too if he stands still for 2 seconds. |

**Pots and Crates** (2)

| Effect | Length | What it does |
| --- | --- | --- |
| Jumpy Pots | 20 s | Pots, crates and rocks hop around. |
| Flying Pots | 20 s | Pots, crates and rocks float up into the air. |

**Time** (7)

| Effect | Length | What it does |
| --- | --- | --- |
| Fast Clock | 30 s | Time runs ten times faster in Ocarina of Time, four times in Majora's Mask (never past 6:00 AM there). Only where time goes by. |
| Frozen Clock | 60 s | Time stops. |
| Day/Night Flip | once | Day becomes night, or night becomes day. In Ocarina of Time only where time goes by. In Majora's Mask the clock jumps to just before the next 6 PM or 6 AM, like the Song of Double Time, and never on the final night. |
| Moon Tremors | 30 s | Every few seconds the ground shakes and the moon cries out. Ocarina of Time has no moon to fall: Ganon roars instead. |
| Time Skip | once | The clock jumps one hour ahead. In Majora's Mask never past 6:00 AM; in Ocarina of Time only where time goes by. |
| Bullet Time | 15 s | Everything moves at half speed, Link included. |
| Rewind Hour | once | The clock goes back one hour (never back over 6 AM or 6 PM, so never into the day before). In Ocarina of Time only where time goes by. |

**Fake-Outs and Fairy Talk** (9)

| Effect | Length | What it does |
| --- | --- | --- |
| Navi Tips | 60 s | Navi (Tatl in Majora's Mask) keeps stopping Link to give useless tips. |
| Fake Crash | 3 s | The game seems to crash. It doesn't. |
| Fake Game Over | 5 s | A Game Over screen... just kidding. |
| Rude Navi | once | Navi (Tatl in Majora's Mask) pops up with an insult. |
| Simon Says | 3 s | A button shows on screen: press it before its time runs out, or Link loses all his hearts. Its length is the time to press it. |
| Fake Teleport | 4 s | The screen fades out as if Link is warping, then fades back in where he was. |
| Pause | once | The game opens the pause menu by itself. |
| Loading Screen | 3 s | A fake "Loading..." screen with a spinner and a useless tip. Everything stops while it shows. |
| Buffering | 2 s | The game freezes under a spinning buffering wheel. |

**Chaos Itself (Meta)** (58)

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
| Re-Invoke | once | The last three effects happen again. |
| Feed the Chaos | 90 s | Every rupee, heart and magic jar Link picks up also fills the chaos bar a little. |
| Chain Reaction | 60 s | Every hit Link takes starts another random effect for 10 seconds. |
| Bribe | 150 s | Before each new effect its name shows up with a price. Hold L to pay, and it goes away. The price starts at 10 rupees and doubles every time. |
| Motion Meter | 60 s | The chaos bar stands still while Link does, and the faster he moves, the faster it fills. |
| Who Knows How Long | 90 s | Effects that start while it runs last anywhere from 3 seconds to 3 minutes, and their bars show "???". |
| Chaos Channel Surfing | 40 s | Every 4 seconds the current effect is swapped for a new one with a burst of static, as if someone were flipping channels. |
| Fight It Off | 90 s | Running effects don't end on their own. Every enemy Link defeats ends one, and the rest stop when this one does. |
| Dam Break | 120 s | New effects are held back and stack up on screen. When this ends, all of them start at once. |
| Broken Timer | 90 s | The chaos bar jumps ahead, runs backward, stops and races, so nobody knows when it is full. |
| Aftershocks | 90 s | Every effect that ends comes back once for 5 seconds, half a minute later. |
| New Room, New Rules | 150 s | Every door or loading zone swaps all running effects for new ones. |
| The Bar Bites Back | 60 s | The chaos bar drops into the area as a long, angry snake. Its bites fill the bar and hits on it empty it. |
| Late Notice | 120 s | Effects start 10 seconds before the bar and the list tell you about them. |
| Salt in the Wound | 90 s | Every hit Link takes adds 5 seconds to everything that is running. |
| No Rest | 90 s | The moment an effect ends, another one takes its place. |
| Chaos Forecast | 150 s | The bar shows the next three effects in advance. |
| Stuck on Repeat | 150 s | The bar keeps picking the same effect, a little longer each time, until this ends. |
| Runaway Bar | 90 s | The chaos bar grows legs, jumps off the screen and runs around the area, filling twice as fast while it's loose. Catch it to hang it back up. |
| Kill Switch | 120 s | A big red switch stands somewhere in the area. Hitting it ends every running effect, but the bar gets faster each time and the switch moves. |
| One-Upper | 120 s | Each new effect has to beat the last one: it runs 5 seconds longer, and so does the next. |
| Musical Chairs | 120 s | Five effects circle Link like chairs while music plays. When it stops, the one he is closest to starts. |
| Swing and Swap | 90 s | Every hit with the sword swaps one running effect for a different one. |
| Raining Chaos | 75 s | Glowing balls fall from the sky, each with an effect inside. If one lands near Link its effect starts. |
| Deadline | 120 s | Each time the bar starts over, a flag goes up somewhere in the area. If Link doesn't touch it before the bar is full, two effects start instead of one. |
| Trigger Happy | 90 s | Every swing of the sword and every item Link uses fills the bar by a tenth. |
| Night Owl | 120 s | The bar crawls by day and races at night, and the clock runs fast while this is on. |
| Kick Him When He's Down | 90 s | The fewer hearts Link has left, the faster the bar fills. |
| Cut Off One Head | 90 s | Every effect that ends grows back as two others, each half as long. |
| Sleeper Agents | 150 s | New effects do nothing at first. Each one wakes up at some random moment in the next two minutes. |
| Perfect Pairs | 120 s | Effects only come in pairs that make each other worse, like ice floors with strong wind or giant enemies with a tiny Link. |
| Chaos Generator | 60 s | A rattling machine lands in the area and pumps out an effect every 3 seconds until Link smashes it. |
| Snowball Effect | 150 s | The next effect picks up another one every 10 seconds as it rolls along. They all end together. |
| No Loitering | 90 s | The longer Link stays in one spot, the faster the bar fills. Moving on slows it down again. |
| Tripwires | 90 s | Thin wires are stretched all over the area. Every one that Link walks into starts an effect. |
| Auto-Renewal | 120 s | Every effect renews itself when its time is up, unless Link stands still and holds L for 3 seconds to cancel it. |
| Side Effects | 120 s | Every main effect gives Link a small ailment for as long as it lasts: hiccups, a limp, slippery hands or a sneeze. |
| Winning Streak | 90 s | The longer Link goes without getting hurt, the faster the bar fills. One hit and it's back to normal. |
| Four Little Bars | 90 s | The chaos bar breaks into four small ones. Each fills at its own speed and starts effects that last 10 seconds. |
| Dead Man's Switch | 60 s | Hold B and don't let go. When Link does, an effect starts, and another one every 5 seconds until he holds it again. |
| Vending Machine | 150 s | Effects no longer end by themselves. A vending machine in the area sells the endings for 40 rupees each, and now and then it gets stuck and needs a kick. |
| Needy Bar | 90 s | The bar whines for attention. Press the button it asks for within 3 seconds, or it throws a tantrum and sets off an effect. |
| False Alarms | 180 s | Most of the time a full bar does nothing at all. Every fourth, fifth or sixth time, four to eight effects start at once. |

**Link's Antics** (37)

| Effect | Length | What it does |
| --- | --- | --- |
| T-Pose | 20 s | Link is stuck in a T-pose, arms out, but still slides wherever you steer him (his sword stays out where his arm is). |
| Pancake Landing | 30 s | Every landing squashes Link flat for a second, then he pops back up. |
| Balloon Link | 20 s | Link puffs up round and drifts slowly upward after every jump, then floats down (no fall damage). |
| Hiccups | 30 s | Every few seconds Link hops by himself with a hiccup. |
| Sneezes | 30 s | Now and then Link sneezes so hard he is pushed back a few steps. |
| Dizzy Rolls | 30 s | After every roll Link staggers around for a second, stars circling his head. |
| Drama Queen | 30 s | Every hit, even from a Keese, makes Link flop to the ground and roll around dramatically before he gets up. |
| Victory Pose | 40 s | Every 10 seconds Link stops and strikes his item-get pose, to a chime and confetti (in every form). |
| Breakdance | 30 s | Keep moving: standing still for two seconds (a warning counts down) makes Link spin on his head until the effect ends. |
| Glitchy Link | 20 s | Link's arms, legs and head twitch in random directions, like a broken model (his sword twitches with his arm). |
| Cartoon Ledge | 40 s | Walk off a ledge and Link hangs in midair for a second, looks down, then falls like in a cartoon. |
| Ocarina Solo | 30 s | Every few seconds Link takes out the ocarina by himself and plays random notes very, very fast (never a song). Only with the ocarina on a C button. |
| Muscle Link | 30 s | Link's arms and chest bulk up enormously, and his sword hits knock enemies far away. |
| Puppet Strings | 30 s | Link hangs from visible strings and moves jerkily, like a marionette. |
| Cucco Head | 30 s | Link has a cucco's head, and clucks now and then. |
| Anime Run | 30 s | Link runs leaning forward with his arms straight back, a little faster than usual. |
| Sweaty Link | 30 s | Sweat drops fly off Link nonstop, more and more when enemies are near. |
| Clown Shoes | 30 s | Link's boots are huge, every step puffs dust, and now and then he trips over them. |
| Sleepy Link | 60 s | Link nods off on his feet every 15 seconds, with a snot bubble at his nose. Mash A to wake him before something hits him. |
| Bad Beans | 45 s | Link ate something bad. Every few seconds a green cloud blasts him forward and stuns whatever stands behind him. |
| Two-Headed Link | 45 s | A second head grows next to Link's. Every few seconds it takes over and walks him its own way. |
| Stuck in a Pot | 45 s | Link is stuck in a big pot with only his head and feet out. A hit breaks the pot instead of him, and a new one drops on him 5 seconds later. |
| Bubblegum | 45 s | A pink bubble grows at Link's mouth until it lifts him off the ground. Then it pops and glues him to the floor for 2 seconds. |
| Leaky Balloon | 45 s | Every hit punches a hole in Link, and he whizzes around the area like a let-go balloon until he is empty. |
| Hot Sauce | 35 s | Link ate something far too spicy. He can't stop running and breathes fire at everything in front of him until he finds water or it wears off. |
| Boneless | 45 s | Every 10 seconds Link's bones vanish and he flops down. For 3 seconds he drags himself along like a wet towel. |
| Runaway Legs | 50 s | Link's legs run off without him. The top half pulls itself along on its hands until it catches them, and then they bolt again. |
| Gotta Go | 75 s | Link really has to go. He hops from foot to foot and gets slower and slower until he finds a bush, a pot or some water. |
| Stop Hitting Yourself | 45 s | Whenever Link stands still, his own hand starts slapping him, harder each time. |
| Popcorn Belly | 45 s | Link swallowed a sack of corn. When he runs too long or gets near a fire, popcorn bursts out of him and shoves him around. |
| Top-Heavy | 45 s | Link's head is full of sand. Whenever he stops he tips over onto it, and he has to rock himself back up. |
| Moth Brain | 45 s | Link can't resist a light. Torches, fairies and open flames pull him straight in. |
| Cuckoo Clock | 60 s | Every 10 seconds a little door in Link's chest opens and a Cucco on a spring shoots out. It knocks over whatever is in front, and then Link. |
| Goldfish Brain | 50 s | Every 8 seconds Link forgets what he was doing. He stops, looks around and strolls off in some other direction. |
| Shaken Soda | 50 s | Every roll shakes Link up like a can of soda. On the third he blows his top and rides a jet of foam across the area. |
| Fleas | 50 s | Link keeps stopping to scratch himself. The fleas jump to anyone who comes close, and then they have to scratch too. |
| Knotted Arms | 45 s | Every sword swing ties Link's arms into a knot. Wiggle the stick to untie them. |

**Dress-Up** (8)

| Effect | Length | What it does |
| --- | --- | --- |
| Party Hats | 30 s | Every enemy and person wears a little party hat. |
| Googly Eyes | 30 s | Big googly eyes are stuck on every enemy. |
| Mustache Day | 30 s | Everyone, Link included, grows a big mustache. |
| Upside-Down World | 20 s | Every enemy and person is drawn upside down. |
| Huge Navi | 30 s | Navi (Tatl in Majora's Mask) is drawn ten times bigger. |
| Clingy Fairy | 20 s | Navi (Tatl in Majora's Mask) hovers right in front of the camera. |
| Beehive Hat | 50 s | Link wears a beehive instead of his hat. Rolls and hits shake the bees out, and they know who did it. |
| Hungry Hat | 50 s | Link's hat has teeth. It snaps up rupees and hearts before he gets them, and when it finds nothing it chews on him. |

**On-Screen Gags** (9)

| Effect | Length | What it does |
| --- | --- | --- |
| Achievement Unlocked | 40 s | Silly achievements pop up for every little thing Link does: "Walked Forward", "Took Damage", "Opened a Door"... |
| Sports Commentator | 40 s | Commentary pops up on hits, falls and kills: "What a swing!", "Oh, that's gotta hurt!" |
| Damage Numbers | 30 s | Huge, wildly inflated numbers fly out of every hit: "9,999!", "CRIT!" |
| Pop-Up Ads | 30 s | Fake ads pop up in boxes: "Deku Sticks, 50% off!", "Local Gorons want to roll with you!" |
| Fake Chat | 40 s | A stream chat scrolls up the side of the screen, reacting to everything Link does. |
| Top Text, Bottom Text | 15 s | Big white meme captions appear over the picture. |
| Censored | 20 s | A black "CENSORED" bar covers Link. |
| Rate This Room | 60 s | A star rating box pops up after every door or loading zone: "How was your stay?" |
| Emoji Reactions | 30 s | Big cartoon faces pop over Link's head when he gets hit, defeats an enemy or falls. |

**Text Boxes** (4)

| Effect | Length | What it does |
| --- | --- | --- |
| Translation Error | 60 s | Every text box comes out garbled, as if badly translated: the letters of each word shuffled. |
| Slow Talker | 60 s | Text boxes print one letter at a time, very slowly, and can't be skipped. |
| Wingdings | 60 s | Every text box shows symbols instead of letters. |
| Wrong Lines | 60 s | People say famous lines from elsewhere in both games instead of their own. |

**Mini-Games** (15)

| Effect | Length | What it does |
| --- | --- | --- |
| Captcha | 6 s | "Prove you're not a robot": press the buttons shown, in order, before time runs out. A wrong button or running out of time gives Link a big, painful zap. |
| Slot Machine | 5 s | Three reels spin on screen: three of a kind wins a prize (or a penalty), two of a kind a few rupees. |
| Coin Flip | 3 s | A coin flips on screen: heads heals Link two hearts, tails hurts him one. |
| Are You Sure? | 30 s | Every few seconds a box asks "Are you sure?" and Link waits for an answer: A says Yes, B says No, either closes it (and does nothing else). |
| Button Mash | 10 s | Mash A to fill a bar before the time runs out, or Link takes a hit. |
| Balance Beam | 15 s | Link keeps tipping to one side; push the stick against it or he falls over (a heart each time). |
| Quick Draw | 10 s | "DRAW!" flashes after a random wait: press B first or take a hit. Pressing too early hurts too. |
| Bomb Defuse | 15 s | A bomb ticks on screen with an 8-button code on it; enter the code before it goes off. A wrong button starts the code over. |
| Staring Contest | 8 s | A face appears and stares: press nothing for 5 seconds or go back to where Link came into the area. |
| Trivia Time | 15 s | The game stops for a question about Ocarina of Time or Majora's Mask, with an answer on each of C-left, C-down and C-right. Right: 50 rupees. Wrong, or out of time (the effect's length): the game resets to the file select screen (unsaved progress is lost, unless Save Before a Reset is on). |
| Golf Link | 60 s | Link is the golf ball. Aim with the stick, hold A for power, and he flies, bounces and rolls to a stop. A flag marks a hole that pays rupees. |
| Dance Battle | 30 s | An enemy challenges Link and shows four moves on the stick. Copy them right and it is knocked out; get one wrong and Link is. |
| Pop Quiz | 25 s | The hearts, rupees and ammo are hidden, then a quiz asks how many Link has. A wrong answer takes all but one of whatever it asked about. |
| Bomb Juggler | 30 s | Link juggles three lit bombs. Tap A each time one comes down, or it goes off in his hands. |
| Sumo Ring | 45 s | A ring appears around Link and an enemy. Swords only shove, and whoever leaves the ring gets a boulder on the head. |

**Zelda's Items and Magic** (52)

| Effect | Length | What it does |
| --- | --- | --- |
| Fire Trail | 30 s | Link leaves a trail of small flames that burn enemies but not him. |
| Frost Touch | 30 s | Every sword hit freezes the enemy in a block of ice for a few seconds. |
| Din's Fire Hiccups | 30 s | Din's Fire bursts out of Link every few seconds, with no magic used (in Majora's Mask, a dome of fire of the same kind). |
| Lens Lock | 30 s | The Lens of Truth turns on by itself, uses no magic, and can't be turned off. |
| Hookshot Yank | 30 s | Every few seconds Link is yanked toward the nearest wall, as if hookshotted. |
| Megaton Steps | 30 s | Every few steps Link pounds the ground like the Megaton Hammer, stunning enemies nearby. |
| Spin to Win | 30 s | Every B press with a sword is a full spin attack, with no charging and no magic (the game's quick spin: Link's stick spins for him for a moment first). |
| Jump Attack Only | 30 s | Every B press with a sword is a jump attack (pressed for him as Z and A). |
| Leaky Bomb Bag | 30 s | A lit bomb drops out of Link's pocket every few seconds. It costs no bombs. |
| Arrow Rain | 20 s | Arrows fall from the sky all around Link and hit the enemies below. |
| Owl Advice | once | A wise owl's text box gives useless advice, then asks "Want to hear what I said again?" Yes repeats it. |
| Statue Link | 8 s | Link turns to stone: he can't move, but nothing hurts him. |
| Spread Shot | 45 s | Arrows and seeds fire three at a time in a fan. |
| Negative Rupees | 30 s | Every rupee Link picks up takes that many rupees away instead. |
| Sword Toss | 30 s | Pressing B throws Link's own sword, which spins out of his hand and comes back like a boomerang, hitting enemies on the way. |
| Blood Magic | 45 s | Spells, magic arrows and spin attacks cost hearts instead of magic (never Link's last quarter heart). |
| Rusty Sword | 30 s | Link's sword does half damage and throws sparks on every hit. |
| Bombchu Swap | 45 s | Bombs turn into Bombchus once Link lets go of them, and Bombchus into bombs. |
| Longest Hookshot | 45 s | The hookshot flies on until it hits something. |
| Stuck Mask | 60 s | Whatever mask or form Link has on stays on until the effect ends. |
| Mega Arrows | 45 s | Arrows and seeds turn into huge bolts that fly through every enemy in a line. |
| Sticky Bombs | 45 s | Bombs stick to whatever they touch: enemies, walls, or Link. |
| Homing Bombchus | 45 s | Bombchus fly straight at the nearest enemy, over walls and ceilings. |
| Boomerang Throws | 45 s | Everything Link throws (bombs, pots, rocks) comes back to him like a boomerang, live bombs included. |
| Heavy Sword | 45 s | Sword swings are half as fast but do triple damage and knock enemies across the room. |
| Mystery Arrows | 45 s | Every arrow or seed is a surprise: fire, ice, light, a bomb, or a cucco. |
| Item Cooldown | 45 s | Each C-button item can only be used once every 10 seconds, with a cooldown over its icon. |
| Loot Boxes | 60 s | Every rupee Link picks up is a loot box: a reel spins and lands on Common (1 rupee), Rare (20) or Legendary (200). |
| Pay to Win | 45 s | Every sword swing costs a rupee. With no rupees, the sword does nothing. |
| DLC Items | 60 s | Some C-button items are "DLC": pressing one asks "Buy for 50 rupees?" before it works, every time. |
| Triple Bombs | 45 s | Bombs and Bombchus come out three at a time. |
| Fish Slap | 45 s | Link's sword is a big floppy fish. It does half damage but slaps enemies clear across the room. |
| Flail | 40 s | Link's sword hangs on a chain and whirls around him nonstop, hitting everything near him, pots and people too. |
| Stuck Sword | 45 s | The sword gets stuck in whatever it hits. Mash B to pull it out before the enemy hits back. |
| Healing Blade | 45 s | Sword hits heal enemies. Only bombs, arrows, thrown pots and other items hurt them. |
| Ride the Arrow | 60 s | Link hangs on to every arrow or seed he fires and flies along with it until it lands. |
| Shield Throw | 45 s | R throws Link's shield. It bounces from enemy to enemy and comes back, but he can't block while it's gone. |
| Laser Eyes | 45 s | Link's eyes glow red and shoot laser beams wherever he looks while Z is held. They burn enemies, pots and people alike. |
| Rubber Arm | 45 s | Link's sword arm stretches across the room with every swing. If it catches a wall, it pulls him there face first. |
| Squeaky Hammer | 45 s | Link's sword is a giant toy hammer. It does no damage but drives enemies into the ground up to their necks. |
| Overgrown Sword | 45 s | Every swing makes the sword longer, until Link can only drag it behind him. |
| Rubber Sword | 45 s | The sword bends around whatever it hits, then springs back and slaps Link in the face. |
| Prop Sword | 50 s | Every swing turns the sword into something else: a broom, a ladder, a torch, a leg of meat. Each one hits in its own way. |
| Frying Pan | 50 s | Link fights with a frying pan. It goes CLANG, stuns enemies and knocks arrows and rocks right back. |
| Plunger | 45 s | The sword is a plunger. It sticks to enemies and walls, and pulling it off drags them along or throws Link on his back. |
| Leaf Blower | 40 s | B blows a storm of leaves instead of swinging. Everything in front flies away, and so does Link, backward. |
| Backfire | 45 s | Arrows, seeds and bombs all go off behind Link instead of in front of him. |
| Haunted Backpack | 45 s | Link's items float out of his bag and use themselves: arrows fly, bombs drop, the hookshot fires. |
| Vacuum Cleaner | 45 s | Holding B sucks in pots, rupees and small enemies. When the bag is full it bursts and everything comes back out. |
| Egg Bombs | 60 s | Link's bombs are eggs. They hatch into chicks that run after him, ticking. |
| Power Chord | 45 s | Link's sword is an electric guitar. Every chord throws back everyone in front of him and slides him the other way. |
| Reactive Shield | 50 s | Link's shield blows up with every blow it stops and throws both sides back. |

**Places and Weather** (23)

| Effect | Length | What it does |
| --- | --- | --- |
| Personal Storm Cloud | 30 s | A little rain cloud follows Link and rains only on him, with the odd lightning zap (a quarter heart). |
| Heat Wave | 40 s | A 15-second hot-room countdown starts wherever Link is; at zero he catches fire, and it starts over. A Goron Tunic or the Goron form keeps him safe, and water cools him off. |
| Quicksand | 30 s | Standing still makes Link slowly sink into the floor and slows him down; walking pulls him back out. |
| Northern Lights | 45 s | Aurora curtains wave across a darkened sky, and their light plays on the ground. |
| Eclipse | 30 s | The sky darkens around a black sun with a burning crown, a band of dusk along the horizon, then the light slowly comes back. |
| Haunted Room | 30 s | The lights flicker, a cold fog rolls in, laughing ghosts drift around Link and every pot in the room trembles. |
| Hailstorm | 30 s | Hail pours down; standing in the open costs a quarter heart now and then, unless Link holds up his shield. Only outdoors. |
| Meteor Shower | 30 s | Shooting stars streak across the sky; every so often one lands nearby with a harmless boom and leaves rupees. Only outdoors. |
| Doomsday | 30 s | Storm, earthquake, darkness and falling bombs, all at once. |
| Rough Seas | 35 s | The whole area rocks like a ship in a storm. Link, enemies and pots all slide to the low side, then back to the other. |
| Patchwork Floor | 45 s | The ground is a patchwork of ice, mud, spring and speed tiles, and the pattern changes every 10 seconds. |
| Tidal Wave | 50 s | A wall of water sweeps across the area every 15 seconds and carries off everything in its way, Link included. |
| Crushing Walls | 45 s | Two spiked walls slide in from both sides of Link. Find the gap and slip out before they meet. |
| Rising Flood | 50 s | Water slowly rises around Link until he has to swim, stays a while, then drains away. |
| Giant Foot | 45 s | A giant foot stomps down from the sky every few seconds. A growing shadow shows where. |
| Firefly Night | 45 s | It goes pitch dark except for the glowing fireflies around Link. They scatter when he runs, so walk to keep the light. |
| Cobwebs | 45 s | Thick spider webs stretch across the area. Link gets stuck in them until he cuts or burns his way out. |
| Overgrown | 45 s | Giant weeds and thorny vines shoot up all around, and Link has to cut a path through them. |
| Eyes Everywhere | 45 s | Eyes open all over the floor and walls, and every one of them follows Link. |
| Fault Line | 45 s | A glowing crack splits the ground and races after Link. If it catches him, lava blasts him into the air. |
| Dust Devils | 45 s | Small twisters wander around, pick up enemies, pots and Link, and throw them. |
| Lightning Rod | 35 s | Lightning keeps hitting the spot where Link stood a second ago, so he has to keep running. |
| Icicles | 45 s | Icicles grow overhead and drop when Link walks under them. They stay stuck in the ground as walls. |

**Borrowed from Other Games** (58)

| Effect | Length | What it does |
| --- | --- | --- |
| Sneaky Bomb | once | A lit bomb quietly appears right behind Link (Minecraft's creepers). |
| Falling Crate | once | A crate drops onto Link's head and squashes him flat for a second (cartoon anvils). It doesn't hurt. |
| Shadow Hand | 30 s | A dark shadow grows under Link; if he stands still for 4 seconds, he is grabbed back to where he came into the area (Zelda's Wallmasters). |
| YOU DIED | 30 s | A huge red "YOU DIED" fills the screen after every hit, though Link is fine (Dark Souls). |
| Stamina Bar | 45 s | Running, rolling and swinging drain a stamina bar; when it runs out, Link stops to catch his breath (Dark Souls, Breath of the Wild). |
| Dodge Master | 30 s | Link takes no damage while rolling, and double damage the rest of the time (Dark Souls' dodge rolls). |
| Glass Ankles | 45 s | Even small drops hurt Link, like long falls do (Super Mario 64's fall damage). |
| Jump Button | 30 s | A makes Link hop in place like a platformer hero, whenever A has nothing else to do (Super Mario 64). |
| Goomba Stomp | 45 s | Landing on an enemy defeats it and bounces Link back up (Super Mario Bros.). Enemies that arrows can't hurt shrug it off. |
| Star Power | 15 s | Link flashes rainbow colors, runs fast, can't be hurt and defeats any enemy he touches (Super Mario's Starman). |
| Lightning Bolt | 10 s | A flash of lightning shrinks every enemy for a while and stuns them for the first few seconds (Mario Kart). |
| Storm Circle | 45 s | A glowing ring closes in around the spot Link stood on; outside it, he loses a quarter heart every second (battle royale games). |
| Hunger | 60 s | A hunger bar empties over time; any health Link gets refills it, and an empty bar costs a quarter heart every few seconds (Minecraft). |
| Comet Conch | once | A glowing sea shell spins in, chases Link down and explodes on him. |
| Banana Peels | 45 s | Banana peels litter the ground around Link; stepping on one sends him spinning and sliding. |
| Big Brass | 30 s | Every few seconds a giant brass cannon round flies across the area; it knocks Link flat if it hits him. |
| Katamari | 30 s | Pots, rocks, bushes, bombs and small enemies that Link touches stick to him and roll around him until it ends. |
| FINISH HIM! | 60 s | When an enemy is nearly beaten, "FINISH HIM!" flashes and time slows; Link's next hit on it tears it in two halves, with blood. |
| Smash Percent | 45 s | Hits cost no hearts; they raise a damage percent instead, and the higher it is, the further hits launch Link. |
| Spin Dash | 45 s | Holding R and tapping A revs Link up; letting go of R blasts him forward in a spinning ball that hurts enemies. |
| Cardboard Box | 45 s | Standing still hides Link under a cardboard box, and nearby enemies stand there puzzled until he moves. |
| Wild Encounter | 60 s | Walking on grass now and then flashes the screen and drops a wild enemy next to Link (a copy of one around, else a bomb). |
| Invasion | 60 s | "Dark Link has invaded!": a dark copy of Link (of his form in Majora's Mask) hunts him until one of them wins or time runs out. Three sword hits beat him. |
| Honk | 300 s | A cucco steals one of Link's C-button items and runs off; catch it to get the item back, or it comes back when the effect ends. |
| Hiss Bulb | 40 s | A walking plant with a purple bulb creeps up on Link, then hisses, swells and explodes when it gets close. A sword hit gets rid of it. |
| Tetris Blocks | 40 s | Tetris pieces fall from the top of the screen and stack at the bottom, hiding more and more of the picture. A full row clears. |
| Weapon Durability | 60 s | "Your sword is badly damaged" after 15 sword hits; at 20 it breaks, and Link can't swing it until the effect ends. |
| Doom Face | 45 s | A status bar with Link's face sits at the bottom of the screen: the face gets bloodier as he loses hearts and grins when he defeats an enemy. |
| Grunt Birthday Party | 60 s | Every defeated enemy bursts into confetti with a "YAY!". |
| Hotline Mode | 30 s | Neon pink and teal colors, the camera rocks side to side, and everything dies in one hit: enemies, and Link too. |
| Kirby Inhale | 40 s | Holding B sucks in small enemies and pots in front of Link; pressing B again spits them out as a star that hits what it touches. |
| Battle Screen | 60 s | Touching an enemy flashes into a turn-based battle: Fight hits it, Run ends the battle, and the enemy hits back on its turn. |
| Ring Loss | 45 s | A hit costs no hearts; instead Link's rupees burst out around him to grab again. A hit with no rupees takes all his hearts. |
| Rift Orb | 45 s | A crystal in two brass rings floats around Link. Breaking it with three sword hits strikes every enemy in sight. |
| Nook Loan | 120 s | Link owes 500 rupees on his house loan: every rupee he picks up goes to paying it off, with the debt on screen. |
| Getting Over It | 30 s | The stick only turns Link. He can only move by swinging his sword, each swing dragging him a step the way he faces. |
| QWOP Legs | 30 s | The stick only turns Link: L steps with his left leg, R with his right. Alternate them to walk; the same leg twice, or mashing, and he falls over. |
| Angry Sun | 45 s | The sun grows a face, follows Link and swoops down at him, like in Super Mario Bros. 3. |
| Sky Invaders | 50 s | Rows of blocky aliens march down out of the sky and drop shots, like in Space Invaders. Swords, arrows and seeds clear them. |
| Chained Together | 45 s | Link is chained to the nearest enemy or person. Neither can go far without dragging the other. |
| Board Game | 50 s | A die rolls over Link's head and he can only take that many steps before it rolls again. Some steps win rupees, some lose them, like in Mario Party. |
| Fly Swatter | 45 s | A giant hand with a fly swatter hovers over the area and tries to swat Link, like in Mario Paint. |
| Tyrant | 90 s | A huge man in a hat walks after Link, through doors and into other rooms. Hits only slow him down. (Resident Evil 2) |
| Night Shift | 50 s | The lights go out and something stands in the dark. Hold L to shut it out, but the power runs down while you do. (Five Nights at Freddy's) |
| Power Pellet | 50 s | Four ghosts chase Link through the walls. A glowing pellet somewhere in the area lets him eat them for 8 seconds. (Pac-Man) |
| Cross Blast | 60 s | Every bomb blows up in four long lines of fire that reach across the area. (Bomberman) |
| Angry Cuccos | 45 s | A giant slingshot at the edge of the area fires cuccos at Link, one after another. (Angry Birds) |
| Bonfire | 60 s | A bonfire lights up nearby. Resting at it fills Link's hearts and brings back every enemy he has beaten in the area. (Dark Souls) |
| Thwomps | 45 s | Big stone blocks with angry faces hover over the area and slam down when Link walks under them. (Super Mario Bros. 3) |
| Sanity Meter | 75 s | Being without a fire, like a Deku Stick or a torch, drains Link's sanity. The lower it gets, the more things show up that aren't there. (Eternal Darkness) |
| Get Over Here | 45 s | B throws a spear on a chain. It drags small enemies in for an uppercut and drags Link to the big ones. (Mortal Kombat) |
| Disappearing Tiles | 45 s | The ground is made of tiles. Each one Link steps on shakes, then drops away a second later. (Fall Guys) |
| Piranha Pots | 50 s | Toothy plants grow out of every pot. They snap at Link and spit fire. (Super Mario) |
| Cloud Rider | 50 s | A little fellow in a smiling cloud follows Link and drops spiny things on him. An arrow brings him down. (Super Mario) |
| Don't Disturb Her | 60 s | A crying figure sits somewhere in the area. Light, noise or coming too close sends her running at Link. (Left 4 Dead) |
| Gravity Gun | 50 s | B picks up pots, signs, bombs, NPCs and enemies from a distance. Press it again to shoot them off. (Half-Life 2) |
| Pong | 45 s | Two giant paddles stand at either end of the area, and Link is the ball. (Pong) |
| Fruit Slicer | 45 s | Giant fruit gets thrown at Link from all sides. Slice it before it splats on him, but don't slice the bombs. (Fruit Ninja) |

**Pots, Grass and Bushes** (6)

| Effect | Length | What it does |
| --- | --- | --- |
| Exploding Pots | 45 s | Pots and crates blow up when they break or Link picks them up. |
| Grass Bombs | 45 s | Cutting a bush or a tuft of grass sets off a bomb (Majora's Mask's big fields of grass too). |
| Living Bushes | 30 s | Bushes and tufts of grass slowly shuffle toward Link. |
| Endless Pots | 45 s | Link always has a pot over his head and can't use his sword. Throw it and the next one drops into his hands. |
| Bomb Garden | 45 s | Bomb flowers sprout in Link's footsteps, ripen in a few seconds and go off. He can pick and throw them first. |
| Poltergeist | 45 s | Pots, crates and rocks fly at Link by themselves, one after another. |

**Challenges** (5)

| Effect | Length | What it does |
| --- | --- | --- |
| Red Light, Green Light | 30 s | When the light turns red, any movement costs a heart. |
| Searchlight | 30 s | A spotlight sweeps the area; each time it catches Link, he loses a heart. |
| Cage Match | 60 s | Ropes rise in a square around Link and one enemy. Nobody leaves until one of them is beaten. |
| Toll Booth | 120 s | Every door and loading zone costs 40 rupees. If Link can't pay, he pays with 3 hearts. |
| Running Out of Air | 50 s | Link holds his breath while an air meter runs down. Air bubbles appear around the area, and each one he reaches refills it. |

**Memes** (38)

| Effect | Length | What it does |
| --- | --- | --- |
| To Be Continued | 60 s | Every 15 to 25 seconds the game freezes for 5 seconds in sepia while a "To Be Continued" arrow slides in. |
| Much Wow | 30 s | Phrases like "such hero", "very sword" and "wow" float up all over the screen in bright colors. |
| Emergency Meeting | once | Everything freezes, everyone around gathers in a circle around Link and votes: one enemy, or now and then Link himself, is ejected into the sky. |
| Wide Link | 30 s | Link is drawn very wide and sways from side to side as he walks. |
| Stonks | 30 s | Link's rupees go up and down every second like a stock, with a chart in the corner; it ends on a random gain or loss. |
| Wait, That's Illegal | 30 s | Every roll or jump shows "WAIT, THAT'S ILLEGAL" and puts Link back where it started. |
| Over 9000 | 45 s | Standing still charges an aura and a power level; past 9000, Link's next sword hit sends the enemy flying across the room with a flash, a quake and a blast. |
| Directed By | once | The game freezes and zooms slowly on Link's face, cuts to black with "Directed by Navi", then rolls a cheesy 80s sitcom opening with a cast from both games. |
| Deep Fried | 30 s | Colors are cranked up, lens flares pop up everywhere, the picture gets crusty and Link's eyes glow red. |
| Touch Grass | 30 s | Standing on grass heals Link; anywhere else "touch grass" shows and he slowly loses hearts (never his last quarter). |
| Unskippable Cutscene | once | A fake 10-second cutscene: black bars, the camera circles Link, no button does anything, and something small but weird happens, different each time. |
| Press F | 45 s | Whenever an enemy dies, everything freezes and "Press F to pay respects" shows with a button: nothing moves until Link presses it. |
| Sus | 45 s | One nearby enemy or person is marked "SUS" and follows Link around. Whenever he looks away, it sneaks up and stabs him. |
| Ight Imma Head Out | 30 s | Every enemy and person around gives up, turns around and walks off out of sight. Enemies wander back when it ends. |
| UNO Reverse | 60 s | The next hit Link takes doesn't hurt him: it goes back at the enemy nearest him, with a giant UNO Reverse card on screen. Then it ends. |
| Only in Ohio | 45 s | Weird things keep happening around Link: a pot floats away, someone walks backward, an enemy flips upside down, and a caption reads "Only in Ohio". |
| POV | once | A caption says "POV: you're about to..." and names something bad (a bomb, a slip, a lightning strike, losing your rupees); two seconds later it happens. |
| Clickbait | 30 s | Red arrows and circles point at random things around, with "YOU WON'T BELIEVE THIS" and a shocked face in the corner. |
| Yeet | 45 s | Thrown pots, rocks, bushes and bombs fly five times farther with a "YEET!" and explode where they land. |
| Gigachad | 30 s | The picture turns high-contrast black and white, Link gets huge shoulders and a big square jaw, walks in slow motion, and his hits do double damage. |
| Flash Mob | 10 s | Everyone around, enemies included, stops and does the same dance together. |
| Coffin Dance | 8 s | Link is put in a coffin, and six dancing Links in suits carry him around the area. |
| Skibidi Pots | 45 s | Link heads on long necks pop out of every pot and sway after him, snapping when he gets close. |
| Bonk Jail | 60 s | Every hit Link takes says "BONK! Go to jail" and drops a cage over him for 5 seconds. Enemies can still reach in. |
| Dove Jump | 45 s | Every jump turns into slow motion with white doves flying up around Link, like an action movie. |
| BEN | 60 s | The grinning Elegy of Emptiness statue is always right behind Link. It only moves when the camera isn't looking, and it gets closer. |
| This Is Fine | 10 s | The area burns and Link sits down at a little table with a cup of tea. He won't get up for 8 seconds, whatever happens. |
| Purple Shake | once | Link drinks a strange purple shake. Cut: he wakes up face down somewhere else in the area with one heart left. |
| Freak Accidents | 45 s | Everything around is out to get Link in the silliest way: a loose sign, a rolling pot, a bolt of lightning, one after another. |
| Toast Cat | 40 s | A cat in a slice of toast flies around and around on a rainbow. Whatever touches the rainbow is carried off. |
| Ghost Pepper Challenge | 40 s | Link has to eat hotter and hotter peppers. Each one is a button to press in time, and each miss sets him on fire. |
| Do Not Press | 60 s | A big red button sits in the area with a sign: "Do not press". Enemies and people run to press it, and something terrible happens when one does. |
| Shark in the Grass | 50 s | A fin cuts through the ground and circles Link while two low notes get faster. Then the shark jumps. |
| It's Raining Links | 45 s | Links fall out of the sky, land flat on their faces, get up and run around in a panic. |
| This Is Hyrule! | 50 s | Swords are off and kicks are on. A bottomless well opens behind whoever gets kicked, Link too. |
| Hyrule Man | 60 s | Headlines keep popping up, like "Hyrule Man Picks Fight With Cucco", and Link goes and does it. |
| Speak to the Manager | 75 s | A furious customer follows Link and complains about everything he does. After the third complaint the manager comes, an Iron Knuckle in a tie. |
| Slap Contest | 45 s | An enemy sits down across a table from Link and they take turns slapping. Time it well or fly out of the picture. |

**Dares and Punishments** (42)

| Effect | Length | What it does |
| --- | --- | --- |
| Hot Potato | 30 s | A lit bomb hangs over Link's head; hitting an enemy passes it on, and it blows on whoever has it when the fuse runs out. |
| Electric Walls | 30 s | Touching any wall shocks Link for a quarter heart. |
| Don't Stop Moving | 30 s | If Link stands still for more than a second, he loses a quarter heart, and again every second after. |
| Bloodlust | 45 s | Link loses a quarter heart every 5 seconds until he defeats an enemy, which resets the clock. |
| Glass Cannon | 30 s | Link does triple damage and takes five times the damage (never down to 0 at once). |
| Sniper Dot | 45 s | A red laser dot follows Link; if it stays on him for 3 seconds, he gets shot for a heart. |
| Get Out | 30 s | Link has until the effect ends to leave the room or area, or the game resets to the file select screen (unsaved progress is lost, unless Save Before a Reset is on). Never picked in a boss room. |
| No Healing | 45 s | Hearts, potions and the like heal nothing while it lasts (a fairy still saves Link from dying). |
| Hold It | 30 s | A button is shown (L, R or Z); Link loses a quarter heart for every second it isn't held down. A new button every 10 seconds. |
| Cursed Trail | 30 s | The ground Link walks on turns purple for a few seconds, and stepping on purple ground hurts. |
| Mine Field | 45 s | Hidden mines are buried around Link; a "!" flashes when he steps near one, just before it blows. |
| Forbidden Button | 45 s | One random button costs Link a heart and a half every time it's pressed, and nothing says which one. |
| Medusa | 45 s | Facing an enemy for more than a second turns Link to stone for 2 seconds. |
| Stalker | 45 s | An empty hooded cloak follows Link everywhere, slowly, through walls; it can't be hurt, and touching it costs two hearts. |
| Jumpscare | 60 s | At random moments a ReDead's face fills the whole screen for half a second, with its scream. |
| Mirror Damage | 30 s | Link takes the same damage he deals (never his last quarter heart). |
| Exploding Doors | 60 s | Opening a door makes it blow up in Link's face. |
| Laser Grid | 40 s | Red laser beams sweep across the area; touching one hurts and knocks Link back. |
| Back to Square One | 45 s | Any hit sends Link back to where he came into the area. |
| Vampire | 60 s | Daylight burns: outdoors in the day Link loses a quarter heart every few seconds (never his last); indoors or at night he slowly heals. |
| No Pause | 30 s | START does nothing: no pause menu while it lasts. |
| Cursed Blade | 45 s | Every sword swing costs a quarter heart (never his last), but every hit that lands heals half a heart. |
| Overheat | 45 s | A heat meter fills with every swing. When it maxes out, the sword locks for 5 seconds. |
| Ankle Weights | 30 s | Link can't roll or jump: trying makes him trip and fall flat. |
| Karma | 45 s | Every pot, bush and enemy Link breaks or beats is counted. When the effect ends, that many pots fall on his head. |
| Spotlight Hog | 45 s | A spotlight wanders around the area. Link loses a heart for every second he spends outside it. |
| Glass Link | 60 s | Link is made of glass. Every hit or hard landing adds a crack you can see, and the third one shatters him for 3 hearts. |
| Two Buttons | 12 s | Two red buttons, two awful things written on them, and 5 seconds to press one. Wait too long and both happen. |
| Order in the Court | 40 s | Everything stops and Link is on trial for every pot he broke. Plead guilty and pay, or fight it and risk jail. |
| Wheel of Misfortune | 15 s | A big wheel spins, and every slice on it is bad: lose half the rupees, two hearts, the sword for 30 seconds, or catch fire. |
| Library Rules | 45 s | A sign says "SILENCE". Every roll, jump, swing or broken pot gets a "SHHH!" and costs 3 hearts. |
| Soul Chain | 45 s | One enemy and Link share their hearts, and a glowing thread shows which one. Hurt it and Link hurts too. |
| Cursed Idol | 75 s | A golden idol sticks to Link's hands and takes a heart every 4 seconds until he carries it to its pedestal across the area. |
| Pay per Step | 45 s | Every step costs a rupee. Once Link is broke, he limps. |
| Butterfly Effect | 50 s | Butterflies flutter all around. Touch or hit one and a disaster strikes, a different one each time. |
| Hold Your Fire | 45 s | A lit firework is stuck to the end of the sword. Swinging fans it, and after 2 swings it goes off with Link in the air. |
| Hot Shower | 50 s | A shower follows Link and switches between freezing and boiling. Step out when the steam or the ice comes: ice freezes him, steam sets him on fire and burns a Deku Shield. |
| Jump Rope | 45 s | Two ghosts swing a long rope through the area. Jump in time or get whipped off your feet. |
| Manual Breathing | 50 s | Link has forgotten how to breathe on his own. Hold and release L in a fixed breathing pace or he turns blue and faints. |
| Detention | 10 s | A school desk drops over Link and he has to sit still for 10 seconds, enemies or not. Getting up early adds 5 more and a ruler to the knuckles. |
| Tower of Plates | 45 s | Link carries a tall stack of plates. It sways with every step, and each plate that breaks costs a heart. |
| Color Call | 45 s | A color gets called and Link has 3 seconds to stand on it. After that the floor is electric everywhere else. |

**Fake Cutscenes** (12)

| Effect | Length | What it does |
| --- | --- | --- |
| Flashback | once | The picture goes wavy and sepia with "Earlier that day...", and Link is sent back to where he came into the area. |
| Plot Twist | once | Lightning flashes, the screen shakes, and a dramatic text box reveals a twist ("The Deku Tree was the villain all along!"). Nothing else happens. |
| Live Studio Audience | 45 s | "LAUGHTER" lights up whenever Link gets hit, falls hard or swings at nothing, and "APPLAUSE" when he defeats an enemy. |
| Previously On | once | "Previously on The Legend of Zelda...": the camera cuts between dramatic angles of the area, with captions summing up what Link did lately. Then play goes on. |
| Dramatic Death | 60 s | Each enemy's death becomes a slow-motion scene, with black bars and its last words in a speech bubble. |
| Dream Sequence | 20 s | Everything turns soft, pink and wobbly. When it ends, "...it was all a dream": Link wakes up where he was when it started (if he's still in that room), with the hearts he had then. |
| Villain Monologue | 45 s | Every enemy that spots Link stops and gives a long, slow villain speech in a text box; everything, Link too, waits until it's over. |
| Cliffhanger | once | The screen cuts to black with "Will Link survive? Find out next time!" for 5 seconds. When it comes back, the enemies around have moved right next to him. |
| Behind the Scenes | 45 s | A clapperboard shows "TAKE 1". Every time Link gets hit, a director yells "CUT!", the take number goes up, and Link is put back a few steps. |
| Opening Credits | 45 s | Movie credits play over the action, one card every few seconds: "Starring LINK", "and Pot as Itself"... |
| Cool Guys Walk Away | 60 s | After each enemy Link defeats, he puts on sunglasses and walks away in slow motion as a big explosion goes off behind him. |
| Trolley Problem | once | A short cutaway: a runaway rolling Goron is about to hit five cuccos. Press A and it turns toward Link instead, which takes all his magic and leaves him a quarter heart. If the cuccos get hit, a cucco attack goes on until he leaves the area or dies. |

**Lucky Breaks** (13)

| Effect | Length | What it does |
| --- | --- | --- |
| Thick Skin | 30 s | Link takes half damage. |
| Golden Hour | 45 s | Every rupee Link picks up is worth double. |
| Ammo Crate | once | Bombs, Bombchus, arrows, seeds and Deku Nuts Link has refill to full. |
| Magic Refill | once | Magic refills to full (once Link has magic). |
| Sharp Sword | 30 s | Link's sword does double damage. |
| Free Shopping | 60 s | Everything on shop shelves is free while it lasts. |
| Bodyguard Fairy | 30 s | A fairy circles Link and zaps any enemy that comes close. |
| Rupee Armor | 45 s | Hits cost rupees instead of hearts (10 rupees a quarter heart) while Link has rupees, like Twilight Princess's Magic Armor. |
| Bomb Proof | 45 s | Explosions never hurt Link. |
| Big Hearts | 60 s | Every heart Link picks up heals five hearts. |
| Three-Hit Shield | 60 s | A glowing barrier blocks the next three hits. |
| Slow Enemies | 30 s | Enemies move at half speed. |
| Unshakable | 45 s | Hits and shoves don't move Link: no knockback, no being pushed around. |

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

From the third list (Elijah's Yes picks), left for later:

| Effect | Why it waits |
| --- | --- |
| Stick Fighter | Link drawn as a stick figure needs a model of its own for each age and form (the game has none to borrow) |
| Shield Surfing | Riding the shield like a board, as in SM64, needs a board model and a surfing movement of its own in both games' player code |

From the fourth list (Elijah's Yes picks), left for later:

| Effect | Why it waits |
| --- | --- |
| Air Swimming | Swimming is the player's own water code (it starts from the water's surface under Link); swimming through the air needs a hook in both games' player code |

From the fifth list, all 82 of Elijah's Yes picks were built (some drawn more simply than pitched: see Fifth-list
choices below). From the sixth list, all 79 were built too (see Sixth-list choices below), from the seventh all
105 (see Seventh-list choices below), from the eighth all 111 (see Eighth-list choices below), and from the ninth all 95
(see Ninth-list choices below).

## How it is built

- **Payload** (about 900 bytes in each game): `src/common/chaos.c`. It loads the module, calls it, and holds the one
  hook an effect needs inside Link's drawing:
  - `Chaos_Update` every frame of play, pause included (from `Multi_Update`, after `Pranks_Update`).
    That is before the game's own update, and there the game looks for hits first and every actor takes its own right after: an
    effect would never see one. So `Chaos_Hits` (`chaos.c`, since 2026-12-29) does the game's check early, just before the effects, while a
    pack is loaded: in an effect's update `colChkInfo.damage`, `AC_HIT` and `AC_BOUNCED` are those of this frame, for Link and for every
    enemy, and changing them changes the hit. Before that some 20 effects waited for a hit that they never saw (UNO Reverse, Ring Loss, Enemy
    Shields, Sharp Sword, Rusty Sword, Glass Cannon, Healing Blade, Tax Collectors...).
  - `Chaos_PreDraw` between a frame's update and its drawing, and `Chaos_PostDraw` right after the drawing: OoT
    `PATCH_CALL(0x8009caf0, Chaos_PlayDraw)` (the call from `Play_Main` to `Play_Draw` 0x8009c0a8); MM two lines in
    `Play_DrawMainWrapper` (`src/mm/play/play.c`, upstream file). In MM the HUD is not drawn while the Pictograph Box
    takes a picture.
  - `Chaos_Limb`, called at the end of each game's `Player.c` limb hook (`src/oot/actors/Player.c`
    `Player_OverrideLimbDrawGameplayDefaultWrapper`, `src/mm/actors/Player.c` `Player_OverrideLimbWrapper`, after the
    game's own changes) for every limb while `gChaosInfo.limbHook` is set, which the module sets only around Link's
    drawing while an effect changes his limbs. It calls the module's `ChaosApi.limb` (`ChaosBase_Limb`: each loaded
    pack's limb hook).
  - `Chaos_LoadModule`: loads the module, and the packs for it (see The files, below).
  - In MM, `sTunicColors` in `src/mm/actors/Player.c` is no longer `static`: Rainbow Tunic changes it while Link is
    drawn (OoT's table is the vanilla one at 0x800f7ad8).
- **The Chaos module** (`src/common/ovl/actors/Custom_Chaos/`): the timer and the picking, the few effects that
  must watch the game all the time, and what every pack shares, the drawing included: about 95 KB in Majora's Mask and 113 in Ocarina of Time. Built like
  an actor overlay but not an actor: `.meta` type 0x11 (`OVL_TYPE_CHAOS`), its `__meta` points at `kChaosApi` (update,
  draw, postDraw, limb, and in OoT leave). The payload loads it into the fork's heap the first time Chaos Mode runs (never when it is off).
  The fork's heap is 1 MB in OoT and 256 KB in MM; MM's enemy randomizer also grows its arena there (up to 192 KB,
  keeping 32 KB free), so in MM Chaos Mode leaves it less room: the module, and the packs of the effects running.
  Until 2026-12-21 the first two lists' 210 effects were in the module too (92 KB in MM, always there); they are now
  packs, the Basic ones (below), loaded only while one of their effects runs.
  - `chaos.c`: the timer, picking, starting and ending effects (`kChaosEffects`: each one's kind), the effects about
    chaos itself, the bar and list on screen, and the packs. The effects' names are not in memory: the
    generator writes them (from `CHAOS_EFFECTS` in `custom.ts`, the only place they are) to a file in the ROM,
    `CHAOS_NAMES_VROM`: a table of where each is (`ChaosNameAt`, with its sound), then each effect's icon, name and hint.
    `Chaos_Name` reads one only when it is shown (the list, the picker), as
    the game reads a text box, keeping the last 24 read (Majora's Mask puts "Tatl" for "Navi"). The icon goes by the
    effect's group on the Chaos page (`CHAOS_GLYPHS` in `custom-chaos.ts`: a new group needs one).
  - `claims.c`: which effects can't run together (above), and `Chaos_Clashes`, which finds them.
  - `memory.c`: memory for a moment, in Majora's Mask from the game's own arena, and what reads the packed files
    (`Custom_Chaos_Reader`, below), which is only in memory while it does.
  - `base.c`: what the module does itself, because it watches the game all the time or every pack needs it: Rewind
    (where Link was, every quarter second), Enemy Heal (each enemy's most health), Invisible Link, Link's draw hook
    (through which the packs change how he is drawn: `wantsLink`, `linkMatrix`, `limb`, `drawWorld`), the push of
    `ChaosBase_Fling`, safe falls, the white flash, the color filters (`Pack_Mono`) and the blurs (I Need Glasses,
    Motion Blur).
  - `packlib.c`, `art.c` and `k3.c`: the pack library (`chaos_lib.h`), what every pack uses (see below), the art kit
    (text, shapes, glows, pictures on the screen) and the 3D kit: how to draw with them is in `chaos-art.md`.
  - `room.c`: the memory all this is drawn in. In Ocarina of Time it is Chaos Mode's own (224 KB of the fork's heap),
    because the game's has only about 30 KB free; in both games a pack without room left is not drawn that frame
    (`chaos-art.md`, Room to draw in).
    Pushes: Link is pushed through the player's own "pushed" speed (the one water currents use), which the game
    only slows down by itself (1 a frame, 0.5 in water; the same in both games), so it is set once a frame: every
    pack adds its push with `Pack_Push(x, z)`, and the module sets the sum after all the packs' updates
    (`PackLib_ApplyPush`).
- **Effect packs**: the effects themselves, in modules of their own, `src/common/ovl/actors/Custom_Chaos_<Name>/`,
  `.meta` type 0x12 (`OVL_TYPE_CHAOS_PACK`) with the pack's number as its id. The Chaos module loads a pack
  (`Chaos_PackGet`: `malloc` in the fork's heap, keeping 32 KB free in OoT and 16 KB in MM, then `Chaos_LoadModule`)
  when one of its effects starts, and frees it 2 seconds after the last one ends: with none of them on, a pack takes no
  memory. If there isn't room the effect is skipped. `kPackOf` in `chaos.c` (the list `Custom_Chaos/chaos_packs.h`, one
  `PACK_OF(effect, pack)` line per effect) says which pack has each effect; `PACK_BORROWED` sends Bees in Ocarina of Time
  and Arwing Attack in Majora's Mask (which have nothing of their own in that game) to DareGear, in that game only.
  - Nine families of packs, one per list (Basic: first and second lists; Fun: third; Plus: fourth; Meme and Dare:
    fifth; Show and Brawl: sixth, and Trivia Time; Wild: seventh; Zany: eighth; Loony: ninth), their effects in files by kind.
    Until 2026-12-21 each family was one pack (55 to 80 KB); none of them fit in MM's heap beside the module (see the
    playtest below), so each family is split along its files. Since 2026-12-22 (the module grew with the art kit) in
    27 packs, 39 with the Wild ones, 54 with the Zany ones, 67 with the Loony ones, 6 to 29 KB each in MM (`python3 scripts/chaos-size.py mm`), so that MM still runs effects of three packs
    at once most of the time:

    | # | Pack | Files | MM size |
    |---|------|-------|---------|
    | 0 | `Custom_Chaos_Basic` | controls.c, link.c | 16.4 KB |
    | 1 | `Custom_Chaos_BasicScreen` | screen.c | 20.1 KB |
    | 2 | `Custom_Chaos_BasicWorld` | combat.c, world.c | 19.8 KB |
    | 3 | `Custom_Chaos_BasicCrowd` | crowd.c | 14.3 KB |
    | 4 | `Custom_Chaos_Fun` | gags.c | 18.0 KB |
    | 10 | `Custom_Chaos_FunBody` | body.c, moves.c | 15.7 KB |
    | 11 | `Custom_Chaos_FunProps` | props.c | 12.8 KB |
    | 5 | `Custom_Chaos_Plus` | view.c | 16.2 KB |
    | 12 | `Custom_Chaos_PlusGear` | gear.c | 13.4 KB |
    | 13 | `Custom_Chaos_PlusSky` | sky.c | 20.7 KB |
    | 14 | `Custom_Chaos_PlusFoes` | foes.c | 14.3 KB |
    | 15 | `Custom_Chaos_PlusArcade` | arcade.c, motion.c | 17.1 KB |
    | 16 | `Custom_Chaos_PlusTrials` | trials.c | 11.8 KB |
    | 6 | `Custom_Chaos_Meme` | games.c | 22.8 KB |
    | 17 | `Custom_Chaos_MemeJokes` | jokes.c | 23.8 KB |
    | 18 | `Custom_Chaos_MemeTv` | tv.c | 25.2 KB |
    | 7 | `Custom_Chaos_Dare` | dares.c | 14.5 KB |
    | 19 | `Custom_Chaos_DareMobs` | mobs.c | 14.2 KB |
    | 20 | `Custom_Chaos_DareGear` | crossover.c, items.c, luck.c, moves.c | 15.6 KB |
    | 8 | `Custom_Chaos_Show` | games.c | 21.0 KB |
    | 21 | `Custom_Chaos_ShowMemes` | memes.c | 15.8 KB |
    | 22 | `Custom_Chaos_ShowScreen` | screen.c | 11.6 KB |
    | 23 | `Custom_Chaos_ShowScenes` | scenes.c | 21.1 KB |
    | 9 | `Custom_Chaos_Brawl` | foes.c | 19.6 KB |
    | 24 | `Custom_Chaos_BrawlGear` | gear.c | 14.1 KB |
    | 25 | `Custom_Chaos_BrawlBody` | body.c, dares.c | 12.3 KB |
    | 26 | `Custom_Chaos_BrawlTrivia` | trivia.c | 5.5 KB |
    | 27 | `Custom_Chaos_WildBody` | body.c | 16.3 KB |
    | 28 | `Custom_Chaos_WildWear` | wear.c | 15.3 KB |
    | 29 | `Custom_Chaos_WildMoves` | moves.c | 19.4 KB |
    | 30 | `Custom_Chaos_WildFoes` | foes.c | 20.4 KB |
    | 31 | `Custom_Chaos_WildCrowd` | crowd.c | 20.6 KB |
    | 32 | `Custom_Chaos_WildBeasts` | beasts.c | 15.9 KB |
    | 33 | `Custom_Chaos_WildGear` | gear.c | 17.6 KB |
    | 34 | `Custom_Chaos_WildWorld` | world.c | 17.1 KB |
    | 35 | `Custom_Chaos_WildHaunt` | haunt.c | 16.0 KB |
    | 36 | `Custom_Chaos_WildMemes` | memes.c | 18.8 KB |
    | 37 | `Custom_Chaos_WildLens` | lens.c | 17.5 KB |
    | 38 | `Custom_Chaos_WildDares` | dares.c | 20.2 KB |
    | 39 | `Custom_Chaos_ZanyMeta` | bar.c | 8.0 KB |
    | 40 | `Custom_Chaos_ZanyBody` | body.c | 23.6 KB |
    | 41 | `Custom_Chaos_ZanyLimbs` | limbs.c | 18.0 KB |
    | 42 | `Custom_Chaos_ZanyMoves` | moves.c | 21.0 KB |
    | 43 | `Custom_Chaos_ZanyFoes` | foes.c | 25.6 KB |
    | 44 | `Custom_Chaos_ZanyFolk` | folk.c | 21.0 KB |
    | 45 | `Custom_Chaos_ZanyGear` | gear.c | 19.7 KB |
    | 46 | `Custom_Chaos_ZanySky` | sky.c | 21.7 KB |
    | 47 | `Custom_Chaos_ZanyGround` | ground.c | 26.8 KB |
    | 48 | `Custom_Chaos_ZanyLens` | lens.c | 19.4 KB |
    | 49 | `Custom_Chaos_ZanyMemes` | memes.c | 27.4 KB |
    | 50 | `Custom_Chaos_ZanyGames` | games.c | 28.2 KB |
    | 51 | `Custom_Chaos_ZanyDares` | dares.c | 15.5 KB |
    | 52 | `Custom_Chaos_ZanyCrowd` | crowd.c | 25.8 KB |
    | 53 | `Custom_Chaos_ZanyTrials` | trials.c | 16.6 KB |
    | 54 | `Custom_Chaos_LoonyMeta` | rules.c | 29.5 KB |
    | 55 | `Custom_Chaos_LoonyThings` | things.c | 19.8 KB |
    | 56 | `Custom_Chaos_LoonyBody` | body.c | 23.4 KB |
    | 57 | `Custom_Chaos_LoonyLimbs` | limbs.c, slap.c | 25.4 KB |
    | 58 | `Custom_Chaos_LoonyMoves` | moves.c, manager.c | 25.0 KB |
    | 59 | `Custom_Chaos_LoonyFoes` | foes.c | 27.8 KB |
    | 60 | `Custom_Chaos_LoonyFolk` | folk.c | 27.4 KB |
    | 61 | `Custom_Chaos_LoonyGear` | gear.c | 19.0 KB |
    | 62 | `Custom_Chaos_LoonyWorld` | world.c | 28.8 KB |
    | 63 | `Custom_Chaos_LoonyLens` | lens.c | 30.0 KB |
    | 64 | `Custom_Chaos_LoonyMemes` | memes.c | 24.6 KB |
    | 65 | `Custom_Chaos_LoonyGames` | games.c | 29.0 KB |
    | 66 | `Custom_Chaos_LoonyDares` | dares.c | 18.9 KB |

    `Custom_Chaos_Test` (number 67, 3.4 KB) has no effects: it is Chaos Test Mode's picker. The sizes are what a pack takes
    in memory while it is loaded.

    The Basic packs are numbered first so they run first each frame (the pad is changed before any other pack reads
    it, as when they were the module's).

    Each pack has a folder with an entry file named after it (`plussky.c`...), which says what the pack is:
    `CHAOS_PACK(its number, its parts)`. In the Plus, Meme, Dare, Show and Brawl families the first pack's entry file
    (`plus.c`, `meme.c`, `dare.c`, `show.c`, `brawl.c`) also has what the family shares, as a first and a last part: the
    others define `<FAMILY>_PACK` and `<FAMILY>_PARTS` and include it, so each has its own copy. The Wild packs are of the
    Brawl family, with more helpers in `Custom_Chaos_Brawl/wild_local.h` (Link or an actor drawn once more somewhere else,
    his limbs one by one, the camera for one frame, things on the picture's glass...), and so are the Zany ones, with more
    again in `zany_local.h` (Link carried, thrown or held still, chores with their buttons, soft shadows...), `zany_folk.h`
    (people of our own, who walk and talk in bubbles) and `zany_imp.h` (the imp). The Loony packs, of the same family, have
    theirs in `loony_local.h` (a button to press with its time, a plaque with a count, the camera from the side...),
    `loony_foe.h` (people of our own that Link can fight) and `loony_taken.h` (an enemy that something holds or carries).
    Two of them have two part files (`#define BRAWL_PARTS &kA, &kB` in the entry file). Each effect is in
    exactly one file, and so in exactly one pack (the test checks every `CHAOS_` name a part file uses against `chaos_packs.h`, and that every
    effect listed in a pack is named by one of its files: Fireworks was listed and never built until 2026-12-21). A
    pack can't ask about another pack's effect either: what an effect does, all of it, is in its own pack (Earthquake's
    stumbles are in screen.c with its shaking, not with link.c's pushes).
  - The files: the module, its packs, the textures and the models are at fixed addresses in the ROM's file table
    (`CHAOS_MODULE_VROM`, `CHAOS_PACK_VROM(pack)`, `CHAOS_ART_VROM`, `CHAOS_MODELS_VROM` in
    `include/combo/chaos.h`; the test checks that the generator has the same). `addChaosModules`
    (`lib/combo/randomizer/custom-chaos.ts`) adds them only to seeds with Chaos Mode on, and only the packs that an effect
    that can be picked is in (`chaosPacks`; every one with Chaos Test Mode). The module and the packs are `.zovlc` files, a
    format of their own made by `packages/tools/src/zovlc.c` (its comment describes it) and loaded by `Chaos_LoadModule`:
    2 bytes a relocation instead of 4, no stored zeros, and a pack can use the module's functions and data by name.
    The packs are packed when the app is built (`lib/build/pack-chaos.ts`) and the models when they are made
    (`scripts/chaos-models.py`, `scripts/chaos_pack.py`), in formats of their own; a pack for Majora's Mask is what differs from
    Ocarina of Time's. What reads both is a file of its own too, `Custom_Chaos_Reader` (`CHAOS_READER_VROM`; `reader.c` the
    packs, `model.c` the models): the module gets it when an effect starts and gives its memory back right after
    (`Chaos_ReaderGet` in `Custom_Chaos/memory.c`). `code-space.md` has why, and the numbers.
  - Build: the module and the packs are compiled with `-ffunction-sections -fsection-anchors -fvisibility=hidden` and the
    size options (`CMakeLists.txt`), linked with `ld -r --gc-sections --gc-keep-exported` (`src/link_ovl_gc.ld`, which keeps
    `.meta`), then `objcopy --localize-hidden`: what nothing calls is dropped (a few KB a pack), and every name is local to
    its overlay, so packs of one family can have the same names. Only what the module offers its packs stays global: the
    declarations between `#pragma GCC visibility push(default)` and `pop` in `chaos_lib.h`, `chaos_3d.h` and
    `chaos_local.h`. A pack that uses anything else of the module's doesn't link. An exported function is kept even if no
    pack uses it, so what only the module uses is declared after the `pop`.
  - Memory: the fork's heap is 1 MB in OoT, where everything fits. In MM it is 256 KB, shared with the enemy
    randomizer's arena; 16 KB are always kept free. The module's biggest parts are the art kit (15 KB of code, and in
    OoT 18 KB of letters and pictures it keeps, see `chaos-art.md`), the signs (14 KB) and the 3D kit (11 KB with its shapes); the
    rest is in `code-space.md`. What it grows by, every pack loses in MM: check `python3 scripts/chaos-size.py mm` after a change to it (91 KB on 2026-12-26, 95 KB on 2026-12-28, 99 KB on 2026-12-29, 101 KB on 2027-01-02 with `claims.c`). Each pack is only there while one of its effects runs (and 2 s after, unless
    another pack needs the room: then a pack none of whose effects is on goes at once), and an effect whose pack doesn't
    fit is simply skipped (the bar picks another). So in MM, with effects of many packs at once or the enemy randomizer
    on, pack effects come up less often. The extra pages of the pause screen's map (`comboMenuDraw` in
    `src/common/menu.c`) want 32 KB at once, more than the effects leave: without them in the heap, MM puts a page's
    corners in the frame's own drawing memory (68 KB were free there with the dungeon page on).
    On 2026-12-26, in the Southern Swamp without the enemy randomizer: the biggest free block is 81 KB with the module in, and
    two of the biggest packs (ZanyGames 30 KB, ZanyGround 28 KB) together leave 21 KB of it.
  - What every pack shares (drawing on the screen, confetti, what happened this frame:
    hits, jumps, kills, rupees..., moving things about, and the 3D kit) is the pack library, in the module once (`Custom_Chaos/packlib.c`,
    `art.c`, `k3.c`; declared in `chaos_lib.h`). It works out what happened each frame once, before the packs' `update`,
    and only while a pack is loaded (the first frame after none was loaded starts afresh, so nothing old counts as just
    happened), and draws the floating words and signs before the packs' `drawHud`. A pack calls it, and reads
    `gChaosState`, by name: loading the pack puts in where they are. (Until 2026-12-24 through a table of pointers,
    `ChaosPackLib`, and until 2026-12-21 each pack had its own copy, 11 to 16 KB in every pack.)
  - The module calls a pack through its parts: each of its files is one, a `const ChaosPart kSomething = { .start = ...,
    .update = ... }` at its end with only the hooks it has (`chaos_local.h` lists them all: `canPick`, `start`, `end`,
    `fire` (an effect that happens once: 1 done, 0 try again next frame, -1 not mine), `busy` (still busy with one, such as
    a falling crate, or still has something to put back, such as the C buttons or the camera: keep the pack loaded),
    `update` (after the module's own, in the packs' order), `paused`, `newScene`, `view` (the camera's view, before every
    `preDraw`), `preDraw` / `postDraw` (`postDraw` in the reverse order, so what was changed for the picture is put back
    the last change first), `drawUnder` (under the effect list) and `drawHud` (after it), and for Link `wantsLink`,
    `linkMatrix`, `limb`, and `drawWorld` (3D objects in the world, called right after Link is drawn while the part's
    `wantsLink` says yes, or always without one)). The entry file names them in order: `CHAOS_PACK(CHAOS_PACK_FUN_BODY, &kFunMovesLink, ...)`.
    `gChaosParts` has the parts of every loaded pack, so a hook costs one pass over the parts there are.
  - The Basic packs (first and second lists): an entry file each, `basic_local.h`, and:
    - `controls.c`: the pad (`play->state.input[0]`: cur, press, rel), changed before the game reads it. In order:
      Input Lag replays the pad of half a second ago, then buttons are swapped, held or pressed, then taken away, then
      the stick is changed.
    - `link.c`: Link's size (`actor.scale`, only when it is normal or ours, so the Giant's Mask and the forms keep
      theirs), gravity, pushes (wind, conveyor, magnets, ice...: `Pack_Push`), and how he is drawn (through the
      module's draw hook).
    - `screen.c`: lights and fog (the environment's adjustment colors, saved and put back), the camera (`play->view`
      after the game's camera wrote it; put back the next frame if nothing wrote it again), tints (`Pack_Mono`, see
      `chaos-art.md`; Heat Vision's glow), quakes, fireworks, and what is drawn over the picture.
    - `world.c`: the items on the C buttons (Carousel and Roulette are the only effects that change the save for a
      while: what was there is put back whenever the player doesn't have control, since the pause menu and some text
      boxes can save, and when the effect ends), No Sword's B button and No Masks' C buttons, health, magic, rupees
      and ammo, what appears around Link (only where the game already loaded its object: loading one mid-scene isn't
      safe), the enemies (size, iron skin, freeze tag), the clock, and the fairy's texts.
    - `combat.c`: Link's shots (arrows and seeds are found as they appear and changed: explosive, burst of three,
      curving, cuccos, recoil), ammo (Rapid Fire keeps it full; One Bullet holds the rest back and puts it back
      whenever the player doesn't have control and when it ends), enemies' health watched from frame to frame
      (Explosive Combat, Explosive Kills, Midas Touch), the sword trail's colors (saved and put back) and Airstrike.
    - `crowd.c`: how people, animals, enemies and pots are drawn (each actor's position, rotation and draw function
      are saved before the drawing and put back right after, so nothing really moves), Wanted's stars, the people of
      Ghost Town and Famous, Doggo, Dance Troupe, Black Hole and Prop Hunt.
    - Each of the six has the same hooks: `CanPick`, `Start`, `End`, `Fire`, `Update`, `NewScene`, and `Busy` where
      something has to be put back after its effect ends (the C buttons, the enemies' damage tables, the camera, a
      quake, the rain, the lights, One Bullet's ammo, the sword's trails, Link sitting).
    - A pack starts afresh each time it is loaded: what a file watches from frame to frame (Link on the ground, his
      health, the enemies' health, the clock) is taken in again on its first frame, so nothing counts as just
      happened.
  - The Fun packs: an entry file each, `body.c` (Link's limbs and
    antics), `props.c` (enemies, people, the fairy, swords, bombs, rupees), `gags.c` (on-screen gags, text boxes, fake
    screens, mini-games), `moves.c` (movement and camera).
  - Link's limbs (both games, both ages): 1 root, 2 waist, 3 lower body, 4-6 right leg, 7-9 left leg, 10 upper body,
    11 head, 12 hat, 13 collar, 14-16 left arm, 17-19 right arm, 20 sheath, 21 torso. A limb's length runs along its
    own X axis. T-Pose's rotations were worked out from Link's skeleton and standing animation in both ROMs (forward
    kinematics); they are the same in both games.
  - Link's limb meshes are skinned: a limb's display list also uses the matrix of the limb above it (the game's
    matrices for the frame, segment 0x0D), so drawing it again with a matrix of our own doesn't make it bigger (only
    the hands, which are rigid, can be drawn that way). A limb is drawn bigger by scaling its own matrix in its limb
    hook (`Matrix_TranslateRotateZYX` with its position and rotation, then `Matrix_Scale`, and both set to zero for
    the game); the limb below it takes the scale off first (`Matrix_Scale` by the inverse), so it keeps its size and
    hangs where it did. Muscle Link, Gigachad and Clown Shoes (`Custom_Chaos_BrawlGear/body.c`) and Noodle Arms
    (`Custom_Chaos_FunBody/body.c`) do this.
  - His head's frame (measured on Ocarina of Time's child Link): +x the way his face looks, -y up from his
    neck, z across; his chin is about 830 forward and 160 up, his nose 430 up, his eyes 650 up, the top of his head
    1,200 up. Cucco Head, Gigachad's jaw and Link's own mustache (Mustache Day) are 3D parts in that frame.
  - Drawn only, never changing what Link hits: Tiny and Giant Sword draw the hand holding the sword themselves at
    another size and leave the game's matrix alone (the game works out where the sword hits from it), and Noodle Arms
    stretches the shoulder's own matrix and takes the stretch off at the hand (the hand stays the same size, at the
    end of the long arm). T-Pose and Glitchy Link do change the limbs, so the sword goes where the arm is.
  - Text boxes: Translation Error and Wingdings change the decoded text (OoT `msgBufDecoded`, MM `decodedBuffer`) while
    it is shown, letters only (a control code's bytes are skipped); Slow Talker holds back how far it is drawn
    (`textDrawPos`, MM `unk_11fee`) and takes A and B away while it prints.
  - `Custom_Chaos_Plus`: `plus.c` (entry points, which call each file's `PlusPart` in turn; enemies held still,
    arrows, the stick pointed a way in the world, sending Link back to where he came in, a byte of the pack's own
    tied to an actor), `gear.c` (Zelda's items and magic, lucky breaks), `sky.c` (places and weather), `arcade.c`
    (borrowed from other games), `foes.c` (enemies, pots, grass and bushes), `motion.c` (how Link moves), `view.c`
    (the picture and the camera), `trials.c` (challenges and mini-games).
  - Ocarina Solo presses the ocarina's C button, waits for the ocarina (state flag 2 bit 27), fills a song slot the
    player never plays (OoT 13, the Lost Woods memory game; MM 23) with 19 random notes and plays it back with the
    game's `AudioOcarina_SetPlaybackSong`, three times, then presses B; the slot's notes are put back. Free play reads
    the pad, not the playback, so no song can come out of it.
  - `Custom_Chaos_Meme`: `meme.c` (entry points; what its files share: the view and the picture's box changed for one frame, enemies held still, the stick, drawing), `jokes.c` (the memes), `games.c`
    (borrowed from other games), `tv.c` (the picture, the HUD and the camera). Shrinking Screen and Game Boy draw the
    game into a smaller box (the view's viewport) with black around it; Game Boy wins when both run. Giant HUD hides
    the game's own HUD and draws its own (the item icons are the game's, from the interface's icon segment).
  - `Custom_Chaos_Dare`: `dare.c` (entry points; what its files share: the stick and buttons, enemies held still or
    copied, Link's colors, a banner, drawing), `moves.c` (how Link moves), `mobs.c` (enemies and people), `items.c`
    (gear), `dares.c` (dares and punishments), `luck.c` (lucky breaks), `crossover.c` (Bees in Ocarina of Time, a
    swarm of five; Arwing Attack in Majora's Mask, the Wasp Skiff, a ship of our own,
    its lasers `K3_Beam`s that hurt when one reaches Link's chest).
  - `Custom_Chaos_Show`: `show.c` (entry points; what its files share: the view changed for one frame, the stick and buttons, enemies held still, a banner, text boxes of its own, drawing),
    `memes.c`, `games.c` (borrowed from other games), `scenes.c` (the fake cutscenes), `screen.c` (the picture and the
    camera).
  - `Custom_Chaos_Brawl`: `brawl.c` (entry points; what its files share: enemies held still or knocked away, arrows
    and bombs of its own, Link's push, a banner, drawing a cucco), `foes.c` (enemies and people), `gear.c` (items),
    `dares.c` (dares), `body.c` (Link's body: a limb drawn bigger gets a matrix of its own, `Brawl_ScaleLimb`, so the
    limbs below it and where his sword and shield hit stay as they were), `trivia.c` (Trivia Time: the questions, the
    box and the reset to the file select screen).
  - **3D objects** (polish round, 2026-12-20): `Custom_Chaos/chaos_3d.h` + `chaos_3d.inc`, a small kit of shapes 100
    units across (cube, ball, star), lit by the scene's own lights, so they sit in the world like any model. `K3_Frame` makes a frame
    (place, turn, size) and `K3_Part` draws a shape in it, colored, at a spot and size of its own; `K3_Model` draws one of the 40
    sculpted models of `scripts/chaos-models.py` (since 2026-12-23: before, models were a few dozen parts; see `chaos-art.md`). The kit is in the module once
    (`k3.c`, which includes the `.inc`); the packs call it through the pack library. Parts on Link's head or hands use the frame of that limb, saved
    from his limb hook as he is drawn (the head's frame: +X forward, -Y up).
  - **Tints** (Midas Touch, Elite Enemy, Heat Vision): the enemy's draw function is swapped for one that sets the fog
    to gold or orange and close (as the game's damage flash does), calls the real one, and puts the scene's fog back;
    the draw is swapped in `preDraw` and put back in `postDraw`, so only the picture changes.
  - Sword Toss draws Link's own sword's model (the fork's sword objects, by his equipped sword and its health) and
    swaps his left hand for the game's closed hand while it flies. Stop Motion's second, hidden drawing of Link puts
    back what it wrote to the frame's display lists, so only the sword's hit position comes from it.
  - Twins draws each enemy a second time, mirrored across Link, from the pack's `linkMatrix` hook (just before Link
    is drawn, with the enemy's object as segment 6 and dark lights), then puts Link's segment 6 and lights back.
  - Copying an enemy (Hydra, Tiny Army) only copies enemies from a list known to be safe to spawn again
    (`kClones` in `dare.c`), next to one already there, so its object is loaded; Hydra's copies never split again.
  - In Majora's Mask the C buttons' items are the human's in every form (`buttonItems[0]`); B is the form's own.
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
- Third list: both games build clean; the Fun pack uses nothing of the module by name (the `nm` check above); MM
  payload 4,552 bytes free (the limb hook and `gChaosPacks` took 48 bytes). A seed with 8 effects off and 7 lengths
  changed (2 from the third list): the settings file, now 612 bytes, is in the ROM exactly as expected, once, and the
  pack is found in both games.
- Fourth list: both games build clean, the app too (`NODE_ENV=production pnpm build`); neither pack uses anything of
  the module by name (the `nm` check above); MM payload 4,536 bytes free (`gChaosPacks` has a second entry). A seed with
  effects off and lengths changed (some from the fourth list): the settings file, now 796 bytes, is in the ROM exactly
  as expected, once, and both packs are found in both games. `pnpm typecheck`, `pnpm test` (262 tests).
- Fifth list: both games build clean, the app too; none of the four packs uses anything of the module by name (the
  `nm` check above); MM payload 4,504 bytes free (`gChaosPacks` has four entries). A seed with 11 effects off and 6
  lengths changed (2 of each from the fifth list): the settings file, now 972 bytes, is in the ROM exactly as
  expected, once. `pnpm typecheck`, `pnpm test` (262 tests).
- Sixth list: both games build clean, the app too; none of the six packs uses anything of the module by name, and no
  two packs share a global name (the `nm` checks above); MM payload 4,456 bytes free (`gChaosPacks` has six entries).
  A seed with 12 effects off and 12 lengths changed (one of each from the sixth list): the settings file, now 1,136
  bytes, is in the ROM exactly as expected, once, and all six packs are found in both games. `pnpm typecheck`,
  `pnpm test` (262 tests; the test now tells the pack numbers from effects by their `Custom_Chaos_` comment, since an
  effect is called `CHAOS_PACK_TACTICS`).
- Polish round (2026-12-20): both games build clean, the app too (the full link is the check that a pack defines
  every kit function it calls: a pack built with `K3_SOME` that calls a shape or helper it left out only fails
  there); no pack uses anything of the module by name and no two share a global name; MM payload still 4,456 bytes
  free (all the work is in the module and packs). A seed with Chaos Mode on and some effects off and lengths changed:
  the settings file, now 1,140 bytes with 534 effects, is in the ROM exactly as expected, once. `pnpm typecheck`,
  `pnpm test` (262 tests).
- Both games for every effect (2026-12-20): both games build clean, the app too (forced past the build cache); no pack
  uses anything of the module by name and no two share a global name; MM payload still 4,456 bytes free; the Dare
  pack is about 56 KB in OoT and 58 KB in MM. A seed with Chaos Mode on: the settings file (1,140 bytes) is in the ROM
  exactly as expected, once. `pnpm typecheck`, `pnpm test` (262 tests). Ocarina of Time's blur is the technique
  upstream's form masks use for their transformation, so on an emulator that doesn't keep the last frame in memory it
  may not show.
- Chaos Test Mode (2026-12-20): both games build clean, the app too; the module is now about 86 KB; MM payload still
  4,456 bytes free. A seed with Chaos Mode and Chaos Test Mode on: `chaosTestMode: true` in the spoiler's settings, the
  settings file in the ROM exactly as expected, once. `pnpm typecheck`, `pnpm test` (262 tests). Not played in game.
- **Not played in game.** The 92 effects of the first list, the 82 of the second, the 77 of the third, the 85 of the
  fourth, the 82 of the fifth and the 79 of the sixth are the least tested: the ones
  that change Link's drawing, the camera, the C buttons, the clock, enemies' drawing, ammo and the shots are the
  likeliest to need a fix after a first play.
- First two lists moved into packs, and the body effects (2026-12-21): both games build clean, the app too; MM
  payload 4,232 bytes free; the `nm` checks pass for all 17 packs. On an emulator: all 534 effects run in both games
  with no freeze or hang; close-up screenshots of Link (OoT child and adult, MM) for Muscle Link, Clown Shoes, Noodle
  Arms, Gigachad, Mustache Day and Deal With It; MM's biggest free heap block with the module loaded is 138 KB.
  `pnpm typecheck`, `pnpm test` (262 tests).
- Files of their own, and half the work (2026-12-24): the build before and the one after side by side on an emulator, in
  both games. Each run starts from the same save state, with the same random numbers, frame counters and buttons
  (walking, rolling, sword, Z, shield, each C button), and records every frame's Link, actors, camera, health, Rupees,
  save, running effects, clock and sounds, and a checksum of the picture.
  - The 533 effects one by one (192 frames, the effect's end among them), 168 mixes of four to six that cover every
    timed one (250 frames), and those that need something first (less health, ammo, a mask, another effect on): the same,
    248,000 pictures dot for dot.
  - What differs, and why: Owl Advice, on purpose (its question is shorter). A few pictures where the game loads something
    over what the last picture is still being drawn from: the A button's word, Din's Fire (the old build differs from
    itself there, too). In MM with the effects of three or more packs on, what there is memory for: a model that was a
    plain ball before, or another one of two when only one fits; a pack that Reroll had to pass over.
  - The drawing kit's functions called with 80,000 random arguments: the same commands. `zovlc` under the address and
    undefined-behavior checks: clean.
  - The normal game left to run with an effect every 5 seconds and random buttons, three runs of 20,000 frames in each
    game: no freeze, no reset. An earlier one in MM stood still: the test had changed the scene while Owl Advice's text
    box was open, and `Message_UpdateBlocking` waited for it to close; `hookPlay_Init` now ends that.
  - `pnpm typecheck`, `pnpm test` (269 tests). Not checked: a real console, GLideN64 itself.
- The seventh list and the meta timer (2026-12-26), on an emulator in both games:
  - Each of the 105 new effects started on its own, with pictures looked at: in an open field, then the ones that need
    something where that is (enemies, people, a door, an item, a hit, a jump, a roll). No freeze.
  - The normal game left to run with an effect every 5 seconds, a meta effect every 30 and random buttons, changing
    places every 25 seconds: 14 runs of 2 to 3 minutes of play, no freeze, and the meta timer picks on its own.
  - The new sounds recorded: seven of them never stopped, and are now asked for each frame or are other ones.
  - Fixed on the way: in OoT the module never noticed a new place (the game keeps counting `gameplayFrames`), so what an
    effect does on arriving, and forgetting the last place's actors, only happened in MM. `gChaosInfo.places` tells it in
    both games now.
  - `pnpm typecheck`, `pnpm test` (270 tests). Not checked: a real console, GLideN64 itself, how it feels to play.
- The eighth list (2026-12-26), on an emulator in both games:
  - Each of the 111 new effects started on its own in both games, with pictures looked at: in an open field, then the
    ones that need something where that is (enemies, people, an item, a jump). Once more at the end, all 111 one after
    another in both games.
  - Long runs with random buttons, a new effect every 5 seconds, a meta one every 30 and another place every 25: 22 runs of
    about 100 seconds, no freeze and no reset. Together they saw 367 different effects, 37 of them new.
  - Majora's Mask's memory: two of the biggest packs at once, before and after the letters and pictures moved to the game's
    own memory (code-space.md). Before it only one of them fit.
  - Found by the pictures, and fixed: the packs ZanyGames and ZanyMemes said Link was to be drawn through the module only
    while he sits or lies down, so eleven of their effects showed nothing in the world (the Tyrant, the ghosts, the
    slingshot, the fire, the red button...). A test now compares each part's `wantsLink` with its `drawWorld`. Portals
    that opened right at the camera filled the screen; things with only one place to be often stood behind the camera
    (`Zany_SpotSeen` and `Zany_InTheWay` in `zany_local.h`).
  - The new file format (code-space.md): every pack and every model unpacked with the module's own code on the computer,
    byte for byte what went in; a seed with everything on (enemy, item and entrance randomizers too) fits again.
  - `pnpm typecheck`, `pnpm test` (272 tests). Not checked: a real console, GLideN64 itself, how it feels to play.
- The ninth list (2026-12-28), on an emulator in both games:
  - Each of the 70 new main effects started on its own in both games, and each of the 25 meta effects in Ocarina of Time (18 of
    them in Majora's Mask too), with pictures looked at, and with the buttons, enemies, pots or people that it needs.
  - Found by the pictures, and fixed: the fuse of a bomb was written to the wrong place in Ocarina of Time (`BOMB_TIMER` in
    `chaos_lib.h`: the sizes in the decompilation's comments are those of another version), so every effect with a fuse
    of its own had the game's instead; sitting poses had the legs backward; floating words were hidden behind the names of the
    running effects (`PackLib_NameAt`); captions under the clock of Majora's Mask.
  - Random runs of Chaos Mode as it is played, a new effect every 5 seconds and random buttons, 17 of them (9 in Ocarina of
    Time, 8 in Majora's Mask, 11 with only the new effects on): no freeze. In Majora's Mask the memory kept its 16 KB free.
  - `pnpm typecheck`, `pnpm test` (273 tests). Past 2,000 settings (two for most effects) TypeScript gave up on the type
    of all settings ("Excessive complexity comparing types"): it is one mapped type now (`packages/core/src/settings/type.ts`)
    instead of an intersection of one shape each, and is checked in a quarter of the time.
  - Not checked: a real console, GLideN64 itself, how it feels to play, the sounds by ear.

- The space work (2026-12-28, `code-space.md`, Codes of their own), on an emulator in both games:
  - All 136 packs and 395 models read with the module's own code on the computer: the packs byte for byte, the models corner
    for corner.
  - The 27 effects with the most models or the longest code started on their own in both games, with two pictures each: they look as before.
  - Random runs, a new effect every 5 seconds and random buttons: 3 in Ocarina of Time and 6 in Majora's Mask, no freeze.
  - The reader has to be in memory from `malloc`: `Chaos_LoadModule` gives back what is past its end (`mallocTrim`). In the game's own
    arena that wrote over a neighbor, and Majora's Mask froze with the first effect.
  - `pnpm typecheck`, `pnpm test` (274 tests). Not checked: a real console.

- The ninth list's second look (2026-12-28, `chaos-art.md`, Checking how something looks), on an emulator:
  - All 95 filmed in motion in Ocarina of Time. After the changes: 36 of them there again and 30 in Majora's Mask, those with a fault once more.
  - Random runs, a new effect every 5 seconds and random buttons: 3 in Ocarina of Time and 5 in Majora's Mask, no freeze.
  - A seed with everything on still fits, with 1,027 KB of the ROM free.
  - `pnpm typecheck`, `pnpm test` (274 tests). Not checked: a real console, GLideN64 (Kaleidoscope's mirrors), the sounds by ear.

- Every model and every on-screen part refined (2026-12-29, `chaos-art.md`), on an emulator:
  - All 411 models drawn large, old beside new. About 130 effects filmed in Ocarina of Time with the same steps in the old and the
    new ROM, and every pair looked at: that is how a lamp without its glow, a gray sign and brown emoji were found.
  - Hits (`Chaos_Hits`): his hearts and rupees and the enemies' health written down while enemies hit him and he hit them:
    UNO Reverse, Ring Loss, Tax Collectors, Sharp Sword, Rusty Sword, Glass Cannon, Healing Blade, Enemy Shields, Reactive Shield,
    Rubber Sword, Stilts, Stuck in a Pot in Ocarina of Time; UNO Reverse and Ring Loss in Majora's Mask, with bombs.
  - A build in between froze Majora's Mask on its first frame: `PackLib_NewScene` wrote to the sparks before they had memory
    (`Pack_Flying` says if they do). Run both games after a change to the module, not only the one the pictures come from.
  - The models read with the module's own code on the computer, all 411 corner for corner.
  - Random runs, a new effect every 5 seconds and random buttons: 3 in Ocarina of Time and 4 in
    Majora's Mask, 76 to 90 seconds each, no freeze.
  - `pnpm typecheck`, `pnpm test` (274 tests). Not checked: a real console, GLideN64, how it feels to play, the sounds by ear.

- Effects that want the same thing (2027-01-02, [above](#effects-that-cant-run-together)), on an emulator:
  - In both games, one right after the other: Trivia Time, Simon Says and Captcha; Sharp Sword and Rusty Sword, both ways;
    Super Speed and Snail Pace; Big Head and Bobblehead; Breakdance and T-Pose; QWOP and Hamster Ball (Ocarina of Time). The
    second one ends the first. Three that have nothing to do with each other all stay.
  - Falling Up waits until Coffin Dance lets go of Link, in both games. Before, it pulled him up out of the coffin.
  - 14 random runs, a new effect every 5 seconds and random buttons (8 in Ocarina of Time, 6 in Majora's Mask; up to 11
    effects at once, 10 on average in Ocarina of Time). In the last 9 of them every two effects that were on were looked up in the
    groups: never two that clash. Each that was ended for another had had its 10 seconds. With Running One Stays (two
    of the runs) none was ended.
  - One of them froze in Ocarina of Time, and that was older: after a game over, on the file select screen. That screen takes 401 KB
    of the fork's heap for its pictures of a file's equipment and items and doesn't look whether it got them, and the module, its
    drawing memory and its packs leave less. `Chaos_Leave` (`src/common/chaos.c`, called by `Play_MainWrapper` in its last frame)
    ends the effects and gives all but the module itself back. Tried with Get Out and four other effects: the second of
    the two blocks was missing before and is there now, and the game goes on from a file as it should, with no effects left
    over from before; and with a real game over, No at Continue, and the title screen.
  - `pnpm typecheck`, `pnpm test` (275 tests). Not checked: a real console, how it feels to play.

- The hunt for bugs before Elijah's playtest (2027-01-02), on an emulator with nothing drawn (about 250 frames a second, which made
  this many tries possible):
  - Every effect by itself in both games: what it changed in the save file, in the game's memory and in Link was compared
    with the same walk without it, and after it he had to walk as he did. Nothing lasting was left.
  - Every effect while the game is paused and Link dies, in both games; in Ocarina of Time also while he talks, and the first
    half of them while he changes area (dying loads the area again too). Kite Link and Log Rolling held up a Link without hearts (`Chaos_LetDie` now).
  - The 257 effects that touch Link while he climbs, swims, is an adult, a Deku, a Goron and a Zora, and while he puts a mask on
    and takes it off. Launch and Skyfall waited until he was out of the water.
  - 79 effects of the sky, the clock and those that stop everything while a new day comes and while the moon falls.
  - All but 5 effects with three Stalchildren around Link in the narrow halls of the Shadow Temple: does one end up outside? Before,
    18 of 48 that appeared around him in four narrow places did, now none. About 1 in 40 tries still
    push one through a wall; it is back within a second, in both games.
  - Six times from one game to the other and back with effects on.
  - Save Before a Reset: 77 rupees kept with it, lost without it, in both games.
  - Long random runs (a new effect every 5 seconds, random buttons, a new area about every 75 seconds of the game): these found
    the freezes that no effect showed alone, the first after 6 minutes. After the fixes: four of 15 minutes, then four of 10
    minutes with the final build, two per game each time: no freeze.
  - Link shoots or takes out a bomb eight times in a row with Spread Shot, Rapid Fire, Triple Bombs and Backfire: three each
    time (Spread Shot before: 3, 1, 1, 1...), and each shot of Backfire turns around once.
  - Every effect, one after the other, while Link runs around where Stalchildren keep coming up (Hyrule Field at night,
    Ikana Graveyard): no freeze. Mustache Day alone froze the old build there in less than a minute.
  - The harness can freeze the game by itself: a warp while the moon falls or the title screen runs asks for a version of the place
    that doesn't exist. Those freezes are not the game's.
  - `pnpm typecheck`, `pnpm test` (276 tests). Not checked: a real console, GLideN64, how it feels to play, the sounds by ear.

## Known limits and ideas

- A reset or a game switch ends every effect (the module state is not saved).
- Things that appear spawn regular actors: rooms with many actors may spawn fewer.
- Second-list choices made while building (Elijah can change any of them):
  - Pacifist works like Iron Enemies (enemies take no damage), so the two never run together.
  - AFK: once Link stands still on the ground (not in water, holding nothing), he sits down: the module lowers him and
    bends his hips and knees (the angles come from the games' own crouch animations), and he stands back up when it
    ends.
  - Prop Hunt draws enemies with the room's own pot model where the room has one, and as a pot of Chaos Mode's own (a
    3D shape) elsewhere.
  - No Ocarina also blocks D-pad down, and No Masks takes a mask put on from the D-pad right back off.
  - Heat Vision makes Link and the enemies glow orange: their models alone are drawn in an orange fog, the way the
    game draws its damage flash.
  - Simon Says: its length on the Chaos page is the time to press the button (3 s by default, as asked).
  - Midas Touch: an enemy Link hits is drawn gold (the same fog trick as Heat Vision) until the effect ends, up to 24
    at once, and still sparkles.
- Third-list choices made while building (Elijah can change any of them):
  - Victory Pose: every form strikes the human item-get pose (the forms' skeletons take the same animation).
  - Kamikaze: enemies are also sent back where they came from after they blow up, so the same one can't blow up next
    to Link every frame; the blast hurts Link as a bomb does.
  - Rupee Splash: 5 to 10 rupees a hit. Shy Items: only rupees and hearts move (never keys or Pieces of Heart), at most
    70 units, and they go back where they were when the effect ends.
  - Captcha: four buttons; the zap is a shock of a heart and a half. Slot Machine: three rupees +50, three hearts full
    health, three bombs a real explosion, three skulls a shock of two hearts, three stars +100; a pair +5.
  - Helicopter: while charging, Link really rises, up to 60 units over the floor (the game is told he still stands,
    so the charge goes on); letting go higher than 20 units sends him up further, with no fall damage.
  - Exploding Rupees: once a second at most, since the rupee counter goes up one at a time.
  - Ticking Head goes off when the effect ends for any reason (half a heart).
- Fourth-list choices made while building (Elijah can change any of them):
  - Hailstorm and Meteor Shower only happen outdoors (where the scene has a sky).
  - Elite Enemy: the elite is drawn gold, as with Midas Touch.
  - Grass Bombs and Living Bushes also work on Majora's Mask's big fields of grass (one actor holds a whole field):
    a cut tuft sets off a bomb (at most 3 at a time), and tufts near Link slide toward him, at most 120 units from
    where they grew.
  - Rewind Hour never goes back over 6 AM or 6 PM, so it can't undo a day or a night.
  - Heat Wave: a Goron Tunic or Goron Link keeps it off, and water resets its timer.
  - Stop Motion also holds Link's pose while he swings his sword: the held pose is drawn without the swing, then he
    is drawn again at his real pose with nothing of it kept on screen, so the sword hits where it really is.
  - Jump Button: A only jumps when it has nothing else to do.
  - Storm Circle costs a quarter heart a second outside the circle. Hunger is fed by any health Link gains.
  - Mouse Cursor is only in the way: clicking does nothing.
  - Deal With It: there is no airhorn sound in either game, so the edit uses explosions and the games' hit and
    "found it" sounds, with hit markers, flashing colors, shakes and a zoom on Link. The glasses take 1.5 s to fall,
    the edit lasts 6 s with everything (START too) blocked, and the glasses stay on for the rest of the effect.
  - Survival Horror only picks camera spots that can see Link. Silent Film shows a title card at most every 4 s.
  - Din's Fire Hiccups in Majora's Mask (which has no Din's Fire): a dome of fire of Chaos Mode's own grows around
    Link for about a second, burns along its edge and hits enemies inside with fire.
- Fifth-list choices made while building (Elijah can change any of them):
  - Emergency Meeting: Link and the enemies around him vote; either an enemy is ejected (defeated) or Link is (sent
    flying up, landing safely).
  - Directed By: the sitcom's cast are cards with names (OoT and MM characters and who plays them) over the frozen
    picture, not the characters' models.
  - FINISH HIM!: the enemy is drawn twice, each copy cut at its middle, and the two halves tear apart, turn away and
    drop, red inside, with blood splats on the ground (3D shapes) and red particles.
  - Invasion, in both games: the invader is a dark copy of Link (of his current form in Majora's Mask) without a
    sword; it walks at him and hurts on touch, and a few sword hits beat it.
  - Honk's cucco, the Comet Conch, the Big Brass round, the banana peels and the Cardboard Box are 3D models in the world.
  - Katamari: small enemies (4 health or less), bombs, pots, grass and rocks stick to Link and circle him, held still
    (a stuck bomb doesn't go off) until the effect ends.
  - I Need Glasses and Motion Blur lay the last frame over the new one (`ChaosBase_DrawUnder` in `base.c`). Majora's
    Mask's own blur isn't used: like its color filter, emulators only follow it in a ROM named after the game.
  - Get Out: if Link is still in the room when the time runs out, he is sent to the file select screen (what wasn't
    saved is lost, unless Save Before a Reset is on). It is never picked in a room with a boss in it.
  - Wrong Lines: canned lines replace what people say (not enemies, signs or the fairy).
  - Stuck Mask, in both games, blocks the C buttons that hold masks (and Ocarina of Time's form masks) and the D-pad.
  - Crab Walk and Sidehops hold Z for Link (the game's own sidestep and sidehop).
  - Sword Toss: the thrown sword is Link's own sword model, spinning, and his hand shows empty while it flies; it hits
    with an invisible arrow.
  - Giant HUD hides the game's HUD while it runs. Flashlight and Commercial Break cover the effect list too.
  - Floating Enemies really lift them (they can float out of reach). Lovestruck enemies are held still between steps
    toward Link and don't attack until he hits one.
  - Pickpockets: rupees not won back before the effect ends are gone.
  - Panic Mode and Giant NPCs only change how people are drawn.
  - Bombchu Swap: the Bombchus start where Link is (the game sends them from him).
  - Speeding Ticket: running counts as speeding, walking doesn't.
  - Unshakable stops Link from being moved; he still takes the damage.
- Sixth-list choices made while building (Elijah can change any of them):
  - Press F asks for a random button (A, B, Z, R or a C button), shown on screen.
  - Sus: the marked one stabs for half a heart when Link looks away, then backs off.
  - Four borrowed things have designs and names of our own since 2026-12-23: Comet Conch (pitched as Blue Shell), Big
    Brass (Bullet Bill), Hiss Bulb (Creeper) and Rift Orb (Smash Ball). What they do is as pitched.
  - Hiss Bulb, Cucco Head's cucco head, Puppet Strings' strings and cross, the Sore Losers' cuccos, the Hecklers' rocks,
    Enemy Shields, Front Armor, Mega Arrows' bolts, the Rift Orb, Kirby's star, the Cool Guys' sunglasses and
    Gigachad's jaw are 3D models in the world. Tetris Blocks, Doom Face, Clickbait's arrows, the UNO card and
    the paperclip stay on the screen (they are gags about the screen).
  - Hotline Mode and Ring Loss with no rupees: a hit on Link is lethal, as pitched (the game's own game over).
  - Battle Screen: Fight takes 2 of the enemy's health; the enemy's turn costs Link half a heart.
  - Back to Square One and Flashback send Link back the way falling into a pit does.
  - Dream Sequence only puts Link back if he is still in the room it started in; his hearts come back either way.
  - Villain Monologue: at most 16 speeches per effect, with 2 s between them.
  - Mirror Damage: each point of damage Link deals costs him a quarter heart, never his last. Cursed Blade, Vampire and
    Overheat don't knock him back.
  - Exploding Doors: the first try at a door blows up in his face (a heart, and he is thrown back); the second try
    within 3 s opens it.
  - Laser Grid: two beams sweep around where the effect started, following Link to a new spot if he goes more than
    600 units away; the beams are 3D; one costs half a heart (a shock) and can be jumped over.
  - Vampire burns where the scene has a sky in the day, a quarter heart every 3 s; elsewhere it heals a quarter heart
    every 4 s.
  - Overheat: 20 heat a swing, it cools 10 a second; locked, B does nothing for 5 s (when the sword is on B).
  - Ankle Weights trips him at the start of a roll or a jump (also jumping off a ledge).
  - Gigachad: the picture goes fully black and white, Link moves at half speed; the jaw is a big square 3D jaw on his
    head, under his nose, with a cleft chin.
  - Mustache Day: Link's mustache is a 3D handlebar on his head (its curled ends show past his cheeks from behind);
    enemies' and people's are drawn on the screen.
  - Deal With It: the glasses are pixel art drawn on the screen, over his eyes and as wide as his face is on the
    screen; the edit's sudden zooms are from in front of his face (straight on, from his left, from his right).
  - Muscle Link, Gigachad and Clown Shoes draw the limbs bigger without moving the ones below them; Anime Run's pose
    only shows while he runs (not holding anything, shielding or aiming).
  - Grudge Holder: the enemy is spawned behind Link again in a new room only where its object is loaded (at most 3
    tries a room).
  - Item Cooldown starts a C button's 10 s when it is pressed with an item on it; DLC Items marks 1 or 2 C buttons.
- Seventh-list choices made while building (Elijah can change any of them):
  - He's a Phantom: Link floats about as a ghost and his body stays where it was (the name on the sheet was another
    game's).
  - The Doomsday effect of the third list moved from the meta group to Places and Weather: it does nothing to the bar.
  - Shapeshifters, Hug It Out, Vengeful Ghosts and Reinforcements only make or take away enemies of kinds that can be
    copied anywhere (`Wild_CanCopy`: Keese, Stalchildren, Wolfos, Tektites, ReDeads, Skulltulas, Guays...). Others may
    open a door when they die or be part of a fight that has to go its way. Shapeshifters needs two kinds in the place.
  - Poltergeist throws pots, crates and rocks of its own: the real ones may hold one of the seed's items.
  - Hide and Seek hides up to five people. Backwards Day turns the order of the words around, so they can still be read.
  - Rising Flood only comes while Link has a body that can swim. Overpacked's load is always the same tower.
  - Poisoned never takes the last quarter of a heart. Damage Dice counts in halves of a heart for Link, and can kill.
  - Toll Booth charges for every new room and area: 40 rupees, or 3 hearts from those who don't have them.
  - Trolley Problem is a scene of its own (all else waits); the revenge cuccos stay until Link leaves the area or falls.
  - Spare Parts and Golf Link: he is still where he always is for the game, only his picture changes.
  - Silhouette: what is far away is a little lighter in seven steps, so a wall and the enemy before it aren't one shape.
  - Fly on the Screen, Windshield and Fish Tank are models on the picture's glass (`Wild_Glass`), not pictures on it.
- Eighth-list choices made while building (Elijah can change any of them):
  - Pushy Salesman, Pay per Step, Tax Collectors and Mistaken Identity only take what Link has: rupees never go under 0.
  - Library Rules: each noise costs 3 hearts, as he wrote it, but never the last quarter of one.
  - Mimics: up to four of the area's own pots, and a few pots and crates that weren't there. A real pot that was a mimic
    breaks as if hit, so what it holds is never lost.
  - Angry Parents only copies enemies of kinds that can be copied anywhere (`Wild_CanCopy`), as Shapeshifters does;
    for the others a giant imp comes. Cucco Cavalry's riders are imps of our own, or an enemy of the area that would fit.
  - Purple Shake: Link wakes up on the ground somewhere in sight of where he stood, 220 to 620 units away, with one heart
    (or with what he had, if that was less).
  - Wrong Hero and Fairy Cam change only the picture; Link still walks the way the stick points in it.
  - Two Buttons, the wheel and the court draw from one list of ten awful things. What goes on afterwards (jail, no sword,
    fire) ends by itself, and a choice that is left open when the effect ends is made for him.
  - Order in the Court counts the pots Link has broken in this play session, only while the court or Library Rules can be
    picked.
  - Tyrant, the owl and ghosts of Night Shift, Cross Blast's fire, Angry Cuccos' slingshot and Bonfire's sword are our own
    designs, named for what they do; the games they come from are only in the app's descriptions.
  - Dam Break, Aftershocks, New Room New Rules, Salt in the Wound and No Rest are meta effects: they are on the meta timer
    and never picked by the bar.
- Ninth-list choices made while building (Elijah can change any of them):
  - Kick Him While He's Down is named "Kick Him When He's Down": a name has room for 23 letters.
  - Chaos Generator and Kill Switch stand where Link can walk to and hit them; the machine takes five hits.
  - Auto-Renewal, Vending Machine and Winning Streak are over when their own time is: everything ends by itself again then.
  - Four Little Bars and Chaos Generator start effects that last 10 seconds at most, so that they come and go.
  - False Alarms: a bar takes 20 seconds at most while it lasts, or the real one would hardly ever come.
  - Moving Day carries off what is there: pots, signs, chests and enemies, then patches of the ground and walls (their
    textures, as he asked), then loose polygons, and Link last. All but what was broken is back when it ends.
  - Get Over Here and Gravity Gun pull and throw what `Pack_LiveEnemy` and the pot check allow: no bosses, no people.
  - Kaleidoscope mirrors the finished picture (`Pack_FrameBuffer`). Where a plugin can't read that back, it is six panes of
    colored glass that turn.
  - Map Only draws its paper map from the floor around Link: hills as strokes, trees, people, enemies as red crosses.
  - Hyrule Man draws one of eight headlines, and then Link really does it.
  - Don't Disturb Her: she cries somewhere in the area. Bombs, broken pots, the sword and running past make her angry.
  - Pong is played on a court laid over the ground around Link; when he is out, the other side has a point and he
    starts again in the middle. Nothing ends early.
  - Manual Breathing takes L away from the game's own use while it lasts (the minimap), and it can't be tried with
    Chaos Test Mode's picker open, which is on L too.
  - Detention never adds up to more than 45 seconds.
  - Tower of Plates: twelve plates. When all are broken it is over.
- Polish choices (2026-12-20, "make them as stated not simple"):
  - Trivia Time: 25 questions about both games; the answers are on C-left, C-down and C-right in a random order;
    everything waits while it is shown. Right: +50 rupees. Wrong, or the effect's time running out: after 1.5 s the
    game resets to the file select screen, as Get Out does (what wasn't saved is lost, unless
    Save Before a Reset is on).
  - Jumpscare stays a drawing (no ReDead model can be loaded everywhere), made much scarier: a white flash, a gaunt
    face that lunges and shakes, flickering red eyes, bloody tears, a gaping mouth with crooked teeth and torn bands
    across the screen.
  - None of the rebuilt effects has been played in a game yet: the parts on Link's head and hands, the sitting pose,
    FINISH HIM!'s halves, Victory Pose on the forms, Helicopter and Stop Motion are the likeliest to need a fix.
- Ideas for later: a Versus version where effects hit the rival (through the Sabotage Shop's path), a Twitch-style
  vote. A tenth list of 200 pitches (2026-12-28) waits for Elijah's marks.

## Adding an effect

Elijah's rule (2026-12-19): every new effect also goes on the Chaos page, with its switch and, if it lasts, its length.
The row in step 3 does that; the test fails without it.

1. Add `CHAOS_<NAME>` before `CHAOS_MAX` in `include/combo/chaos.h` and raise `CHAOS_MAX` by one (it is the number
   of effects, 844 now; the test checks it). Slots keep the effect in a u16 (0xffff, `CHAOS_NONE`, meaning none).
   `CHAOS_WORDS` and the settings file grow with it; the generator pads it the same way.
2. Add it to `kChaosEffects` in the module's `chaos.c` (`F_TIMED` or `F_SAFE`, `F_OOT`/`F_MM` for one game only,
   `F_META` if it changes the bar or the other effects: then it happens on the meta timer, its group on the page is
   `custom.chaos.meta`, and its work is in its part's `.meta`, which is asked about the bar, each new effect and each
   one that ends: `META_...` in `chaos_local.h`, as `Custom_Chaos_LoonyMeta/rules.c`; its name is only in `custom.ts`, step 3) and do its work in
   an effect pack: in a file of a pack (or a new file in a pack folder, with a `const ChaosPart` at its end that its entry
   file names in `CHAOS_PACK`): `.start`/`.end`/`.update` for a timed effect, `.fire` for one that happens once, and a
   `.canPick` rule if it can't always do something. Add its `PACK_OF(CHAOS_<NAME>, CHAOS_PACK_<PACK>)` line at the end of
   `Custom_Chaos/chaos_packs.h` (the test checks it lists every effect, in order, that a file's effects are in its
   folder's pack, and that each pack's effects are named in its files). Only an effect that must watch the game all
   the time goes in the module (`base.c`, `CHAOS_PACK_NONE`). For a new pack, raise `CHAOS_PACKS` in `chaos.h` and in
   `custom-chaos.ts`, add `CHAOS_PACK_<PACK>`, and make `src/common/ovl/actors/Custom_Chaos_<Name>/` with an entry
   file `<name lowercased>.c` with its `CHAOS_PACK(CHAOS_PACK_<PACK>, &kPart...)` (as `Custom_Chaos_Fun/fun.c`; to use
   what a family shares, as `Custom_Chaos_PlusSky/plussky.c`), then rerun cmake. A pack is at most what fits beside the
   module in MM's heap, and its file at most 32 KB (the generator stops if it's more); smaller is better, since several run
   at once: `python3 scripts/chaos-size.py mm`. A pack calls the shared helpers of `chaos_lib.h` and `chaos_3d.h` by name
   (anything else of the module's doesn't link). To draw, use the art kit and the 3D kit (`chaos-art.md`), never flat
   rectangles. An effect that only changes how something plays needs a sign: a row in its pack's `SignRow` table
   (`chaos-art.md`, Signs), so that it can be seen and not only read.
   A sound that goes on by itself (a fuse, wind, a quake, a warp's hum) is asked for each frame, as `SFX_LOOP(number)`
   (`chaos_lib.h`), for as long as it should last: the game's own way. Asked for once by its full number it would never
   stop. The test knows these numbers (`LOOPING_SOUNDS`).
   An enemy, a person or a thing that appears near Link goes where `Pack_Place` (at an angle and a distance, nearer if a wall
   or a drop is in between) or `Pack_Spot` (anywhere around him) says, never just at Link's position plus something: in
   a narrow room that is outside. `Pack_Rise` for what falls from above, `Pack_Land` for an enemy let go of; the height
   that `Pack_FloorAt` gives is -32000 where there is no ground, so look at it before using it.
   An actor can be in the lists before the game has set it up (`a->init` isn't NULL then): while its object loads, and for
   one frame whenever a spawner of a later category made it, as Stalchildren in Hyrule Field at night. Position, draw
   and health are there, its own data (a skeleton) isn't: what draws on an actor's own parts asks `!a->init` first
   (`Props_Near`).
   An effect about what Link shoots or throws skips what is marked `SHOT_MADE` in `SHOT_FLAGS(a)` (`Pack_Arrow` marks its arrows),
   and writes there that it has seen to one: remembered by its address, Link's next arrow would count as done, as it
   often gets the same. Spread Shot fired three only once that way.
   Say what it takes for itself, in `Custom_Chaos/claims.c`: each group whose thing it changes or can't do without
   ([Effects that can't run together](#effects-that-cant-run-together)), or a new group if it takes something no other did
   and one of the others should have been in it too. If it takes nothing, put it in `TAKES_NOTHING` in the test, which fails
   for an effect that is in neither. One that lifts or carries Link, or stops everything, starts only when `Pack_Free(link)`
   and calls `Pack_Hold()` in each frame that it goes on.
3. Add its row at the end of `CHAOS_EFFECTS` in `packages/core/src/settings/custom.ts`: its name (what the Chaos page
   and the game show: plain characters, 23 at most; "Navi" becomes "Tatl" in Majora's Mask), a group of the Chaos page (`custom.chaos.*`, or a new group in `CUSTOM_SECTIONS`),
   a description, a `hint` if its name doesn't say what to do (see Chaos Hints), and `length` (its default in seconds)
   exactly when it is `F_TIMED`. That adds its switch and length
   to the Chaos page, to the settings file and to the names file. `packages/logic/tests/custom/chaos.test.ts` checks
   the header, the module and the table agree.
4. Add it to the effect tables above and to the change log.

To take an effect out, undo the same four steps and lower the numbers after it in `chaos.h` by one, `CHAOS_MAX` too.
Settings saved with it still load: a setting that no longer exists is ignored.
