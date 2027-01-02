/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode").
 *
 * Only what has to be in the payload is here: the loader of the Chaos
 * module (src/common/ovl/actors/Custom_Chaos/), loaded once per boot into the
 * custom heap, and the calls into it: every frame of normal play
 * (Chaos_Update, from Multi_Update), between the frame's update and its
 * drawing (Chaos_PreDraw: camera effects, the effect timer) and right after
 * the drawing (Chaos_PostDraw: what goes over the whole picture, and putting
 * back what was changed only for the picture). The settings are a file in the
 * ROM that the module reads itself. The effects that change Link's limbs (Big
 * Head Mode, T-Pose...) need one hook of their own, at the end of the
 * player's override limb hooks (Chaos_Limb). Effect packs, more effects in
 * modules of their own, are loaded by the module itself, with the same loader
 * (Chaos_LoadModule).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/chaos.h>
#include <combo/config.h>
#include <combo/dma.h>

ChaosInfo gChaosInfo;
const ChaosApi* gChaos;

#if defined(GAME_MM)
int Picto_IsCapturing(void);
#endif

/*
 * Makes the module or one of its packs, whose file is at dst, run there: every
 * address in it moves with it, and in a pack those of the module's functions
 * and data move with the module (the file's kinds of relocations are explained
 * in packages/tools/src/zovlc.c). What the file has after its code and data
 * is of no use then: some becomes the zeros that the code expects, the rest
 * goes back to the heap.
 */
const void* Chaos_LoadModule(void* dst, u32 size)
{
    ChaosModuleEnd end;
    const u16* reloc;
    u32* at;
    u32 own;
    u32 move;
    u32 e;

    at = (u32*)((u32)dst + size);
    end = ((ChaosModuleEnd*)at)[-1];
    own = (u32)dst - end.vram;
    if (!gChaos)
        gChaosInfo.move = own;  /* The module itself, before any pack */
    reloc = (const u16*)((u32)dst + end.image);
    at = (u32*)dst - 1;
    while ((e = *reloc++))
    {
        if (!(e & 0x1fff))
        {
            /* None for a while */
            at += 0x1fff;
            continue;
        }
        at += e & 0x1fff;
        move = (e & 0x8000) ? gChaosInfo.move : own;
        switch ((e >> 13) & 3)
        {
        case 0: /* An address */
            *at += move;
            break;
        case 1: /* A jump's */
            *at = (*at & 0xfc000000) | ((*at + (move >> 2)) & 0x03ffffff);
            break;
        case 2: /* The high half of one: its low half is signed, and is with the relocation */
            *at = (*at & 0xffff0000) | (((*at << 16) + (s16)*reloc++ + move + 0x8000) >> 16);
            break;
        case 3: /* The low half */
            *at = (*at & 0xffff0000) | ((*at + move) & 0xffff);
            break;
        }
    }
    bzero((void*)((u32)dst + end.image), end.memory - end.image);
    osWritebackDCache(dst, end.memory);
    osInvalICache(dst, end.memory);
    mallocTrim(dst, end.memory);
    return (const void*)(end.api + own);
}

const ChaosApi* Chaos_Load(void)
{
    DmaEntry file;
    void* dst;

    if (!gChaos && comboDmaLookup(&file, CHAOS_MODULE_VROM))
    {
        dst = malloc(file.vend - file.vstart);
        if (!dst)
            return NULL;
        gChaos = Chaos_LoadModule(dst, comboDmaLoadFile(dst, CHAOS_MODULE_VROM));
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
/* The file select screen needs 401 KB of the custom heap for its pictures, and has no way to go on without them: the
 * module gives back all it can, and its effects end */
void Chaos_Leave(PlayState* play)
{
    if (gChaos)
        gChaos->leave(play);
}

/* Vanilla: draws the frame, called by Play_Main right after Play_Update */
void Play_Draw(PlayState* play);

static void Chaos_PlayDraw(PlayState* play)
{
    Chaos_PreDraw(play);
    Play_Draw(play);
    Chaos_PostDraw(play);
}

PATCH_CALL(0x8009caf0, Chaos_PlayDraw);

/* Vanilla: how far away what is drawn at the sun's place on the screen is, for its lens flare. It reads there even if
 * that is off the screen, which the game's own camera never makes far enough to matter. An effect's can (a narrow view
 * with the sun high up), and reading outside of the memory is a crash. Off the screen no flare is drawn anyway */
static u16 Chaos_SunDepth(s32 x, s32 y)
{
    if (x < 0 || x >= 320 || y < 0 || y >= 240)
        return 0;
    return ((u16*)0x8012be40)[y * 320 + x];
}

PATCH_CALL(0x8005bf20, Chaos_SunDepth);
#endif
