#ifndef COMBO_PRANKS_H
#define COMBO_PRANKS_H

/*
 * Fork: Host Pranks (Custom > Versus > "Host Pranks"), and the module that
 * also holds the Rupee Sabotage Shop and the Fairy Companion cosmetic.
 * See src/common/pranks.c, src/common/ovl/actors/Custom_Pranks/ and
 * docs/custom/pranks.md.
 */

#include <ultra64.h>

typedef struct PlayState PlayState;
typedef struct Actor_EnElf Actor_EnElf;

/* A prank travels as a WAL item entry addressed to this "player", like the
 * Sabotage Shop's SABOTAGE_TO: no real world uses it, so builds without
 * pranks ignore it. In the entry, `unused` is the prank (PRANK_OP_*), `gi`
 * and `key` are its arguments and `flags` is OVF_RENEW plus the sender's tag
 * in bits 1-15. */
#define PRANKS_TO               0xfd

#define PRANK_OP_VOICE          0x00
#define PRANK_OP_SKY            0x01    /* gi: image number */
#define PRANK_OP_TEXT           0x80    /* A chunk of a text. gi and key: 6 characters of 7 bits. Their top bits: 6 check bits of the whole text */
#define PRANK_OP_TEXT_LAST      0x40    /* Set on the last chunk */
#define PRANK_OP_TEXT_ID        0x38    /* Bits 3-5: the text's number. With the check bits, it keeps chunks of two texts apart */
#define PRANK_OP_TEXT_SEQ       0x07    /* Bits 0-2: the chunk's number in its text */
#define PRANK_TEXT_CHUNK        6
#define PRANK_TEXT_MAX          48

/* Sky images, added by the generator (lib/combo/pranks.ts, patchPrankSkies):
 * the textures of the game's normal sky (four 128x64 sides then a 128x128
 * top, 8-bit color indices) followed by 256 RGBA16 colors */
#define PRANK_SKY_VROM          0xf1200000
#define PRANK_SKY_VROM_STEP     0x10000
#define PRANK_SKY_TEX_SIZE      0xc000
#define PRANK_SKY_PAL_SIZE      0x200
#define PRANK_SKY_MAX           4

/* Colors 0, 1, 128 and 129 of every image are these markers and its first
 * four pixels are colors 252-255, so the game loading its own sky back over
 * an image is easy to spot */
#define PRANK_SKY_MARK_A        0x1235
#define PRANK_SKY_MARK_B        0xedcb
#define PRANK_SKY_MARK_TEX      0xfcfdfeff

/* Entry points of the Versus module (src/common/ovl/actors/Custom_Pranks):
 * the Host Pranks, the Rupee Sabotage Shop and the Fairy Companion cosmetic
 * live there, outside the payload (MM's is nearly full) */
typedef struct
{
    void (*update)(PlayState* play);    /* Every frame of normal play, pause included (Multi_Update): the pranks, then the shop */
    int  (*receive)(u8 to, u8 op, u16 gi, u16 flags, u32 key, u8 from, const u8* name); /* A WAL item entry for SABOTAGE_TO or PRANKS_TO. 0: hold it, try again later */
    void (*menuUpdate)(PlayState* play); /* The Versus page in g.menuScreen (MENU_SABOTAGE or MENU_PRANKS) */
    void (*menuDraw)(PlayState* play);
    void (*fairyInit)(Actor_EnElf* fairy, PlayState* play); /* Fairy Companion cosmetic: Navi or Tatl was just spawned */
    void (*chaosDraw)(PlayState* play, int hud); /* Chaos Mode, after the frame's update and before its drawing (src/common/chaos.c). hud: draw the effect timer */
}
PranksApi;

/* Set by the generator (PRANKS_INFO_OOT, PRANKS_INFO_MM): every seed has the module */
typedef struct
{
    u32 vromStart;  /* The module's file */
    u32 vromEnd;
    u32 vramStart;  /* The addresses it was linked for */
    u32 vramEnd;
    u32 api;        /* Its PranksApi */
    u16 duration;   /* Voice and sky pranks, in seconds */
    u8  skyCount;   /* Sky images in the ROM */
    u8  unused;
}
PranksInfo;

/* "Hey! Listen! Sounds", for the hook on the game's sound function (patches/pranks.S) */
typedef struct
{
    u16 sfx;    /* The sound that replaces the others, 0 when off */
    u8  used;   /* Set by the hook when it played `sfx`: it drops every other sound until the module clears this */
}
PranksVoice;

extern PranksInfo       gPranksInfo;
extern const PranksApi* gPranks;        /* NULL until the module is loaded (Pranks_Load) */
extern PranksVoice      gPranksVoice;
extern u8               gPranksSky;     /* MM: a sky image is shown (patches/pranks.S) */

/* Called by both games in place of their Environment_DrawSkyboxFilters
 * (patches/pranks.S): that function, until the module is loaded and puts
 * its own here */
extern void (*gPranksSkyFilters)(PlayState* play);

/* pranks.c */
const PranksApi* Pranks_Load(void);     /* Loads the module once per boot. NULL if it couldn't */
void Pranks_Update(PlayState* play);

/* multi.c */
int  Multi_SendVersus(u8 to, u8 op, u16 gi, u16 flags, u32 key);

#endif
