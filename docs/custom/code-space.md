# Game code space

Each game has a fixed block of RAM for the randomizer's own code and data, the payload: 753,568 bytes for OoT (since
the 2026-12-17 re-merge of upstream's enemy preview, which takes room from OoT's audio heap) and 0x80000 for MM
(`PAYLOAD_SIZE` in `include/combo/defs.h`). MM's ends where its frame buffer starts, so it can't grow. Everything resident counts, zero-filled variables (`.bss`)
included. Over the limit, the app build stops ("mm payload exceeds its reserved 512 KiB"). The app build log and
every Release build print `Payload oot:` and `Payload mm:` with the room left. History of the numbers:
`upstream-sync.md` (Code space).

## Measuring

After a Release build (`NODE_ENV=production pnpm build` in `packages/generator`, with the app's compiler from
`cloud-toolchain.md`):

```sh
python3 scripts/payload-usage.py mm             # biggest source files
python3 scripts/payload-usage.py mm --symbols   # biggest functions and variables
```

It relinks the game with a linker map and adds up what lands in the payload. Strings the linker merges
(`.rodata.str*`) all show under one file; `readelf -S` on the object files splits them.

## The Versus module (2026-12-17)

Upstream's enemy preview `1bff33a` put MM 4,120 bytes over the limit. The Rupee Sabotage Shop (2.8 KB) and the Fairy
Companion's drawing (2.4 KB) moved out of the payload into the module the Host Pranks already used
(`src/common/ovl/actors/Custom_Pranks/`, loaded by `src/common/pranks.c`, see `pranks.md`). The payload keeps only what
the generator patches (`SABOTAGE_CONFIG`, `FAIRY_STYLE`, `PRANKS_INFO`), the Versus page order and a 5-entry call
table. MM went from 528,408 (over) to 523,224 (1,064 free); the module is about 14 KB in each game, loaded into the
fork's heap only when pranks, the shop or a Fairy Companion style is on. Every seed has it, because the Fairy Companion
is a cosmetic picked after the seed is made.

What was looked at and left: MM's Giant's Mask (5.8 KB of C plus 1.6 KB of hooks) is the biggest fork block, but
about 60 asm entry points call into it from the player code, so a module would need a call table for each. The rest of
the fork's MM code is a few hundred bytes per feature.

## Compiler size options (2026-12-18)

Elijah asked (2026-12-18) for more room where it is tightest without changing how the game plays. The payload's own
objects (the `oot` and `mm` targets in `CMakeLists.txt`, C files only) are now compiled with four more options:

| Option | What the compiler does instead |
|---|---|
| `-fno-jump-tables` | a `switch` becomes a chain of compares instead of a table of addresses (the item name switches in `text.c` had a 3.8 KB table) |
| `-fno-shrink-wrap` | a function saves its registers on entry, instead of copying that code onto each path that needs it |
| `-fno-inline-small-functions` | small functions not marked `inline` are called, not copied into each caller |
| `-fno-partial-inlining` | a function is not split into an inlined head and a separate body |

| | Before | After |
|---|---|---|
| MM | 523,224 / 524,288 (1,064 free) | 519,032 (**5,256 free**) |
| OoT | 581,824 / 753,568 (171,744 free) | 575,632 (177,936 free) |

They change how the code is laid out, not what it does: the C means the same and the compiler still follows the
calling rules, so a hook or the generator sees no difference. The cost is a few cycles: a compare chain instead of
one table load, a register save on an early return, a call instead of inline code. That is far below a frame.

Only the payload gets them. The overlays (actors, native enemies, the Versus module) are compiled as before, so their
sizes and `enemy-memory-data.ts` stay the same, and so do the enemy randomizer's memory checks and placements.

Checked on 2026-12-18 (cloud build with the app's compiler, `cloud-toolchain.md`):
- All 227 overlay objects are byte for byte the same before linking; once linked, only the addresses of payload
  functions they call differ. Every overlay file has the same size.
- The same seed (enemy shuffle in both games with Cross-Game enemies, Giant's Mask in both games, Gun, Elegy hints, Pot
  God, infinite magic, Magic Hookshots, Sabotage Shop, pranks) gives the same seed hash and the same spoiler, enemy and
  entrance logs before and after.
- `payload-emu.md`: all 257,318 item-name texts of that seed (names, item get, shops, fishing, Elegy list, hints)
  are identical before and after, and printing a name uses the same stack (552 bytes).
- `-fstack-usage` before and after: the largest frame is the same in both games (OoT 2,048, MM 1,416 bytes). In MM 6
  functions got a frame 8 to 24 bytes bigger, and 2 took over the frame of the part the compiler used to split off
  (`roomModelsLoad.part.0`, `familyFloor.part.0`), so the stack a call path needs stays about the same.

Tried and left out (sizes with the four options above, or alone): `-flto` (does not link: the native enemy ports and
`FOREIGN_ENEMY_API_*` symbols need real objects), `-Oz` (same as `-Os` here), `-fsection-anchors` (no effect with
`-fdata-sections`), `-fmerge-all-constants` (48 bytes, and it can merge two constant arrays into one address),
`-fipa-pta` (240 bytes alone, a rarely used option), `-fno-inline-functions-called-once` (does not link),
`-mno-check-zero-division` (no change, and it would change what a division by zero does), `-fno-ipa-cp`,
`-fno-tree-switch-conversion`, `-fno-code-hoisting`, `-fno-gcse`, `-fno-tree-pre`, `-fno-thread-jumps`,
`-fno-tree-ch`, `-fno-ivopts`, `-fno-tree-dominator-opts`, `-fno-reorder-blocks` (all bigger or no smaller).

The next big step, if MM needs more: MM's Giant's Mask (about 7.4 KB with its hooks) is the largest fork block left in
the payload (see "The Versus module" above for why it was not moved).

## Chaos Mode's files (2026-12-24)

Elijah asked (2026-12-24) to "optimize the efficiency of the chaos mode effects code and memory to the rom without
changing any behavior or looks". Chaos Mode is by far the fork's biggest code: a module that stays in memory while the
mode is on, and 27 effect packs that come and go (`chaos-mode.md`). In bytes:

| | Before | After |
|---|---|---|
| The module, in memory: OoT / MM | 102,492 / 101,920 | 95,856 / 95,408 |
| The 27 packs, in memory, added up: OoT / MM | 511,784 / 513,812 | 452,496 / 454,432 |
| The biggest pack (MemeJokes) | 27,668 | 24,400 |
| Room in the ROM, every effect on (both games, textures and models) | 1,241,808 | 920,768 |
| Room in the ROM, Chaos Mode off | 1,241,808 | 0 |
| Instructions a frame with an effect on, the middle one of those measured in both builds (OoT 518, MM 294) | 52,900 / 54,000 | 28,300 / 28,100 |

What made the difference:

- **A file format of their own** (`.zovlc`, `packages/tools/src/zovlc.c`, loaded by `Chaos_LoadModule` in
  `src/common/chaos.c`). A relocation (a place in the code that has to know where it was loaded) takes 2 bytes instead of
  4, counted from the one before it; what starts as zeros isn't in the file; and the compiler may use one high half of an
  address for several places (`-mexplicit-relocs`, its default, and `-fsection-anchors`), which the game's own overlay
  loader can't follow. After loading, the relocations' room becomes the zeros or goes back to the heap.
- **Packs use the module by name.** The file says which addresses are the module's, so a pack calls `Pack_Sign` or reads
  `gChaosState` as if they were its own. It was a table of about 100 pointers in the module, and in every pack five
  instructions for each function it used, to get to it.
- **One way to call an effect's code**: each source file of a pack is a `ChaosPart`, a constant table with the hooks it
  has, and the module calls down a list of them. Before, every pack had a function for each hook that only called its
  files' own.
- **Drawing** (`Custom_Chaos/art.c`): every effect pays for the timer bar and the list. What the rectangles of a line of
  text or of a box have in common is worked out once, and each rectangle is then six words put together. The bar alone
  takes 11,300 instructions a frame in OoT instead of 15,100, a full screen of text or lines (Trivia Time, Touch Grass)
  40% less.
- **What isn't needed isn't there**: Chaos Test Mode's picker is a file of its own, only in the ROM and in memory with
  Test Mode on (3.4 KB). A seed without Chaos Mode has none of the files, and one with it only the packs of the effects
  that can be picked. The 40 models were a compressed file each (179 KB together, was 340; see below for now).
- **Work once instead of each frame**: the particles and floating words are gone through only while there are any; the
  drawing buffers' bookkeeping swaps two lists instead of copying them; Airstrike looks up the ground under each of its
  marks once, and then one of them a frame, instead of four times a frame (it was the costliest effect of its own doing:
  139,000 instructions a frame, now 33,000).

What is left in the module: the art kit (15.3 KB of code, 18.5 KB of letters and pictures it keeps), the signs (13.6
KB), the picking, bar and list (12 KB), the 3D kit with its shapes (11.2 KB), the packs' library (9.1 KB), what has to
watch the game all the time (4.2 KB), and 8 KB of variables. Looked at and left: fewer letters kept (more reads from the
ROM while drawing), the signs in a file of their own (most packs use them), smaller packs (each has its own parts to
call), and the cameras' wall checks (the game's own code: Previously On, Far Camera and Side-Scroller take 120,000 to
300,000 instructions a frame there, 3 to 6% of a frame).

The seventh list (2026-12-26, 105 effects) made it 39 packs (788 KB in memory added up, none over 24.4 KB) and the module
101 KB in MM; the 128 models are 567 KB of compressed files. As before, only the packs of effects that can be picked are
in a seed, and only those of the running ones in memory.

The eighth (2026-12-26, 111 effects) made it 54 packs (1,018 KB added up, none over 30 KB). With them the module grew to 108 KB, and
in MM only one of the biggest packs fit beside it. So there the art kit's letters and pictures (18 KB) went where the models
already were, the game's own memory (`Art_Textures` in `art.c`): the module is 91 KB in MM again, and two of the biggest fit. OoT has room,
and keeps them in the module.

### Packed tighter (2026-12-26)

With the eighth list (749 effects, 54 packs, 313 models) all of Chaos Mode took 3.1 MB of the ROM, and a seed with it and
the enemy randomizer, the shop, the pranks and the gun no longer fit in the ROM's 64 MB (`RomCapacityError`). Its files are now
compressed by us and not by the ROM builder, which uses Yaz0, the games' own way:

| In the ROM, every effect on | Yaz0 | Now |
|---|---|---|
| The packs of both games | 1,380 KB | 785 KB |
| The models and their textures | 1,556 KB | 807 KB |
| All of Chaos Mode, with the module, small textures and names | 3,098 KB | 1,750 KB |

- **A pack for Majora's Mask is what differs from Ocarina of Time's.** They are the same source built twice, so the second
  one, packed as what follows the first, takes a quarter of the room. To load one, MM unpacks OoT's into the
  game's arena first, then its own after it. So both games get every pack that one of them needs (`chaosPacks`).
  `lib/build/pack-chaos.ts` does it when the app is built, not with every seed: a pack in the build's `bin/ovl` is
  already packed, one in `build/tree` isn't.
- **Models aren't stored as the game draws them** (see the next part). The textures, which the models share, are there once.
- One is read when it is first drawn, a few a frame at most, so that ten new things at once don't hold up the picture.
- Both were written with deflate, as in a zip, until 2026-12-28.

Measured in the emulator's ROMs: a seed with only Chaos Test Mode has 1,570 KB free (217 before), and the one that didn't
fit has 850 KB. The unpacking code gives back every pack and model byte for byte (it was built for the computer too, and
run over all of them). `python3 scripts/chaos-size.py` still shows them before they are packed.

Since 2026-12-27 the models are rounder, shaded and have more surfaces (`chaos-art.md`): 1,058 KB instead of 807. The
seed with everything on has 592 KB free with them.

The ninth list (2026-12-28, 95 effects) made it 68 packs with the test one (1,375 KB in memory added up, none over 31.2 KB; packed
1,057 KB for both games) and 395 models (1,268 KB packed). The seed with everything on has 113 KB free.

### Codes of their own (2026-12-28)

Elijah asked (2026-12-28) to "focus on freeing space in memory and optimizing the chaos in every aspect so there isnt wasted
memory". In the ROM, in bytes:

| | Before | Now |
|---|---|---|
| The packs of both games | 1,082,573 | 715,797 |
| The models and their textures | 1,298,452 | 658,055 |
| The effects' names, hints and sounds | 35,456 | 19,310 |
| Free in a seed with everything on | 113 KB | **1,107 KB** |

An effect of the ninth list takes 2,950 bytes on average: 1,838 for its code in both games, 1,083 for its models, the rest for
its name and settings. So **about 380 more** of that kind fit in the seed with everything on. (Pack numbers go up to 91
with the addresses as they are, `CHAOS_PACK_VROM`: past that the files after them have to move.)

Later that day the ninth list's effects got better models and more movement (`chaos-art.md`): 411 models in 729,502 bytes and the packs
in 717,757. The seed with everything on has **1,027 KB** free. An effect of that list takes 3,800 bytes on average now, half
of it for its models, so **about 280 more** as detailed as these fit.

On 2026-12-29 every model and every drawing on the screen was refined (`chaos-art.md`): the models take 937,993 bytes (59 KB of them
textures, most of 64x64, which the models share), the pictures of the drawing kit 56,576 (12 KB before), the packs 725,196. The seed with
everything on has **765 KB** free: an effect like the ninth list's takes about 4,300 bytes now, so **about 180 more** fit. The module
is 3 KB bigger in Majora's Mask; its sparks (`sPack.particles` in `packlib.c`) went to the game's own memory there, as the
letters and pictures are (55 KB with the new ones).

Since 2027-01-02 the rules for effects that can't run together (`claims.c`, 2 KB in the module) and the effects that wait for
each other took 7 KB of that: **758 KB** free.

What made the difference:

- **Packs share their codes.** A zip brings its Huffman codes along in every file, and has one for all bytes. Here there are 64
  for symbols and 4 for distances, in one file that both games read (`chaos_codes.bin`, 7 KB, at `CHAOS_CODES_VROM`). Which one
  is next depends on what is being written: which byte of an instruction, what the instruction does, what the byte before
  was (`chaosContext`; 512 cases, the ones that are alike share a code). They are made for the very packs they write, five times
  over (7 seconds of the app's build). A copy can be as far back as one of the last three, for next to nothing.
- **Models are answers to yes or no questions** (`scripts/chaos_pack.py`, which says how; an arithmetic coder writes them). A triangle
  mostly shares an edge with one just before it, and its third corner is about where a parallelogram would have it: what
  is stored is how far off that is. A normal is stored as how far it is from what the triangles around it say, and
  mostly it isn't. How likely each answer is at first comes from all the models together. The game puts the loads of 32 vertices together itself.
  Places are in at least 512 steps along the model's longest side, normals in 31 each way and places on a texture in quarters
  of a texel: too fine to see a difference.
- **What reads them isn't in memory** except while it does: `Custom_Chaos_Reader`, a file of its own of 11 KB. The module gets it
  (`Chaos_ReaderGet`), uses it and gives the memory back. While it works it needs up to 57 KB (packs, 27 in Ocarina of Time) or 65 KB (models) more. In Majora's Mask
  that comes from the game's own arena, and the reader itself from the 16 KB that packs always leave in ours.
- **14 helpers that nearly every pack had a copy of** (`Pack_StepToward`, `Pack_Spot`, `Pack_Blocked`...) are in the module: 61
  KB less in all the packs of a game added up, 1.4 KB in each of the 44 that had them. Worth it from about half of the packs on: less, and
  the module, which is always there, grows by more than what the running packs lose.
- **Names** are right after each other, with a table of where each is, instead of 40 bytes for each.

Reading them (counted by running the code for the N64 on the computer, with what each instruction costs there): a pack takes 11 ms
after 7 for the codes (15 with deflate; Majora's Mask reads two), a model 18 ms on average, 60 the biggest (6 before). So at most
20,000 questions a frame (`MODEL_ASKED` in `chaos_3d.inc`, about 20 ms), unless it is just one model. Everything is read when an effect
starts, and kept while it is drawn.

Left for when more room is needed (measured, not done): Majora's Mask's packs would be about 18 KB smaller if the addresses in Ocarina of
Time's were first turned into its own, and both games' about 18 KB if the relocations of jumps weren't stored but found
in the code. More of the helpers that packs of the same family have a copy of could be in the module (`Zany_Walk`, `Zany_SpotSeen`, `Wild_Glass`,
`Zany_Lie`...: about 20 KB of the ROM), but then the module, which is always in memory, grows by 4 KB.

In memory, in Majora's Mask, where it is tight: the module takes 95 KB (96 before) with those 14 helpers in it, and the 44 packs that
had them 1.4 KB less each.

Checked: every pack read with the game's own code on the computer comes out byte for byte (136 of 136), and every model
corner for corner (640,770, places, textures and normals); then in the game, see the check notes at the end of `chaos-mode.md`.

Measuring: `python3 scripts/chaos-size.py mm` (memory, code and data, file, for the module and each pack). The
instructions were counted in an emulator, around the module's three calls a frame, 16 frames an effect. When the sound's
thread cuts in just there it is counted too (about 110,000), so a single effect can look three times as costly as it is:
compare the middle ones, or run a memory dump's code on its own.

Checked: see the check notes at the end of `chaos-mode.md`.

## Item names (2026-12-01; upstream's own version since 2026-12-17)

Since the 2026-12-17 re-merge, upstream keeps the names in the ROM too (`ItemNameBank`: an offset table and each
name once, at `COMBO_VROM_ITEM_NAMES` `0xf00c0000` / `0xf0180000`), and its version replaced the fork's described
below. `scripts/payload-emu/item_names.py` reads both formats.

The names of all 1,009 items ("the Hookshot", ...) were resident in both games, about 22 KB each, though they are
only read when a text box names an item. They now live in a ROM file per game, 64 bytes per item
(`ITEM_NAME_SIZE`), and `comboTextAppendItemNameEx` (`src/common/text/text.c`) reads the one name it needs into a
stack buffer with `comboDmaLoadFilePartial`, the way the music names are read. Text boxes show the same names.

| | Before (app-88) | After |
|---|---|---|
| MM | 524,064 / 524,288 (224 free) | 502,560 (21,728 free) |
| OoT | 566,784 / 589,824 (23,040 free) | 544,512 (45,312 free) |

A Debug build (`pnpm build` without `NODE_ENV=production`, used by `pnpm local`) went from about 12.6 KB over the MM
limit to 8,784 bytes free, so it builds again.

How it is wired:
- `lib/combo/codegen.ts` writes `kItemNames` as `char[ITEM_NAME_SIZE]` records in section `.item_names`, and stops
  the build if a name doesn't fit (a text macro counts as 2 bytes). `ITEM_NAME_SIZE` is in the generated `gi_data.h`.
- `src/link.ld.in` puts `.item_names` outside the payload, `CMakeLists.txt` extracts it as `<game>_item_names.bin`.
- `lib/combo/patch-build/index.ts` adds that file to the ROM, uncompressed, at `COMBO_VROM_ITEM_NAMES`
  (`include/combo/defs.h`: OoT `0xf1400000`, MM `0xf1500000`).

Checked on 2026-12-03 without playing (`payload-emu.md`): the text code of the builds before and after, run out of the
same seeds' ROMs, wrote every item-naming text the same for every item in both games, and the ROM tables are the old
names byte for byte. Printing a name now uses about 544 bytes of the game thread's stack (was 88).

## What is left, and what was ruled out

- The rest of the strings are small (MM about 10 KB in all, the biggest being the pause menu's, drawn every frame).
- The item tables (`kExtendedGetItems`, `kDrawGi`, `kAddItem*`, about 17 KB) are read whenever an item is drawn or
  given, so reading them from the ROM could cost frame time. Not moved.
- Upstream's enemy randomizer is the biggest block of resident code (in MM, `enemy_placement.c`, `enemy_spawn.c`,
  `enemy_family.c` and more, about 90 KB). Moving it out is upstream's design to change, and a fork version would
  conflict on every re-merge of its preview.
- Compiler flags: the payload is `-Os` with `--gc-sections`, and since 2026-12-18 four size options ("Compiler size
  options" above). `-mno-check-zero-division` would change what a division by zero does, so it is not used.
- New fork features should stay out of the payload when they can: the Versus module, loaded on demand (Host Pranks,
  Sabotage Shop, Fairy Companion: `pranks.md`; Chaos Mode has a module of its own, `Custom_Chaos`, about 93 KB, with 860
  bytes of payload: `chaos-mode.md`; a new feature there checks its own setting), an overlay actor (Elegy Statue Hints),
  textures in the custom keep (`fairy-cosmetics.md`), or a ROM file read by offset (the item names above, the Elegy hint
  table).
