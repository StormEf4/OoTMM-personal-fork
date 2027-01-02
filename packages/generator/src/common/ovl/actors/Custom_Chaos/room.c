#include "chaos_local.h"

/*
 * Room to draw in
 *
 * A game whose display lists are full sends no picture that frame, and none
 * until there is room again: the picture stands still while the game goes
 * on. Ocarina of Time has the least: its opaque list, where the vertices and
 * matrices go too, has about 30 KB left in Kokiri Forest (Majora's Mask: 86).
 * An effect takes 1 to 22 KB, the list 6, the picker 24, and several run at
 * once.
 *
 * So in Ocarina of Time Chaos Mode draws in memory of its own. Between
 * Room_Begin and Room_End the game's opaque and see-through lists are that
 * memory, for all that draws with them; at the end the game's own lists come
 * back, with a call to what was drawn.
 *
 * In both games Room_Has says whether there is room for one more: what has
 * none is left out of that frame.
 */
#if defined(GAME_OOT)

#define ROOM_OPA    0x18000             /* The opaque list, with the vertices and matrices */
#define ROOM_XLU    0x4000
#define ROOM_SIZE   (ROOM_OPA + ROOM_XLU)
#define ROOM_LEAVE  0x20000             /* What stays free in the custom heap: the packs, enemies */

typedef struct
{
    u8*                 mem;            /* Two of them: the console may still draw the last frame */
    DisplayListBuffer   opa;            /* What is left of this frame's. Between Begin and End: the game's own */
    DisplayListBuffer   xlu;
    Gfx*                startOpa;       /* Where what is drawn since Begin starts */
    Gfx*                startXlu;
    u8                  tried;
    u8                  ready;
    u8                  open;
}
DrawRoom;

static DrawRoom sRoom;

static void Room_Set(DisplayListBuffer* buf, u8* mem, u32 size)
{
    buf->size = size;
    buf->ptr = (Gfx*)mem;
    buf->append = (Gfx*)mem;
    buf->end = (Gfx*)(mem + size);
}

static void Room_Own(PlayState* play)
{
    u8* mem;

    if (!sRoom.mem && !sRoom.tried)
    {
        sRoom.tried = 1;
        sRoom.mem = mallocWithReserve(ROOM_SIZE * 2, ROOM_LEAVE);
    }
    if (!sRoom.mem)
        return;
    mem = sRoom.mem + (play->state.gfxCtx->displayListCounter & 1) * ROOM_SIZE;
    Room_Set(&sRoom.opa, mem, ROOM_OPA);
    Room_Set(&sRoom.xlu, mem + ROOM_OPA, ROOM_XLU);
    sRoom.ready = 1;
}

void Room_EndFrame(void)
{
    sRoom.ready = 0;
}

void Room_Free(void)
{
    free(sRoom.mem);
    sRoom.mem = NULL;
    sRoom.ready = sRoom.tried = 0;
}

/* The game's list and Chaos Mode's change places */
static void Room_Swap(DisplayListBuffer* a, DisplayListBuffer* b)
{
    u32* pa;
    u32* pb;
    u32 v;

    pa = (u32*)a;
    pb = (u32*)b;
    for (u32 i = 0; i < sizeof(*a) / 4; ++i)
    {
        v = pa[i];
        pa[i] = pb[i];
        pb[i] = v;
    }
}

void Room_Begin(PlayState* play)
{
    GraphicsContext* gfx;

    if (!sRoom.ready || sRoom.open)
        return;
    gfx = play->state.gfxCtx;
    Room_Swap(&gfx->polyOpa, &sRoom.opa);
    Room_Swap(&gfx->polyXlu, &sRoom.xlu);
    sRoom.startOpa = gfx->polyOpa.append;
    sRoom.startXlu = gfx->polyXlu.append;
    sRoom.open = 1;
}

/* What was drawn since Begin is closed and called from the game's list */
static void Room_Call(DisplayListBuffer* own, DisplayListBuffer* game, Gfx* start)
{
    if (own->append != start)
    {
        gSPEndDisplayList(own->append++);
        gSPDisplayList(game->append++, start);
    }
    Room_Swap(own, game);
}

void Room_End(PlayState* play)
{
    GraphicsContext* gfx;

    if (!sRoom.open)
        return;
    gfx = play->state.gfxCtx;
    Room_Call(&gfx->polyOpa, &sRoom.opa, sRoom.startOpa);
    Room_Call(&gfx->polyXlu, &sRoom.xlu, sRoom.startXlu);
    sRoom.open = 0;
}

#endif

/* The picker's room, while it is open: it must always show */
static int sKeep;

void Room_Keep(int keep)
{
    sKeep = keep;
}

void Room_NewFrame(PlayState* play)
{
    sKeep = 0;
#if defined(GAME_OOT)
    Room_Own(play);
#endif
}

int Room_Has(PlayState* play, Gfx* dl, int size)
{
    GraphicsContext* gfx;

    gfx = play->state.gfxCtx;
    if (!dl)
        dl = gfx->polyOpa.append;
    return (u8*)gfx->polyOpa.end - (u8*)dl >= size + sKeep
        && (u8*)gfx->polyXlu.end - (u8*)gfx->polyXlu.append >= ROOM_XLU_MIN;
}
