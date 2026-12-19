/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode").
 *
 * Only what has to be in the payload is here: the settings the generator
 * writes (CHAOS_CONFIG) and the call into the Versus module between the
 * frame's update and its drawing, for the camera effects and the effect
 * timer on screen. The effects themselves are in the module
 * (src/common/ovl/actors/Custom_Pranks/chaos.c), which Pranks_Update loads
 * and runs every frame of normal play.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/chaos.h>
#include <combo/config.h>
#include <combo/pranks.h>

ChaosConfig gChaosConfig;
EXPORT_SYMBOL(CHAOS_CONFIG, gChaosConfig);

#if defined(GAME_MM)
int Picto_IsCapturing(void);
#endif

void Chaos_PreDraw(PlayState* play)
{
    int hud;

    if (!Config_Flag(CFG_CUSTOM_CHAOS_MODE) || !gPranks || gSaveContext.gameMode != GAMEMODE_NORMAL)
        return;

    hud = 1;
#if defined(GAME_MM)
    /* The picture box grabs the frame: no timer in the photo */
    if (Picto_IsCapturing())
        hud = 0;
#endif
    gPranks->chaosDraw(play, hud);
}

#if defined(GAME_OOT)
/* Vanilla: draws the frame, called by Play_Main right after Play_Update */
void Play_Draw(PlayState* play);

static void Chaos_PlayDraw(PlayState* play)
{
    Chaos_PreDraw(play);
    Play_Draw(play);
}

PATCH_CALL(0x8009caf0, Chaos_PlayDraw);
#endif
