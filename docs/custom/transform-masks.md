# MM transformation masks in OoT (retired 2026-12-17)

The fork's own Deku, MM Goron and MM Zora transformation masks for OoT were removed on 2026-12-17, when upstream's
newer enemy randomizer preview was merged (`enemy-shuffle-preview.md`). That preview brings upstream's own OoT
transformation forms, built the same way (MM models, animations and moves in OoT), and it took the same setting names
and the same OoT item numbers as the fork's masks, so the two could not both stay. Elijah left the choice to Claude
("do what is best"): upstream's forms were kept, because upstream maintains them and every later sync would
otherwise conflict on them.

## What to use now

Items > Extended Items > Cross-Game Masks, upstream's settings (they live in upstream's `data.ts`):

| Before (fork, `custom.ts`) | Now (upstream) |
|---|---|
| `dekuMaskOot`, `sharedMaskDeku` | same keys: `dekuMaskOot` is now Off / On / On with Deku Flowers |
| `goronMmTransformMaskOot`, `sharedMaskGoronMmTransform` (a separate "MM Goron Transformation Mask") | `goronMaskOot` (OoT's own Goron Mask transforms) and `sharedMaskGoron` |
| `zoraMmTransformMaskOot`, `sharedMaskZoraMmTransform` (a separate "MM Zora Transformation Mask") | `zoraMaskOot` (OoT's own Zora Mask transforms) and `sharedMaskZora` |
| `fierceDeityMaskOot`, `sharedMaskFierceDeity` | same keys |
| none | `agelessMaskDeku`, `agelessMaskGoron`, `agelessMaskZora`, `agelessMaskFierceDeity` (Items > Ageless) |

Saved settings with the old fork-only keys are ignored by the app. Upstream's forms have their own Deku bubble, water
hops and flowers, Goron roll with spikes and pound, Zora swim and fins, and the Fierce Deity beam
(`src/oot/player_forms.c`, `src/oot/form_combat.c`, the `Form_Strike_*`, `Deku_Bubble`, `Zora_Fin`, `Sword_Beam`
actors). Their items are `ITEM_OOT_FORM_DEKU` .. `ITEM_OOT_FORM_FIERCE_DEITY` (`0xaa`-`0xad`), used from their own
spell slots (`IA_OOT_SPELL_MASK`).

The fork's Giant's Mask in OoT stays (`giant-mask.md`): it now uses upstream's form hooks, and Link can't grow while
he wears a form.

## The old code

Everything the fork had (`src/oot/transform_mask.c`, `src/oot/patches/transform_mask_oot.S`, the Zora fins and Deku
bubble custom objects, the imported MM animations in `data/defs/link-animations.yml`) is in git history: the last
fork commit with it is `a2f59b710`, and this file's earlier version there has the full notes.
