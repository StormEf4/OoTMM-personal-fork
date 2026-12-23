/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode").
 *
 * Only what has to be in the payload is here: the loader of the Chaos
 * module (src/common/ovl/actors/Custom_Chaos/), built like an actor overlay
 * and loaded once per boot into the custom heap, and the calls into it:
 * every frame of normal play (Chaos_Update, from Multi_Update), between the
 * frame's update and its drawing (Chaos_PreDraw: camera effects, the effect
 * timer) and right after the drawing (Chaos_PostDraw: what goes over the
 * whole picture, and putting back what was changed only for the picture).
 * The settings are a file in the ROM that the module reads itself. The
 * effects that change Link's limbs (Big Head Mode, T-Pose...) need one hook
 * of their own, at the end of the player's override limb hooks
 * (Chaos_Limb). Effect packs, more effects in modules of their own, are
 * loaded by the module itself: only where they are (gChaosPacks) is here.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/chaos.h>
#include <combo/config.h>

/* Vanilla: loads an overlay file and relocates it for where it was loaded */
u32 Overlay_Load(u32 vromStart, u32 vromEnd, u32 vramStart, u32 vramEnd, void* dst);

/*
 * Loads one of the fork's modules into memory from malloc, and gives back
 * what its relocations took there, a sixth or so of it: they are the end of
 * the file (its last word says how far back they start), and of no use once
 * the module is where it stays
 */
void Overlay_LoadTrim(u32 vromStart, u32 vromEnd, u32 vramStart, u32 vramEnd, void* dst)
{
    u32 size;

    size = vromEnd - vromStart;
    Overlay_Load(vromStart, vromEnd, vramStart, vramEnd, dst);
    if (size == vramEnd - vramStart)
        mallocTrim(dst, size - ((u32*)((u32)dst + size))[-1]);
}

/* Set by the generator */
ChaosInfo gChaosInfo;
#if defined(GAME_OOT)
EXPORT_SYMBOL(CHAOS_INFO_OOT, gChaosInfo);
#else
EXPORT_SYMBOL(CHAOS_INFO_MM, gChaosInfo);
#endif

const ChaosApi* gChaos;

/* Set by the generator: the effect packs */
ChaosPackInfo gChaosPacks[CHAOS_PACKS];
#if defined(GAME_OOT)
EXPORT_SYMBOL(CHAOS_PACKS_OOT, gChaosPacks);
#else
EXPORT_SYMBOL(CHAOS_PACKS_MM, gChaosPacks);
#endif

#if defined(GAME_MM)
int Picto_IsCapturing(void);
#endif

const ChaosApi* Chaos_Load(void)
{
    void* dst;

    if (!gChaos && gChaosInfo.vramStart)
    {
        dst = malloc(gChaosInfo.vramEnd - gChaosInfo.vramStart);
        if (!dst)
            return NULL;
        Overlay_LoadTrim(gChaosInfo.vromStart, gChaosInfo.vromEnd, gChaosInfo.vramStart, gChaosInfo.vramEnd, dst);
        gChaos = (const ChaosApi*)((u32)dst + (gChaosInfo.api - gChaosInfo.vramStart));
    }
    return gChaos;
}

static int Chaos_On(void)
{
    return Config_Flag(CFG_CUSTOM_CHAOS_MODE) && gSaveContext.gameMode == GAMEMODE_NORMAL;
}

/* Every frame of normal play, pause included (Multi_Update) */
void Chaos_Update(PlayState* play)
{
    if (Chaos_On() && Chaos_Load())
        gChaos->update(play);
}

void Chaos_PreDraw(PlayState* play)
{
    int hud;

    if (!Chaos_On() || !gChaos)
        return;

    hud = 1;
#if defined(GAME_MM)
    /* The picture box grabs the frame: no timer in the photo */
    if (Picto_IsCapturing())
        hud = 0;
#endif
    gChaos->draw(play, hud);
}

void Chaos_PostDraw(PlayState* play)
{
    if (Chaos_On() && gChaos)
        gChaos->postDraw(play);
    gChaosInfo.limbHook = 0;
}

/* A limb of Link, after the game's own changes to it */
void Chaos_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (gChaosInfo.limbHook && gChaos && gChaos->limb)
        gChaos->limb(play, limbIndex, dList, pos, rot);
}

#if defined(GAME_OOT)
/* Vanilla: draws the frame, called by Play_Main right after Play_Update */
void Play_Draw(PlayState* play);

static void Chaos_PlayDraw(PlayState* play)
{
    Chaos_PreDraw(play);
    Play_Draw(play);
    Chaos_PostDraw(play);
}

PATCH_CALL(0x8009caf0, Chaos_PlayDraw);
#endif
