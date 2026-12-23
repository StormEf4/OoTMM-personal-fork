#include <combo.h>
#include <combo/actor.h>
#include <combo/matrix.h>
#include <combo/math.h>
#include <combo/misc.h>
#include <combo/player.h>
#include <combo/custom.h>
#include <combo/fairy_companion.h>

/*
 * Fairy Companion cosmetic (fork): restyles Navi (OoT) and Tatl (MM).
 * The draw code, in the Versus module (see pranks.c next to this file): MM's
 * payload is nearly full. The style the generator patches (gFairyStyle, from
 * Cosmetics > Fairy Companion) and the hook that loads the module are in the
 * payload: src/common/fairy_companion.c.
 * See docs/custom/fairy-cosmetics.md.
 */

typedef void (*FairyDrawFunc)(Actor*, PlayState*);

static FairyDrawFunc sFairyVanillaDraw;

/*
 * The textures are in the custom keep (lib/combo/custom/index.ts, forkAssetsKeep), not in the game
 * code: MM's code area is nearly full. docs/custom/tools/furby.py draws them. FairyCompanion_DrawFurby
 * points segment 8 at the custom keep. The vanilla fairy draw this replaces also uses segment 8, for
 * its own little list, so nothing else can be counting on it here.
 */
#define FAIRY_TEX_SEGMENT   0x08
#define FAIRY_TEX(offset)   ((FAIRY_TEX_SEGMENT << 24) | (offset))
#define kFurbyTlut          FAIRY_TEX(CUSTOM_KEEP_FAIRY_FURBY_TLUT)
#define kWingTex            FAIRY_TEX(CUSTOM_KEEP_FAIRY_WING_TEXTURE)
#define kGlowTex            FAIRY_TEX(CUSTOM_KEEP_FAIRY_GLOW_TEXTURE)

/* The Furby's pieces, one after the other in its texture (16 colors) */
#define kBodyTex            FAIRY_TEX(CUSTOM_KEEP_FAIRY_FURBY_TEXTURE)
#define kLidsTex            (kBodyTex + 0x800)
#define kBeakTex            (kLidsTex + 0x400)
#define kEarTex             (kBeakTex + 0x100)

/* What is drawn, in this order: each a square of its own */
enum
{
    FURBY_GLOW,
    FURBY_WINGS,
    FURBY_EARS = FURBY_WINGS + 2,
    FURBY_BODY = FURBY_EARS + 2,
    FURBY_LIDS,
    FURBY_BEAK,
    FURBY_QUADS,
};

/* Texels of the body's texture to the matrix's units, and those to the world's */
#define FURBY_UNITS         8.0f
#define FURBY_SCALE         (0.2f / FURBY_UNITS)

/*
 * A w x h piece whose point (footX, footY) is at (x, y) from the body's middle (y down, in texels of
 * the body), size times as big as drawn, turned by angle around that point, or its mirror image on
 * the body's other side.
 */
static void Furby_Quad(Vtx* v, int w, int h, f32 footX, f32 footY, f32 x, f32 y, f32 size, s16 angle, int mirror)
{
    f32 dx;
    f32 dy;
    f32 px;

    for (int i = 0; i < 4; ++i, ++v)
    {
        dx = (((i & 1) ? w : 0) - footX) * size;
        dy = (((i & 2) ? h : 0) - footY) * size;
        px = x + dx * Math_CosS(angle) - dy * Math_SinS(angle);
        v->v.ob[0] = (s16)((mirror ? -px : px) * FURBY_UNITS);
        v->v.ob[1] = (s16)(-(y + dx * Math_SinS(angle) + dy * Math_CosS(angle)) * FURBY_UNITS);
        v->v.ob[2] = 0;
        v->v.flag = 0;
        v->v.tc[0] = (i & 1) ? w << 5 : 0;
        v->v.tc[1] = (i & 2) ? h << 5 : 0;
        for (int k = 0; k < 4; ++k)
            v->v.cn[k] = 255;
    }
}

static void Furby_Draw(Gfx** dlp, int quad)
{
    gSP2Triangles((*dlp)++, quad * 4, quad * 4 + 2, quad * 4 + 1, 0, quad * 4 + 1, quad * 4 + 2, quad * 4 + 3, 0);
}

static void Furby_Load(Gfx** dlp, u32 tex, int fmt, int w, int h)
{
    gDPLoadTextureBlock_4b((*dlp)++, tex, fmt, w, h, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                           G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
}

/* Hue 0-1535 to a fully saturated color */
static void FairyCompanion_Hue(u32 hue, u8* r, u8* g, u8* b)
{
    u8 x;

    hue %= 1536;
    x = hue & 0xff;
    switch (hue >> 8)
    {
    case 0: *r = 255;     *g = x;       *b = 0;       break;
    case 1: *r = 255 - x; *g = 255;     *b = 0;       break;
    case 2: *r = 0;       *g = 255;     *b = x;       break;
    case 3: *r = 0;       *g = 255 - x; *b = 255;     break;
    case 4: *r = x;       *g = 0;       *b = 255;     break;
    default: *r = 255;    *g = 0;       *b = 255 - x; break;
    }
}

static void FairyCompanion_RgbColors(Actor_EnElf* this, PlayState* play)
{
    u32 hue;
    u8 r;
    u8 g;
    u8 b;

    /* One full cycle every 3 seconds */
    hue = play->gameplayFrames * 9;

    FairyCompanion_Hue(hue, &r, &g, &b);
    this->innerColor.r = r;
    this->innerColor.g = g;
    this->innerColor.b = b;

    /* Outer glow a bit ahead on the wheel, so the halo shimmers */
    FairyCompanion_Hue(hue + 256, &r, &g, &b);
    this->outerColor.r = r;
    this->outerColor.g = g;
    this->outerColor.b = b;
}

/* It blinks every few seconds, now and then twice in a row */
static int Furby_Blinks(u32 frames)
{
    u32 t;

    t = frames % 73;
    return t < 3 || (((frames / 73) & 1) && t >= 7 && t < 10);
}

/* It chatters for a second or two, then listens for a while: the beak's rhythm, two frames a bit */
static int Furby_Talks(u32 frames)
{
    return (frames & 0xe0) == 0x40 && ((0xb6d5 >> ((frames >> 1) & 0xf)) & 1);
}

static void FairyCompanion_DrawFurby(Actor_EnElf* this, PlayState* play)
{
    GraphicsContext* gfxCtx;
    Gfx* dl;
    Vtx* vtx;
    f32 alphaScale;
    f32 scale;
    f32 glow;
    s32 envAlpha;
    u32 frames;
    s16 wag;
    s16 flap;
    u8 alpha;
    int noDepth;

    gfxCtx = play->state.gfxCtx;
    frames = play->gameplayFrames;

    /* Same fade and pulse as the vanilla glow */
    alphaScale = this->disappearTimer < 0 ? (this->disappearTimer * (7.0f / 6000.0f)) + 1.0f : 1.0f;
    envAlpha = (this->timer * 50) & 0x1ff;
    envAlpha = (envAlpha > 255) ? 511 - envAlpha : envAlpha;
    alpha = (u8)(this->innerColor.a * alphaScale);
    scale = this->base.scale.x * 125.0f;

    /* Like the vanilla draw, the companion shows through walls */
    noDepth = this->fairyFlags & 4;

    /* Its wings flutter, its ears wag, livelier while it talks */
    flap = (s16)(Math_SinS((s16)(frames * 0x5800)) * 0x1400);
    wag = (s16)(Math_SinS((s16)(frames * (((frames & 0xe0) == 0x40) ? 0x1800 : 0x600))) * 0x600);
    glow = (Math_SinS(this->timer * 4096) * 0.1f + 1.0f) * 4.4f;

    vtx = GRAPH_ALLOC(gfxCtx, sizeof(Vtx) * 4 * FURBY_QUADS);
    Furby_Quad(vtx + 4 * FURBY_GLOW, 32, 32, 16.f, 16.f, 0.f, 0.f, glow, 0, 0);
    for (int i = 0; i < 2; ++i)
    {
        Furby_Quad(vtx + 4 * (FURBY_WINGS + i), 32, 32, 2.f, 30.f, 9.f, -3.f, 1.4f, flap, i);
        Furby_Quad(vtx + 4 * (FURBY_EARS + i), 32, 32, 7.f, 30.f, 13.f, -19.f, 1.f, i ? -wag : wag, i);
    }
    Furby_Quad(vtx + 4 * FURBY_BODY, 64, 64, 32.f, 32.f, 0.f, 0.f, 1.f, 0, 0);
    Furby_Quad(vtx + 4 * FURBY_LIDS, 64, 32, 32.f, 0.f, 0.f, -16.f, 1.f, 0, 0);
    Furby_Quad(vtx + 4 * FURBY_BEAK, 32, 16, 16.f, 0.f, 0.f, 0.f, 1.f, 0, 0);

    OPEN_DISPS(gfxCtx);
    Matrix_Push();
    Gfx_SetupDL25_Xlu(gfxCtx);

    /* Facing the camera, swaying and breathing */
    Matrix_Translate(this->base.world.pos.x, this->base.world.pos.y, this->base.world.pos.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_RotateZ(Math_SinS((s16)(frames * 0x380)) * 0.12f, MTXMODE_APPLY);
    Matrix_Scale(FURBY_SCALE * scale * (1.0f - Math_SinS((s16)(frames * 0x900)) * 0.03f),
        FURBY_SCALE * scale * (1.0f + Math_SinS((s16)(frames * 0x900)) * 0.03f), 1.0f, MTXMODE_APPLY);

    dl = POLY_XLU_DISP;
    gSPMatrix(dl++, Matrix_Finalize(gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(dl++, FAIRY_TEX_SEGMENT, g.customKeep);
    gSPClearGeometryMode(dl++, G_CULL_BOTH | G_FOG | G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPVertex(dl++, vtx, 4 * FURBY_QUADS, 0);
    gSPTexture(dl++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPPipeSync(dl++);
    gDPSetTextureLUT(dl++, G_TT_NONE);

    /* The glow: from the outer color (env) to the inner one (prim) by the texture */
    if (noDepth)
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_CLD_SURF2);
    }
    else
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    }
    gDPSetCombineLERP(dl++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0,
                      0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    gDPSetPrimColor(dl++, 0, 0x01, (u8)this->innerColor.r, (u8)this->innerColor.g, (u8)this->innerColor.b, alpha);
    gDPSetEnvColor(dl++, (u8)this->outerColor.r, (u8)this->outerColor.g, (u8)this->outerColor.b, (u8)(envAlpha * alphaScale));
    Furby_Load(&dl, kGlowTex, G_IM_FMT_I, 32, 32);
    Furby_Draw(&dl, FURBY_GLOW);

    /* The wings: white with some of the glow's color */
    gDPPipeSync(dl++);
    if (noDepth)
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_XLU_SURF2);
    }
    else
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_AA_ZB_XLU_SURF2);
    }
    gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0,
                      0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    gDPSetPrimColor(dl++, 0, 0x01, 170 + (u8)this->innerColor.r / 3, 170 + (u8)this->innerColor.g / 3, 170 + (u8)this->innerColor.b / 3, alpha);
    Furby_Load(&dl, kWingTex, G_IM_FMT_I, 32, 32);
    Furby_Draw(&dl, FURBY_WINGS);
    Furby_Draw(&dl, FURBY_WINGS + 1);

    /* The Furby: its textures as they are, faded by the prim alpha */
    gDPPipeSync(dl++);
    gDPSetTextureLUT(dl++, G_TT_RGBA16);
    gDPLoadTLUT_pal16(dl++, 0, kFurbyTlut);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0,
                      0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    Furby_Load(&dl, kEarTex, G_IM_FMT_CI, 32, 32);
    Furby_Draw(&dl, FURBY_EARS);
    Furby_Draw(&dl, FURBY_EARS + 1);
    Furby_Load(&dl, kBodyTex, G_IM_FMT_CI, 64, 64);
    Furby_Draw(&dl, FURBY_BODY);
    if (Furby_Blinks(frames))
    {
        Furby_Load(&dl, kLidsTex, G_IM_FMT_CI, 64, 32);
        Furby_Draw(&dl, FURBY_LIDS);
    }
    if (Furby_Talks(frames))
    {
        Furby_Load(&dl, kBeakTex, G_IM_FMT_CI, 32, 16);
        Furby_Draw(&dl, FURBY_BEAK);
    }
    gDPPipeSync(dl++);
    gDPSetTextureLUT(dl++, G_TT_NONE);
    POLY_XLU_DISP = dl;

    Matrix_Pop();
    CLOSE_DISPS();
}

static void FairyCompanion_Draw(Actor* thisx, PlayState* play)
{
    Actor_EnElf* this;
    Gfx* start;

    this = (Actor_EnElf*)thisx;

    if (gFairyStyle & FAIRY_STYLE_RGB)
        FairyCompanion_RgbColors(this, play);

    if (!(gFairyStyle & FAIRY_STYLE_FURBY))
    {
        sFairyVanillaDraw(thisx, play);
        return;
    }

    /*
     * Let the vanilla draw decide when the fairy is visible (hidden in
     * first person, in some cutscenes, ...), then throw away what it drew
     * and draw the Furby instead.
     */
    start = play->state.gfxCtx->polyXlu.append;
    sFairyVanillaDraw(thisx, play);
    if (play->state.gfxCtx->polyXlu.append == start)
        return;
    play->state.gfxCtx->polyXlu.append = start;

    FairyCompanion_DrawFurby(this, play);
}

/* From FairyCompanion_Init (payload), for Navi or Tatl with a style */
void FairyCompanion_Attach(Actor_EnElf* this, PlayState* play)
{
    sFairyVanillaDraw = this->base.draw;
    this->base.draw = FairyCompanion_Draw;
}
