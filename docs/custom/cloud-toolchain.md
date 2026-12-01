# Building like the app in a cloud session

The app is built inside the `ghcr.io/ootmm/toolchain` image (the tag is in `.github/workflows/ci.yml`, 1.4 on
2026-12-01). That image has the N64 compiler, `mips64-ultra-elf-gcc` 15.2.0 from PracticeROM's packages, and Node.js
25.6.1. `scripts/cloud-toolchain.sh` downloads those two parts of the image straight from the registry, with no Docker,
so a cloud session (or any x86-64 Linux machine) compiles the same bytes as the app.

Checked on 2026-12-01: a cloud Release build gave OoT 566,784 and MM 524,064 bytes, the same as the app build of PR #29
(app-88), and left `packages/core/src/enemy-memory-data.ts` unchanged. An enemy randomizer seed generated without any
of the old workarounds.

## Setting up a session

The cloud environment must reach `ghcr.io` and `pkg-containers.githubusercontent.com`. Elijah's Default environment
reaches `ghcr.io` through its package-manager setting and allows `pkg-containers.githubusercontent.com` since 2026-12-01. Then, from the repository root:

```sh
pnpm install
./scripts/deps.sh                      # ultralib
pnpm --filter @ootmm/tools build       # zovl
./scripts/cloud-toolchain.sh           # the app's compiler, about 20 seconds
export PATH=/opt/ootmm-toolchain/node/bin:$PATH   # the app's Node.js, for seeds
```

The compiler is unpacked in `/opt/ootmm-toolchain` and linked into `/usr/local/bin`. Node.js stays in
`/opt/ootmm-toolchain/node/bin` and is only used when it is first on `PATH` (it comes with its own `pnpm`). Running the
script again does nothing unless the tag in `ci.yml` changed. `PREFIX` and `BINDIR` change where things go.

## Building and generating seeds

Copy the ROMs to `roms/oot.z64` and `roms/mm.z64` (never commit them), then in `packages/generator`:

```sh
NODE_ENV=production pnpm build                                   # Release, like the app
NODE_ENV=production pnpm exec tsx ./lib/cli.ts --config my.yml   # seed in out/
```

- Build Release (`NODE_ENV=production`), like the app. A Debug build is about 13 KB bigger in MM: it fits again since
  the item names moved to the ROM (8,784 bytes free on 2026-12-01, `code-space.md`), but its sizes aren't the app's.
- The build prints `Payload oot:` and `Payload mm:` with the room left. These are the app's numbers now, so use them for
  code-space notes in `upstream-sync.md`.
- `enemy-memory-data.ts` and `oot-gameplay-memory-data.ts` stay as they are. If the build changes one of them, the
  change is real and belongs in the commit, like CI's "Enemy memory facts are stale" message says.
- With the app's Node.js on `PATH`, seeds need no `Uint8Array.toHex` polyfill.
- If `build/tree` was made by an older compiler, delete it first: CMake keeps the compiler path it found the first time.

## Before 2026-12-01

Cloud sessions built with Ubuntu's `gcc-mips-linux-gnu` (gcc 12) behind a wrapper. Its code was about 1.6% bigger, so
MM went over the limit, seeds needed limits raised by hand, enemy seeds failed the memory checks, and the numbers in
older notes (marked "gcc 12 measure") are a little higher than the app's. None of that is needed any more.
