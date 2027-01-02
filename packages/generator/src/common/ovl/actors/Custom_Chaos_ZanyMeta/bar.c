/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): the
 * effects about chaos itself that draw something of their own or live in the
 * world. The Bar Bites Back, all of it; what Dam Break holds back and what
 * Chaos Forecast foresees (what they do is in the module: Chaos_Next in
 * Custom_Chaos/chaos.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"

#define PIECES          13              /* The snake: its pieces behind the head, */
#define PIECE           11.5f           /* and how long one is */
#define REAR_FRAMES     20
#define LUNGE_FRAMES    13
#define AWAY_FRAMES     (2 * FPS)
#define HURT_FRAMES     (FPS + 10)
#define SFX_HISS        NA_SE_EN_STALWALL_ROLL
#define PLATE           11.f            /* The boards: a line */

enum { SNAKE_FALL, SNAKE_CHASE, SNAKE_REAR, SNAKE_LUNGE, SNAKE_AWAY, SNAKE_HURT };

static struct
{
    u16     frames;
    /* The Bar Bites Back */
    u8      set;
    u8      state;
    u8      left;
    u8      bitten;             /* This lunge already */
    f32     high;               /* The head, over the ground */
    f32     fall;
    f32     jaw;
    s16     yaw;
    s16     pitch;
    s16     wave;
    Vec3f   body[PIECES + 1];   /* The head, then the rest */
    /* Dam Break */
    u8      stacked;            /* How many were there last frame */
    u8      bump;
}
sBar;

/* How full the bar is */
static f32 Bar_Fill(void)
{
    f32 fill;

    fill = (f32)gChaosState.timer / ((u32)gChaosState.config.interval * FPS * 2 + 1);
    return fill > 1.f ? 1.f : fill;
}

/* A quarter more or less in it */
static void Bar_Feed(int more)
{
    u32 part;

    part = (u32)gChaosState.config.interval * FPS / 2;
    if (more)
        gChaosState.timer += part;
    else
        gChaosState.timer -= gChaosState.timer < part ? gChaosState.timer : part;
    gChaosState.fed = FPS;
}

/*
 * The Bar Bites Back
 */
static void Bar_SnakeState(int state, int frames)
{
    sBar.state = state;
    sBar.left = frames;
}

static void Bar_Drop(PlayState* play, Player* link)
{
    Vec3f at;

    if (!Pack_Spot(play, &link->actor.world.pos, 110.f, 220.f, &at))
        at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 60.f, 0.f);
    sBar.yaw = Wild_Yaw(&at, &link->actor.world.pos) + 0x4000;
    for (int i = 0; i <= PIECES; ++i)
        sBar.body[i] = Pack_Ahead(&at, sBar.yaw + 0x8000, (i - PIECES / 2) * PIECE, 0.f);
    sBar.high = 0.f;
    sBar.fall = 330.f;
    sBar.jaw = 0.f;
    sBar.pitch = 0;
    sBar.set = 1;
    Bar_SnakeState(SNAKE_FALL, 0);
    PlaySound(SFX_SWING);
}

/* The head goes on, the rest follows */
static void Bar_Slither(PlayState* play, f32 speed)
{
    Vec3f next;
    Vec3f* p;
    f32 y;
    f32 d;

    sBar.wave += (s16)(speed * 0x380);
    next = Pack_Ahead(&sBar.body[0], sBar.yaw + (s16)(Math_SinS(sBar.wave) * 0x2600), speed, 0.f);
    y = Pack_FloorAt(play, &next, 45.f);
    if (Pack_Blocked(play, &sBar.body[0], &next) || y > sBar.body[0].y + 45.f || y < sBar.body[0].y - 120.f)
        sBar.yaw += 0x1400;
    else
    {
        next.y = sBar.body[0].y + Wild_Clamp(y - sBar.body[0].y, -9.f, 9.f);
        sBar.body[0] = next;
    }
    for (int i = 1; i <= PIECES; ++i)
    {
        p = &sBar.body[i];
        d = Pack_Dist(p, p - 1);
        if (d <= PIECE)
            continue;
        d = (d - PIECE) / d;
        p->x += (p[-1].x - p->x) * d;
        p->y += (p[-1].y - p->y) * d;
        p->z += (p[-1].z - p->z) * d;
    }
}

static void Bar_Snake(PlayState* play, Player* link)
{
    const Vec3f* at;
    Vec3f head;
    f32 d;
    f32 high;
    s16 yaw;

    at = &link->actor.world.pos;
    if (!sBar.set || Pack_DistXZ(&sBar.body[0], at) > 1000.f)
    {
        if (gChaosState.ctrl && Pack_Standing(link))
            Bar_Drop(play, link);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    if (sBar.left)
        sBar.left--;
    yaw = Wild_Yaw(&sBar.body[0], at);
    d = Pack_DistXZ(&sBar.body[0], at);
    high = 0.f;
    switch (sBar.state)
    {
    case SNAKE_FALL:
        /* Off the top of the screen, onto the ground with a clang */
        sBar.wave += 0x400;
        sBar.fall -= 16.f + (330.f - sBar.fall) * 0.08f;
        if (sBar.fall > 0.f)
            return;
        sBar.fall = 0.f;
        Bar_SnakeState(SNAKE_AWAY, FPS);
        PlaySound(SFX_HAMMER);
        PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
        Pack_Quake(play, 5, 10);
        for (int i = 0; i <= PIECES; i += 3)
            Pack_Burst(&sBar.body[i], PART_SMOKE, 3, 3.f, 0xc8c0b0c0);
        return;
    case SNAKE_CHASE:
        Math_ScaledStepToS(&sBar.yaw, yaw, 0x500);
        Bar_Slither(play, 6.f);
        if (sBar.frames % 9 == 0)
            PlaySound(SFX_HISS);
        if (d < 95.f && fabsf(at->y - sBar.body[0].y) < 60.f)
        {
            Bar_SnakeState(SNAKE_REAR, REAR_FRAMES);
            PlaySound(NA_SE_EN_BUBLE_LAUGH);
        }
        break;
    case SNAKE_REAR:
        /* Up, and swaying: about to strike */
        high = 34.f;
        Math_ScaledStepToS(&sBar.yaw, yaw, 0xa00);
        if (sBar.left)
            break;
        Bar_SnakeState(SNAKE_LUNGE, LUNGE_FRAMES);
        sBar.yaw = yaw;
        sBar.bitten = 0;
        PlaySound(SFX_SWING);
        break;
    case SNAKE_LUNGE:
        high = 16.f;
        sBar.wave = 0;
        Bar_Slither(play, 13.f);
        if (!sBar.bitten && d < 26.f && fabsf(at->y - sBar.body[0].y) < 45.f && link->invincibilityTimer == 0)
        {
            sBar.bitten = 1;
            Bar_Feed(1);
            Pack_Hurt(play, link, HALF_HEART, 0);
            ChaosBase_Fling(sBar.yaw, 9.f, 7);
            Pack_Note(play, "CHOMP!", 0xd080ffff);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 12, 5.f, 0xc070ffff);
            PlaySound(NA_SE_EN_BUBLE_BITE);
            PlaySound(NA_SE_SY_WARNING_COUNT_E);
        }
        if (!sBar.left)
            Bar_SnakeState(SNAKE_AWAY, AWAY_FRAMES);
        break;
    case SNAKE_AWAY:
        Math_ScaledStepToS(&sBar.yaw, yaw + 0x8000 + (s16)(Math_SinS((s16)(sBar.frames * 0x180)) * 0x3000), 0x700);
        Bar_Slither(play, 5.f);
        if (!sBar.left)
            Bar_SnakeState(SNAKE_CHASE, 0);
        break;
    case SNAKE_HURT:
        Bar_Slither(play, 2.f);
        if (!sBar.left)
            Bar_SnakeState(SNAKE_AWAY, AWAY_FRAMES);
        break;
    }
    sBar.high += (high - sBar.high) * 0.3f;
    sBar.jaw += ((sBar.state == SNAKE_REAR || (sBar.state == SNAKE_LUNGE && !sBar.bitten) ? 1.f : 0.f) - sBar.jaw) * 0.4f;
    /* A hit anywhere on it knocks some out of it */
    if (sBar.state == SNAKE_HURT)
        return;
    for (int i = 0; i <= PIECES; i += 2)
    {
        head = sBar.body[i];
        head.y += i ? 6.f : 6.f + sBar.high;
        if (!Zany_Struck(play, link, &head, i ? 46.f : 62.f))
            continue;
        Bar_Feed(0);
        Bar_SnakeState(SNAKE_HURT, HURT_FRAMES);
        sBar.yaw = yaw + 0x8000;
        Pack_FloatText(&head, "-25%", 0x80ff90ff, 1);
        Pack_Burst(&head, PART_STAR, 14, 6.f, 0xc070ffff);
        Pack_Burst(&head, PART_CONFETTI, 10, 5.f, 0xffd860ff);
        Brawl_HitMark(play, HITMARK_METAL, &head);
        PlaySound(SFX_HAMMER);
        PlaySound(NA_SE_EN_TEKU_DEAD);
        break;
    }
}

/* How high each piece is held: the front of it comes up with the head */
static f32 Bar_PieceHigh(int i)
{
    f32 k;

    k = 1.f - i / 4.5f;
    return k > 0.f ? sBar.high * k * (2.f - k) : 0.f;
}

static void Bar_DrawSnake(PlayState* play)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    f32 fill;
    f32 d;
    f32 sway;
    s16 yaw;
    s16 pitch;
    u32 color;

    fill = Bar_Fill();
    K3_Begin(play, 0);
    for (int i = PIECES; i >= 1; --i)
    {
        a = sBar.body[i];
        b = sBar.body[i - 1];
        a.y += 5.f + Bar_PieceHigh(i) + sBar.fall;
        b.y += 5.f + Bar_PieceHigh(i - 1) + sBar.fall;
        d = Pack_DistXZ(&a, &b);
        yaw = d > 0.5f ? Wild_Yaw(&a, &b) : sBar.yaw;
        pitch = -Wild_Way(b.y - a.y, d);
        /* Full from its tail to its head: a piece of the bar each */
        color = i > (int)((1.f - fill) * PIECES + 0.5f) ? Art_Shade(0xa850ffff, 0.15f + 0.25f * Math_SinS((s16)(sBar.frames * 0xa00 + i * 0x1800))) : 0x2c2440ff;
        if (sBar.state == SNAKE_HURT && (sBar.left & 4))
            color = 0xffffffff;
        K3_Frame(&f, &a, pitch, yaw, 0, i == PIECES ? 0.62f : i == PIECES - 1 ? 0.8f : 0.94f);
        K3_Model(i == PIECES ? K3M_BAR_TAIL : K3M_BAR_PIECE, &f, color);
    }
    a = sBar.body[0];
    a.y += 6.f + sBar.high + sBar.fall;
    sway = sBar.state == SNAKE_REAR ? Math_SinS((s16)(sBar.frames * 0x1000)) : 0.f;
    a.x += sway * 4.f * Math_CosS(sBar.yaw);
    a.z -= sway * 4.f * Math_SinS(sBar.yaw);
    K3_Frame(&f, &a, (s16)(sBar.jaw * -0x500), sBar.yaw, (s16)(sway * 0x600), 1.f);
    K3_Model(K3M_BAR_HEAD, &f, 0xffffffff);
    K3_ModelR(K3M_BAR_JAW, &f, 0.f, -1.5f, 1.f, (s16)(sBar.jaw * 0x2000 + 0x100), 0, 0, 1.f, 1.f, 1.f, 0xffffffff);
    K3_Begin(play, 1);
    if (fill > 0.05f)
    {
        a = sBar.body[PIECES / 2];
        a.y += 8.f + sBar.fall;
        K3_Halo(&a, 60.f + 60.f * fill, 0xa850ff50);
    }
    if (sBar.fall > 0.f)
    {
        for (int i = 1; i < PIECES; i += 2)
            Zany_Shadow(&sBar.body[i], 26.f - sBar.fall * 0.04f, 0x60);
    }
}

/*
 * Dam Break's stack, and Chaos Forecast's three: plates like the list's, at
 * the right, under the C buttons
 */
static void Bar_Plate(Gfx** dl, int effect, f32 right, f32 y, u32 accent)
{
    const char* name;
    f32 left;

    name = Chaos_Name(effect);
    left = right - 14.f - Art_TextWidth(name, 10.f);
    Art_Panel(dl, left - 5.f, y, right - 4.f, y + PLATE - 0.5f, 0x2c2446e0, 0x0a0714e8, (accent & 0xffffff00) | 0x90);
    Art_Text(dl, left, y + 0.5f, name, 0xffffffff, 10.f, ART_SHADOW);
    Chaos_Coin(dl, name, right - 5.f, y + 5.2f, 5.6f, accent);
}

#define BALL_X  251.f

static void Bar_DrawForecast(PlayState* play, Gfx** dl)
{
    f32 y;

    /* A crystal ball that shows them (beside the D-pad's items) */
    y = 74.f;
    Art_Glow(dl, BALL_X, y + 1.f, 17.f, 0x80c0ff60 + (u32)(24.f * Math_SinS((s16)(sBar.frames * 0x500))));
    Art_Taper(dl, BALL_X, y + 5.f, 4.f, 7.f, 6.f, 0.f, 0xffd870ff, 0x805010ff);
    Art_Badge(dl, ART_BALL, BALL_X, y, 7.6f, 0x70b0ffff);
    Art_Icon(dl, ART_SMOKE, BALL_X + Math_SinS((s16)(sBar.frames * 0x300)) * 1.5f, y + 1.f, 5.f, 0xe0e8ffa0);
    Art_Oval(dl, BALL_X - 2.2f, y - 3.f, 1.9f, 1.2f, 0xffffffd0);
    Art_Text(dl, BALL_X - 11.f - Art_TextWidth("Coming up", 11.f), y - 5.f, "Coming up", 0xa8d8ffff, 11.f, ART_TITLE);
    y += 13.f;
    for (int i = 0; i < gChaosState.aheads; ++i, y += PLATE)
        Bar_Plate(dl, gChaosState.ahead[i], BALL_X + 11.f, y, i ? 0x5080c0ff : 0xffd040ff);
}

static void Bar_DrawDam(PlayState* play, Gfx** dl)
{
    static const ArtPiece kPlanks[] = {
        { ART_PANEL, 0, 0, 98, 9, { 0xc08848ff, 0x70441cff, 0x3c2008ff } },
        { ART_PANEL, 2, 9, 96, 18, { 0xa87038ff, 0x643a16ff, 0x3c2008ff } },
        { ART_PANEL, 0, 18, 98, 27, { 0xb47c40ff, 0x5c3412ff, 0x3c2008ff } },
        { ART_SOFT + ART_WOOD, 2, 1, 96, 26, { 0x20080080 } },
        { ART_PANEL, 10, -4, 16, 30, { 0xb0b4c4ff, 0x50505cff, 0x202028ff } },
        { ART_PANEL, 82, -4, 88, 30, { 0xb0b4c4ff, 0x50505cff, 0x202028ff } },
        { ART_SHADED + ART_BALL, 13, 5, 2, 2, { 0xe0e4f0ff } },
        { ART_SHADED + ART_BALL, 13, 22, 2, 2, { 0xe0e4f0ff } },
        { ART_SHADED + ART_BALL, 85, 5, 2, 2, { 0xe0e4f0ff } },
        { ART_SHADED + ART_BALL, 85, 22, 2, 2, { 0xe0e4f0ff } },
    };
    f32 top;
    f32 y;
    f32 x;
    f32 k;
    int n;

    n = gChaosState.aheads;
    if (n != sBar.stacked)
    {
        if (n > sBar.stacked)
            sBar.bump = 10;
        sBar.stacked = n;
    }
    if (sBar.bump)
        sBar.bump--;
    k = sBar.bump * sBar.bump * 0.04f;
    /* The water, higher with each, and what floats in it */
    y = 131.f;
    top = y - 8.f - n * PLATE - k;
    Art_Gradient(dl, 216.f, top, 318.f, y, 0x60b8f0a0, 0x103880d0);
    for (int i = 0; i < 9; ++i)
        Art_Oval(dl, 221.f + i * 11.6f, top + Math_SinS((s16)(sBar.frames * 0x500 + i * 0x2400)) * 1.4f, 6.4f, 2.f, 0xc8ecffc0);
    for (int i = 0; i < 5; ++i)
    {
        x = 224.f + ((i * 37 + sBar.frames / 9) % 88);
        Art_Icon(dl, ART_BUBBLE, x, y - ((sBar.frames + i * 23) % 40) * (y - top) / 40.f, 2.4f, 0xffffff90);
    }
    for (int i = 0; i < n; ++i)
        Bar_Plate(dl, gChaosState.ahead[i], 314.f, y - 6.f - (i + 1) * PLATE - (i == n - 1 ? k * 2.f : 0.f), 0x50b0ffff);
    /* The dam: it bulges and leaks the more it holds */
    x = 218.f + (n > 4 ? Pack_RandF(-0.3f, 0.3f) * (n - 4) : 0.f);
    Art_Pieces(dl, kPlanks, ARRAY_COUNT(kPlanks), x, y - 2.f, 1.f);
    for (int i = 0; i < n && i < 5; ++i)
    {
        x = 236.f + (i * 29) % 62;
        k = y + 4.f + (i * 7) % 16;
        Art_Line(dl, x - 4.f, k - 4.f, x, k, 1.f, 0x201008ff);
        Art_Line(dl, x, k, x + 3.f, k + 5.f, 1.f, 0x201008ff);
        for (int j = 0; j < 4; ++j)
            Art_Circle(dl, x + j * 1.8f, k + j * j * 1.7f + (sBar.frames & 3) * 0.8f, 1.5f, 0x90d8ffd0);
    }
}

static int Bar_CanPick(PlayState* play, int effect)
{
    return 1;
}

static void Bar_Start(PlayState* play, int effect)
{
    if (effect == CHAOS_BAR_BITES_BACK)
        sBar.set = 0;
    else if (effect == CHAOS_DAM_BREAK)
        sBar.stacked = sBar.bump = 0;
}

static void Bar_End(PlayState* play, int effect)
{
    /* Back into the bar with what it still has */
    if (effect == CHAOS_BAR_BITES_BACK && sBar.set)
    {
        for (int i = 0; i <= PIECES; ++i)
            Pack_Burst(&sBar.body[i], PART_STAR, 3, 4.f, 0xc070ffff);
        PlaySound(SFX_BOX);
        sBar.set = 0;
    }
}

static void Bar_NewScene(void)
{
    sBar.set = 0;
}

static void Bar_Update(PlayState* play, Player* link)
{
    sBar.frames++;
    if (Pack_Running(CHAOS_BAR_BITES_BACK))
        Bar_Snake(play, link);
}

static int Bar_WantsLink(void)
{
    return Pack_Running(CHAOS_BAR_BITES_BACK);
}

static void Bar_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_BAR_BITES_BACK) && sBar.set)
        Bar_DrawSnake(play);
}

static void Bar_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_CHAOS_FORECAST))
        Bar_DrawForecast(play, dl);
    if (Pack_Running(CHAOS_DAM_BREAK))
        Bar_DrawDam(play, dl);
}

const ChaosPart kZanyMeta = {
    .canPick    = Bar_CanPick,
    .start      = Bar_Start,
    .end        = Bar_End,
    .update     = Bar_Update,
    .newScene   = Bar_NewScene,
    .drawHud    = Bar_DrawHud,
    .wantsLink  = Bar_WantsLink,
    .drawWorld  = Bar_DrawWorld,
};
