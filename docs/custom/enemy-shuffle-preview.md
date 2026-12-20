# Enemy shuffle preview

Upstream OoTMM is building an enemy randomizer (this fork is merged up to upstream preview commit `1d0362b`, 2026-11-30; earlier merges were `afc74a6c` and `d5e19be6`, from before upstream rewrote the branch) on its `preview/enemy-shuffle` branch (https://github.com/OoTMM/OoTMM/tree/preview/enemy-shuffle). Any enemy can become another one, in OoT and in MM, and there's an option to bring MM enemies into OoT and OoT enemies into MM. It isn't in upstream's `master` or in any release yet.

Elijah asked for a test build with it (2026-11-25), on the branch `claude/project-thread-oc38hb` (pre-releases `test-58` to `test-61`). On 2026-11-27 he asked to merge it into master, so it is now in the main app. The plan is to keep fixing it in the fork until upstream releases the enemy shuffle, then switch to upstream's version: when upstream merges it into its `master`, take it through a normal upstream sync (`upstream-sync.md`), let upstream's code win where it conflicts with the fork's temporary fixes, and carry over only the fork changes in the table below that are still needed.

## Where it shows in the app

A new **Enemies** page (sword icon, between Entrances and Advanced) with upstream's settings:

- Enemy Randomizer (OoT) and (MM), or Mini Boss Only for either game
- Enemy Placement (OoT/MM): Individual (each enemy on its own) or Grouped (every enemy of one kind in an area becomes the same thing)
- Shuffle Laggy Enemy Spawns (MM Leevers and Boes)
- Gold Skulltula Enemy Shuffle, Include Minibosses, Keep Original Minibosses Vanilla, Mini Boss Shuffle Type
- Bari Shuffle and Eeno Shuffle (what they split into)
- Cross-Game Enemies
- Enemy Soul Ghosts (moved here from the souls settings)

Since the 2026-11-30 re-merge upstream's **Cosmetics** page is new too: player models for MM as well as OoT, player voice packs for both games, and equipment files per game. The fork's Fairy Companion option is still in the list at the top, and the Custom Sky picture slots stay on Custom > Versus.

These are upstream settings, so they live in upstream's `data.ts`, not in `custom.ts`.

## What the fork had to change

| What | Why | Where |
|---|---|---|
| Pot God actor id `0x003` -> `0x180` | Upstream now uses OoT actor `0x003` for `ACTOR_ENEMY_POE_ENCOUNTER`. `0x180` is unused in vanilla OoT and by upstream (MM's `0x180` is a different table). | `include/combo/actor_id.h` |
| Pot God watcher actor id `0x006` -> `0x161` (2026-11-30) | Upstream's rewritten preview uses OoT actor `0x006` for `ACTOR_ENEMY_POE_COMPOSER`, and fills the other empty OoT slots from the bottom up; it also takes `0x1aa` for the Snapper mount (`include/combo/enemy_snapper_mount.h`, not in `actor_id.h`). `0x161` is empty in vanilla OoT and unused by upstream. A clash doesn't crash: every seed stops with "Duplicate actor overlay slot". To see every OoT actor id in use, read the type and id words of each `build/tree/*/oot_ovl_*.zovlx` header. | `include/combo/actor_id.h` |
| OoT code area `0x80000` -> `0x90000` | The fork's OoT code plus upstream's enemy shuffle code is 570 KB with the cloud's gcc 12 (a little less with the real toolchain), over the 512 KB upstream reserves. | `include/combo/defs.h`, `lib/build.ts`, `lib/build/payload-size.ts`, `lib/combo/patch-build/index.ts`, `lib/combo/randomizer/enemies.ts` (`verifyNativeActivationSource`) |
| OoT enemy arena moved to `0x80490000` and shrunk by `0x6000` to `0xfa000`; OoT gameplay pool moved to `0x8058a000` and shrunk by `0xa000` to `0x76000` | Upstream puts its enemy memory right after the OoT code (`0x80480000`, then the gameplay pool, then the audio heap at `0x80600000`), so the bigger code area had to come out of them. Both still pass upstream's own checks: arena 8 KB above `selectedEnemyBytes + nativeReserve`, pool 15 KB above two copies of the custom models plus `contiguousReserve`. The per-room enemy budget is unchanged. | `include/combo/oot_gameplay_memory.h`, `src/oot/enemy_arena.c`, `packages/core/src/oot-gameplay-memory-data.ts` (`arenaBytes`, `customReserve`, `customBase`), `lib/combo/enemies/overlay.ts` (`installOotEnemyNativeArena`) |
| MM Giant's Mask Anywhere hooks share one register save/restore routine | MM code was over its limit too (upstream already raised it to `0x80000`). The hooks used to inline about 230 bytes of saves and loads each; now they call `GiantMask_SaveRegs` / `GiantMask_RestoreRegs`. Same registers, same frame layout, so the hooks behave the same. Saves about 4.5 KB. | `src/mm/patches/giant_mask_anywhere.S` |
| Reroll the enemies when a seed keeps failing | Fix for an upstream preview bug, see "Seeds tested in the cloud" below. With the enemy shuffle on, after 20 failed item placements, or 5 failed entrance tries on a world kept from an enemy fight reroll, the generator throws `EnemyRerollError` and the pipeline starts over with a fresh enemy plan and fresh entrances. It also starts over when upstream's enemy planner gives up fitting a scene in memory (`EnemyMemoryAllocationError`, "bounded selected-enemy resource search exhausted"). All of these share upstream's 16-attempt limit for fight rerolls. Nothing changes with the enemy shuffle off. Drop it once upstream fixes the cause. | `packages/logic/src/error.ts`, `pipeline.ts` (`solvedWorldState`), `solver/solve.ts` (`retry`), `solver/entrances.ts` (`run`), `packages/core/src/index.ts` (exports `EnemyMemoryAllocationError`) |
| The app's item and location lists place no enemies | Was a fork port of upstream's fix (PR #26, 2026-11-30): the app rebuilds these lists after every settings change, the rebuild placed every enemy (26 seconds to over 2 minutes each), and a generation waits behind every rebuild, so the app sat on "Preparing generator…" for minutes. Since the 2026-11-30 re-merge this is upstream's own code (`settingsListData`, `settingsListsOnly`, and a soul list that depends on the settings only). The fork keeps only its test, which fails when the lists place enemies. | test `packages/logic/tests/custom/settings-lists.test.ts` |
| Fairy Companion textures moved out of the game code (2026-11-30) | Upstream's rewritten preview made MM's code about 2 KB bigger, which put it over the limit together with the fork's features. The Furby and glow textures (3 KB) were compiled into both games' code; they are now files in the custom keep (`CUSTOM_KEEP_FAIRY_FURBY_TEXTURE`, `CUSTOM_KEEP_FAIRY_GLOW_TEXTURE`), drawn through segment 8. See `fairy-cosmetics.md`. | `data/static/fairy_furby.rgba16.bin`, `fairy_glow.i8.bin`, `lib/combo/custom/index.ts` (`forkAssetsKeep`), `src/common/fairy_companion.c`, `docs/custom/tools/furby.py` |
| Fierce Deity (OoT) beam graphics come from a file of their own (2026-11-30) | Upstream's new MM equipment cosmetics can replace MM's `gameplay_keep` with a patched copy at another address and remove the original. The fork read the sword beam out of the original at run time, so the beams would have been invisible with such a cosmetic. The generator now copies the range from the vanilla ROM (`CUSTOM_FD_BEAM_DATA_ADDR`). See `fierce-deity.md`. | `lib/combo/custom/index.ts` (`forkExtractedFiles`), `src/oot/fierce_deity.c` |
| MM `Player.c`: upstream's new attack record uses the fork's damage flags | Upstream now records every melee swing for its enemies (`comboEnemyMeleeFlags`) in the same wrapper where the fork changes the damage flags for the Giant's Mask and Fierce Deity. The record gets the fork's flags, so enemies see the attack Link really makes. | `src/mm/actors/Player.c` |
| App workflow can publish a test pre-release | Running "Build My App" by hand on a branch other than master publishes a pre-release `test-<run>`. Pre-releases never become "latest". | `.github/workflows/my-app.yml` |

If upstream changes any of these numbers, every place in the table must move together. Upstream's checks catch most mismatches when a seed is generated (they throw instead of crashing the game).

### Merge conflicts resolved

First merges (2026-11-25/26):

`actor_id.h` (took upstream's file, added the Pot God ids), `En_Item00.h` and both `En_Ishi.c` (upstream `master` replaced `EnItem00_DropCustomNoInertiaEx` with `EnItem00_DropCustomEx(..., XFDROP_NO_INERTIA)`; the enemy branch's small-rock drop now uses the new call), `custom.h` (regenerated from the ROMs; the fork's Zora fins and Deku bubble objects are now `0x2056`/`0x2057`, after upstream's), `custom-objects-builder.ts` (kept upstream's Redead dances and the fork's `buildFork`), `build.ts` (both the fork's payload check and upstream's enemy memory refresh), `link_mm.in`, MM `Player.c` (upstream's Dark Link wrapper calls `Player_Update`; the Giant's Mask after-update runs right after it), `Generator.tsx` (both the Enemies and Custom pages).

Re-merge of the rewritten preview (2026-11-30), where upstream's side won unless noted:

- Upstream's new extended-flag calls (`XflagQuery`, `Xflag_Lookup`, `Xflag_Init` returning an id) in every pot, crate, rock, grass, icicle and snowball actor, `En_Item00` and `xflags.c`/`.h`. The fork's Pot God reward code (`src/oot/play/pot_god.c`) was moved to `XflagQuery`.
- `world/builder.ts`, `world/transform.ts`, `pipeline.ts`: upstream's version of the settings lists and the soul pool; the fork keeps its reroll code in `pipeline.ts` (`EnemyRerollError`, `EnemyMemoryAllocationError`).
- `Cosmetics.tsx`: upstream's new page. It lists its file slots by name, so the fork's hidden Custom Sky slots still only show on the Custom page.
- Both sides kept: `generator.ts` and `patch-build/index.ts` (`prankSkies` and `mmModelReserve`), `src/oot/actors.c`, `packages/core/src/index.ts` (exports), `cosmetics/util.ts`, `cosmetics/index.ts` (`applyFairyStyle`), MM `Player.c` (table above), `actor_id.h` (table above).
- `custom.h` regenerated from the ROMs, `enemy-memory-data.ts` taken from upstream (never from a cloud build).

## Building and generating seeds in the cloud

The build runs `refreshEnemyMemory`, which measures every enemy overlay and rewrites `packages/core/src/enemy-memory-data.ts` when it isn't in CI; CI (`CI=true`) fails with "Enemy memory facts are stale" if the committed numbers don't match. Since 2026-12-01 cloud sessions build with the app's own compiler (`scripts/cloud-toolchain.sh`, see `cloud-toolchain.md`), so the cloud measures the same numbers as CI: a change the build makes to that file (or to `oot-gameplay-memory-data.ts`) is real and belongs in the commit. Enemy shuffle seeds generate in the cloud with no local-only tweaks. If CI ever does fail with that message, its log lists the right numbers (`Enemy memory: <overlay>: old -> new`).

Before that, cloud sessions used Ubuntu's gcc 12, which made bigger overlays and code: the memory files could not be committed from a cloud build, and enemy seeds needed the MM limit raised in several files and the memory checks turned off. None of that is needed now.

## Seeds tested in the cloud (2026-11-25)

| Settings | Seed | Result |
|---|---|---|
| Enemy shuffle in both games | `enemytest1` | Generated, under 1 min |
| Grouped mode, Enemy Souls (OoT, MM, lens ghosts), Pot God with its arena | `enemytest3` | Generated, 1 min |
| Fork customs (Giant's Mask, Fierce Deity, transform masks in OoT, Magic Hookshot, progressive infinite magic, Pot God with warp song and arena, boss health bar) plus enemy shuffle in both games | `enemytest3` | Generated |
| Fork customs without enemy shuffle | `enemytest2` | Generated |
| Enemy shuffle in both games, nothing else | `enemytest2` | Failed before the reroll fix; now generates in 2.5 min (1 enemy reroll) |
| Every enemy option (minibosses, Cross-Game, Gold Skulltulas, Bari, Eeno), with and without every fork custom | `enemytest2` | Failed before the reroll fix; now generates in about 17 min (13 fight rerolls, 1 enemy reroll) |
| Every enemy option plus every fork custom | `enemytest3`, `4`, `6` | Generated in 2 to 10 min |
| Every enemy option plus every fork custom | `enemytest5` | Failed before the memory reroll fix ("OoT scene 83: bounded selected-enemy resource search exhausted"); now generates in 25 min (8 fight rerolls, 1 memory reroll) |

Times are from the cloud with up to three seeds generating at once, and the cloud uses gcc 12 overlay sizes (bigger than the real app), so the memory planner has less room here than in the app.

All the failures were upstream preview bugs, not fork ones: the same seeds failed with no fork settings at all.

- With `enemytest2`, MM's regular Big Poe became a Red-Ice ReDead. That swap (a "restore" row in `makeSupplementalEnemyPlan`) has no logic name, so upstream's "Rerolling impossible enemy fights" check never sees it. Its fight is ANDed into the whole Poe soul (`enemySoulSpecializations`), so *MM Ghost Hut HP* and *Beneath The Graveyard Dampe Chest* needed blue fire, which MM doesn't have. The solver retried the same world 100 times and gave up.
- With every enemy option, upstream rerolls impossible fights many times. Each reroll keeps the last world's entrances, which makes the entrances pass run its full check, and for some enemy plans that check can't place the dungeon rewards. The same world was retried up to 1,000 times (20+ minutes) without changing.
- With `enemytest5`, upstream's OoT planner couldn't fit the Graveyard's enemies in memory in 8 tries and stopped the whole seed.

The fork's reroll fix (table above) turns all three into a fresh enemy plan instead. What's still upstream's: seeds with every enemy option take a long time because each fight reroll rebuilds the whole world.

## Seeds tested in the cloud after the re-merge (2026-11-30)

| Settings | Seed | Result |
|---|---|---|
| Enemy shuffle in both games | `remergeA` | Generated in 45 s |
| Enemy shuffle in both games (the seed that failed on the first preview) | `enemytest2` | Generated in 1 min (2 fight rerolls) |
| Enemy shuffle with minibosses, Gold Skulltulas and Cross-Game, Enemy Souls in both games, pot shuffle in both games, every fork custom (Giant's Mask, Fierce Deity, transform masks in OoT, Magic Hookshot logical, progressive Infinite Magic, Pot God with warp song, boss health bar, Sabotage Shop, Host Pranks) and the Fairy Companion cosmetic | `remergeB2` | Generated in 3.5 min (2 fight rerolls) |
| The same without pot shuffle | `remergeB` | Fails with "There are more items than places to put them": Enemy Souls with Cross-Game Enemies add 137 souls, and with the fork's items that is more than the 537 free locations of the default settings. Not a bug: turn on another shuffle (pots were enough) |
| Every enemy option (minibosses, Cross-Game, Gold Skulltulas, Bari, Eeno, laggy spawns) | `remergeC` | Generated in 6 min (3 fight rerolls; upstream's planner now retries a placement that doesn't fit in memory by itself, up to 8 times per world) |

The first seed after the merge stopped with "Duplicate actor overlay slot" for the Pot God's watcher, see the table above.

## Re-merging upstream's newer preview commits

Re-merges so far: 2026-11-26, `afc74a6c` -> `d5e19be6` (9 commits: death crash fix, Wizzrobe drawing, Snapper death color, spawn rules rewritten into `data/enemy-logic/spawn-encounters.yml`, animation dedupe). No conflicts; MM code grew about 3.6 KB (gcc 12: 525,448 bytes, so a cloud build needs the MM limit raised locally, see below).

1. `git fetch https://github.com/OoTMM/OoTMM.git preview/enemy-shuffle` and merge it into a `claude/...` branch made from master. If upstream force-pushed the branch again (it did on 2026-11-30: the branch became upstream `master` plus one squashed commit, so the last merged commit was no longer an ancestor and a plain merge gave an add/add conflict in every enemy file), merge with the old preview commit as the base instead: `X=$(git commit-tree <new preview>^{tree} -p <last merged preview commit> -m base)`, `git cherry-pick -n $X`, resolve, then record it as a real merge (`git commit-tree` with the branch and the new preview commit as parents) so the next merge has a proper base. A full clone is needed (`git fetch --unshallow`).
2. Check every row of the table above still holds (grep for `0x80480000`, `0x80580000`, `0x100000`, `base + 0x80000` and `0x003`, and check the OoT actor ids as in the watcher row).
3. Build with the ROMs, generate seeds with the enemy shuffle on, then restore `enemy-memory-data.ts`.
4. Optionally run "Build My App" on the branch for a test pre-release, then open a PR to master.

## Upstream's preview on 2026-12-17 (not merged yet)

Upstream force-pushed `preview/enemy-shuffle` again: head `1bff33a` is upstream `master` `d1f831d` plus 72 commits (the fork has `1d0362b`, no longer an ancestor, so re-merge with the synthetic base above). Upstream `master` itself was synced on 2026-12-17 without it; that sync updated six of the preview's rule tables by hand (`upstream-sync.md`, "Enemy randomizer rule tables").

Besides enemy fixes, door randomizer options, permadeath and gloom hearts, it now has upstream's own OoT transformation forms (Deku, Goron, Zora, Fierce Deity; `src/oot/player_forms.c`, `Form_Strike_*` actors), which overlap the fork's OoT masks:

- Settings: upstream adds `dekuMaskOot`, `sharedMaskDeku`, `fierceDeityMaskOot` and `sharedMaskFierceDeity`, the same keys as the fork's in `custom.ts`, plus `goronMaskOot`, `zoraMaskOot` and `ageless*` options.
- OoT item ids: upstream's `ITEM_OOT_FORM_DEKU` .. `ITEM_OOT_FORM_FIERCE_DEITY` take `0xaa`-`0xad`, the numbers of the fork's Giant's, Fierce Deity, Deku and MM Goron masks.
- `ComboContext` (`include/combo/context.h`): upstream adds `musicDungeon` and `waterReturn` where the Host Pranks keep `prank[3]`.
- Elegy fixes in `Custom_Torch2.c`, where Elegy Statue Hints hook in; new soul pages in `include/combo/menu.h` (keep `MENU_SABOTAGE`/`MENU_PRANKS` above `MENU_MAX`); a new OoT payload size formula in `include/combo/defs.h`.

A trial re-merge on top of the 2026-12-17 sync had 68 conflicting files. Before it, decide what happens to the fork's OoT Deku, Goron, Zora and Fierce Deity masks.

## What to test in game

Nothing here has been played yet. Most useful first:

1. Enemy shuffle on, a few overworld areas and one dungeon in each game.
2. The Pot God fight with the enemy shuffle on and off (Pot House and Hellfire Arena), because its actor id moved and the object loading code it uses was rewritten upstream.
3. Giant's Mask Anywhere in MM (walk, jump, swim, climb a ledge, dive), because its hooks were shrunk.
4. Cross-Game Enemies, then the Grouped mode and Enemy Souls.
