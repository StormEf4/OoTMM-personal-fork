/*
 * Fork: Chaos Mode, memory from elsewhere than its own heap, and what reads
 * its packed files, which is only there while it does (chaos_reader.h).
 *
 * Notes: docs/custom/code-space.md.
 */
#include "chaos_reader.h"
#include <combo/chaos.h>
#include <combo/custom.h>
#include <combo/dma.h>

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

void* Chaos_Temp(u32 size)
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

void Chaos_TempFree(void)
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

/* From our own heap, in Majora's Mask too: Chaos_LoadModule gives back there what it doesn't need. The packs leave more
 * than this takes (PACK_RESERVE in chaos.c) */
static void* sReader;

const ChaosReader* Chaos_ReaderGet(void)
{
    DmaEntry file;

    if (!comboDmaLookup(&file, CHAOS_READER_VROM))
        return NULL;
    sReader = malloc(file.vend - file.vstart);
    if (!sReader)
        return NULL;
    return Chaos_LoadModule(sReader, comboDmaLoadFile(sReader, CHAOS_READER_VROM));
}

void Chaos_ReaderFree(void)
{
    free(sReader);
}
