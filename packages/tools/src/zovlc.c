/*
 * Fork: Chaos Mode's module and its effect packs, out of the linked game
 * (ELF) and into the files the ROM gets (.zovlc). Made for being small, in
 * the ROM and in memory, where zovl makes the game's own kind of overlay:
 * the relocations take a quarter of the room, zeros at the end aren't
 * stored, code can share the high half of an address (the game's loader
 * can't follow that), and a pack can use the Chaos module's functions and
 * data by name, wherever each of them is loaded.
 *
 *   zovlc <elf> <module> <out> [<base>]
 *
 * base: the module whose symbols this one may use.
 *
 * The file: a header for the generator, as zovl's (where the module was
 * linked: start and end, 4 bytes each, and its .meta, 56 bytes), then what is
 * loaded (Chaos_LoadModule in packages/generator/src/common/chaos.c):
 *
 *   the image      code and data, to the last byte that isn't bss
 *   relocations    2 bytes each: kind << 13 | how many words after the last one
 *                  (the first: after the word before the image). Kinds: 0 a
 *                  word, 1 a jump, 2 a high half (its address's low half
 *                  follows, 2 more bytes), 3 a low half; + 4: in the base
 *                  module. How many 0: the end, or with kind 1, nothing for
 *                  the next 0x1fff words
 *   four words     how long the image is, what the module takes in memory
 *                  (never more than the whole file does), where it was linked,
 *                  and the address in its .meta: what it offers
 *                  (ChaosModuleEnd in include/combo/chaos.h)
 *
 * Notes: docs/custom/code-space.md.
 */
#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define META_SIZE   56
#define HEADER_SIZE (8 + META_SIZE)
#define SKIP        0x1fff

enum { TEXT, DATA, RODATA, BSS, SECTIONS };

static const char* const kNames[SECTIONS] = { ".text", ".data", ".rodata", ".bss" };

enum { NOWHERE, OWN, BASE };

typedef struct
{
    uint32_t at;        /* Its place in the image */
    uint8_t  kind;
    uint16_t low;       /* A high half: the low half of its address */
}
Reloc;

static uint8_t*     sElf;
static long         sElfSize;
static const char*  sNames;
static uint8_t*     sIn;            /* Which module each section is of: NOWHERE, OWN, BASE */
static Reloc*       sRelocs;
static int          sRelocCount;

static void fail(const char* what, const char* name)
{
    fprintf(stderr, "zovlc: %s%s%s\n", what, name ? ": " : "", name ? name : "");
    exit(1);
}

static uint32_t rd32(const void* p)
{
    const uint8_t* b = p;
    return ((uint32_t)b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
}

static uint16_t rd16(const void* p)
{
    const uint8_t* b = p;
    return (b[0] << 8) | b[1];
}

static void put32(FILE* f, uint32_t v)
{
    uint8_t b[4] = { v >> 24, v >> 16, v >> 8, v };
    fwrite(b, 4, 1, f);
}

static void put16(FILE* f, uint16_t v)
{
    uint8_t b[2] = { v >> 8, v };
    fwrite(b, 2, 1, f);
}

/* The ELF's header fields, as they are in the file: big endian */
static const Elf32_Shdr* section(int i)
{
    const Elf32_Ehdr* eh = (const Elf32_Ehdr*)sElf;

    if (i < 0 || i >= rd16(&eh->e_shnum))
        fail("no such section", NULL);
    return (const Elf32_Shdr*)(sElf + rd32(&eh->e_shoff) + i * sizeof(Elf32_Shdr));
}

static int find(const char* prefix, const char* module, const char* name)
{
    const Elf32_Ehdr* eh = (const Elf32_Ehdr*)sElf;
    char full[256];

    snprintf(full, sizeof(full), "%s.%s%s", prefix, module, name);
    for (int i = 0; i < rd16(&eh->e_shnum); ++i)
    {
        if (!strcmp(sNames + rd32(&section(i)->sh_name), full))
            return i;
    }
    return -1;
}

static void load(const char* path)
{
    const Elf32_Ehdr* eh;
    FILE* f;

    f = fopen(path, "rb");
    if (!f)
        fail("can't open", path);
    fseek(f, 0, SEEK_END);
    sElfSize = ftell(f);
    rewind(f);
    sElf = malloc(sElfSize);
    if (!sElf || fread(sElf, sElfSize, 1, f) != 1)
        fail("can't read", path);
    fclose(f);
    eh = (const Elf32_Ehdr*)sElf;
    if (sElfSize < (long)sizeof(*eh) || memcmp(eh->e_ident, ELFMAG, SELFMAG) || eh->e_ident[EI_DATA] != ELFDATA2MSB)
        fail("not a big endian ELF file", path);
    sNames = (const char*)sElf + rd32(&section(rd16(&eh->e_shstrndx))->sh_offset);
    sIn = calloc(rd16(&eh->e_shnum), 1);
}

static void add(uint32_t at, int kind, uint16_t low)
{
    static int sRoom;

    if (sRelocCount == sRoom)
    {
        sRoom = sRoom ? sRoom * 2 : 1024;
        sRelocs = realloc(sRelocs, sRoom * sizeof(Reloc));
        if (!sRelocs)
            fail("out of memory", NULL);
    }
    sRelocs[sRelocCount++] = (Reloc){ at, kind, low };
}

/* The relocations of one section: which words move with this module, or with the base */
static void relocs(const char* module, int sec, uint8_t* image, uint32_t start)
{
    const Elf32_Shdr* sh;
    const Elf32_Rel* rel;
    const Elf32_Sym* syms;
    uint32_t info;
    uint32_t at;
    uint32_t word;
    int count;
    int own;
    int in;
    int i;
    int k;

    i = find(".rel", module, kNames[sec]);
    if (i < 0)
        return;
    sh = section(i);
    rel = (const Elf32_Rel*)(sElf + rd32(&sh->sh_offset));
    count = rd32(&sh->sh_size) / sizeof(Elf32_Rel);
    syms = (const Elf32_Sym*)(sElf + rd32(&section(rd32(&sh->sh_link))->sh_offset));
    own = find("", module, kNames[sec]);
    if (own < 0)
        fail("relocations without a section", module);

    for (i = 0; i < count; ++i)
    {
        info = rd32(&rel[i].r_info);
        in = rd16(&syms[ELF32_R_SYM(info)].st_shndx);
        in = in < rd16(&((const Elf32_Ehdr*)sElf)->e_shnum) ? sIn[in] : NOWHERE;
        if (in == NOWHERE)
            continue;
        at = rd32(&rel[i].r_offset) - start;
        word = rd32(image + at);
        in = in == BASE ? 4 : 0;
        switch (ELF32_R_TYPE(info))
        {
        case R_MIPS_32:
            add(at, in + 0, 0);
            break;
        case R_MIPS_26:
            add(at, in + 1, 0);
            break;
        case R_MIPS_HI16:
            /* Its low half is that of the next one for the same symbol: how the linker reads them, too */
            for (k = i + 1; k < count; ++k)
            {
                if (ELF32_R_TYPE(rd32(&rel[k].r_info)) == R_MIPS_LO16 && ELF32_R_SYM(rd32(&rel[k].r_info)) == ELF32_R_SYM(info))
                    break;
            }
            if (k == count)
                fail("a high half without its low half", module);
            if ((word >> 26) != 0x0f)
                fail("a high half that isn't loaded with lui", module);
            add(at, in + 2, rd32(image + rd32(&rel[k].r_offset) - start) & 0xffff);
            break;
        case R_MIPS_LO16:
            add(at, in + 3, 0);
            break;
        default:
            fail("a kind of relocation it doesn't know", module);
        }
        if (at & 3)
            fail("a relocation off a word", module);
    }
}

static int byPlace(const void* a, const void* b)
{
    uint32_t x = ((const Reloc*)a)->at;
    uint32_t y = ((const Reloc*)b)->at;

    return x < y ? -1 : x > y;
}

int main(int argc, char** argv)
{
    const Elf32_Shdr* sh;
    const char* module;
    uint8_t* image;
    uint8_t meta[META_SIZE];
    uint32_t start;
    uint32_t end;
    uint32_t size;
    uint32_t last;
    uint32_t words;
    long out;
    FILE* f;
    int sec[SECTIONS];
    int i;

    if (argc != 4 && argc != 5)
        fail("usage: zovlc <elf> <module> <out> [<base>]", NULL);
    load(argv[1]);
    module = argv[2];

    /* Where it is, and where the module it uses is */
    start = 0xffffffff;
    end = 0;
    for (i = 0; i < SECTIONS; ++i)
    {
        if (argc == 5 && (sec[i] = find("", argv[4], kNames[i])) >= 0)
            sIn[sec[i]] = BASE;
        sec[i] = find("", module, kNames[i]);
        if (sec[i] < 0)
            continue;
        sIn[sec[i]] = OWN;
        sh = section(sec[i]);
        if (!rd32(&sh->sh_size))
            continue;
        if (rd32(&sh->sh_addr) < start)
            start = rd32(&sh->sh_addr);
        if (rd32(&sh->sh_addr) + rd32(&sh->sh_size) > end)
            end = rd32(&sh->sh_addr) + rd32(&sh->sh_size);
    }
    if (start >= end || (start & 15))
        fail("no such module", module);
    end = (end + 15) & ~15u;

    /* The image, to the last section that has something */
    image = calloc(end - start, 1);
    size = 0;
    for (i = 0; i < BSS; ++i)
    {
        if (sec[i] < 0)
            continue;
        sh = section(sec[i]);
        if (rd32(&sh->sh_type) == SHT_NOBITS)
            continue;
        memcpy(image + rd32(&sh->sh_addr) - start, sElf + rd32(&sh->sh_offset), rd32(&sh->sh_size));
        if (rd32(&sh->sh_size) && rd32(&sh->sh_addr) + rd32(&sh->sh_size) - start > size)
            size = rd32(&sh->sh_addr) + rd32(&sh->sh_size) - start;
    }
    size = (size + 3) & ~3u;
    if (sec[BSS] >= 0 && rd32(&section(sec[BSS])->sh_size) && rd32(&section(sec[BSS])->sh_addr) - start < size)
        fail("its bss isn't last", module);
    for (i = 0; i < BSS; ++i)
        relocs(module, i, image, start);
    qsort(sRelocs, sRelocCount, sizeof(Reloc), byPlace);

    i = find("", module, ".meta");
    if (i < 0 || rd32(&section(i)->sh_size) > META_SIZE)
        fail("its .meta is missing or too big", module);
    memset(meta, 0, sizeof(meta));
    memcpy(meta, sElf + rd32(&section(i)->sh_offset), rd32(&section(i)->sh_size));

    f = fopen(argv[3], "wb");
    if (!f)
        fail("can't write", argv[3]);
    put32(f, start);
    put32(f, end);
    fwrite(meta, META_SIZE, 1, f);
    fwrite(image, size, 1, f);
    last = (uint32_t)-4;
    for (i = 0; i < sRelocCount; ++i)
    {
        words = (sRelocs[i].at - last) / 4;
        if (!words)
            fail("two relocations of one word", module);
        for (; words > SKIP; words -= SKIP)
            put16(f, 1 << 13);
        put16(f, sRelocs[i].kind << 13 | words);
        if ((sRelocs[i].kind & 3) == 2)
            put16(f, sRelocs[i].low);
        last = sRelocs[i].at;
    }
    put16(f, 0);
    /* Whole lines of the cache, as every file in the ROM, and room to load it where it runs */
    for (out = ftell(f) - HEADER_SIZE; out % 16 || out + 16 < end - start; ++out)
        fputc(0, f);
    put32(f, size);
    put32(f, end - start);
    put32(f, start);
    fwrite(meta + 8, 4, 1, f);
    if (fclose(f))
        fail("can't write", argv[3]);
    return 0;
}
