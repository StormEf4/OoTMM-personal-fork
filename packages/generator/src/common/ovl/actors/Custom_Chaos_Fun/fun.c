/*
 * Fork: Chaos Mode's effect pack "Fun" (see fun_local.h): its entry points,
 * and its gPackCore (the helpers every pack shares are in the module:
 * Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "fun_local.h"

/*
 * The files of this pack, and its number: Custom_Chaos_Fun's own (gags.c,
 * moves.c), unless Custom_Chaos_FunBody includes this file with its own
 * (body.c, props.c): the Fun effects are split in packs small enough for
 * MM's heap, each pack with a copy of the helpers every pack shares
 */
#if !defined(FUN_PACK)
# define FUN_PACK   CHAOS_PACK_FUN
# define FUN_GAGS   1
# define FUN_MOVES  1
#endif
#if !defined(FUN_BODY)
# define FUN_BODY   0
#endif
#if !defined(FUN_PROPS)
# define FUN_PROPS  0
#endif
#if !defined(FUN_GAGS)
# define FUN_GAGS   0
#endif
#if !defined(FUN_MOVES)
# define FUN_MOVES  0
#endif
#if FUN_BODY
# define BODY(x)    x
#else
# define BODY(x)
#endif
#if FUN_PROPS
# define PROPS(x)   x
#else
# define PROPS(x)
#endif
#if FUN_GAGS
# define GAGS(x)    x
#else
# define GAGS(x)
#endif
#if FUN_MOVES
# define MOVES(x)   x
#else
# define MOVES(x)
#endif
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
    BODY(if (!FunBody_CanPick(play, effect)) return 0;)
    PROPS(if (!FunProps_CanPick(play, effect)) return 0;)
    GAGS(if (!FunGags_CanPick(play, effect)) return 0;)
    MOVES(if (!FunMoves_CanPick(play, effect)) return 0;)
    return 1;
}

static void Fun_Start(PlayState* play, int effect)
{
    BODY(FunBody_Start(play, effect);)
    PROPS(FunProps_Start(play, effect);)
    GAGS(FunGags_Start(play, effect);)
    MOVES(FunMoves_Start(play, effect);)
}

static void Fun_EndEffect(PlayState* play, int effect)
{
    BODY(FunBody_End(play, effect);)
    PROPS(FunProps_End(play, effect);)
    GAGS(FunGags_End(play, effect);)
    MOVES(FunMoves_End(play, effect);)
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
    BODY(FunBody_Update(play, link);)
    PROPS(FunProps_Update(play, link);)
    MOVES(FunMoves_Update(play, link);)
    GAGS(FunGags_Update(play, link);)
}

static void Fun_Paused(PlayState* play)
{
    PROPS(FunProps_Paused(play);)
}

static void Fun_NewScene(void)
{
    Pack_LibNewScene();
    BODY(FunBody_NewScene();)
    PROPS(FunProps_NewScene();)
    GAGS(FunGags_NewScene();)
    MOVES(FunMoves_NewScene();)
}

static void Fun_PreDraw(PlayState* play)
{
    PROPS(FunProps_PreDraw(play);)
    MOVES(FunMoves_PreDraw(play);)
}

static void Fun_PostDraw(PlayState* play)
{
    MOVES(FunMoves_PostDraw(play);)
    PROPS(FunProps_PostDraw(play);)
}

static void Fun_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    PROPS(FunProps_DrawHud(play, dl);)
    BODY(FunBody_DrawHud(play, dl);)
    MOVES(FunMoves_DrawHud(play, dl);)
    GAGS(FunGags_DrawHud(play, dl);)
    Pack_LibHudEnd(dl);
}

static int Fun_WantsLink(void)
{
    BODY(if (FunBody_WantsLink()) return 1;)
    PROPS(if (FunProps_WantsLink()) return 1;)
    MOVES(if (FunMoves_WantsLink()) return 1;)
    return 0;
}

static void Fun_LinkMatrix(Actor* link, PlayState* play)
{
    MOVES(FunMoves_LinkMatrix(link, play);)
    BODY(FunBody_LinkMatrix(link, play);)
}

static void Fun_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    BODY(FunBody_Limb(play, limbIndex, dList, pos, rot);)
    PROPS(FunProps_Limb(play, limbIndex, dList, pos, rot);)
}

#if FUN_PROPS
static void Fun_DrawWorld(PlayState* play)
{
    FunProps_DrawWorld(play);
}
#endif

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
#if FUN_PROPS
    Fun_DrawWorld,
#endif
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (FUN_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, FUN_PACK, (void*)&kFunApi };
