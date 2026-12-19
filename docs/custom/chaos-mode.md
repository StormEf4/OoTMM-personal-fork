# Chaos Mode

Custom > General > **Chaos Mode** (added 2026-12-19). Elijah asked for a chaos mode "using other chaos mods from other
games as inspiration". It plays like those mods: a bar at the top of the screen fills up, and each time it is full a
random effect hits Link. It is for one player and needs no multiplayer client; it works in both games and carries on
across game switches (effects that were running end at the switch).

## Inspirations

- **GTA V Chaos Mod** (gta5-mods.com, "Chaos Mod V"): the timer bar across the top of the screen, a new effect every
  30 seconds by default, timed effects listed on the right with a bar for the time they have left, effects that change
  the mod itself (here Chaos Overdrive and Double Trouble).
- **Super Mario 64 Chaos Edition**: random codes switched on and off while you play (controls, gravity, camera).
- **Ship of Harkinian** (the OoT PC port) Crowd Control effects: Link's size, gravity, wind, reversed controls, no HUD,
  random traps, enemies and rupees. The effect list here borrows most of its ideas and some numbers (wind speed, Link's
  scale for Giant/Tiny/Paper Link, when the size must go back to normal).

## Settings

| Setting | Key | Default | What it does |
| --- | --- | --- | --- |
| Chaos Mode | `chaosMode` | off | Turns it on. The card's title toggle |
| Chaos Interval (seconds) | `chaosInterval` | 30 s (5 to 600) | How long the bar takes to fill |
| Chaos Effect Duration (seconds) | `chaosDuration` | 45 s (5 to 600) | How long a timed effect lasts |
| Chaos Effects | `chaosEffects` | All | Which effects can be picked (all, none, a list, or random like other sets) |

The settings are in `packages/core/src/settings/custom.ts` (section `custom.general.chaos`). They are in the spoiler
log's settings like other customs (the Effects set prints as `[object Object]` there, as the Sabotage Shop's set does).
The generator (`lib/combo/randomizer/custom-chaos.ts`) writes them to the payload symbol `CHAOS_CONFIG`
(`ChaosConfig` in `include/combo/chaos.h`: u16 interval, u16 duration, two u32 effect masks).

## How it plays

- The bar only runs while Link is free: not paused, no cutscene, no text box, no scene change, no game over, not dying.
  Timed effects count down on the same clock, so a long text box doesn't eat them.
- Up to 8 effects at once; the list shows the newest 6 (yellow for their first second). An effect that happens once
  stays listed for 3 seconds (blue).
- Effects that change the same thing (stick, gravity, size, lights, field of view, camera roll) don't stack: picking one
  ends the other. An effect that is already running is not picked again.
- Effects that need Link to be free (bombs, enemies, rupees, heal, Ouch!) wait for the moment the Sabotage Shop also
  waits for (`Item_SafeToReceive`, not climbing or talking). Traps use the game's trap queue, which waits too.
- An effect that can't do anything is not picked: Anti-Magic without magic, Rupee Tax under 4 rupees, Full Heal at full
  health, Ouch! at 1 heart or less.

### Effects (36)

Timed (last the Chaos Effect Duration):

| Effect | What it does |
| --- | --- |
| Reverse Controls | Stick up is down, left is right |
| Mirror Controls | Stick left is right |
| Drunk Controls | The stick drifts around its direction |
| No B Button | B does nothing |
| No Z-Targeting | Z does nothing |
| Phantom Buttons | A, B, R or Z gets pressed every 1 to 2.5 s |
| Moon Gravity | Falls 65% slower |
| Heavy Gravity | Falls 2.5 times faster |
| Gale Force Winds | Wind pushes Link, changing direction every 4 s |
| Giant Link / Tiny Link / Paper Link | Link 2 times bigger / 0.4 times / flat. Normal size on ladders, in cutscenes and crawlspaces, and never while the Giant's Mask or a form has its own size |
| Invincible | No damage (no blinking) |
| Disco Fever | The lights cycle through colors |
| Lights Out | Very dark |
| Pea Soup Fog | Thick fog |
| Fisheye / Tunnel Vision | Very wide / very narrow camera |
| Upside Down | The camera turns over |
| Drunk Camera | The camera sways and zooms |
| No HUD | Hearts, buttons, map and magic hidden |
| Hey! Listen! | Navi calls every few seconds (Tatl's chime in MM) |
| Low Health Panic | The low health beep, nonstop |
| Chaos Overdrive | The bar fills 3 times faster |

Once:

| Effect | What it does |
| --- | --- |
| Ice Trap, Shocking!, On Fire!, Knockback, Anti-Magic | The trap of that name (the fork's trap queue) |
| Bomb Rain | 5 bombs fall around Link |
| Ambush! | 3 Keese around Link or a Wallmaster, like the Sabotage Shop's; a Bomb Rain when neither can appear (cleared rooms, no enemy soul, most of MM where their models aren't loaded) |
| Rupee Rain | 12 rupees fall around Link |
| Rupee Tax | Lose a quarter of your rupees |
| Full Heal | Hearts back to full |
| Ouch! | Lose 1.5 hearts (never below a quarter heart) and get knocked back |
| Double Trouble | Two effects at once |

## How it is built

- **Payload** (stays tiny, about 160 bytes in each game): `src/common/chaos.c` holds `gChaosConfig` and
  `Chaos_PreDraw`, which calls the module between a frame's update and its drawing:
  - OoT: `PATCH_CALL(0x8009caf0, Chaos_PlayDraw)`: the call from `Play_Main` (0x8009cac8) to `Play_Draw` (0x8009c0a8,
    added to `src/link_oot.in`). `Play_Update` runs just before.
  - MM: one line in `Play_DrawMainWrapper` (`src/mm/play/play.c`, upstream file), after `Picto_PrepareDraw()`. In MM
    the HUD is not drawn while the Pictograph Box is taking a picture.
- **Versus module** (`src/common/ovl/actors/Custom_Pranks/chaos.c`): everything else. `Versus_Update` calls
  `Chaos_Update` every frame (from `Pranks_Update`, before `Play_Main`), `PranksApi.chaosDraw` is `Chaos_Draw`.
  `src/common/pranks.c` loads the module when Chaos Mode is on (also when pranks or the shop are on).
- **Controls**: the stick and buttons are changed in `play->state.input[0]` (cur, press, rel) before the game reads
  them.
- **Gravity**: only while Link is in the air and not hanging, climbing, swimming or riding: adds or takes back part of
  `actor.gravity` to `velocity.y` each frame (the game sets gravity only when an action starts).
- **Size**: `actor.scale`, written only if Link's scale is normal (0.01) or ours, so the Giant's Mask and the forms keep
  theirs; set back to 0.01 when the effect ends.
- **Lights and fog**: the environment's adjustment colors (OoT `envCtx.adjAmbientColor`, `adjLight1Color`,
  `adjFogColor`, `adjFogNear`; MM `envCtx.adjLightSettings`), saved when the effect starts and put back when it ends.
  The game sets them to zero on every scene change, so a scene change just restarts from there.
- **Camera**: `play->view.fovy` and `play->view.up`, changed after `Camera_Update` wrote them and before `Play_Draw`
  builds the view, and put back the next frame if nothing else wrote them (so the game never sees our values). Roll
  turns `up` around the eye-to-target line.
- **No HUD**: the interface alphas (`interfaceCtx`), set to 0 each frame.
- **Invincible**: a negative `invincibilityTimer` (no damage, no blinking).
- **Timer and list on screen**: drawn into `POLY_OPA` with `Gfx_Open`/`Gfx_Close` and called from `OVERLAY` (as
  `multi_pos.c` does), because OoT's overlay buffer is small. Uses the fork's `FontCustom` text.

## Checked

- Both games build with the app's compiler (`scripts/cloud-toolchain.sh`, `NODE_ENV=production`). MM payload 5,096
  bytes free (160 less), OoT 177,776. The module grew from about 12 KB to about 21 KB; it is loaded into the fork's
  heap only when one of its features is on.
- Seeds with the ROMs: all effects (interval 20, duration 40) and a list of 3 effects with Pranks and the Sabotage Shop;
  `CHAOS_CONFIG` holds the right values in both games' payloads and the OoT hook is in place.
- The update and pick code compiled natively with sanitizers (stubbed game structs) and run 36,000 frames in 4 setups
  with pauses, cutscenes, text boxes and scene changes: no errors, no effect twice, one per group, camera values in
  range, health never below a quarter heart, everything back to normal after each effect.
- `packages/logic/tests/custom/chaos.test.ts`: the header, the app's list and the generator's list match.
- **Not played in game.** MM uses the same player and interface fields under its own names; Link's size with MM forms,
  the HUD alphas and the camera roll in MM are the parts most likely to need a fix after a first play.

## Known limits and ideas

- A reset or a game switch ends every effect (the module state is not saved).
- Bomb Rain and Ambush! spawn regular actors: rooms with many actors may spawn fewer.
- Ideas for later: a Versus version where effects hit the rival (through the Sabotage Shop's path), a Twitch-style vote,
  more effects (one-hit KO, invisible Link, slippery floors, random bonks, cucco storm).

## Adding an effect

1. Add `CHAOS_<NAME>` before `CHAOS_MAX` in `include/combo/chaos.h` (at most 64).
2. Add it to `kEffects` in the module's `chaos.c` (name, `F_TIMED` or `F_SAFE`, group) and do its work: timed effects
   in the functions `Chaos_Update` and `Chaos_Draw` call for running effects (`Chaos_Controls`, `Chaos_Physics`,
   `Chaos_Sounds`, `Chaos_EnvApply`, `Chaos_SizeApply`, `Chaos_View`...) and their undo in `Chaos_End`; once effects in
   `Chaos_Fire`, and any "can't do anything now" rule in `Chaos_CanPick`.
3. Add it, same order, to `CHAOS_EFFECTS` in `lib/combo/randomizer/custom-chaos.ts` and to the `chaosEffects` values
   in `custom.ts`. The test checks the three lists match.
