/*
 * Fork: Chaos Mode's effect pack "Fun" (see fun_local.h): its entry points,
 * and the helpers every pack shares.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "fun_local.h"
#include "../Custom_Chaos/chaos_pack.inc"

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Fun_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
}

static int Fun_CanPick(PlayState* play, int effect)
{
    return FunBody_CanPick(play, effect) && FunProps_CanPick(play, effect)
        && FunGags_CanPick(play, effect) && FunMoves_CanPick(play, effect);
}

static void Fun_Start(PlayState* play, int effect)
{
    FunBody_Start(play, effect);
    FunProps_Start(play, effect);
    FunGags_Start(play, effect);
    FunMoves_Start(play, effect);
}

static void Fun_EndEffect(PlayState* play, int effect)
{
    FunBody_End(play, effect);
    FunProps_End(play, effect);
    FunGags_End(play, effect);
    FunMoves_End(play, effect);
}

/* Its effects are all timed */
static int Fun_Fire(PlayState* play, Player* link, int effect)
{
    return -1;
}

static int Fun_Busy(void)
{
    return 0;
}

static void Fun_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    FunBody_Update(play, link);
    FunProps_Update(play, link);
    FunMoves_Update(play, link);
    FunGags_Update(play, link);
}

static void Fun_Paused(PlayState* play)
{
    FunProps_Paused(play);
}

static void Fun_NewScene(void)
{
    Pack_LibNewScene();
    FunBody_NewScene();
    FunProps_NewScene();
    FunGags_NewScene();
    FunMoves_NewScene();
}

static void Fun_PreDraw(PlayState* play)
{
    FunProps_PreDraw(play);
    FunMoves_PreDraw(play);
}

static void Fun_PostDraw(PlayState* play)
{
    FunMoves_PostDraw(play);
    FunProps_PostDraw(play);
}

static void Fun_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    FunProps_DrawHud(play, dl);
    FunBody_DrawHud(play, dl);
    FunMoves_DrawHud(play, dl);
    FunGags_DrawHud(play, dl);
    Pack_LibHudEnd(dl);
}

static int Fun_WantsLink(void)
{
    return FunBody_WantsLink() || FunProps_WantsLink() || FunMoves_WantsLink();
}

static void Fun_LinkMatrix(Actor* link, PlayState* play)
{
    FunMoves_LinkMatrix(link, play);
    FunBody_LinkMatrix(link, play);
}

static void Fun_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    FunBody_Limb(play, limbIndex, dList, pos, rot);
    FunProps_Limb(play, limbIndex, dList, pos, rot);
}

static const ChaosPackApi kFunApi = {
    Fun_Init,
    Fun_CanPick,
    Fun_Start,
    Fun_EndEffect,
    Fun_Fire,
    Fun_Busy,
    Fun_Update,
    Fun_Paused,
    Fun_NewScene,
    Fun_PreDraw,
    Fun_PostDraw,
    Fun_DrawHud,
    Fun_WantsLink,
    Fun_LinkMatrix,
    Fun_Limb,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (CHAOS_PACK_FUN), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, CHAOS_PACK_FUN, (void*)&kFunApi };
