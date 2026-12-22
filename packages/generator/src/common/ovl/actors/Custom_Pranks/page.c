/*
 * Fork: how the Versus pages of the pause menu are drawn (Rupee Sabotage Shop,
 * Host Pranks): shaded boxes, 16-color icons and shadowed text, over the black
 * page that src/common/menu.c draws. In the Versus module (see pranks.c next to
 * this file).
 */
#include <combo.h>
#include <combo/custom.h>
#include <combo/math.h>
#include "page.h"
#include "page_icons.inc"

#define PAGE_TOP        59
#define PAGE_HEIGHT     128
#define PAGE_BOTTOM     (PAGE_TOP - PAGE_HEIGHT)
#define BAND_HEIGHT     15

/*
 * A page is a display list of its own, called from where the menu draws it. It
 * is written in the memory of the see-through list, with its vertices and
 * matrices: the pause menu leaves nearly all of that one free (16 KB), but
 * little of the opaque one in OoT (13 KB, too tight for a page).
 */
enum
{
    MODE_NONE,
    MODE_BOX,
    MODE_TEXT,
    MODE_ICON,
};

static struct
{
    Gfx*    dl;
    Gfx*    ref;        /* Where it starts in the see-through list, which jumps over it */
    u32     prim;
    u8      primSet;
    u8      mode;
    u8      icon;       /* The icon in the texture memory (0xff: none) */
}
sPage;

static void* Page_Alloc(PlayState* play, int size)
{
    DisplayListBuffer* xlu;

    xlu = &play->state.gfxCtx->polyXlu;
    xlu->end = (Gfx*)((u8*)xlu->end - ALIGN(size, 16));
    return xlu->end;
}

/* Letters and icons show their texture times the color, boxes their corners' colors */
static void Page_Mode(int mode)
{
    if (sPage.mode == mode)
        return;
    sPage.mode = mode;
    sPage.icon = 0xff;
    gDPPipeSync(sPage.dl++);
    if (mode == MODE_BOX)
    {
        gDPSetCombineMode(sPage.dl++, G_CC_SHADE, G_CC_SHADE);
        return;
    }
    gDPSetCombineMode(sPage.dl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetTextureLUT(sPage.dl++, mode == MODE_ICON ? G_TT_RGBA16 : G_TT_NONE);
}

static void Page_Prim(u32 rgba)
{
    if (sPage.primSet && sPage.prim == rgba)
        return;
    sPage.primSet = 1;
    sPage.prim = rgba;
    gDPPipeSync(sPage.dl++);
    gDPSetPrimColor(sPage.dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
}

static void Page_Quad(PlayState* play, int x, int y, int w, int h, u32 top, u32 bottom)
{
    Vtx* v;
    u32 color;

    v = Page_Alloc(play, 4 * sizeof(Vtx));
    for (int i = 0; i < 4; ++i)
    {
        color = (i & 2) ? bottom : top;
        v[i].v.ob[0] = x + ((i & 1) ? w : 0);
        v[i].v.ob[1] = y - ((i & 2) ? h : 0);
        v[i].v.ob[2] = 0;
        v[i].v.flag = 0;
        v[i].v.tc[0] = (i & 1) ? 16 << 5 : 0;
        v[i].v.tc[1] = (i & 2) ? 16 << 5 : 0;
        v[i].v.cn[0] = color >> 24;
        v[i].v.cn[1] = color >> 16;
        v[i].v.cn[2] = color >> 8;
        v[i].v.cn[3] = color;
    }
    gSPVertex(sPage.dl++, v, 4, 0);
    gSP2Triangles(sPage.dl++, 0, 2, 1, 0, 1, 2, 3, 0);
}

void Page_Box(PlayState* play, int x, int y, int w, int h, u32 top, u32 bottom)
{
    Page_Mode(MODE_BOX);
    Page_Quad(play, x, y, w, h, top, bottom);
}

void Page_Icon(PlayState* play, int icon, int x, int y, u32 tint)
{
    Page_Mode(MODE_ICON);
    Page_Prim(tint);
    if (sPage.icon != icon)
    {
        sPage.icon = icon;
        gDPLoadTLUT_pal16(sPage.dl++, 0, kPageIconColors[icon]);
        gDPLoadTextureBlock_4b(sPage.dl++, kPageIcons[icon], G_IM_FMT_CI, 16, 16, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
            G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    }
    Page_Quad(play, x, y, 12, 12, PAGE_WHITE, PAGE_WHITE);
}

/*
 * Text, in the menu's own letters (the custom keep's font, 8x12), each a square
 * of its own. Every line is drawn from the same vertices, 8 letters wide, and
 * matrices move them. (The menu's own printStr keeps each letter's vertices in
 * a ring of 512 letters for two frames, less than a page of these.) On the
 * colored bands a black copy goes first, one pixel down and right.
 */
#define LETTER_W        8
#define LETTER_H        12
#define LETTERS_BATCH   8       /* 32 vertices, what the RSP holds */
#if defined(GAME_OOT)
# define LETTER_SEG     0x0a
#else
# define LETTER_SEG     0x09
#endif

static const Gfx kLetterLoad[] = {
    gsDPPipeSync(),
    gsDPLoadTextureTile_4b(LETTER_SEG << 24, G_IM_FMT_IA, LETTER_W, LETTER_H, 0, 0, LETTER_W - 1, LETTER_H - 1, 0,
        G_TX_WRAP, G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

#define LV(i, right, down)  VTX(((i) + (right)) * LETTER_W, -(down) * LETTER_H, 0, (right) * (LETTER_W << 5), (down) * (LETTER_H << 5), 0xff, 0xff, 0xff, 0xff)
#define LETTER(i)           LV(i, 0, 0), LV(i, 1, 0), LV(i, 0, 1), LV(i, 1, 1)

static const Vtx kLetterVtx[LETTERS_BATCH * 4] = {
    LETTER(0), LETTER(1), LETTER(2), LETTER(3), LETTER(4), LETTER(5), LETTER(6), LETTER(7),
};

/* A move by whole pixels, as the RSP reads it (the whole parts, then the fractions) */
#define MOVE(x, y) { 0x00010000, 0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00010000, (s32)(((u32)(x) << 16) | ((y) & 0xffff)), 0x00000001 }

static const s32 kNextMtx[16] ALIGNED(8) = MOVE(LETTERS_BATCH * LETTER_W, 0);
static const s32 kShadowMtx[16] ALIGNED(8) = MOVE(1, -1);

static void Page_Letters(const char* str, const s32* at, const s32* shadow, u32 rgba)
{
    Gfx* dl;
    int k;

    Page_Prim(rgba);
    dl = sPage.dl;
    gSPMatrix(dl++, (Mtx*)at, G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    if (shadow)
        gSPMatrix(dl++, (Mtx*)shadow, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    for (int i = 0; str[i]; ++i)
    {
        k = i % LETTERS_BATCH;
        if (!k)
        {
            if (i)
                gSPMatrix(dl++, (Mtx*)kNextMtx, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_MODELVIEW);
            gSPVertex(dl++, kLetterVtx, LETTERS_BATCH * 4, 0);
        }
        if (str[i] <= ' ' || str[i] > '~')
            continue;
        gSPSegment(dl++, LETTER_SEG, (u8*)g.customKeep + CUSTOM_KEEP_FONT + (str[i] - ' ') * (LETTER_W * LETTER_H / 2));
        gSPDisplayList(dl++, kLetterLoad);
        k *= 4;
        gSP2Triangles(dl++, k, k + 2, k + 1, 0, k + 1, k + 2, k + 3, 0);
    }
    gSPPopMatrix(dl++, G_MTX_MODELVIEW);
    sPage.dl = dl;
}

static void Page_Print(PlayState* play, const char* str, int x, int y, u32 rgba, int shadow)
{
    s32* at;

    if (!*str)
        return;
    at = Page_Alloc(play, sizeof(kNextMtx));
    memcpy(at, kNextMtx, sizeof(kNextMtx));
    at[6] = (x << 16) | (y & 0xffff);
    Page_Mode(MODE_TEXT);
    if (shadow)
        Page_Letters(str, at, kShadowMtx, 0x000000c0);
    Page_Letters(str, at, NULL, rgba);
}

void Page_Str(PlayState* play, const char* str, int x, int y, u32 rgba)
{
    Page_Print(play, str, x, y, rgba, 0);
}

void Page_StrBand(PlayState* play, const char* str, int x, int y, u32 rgba)
{
    Page_Print(play, str, x, y, rgba, 1);
}

void Page_Num(PlayState* play, int num, int right, int y, u32 rgba)
{
    char str[4];
    int i;

    i = 3;
    str[i] = 0;
    do
    {
        str[--i] = '0' + num % 10;
        num /= 10;
    }
    while (num && i);
    Page_Str(play, str + i, right - (3 - i) * LETTER_W, y, rgba);
}

/* A color, brighter or darker (k in 1/8) */
static u32 Page_Shade(u32 rgba, int k)
{
    u32 out;
    int c;

    out = rgba & 0xff;
    for (int i = 8; i < 32; i += 8)
    {
        c = (int)((rgba >> i) & 0xff) * k / 8;
        out |= (u32)(c > 255 ? 255 : c) << i;
    }
    return out;
}

void Page_Begin(PlayState* play, const char* title, int icon, u32 accent)
{
    sPage.ref = play->state.gfxCtx->polyXlu.append;
    sPage.dl = Gfx_Open(sPage.ref);
    sPage.mode = MODE_NONE;
    sPage.primSet = 0;
    gSPSetGeometryMode(sPage.dl++, G_SHADE | G_SHADING_SMOOTH);
    gSPTexture(sPage.dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
    Page_Box(play, PAGE_LEFT, PAGE_TOP, PAGE_W, PAGE_HEIGHT, 0x2a2050ff, 0x0c0a20ff);
    Page_Box(play, PAGE_LEFT, PAGE_TOP, PAGE_W, BAND_HEIGHT, accent, Page_Shade(accent, 3));
    Page_Box(play, PAGE_LEFT, PAGE_TOP, PAGE_W, 1, 0xffffff90, 0xffffff90);
    Page_Box(play, PAGE_LEFT, PAGE_TOP - BAND_HEIGHT, PAGE_W, 1, Page_Shade(accent, 14), Page_Shade(accent, 14));
    Page_Icon(play, icon, PAGE_LEFT + 5, PAGE_TOP - 2, PAGE_WHITE);
    Page_StrBand(play, title, PAGE_LEFT + 21, PAGE_TOP - 2, PAGE_WHITE);
}

/* The page is whole: the menu's list calls it */
void Page_End(PlayState* play)
{
    Page_Mode(MODE_TEXT);
    gSPEndDisplayList(sPage.dl++);
    Gfx_Close(sPage.ref, sPage.dl);
    play->state.gfxCtx->polyXlu.append = sPage.dl;
    OPEN_DISPS(play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, sPage.ref + 1);
    CLOSE_DISPS();
}

void Page_Row(PlayState* play, int x, int y, int w, int selected, u32 accent)
{
    f32 pulse;

    if (!selected)
    {
        Page_Box(play, x, y, w, PAGE_ROW - 1, 0xffffff14, 0xffffff0a);
        return;
    }
    pulse = Math_SinS((s16)(play->state.frameCount * 0x700));
    accent = Page_Shade(accent, 9 + (int)(pulse * 2.5f));
    Page_Box(play, x, y, w, PAGE_ROW - 1, accent, Page_Shade(accent, 4));
    Page_Box(play, x, y, w, 1, 0xffffffa0, 0xffffffa0);
    Page_Box(play, x, y, 2, PAGE_ROW - 1, PAGE_WHITE, 0xffffffa0);
}

void Page_Status(PlayState* play, const char* str, int y, u32 rgba)
{
    Page_Box(play, PAGE_LEFT, y + 2, PAGE_W, y + 2 - PAGE_BOTTOM, 0x00000090, 0x000000d0);
    Page_Box(play, PAGE_LEFT, y + 2, PAGE_W, 1, (rgba & 0xffffff00) | 0x80, (rgba & 0xffffff00) | 0x80);
    Page_Str(play, str, PAGE_LEFT + 6, y - 1, rgba);
}
