#ifndef CUSTOM_CHAOS_UNPACK_H
#define CUSTOM_CHAOS_UNPACK_H

#include <combo.h>

/*
 * Fork: Chaos Mode, what reads its packed files (unpack.c): the effect packs
 * and the models, compressed with deflate, as in a zip, which takes about a
 * quarter less of the ROM than the game's own way (Yaz0).
 */
#define UNPACK_QUICK    8       /* Codes no longer than this are looked up at once */

typedef struct
{
    u16 quick[1 << UNPACK_QUICK];   /* By the next bits: symbol << 4 | the length of its code (0: a longer one) */
    u16 count[16];                  /* How many codes there are of each length */
    u16 symbol[288];                /* The symbols, in their codes' order */
}
UnpackCodes;

/* What it needs while it works, 3 KB: too much for the stack */
typedef struct
{
    ALIGNED(16) u8  in[256];        /* What was last read of the ROM */
    UnpackCodes     codes[2];       /* Of bytes and lengths, of distances */
    u8              lengths[320];
    const u8*       at;
    u32             vrom;           /* What comes next */
    u32             offset;
    u32             bits;
    s32             left;           /* How many of them */
}
Unpack;

/* The packed data at `offset` in a file of the ROM, to dst. known: the end of
 * what it was packed to follow, if anything (it can repeat things from there) */
void Unpack_Read(Unpack* z, u8* dst, u32 vrom, u32 offset, const u8* known);

/* Memory for a moment, one piece at a time. NULL: there's none */
void* Unpack_Memory(u32 size);
void Unpack_MemoryFree(void);

#if defined(GAME_MM)
/* Majora's Mask: our own memory has room for the packs and little else, but
 * the game's, where its actors are, has 580 to 880 KB nobody uses. The models
 * and the art kit's letters and pictures go there, at its end, while it keeps
 * plenty for the game. It is emptied with every place it loads:
 * ChaosInfo.places tells. NULL if it would leave the game less than `reserve`
 * in one piece */
#define GAME_RESERVE        0x30000
#define GAME_RESERVE_LEAST  0x8000      /* For what can't be done without */
void* GameMemory_Get(u32 size, u32 reserve);
#endif

#endif
