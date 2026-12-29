/*
 * Fork: Chaos Mode's "Meme" packs (see meme_local.h): the picture, the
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
#define RAIN_DROPS      40              /* One in each column of 8 pixels */
#define RAIN_SHEET      64              /* The texture of signs: 8 by 8 of them */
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
#define NEWS_SIZE       13.f
#define SHRINK_MIN      0.4f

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
    f32     y;          /* Its first sign's row */
    f32     speed;
    u8      len;        /* In signs */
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
    ALIGNED(16) u8 signs[RAIN_SHEET * RAIN_SHEET / 2];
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

/* A frame alone, nothing inside it touched */
static void Tv_Frame(Gfx** dl, int x0, int y0, int x1, int y1, int t, u32 rgba)
{
    Art_Fill(dl, x0, y0, x1, y0 + t, rgba);
    Art_Fill(dl, x0, y1 - t, x1, y1, rgba);
    Art_Fill(dl, x0, y0 + t, x0 + t, y1 - t, rgba);
    Art_Fill(dl, x1 - t, y0 + t, x1, y1 - t, rgba);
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
    a = (u32)((0.35f + 0.55f * low) * 255.f * sTv.pulse);
    if (a < 8)
        return;
    /* The edges throb red with each beat, further in the lower his health */
    Art_Vignette(dl, 0.25f + 0.35f * low + 0.1f * sTv.pulse, 0xb0000000u | a);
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

static const char* const kNarrator[] = {
    "Meanwhile, in Hyrule...",
    "Suddenly!",
    "Our hero suspects nothing.",
    "But little did he know...",
    "He had been here before.",
    "To be continued on page 2!",
    "Could this be the end?",
};

static void Tv_DrawComic(PlayState* play, Gfx** dl)
{
    TvBurst* b;
    const char* word;
    f32 x;
    f32 y;
    f32 w;
    f32 size;
    int r;
    int cx;
    int cy;
    int age;
    int width;
    s16 a;

    /* Printed: dots of ink all over, more of them toward the edges */
    Art_Flow(dl, ART_GLOW, 0, 0, SCREEN_W, SCREEN_H, 0.f, 0.f, 32.f / 5.f, 0x20104058);
    Art_Vignette(dl, 0.35f, 0x40200060);
    /* The page's white margin, the panel's black line */
    Tv_Frame(dl, 0, 0, SCREEN_W, SCREEN_H, 7, 0xf8f4e8ff);
    Tv_Frame(dl, 6, 6, SCREEN_W - 6, SCREEN_H - 6, 3, 0x101010ff);
    /* The narrator's box, a new line every few seconds */
    age = gChaosState.ticks % (6 * FPS);
    if (age < 4 * FPS)
    {
        word = kNarrator[(gChaosState.ticks / (6 * FPS)) % ARRAY_COUNT(kNarrator)];
        width = (int)Art_TextWidth(word, 12.f);
        cx = age < 5 ? -(5 - age) * 50 : 0;
        Art_Fill(dl, cx + 9, 205, cx + 27 + width, 225, 0x101010ff);
        Art_Gradient(dl, cx + 11, 207, cx + 25 + width, 223, 0xfff0a0ff, 0xffd860ff);
        Art_Text(dl, cx + 18, 209, word, 0x181008ff, 12.f, ART_DARK_INK);
    }
    for (int i = 0; i < MAX_BURSTS; ++i)
    {
        b = &sTv.bursts[i];
        if (!b->life || !Pack_Project(play, &b->pos, &x, &y, &w))
            continue;
        word = kBurstWords[b->word];
        age = BURST_LIFE - b->life;
        /* It pops out big, then settles */
        size = (age < 3) ? 30.f + (3 - age) * 6.f : 26.f;
        r = 16 + (age < 4 ? age * 4 : 16);
        width = (int)Art_TextWidth(word, size);
        cx = (int)x;
        cy = (int)y;
        /* Keep it on the screen */
        if (cx < width / 2 + 16)
            cx = width / 2 + 16;
        if (cx > SCREEN_W - width / 2 - 16)
            cx = SCREEN_W - width / 2 - 16;
        if (cy < r + 16)
            cy = r + 16;
        if (cy > SCREEN_H - r - 16)
            cy = SCREEN_H - r - 16;
        /* A spiky burst: red spikes all around a yellow oval with a red edge */
        for (int k = 0; k < 10; ++k)
        {
            a = (s16)(k * 0x1999 + i * 0x700);
            Art_Icon(dl, ART_SPARK, cx + Math_SinS(a) * (width / 2 + 10), cy + Math_CosS(a) * (r * 0.75f + 4), 12 + (k & 1) * 5, 0xe02020ff);
        }
        Art_Oval(dl, cx + 3, cy + 4, width / 2 + 12, r * 2 / 3 + 6, 0x00000070);
        Art_Oval(dl, cx, cy, width / 2 + 12, r * 2 / 3 + 6, 0xe02020ff);
        Art_Oval(dl, cx, cy, width / 2 + 8, r * 2 / 3 + 2, 0xffe040ff);
        Art_Glow(dl, cx - width / 4, cy - r / 4, r * 0.6f, 0xffffff60);
        Art_Text(dl, cx - width / 2, cy - size * 0.55f, word, (b->word >= WORD_TAKEN && b->word < WORD_KILL) ? 0x4060ffff : 0xff3020ff, size, ART_TITLE);
    }
}

/*
 * Digital Rain
 */
/* Signs of no alphabet: seven rows of seven dots each. A sheet of them, eight
 * by eight, is one texture, so that a whole column of signs is one rectangle;
 * a few of them change every frame */
static const u8 kRainSigns[20][7] = {
    { 0x3e, 0x02, 0x02, 0x3c, 0x04, 0x08, 0x30 },
    { 0x7c, 0x08, 0x08, 0x7f, 0x08, 0x08, 0x30 },
    { 0x08, 0x7f, 0x09, 0x11, 0x11, 0x22, 0x4c },
    { 0x22, 0x22, 0x7f, 0x22, 0x02, 0x04, 0x18 },
    { 0x7f, 0x01, 0x02, 0x0c, 0x14, 0x22, 0x41 },
    { 0x08, 0x10, 0x3e, 0x42, 0x0c, 0x18, 0x60 },
    { 0x49, 0x49, 0x49, 0x02, 0x02, 0x04, 0x38 },
    { 0x3e, 0x00, 0x7f, 0x04, 0x04, 0x08, 0x30 },
    { 0x7f, 0x01, 0x01, 0x3e, 0x02, 0x04, 0x38 },
    { 0x10, 0x10, 0x1c, 0x12, 0x10, 0x10, 0x10 },
    { 0x7f, 0x01, 0x12, 0x1a, 0x10, 0x20, 0x40 },
    { 0x08, 0x3e, 0x22, 0x08, 0x3e, 0x08, 0x08 },
    { 0x41, 0x41, 0x01, 0x01, 0x02, 0x04, 0x38 },
    { 0x28, 0x7f, 0x29, 0x09, 0x09, 0x12, 0x64 },
    { 0x00, 0x3c, 0x04, 0x04, 0x04, 0x7e, 0x00 },
    { 0x7f, 0x41, 0x01, 0x02, 0x04, 0x08, 0x30 },
    { 0x08, 0x08, 0x7f, 0x08, 0x14, 0x22, 0x41 },
    { 0x3c, 0x42, 0x42, 0x3c, 0x42, 0x42, 0x3c },
    { 0x7e, 0x02, 0x04, 0x08, 0x10, 0x20, 0x20 },
    { 0x1c, 0x22, 0x02, 0x0c, 0x10, 0x00, 0x10 },
};

static void Tv_RainSign(int cell)
{
    const u8* sign;
    u8* row;
    int bits;
    int flip;

    sign = kRainSigns[Pack_Rand(ARRAY_COUNT(kRainSigns))];
    flip = Pack_Rand(2);
    for (int y = 0; y < 8; ++y)
    {
        row = &sTv.signs[((cell >> 3) * 8 + y) * RAIN_SHEET / 2 + (cell & 7) * 4];
        bits = (y < 7) ? sign[y] : 0;
        for (int x = 0; x < 4; ++x)
        {
            row[x] = 0;
            for (int side = 0; side < 2; ++side)
            {
                int dot = x * 2 + side;

                if (dot < 7 && (bits >> (flip ? dot : 6 - dot) & 1))
                    row[x] |= side ? 0x0f : 0xf0;
            }
        }
    }
}

static void Tv_NewDrop(TvDrop* d, int first)
{
    d->len = 7 + Pack_Rand(15);
    d->speed = Pack_RandF(0.35f, 1.1f);
    d->y = first ? Pack_RandF(-26.f, 30.f) : -(f32)Pack_Rand(14);
}

static void Tv_Rain(void)
{
    TvDrop* d;

    if (!sTv.rainSet)
    {
        for (int i = 0; i < RAIN_DROPS; ++i)
            Tv_NewDrop(&sTv.drops[i], 1);
        for (int i = 0; i < 64; ++i)
            Tv_RainSign(i);
        sTv.rainSet = 1;
    }
    for (int i = 0; i < 3; ++i)
        Tv_RainSign(Pack_Rand(64));
    osWritebackDCache(sTv.signs, sizeof(sTv.signs));
    for (int i = 0; i < RAIN_DROPS; ++i)
    {
        d = &sTv.drops[i];
        d->y += d->speed;
        if (d->y - d->len > SCREEN_H / 8)
            Tv_NewDrop(d, 0);
    }
}

/* Rows `from` to `to` of a column, a sign each */
static void Tv_RainPart(Gfx** dl, int col, int from, int to, u32 rgba)
{
    from = from < 0 ? 0 : from;
    to = to > SCREEN_H / 8 ? SCREEN_H / 8 : to;
    if (from >= to)
        return;
    gDPPipeSync((*dl)++);
    gDPSetPrimColor((*dl)++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    /* (Each column starts elsewhere in the sheet: the signs stand still, the light runs down them) */
    gSPTextureRectangle((*dl)++, col * 8 << 2, from * 8 << 2, (col * 8 + 8) << 2, to * 8 << 2, G_TX_RENDERTILE,
        ((col * 5) & 7) << 8, ((from + col * 3) & 7) << 8, 1 << 10, 1 << 10);
}

static void Tv_DrawRain(Gfx** dl)
{
    TvDrop* d;
    int y;
    int step;

    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00140068);
    if (!Pack_Room(dl, RAIN_DROPS * 5 * 5 + 40))
        return;
    Draw_Init2D(dl);
    gDPPipeSync((*dl)++);
    gDPSetCombineLERP((*dl)++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0);
    gDPLoadTextureBlock_4b((*dl)++, sTv.signs, G_IM_FMT_I, RAIN_SHEET, RAIN_SHEET, 0, G_TX_WRAP, G_TX_WRAP, 6, 6, G_TX_NOLOD, G_TX_NOLOD);
    for (int i = 0; i < RAIN_DROPS; ++i)
    {
        /* The first sign white, then green, darker and darker */
        d = &sTv.drops[i];
        y = (int)(d->y + 64.f) - 64;
        step = (d->len + 3) >> 2;
        Tv_RainPart(dl, i, y, y + 1, 0xe0ffe8ff);
        Tv_RainPart(dl, i, y - step, y, 0x60ff80f0);
        Tv_RainPart(dl, i, y - step * 2, y - step, 0x28d850d8);
        Tv_RainPart(dl, i, y - step * 3, y - step * 2, 0x189838a8);
        Tv_RainPart(dl, i, y - step * 4, y - step * 3, 0x10602460);
    }
    /* Art_* sets its own again */
    Pack_Color(dl, 0xffffffff);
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
    static const s16 kCorner[4][2] = { { 16, 16 }, { SCREEN_W - 16, 16 }, { 16, SCREEN_H - 16 }, { SCREEN_W - 16, SCREEN_H - 16 } };
    ChaosSlot* slot;
    char buf[12];
    int sec;
    int bars;
    int scan;
    int sx;
    int sy;

    slot = Pack_Slot(CHAOS_CAMCORDER);
    sec = slot ? slot->age / FPS : 0;
    /* The lens darkens the corners a little */
    Art_Vignette(dl, 0.2f, 0x00000070);
    /* The viewfinder's corners, with a soft shadow */
    for (int i = 0; i < 4; ++i)
    {
        sx = (i & 1) ? -1 : 1;
        sy = (i & 2) ? -1 : 1;
        for (int s = 1; s >= 0; --s)
        {
            u32 c = s ? 0x00000060 : 0xffffffe8;
            int x = kCorner[i][0] + s;
            int y = kCorner[i][1] + s;

            Art_Fill(dl, sx > 0 ? x : x - 20, sy > 0 ? y : y - 2, sx > 0 ? x + 20 : x, sy > 0 ? y + 2 : y, c);
            Art_Fill(dl, sx > 0 ? x : x - 2, sy > 0 ? y : y - 20, sx > 0 ? x + 2 : x, sy > 0 ? y + 20 : y, c);
        }
    }
    /* The middle's cross */
    Art_Fill(dl, SCREEN_W / 2 - 9, SCREEN_H / 2, SCREEN_W / 2 + 9, SCREEN_H / 2 + 1, 0xffffffa0);
    Art_Fill(dl, SCREEN_W / 2, SCREEN_H / 2 - 9, SCREEN_W / 2 + 1, SCREEN_H / 2 + 9, 0xffffffa0);
    /* A blinking REC */
    if ((gChaosState.ticks / 10) & 1)
    {
        Art_Lamp(dl, 103, 30, 5.f, 0xff2020ff, 1);
    }
    Art_Text(dl, 112, 23, "REC", 0xffffffff, 13.f, ART_SHADOW);
    /* The time it has been recording */
    Meme_Copy(buf, "00:00:00");
    Tv_TwoDigits(buf + 3, sec / 60);
    Tv_TwoDigits(buf + 6, sec % 60);
    Art_Text(dl, SCREEN_W - 66 - Art_TextWidth(buf, 13.f), SCREEN_H - 36, buf, 0xffffffff, 13.f, ART_SHADOW);
    /* The battery, running down */
    bars = 3;
    if (slot && slot->total)
        bars = 1 + 3 * (slot->total - (slot->age < slot->total ? slot->age : slot->total)) / (slot->total + 1);
    Art_Panel(dl, SCREEN_W - 32, SCREEN_H - 33, SCREEN_W - 26, SCREEN_H - 25, 0xffffffff, 0xb0b0b8ff, 0);
    Art_Panel(dl, SCREEN_W - 58, SCREEN_H - 36, SCREEN_W - 30, SCREEN_H - 22, 0x303038ff, 0x101014ff, 0xffffffff);
    if (bars > 1 || ((gChaosState.ticks / 8) & 1))
    {
        for (int i = 0; i < bars; ++i)
            Art_Gradient(dl, SCREEN_W - 55.5f + i * 8, SCREEN_H - 33.5f, SCREEN_W - 49 + i * 8, SCREEN_H - 24.5f, bars > 1 ? 0xe0ffd0ff : 0xff8070ff, bars > 1 ? 0x58c040ff : 0xc01810ff);
    }
    /* The date the game came out */
#if defined(GAME_OOT)
    Art_Text(dl, 98, SCREEN_H - 36, "NOV. 23 1998", 0xfff0c0ff, 13.f, ART_SHADOW);
#else
    Art_Text(dl, 98, SCREEN_H - 24, "APR. 27 2000", 0xfff0c0ff, 13.f, ART_SHADOW);
#endif
    /* A rolling line */
    scan = (gChaosState.ticks * 3) % SCREEN_H;
    Art_Gradient(dl, 0, scan, SCREEN_W, scan + 6, 0xffffff00, 0xffffff20);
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
    f32 x0 = sTv.port[0];
    f32 y0 = sTv.port[1];
    f32 x1 = sTv.port[2];
    f32 y1 = sTv.port[3];
    f32 rim;

    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* The set's dark case, closing in */
    Art_Gradient(dl, 0, 0, SCREEN_W, y0, 0x2c2a30ff, 0x201e24ff);
    Art_Gradient(dl, 0, y1, SCREEN_W, SCREEN_H, 0x18161cff, 0x08070aff);
    Art_Gradient(dl, 0, y0, x0, y1, 0x201e24ff, 0x18161cff);
    Art_Gradient(dl, x1, y0, SCREEN_W, y1, 0x201e24ff, 0x18161cff);
    /* The picture sits deep in it: a slope all around, dark above, lit below */
    rim = x0 < 8.f ? x0 * 0.5f : 4.f;
    for (int i = 0; i < 3; ++i)
    {
        f32 a = rim * (3 - i) / 3.f;
        f32 b = rim * (2 - i) / 3.f;

        Art_Fill(dl, x0 - a, y0 - a, x1 + a, y0 - b, Art_Mix(0x18161cff, 0x000000ff, (i + 1) / 3.f));
        Art_Fill(dl, x0 - a, y0 - a, x0 - b, y1 + a, Art_Mix(0x18161cff, 0x040406ff, (i + 1) / 3.f));
        Art_Fill(dl, x1 + b, y0 - a, x1 + a, y1 + a, Art_Mix(0x5c5866ff, 0x2c2a34ff, (i + 1) / 3.f));
        Art_Fill(dl, x0 - a, y1 + b, x1 + a, y1 + a, Art_Mix(0x787484ff, 0x3a3844ff, (i + 1) / 3.f));
    }
    if (x0 < 14.f || y0 < 12.f)
        return;
    for (int i = 0; i < 4; ++i)
        Art_Screw(dl, (i & 1) ? x1 + x0 * 0.5f : x0 * 0.5f, (i & 2) ? y1 + y0 * 0.5f : y0 * 0.5f, 3.f);
}

static void Tv_DrawGameBoy(Gfx** dl)
{
    /* The console around the screen: a body lit from above, a dark bezel with
     * its colored lines, the power light, the D-pad and buttons in their dips */
    static const ArtPiece kConsole[] = {
        { ART_RAMP, 0, 0, SCREEN_W, GB_Y0, { 0xd8d4ccff, 0xd0ccc4ff } },
        { ART_RAMP, 0, GB_Y1, SCREEN_W, SCREEN_H, { 0xb8b4acff, 0xa8a49cff } },
        { ART_RAMP, 0, GB_Y0, GB_X0, GB_Y1, { 0xd0ccc4ff, 0xb8b4acff } },
        { ART_RAMP, GB_X1, GB_Y0, SCREEN_W, GB_Y1, { 0xd0ccc4ff, 0xb8b4acff } },
        { ART_FILL, GB_X0 - 21, GB_Y0 - 13, GB_X1 + 21, GB_Y0, { 0x5c5c6cff } },
        { ART_FILL, GB_X0 - 21, GB_Y1, GB_X1 + 21, GB_Y1 + 19, { 0x54546aff } },
        { ART_FILL, GB_X0 - 21, GB_Y0, GB_X0, GB_Y1, { 0x585868ff } },
        { ART_FILL, GB_X1, GB_Y0, GB_X1 + 21, GB_Y1, { 0x585868ff } },
        { ART_FILL, GB_X0 - 21, GB_Y0 - 14, GB_X1 + 21, GB_Y0 - 13, { 0x383848ff } },
        { ART_FILL, GB_X0 - 21, GB_Y1 + 19, GB_X1 + 21, GB_Y1 + 20, { 0xe8e4dcff } },
        { ART_FILL, GB_X0 - 22, GB_Y0 - 13, GB_X0 - 21, GB_Y1 + 19, { 0x383848ff } },
        { ART_FILL, GB_X1 + 21, GB_Y0 - 13, GB_X1 + 22, GB_Y1 + 19, { 0xe8e4dcff } },
        { ART_FILL, GB_X0 - 2, GB_Y0 - 2, GB_X1 + 2, GB_Y0, { 0x202028ff } },
        { ART_FILL, GB_X0 - 2, GB_Y1, GB_X1 + 2, GB_Y1 + 2, { 0x202028ff } },
        { ART_FILL, GB_X0 - 2, GB_Y0, GB_X0, GB_Y1, { 0x202028ff } },
        { ART_FILL, GB_X1, GB_Y0, GB_X1 + 2, GB_Y1, { 0x202028ff } },
        { ART_FILL, GB_X0 - 16, GB_Y0 - 9, GB_X1 + 16, GB_Y0 - 8, { 0x9c2060ff } },
        { ART_FILL, GB_X0 - 16, GB_Y0 - 6, GB_X1 + 16, GB_Y0 - 5, { 0x303090ff } },
        { ART_SOFT + ART_GLOW, GB_X0 - 11, GB_Y0 + 50, 10, 10, { 0xff2020a0 } },
        { ART_SHADED + ART_BALL, GB_X0 - 11, GB_Y0 + 50, 4, 4, { 0xff4040ff } },
        { ART_OVAL, 32, 111, 26, 26, { 0xf0ece4ff } },
        { ART_OVAL, 32, 110, 26, 26, { 0x9c9890ff } },
        { ART_OVAL, 32, 111, 24, 24, { 0xb4b0a8ff } },
        { ART_PANEL, 12, 103, 52, 118, { 0x54545cff, 0x1c1c20ff, 0x0c0c10ff } },
        { ART_PANEL, 25, 90, 39, 131, { 0x54545cff, 0x1c1c20ff, 0x0c0c10ff } },
        { ART_RAMP, 14, 105, 50, 116, { 0x48484eff, 0x26262aff } },
        { ART_OVAL, 32, 110, 5, 5, { 0x141418ff } },
        { ART_OVAL, 32, 111, 4, 4, { 0x404048ff } },
        { ART_TRIANGLE, 32, 94, 3, 5, { 0x18181cff } },     /* The four ways, molded in */
        { ART_TRIANGLE, 32, 127, 3, -5, { 0x18181cff } },
        { ART_FILL, 17, 109, 21, 112, { 0x18181cff } },
        { ART_FILL, 43, 109, 47, 112, { 0x18181cff } },
        { ART_PANEL, 122, 203, 150, 213, { 0xa09c94ff, 0xc4c0b8ff } },
        { ART_PANEL, 170, 203, 198, 213, { 0xa09c94ff, 0xc4c0b8ff } },
        { ART_PANEL, 124, 205, 148, 211, { 0xa8a8b0ff, 0x505058ff, 0x404048ff } },
        { ART_PANEL, 172, 205, 196, 211, { 0xa8a8b0ff, 0x505058ff, 0x404048ff } },
    };
    /* A round button, shaded, shining */
    static const ArtPiece kButton[] = {
        { ART_OVAL, 0, 1, 15, 15, { 0xf0ece4ff } },
        { ART_OVAL, 0, 0, 15, 15, { 0x9c9890ff } },
        { ART_OVAL, 1, 2, 12, 12, { 0x00000070 } },
        { ART_SHADED + ART_KNOB, 0, 0, 13, 13, { 0xd03880ff } },
    };
    static const struct { s16 x; s16 y; const char* text; u32 rgba; u8 size; } kWords[] = {
        { GB_X0 - 11, GB_Y0 + 57, "BATTERY", 0xa8a8c0ff, 6 },
        { SCREEN_W / 2, GB_Y1 + 5, "DOT MATRIX WITH STEREO SOUND", 0xa8a8d0ff, 9 },
        { 62, GB_Y1 + 24, "HYRULE BOY", 0x303090ff, 15 },
        { 300, 112, "A", 0x303090ff, 11 },
        { 274, 128, "B", 0x303090ff, 11 },
        { 136, 213, "SELECT", 0x303090ff, 9 },
        { 184, 213, "START", 0x303090ff, 9 },
    };

    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    Art_Pieces(dl, kConsole, ARRAY_COUNT(kConsole), 0, 0, 1.f);
    Art_Pieces(dl, kButton, ARRAY_COUNT(kButton), 300, 98, 1.f);
    Art_Pieces(dl, kButton, ARRAY_COUNT(kButton), 274, 114, 1.f);
    /* Light on its glass, slanting */
    Art_Taper(dl, GB_X0 + 34, GB_Y0, 12, 12, GB_Y1 - GB_Y0, -34, 0xffffff24, 0xffffff04);
    Art_Taper(dl, GB_X0 + 56, GB_Y0, 4, 4, GB_Y1 - GB_Y0, -34, 0xffffff24, 0xffffff04);
    /* The speaker's slots */
    for (int i = 0; i < 6; ++i)
        Art_Panel(dl, 258 + i * 8, 194 + i * 3, 262 + i * 8, 226 + i * 3, 0x8c8880ff, 0xa8a49cff, 0);
    for (int i = 0; i < (int)ARRAY_COUNT(kWords); ++i)
        Art_Text(dl, kWords[i].x - Art_TextWidth(kWords[i].text, kWords[i].size) * 0.5f, kWords[i].y, kWords[i].text, kWords[i].rgba, kWords[i].size, 0);
}

/*
 * Giant HUD
 */
static void Tv_Heart(Gfx** dl, int x, int y, int px, int quarters)
{
    f32 cx;
    f32 cy;
    f32 r;
    int split;

    /* An empty heart, filled from the left by quarters */
    r = px * 3.6f;
    cx = x + px * 3.5f;
    cy = y + px * 3.f;
    Art_Badge(dl, ART_HEART, cx + 1, cy + 2, r, 0x00000060);
    Art_Badge(dl, ART_HEART, cx, cy, r, 0x502028ff);
    if (quarters <= 0)
        return;
    split = (int)(cx - r + 2.f * r * quarters / 4);
    if (quarters < 4)
    {
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, split, SCREEN_H);
    }
    Art_Badge(dl, ART_HEART, cx, cy, r, 0xff4050ff);
    if (quarters < 4)
    {
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    }
}

static void Tv_Button(PlayState* play, Gfx** dl, int cx, int cy, int r, u32 rgba, int button, const char* label)
{
    u8 item;
    f32 scale;

    /* A button as the game's: a shadow, its color in a ring, shaded */
    Art_Circle(dl, cx + 1, cy + 2, r, 0x00000070);
    Art_Badge(dl, ART_KNOB, cx, cy, r, rgba);
    item = (button >= 0) ? Tv_ButtonItem(button) : ITEM_NONE;
    if (item == ITEM_NONE || !play->interfaceCtx.iconItemSegment)
    {
        Art_Text(dl, cx - Art_TextWidth(label, r * 1.3f) * 0.5f, cy - r * 0.7f, label, 0xffffffff, r * 1.3f, ART_TITLE);
        return;
    }
    /* The item's own icon, bigger */
    if (!Pack_Room(dl, 16))
        return;
    scale = (f32)(r * 2 - 8) / 32.f;
    Art_Picture(dl, play->interfaceCtx.iconItemSegment + button * 0x1000, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, cx - 16.f * scale, cy - 16.f * scale, 32.f * scale, 32.f * scale, 0xffffffff);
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
        Art_Bar(dl, 8, y, 8 + magicMax * 2 + 4, y + 14, (f32)magic / magicMax, 0x30e030ff);
    }
    /* Rupees: a big green rupee and the count */
    Art_Badge(dl, ART_RUPEE, 25, 201, 20, 0x40e060ff);
    Meme_Number(buf, gSave.info.playerData.rupees);
    Art_Text(dl, 44, 186, buf, 0xffffffff, 30.f, ART_TITLE);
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
    /* The police lights at the screen's edges */
    if (over)
        Art_Vignette(dl, 0.15f, (gChaosState.ticks & 8) ? 0xff202050 : 0x2040ff50);
    /* The sign on its post */
    Art_Panel(dl, 31, 128, 37, 152, 0xb0b4c4ff, 0x505460ff, 0x30303cff);
    Art_Panel(dl, 10, 72, 58, 132, 0xffffffff, 0xdce0e8ff, 0x484c58ff);
    Art_Panel(dl, 13, 75, 55, 129, 0xffffffff, 0xe6eaf0ff, 0x101010ff);
    Art_Screw(dl, 34, 77.5f, 1.4f);
    Art_Screw(dl, 34, 127, 1.4f);
    Art_Text(dl, 34 - Art_TextWidth("SPEED", 10.f) / 2, 78, "SPEED", 0x101010ff, 10.f, 0);
    Art_Text(dl, 34 - Art_TextWidth("LIMIT", 10.f) / 2, 89, "LIMIT", 0x101010ff, 10.f, 0);
    Art_Text(dl, 34 - Art_TextWidth("35", 26.f) / 2, 100, "35", 0x101010ff, 26.f, 0);
    /* His speed, on a radar readout */
    Meme_Number(buf, sTv.speed);
    Meme_Cat(buf, " km/h");
    Art_Board(dl, ART_STEEL, 6, 136, 86, 158, 0x585c68ff, 0x24262cff, over ? 0xff3030ff : 0xa0a4b0ff);
    Art_Panel(dl, 10, 139, 82, 155, over ? 0x200404ff : 0x041404ff, over ? 0x300808ff : 0x082008ff, 0);
    Art_Glow(dl, 46, 147, 26, over ? 0xff303050 : 0x40ff4040);
    Art_Text(dl, 46 - Art_TextWidth(buf, 12.f) / 2, 141, buf, over ? 0xff5050ff : 0x70ff70ff, 12.f, ART_SHADOW);
    if (over && (gChaosState.ticks & 4))
    {
        Art_Glow(dl, 50, 168, 40, 0xff202050);
        Art_Text(dl, 8, 160, "SPEEDING", 0xff3030ff, 18.f, ART_TITLE);
    }
    if (sTv.ticketShow)
    {
        /* A paper ticket, a red header, a perforated edge */
        Art_Board(dl, ART_PAPER, 90, 90, 230, 144, 0xfffbecff, 0xf0e2c0ff, 0x907050ff);
        Art_Gradient(dl, 93, 93, 227, 108, 0xd82828ff, 0xa01010ff);
        Art_Text(dl, 160 - Art_TextWidth("SPEEDING TICKET", 12.f) / 2, 95, "SPEEDING TICKET", 0xffffffff, 12.f, ART_SHADOW);
        Art_Badge(dl, ART_RUPEE, 122, 118, 6, 0x40d060ff);
        Art_Text(dl, 132, 112, "-10 Rupees", 0x302018ff, 12.f, 0);
        Art_Badge(dl, ART_HEART, 122, 132, 6, 0xff4050ff);
        Art_Text(dl, 132, 126, "-1/4 Heart", 0x302018ff, 12.f, 0);
        for (int x = 96; x < 226; x += 8)
            Art_Fill(dl, x, 140, x + 4, 141, 0x907050c0);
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
    static const ArtPiece kBottle[] = {
        /* Glass, milk in it to its shoulders, a red cap */
        { ART_TAPER, 0, -34, 7, 18, { 0xf8fcffff, 0xe8f0f8ff, ART_FOOT(18, 0) } },
        { ART_PANEL, -19, -18, 19, 36, { 0xffffffff, 0xb8c4d4ff, 0x8898b0ff } },
        { ART_RAMP, 11, -14, 18, 32, { 0x90a0b860, 0x7080a090 } },
        { ART_PANEL, -9, -44, 9, -33, { 0xff7850ff, 0xa02010ff, 0x601008ff } },
        { ART_FILL, -6, -42, -4, -35, { 0xffd0c0b0 } },
    };
    static const ArtPiece kNut[] = {
        { ART_SHADED + ART_BALL, 0, 2, 30, 32, { 0xa86830ff } },
        { ART_SOFT + ART_CELLS, -20, -14, 20, 24, { 0x40200830 } },
        { ART_OVAL, 0, -14, 25, 13, { 0x4c2c10ff } },   /* Its cup and stalk */
        { ART_OVAL, 0, -16, 24, 12, { 0x886030ff } },
        { ART_SOFT + ART_GLOW, -8, -22, 14, 8, { 0xe0c090a0 } },
        { ART_TAPER, 0, -38, 3, 12, { 0x906838ff, 0x583810ff, ART_FOOT(4, 0) } },
    };
    static const ArtPiece kRock[] = {
        { ART_SHADED + ART_BALL, 16, 12, 24, 22, { 0x907c68ff } },
        { ART_SHADED + ART_BALL, -18, 14, 22, 19, { 0x84705cff } },
        { ART_SHADED + ART_BALL, 0, 2, 32, 30, { 0xb09c84ff } },
        { ART_SOFT + ART_CELLS, -20, -16, 20, 22, { 0x30201060 } },
        { ART_SOFT + ART_GLOW, -10, -14, 16, 12, { 0xfff0d880 } },
    };
    static const ArtPiece kMask[] = {
        /* A fox: ears, face, muzzle, eyes with a glint, cheek marks, nose */
        { ART_TAPER | ART_MIRROR, 24, -42, 2, 34, { 0xf0b030ff, 0xc88818ff, ART_FOOT(13, -6) } },
        { ART_TAPER | ART_MIRROR, 24, -34, 1, 24, { 0x904820ff, 0x602810ff, ART_FOOT(7, -5) } },
        { ART_SHADED + ART_BALL, 0, 4, 34, 28, { 0xffd048ff } },
        { ART_SHADED + ART_BALL, 0, 15, 17, 13, { 0xfff8e8ff } },
        { ART_OVAL | ART_MIRROR, 13, -1, 8, 5, { 0x804010ff } },
        { ART_OVAL | ART_MIRROR, 13, -1, 7, 4, { 0x181818ff } },
        { ART_OVAL | ART_MIRROR, 15, -2, 2, 2, { 0xffffffff } },
        { ART_TAPER | ART_MIRROR, 23, 6, 4, 3, { 0xd83020ff, 0xb01810ff, ART_FOOT(3, 0) } },
        { ART_TAPER | ART_MIRROR, 22, 11, 3, 3, { 0xd83020ff, 0xb01810ff, ART_FOOT(2, 0) } },
        { ART_SHADED + ART_BALL, 0, 9, 5, 4, { 0x303038ff } },
    };
    static const ArtPiece kBomb[] = {
        { ART_SHADED + ART_BOMB, 0, -2, 40, 40, { 0x4458b0ff } },
    };
    static const ArtPiece kShield[] = {
        /* Steel around blue, the point below, a crest */
        { ART_PANEL, -29, -36, 29, 6, { 0xd8dce8ff, 0x9098a8ff, 0x505868ff } },
        { ART_TAPER, 0, 4, 29, 32, { 0x9098a8ff, 0x606878ff, ART_FOOT(3, 0) } },
        { ART_RAMP, -25, -32, 25, 5, { 0x5878f0ff, 0x3450b8ff } },
        { ART_TAPER, 0, 5, 25, 27, { 0x3450b8ff, 0x203078ff, ART_FOOT(2, 0) } },
        { ART_SHADED + ART_COIN, 0, -10, 12, 12, { 0xffd860ff } },
        { ART_SHADED + ART_STAR, 0, -10, 8, 8, { 0xff5040ff } },
        { ART_TAPER | ART_MIRROR, 14, -2, 9, 5, { 0xe8ecf4ff, 0xa0a8b8ff, ART_FOOT(1, -8) } },
        { ART_TAPER, 0, 8, 4, 16, { 0xe8ecf4ff, 0xa0a8b8ff, ART_FOOT(1, 0) } },
        { (ART_SHADED + ART_BALL) | ART_MIRROR, 25, -32, 2, 2, { 0xffffffff } },
        { ART_TAPER, -14, -31, 5, 34, { 0xffffff60, 0xffffff00, ART_FOOT(5, -8) } },
    };
    static const ArtPiece kBean[] = {
        { ART_TAPER, 4, -28, 1, 14, { 0x70b040ff, 0x408020ff, ART_FOOT(2, -3) } },
        { ART_SOFT + ART_LEAF, 13, -27, 11, 6, { 0x78d050ff } },
        { ART_SHADED + ART_BALL, -9, 4, 22, 19, { 0x68c848ff } },
        { ART_SHADED + ART_BALL, 10, 0, 21, 18, { 0x70d850ff } },
        { ART_SOFT + ART_GLOW, 0, 10, 14, 9, { 0x20601060 } },
        { ART_OVAL, -14, -4, 3, 2, { 0xffffffb0 } },
    };
#define PRODUCT(x)  { x, ARRAY_COUNT(x) }
    static const struct { const ArtPiece* pieces; int count; } kProducts[] = {
        [SHAPE_BOTTLE] = PRODUCT(kBottle),
        [SHAPE_NUT] = PRODUCT(kNut),
        [SHAPE_ROCK] = PRODUCT(kRock),
        [SHAPE_MASK] = PRODUCT(kMask),
        [SHAPE_BOMB] = PRODUCT(kBomb),
        [SHAPE_SHIELD] = PRODUCT(kShield),
        [SHAPE_BEAN] = PRODUCT(kBean),
    };
#undef PRODUCT

    /* Its shadow on the floor, then the product */
    Art_Oval(dl, cx, cy + 40, 30, 6, 0x00000050);
    Art_Pieces(dl, kProducts[ad->shape].pieces, kProducts[ad->shape].count, cx, cy, 1.f);
    if (ad->shape == SHAPE_BOTTLE)
    {
        /* The label, in the ad's colors, and the glass's shine */
        Art_Panel(dl, cx - 19, cy - 4, cx + 19, cy + 20, Art_Shade(ad->fg, 0.2f), Art_Shade(ad->fg, -0.3f), Art_Shade(ad->fg, -0.6f));
        Art_Badge(dl, ART_STAR, cx, cy + 8, 9, Art_Shade(ad->bg, 0.3f));
        Art_Gradient(dl, cx - 14, cy - 15, cx - 10, cy + 32, 0xffffffe0, 0xffffff50);
    }
    if (ad->shape == SHAPE_BOMB)
    {
        Art_Glow(dl, cx + 18, cy - 38, 18, 0xffa020c0);
        Art_Icon(dl, ART_SPARK, cx + 18, cy - 38, (gChaosState.ticks & 2) ? 15 : 10, 0xffe880ff);
    }
}

static void Tv_Fit(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, f32 room, int style)
{
    f32 w;

    w = Art_TextWidth(str, size);
    if (w > room)
        size *= room / w;
    if (x < 0)
        x = (SCREEN_W - Art_TextWidth(str, size)) * 0.5f;
    Art_Text(dl, x, y, str, rgba, size, style);
}

static void Tv_DrawCommercial(Gfx** dl)
{
    static const u32 kBars[7] = { 0xc0c0c0ff, 0xc0c000ff, 0x00c0c0ff, 0x00c000ff, 0xc000c0ff, 0xc00000ff, 0x0000c0ff };
    static const u32 kLow[4] = { 0x00214cff, 0xffffffff, 0x32006aff, 0x101010ff };
    const TvAd* ad;
    int t;
    int bob;
    s16 a;

    if (sTv.adStep < AD_INTRO)
    {
        /* "We'll be right back" over the test card */
        for (int i = 0; i < 7; ++i)
        {
            Art_Fill(dl, i * SCREEN_W / 7, 0, (i + 1) * SCREEN_W / 7, 160, kBars[i]);
            Art_Fill(dl, i * SCREEN_W / 7, 160, (i + 1) * SCREEN_W / 7, 176, (i & 1) ? 0x101010ff : kBars[6 - i]);
        }
        for (int i = 0; i < 4; ++i)
            Art_Fill(dl, i * 57, 176, i < 3 ? (i + 1) * 57 : SCREEN_W, SCREEN_H, kLow[i]);
        Art_Panel(dl, 24, 94, 296, 146, 0x181820f0, 0x000000f0, 0xffffff50);
        Tv_Fit(dl, -1, 108, "WE'LL BE RIGHT BACK", 0xffffffff, 22.f, 260.f, ART_TITLE);
        return;
    }
    if (sTv.adStep >= AD_MAIN)
    {
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
        Tv_Fit(dl, -1, 110, "And now, back to the adventure.", 0xffffffff, 14.f, 300.f, ART_SHADOW);
        return;
    }
    ad = &kAds[sTv.ad];
    t = sTv.adStep - AD_INTRO;
    bob = (int)(Math_SinS((s16)(t * 0x900)) * 6.f);
    Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, Art_Shade(ad->bg, 0.3f), Art_Shade(ad->bg, -0.5f));
    /* The nineties: print dots gliding by, a stripe behind the words, rays turning behind the product */
    Art_Flow(dl, ART_DOTS, 0, 52, SCREEN_W, SCREEN_H, t * 0.4f, t * 0.2f, 1.f, (Art_Shade(ad->bg, 0.5f) & 0xffffff00) | 0x48);
    for (int k = 0; k < 12; ++k)
    {
        a = (s16)(k * 0x1555 + t * 0xc0);
        for (int i = 0; i < 2; ++i)
            Art_Line(dl, 90 + Math_SinS(a) * (34 + i * 22), 124 + Math_CosS(a) * (34 + i * 22), 90 + Math_SinS(a) * (56 + i * 22), 124 + Math_CosS(a) * (56 + i * 22), 9.f + i * 5.f,
                (Art_Shade(ad->bg, 0.6f) & 0xffffff00) | (i ? 0x18 : 0x30));
    }
    Art_Glow(dl, 90, 124, 74, (Art_Shade(ad->bg, 0.7f) & 0xffffff00) | 0xb0);
    Art_Oval(dl, 90, 166, 48, 9, 0x00000040);
    Art_Oval(dl, 90, 163, 46, 8, Art_Shade(ad->bg, 0.45f));
    Art_Oval(dl, 90, 161.5f, 42, 6, Art_Shade(ad->bg, 0.7f));
    Art_Gradient(dl, 0, 0, SCREEN_W, 52, 0x00000090, 0x00000020);
    Tv_Fit(dl, -1, 12, ad->name, ad->fg, 24.f, 300.f, ART_TITLE);
    Tv_DrawProduct(dl, ad, 90, 124 + bob);
    if (t > 15)
        Tv_Fit(dl, 150, 88, ad->line1, ad->fg, 13.f, 164.f, ART_SHADOW);
    if (t > 35)
        Tv_Fit(dl, 150, 106, ad->line2, ad->fg, 13.f, 164.f, ART_SHADOW);
    if (t > 55)
    {
        /* The price, in a starburst */
        for (int i = 0; i < 3; ++i)
        {
            for (int k = 0; k < 18; ++k)
            {
                a = (s16)(k * 0xe39);
                Art_Line(dl, 236 + Math_SinS(a) * 44, 160 + Math_CosS(a) * 14, 236 + Math_SinS(a) * (62 - i * 3), (i ? 160 : 163) + Math_CosS(a) * (29 - i * 3), 6.f - i, i == 0 ? 0x00000050 : i == 1 ? 0xb01010ff : 0xf83020ff);
            }
        }
        Art_Oval(dl, 236, 160, 52, 19, 0xf83020ff);
        Art_Oval(dl, 236, 160, 49, 16.5f, 0xd89010ff);
        Art_Oval(dl, 236, 159, 48, 15.5f, 0xffe848ff);
        Art_Glow(dl, 222, 152, 22, 0xffffffa0);
        Tv_Fit(dl, 236 - Art_TextWidth(ad->price, 15.f) * 0.5f, 152, ad->price, 0xc01010ff, 15.f, 96.f, ART_SHINE);
    }
    if (t > 75 && (gChaosState.ticks & 4))
    {
        Art_Glow(dl, SCREEN_W / 2, 204, 70, 0xffffff40);
        Tv_Fit(dl, -1, 190, "BUY NOW!", 0xffffffff, 28.f, 300.f, ART_TITLE);
    }
    Tv_Fit(dl, -1, SCREEN_H - 16, "Not available in all kingdoms.", (ad->fg & 0xffffff00) | 0xa0, 9.f, 300.f, 0);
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
    Pack_Camera(play, &head, &eye, 0);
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
    Pack_Camera(play, &at, &sTv.cutEye, 1);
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
    int cx;
    int cy;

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
    /* Pitch dark past the beam, darker and darker toward its edge, a warm light in it */
    Art_Dark(dl, cx, cy, 120, 93, 0x000000f8);
    Art_Glow(dl, cx, cy, 72, 0xfff0c01c);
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
    if (sTv.newsX + Art_TextWidth(Tv_NewsText(sTv.news), NEWS_SIZE) < NEWS_LEFT)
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
    char one[2];
    char buf[64];
    f32 x;
    f32 w;
    int i;
    int n;

    text = Tv_NewsText(sTv.news);
    /* The ticker's band, lit from above */
    Art_Gradient(dl, 0, NEWS_Y - 9, SCREEN_W, NEWS_Y - 4, 0x00000000, 0x00000070);
    Art_Gradient(dl, 0, NEWS_Y - 3, SCREEN_W, NEWS_Y + 6, 0x4888e8f8, 0x2458b0f8);
    Art_Gradient(dl, 0, NEWS_Y + 6, SCREEN_W, NEWS_Y + 15, 0x18408cf8, 0x0c2868f8);
    Art_Fill(dl, 0, NEWS_Y - 4, SCREEN_W, NEWS_Y - 3, 0xd0e8ffff);
    Art_Fill(dl, 0, NEWS_Y + 15, SCREEN_W, NEWS_Y + 16, 0x04103cff);
    /* The letters that show, right of the label: skip the ones gone past it */
    one[1] = 0;
    x = sTv.newsX;
    for (i = 0; text[i]; ++i)
    {
        one[0] = text[i];
        w = Art_TextWidth(one, NEWS_SIZE);
        if (x + w > NEWS_LEFT)
            break;
        x += w;
    }
    for (n = 0; text[i + n] && n < (int)sizeof(buf) - 1; ++n)
        buf[n] = text[i + n];
    buf[n] = 0;
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, NEWS_LEFT, 0, SCREEN_W, SCREEN_H);
    Art_Text(dl, x, NEWS_Y, buf, 0xffffffff, NEWS_SIZE, ART_SHADOW);
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* The label, and the channel's bug */
    Art_Gradient(dl, NEWS_LEFT, NEWS_Y - 3, NEWS_LEFT + 5, NEWS_Y + 15, 0x00000060, 0x00000060);
    Art_Gradient(dl, 0, NEWS_Y - 5, NEWS_LEFT, NEWS_Y + 6, 0xff6858ff, 0xe02820ff);
    Art_Gradient(dl, 0, NEWS_Y + 6, NEWS_LEFT, NEWS_Y + 16, 0xc81410ff, 0x980808ff);
    Art_Fill(dl, NEWS_LEFT - 1, NEWS_Y - 5, NEWS_LEFT, NEWS_Y + 16, 0xffffffff);
    Art_Text(dl, 5, NEWS_Y, "BREAKING", 0xffffffff, 12.f, ART_SHADOW);
    /* The channel: a globe with its lines, its name, LIVE */
    Art_Panel(dl, SCREEN_W - 66, NEWS_Y - 25, SCREEN_W - 8, NEWS_Y - 7, 0xff5848ff, 0x980808ff, 0xffffffff);
    Art_Badge(dl, ART_BALL, SCREEN_W - 57, NEWS_Y - 16, 6.5f, 0x60b0ffff);
    Art_Ring(dl, SCREEN_W - 57, NEWS_Y - 16, 6.f, 0.8f, 0xffffff90);
    Art_Fill(dl, SCREEN_W - 63, NEWS_Y - 16.4f, SCREEN_W - 51, NEWS_Y - 15.6f, 0xffffff90);
    Art_Fill(dl, SCREEN_W - 57.4f, NEWS_Y - 22, SCREEN_W - 56.6f, NEWS_Y - 10, 0xffffff90);
    Art_Mark(dl, SCREEN_W - 30, NEWS_Y - 16, "HNN", 0xffffffff, 13.f, ART_SHADOW);
    Art_Lamp(dl, SCREEN_W - 73, NEWS_Y - 16, 3.4f, 0xff3030ff, (gChaosState.ticks / 16) & 1);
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
        Pack_Mono(0x9bbc0fff, 0x30);
    if (sTv.adStep)
        Pack_FullScreen(play);
    if (Pack_Running(CHAOS_GIANT_HUD))
        Pack_HideHud(play);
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

const ChaosPart kMemeTv = {
    .canPick  = Tv_CanPick,
    .start    = Tv_Start,
    .fire     = Tv_Fire,
    .busy     = Tv_Busy,
    .end      = Tv_End,
    .update   = Tv_Update,
    .newScene = Tv_NewScene,
    .preDraw  = Tv_PreDraw,
    .drawHud  = Tv_DrawHud,
};
