# Rupee Sabotage Shop (1v1)

A pause menu shop where a player spends rupees to send traps, enemies and other bad effects to the other player. Made for 1v1 races, and it works with any number of players in one session.

Settings: Custom > Versus, in the "Rupee Sabotage Shop" card, whose title is the on/off toggle (`packages/core/src/settings/custom.ts`, category `custom.versus.shop`):

| Setting | Key | What it does |
| --- | --- | --- |
| Rupee Sabotage Shop | `sabotageShop` | Turns the shop on (C flag `CFG_CUSTOM_SABOTAGE_SHOP`) |
| Sabotage Effects | `sabotageEffects` | Which effects the shop sells (all by default) |
| Sabotage Prices (%) | `sabotagePrices` | Scales every price, 100 = the prices below |
| Sabotage Cooldown (seconds) | `sabotageCooldown` | Wait after a purchase before the next one, 30 by default |

Not tested in game or online yet (2026-11-27). Compile-checked, and seeds generated with the ROMs for Singleplayer, Multiworld and Patch mode.

## How to play

1. Everyone uses Project64-EM and the official OoTMM client, like any multiplayer seed (see `multiplayer.md`). Rosalie's Mupen GUI can't connect, so the shop says "Client not connected" there.
2. One person generates the seed in this fork's app with the shop on.
   - **Singleplayer race (1v1 on the same seed):** General > Mode stays Singleplayer. Send the `.ootmm` patch file to the other player, and they build their own ROM from it in this app (General > Patch mode). Both open the same `.ootmm` file with the client, so both land in the same session. With the shop on, the patch is marked `coop` (`versusPatchMode` in `lib/combo/randomizer/custom-versus.ts`) because the client only connects for multiplayer patches. The seed itself stays a normal Singleplayer seed: items are not shared, only sabotages are.
   - **Multiworld:** set Mode to Multiworld as usual. Sabotages go to everyone in the session except the buyer.
3. In game: pause, go to the Map page, and press L or C-Up. The first info page is now the "Sabotage Shop" (press again for upstream's pages). Move with the stick and press A to buy. The price comes out of the wallet and the effect is sent.
4. The other player gets a text box ("<name> sabotaged you: Ice Trap!") as soon as they can receive an item, then the effect hits.

Each player should build their own ROM. Two players on one ROM file with the same file name look like the same sender, and each would ignore the other's sabotages.

## Effects

Prices are at 100%; the Prices setting scales them (capped at 999, and a wallet holds at most 500).

| Effect | Price | What happens |
| --- | --- | --- |
| Ice Trap | 30 | Upstream's ice trap |
| Fire Trap | 40 | Upstream's fire trap |
| Shock Trap | 40 | Upstream's shock trap |
| Knockback Trap | 20 | Upstream's knockback trap |
| Anti-Magic Trap | 30 | Upstream's anti-magic trap |
| Rupee Thief | 30 | Five Rupoor traps |
| Bomb Drop | 50 | Three lit bombs around Link |
| Reverse Controls | 60 | The control stick is flipped for 20 seconds (stacks) |
| Enemy Ambush | 80 | A Wallmaster or three flying Keese next to Link, picked at random. If neither can spawn (a cleared room, the enemy's soul not found, or in MM a scene that doesn't have their models), it drops bombs instead |
| Drain Trap | 99 | Upstream's drain trap |

Trap effects add to `gSharedCustomSave.traps[]`, so upstream's `Play_UpdateTraps` (`src/common/traps.c`) applies them when Link is free, like a trap item. The other three are run by `Sabotage_Update` once Link is free and not climbing, dying or talking, one per frame.

## How it works

Code: `src/common/ovl/actors/Custom_Pranks/sabotage.c` (shop page, receive, effects), in the Versus module with the Host Pranks since 2026-12-17 (MM's payload was full; how the module is loaded: `pranks.md`); `src/common/sabotage.c` in the payload keeps only the settings the generator patches (`SABOTAGE_CONFIG`) and the page order (`Sabotage_MenuNext`); `include/combo/sabotage.h`, routing in `src/common/menu.c` and `src/common/multi/multi.c`, generator side in `lib/combo/randomizer/custom-versus.ts`.

- **Menu:** the shop is `MENU_SABOTAGE` (0x40), outside upstream's L/C-Up page numbers. `comboMenuNext` asks `Sabotage_MenuNext` first, so the cycle is shop, then the Host Pranks page (`MENU_PRANKS`, 0x41, only for a host), then upstream's pages, then back to the map. `comboMenuUpdate` and `comboMenuDraw` hand that page to the shop. Eight rows show at a time and the list scrolls. Since 2026-11-29 `comboMenuUpdate` only hands input to the shop (and the pranks page) while the pause menu is in its normal state (state 6, idle): in OoT the page is called from the map's draw code, which also runs during the save prompt, and before this the A that answered the prompt also bought the highlighted effect.
- **How the pages are drawn:** `Custom_Pranks/page.c` (`page.h`), for the shop, the Host Pranks page and its keyboard: a shaded panel with a title band, rows, icons, letters with a shadow on colored bands. A page is its own display list, written into the see-through buffer's memory and called from the opaque one, because in OoT's pause menu the opaque buffer has about 13 KB left and a full page of text needs more than that (the first version froze the game). So everything goes between `Page_Begin` and `Page_End`, and all boxes, then all icons, then all text is the cheapest order. The letters are the game's own (32 shared vertices moved by a matrix per letter). The icons are drawn by `docs/custom/tools/versus-icons.py` into `page_icons.inc`; a new effect or prank gets one there and in `PAGE_ICON_*`.
- **Settings in the ROM:** `sabotageShop` is a C flag. The effect set, price scale and cooldown are four u16s written to the `SABOTAGE_CONFIG` symbol (`gSabotageConfig`) by `patchCustomVersus`.
- **Sending:** `Multi_SendVersus` (shared with Host Pranks since 2026-11-28, see `pranks.md`) sends a WAL item entry through `Multi_ReliableSendWAL`, the same path as a multiworld item. It goes out even when `CFG_MULTIPLAYER` is off, and the shop flag also turns on `Multi_Resend` so a lost packet is sent again. It refuses (and the shop says "Client not connected") when the client isn't connected or another packet is still waiting.
- **Packet:** `to = SABOTAGE_TO` (0xFE), `gi` = the effect number, `flags = OVF_RENEW`, `key = 0x5A << 24 | Multi_SabotageId()`. 0xFE is not a real world (worlds are 1 to 127, 0 is "self", 0xFF is "everyone"), so a build without the shop never gives an item for it. `OVF_RENEW` makes the client add a random nonce, so the server keeps every purchase instead of merging identical ones. The server broadcasts every entry to the whole session.
- **Who sent it:** `Multi_SabotageId` mixes the ROM's random player id with the save file's name into 24 bits. The receiver drops entries whose world and id are its own (its own purchase coming back) and shows the sender's player name from the client, or "Your rival".
- **Receiving:** `MultiProcessMessageItemWAL` hands every `to == 0xFE` entry to the module, which calls `Sabotage_Receive` (dropped if the module couldn't be loaded). It waits (returns 0 so the client sends it again later) while the game is paused, a text box or cutscene is up (`Item_SafeToReceive`), or decoys are active.

## Known limits

- Not tested in game or online.
- On a Singleplayer seed with the shop on, the players see each other as wisps (the client connects them as a co-op session).
- MM can only spawn enemies whose models the scene already has, so in MM the Enemy Ambush mostly turns into a Bomb Drop. OoT loads the models when needed.
- The cooldown and Reverse Controls timers are not saved: they reset when the game is reset.
- A purchase can arrive twice if the client's confirmation of it doesn't reach the buyer's game within 60 frames (3 seconds in play, 2 on the pause screen; a stalled or dropped link between the game and the client): the game sends it again and the client counts it as a new one, so the effect hits twice for one payment. The client gives every such entry a new number on purpose, so that buying the same effect twice works.
- Code space: the shop adds about 3.6 KB to both games (gcc 12 measure). MM had 5,832 bytes free in the app build before it (CI run 63), so roughly 2.2 KB was left after the shop. Host Pranks then took about 0.75 KB, so about 1.4 KB is left. See `upstream-sync.md`.
