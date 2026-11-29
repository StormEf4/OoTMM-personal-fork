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
    /* Fork: Host Pranks. What is left of the voice and the sky, so they go on after a game switch (Custom_Pranks/pranks.c). The three spare bytes after the flags: plain bytes, so the code that uses the flags stays as it is. */
    u8      prank[3];
}
ComboContext;

_Static_assert(sizeof(ComboContext) == 0x20, "ComboContext size is wrong");
_Static_assert(__builtin_offsetof(ComboContext, prank) == 0x1d, "ComboContext.prank is misplaced");

extern ComboContext gComboCtx;

void Context_Init(void);
void Context_Export(void);

#endif
