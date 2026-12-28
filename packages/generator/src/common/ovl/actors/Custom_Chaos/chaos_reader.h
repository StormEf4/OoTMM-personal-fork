#ifndef CUSTOM_CHAOS_READER_H
#define CUSTOM_CHAOS_READER_H

#include <combo.h>
#include "chaos_models.h"

/*
 * Fork: Chaos Mode, its packed files: the effect packs (packed by
 * lib/build/pack-chaos.ts) and the models (scripts/chaos_pack.py).
 *
 * What reads them (Custom_Chaos_Reader) takes 10 KB, and is needed for a
 * moment when an effect starts. So it is a file of its own, like a pack: the
 * module gets it (Chaos_ReaderGet), uses it and gives its memory back
 * (Chaos_ReaderFree).
 *
 * Notes: docs/custom/code-space.md.
 */

/* What it offers. Each needs memory of its own while it works: 0 if there's none */
typedef struct
{
    /* Pack number `pack`, `size` bytes, to dst: as zovlc.c made it, still to be linked (Chaos_LoadModule) */
    int (*pack)(int pack, u8* dst);
    /* The model whose answers start at `offset` of the models' file: its vertices, and right after them its display list, up
     * to `end`. textures: where it has them in memory */
    int (*model)(u32 offset, Vtx* vtx, Gfx* list, Gfx* end, u8* textures);
}
ChaosReader;

/* NULL: there's no memory for it */
const ChaosReader* Chaos_ReaderGet(void);
void Chaos_ReaderFree(void);

/* The models' file (CHAOS_MODELS_VROM): a row for each (K3ModelInfo), the textures they share, how likely each answer is
 * at first (model.c), then the models */
#define MODEL_ROW           32
#define MODEL_TEXTURE       512     /* Bytes: 32x32, 4 bits each */
#define MODEL_TEXTURES_AT   (K3M_MAX * MODEL_ROW)
#define MODEL_LIKELY_AT     (MODEL_TEXTURES_AT + K3M_TEXTURES * MODEL_TEXTURE)

/* Memory for a moment, one piece at a time. NULL: there's none */
#pragma GCC visibility push(default)
void* Chaos_Temp(u32 size);
void Chaos_TempFree(void);
#pragma GCC visibility pop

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
