# Checking game text without playing (`scripts/payload-emu`)

`scripts/payload-emu/` runs the randomizer's own compiled code, out of a generated ROM, in a MIPS CPU emulator, so a
change to game text can be checked for every item without starting the game. It was written on 2026-12-03 to check the
item names after they moved to the ROM (`code-space.md`), and is meant for any later change to text code.

## What it runs, and what it leaves out

- The payload is taken from the ROM, as the game loads it, plus the custom overlays from the build's ELF. They run in
  [unicorn](https://www.unicorn-engine.org/) (a CPU emulator), not in an N64 emulator.
- The game itself (OoT or MM) is not loaded. A call into game code is done in Python instead (`emu.py`). The calls on
  the DMA path are done with the ROM's bytes: `LoadFile` (it runs the payload's `DmaManagerRunRequest`, as the game's DMA
  thread does), `DMARomToRam`, `osEPiReadIo` and Yaz0. So a read like `comboDmaLoadFilePartial` runs the payload's own
  DMA lookup, extra DMA table walk and ROM reads. Any other game function returns 0 and is counted in
  `unknown_game_calls`.
- Game state (save file, PlayState) is zeroed memory. Text that depends on it (counts like "This is your 1st") shows
  the zero case.
- What it can't check: the game's own DMA thread and caches, timing, drawing the text box, and anything that depends on
  the real game state. Those need the game.

## Item names: `item_names.py`

```sh
python3 -m venv /tmp/pe && /tmp/pe/bin/pip install unicorn pyelftools   # once
/tmp/pe/bin/python scripts/payload-emu/item_names.py dump out/OoTMM-<hash>.z64 packages/generator a.pkl --stack
/tmp/pe/bin/python scripts/payload-emu/item_names.py diff a.pkl b.pkl
/tmp/pe/bin/python scripts/payload-emu/item_names.py list a.pkl names.tsv
```

`dump` needs the Release build of the ROM's commit in `packages/generator` (`cloud-toolchain.md`) and the compiler on
`PATH` (it compiles the Elegy overlay's struct to find its fields). For each game it saves:

- the item name table as the build stores it (upstream's name bank since 2026-12-17, or the fork's 2026-12-01 ROM file, checked against the build; or `kItemNames` in older builds);
- `comboTextAppendItemNameEx` for item ids 0 to `GI_COUNT + 1`, every text flag, every hint importance, under the seed's
  config, all config flags off and all on (about 106,000 calls);
- `comboTextAppendItemNameOverrideEx` for every item: your world, another world, cloaked, with a sender's name;
- whole text boxes for every item: item get (yours and another world's), shop (buy, look, another world's), OoT
  fishing, the Elegy statue list;
- every gossip hint of the seed (`Hint_Display` for keys 0 to 255);
- with `--stack`: the deepest stack use of printing one item name on the game's thread.

To check a change: build and generate the same seed (same settings and seed string) at the commit before and after,
`dump` each ROM with its build, then `diff`. Every output should be identical except where the change meant to change
text. A `git worktree` of the older commit keeps the two builds apart. Never commit ROMs or the generated seeds.

## Results on 2026-12-03 (item names in the ROM, PR #31)

Before (`aa7ae11`) and after (`64978a5`), same seeds, both games:

- The ROM's name tables are byte for byte the old `kItemNames` (1,009 names per game, longest 48 bytes of the 64).
- Every output was identical: about 125,000 per game per seed, on a default single-player seed (Elegy hints on) and on
  a 2-player seed with enemy shuffle in both games, Blue Fire and Sunlight Arrows. One ROM read per name, and no game
  function outside the DMA path was called.
- The only differences are item ids 0 and 1,010, outside the table: the old code read a junk pointer there (a crash),
  the new code prints an empty name.
- Stack: printing a name now uses about 544 bytes of the game thread's stack in the payload (was 88), plus the game's
  `DMARomToRam` or `LoadFile` frame. Most of it is `dmaLookupAlt`'s 256-byte table buffer, which the other ROM readers
  (enemy data, Elegy list, music names) already use from the same places.
