#ifndef COMBO_ELEGY_HINTS_H
#define COMBO_ELEGY_HINTS_H

/*
 * Fork: Elegy Statue Hints (Custom > General, docs/custom/elegy-hints.md).
 *
 * Talking to an Elegy of Emptiness statue lets the player pick an item of
 * their pool and, for 500 Rupees, learn the regions that hold it. Once per
 * save file. The payload only spawns the actor the player talks to
 * (src/common/elegy_hints.c), the rest is the overlay
 * src/common/ovl/actors/Custom_Elegy_Hint.
 */

#include <combo.h>
#include <combo/config.h>

/* The table written by the generator (lib/combo/randomizer/elegy-hints.ts),
 * uncompressed and big endian like the structs below. Items are grouped by
 * category (game << 4 | kind) and the categories are in table order. */
#define ELEGY_HINTS_VROM        0xf1300000
#define ELEGY_HINTS_REGIONS     4
#define ELEGY_HINTS_CATEGORIES  18  /* 3 games (OoT, MM, shared) x 6 kinds */
#define ELEGY_HINTS_PRICE       500

typedef struct
{
    u16 itemCount;
    u16 categoryCount;
    u16 itemsOffset;
    u8  pad[10];
}
ElegyHintsHeader;

typedef struct
{
    u8  category;
    u8  pad;
    u16 first;
    u16 count;
    u8  pad2[2];
}
ElegyHintsCategory;

typedef struct
{
    s16 gi;
    u8  category;
    u8  regionCount;                    /* Every region that holds a copy, up to 255: only the first ELEGY_HINTS_REGIONS are named */
    u8  region[ELEGY_HINTS_REGIONS];
    u8  world[ELEGY_HINTS_REGIONS];     /* 1-based */
    u8  pad[4];
}
ElegyHintsItem;

/* Set by the overlay while it is spawned */
extern Actor* gElegyHint;

/* Called by the statues every frame (OoT: Custom_Torch2's update, MM:
 * Elegy_FadeSpeed in src/mm/patches/elegy_speedups.c) to spawn the actor the
 * player talks to. Inline: MM's code space is nearly full. */
static inline void ElegyHints_Spawn(PlayState* play)
{
    if (!gElegyHint && Config_Flag(CFG_CUSTOM_ELEGY_HINTS))
        gElegyHint = Actor_Spawn(&play->actorCtx, play, ACTOR_CUSTOM_ELEGY_HINT, 0.f, 0.f, 0.f, 0, 0, 0, 0);
}

#endif
