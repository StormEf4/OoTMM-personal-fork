# Elegy Statue Hints

Setting: Custom > General > Elegy Statue Hints (`elegyHints`, flag `CFG_CUSTOM_ELEGY_HINTS`, off by default). Shown when
the seed has Majora's Mask, or Ocarina of Time with "Elegy of Emptiness (OoT)" (`elegyOot`).

## What the player sees

Play the Elegy of Emptiness, step away from the statue, face it and press A:

1. A list of the items of the player's pool, one at a time, in groups by game and kind: Ocarina of Time / Majora's Mask
   / Shared, then Items, Songs, Masks, Quest Items (dungeon rewards, Triforce pieces), Dungeon Items (keys, maps,
   compasses, stray fairies, silver rupees) and Souls. Left and right on the stick change the group, up and down the
   item (hold to scroll). Groups without items don't show. A asks, B leaves.
2. "Ask the statue where to find <item>?" with "Yes, pay 500 Rupees" / "No". B is a No. No goes back to the list.
3. Yes takes 500 Rupees and the statue says where the item is: "You will find <item> in <region>, <region> and
   <region>." Every copy of the item counts (a Progressive Hookshot in two places names both), up to four regions,
   then "and in N other places". A region in another player's world says which world.

Junk is not in the list: rupees, ammo, recovery hearts, other consumables and traps (`isElegyHintJunk`). Items that
belong to other players are not in it either, but the player's own items in other players' worlds are.

The Rupees come from the wallet of the game the statue is in, so the player needs a wallet that holds 500 there. Asking
is once per save file and per seed (`SAVE_FLAG_ELEGY_HINT_USED`, shared by both games of the file): after that the
statue says it already answered. In Co-op and Multiworld each player has their own save file, so each gets one hint.
Without 500 Rupees the statue says what it would do. Nothing about this is in the spoiler log or in the logic.

## How it works

- **Item list** (`packages/logic/src/elegy-hints.ts`, `elegyHintEntries`): for one player, every placed item of theirs
  that is not junk, with the distinct regions (and worlds) of the locations that hold it, sorted by game then kind.
- **ROM table** (`packages/generator/lib/combo/randomizer/elegy-hints.ts`): written per player, uncompressed, at vrom
  `0xf1300000` (`ELEGY_HINTS_VROM`), only when the setting is on. Big endian: a 16-byte header (item count, group
  count, offset of the items), 8 bytes per group (`game << 4 | kind`, first item, item count), then 16 bytes per item
  (GI, group, number of regions, 4 region ids, their 1-based worlds). Items are sorted by name inside a group. The C
  structs are in `include/combo/elegy_hints.h`.
- **Payload** (the resident code, which MM has little room for: 96 bytes in MM, 80 in OoT, in the app build):
  `ElegyHints_Spawn` (inline, `include/combo/elegy_hints.h`) spawns the overlay actor once (`gElegyHint`, in
  `src/common/elegy_hints.c`). The statues call it every frame: OoT's from `EnTorch2_Update`
  (`src/oot/actors/Custom/Custom_Torch2.c`), MM's from `Elegy_FadeSpeed` (`src/mm/patches/elegy_speedups.c`), which
  `Elegy_FadeSpeed_Hook` calls from MM's En_Torch2 update with the statue and `play`.
- **Overlay actor** `Custom_Elegy_Hint` (`src/common/ovl/actors/Custom_Elegy_Hint/`, actor id OoT `0x15d`, MM `0x203`,
  both empty slots in the vanilla tables and unused by the enemy randomizer): invisible, category PROP, room -1. Every
  frame it stands where the nearest statue is (OoT: the nearest solid `Custom_Torch2` shell, found by `ElegyHint_FindShell`
  since upstream's 2026-12-17 Elegy fixes removed `gElegyShell`; MM: `actorCtx.elegyStatues[]`) and
  offers a talk when Link is 20 to 70 units away and facing it. It kills itself when no statue is left. Its textbox is
  the usual dummy message (OoT `0xb4`, MM `0x52`): Player opens it when it accepts the talk, and the actor writes its
  text as soon as it sees a textbox opened for it (`msgCtx` talk actor), before the box has opened. The list is an
  event box (`TEXT_SIGNAL`) the actor redraws with `Message_ContinueTextbox` and `stateTimer = 1`, which decodes it in
  the same frame (Message_Update runs after the actors). The list reads one 16-byte item at a time from the ROM.

## Not tested in game yet

The text layout (long item names on the list's second line and in the question), the talk range and facing, and the
MM statue hook were checked against the decomp and the ROMs, not played. If a statue doesn't offer the talk in MM,
check that `Elegy_FadeSpeed` still gets `play` as its second argument.
