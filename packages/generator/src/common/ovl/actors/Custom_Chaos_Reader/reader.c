/*
 * Fork: Chaos Mode, reading the effect packs (lib/build/pack-chaos.ts, which
 * writes them) and what reads any of its packed files (reader.h).
 *
 * Notes: docs/custom/code-space.md.
 */
#include "reader.h"

void Unpack_From(Unpack* z, u32 vrom, u32 offset)
{
    z->vrom = vrom;
    z->offset = offset;
    z->at = z->in + sizeof(z->in);
}

static void Unpack_More(Unpack* z)
{
    comboDmaLoadFilePartial(z->in, z->vrom, z->offset, sizeof(z->in));
    z->offset += sizeof(z->in);
    z->at = z->in;
}

u32 Unpack_Byte(Unpack* z)
{
    if (z->at == z->in + sizeof(z->in))
        Unpack_More(z);
    return *z->at++;
}

/* The bits that wait to be read, while they are: the next one is the highest */
typedef struct
{
    u32 bits;
    s32 left;
}
UnpackBits;

/* At least n of them, up to 16. (They come in twos of bytes: once is always enough) */
UNPACK_INLINE void Unpack_Need(Unpack* z, UnpackBits* b, s32 n)
{
    if (b->left >= n)
        return;
    if (z->at == z->in + sizeof(z->in))
        Unpack_More(z);
    b->bits |= (u32)*(const u16*)z->at << (16 - b->left);
    b->left += 16;
    z->at += 2;
}

UNPACK_INLINE u32 Unpack_Take(UnpackBits* b, s32 n)
{
    u32 bits;

    bits = b->bits >> (32 - n);
    b->bits <<= n;
    b->left -= n;
    return bits;
}

UNPACK_INLINE u32 Unpack_Bits(Unpack* z, UnpackBits* b, s32 n)
{
    if (!n)
        return 0;
    Unpack_Need(z, b, n);
    return Unpack_Take(b, n);
}

UNPACK_INLINE u32 Unpack_Symbol(UnpackPacks* z, UnpackBits* b, const UnpackCode* c)
{
    u32 next;
    s32 n;

    Unpack_Need(&z->file, b, UNPACK_CODE_BITS);
    next = b->bits >> (32 - UNPACK_CODE_BITS);
    n = c->shortest;
    while (next >= c->limit[n])
        n++;
    return z->symbols[c->base[n] + Unpack_Take(b, n)];
}

/* All the codes, that both games' packs share. The memory they are in has room for `more` bytes after them: free it with
 * Chaos_TempFree. NULL: there's none */
UNPACK_FAST static UnpackPacks* Unpack_Codes(u32 more)
{
    ALIGNED(16) u32 used[4];
    u8 lengthOf[1 << UNPACK_LENGTH_BITS];
    u8 lengths[16];
    u16 place[UNPACK_CODE_BITS + 1];
    UnpackPacks* z;
    UnpackCode* c;
    UnpackBits b;
    u32 token;
    u32 all;
    u32 many;
    u32 code;
    s32 count;
    s32 at;

    comboDmaLoadFilePartial(used, CHAOS_CODES_VROM, 0, sizeof(used));
    z = Chaos_Temp(sizeof(UnpackPacks) + (used[0] + 16) * sizeof(u16) + more);
    if (!z)
        return NULL;
    z->symbols = (u16*)((u8*)(z + 1) + more);
    Unpack_From(&z->file, CHAOS_CODES_VROM, 4);
    for (s32 i = 0; i < ARRAY_COUNT(z->codeOf); ++i)
        z->codeOf[i] = Unpack_Byte(&z->file);

    /* A code is how long each symbol's is: those of a length follow each other in the symbols' order, each length after
     * the one before. That is written with a code too, a short one: what each of its next bits can be, and its length */
    b.bits = 0;
    b.left = 0;
    for (s32 i = 0; i < 16; ++i)
        lengths[i] = Unpack_Bits(&z->file, &b, 4);
    at = 0;
    for (s32 n = 1; n <= UNPACK_LENGTH_BITS; ++n)
    {
        for (s32 i = 0; i < 16; ++i)
        {
            for (s32 j = 0; lengths[i] == n && j < 1 << (UNPACK_LENGTH_BITS - n); ++j)
                lengthOf[at++] = i << 4 | n;
        }
    }

    at = 0;
    all = 0;
    for (s32 i = 0; i < UNPACK_CODES + UNPACK_DISTANCE_CODES; ++i)
    {
        /* Which symbols it has (`at`: runs of those it doesn't have go on in the next code) */
        c = &z->codes[i];
        count = i < UNPACK_CODES ? UNPACK_SYMBOLS : UNPACK_DISTANCES;
        bzero(place, sizeof(place));
        many = 0;
        while (at < count)
        {
            Unpack_Need(&z->file, &b, UNPACK_LENGTH_BITS);
            token = lengthOf[b.bits >> (32 - UNPACK_LENGTH_BITS)];
            Unpack_Take(&b, token & 0xf);
            token >>= 4;
            if (token > UNPACK_CODE_BITS)
            {
                at += token == UNPACK_CODE_BITS + 1 ? 3 + Unpack_Bits(&z->file, &b, 3) : 11 + Unpack_Bits(&z->file, &b, 7);
                continue;
            }
            if (token)
            {
                place[token]++;
                z->order[many++] = token << 12 | at;
            }
            at++;
        }
        at -= count;

        /* Where those of each length are */
        code = 0;
        c->shortest = 0;
        for (s32 n = 1; n <= UNPACK_CODE_BITS; ++n)
        {
            token = place[n];
            place[n] = all;
            c->base[n] = all - code;
            all += token;
            code += token;
            c->limit[n] = code << (UNPACK_CODE_BITS - n);
            code <<= 1;
            if (token && !c->shortest)
                c->shortest = n;
        }
        for (u32 j = 0; j < many; ++j)
            z->symbols[place[z->order[j] >> 12]++] = z->order[j] & 0xfff;
    }
    return z;
}

/* What the byte at `o` of a pack depends on (chaosContext in lib/build/pack-chaos.ts) */
UNPACK_INLINE u32 Unpack_Context(const UnpackPacks* z, const u8* out, u32 o)
{
    u32 last;
    u32 op;

    if (o < z->text)
    {
        op = o < 4 ? 0 : out[(o & 3) ? -(s32)(o & 3) : -4] >> 2;
        if ((o & 3) < 3)
            return (o & 3) << 6 | op;
        last = out[-1];
        if (op == 0 || op == 17)
            last = (last >> 3) & 3;
        else
            last = last == 0 ? 0 : last == 0xff ? 1 : last < 0x80 ? 2 : 3;
        return (3 + last) << 6 | op;
    }
    last = o ? out[-1] : 0;
    if (o < z->image)
        return 448 + ((o & 3) << 2) + (last == 0 ? 0 : last >= 0xc0 ? 1 : last < 0x40 ? 2 : 3);
    if (o >= z->size - sizeof(ChaosModuleEnd))
        return 480;
    return ((o - z->image) & 1) ? 464 + (last >> 5) : 472 + (out[-2] >> 5);
}

/* A pack's file, to dst. known: the pack that it was packed to follow, if any (it can repeat things from there) */
UNPACK_FAST static void Unpack_Pack(UnpackPacks* z, u8* dst, u32 vrom, const u8* known, u32 knownSize)
{
    /* How long a copy is: the least of each class (0: 1), and how many bits say how much more */
    static const u8 kMore[UNPACK_LENGTHS] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8 };
    static const u8 kLeast[UNPACK_LENGTHS] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 13, 17, 21, 29, 37, 53, 85, 149 };
    u32 lasts[UNPACK_LASTS];
    const u8* from;
    UnpackBits b;
    u32 symbol;
    u32 length;
    u32 distance;
    u32 after;
    u32 which;
    s32 more;
    u32 size;
    u32 o;

    Unpack_From(&z->file, vrom, 0);
    b.bits = 0;
    b.left = 0;
    size = Unpack_Bits(&z->file, &b, 16) << 16;
    size |= Unpack_Bits(&z->file, &b, 16);
    z->size = size;
    z->text = Unpack_Bits(&z->file, &b, 16);
    z->image = Unpack_Bits(&z->file, &b, 16);
    lasts[0] = knownSize ? knownSize : 4;
    lasts[1] = 8;
    lasts[2] = 12;
    after = 0;
    for (o = 0; o < size;)
    {
        symbol = Unpack_Symbol(z, &b, &z->codes[z->codeOf[after + Unpack_Context(z, dst + o, o)]]);
        if (symbol < 256)
        {
            dst[o++] = symbol;
            after = 0;
            continue;
        }

        /* Something that was there before: how long, how far back */
        after = UNPACK_CONTEXTS;
        symbol -= 256;
        for (which = 0; symbol >= UNPACK_LENGTHS; symbol -= UNPACK_LENGTHS)
            which++;
        length = kLeast[symbol] + Unpack_Bits(&z->file, &b, kMore[symbol]);
        if (which)
            distance = lasts[--which];
        else
        {
            which = UNPACK_LASTS - 1;
            symbol = Unpack_Symbol(z, &b, &z->codes[UNPACK_CODES + (length < 3 ? 0 : length < 4 ? 1 : length < 8 ? 2 : 3)]);
            distance = symbol < UNPACK_WORDS ? symbol : symbol - UNPACK_WORDS;
            if (distance >= 4)
            {
                more = (distance >> 1) - 1;
                distance = (2 + (distance & 1)) << more;
                distance |= Unpack_Bits(&z->file, &b, more);
            }
            if (symbol >= UNPACK_WORDS)
                distance <<= 2;
        }
        if (which > 1)
            lasts[2] = lasts[1];
        if (which)
            lasts[1] = lasts[0];
        lasts[0] = distance;

        from = dst + o - distance;
        if (distance > o)
        {
            from = known + knownSize - (distance - o);
            for (; length && from < known + knownSize; --length)
                dst[o++] = *from++;
            from = dst;
        }
        while (length--)
            dst[o++] = *from++;
    }
}

int Reader_Pack(int pack, u8* dst)
{
    UnpackPacks* z;
#if defined(GAME_MM)
    ALIGNED(16) u32 size[4];
    u8* known;

    /* What Majora's Mask's follows: Ocarina of Time's */
    comboDmaLoadFilePartial(size, CHAOS_PACK_OOT_VROM(pack), 0, sizeof(size));
    z = Unpack_Codes(size[0]);
    if (!z)
        return 0;
    known = (u8*)(z + 1);
    Unpack_Pack(z, known, CHAOS_PACK_OOT_VROM(pack), NULL, 0);
    Unpack_Pack(z, dst, CHAOS_PACK_VROM(pack), known, size[0]);
#else
    z = Unpack_Codes(0);
    if (!z)
        return 0;
    Unpack_Pack(z, dst, CHAOS_PACK_VROM(pack), NULL, 0);
#endif
    Chaos_TempFree();
    return 1;
}

static const ChaosReader kReader = { Reader_Pack, Reader_Model };

/* Type 0x13: neither an actor nor a pack (lib/combo/randomizer/custom-chaos.ts adds it to the ROM) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x13 }, 0, (void*)&kReader };
