# Fork rules

This is a personal fork of OoTMM. Read `CUSTOMIZING.md` first. For every change:

1. **Log it** in `CUSTOM_CHANGES.md`: add an entry at the top (below the marker comment) with the date, a title, where it shows in the app, what it does, and the files changed. `pnpm custom:log` and `pnpm custom:add` write entries in the right format.
2. **Expose it in the app.** Every new behavior gets a control (toggle, drop-down, number or multi-select) on the Custom page, defined in `packages/core/src/settings/custom.ts` with category `custom.general`, `custom.oot`, `custom.mm` or `custom.versus` (Versus: features where players mess with each other, made for 1v1). Do not add fork settings to `data.ts`; keeping them in `custom.ts` keeps upstream merges clean. A page can have titled groups of settings (`CUSTOM_SECTIONS` in `custom.ts`): on the Versus page every feature is one, and a new Versus setting takes its feature's group as its category (`custom.versus.shop`, `custom.versus.pranks`, ...); a setting with `spoiler: false` stays out of the spoiler log.
   A setting that belongs next to upstream options (like a cross-game item in Items > Extended Items) may use that upstream category instead, but still lives in `custom.ts`. See `docs/custom/cross-game-items.md`.
3. Toggles and drop-downs in `custom.ts` become C flags automatically (`CFG_CUSTOM_<KEY>` and `CFG_CUSTOM_<KEY>_<VALUE>`), see `packages/generator/lib/combo/confvars.ts`.
4. Run `pnpm typecheck` and `pnpm test` before pushing.
