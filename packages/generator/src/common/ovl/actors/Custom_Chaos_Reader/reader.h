#ifndef CUSTOM_CHAOS_READER_LOCAL_H
#define CUSTOM_CHAOS_READER_LOCAL_H

/*
 * Fork: Chaos Mode, what reads its packed files (../Custom_Chaos/chaos_reader.h):
 *
 * reader.c  the effect packs, and a file of the ROM byte by byte
 * model.c   the models
 *
 * Notes: docs/custom/code-space.md.
 */
#include "../Custom_Chaos/chaos_reader.h"
#include <combo/chaos.h>
#include <combo/custom.h>
#include <combo/dma.h>

/* A file of the ROM, in order: a byte or two at a time */
typedef struct
{
    ALIGNED(16) u8  in[256];        /* What was last read of it */
    const u8*       at;
    u32             vrom;           /* What comes next */
    u32             offset;
}
Unpack;

void Unpack_From(Unpack* z, u32 vrom, u32 offset);
u32 Unpack_Byte(Unpack* z);

/* What reads a file does the same few things a hundred thousand times over: here fast is worth more than short */
#define UNPACK_FAST     __attribute__((optimize("O2")))
#define UNPACK_INLINE   static inline __attribute__((always_inline))

/* What packs are written with (lib/build/pack-chaos.ts has the same): 256
 * bytes, then copies of what was there before, by how long they are, of
 * something new or from as far back as one of the last three */
#define UNPACK_CODE_BITS        13                      /* No code is longer */
#define UNPACK_LENGTH_BITS      7                       /* ...nor any of those that say how long the codes are */
#define UNPACK_LENGTHS          18
#define UNPACK_LASTS            3
#define UNPACK_SYMBOLS          (256 + UNPACK_LENGTHS * (1 + UNPACK_LASTS))
#define UNPACK_WORDS            48                      /* How far back: in bytes, or from here on in words */
#define UNPACK_DISTANCES        (2 * UNPACK_WORDS)
#define UNPACK_CODES            64                      /* Codes for symbols, by what they depend on */
#define UNPACK_CONTEXTS         512
#define UNPACK_DISTANCE_CODES   4                       /* ...and for how far back, by how long the copy is */

typedef struct
{
    u16 limit[UNPACK_CODE_BITS + 1];    /* What the next 13 bits are less than, for each length */
    s16 base[UNPACK_CODE_BITS + 1];     /* Where the symbols of that length are, less the first one's code */
    u16 shortest;
    u16 unused[3];                      /* (64 bytes: found without multiplying) */
}
UnpackCode;

/* What it needs while it works, with the symbols after it: 26 KB */
typedef struct
{
    Unpack      file;
    UnpackCode  codes[UNPACK_CODES + UNPACK_DISTANCE_CODES];
    u8          codeOf[2 * UNPACK_CONTEXTS];    /* The second half: after a copy */
    u16         order[UNPACK_SYMBOLS];          /* A code's symbols, as they are read */
    u16*        symbols;                        /* Those of all codes, each code's by how long they are written */
    u32         size;       /* The pack's */
    u32         text;       /* Where its instructions end */
    u32         image;      /* ...and its data */
}
UnpackPacks;

int Reader_Pack(int pack, u8* dst);
int Reader_Model(u32 offset, Vtx* vtx, Gfx* list, Gfx* end, u8* textures);

#endif
