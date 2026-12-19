/*
 * Fork: Host Pranks (Custom > Versus > "Host Pranks"), and the loader of the
 * Versus module.
 *
 * MM's payload is nearly full, so the pranks, the Rupee Sabotage Shop and the
 * Fairy Companion cosmetic (and Chaos Mode, src/common/chaos.c) live in a
 * module that is built like an actor overlay but loaded here, once per boot,
 * into the custom heap
 * (src/common/ovl/actors/Custom_Pranks/). Every seed has it: the Fairy
 * Companion is a cosmetic, picked after the seed was made. It is only loaded
 * when one of them is on. Only this loader, the routing in multi.c and
 * menu.c, the sound and sky hooks (src/oot/patches/pranks.S,
 * src/mm/patches/pranks.S) and what the generator patches are in the payload.
 * Multi_Disconnect, which runs outside of normal play, turns the sound hook
 * off: the module isn't run there to turn it off itself.
 *
 * Notes: docs/custom/pranks.md.
 */
#include <combo.h>
#include <combo/config.h>
#include <combo/pranks.h>

/* Vanilla: loads an overlay file and relocates it for where it was loaded */
u32 Overlay_Load(u32 vromStart, u32 vromEnd, u32 vramStart, u32 vramEnd, void* dst);

/* Set by the generator */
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

const PranksApi* Pranks_Load(void)
{
    void* dst;

    if (!gPranks && gPranksInfo.vramStart)
    {
        dst = malloc(gPranksInfo.vramEnd - gPranksInfo.vramStart);
        if (!dst)
            return NULL;
        Overlay_Load(gPranksInfo.vromStart, gPranksInfo.vromEnd, gPranksInfo.vramStart, gPranksInfo.vramEnd, dst);
        gPranks = (const PranksApi*)((u32)dst + (gPranksInfo.api - gPranksInfo.vramStart));
    }
    return gPranks;
}

/* Every frame of normal play, pause included (Multi_Update) */
void Pranks_Update(PlayState* play)
{
    if ((Config_Flag(CFG_CUSTOM_PRANKS) || Config_Flag(CFG_CUSTOM_SABOTAGE_SHOP) || Config_Flag(CFG_CUSTOM_CHAOS_MODE)) && Pranks_Load())
        gPranks->update(play);
}
