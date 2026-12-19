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
  Sabotage Shop, Fairy Companion: `pranks.md`; Chaos Mode has a module of its own, `Custom_Chaos`, about 39 KB, with about 600 bytes of payload: `chaos-mode.md`; a new feature there checks its own setting), an overlay actor (Elegy Statue Hints), textures in the custom keep (`fairy-cosmetics.md`), or a ROM
  file read by offset (the item names above, the Elegy hint table).
