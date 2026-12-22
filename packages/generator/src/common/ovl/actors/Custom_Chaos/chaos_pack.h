#ifndef CUSTOM_CHAOS_PACK_H
#define CUSTOM_CHAOS_PACK_H

/*
 * Fork: Chaos Mode's effect packs (gChaosPacks in combo/chaos.h): what every
 * pack includes. Being loaded anywhere there's room, a pack can't use the
 * Chaos module's functions or data by name: what it needs comes through
 * gPackCore (ChaosCore), set by its init entry point (Pack_LibInit). The
 * helpers every pack shares (chaos_lib.h) are in the module, once: a pack
 * calls them by their usual names (Pack_Rect, Art_Panel, K3_Part...), which
 * are jumps through gPackCore->lib (chaos_pack.inc; only those it uses stay
 * in it). The module's names a pack must not use point nowhere, so using one
 * by mistake doesn't link.
 *
 * A pack's main file includes chaos_pack.inc (where gPackCore is) once.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_lib.h"

extern const ChaosCore* gPackCore;

#define PACK_LIB            (gPackCore->lib)

#define gChaosState         (*gPackCore->state)
#define kChaosEffects       kChaosEffects_is_not_in_the_pack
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
#define ChaosFx_Pack        ChaosFx_Pack_is_not_in_the_pack
#define ChaosLink_Trip      Pack_Trip
#define ChaosLink_Fling     gPackCore->fling
#define ChaosLink_SafeFall  gPackCore->safeFall
#define ChaosScreen_Flash   gPackCore->flash

/* The pack library, through gPackCore->lib */
#define gPackEv             (*PACK_LIB->ev)
#define kPackColors         (PACK_LIB->colors)

/* A pack's entry points: init keeps the module's ChaosCore; the module itself
 * works out what happened each frame, before the packs' update, and draws the
 * particles before their drawHud, which sets up drawing and ends with
 * Pack_LibHudEnd */
#define Pack_LibInit(core)          ((void)(gPackCore = (core)))
#define Pack_LibUpdate(play, link)  ((void)0)
#define Pack_LibNewScene()          ((void)0)
#define Pack_LibHudBegin(play, dl)  (PACK_LIB->hudSetup(play, dl))
#define Pack_LibHudEnd(dl)          (PACK_LIB->hudEnd(dl))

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
