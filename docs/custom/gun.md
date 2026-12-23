# The Gun (Hylian Flintlock)

Setting: Custom > General > Gun (`gun`, flag `CFG_CUSTOM_GUN`). Elijah's plan, in order: the Gun and its bullets (this
part), then NPCs that beg while aimed at and NPC kill checks, then Song of Healing zombies.

## The item

- `OOT_GUN` and `MM_GUN` in `data/defs/gi.yml`, added to the pool by `packages/logic/src/world/transform.ts` (one per
  game). They are in `REQUIRED` (`packages/logic/src/items/groups.ts`) so they are never replaced by junk. The logic
  never needs them (`has_gun` macro exists for later checks).
- Item ids: `ITEM_OOT_GUN` (0xaf) and `ITEM_MM_GUN` (0xc6) in `include/combo/data/items.h`.
- Owning it: `SAVE_FLAG_GUN_OOT` / `SAVE_FLAG_GUN_MM`. Add handler `IA_GUN` (0x81 since 2026-12-17, after upstream's `IA_OOT_SPELL_MASK` 0x80; `addItemGun` in
  `src/common/item/item_add.c`), param 0 = OoT, 1 = MM. It only fills an empty slot, it never replaces what is there.
- Slots: in OoT it shares the slingshot slot (cycle with L or C-Up in the pause menu, `kOotSlingshotGun` in
  `src/common/trade.c`, pause vertex index 6). The slingshot slot is child-only in vanilla, so
  `OotUpdateSlingshotSlotAgeReq` in `src/oot/ovl_patch/kaleido_scope.c` makes it ageless while it shows the Gun; toggling
  back to the slingshot takes it off adult Link's C buttons (current and stored) unless Ageless Slingshot is on. Because
  the slot can hold the Gun first, the progressive slingshot checks the bullet bag, not the slot (`progressive.c`). In MM
  it is the third item of the bow/slingshot slot (`kMmBowSlingshot`, flag bit 2). Human form only in MM.
- Using it: it reuses the slingshot's item action (OoT action 15, MM `PLAYER_CUSTOM_IA_SLINGSHOT`), told apart by
  `heldItemId`. It plays the race starting pistol (`NA_SE_SY_START_SHOT`) and uses one bullet.

## Model and pictures

- `packages/generator/lib/combo/custom/gun-model.ts`: the parts list of the Hylian Flintlock (724 triangles), turned
  into an F3DEX2 display list with vertex normals and a prim color per material (no textures). Round parts (barrel,
  bands, screws, balls, the carved stock) have a normal per corner, so the light rolls over them; flat ones are flat
  shaded. Finish: walnut with a darker inlay, blued and bright steel, brass, a dark bore, the Triforce on the left side.
- Custom objects (`custom-objects-builder.ts`, `buildFork()`): `EQ_GUN` (segment 0x0a, child/MM human hand),
  `EQ_GUN_ADULT` (the same in the adult hand; one object each so only the one drawn takes memory) and `GI_GUN` (segment
  0x06, the item get model, drawn with `Opa0` in `drawgi.yml`).
- Aiming (first person): the child's hand is the one he holds the slingshot with in Ocarina of Time, arm and all
  (`EQ_SLINGSHOT_RIGHT_ARM_STRETCHED`, since 2026-12-22 without the slingshot that is part of that model), then the Gun:
  `Player_GunFirstPersonChild` in OoT, `Player_CustomSlingshotFirstPerson` in MM. Until then MM drew the slingshot over the
  Gun, and OoT his closed hand, which is a plain box up close. The adult
  aims with his own forearm and fist in OoT, his bow arm in MM.
- A shot flashes at the muzzle, then leaves smoke that drifts up (`Gun_Smoke` in `src/common/gun.c`, the games' own dust
  effect).
- `data/assets/gun_icon.png` (32x32, rendered from the same parts list) and `gun_text.png` (128x16 item name) become
  `CUSTOM_GUN_ICON_ADDR` / `CUSTOM_GUN_TEXT_ADDR`.

## Bullets

- Each game has its own pouch: `gSharedCustomSave.gunBulletsOot` (moved there on 2026-12-17: upstream's OoT forms
  took the spare bytes of `gOotExtraAmmo` for their spell slots) and `gMmExtraAmmo.gunBullets` (max 20,
  `include/combo/gun.h`). The Gun comes empty. MM's pouch empties on the 3-day reset (`src/mm/save.c`).
- There are no bullet drops or bullet items. Bullets are only sold, always 10 for 80 Rupees, never shuffled or
  repriced:
  - OoT: the kneeling beggar in the Market (En_Hy type 5). Talking to him (A, no mask) shows 0x700C with a sellable
    bottle and 0x70ED without one; once Link owns the Gun, `EnHy_OfferBuyBottledItem` always picks 0x700C and
    `EnHy_TalkedTo` (called from `Player_TalkDisplayTextBox`) turns it into the offer. The Yes/No choice is read in a
    wrapper around `Npc_UpdateTalking` (`PATCH_CALL(0x80ae6404)`). Selling him bottles by presenting them works as before.
  - MM: the Clock Town bank man. Once Link owns the Gun, his menu's third choice is "Buy 10 bullets (80 Rupees)"
    instead of "Cancel" (a text box fits only three choices); B still cancels (`En_Ginko_Man.c`).

## Shots

- At the moment of firing, the projectile gets damage flags no vanilla projectile has: its seed flag plus normal arrow.
  OoT fires a vanilla En_Arrow (`DMG_SLINGSHOT | DMG_ARROW_NORMAL`); MM fires the fork's own seed,
  `Custom_SlingshotProjectile` (`1 << 0x10 | DMG_NORMAL_ARROW`). So it hits everything
  either can (eye switches, targets), and the pair of flags is how a gunshot is recognized (`Gun_MarkBullet`).
- Collider offsets are for the retail games, not the debug decomp: OoT 1.0 En_Arrow's collider is at 0x180 (Actor is
  0x13c; checked in `EnArrow_Init`), MM's custom seed's at 0x144 (Actor is 0x144).
- `Gun_ApplyHit`, called from the fork's collision damage pass (`src/common/collision_capacity.c`), gives any enemy
  (actor category `ENEMY`) hit by a gunshot damage equal to its remaining health (not 255, which wraps around for enemies
  that subtract it themselves) and the reaction its damage table has for a sword hit (a reaction of 0 means "no effect"
  for some enemies, like Like Likes). Bosses have their own category and take normal arrow damage. Majora's Remains
  move to the enemy category mid-fight and are skipped by id. Iron Knuckles (`ACTOR_EN_IK`) ignore gunshots entirely.
- Limits: enemies that ignore the collision damage and count hits their own way (OoT Gohma larvae, for one) still take
  their normal number of hits.

## Held item

- The Gun and the slingshot share an item action, so the game would not notice a switch between them in the pause
  menu while one is in hand: `comboToggleSlot` (`src/common/trade.c`) switches `heldItemId` too.
- Which model is in the hand comes from `Gun_InHand` (`src/common/gun.c`), not `heldItemId` alone, because
  `heldItemId` already names the next item during the put-away animation.

## Code space

MM payload: +1,696 bytes measured with the cloud's gcc 12 build (the app's compiler may differ a little). The app had
about 2.1 KB free, so roughly 450 bytes are left. OoT: +2,208 bytes.
