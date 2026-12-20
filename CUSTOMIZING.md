# Customizing this fork

This fork runs the same generator as ootmm.com on your own computer, with a **Custom** page for your own settings.

## Use the app (easiest)

Download the zip for your computer from https://github.com/StormEf4/OoTMM-personal-fork/releases/latest, unzip it, and open the `ootmm` app inside. It opens straight to your generator, with the Custom page. Drag your ROMs in just like on ootmm.com. Keep `resources.neu` next to the app.

- Windows: `ootmm-win_x64.zip`. If Windows warns you, click "More info" then "Run anyway".
- Mac: `ootmm-mac_arm64.zip` (Apple Silicon) or `ootmm-mac_x64.zip` (Intel). The first time, right-click the app and choose Open.
- Linux: `ootmm-linux_x64.zip`.

Every change merged into `master` builds a new version automatically (`.github/workflows/my-app.yml`, in the repo's Actions tab). Download it again to get your latest changes. The General page shows the version as `custom-<commit>`.

## Run it from the code (for developing)

One-time setup (Linux, WSL2 on Windows, or the repo's DevContainer in VS Code):

1. Put your ROMs in `roms/`: `oot.z64` (OoT U or J 1.0) and `mm.z64` (MM U), both big-endian.
2. Run `./scripts/setup.sh` to install the toolchain and dependencies.

Then, any time:

| Command | What it does |
|---|---|
| `pnpm local` | Builds the game patches and opens the full app at the URL it prints (usually http://localhost:5173). You can generate seeds here exactly like on ootmm.com. |
| `pnpm local:ui` | Starts only the website, without building the patches. Fast, and needs no ROMs or toolchain, so it is handy for checking how a new setting looks. Generating a seed needs `pnpm local`. |

## Add a setting

Run `pnpm custom:add` and answer the questions: which game, the name, the description, and the kind of control (toggle, drop-down, number or multi-select). It then:

- adds the setting to `packages/core/src/settings/custom.ts`, so it appears on the Custom page under General, Ocarina of Time, Majora's Mask or Versus;
- adds an entry to `CUSTOM_CHANGES.md`;
- prints the game flag(s) the C code can check.

Restart `pnpm local` (or refresh `pnpm local:ui`) to see it. You can also edit `custom.ts` by hand; its comment at the top explains the format.

A Custom page can also have titled groups of settings (`CUSTOM_SECTIONS` in `custom.ts`), each drawn as a card. A setting goes in a group by using the group's key as its category. A group can name its on/off setting as its `toggle`: the app then shows that setting as the card's title, with the group's other settings below it. A group can sit inside another group (its `parent` is that group's key) and is then drawn inside the card, under a line. The Versus page works this way: "Rupee Sabotage Shop" (`custom.versus.shop`) and "Host Pranks" (`custom.versus.pranks`) are cards, and "Comedy" (`custom.versus.pranks.comedy`) is a group inside Host Pranks. On a page with groups, `pnpm custom:add` asks which group the setting goes in and writes the group's key as its category, a `cond` on the group's toggle (so the setting is greyed out while the feature is off) and `spoiler: false` when the toggle has it. A new Versus feature gets a group of its own: add an entry to `CUSTOM_SECTIONS` with `parent: 'custom.versus'` and the feature's on/off setting as `toggle`, and give that setting and its options the group's key as category. `packages/logic/tests/custom/custom-page.test.ts` checks all of this. A setting with `spoiler: false` is left out of the spoiler log.

## Make the setting do something in the game

A new setting is only a control until code reads it. There are three places code can read it:

- **C patches** (`packages/generator/src/oot/`, `src/mm/`, `src/common/`): toggles and drop-downs on the Custom page are sent to the game automatically.
  - A toggle `fasterEpona` is `Config_Flag(CFG_CUSTOM_FASTER_EPONA)`.
  - A drop-down `eponaSpeed` set to `double` is `Config_Flag(CFG_CUSTOM_EPONA_SPEED_DOUBLE)`.
  - The game has room for about 149 more flags in total (counted 2026-11-25; 88 on 2026-12-19), and each drop-down option uses one. Numbers and multi-selects don't use any; read those from TypeScript. A toggle the game reads another way can skip its flag with `confvar: false` (the Chaos page's switches, read from `CHAOS_CONFIG`).
- **Logic YAML** (`data/world/`, `data/macros/`): `setting(fasterEpona)` or `setting(eponaSpeed, double)`.
- **TypeScript generator or logic** (`packages/generator/lib/`, `packages/logic/src/`): `settings.fasterEpona`.

Hooking new C code into the game is the hard part; "Giant's Mask Anywhere" (`packages/generator/src/mm/giant_mask.c` and `src/mm/patches/giant_mask_anywhere.S`, see its `CUSTOM_CHANGES.md` entry) is a full worked example of a setting that changes the game. Assembly hooks that should only apply when a setting is on go in their own patch group (`patch-build/group.ts` and `patch-build/index.ts`).

More reference notes live in `docs/custom/`:

- [cross-game-items.md](docs/custom/cross-game-items.md): every file to touch to bring an item into the other game, with a shared version (worked example: Giant's Mask in OoT). It also covers checking C code without the N64 toolchain.
- [giant-mask.md](docs/custom/giant-mask.md): how the Giant's Mask works in both games, what is scaled, the OoT movement hooks, and the game addresses used.
- [transform-masks.md](docs/custom/transform-masks.md) and [fierce-deity.md](docs/custom/fierce-deity.md): the fork's OoT transformation masks and Fierce Deity, retired on 2026-12-17 for upstream's OoT forms; which upstream settings replace them.
- [boss-kit.md](docs/custom/boss-kit.md): the OoT boss kit for custom boss fights: arenas, cutscene camera, object and effect helpers, health bar, and how to add a fight.
- [oot-addresses.md](docs/custom/oot-addresses.md): finding OoT 1.0 addresses without the ROM (rebuilt from the decomp), and the rules for hooking the player overlay.
- [multiplayer.md](docs/custom/multiplayer.md): playing Multiworld and Co-op with this fork: Project64-EM, building every ROM in this app, why the fork's items and bosses stay in sync, and the known limits.
- [upstream-sync.md](docs/custom/upstream-sync.md): bringing upstream OoTMM into the fork, the spots that conflict every time, and how much game code space (payload) is left.
- [sabotage-shop.md](docs/custom/sabotage-shop.md): the Rupee Sabotage Shop for 1v1 races (Custom > Versus): how to play it on a Singleplayer or Multiworld seed, the effects, how purchases travel through the multiplayer client, and the known limits.
- [pranks.md](docs/custom/pranks.md): Host Pranks for 1v1 (Custom > Versus): the host code and host menu, the Comedy pranks (Hey! Listen! voice, Custom Sky pictures, Navi Message), the Versus module that keeps them, the Sabotage Shop and the Fairy Companion out of the full MM code area, how they stay out of the spoiler log, and how to add a prank.
- [chaos-mode.md](docs/custom/chaos-mode.md): Chaos Mode (Custom > General, and the Custom > Chaos page shown while it is on, with a switch and a length for each effect): a random effect every few seconds like GTA V's Chaos Mod, the 533 effects (and the ones not built yet), the effect packs (Fun, Plus, Meme, Dare, Show and Brawl) that hold the newer ones, the settings and their file in the ROM, the Chaos module and its hooks, how it changes controls, Link, the picture and the world and puts them back, and how to add an effect (a new effect always goes on the Chaos page too).
- [elegy-hints.md](docs/custom/elegy-hints.md): Elegy Statue Hints (Custom > General): the item list an Elegy statue offers, the ROM table the generator writes, the tiny payload spawn hook, and the overlay actor that runs the talk.
- [code-space.md](docs/custom/code-space.md): the payload (each game's resident code) and its limit, measuring it (`scripts/payload-usage.py`), what was moved out of it, and where new features should go instead. MM has about 5 KB left (2026-12-18).
- [payload-emu.md](docs/custom/payload-emu.md): checking game text without playing: `scripts/payload-emu/` runs the payload's compiled code out of a ROM in a CPU emulator, and `item_names.py` writes every text that names an item, for every item, so two builds can be diffed.
- [cloud-toolchain.md](docs/custom/cloud-toolchain.md): building with the app's exact compiler in a cloud session (`scripts/cloud-toolchain.sh`), and generating seeds there.
- [enemy-shuffle-preview.md](docs/custom/enemy-shuffle-preview.md): the test branch with upstream's enemy randomizer preview: what the fork had to change (Pot God actor id, OoT memory layout, MM code size), how to re-merge upstream's newer preview commits, and what to test.

A custom setting can also use an upstream category when it belongs next to upstream options, as long as it stays in `custom.ts`. The Giant's Mask (OoT) settings use `items.extensions.crossGame.masks`, so they show in Items > Extended Items > Cross-Game Masks with the other masks.

## Log every change

Every change goes in `CUSTOM_CHANGES.md`, newest first, including where it shows up in the app. `pnpm custom:add` does this for new settings; for anything else run `pnpm custom:log`. The app shows the log under Custom > Change Log.

## Check your work

- `pnpm typecheck` checks the TypeScript.
- `pnpm test` runs the logic tests.
