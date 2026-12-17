# Fierce Deity's Mask in OoT (retired 2026-12-17)

The fork's own Fierce Deity's Mask for OoT was removed on 2026-12-17 with the fork's other OoT transformation masks,
for upstream's own OoT forms, which use the same settings (`fierceDeityMaskOot`, `sharedMaskFierceDeity`) and the
same item number. Why, and what replaced what: `transform-masks.md`.

Upstream's Fierce Deity form is `ITEM_OOT_FORM_FIERCE_DEITY`, with its own sword beam (`Sword_Beam` actor) and
`agelessMaskFierceDeity`. The fork's code (`src/oot/fierce_deity.c`, the beam graphics file
`CUSTOM_FD_BEAM_DATA_ADDR`) is in git history up to commit `a2f59b710`, with this file's full notes.
