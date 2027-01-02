/*
 * Fork: Chaos Mode, how the effects look (chaos_lib.h, "Drawing on the
 * screen"): the game's own text font, with a shadow, an outline or a shine;
 * smooth circles, rings and glows; rounded, shaded panels and bars; a pack's
 * own pictures; and the textures of the sparks, smoke and notes that
 * packlib.c draws in the world.
 *
 * Everything is drawn with texture rectangles, filtered, so edges are smooth
 * at any size. Only what is being drawn is in memory: a letter (the game's
 * own, nes_font_static) or a picture (chaos_art.bin, which
 * scripts/chaos-art.py draws) is read from the ROM the first time it is
 * needed, in the place of the one not drawn for the longest time.
 *
 * Notes: docs/custom/chaos-art.md.
 */
#include "chaos_lib.h"
#include "chaos_reader.h"
#include <combo/custom.h>

/* nes_font_static: the letters of the text boxes, 16x16 I4 each, from ' ',
 * then the game's button icons ((A), (B), (C), L, R, Z, the four C buttons,
 * the trigger and the stick) */
#if defined(GAME_OOT)
# define FONT_FILE      21
# define FONT_ICON0     127
#else
# define FONT_FILE      28
# define FONT_ICON0     144
#endif
#define FONT_ASCII      95
#define FONT_ICONS      12
#define FONT_GLYPHS     (FONT_ASCII + FONT_ICONS)
#define FONT_BYTES      128             /* A letter in the ROM: 16x16... */
#define GLYPH_TEX       32              /* ...and here: twice as fine (Art_Sharpen) */
#define GLYPH_BYTES     (GLYPH_TEX * GLYPH_TEX / 2)
#define GLYPH_SLOTS     64              /* Letters kept in memory, loaded as they are needed */

/*
 * The pictures (chaos_art.bin, at CHAOS_ART_VROM): 32x32 texels, 4 bits each.
 * Discs and rings are only their top left quarter, mirrored: as fine as twice
 * the size. The ones over DISC_BIG pixels of radius have quarters of 64x64.
 * A badge is 48x48 texels of light and cover, 8 bits each, then the shine over
 * it: 24x24, 4 bits each, in rows of 32.
 */
#define SMALL_TEX       32
#define BIG_TEX         64
#define SMALL_BYTES     (SMALL_TEX * SMALL_TEX / 2)
#define BIG_BYTES       (BIG_TEX * BIG_TEX / 2)
#define BADGE_TEX       48
#define BADGE_SHINE     24
#define BADGE_BYTES     (BADGE_TEX * BADGE_TEX + BADGE_SHINE * SMALL_TEX / 2)
#define SMALL_SLOTS     20              /* Kept in memory... */
#define BIG_SLOTS       5               /* ...the badges, the big disc, a ring */
#define DISC_BIG        28.f
#define SAFE_AGE        2               /* A slot not drawn for as many frames can change: no picture still being drawn uses it */

/* What a slot holds: a file of chaos_art.bin (+ 1), or a ring (its hole, in
 * 64ths of its size), made here. 0: nothing yet */
#define PIC_SOFT(kind)  (1 + (kind))
#define PIC_DISC        (1 + ART_TEXTURES)
#define PIC_BADGE(kind) (0x40 + (kind))
#define PIC_RING(hole)  (0x80 + (hole))
/* In the file: the small ones, the big disc, the badges */
#define FILE_DISC       (PIC_DISC * SMALL_BYTES)
#define FILE_BADGES     (FILE_DISC + BIG_BYTES)

/* How wide each letter is (the game's own sFontWidths, from ' ' to '~') */
static const u8 kFontAdvance[FONT_ASCII] = {
    8, 8, 6, 9, 9, 14, 12, 3, 7, 7, 7, 9, 4, 6, 4, 9,
    10, 5, 9, 9, 10, 9, 9, 9, 9, 9, 6, 6, 9, 11, 9, 11,
    13, 12, 9, 11, 11, 8, 8, 12, 10, 4, 8, 10, 8, 13, 11, 13,
    9, 13, 10, 10, 9, 10, 11, 15, 11, 10, 10, 7, 10, 7, 10, 9,
    5, 8, 9, 8, 9, 9, 6, 9, 8, 4, 6, 8, 4, 12, 9, 9,
    9, 9, 7, 8, 7, 8, 9, 12, 8, 9, 8, 7, 5, 7, 10,
};

/* The button icons' colors, as on the game's buttons: A, B, C, L, R, Z, the
 * C buttons, the trigger and the stick */
static const u32 kIconColor[FONT_ICONS] = {
    0x5a78ffff, 0x3cd23cff, 0xffd23cff, 0xd2d2d2ff, 0xd2d2d2ff, 0xd2d2d2ff,
    0xffd23cff, 0xffd23cff, 0xffd23cff, 0xffd23cff, 0xd2d2d2ff, 0xd2d2d2ff,
};

/* The letters and pictures, read from the ROM when they are needed (55 KB) */
typedef struct
{
    u8  glyph[GLYPH_SLOTS][GLYPH_BYTES];
    u8  small[SMALL_SLOTS][SMALL_BYTES];
    u8  big[BIG_SLOTS][BADGE_BYTES];
}
ArtTextures;

static ArtTextures* sTex;               /* Art_Textures */
#if defined(GAME_MM)
static u8           sTexGame;           /* In the game's memory, not in ours */
static u8           sTexPlace;          /* gChaosInfo.places */
static u16          sTexTried;
#endif

static struct
{
    u8  ramp[16 * 16 / 2] ALIGNED(16);  /* 16x16: bright at the top, dark at the bottom */
    u8  font[FONT_BYTES] ALIGNED(16);   /* A letter as the ROM has it */
    u8  picIn[SMALL_SLOTS + BIG_SLOTS]; /* The picture in each slot (PIC_*) */
    u16 picAt[SMALL_SLOTS + BIG_SLOTS]; /* The frame it was last drawn in */
    u8  slotOf[FONT_GLYPHS];            /* Where each letter is (0xff: not loaded) */
    u8  glyphIn[GLYPH_SLOTS];           /* The letter in each slot (0xff: none) */
    u16 usedAt[GLYPH_SLOTS];            /* The frame it was last drawn in */
    u16 frame;
    u16 loaded;                         /* What is in the texture memory: a PIC_*, with TMEM_BIG, or TMEM_RAMP (0: not known) */
    u8  combine;                        /* The color combiner set (ART_CC_*) */
    u8  primSet;
    u32 prim;                           /* The color set, once primSet */
    Gfx* last;                          /* Where the last drawing ended: the four above hold only there */
    Gfx* end;                           /* Where the display list has to end (NULL: none to draw in) */
    f32 boxLeft;                        /* This frame's big boxes: how far left they reach, from where, to where */
    f32 boxTop;
    f32 boxBottom;
}
sArt;

#define TMEM_BIG        0x100
#define TMEM_RAMP       0x200

enum
{
    ART_CC_NONE,
    ART_CC_TINT,        /* The color, its alpha times the texture (a mask) */
    ART_CC_RAMP,        /* From the top color to the bottom one, along the texture */
    ART_CC_MODULATE,    /* A picture, times the color */
    ART_CC_FILL,        /* The color alone */
    ART_CC_INVERT,      /* The color, its alpha where the texture is not (a hole) */
};

static inline f32 Art_Limit(f32 v, f32 lo, f32 hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Nothing is loaded */
static void Art_Forget(void)
{
    memset(sArt.picIn, 0, sizeof(sArt.picIn));
    memset(sArt.slotOf, 0xff, sizeof(sArt.slotOf));
    memset(sArt.glyphIn, 0xff, sizeof(sArt.glyphIn));
}

/*
 * There is memory for the letters and pictures. In Majora's Mask ours is
 * short, and all that a pack doesn't get keeps another effect from running, so
 * they are in the game's own as long as that has plenty. It starts over with
 * each place, and so do they.
 */
static int Art_Textures(void)
{
#if defined(GAME_MM)
    if (sTexPlace == gChaosInfo.places && (sTex || sTexTried == sArt.frame))
        return sTex != NULL;
    if (sTex && !sTexGame)
        free(sTex);
    sTexPlace = gChaosInfo.places;
    sTexTried = sArt.frame;
    sTex = GameMemory_Get(sizeof(*sTex), GAME_RESERVE);
    sTexGame = sTex != NULL;
    if (!sTex)
    {
        sTex = GameMemory_Get(sizeof(*sTex), GAME_RESERVE_LEAST);
        sTexGame = sTex != NULL;
    }
    if (!sTex)
        sTex = malloc(sizeof(*sTex));
    Art_Forget();
#else
    if (!sTex)
        sTex = malloc(sizeof(*sTex));
#endif
    return sTex != NULL;
}

#if defined(GAME_OOT)
void Art_Free(void)
{
    free(sTex);
    sTex = NULL;
    Art_Forget();
}
#endif

/* Once, before the first drawing */
void Art_Init(void)
{
    Art_Forget();
    for (int y = 0; y < 16; ++y)
        memset(sArt.ramp + y * 8, (15 - y) * 0x11, 8);
    osWritebackDCache(sArt.ramp, sizeof(sArt.ramp));
}

/* The top left quarter of a ring, its hole in 64ths of its size */
static void Art_MakeRing(u8* tex, int hole, int size)
{
    f32 dx;
    f32 dy;
    f32 d;
    f32 v;
    f32 in;
    u32 b;

    in = size * hole * (1.f / 64.f);
    b = 0;
    for (int y = 0; y < size; ++y)
    {
        dy = size - y - 0.5f;
        for (int x = 0; x < size; ++x)
        {
            dx = size - x - 0.5f;
            d = sqrtf(dx * dx + dy * dy);
            v = size - d < d - in + 0.5f ? size - d : d - in + 0.5f;
            b = (b << 4) | (v <= 0.f ? 0 : v >= 1.f ? 15 : (u32)(v * 15.f + 0.5f));
            if (x & 1)
                *tex++ = b;
        }
    }
}

/*
 * A picture's texture: in memory already, or read (a ring: made) now into the
 * slot not drawn for the longest time, none of those of the last frames.
 * NULL when all of them are in use.
 */
static const u8* Art_Pic(int pic, int big)
{
    u8* tex;
    int slot;
    int first;
    int end;
    int size;
    u16 age;
    u16 oldest;

    if (!Art_Textures())
        return NULL;
    first = big ? SMALL_SLOTS : 0;
    end = big ? SMALL_SLOTS + BIG_SLOTS : SMALL_SLOTS;
    for (slot = first; slot < end && sArt.picIn[slot] != pic; ++slot)
        ;
    if (slot == end)
    {
        oldest = SAFE_AGE;
        for (int i = first; i < end; ++i)
        {
            age = sArt.picIn[i] ? sArt.frame - sArt.picAt[i] : 0xffff;
            if (age > oldest)
            {
                oldest = age;
                slot = i;
            }
        }
        if (slot == end)
            return NULL;
    }
    tex = big ? sTex->big[slot - first] : sTex->small[slot];
    if (sArt.picIn[slot] != pic)
    {
        sArt.picIn[slot] = pic;
        size = big ? BIG_BYTES : SMALL_BYTES;
        if (pic >= PIC_RING(0))
        {
            Art_MakeRing(tex, pic - PIC_RING(0), big ? BIG_TEX : SMALL_TEX);
            osWritebackDCache(tex, size);
        }
        else if (pic >= PIC_BADGE(0))
        {
            comboDmaLoadFilePartial(tex, CHAOS_ART_VROM, FILE_BADGES + (pic - PIC_BADGE(0)) * BADGE_BYTES, BADGE_BYTES);
        }
        else
        {
            comboDmaLoadFilePartial(tex, CHAOS_ART_VROM, big ? FILE_DISC : (pic - 1) * SMALL_BYTES, size);
        }
    }
    sArt.picAt[slot] = sArt.frame;
    return tex;
}

const u8* Art_Texture(int kind)
{
    return Art_Pic(PIC_SOFT(kind), 0);
}

/*
 * Drawing state: a texture rectangle at a time, the state set only when it
 * changes (Art_Begin forgets it: someone else drew in between)
 */
void Art_Begin(void)
{
    sArt.loaded = 0;
    sArt.combine = ART_CC_NONE;
    sArt.primSet = 0;
    sArt.last = NULL;
}

/* The display list drawn in from now on has to end before `end` (NULL: no more drawing) */
void Art_Open(Gfx* end)
{
    sArt.end = end;
    Art_Begin();
}

static inline __attribute__((always_inline)) int Art_Left(const Gfx* dl, int commands)
{
    return sArt.end && sArt.end - dl > commands + 64;
}

int Pack_Room(Gfx** dl, int commands)
{
    return Art_Left(*dl, commands);
}

/* There is room for a drawing of so many commands. If something else was
 * drawn since the last one (the list grew), what it set isn't known, so the
 * combiner, color and texture are set again. Otherwise they still hold, and a
 * run of the same shape costs only its rectangles. */
static int Art_Room(Gfx** dl, int commands)
{
    if (*dl != sArt.last)
        Art_Begin();
    return Art_Left(*dl, commands);
}

/* And its color shows */
static int Art_Ok(Gfx** dl, u32 rgba, int commands)
{
    return Art_Room(dl, commands) && (rgba & 0xff);
}

static void Art_Combine(Gfx** dl, int cc)
{
    Gfx* g;

    if (sArt.combine == cc)
        return;
    sArt.combine = cc;
    g = *dl;
    gDPPipeSync(g++);
    switch (cc)
    {
    case ART_CC_TINT:
        gDPSetCombineLERP(g++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0);
        break;
    case ART_CC_RAMP:
        gDPSetCombineLERP(g++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT,
            PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT);
        break;
    case ART_CC_MODULATE:
        gDPSetCombineLERP(g++, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0);
        break;
    case ART_CC_FILL:
        gDPSetCombineLERP(g++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
        break;
    case ART_CC_INVERT:
        gDPSetCombineLERP(g++, 0, 0, 0, PRIMITIVE, 1, TEXEL0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, 1, TEXEL0, PRIMITIVE, 0);
        break;
    }
    *dl = g;
}

/* (rgba goes as it is: the command's second word) */
static void Art_Prim(Gfx** dl, u32 rgba)
{
    Gfx* g;

    if (sArt.primSet && sArt.prim == rgba)
        return;
    sArt.primSet = 1;
    sArt.prim = rgba;
    g = (*dl)++;
    g->words.w0 = _SHIFTL(G_SETPRIMCOLOR, 24, 8);
    g->words.w1 = rgba;
}

/* (Unlike the one above, what is still being drawn could show this one) */
static void Art_Env(Gfx** dl, u32 rgba)
{
    Gfx* g;

    g = *dl;
    gDPPipeSync(g++);
    g->words.w0 = _SHIFTL(G_SETENVCOLOR, 24, 8);
    g->words.w1 = rgba;
    *dl = g + 1;
}

/* The color for a mask: most of the shapes */
static void Art_Tint(Gfx** dl, u32 rgba)
{
    Art_Combine(dl, ART_CC_TINT);
    Art_Prim(dl, rgba);
}

/* A square texture of 16, 32 or 64 texels, 4 bits each, into the texture
 * memory: gDPLoadTextureBlock_4b, once for all of them. wrap: G_TX_CLAMP, or
 * how it goes on past its edges, every 1 << mask texels */
static void Art_LoadTex(Gfx** dl, const u8* tex, int fmt, int size, int wrap, int mask)
{
    Gfx* g;
    int line;

    g = *dl;
    line = size >> 4;
    gDPSetTextureImage(g++, fmt, G_IM_SIZ_16b, 1, tex);
    gDPSetTile(g++, fmt, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrap, mask, G_TX_NOLOD, wrap, mask, G_TX_NOLOD);
    gDPLoadSync(g++);
    gDPLoadBlock(g++, G_TX_LOADTILE, 0, 0, size * size / 4 - 1, CALC_DXT_4b(16) >> (line >> 1));
    gDPPipeSync(g++);
    gDPSetTile(g++, fmt, G_IM_SIZ_4b, line, 0, G_TX_RENDERTILE, 0, wrap, mask, G_TX_NOLOD, wrap, mask, G_TX_NOLOD);
    gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (size - 1) << G_TEXTURE_IMAGE_FRAC, (size - 1) << G_TEXTURE_IMAGE_FRAC);
    *dl = g;
}

/* Loads a picture, unless it is the one loaded. 0: no room for it now */
static int Art_Load(Gfx** dl, int pic)
{
    const u8* tex;

    if (sArt.loaded == pic)
        return 1;
    tex = Art_Pic(pic, 0);
    if (!tex)
        return 0;
    sArt.loaded = pic;
    Art_LoadTex(dl, tex, G_IM_FMT_I, SMALL_TEX, G_TX_CLAMP, G_TX_NOMASK);
    return 1;
}

/* A disc or a ring (PIC_DISC, PIC_RING), r its radius on the screen: returns
 * how many texels it is wide, both halves (0: no room for it now) */
static f32 Art_LoadDisc(Gfx** dl, int pic, f32 r)
{
    const u8* tex;
    int big;

    big = r > DISC_BIG;
    if (sArt.loaded != (big ? pic + TMEM_BIG : pic))
    {
        tex = big ? Art_Pic(pic, 1) : NULL;
        if (!tex)
        {
            big = 0;
            tex = Art_Pic(pic, 0);
        }
        if (!tex)
            return 0.f;
        sArt.loaded = big ? pic + TMEM_BIG : pic;
        Art_LoadTex(dl, tex, G_IM_FMT_I, big ? BIG_TEX : SMALL_TEX, G_TX_MIRROR | G_TX_WRAP, big ? 6 : 5);
    }
    return big ? BIG_TEX * 2.f : SMALL_TEX * 2.f;
}

/* From one color at the top to another at the bottom: the ramp texture between them */
static void Art_LoadRamp(Gfx** dl, u32 top, u32 bottom)
{
    if (sArt.loaded != TMEM_RAMP)
    {
        sArt.loaded = TMEM_RAMP;
        Art_LoadTex(dl, sArt.ramp, G_IM_FMT_I, 16, G_TX_CLAMP, G_TX_NOMASK);
    }
    Art_Combine(dl, ART_CC_RAMP);
    Art_Prim(dl, top);
    Art_Env(dl, bottom);
}

/*
 * A texture rectangle is two of these, across and down: from a0 to a1 on the
 * screen, showing the texels from t0 to t1. What several rectangles have in
 * common (a line of text, the sides of a box) is worked out once. Each part is
 * where the rectangle's commands have it, so one is only the two put together.
 */
typedef struct
{
    u32 from;                           /* In quarter pixels */
    u32 to;                             /* 0: nothing of it is on the screen */
    u32 tex;                            /* The texel it starts at, in 32nds */
    u32 step;                           /* Texels a pixel, in 1024ths */
}
ArtSpan;

#define ART_ACROSS      1

static inline __attribute__((always_inline)) void Art_SpanIn(ArtSpan* s, int across, f32 a0, f32 a1, f32 t0, f32 t1)
{
    f32 step;
    f32 limit;
    int from;
    int to;

    s->to = 0;
    if (a1 <= a0)
        return;
    step = (t1 - t0) / (a1 - a0);
    /* What falls off the screen is cut, its texture moved along */
    if (a0 < 0.f)
    {
        t0 -= a0 * step;
        a0 = 0.f;
    }
    limit = across ? SCREEN_W : SCREEN_H;
    if (a1 > limit)
        a1 = limit;
    from = (int)(a0 * 4.f);
    to = (int)(a1 * 4.f);
    if (to <= from)
        return;
    s->from = across ? from << 12 : from;
    s->to = across ? to << 12 : to;
    s->tex = across ? (u32)(int)(t0 * 32.f) << 16 : (u16)(int)(t0 * 32.f);
    s->step = across ? (u32)(int)(step * 1024.f) << 16 : (u16)(int)(step * 1024.f);
}

static void Art_Across(ArtSpan* s, f32 x0, f32 x1, f32 s0, f32 s1)
{
    Art_SpanIn(s, ART_ACROSS, x0, x1, s0, s1);
}

static void Art_Down(ArtSpan* s, f32 y0, f32 y1, f32 t0, f32 t1)
{
    Art_SpanIn(s, 0, y0, y1, t0, t1);
}

/* gSPTextureRectangle */
static inline __attribute__((always_inline)) Gfx* Art_RectIn(Gfx* g, const ArtSpan* x, const ArtSpan* y)
{
    if (!x->to || !y->to)
        return g;
    g[0].words.w0 = _SHIFTL(G_TEXRECT, 24, 8) | x->to | y->to;
    g[0].words.w1 = _SHIFTL(G_TX_RENDERTILE, 24, 3) | x->from | y->from;
    g[1].words.w0 = _SHIFTL(G_RDPHALF_1, 24, 8);
    g[1].words.w1 = x->tex | y->tex;
    g[2].words.w0 = _SHIFTL(G_RDPHALF_2, 24, 8);
    g[2].words.w1 = x->step | y->step;
    return g + 3;
}

static void Art_Rect(Gfx** dl, const ArtSpan* x, const ArtSpan* y)
{
    *dl = sArt.last = Art_RectIn(*dl, x, y);
}

/* One on its own, from (x0, y0) to (x1, y1), showing the texels from (s0, t0) to (s1, t1) */
static void Art_TexRect(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 s0, f32 t0, f32 s1, f32 t1)
{
    ArtSpan x;
    ArtSpan y;

    Art_Across(&x, x0, x1, s0, s1);
    Art_Down(&y, y0, y1, t0, t1);
    Art_Rect(dl, &x, &y);
}

/*
 * Shapes
 */
/* A disc (or a ring: PIC_RING), r its radius for how fine it is. 0: no room for it now */
static f32 Art_Disc(Gfx** dl, int pic, f32 r, u32 rgba)
{
    f32 span;

    span = Art_LoadDisc(dl, pic, r);
    if (span != 0.f)
        Art_Tint(dl, rgba);
    return span;
}

void Art_Oval(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba)
{
    f32 span;

    if (rx < 0.5f || ry < 0.5f || !Art_Ok(dl, rgba, 16))
        return;
    span = Art_Disc(dl, PIC_DISC, rx > ry ? rx : ry, rgba);
    if (span != 0.f)
        Art_TexRect(dl, cx - rx, cy - ry, cx + rx, cy + ry, 0.f, 0.f, span, span);
}

void Art_Circle(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba)
{
    Art_Oval(dl, cx, cy, r, r, rgba);
}

void Art_Ring(Gfx** dl, f32 cx, f32 cy, f32 r, f32 thick, u32 rgba)
{
    f32 span;
    int hole;

    if (r < 1.f || !Art_Ok(dl, rgba, 16))
        return;
    hole = (int)((r - thick) * 64.f / r + 0.5f);
    if (hole > 63)
        hole = 63;
    span = Art_Disc(dl, hole < 1 ? PIC_DISC : PIC_RING(hole), r, rgba);
    if (span != 0.f)
        Art_TexRect(dl, cx - r, cy - r, cx + r, cy + r, 0.f, 0.f, span, span);
}

/* One of the soft textures (ART_GLOW...), its half sizes rx and ry */
static void Art_Soft(Gfx** dl, int kind, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba)
{
    if (rx < 1.f || !Art_Ok(dl, rgba, 16) || !Art_Load(dl, PIC_SOFT(kind)))
        return;
    Art_Tint(dl, rgba);
    Art_TexRect(dl, cx - rx, cy - ry, cx + rx, cy + ry, 0.f, 0.f, SMALL_TEX, SMALL_TEX);
}

void Art_GlowWide(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba)
{
    Art_Soft(dl, ART_GLOW, cx, cy, rx, ry, rgba);
}

void Art_Glow(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba)
{
    Art_Soft(dl, ART_GLOW, cx, cy, r, r, rgba);
}

/* The color everywhere but an oval at (cx, cy), hw and hh its half sizes: the
 * lens, or a disc turned inside out */
static void Art_Hole(Gfx** dl, int soft, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba)
{
    f32 span;

    if (!Art_Ok(dl, rgba, 40))
        return;
    span = SMALL_TEX;
    if (!soft)
        span = Art_LoadDisc(dl, PIC_DISC, hw);
    else if (!Art_Load(dl, PIC_SOFT(ART_LENS)))
        return;
    Art_Combine(dl, soft ? ART_CC_TINT : ART_CC_INVERT);
    Art_Prim(dl, rgba);
    Art_TexRect(dl, cx - hw, cy - hh, cx + hw, cy + hh, 0.f, 0.f, span, span);
    /* Past its edge: all of the color */
    Art_Fill(dl, 0, 0, SCREEN_W, cy - hh, rgba);
    Art_Fill(dl, 0, cy + hh, SCREEN_W, SCREEN_H, rgba);
    Art_Fill(dl, 0, cy - hh, cx - hw, cy + hh, rgba);
    Art_Fill(dl, cx + hw, cy - hh, SCREEN_W, cy + hh, rgba);
}

/* Dark (the color) everywhere but a clear oval: a flashlight, a peephole */
void Art_Spot(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba)
{
    Art_Hole(dl, 0, cx, cy, hw, hh, rgba);
}

/* The same with a soft edge, as light has: clear in the middle, all of the color from hw and hh on */
void Art_Dark(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba)
{
    Art_Hole(dl, 1, cx, cy, hw, hh, rgba);
}

/*
 * The screen's edges darkened (or tinted) smoothly toward its corners:
 * reach 0 just the corners, 1 most of the way in. The lens, stretched over
 * the screen.
 */
void Art_Vignette(Gfx** dl, f32 reach, u32 rgba)
{
    f32 k;

    k = 1.9f - reach * 1.2f;
    Art_Hole(dl, 1, SCREEN_W * 0.5f, SCREEN_H * 0.5f, SCREEN_W * 0.5f * k, SCREEN_H * 0.5f * k, rgba);
}

/* One of the particle textures, flat on the screen */
void Art_Icon(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba)
{
    Art_Soft(dl, kind, cx, cy, r, r, rgba);
}

/*
 * A badge's two pictures into the texture memory: its light and cover (the
 * first tile), its shine (the second). Both span 0 to 24 on the screen's
 * texture rectangles, and 0 to 32 on a model with the scale BADGE_SCALE.
 */
Gfx* Art_BadgeTiles(Gfx* dl, int kind)
{
    const u8* tex;

    tex = Art_Pic(PIC_BADGE(kind), 1);
    if (!tex)
        return NULL;
    gDPSetTextureImage(dl++, G_IM_FMT_IA, G_IM_SIZ_16b, 1, tex);
    gDPSetTile(dl++, G_IM_FMT_IA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync(dl++);
    gDPLoadBlock(dl++, G_TX_LOADTILE, 0, 0, BADGE_TEX * BADGE_TEX / 2 - 1, CALC_DXT(BADGE_TEX, 1));
    gDPPipeSync(dl++);
    /* (Shifted by 15: twice as far for each step) */
    gDPSetTile(dl++, G_IM_FMT_IA, G_IM_SIZ_8b, BADGE_TEX / 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, G_TX_NOMASK, 15, G_TX_CLAMP, G_TX_NOMASK, 15);
    gDPSetTileSize(dl++, G_TX_RENDERTILE, 0, 0, (BADGE_TEX - 1) << G_TEXTURE_IMAGE_FRAC, (BADGE_TEX - 1) << G_TEXTURE_IMAGE_FRAC);
    gDPSetTextureImage(dl++, G_IM_FMT_I, G_IM_SIZ_16b, 1, tex + BADGE_TEX * BADGE_TEX);
    gDPSetTile(dl++, G_IM_FMT_I, G_IM_SIZ_16b, 0, BADGE_TEX * BADGE_TEX / 8, G_TX_LOADTILE, 0, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync(dl++);
    gDPLoadBlock(dl++, G_TX_LOADTILE, 0, 0, BADGE_SHINE * SMALL_TEX / 4 - 1, CALC_DXT_4b(SMALL_TEX));
    gDPPipeSync(dl++);
    gDPSetTile(dl++, G_IM_FMT_I, G_IM_SIZ_4b, SMALL_TEX / 16, BADGE_TEX * BADGE_TEX / 8, G_TX_RENDERTILE + 1, 0, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPSetTileSize(dl++, G_TX_RENDERTILE + 1, 0, 0, (BADGE_SHINE - 1) << G_TEXTURE_IMAGE_FRAC, (BADGE_SHINE - 1) << G_TEXTURE_IMAGE_FRAC);
    return dl;
}

/* A badge (ART_HEART...), shaded, times the color, and its shine on it */
void Art_BadgeWide(Gfx** dl, int kind, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba)
{
    Gfx* g;

    if (rx < 0.5f || ry < 0.5f || !Art_Ok(dl, rgba, 40))
        return;
    g = *dl;
    if (sArt.loaded != PIC_BADGE(kind))
    {
        g = Art_BadgeTiles(g, kind);
        if (!g)
            return;
        sArt.loaded = PIC_BADGE(kind);
    }
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_2CYCLE);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_XLU_SURF2);
    gDPSetCombineLERP(g++, TEXEL0, 0, PRIMITIVE, TEXEL1, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    *dl = g;
    Art_Prim(dl, rgba);
    Art_TexRect(dl, cx - rx, cy - ry, cx + rx, cy + ry, 0.f, 0.f, BADGE_SHINE, BADGE_SHINE);
    g = *dl;
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_1CYCLE);
    gDPSetRenderMode(g++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    *dl = sArt.last = g;
    sArt.combine = ART_CC_NONE;
}

void Art_Badge(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba)
{
    Art_BadgeWide(dl, kind, cx, cy, r, r, rgba);
}

/* A lamp in its socket: lit, its light around it, or dark */
void Art_Lamp(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba, int lit)
{
    if (r >= 4.f)
        Art_Circle(dl, cx, cy + r * 0.08f, r * 1.2f, 0x00000090 & (0xffffff00 | rgba));
    if (lit)
        Art_Glow(dl, cx, cy, r * 3.f, rgba);
    Art_Badge(dl, ART_BALL, cx, cy, r, lit ? Art_Shade(rgba, 0.1f) : Art_Shade(rgba, -0.68f));
    if (lit)
    {
        /* Its light over what it sits in, its heart nearly white */
        Art_Glow(dl, cx, cy, r * 1.8f, (rgba & 0xffffff00) | ((rgba & 0xff) / 2));
        Art_Glow(dl, cx, cy, r * 0.6f, 0xffffff00 | ((rgba & 0xff) / 2));
    }
}

/* A controller's button, as the game's own on the screen but round and shiny: icon is ART_A...; pressed: down, its light out */
void Art_Button(Gfx** dl, const char* icon, f32 cx, f32 cy, f32 r, int pressed)
{
    static const char kLetters[] = { 'A', 'B', 'C', 'L', 'R', 'Z' };
    char text[2];
    u32 color;
    int c;

    c = (*icon == 0x0e ? 0x0a : *icon) - 1;
    if (c < 0 || c >= FONT_ICONS)
        return;
    color = pressed ? Art_Shade(kIconColor[c], -0.45f) : kIconColor[c];
    if (c > 9)
    {
        /* The stick from its side: the bowl it stands in, its stem, its cap */
        Art_Oval(dl, cx, cy + r * 0.72f, r * 0.96f, r * 0.38f, 0x101018ff);
        Art_Oval(dl, cx, cy + r * 0.64f, r * 0.74f, r * 0.24f, 0x585c68ff);
        Art_Taper(dl, cx, cy - r * 0.4f, r * 0.2f, r * 0.34f, r * 1.1f, 0.f, 0xe0e4ecff, 0x8c909cff);
        Art_BadgeWide(dl, ART_BALL, cx, cy - r * 0.5f, r * 0.8f, r * 0.52f, 0xe4e8f0ff);
        return;
    }
    Art_Oval(dl, cx, cy + r * 0.16f, r * 1.04f, r * 1.04f, 0x00000070);
    if (c >= 3 && c <= 5)
    {
        /* Shoulder keys: longer than high */
        Art_Panel(dl, cx - r, cy - r * 0.78f, cx + r, cy + r * 0.78f, Art_Shade(color, 0.4f), Art_Shade(color, -0.12f), Art_Shade(color, -0.65f));
    }
    else
        Art_Badge(dl, ART_KNOB, cx, cy, r, color);
    if (c < ARRAY_COUNT(kLetters))
    {
        text[0] = kLetters[c];
        text[1] = 0;
        /* (Dark letters on the light shoulder keys) */
        if (c >= 3)
            Art_Mark(dl, cx, cy, text, 0x181820ff, r * 1.6f, 0);
        else
            Art_Mark(dl, cx, cy, text, 0xffffffff, r * 1.5f, ART_SHADOW);
        return;
    }
    /* The C buttons' arrows */
    color = pressed ? 0x282010ff : 0x483808ff;
    if (c <= 7)
        Art_Triangle(dl, cx, cy + (c == 6 ? -r : r) * 0.42f, r * 0.42f, (c == 6 ? r : -r) * 0.72f, color);
    else
    {
        for (int i = 0; i < 6; ++i)
            Art_Fill(dl, cx + (c == 8 ? i - 3.4f : 2.4f - i) * r * 0.12f, cy - r * 0.07f * (i + 1), cx + (c == 8 ? i - 2.4f : 3.4f - i) * r * 0.12f, cy + r * 0.07f * (i + 1), color);
    }
}

/* A glyph, turned over left to right (flip & 1) or top to bottom (flip & 2) */
static void Art_GlyphFlip(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, int flip, u32 rgba)
{
    if (!Art_Ok(dl, rgba, 16) || !Art_Load(dl, PIC_SOFT(ART_GLYPHS + glyph)))
        return;
    Art_Tint(dl, rgba);
    Art_TexRect(dl, cx - r, cy - r, cx + r, cy + r, (flip & 1) ? SMALL_TEX - 1.f : 0.f, (flip & 2) ? SMALL_TEX - 1.f : 0.f,
        (flip & 1) ? 0.f : SMALL_TEX - 1.f, (flip & 2) ? 0.f : SMALL_TEX - 1.f);
}

void Art_Glyph(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, u32 rgba)
{
    Art_GlyphFlip(dl, glyph, cx, cy, r, 0, rgba);
}

void Art_Flow(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, f32 s, f32 t, f32 zoom, u32 rgba)
{
    const u8* tex;

    if (x1 <= x0 || !Art_Ok(dl, rgba, 24))
        return;
    tex = Art_Pic(PIC_SOFT(kind), 0);
    if (!tex)
        return;
    /* (Repeating, unlike Art_Load's: the next one loads it again) */
    sArt.loaded = 0;
    Art_LoadTex(dl, tex, G_IM_FMT_I, SMALL_TEX, G_TX_NOMIRROR | G_TX_WRAP, 5);
    Art_Tint(dl, rgba);
    Art_TexRect(dl, x0, y0, x1, y1, s, t, s + (x1 - x0) * zoom, t + (y1 - y0) * zoom);
}

/* The edges of a fill, in quarter pixels: no texture to move along */
static u32 Art_Edge(f32 a, f32 limit)
{
    return (u32)(int)(Art_Limit(a, 0.f, limit) * 4.f);
}

void Art_Fill(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 rgba)
{
    ArtSpan x;
    ArtSpan y;

    if (!Art_Ok(dl, rgba, 8))
        return;
    /* A texture rectangle too: its texture, whatever it is, isn't used */
    Art_Combine(dl, ART_CC_FILL);
    Art_Prim(dl, rgba);
    x.from = Art_Edge(x0, SCREEN_W) << 12;
    x.to = Art_Edge(x1, SCREEN_W) << 12;
    y.from = Art_Edge(y0, SCREEN_H);
    y.to = Art_Edge(y1, SCREEN_H);
    if (x.to <= x.from || y.to <= y.from)
        x.to = 0;
    x.tex = y.tex = 0;
    x.step = 1 << 26;
    y.step = 1 << 10;
    Art_Rect(dl, &x, &y);
}

/* The rows of the ramp from y0 to y1, out of a gradient from top down h */
static void Art_DownRamp(ArtSpan* s, f32 y0, f32 y1, f32 top, f32 h)
{
    Art_Down(s, y0, y1, 0.5f + 15.f * (y0 - top) / h, 0.5f + 15.f * (y1 - top) / h);
}

void Art_Gradient(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom)
{
    ArtSpan x;
    ArtSpan y;

    if (!Art_Ok(dl, top | bottom, 24))
        return;
    Art_LoadRamp(dl, top, bottom);
    Art_Across(&x, x0, x1, 0.f, 1.f);
    Art_DownRamp(&y, y0, y1, y0, y1 - y0);
    Art_Rect(dl, &x, &y);
}

/* A rounded rectangle, its corners quarters of the disc */
static void Art_Rounded(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 top, u32 bottom)
{
    ArtSpan left;
    ArtSpan right;
    ArtSpan s;
    f32 h;
    f32 q;
    int round;

    h = y1 - y0;
    if (r * 2.f > h)
        r = h * 0.5f;
    if (r * 2.f > x1 - x0)
        r = (x1 - x0) * 0.5f;
    q = SMALL_TEX;
    round = r >= 0.5f;
    if (round && Art_Disc(dl, PIC_DISC, r, top) != 0.f)
    {
        Art_Across(&left, x0, x0 + r, 0.f, q);
        Art_Across(&right, x1 - r, x1, q, q * 2.f);
        Art_Down(&s, y0, y0 + r, 0.f, q);
        Art_Rect(dl, &left, &s);
        Art_Rect(dl, &right, &s);
        Art_Prim(dl, bottom);
        Art_Down(&s, y1 - r, y1, q, q * 2.f);
        Art_Rect(dl, &left, &s);
        Art_Rect(dl, &right, &s);
    }
    Art_LoadRamp(dl, top, bottom);
    Art_Across(&s, x0 + r, x1 - r, 0.f, 1.f);
    Art_DownRamp(&left, y0, y1, y0, h);
    Art_Rect(dl, &s, &left);
    if (round)
    {
        Art_DownRamp(&s, y0 + r, y1 - r, y0, h);
        Art_Across(&left, x0, x0 + r, 0.f, 1.f);
        Art_Across(&right, x1 - r, x1, 0.f, 1.f);
        Art_Rect(dl, &left, &s);
        Art_Rect(dl, &right, &s);
    }
}

/* A color made lighter (amount > 0, toward white) or darker (< 0) */
u32 Art_Shade(u32 rgba, f32 amount)
{
    u32 shade;
    u32 from;

    /* So much of what each part has, or, toward white, of what it lacks on top of it */
    shade = rgba;
    from = ~rgba;
    if (amount <= 0.f)
    {
        shade = rgba & 0xff;
        from = rgba;
        amount += 1.f;
    }
    for (int i = 8; i < 32; i += 8)
        shade += (u32)(int)((int)((from >> i) & 0xff) * amount) << i;
    return shade;
}

/* Between two colors */
u32 Art_Mix(u32 a, u32 b, f32 k)
{
    u32 out;
    int from;

    out = 0;
    for (int i = 0; i < 32; i += 8)
    {
        from = (a >> i) & 0xff;
        out |= (u32)(int)(from + ((int)((b >> i) & 0xff) - from) * k) << i;
    }
    return out;
}

static u32 Art_Alpha(u32 rgba, f32 times)
{
    int a;

    a = (int)((rgba & 0xff) * times);
    return (rgba & 0xffffff00) | (a > 255 ? 255 : a);
}

/* How light a color looks, 0 to 255 */
static int Art_Luma(u32 rgba)
{
    return ((rgba >> 24) * 2 + ((rgba >> 16) & 0xff) * 5 + ((rgba >> 8) & 0xff)) >> 3;
}

/*
 * A panel: a soft shadow under it, a rim lit from above, and inside a
 * top-to-bottom shading with a sheen on its upper half. A big one is set in
 * its rim (a dark groove between), and a dark one has ornate corners.
 */
#define PANEL_BIG_W     84.f
#define PANEL_BIG_H     40.f

void Art_Panel(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border)
{
    f32 r;
    f32 h;
    u32 a;
    int big;

    if (!Art_Room(dl, 200))
        return;
    a = top & 0xff;
    if ((bottom & 0xff) > a)
        a = bottom & 0xff;
    if (border & 0xff && (border & 0xff) > a)
        a = border & 0xff;
    h = y1 - y0;
    big = h >= PANEL_BIG_H && x1 - x0 >= PANEL_BIG_W;
    if (h >= 36.f && x1 - x0 >= 28.f)
    {
        if (x0 < sArt.boxLeft)
            sArt.boxLeft = x0;
        if (y0 < sArt.boxTop)
            sArt.boxTop = y0;
        if (y1 > sArt.boxBottom)
            sArt.boxBottom = y1;
    }
    r = h < 16.f ? h * 0.3f : big ? 6.f : 5.f;
    if (a)
    {
        if (big)
            Art_Rounded(dl, x0 - 1.f, y0 + 1.f, x1 + 3.f, y1 + 4.f, r + 3.f, (u32)(a * 0.12f), (u32)(a * 0.22f));
        Art_Rounded(dl, x0 + 1.f, y0 + 1.5f, x1 + 1.5f, y1 + 2.f, r + 1.f, (u32)(a * 0.3f), (u32)(a * 0.45f));
    }
    if (border & 0xff)
    {
        if (!((top | bottom) & 0xff))
        {
            /* A frame alone: its four sides */
            Art_Fill(dl, x0, y0, x1, y0 + 1.f, border);
            Art_Fill(dl, x0, y1 - 1.f, x1, y1, Art_Shade(border, -0.3f));
            Art_Fill(dl, x0, y0 + 1.f, x0 + 1.f, y1 - 1.f, border);
            Art_Fill(dl, x1 - 1.f, y0 + 1.f, x1, y1 - 1.f, Art_Shade(border, -0.3f));
            return;
        }
        Art_Rounded(dl, x0, y0, x1, y1, r, Art_Shade(border, 0.25f), Art_Shade(border, -0.5f));
        x0 += 1.f;
        y0 += 1.f;
        x1 -= 1.f;
        y1 -= 1.f;
        r -= 1.f;
        if (big)
        {
            Art_Rounded(dl, x0, y0, x1, y1, r, Art_Shade(bottom, -0.75f), Art_Shade(bottom, -0.6f));
            x0 += 1.f;
            y0 += 1.f;
            x1 -= 1.f;
            y1 -= 1.f;
            r -= 1.f;
        }
    }
    r = r < 0.f ? 0.f : r;
    Art_Rounded(dl, x0, y0, x1, y1, r, top, bottom);
    if ((top & 0xff) < 0x40 || x1 - x0 <= 2.f * r + 2.f)
        return;
    /* The light on it: a line along the top, a sheen fading out by its middle */
    Art_Fill(dl, x0 + r, y0, x1 - r, y0 + 1.f, Art_Alpha(Art_Shade(top, 0.55f), 0.65f));
    if (h >= 14.f)
        Art_Gradient(dl, x0 + 1.f, y0 + 1.f, x1 - 1.f, y0 + h * 0.45f, 0xffffff00 | (a / 9), 0xffffff00 | (a / 40));
    if (big && h >= 60.f && (border & 0xff) && Art_Luma(top) < 0x80)
    {
        for (int i = 0; i < 4; ++i)
        {
            Art_GlyphFlip(dl, GLYPH_CORNER, (i & 1) ? x1 - 6.f : x0 + 6.f, (i & 2) ? y1 - 6.f : y0 + 6.f, 4.5f, i,
                Art_Alpha(Art_Shade(border, 0.2f), 0.55f));
        }
    }
}

/* A panel of wood, paper, steel or cloth (ART_WOOD...): what it is made of over its colors, light and dark */
void Art_Board(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border)
{
    u32 a;

    Art_Panel(dl, x0, y0, x1, y1, top, bottom, border);
    a = top & 0xff;
    x0 += 2.f;
    y0 += 2.f;
    x1 -= 2.f;
    y1 -= 2.f;
    Art_Flow(dl, kind, x0, y0, x1, y1, 0.f, 0.f, 0.5f, a * 5 / 16);
    /* (A little off the dark: the same again, light, is its other side) */
    Art_Flow(dl, kind, x0, y0, x1, y1, 0.f, 1.f, 0.5f, 0xffffff00 | (a / 8));
}

/* A small steel screw or rivet */
void Art_Screw(Gfx** dl, f32 cx, f32 cy, f32 r)
{
    Art_Circle(dl, cx, cy + 0.4f, r + 0.6f, 0x00000080);
    Art_Badge(dl, ART_BALL, cx, cy, r, 0xc0c4d0ff);
}

int Art_UnderBox(f32 x1, f32 y0, f32 y1)
{
    return x1 > sArt.boxLeft - 2.f && y1 > sArt.boxTop && y0 < sArt.boxBottom;
}

/* A bar of time or health: rounded, its fill shaded and shining */
void Art_Bar(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 fill, u32 rgba)
{
    f32 r;
    f32 fx;

    if (!Art_Room(dl, 100))
        return;
    if (fill < 0.f)
        fill = 0.f;
    if (fill > 1.f)
        fill = 1.f;
    r = (y1 - y0) * 0.5f;
    /* Sunk in: a pale line under it, dark at its top */
    if (y1 - y0 >= 5.f)
        Art_Rounded(dl, x0, y0 + 1.f, x1, y1 + 1.f, r, 0xffffff00, 0xffffff38);
    Art_Rounded(dl, x0, y0, x1, y1, r, 0x000000d0, 0x101018b0);
    fx = x0 + 1.f + (x1 - x0 - 2.f) * fill;
    if (fx - (x0 + 1.f) >= 1.f)
    {
        Art_Rounded(dl, x0 + 1.f, y0 + 1.f, fx, y1 - 1.f, r - 1.f, Art_Shade(rgba, 0.45f), Art_Shade(rgba, -0.35f));
        if (y1 - y0 >= 6.f && fx - x0 > 2.f * r)
            Art_Fill(dl, x0 + r, y0 + 2.f, fx - r * 0.5f, y0 + 3.f, Art_Alpha(0xffffffff, (rgba & 0xff) / 512.f));
        /* Its end glows */
        if (fill < 1.f)
            Art_Soft(dl, ART_GLOW, fx - 1.f, (y0 + y1) * 0.5f, r + 2.f, r + 2.f, Art_Alpha(Art_Shade(rgba, 0.7f), 0.8f));
    }
}

/* A smooth stroke with round ends: dots of the disc, half over each other (so
 * a see-through color gets denser: for solid ones) */
void Art_Line(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, u32 rgba)
{
    ArtSpan across;
    ArtSpan down;
    f32 dx;
    f32 dy;
    f32 r;
    f32 x;
    f32 y;
    f32 span;
    int steps;

    dx = x1 - x0;
    dy = y1 - y0;
    r = thick * 0.5f + 0.25f;
    if (r < 0.5f || !Art_Ok(dl, rgba, 16))
        return;
    /* The thicker, the closer for its size: its edges stay straight */
    steps = (int)(sqrtf(dx * dx + dy * dy) / (r > 1.f ? sqrtf(r) : 1.f)) + 1;
    if (steps > 120)
        steps = 120;
    span = Art_Disc(dl, PIC_DISC, r, rgba);
    if (span == 0.f)
        return;
    for (int i = 0; i <= steps && Pack_Room(dl, 16); ++i)
    {
        x = x0 + dx * i / steps;
        y = y0 + dy * i / steps;
        Art_Across(&across, x - r, x + r, 0.f, span);
        Art_Down(&down, y - r, y + r, 0.f, span);
        Art_Rect(dl, &across, &down);
    }
}

/* A triangle with a level base: its tip at (x, y), its base w to each side, h
 * below the tip (or above, h < 0) */
void Art_Triangle(Gfx** dl, f32 x, f32 y, f32 w, f32 h, u32 rgba)
{
    f32 half;
    f32 y0;
    int rows;

    rows = (int)fabsf(h);
    for (int i = 0; i < rows; ++i)
    {
        half = w * (i + 0.5f) / rows;
        y0 = h < 0.f ? y - i - 1 : y + i;
        Art_Fill(dl, x - half, y0, x + half, y0 + 1.f, rgba);
    }
}

/*
 * A drawing as data: its pieces in order (ArtPiece, chaos_lib.h), moved to
 * (cx, cy) and sized by k. A piece is 24 bytes where the same call is about
 * a hundred, so what doesn't change from frame to frame is drawn this way.
 */
/* Straight sides, from a top 2 * w0 wide to a bottom 2 * w1 wide that is `shift` further right */
void Art_Taper(Gfx** dl, f32 cx, f32 y, f32 w0, f32 w1, f32 h, f32 shift, u32 top, u32 bottom)
{
    f32 half;
    f32 k;
    f32 x;
    int rows;

    rows = (int)(h + 0.5f);
    for (int i = 0; i < rows; ++i)
    {
        k = (i + 0.5f) / rows;
        half = w0 + (w1 - w0) * k;
        x = cx + shift * k;
        Art_Fill(dl, x - half, y + h * i / rows, x + half, y + h * (i + 1) / rows, top == bottom ? top : Art_Mix(top, bottom, k));
    }
}

void Art_Pieces(Gfx** dl, const ArtPiece* p, int count, f32 cx, f32 cy, f32 k)
{
    f32 x;
    f32 y;
    f32 w;
    f32 h;
    int kind;

    for (; count > 0; --count, ++p)
    {
        kind = p->kind & ~ART_MIRROR;
        for (int side = (p->kind & ART_MIRROR) ? 2 : 1; side; --side)
        {
            x = cx + (side == 2 ? -p->x : p->x) * k;
            y = cy + p->y * k;
            w = p->w * k;
            h = p->h * k;
            if (kind == ART_OVAL)
                Art_Oval(dl, x, y, w, h, p->color[0]);
            else if (kind == ART_RING)
                Art_Ring(dl, x, y, w, h, p->color[0]);
            else if (kind == ART_TRIANGLE)
                Art_Triangle(dl, x, y, w, h, p->color[0]);
            else if (kind == ART_TAPER)
                Art_Taper(dl, x, y, w, (s16)(p->color[2] & 0xffff) * k, h, (s16)(p->color[2] >> 16) * (side == 2 ? -k : k), p->color[0], p->color[1]);
            else if (kind >= ART_SHADED)
                Art_BadgeWide(dl, kind - ART_SHADED, x, y, w, h, p->color[0]);
            else if (kind >= ART_SOFT && kind < ART_SOFT + ART_WOOD)
                Art_Soft(dl, kind - ART_SOFT, x, y, w, h, p->color[0]);
            else
            {
                /* From (x, y) to (w, h) */
                w = cx + p->w * k;
                h = cy + p->h * k;
                if (side == 2)
                {
                    w = x;
                    x = cx - p->w * k;
                }
                if (kind == ART_FILL)
                    Art_Fill(dl, x, y, w, h, p->color[0]);
                else if (kind >= ART_SOFT)
                    Art_Flow(dl, kind - ART_SOFT, x, y, w, h, x, y, 0.5f, p->color[0]);
                else if (kind == ART_RAMP)
                    Art_Gradient(dl, x, y, w, h, p->color[0], p->color[1]);
                else
                    Art_Panel(dl, x, y, w, h, p->color[0], p->color[1], p->color[2]);
            }
        }
    }
}

/* A picture (a pack's own texture), times the color: formats I, IA and RGBA,
 * at most 4 KB (the texture memory) */
void Art_Picture(Gfx** dl, const void* tex, int fmt, int siz, int tw, int th, f32 x, f32 y, f32 w, f32 h, u32 rgba)
{
    Gfx* g;
    int load;
    int bytes;
    int words;

    if (!Art_Ok(dl, rgba, 24))
        return;
    sArt.loaded = 0;
    /* gDPLoadTextureBlock with its size worked out here: 8, 16 or 32 bits a texel */
    bytes = (siz == G_IM_SIZ_8b) ? 1 : (siz == G_IM_SIZ_16b) ? 2 : 4;
    load = (siz == G_IM_SIZ_32b) ? G_IM_SIZ_32b : G_IM_SIZ_16b;
    words = (siz == G_IM_SIZ_32b) ? tw * 2 / 8 : tw * bytes / 8;
    g = *dl;
    gDPSetTextureImage(g++, fmt, load, 1, tex);
    gDPSetTile(g++, fmt, load, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync(g++);
    gDPLoadBlock(g++, G_TX_LOADTILE, 0, 0, (tw * th * bytes / (load == G_IM_SIZ_32b ? 4 : 2)) - 1, CALC_DXT(tw, bytes));
    gDPPipeSync(g++);
    gDPSetTile(g++, fmt, siz, words, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (tw - 1) << G_TEXTURE_IMAGE_FRAC, (th - 1) << G_TEXTURE_IMAGE_FRAC);
    *dl = g;
    Art_Combine(dl, ART_CC_MODULATE);
    Art_Prim(dl, rgba);
    Art_TexRect(dl, x, y, x + w, y + h, 0.f, 0.f, tw, th);
}

/*
 * Text, in the game's letters. size: the height of a line in pixels (12 is
 * the list's, about as big as the game's own text boxes). '\n' starts a new
 * line; '\x01' to '\x0c' are the button icons (ART_A...)
 */
static int Art_CharOf(char c)
{
    u8 u;

    u = (u8)c - ' ';
    if (u < FONT_ASCII)
        return u;
    u = (c == 0x0e) ? 0x0a : c;
    return (u >= 1 && u <= FONT_ICONS) ? FONT_ASCII + u - 1 : -1;
}

/* Once a frame, before drawing */
void Art_NewFrame(void)
{
    sArt.frame++;
    sArt.boxLeft = SCREEN_W;
    sArt.boxTop = SCREEN_H;
    sArt.boxBottom = 0.f;
    Art_Begin();
}

/*
 * A letter twice as fine: the texels between two of the game's from the two
 * nearest on each side, then its edges narrower. Drawn as big as a title it
 * is as crisp as a small one.
 */
static void Art_Sharpen(u8* tex, const u8* font)
{
    s16 row[GLYPH_TEX + 5];
    s16 text[FONT_BYTES / 8 + 4][GLYPH_TEX];
    const s16* p;
    int v;
    u32 b;

    memset(text, 0, sizeof(text));
    for (int y = 0; y < 16; ++y)
    {
        memset(row, 0, sizeof(row));
        for (int x = 0; x < 16; ++x)
            row[1 + x] = (font[y * 8 + (x >> 1)] >> ((x & 1) ? 0 : 4)) & 15;
        for (int x = 0; x < 16; ++x)
        {
            text[y + 1][x * 2] = row[1 + x] * 16;
            text[y + 1][x * 2 + 1] = 9 * (row[1 + x] + row[2 + x]) - row[x] - row[3 + x];
        }
    }
    b = 0;
    for (int y = 0; y < GLYPH_TEX; ++y)
    {
        p = text[1 + (y >> 1)];
        for (int x = 0; x < GLYPH_TEX; ++x)
        {
            v = p[x] * 16;
            if (y & 1)
                v = 9 * (p[x] + p[x + GLYPH_TEX]) - p[x - GLYPH_TEX] - p[x + 2 * GLYPH_TEX];
            /* 0 to 15 is 0 to 3840 by now: 1.7 times as steep around 6 of 15 */
            v = (v - 6 * 256) * 17 / 2560 + 8;
            b = (b << 4) | (v < 0 ? 0 : v > 15 ? 15 : v);
            if (x & 1)
                *tex++ = b;
        }
    }
}

/*
 * Where a letter's texture is: loaded from the ROM the first time it is
 * needed, into a slot whose letter was not drawn in this frame nor the one
 * before (the picture of which may still be being drawn). NULL when all are
 * in use.
 */
static const u8* Art_GlyphTex(int g)
{
    int slot;
    int best;
    u16 age;
    u16 oldest;

    if (!Art_Textures())
        return NULL;
    slot = sArt.slotOf[g];
    if (slot == 0xff)
    {
        best = -1;
        oldest = 1;
        for (int i = 0; i < GLYPH_SLOTS; ++i)
        {
            if (sArt.glyphIn[i] == 0xff)
            {
                best = i;
                break;
            }
            age = sArt.frame - sArt.usedAt[i];
            if (age > oldest)
            {
                oldest = age;
                best = i;
            }
        }
        if (best < 0)
            return NULL;
        slot = best;
        if (sArt.glyphIn[slot] != 0xff)
            sArt.slotOf[sArt.glyphIn[slot]] = 0xff;
        sArt.glyphIn[slot] = g;
        sArt.slotOf[g] = slot;
        comboDmaLoadFilePartial(sArt.font, gDmaData[FONT_FILE].vstart,
            (g < FONT_ASCII ? g : FONT_ICON0 + g - FONT_ASCII) * FONT_BYTES, FONT_BYTES);
        Art_Sharpen(sTex->glyph[slot], sArt.font);
        osWritebackDCache(sTex->glyph[slot], GLYPH_BYTES);
    }
    sArt.usedAt[slot] = sArt.frame;
    return sTex->glyph[slot];
}

static int Art_Advance(int g)
{
    return g < FONT_ASCII ? kFontAdvance[g] : 14;
}

f32 Art_TextWidth(const char* str, f32 size)
{
    int w;
    int best;
    int g;

    w = 0;
    best = 0;
    for (; *str; ++str)
    {
        g = Art_CharOf(*str);
        if (*str == '\n')
            w = 0;
        else if (g >= 0)
            w += Art_Advance(g);
        best = w > best ? w : best;
    }
    return best * size * (1.f / 16.f);
}

/* How a pass draws each letter: how many times, and where (in steps right and
 * down). The shadow and the letters themselves: once. The rim: under the
 * letters and to their right first, then all around */
static const s8 kShadow[1 * 2] = { 1, 1 };
static const s8 kInk[1 * 2] = { 0, 0 };
static const s8 kRim[9 * 2] = {
    1, 2, -1, -1, 0, -1, 1, -1, -1, 0, 1, 0, -1, 1, 0, 1, 1, 1,
};

/* A color at the bottom of letters with a shine */
static void Art_EnvDeep(Gfx** dl, u32 rgba)
{
    Art_Env(dl, ((rgba >> 24) * 5 / 8) << 24 | (((rgba >> 16) & 0xff) * 5 / 8) << 16 | (((rgba >> 8) & 0xff) * 5 / 8) << 8 | (rgba & 0xff));
}

/*
 * One pass over the letters, each loaded once and drawn `count` times, at
 * `at` * o from its place (kRim uses every step from -1 to 1 across and to 2
 * down: each is worked out once, for a letter and for a line of them)
 */
static void Art_TextSweep(Gfx** dl, f32 x, f32 y, const char* str, f32 size, const s8* at, int count, f32 o)
{
    ArtSpan across[3];
    ArtSpan down[4];
    Gfx* g;
    const u8* tex;
    f32 cx;
    f32 k;
    f32 p;
    int first;
    int c;
    int line;

    k = size * (1.f / 16.f);
    size = 16.f * k;
    cx = x;
    line = 1;
    first = count > 1 ? 0 : at[0] + 1;
    for (; *str; ++str)
    {
        if (*str == '\n')
        {
            cx = x;
            y += size;
            line = 1;
            continue;
        }
        c = Art_CharOf(*str);
        if (c < 0)
            continue;
        /* (Not for a space, nor past the sides of the screen; buttons: Art_TextIcons) */
        if (c > 0 && c < FONT_ASCII && cx - o < SCREEN_W && cx + size + o > 0.f && (tex = Art_GlyphTex(c)) != NULL)
        {
            if (line)
            {
                line = 0;
                for (int i = count > 1 ? 0 : at[1] + 1; i < (count > 1 ? 4 : at[1] + 2); ++i)
                {
                    p = y + (i - 1) * o;
                    Art_Down(&down[i], p, p + size, 0.f, GLYPH_TEX);
                }
            }
            g = *dl;
            gDPLoadTextureBlock_4b(g++, tex, G_IM_FMT_I, GLYPH_TEX, GLYPH_TEX, 0,
                G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            for (int i = first; i < first + (count > 1 ? 3 : 1); ++i)
            {
                p = cx + (i - 1) * o;
                Art_SpanIn(&across[i], ART_ACROSS, p, p + size, 0.f, GLYPH_TEX);
            }
            for (int i = 0; i < count; ++i)
                g = Art_RectIn(g, &across[at[i * 2] + 1], &down[at[i * 2 + 1] + 1]);
            *dl = sArt.last = g;
        }
        cx += Art_Advance(c) * k;
    }
}

/* The controller's buttons among the letters, as buttons */
static void Art_TextIcons(Gfx** dl, f32 x, f32 y, const char* str, f32 size)
{
    f32 cx;
    f32 w;
    int c;

    cx = x;
    for (; *str; ++str)
    {
        if (*str == '\n')
        {
            cx = x;
            y += size;
            continue;
        }
        c = Art_CharOf(*str);
        if (c < 0)
            continue;
        w = Art_Advance(c) * size * (1.f / 16.f);
        if (c >= FONT_ASCII)
            Art_Button(dl, str, cx + w * 0.5f, y + size * 0.42f, size * 0.47f, 0);
        cx += w;
    }
}

void Art_Text(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, int style)
{
    Gfx* g;
    f32 o;
    u32 dark;
    u32 a;

    if (!*str || !Art_Ok(dl, rgba, (int)strlen(str) * ((style & ART_OUTLINE) ? 40 : 24) + 48))
        return;
    sArt.loaded = 0;
    o = size >= 20.f ? size / 14.f : 1.f;
    a = rgba & 0xff;
    dark = (style & ART_DARK_INK) ? 0xffffff00 : 0x00000000;
    Art_Combine(dl, ART_CC_TINT);
    if (style & (ART_OUTLINE | ART_SHADOW))
    {
        Art_Prim(dl, dark | (u32)(a * ((style & ART_OUTLINE) ? 0.85f : 0.65f)));
        if (style & ART_OUTLINE)
            Art_TextSweep(dl, x, y, str, size, kRim, 9, o);
        else
            Art_TextSweep(dl, x, y, str, size, kShadow, 1, o);
    }
    if (style & ART_SHINE)
    {
        /* Lighter at the top of the letters, deeper at the bottom: the
         * ramp, as a second texture, over each letter */
        g = *dl;
        gDPPipeSync(g++);
        gDPSetCycleType(g++, G_CYC_2CYCLE);
        gDPSetRenderMode(g++, G_RM_PASS, G_RM_XLU_SURF2);
        /* (Shifted by 1: half as many texels as the letter has) */
        gDPLoadMultiBlock_4b(g++, sArt.ramp, GLYPH_BYTES / 8, 1, G_IM_FMT_I, 16, 16, 0,
            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, 1, 1);
        gDPSetCombineLERP(g++, PRIMITIVE, ENVIRONMENT, TEXEL1, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0,
            0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        *dl = g;
        Art_Prim(dl, Art_Shade(rgba, 0.35f));
        Art_EnvDeep(dl, rgba);
        Art_TextSweep(dl, x, y, str, size, kInk, 1, o);
        g = *dl;
        gDPPipeSync(g++);
        gDPSetCycleType(g++, G_CYC_1CYCLE);
        gDPSetRenderMode(g++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        *dl = g;
        sArt.combine = ART_CC_NONE;
    }
    else
    {
        Art_Prim(dl, rgba);
        Art_TextSweep(dl, x, y, str, size, kInk, 1, o);
    }
    if (a >= 0x60)
        Art_TextIcons(dl, x, y, str, size);
}

/* Words with their middle at (cx, cy): their capitals' */
void Art_Mark(Gfx** dl, f32 cx, f32 cy, const char* str, u32 rgba, f32 size, int style)
{
    Art_Text(dl, cx - Art_TextWidth(str, size) * 0.5f, cy - size * 0.4f, str, rgba, size, style);
}

/*
 * Words with something around them
 */
void Art_Center(Gfx** dl, f32 y, const char* str, u32 rgba, f32 size, int style)
{
    Art_Text(dl, (SCREEN_W - Art_TextWidth(str, size)) * 0.5f, y, str, rgba, size, style);
}

void Art_Bubble(Gfx** dl, f32 cx, f32 bottom, const char* text, u32 fill, u32 ink)
{
    f32 half;
    f32 x0;
    f32 w;
    u32 rim;
    u32 low;

    w = Art_TextWidth(text, TEXT_SIZE) + 12.f;
    x0 = Art_Limit(cx - w * 0.5f, 2.f, SCREEN_W - 2.f - w);
    bottom = Art_Limit(bottom, 28.f, SCREEN_H - 4.f);
    /* A rounded bubble with a rim the ink's color, its tail tapering down */
    rim = (ink & 0xffffff00) | 0xc0;
    low = Art_Shade(fill, -0.06f);
    Art_Panel(dl, x0, bottom - 26, x0 + w, bottom - 7, Art_Shade(fill, 0.08f), low, rim);
    for (int i = 0; i < 6; ++i)
    {
        half = 4.5f - i * 0.75f;
        if (i)
            Art_Fill(dl, cx - half - 1.f, bottom - 8 + i, cx + half + 1.f, bottom - 7 + i, rim);
        Art_Fill(dl, cx - half, bottom - 8 + i, cx + half, bottom - 7 + i, low);
    }
    Art_Text(dl, x0 + 6, bottom - 23, text, ink, TEXT_SIZE, ((ink >> 24) + ((ink >> 16) & 0xff) + ((ink >> 8) & 0xff) < 0x180) ? ART_DARK_INK : ART_SHADOW);
}

/* The words over a dark ribbon, a line of their color drawing itself along both its edges */
void Art_Banner(Gfx** dl, const char* text, u32 rgba, int left)
{
    f32 k;
    f32 w;
    f32 size;
    u32 a;
    u32 dark;

    k = (left < 10) ? left / 10.f : 1.f;
    a = (u32)(k * 255.f);
    dark = a * 7 / 10;
    rgba = (rgba & 0xffffff00) | a;
    size = 18.f;
    w = Art_TextWidth(text, size);
    if (w > 290.f)
    {
        size *= 290.f / w;
        w = 290.f;
    }
    Art_Gradient(dl, 0, 88, SCREEN_W, 102, 0, dark);
    Art_Fill(dl, 0, 102, SCREEN_W, 128, dark);
    Art_Gradient(dl, 0, 128, SCREEN_W, 142, dark, 0);
    k = w * 0.5f * k + 20.f;
    for (int i = 0; i < 2; ++i)
    {
        Art_Fill(dl, SCREEN_W / 2 - k, 100 + i * 29, SCREEN_W / 2 + k, 101 + i * 29, rgba);
        Art_Icon(dl, ART_SPARK, SCREEN_W / 2 + (i ? k : -k), 100.5f + i * 29, 7, rgba);
    }
    Art_Center(dl, 115 - size * 0.5f, text, rgba, size, ART_TITLE);
}

