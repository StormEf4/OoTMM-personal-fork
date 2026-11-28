#include <combo.h>

/*
 * Fork: Host Pranks (docs/custom/pranks.md).
 *
 * "Hey! Listen! Voice": AudioSfx_PlaySfx(u16 sfxId, ...). While gPranksVoice
 * is set, Link's voice in any form (0x6800-0x683f and 0x6880-0x68ff) plays
 * that sound instead (Tatl's chime: MM has no Navi voice).
 */
Pranks_VoiceHook:
    lhu     t0, gPranksVoice
    beqz    t0, 2f
     andi   t1, a0, 0xffff
    addiu   t1, t1, -0x6800
    sltiu   t2, t1, 0x40
    bnez    t2, 1f
     addiu  t1, t1, -0x80
    sltiu   t2, t1, 0x80
    beqz    t2, 2f
     nop
1:
    move    a0, t0
2:
    j       0x801a5d04
     sw     a0, 8(sp)           /* Displaced */

/*
 * "Custom Sky": Skybox_SetColors(SkyboxContext*, primR, primG, primB, envR,
 * envG, envB). MM tints its sky between these two colors, so while a sky
 * image is shown (gPranksSky) they are white and black, which draws the
 * image in its own colors.
 */
Pranks_SkyColorsHook:
    lbu     t0, gPranksSky
    beqz    t0, 1f
     sw     a1, 4(sp)           /* Displaced */
    li      t1, 0xff
    sb      t1, 0x222(a0)
    sb      t1, 0x223(a0)
    sb      t1, 0x224(a0)
    sb      zero, 0x225(a0)
    sb      zero, 0x226(a0)
    jr      ra
     sb     zero, 0x227(a0)
1:
    j       0x8014362c
     sw     a2, 8(sp)           /* Displaced */

PATCH_GROUP PG_CUSTOM_PRANKS
PATCH_START 0x801a5cfc
    j       Pranks_VoiceHook
     addiu  sp, sp, -8          /* Displaced */
PATCH_END

PATCH_START 0x80143624
    j       Pranks_SkyColorsHook
     nop
PATCH_END
PATCH_GROUP_END
