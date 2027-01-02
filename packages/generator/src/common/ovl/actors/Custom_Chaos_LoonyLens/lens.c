/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * the camera and the picture. Kaleidoscope, Glass Floor, Swing Set, Stolen
 * Camera, Map Only, Periscope and Boring!.
 *
 * Kaleidoscope reads the picture back from the frame buffer, through a small
 * buffer of its own (as Custom_Chaos_ZanyLens/lens.c does). Where an emulator
 * doesn't let it (Pack_FrameBuffer is NULL), five panes of colored glass turn
 * over the picture instead, and only the sixth is clear.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_foe.h"

/* Kaleidoscope */
#define PANES           6
#define PANE_R          122.f           /* From the middle to the corners, in dots */
#define SHOT            88              /* Its buffer: 88 by 88, of the 176 by 176 dots in the middle */
#define SHOT_LINES      5               /* As many of its lines at a time as texture memory holds of the picture's */
#define SHOT_SIZE       (SHOT * SHOT * 2)
#define SHUFFLE         (8 * FPS)
#define JEWELS          7               /* In each pane of plain glass: at most 7, 32 vertices */
/* Glass Floor */
#define PANE_WIDE       90.f
/* Swing Set */
#define ROPE            190.f
/* Stolen Camera */
enum { THIEF_NONE, THIEF_RUNS };
#define THIEF_AGAIN     (6 * FPS)
/* Map Only */
#define MAP_W           25
#define MAP_H           17
#define MAP_CELL        44.f            /* Of the world... */
#define MAP_DOTS        12.f            /* ...on the paper */
#define MAP_LOOKS       18              /* Cells looked at in a frame */
#define MAP_CELLS       (MAP_W * MAP_H)
#define NO_GROUND       -32000
/* Periscope */
#define DIP_FRAMES      34
#define DIP_EVERY       (5 * FPS)
/* Boring! */
#define BORED_AFTER     (5 * FPS)
#define WATCH_FRAMES    (4 * FPS)

typedef struct
{
    s16 x;
    s16 z;
    s16 y;
    u8  set;
    u8  walls;          /* 1: to the east of it, 2: to the south */
}
MapCell;

static struct
{
    u16         frames;
    WildView    view;
    Vec3f       eye;
    Vec3f       aim;
    u8          eyeSet;
    /* Kaleidoscope */
    u16*        shot;
    u8          freeIn;         /* Frames until nothing reads it any more */
    s16         turn;
    u8          real;
    u8          flash;
    /* Swing Set */
    s16         swingYaw;
    u8          swingSet;
    u16         swing;
    /* Stolen Camera */
    u8          thief;
    u8          thiefCat;
    s16         thiefId;
    Actor*      thiefIs;        /* NULL: an imp */
    ZanyImp     imp;
    u16         thiefWait;
    u16         film;           /* Frames filmed */
    s16         thiefYaw;
    u8          pose;
    /* Map Only */
    MapCell*    cell;           /* Its MAP_CELLS, only there while it runs */
    /* Periscope */
    Vec3f       peri;
    u8          periSet;
    s16         periYaw;
    s16         periOff;
    u16         periLook;
    u16         dip;
    /* Boring! */
    LoonyFoes   foes;
    u16         bored;
    u8          away;
    u16         watch;
    u8          watchSky;
    u8          caption;
    Vec3f       watchAt;
    s16         circle;
    u8          potsSet;
    int         pots;
}
sLens;

static int Lens_On(int effect)
{
    return Pack_Running(effect);
}

static void Lens_Toward(Vec3f* v, const Vec3f* to, f32 k)
{
    v->x += (to->x - v->x) * k;
    v->y += (to->y - v->y) * k;
    v->z += (to->z - v->z) * k;
}

/* The camera there now, or on its way there */
static void Lens_Glide(View* view, const Vec3f* eye, const Vec3f* aim, f32 kEye, f32 kAim, f32 fovy)
{
    if (!sLens.eyeSet)
    {
        sLens.eye = view->eye;
        sLens.aim = view->at;
        sLens.eyeSet = 1;
    }
    Lens_Toward(&sLens.eye, eye, kEye);
    Lens_Toward(&sLens.aim, aim, kAim);
    view->eye = sLens.eye;
    view->at = sLens.aim;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = fovy;
}

/* The game sets no view of its own after ours while he aims */
static void Lens_OwnView(View* view)
{
#if defined(GAME_MM)
    view->unk164 = 0;
#else
    view->unk_124 = 0;
#endif
}

/*
 * Kaleidoscope
 */
static void Lens_Kaleidoscope(void)
{
    if (!gChaosState.ctrl)
        return;
    sLens.turn += 0x58;
    if (sLens.flash)
        sLens.flash--;
    if (sLens.frames % SHUFFLE)
        return;
    /* A shake: another one of them is the real one */
    sLens.real = (sLens.real + 1 + Pack_Rand(PANES - 1)) % PANES;
    sLens.flash = 10;
    PlaySound(SFX_CURSOR);
    Pack_Tone(NA_SE_EV_ICE_BROKEN, 8);
}

/* The middle of the picture into the buffer, half as big */
static Gfx* Lens_TakeShot(Gfx* dl, u16* frame)
{
    int n;

    gDPPipeSync(dl++);
    gDPSetOtherMode(dl++,
        G_AD_DISABLE | G_CD_DISABLE | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
        G_TD_CLAMP | G_TP_NONE | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PRIM | G_RM_OPA_SURF | G_RM_OPA_SURF2);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, 0, 0, 0, 1, 0, 0, 0, TEXEL0, 0, 0, 0, 1);
    gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SHOT, sLens.shot);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, SHOT, SHOT);
    for (int y = 0; y < SHOT; y += n)
    {
        int fx = SCREEN_W / 2 - SHOT;
        int fy = SCREEN_H / 2 - SHOT + y * 2;

        n = SHOT - y < SHOT_LINES ? SHOT - y : SHOT_LINES;
        gDPLoadTextureTile(dl++, frame, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, SCREEN_H, fx, fy, fx + SHOT * 2 - 1, fy + n * 2 - 1,
            0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
        gSPTextureRectangle(dl++, 0, y << 2, SHOT << 2, (y + n) << 2, G_TX_RENDERTILE, fx << 5, fy << 5, 2 << 10, 2 << 10);
        gDPPipeSync(dl++);
    }
    gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, frame);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    return dl;
}

static void Lens_Vtx(Vtx* v, f32 x, f32 y, f32 s, f32 t, u32 rgba)
{
    v->v.ob[0] = (s16)((x - 160.f) * 16.f);
    v->v.ob[1] = (s16)((120.f - y) * 16.f);
    v->v.ob[2] = 0;
    v->v.flag = 0;
    v->v.tc[0] = (s16)(s * 32.f);
    v->v.tc[1] = (s16)(t * 32.f);
    v->v.cn[0] = rgba >> 24;
    v->v.cn[1] = rgba >> 16;
    v->v.cn[2] = rgba >> 8;
    v->v.cn[3] = rgba;
}

/* From here on a sixteenth of a dot is one unit, the middle of the screen is 0 */
static Gfx* Lens_Flat(PlayState* play, Gfx* dl)
{
    static const Vp kVp = { { { 640, 480, G_MAXZ / 2, 0 }, { 640, 480, G_MAXZ / 2, 0 } } };
    MtxF proj;
    Mtx* mtx;
    Mtx* none;

    memset(&proj, 0, sizeof(proj));
    proj.xx = 1.f / (160.f * 16.f);
    proj.yy = 1.f / (120.f * 16.f);
    proj.zz = 1.f / 32768.f;
    proj.ww = 1.f;
    Matrix_Push();
    Matrix_Put(&proj);
    mtx = Matrix_Finalize(play->state.gfxCtx);
    proj.xx = proj.yy = proj.zz = 1.f;
    Matrix_Put(&proj);
    none = Matrix_Finalize(play->state.gfxCtx);
    Matrix_Pop();
    gDPPipeSync(dl++);
    gDPSetCycleType(dl++, G_CYC_1CYCLE);
    gDPSetTextureLUT(dl++, G_TT_NONE);
    gDPSetTexturePersp(dl++, G_TP_PERSP);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    gSPLoadGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH);
    gSPViewport(dl++, (void*)&kVp);
    gSPMatrix(dl++, mtx, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(dl++, none, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    return dl;
}

/* The corner k (0 to 2: the middle, one side, the other) of the pane whose middle is toward `way` */
static void Lens_Corner(s16 way, int k, f32* x, f32* y)
{
    if (k == 0)
    {
        *x = *y = 0.f;
        return;
    }
    way += k == 1 ? -0x1555 : 0x1555;
    *x = Math_SinS(way) * PANE_R;
    *y = -Math_CosS(way) * PANE_R;
}

/* A corner of something in a pane: so far out along its middle line, and so far beside it */
static void Lens_Jewel(Vtx* v, s16 way, f32 out, f32 beside, u32 rgba)
{
    f32 sn = Math_SinS(way);
    f32 cs = Math_CosS(way);

    Lens_Vtx(v, 160.f + sn * out + cs * beside, 120.f - cs * out + sn * beside, 0.f, 0.f, rgba);
}

static void Lens_DrawPanes(PlayState* play, Gfx** dlp)
{
    /* A pane in four, each small enough for texture memory: where their corners are between its own */
    static const u8 kParts[4][3][3] = {
        { { 2, 0, 0 }, { 1, 1, 0 }, { 1, 0, 1 } },
        { { 1, 1, 0 }, { 0, 2, 0 }, { 0, 1, 1 } },
        { { 1, 0, 1 }, { 0, 1, 1 }, { 0, 0, 2 } },
        { { 1, 1, 0 }, { 0, 1, 1 }, { 1, 0, 1 } },
    };
    static const u32 kGlass[PANES] = { 0xff3050e8, 0xffb020e8, 0x30c860e8, 0x20a0ffe8, 0x9048ffe8, 0xff60c8e8 };
    Gfx* dl;
    Vtx* v;
    u16* frame;
    s16 real;
    s16 way;
    f32 px[3];
    f32 py[3];
    f32 tx[3];
    f32 ty[3];
    f32 x;
    f32 y;
    f32 s;
    f32 t;
    f32 midX;
    f32 midY;
    f32 lo[2];
    f32 hi[2];
    int c;
    u32 lit;

    if (!Pack_Room(dlp, 620))
        return;
    frame = Pack_FrameBuffer();
    real = (s16)(sLens.turn + sLens.real * 0x2aab);
    dl = *dlp;
    if (frame && sLens.shot)
    {
        dl = Lens_TakeShot(dl, frame);
        *dlp = dl;
        Draw_Init2D(dlp);
        Art_Fill(dlp, 0.f, 0.f, SCREEN_W, SCREEN_H, 0x06040cff);
        /* What the real one shows: Link in its middle, the right way up */
        for (int k = 0; k < 3; ++k)
            Lens_Corner(real, k, &tx[k], &ty[k]);
        midX = (tx[0] + tx[1] + tx[2]) / 3.f;
        midY = (ty[0] + ty[1] + ty[2]) / 3.f;
        dl = Lens_Flat(play, *dlp);
        gDPSetCombineMode(dl++, G_CC_MODULATERGB, G_CC_MODULATERGB);
        gDPSetRenderMode(dl++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
        gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, 4 * PANES * 3 * sizeof(Vtx));
        for (int part = 0; part < 4; ++part)
        {
            /* The piece of the buffer it is on */
            lo[0] = lo[1] = SHOT;
            hi[0] = hi[1] = 0.f;
            for (int k = 0; k < 3; ++k)
            {
                s = t = 0.f;
                for (int j = 0; j < 3; ++j)
                {
                    s += tx[j] * kParts[part][k][j] * 0.5f;
                    t += ty[j] * kParts[part][k][j] * 0.5f;
                }
                px[k] = SHOT * 0.5f + (s - midX) * 0.6f;
                py[k] = SHOT * 0.5f + (t - midY) * 0.6f;
                lo[0] = px[k] < lo[0] ? px[k] : lo[0];
                hi[0] = px[k] > hi[0] ? px[k] : hi[0];
                lo[1] = py[k] < lo[1] ? py[k] : lo[1];
                hi[1] = py[k] > hi[1] ? py[k] : hi[1];
            }
            gDPPipeSync(dl++);
            gDPLoadTextureTile(dl++, sLens.shot, G_IM_FMT_RGBA, G_IM_SIZ_16b, SHOT, SHOT,
                (int)Wild_Clamp(lo[0] - 1.f, 0.f, SHOT - 1), (int)Wild_Clamp(lo[1] - 1.f, 0.f, SHOT - 1),
                (int)Wild_Clamp(hi[0] + 1.f, 0.f, SHOT - 1), (int)Wild_Clamp(hi[1] + 1.f, 0.f, SHOT - 1),
                0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
            gSPVertex(dl++, v, PANES * 3, 0);
            for (int i = 0; i < PANES; ++i)
            {
                /* Every other one the other way around: its sides trade places */
                way = (s16)(real + i * 0x2aab);
                lit = i ? 0xd8dcf0ff : 0xffffffff;
                if (sLens.flash > 5)
                    lit = 0xffffffff;
                for (int k = 0; k < 3; ++k)
                {
                    x = y = 0.f;
                    for (int j = 0; j < 3; ++j)
                    {
                        c = j && (i & 1) ? 3 - j : j;
                        Lens_Corner(way, c, &s, &t);
                        x += s * kParts[part][k][j] * 0.5f;
                        y += t * kParts[part][k][j] * 0.5f;
                    }
                    Lens_Vtx(v++, 160.f + x, 120.f + y, px[k], py[k], lit);
                }
                gSP1Triangle(dl++, i * 3, i * 3 + 1, i * 3 + 2, 0);
            }
        }
        gDPPipeSync(dl++);
    }
    else
    {
        /* Glass in five colors, and in each the same jewels, which wander, turn and meet their own reflection */
        dl = Lens_Flat(play, dl);
        gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
        gDPSetRenderMode(dl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, PANES * (3 + JEWELS * 4) * sizeof(Vtx));
        for (int i = 1; i < PANES; ++i)
        {
            way = (s16)(real + i * 0x2aab);
            gSPVertex(dl++, v, 3 + JEWELS * 4, 0);
            for (int k = 0; k < 3; ++k)
            {
                Lens_Corner(way, k, &px[k], &py[k]);
                Lens_Vtx(v++, 160.f + px[k] * 1.7f, 120.f + py[k] * 1.7f, 0.f, 0.f, k ? Art_Shade(kGlass[i], -0.62f) : Art_Shade(kGlass[i], 0.1f));
            }
            gSP1Triangle(dl++, 0, 1, 2, 0);
            for (int j = 0; j < JEWELS; ++j)
            {
                /* The first is on the pane's middle line, the others come in twos, one on each side of it */
                int one = (j + 1) / 2;
                s16 when = (s16)(sLens.frames * (0x90 + one * 0x38) + one * 0x4100);

                s = 34.f + one * 38.f + Math_SinS(when) * 16.f;
                t = j ? (s * 0.27f + Math_CosS((s16)(when * 2)) * 7.f) * (j & 1 ? 1.f : -1.f) : 0.f;
                x = (13.f + one * 5.f) * (0.8f + 0.25f * Math_SinS((s16)(when * 3)));
                y = x * (0.45f + 0.2f * Math_CosS((s16)(when * 2)));
                lit = Art_Shade(kGlass[1 + (i + one) % (PANES - 1)], 0.25f);
                /* Its four corners: outward, a side, inward, the other; lit from one of them */
                Lens_Jewel(v++, way, s + x, t, Art_Shade(lit, 0.55f));
                Lens_Jewel(v++, way, s, t + y, lit);
                Lens_Jewel(v++, way, s - x, t, Art_Shade(lit, -0.6f));
                Lens_Jewel(v++, way, s, t - y, Art_Shade(lit, -0.2f));
                gSP2Triangles(dl++, 3 + j * 4, 4 + j * 4, 5 + j * 4, 0, 3 + j * 4, 5 + j * 4, 6 + j * 4, 0);
            }
        }
        gDPPipeSync(dl++);
    }
    *dlp = dl;
    Draw_Init2D(dlp);
    /* Where they meet */
    for (int i = 0; i < PANES; ++i)
    {
        way = (s16)(real + i * 0x2aab);
        Lens_Corner(way, 1, &x, &y);
        Lens_Corner(way, 2, &s, &t);
        Art_Line(dlp, 160.f, 120.f, 160.f + x, 120.f + y, 1.6f, 0xffffff90);
        if (frame)
            Art_Line(dlp, 160.f + x, 120.f + y, 160.f + s, 120.f + t, 2.2f, 0xc8a050ff);
    }
    if (sLens.flash)
        Art_Glow(dlp, 160.f, 120.f, 60.f + 90.f * (10 - sLens.flash) / 10.f, 0xffffff00 | (u32)(sLens.flash * 16));
}

/*
 * Glass Floor
 */
static void Lens_FloorView(PlayState* play, Player* link, View* view)
{
    Vec3f eye;
    Vec3f at;
    Vec3f under;
    f32 deep;
    s16 yaw;

    /* Under him and a little behind, looking up */
    yaw = Wild_Yaw(&view->eye, &link->actor.world.pos);
    under = link->actor.world.pos;
    under.y -= 14.f;
    at = Pack_Ahead(&link->actor.world.pos, yaw, 6.f, 18.f);
    for (deep = 96.f; deep > 40.f; deep -= 18.f)
    {
        eye = Pack_Ahead(&link->actor.world.pos, yaw, -deep * 0.42f, -deep);
        if (!Pack_Blocked(play, &under, &eye))
            break;
    }
    if (!sLens.eyeSet || Pack_Dist(&sLens.eye, &eye) > 300.f)
    {
        sLens.eye = eye;
        sLens.aim = at;
        sLens.eyeSet = 1;
    }
    Lens_Glide(view, &eye, &at, 0.35f, 0.5f, 66.f);
    Lens_OwnView(view);
}

/* The floor itself: panes in a frame, a shine in some, prints where he walked */
static void Lens_DrawFloor(PlayState* play, Player* link)
{
    Vec3f a;
    Vec3f b;
    f32 x;
    f32 z;
    f32 y;

    y = link->actor.floorHeight;
    if (fabsf(y - link->actor.world.pos.y) > 300.f)
        return;
    x = Wild_Cell(link->actor.world.pos.x, PANE_WIDE) * PANE_WIDE;
    z = Wild_Cell(link->actor.world.pos.z, PANE_WIDE) * PANE_WIDE;
    y -= 1.f;
    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = -3; i <= 4; ++i)
    {
        a.x = b.x = x + i * PANE_WIDE;
        a.y = b.y = y;
        a.z = z - 3.f * PANE_WIDE;
        b.z = z + 4.f * PANE_WIDE;
        K3_Beam(&a, &b, 2.4f, 0xb0dcf0b0);
        a.z = b.z = z + i * PANE_WIDE;
        a.x = x - 3.f * PANE_WIDE;
        b.x = x + 4.f * PANE_WIDE;
        K3_Beam(&a, &b, 2.4f, 0xb0dcf0b0);
    }
    for (int i = 0; i < 16; ++i)
    {
        int cx = Wild_Cell(link->actor.world.pos.x, PANE_WIDE) + i % 4 - 1;
        int cz = Wild_Cell(link->actor.world.pos.z, PANE_WIDE) + i / 4 - 1;

        if (Wild_Hash(cx, cz, 819) % 3)
            continue;
        a.x = cx * PANE_WIDE + 14.f;
        a.y = b.y = y;
        a.z = cz * PANE_WIDE + 50.f;
        b.x = a.x + 34.f;
        b.z = a.z - 34.f;
        K3_Beam(&a, &b, 5.f, 0xffffff48);
        a.x += 16.f;
        b.x += 14.f;
        b.z += 4.f;
        K3_Beam(&a, &b, 2.f, 0xffffff48);
    }
    K3_Glow(0);
}

/*
 * Swing Set
 */
static s16 Lens_SwingAngle(void)
{
    return (s16)(Math_SinS((s16)sLens.swing) * 0x2c00);
}

static void Lens_SwingView(PlayState* play, Player* link, View* view)
{
    Vec3f at;
    Vec3f eye;
    s16 yaw;
    s16 a;
    s16 pitch;

    yaw = Wild_Yaw(&view->eye, &link->actor.world.pos);
    if (!sLens.swingSet)
        sLens.swingYaw = yaw;
    sLens.swingSet = 1;
    Math_ScaledStepToS(&sLens.swingYaw, yaw, 0xc0);
    a = Lens_SwingAngle();
    eye = Pack_Ahead(&link->actor.world.pos, sLens.swingYaw, -64.f + ROPE * Math_SinS(a), 264.f - ROPE * Math_CosS(a));
    at = link->actor.world.pos;
    at.y += TALL;
    Pack_Camera(play, &at, &eye, 0);
    /* Who sits on it looks where the seat turns him: up at the sky out there, down at the ground back here */
    pitch = (s16)(a * 0.8f - 0xb00);
    at = Pack_Ahead(&eye, sLens.swingYaw, 100.f * Math_CosS(pitch), 100.f * Math_SinS(pitch));
    view->eye = eye;
    view->at = at;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 64.f + 8.f * fabsf(Math_CosS((s16)sLens.swing));
    Lens_OwnView(view);
}

static void Lens_Swing(void)
{
    if (!gChaosState.ctrl)
        return;
    sLens.swing += 0x2b0;
    /* It creaks at both ends */
    if ((sLens.swing & 0x7fff) >= 0x3c00 && (sLens.swing & 0x7fff) < 0x3c00 + 0x2b0)
        Pack_Tone(NA_SE_EV_WOOD_BOUND, sLens.swing & 0x8000 ? 3 : 7);
    if ((sLens.swing & 0x7fff) < 0x2b0)
        PlaySound(SFX_SWING);
}

/* The ropes he holds on to, and his own legs, thrown forward on the way out */
static void Lens_DrawSwing(PlayState* play)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    s16 lift;
    f32 out;

    K3_Begin(play, 0);
    for (int side = -1; side <= 1; side += 2)
    {
        Wild_Glass(play, &f, 160.f + side * 150.f, 250.f, 20.f, 0, 1.f);
        a.x = f.xw;
        a.y = f.yw;
        a.z = f.zw;
        Wild_Glass(play, &f, 160.f + side * 118.f, -14.f, 0.f, 0, 1.f);
        b.x = f.xw;
        b.y = f.yw;
        b.z = f.zw;
        K3_Beam(&a, &b, 0.55f, 0xc8a870ff);
    }
    out = Math_CosS((s16)sLens.swing);
    lift = (s16)(0x3000 + out * 0x1400);
    for (int side = -1; side <= 1; side += 2)
    {
        Wild_Glass(play, &f, 160.f + side * 30.f, 262.f, 40.f, 0, 1.f);
        K3_ModelR(K3M_FOLK_LEG, &f, 0.f, 0.f, 0.f, lift, 0, (s16)(side * 0x180), 5.6f, 5.6f, 5.6f, 0xe8e0d0ff);
    }
}

/*
 * Stolen Camera
 */
static Vec3f* Lens_ThiefPos(void)
{
    return sLens.thiefIs ? &sLens.thiefIs->world.pos : &sLens.imp.w.pos;
}

static f32 Lens_ThiefTop(void)
{
    return sLens.thiefIs ? Wild_Clamp((sLens.thiefIs->focus.pos.y - sLens.thiefIs->world.pos.y) * 1.2f, 26.f, 90.f) : 34.f * sLens.imp.size;
}

static void Lens_ThiefGone(void)
{
    if (sLens.thiefIs)
        sLens.thiefIs->freezeTimer = 0;
    else if (sLens.imp.on)
        Imp_Out(&sLens.imp);
    sLens.thief = THIEF_NONE;
    sLens.thiefIs = NULL;
    sLens.imp.on = 0;
    sLens.thiefWait = THIEF_AGAIN;
}

static void Lens_ThiefPick(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Vec3f at;
    f32 best;
    f32 d;

    best = 460.f;
    sLens.thiefIs = NULL;
    for (int c = 0; c < 2 && !sLens.thiefIs; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) || Wild_Middle(a) > 40.f : !Pack_Person(a))
                continue;
            d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (!a->draw || d > best || fabsf(a->world.pos.y - link->actor.world.pos.y) > 120.f)
                continue;
            best = d;
            sLens.thiefIs = a;
            sLens.thiefId = a->id;
            sLens.thiefCat = kCats[c];
        }
    }
    if (!sLens.thiefIs)
    {
        if (!Zany_SpotSeen(play, 90.f, 170.f, &at))
            return;
        Imp_Set(&sLens.imp, &at, Wild_Yaw(&link->actor.world.pos, &at), 1.4f, 1);
        at.y += 20.f;
        Pack_Burst(&at, PART_SMOKE, 10, 4.f, 0x604080d0);
    }
    sLens.thief = THIEF_RUNS;
    sLens.film = sLens.pose = 0;
    sLens.eyeSet = 0;
    sLens.thiefYaw = Wild_Yaw(&link->actor.world.pos, Lens_ThiefPos());
    Brawl_Banner("CAMERA STOLEN!", 0xff6060ff, 30);
    PlaySound(SFX_LAUGH);
}

static void Lens_Thief(PlayState* play, Player* link)
{
    static const s16 kWays[] = { 0, 0x1800, -0x1800, 0x3000, -0x3000, 0x4800, -0x4800 };
    static const char* const kSays[] = { "Cheese!", "Hi, Mom!", "Like and subscribe!", "My good side!", "And... action!" };
    Vec3f* pos;
    Vec3f to;
    Vec3f mid;
    f32 d;
    f32 speed;
    s16 away;
    int hit;

    if (sLens.thief == THIEF_NONE)
    {
        if (gChaosState.ctrl && sLens.thiefWait && !--sLens.thiefWait)
        {
            Lens_ThiefPick(play, link);
            if (sLens.thief == THIEF_NONE)
                sLens.thiefWait = 10;
        }
        return;
    }
    if (sLens.thiefIs && (!Pack_ActorOk(play, sLens.thiefIs, sLens.thiefCat) || sLens.thiefIs->id != sLens.thiefId || (sLens.thiefCat == ACTORCAT_ENEMY && !Pack_LiveEnemy(sLens.thiefIs))))
    {
        sLens.thiefIs = NULL;
        sLens.imp.on = 0;
        Lens_ThiefGone();
        return;
    }
    if (!gChaosState.ctrl)
        return;
    sLens.film++;
    pos = Lens_ThiefPos();
    mid = *pos;
    mid.y += Lens_ThiefTop() * 0.5f;
    hit = Zany_Struck(play, link, &mid, 46.f);
    for (int i = 0; sLens.thiefIs && i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        hit |= gPackEv.hitEnemy[i] == sLens.thiefIs;
    if (hit)
    {
        Brawl_Banner("CUT!", 0xffffffff, 24);
        PlaySound(SFX_STRIKE);
        PlaySound(SFX_DECIDE);
        Pack_Burst(&mid, PART_STAR, 10, 6.f, 0xffe060ff);
        if (sLens.thiefIs && sLens.thiefCat == ACTORCAT_ENEMY)
            Brawl_Knock(sLens.thiefIs, Wild_Yaw(&link->actor.world.pos, pos), 90.f);
        Lens_ThiefGone();
        return;
    }
    d = Pack_DistXZ(pos, &link->actor.world.pos);
    if (sLens.pose)
        sLens.pose--;
    else if (d > 240.f && sLens.film % 40 == 0)
    {
        /* Far enough away to strike a pose */
        sLens.pose = 34;
        Pack_FloatText(&mid, kSays[Pack_Rand(ARRAY_COUNT(kSays))], 0xffe880ff, 0);
        PlaySound(SFX_ZOOM);
    }
    if (d < 130.f)
        sLens.pose = 0;
    speed = sLens.pose ? 0.f : d < 130.f ? 6.6f : d > 420.f ? 2.5f : 5.2f;
    away = Wild_Yaw(&link->actor.world.pos, pos);
    if (d > 420.f)
        away += 0x5000;
    for (int i = 0; i < (int)ARRAY_COUNT(kWays); ++i)
    {
        Vec3f from = *pos;
        f32 y;

        from.y += 12.f;
        to = Pack_Ahead(&from, (s16)(away + kWays[i]), 60.f, 0.f);
        y = Pack_FloorAt(play, &to, 50.f);
        if (y < pos->y - 60.f || Pack_Blocked(play, &from, &to))
            continue;
        Math_ScaledStepToS(&sLens.thiefYaw, (s16)(away + kWays[i]), 0x900);
        break;
    }
    to = Pack_Ahead(pos, sLens.thiefYaw, 80.f, 0.f);
    if (!sLens.thiefIs)
    {
        Zany_Walk(play, &sLens.imp.w, &to, speed, 0x1000);
        return;
    }
    if (sLens.thiefCat == ACTORCAT_ENEMY)
        Brawl_Hold(sLens.thiefIs);
    else
        sLens.thiefIs->freezeTimer = 3;
    if (speed > 0.f)
        Pack_StepToward(play, sLens.thiefIs, &to, speed);
    sLens.thiefIs->shape.rot.y = sLens.thiefIs->world.rot.y = sLens.thiefYaw;
}

static void Lens_ThiefView(PlayState* play, View* view)
{
    Vec3f at;
    Vec3f eye;
    f32 top;
    f32 far;

    if (sLens.thief != THIEF_RUNS)
        return;
    /* Held out at arm's length: its face, and whoever is after it behind */
    top = Lens_ThiefTop();
    far = 34.f + top * 0.75f;
    at = *Lens_ThiefPos();
    at.y += top * 0.72f;
    eye = Pack_Ahead(&at, (s16)(sLens.thiefYaw + 0x900 + Math_SinS((s16)(sLens.frames * 0x210)) * 0x500), far, top * 0.22f + 2.2f * Math_SinS((s16)(sLens.frames * 0x1700)));
    Pack_Camera(play, &at, &eye, 0);
    Lens_Glide(view, &eye, &at, 0.42f, 0.5f, 74.f);
    Wild_ViewRoll(view, (s16)(Math_SinS((s16)(sLens.frames * 0x8c0)) * (sLens.pose ? 0x100 : 0x500) - 0x300));
    Lens_OwnView(view);
}

static void Lens_DrawThief(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    s16 step;

    if (sLens.thief != THIEF_RUNS || sLens.thiefIs)
        return;
    pos = sLens.imp.w.pos;
    step = sLens.imp.w.speed > 0.f ? Math_SinS(sLens.imp.w.step) * 0x2400 : 0;
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, sLens.pose ? 0 : -0x600, sLens.thiefYaw, step / 6, sLens.imp.size);
    /* One arm holds the camera, the other waves at it */
    Imp_Pose(&f, step, -0x4a00, sLens.pose ? (s16)(-0x6800 + Math_SinS((s16)(sLens.frames * 0x1800)) * 0xc00) : step, sLens.imp.color, 0);
}

static void Lens_ThiefHud(Gfx** dl)
{
    char text[16];
    char num[8];
    int s;
    f32 y;

    if (sLens.thief != THIEF_RUNS)
        return;
    /* What a camcorder shows */
    for (int i = 0; i < 4; ++i)
    {
        f32 x = i & 1 ? 270.f : 50.f;
        f32 e = i & 1 ? -16.f : 16.f;

        y = i & 2 ? LOW(206.f) : 96.f;
        Art_Fill(dl, e > 0.f ? x : x + e, y, e > 0.f ? x + e : x, y + 1.5f, 0xffffffc0);
        Art_Fill(dl, x, i & 2 ? y - 12.f : y, x + 1.5f, i & 2 ? y : y + 12.f, 0xffffffc0);
    }
    s = sLens.film / FPS;
    Brawl_Copy(text, "REC 00:");
    if (s < 10)
        Brawl_Cat(text, "0");
    Pack_Number(num, s % 60);
    Brawl_Cat(text, num);
    Art_Lamp(dl, 128.f, LOW(206.f), 4.f, 0xff2020ff, sLens.frames / 10 & 1);
    Art_Text(dl, 136.f, LOW(201.f), text, 0xffffffff, 12.f, ART_SHADOW);
}

/*
 * Map Only
 */
static MapCell* Lens_Cell(int x, int z)
{
    return &sLens.cell[(x % MAP_W + MAP_W) % MAP_W + MAP_W * ((z % MAP_H + MAP_H) % MAP_H)];
}

static void Lens_MapClear(void)
{
    if (sLens.cell)
        memset(sLens.cell, 0, MAP_CELLS * sizeof(MapCell));
}

static void Lens_Map(PlayState* play, Player* link)
{
    MapCell* c;
    Input* input;
    Vec3f at;
    Vec3f to;
    f32 y;
    int cx;
    int cz;
    int x;
    int z;
    int looks;

    cx = Wild_Cell(link->actor.world.pos.x, MAP_CELL);
    cz = Wild_Cell(link->actor.world.pos.z, MAP_CELL);
    /* A few cells of the ground a frame, from the middle out: it is drawn before our eyes */
    looks = 0;
    for (int r = 0; sLens.cell && r <= MAP_W / 2 && looks < MAP_LOOKS; ++r)
    {
        for (int i = -r; i <= r && looks < MAP_LOOKS; ++i)
        {
            for (int j = -r; j <= r && looks < MAP_LOOKS; j += i == -r || i == r || r == 0 ? 1 : 2 * r)
            {
                if (ABS(j) > MAP_H / 2)
                    continue;
                x = cx + i;
                z = cz + j;
                c = Lens_Cell(x, z);
                if (c->set && c->x == x && c->z == z)
                    continue;
                looks++;
                c->set = 1;
                c->x = x;
                c->z = z;
                c->walls = 0;
                at.x = (x + 0.5f) * MAP_CELL;
                at.y = link->actor.world.pos.y;
                at.z = (z + 0.5f) * MAP_CELL;
                y = Pack_FloorAt(play, &at, 140.f);
                c->y = y < link->actor.world.pos.y - 500.f ? NO_GROUND : (s16)y;
                if (c->y == NO_GROUND)
                    continue;
                at.y = y + 22.f;
                to = at;
                to.x += MAP_CELL;
                if (Pack_Blocked(play, &at, &to))
                    c->walls |= 1;
                to = at;
                to.z += MAP_CELL;
                if (Pack_Blocked(play, &at, &to))
                    c->walls |= 2;
            }
        }
    }
    if (looks > 4 && sLens.frames % 7 == 0)
        Pack_Tone(NA_SE_PL_WALK_SAND, 9);
    if (!gChaosState.ctrl)
        return;
    /* North is up on it, so up on the stick is north */
    input = Wild_Input(play);
    y = Brawl_StickAmount(input);
    if (y > 8.f && Pack_Free(link) && !(link->stateFlags1 & P1_FIRST_PERSON))
        Brawl_StickWorld(play, input, Wild_Way(input->rel.stick_x, -input->rel.stick_y), y);
}

/* Where that is on the paper. 0: off it */
static int Lens_OnPaper(Player* link, const Vec3f* at, f32* x, f32* y)
{
    *x = 160.f + (at->x - link->actor.world.pos.x) * (MAP_DOTS / MAP_CELL);
    *y = 124.f + (at->z - link->actor.world.pos.z) * (MAP_DOTS / MAP_CELL);
    return *x > 22.f && *x < 298.f && *y > 34.f && *y < 214.f;
}

static void Lens_Cross(Gfx** dl, f32 x, f32 y, f32 r, u32 rgba)
{
    Art_Line(dl, x - r, y - r * 0.9f, x + r, y + r, 2.f, rgba);
    Art_Line(dl, x + r * 0.9f, y - r, x - r, y + r * 0.9f, 2.f, rgba);
}

static void Lens_DrawMap(PlayState* play, Player* link, Gfx** dl)
{
    static const u8 kCats[] = { ACTORCAT_NPC, ACTORCAT_CHEST, ACTORCAT_ENEMY };
    const MapCell* c;
    const MapCell* next;
    Vec3f at;
    f32 x;
    f32 y;
    f32 w;
    u32 h;
    u32 ink;
    int cx;
    int cz;
    int steep;

    Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0x0c0806ff);
    /* Old paper, its edges torn and burnt */
    Art_Gradient(dl, 14.f, 27.f, 306.f, 221.f, 0xf4e0b0ff, 0xd0ac70ff);
    Art_Flow(dl, ART_PAPER, 14.f, 27.f, 306.f, 221.f, 0.f, 0.f, 0.4f, 0x50300860);
    /* Folded once each way */
    Art_Gradient(dl, 14.f, 121.f, 306.f, 124.f, 0x50300800, 0x50300850);
    Art_Fill(dl, 14.f, 124.f, 306.f, 124.8f, 0xfff4d470);
    Art_Fill(dl, 159.f, 27.f, 159.8f, 221.f, 0x50300848);
    for (int i = 0; i < 25; ++i)
    {
        h = Wild_Hash(i, 3, 822);
        x = 14.f + i * 12.2f;
        w = 5.f + (h & 7);
        Art_Circle(dl, x, 26.f, 3.f + (h & 3), 0x0c0806ff);
        Art_Circle(dl, x + 5.f, 222.f, 3.f + (h >> 4 & 3), 0x0c0806ff);
        if (i < 16)
        {
            y = 28.f + i * 13.f;
            Art_Circle(dl, 13.f, y, 2.f + (h >> 8 & 3), 0x0c0806ff);
            Art_Circle(dl, 307.f, y + 4.f, 2.f + (h >> 10 & 3), 0x0c0806ff);
        }
    }
    Art_Glow(dl, 70.f, 70.f, 46.f, 0xa0703048);
    Art_Glow(dl, 250.f, 180.f, 60.f, 0xa0703040);
    Art_Ring(dl, 236.f, 76.f, 17.f, 2.4f, 0xa0703038);
    ink = 0x4c2c14ff;
    cx = Wild_Cell(link->actor.world.pos.x, MAP_CELL);
    cz = Wild_Cell(link->actor.world.pos.z, MAP_CELL);
    for (int i = 0; sLens.cell && i < MAP_CELLS; ++i)
    {
        c = &sLens.cell[i];
        if (!c->set || ABS(c->x - cx) > MAP_W / 2 || ABS(c->z - cz) > MAP_H / 2 || !Pack_Room(dl, 60))
            continue;
        at.x = (c->x + 0.5f) * MAP_CELL;
        at.z = (c->z + 0.5f) * MAP_CELL;
        if (!Lens_OnPaper(link, &at, &x, &y))
            continue;
        h = Wild_Hash(c->x, c->z, 77);
        w = (h & 7) * 0.3f - 1.f;
        if (c->y == NO_GROUND)
        {
            /* Nothing there: hatched */
            if ((c->x + c->z) & 1)
                Art_Line(dl, x - 4.f, y + 4.f, x + 4.f, y - 4.f, 0.9f, 0x4c2c1470);
            continue;
        }
        next = Lens_Cell(c->x + 1, c->z);
        steep = next->set && next->x == c->x + 1 && next->z == c->z && next->y != NO_GROUND && ABS(next->y - c->y) > 34;
        if ((c->walls & 1) || (next->set && next->x == c->x + 1 && next->z == c->z && next->y == NO_GROUND))
            Art_Fill(dl, x + 5.4f + w, y - 7.f, x + 7.2f + w, y + 7.f, ink);
        else if (steep)
            Art_Fill(dl, x + 6.f + w, y - 5.f, x + 7.f + w, y + 4.f, 0x7c5830b0);
        next = Lens_Cell(c->x, c->z + 1);
        steep = next->set && next->x == c->x && next->z == c->z + 1 && next->y != NO_GROUND && ABS(next->y - c->y) > 34;
        w = (h >> 4 & 7) * 0.3f - 1.f;
        if ((c->walls & 2) || (next->set && next->x == c->x && next->z == c->z + 1 && next->y == NO_GROUND))
            Art_Fill(dl, x - 7.f, y + 5.4f + w, x + 7.f, y + 7.2f + w, ink);
        else if (steep)
            Art_Fill(dl, x - 5.f, y + 6.f + w, x + 4.f, y + 7.f + w, 0x7c5830b0);
        /* Strokes down a slope */
        next = Lens_Cell(c->x, c->z - 1);
        steep = next->set && next->x == c->x && next->z == c->z - 1 && next->y != NO_GROUND ? next->y - c->y : 0;
        if (ABS(steep) > 7 && ABS(steep) <= 34)
        {
            for (int k = -1; k <= 1; ++k)
                Art_Line(dl, x + k * 3.6f + w, y - 3.f, x + k * 4.4f + w, y - 3.f + 2.f + ABS(steep) * 0.16f, 0.9f, 0x7c583090);
        }
        /* Tufts of grass here and there */
        if (!c->walls && (h >> 8) % 23 == 0)
        {
            Art_Line(dl, x - 2.f, y + 2.f, x - 3.4f, y - 2.f, 0.9f, 0x5c7030b0);
            Art_Line(dl, x, y + 2.f, x, y - 3.f, 0.9f, 0x5c7030b0);
            Art_Line(dl, x + 2.f, y + 2.f, x + 3.4f, y - 2.f, 0.9f, 0x5c7030b0);
        }
    }
    /* The trees */
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (a->id != ACTOR_EN_WOOD02 || !a->draw || !Lens_OnPaper(link, &a->world.pos, &x, &y))
            continue;
        Art_Fill(dl, x - 0.8f, y - 1.f, x + 0.8f, y + 4.f, ink);
        Art_Circle(dl, x, y - 4.f, 4.6f, 0x587038ff);
        Art_Circle(dl, x - 1.f, y - 5.f, 3.f, 0x7c9450ff);
    }
    /* Which way is north */
    Art_Circle(dl, 280.f, 196.f, 13.f, 0x4c2c1430);
    Art_Ring(dl, 280.f, 196.f, 13.f, 1.f, 0x4c2c14c0);
    Art_Triangle(dl, 280.f, 182.f, 4.f, 14.f, 0xa03020ff);
    Art_Triangle(dl, 280.f, 210.f, 4.f, -14.f, 0x4c2c14ff);
    Art_Text(dl, 277.f, 169.f, "N", 0xa03020ff, 11.f, ART_DARK_INK);
    for (int k = 0; k < 3; ++k)
    {
        EACH_ACTOR(a, play, kCats[k])
        {
            if (!a->draw || !a->update || (k == 2 && !Pack_LiveEnemy(a)) || (k == 0 && !Pack_Person(a)) || !Lens_OnPaper(link, &a->world.pos, &x, &y))
                continue;
            if (k == 2)
                Lens_Cross(dl, x, y, 4.4f, 0xc82018ff);
            else if (k == 0)
                Art_Ring(dl, x, y, 3.6f, 1.4f, 0x2858a8ff);
            else
                Art_Fill(dl, x - 4.f, y - 2.5f, x + 4.f, y + 3.f, 0x905020ff);
        }
    }
    /* Him, and where he looks */
    at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 40.f, 0.f);
    Lens_OnPaper(link, &at, &x, &y);
    Art_Line(dl, 160.f, 124.f, x, y, 1.6f, 0x188030ff);
    Art_Circle(dl, x, y, 2.f, 0x188030ff);
    Lens_Cross(dl, 160.f, 124.f, 5.4f + 0.6f * Math_SinS((s16)(sLens.frames * 0x900)), 0x188030ff);
    Art_Text(dl, 167.f, 112.f, "You", 0x188030ff, 10.f, ART_DARK_INK);
}

/*
 * Periscope
 */
static f32 Lens_Under(void)
{
    if (sLens.dip >= DIP_FRAMES)
        return 0.f;
    return Math_SinS((s16)(sLens.dip * 0x8000 / DIP_FRAMES)) * 1.6f;
}

static void Lens_PeriMove(PlayState* play, Player* link)
{
    Vec3f at;
    Vec3f mid;

    /* Somewhere it sees him from */
    mid = link->actor.world.pos;
    mid.y += 30.f;
    for (int i = 0; i < 6; ++i)
    {
        if (!Zany_SpotSeen(play, 120.f, 210.f - i * 16.f, &at))
            at = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), 90.f, 0.f);
        sLens.peri = at;
        sLens.peri.y += 42.f;
        if (!Pack_Blocked(play, &mid, &sLens.peri) && !Pack_Blocked(play, &sLens.peri, &mid))
            break;
    }
    sLens.periYaw = Wild_Yaw(&at, &link->actor.world.pos);
    sLens.periOff = 0;
    sLens.periLook = FPS;
    sLens.periSet = 1;
}

static void Lens_Peri(PlayState* play, Player* link)
{
    s16 goal;
    s16 was;

    if (!sLens.periSet)
        Lens_PeriMove(play, link);
    if (!gChaosState.ctrl)
        return;
    sLens.dip++;
    if (sLens.dip > DIP_EVERY + DIP_FRAMES)
    {
        sLens.dip = 0;
        PlaySound(NA_SE_EV_DIVE_INTO_WATER);
    }
    if (sLens.dip < DIP_FRAMES && sLens.dip % 8 == 4)
        PlaySound(NA_SE_EV_WATER_BUBBLE);
    if (sLens.dip == DIP_FRAMES)
        PlaySound(NA_SE_EV_OUT_OF_WATER);
    /* It comes up somewhere else */
    if (sLens.dip == DIP_FRAMES / 2)
        Lens_PeriMove(play, link);
    if (Pack_DistXZ(&sLens.peri, &link->actor.world.pos) > 420.f && sLens.dip > DIP_FRAMES && sLens.dip < DIP_EVERY)
        sLens.dip = DIP_EVERY + DIP_FRAMES;
    if (sLens.periLook)
        sLens.periLook--;
    else
    {
        sLens.periOff = Pack_Rand(5) < 3 ? 0 : (s16)((Pack_Rand(2) ? 1 : -1) * (0x1800 + Pack_Rand(0x3000)));
        sLens.periLook = sLens.periOff ? FPS * 2 : FPS * 2 + Pack_Rand(FPS * 2);
    }
    goal = (s16)(Wild_Yaw(&sLens.peri, &link->actor.world.pos) + sLens.periOff);
    was = sLens.periYaw;
    Math_ScaledStepToS(&sLens.periYaw, goal, 0x1c0);
    if (ABS((s16)(was - sLens.periYaw)) > 0x180 && sLens.frames % 6 == 0)
        Pack_Tone(NA_SE_EV_WOOD_BOUND, -7);
    /* Ping */
    if (sLens.frames % (3 * FPS) == 0)
        Pack_Tone(SFX_CURSOR, 12);
}

static void Lens_PeriView(PlayState* play, Player* link, View* view)
{
    Vec3f eye;
    f32 d;

    if (!sLens.periSet)
        return;
    eye = sLens.peri;
    eye.y += 3.f * Math_SinS((s16)(sLens.frames * 0x240)) - 30.f * Wild_Clamp(Lens_Under(), 0.f, 1.f);
    d = Pack_DistXZ(&eye, &link->actor.world.pos);
    view->eye = eye;
    view->at = Pack_Ahead(&eye, sLens.periYaw, 200.f, Wild_Clamp((link->actor.world.pos.y + TALL * 0.7f - sLens.peri.y) * 200.f / (d + 40.f), -120.f, 120.f));
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 44.f;
    Wild_ViewRoll(view, (s16)(Math_SinS((s16)(sLens.frames * 0x1c0)) * 0x380));
    Lens_OwnView(view);
}

static void Lens_DrawPeri(Gfx** dl)
{
    char text[8];
    f32 k;
    f32 y;
    f32 x;
    int deg;

    /* The water over the glass */
    k = Lens_Under();
    if (k > 0.f)
    {
        y = 236.f - 230.f * (k > 1.f ? 1.f : k);
        Art_Gradient(dl, 40.f, y + 5.f, 280.f, 240.f, 0x2c88b0b8, 0x082040f0);
        for (int i = 0; i < 20; ++i)
        {
            x = 40.f + i * 12.f;
            f32 up = 4.f * Math_SinS((s16)(sLens.frames * 0x900 + i * 0x1500));

            Art_Fill(dl, x, y + up, x + 12.f, y + 6.f, 0x2c88b0b8);
            Art_Fill(dl, x, y + up - 1.4f, x + 12.f, y + up + 0.6f, 0xe0f8ffd0);
        }
        for (int i = 0; i < 9; ++i)
        {
            x = 70.f + (Wild_Hash(i, 1, 5) % 180);
            f32 up = 236.f - (f32)((sLens.frames * 5 + Wild_Hash(i, 2, 5) % 200) % 220);

            if (up > y + 6.f)
                Art_Icon(dl, ART_BUBBLE, x + 3.f * Math_SinS((s16)(sLens.frames * 0x800 + i * 0x2000)), up, 3.f + i % 4, 0xd0f4ffc0);
        }
    }
    /* The tube around it, and what is scratched into the glass */
    Art_Spot(dl, 160.f, 124.f, 108.f, 108.f, 0x030506ff);
    Art_Ring(dl, 160.f, 124.f, 109.f, 5.f, 0x2c3438ff);
    Art_Fill(dl, 62.f, 123.5f, 150.f, 124.7f, 0x102018d0);
    Art_Fill(dl, 170.f, 123.5f, 258.f, 124.7f, 0x102018d0);
    Art_Fill(dl, 159.4f, 26.f, 160.6f, 114.f, 0x102018d0);
    Art_Fill(dl, 159.4f, 134.f, 160.6f, 222.f, 0x102018d0);
    for (int i = 1; i < 6; ++i)
    {
        x = i * 15.f;
        y = i % 2 ? 3.f : 5.f;
        Art_Fill(dl, 159.6f - x, 124.f - y, 160.4f - x, 124.f + y, 0x102018d0);
        Art_Fill(dl, 159.6f + x, 124.f - y, 160.4f + x, 124.f + y, 0x102018d0);
        Art_Fill(dl, 160.f - y, 123.6f + x, 160.f + y, 124.4f + x, 0x102018d0);
    }
    deg = (int)((u16)(0x8000 - sLens.periYaw) * 360 / 0x10000);
    Brawl_Copy(text, deg < 10 ? "00" : deg < 100 ? "0" : "");
    Pack_Number(text + (deg < 10 ? 2 : deg < 100 ? 1 : 0), deg);
    Art_Text(dl, 84.f, 128.f, text, 0x90ffb0ff, 11.f, ART_SHADOW);
}

/*
 * Boring!
 */
static const char* const kWatching[] = { "Nice clouds.", "Finally, some action!", "THIS one has talent.", "Ooh, shiny!", "Now THAT is acting." };

static void Lens_WatchPick(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_CHEST, ACTORCAT_MISC, ACTORCAT_PROP, ACTORCAT_BG };
    static const u8 kSays[] = { 1, 2, 3, 3, 4, 4 };
    f32 d;
    int seen;

    sLens.watch = WATCH_FRAMES;
    sLens.circle = (s16)Pack_Rand(0x10000);
    sLens.watchSky = 1;
    sLens.caption = 0;
    seen = 0;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || !a->update)
                continue;
            d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (d < 90.f || d > 1300.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 500.f)
                continue;
            /* Any of them, and the sky once in a while */
            if (Pack_Rand(++seen + 1) == 0)
                continue;
            if (!sLens.watchSky && Pack_Rand(seen))
                continue;
            sLens.watchSky = 0;
            sLens.watchAt = a->world.pos;
            sLens.watchAt.y += 18.f;
            sLens.caption = kSays[c];
        }
    }
    if (sLens.watchSky)
        sLens.watchAt = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), 300.f, 420.f);
}

static void Lens_Boring(PlayState* play, Player* link)
{
    int fight;
    int pots;

    /* There has to be somebody to fight */
    Foes_Sync(play, link, &sLens.foes, 2, 1.1f);
    fight = gPackEv.enemyHits || gPackEv.kills || gPackEv.hurt > 0;
    EACH_FOE(f, &sLens.foes)
    {
        fight |= f->hurt;
        if (!f->actor && gChaosState.ctrl)
        {
            /* The imps only stand about, until somebody starts */
            Imp_Fall(&f->imp);
            Zany_Walk(play, &f->imp.w, &link->actor.world.pos, Foe_Near(link, &f->imp.w.pos, 70.f) || f->hurt ? 0.f : 1.6f, 0x400);
        }
    }
    pots = Pack_PotsBroken();
    if (sLens.potsSet && pots != sLens.pots)
        fight = 1;
    sLens.pots = pots;
    sLens.potsSet = 1;
    if (!gChaosState.ctrl)
        return;
    if (fight)
    {
        if (sLens.away)
        {
            Brawl_Banner("OH! A FIGHT!", 0xffe060ff, 26);
            PlaySound(SFX_ZOOM);
            sLens.eyeSet = 0;
        }
        sLens.away = 0;
        sLens.bored = 0;
        return;
    }
    if (sLens.away)
    {
        if (sLens.watch)
            sLens.watch--;
        else
        {
            Lens_WatchPick(play, link);
            PlaySound(SFX_CURSOR);
        }
        sLens.circle += 0x50;
        return;
    }
    if (++sLens.bored == BORED_AFTER * 3 / 5)
        Pack_Voice(link, VOICE_GROAN);
    if (sLens.bored < BORED_AFTER)
        return;
    sLens.away = 1;
    sLens.eyeSet = 0;
    Lens_WatchPick(play, link);
    Brawl_Banner("BORING!", 0xff8070ff, 30);
    PlaySound(SFX_CANCEL);
    PlaySound(NA_SE_EV_BUTTERFRY_TO_FAIRY);
}

static void Lens_BoringView(PlayState* play, Player* link, View* view)
{
    Vec3f eye;
    f32 k;

    if (!sLens.away)
    {
        /* It nods off already */
        k = Wild_Clamp((sLens.bored - BORED_AFTER * 0.5f) / (BORED_AFTER * 0.5f), 0.f, 1.f);
        if (k <= 0.f)
            return;
        view->at.y -= 26.f * k * fabsf(Math_SinS((s16)(sLens.bored * 0x300)));
        view->fovy += 10.f * k;
        Wild_ViewRoll(view, (s16)(0xc00 * k * Math_SinS((s16)(sLens.bored * 0x180))));
        return;
    }
    if (sLens.watchSky)
        eye = Pack_Ahead(&link->actor.world.pos, sLens.circle, 60.f, 90.f);
    else
        eye = Pack_Ahead(&sLens.watchAt, sLens.circle, 105.f, 34.f);
    Lens_Glide(view, &eye, &sLens.watchAt, 0.07f, 0.08f, 52.f);
    if (!sLens.watchSky)
    {
        eye = view->eye;
        Pack_Camera(play, &sLens.watchAt, &eye, 0);
        if (Pack_Dist(&eye, &sLens.watchAt) > 60.f && sLens.watch < WATCH_FRAMES / 2)
            view->eye = eye;
    }
    Lens_OwnView(view);
}

static void Lens_BoringHud(Gfx** dl)
{
    if (sLens.away)
        Art_Center(dl, LOW(191.f), kWatching[sLens.caption], 0xfff4d0ff, 13.f, ART_SHADOW);
    else if (sLens.bored > BORED_AFTER * 3 / 5)
        Art_Center(dl, LOW(191.f), sLens.bored > BORED_AFTER * 4 / 5 ? "Yaaawn..." : "Hmmm...", 0xd0c8e0ff, 13.f, ART_SHADOW);
}

/*
 * The hooks
 */
static void Lens_Start(PlayState* play, int effect)
{
    sLens.eyeSet = 0;
    switch (effect)
    {
    case CHAOS_KALEIDOSCOPE:
        sLens.freeIn = 0;
        if (!sLens.shot)
            sLens.shot = malloc(SHOT_SIZE);
        sLens.real = Pack_Rand(PANES);
        sLens.turn = (s16)Pack_Rand(0x10000);
        sLens.flash = 10;
        break;
    case CHAOS_SWING_SET:
        sLens.swingSet = 0;
        sLens.swing = 0xc000;
        break;
    case CHAOS_STOLEN_CAMERA:
        sLens.thief = THIEF_NONE;
        sLens.thiefIs = NULL;
        sLens.imp.on = 0;
        sLens.thiefWait = FPS / 2;
        break;
    case CHAOS_MAP_ONLY:
        if (!sLens.cell)
            sLens.cell = malloc(MAP_CELLS * sizeof(MapCell));
        Lens_MapClear();
        break;
    case CHAOS_PERISCOPE:
        sLens.periSet = 0;
        sLens.dip = DIP_FRAMES;
        break;
    case CHAOS_BORING:
        memset(&sLens.foes, 0, sizeof(sLens.foes));
        sLens.bored = sLens.away = sLens.potsSet = 0;
        break;
    }
}

static void Lens_End(PlayState* play, int effect)
{
    if (effect == CHAOS_MAP_ONLY && sLens.cell)
    {
        free(sLens.cell);
        sLens.cell = NULL;
    }
    if (effect == CHAOS_STOLEN_CAMERA)
        Lens_ThiefGone();
    if (effect == CHAOS_BORING)
        Foes_Over(play, &sLens.foes);
}

/* The buffer goes once the last picture that reads it is out */
static int Lens_Busy(void)
{
    return sLens.shot != NULL;
}

static void Lens_NewScene(void)
{
    sLens.view.set = 0;
    sLens.eyeSet = sLens.swingSet = sLens.periSet = 0;
    sLens.thief = THIEF_NONE;
    sLens.thiefIs = NULL;
    sLens.imp.on = 0;
    sLens.thiefWait = 2 * FPS;
    Lens_MapClear();
    memset(&sLens.foes, 0, sizeof(sLens.foes));
    sLens.bored = sLens.away = 0;
}

static void Lens_Update(PlayState* play, Player* link)
{
    sLens.frames++;
    if (sLens.shot && !Lens_On(CHAOS_KALEIDOSCOPE) && ++sLens.freeIn > 4)
    {
        free(sLens.shot);
        sLens.shot = NULL;
    }
    if (Lens_On(CHAOS_KALEIDOSCOPE))
        Lens_Kaleidoscope();
    if (Lens_On(CHAOS_SWING_SET))
        Lens_Swing();
    if (Lens_On(CHAOS_STOLEN_CAMERA))
        Lens_Thief(play, link);
    if (Lens_On(CHAOS_MAP_ONLY))
        Lens_Map(play, link);
    if (Lens_On(CHAOS_PERISCOPE))
        Lens_Peri(play, link);
    if (Lens_On(CHAOS_BORING))
        Lens_Boring(play, link);
}

static void Lens_View(PlayState* play)
{
    Player* link;
    View* view;

    link = GET_PLAYER(play);
    view = &play->view;
    Wild_ViewBegin(&sLens.view, view);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_BORING))
        Lens_BoringView(play, link, view);
    if (Lens_On(CHAOS_SWING_SET))
        Lens_SwingView(play, link, view);
    if (Lens_On(CHAOS_GLASS_FLOOR))
        Lens_FloorView(play, link, view);
    if (Lens_On(CHAOS_PERISCOPE))
        Lens_PeriView(play, link, view);
    if (Lens_On(CHAOS_STOLEN_CAMERA))
        Lens_ThiefView(play, view);
    Wild_ViewEnd(&sLens.view, view);
}

static void Lens_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_GLASS_FLOOR))
        Lens_DrawFloor(play, link);
    if (Lens_On(CHAOS_SWING_SET))
        Lens_DrawSwing(play);
    if (Lens_On(CHAOS_STOLEN_CAMERA))
        Lens_DrawThief(play);
    if (Lens_On(CHAOS_BORING))
    {
        K3_Begin(play, 0);
        EACH_FOE(f, &sLens.foes)
            Foe_DrawImp(play, f, 0, 0, 0, 1);
    }
}

static void Lens_DrawUnder(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_PERISCOPE) && sLens.periSet)
        Lens_DrawPeri(dl);
    if (Lens_On(CHAOS_MAP_ONLY))
        Lens_DrawMap(play, link, dl);
    if (Lens_On(CHAOS_KALEIDOSCOPE))
        Lens_DrawPanes(play, dl);
}

static void Lens_PreDraw(PlayState* play)
{
    /* Nothing but the map */
    if (gChaosState.ctrl && Lens_On(CHAOS_MAP_ONLY))
        Pack_HideHud(play);
}

static void Lens_DrawHud(PlayState* play, Gfx** dl)
{
    if (!gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_STOLEN_CAMERA))
        Lens_ThiefHud(dl);
    if (Lens_On(CHAOS_BORING))
        Lens_BoringHud(dl);
}

const ChaosPart kLoonyLens = {
    .start      = Lens_Start,
    .end        = Lens_End,
    .busy       = Lens_Busy,
    .update     = Lens_Update,
    .newScene   = Lens_NewScene,
    .view       = Lens_View,
    .preDraw    = Lens_PreDraw,
    .drawWorld  = Lens_DrawWorld,
    .drawUnder  = Lens_DrawUnder,
    .drawHud    = Lens_DrawHud,
};
