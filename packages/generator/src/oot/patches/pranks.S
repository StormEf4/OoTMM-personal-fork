#include <combo.h>

/*
 * Fork: Host Pranks (docs/custom/pranks.md).
 *
 * "Hey! Listen! Sounds": Audio_PlaySfxGeneral(u16 sfxId, ...), which every
 * sound effect goes through. While gPranksVoice.sfx is set, one sound plays
 * as that sound, and the function returns at once for the others until the
 * pranks module clears gPranksVoice.used: it does when that sound is over,
 * and switches between Navi's "Hey!" and "Listen!". Left alone: no sound
 * (id 0), and the bank of the ocarina's notes (0x5000).
 */
Pranks_VoiceHook:
    la      t2, gPranksVoice
    lhu     t0, 0(t2)
    beqz    t0, 1f              /* Off */
     srl    t1, a0, 12
    beqz    a0, 1f
     li     t3, 5
    beq     t1, t3, 1f
     lbu    t1, 2(t2)
    bnez    t1, 2f              /* One is playing */
     move   a0, t0
    sb      t0, 2(t2)           /* Not 0: the low byte of the sound */
1:
    j       0x800c8074
     sw     a0, 0(sp)           /* Displaced */
2:
    jr      ra
     nop

/*
 * "Custom Sky": Play_Draw's call of Environment_DrawSkyboxFilters(play),
 * right after it drew the sky. It goes to the pranks module once that is
 * loaded, which draws the sky it gave to a scene without one over the fog's
 * color (Pranks_SkyFilters).
 */
Pranks_SkyFiltersHook:
    lw      t9, gPranksSkyFilters
    jr      t9
     nop

PATCH_GROUP PG_CUSTOM_PRANKS
PATCH_START 0x800c806c
    j       Pranks_VoiceHook
     andi   a0, a0, 0xffff      /* Displaced */
PATCH_END

PATCH_START 0x8009c6e4
    jal     Pranks_SkyFiltersHook
PATCH_END
PATCH_GROUP_END
