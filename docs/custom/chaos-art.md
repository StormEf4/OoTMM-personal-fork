# How Chaos Mode draws

Since 2026-12-22 ("improve all visuals of the custom effects and things added they are far too simple and poor looking") every
effect draws with one shared art kit instead of flat rectangles and the debug font. The kit is in the Chaos module, once, and
the packs call it by name (see `chaos-mode.md`, How it is built). Declarations: `Custom_Chaos/chaos_lib.h`
(2D) and `chaos_3d.h` (3D).

## On the screen: `Custom_Chaos/art.c`

- **Letters**: the game's own message font, read from the ROM a letter at a time, made twice as fine (`Art_Sharpen`: 32x32,
  its edges found again between the dots) and kept in 64 slots (the test menu alone takes about 50). `Art_Text(dl, x, y,
  str, rgba, size, style)` takes any size and `ART_SHADOW`, `ART_OUTLINE`, `ART_SHINE` (a light to deep ramp down the
  letters) or `ART_TITLE` (outline and shine: big titles); `ART_DARK_INK` for dark letters on light. `ART_A`, `ART_CUP`...
  in a string are the controller's buttons: from size 11 on a real one (`Art_Button`: its ring, its light, its letter), under
  that the game's icon. `Art_Mark` puts a word's middle at a point. `Art_Center`, `Art_Bubble` (a speech bubble) and `Art_Banner` (a ribbon across
  the screen) are ready-made. `Pack_TextCentered` and the like draw with it too.
- **Boxes**: `Art_Panel` (rounded, a ramp, a border): a soft shadow, a rim lit from above, a light along its top and a sheen
  on its upper half. From 84 by 40 it is set in its rim, a dark groove between; dark ones 60 high also get ornate corners.
  Every box of every effect is one of these, so a change here changes them all. A box at the left of the screen (36 high or
  more) folds the names of the effect list beside it down to their icons for as long as it is there (`Art_UnderBox`).
- **Boxes made of something**: `Art_Board(dl, ART_WOOD, ...)`: planks, `ART_PAPER`, `ART_STEEL` (brushed) or `ART_WEAVE` (cloth) on a
  panel. A sign is wood, a note paper, a machine's front steel: a plain dark panel only where nothing fits. `Art_Screw` at its corners,
  `Art_Lamp` (lit or dark, its light around it) where something is on or off.
- **Shapes**: `Art_Bar`, `Art_Gradient`, `Art_Circle`,
  `Art_Oval`, `Art_Ring`, `Art_Line` (solid colors: its dots overlap), `Art_Triangle`, `Art_Taper` (straight sides, wider at one
  end, leaning if asked: a roof, a bottle's shoulder, a light over a card, a bubble's tail). All have smooth edges: discs and rings
  are the top left quarter of the shape, mirrored: 32x32, and from 28 pixels of radius 64x64.
- **Soft things**: `Art_Glow`, `Art_GlowWide` (a shadow under something, a light along an edge), `Art_Icon` (sparkle, smoke, note, bubble, flame), `Art_Vignette` (the edges darkened or
  colored), `Art_Spot` (all dark but an oval with a
  clean edge: a peephole, a lens), `Art_Dark` (the same as light has it, darker and darker outward: lamps, flashlights).
- **Badges**: `Art_Badge`, fourteen shaded pictures times a color, with their own shine over it: heart, rupee, star, skull, ball, coin,
  knob, bomb, bolt, lock, crown, bell, meat, clock (`ART_HEART`...). 48x48 in two layers: light and shade times the color, then the shine
  in white, which so stays white on any color. `Art_BadgeWide` turns one (a coin flipping). In the world, as `PART_HEART`, `PART_RUPEE` and signs,
  they are drawn with the color as the primitive one: with the vertices' color alone they come out white.
- **Glyphs**: `Art_Glyph(dl, GLYPH_*, cx, cy, r, color)`, sixteen little signs of one color, four to a picture: what kind of
  effect it is (the coin before a name in the list and the test menu), a check, a box's corner.
- **What flows**: `Art_Flow` draws one of the textures that repeat (`ART_LIQUID`, `ART_STREAM`, `ART_CELLS`) over a rectangle,
  from any spot in it: move it each frame, as the timer bar does.
- **Drawings as data**: a table of `ArtPiece` (ovals, panels, triangles, tapers, badges as `ART_SHADED + ART_HEART`, soft things as
  `ART_SOFT + ART_GLOW`, wood and the like as `ART_SOFT + ART_WOOD`, `ART_MIRROR` for both sides) drawn with
  `Art_Pieces(dl, table, ARRAY_COUNT(table), cx, cy, k)`. A dozen bytes a shape, where code took fifty: use it for anything
  of more than three or four shapes. Whole numbers only: draw it larger than it is and give `k` under 1 for finer places.
- **What makes a drawing look made, not put together** (2026-12-29, all of them gone over again): light from above left on everything, a
  darker shade of the same color at its lower edge (`Art_Shade`), never black; a soft shadow under it where it stands (`Art_GlowWide`); one shine;
  a rim between it and what is behind; no two colors at full strength beside each other; words centered by `Art_Mark`, not by eye.
- **Textures**: nothing is made in memory ahead of time. The pictures (soft shapes, badges, the discs) are one 55 KB file,
  `packages/generator/data/static/chaos_art.bin`, drawn by `python3 scripts/chaos-art.py` and put in the ROM with the custom
  files (`CHAOS_ART_VROM`). `Art_Pic` reads one the first time it is drawn, into one of 20 small slots (512 bytes) or
  5 big ones (2.6 KB: the badges, the big disc, a ring), in the place of the one not drawn for the longest time. A ring depends on its thickness, so its quarter
  is computed instead, into the same slots. When every slot was drawn in the last two frames the new picture is left out for
  that frame: `Art_Texture` can return NULL. In Majora's Mask these slots and the letters' are in the game's own memory, like the
  models (`Art_Textures`), so a new place reads them again. To add a picture: a drawing in `chaos-art.py`, and its `ART_*` in `chaos_lib.h`.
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
  glows, never a see-through ball: its edge shows. On the ground or close to it: `K3_LowHalo`, or the ground cuts its lower
  half off in a straight line (it is drawn a little nearer to the camera, and that much smaller). The same for a flat puff
  of your own: `K3_OffGround`.
- **Beams and lightning** (after `K3_Begin(play, 1)` too): `K3_Ray(&a, &b, wide, rgba)`, `K3_Ribbon(points, count, wideFrom,
  wideTo, rgba)` through up to 14 points (a chain of light, a trail, a curtain), `K3_Bolt(&a, &b, wide, rgba, seed)`:
  jagged, with branches and lit air around it, the same for the same seed (keep one for two or three frames). They are
  bands that face the camera with the soft light texture drawn out along them: soft at the sides and ends, white in the
  middle, added to what is behind. About half of `wide` is seen. `K3_Beam` is a box: for ropes, strings and sticks, not
  for light. In the Wild and Zany packs: `Wild_Strike` (lightning from the sky onto a place) and `Wild_LightCone` (a lamp's
  light down to a round spot; put the lamp behind the spot as the camera sees it, not between them).
- `K3_Pool(&pos, size, rgba)`: a soft round of a color flat on the ground: a laser's spot, a curse, light under a fire.
  Soft things drawn right after each other share their texture (6 commands each instead of 30): draw halos, pools and ribbons
  together, not each between two models.
- What is in the world is drawn there, not on the screen at the place it projects to: flat drawings of a crate, stars around
  a head or a shield don't turn, don't go behind anything, and cover Link. The screen is for signs, bars and lenses.
- `K3_Shadow(&pos, size, alpha)`: the same softness, dark and flat on the ground: under what hangs or falls, a hole's rim,
  scorched grass (also after `K3_Begin(play, 1)`). The Zany packs call it as `Zany_Shadow`.
- A part's `drawWorld` hook only runs while its `wantsLink` says it has something to draw. Drawing with it costs nothing
  the rest of the time. Without a `wantsLink` it runs whenever the pack is loaded: right for a pack that is loaded for
  one of its few effects, which nearly all draw in the world (the Wild and Zany ones). An effect that is drawn but not named in
  the `wantsLink` of its part doesn't show at all.

**Models** (`K3_Model(K3M_..., &frame, rgba)`, `K3_ModelR` to place, turn, size or mirror it): anything that is more than two
or three shapes. 411 of them, sculpted by `scripts/chaos-models.py` with the tools of `scripts/chaos_mesh.py`: turned
(`lathe`), drawn along a line (`loft`, `tube`), cut from an outline (`plate`), lumps (`blob`), then joined, mirrored and bent.

- Each is one smooth mesh with textures (feathers, wood, cardboard, brushed metal...: one shade each, between
  two colors of the material; 64x64 with `@big` before its function, 32x32 without) and polished things: `shine`, a picture of what is around it,
  which slides over it as the camera moves (`gSPLookAt`). There are two (`Mat(env=...)`): `shine`, a window and the sky, for paint, plastic and
  glass, and `metal`, a bright horizon over dark ground. A plain color without either gets a faint one by itself (`sheen`). Not on big flat faces: there all of it reflects one spot, often the darkest, and the face looks black.
- `python3 scripts/chaos-models.py` writes `packages/generator/data/static/chaos_models.bin` (913
  KB, in the ROM as it is: a row for each model, the textures, then each model packed; 5.3 MB in the game's memory if
  all were there) and the list `Custom_Chaos/chaos_models.h`. `python3 scripts/chaos-models.py out.png bomb hen`
  draws those models from four sides without building anything. What a model is stored as: `scripts/chaos_pack.py` and
  `Custom_Chaos_Reader/model.c`, one the other's mirror; why: `code-space.md`.
- **Rounder and shaded by the script** (`rounded` and `shaded` in `chaos_mesh.py`), so a model's function doesn't need to:
  - The edges that cut the most off a curved surface are split, their new corner on the curve that the shading already shows.
    Up to 1.9 times the triangles, or 900; the names in `MANY` are drawn by the dozen and get a fifth more at most.
  - Where parts meet, under a chin, in a fold, inside a pot: less light, measured by looking out from each corner in 128
    directions. It is kept as a shorter normal: the N64 multiplies the light by the normal as it is, so it is darker there at
    no cost at all. (A vertex' alpha would be the usual place, but the fog uses it.) `shine` and `glow` are left alone.
- **Surfaces**: `fur`, `feather` (scales too), `hair`, `stone`, `lava` (its cracks lit), `leaves`, `veins`, `wood`, `clay`,
  `leather`, `cloth`, `worn` metal, `card`, `ripples` (water), `panes` (an insect's wing), `ridges`, `stripe`, `bands`,
  `ramp` (light above, dark below). A material with a `shine` doesn't show its `tex`: a cat is fur, not polished.
  There is room for 127 small ones in all, a big one counts as four, and 116 are taken: a new surface is small, or replaces one.
- A model can't have the name of a surface (`stamp`, `card`...): both are functions of the same file, and the later one wins.
- Helpers for things that come back: `chipped` (a broken rock: a ball that flat pieces were cut off), `eyeball` and `pupil`
  (a round on a ball, not a ball stuck through another: that edge is jagged), `wing` (an insect's), `fire_shell`, `tooth`.
- To add one: a function that returns its `Mesh`, its docstring its comment in the header, at the end of `MODELS`. World
  units, facing +z, up +y; on Link's head, `to_head`. `Mat(None, ...)` leaves the color to the call; the parts that do are
  drawn first (`finish`), or they would take the color of the part before them. Keep it
  under about 700 triangles; 36 KB in the game's memory is the most the script takes, and Majora's Mask needs that much in one piece.
- In the game a model is read from the ROM the first time it is drawn and given back 2 seconds after the last (sooner when
  a pack needs the room), at most 20 at once. How much is read in a frame is limited (`MODEL_ASKED` in `chaos_3d.inc`): the script says how many "questions" a model takes, a thousand about a millisecond. Without memory for it, a plain ball of its size and color is drawn.
- Where: in OoT in the fork's heap. In MM that one is too small for a pack and a big model (up to 30 KB) at once, so there
  models are read into the game's own memory (`GameArena_MallocR`), which has 580 to 880 KB unused in every place looked
  at; 192 KB (`GAME_RESERVE` in `chaos_reader.h`) are always left to the game, and past that the fork's heap is tried.
  That memory starts over with each place loaded: `gChaosInfo.places` counts them (`hookPlay_Init`), and
  `K3_ModelsPlace` forgets the models of the last one.
- **Fire**: `K3M_FLAME` is a jet (its heart white: big and still, it is a white lump). A fire that stands on the ground is
  `Zany_Fire` (`zany_local.h`), three shells one in the other: of the outer two only the far side is drawn, so that the
  brighter one within is always in front. `PART_FLAME` are single licks of flame.
- **Not over Link**: something big near the camera, or between it and him, fills the picture (a portal's disc, a wall of
  flame). `Zany_InTheWay` tells: leave that part out, or draw only its rim. Something there's only one of comes up where
  he can see it, with `Zany_SpotSeen` and not `Pack_Spot`.
- **People of our own** (`zany_folk.h`, in the Zany packs): a body, a head, arms and legs that are models, in the colors of
  a `FolkLook`; `Folk_Walk` moves the feet as fast as they go, `Folk_Say` puts words over them in a bubble (`Art_Bubble`).
  `zany_imp.h` is the imp, for enemies that have to be where the area's own aren't loaded.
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

**Link's joints**, for a pose in a `limb` hook: every limb runs along its own x. A shoulder's z is 0 straight up, 0x4000
forward and 0x8000 hanging; its y turns the arm out to the side (-0x4000 left, 0x4000 right). A forearm's z of about -0x3000
bends it forward. A thigh's z of -0x4000 is forward. Both hands before his chest, as if carrying something: shoulders z
0x7400, forearms z -0x3000. In his hand's own frame the sword runs along +x and the grip is at (350, 350, 0).
A thigh hangs straight down at z 0 and a shin bends back over 0 (0x4000: a right angle), so sitting is thighs z -0x4400 and
shins z 0x4400 (`Wild_SitLimb`); squatting thighs -0x5000, shins 0x7000 and he 900 lower. The chest leans forward with its y
under 0, the head nods with its z over 0. Lying down is `Loony_Lay` in `linkMatrix` (`loony_local.h`): face down (350, -2300,
0x4000), on his back (620, 2200, -0x4000). A sign at the bottom of the screen covers him there: put it at y 94.

**Tunes**: `Pack_Tone(sfx, semitones)` plays a sound up to an octave higher or lower, `Loony_Play` (`loony_local.h`) a tune of
them. Take a sound with a clear pitch; the number has to be the same in both games (`include/combo/sfx_id.h`).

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

**Once**: `Pack_Burst(&pos, PART_*, how many, speed, color)` for a puff of sparks, hearts, rupees, smoke (water is
`PART_DROP`: drops drawn out along their way that fall; `PART_BUBBLE` are soap bubbles)..., and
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

`Pack_FrameBuffer()`, from `drawUnder`, is that picture for an effect that moves pieces of it (Sliding Puzzle and Mosaic,
through a small buffer of their own: `Lens_Copy` in `Custom_Chaos_ZanyLens/lens.c`), or NULL where it can't be read: such an
effect needs something else to show then (a missing tile that wanders, squares of no picture in particular).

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
- **The see-through list is the small one** (16 KB in Ocarina of Time, for all effects of a frame). Full, it stops the
  picture too, and the bar is drawn last: it is what goes missing. Near its end (`K3_ROOM`) the 3D kit draws nothing more in
  it. Many ribbons or halos (Storm Circle had 96) want one mesh instead: `Custom_Chaos_PlusSky/sky.c`, `Sky_WorldCircle`.
- To check: `gameplayFrames` must not run ahead of the pictures sent, and the
  least left of each list (`end - append` in `GraphicsContext`) is what counts,
  also with the menu open and with several effects running.

## Where on the screen

Free in both games, with the bar on top, the hearts and the names of the effects on the left and the buttons on the right:
between his magic and the buttons (x 82 to 157, y 28 to 45) for a small bar; below y 78 for a sign over somebody; under his
feet (y 205 to 235, x 90 to 225) in Ocarina of Time only, as Majora's Mask has its clock there. The middle is Link's.
`Pack_FloatText` and `Pack_Note` stay below y 78 by themselves, beside the names of the effects and the panel of `Loony_Prompt`, and
below one that is there already.

What the player has to do (`Loony_Prompt` in `loony_local.h`: "Hold B!", with a bar) is under his feet in Ocarina of Time. In Majora's Mask
that is the clock's place, and right over the clock is Link himself, so it goes on the right, beside him (`Pack_PromptAt`): a long
one is written smaller there.

## Checking how something looks

Nothing here can be judged from the code: take screenshots. In the emulator plugins that run without a graphics card, Rice
draws soft edges with a dark fringe and thin bars too thick; `glide64mk2` is close to a real console. Chaos Test Mode
(hold L) runs any effect at once.

One picture doesn't show how something moves. What the ninth list's second look (2026-12-28) found came from strips: 12 to 18
pictures of one effect, 8 frames apart, cut around Link and put side by side. Things to look for in them:

- A thing that stands, hangs or hovers without a movement of its own looks like a sticker. A swing or a breath is enough (`Math_SinS` of the
  effect's frames), with what hangs from it a little late.
- What happens at once (a wing out, a tutu up, a claw open) looks better over 4 to 8 frames, a little too far and back.
- An effect with only a name on the screen, as most meta effects had, isn't noticed. It gets something small near Link that shows
  what it does and when: the trophy, the owl and the boots of `Custom_Chaos_LoonyMeta/rules.c`. `Rules_Follow` lets it come after him.
- Right of him, not above: over his head are the names of the running effects.
- Bursts, sounds, signs and floating words belong in the part's tick, not where it draws: drawing goes on while the game is paused.
- `Loony_OnChest` and `K3_LimbFrame` of his chest: x is up, y forward, z to his left.
