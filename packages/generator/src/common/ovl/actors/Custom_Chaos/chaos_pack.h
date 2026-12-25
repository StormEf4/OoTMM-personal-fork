#ifndef CUSTOM_CHAOS_PACK_H
#define CUSTOM_CHAOS_PACK_H

/*
 * Fork: Chaos Mode's effect packs (CHAOS_PACKS in combo/chaos.h): what every
 * pack includes. A pack is loaded anywhere there's room, and uses what the
 * Chaos module exports by name: the helpers of chaos_lib.h and chaos_3d.h, and
 * gChaosState (loading it puts in where they are: Chaos_LoadModule in
 * src/common/chaos.c). The rest of the module is its own: a pack that uses it
 * by mistake doesn't link.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_lib.h"

/*
 * What makes a pack, once, in its entry file: its number (CHAOS_PACK_...) and
 * its parts, in order (ChaosPart in chaos_local.h). Type 0x12: not an actor
 * (lib/combo/randomizer/custom-chaos.ts adds it to the ROM)
 */
#define CHAOS_PACK(pack, ...) \
    static const ChaosPart* const kParts[] = { __VA_ARGS__, NULL }; \
    __attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, (pack), (void*)kParts }

/* What the first lists' effects call the module's helpers */
#define ChaosFx_Slot        Pack_Slot
#define ChaosFx_Running     Pack_Running
#define ChaosFx_Rand        Pack_Rand
#define ChaosFx_RandF       Pack_RandF
#define ChaosFx_End         Pack_End
#define ChaosFx_Explode     Pack_Explode
#define ChaosFx_Arrow       Pack_Arrow
#define ChaosFx_LiveEnemy   Pack_LiveEnemy
#define ChaosFx_Enemies     Pack_Enemies
#define ChaosFx_SetHealth   Pack_SetHealth
#define ChaosFx_EnemyCount  Pack_EnemyCount
#define ChaosLink_Trip      Pack_Trip
#define ChaosLink_Fling     ChaosBase_Fling
#define ChaosLink_SafeFall  ChaosBase_SafeFall
#define ChaosScreen_Flash   ChaosBase_Flash

/* In Link's head limb hook: his head's frame, for 3D parts put on it: +x the
 * way his face looks, -y up from his neck, z across. Read from the head's
 * triangles of child Link in both games (the same face): his chin 120 below 0
 * and up to 830 forward, his mouth at 0 (680 forward), under his nose 100 up
 * (720), its tip 165 up (830), his eyes 300 up (700, each 150 to the side),
 * his brow 430 up (725), his hair to 930, his hat to 1,200. The face is 240
 * wide to each side at the mouth, 370 at the eyes. The adult's head is about
 * 1.15 times as big. 0 while he has a transformation mask's body, whose limbs
 * aren't his */
static inline int Pack_HeadFrame(Player* link, MtxF* out, Vec3f* pos, Vec3s* rot)
{
#if defined(GAME_OOT)
    if (gCustomSave.playerForm)
        return 0;
#else
    if (link->transformation != MM_PLAYER_FORM_HUMAN)
        return 0;
#endif
    K3_LimbFrame(out, pos, rot);
#if defined(GAME_OOT)
    if (gSave.age == AGE_ADULT)
    {
        Matrix_Push();
        Matrix_Put(out);
        Matrix_Scale(1.15f, 1.15f, 1.15f, MTXMODE_APPLY);
        Matrix_Get(out);
        Matrix_Pop();
    }
#endif
    return 1;
}

#endif
