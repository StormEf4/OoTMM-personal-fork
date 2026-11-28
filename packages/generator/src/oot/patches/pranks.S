#include <combo.h>

/*
 * Fork: Host Pranks, "Hey! Listen! Voice" (docs/custom/pranks.md).
 *
 * Audio_PlaySfxGeneral(u16 sfxId, ...): while gPranksVoice is set, Link's
 * voice (0x6800-0x683f, adult then child) plays that sound instead. The
 * pranks module switches gPranksVoice between Navi's "Hey!" and "Listen!".
 */
Pranks_VoiceHook:
    lhu     t0, gPranksVoice
    beqz    t0, 1f
     addiu  t1, a0, -0x6800
    sltiu   t1, t1, 0x40
    beqz    t1, 1f
     nop
    move    a0, t0
1:
    j       0x800c8074
     sw     a0, 0(sp)           /* Displaced */

PATCH_GROUP PG_CUSTOM_PRANKS
PATCH_START 0x800c806c
    j       Pranks_VoiceHook
     andi   a0, a0, 0xffff      /* Displaced */
PATCH_END
PATCH_GROUP_END
