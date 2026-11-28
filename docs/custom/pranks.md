# Host Pranks (1v1)

A hidden "host" menu that plays harmless pranks on the other player through the multiplayer client. A player becomes a host by entering a button code. Pranks are temporary, never touch the other player's save, and nothing about them is written to the spoiler log.

Pranks come in kinds, each with its own list of toggles in the app. **Comedy** is the first kind (2026-11-28). An **Unsettling** kind is planned: Elijah brings his own ideas for it, so ask him before adding pranks he didn't name.

Settings: Custom > Versus (1v1), under the "Pranks" and "Pranks: Comedy" headings (`packages/core/src/settings/custom.ts`):

| Setting | Key | What it does |
| --- | --- | --- |
| Host Pranks | `pranks` | Turns the whole thing on (C flag `CFG_CUSTOM_PRANKS`, patch group `CUSTOM_PRANKS`) |
| Prank Duration (seconds) | `prankDuration` | How long the voice and the sky last, 60 by default (5 to 600) |
| Hey! Listen! Voice | `prankVoice` | Comedy. Link's voice becomes Navi's "Hey!" and "Listen!" (`CFG_CUSTOM_PRANK_VOICE`) |
| Custom Sky | `prankSky` | Comedy. The sky becomes one of up to 4 pictures (`CFG_CUSTOM_PRANK_SKY`) |
| Navi Message | `prankNavi` | Comedy. The host types a message and Navi or Tatl says it (`CFG_CUSTOM_PRANK_NAVI`) |

Not tested in game or online yet (2026-11-28). Compile-checked, the hooks checked against the disassembled ROMs, and seeds generated with the ROMs for Singleplayer, Multiworld and Patch mode, from the command line and from the app in a browser.

## How to play

1. Everyone uses Project64-EM and the official OoTMM client, exactly like the Rupee Sabotage Shop (see `sabotage-shop.md` and `multiplayer.md`). A Singleplayer seed with pranks on is marked `coop` for the client, like with the shop, and stays a normal Singleplayer seed.
2. One person generates the seed with Host Pranks on. For the Custom Sky, they add the pictures on the same page before generating (see below). The other player builds their ROM from the same `.ootmm` file (General > Patch mode), which also gives them the pictures.
3. **Becoming a host:** on the D-pad press Up, Up, Down, Down, Left, Right, Left, Right, then press Start three times (the code is Elijah's, 2026-11-28). A chime plays on the third Start. It works at any time while playing, on the pause screen or not. Start still pauses and unpauses the game as it is pressed, and that doesn't matter: only the presses count, at a normal pace, whatever the game does with them. Other buttons are ignored, and a wrong D-pad or Start press starts the code over. Anyone who enters the code is a host, and it is remembered in that save file.
4. **The host menu:** pause, go to the Map page and press L or C-Up until "Host Pranks" shows (it comes after the Sabotage Shop when both are on). Move with the stick, press A to send. On "Custom Sky", left and right pick the picture. The bottom line says "Sent!", "Client not connected" or "Busy, try again".
5. **Typing a message:** "Navi Message" (or "Tatl Message") opens an on-screen keyboard. Stick to move, A to type the highlighted key, C-Left to delete, C-Right for a space. The bottom row has Space, Delete, Send and Back. Up to 48 characters. B and Start still close the pause menu, as always.

The other player never sees who sent a prank. Every other player in the session gets it; the sender doesn't.

## The pranks (Comedy)

- **Hey! Listen! Voice.** For the duration, every sound of Link's voice (attacks, rolls, getting hurt, falling) is replaced. In OoT it is Navi's "Hey!" and "Listen!", swapping every few frames. MM has no Navi voice in its sound files, so Link makes Tatl's chime there.
- **Custom Sky.** For the duration, the sky is the picture the host picked. It shows wherever the game draws its normal day and night sky, so outdoors and not in places with a fixed backdrop or no sky. Each picture is on all four sides of the sky, cut to twice as wide as it is tall around its center, and its center square is overhead. When the prank ends the game loads its own sky again.
- **Navi Message.** The other player's Navi (Tatl in MM) flies in front of Link, stops him and opens her text box with the host's message, the same way the game does for her own forced hints. If she can't talk for 10 seconds (no fairy in the scene, or Link is busy), the message shows in a plain text box instead. It waits while a cutscene, a text box or an item get is going on. Up to three messages wait in line.

## Custom Sky pictures

Pictures can't be sent while playing (the client only carries a few bytes per message), so they are added when the seed is made and stored in the `.ootmm` patch file.

- In the app: Custom > Versus (1v1) > Pranks: Comedy shows four picture slots when Host Pranks and Custom Sky are on (`packages/gui/src/app/components/custom/PrankSkyPictures.tsx`). Any picture the browser can open works. The app converts it right away and shows one side of the sky as the game will draw it. The pictures are remembered like the other cosmetic files.
- They are stored as hidden cosmetic files `prankSky1` to `prankSky4` (`packages/core/src/cosmetics/custom.ts`, `hidden: true` keeps them off the Cosmetics tab), because that is the app's existing way to keep files and pass them to the generator. Unlike real cosmetics they are read when the seed is made, not when a patch is applied, so the person patching can't change them.
- From the command line: `cosmetics: { prankSky1: path }` in the config file takes a PNG or an already converted file.
- Format (`packages/core/src/prank-sky.ts`, `makePrankSky`): the game's own sky format, 0xC200 bytes. Four 128x64 sides then a 128x128 top, one byte per pixel, then 256 RGBA16 colors. The game only draws 125x63 (125x125 for the top) of each face. The picture gets 248 colors (median cut). Colors 0, 1, 128 and 129 are fixed markers and the first four pixels use colors 252 to 255, which is how the game code notices that the game loaded its own sky over the picture.

## How it works

MM's game code area is nearly full (see `upstream-sync.md`), so almost none of this is in the payload.

- **The module:** `src/common/ovl/actors/Custom_Pranks/pranks.c` is built like an actor overlay for both games, but it is not an actor. Its `.meta` type is 0x10. The generator (`lib/combo/pranks.ts`, called from `lib/combo/patch-build/index.ts`) adds it to the ROM only when pranks are on, and writes its ROM and link addresses, the address of its `PranksApi`, the duration and the picture count to the `PRANKS_INFO_OOT` / `PRANKS_INFO_MM` symbol (`PranksInfo` in `include/combo/pranks.h`).
- **The loader:** `src/common/pranks.c` (payload). `Pranks_Update` runs first in `Multi_Update`, every frame of play. The first time, it allocates the module in the fork's heap and loads it with the game's own `Overlay_Load` (OoT 0x800CCBB8, MM 0x8008501C), which also relocates it. It stays loaded until the console is reset. After that the payload calls the module through `gPranks` (update, receive, menu update, menu draw).
- **What must stay in the payload:** an overlay can't hold asm patches or exported symbols. So the loader, the routing in `multi.c` and `menu.c`, and the two hooks in `src/oot/patches/pranks.S` and `src/mm/patches/pranks.S` are in the payload. New pranks should go in the module and cost the payload nothing.
- **Sending:** like the Sabotage Shop, a WAL item entry, through `Multi_SendVersus` (which the shop now uses too). `to = PRANKS_TO` (0xFD, not a real world, so builds without pranks ignore it), the entry's `unused` byte is the prank (`PRANK_OP_*`), `gi` and `key` are its arguments, and `flags` is `OVF_RENEW` plus the sender's tag in bits 1 to 15 (from `Multi_SabotageId`). The client and server pass all of these through untouched. The module keeps a short send queue because the game sends one entry at a time.
- **Text:** 6 characters per entry (2 in `gi`, 4 in `key`), up to 8 entries. The entry's prank byte is 0x80 plus the chunk number, plus 0x40 on the last chunk. The receiver only accepts a text whose chunks all arrive in order from one sender, and replaces anything that isn't a printable ASCII character.
- **Receiving:** `MultiProcessMessageItemWAL` hands every `to == 0xFD` entry to the module. It drops its own entries coming back (same world and same tag) and checks the prank's toggle.
- **Voice:** a hook at the start of the game's sound function (OoT `Audio_PlaySfxGeneral` 0x800C806C, MM `AudioSfx_PlaySfx` 0x801A5CFC) swaps Link's voice sounds (OoT 0x6800 to 0x683F, MM also 0x6880 to 0x68FF) for the sound in `gPranksVoice` while it isn't zero. The module sets it every frame.
- **Sky:** the module loads the picture file over the game's two sky textures and its palette, in the game's own buffers, and loads it again whenever the markers are gone (the game reloads its sky when the time of day changes). It never does this while the game is paused, because MM's pause screens reuse the sky buffer, or while the game is loading sky files itself. MM also tints its sky, so a second MM hook on `Skybox_SetColors` (0x80143624) forces plain colors while `gPranksSky` is set. To end, it sets the game's "which sky is loaded" numbers to the value the game uses for "none", so the game loads its own again (MM's palette is put back directly).
- **Message:** the module sets Link's `naviTextId` (OoT, to -0x0140) or `tatlTextId` (MM, to -0x0224) every frame until the fairy's text box opens, then overwrites the text buffer with the host's message.
- **Host code and flag:** `Pranks_UpdateHostCode` in the module looks at the buttons pressed in every frame of normal play, before the game uses them, so it also sees the Start presses that pause and unpause. Entering the code sets `SAVE_FLAG_PRANKS_HOST` in the shared save flags (no change to the save layout). The page is `MENU_PRANKS` (0x41); `Sabotage_MenuNext` cycles through the shop and the pranks page before upstream's pages.
- **Spoiler log:** settings with `spoiler: false` in `custom.ts` (`customSpoilerHidden`) are skipped in the log's Settings list, and the log's settings string is written with them at their defaults (`lib/combo/spoiler.ts`). A seed with pranks and the same seed without produce the same spoiler log. The `.ootmm` file itself does hold the module and the pictures.

## Adding a prank

1. Add a toggle in `custom.ts` with `spoiler: false`, `cond: s => s.pranks` and the section of its kind as its category (`custom.versus.pranks.comedy`, or a new section in `CUSTOM_SECTIONS` for a new kind).
2. Give it a `PRANK_OP_*` number in `include/combo/pranks.h` (below 0x80).
3. In the module: an entry in the host list (`Pranks_Entries`, `kEntryNames`, `Pranks_MenuUpdate`), a case in `Pranks_Receive`, and its effect from `Pranks_Tick`.
4. Only if it needs to change game code that an overlay can't reach, add a hook to `patches/pranks.S` inside the `PG_CUSTOM_PRANKS` group, driven by a variable in `src/common/pranks.c`.

## Known limits

- Not tested in game or online.
- The session keeps every entry, and a save replays the ones it hasn't seen. A brand new save file joining an old session gets that session's old pranks again, one after the other (the same is true of the Sabotage Shop).
- The sky can show the game's own sky for a moment when the time of day changes, until the picture is loaded again. It doesn't show indoors or in areas with a fixed backdrop.
- If two hosts send a message at the same moment, their chunks mix and one or both messages are dropped.
- Host status is per save file, and anyone who knows the code can use it. Timers are not saved: a reset ends the voice and sky pranks.
- On a Singleplayer seed the players see each other as wisps, like with the shop.
- The client's console window prints every entry it relays, so someone watching it sees that something was sent (numbers only, and the message text is in pieces).
- Code space: the payload grows by about 0.7 KB in each game (the module itself is about 6 KB per game, outside the payload). See `upstream-sync.md`.
