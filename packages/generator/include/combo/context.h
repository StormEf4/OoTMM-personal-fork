#ifndef COMBO_CONTEXT_H
#define COMBO_CONTEXT_H

#include <combo/util.h>

typedef struct PACKED ALIGNED(4)
{
    char    magic[8];
    u32     valid;
    u32     saveIndex;
    u32     entrance;
    u32     multiSeqGame;
    u32     multiSeqNet;
    u32     isDungeonEntranceSpawn:1;
    u32     isFwSpawn:1;
    u32     fwSpawnAge:1;
    u32     isMultiConnected:1;
    u32     musicDungeon:5;
    /* Fork: Host Pranks. What is left of the voice and the sky, so they go on after a game switch (Custom_Pranks/pranks.c): 10 bits of seconds for the voice, 10 for the sky, 2 for the sky's image. Spare bits of the flags word, so the struct keeps upstream's size. */
    u32     prank:22;
    u32     waterReturn ALIGNED(4);
}
ComboContext;

_Static_assert(sizeof(ComboContext) == 0x24, "ComboContext size is wrong"); /* Fork: prank must not grow it */
_Static_assert(__builtin_offsetof(ComboContext, waterReturn) == 0x20, "ComboContext.waterReturn is misplaced");

extern ComboContext gComboCtx;

void Context_Init(void);
void Context_Export(void);

#endif
