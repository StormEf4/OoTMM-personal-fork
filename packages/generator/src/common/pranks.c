/*
 * Fork: Host Pranks (Custom > Versus > "Host Pranks").
 *
 * MM's payload is nearly full, so the pranks themselves live in a module that
 * is built like an actor overlay but loaded here, once, into the custom heap
 * (src/common/ovl/actors/Custom_Pranks/pranks.c). Only this loader, the
 * routing in multi.c and menu.c, and the sound and sky hooks
 * (src/oot/patches/pranks.S, src/mm/patches/pranks.S) are in the payload.
 * Multi_Disconnect, which runs outside of normal play, turns the sound hook
 * off: the module isn't run there to turn it off itself.
 *
 * Notes: docs/custom/pranks.md.
 */
#include <combo.h>
#include <combo/pranks.h>

/* Vanilla: loads an overlay file and relocates it for where it was loaded */
u32 Overlay_Load(u32 vromStart, u32 vromEnd, u32 vramStart, u32 vramEnd, void* dst);

/* Left empty by the generator when pranks are off */
PranksInfo gPranksInfo;
#if defined(GAME_OOT)
EXPORT_SYMBOL(PRANKS_INFO_OOT, gPranksInfo);
#else
EXPORT_SYMBOL(PRANKS_INFO_MM, gPranksInfo);
#endif

/* Vanilla: lays the fog's color over the sky the game just drew, by how thick the fog is */
void Environment_DrawSkyboxFilters(PlayState* play);

const PranksApi* gPranks;
PranksVoice gPranksVoice;
u8 gPranksSky;
void (*gPranksSkyFilters)(PlayState* play) = Environment_DrawSkyboxFilters;

/* Every frame of normal play, pause included (Multi_Update) */
void Pranks_Update(PlayState* play)
{
    void* dst;

    if (!gPranks)
    {
        if (!gPranksInfo.vramStart)
            return;
        dst = malloc(gPranksInfo.vramEnd - gPranksInfo.vramStart);
        if (!dst)
            return;
        Overlay_Load(gPranksInfo.vromStart, gPranksInfo.vromEnd, gPranksInfo.vramStart, gPranksInfo.vramEnd, dst);
        gPranks = (const PranksApi*)((u32)dst + (gPranksInfo.api - gPranksInfo.vramStart));
    }
    gPranks->update(play);
}
