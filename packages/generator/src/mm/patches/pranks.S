#include <combo.h>

/*
 * Fork: Host Pranks (docs/custom/pranks.md).
 *
 * "Hey! Listen! Sounds": AudioSfx_PlaySfx(u16 sfxId, ...), which every sound
 * effect goes through. While gPranksVoice.sfx is set, one sound plays as
 * that sound (Tatl's chime: MM has no Navi voice), and the function returns
 * at once for the others until the pranks module clears gPranksVoice.used,
 * when that sound is over. Left alone: no sound (id 0), and the bank of the
 * instruments' notes (0x5000).
 */
Pranks_VoiceHook:
    la      t2, gPranksVoice
    lhu     t0, 0(t2)
    beqz    t0, 1f              /* Off */
     andi   t1, a0, 0xffff
    beqz    t1, 1f
     srl    t1, t1, 12
    li      t3, 5
    beq     t1, t3, 1f
     lbu    t1, 2(t2)
    bnez    t1, 2f              /* One is playing */
     move   a0, t0
    sb      t0, 2(t2)           /* Not 0: the low byte of the sound */
1:
    j       0x801a5d04
     sw     a0, 8(sp)           /* Displaced */
2:
    jr      ra
     addiu  sp, sp, 8           /* The patch moved it */

/*
 * "Custom Sky": Environment_Draw's call of
 * Environment_DrawSkyboxFilters(play), right after the game drew the sky. It
 * goes to the pranks module once that is loaded, which draws the sky it gave
 * to a scene without one over the fog's color (Pranks_SkyFilters).
 */
Pranks_SkyFiltersHook:
    lw      t9, gPranksSkyFilters
    jr      t9
     nop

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

PATCH_START 0x800fe3c4
    jal     Pranks_SkyFiltersHook
PATCH_END
PATCH_GROUP_END
