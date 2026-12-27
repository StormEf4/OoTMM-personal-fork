/*
 * Fork: Chaos Mode, reading its packed files (chaos_unpack.h). The format is
 * deflate (RFC 1951) without a header, made by lib/build/pack-chaos.ts and
 * scripts/chaos-models.py.
 *
 * Notes: docs/custom/code-space.md.
 */
#include "chaos_unpack.h"
#include <combo/custom.h>
#include <combo/dma.h>

/* There are at least n bits to take (up to 16) */
static void Unpack_Need(Unpack* z, s32 n)
{
    while (z->left < n)
    {
        if (z->at == z->in + sizeof(z->in))
        {
            comboDmaLoadFilePartial(z->in, z->vrom, z->offset, sizeof(z->in));
            z->offset += sizeof(z->in);
            z->at = z->in;
        }
        z->bits |= (u32)*z->at++ << z->left;
        z->left += 8;
    }
}

static u32 Unpack_Bits(Unpack* z, s32 n)
{
    u32 bits;

    Unpack_Need(z, n);
    bits = z->bits & ((1 << n) - 1);
    z->bits >>= n;
    z->left -= n;
    return bits;
}

/* The codes, from their lengths: those of a length follow each other in the symbols' order */
static void Unpack_Codes(UnpackCodes* c, const u8* lengths, s32 count)
{
    u16 place[16];
    u16 next[16];
    u32 code;
    u32 bits;
    s32 n;

    bzero(c, sizeof(*c));
    for (s32 i = 0; i < count; ++i)
        c->count[lengths[i]]++;
    c->count[0] = 0;
    place[0] = 0;
    next[0] = 0;
    for (n = 1; n < 16; ++n)
    {
        place[n] = place[n - 1] + c->count[n - 1];
        next[n] = (next[n - 1] + c->count[n - 1]) << 1;
    }
    for (s32 i = 0; i < count; ++i)
    {
        n = lengths[i];
        if (!n)
            continue;
        c->symbol[place[n]++] = i;
        code = next[n]++;
        if (n > UNPACK_QUICK)
            continue;
        /* The bits come first to last, the other way round than in a number */
        bits = 0;
        for (s32 k = 0; k < n; ++k)
            bits |= ((code >> k) & 1) << (n - 1 - k);
        for (; bits < ARRAY_COUNT(c->quick); bits += 1 << n)
            c->quick[bits] = i << 4 | n;
    }
}

static u32 Unpack_Symbol(Unpack* z, const UnpackCodes* c)
{
    u32 code;
    u32 first;
    u32 index;
    u32 quick;

    Unpack_Need(z, 15);
    quick = c->quick[z->bits & (ARRAY_COUNT(c->quick) - 1)];
    if (quick)
    {
        z->bits >>= quick & 0xf;
        z->left -= quick & 0xf;
        return quick >> 4;
    }
    code = 0;
    first = 0;
    index = 0;
    for (s32 n = 1; n < 16; ++n)
    {
        code = code << 1 | (z->bits & 1);
        z->bits >>= 1;
        z->left--;
        first <<= 1;
        if (code - first < c->count[n])
            return c->symbol[index + code - first];
        index += c->count[n];
        first += c->count[n];
    }
    return 256;     /* (Not a code) */
}

/* The codes that this block brings */
static void Unpack_BlockCodes(Unpack* z)
{
    static const u8 kOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    u32 symbol;
    s32 lits;
    s32 total;
    s32 lines;
    s32 repeat;
    u8 last;

    lits = Unpack_Bits(z, 5) + 257;
    total = lits + Unpack_Bits(z, 5) + 1;
    lines = Unpack_Bits(z, 4) + 4;
    bzero(z->lengths, sizeof(kOrder));
    for (s32 i = 0; i < lines; ++i)
        z->lengths[kOrder[i]] = Unpack_Bits(z, 3);
    Unpack_Codes(&z->codes[0], z->lengths, sizeof(kOrder));
    last = 0;
    for (s32 i = 0; i < total;)
    {
        symbol = Unpack_Symbol(z, &z->codes[0]);
        repeat = 1;
        if (symbol < 16)
            last = symbol;
        else if (symbol == 16)
            repeat = 3 + Unpack_Bits(z, 2);
        else
        {
            last = 0;
            repeat = symbol == 17 ? 3 + Unpack_Bits(z, 3) : 11 + Unpack_Bits(z, 7);
        }
        while (repeat-- && i < total)
            z->lengths[i++] = last;
    }
    Unpack_Codes(&z->codes[1], z->lengths + lits, total - lits);
    Unpack_Codes(&z->codes[0], z->lengths, lits);
}

/* ...or the ones every block could use */
static void Unpack_FixedCodes(Unpack* z)
{
    for (s32 i = 0; i < 288; ++i)
        z->lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    Unpack_Codes(&z->codes[0], z->lengths, 288);
    for (s32 i = 0; i < 30; ++i)
        z->lengths[i] = 5;
    Unpack_Codes(&z->codes[1], z->lengths, 30);
}

void Unpack_Read(Unpack* z, u8* dst, u32 vrom, u32 offset, const u8* known)
{
    const u8* from;
    u8* out;
    u32 last;
    u32 kind;
    u32 symbol;
    u32 length;
    u32 distance;
    s32 more;

    z->vrom = vrom;
    z->offset = offset;
    z->at = z->in + sizeof(z->in);
    z->bits = 0;
    z->left = 0;
    out = dst;
    do
    {
        last = Unpack_Bits(z, 1);
        kind = Unpack_Bits(z, 2);
        if (kind == 0)
        {
            /* As it is, from the next whole byte on */
            Unpack_Bits(z, z->left & 7);
            length = Unpack_Bits(z, 16);
            Unpack_Bits(z, 16);
            while (length--)
                *out++ = Unpack_Bits(z, 8);
            continue;
        }
        if (kind == 1)
            Unpack_FixedCodes(z);
        else
            Unpack_BlockCodes(z);
        while ((symbol = Unpack_Symbol(z, &z->codes[0])) != 256)
        {
            if (symbol < 256)
            {
                *out++ = symbol;
                continue;
            }
            /* Something that was there before: how long, how far back */
            symbol -= 257;
            length = symbol + 3;
            if (symbol == 28)
                length = 258;
            else if (symbol >= 8)
            {
                more = (symbol >> 2) - 1;
                length = ((4 + (symbol & 3)) << more) + 3 + Unpack_Bits(z, more);
            }
            symbol = Unpack_Symbol(z, &z->codes[1]);
            distance = symbol + 1;
            if (symbol >= 4)
            {
                more = (symbol >> 1) - 1;
                distance = ((2 + (symbol & 1)) << more) + 1 + Unpack_Bits(z, more);
            }
            if (distance > (u32)(out - dst))
            {
                from = known - (distance - (out - dst));
                while (length && from < known)
                {
                    *out++ = *from++;
                    length--;
                }
                from = dst;
            }
            else
                from = out - distance;
            while (length--)
                *out++ = *from++;
        }
    }
    while (!last);
}

#if defined(GAME_MM)
# define GameArena_MallocR      ((void* (*)(u32))0x80102c88)
# define GameArena_GetSizes     ((void (*)(u32* biggest, u32* unused, u32* used))0x80102d60)

void* GameMemory_Get(u32 size, u32 reserve)
{
    u32 biggest;
    u32 unused;
    u32 used;

    GameArena_GetSizes(&biggest, &unused, &used);
    return biggest > size + reserve ? GameArena_MallocR(size) : NULL;
}
#endif

/* Majora's Mask: the game's memory has plenty, ours little */
static void* sMemory;
#if defined(GAME_MM)
static u8 sMemoryGame;
#endif

void* Unpack_Memory(u32 size)
{
#if defined(GAME_MM)
    sMemory = GameMemory_Get(size, 0x1000);
    sMemoryGame = sMemory != NULL;
    if (sMemory)
        return sMemory;
#endif
    sMemory = malloc(size);
    return sMemory;
}

void Unpack_MemoryFree(void)
{
#if defined(GAME_MM)
    if (sMemoryGame)
    {
        ActorFree(sMemory);
        return;
    }
#endif
    free(sMemory);
}
