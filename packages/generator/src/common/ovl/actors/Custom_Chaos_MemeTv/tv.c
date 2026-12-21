/*
 * Fork: Chaos Mode's effect pack "Meme" (see meme_local.h): the picture, the
 * HUD and the camera. Heartbeat, Comic Book, Digital Rain, Camcorder,
 * Shrinking Screen, Giant HUD, Speeding Ticket, Commercial Break, Motion
 * Blur, Over the Shoulder, Jump Cuts, Flashlight, News Ticker and
 * Game Boy.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Meme/meme_local.h"
#include <combo/draw.h>

#define MAX_BURSTS      6
#define BURST_LIFE      24
#define RAIN_DROPS      10
#define RAIN_LEN        7
#define SPEED_LIMIT     35
#define SPEED_SCALE     8.f
#define TICKET_EVERY    (2 * FPS)
#define TICKET_SHOW     (3 * FPS / 2)
#define AD_INTRO        30
#define AD_MAIN         (AD_INTRO + 120)
#define AD_END          (AD_MAIN + 20)
#define CUT_EVERY       (2 * FPS)
#define NEWS_QUEUE      4
#define NEWS_SPEED      2
#define NEWS_LEFT       74
#define NEWS_Y          216
#define SHRINK_MIN      0.4f
#define BLUR_ALPHA      180

/* The Game Boy's screen: 160 by 144, like the real one */
#define GB_X0           80
#define GB_Y0           22
#define GB_X1           240
#define GB_Y1           166

typedef struct
{
    Vec3f   pos;
    u8      life;
    u8      word;
}
TvBurst;

typedef struct
{
    s16     x;
    f32     y;          /* The head's top */
    f32     speed;
    char    chars[RAIN_LEN];
}
TvDrop;

/* Commercial Break's products */
enum
{
    SHAPE_BOTTLE,
    SHAPE_NUT,
    SHAPE_ROCK,
    SHAPE_MASK,
    SHAPE_BOMB,
    SHAPE_SHIELD,
    SHAPE_BEAN,
};

typedef struct
{
    const char* name;
    const char* line1;
    const char* line2;
    const char* price;
    u32         bg;
    u32         fg;
    u8          shape;
}
TvAd;

static const TvAd kAds[] = {
    { "LON LON MILK",       "Fresh from the ranch!",      "Now with 20% more cow.",       "30 RUPEES",  0x80c8f0ff, 0x102060ff, SHAPE_BOTTLE },
    { "DEKU NUTS",          "Blind your enemies!",        "Also a healthy snack.",        "15 RUPEES",  0x60a040ff, 0xffffffff, SHAPE_NUT },
    { "GORON ROCK SIRLOIN", "The rock that rocks!",       "Not for Hylian teeth.",        "PRICELESS",  0xa06040ff, 0xffe0a0ff, SHAPE_ROCK },
    { "KEATON MASK",        "Be the fox you want to be.", "Kids love it!",                "HAPPY DEAL", 0xf0d060ff, 0x603010ff, SHAPE_MASK },
    { "BOMBCHU BOWLING",    "Strike! Boom! Fun!",         "Bring the whole family.",      "1 PLAY 30R", 0x402060ff, 0xffd040ff, SHAPE_BOMB },
    { "HYLIAN SHIELD",      "Blocks everything!*",        "*Not everything.",             "80 RUPEES",  0x2040a0ff, 0xffffffff, SHAPE_SHIELD },
    { "MAGIC BEANS",        "Grow your own platforms!",   "Price goes up every time.",    "10 RUPEES",  0x40c080ff, 0x103010ff, SHAPE_BEAN },
    { "CHATEAU ROMANI",     "Drink it and see things!",   "Adults only.",                 "200 RUPEES", 0x803060ff, 0xfff0f0ff, SHAPE_BOTTLE },
};

/* Comic Book's words */
static const char* const kBurstWords[] = {
    "POW!", "BAM!", "WHAM!", "BIFF!", "SMACK!", "THWACK!", "KRAK!",
    "OUCH!", "OOF!", "ZAP!", "BONK!",
    "KA-POW!",
};

#define WORD_GIVEN      0
#define WORD_GIVEN_N    7
#define WORD_TAKEN      7
#define WORD_TAKEN_N    4
#define WORD_KILL       11

/* News Ticker's headlines: about what Link does, and the rest of the news */
enum
{
    NEWS_HIT,
    NEWS_WALL,
    NEWS_KILL,
    NEWS_RUPEES,
    NEWS_ROOM,
    NEWS_TALK,
    NEWS_JUMP,
    NEWS_WHIFF,
    NEWS_FALL,
    NEWS_LOW,
    NEWS_ROLL,
    NEWS_EVENTS,
};

static const char* const kNewsEvents[NEWS_EVENTS] = {
    "LOCAL HERO TAKES A BEATING, SAYS HE IS FINE",
    "LOCAL HERO ROLLS INTO WALL",
    "MONSTER DEFEATED, FAMILY DEVASTATED",
    "LOCAL BOY FINDS MONEY ON THE GROUND AGAIN",
    "HERO WALKS INTO ROOM, RESIDENTS ALARMED",
    "MAN TALKS TO STRANGER, MORE AT 11",
    "HERO JUMPS. EXPERTS BAFFLED",
    "YOUTH SWINGS SWORD AT NOTHING, AGAIN",
    "HERO FALLS, BLAMES GRAVITY",
    "SOURCES: HERO 'NOT DOING GREAT'",
    "HERO ROLLS EVERYWHERE, REFUSES TO WALK",
};

static const char* const kNewsFiller[] = {
    "CUCCO ATTACKS ON THE RISE",
    "GORON ROCK PRICES SOAR",
    "SKULLTULA SIGHTINGS UP 300%",
    "MAN IN GREEN TIGHTS STILL AT LARGE",
    "POT BREAKING EPIDEMIC SWEEPS THE LAND",
    "KING ZORA MOVES ONE INCH, CROWD GOES WILD",
    "GANONDORF DENIES EVERYTHING",
    "MOON 'LOOKING BIGGER LATELY', SAY LOCALS",
    "SHOPKEEPERS REPORT RECORD SALES OF BOMBS",
    "FAIRY SAYS 'HEY, LISTEN' 4,000 TIMES TODAY",
};

#define NEWS_FILLER     0x80

static struct
{
    /* Heartbeat */
    u8          beat;
    u8          beatLen;
    f32         pulse;
    /* Comic Book */
    TvBurst     bursts[MAX_BURSTS];
    u8          burstNext;
    /* Digital Rain */
    TvDrop      drops[RAIN_DROPS];
    u8          rainSet;
    /* Speeding Ticket */
    u16         overFrames;
    u8          ticketShow;
    u8          speed;
    /* Commercial Break */
    u16         adStep;
    u8          ad;
    /* Over the Shoulder */
    s16         shoulderYaw;
    /* Jump Cuts */
    Vec3f       cutEye;
    u8          cutLeft;
    u8          cutSet;
    u8          cutClose;
    /* Flashlight */
    f32         lightX;
    f32         lightY;
    u8          lightSet;
    /* News Ticker */
    s16         newsX;
    u8          news;
    u8          newsQueue[NEWS_QUEUE];
    u8          newsCount;
    u8          newsWall;
    u8          rolls;
    /* Shrinking Screen and Game Boy: the picture's box this frame */
    u8          portOn;
    s16         port[4];
}
sTv;

/*
 * What the effects share
 */
static f32 Tv_Progress(int effect)
{
    ChaosSlot* slot;

    slot = Pack_Slot(effect);
    if (!slot || !slot->total)
        return 0.f;
    if (slot->age >= slot->total)
        return 1.f;
    return (f32)slot->age / slot->total;
}

static void Tv_HideHud(PlayState* play)
{
    InterfaceContext* ifc;

    ifc = &play->interfaceCtx;
    ifc->aAlpha = 0;
    ifc->bAlpha = 0;
    ifc->cLeftAlpha = 0;
    ifc->cDownAlpha = 0;
    ifc->cRightAlpha = 0;
    ifc->healthAlpha = 0;
    ifc->magicAlpha = 0;
    ifc->minimapAlpha = 0;
    ifc->startAlpha = 0;
}

/* The camera pulled in front of the walls between it and what it looks at */
static void Tv_Clip(PlayState* play, const Vec3f* at, Vec3f* eye)
{
    CollisionPoly* poly;
    Vec3f hit;
    s32 bgId;
    f32 d;

    if (!BgCheck_EntityLineTest1(&play->colCtx, (Vec3f*)at, eye, &hit, &poly, 1, 1, 1, 1, &bgId))
        return;
    d = Math_Vec3f_DistXYZ((Vec3f*)at, &hit);
    if (d < 20.f)
    {
        *eye = hit;
        return;
    }
    eye->x = at->x + (hit.x - at->x) * (d - 10.f) / d;
    eye->y = at->y + (hit.y - at->y) * (d - 10.f) / d;
    eye->z = at->z + (hit.z - at->z) * (d - 10.f) / d;
}

/* Text set up for drawing letters one by one (FontCustom_DrawChar) */
static void Tv_Letters(Gfx** dl, u32 rgba)
{
    Pack_Text(dl, 0, 0, "", rgba);
}

static void Tv_Frame(Gfx** dl, int x0, int y0, int x1, int y1, int t, u32 rgba)
{
    Pack_Rect(dl, x0, y0, x1, y0 + t, rgba);
    Pack_Rect(dl, x0, y1 - t, x1, y1, rgba);
    Pack_Rect(dl, x0, y0 + t, x0 + t, y1 - t, rgba);
    Pack_Rect(dl, x1 - t, y0 + t, x1, y1 - t, rgba);
}

static u8 Tv_ButtonItem(int button)
{
#if defined(GAME_OOT)
    return gSave.info.equips.buttonItems[button];
#else
    return gSave.info.itemEquips.buttonItems[button ? 0 : CUR_FORM][button];   /* B is the form's own, the C buttons the human's */
#endif
}

/*
 * Heartbeat
 */
static const u8 kBeatPulse[8] = { 100, 70, 35, 10, 0, 60, 30, 10 };

static void Tv_Heartbeat(void)
{
    s16 capacity;
    f32 r;

    capacity = gSave.info.playerData.healthCapacity;
    r = capacity > 0 ? (f32)gSave.info.playerData.health / capacity : 1.f;
    if (r > 1.f)
        r = 1.f;
    /* 150 beats a minute near death, 55 at full health */
    sTv.beatLen = 8 + (u8)(r * 14.f);
    if (++sTv.beat >= sTv.beatLen)
        sTv.beat = 0;
    sTv.pulse = (sTv.beat < 8) ? kBeatPulse[sTv.beat] / 100.f : 0.f;
}

static void Tv_HeartbeatView(PlayState* play)
{
    View* view;

    view = Meme_View(play);
    view->fovy *= 1.f - 0.08f * sTv.pulse;
}

static void Tv_DrawHeartbeat(Gfx** dl)
{
    s16 capacity;
    u32 a;
    f32 low;

    capacity = gSave.info.playerData.healthCapacity;
    low = capacity > 0 ? 1.f - (f32)gSave.info.playerData.health / capacity : 0.f;
    a = (u32)((0.25f + 0.5f * low) * 255.f * sTv.pulse);
    if (a < 8)
        return;
    Tv_Frame(dl, 0, 0, SCREEN_W, SCREEN_H, 10, 0xa0000000u | a);
    Tv_Frame(dl, 10, 10, SCREEN_W - 10, SCREEN_H - 10, 10, 0xa0000000u | (a * 2 / 3));
    Tv_Frame(dl, 20, 20, SCREEN_W - 20, SCREEN_H - 20, 10, 0xa0000000u | (a / 3));
}

/*
 * Comic Book
 */
static void Tv_Burst(const Vec3f* pos, u8 word)
{
    TvBurst* b;

    b = &sTv.bursts[sTv.burstNext];
    sTv.burstNext = (sTv.burstNext + 1) % MAX_BURSTS;
    b->pos = *pos;
    b->life = BURST_LIFE;
    b->word = word;
}

static void Tv_Comic(PlayState* play, Player* link)
{
    Vec3f pos;
    Actor* a;

    for (int i = 0; i < MAX_BURSTS; ++i)
    {
        if (sTv.bursts[i].life)
            sTv.bursts[i].life--;
    }
    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (a)
            Tv_Burst(&a->focus.pos, WORD_GIVEN + Pack_Rand(WORD_GIVEN_N));
    }
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        pos = gPackEv.killPos[i];
        pos.y += 30.f;
        Tv_Burst(&pos, WORD_KILL);
    }
    if (gPackEv.hit)
    {
        pos = link->actor.focus.pos;
        pos.y += 20.f;
        Tv_Burst(&pos, WORD_TAKEN + Pack_Rand(WORD_TAKEN_N));
    }
}

static void Tv_DrawComic(PlayState* play, Gfx** dl)
{
    static const s8 kRays[8][2] = { { 10, 0 }, { 7, 7 }, { 0, 10 }, { -7, 7 }, { -10, 0 }, { -7, -7 }, { 0, -10 }, { 7, -7 } };
    TvBurst* b;
    const char* word;
    f32 x;
    f32 y;
    f32 w;
    int r;
    int cx;
    int cy;
    int age;
    int width;

    /* The page's thick black border */
    Tv_Frame(dl, 0, 0, SCREEN_W, SCREEN_H, 6, 0x101010ff);
    for (int i = 0; i < MAX_BURSTS; ++i)
    {
        b = &sTv.bursts[i];
        if (!b->life || !Pack_Project(play, &b->pos, &x, &y, &w))
            continue;
        word = kBurstWords[b->word];
        age = BURST_LIFE - b->life;
        r = 16 + (age < 4 ? age * 4 : 16);
        width = Pack_TextWidth(word) * 2;
        cx = (int)x;
        cy = (int)y;
        /* Keep it on the screen */
        if (cx < width / 2 + 8)
            cx = width / 2 + 8;
        if (cx > SCREEN_W - width / 2 - 8)
            cx = SCREEN_W - width / 2 - 8;
        if (cy < r + 8)
            cy = r + 8;
        if (cy > SCREEN_H - r - 8)
            cy = SCREEN_H - r - 8;
        /* A spiky yellow burst with a red edge */
        for (int k = 0; k < 8; ++k)
        {
            for (int s = 0; s < 3; ++s)
            {
                int px;
                int py;
                int h;

                px = cx + kRays[k][0] * (r + s * 6) / 10;
                py = cy + kRays[k][1] * (r + s * 6) / 10 * 2 / 3;
                h = 6 - s * 2;
                Pack_Rect(dl, px - h, py - h, px + h, py + h, 0xe02020ff);
            }
        }
        Meme_Ellipse(dl, cx, cy, width / 2 + 10, r * 2 / 3 + 4, 0xe02020ff);
        Meme_Ellipse(dl, cx, cy, width / 2 + 6, r * 2 / 3, 0xffe040ff);
        Pack_TextBig(dl, cx - width / 2, cy - 12, word, (b->word >= WORD_TAKEN && b->word < WORD_KILL) ? 0x4060ffff : 0xff3020ff, 2);
    }
}

/*
 * Digital Rain
 */
static const char kRainChars[] = "0123456789ABCDEFXZ$#@%&*<>=+";

static char Tv_RainChar(void)
{
    return kRainChars[Pack_Rand(sizeof(kRainChars) - 1)];
}

static void Tv_NewDrop(TvDrop* d, int top)
{
    d->x = 4 + Pack_Rand(39) * 8;
    d->y = top ? -(f32)Pack_Rand(SCREEN_H) : -12.f;
    d->speed = Pack_RandF(2.5f, 6.f);
    for (int j = 0; j < RAIN_LEN; ++j)
        d->chars[j] = Tv_RainChar();
}

static void Tv_Rain(void)
{
    TvDrop* d;

    if (!sTv.rainSet)
    {
        for (int i = 0; i < RAIN_DROPS; ++i)
            Tv_NewDrop(&sTv.drops[i], 1);
        sTv.rainSet = 1;
    }
    for (int i = 0; i < RAIN_DROPS; ++i)
    {
        d = &sTv.drops[i];
        d->y += d->speed;
        if (d->y - RAIN_LEN * 12 > SCREEN_H)
            Tv_NewDrop(d, 0);
        if (Pack_Rand(4) == 0)
            d->chars[Pack_Rand(RAIN_LEN)] = Tv_RainChar();
    }
}

static void Tv_DrawRain(Gfx** dl)
{
    static const u32 kShades[4] = { 0xd0ffd0ff, 0x40ff60e0, 0x20c040c0, 0x10802080 };
    static const u8 kShadeOf[RAIN_LEN] = { 0, 1, 1, 2, 2, 3, 3 };
    TvDrop* d;
    int y;

    Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00100050);
    if (!Pack_Room(dl, RAIN_DROPS * RAIN_LEN * 6 + 32))
        return;
    /* By shade, to set each color once */
    for (int s = 0; s < 4; ++s)
    {
        Tv_Letters(dl, kShades[s]);
        for (int i = 0; i < RAIN_DROPS; ++i)
        {
            d = &sTv.drops[i];
            for (int j = 0; j < RAIN_LEN; ++j)
            {
                if (kShadeOf[j] != s)
                    continue;
                y = (int)d->y - j * 12;
                if (y < 0 || y > SCREEN_H - 12)
                    continue;
                FontCustom_DrawChar(dl, d->x, y, d->chars[j]);
            }
        }
    }
}

/*
 * Camcorder
 */
static void Tv_TwoDigits(char* buf, int n)
{
    buf[0] = '0' + (n / 10) % 10;
    buf[1] = '0' + n % 10;
}

static void Tv_DrawCamcorder(Gfx** dl)
{
    ChaosSlot* slot;
    char buf[12];
    int sec;
    int bars;
    int scan;

    slot = Pack_Slot(CHAOS_CAMCORDER);
    sec = slot ? slot->age / FPS : 0;
    /* The viewfinder's corners */
    Pack_Rect(dl, 16, 16, 34, 18, 0xffffffe0);
    Pack_Rect(dl, 16, 16, 18, 34, 0xffffffe0);
    Pack_Rect(dl, SCREEN_W - 34, 16, SCREEN_W - 16, 18, 0xffffffe0);
    Pack_Rect(dl, SCREEN_W - 18, 16, SCREEN_W - 16, 34, 0xffffffe0);
    Pack_Rect(dl, 16, SCREEN_H - 18, 34, SCREEN_H - 16, 0xffffffe0);
    Pack_Rect(dl, 16, SCREEN_H - 34, 18, SCREEN_H - 16, 0xffffffe0);
    Pack_Rect(dl, SCREEN_W - 34, SCREEN_H - 18, SCREEN_W - 16, SCREEN_H - 16, 0xffffffe0);
    Pack_Rect(dl, SCREEN_W - 18, SCREEN_H - 34, SCREEN_W - 16, SCREEN_H - 16, 0xffffffe0);
    /* The middle's cross */
    Pack_Rect(dl, SCREEN_W / 2 - 8, SCREEN_H / 2, SCREEN_W / 2 + 8, SCREEN_H / 2 + 1, 0xffffffa0);
    Pack_Rect(dl, SCREEN_W / 2, SCREEN_H / 2 - 8, SCREEN_W / 2 + 1, SCREEN_H / 2 + 8, 0xffffffa0);
    /* A blinking REC */
    if ((gChaosState.ticks / 10) & 1)
        Pack_Circle(dl, 30, 30, 4, 0xff2020ff);
    Pack_Text(dl, 38, 24, "REC", 0xffffffff);
    /* The time it has been recording */
    Meme_Copy(buf, "00:00:00");
    Tv_TwoDigits(buf + 3, sec / 60);
    Tv_TwoDigits(buf + 6, sec % 60);
    Pack_Text(dl, SCREEN_W - 92, 24, buf, 0xffffffff);
    /* The battery, running down */
    bars = 3;
    if (slot && slot->total)
        bars = 1 + 3 * (slot->total - (slot->age < slot->total ? slot->age : slot->total)) / (slot->total + 1);
    Tv_Frame(dl, SCREEN_W - 56, SCREEN_H - 34, SCREEN_W - 30, SCREEN_H - 22, 1, 0xffffffff);
    Pack_Rect(dl, SCREEN_W - 30, SCREEN_H - 31, SCREEN_W - 28, SCREEN_H - 25, 0xffffffff);
    if (bars > 1 || ((gChaosState.ticks / 8) & 1))
    {
        for (int i = 0; i < bars; ++i)
            Pack_Rect(dl, SCREEN_W - 54 + i * 8, SCREEN_H - 32, SCREEN_W - 48 + i * 8, SCREEN_H - 24, bars > 1 ? 0xffffffff : 0xff4040ff);
    }
    /* The date the game came out */
#if defined(GAME_OOT)
    Pack_Text(dl, 28, SCREEN_H - 36, "NOV. 23 1998", 0xffffffff);
#else
    Pack_Text(dl, 28, SCREEN_H - 36, "APR. 27 2000", 0xffffffff);
#endif
    /* A rolling line */
    scan = (gChaosState.ticks * 3) % SCREEN_H;
    Pack_Rect(dl, 0, scan, SCREEN_W, scan + 2, 0xffffff18);
}

/*
 * Shrinking Screen and Game Boy: the picture in a smaller box
 */
static int Tv_Port(PlayState* play)
{
    f32 t;
    f32 s;
    int w;
    int h;
    ChaosSlot* slot;

    sTv.portOn = 0;
    if (Pack_Running(CHAOS_GAME_BOY))
    {
        sTv.port[0] = GB_X0;
        sTv.port[1] = GB_Y0;
        sTv.port[2] = GB_X1;
        sTv.port[3] = GB_Y1;
    }
    else if (Pack_Running(CHAOS_SHRINKING_SCREEN))
    {
        slot = Pack_Slot(CHAOS_SHRINKING_SCREEN);
        if (!slot)
            return 0;
        /* Down to its smallest over the first two thirds, then a wobble, and it grows back in the last 2 seconds */
        t = Tv_Progress(CHAOS_SHRINKING_SCREEN) * 1.5f;
        if (t > 1.f)
            t = 1.f;
        s = 1.f - (1.f - SHRINK_MIN) * t;
        if (t >= 1.f)
            s += 0.03f * Math_SinS((s16)(gChaosState.ticks * 0x600));
        if (slot->left < 2 * FPS)
            s = s + (1.f - s) * (1.f - (f32)slot->left / (2 * FPS));
        if (s > 0.99f)
            return 0;
        w = (int)(SCREEN_W * s) & ~1;
        h = (int)(SCREEN_H * s) & ~1;
        sTv.port[0] = (SCREEN_W - w) / 2;
        sTv.port[1] = (SCREEN_H - h) / 2;
        sTv.port[2] = sTv.port[0] + w;
        sTv.port[3] = sTv.port[1] + h;
    }
    else
        return 0;
    sTv.portOn = 1;
    Meme_Viewport(play, sTv.port[0], sTv.port[1], sTv.port[2], sTv.port[3]);
    return 1;
}

static void Tv_DrawBars(Gfx** dl)
{
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    Pack_Rect(dl, 0, 0, SCREEN_W, sTv.port[1], 0x000000ff);
    Pack_Rect(dl, 0, sTv.port[3], SCREEN_W, SCREEN_H, 0x000000ff);
    Pack_Rect(dl, 0, sTv.port[1], sTv.port[0], sTv.port[3], 0x000000ff);
    Pack_Rect(dl, sTv.port[2], sTv.port[1], SCREEN_W, sTv.port[3], 0x000000ff);
}

static void Tv_DrawGameBoy(Gfx** dl)
{
    static const u32 kBody = 0xc8c4bcff;
    static const u32 kBezel = 0x585868ff;

    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* The body around the bezel */
    Pack_Rect(dl, 0, 0, SCREEN_W, GB_Y0 - 14, kBody);
    Pack_Rect(dl, 0, GB_Y1 + 20, SCREEN_W, SCREEN_H, kBody);
    Pack_Rect(dl, 0, GB_Y0 - 14, GB_X0 - 22, GB_Y1 + 20, kBody);
    Pack_Rect(dl, GB_X1 + 22, GB_Y0 - 14, SCREEN_W, GB_Y1 + 20, kBody);
    /* The bezel */
    Pack_Rect(dl, GB_X0 - 22, GB_Y0 - 14, GB_X1 + 22, GB_Y0, kBezel);
    Pack_Rect(dl, GB_X0 - 22, GB_Y1, GB_X1 + 22, GB_Y1 + 20, kBezel);
    Pack_Rect(dl, GB_X0 - 22, GB_Y0, GB_X0, GB_Y1, kBezel);
    Pack_Rect(dl, GB_X1, GB_Y0, GB_X1 + 22, GB_Y1, kBezel);
    /* The power light */
    Pack_Circle(dl, GB_X0 - 11, GB_Y0 + 50, 3, 0xff2020ff);
    Meme_TextCentered(dl, GB_Y1 + 4, "DOT MATRIX WITH STEREO SOUND", 0xa8a8d0ff);
    /* The name */
    Pack_Text(dl, 24, GB_Y1 + 26, "HYRULE BOY", 0x303090ff);
    /* The D-pad */
    Pack_Rect(dl, 14, 104, 50, 116, 0x303030ff);
    Pack_Rect(dl, 26, 92, 38, 128, 0x303030ff);
    /* A and B */
    Pack_Circle(dl, 274, 116, 11, 0xa02060ff);
    Pack_Circle(dl, 300, 100, 11, 0xa02060ff);
    Pack_Text(dl, 271, 130, "B", 0x303090ff);
    Pack_Text(dl, 297, 114, "A", 0x303090ff);
    /* SELECT and START */
    Pack_Rect(dl, 124, 206, 148, 211, 0x707070ff);
    Pack_Rect(dl, 172, 206, 196, 211, 0x707070ff);
    Pack_Text(dl, 115, 214, "SELECT", 0x303090ff);
    Pack_Text(dl, 167, 214, "START", 0x303090ff);
    /* The speaker */
    for (int i = 0; i < 5; ++i)
        Pack_Rect(dl, 262 + i * 8, 196 + i * 3, 266 + i * 8, 226 + i * 3, 0xa09c94ff);
}

/*
 * Giant HUD
 */
static const u8 kHeartRuns[6][4] = {
    { 1, 3, 4, 6 },
    { 0, 7, 0, 0 },
    { 0, 7, 0, 0 },
    { 1, 6, 0, 0 },
    { 2, 5, 0, 0 },
    { 3, 4, 0, 0 },
};

static void Tv_Heart(Gfx** dl, int x, int y, int px, int quarters)
{
    int split;
    int x0;
    int x1;
    int y0;

    split = x + 7 * px * quarters / 4;
    for (int r = 0; r < 6; ++r)
    {
        y0 = y + r * px;
        for (int k = 0; k < 4; k += 2)
        {
            if (kHeartRuns[r][k] == kHeartRuns[r][k + 1])
                continue;
            x0 = x + kHeartRuns[r][k] * px;
            x1 = x + kHeartRuns[r][k + 1] * px;
            if (split > x0)
                Pack_Rect(dl, x0, y0, split < x1 ? split : x1, y0 + px, 0xff3030ff);
            if (split < x1)
                Pack_Rect(dl, split > x0 ? split : x0, y0, x1, y0 + px, 0x501818ff);
        }
    }
}

static void Tv_Button(PlayState* play, Gfx** dl, int cx, int cy, int r, u32 rgba, int button, const char* label)
{
    u8 item;
    f32 scale;

    Pack_Circle(dl, cx, cy, r, rgba);
    item = (button >= 0) ? Tv_ButtonItem(button) : ITEM_NONE;
    if (item == ITEM_NONE || !play->interfaceCtx.iconItemSegment)
    {
        Pack_TextBig(dl, cx - Pack_TextWidth(label) * (r > 16 ? 3 : 2) / 2, cy - (r > 16 ? 18 : 12), label, 0xffffffff, r > 16 ? 3 : 2);
        return;
    }
    /* The item's own icon, bigger */
    if (!Pack_Room(dl, 16))
        return;
    scale = (f32)(r * 2 - 8) / 32.f;
    Tv_Letters(dl, 0xffffffff);
    gDPSetTextureFilter((*dl)++, G_TF_BILERP);
    Draw_Blit2D_RGBA32(dl, (u32)(play->interfaceCtx.iconItemSegment + button * 0x1000), 32, 32, cx - 16.f * scale, cy - 16.f * scale, scale);
}

static void Tv_DrawGiantHud(PlayState* play, Gfx** dl)
{
    char buf[8];
    s16 health;
    s16 capacity;
    int hearts;
    int q;
    int y;
    int magic;
    int magicMax;

    /* Hearts, 6 a row */
    health = gSave.info.playerData.health;
    capacity = gSave.info.playerData.healthCapacity;
    hearts = capacity / 16;
    for (int i = 0; i < hearts; ++i)
    {
        q = (health - i * 16) / 4;
        if (q < 0)
            q = 0;
        if (q > 4)
            q = 4;
        Tv_Heart(dl, 8 + (i % 6) * 30, 8 + (i / 6) * 26, 4, q);
    }
    y = 8 + ((hearts + 5) / 6) * 26 + 2;
    /* Magic */
    magicMax = gSaveContext.magicCapacity;
    if (gSave.info.playerData.isMagicAcquired && magicMax > 0)
    {
        magic = gSave.info.playerData.magic;
        if (magic > magicMax)
            magic = magicMax;
        Pack_Rect(dl, 8, y, 8 + magicMax * 2 + 4, y + 16, 0x000000ff);
        Pack_Rect(dl, 10, y + 2, 10 + magic * 2, y + 14, 0x30e030ff);
    }
    /* Rupees: a big green rupee and the count */
    for (int dy = -18; dy < 18; dy += 2)
    {
        int half;

        half = 12 - (dy < 0 ? -dy : dy) * 12 / 18;
        if (half < 1)
            half = 1;
        Pack_Rect(dl, 24 - half, 200 + dy, 24 + half, 202 + dy, 0x30d050ff);
    }
    Meme_Number(buf, gSave.info.playerData.rupees);
    Pack_TextBig(dl, 44, 186, buf, 0xffffffff, 3);
    /* The buttons */
    Tv_Button(play, dl, 206, 30, 26, 0x30b030ff, 0, "B");
    Tv_Button(play, dl, 256, 24, 20, 0x3050ffff, -1, "A");
    Tv_Button(play, dl, 244, 58, 14, 0xffd020ff, 1, "<");
    Tv_Button(play, dl, 274, 58, 14, 0xffd020ff, 2, "v");
    Tv_Button(play, dl, 300, 40, 14, 0xffd020ff, 3, ">");
}

/*
 * Speeding Ticket
 */
static void Tv_Speeding(PlayState* play, Player* link)
{
    f32 speed;
    s16 health;

    if (sTv.ticketShow)
        sTv.ticketShow--;
    speed = LINK_SPEED(link);
    if (speed < 0.f)
        speed = -speed;
    speed *= SPEED_SCALE;
    sTv.speed = speed > 255.f ? 255 : (u8)speed;
    if (!gChaosState.ctrl || sTv.speed <= SPEED_LIMIT)
        return;
    /* Every 2 seconds spent over the limit: a ticket */
    if (++sTv.overFrames < TICKET_EVERY)
        return;
    sTv.overFrames = 0;
    sTv.ticketShow = TICKET_SHOW;
    Pack_AddRupees(-10);
    health = gSave.info.playerData.health;
    if (health > QUARTER_HEART)
        Pack_SetHealth(health - QUARTER_HEART);
    PlaySound(SFX_ALARM);
}

static void Tv_DrawSpeeding(Gfx** dl)
{
    char buf[12];
    int over;

    over = sTv.speed > SPEED_LIMIT;
    /* The sign */
    Pack_Box(dl, 10, 72, 58, 132, 0xffffffff, 0x000000ff);
    Pack_TextCentered(dl, 34, 76, "SPEED", 0x000000ff);
    Pack_TextCentered(dl, 34, 88, "LIMIT", 0x000000ff);
    Pack_TextBig(dl, 34 - Pack_TextWidth("35"), 104, "35", 0x000000ff, 2);
    /* His speed */
    Meme_Number(buf, sTv.speed);
    Meme_Cat(buf, " km/h");
    Pack_Box(dl, 8, 138, 82, 156, 0x000000c0, over ? 0xff2020ff : 0x808080ff);
    Pack_Text(dl, 14, 141, buf, over ? 0xff4040ff : 0x60ff60ff);
    if (over && (gChaosState.ticks & 4))
        Pack_TextBig(dl, 8, 160, "SPEEDING", 0xff2020ff, 1);
    if (sTv.ticketShow)
    {
        Pack_Box(dl, 90, 96, 230, 140, 0xfff8e0ff, 0x000000ff);
        Meme_TextCentered(dl, 100, "SPEEDING TICKET", 0xc01010ff);
        Meme_TextCentered(dl, 114, "-10 Rupees", 0x000000ff);
        Meme_TextCentered(dl, 126, "-1/4 Heart", 0x000000ff);
    }
}

/*
 * Commercial Break
 */
static void Tv_Commercial(PlayState* play, Input* input)
{
    if (!sTv.adStep)
        return;
    Pack_FreezeAll(play, 2, 1);
    Meme_BlockInput(input);
    if (sTv.adStep == AD_INTRO)
        PlaySound(SFX_ITEM);
    if (sTv.adStep == AD_MAIN)
        PlaySound(SFX_DECIDE);
    if (++sTv.adStep >= AD_END)
        sTv.adStep = 0;
}

static void Tv_DrawProduct(Gfx** dl, const TvAd* ad, int cx, int cy)
{
    switch (ad->shape)
    {
    case SHAPE_BOTTLE:
        Pack_Rect(dl, cx - 18, cy - 20, cx + 18, cy + 34, 0xf8f8f8ff);
        Pack_Rect(dl, cx - 8, cy - 36, cx + 8, cy - 20, 0xf8f8f8ff);
        Pack_Rect(dl, cx - 10, cy - 42, cx + 10, cy - 36, 0xc04020ff);
        Pack_Rect(dl, cx - 18, cy, cx + 18, cy + 16, ad->bg);
        break;
    case SHAPE_NUT:
        Pack_Circle(dl, cx, cy, 30, 0x8a5a2aff);
        Pack_Circle(dl, cx - 8, cy - 10, 8, 0xb07840ff);
        break;
    case SHAPE_ROCK:
        Meme_Ellipse(dl, cx, cy, 40, 28, 0x7a6a5aff);
        Meme_Ellipse(dl, cx - 10, cy - 8, 14, 8, 0x9a8a7aff);
        break;
    case SHAPE_MASK:
        Meme_Ellipse(dl, cx, cy + 4, 32, 26, 0xf0c040ff);
        Pack_Rect(dl, cx - 30, cy - 36, cx - 14, cy - 10, 0xf0c040ff);
        Pack_Rect(dl, cx + 14, cy - 36, cx + 30, cy - 10, 0xf0c040ff);
        Pack_Rect(dl, cx - 16, cy - 2, cx - 6, cy + 4, 0x202020ff);
        Pack_Rect(dl, cx + 6, cy - 2, cx + 16, cy + 4, 0x202020ff);
        Pack_Circle(dl, cx, cy + 16, 4, 0x202020ff);
        break;
    case SHAPE_BOMB:
        Pack_Circle(dl, cx, cy + 6, 28, 0x202040ff);
        Pack_Rect(dl, cx - 2, cy - 34, cx + 2, cy - 20, 0xc0a080ff);
        if (gChaosState.ticks & 2)
            Pack_Circle(dl, cx, cy - 36, 4, 0xffa020ff);
        break;
    case SHAPE_SHIELD:
        Pack_Rect(dl, cx - 26, cy - 34, cx + 26, cy + 14, 0x3050c0ff);
        Meme_Ellipse(dl, cx, cy + 14, 26, 22, 0x3050c0ff);
        Pack_Rect(dl, cx - 4, cy - 26, cx + 4, cy + 20, 0xe0e0e0ff);
        Pack_Rect(dl, cx - 16, cy - 10, cx + 16, cy - 4, 0xe0e0e0ff);
        Pack_Circle(dl, cx, cy - 6, 6, 0xd02020ff);
        break;
    case SHAPE_BEAN:
        Meme_Ellipse(dl, cx, cy, 30, 18, 0x50a030ff);
        Meme_Ellipse(dl, cx - 8, cy - 6, 10, 5, 0x80d060ff);
        break;
    }
}

static void Tv_DrawCommercial(Gfx** dl)
{
    static const u32 kBars[7] = { 0xc0c0c0ff, 0xc0c000ff, 0x00c0c0ff, 0x00c000ff, 0xc000c0ff, 0xc00000ff, 0x0000c0ff };
    const TvAd* ad;
    int t;
    int bob;

    if (sTv.adStep < AD_INTRO)
    {
        /* "We'll be right back" over color bars */
        for (int i = 0; i < 7; ++i)
            Pack_Rect(dl, i * SCREEN_W / 7, 0, (i + 1) * SCREEN_W / 7, SCREEN_H, kBars[i]);
        Pack_Rect(dl, 0, 96, SCREEN_W, 144, 0x000000e0);
        Meme_BigCentered(dl, 108, "WE'LL BE RIGHT BACK", 0xffffffff, 2);
        return;
    }
    if (sTv.adStep >= AD_MAIN)
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
        Meme_TextCentered(dl, 108, "And now, back to the adventure.", 0xffffffff);
        return;
    }
    ad = &kAds[sTv.ad];
    t = sTv.adStep - AD_INTRO;
    bob = (int)(Math_SinS((s16)(t * 0x900)) * 6.f);
    Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, ad->bg);
    Pack_Rect(dl, 0, 0, SCREEN_W, 52, 0x00000060);
    Meme_BigCentered(dl, 14, ad->name, ad->fg, 2);
    Tv_DrawProduct(dl, ad, 90, 124 + bob);
    if (t > 15)
        Pack_Text(dl, 150, 90, ad->line1, ad->fg);
    if (t > 35)
        Pack_Text(dl, 150, 108, ad->line2, ad->fg);
    if (t > 55)
    {
        /* The price, in a starburst */
        Meme_Ellipse(dl, 236, 160, 56, 22, 0xe02020ff);
        Meme_Ellipse(dl, 236, 160, 52, 18, 0xffe040ff);
        Pack_TextCentered(dl, 236, 154, ad->price, 0xc01010ff);
    }
    if (t > 75 && (gChaosState.ticks & 4))
        Meme_BigCentered(dl, 192, "BUY NOW!", 0xffffffff, 2);
    Pack_Text(dl, 70, SCREEN_H - 16, "Not available in all kingdoms.", (ad->fg & 0xffffff00) | 0x90);
}

/*
 * Over the Shoulder
 */
static void Tv_Shoulder(PlayState* play, Player* link)
{
    View* view;
    Vec3f head;
    Vec3f eye;
    Vec3f at;
    s16 yaw;
    f32 fx;
    f32 fz;
    f32 rx;
    f32 rz;

    if (link->stateFlags1 & (P1_FIRST_PERSON | P1_NOT_FREE))
        return;
    yaw = sTv.shoulderYaw;
    fx = Math_SinS(yaw);
    fz = Math_CosS(yaw);
    rx = Math_SinS(yaw - 0x4000);
    rz = Math_CosS(yaw - 0x4000);
    head = link->actor.focus.pos;
    head.y += 8.f;
    eye.x = head.x - fx * 70.f + rx * 22.f;
    eye.y = head.y + 6.f;
    eye.z = head.z - fz * 70.f + rz * 22.f;
    at.x = head.x + fx * 300.f + rx * 12.f;
    at.y = head.y - 10.f;
    at.z = head.z + fz * 300.f + rz * 12.f;
    Tv_Clip(play, &head, &eye);
    view = Meme_View(play);
    view->eye = eye;
    view->at = at;
    view->up.x = 0.f;
    view->up.y = 1.f;
    view->up.z = 0.f;
}

/*
 * Jump Cuts
 */
static void Tv_NewCut(PlayState* play, Player* link)
{
    Vec3f at;
    s16 yaw;
    f32 d;
    f32 h;

    at = link->actor.focus.pos;
    yaw = (s16)Rand_Next();
    switch (Pack_Rand(4))
    {
    case 0:
        /* A close-up */
        d = 70.f;
        h = Pack_RandF(-10.f, 20.f);
        sTv.cutClose = 1;
        break;
    case 1:
        /* From down low */
        d = Pack_RandF(120.f, 220.f);
        h = -25.f;
        sTv.cutClose = 0;
        break;
    case 2:
        /* From high above */
        d = Pack_RandF(150.f, 260.f);
        h = Pack_RandF(200.f, 320.f);
        sTv.cutClose = 0;
        break;
    default:
        d = Pack_RandF(200.f, 400.f);
        h = Pack_RandF(20.f, 120.f);
        sTv.cutClose = 0;
        break;
    }
    sTv.cutEye.x = at.x + Math_SinS(yaw) * d;
    sTv.cutEye.y = at.y + h;
    sTv.cutEye.z = at.z + Math_CosS(yaw) * d;
    Tv_Clip(play, &at, &sTv.cutEye);
    sTv.cutLeft = CUT_EVERY;
    sTv.cutSet = 1;
}

static void Tv_Cuts(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;
    if (!sTv.cutSet || !sTv.cutLeft || Math_Vec3f_DistXYZ(&sTv.cutEye, &link->actor.world.pos) > 700.f)
        Tv_NewCut(play, link);
    sTv.cutLeft--;
}

static void Tv_CutView(PlayState* play, Player* link)
{
    View* view;

    if (!sTv.cutSet || (link->stateFlags1 & (P1_FIRST_PERSON | P1_NOT_FREE)))
        return;
    view = Meme_View(play);
    view->eye = sTv.cutEye;
    view->at = link->actor.focus.pos;
    view->up.x = 0.f;
    view->up.y = 1.f;
    view->up.z = 0.f;
    if (sTv.cutClose)
        view->fovy *= 0.6f;
}

/*
 * Flashlight
 */
static void Tv_DrawFlashlight(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 dy;
    int cx;
    int cy;
    int rx;
    int ry;
    int ho;
    int hi;
    int ox;
    int oy;

    link = GET_PLAYER(play);
    if (!link)
        return;
    /* Where the beam lands: a little ahead of him */
    pos = link->actor.world.pos;
    pos.x += Math_SinS(link->actor.shape.rot.y) * 90.f;
    pos.z += Math_CosS(link->actor.shape.rot.y) * 90.f;
    pos.y += 20.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
    {
        x = SCREEN_W / 2;
        y = SCREEN_H / 2;
    }
    if (!sTv.lightSet)
    {
        sTv.lightX = x;
        sTv.lightY = y;
        sTv.lightSet = 1;
    }
    sTv.lightX += (x - sTv.lightX) * 0.35f;
    sTv.lightY += (y - sTv.lightY) * 0.35f;
    cx = (int)sTv.lightX;
    cy = (int)sTv.lightY;
    rx = 80;
    ry = 62;
    ox = rx + 26;
    oy = ry + 20;
    /* Dark everywhere but the beam, row by row: the black first, then the
     * half dark edge, one color each */
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int row = 0; row < SCREEN_H; row += 6)
        {
            dy = (f32)(row + 3 - cy);
            if (dy <= -oy || dy >= oy)
            {
                if (pass == 0)
                    Pack_Rect(dl, 0, row, SCREEN_W, row + 6, 0x000000f4);
                continue;
            }
            ho = (int)(ox * sqrtf(1.f - (dy * dy) / (f32)(oy * oy)));
            if (pass == 0)
            {
                Pack_Rect(dl, 0, row, cx - ho, row + 6, 0x000000f4);
                Pack_Rect(dl, cx + ho, row, SCREEN_W, row + 6, 0x000000f4);
                continue;
            }
            if (dy <= -ry || dy >= ry)
            {
                Pack_Rect(dl, cx - ho, row, cx + ho, row + 6, 0x00000098);
                continue;
            }
            hi = (int)(rx * sqrtf(1.f - (dy * dy) / (f32)(ry * ry)));
            Pack_Rect(dl, cx - ho, row, cx - hi, row + 6, 0x00000098);
            Pack_Rect(dl, cx + hi, row, cx + ho, row + 6, 0x00000098);
        }
    }
}

/*
 * News Ticker
 */
static void Tv_NewsAdd(u8 news)
{
    if (sTv.news == news)
        return;
    for (int i = 0; i < sTv.newsCount; ++i)
    {
        if (sTv.newsQueue[i] == news)
            return;
    }
    if (sTv.newsCount < NEWS_QUEUE)
        sTv.newsQueue[sTv.newsCount++] = news;
}

static const char* Tv_NewsText(u8 news)
{
    if (news & NEWS_FILLER)
        return kNewsFiller[(news & ~NEWS_FILLER) % ARRAY_COUNT(kNewsFiller)];
    return kNewsEvents[news % NEWS_EVENTS];
}

static void Tv_NewsNext(void)
{
    if (sTv.newsCount)
    {
        sTv.news = sTv.newsQueue[0];
        for (int i = 1; i < sTv.newsCount; ++i)
            sTv.newsQueue[i - 1] = sTv.newsQueue[i];
        sTv.newsCount--;
    }
    else
        sTv.news = NEWS_FILLER | Pack_Rand(ARRAY_COUNT(kNewsFiller));
    sTv.newsX = SCREEN_W;
}

static void Tv_News(PlayState* play, Player* link)
{
    sTv.newsX -= NEWS_SPEED;
    if (sTv.newsX + Pack_TextWidth(Tv_NewsText(sTv.news)) < NEWS_LEFT)
        Tv_NewsNext();
    if (!gChaosState.ctrl)
        return;
    /* What Link did */
    if (gPackEv.kills)
        Tv_NewsAdd(NEWS_KILL);
    if (gPackEv.hit)
        Tv_NewsAdd(gSave.info.playerData.health <= ONE_HEART ? NEWS_LOW : NEWS_HIT);
    if (gPackEv.rupees > 0)
        Tv_NewsAdd(NEWS_RUPEES);
    if (gPackEv.room)
        Tv_NewsAdd(NEWS_ROOM);
    if (gPackEv.talked)
        Tv_NewsAdd(NEWS_TALK);
    if (gPackEv.jumped && Pack_Rand(2))
        Tv_NewsAdd(NEWS_JUMP);
    if (gPackEv.swung && !gPackEv.enemyHits && Pack_Rand(3) == 0)
        Tv_NewsAdd(NEWS_WHIFF);
    if (gPackEv.landed && gPackEv.drop > 150.f)
        Tv_NewsAdd(NEWS_FALL);
    if (gPackEv.rolled && ++sTv.rolls >= 4)
    {
        sTv.rolls = 0;
        Tv_NewsAdd(NEWS_ROLL);
    }
    /* A roll that ends in a wall */
    if (Pack_Rolling(link) && (link->actor.bgCheckFlags & BGCHECKFLAG_WALL))
    {
        if (!sTv.newsWall)
            Tv_NewsAdd(NEWS_WALL);
        sTv.newsWall = 1;
    }
    else if (!Pack_Rolling(link))
        sTv.newsWall = 0;
}

static void Tv_DrawNews(Gfx** dl)
{
    const char* text;
    char buf[48];
    int first;
    int count;
    int len;
    int x;

    text = Tv_NewsText(sTv.news);
    len = (int)strlen(text);
    Pack_Rect(dl, 0, NEWS_Y - 2, SCREEN_W, NEWS_Y + 14, 0x102060e8);
    /* The letters that show, right of the label */
    first = 0;
    if (sTv.newsX < NEWS_LEFT - 4)
        first = (NEWS_LEFT - 4 - sTv.newsX + 6) / 7;
    x = sTv.newsX + first * 7;
    count = (SCREEN_W - 8 - x) / 7 + 1;
    if (count > len - first)
        count = len - first;
    if (count > (int)sizeof(buf) - 1)
        count = sizeof(buf) - 1;
    if (count > 0)
    {
        for (int i = 0; i < count; ++i)
            buf[i] = text[first + i];
        buf[count] = 0;
        Pack_Text(dl, x, NEWS_Y, buf, 0xffffffff);
    }
    Pack_Rect(dl, 0, NEWS_Y - 2, NEWS_LEFT, NEWS_Y + 14, 0xd02020ff);
    Pack_Text(dl, 6, NEWS_Y, "BREAKING", 0xffffffff);
    /* The channel */
    Pack_Rect(dl, SCREEN_W - 44, NEWS_Y - 18, SCREEN_W - 8, NEWS_Y - 4, 0xd02020ff);
    Pack_Text(dl, SCREEN_W - 37, NEWS_Y - 17, "HNN", 0xffffffff);
}

/*
 * The hooks
 */
static int Tv_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_COMMERCIAL_BREAK:
        return link && Pack_Standing(link) && !sTv.adStep;
    }
    return 1;
}

static void Tv_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_HEARTBEAT:
        sTv.beat = 0;
        break;
    case CHAOS_COMIC_BOOK:
        for (int i = 0; i < MAX_BURSTS; ++i)
            sTv.bursts[i].life = 0;
        break;
    case CHAOS_DIGITAL_RAIN:
        sTv.rainSet = 0;
        break;
    case CHAOS_SPEEDING_TICKET:
        sTv.overFrames = 0;
        sTv.ticketShow = 0;
        break;
    case CHAOS_OVER_THE_SHOULDER:
        if (link)
            sTv.shoulderYaw = link->actor.shape.rot.y;
        break;
    case CHAOS_JUMP_CUTS:
        sTv.cutSet = 0;
        break;
    case CHAOS_FLASHLIGHT:
        sTv.lightSet = 0;
        break;
    case CHAOS_NEWS_TICKER:
        sTv.newsCount = 0;
        sTv.rolls = 0;
        sTv.newsWall = 0;
        sTv.news = NEWS_FILLER | Pack_Rand(ARRAY_COUNT(kNewsFiller));
        sTv.newsX = SCREEN_W;
        break;
    }
}

static void Tv_End(PlayState* play, int effect)
{
#if defined(GAME_MM)
    if (effect == CHAOS_MOTION_BLUR)
        Play_DisableMotionBlur();
#endif
}

static int Tv_Fire(PlayState* play, Player* link, int effect)
{
    if (effect != CHAOS_COMMERCIAL_BREAK)
        return -1;
    if (!Pack_Standing(link) || sTv.adStep)
        return 0;
    sTv.ad = Pack_Rand(ARRAY_COUNT(kAds));
    sTv.adStep = 1;
    return 1;
}

static void Tv_Update(PlayState* play, Player* link)
{
    Input* input;
    s16 diff;

    input = &play->state.input[0];
    Tv_Commercial(play, input);
    if (!link)
        return;
    if (Pack_Running(CHAOS_HEARTBEAT))
        Tv_Heartbeat();
    if (Pack_Running(CHAOS_COMIC_BOOK))
        Tv_Comic(play, link);
    if (Pack_Running(CHAOS_DIGITAL_RAIN))
        Tv_Rain();
    if (Pack_Running(CHAOS_SPEEDING_TICKET))
        Tv_Speeding(play, link);
#if defined(GAME_MM)
    if (Pack_Running(CHAOS_MOTION_BLUR))
        Play_EnableMotionBlur(BLUR_ALPHA);
#endif
    /* Ocarina of Time has no blur of its own: the Chaos module draws one
     * (Custom_Chaos/base.c, ChaosBase_DrawUnder), for I Need Glasses too */
    if (Pack_Running(CHAOS_OVER_THE_SHOULDER))
    {
        diff = (s16)(link->actor.shape.rot.y - sTv.shoulderYaw);
        sTv.shoulderYaw += diff / 5;
    }
    if (Pack_Running(CHAOS_JUMP_CUTS))
        Tv_Cuts(play, link);
    if (Pack_Running(CHAOS_NEWS_TICKER))
        Tv_News(play, link);
}

static void Tv_NewScene(void)
{
    sTv.adStep = 0;
    sTv.cutSet = 0;
    sTv.lightSet = 0;
    sTv.newsWall = 0;
    for (int i = 0; i < MAX_BURSTS; ++i)
        sTv.bursts[i].life = 0;
}

static void Tv_PreDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    Tv_Port(play);
    if (Pack_Running(CHAOS_GAME_BOY))
        Meme_Mono(155, 188, 15, 255);
    if (sTv.adStep || Pack_Running(CHAOS_GIANT_HUD))
        Tv_HideHud(play);
    if (!link)
        return;
    if (Pack_Running(CHAOS_HEARTBEAT))
        Tv_HeartbeatView(play);
    if (Pack_Running(CHAOS_OVER_THE_SHOULDER))
        Tv_Shoulder(play, link);
    if (Pack_Running(CHAOS_JUMP_CUTS))
        Tv_CutView(play, link);
}

static void Tv_DrawHud(PlayState* play, Gfx** dl)
{
    if (sTv.adStep)
    {
        Tv_DrawCommercial(dl);
        return;
    }
    if (Pack_Running(CHAOS_FLASHLIGHT))
        Tv_DrawFlashlight(play, dl);
    if (Pack_Running(CHAOS_DIGITAL_RAIN))
        Tv_DrawRain(dl);
    if (sTv.portOn)
    {
        if (Pack_Running(CHAOS_GAME_BOY))
            Tv_DrawGameBoy(dl);
        else
            Tv_DrawBars(dl);
    }
    if (Pack_Running(CHAOS_HEARTBEAT))
        Tv_DrawHeartbeat(dl);
    if (Pack_Running(CHAOS_COMIC_BOOK))
        Tv_DrawComic(play, dl);
    if (Pack_Running(CHAOS_CAMCORDER))
        Tv_DrawCamcorder(dl);
    if (Pack_Running(CHAOS_GIANT_HUD))
        Tv_DrawGiantHud(play, dl);
    if (Pack_Running(CHAOS_SPEEDING_TICKET))
        Tv_DrawSpeeding(dl);
    if (Pack_Running(CHAOS_NEWS_TICKER))
        Tv_DrawNews(dl);
}

static int Tv_Busy(void)
{
    return sTv.adStep != 0;
}

const MemePart kMemeTv = {
    Tv_CanPick,
    Tv_Start,
    Tv_End,
    Tv_Fire,
    Tv_Update,
    Tv_NewScene,
    Tv_PreDraw,
    NULL,
    Tv_DrawHud,
    NULL,
    NULL,
    Tv_Busy,
};
