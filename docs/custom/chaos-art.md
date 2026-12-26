# How Chaos Mode draws

Since 2026-12-22 ("improve all visuals of the custom effects and things added they are far too simple and poor looking") every
effect draws with one shared art kit instead of flat rectangles and the debug font. The kit is in the Chaos module, once, and
the packs call it by name (see `chaos-mode.md`, How it is built). Declarations: `Custom_Chaos/chaos_lib.h`
(2D) and `chaos_3d.h` (3D).

## On the screen: `Custom_Chaos/art.c`

- **Letters**: the game's own message font, read from the ROM a letter at a time and kept in 64 slots (the test
  menu alone takes about 50). `Art_Text(dl, x, y,
  str, rgba, size, style)` takes any size and `ART_SHADOW`, `ART_OUTLINE`, `ART_SHINE` (a light to deep ramp down the
  letters) or `ART_TITLE` (outline and shine: big titles); `ART_DARK_INK` for dark letters on light. `ART_A`, `ART_CUP`...
  in a string are the game's button icons. `Art_Center`, `Art_Bubble` (a speech bubble) and `Art_Banner` (a ribbon across
  the screen) are ready-made. `Pack_TextCentered` and the like draw with it too.
- **Boxes**: `Art_Panel` (rounded, a ramp, a border): a soft shadow, a rim lit from above, a light along its top and a sheen
  on its upper half. From 84 by 40 it is set in its rim, a dark groove between; dark ones 60 high also get ornate corners.
  Every box of every effect is one of these, so a change here changes them all. A box at the left of the screen (36 high or
  more) folds the names of the effect list beside it down to their icons for as long as it is there (`Art_UnderBox`).
- **Shapes**: `Art_Bar`, `Art_Gradient`, `Art_Circle`,
  `Art_Oval`, `Art_Ring`, `Art_Line` (solid colors: its dots overlap), `Art_Triangle`. All have smooth edges: discs and rings
  are the top left quarter of the shape, mirrored: 32x32, and from 28 pixels of radius 64x64.
- **Soft things**: `Art_Glow`, `Art_Icon` (sparkle, smoke, note, bubble, flame), `Art_Vignette` (the edges darkened or
  colored), `Art_Spot` (all dark but an oval).
- **Badges**: `Art_Badge`, four little shaded pictures times a color: heart, rupee, star, skull.
- **Glyphs**: `Art_Glyph(dl, GLYPH_*, cx, cy, r, color)`, sixteen little signs of one color, four to a picture: what kind of
  effect it is (the coin before a name in the list and the test menu), a check, a box's corner.
- **What flows**: `Art_Flow` draws one of the textures that repeat (`ART_LIQUID`, `ART_STREAM`, `ART_CELLS`) over a rectangle,
  from any spot in it: move it each frame, as the timer bar does.
- **Drawings as data**: a table of `ArtPiece` (ovals, panels, triangles..., `ART_MIRROR` for both sides) drawn with
  `Art_Pieces(dl, table, ARRAY_COUNT(table), cx, cy, k)`. A dozen bytes a shape, where code took fifty: use it for anything
  of more than three or four shapes.
- **Textures**: nothing is made in memory ahead of time. The pictures (soft shapes, badges, the discs) are one 12 KB file,
  `packages/generator/data/static/chaos_art.bin`, drawn by `python3 scripts/chaos-art.py` and put in the ROM with the custom
  files (`CHAOS_ART_VROM`). `Art_Pic` reads one the first time it is drawn, into one of 12 small slots (512 bytes) or
  2 big ones (2 KB), in the place of the one not drawn for the longest time. A ring depends on its thickness, so its quarter
  is computed instead, into the same slots. When every slot was drawn in the last two frames the new picture is left out for
  that frame: `Art_Texture` can return NULL. To add a picture: a drawing in `chaos-art.py`, and its `ART_*` in `chaos_lib.h`.
- **State**: the kit remembers what it set last (combiner, color, texture) and skips setting it again, as long as nothing
  else wrote to the display list since. So mixing in raw `gDP` commands is safe, and costs one setup.

Where the game's HUD is (320x240), to keep clear of: hearts and magic x 24-78, y 18-48; B, A and C x 160-312, y 17-70;
the D-pad items x 272-290, y 70-95; rupees and keys x 28-70, y 205-222; OoT's minimap x 205-300, y 155-220; MM's clock
x 115-205, y 175-225. The effect list is at x 6 from y 56 (22 a line), the timer bar at the top
(y 2-10, its medal down to 17), the test mode's "Started" note at the bottom left (y 222-238).

**Scenes that cover the screen** (a commercial, a fake crash, To Be Continued...) call `Pack_FullScreen(play)` from `preDraw`:
the game's HUD, OoT's D-pad items (`gChaosInfo.hudHidden`, read in `src/oot/play/play.c`), the timer bar and the effect list
aren't drawn that frame. `Pack_FullScreen(NULL)` from `drawHud` hides only the bar and the list. `Pack_HideHud` hides only the
game's HUD. All of them last one frame and are undone by the module after the drawing, so nothing stays hidden when an effect
ends early.

## In the world: the 3D kit, `Custom_Chaos/k3.c` (`chaos_3d.inc`)

- Shapes (box, ball, star) are lit by the scene's own light, with rounded
  shading. `K3_Begin(play, xlu)`, then `K3_Part(shape, &frame, x, y, z, w, h, d, rgba)` (sizes are whole widths) or
  `K3_PartR` with a turn; `K3_Glow(1)` for things that give light (lasers, eyes, flames). Far away, round shapes use a
  version with fewer sides.
- `scripts/chaos-shapes.py` writes `chaos_3d_shapes.inc` (vertices, normals and triangle lists). Change shapes there and run
  it again: `python3 scripts/chaos-shapes.py`.
- `K3_Halo(&pos, size, rgba)`: a soft light around something, facing the camera (after `K3_Begin(play, 1)`). Use it for what
  glows, never a see-through ball: its edge shows.
- A part's `drawWorld` hook only runs while its `wantsLink` says it has something to draw. Drawing with it costs nothing
  the rest of the time. Without a `wantsLink` it runs whenever the pack is loaded: right for a pack that is loaded for
  one of its few effects, which nearly all draw in the world (the Wild ones). An effect that is drawn but not named in
  the `wantsLink` of its part doesn't show at all.

**Models** (`K3_Model(K3M_..., &frame, rgba)`, `K3_ModelR` to place, turn, size or mirror it): anything that is more than two
or three shapes. 128 of them, sculpted by `scripts/chaos-models.py` with the tools of `scripts/chaos_mesh.py`: turned
(`lathe`), drawn along a line (`loft`, `tube`), cut from an outline (`plate`), lumps (`blob`), then joined, mirrored and bent.

- Each is one smooth mesh with little textures (feathers, wood, cardboard, brushed metal...: 32x32, one shade each, between
  two colors of the material) and polished metal: `shine`, a picture of what is around it, which slides over it as the camera
  moves (`gSPLookAt`).
- `python3 scripts/chaos-models.py` writes `packages/generator/data/static/chaos_models.bin` (1.17 MB; in the ROM
  each is a compressed file of its own, `CHAOS_MODEL_VROM(model)`, 567 KB in all) and the list `Custom_Chaos/chaos_models.h`. `python3 scripts/chaos-models.py out.png bomb hen`
  draws those models from four sides without building anything.
- To add one: a function that returns its `Mesh`, its docstring its comment in the header, at the end of `MODELS`. World
  units, facing +z, up +y; on Link's head, `to_head`. `Mat(None, ...)` leaves the color to the call. Keep it to 2-12 KB and
  under about 700 triangles.
- In the game a model is read from the ROM the first time it is drawn and given back 2 seconds after the last (sooner when
  a pack needs the room), at most 12 at once. Without memory for it, a plain ball of its size and color is drawn.
- Where: in OoT in the fork's heap. In MM that one is too small for a pack and a big model (up to 30 KB) at once, so there
  models are read into the game's own memory (`GameArena_MallocR`), which has 580 to 880 KB unused in every place looked
  at; 192 KB (`MODEL_GAME_RESERVE` in `chaos_3d.inc`) are always left to the game, and past that the fork's heap is tried.
  That memory starts over with each place loaded: `gChaosInfo.places` counts them (`hookPlay_Init`), and
  `K3_ModelsPlace` forgets the models of the last one.
- New things are designs of our own, also when the effect is borrowed from another game.
- **On the picture's glass** (a fly on the screen, a windshield wiper, fish before the camera): `Wild_Glass` in
  `Custom_Chaos_Brawl/wild_local.h` gives the frame of a point of the picture just before the camera, so that a model
  sits there. In MM the clock is in the bottom middle: `LOW(y)` moves what is drawn there above it.

**Instead of Link**: `ChaosBase_HideLink()` in `preDraw` leaves him out of this picture (Golf Link, Paper Plane), while
`drawWorld` still runs. `ChaosBase_LinkLimb(limb, &dList, pos)` is what the game last drew for a limb of his, with the
sword, the shield and the sheath he has, and his hips as low as his body needs them (his animations are made for the
adult): for a second Link (`Wild_DrawLink`: Double Vision, Everyone Is Link, Two-Headed Link).

**Another camera while he aims**: in first person the game sets its own view again once Link is drawn. An effect that has
to win clears `view->unk_124` (OoT) or `view->unk164` (MM) after it changed the view (Arrow Cam).

**On Link's head**: `Pack_HeadFrame` (`chaos_pack.h`) gives a frame on his head: +x out of his face, -y up, z across.
Measured on his head's model in both games (the same face): chin's tip 830 forward and 96 below, mouth 680 forward at 0,
under the nose 720 at 100 up, the nose's tip 830 at 165 up, eyes 700 forward at 300 up and 150 to each side, brow 430 up,
hair up to 930 and hat to 1,200; the face is 240 to each side at the mouth and 370 at the eyes. (The numbers used until
2026-12-22 were about 280 too high: the mustache was on his eyes.) The adult's head is about 1.15 times as big, which the
frame already does. It returns 0 on transformation bodies.

## Signs: what shows an effect that only changes how things play (`Custom_Chaos/signs.c`)

An effect like Heavy Gravity, Ice Floors or No B Button used to show nothing but its name. Now each has a sign, asked for
from the pack's **update**, every frame, and drawn by the module after Link. Nothing to end or put back: an effect that stops
asking has no sign. At most 12 at once.

- **As data**, for a sign that never changes: a table of `SignRow` (`{ effect, kind, size, velocity, dark, light }`) and one
  `Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns))` at the top of the update. This is what most use. Several rows may name
  the same effect.
- **By hand**, when it depends on something: `Pack_Sign(actor or NULL for Link, kind, size, yaw, dark, light)`,
  `Pack_SignAt(&pos, ...)`, `SIGN_ENEMIES | kind` in a table's row (on the enemies around, as big as each is),
  `Pack_SignAir(picture, how many, vx, vy, vz, color)`, `Pack_SignButtons(B_BUTTON | L_CBUTTONS...)`.

| Kind | What it is | Used by |
| --- | --- | --- |
| `SIGN_POOL` | Ground of another kind in cells, following its slope | lava, ice, cracks |
| `SIGN_LIQUID` | The same, wet and slowly moving | soap, glue |
| `SIGN_WHIRL` | Turning around him | Whirlpool |
| `SIGN_WAVE` | A ring going out again and again (size < 0: coming in) | Repulsor, Enemy Magnet, Use the Force |
| `SIGN_ARROWS` | Arrows over the ground toward yaw | Conveyor Belt, Autopilot |
| `SIGN_HAND` | A hand's shadow that closes (`dark`'s last byte) | Shadow Hand |
| `SIGN_GLOW` | Light rising around someone | Invincible, Double Damage, Riot |
| `SIGN_STONES` | Stones floating up | Moon Gravity |
| `SIGN_LIGHT` | A soft ball of light at a place | Bodyguard Fairy |
| `SIGN_STRIP`, `SIGN_STREAKS` | Where he just was, on the ground or through the air | Super Speed, Bullet Time |
| `SIGN_AIR + picture` | Many small things around him, all going one way: `AIR_STREAK`, tumbling `AIR_LEAF`, `AIR_FEATHER` and `AIR_FLAKE` (rust), `AIR_SNOW` (farther around, swaying), `ART_SPARK`..., `ART_TEXTURES + ART_HEART`... | Gale Force, Featherweight, Rusty Sword, Snow, Golden Hour |
| `SIGN_BUTTONS` | A red cross over the game's own buttons | No B Button, No Items |

Where each streak or stone is follows from the frame count and its number, so no memory is kept for them. The ground's
colors follow the place's light (dark at night); light doesn't. What flies in front of the camera fades out.

**Once**: `Pack_Burst(&pos, PART_*, how many, speed, color)` for a puff of sparks, hearts, rupees, smoke..., and
`Pack_Note(play, "Nope!", color)` for a word over Link's head when an effect just did something to him (23 letters at most).
The kit goes on drawing them after the last pack is gone.

**Words**: an effect's `hint` (`custom.ts`) is shown next to its name, see `chaos-mode.md`.

## Cameras: `Pack_Camera`

An effect that puts the camera somewhere (`view->eye` in `preDraw`) ends with `Pack_Camera(play, &view->at, &view->eye,
swing)`: it brings the eye in front of the walls between it and what it looks at, never into or behind one, and comes closer
at a corner that would hide half of Link. With `swing` it may also go around to a side with more room: right for a cut, wrong
for a camera that stays (it would jump).

## Filters over the whole picture: `Pack_Mono`

`Pack_Mono(0xc0a070ff, gain)` from an effect's `preDraw` shows that frame in shades of one color: Sepia, Night Vision, Black
and White, Film Noir, Heat Vision, Game Boy, Gigachad... The color's alpha is how much of the filter there is, `gain` (up to 127)
how much brighter it makes the dark parts. It is drawn before the HUD (`ChaosBase_DrawUnder` in `Custom_Chaos/base.c`), from the
frame buffer read back as a texture.

Never the game's own filter (`gVisMonoColor`, `VisMono`): emulators only follow it in a ROM that has one of the two games'
names. This one has neither, and there the game's filter turns the world white (GLideN64) or black.

Some emulator plugins keep the picture on the PC only, and the frame buffer stays empty. Two pixels in its corner tell
(`Base_CanRead`): where it can't be read, the filter is a see-through tint, and the blurs are a haze.

## Meshes of an effect's own: `Custom_Chaos/chaos_mesh.inc`

What the 3D kit's shapes can't do (smooth fades across a surface) is a mesh
with its own vertices, made each frame, their color and alpha the only
shading. A pack includes the file after `#define MESH_WORLD 1` (in the world,
from `drawWorld`: `Mesh_Begin`, `Mesh_Vtx`, `Mesh_Quads`, `Mesh_End`) or
`MESH_HUD 1` (on the screen, last of all: `Mesh_Screen`, ...,
`Mesh_ScreenEnd`). Up to 32 vertices a load, and at most about 6 KB of them a
frame. Used by the aurora, the eclipse and the ghosts
(`Custom_Chaos_PlusSky/sky.c`), the Black Hole (`Custom_Chaos_BasicCrowd`),
Enemy Shields (`Custom_Chaos_Brawl/foes.c`), and on the screen by Shattered
Screen and Blink (`Custom_Chaos_BasicScreen`).

- **In the sky** (`Sky_MeshBegin` in `sky.c`): drawn around the camera at the
  depth buffer's far end (`G_ZS_PRIM`), so that everything in the world hides
  it and no far plane cuts it. Only where the scene has a sky (`Sky_Outdoors`).
- Columns stand at fixed angles of the world, only those in view are made;
  their waves are whole numbers of turns around the circle, so that nothing
  jumps when the camera turns.
- The game's lens flare whitens the whole screen wherever the sun is, also
  behind a drawn sky: `Sky_HideSun` moves `envCtx.sunPos` behind the camera
  after the sky is drawn, and the next update puts it back.

## Room to draw in: `Custom_Chaos/room.c`

A game whose display lists are full sends no picture that frame, and none
until there is room again: the picture stands still while the game goes on.
Nothing crashes, so a run that only looks for a freeze doesn't see it. It
happened: Ocarina of Time's opaque list, where vertices and matrices go too,
has about 30 KB free in Kokiri Forest (Majora's Mask: 86 KB), the test menu
takes 24 KB, and Shattered Screen's first hit was more than what was left.

- **Ocarina of Time**: Chaos Mode draws in memory of its own, two buffers of
  112 KB (96 opaque, 16 see-through) in the fork's heap. Between `Room_Begin`
  and `Room_End` (`chaos.c`, `base.c`) the game's two lists are those buffers,
  so packs draw as always; at the end the game's lists come back with a call
  to what was drawn. Link himself and the enemies are drawn in the game's own.
- **Both games**: before each pack draws, `Room_Has` checks that enough is
  left for what comes after it. A pack without room is left out of that
  frame. The Basic pack's screen effects check for themselves
  (`SCREEN_ROOM`), as they are the last. While the test menu is open, its
  24 KB are kept free, so that it always shows.
- What one effect takes in Ocarina of Time, with the list (all 534 measured):
  most under 10 KB; the most are Fake Crash (22 KB), Snow (17), Are You Sure?
  and Shattered Screen (16). Keep a new one under 16 KB.
- To check: `gameplayFrames` must not run ahead of the pictures sent, and the
  least left of each list (`end - append` in `GraphicsContext`) is what counts,
  also with the menu open and with several effects running.

## Checking how something looks

Nothing here can be judged from the code: take screenshots. In the emulator plugins that run without a graphics card, Rice
draws soft edges with a dark fringe and thin bars too thick; `glide64mk2` is close to a real console. Chaos Test Mode
(hold L) runs any effect at once.
