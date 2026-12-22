#ifndef CUSTOM_CHAOS_PACK_H
#define CUSTOM_CHAOS_PACK_H

/*
 * Fork: Chaos Mode's effect packs (gChaosPacks in combo/chaos.h): what every
 * pack includes. Being loaded anywhere there's room, a pack can't use the
 * Chaos module's functions or data by name: what it needs comes through
 * gPackCore (ChaosCore), set by its init entry point (Pack_LibInit). The
 * helpers every pack shares (chaos_lib.h) are in the module, once: the
 * macros below give them their usual names (Pack_Rect, K3_Part, gPackEv...)
 * and call them through gPackCore->lib. The module's names a pack must not
 * use point nowhere, so using one by mistake doesn't link.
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
#define Pack_Running        (PACK_LIB->running)
#define Pack_Slot           (PACK_LIB->slot)
#define Pack_Rand           (PACK_LIB->rand)
#define Pack_RandF          (PACK_LIB->randF)
#define Pack_End            (PACK_LIB->end)
#define Pack_Explode        (PACK_LIB->explode)
#define Pack_Arrow          (PACK_LIB->arrow)
#define Pack_Enemies        (PACK_LIB->enemies)
#define Pack_LiveEnemy      (PACK_LIB->liveEnemy)
#define Pack_EnemyCount     (PACK_LIB->enemyCount)
#define Pack_PeopleCount    (PACK_LIB->peopleCount)
#define Pack_Person         (PACK_LIB->person)
#define Pack_Trip           (PACK_LIB->trip)
#define Pack_Hurt           (PACK_LIB->hurt)
#define Pack_Heal           (PACK_LIB->heal)
#define Pack_SetHealth      (PACK_LIB->setHealth)
#define Pack_AddRupees      (PACK_LIB->addRupees)
#define Pack_Voice          (PACK_LIB->voice)
#define Pack_Standing       (PACK_LIB->standing)
#define Pack_Free           (PACK_LIB->free)
#define Pack_Floor          (PACK_LIB->floor)
#define Pack_FreezeAll      (PACK_LIB->freezeAll)
#define Pack_Blast          (PACK_LIB->blast)
#define Pack_Project        (PACK_LIB->project)
#define Pack_Room           (PACK_LIB->room)
#define Pack_Color          (PACK_LIB->color)
#define Pack_Rect           (PACK_LIB->rect)
#define Pack_Circle         (PACK_LIB->circle)
#define Pack_Ring           (PACK_LIB->ring)
#define Pack_Text           (PACK_LIB->text)
#define Pack_TextBig        (PACK_LIB->textBig)
#define Pack_TextCentered   (PACK_LIB->textCentered)
#define Pack_Box            (PACK_LIB->box)
#define Pack_TextWidth      (PACK_LIB->textWidth)
#define Pack_Particle       (PACK_LIB->particle)
#define Pack_Confetti       (PACK_LIB->confetti)
#define Pack_FloatText      (PACK_LIB->floatText)
#define Pack_Rolling        (PACK_LIB->rolling)
#define K3_Begin            (PACK_LIB->k3Begin)
#define K3_Glow             (PACK_LIB->k3Glow)
#define K3_Shape            (PACK_LIB->k3Shape)
#define K3_Frame            (PACK_LIB->k3Frame)
#define K3_LimbFrame        (PACK_LIB->k3LimbFrame)
#define K3_Part             (PACK_LIB->k3Part)
#define K3_PartR            (PACK_LIB->k3PartR)
#define K3_Beam             (PACK_LIB->k3Beam)
#define K3_At               (PACK_LIB->k3At)
#define K3_Cucco            (PACK_LIB->k3Cucco)
#define K3_Tint             (PACK_LIB->k3Tint)
#define K3_TintEnd          (PACK_LIB->k3TintEnd)
#define Pack_Push           (PACK_LIB->push)

/* A pack's entry points: init keeps the module's ChaosCore; the module itself
 * works out what happened each frame, before the packs' update, and draws the
 * particles before their drawHud, which sets up drawing and ends with
 * Pack_LibHudEnd */
#define Pack_LibInit(core)          ((void)(gPackCore = (core)))
#define Pack_LibUpdate(play, link)  ((void)0)
#define Pack_LibNewScene()          ((void)0)
#define Pack_LibHudBegin(play, dl)  (PACK_LIB->hudSetup(play, dl))
#define Pack_LibHudEnd(dl)          (PACK_LIB->hudEnd(dl))

/* In Link's head limb hook: his head's frame, for 3D parts put on it. Measured
 * on Ocarina of Time's child Link: +x the way his face looks, -y up from his
 * neck, z across (his chin about 830 forward and 160 up, his nose 430 up, his
 * eyes 650 up, the top of his head 1,200 up). The adult's head is about 1.15
 * times as big. 0 while he has a transformation mask's body, whose limbs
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
