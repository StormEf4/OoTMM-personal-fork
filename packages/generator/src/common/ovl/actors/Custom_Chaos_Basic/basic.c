/*
 * Fork: Chaos Mode's "Basic" packs (see basic_local.h): its entry
 * points, and its gPackCore (the helpers every pack shares are in the
 * module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "basic_local.h"

/*
 * The files of this pack, and its number: Custom_Chaos_Basic's own
 * (controls.c, link.c), unless another pack of the family includes this file
 * with its own (see basic_local.h)
 */
#if !defined(BASIC_PACK)
# define BASIC_PACK     CHAOS_PACK_BASIC
# define BASIC_CTL      1
# define BASIC_LINK     1
#endif
#if !defined(BASIC_CTL)
# define BASIC_CTL      0
#endif
#if !defined(BASIC_LINK)
# define BASIC_LINK     0
#endif
#if !defined(BASIC_SCREEN)
# define BASIC_SCREEN   0
#endif
#if !defined(BASIC_WORLD)
# define BASIC_WORLD    0
#endif
#if !defined(BASIC_COMBAT)
# define BASIC_COMBAT   0
#endif
#if !defined(BASIC_CROWD)
# define BASIC_CROWD    0
#endif
#if BASIC_CTL
# define CTL(x)         x
#else
# define CTL(x)
#endif
#if BASIC_LINK
# define LINK(x)        x
#else
# define LINK(x)
#endif
#if BASIC_SCREEN
# define SCREEN(x)      x
#else
# define SCREEN(x)
#endif
#if BASIC_WORLD
# define WORLD(x)       x
#else
# define WORLD(x)
#endif
#if BASIC_COMBAT
# define COMBAT(x)      x
#else
# define COMBAT(x)
#endif
#if BASIC_CROWD
# define CROWD(x)       x
#else
# define CROWD(x)
#endif
#include "../Custom_Chaos/chaos_pack.inc"

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Basic_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
}

static int Basic_CanPick(PlayState* play, int effect)
{
    CTL(if (!BasicCtl_CanPick(play, effect)) return 0;)
    LINK(if (!BasicLink_CanPick(play, effect)) return 0;)
    SCREEN(if (!BasicScreen_CanPick(play, effect)) return 0;)
    WORLD(if (!BasicWorld_CanPick(play, effect)) return 0;)
    COMBAT(if (!BasicCombat_CanPick(play, effect)) return 0;)
    CROWD(if (!BasicCrowd_CanPick(play, effect)) return 0;)
    return 1;
}

static void Basic_Start(PlayState* play, int effect)
{
    CTL(BasicCtl_Start(play, effect);)
    LINK(BasicLink_Start(play, effect);)
    SCREEN(BasicScreen_Start(play, effect);)
    WORLD(BasicWorld_Start(play, effect);)
    COMBAT(BasicCombat_Start(play, effect);)
    CROWD(BasicCrowd_Start(play, effect);)
}

static void Basic_EndEffect(PlayState* play, int effect)
{
    CTL(BasicCtl_End(play, effect);)
    LINK(BasicLink_End(play, effect);)
    SCREEN(BasicScreen_End(play, effect);)
    WORLD(BasicWorld_End(play, effect);)
    COMBAT(BasicCombat_End(play, effect);)
    CROWD(BasicCrowd_End(play, effect);)
}

static int Basic_Fire(PlayState* play, Player* link, int effect)
{
    int ret;

    ret = -1;
    LINK(if (ret < 0) ret = BasicLink_Fire(play, link, effect);)
    SCREEN(if (ret < 0) ret = BasicScreen_Fire(play, link, effect);)
    WORLD(if (ret < 0) ret = BasicWorld_Fire(play, link, effect);)
    COMBAT(if (ret < 0) ret = BasicCombat_Fire(play, link, effect);)
    CROWD(if (ret < 0) ret = BasicCrowd_Fire(play, link, effect);)
    return ret;
}

/* Still putting something back, or busy with an effect that happened once */
static int Basic_Busy(void)
{
    LINK(if (BasicLink_Busy()) return 1;)
    SCREEN(if (BasicScreen_Busy()) return 1;)
    WORLD(if (BasicWorld_Busy()) return 1;)
    COMBAT(if (BasicCombat_Busy()) return 1;)
    return 0;
}

static void Basic_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    WORLD(BasicWorld_Update(play, link);)
    CTL(BasicCtl_Update(play, link);)
    LINK(BasicLink_Update(play, link);)
    SCREEN(BasicScreen_Update(play, link);)
    COMBAT(BasicCombat_Update(play, link);)
    CROWD(BasicCrowd_Update(play, link);)
}

static void Basic_Paused(PlayState* play)
{
    WORLD(BasicWorld_Paused(play);)
    COMBAT(BasicCombat_Paused(play);)
}

static void Basic_NewScene(void)
{
    Pack_LibNewScene();
    CTL(BasicCtl_NewScene();)
    LINK(BasicLink_NewScene();)
    SCREEN(BasicScreen_NewScene();)
    WORLD(BasicWorld_NewScene();)
    COMBAT(BasicCombat_NewScene();)
    CROWD(BasicCrowd_NewScene();)
}

static void Basic_PreDraw(PlayState* play)
{
    LINK(BasicLink_PreDraw(play);)
    SCREEN(BasicScreen_PreDraw(play);)
    WORLD(BasicWorld_PreDraw(play);)
    COMBAT(BasicCombat_PreDraw(play);)
    CROWD(BasicCrowd_PreDraw(play);)
}

/* What PreDraw changed goes back, the last change first */
static void Basic_PostDraw(PlayState* play)
{
    CROWD(BasicCrowd_PostDraw(play);)
    COMBAT(BasicCombat_PostDraw(play);)
    WORLD(BasicWorld_PostDraw(play);)
    SCREEN(BasicScreen_PostDraw(play);)
    LINK(BasicLink_PostDraw(play);)
}

static void Basic_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    CROWD(BasicCrowd_DrawHud(play, dl);)
    CTL(BasicCtl_DrawHud(play, dl);)
    WORLD(BasicWorld_DrawHud(play, dl);)
    COMBAT(BasicCombat_DrawHud(play, dl);)
    Pack_LibHudEnd(dl);
}

static int Basic_WantsLink(void)
{
    LINK(if (BasicLink_WantsLink()) return 1;)
    CROWD(if (ChaosFx_Running(CHAOS_BLACK_HOLE)) return 1;)
    return 0;
}

static void Basic_LinkMatrix(Actor* link, PlayState* play)
{
    LINK(BasicLink_LinkMatrix(link, play);)
}

static void Basic_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    LINK(BasicLink_Limb(play, limbIndex, dList, pos, rot);)
}

#if BASIC_CROWD
# define BASIC_DRAW_WORLD   BasicCrowd_DrawWorld
#elif BASIC_LINK
# define BASIC_DRAW_WORLD   BasicLink_DrawWorld
#else
# define BASIC_DRAW_WORLD   NULL
#endif

#if BASIC_SCREEN
# define BASIC_VIEW         BasicScreen_View
# define BASIC_DRAW_UNDER   BasicScreen_DrawUnder
#else
# define BASIC_VIEW         NULL
# define BASIC_DRAW_UNDER   NULL
#endif

static const ChaosPackApi kBasicApi = {
    Basic_Init,
    Basic_CanPick,
    Basic_Start,
    Basic_EndEffect,
    Basic_Fire,
    Basic_Busy,
    Basic_Update,
    Basic_Paused,
    Basic_NewScene,
    Basic_PreDraw,
    Basic_PostDraw,
    Basic_DrawHud,
    Basic_WantsLink,
    Basic_LinkMatrix,
    Basic_Limb,
    BASIC_DRAW_WORLD,
    BASIC_VIEW,
    BASIC_DRAW_UNDER,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (BASIC_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, BASIC_PACK, (void*)&kBasicApi };
