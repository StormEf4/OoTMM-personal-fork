/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): the
 * camera and the picture. Sliding Puzzle, Echolocation, Cat in the Way, Sword
 * Cam, Wrong Hero, Fairy Cam, Mosaic and Hand-Crank Lamp.
 *
 * Sliding Puzzle and Mosaic move pieces of the picture itself: they read it
 * back from the frame buffer, through a small buffer of their own
 * (Lens_Copy). Where an emulator doesn't let them (Pack_FrameBuffer is NULL),
 * something close to it is drawn over the picture instead.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define TILE_W          104             /* Sliding Puzzle: three by three of them, with gaps */
#define TILE_H          76
#define GAP_X           4
#define GAP_Y           6
#define TILES           9
#define SWAP_EVERY      (3 * FPS)
#define SWAP_WARN       (FPS / 2 + 4)
#define SHUTTER         6
#define SCRATCH         (TILE_W * TILE_H * 2)
#define ECHO_GROWS      13              /* Echolocation */
#define ECHO_STAYS      (FPS + 4)
#define ECHO_FADES      12
#define CAT_SITS        (10 * FPS)      /* Cat in the Way */
#define CAT_PRESS       16
#define HERO_FAR        560.f           /* Wrong Hero */
#define THING_FRAMES    (3 * FPS + FPS / 2)     /* Fairy Cam */
#define HOME_FRAMES     (2 * FPS)
#define LAMP_FRAMES     (11 * FPS)      /* Hand-Crank Lamp */

enum { CAT_AWAY, CAT_COMES, CAT_SIT, CAT_LEAVES };

static struct
{
    u16         frames;
    WildView    view;
    WildSwaps   swaps;
    /* The picture's pieces */
    u16*        scratch;
    u8          freeIn;         /* Frames until nothing reads it any more */
    /* Sliding Puzzle */
    s8          with[TILES];    /* Which one each tile trades places with (itself: none) */
    s8          pick[2];
    u16         swapIn;
    u8          shut;           /* Frames both are covered */
    f32         gapX;           /* Without the picture's pieces: the empty square */
    f32         gapY;
    /* Mosaic */
    u8          squares;        /* Their size */
    /* Echolocation */
    u16         echo;           /* Frames since the last one (0: none yet) */
    /* Cat in the Way */
    u8          cat;
    u16         catTime;
    s8          catWay;
    u8          press;
    u8          button;
    f32         catX;
    f32         catStop;
    s16         catStep;
    /* Sword Cam */
    MtxF        hand;
    u8          handSet;
    u8          eyeSet;
    Vec3f       eye;
    Vec3f       aim;
    /* Wrong Hero */
    Actor*      hero;
    s16         heroId;
    u8          heroCat;
    u8          heroOwn;        /* A crate of chaos's own: nothing else around */
    u8          heroWait;
    Vec3f       heroAt;
    s16         heroYaw;
    /* Fairy Cam */
    u16         look;
    u8          atHome;
    Vec3f       thing;
    Vec3f       seen;
    s16         circle;
    /* Hand-Crank Lamp */
    f32         lamp;
    s16         crank;
    s16         crankV;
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
 * The picture's pieces
 */
static void Lens_ScratchNeeded(void)
{
    sLens.freeIn = 0;
    if (!sLens.scratch)
        sLens.scratch = malloc(SCRATCH);
}

/* What a copy needs set: the texture's dots as they are, no blending */
static Gfx* Lens_CopyBegin(Gfx* dl)
{
    gDPPipeSync(dl++);
    gDPSetOtherMode(dl++,
        G_AD_DISABLE | G_CD_DISABLE | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
        G_TD_CLAMP | G_TP_NONE | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PRIM | G_RM_OPA_SURF | G_RM_OPA_SURF2);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, 0, 0, 0, 1, 0, 0, 0, TEXEL0, 0, 0, 0, 1);
    return dl;
}

static Gfx* Lens_Into(Gfx* dl, u16* to, int w, int h)
{
    gDPPipeSync(dl++);
    gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, w, to);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, w, h);
    return dl;
}

/* w by h dots at (fx, fy) of one picture to (tx, ty) of the one being drawn
 * to, as many lines at a time as texture memory holds */
static Gfx* Lens_Copy(Gfx* dl, u16* from, int fromW, int fromH, int fx, int fy, int tx, int ty, int w, int h)
{
    int most;
    int n;

    most = 4096 / (((w * 2 + 7) & ~7) + 8);
    for (int y = 0; y < h; y += n)
    {
        n = h - y < most ? h - y : most;
        gDPLoadTextureTile(dl++, from, G_IM_FMT_RGBA, G_IM_SIZ_16b, fromW, fromH, fx, fy + y, fx + w - 1, fy + y + n - 1,
            0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
        gSPTextureRectangle(dl++, tx << 2, (ty + y) << 2, (tx + w) << 2, (ty + y + n) << 2, G_TX_RENDERTILE, fx << 5, (fy + y) << 5, 1 << 10, 1 << 10);
        gDPPipeSync(dl++);
    }
    return dl;
}

/*
 * Sliding Puzzle
 */
static int Lens_TileX(int i)
{
    return (i % 3) * (TILE_W + GAP_X);
}

static int Lens_TileY(int i)
{
    return (i / 3) * (TILE_H + GAP_Y);
}

static void Lens_Puzzle(void)
{
    int a;
    int b;
    int swapped;

    if (sLens.shut)
        sLens.shut--;
    if (!gChaosState.ctrl)
        return;
    sLens.swapIn--;
    if (sLens.swapIn == SWAP_WARN)
    {
        /* Which two: any that are at home, or a pair that finds its way back */
        swapped = 0;
        for (int i = 0; i < TILES; ++i)
            swapped += sLens.with[i] != i;
        a = Pack_Rand(TILES);
        if (swapped >= 8 || (swapped && Pack_Rand(4) == 0))
        {
            while (sLens.with[a] == a)
                a = (a + 1) % TILES;
            b = sLens.with[a];
        }
        else
        {
            while (sLens.with[a] != a)
                a = (a + 1) % TILES;
            b = (a + 1 + Pack_Rand(TILES - 1)) % TILES;
            while (sLens.with[b] != b || b == a)
                b = (b + 1) % TILES;
        }
        sLens.pick[0] = a;
        sLens.pick[1] = b;
        PlaySound(NA_SE_SY_METRONOME);
    }
    if (sLens.swapIn == SHUTTER)
        sLens.shut = SHUTTER * 2;
    if (sLens.swapIn)
        return;
    a = sLens.pick[0];
    b = sLens.pick[1];
    if (sLens.with[a] == b)
    {
        sLens.with[a] = a;
        sLens.with[b] = b;
    }
    else
    {
        sLens.with[a] = b;
        sLens.with[b] = a;
    }
    sLens.swapIn = SWAP_EVERY;
    PlaySound(NA_SE_SY_WIN_SCROLL_LEFT);
    PlaySound(NA_SE_EV_WOODPLATE_BOUND);
}

static void Lens_DrawPuzzle(Gfx** dlp)
{
    Gfx* dl;
    u16* frame;
    f32 x;
    f32 y;
    f32 k;
    int warn;

    frame = Pack_FrameBuffer();
    if (frame && sLens.scratch && Pack_Room(dlp, 700))
    {
        dl = Lens_CopyBegin(*dlp);
        for (int a = 0; a < TILES; ++a)
        {
            int b = sLens.with[a];

            if (b <= a)
                continue;
            dl = Lens_Into(dl, sLens.scratch, TILE_W, TILE_H);
            dl = Lens_Copy(dl, frame, SCREEN_W, SCREEN_H, Lens_TileX(a), Lens_TileY(a), 0, 0, TILE_W, TILE_H);
            dl = Lens_Into(dl, frame, SCREEN_W, SCREEN_H);
            dl = Lens_Copy(dl, frame, SCREEN_W, SCREEN_H, Lens_TileX(b), Lens_TileY(b), Lens_TileX(a), Lens_TileY(a), TILE_W, TILE_H);
            dl = Lens_Copy(dl, sLens.scratch, TILE_W, TILE_H, 0, 0, Lens_TileX(b), Lens_TileY(b), TILE_W, TILE_H);
        }
        *dlp = dl;
        Draw_Init2D(dlp);
    }
    else
    {
        /* The square that is missing in every such puzzle, on its way around */
        k = Lens_TileX(sLens.pick[0]);
        sLens.gapX += (k - sLens.gapX) * 0.2f;
        k = Lens_TileY(sLens.pick[0]);
        sLens.gapY += (k - sLens.gapY) * 0.2f;
        Art_Gradient(dlp, sLens.gapX, sLens.gapY, sLens.gapX + TILE_W, sLens.gapY + TILE_H, 0x302018ff, 0x50382cff);
        Art_Fill(dlp, sLens.gapX, sLens.gapY, sLens.gapX + TILE_W, sLens.gapY + 7.f, 0x140c08ff);
        Art_Fill(dlp, sLens.gapX, sLens.gapY, sLens.gapX + 5.f, sLens.gapY + TILE_H, 0x1c120cff);
    }
    /* Each tile's own edges, and the frame they lie in */
    warn = sLens.swapIn < SWAP_WARN;
    for (int i = 0; i < 2; ++i)
    {
        x = (i + 1) * (TILE_W + GAP_X) - GAP_X;
        y = (i + 1) * (TILE_H + GAP_Y) - GAP_Y;
        Art_Fill(dlp, x, 0.f, x + GAP_X, SCREEN_H, 0x281810ff);
        Art_Fill(dlp, 0.f, y, SCREEN_W, y + GAP_Y, 0x100808ff);
    }
    for (int i = 0; i < TILES; ++i)
    {
        x = Lens_TileX(i);
        y = Lens_TileY(i);
        k = warn && (i == sLens.pick[0] || i == sLens.pick[1]) ? 1.f : 0.f;
        Art_Fill(dlp, x, y, x + TILE_W, y + 2.f, k > 0.f ? 0xffe060ff : 0xffffff70);
        Art_Fill(dlp, x, y, x + 2.f, y + TILE_H, k > 0.f ? 0xffd040ff : 0xffffff48);
        Art_Fill(dlp, x, y + TILE_H - 2.f, x + TILE_W, y + TILE_H, k > 0.f ? 0xd09020ff : 0x00000090);
        Art_Fill(dlp, x + TILE_W - 2.f, y, x + TILE_W, y + TILE_H, k > 0.f ? 0xd09020ff : 0x00000070);
        if (k > 0.f && sLens.shut)
        {
            /* Turned over: wood from both sides, then open again */
            k = (sLens.shut > SHUTTER ? 2 * SHUTTER - sLens.shut : sLens.shut) / (f32)SHUTTER * TILE_W * 0.5f;
            Art_Gradient(dlp, x, y, x + k, y + TILE_H, 0xd8a868ff, 0x986838ff);
            Art_Gradient(dlp, x + TILE_W - k, y, x + TILE_W, y + TILE_H, 0xd8a868ff, 0x986838ff);
            Art_Flow(dlp, ART_WOOD, x, y, x + k, y + TILE_H, 0.f, 0.f, 0.4f, 0x40180870);
            Art_Flow(dlp, ART_WOOD, x + TILE_W - k, y, x + TILE_W, y + TILE_H, 0.f, 0.f, 0.4f, 0x40180870);
        }
    }
}

/*
 * Mosaic
 */
/* How big its squares are now: 1 (none) to 40 */
static int Lens_MosaicSize(void)
{
    static const u8 kSizes[] = { 1, 4, 5, 8, 10, 16, 20, 40, 40, 20, 8 };
    int step;

    step = (sLens.frames / 30) % ARRAY_COUNT(kSizes);
    return kSizes[step];
}

static void Lens_Mosaic(void)
{
    int n;

    n = Lens_MosaicSize();
    if (n != sLens.squares && gChaosState.ctrl)
        PlaySound(n > sLens.squares ? NA_SE_SY_FSEL_CURSOR : NA_SE_SY_FSEL_DECIDE_S);
    sLens.squares = n;
}

static void Lens_DrawMosaic(Gfx** dlp)
{
    Gfx* dl;
    u16* frame;
    u32 h;
    int n;
    int w;
    int rows;
    int most;
    int lines;

    n = Lens_MosaicSize();
    if (n < 2)
        return;
    w = SCREEN_W / n;
    rows = SCREEN_H / n;
    frame = Pack_FrameBuffer();
    if (frame && sLens.scratch && Pack_Room(dlp, rows * 11 + 80))
    {
        /* One dot of each square, all of them side by side... */
        dl = Lens_CopyBegin(*dlp);
        dl = Lens_Into(dl, sLens.scratch, w, rows);
        for (int y = 0; y < rows; ++y)
        {
            int at = y * n + n / 2;

            gDPLoadTextureTile(dl++, frame, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, SCREEN_H, 0, at, SCREEN_W - 1, at,
                0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
            gSPTextureRectangle(dl++, 0, y << 2, w << 2, (y + 1) << 2, G_TX_RENDERTILE, (n / 2) << 5, at << 5, n << 10, 1 << 10);
            gDPPipeSync(dl++);
        }
        /* ...then the size of the screen again */
        dl = Lens_Into(dl, frame, SCREEN_W, SCREEN_H);
        most = 4096 / (((w * 2 + 7) & ~7) + 8);
        for (int y = 0; y < rows; y += lines)
        {
            lines = rows - y < most ? rows - y : most;
            gDPLoadTextureTile(dl++, sLens.scratch, G_IM_FMT_RGBA, G_IM_SIZ_16b, w, rows, 0, y, w - 1, y + lines - 1,
                0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
            gSPTextureRectangle(dl++, 0, (y * n) << 2, SCREEN_W << 2, ((y + lines) * n) << 2, G_TX_RENDERTILE, 0, y << 5, (1 << 10) / n, (1 << 10) / n);
            gDPPipeSync(dl++);
        }
        *dlp = dl;
        Draw_Init2D(dlp);
        return;
    }
    /* Squares of nothing in particular over it, more solid as they grow */
    if (n < 16)
        n = 16;
    for (int y = 0; y < SCREEN_H; y += n)
    {
        for (int x = 0; x < SCREEN_W; x += n)
        {
            h = Wild_Hash(x + (sLens.frames >> 3), y, 1015);
            if (!Pack_Room(dlp, 40))
                return;
            Art_Fill(dlp, x, y, x + n, y + n, ((h & 0x3f3f3f) + 0x504838) << 8 | (Lens_MosaicSize() * 4 + 40));
        }
    }
}

/*
 * Echolocation
 */
static void Lens_Echo(PlayState* play, Player* link)
{
    if (sLens.echo && sLens.echo < 1000)
        sLens.echo++;
    if (!gChaosState.ctrl || (!gPackEv.swung && !gPackEv.spin))
        return;
    /* While it still shows, it only shows for longer */
    sLens.echo = sLens.echo > ECHO_GROWS && sLens.echo < ECHO_GROWS + ECHO_STAYS ? ECHO_GROWS : 1;
    PlaySound(NA_SE_SY_NAVY_CALL);
    PlaySound(NA_SE_IT_SHIELD_REFLECT_MG2);
}

static int Lens_EchoShows(void)
{
    return sLens.echo && sLens.echo < ECHO_GROWS + ECHO_STAYS + ECHO_FADES;
}

static void Lens_DrawEcho(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f pos;
    f32 cx;
    f32 cy;
    f32 w;
    f32 x;
    f32 y;
    f32 r;
    f32 k;

    cx = 160.f;
    cy = 130.f;
    pos = link->actor.world.pos;
    pos.y += 20.f;
    if (!Pack_Project(play, &pos, &cx, &cy, &w))
        cx = 160.f, cy = 130.f;
    if (!Lens_EchoShows())
    {
        /* Black, but for the air right around him */
        Art_Spot(dl, cx, cy, 26.f, 30.f, 0x000006fc);
        return;
    }
    r = sLens.echo * 30.f;
    if (sLens.echo < ECHO_GROWS)
        Art_Spot(dl, cx, cy, r, r * 0.8f, 0x000006fc);
    else if (sLens.echo > ECHO_GROWS + ECHO_STAYS)
    {
        k = (f32)(sLens.echo - ECHO_GROWS - ECHO_STAYS) / ECHO_FADES;
        Art_Spot(dl, cx, cy, 320.f - k * 294.f, 260.f - k * 230.f, 0x00000600 | (u32)(k * 0xfc));
    }
    for (int i = 0; i < 3; ++i)
    {
        /* The ring itself, and two weaker ones after it */
        k = r - i * 34.f;
        if (k > 8.f && k < 420.f)
            Art_Ring(dl, cx, cy, k * 0.9f, 4.f - i, 0x90f0ff00 | (0xd0 >> i));
    }
    if (sLens.echo > ECHO_GROWS + ECHO_STAYS)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        /* Something answers */
        if (!Pack_LiveEnemy(a))
            continue;
        pos = a->world.pos;
        pos.y += Wild_Middle(a);
        if (!Pack_Project(play, &pos, &x, &y, &w) || (x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r * 0.7f)
            continue;
        k = Wild_Clamp(1.f - (sLens.echo - 6) / (f32)(ECHO_GROWS + ECHO_STAYS), 0.f, 1.f);
        Art_Glow(dl, x, y, 26.f, 0xff403000 | (u32)(k * 0xc0));
        Art_Ring(dl, x, y, 8.f + (sLens.echo % 14), 2.f, 0xff705000 | (u32)(k * 0xe0));
    }
}

/*
 * Cat in the Way
 */
static const u16 kCatButtons[] = { A_BUTTON, B_BUTTON, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS, Z_TRIG, R_TRIG };
static const char* const kCatIcons[] = { ART_A, ART_B, ART_CLEFT, ART_CDOWN, ART_CRIGHT, ART_Z, ART_R };

static void Lens_Cat(PlayState* play)
{
    if (!gChaosState.ctrl)
        return;
    sLens.catTime++;
    switch (sLens.cat)
    {
    case CAT_AWAY:
        if (sLens.catTime < 2 * FPS)
            return;
        sLens.catWay = Pack_Rand(2) ? 1 : -1;
        sLens.catX = sLens.catWay > 0 ? -90.f : 410.f;
        sLens.catStop = 110.f + Pack_Rand(100);
        sLens.cat = CAT_COMES;
        break;
    case CAT_COMES:
    case CAT_LEAVES:
        sLens.catX += sLens.catWay * 3.f;
        sLens.catStep += 0xb00;
        if (sLens.cat == CAT_LEAVES)
        {
            if (sLens.catX > -110.f && sLens.catX < 430.f)
                return;
            sLens.cat = CAT_AWAY;
        }
        else
        {
            if ((sLens.catStop - sLens.catX) * sLens.catWay > 0.f)
                return;
            sLens.cat = CAT_SIT;
            sLens.press = 0;
        }
        break;
    case CAT_SIT:
        if (sLens.press)
        {
            sLens.press--;
            if (sLens.press == CAT_PRESS / 2)
                PlaySound(SFX_CURSOR);
            if (sLens.press <= CAT_PRESS / 2 && sLens.press > CAT_PRESS / 2 - 3)
                Brawl_Press(Wild_Input(play), kCatButtons[sLens.button]);
        }
        else if (sLens.catTime % 34 == 20)
        {
            /* That one looks good */
            sLens.button = Pack_Rand(ARRAY_COUNT(kCatButtons));
            sLens.press = CAT_PRESS;
        }
        if (sLens.catTime < CAT_SITS || sLens.press)
            return;
        sLens.cat = CAT_LEAVES;
        break;
    }
    sLens.catTime = 0;
}

static void Lens_DrawCat(PlayState* play)
{
    MtxF f;
    f32 y;
    f32 lift;
    s16 swing;
    s16 tail;
    int way;

    if (sLens.cat == CAT_AWAY)
        return;
    way = sLens.catWay;
    y = LOW(238.f);
    tail = (s16)(Math_SinS((s16)(sLens.frames * 0x500)) * 0x900);
    K3_Begin(play, 0);
    if (sLens.cat != CAT_SIT)
    {
        /* Strolling by, tail up */
        y += fabsf(Math_SinS(sLens.catStep)) * -2.f;
        Wild_Glass(play, &f, sLens.catX, y, 40.f, 0, 1.35f);
        K3_ModelR(K3M_CAT_BODY, &f, 0.f, 0.f, 0.f, 0, 0, 0, way, 1.f, way, 0);
        for (int i = 0; i < 4; ++i)
        {
            swing = (s16)(Math_SinS((s16)(sLens.catStep + (i == 0 || i == 3 ? 0 : 0x8000))) * 0x1100);
            K3_ModelR(K3M_CAT_LIMB, &f, way * (i < 2 ? 24.f : -24.f), 34.f, i & 1 ? 7.f : -7.f, 0, 0, swing, 1.f, 1.f, 1.f, 0);
        }
        K3_ModelR(K3M_CAT_HEAD, &f, way * 38.f, 56.f + Math_SinS(sLens.catStep) * 1.5f, 0.f, 0, (s16)(way * 0x2c00), 0, 1.f, 1.f, 1.f, 0);
        K3_ModelR(K3M_CAT_TAIL, &f, way * -34.f, 48.f, 0.f, 0, 0, (s16)(way * 0x400 + tail / 2), way, 1.f, 1.f, 0);
        return;
    }
    Wild_Glass(play, &f, sLens.catX, y, 40.f, 0, 1.35f);
    K3_Model(K3M_CAT_SIT, &f, 0);
    K3_ModelR(K3M_CAT_HEAD, &f, 0.f, 66.f, 6.f, sLens.press ? 0x900 : 0, (s16)(Math_SinS((s16)(sLens.frames * 0x170)) * 0x1800 + (sLens.press ? 0x1000 : 0)), (s16)(tail / 3), 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_CAT_TAIL, &f, -17.f, 6.f, -8.f, 0, 0, (s16)(0x2800 + tail), -1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_CAT_LIMB, &f, -7.f, 34.f, 13.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    lift = sLens.press > CAT_PRESS / 2 ? (CAT_PRESS - sLens.press) / (f32)(CAT_PRESS / 2) : sLens.press / (f32)(CAT_PRESS / 2);
    K3_ModelR(K3M_CAT_LIMB, &f, 8.f, 34.f, 13.f, (s16)(-0x1200 * lift), 0, (s16)(lift * 0x2700), 1.f, 1.f, 1.f, 0);
}

static void Lens_CatButton(Gfx** dl)
{
    f32 x;
    f32 y;
    f32 down;

    if (sLens.cat != CAT_SIT || !sLens.press)
        return;
    x = sLens.catX + 56.f;
    y = LOW(214.f);
    down = sLens.press <= CAT_PRESS / 2 ? 3.f : 0.f;
    /* A little box, its button pushed down by the paw */
    Art_Oval(dl, x, y + 14.f, 18.f, 4.f, 0x00000070);
    Art_Board(dl, ART_STEEL, x - 16.f, y - 2.f, x + 16.f, y + 14.f, 0x787e90ff, 0x2c2e3aff, 0xd0d4e0ff);
    Art_Oval(dl, x, y, 12.f, 4.f, 0x14161cff);
    Art_Button(dl, kCatIcons[sLens.button], x, y - 7.f + down, 9.f, down > 0.f);
}

/*
 * Sword Cam
 */
static int Lens_SwordOut(Player* link)
{
    Gfx* dl;

    dl = NULL;
    return sLens.handSet && Gear_EmptyHand(link, &dl);
}

static void Lens_SwordView(PlayState* play, Player* link, View* view)
{
    Vec3f eye;
    Vec3f at;
    Vec3f dir;
    Vec3f head;
    s16 yaw;
    f32 len;
    int out;

    yaw = link->actor.shape.rot.y;
    head = link->actor.focus.pos;
    dir = Pack_Ahead(&head, yaw, 1.f, 0.f);
    dir = Wild_Norm(dir.x - head.x, 0.f, dir.z - head.z);
    out = Lens_SwordOut(link);
    if (out)
    {
        /* On its very tip, looking half where it points and half where he does */
        len = 4300.f;
        eye.x = sLens.hand.xx * len + sLens.hand.xy * 350.f + sLens.hand.xw;
        eye.y = sLens.hand.yx * len + sLens.hand.yy * 350.f + sLens.hand.yw;
        eye.z = sLens.hand.zx * len + sLens.hand.zy * 350.f + sLens.hand.zw;
        at = Wild_Norm(sLens.hand.xx, sLens.hand.yx, sLens.hand.zx);
        dir = Wild_Norm(dir.x * 0.62f + at.x * 0.5f, dir.y + at.y * 0.32f - 0.08f, dir.z * 0.62f + at.z * 0.5f);
    }
    else
    {
        /* In its sheath: over his shoulder */
        eye = Pack_Ahead(&head, yaw, -34.f, 13.f);
        eye.x += Math_CosS(yaw) * -13.f;
        eye.z -= Math_SinS(yaw) * -13.f;
        dir.y = -0.14f;
    }
    Pack_Camera(play, &head, &eye, 0);
    if (!sLens.eyeSet)
    {
        sLens.eye = eye;
        sLens.aim = dir;
        sLens.eyeSet = 1;
    }
    Lens_Toward(&sLens.eye, &eye, 0.6f);
    Lens_Toward(&sLens.aim, &dir, link->meleeWeaponState ? 0.6f : 0.3f);
    view->eye = sLens.eye;
    view->at.x = sLens.eye.x + sLens.aim.x * 100.f;
    view->at.y = sLens.eye.y + sLens.aim.y * 100.f;
    view->at.z = sLens.eye.z + sLens.aim.z * 100.f;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 74.f;
    if (out)
        Wild_ViewRoll(view, (s16)(Wild_Clamp(sLens.hand.yx * 100.f, -1.f, 1.f) * 0x900));
    Lens_OwnView(view);
}

/*
 * Wrong Hero
 */
typedef struct
{
    s16         id;
    u8          tall;           /* Where its top is, about: the cap goes there */
    const char* name;
}
HeroKind;

static const HeroKind kHeroes[] = {
    { ACTOR_OBJ_TSUBO, 25, "A POT" },
    { ACTOR_EN_ISHI, 13, "A ROCK" },
    { ACTOR_EN_KUSA, 22, "A BUSH" },
    { ACTOR_OBJ_KIBAKO, 22, "A BOX" },
    { ACTOR_OBJ_KIBAKO2, 62, "A BIG BOX" },
    { ACTOR_OBJ_BOMBIWA, 62, "A BOULDER" },
    { ACTOR_OBJ_HAMISHI, 62, "A BOULDER" },
    { ACTOR_EN_KANBAN, 44, "A SIGN" },
#if defined(GAME_MM)
    { ACTOR_OBJ_GRASS, 0, "SOME GRASS" },
    { ACTOR_EN_KUSA2, 24, "A BUSH" },
    { ACTOR_OBJ_TARU, 46, "A BARREL" },
#endif
    { ACTOR_EN_BOX, 34, "A CHEST" },
    { ACTOR_EN_WOOD02, 0, "A TREE" },
};

static const HeroKind* Lens_HeroKind(const Actor* a)
{
    for (int i = 0; i < (int)ARRAY_COUNT(kHeroes); ++i)
    {
        if (kHeroes[i].id == a->id)
            return &kHeroes[i];
    }
    return NULL;
}

static void Lens_HeroIs(PlayState* play, Actor* a, int cat, const Vec3f* at, const char* name)
{
    static char sText[40];

    sLens.hero = a;
    sLens.heroId = a ? a->id : 0;
    sLens.heroCat = cat;
    sLens.heroOwn = !a;
    sLens.heroAt = *at;
    sLens.heroYaw = Wild_Yaw(&GET_PLAYER(play)->actor.world.pos, at);
    Brawl_Copy(sText, "OUR HERO: ");
    Brawl_Cat(sText, name);
    Brawl_Banner(sText, 0xffd850ff, 50);
    PlaySound(NA_SE_SY_CORRECT_CHIME);
}

static void Lens_HeroPick(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_BG, ACTORCAT_CHEST, ACTORCAT_NPC, ACTORCAT_ENEMY };
    const HeroKind* kind;
    Actor* best;
    Vec3f spot;
    f32 low;
    f32 d;
    int cat;

    best = NULL;
    low = 1e9f;
    cat = 0;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            kind = Lens_HeroKind(a);
            if (!a->draw || !a->update || a == link->heldActor || (c < 3 && !kind))
                continue;
            d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (d > HERO_FAR || fabsf(a->world.pos.y - link->actor.world.pos.y) > 180.f)
                continue;
            /* Any will do, a near one rather than a far one, a thing rather than someone */
            d = d * Pack_RandF(0.5f, 1.5f) + (c < 3 ? 0.f : 5000.f);
            if (d >= low)
                continue;
            low = d;
            best = a;
            cat = kCats[c];
        }
    }
    if (best)
    {
        kind = Lens_HeroKind(best);
        Lens_HeroIs(play, best, cat, &best->world.pos, kind ? kind->name : "SOMEBODY ELSE");
    }
    else if (Pack_Spot(play, &link->actor.world.pos, 90.f, 200.f, &spot))
        Lens_HeroIs(play, NULL, 0, &spot, "THIS BOX");
}

static void Lens_Hero(PlayState* play, Player* link)
{
    Vec3f mid;
    int gone;

    if (sLens.heroWait)
    {
        if (!--sLens.heroWait)
            Lens_HeroPick(play, link);
        return;
    }
    if (!sLens.hero && !sLens.heroOwn)
    {
        sLens.heroWait = 10;
        return;
    }
    mid = sLens.heroAt;
    mid.y += 12.f;
    if (sLens.heroOwn)
        gone = Zany_Struck(play, link, &mid, 44.f);
    else
    {
        gone = !Pack_ActorOk(play, sLens.hero, sLens.heroCat) || sLens.hero->id != sLens.heroId || !sLens.hero->draw;
        if (!gone)
        {
            sLens.heroAt = sLens.hero->world.pos;
            /* A cut bush is still there, only shorter */
            gone = sLens.heroId == ACTOR_EN_KUSA && Zany_Struck(play, link, &mid, 40.f);
        }
    }
    if (Pack_DistXZ(&sLens.heroAt, &link->actor.world.pos) > HERO_FAR * 1.6f)
        gone = 1;
    if (!gone)
        return;
    if (sLens.heroOwn)
    {
        Wild_Shards(&mid, 12, 6.f, 0xb07840ff, 0x805028ff);
        PlaySound(NA_SE_EV_WOODBOX_BREAK);
    }
    /* A moment's silence, then somebody else gets the part */
    sLens.hero = NULL;
    sLens.heroOwn = 0;
    sLens.heroWait = FPS;
    Brawl_Banner("THE HERO IS NO MORE!", 0xff6050ff, 20);
    PlaySound(NA_SE_SY_OCARINA_ERROR);
}

static void Lens_HeroView(PlayState* play, Player* link, View* view)
{
    Vec3f at;
    Vec3f eye;
    f32 k;

    if (!sLens.hero && !sLens.heroOwn && !sLens.heroWait)
        return;
    /* Behind it, as if it were running along; whoever that is back there comes into it as he may */
    k = Pack_DistXZ(&sLens.heroAt, &link->actor.world.pos);
    if (k > 30.f)
        Math_ScaledStepToS(&sLens.heroYaw, Wild_Yaw(&link->actor.world.pos, &sLens.heroAt), 0x180);
    at = sLens.heroAt;
    at.y += 24.f;
    eye = Pack_Ahead(&at, (s16)(sLens.heroYaw + Math_SinS((s16)(sLens.frames * 0x90)) * 0x600), 125.f, 38.f);
    Pack_Camera(play, &at, &eye, 0);
    if (!sLens.eyeSet)
    {
        sLens.eye = eye;
        sLens.aim = at;
        sLens.eyeSet = 1;
    }
    Lens_Toward(&sLens.eye, &eye, 0.13f);
    Lens_Toward(&sLens.aim, &at, 0.16f);
    view->eye = sLens.eye;
    view->at = sLens.aim;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 56.f;
    Lens_OwnView(view);
}

static void Lens_DrawHero(PlayState* play)
{
    const HeroKind* kind;
    Vec3f pos;
    MtxF f;
    f32 tall;

    if (!sLens.hero && !sLens.heroOwn)
        return;
    pos = sLens.heroAt;
    tall = 31.f;
    K3_Begin(play, 0);
    if (sLens.heroOwn)
    {
        K3_Frame(&f, &pos, 0, 0x1800, 0, 3.f);
        K3_Model(K3M_CRATE, &f, 0);
    }
    else
    {
        kind = Lens_HeroKind(sLens.hero);
        tall = kind ? kind->tall : 0.f;
    }
    if (tall > 0.f)
    {
        /* It looks the part */
        pos.y += tall - 2.f;
        K3_Frame(&f, &pos, (s16)(-0x500 + Math_SinS((s16)(sLens.frames * 0x600)) * 0x100), (s16)(sLens.heroYaw + 0x8000), 0, tall > 50.f ? 2.4f : 1.5f);
        K3_Model(K3M_LINK_CAP, &f, 0x2c9040ff);
    }
    pos = sLens.heroAt;
    pos.y += tall + 30.f + Math_SinS((s16)(sLens.frames * 0x500)) * 3.f;
    K3_Frame(&f, &pos, 0, (s16)(sLens.frames * 0x500), 0, 0.5f);
    K3_Model(K3M_WISH_STAR, &f, 0xffd030ff);
}

/*
 * Fairy Cam
 */
/* Something worth a look: anyone, a chest, a pot, whatever moves */
static void Lens_FairyPick(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_NPC, ACTORCAT_CHEST, ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_DOOR, ACTORCAT_MISC };
    Actor* best;
    f32 low;
    f32 d;

    best = NULL;
    low = 1e9f;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || a == LINK_FAIRY(link))
                continue;
            d = Pack_Dist(&a->world.pos, &link->actor.world.pos);
            if (d < 70.f || d > 620.f || Pack_Dist(&a->world.pos, &sLens.thing) < 90.f)
                continue;
            d = Pack_RandF(0.f, 600.f) + c * 60.f;
            if (d < low)
            {
                low = d;
                best = a;
            }
        }
    }
    if (best)
    {
        sLens.thing = best->world.pos;
        sLens.thing.y += Wild_Clamp(best->focus.pos.y - best->world.pos.y, 8.f, 60.f);
        return;
    }
    /* Not even a pot: the grass is nice too */
    if (!Pack_Spot(play, &link->actor.world.pos, 120.f, 340.f, &sLens.thing))
        sLens.thing = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), 200.f, 20.f);
}

static void Lens_Fairy(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;
    sLens.circle += 0x120;
    if (sLens.look && --sLens.look)
        return;
    if (sLens.atHome)
    {
        sLens.atHome = 0;
        sLens.look = THING_FRAMES;
        Lens_FairyPick(play, link);
        PlaySound(0x6843);      /* "Look!" */
    }
    else
    {
        /* Oh, right, him */
        sLens.atHome = Pack_Rand(3) != 0;
        sLens.look = sLens.atHome ? HOME_FRAMES : THING_FRAMES;
        if (!sLens.atHome)
            Lens_FairyPick(play, link);
        PlaySound(NA_SE_SY_NAVY_CALL);
    }
}

static void Lens_FairyView(PlayState* play, Player* link, View* view)
{
    Vec3f goal;
    Vec3f at;
    f32 flit;

    if (sLens.atHome)
    {
        at = link->actor.focus.pos;
        goal = Pack_Ahead(&link->actor.world.pos, (s16)(link->actor.shape.rot.y + 0x8000), 120.f, 74.f);
    }
    else
    {
        at = sLens.thing;
        goal = Pack_Ahead(&at, (s16)(Wild_Yaw(&at, &link->actor.world.pos) + sLens.circle), 74.f, 24.f);
    }
    if (!sLens.eyeSet)
    {
        sLens.eye = view->eye;
        sLens.aim = view->at;
        sLens.eyeSet = 1;
    }
    Lens_Toward(&sLens.eye, &goal, 0.085f);
    Lens_Toward(&sLens.aim, &at, 0.13f);
    goal = sLens.eye;
    /* She never holds still */
    flit = Math_SinS((s16)(sLens.frames * 0x1300)) * 3.4f;
    goal.y += flit + Math_SinS((s16)(sLens.frames * 0x570)) * 7.f;
    goal.x += Math_SinS((s16)(sLens.frames * 0x430)) * 8.f;
    goal.z += Math_CosS((s16)(sLens.frames * 0x3b0)) * 8.f;
    Pack_Camera(play, &sLens.aim, &goal, 0);
    view->eye = goal;
    view->at = sLens.aim;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 72.f;
    Wild_ViewRoll(view, (s16)(Math_SinS((s16)(sLens.frames * 0x310)) * 0x600));
    Lens_OwnView(view);
}

/* Her own wings, at the edges of what she sees */
static void Lens_DrawFairy(PlayState* play)
{
    MtxF f;
    s16 flap;

    flap = (s16)(Math_SinS((s16)(sLens.frames * 0x5000)) * 0x1400);
    K3_Begin(play, 1);
    for (int side = -1; side <= 1; side += 2)
    {
        Wild_Glass(play, &f, 160.f + side * 172.f, 176.f, 30.f, 0, 7.f);
        K3_ModelR(K3M_FAIRY_WING, &f, 0.f, 0.f, 0.f, 0, (s16)(side * (0x2600 + flap)), (s16)(side * 0x2400), side, 1.f, 1.f, 0xd8f4ffb0);
    }
}

/*
 * Hand-Crank Lamp
 */
static void Lens_Lamp(Player* link)
{
    if (!gChaosState.ctrl)
        return;
    sLens.lamp -= 1.f / LAMP_FRAMES;
    if (gPackEv.rolled)
    {
        sLens.lamp += 0.42f;
        sLens.crankV = 0x1c00;
        PlaySound(NA_SE_EV_WINDMILL_LEVEL);
        PlaySound(NA_SE_SY_GAUGE_UP);
    }
    sLens.lamp = Wild_Clamp(sLens.lamp, 0.f, 1.f);
    sLens.crank += sLens.crankV;
    sLens.crankV -= sLens.crankV / 14;
}

static void Lens_LampDark(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 dark;
    f32 r;

    dark = Wild_Clamp((0.92f - sLens.lamp) * 1.5f, 0.f, 1.f);
    if (dark <= 0.f)
        return;
    pos = link->actor.world.pos;
    pos.y += 26.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        x = 160.f, y = 120.f;
    /* It flickers when little is left */
    r = 24.f + sLens.lamp * 250.f;
    if (sLens.lamp < 0.25f)
        r += Math_SinS((s16)(sLens.frames * 0x2b00)) * 5.f;
    Art_Dark(dl, x, y, r * 1.5f, r * 1.3f, 0x04020800 | (u32)(dark * 0xfa));
}

static void Lens_DrawLamp(PlayState* play)
{
    MtxF f;
    Vec3f at;

    K3_Begin(play, 0);
    Wild_Glass(play, &f, 38.f, 204.f, 40.f, 0, 1.f);
    K3_Model(K3M_CRANK_LAMP, &f, sLens.lamp > 0.04f ? 0xfff0a0ff : 0x504838ff);
    K3_ModelR(K3M_CRANK_ARM, &f, 15.f, 14.f, 0.f, sLens.crank, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_Begin(play, 1);
    at.x = f.xx * 0.f + f.xy * 21.f + f.xz * 6.f + f.xw;
    at.y = f.yy * 21.f + f.yz * 6.f + f.yw;
    at.z = f.zy * 21.f + f.zz * 6.f + f.zw;
    K3_Halo(&at, (30.f + sLens.lamp * 70.f) * Wild_Half(&play->view) * GLASS / 120.f, 0xffe08000 | (u32)(sLens.lamp * 0xd0));
}

/*
 * The hooks
 */
static int Lens_CanPick(PlayState* play, int effect)
{
    if (effect == CHAOS_ECHOLOCATION || effect == CHAOS_SWORD_CAM)
        return Brawl_SwordOnB();
    return 1;
}

static void Lens_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SLIDING_PUZZLE:
        for (int i = 0; i < TILES; ++i)
            sLens.with[i] = i;
        sLens.pick[0] = 4;
        sLens.pick[1] = 5;
        sLens.swapIn = SWAP_WARN + 10;
        sLens.shut = 0;
        sLens.gapX = Lens_TileX(4);
        sLens.gapY = Lens_TileY(4);
        Lens_ScratchNeeded();
        break;
    case CHAOS_MOSAIC:
        sLens.frames = 0;
        Lens_ScratchNeeded();
        break;
    case CHAOS_ECHOLOCATION:
        sLens.echo = 1;
        break;
    case CHAOS_CAT_IN_THE_WAY:
        sLens.cat = CAT_AWAY;
        sLens.catTime = FPS;
        break;
    case CHAOS_SWORD_CAM:
        sLens.eyeSet = 0;
        break;
    case CHAOS_WRONG_HERO:
        sLens.eyeSet = sLens.heroOwn = 0;
        sLens.hero = NULL;
        sLens.heroWait = 1;
        break;
    case CHAOS_FAIRY_CAM:
        sLens.eyeSet = 0;
        sLens.atHome = 1;
        sLens.look = 6;
        break;
    case CHAOS_HAND_CRANK_LAMP:
        sLens.lamp = 0.8f;
        sLens.crankV = 0;
        break;
    }
}

/* The buffer goes once the last picture that reads it is out */
static int Lens_Busy(void)
{
    return sLens.scratch != NULL;
}

static void Lens_NewScene(void)
{
    sLens.view.set = 0;
    sLens.handSet = sLens.eyeSet = sLens.heroOwn = 0;
    sLens.hero = NULL;
    sLens.heroWait = FPS;
    sLens.atHome = 1;
    sLens.look = FPS;
}

static void Lens_Update(PlayState* play, Player* link)
{
    sLens.frames++;
    if (sLens.scratch && !Lens_On(CHAOS_SLIDING_PUZZLE) && !Lens_On(CHAOS_MOSAIC) && ++sLens.freeIn > 4)
    {
        free(sLens.scratch);
        sLens.scratch = NULL;
    }
    if (Lens_On(CHAOS_SLIDING_PUZZLE))
        Lens_Puzzle();
    if (Lens_On(CHAOS_MOSAIC))
        Lens_Mosaic();
    if (Lens_On(CHAOS_ECHOLOCATION))
        Lens_Echo(play, link);
    if (Lens_On(CHAOS_CAT_IN_THE_WAY))
        Lens_Cat(play);
    if (Lens_On(CHAOS_WRONG_HERO))
        Lens_Hero(play, link);
    if (Lens_On(CHAOS_FAIRY_CAM))
        Lens_Fairy(play, link);
    if (Lens_On(CHAOS_HAND_CRANK_LAMP))
        Lens_Lamp(link);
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
    if (Lens_On(CHAOS_SWORD_CAM))
        Lens_SwordView(play, link, view);
    if (Lens_On(CHAOS_WRONG_HERO))
        Lens_HeroView(play, link, view);
    if (Lens_On(CHAOS_FAIRY_CAM))
        Lens_FairyView(play, link, view);
    Wild_ViewEnd(&sLens.view, view);
}

static void Lens_PreDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_ECHOLOCATION) && Lens_EchoShows())
        Pack_Mono(0x70d8ffff, 50);
    /* She doesn't see herself */
    if (Lens_On(CHAOS_FAIRY_CAM) && LINK_FAIRY(link) && LINK_FAIRY(link)->draw)
        Wild_Swap(&sLens.swaps, LINK_FAIRY(link), Wild_NoDraw);
}

static void Lens_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sLens.swaps);
}

static void Lens_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (limbIndex != LIMB_L_HAND)
        return;
    K3_LimbFrame(&sLens.hand, pos, rot);
    sLens.handSet = 1;
}

static void Lens_DrawWorld(PlayState* play)
{
    if (!gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_WRONG_HERO))
        Lens_DrawHero(play);
    if (Lens_On(CHAOS_FAIRY_CAM))
        Lens_DrawFairy(play);
    if (Lens_On(CHAOS_HAND_CRANK_LAMP))
        Lens_DrawLamp(play);
    if (Lens_On(CHAOS_CAT_IN_THE_WAY))
        Lens_DrawCat(play);
}

static void Lens_DrawUnder(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_MOSAIC))
        Lens_DrawMosaic(dl);
    if (Lens_On(CHAOS_SLIDING_PUZZLE))
        Lens_DrawPuzzle(dl);
    if (Lens_On(CHAOS_ECHOLOCATION))
        Lens_DrawEcho(play, link, dl);
    if (Lens_On(CHAOS_HAND_CRANK_LAMP))
        Lens_LampDark(play, link, dl);
    if (Lens_On(CHAOS_CAT_IN_THE_WAY))
        Lens_CatButton(dl);
}

const ChaosPart kZanyLens = {
    .canPick    = Lens_CanPick,
    .start      = Lens_Start,
    .busy       = Lens_Busy,
    .update     = Lens_Update,
    .newScene   = Lens_NewScene,
    .view       = Lens_View,
    .preDraw    = Lens_PreDraw,
    .postDraw   = Lens_PostDraw,
    .limb       = Lens_Limb,
    .drawWorld  = Lens_DrawWorld,
    .drawUnder  = Lens_DrawUnder,
};
