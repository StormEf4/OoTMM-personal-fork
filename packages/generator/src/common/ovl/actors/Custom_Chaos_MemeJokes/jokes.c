/*
 * Fork: Chaos Mode's "Meme" packs (see meme_local.h): the memes. To Be
 * Continued, Much Wow, Emergency Meeting, Wide Link, Stonks, Wait That's
 * Illegal, Over 9000, Directed By, Deep Fried, Touch Grass and the
 * Unskippable Cutscene.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Meme/meme_local.h"

#define TBC_FREEZE      (5 * FPS)
#define WOW_MAX         8
#define MEET_ALARM      (2 * FPS)               /* Emergency Meeting: the alarm... */
#define MEET_VOTE       (MEET_ALARM + 7 * FPS)  /* ...then the vote, until this frame... */
#define MEET_EJECT      (MEET_VOTE + 3 * FPS)   /* ...then the ejection */
#define MEET_MAX        8
#define STONK_POINTS    24
#define ILLEGAL_WAIT    8
#define POWER_GOAL      9000
#define LAUNCH_TIME     24
#define DIR_ZOOM        (3 * FPS)               /* Directed By: the zoom on his face... */
#define DIR_CARD        (DIR_ZOOM + 7 * FPS / 2)    /* ...the black card... */
#define DIR_TITLE       (DIR_CARD + 2 * FPS)    /* ...the show's title... */
#define DIR_CAST_TIME   (FPS + FPS / 4)         /* ...one cast card each... */
#define DIR_CAST_COUNT  10
#define DIR_END         (DIR_TITLE + DIR_CAST_TIME * DIR_CAST_COUNT + FPS)
#define CUT_TIME        (10 * FPS)
#define FLARES          4

typedef struct
{
    s16 x;
    s16 y;
    u8  word;
    u8  life;
    u8  color;
}
JokeWow;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      enemy;
    Vec3f   pos;        /* Where it really is, while it is drawn in the circle */
    s16     yaw;
}
JokeMember;

typedef struct
{
    s16 x;
    s16 y;
    u8  life;
    u8  size;
}
JokeFlare;

static struct
{
    /* To Be Continued */
    u16         tbcWait;
    u8          tbcLeft;
    /* Much Wow */
    JokeWow     wows[WOW_MAX];
    u8          wowWait;
    /* Emergency Meeting */
    u16         meetStep;
    JokeMember  members[MEET_MAX];
    u8          memberCount;
    s8          victim;         /* Which member, -1: Link */
    u8          votes[MEET_MAX + 1];
    /* Stonks */
    s16         stonks[STONK_POINTS];
    u8          stonkCount;
    u8          stonkTick;
    u8          stonkShow;
    s16         stonkLast;
    /* Wait, That's Illegal */
    Vec3f       safePos;
    u8          safeSet;
    u8          illegalWait;
    u8          illegalText;
    Vec3f       illegalPos;
    /* Over 9000 */
    s32         power;
    u8          charged;
    u8          overText;
    Actor*      launched;
    s16         launchedId;
    u8          launchStep;
    Vec3f       launchFrom;
    Vec3f       launchTo;
    /* Directed By */
    u16         dirStep;
    s16         dirYaw;
    /* Deep Fried */
    u8          envSaved;
    s16         envBase[9];
    JokeFlare   flares[FLARES];
    /* Touch Grass */
    u8          grassTick;
    u8          onGrass;
    /* Unskippable Cutscene */
    u16         cutStep;
    u8          cutKind;
    u8          cutNope;
    s16         cutYaw;
}
sJoke;

static const char* const kWows[] = {
    "wow", "such hero", "very sword", "much rupee", "so green", "many heart", "very brave",
    "amaze", "such skill", "very hyrule", "much " FAIRY_NAME, "so pointy", "wow", "excite",
};

/* Directed By: the cast of the show, and who they play */
static const char* const kCast[][2] = {
    { "LINK", "as The Hero" },
    { "ZELDA", "as The Princess" },
    { "SARIA", "as The Best Friend" },
    { "MALON", "as The Farm Girl" },
    { "DARUNIA", "as The Big Brother" },
    { "SKULL KID", "as The Troublemaker" },
    { "TATL", "as The Fairy Sidekick" },
    { "TINGLE", "as The Neighbor" },
    { "KAFEI & ANJU", "as The Couple Upstairs" },
    { "GANONDORF", "as The Landlord" },
    { "THE MOON", "as Itself" },
    { "BEEDLE", "as The Salesman" },
};

/* One of these has stopped everything */
static int Joke_Stops(void)
{
    return sJoke.tbcLeft || sJoke.meetStep || sJoke.dirStep || sJoke.cutStep;
}

/*
 * To Be Continued
 */
static void Joke_Tbc(PlayState* play, Player* link, Input* input)
{
    if (sJoke.tbcLeft)
    {
        sJoke.tbcLeft--;
        Pack_FreezeAll(play, 2, 1);
        Meme_BlockInput(input);
        if (!sJoke.tbcLeft)
            sJoke.tbcWait = (15 + Pack_Rand(11)) * FPS;
        return;
    }
    if (!gChaosState.ctrl || !link)
        return;
    if (sJoke.tbcWait)
    {
        sJoke.tbcWait--;
        return;
    }
    if (Pack_Taken() || Joke_Stops())
        return;
    sJoke.tbcLeft = TBC_FREEZE;
    PlaySound(NA_SE_SY_TRE_BOX_APPEAR);
}

static void Joke_DrawTbc(Gfx** dl)
{
    f32 in;
    f32 x;
    f32 half;
    int t;

    t = TBC_FREEZE - sJoke.tbcLeft;
    in = (t < 10) ? t / 10.f : 1.f;
    /* The picture yellows like old paper */
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xc08020ff & (0xffffff00 | (int)(in * 0x48)));
    Art_Vignette(dl, 0.35f, 0x30180000 | (int)(in * 0xb0));
    /* The arrow slides in from the left, slowing down, its point to the left: rim, then parchment */
    in = 1.f - (1.f - in) * (1.f - in);
    x = -190.f + in * 200.f;
    for (int pass = 0; pass < 2; ++pass)
    {
        u32 top = pass ? 0xf0dca0ff : 0x2c1c08ff;
        u32 bottom = pass ? 0xb08c48ff : 0x2c1c08ff;
        f32 rim = pass ? 0.f : 2.f;

        for (int i = 0; i < 22; ++i)
        {
            half = (i + 1) * 0.95f + rim;
            Art_Gradient(dl, x + i - rim, 201 - half, x + i + 1 + rim, 201 + half, top, bottom);
        }
        Art_Gradient(dl, x + 22 - rim, 201 - 12 - rim, x + 184 + rim, 201 + 12 + rim, top, bottom);
    }
    /* Old paper: its grain, a line along its edges */
    Art_Flow(dl, ART_PAPER, x + 12, 189, x + 184, 213, 0.f, 0.f, 0.6f, 0x50300850);
    Art_Fill(dl, x + 24, 191, x + 181, 192, 0x6a4a1890);
    Art_Fill(dl, x + 24, 210, x + 181, 211, 0x6a4a1890);
    Art_Mark(dl, x + 100, 201, "To Be Continued", 0x3a2408ff, 19.f, ART_DARK_INK);
}

/*
 * Much Wow
 */
static void Joke_Wow(void)
{
    JokeWow* w;

    for (int i = 0; i < WOW_MAX; ++i)
    {
        w = &sJoke.wows[i];
        if (!w->life)
            continue;
        w->life--;
        if (w->life & 1)
            w->y--;
    }
    if (sJoke.wowWait)
    {
        sJoke.wowWait--;
        return;
    }
    sJoke.wowWait = 10 + Pack_Rand(10);
    for (int i = 0; i < WOW_MAX; ++i)
    {
        w = &sJoke.wows[i];
        if (w->life)
            continue;
        w->word = Pack_Rand(ARRAY_COUNT(kWows));
        w->x = 10 + Pack_Rand(SCREEN_W - 110);
        w->y = 30 + Pack_Rand(SCREEN_H - 70);
        w->life = 40 + Pack_Rand(20);
        w->color = Pack_Rand(7);
        break;
    }
}

static void Joke_DrawWow(Gfx** dl)
{
    JokeWow* w;
    f32 size;
    u32 a;

    for (int i = 0; i < WOW_MAX; ++i)
    {
        w = &sJoke.wows[i];
        if (!w->life)
            continue;
        a = (w->life < 10) ? w->life * 25 : 255;
        /* Every word its own size, "wow" the biggest */
        size = (w->word == 0 || w->word == 12) ? 26.f : 13.f + (w->word * 5 % 4) * 2.f;
        Art_Text(dl, w->x, w->y, kWows[w->word], (kPackColors[w->color] & 0xffffff00) | a, size, ART_TITLE);
    }
}

/*
 * Emergency Meeting
 */
static int Joke_MeetFire(PlayState* play, Player* link)
{
    int enemies;
    f32 d;

    if (!Pack_Standing(link) || Joke_Stops())
        return 0;
    sJoke.memberCount = 0;
    enemies = 0;
    for (int cat = 0; cat < ACTORCAT_MAX && sJoke.memberCount < MEET_MAX; ++cat)
    {
        if (cat != ACTORCAT_ENEMY && cat != ACTORCAT_NPC)
            continue;
        for (Actor* a = play->actorCtx.actors[cat].first; a && sJoke.memberCount < MEET_MAX; a = a->next)
        {
            if (!a->update || !a->draw)
                continue;
            if (cat == ACTORCAT_ENEMY && !Pack_LiveEnemy(a))
                continue;
            d = Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos);
            if (d > 1500.f)
                continue;
            sJoke.members[sJoke.memberCount].actor = a;
            sJoke.members[sJoke.memberCount].id = a->id;
            sJoke.members[sJoke.memberCount].enemy = (cat == ACTORCAT_ENEMY);
            sJoke.memberCount++;
            if (cat == ACTORCAT_ENEMY)
                enemies++;
        }
    }
    /* An enemy most of the time; else Link himself */
    sJoke.victim = -1;
    if (enemies && Pack_Rand(4))
    {
        do
            sJoke.victim = Pack_Rand(sJoke.memberCount);
        while (!sJoke.members[sJoke.victim].enemy);
    }
    for (int i = 0; i <= MEET_MAX; ++i)
        sJoke.votes[i] = 0;
    sJoke.meetStep = 1;
    PlaySound(SFX_ALARM);
    return 1;
}

static int Joke_MemberOk(PlayState* play, JokeMember* m)
{
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        if (cat != ACTORCAT_ENEMY && cat != ACTORCAT_NPC)
            continue;
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a == m->actor)
                return a->update != NULL && a->id == m->id;
        }
    }
    return 0;
}

static void Joke_Meet(PlayState* play, Player* link, Input* input)
{
    JokeMember* v;
    int who;

    if (!sJoke.meetStep)
        return;
    sJoke.meetStep++;
    if (sJoke.meetStep < MEET_EJECT || sJoke.victim >= 0)
    {
        Pack_FreezeAll(play, 2, sJoke.meetStep < MEET_VOTE);
        Meme_BlockInput(input);
    }
    if (sJoke.meetStep < MEET_ALARM && (sJoke.meetStep % 10) == 0)
        PlaySound(SFX_ALARM);
    if (sJoke.meetStep >= MEET_ALARM && sJoke.meetStep < MEET_VOTE - FPS && (sJoke.meetStep % 12) == 0)
    {
        /* A vote: mostly for the one who is out */
        who = (Pack_Rand(3) == 0) ? Pack_Rand(sJoke.memberCount + 1) : sJoke.victim + 1;
        if (sJoke.votes[who] < 9)
            sJoke.votes[who]++;
        PlaySound(SFX_CURSOR);
    }
    if (sJoke.meetStep >= MEET_VOTE)
        PlaySound(SFX_HEAVEN);
    if (sJoke.meetStep == MEET_VOTE)
    {
        if (sJoke.victim < 0)
        {
            /* Link is out: into the sky he goes */
            link->actor.velocity.y = 22.f;
            ChaosLink_SafeFall();
            Pack_Voice(link, VOICE_FALL);
        }
    }
    if (sJoke.meetStep == MEET_EJECT)
    {
        if (sJoke.victim >= 0)
        {
            v = &sJoke.members[sJoke.victim];
            if (Joke_MemberOk(play, v) && Meme_EnemyOk(play, v->actor))
                Meme_Defeat(play, v->actor, ARROW_LIGHT);
        }
        sJoke.meetStep = 0;
    }
}

/* Drawn in a circle around Link, facing him (and the one ejected, flying up) */
static void Joke_MeetPreDraw(PlayState* play)
{
    Player* link;
    JokeMember* m;
    s16 angle;
    int t;

    link = GET_PLAYER(play);
    if (!link || sJoke.meetStep < MEET_ALARM)
        return;
    for (int i = 0; i < sJoke.memberCount; ++i)
    {
        m = &sJoke.members[i];
        if (!Joke_MemberOk(play, m))
        {
            m->actor = NULL;
            continue;
        }
        m->pos = m->actor->world.pos;
        m->yaw = m->actor->shape.rot.y;
        angle = (s16)(i * 0x10000 / sJoke.memberCount);
        m->actor->world.pos.x = link->actor.world.pos.x + Math_SinS(angle) * 95.f;
        m->actor->world.pos.z = link->actor.world.pos.z + Math_CosS(angle) * 95.f;
        m->actor->world.pos.y = link->actor.world.pos.y;
        m->actor->shape.rot.y = angle + 0x8000;
        if (i == sJoke.victim && sJoke.meetStep >= MEET_VOTE)
        {
            t = sJoke.meetStep - MEET_VOTE;
            m->actor->world.pos.y += t * t * 1.2f;
            m->actor->shape.rot.y += (s16)(t * 0x1800);
        }
    }
}

static void Joke_MeetPostDraw(PlayState* play)
{
    JokeMember* m;

    if (sJoke.meetStep < MEET_ALARM)
        return;
    for (int i = 0; i < sJoke.memberCount; ++i)
    {
        m = &sJoke.members[i];
        if (!m->actor)
            continue;
        m->actor->world.pos = m->pos;
        m->actor->shape.rot.y = m->yaw;
    }
}

/* A villager in a hood and a wooden mask, at (x, y), k times its size (about 20 high) */
static void Joke_Masked(Gfx** dl, f32 x, f32 y, f32 k, u32 color)
{
    /* (Ten times its size) */
    static const ArtPiece kMask[] = {
        { ART_OVAL, 0, -30, 48, 54, { 0x3c200cff } },
        { ART_SHADED + ART_BALL, 0, -33, 41, 47, { 0xf0c088ff } },
        { ART_SOFT + ART_WOOD, -28, -66, 28, 0, { 0x60300840 } },
        { ART_OVAL | ART_MIRROR, 18, -40, 12, 16, { 0x100804ff } },
        { ART_OVAL | ART_MIRROR, 15, -45, 3, 5, { 0xffffffd0 } },
        { ART_OVAL | ART_MIRROR, 28, -16, 9, 7, { 0xd84030ff } },
        { ART_TAPER, 0, -62, 5, 14, { 0xd84030ff, 0xa02818ff, ART_FOOT(1, 0) } },
        { ART_OVAL, 0, -5, 11, 5, { 0x100804ff } },
    };
    u32 dark;

    dark = Art_Shade(color, -0.5f);
    /* The cloak, wide at the ground, its hood coming to a point; folds in it */
    Art_Oval(dl, x, y + 11.f * k, 9.5f * k, 2.2f * k, 0x00000060);
    Art_Taper(dl, x, y - 14.f * k, 0.6f * k, 8.4f * k, 25.f * k, 0.f, dark, Art_Shade(dark, -0.4f));
    Art_Oval(dl, x, y - 3.f * k, 6.6f * k, 7.4f * k, dark);
    Art_Taper(dl, x, y - 12.f * k, 0.4f * k, 7.2f * k, 22.f * k, 0.f, Art_Shade(color, 0.25f), Art_Shade(color, -0.35f));
    Art_Badge(dl, ART_BALL, x, y - 3.4f * k, 6.6f * k, Art_Shade(color, 0.2f));
    for (int i = -1; i <= 1; ++i)
        Art_Line(dl, x + i * 1.6f * k, y + 4.f * k, x + i * 3.6f * k, y + 9.6f * k, 0.8f * k, Art_Shade(color, -0.45f));
    Art_Pieces(dl, kMask, ARRAY_COUNT(kMask), x, y, k * 0.1f);
}

static void Joke_DrawMeet(Gfx** dl)
{
    char buf[24];
    f32 x;
    f32 pulse;
    int y;
    int n;
    int e;

    if (sJoke.meetStep < MEET_ALARM)
    {
        /* The alarm: red light sweeping in from the edges, a torn black band with the news */
        pulse = 0.5f + 0.5f * Math_SinS(sJoke.meetStep * 0x1800);
        Art_Vignette(dl, 0.8f, 0xe0000000 | (int)(90 + pulse * 150));
        x = (sJoke.meetStep < 6) ? (6 - sJoke.meetStep) * 50.f : 0.f;
        Art_Gradient(dl, -x, 72, SCREEN_W - x, 164, 0x480404f0, 0x080000f0);
        /* Warning stripes sliding along it */
        for (int i = 0; i < 22; ++i)
        {
            Art_Taper(dl, i * 16 - x - (sJoke.meetStep & 15), 74, 4, 4, 5, -5, 0xf0c020d0, 0xb88010d0);
            Art_Taper(dl, i * 16 + x - 16 + (sJoke.meetStep & 15), 157, 4, 4, 5, -5, 0xf0c020d0, 0xb88010d0);
        }
        Art_Gradient(dl, -x, 69, SCREEN_W - x, 73, 0xffffffff, 0xff4040ff);
        Art_Gradient(dl, x, 163, SCREEN_W + x, 167, 0xff4040ff, 0xffffffff);
        for (int i = -1; i <= 1; i += 2)
        {
            Art_Glow(dl, SCREEN_W / 2 + i * 132 + x, 118, 44, 0xff202000 | (int)(pulse * 200));
            Joke_Masked(dl, SCREEN_W / 2 + i * 132 + x, 118, 1.9f, (i < 0) ? 0xe03030ff : 0x3070e0ff);
        }
        Art_Text(dl, (SCREEN_W - Art_TextWidth("EMERGENCY", 34.f)) * 0.5f - x, 80, "EMERGENCY", 0xff4848ff, 34.f, ART_TITLE);
        Art_Text(dl, (SCREEN_W - Art_TextWidth("MEETING", 34.f)) * 0.5f + x, 118, "MEETING", 0xffffffff, 34.f, ART_TITLE);
        return;
    }
    if (sJoke.meetStep < MEET_VOTE)
    {
        /* The tablet: a row for everyone, the votes as little masks */
        n = 54 + 17 * (sJoke.memberCount + 1);
        Art_Panel(dl, 176, 50, 316, n + 24, 0x606870ff, 0x30363cff, 0x101418ff);
        Art_Panel(dl, 181, 55, 311, n + 19, 0xd8ecfcf8, 0x90b0ccf8, 0x182028ff);
        /* Its button, the glass's light */
        Art_Badge(dl, ART_KNOB, 313.5f, (n + 74) * 0.5f, 1.9f, 0x404850ff);
        Art_Taper(dl, 220, 57, 10, 10, n - 40, -20, 0xffffff38, 0xffffff08);
        Art_Text(dl, 246 - Art_TextWidth("Who is sus?", 13.f) * 0.5f, 56, "Who is sus?", 0x18242cff, 13.f, ART_DARK_INK);
        y = 71;
        e = 0;
        n = 0;
        for (int i = -1; i < sJoke.memberCount; ++i)
        {
            if (i < 0)
                Meme_Copy(buf, "Link");
            else if (sJoke.members[i].enemy)
            {
                Meme_Copy(buf, "Enemy ");
                Meme_Number(buf + 6, ++e);
            }
            else
            {
                Meme_Copy(buf, "Person ");
                Meme_Number(buf + 7, ++n);
            }
            Art_Panel(dl, 185, y, 307, y + 15, 0xffffffff, 0xe0e8f0ff, 0x60788cff);
            Joke_Masked(dl, 194, y + 7, 0.55f, (i < 0) ? 0x40b040ff : kPackColors[i & 7]);
            Art_Text(dl, 203, y + 1, buf, 0x202830ff, 12.f, 0);
            for (int v = 0; v < sJoke.votes[i + 1]; ++v)
                Joke_Masked(dl, 302 - (sJoke.votes[i + 1] - 1 - v) * 6, y + 8, 0.45f, kPackColors[(i + v + 3) & 7]);
            y += 17;
        }
        return;
    }
    /* Out into space: stars going by, whoever it was drifting off */
    n = sJoke.meetStep - MEET_VOTE;
    Art_Gradient(dl, 0, 72, SCREEN_W, 168, 0x04040cf4, 0x0c1024f4);
    Art_Fill(dl, 0, 71, SCREEN_W, 72, 0x8090b0ff);
    Art_Fill(dl, 0, 168, SCREEN_W, 169, 0x8090b0ff);
    for (int i = 0; i < 26; ++i)
    {
        x = (i * 67 + n * (1 + i % 3)) % (SCREEN_W + 8) - 4;
        Art_Icon(dl, ART_SPARK, x, 76 + (i * 37) % 88, 1.5f + i % 3, 0xffffffd0);
    }
    Joke_Masked(dl, -20 + n * 6, 106 + Math_SinS(n * 0x500) * 8.f, 1.7f, (sJoke.victim < 0) ? 0x40b040ff : 0xe03030ff);
    if (sJoke.victim < 0)
    {
        Art_Text(dl, (SCREEN_W - Art_TextWidth("Link was ejected.", 18.f)) * 0.5f, 104, "Link was ejected.", 0xffffffff, 18.f, ART_OUTLINE);
        Meme_TextCentered(dl, 130, "Link was not The Impostor.", 0xc0c8d8ff);
    }
    else
    {
        Art_Text(dl, (SCREEN_W - Art_TextWidth("The enemy was ejected.", 18.f)) * 0.5f, 104, "The enemy was ejected.", 0xffffffff, 18.f, ART_OUTLINE);
        Meme_TextCentered(dl, 130, "It was The Impostor.", 0xff7070ff);
    }
}

/*
 * Stonks
 */
static void Joke_StonkPoint(void)
{
    if (sJoke.stonkCount < STONK_POINTS)
        sJoke.stonks[sJoke.stonkCount++] = gSave.info.playerData.rupees;
    else
    {
        for (int i = 1; i < STONK_POINTS; ++i)
            sJoke.stonks[i - 1] = sJoke.stonks[i];
        sJoke.stonks[STONK_POINTS - 1] = gSave.info.playerData.rupees;
    }
}

static void Joke_Stonks(void)
{
    s16 rupees;
    s16 step;

    if (!gChaosState.ctrl || ++sJoke.stonkTick < FPS)
        return;
    sJoke.stonkTick = 0;
    rupees = gSave.info.playerData.rupees;
    step = rupees / 8;
    if (step < 3)
        step = 3;
    step = Pack_Rand(step + 1);
    if (step < 1)
        step = 1;
    if (Pack_Rand(2))
        step = -step;
    Pack_AddRupees(step);
    sJoke.stonkLast = step;
    PlaySound(step > 0 ? SFX_RUPEE_COUNT : SFX_CANCEL);
    Joke_StonkPoint();
}

static void Joke_StonksEnd(void)
{
    s16 rupees;
    s16 step;

    /* The market closes on a big move, up or down */
    rupees = gSave.info.playerData.rupees;
    step = rupees / 4 + Pack_Rand(rupees / 4 + 10);
    if (Pack_Rand(2))
        step = -step;
    Pack_AddRupees(step);
    sJoke.stonkLast = step;
    Joke_StonkPoint();
    sJoke.stonkShow = 3 * FPS;
    PlaySound(step > 0 ? SFX_ITEM : SFX_ERROR);
}

/* The market's arrow: up (or down) to the right, with a thicker dark one behind it */
static void Joke_StonkArrow(Gfx** dl, f32 x, f32 y, f32 k, int up, u32 color)
{
    static const s8 kZig[][2] = { { -50, 26 }, { -22, 2 }, { -6, 14 }, { 36, -26 } };
    f32 s;

    s = up ? k : -k;
    /* Its shadow, its dark rim, itself, the light along its top */
    for (int pass = 0; pass < 4; ++pass)
    {
        u32 c = pass == 0 ? 0x00000050 : pass == 1 ? Art_Shade(color, -0.7f) : pass == 2 ? color : Art_Shade(color, 0.6f);
        f32 thick = pass == 0 ? 7.f * k + 5.f : pass == 1 ? 7.f * k + 4.f : pass == 2 ? 7.f * k : 1.6f * k;

        if (pass == 0)
            y += 4.f;
        else if (pass == 1)
            y -= 4.f;
        else if (pass == 3)
            y -= 2.f * k;
        for (int i = 1; i < ARRAY_COUNT(kZig); ++i)
            Art_Line(dl, x + kZig[i - 1][0] * k, y + kZig[i - 1][1] * s, x + kZig[i][0] * k, y + kZig[i][1] * s, thick, c);
        /* The head: its corner at the tip, both its edges along the axes */
        Art_Line(dl, x + 12.f * k, y - 28.f * s, x + 38.f * k, y - 28.f * s, thick, c);
        Art_Line(dl, x + 38.f * k, y - 28.f * s, x + 38.f * k, y - 2.f * s, thick, c);
    }
}

static void Joke_DrawStonks(Gfx** dl, int live)
{
    char buf[16];
    s16 lo;
    s16 hi;
    f32 x0;
    f32 y0;
    f32 x;
    f32 y;
    f32 px;
    f32 py;
    int up;
    u32 color;

    x0 = 204;
    y0 = 98;
    lo = hi = sJoke.stonkCount ? sJoke.stonks[0] : 0;
    for (int i = 0; i < sJoke.stonkCount; ++i)
    {
        if (sJoke.stonks[i] < lo)
            lo = sJoke.stonks[i];
        if (sJoke.stonks[i] > hi)
            hi = sJoke.stonks[i];
    }
    if (hi == lo)
        hi = lo + 1;
    up = sJoke.stonkLast >= 0;
    color = up ? 0x48e070ff : 0xff5048ff;
    /* The screen: a title strip, a grid, the line with its shade below */
    Art_Panel(dl, x0, y0, x0 + 108, y0 + 66, 0x182838f0, 0x0a1018f0, 0x7898b8ff);
    Art_Gradient(dl, x0 + 2, y0 + 2, x0 + 106, y0 + 15, 0x2c4864ff, 0x1c3044ff);
    Meme_Copy(buf, up ? "HYRL +" : "HYRL ");
    Meme_Number(buf + strlen(buf), sJoke.stonkLast);
    Art_Text(dl, x0 + 5, y0 + 2, buf, 0xffffffff, 12.f, ART_SHADOW);
    Art_Triangle(dl, x0 + 97, up ? y0 + 4 : y0 + 13, 5.f, up ? 9.f : -9.f, color);
    for (int i = 0; i < 4; ++i)
        Art_Fill(dl, x0 + 4, y0 + 22 + i * 13, x0 + 104, y0 + 23 + i * 13, 0x6080a030);
    px = py = 0;
    for (int i = 0; i < sJoke.stonkCount; ++i)
    {
        x = x0 + 6 + i * 4;
        y = y0 + 59 - (sJoke.stonks[i] - lo) * 36.f / (hi - lo);
        Art_Gradient(dl, x - 2, y, x + 2, y0 + 62, (color & 0xffffff00) | 0x70, (color & 0xffffff00) | 0x08);
        if (i)
            Art_Line(dl, px, py, x, y, 2.f, color);
        px = x;
        py = y;
    }
    if (sJoke.stonkCount)
    {
        Art_Glow(dl, px, py, 9, (color & 0xffffff00) | 0xc0);
        Art_Badge(dl, ART_BALL, px, py, 2.4f, 0xffffffff);
    }
    if (!live)
    {
        /* The meme: the big arrow over a wall of numbers */
        Art_Gradient(dl, 0, 58, SCREEN_W, 182, 0x0c2850b0, 0x0c1830b0);
        for (int i = 0; i < 12; ++i)
        {
            Meme_Number(buf, 1000 + ((i * 7919) ^ (i << 9)) % 8000);
            Art_Text(dl, 8 + (i % 4) * 80, 66 + (i / 4) * 40, buf, 0x80b8ff40, 18.f, 0);
        }
        Joke_StonkArrow(dl, 160, 124, 1.6f, up, up ? 0xff9820ff : 0xe03828ff);
        Meme_BigCentered(dl, 98, up ? "STONKS" : "NOT STONKS", 0xffffffff, 3);
    }
}

/*
 * Wait, That's Illegal
 */
static void Joke_Illegal(PlayState* play, Player* link)
{
    if (sJoke.illegalText)
        sJoke.illegalText--;
    if (sJoke.illegalWait)
    {
        if (--sJoke.illegalWait == 0)
        {
            /* Back where it started */
            link->actor.world.pos = sJoke.illegalPos;
            link->actor.prevPos = sJoke.illegalPos;
            link->actor.velocity.y = 0.f;
            LINK_SPEED(link) = 0.f;
            Actor_PlaySfx(&link->actor, SFX_PLAYER_BOUND);
        }
        return;
    }
    if (!gChaosState.ctrl)
        return;
    if ((gPackEv.rolled || gPackEv.jumped) && sJoke.safeSet)
    {
        sJoke.illegalPos = sJoke.safePos;
        sJoke.illegalWait = ILLEGAL_WAIT;
        sJoke.illegalText = 2 * FPS;
        PlaySound(SFX_ERROR);
        return;
    }
    if (Pack_Standing(link) && !Pack_Rolling(link))
    {
        sJoke.safePos = link->actor.world.pos;
        sJoke.safeSet = 1;
    }
}

/*
 * Over 9000
 */
static void Joke_LaunchStart(PlayState* play, Player* link, Actor* a)
{
    CollisionPoly* poly;
    Vec3f to;
    Vec3f hit;
    s32 bgId;
    s16 yaw;
    f32 floor;

    yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
    sJoke.launchFrom = a->world.pos;
    to = a->world.pos;
    to.x += Math_SinS(yaw) * 600.f;
    to.z += Math_CosS(yaw) * 600.f;
    to.y += 20.f;
    sJoke.launchFrom.y += 20.f;
    if (BgCheck_EntityLineTest1(&play->colCtx, &sJoke.launchFrom, &to, &hit, &poly, 1, 0, 0, 1, &bgId))
    {
        to.x = hit.x - Math_SinS(yaw) * 30.f;
        to.z = hit.z - Math_CosS(yaw) * 30.f;
    }
    sJoke.launchFrom.y -= 20.f;
    floor = Meme_FloorAt(play, &to, 60.f);
    to.y = (floor > BGCHECK_Y_MIN + 1.f) ? floor : sJoke.launchFrom.y;
    sJoke.launchTo = to;
    sJoke.launched = a;
    sJoke.launchedId = a->id;
    sJoke.launchStep = 1;

    /* The blow: everything stops for a moment, a flash, a quake */
    Pack_FreezeAll(play, 6, 1);
    ChaosScreen_Flash(4);
    Meme_Quake(play, 8, 20);
    PlaySound(SFX_HAMMER);
    PlaySound(SFX_EXPLOSION);
    Pack_Voice(link, VOICE_SURPRISE);
    Pack_FloatText(&a->focus.pos, "POW!!", 0xffe040ff, 1);
    sJoke.charged = 0;
    sJoke.power = 0;
}

static void Joke_Launch(PlayState* play)
{
    Actor* a;
    Vec3f vel;
    f32 t;

    if (!sJoke.launchStep)
        return;
    a = sJoke.launched;
    if (!Meme_EnemyOk(play, a) || a->id != sJoke.launchedId)
    {
        sJoke.launchStep = 0;
        return;
    }
    if (a->freezeTimer < 2)
        a->freezeTimer = 2;
    t = (f32)sJoke.launchStep / LAUNCH_TIME;
    a->world.pos.x = sJoke.launchFrom.x + (sJoke.launchTo.x - sJoke.launchFrom.x) * t;
    a->world.pos.z = sJoke.launchFrom.z + (sJoke.launchTo.z - sJoke.launchFrom.z) * t;
    a->world.pos.y = sJoke.launchFrom.y + (sJoke.launchTo.y - sJoke.launchFrom.y) * t + Math_SinS((s16)(t * 0x8000)) * 140.f;
    a->shape.rot.x += 0x2200;
    a->shape.rot.y += 0x1800;
    vel.x = Pack_RandF(-1.f, 1.f);
    vel.y = Pack_RandF(0.5f, 2.f);
    vel.z = Pack_RandF(-1.f, 1.f);
    Pack_Particle(&a->world.pos, &vel, (sJoke.launchStep & 1) ? PART_STAR : PART_SMOKE, 16, (sJoke.launchStep & 1) ? 0xffe040ff : 0xc0c0c0c0);
    if (++sJoke.launchStep <= LAUNCH_TIME)
        return;
    /* It lands with a blast, and that's it for it */
    a->shape.rot.x = 0;
    a->world.pos = sJoke.launchTo;
    a->prevPos = sJoke.launchTo;
    Pack_Blast(play, &sJoke.launchTo);
    Meme_Quake(play, 5, 12);
    a->freezeTimer = 0;
    Meme_Defeat(play, a, ARROW_LIGHT);
    sJoke.launchStep = 0;
}

static void Joke_Power(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;
    Vec3f vel;
    s32 before;

    if (sJoke.overText)
        sJoke.overText--;
    if (!gChaosState.ctrl)
        return;
    if (sJoke.charged)
    {
        for (int i = 0; i < gPackEv.enemyHits; ++i)
        {
            if (gPackEv.swordHit[i] && Meme_EnemyOk(play, gPackEv.hitEnemy[i]) && !sJoke.launchStep)
            {
                Joke_LaunchStart(play, link, gPackEv.hitEnemy[i]);
                break;
            }
        }
    }
    before = sJoke.power;
    if (Pack_Standing(link) && Meme_StickAmount(input) < 10.f && LINK_SPEED(link) < 0.5f)
    {
        sJoke.power += 25 + sJoke.power / 18;
        if (sJoke.power > 99999)
            sJoke.power = 99999;
        if ((gChaosState.ticks % 6) == 0)
            PlaySound(SFX_TICK);
    }
    else if (!sJoke.charged)
    {
        sJoke.power -= 400;
        if (sJoke.power < 0)
            sJoke.power = 0;
    }
    if (before <= POWER_GOAL && sJoke.power > POWER_GOAL && !sJoke.charged)
    {
        sJoke.charged = 1;
        sJoke.overText = 2 * FPS;
        Meme_Quake(play, 3, 15);
        PlaySound(SFX_STAR);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    /* The aura */
    if (sJoke.power > 500)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-18.f, 18.f);
        pos.y += Pack_RandF(0.f, 30.f);
        pos.z += Pack_RandF(-18.f, 18.f);
        vel.x = 0.f;
        vel.y = 1.5f + sJoke.power / 4000.f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_FLAME, 14, sJoke.charged ? 0xffff60e0 : 0xffd040c0);
    }
}

static void Joke_DrawPower(Gfx** dl)
{
    char buf[12];
    f32 shake;
    f32 r;

    /* The scouter: its green glass at the left, marks turning around the reading */
    Art_Oval(dl, 58, 174, 59, 33, 0x00000060);
    Art_Oval(dl, 58, 172, 58, 32, 0xc8ccd8ff);
    Art_Oval(dl, 58, 172, 56, 30, 0x485060ff);
    Art_Badge(dl, ART_BALL, 3, 172, 8, 0xb0b4c4ff);
    Art_Oval(dl, 58, 172, 54, 28, 0x18582cff);
    Art_Oval(dl, 58, 171, 51, 25.5f, 0x2c9850ff);
    Art_Icon(dl, ART_GLOW, 58, 176, 44, 0x90ffa890);
    /* A grid in the glass, the shine across it */
    for (int i = -3; i <= 3; ++i)
    {
        f32 h = sqrtf(1.f - i * i * 0.07f) * 25.f;

        Art_Fill(dl, 58 + i * 13, 171 - h, 58.7f + i * 13, 171 + h, 0x0c401c60);
        if (i > -3 && i < 3)
            Art_Fill(dl, 58 - 2.f * h, 171 + i * 9, 58 + 2.f * h, 171.7f + i * 9, 0x0c401c60);
    }
    Art_Oval(dl, 44, 156, 30, 8, 0xe0ffe870);
    Art_Ring(dl, 58, 172, 24, 1.5f, 0xf0ff80c0);
    for (int i = 0; i < 4; ++i)
    {
        s16 a = gChaosState.ticks * 0x300 + i * 0x4000;

        Art_Lamp(dl, 58 + Math_SinS(a) * 24.f, 172 + Math_CosS(a) * 24.f, 2.6f, 0xfff060ff, 1);
    }
    Meme_Number(buf, sJoke.power);
    Art_Text(dl, 58 - Art_TextWidth("POWER", 10.f) * 0.5f, 156, "POWER", 0x083010ff, 10.f, 0);
    Art_Text(dl, 58 - Art_TextWidth(buf, 20.f) * 0.5f, 164, buf, 0xf8ff90ff, 20.f, ART_OUTLINE);
    if (!sJoke.overText)
        return;
    /* It breaks: rays of light, the words shaking */
    r = 1.f - (f32)sJoke.overText / (2 * FPS);
    Art_Glow(dl, SCREEN_W / 2, 96, 90 + r * 160, 0xffd04000 | (int)(200 * (1.f - r) + 40));
    for (int i = 0; i < 12; ++i)
    {
        s16 a = i * 0x1555 + gChaosState.ticks * 0x80;

        Art_Icon(dl, ART_SPARK, SCREEN_W / 2 + Math_SinS(a) * (60 + r * 120), 96 + Math_CosS(a) * (30 + r * 70), 10, 0xffffa0ff);
    }
    shake = (gChaosState.ticks & 1) ? 1.5f : -1.5f;
    Art_Text(dl, (SCREEN_W - Art_TextWidth("IT'S OVER", 24.f)) * 0.5f - shake, 66, "IT'S OVER", 0xffffffff, 24.f, ART_TITLE);
    Art_Text(dl, (SCREEN_W - Art_TextWidth("9000!!!", 40.f)) * 0.5f + shake, 88, "9000!!!", (gChaosState.ticks & 2) ? 0xffe040ff : 0xff8020ff, 40.f, ART_TITLE);
}

/*
 * Directed By
 */
static void Joke_Directed(PlayState* play, Input* input)
{
    if (!sJoke.dirStep)
        return;
    Pack_FreezeAll(play, 2, 1);
    Meme_BlockInput(input);
    if (sJoke.dirStep == DIR_ZOOM)
        PlaySound(SFX_DECIDE);
    if (sJoke.dirStep >= DIR_TITLE && ((sJoke.dirStep - DIR_TITLE) % DIR_CAST_TIME) == 0)
        PlaySound((sJoke.dirStep - DIR_TITLE) % (2 * DIR_CAST_TIME) ? SFX_STAR : SFX_ITEM);
    if (sJoke.dirStep == DIR_TITLE + 4 * DIR_CAST_TIME || sJoke.dirStep == DIR_TITLE + 8 * DIR_CAST_TIME)
        PlaySound(SFX_LAUGH);
    if (++sJoke.dirStep >= DIR_END)
        sJoke.dirStep = 0;
}

static void Joke_DirectedView(PlayState* play, Player* link)
{
    View* view;
    Vec3f face;
    f32 t;
    s16 yaw;
    int shot;

    view = Meme_View(play);
    face = link->actor.focus.pos;
    if (sJoke.dirStep < DIR_ZOOM)
    {
        /* A cut to in front of him, then onto his face, faster and faster */
        t = (f32)sJoke.dirStep / DIR_ZOOM;
        t = 170.f - 125.f * t * t;
        yaw = link->actor.shape.rot.y;
        view->at = face;
        view->eye.x = face.x + Math_SinS(yaw) * t;
        view->eye.y = face.y + 4.f;
        view->eye.z = face.z + Math_CosS(yaw) * t;
        Pack_Camera(play, &face, &view->eye, 0);
        return;
    }
    if (sJoke.dirStep < DIR_TITLE)
        return;
    /* The opening: a new shot of Link for each name */
    shot = (sJoke.dirStep - DIR_TITLE) / DIR_CAST_TIME;
    yaw = sJoke.dirYaw + (s16)(shot * 0x3700);
    view->at = face;
    view->eye.x = face.x + Math_SinS(yaw) * (70.f + (shot % 3) * 40.f);
    view->eye.y = face.y + ((shot & 1) ? 25.f : -5.f);
    view->eye.z = face.z + Math_CosS(yaw) * (70.f + (shot % 3) * 40.f);
    Pack_Camera(play, &face, &view->eye, 1);
}

static void Joke_DrawDirected(Gfx** dl)
{
    int t;
    int card;
    f32 x;
    f32 y;
    u32 c;

    if (sJoke.dirStep < DIR_ZOOM)
        return;
    if (sJoke.dirStep < DIR_CARD)
    {
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
        Meme_TextCentered(dl, 92, "Directed by", 0xffffffff);
        Art_Text(dl, (SCREEN_W - Art_TextWidth(FAIRY_NAME, 34.f)) * 0.5f, 110, FAIRY_NAME, 0xffffffff, 34.f, 0);
        return;
    }
    /* A sitcom's opening over the frozen picture: its loud shapes drifting along the edges, the title, then the cast */
    t = sJoke.dirStep - DIR_CARD;
    Art_Gradient(dl, 0, 0, SCREEN_W, 26, 0xff70b8ff, 0xffa860ff);
    Art_Gradient(dl, 0, SCREEN_H - 26, SCREEN_W, SCREEN_H, 0x40c8d8ff, 0x3878d8ff);
    Art_Fill(dl, 0, 26, SCREEN_W, 28, 0xffffffff);
    Art_Fill(dl, 0, SCREEN_H - 28, SCREEN_W, SCREEN_H - 26, 0xffffffff);
    for (int i = 0; i < 16; ++i)
    {
        x = (i * 46 + ((i & 1) ? t * 2 : SCREEN_W * 8 - t * 2)) % (SCREEN_W + 48) - 24;
        y = (i & 1) ? 13 : SCREEN_H - 13;
        c = kPackColors[(i * 3) & 7];
        if (i % 3 == 0)
            Art_Triangle(dl, x, y - 8, 9, 15, c);
        else if (i % 3 == 1)
            Art_Ring(dl, x, y, 8, 3, c);
        else
        {
            Art_Line(dl, x - 10, y + 4, x - 4, y - 4, 3, c);
            Art_Line(dl, x - 4, y - 4, x + 2, y + 4, 3, c);
            Art_Line(dl, x + 2, y + 4, x + 8, y - 4, 3, c);
        }
    }
    if (sJoke.dirStep < DIR_TITLE)
    {
        /* The title pops in over a tilted stack of cards and a big sun */
        x = (t < 6) ? 6 - t : 0;
        Art_Glow(dl, 160, 112 + x * 20, 86, 0xfff0a0a0);
        Art_Circle(dl, 160, 112 + x * 20, 62, 0xfff0a0ff);
        Art_Circle(dl, 160, 112 + x * 20, 57, 0xffc850ff);
        Art_Circle(dl, 160, 114 + x * 20, 50, 0xffa038ff);
        Art_Panel(dl, 44, 86 + x * 12, 288, 152 + x * 12, 0x30b0c8ff, 0x2080a8ff, 0x104058ff);
        Art_Panel(dl, 36, 78 - x * 12, 280, 144 - x * 12, 0xff78b8ff, 0xe04088ff, 0xffffffff);
        Art_Text(dl, 158 - Art_TextWidth("HYRULE", 40.f) * 0.5f, 78 - x * 12, "HYRULE", 0xfff060ff, 40.f, ART_TITLE);
        Art_Text(dl, 158 - Art_TextWidth("& FRIENDS", 24.f) * 0.5f, 114 - x * 12, "& FRIENDS", 0xffffffff, 24.f, ART_TITLE);
        return;
    }
    card = (sJoke.dirStep - DIR_TITLE) / DIR_CAST_TIME;
    if (card >= DIR_CAST_COUNT)
    {
        Art_Glow(dl, 160, 116, 120, 0xffc04080);
        Meme_BigCentered(dl, 104, "...and " FAIRY_NAME "!", 0xfff060ff, 2);
        return;
    }
    card = (card + sJoke.dirYaw) % ARRAY_COUNT(kCast);
    t = (sJoke.dirStep - DIR_TITLE) % DIR_CAST_TIME;
    /* A card from the left, a second one behind it a moment later */
    x = (t < 6) ? -(6 - t) * (6 - t) * 9.f : 0.f;
    c = kPackColors[card & 7];
    Art_Panel(dl, 28 + x * 1.3f, 166, 262 + x * 1.3f, 206, Art_Shade(c, -0.55f), Art_Shade(c, -0.7f), 0x00000080);
    Art_Panel(dl, 22 + x, 160, 256 + x, 200, Art_Shade(c, 0.15f), Art_Shade(c, -0.35f), 0xffffffff);
    Art_Badge(dl, ART_STAR, 40 + x, 180, 13, 0xffe860ff);
    Art_Text(dl, 58 + x, 159, kCast[card][0], 0xffffffff, 24.f, ART_TITLE);
    Art_Text(dl, 60 + x, 183, kCast[card][1], 0xffffffff, 13.f, ART_SHADOW);
}

/*
 * Deep Fried: the lights cranked up (like the Plus pack's weather)
 */
typedef struct
{
    s16*    ambient;
    s16*    light1;
    s16*    fog;
}
JokeEnv;

static void Joke_GetEnv(PlayState* play, JokeEnv* env)
{
#if defined(GAME_OOT)
    env->ambient = play->envCtx.adjAmbientColor;
    env->light1 = play->envCtx.adjLight1Color;
    env->fog = play->envCtx.adjFogColor;
#else
    env->ambient = play->envCtx.adjLightSettings.ambientColor;
    env->light1 = play->envCtx.adjLightSettings.light1Color;
    env->fog = play->envCtx.adjLightSettings.fogColor;
#endif
}

static void Joke_EnvRestore(PlayState* play)
{
    JokeEnv env;

    if (!sJoke.envSaved)
        return;
    Joke_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sJoke.envBase[i];
        env.light1[i] = sJoke.envBase[3 + i];
        env.fog[i] = sJoke.envBase[6 + i];
    }
    sJoke.envSaved = 0;
}

static void Joke_Fried(PlayState* play)
{
    static const s16 kBoost[3] = { 110, 60, -30 };
    JokeEnv env;
    JokeFlare* f;

    Joke_GetEnv(play, &env);
    if (!sJoke.envSaved)
    {
        for (int i = 0; i < 3; ++i)
        {
            sJoke.envBase[i] = env.ambient[i];
            sJoke.envBase[3 + i] = env.light1[i];
            sJoke.envBase[6 + i] = env.fog[i];
        }
        sJoke.envSaved = 1;
    }
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sJoke.envBase[i] + kBoost[i];
        env.light1[i] = sJoke.envBase[3 + i] + kBoost[i] * 2;
        env.fog[i] = sJoke.envBase[6 + i] + kBoost[i];
    }

    /* Lens flares come and go */
    for (int i = 0; i < FLARES; ++i)
    {
        f = &sJoke.flares[i];
        if (f->life)
        {
            f->life--;
            continue;
        }
        if (Pack_Rand(12))
            continue;
        f->x = 20 + Pack_Rand(SCREEN_W - 40);
        f->y = 20 + Pack_Rand(SCREEN_H - 60);
        f->size = 8 + Pack_Rand(14);
        f->life = 10 + Pack_Rand(25);
    }
}

static void Joke_DrawFlare(Gfx** dl, int x, int y, int r, u32 color)
{
    color &= 0xffffff00;
    Art_Glow(dl, x, y, r * 5, color | 0x70);
    Art_Glow(dl, x, y, r * 2, color | 0xff);
    Art_Icon(dl, ART_SPARK, x, y, r * 6, color | 0xe0);
    Art_Icon(dl, ART_SPARK, x, y, r * 3, 0xffffffff);
    Art_Circle(dl, x, y, r * 0.6f, 0xffffffff);
}

static void Joke_DrawFried(PlayState* play, Gfx** dl)
{
    /* Crying with laughter, of course */
    static const ArtPiece kLaugh[] = {
        { ART_SOFT + ART_GLOW, 0, 0, 34, 34, { 0xff600090 } },
        { ART_SHADED + ART_BALL, 0, 0, 23, 23, { 0xffa018ff } },
        { ART_OVAL, -1, -1, 21, 20, { 0xffcc28b8 } },
        { ART_SOFT + ART_GLOW, -8, -11, 12, 9, { 0xffffc0a0 } },
        { ART_OVAL, 0, 6, 14, 10, { 0x601000ff } },
        { ART_SOFT + ART_GLOW, 0, 14, 9, 5, { 0xff6060ff } },
        { ART_FILL, -14, -4, 14, 3, { 0xffc424ff } },
        { ART_RAMP, -12, 3, 12, 7, { 0xffffffff, 0xd8d8e0ff } },
        { ART_OVAL | ART_MIRROR, 9, -5, 7, 4, { 0x501000ff } },
        { ART_OVAL | ART_MIRROR, 9, -2, 7, 4, { 0xffc828ff } },
        { (ART_SHADED + ART_BALL) | ART_MIRROR, 20, 4, 5, 8, { 0x40a8ffff } },
        { ART_OVAL | ART_MIRROR, 19, 1, 2, 3, { 0xe0f8ffff } },
    };
    Player* link;
    JokeFlare* f;
    Vec3f eyes;
    f32 x;
    f32 y;
    f32 w;
    int r;
    s16 yaw;

    /* Too much of every color, and the crust of a picture saved too many times */
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xff600020);
    Art_Vignette(dl, 0.6f, 0xa01000b0);
    for (int i = 0; i < 24; ++i)
    {
        r = (gChaosState.ticks / 3 + i * 37) & 0xff;
        x = ((r * 53) % SCREEN_W) & ~7;
        y = ((r * 29) % SCREEN_H) & ~7;
        Art_Fill(dl, x, y, x + 8, y + 8, (kPackColors[i & 7] & 0xffffff00) | 0x40);
    }
    for (int i = 0; i < FLARES; ++i)
    {
        f = &sJoke.flares[i];
        if (f->life)
            Joke_DrawFlare(dl, f->x, f->y, f->size, (i & 1) ? 0xffe080ff : 0x80c0ffff);
    }
    for (int i = 0; i < 3; ++i)
    {
        r = gChaosState.ticks * 0x500 + i * 0x5555;
        Art_Pieces(dl, kLaugh, ARRAY_COUNT(kLaugh), (i == 1) ? 288 : 34 + i * 8, 90 + i * 50 + Math_SinS(r) * 5.f, 0.75f + 0.1f * Math_CosS(r * 2));
    }
    /* His eyes */
    link = GET_PLAYER(play);
    if (!link)
        return;
    yaw = link->actor.shape.rot.y;
    eyes = link->actor.focus.pos;
    eyes.x += Math_SinS(yaw) * 6.f;
    eyes.z += Math_CosS(yaw) * 6.f;
    if (!Pack_Project(play, &eyes, &x, &y, &w))
        return;
    r = Meme_Pixels(3.f, w);
    if (r < 2)
        r = 2;
    if (r > 14)
        r = 14;
    Joke_DrawFlare(dl, (int)x - r, (int)y, r, 0xff2020ff);
    Joke_DrawFlare(dl, (int)x + r, (int)y, r, 0xff2020ff);
}

/*
 * Touch Grass
 */
static void Joke_Grass(PlayState* play, Player* link)
{
    u32 floor;
    s16 health;

    if (!gChaosState.ctrl || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        return;
    floor = Meme_Floor(play, link);
    sJoke.onGrass = (floor == SURFACE_GRASS || floor == SURFACE_TALL_GRASS);
    sJoke.grassTick++;
    if (sJoke.onGrass)
    {
        if (sJoke.grassTick >= FPS)
        {
            sJoke.grassTick = 0;
            if (gSave.info.playerData.health < gSave.info.playerData.healthCapacity)
                Pack_Heal(QUARTER_HEART);
        }
        return;
    }
    if (sJoke.grassTick >= 3 * FPS)
    {
        sJoke.grassTick = 0;
        health = gSave.info.playerData.health;
        if (health > QUARTER_HEART)
        {
            Pack_SetHealth(health - QUARTER_HEART);
            PlaySound(SFX_ALARM);
        }
    }
}

/*
 * Unskippable Cutscene
 */
static const char* const kCutLines[] = {
    "Link: ...",
    "* dramatic music *",
    "Link: Hyaaah!",
    "* disco music *",
    "Link: (grows)",
    "* the world turns *",
    "Link: I can fly?",
};

static void Joke_Cut(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;

    if (!sJoke.cutStep)
        return;
    if (input->press.button & (A_BUTTON | B_BUTTON | START_BUTTON))
    {
        sJoke.cutNope = FPS;
        PlaySound(SFX_ERROR);
    }
    Pack_FreezeAll(play, 2, 1);
    Meme_BlockInput(input);
    if (sJoke.cutNope)
        sJoke.cutNope--;
    if (sJoke.cutKind == 2 && (sJoke.cutStep % 6) == 0 && link)
    {
        pos = link->actor.world.pos;
        pos.y += 80.f;
        Pack_Confetti(&pos, 6, 4.f);
    }
    if (++sJoke.cutStep >= CUT_TIME)
        sJoke.cutStep = 0;
}

static void Joke_CutView(PlayState* play, Player* link)
{
    View* view;
    s16 yaw;

    view = Meme_View(play);
    yaw = sJoke.cutYaw + (s16)(sJoke.cutStep * 0x100);
    view->at = link->actor.focus.pos;
    view->eye.x = view->at.x + Math_SinS(yaw) * 170.f;
    view->eye.y = view->at.y + 45.f;
    view->eye.z = view->at.z + Math_CosS(yaw) * 170.f;
    Pack_Camera(play, &view->at, &view->eye, 1);
    if (sJoke.cutKind == 5 && sJoke.cutStep > 3 * FPS && sJoke.cutStep < 8 * FPS)
        view->up.y = -view->up.y;
}

/* Everything floats */
static Vec3f sCutPos[24];
static Actor* sCutActors[24];
static u8 sCutCount;

static void Joke_CutPreDraw(PlayState* play)
{
    f32 lift;

    sCutCount = 0;
    if (sJoke.cutKind != 1 || sJoke.cutStep < 2 * FPS)
        return;
    lift = Math_SinS((s16)(sJoke.cutStep * 0x500)) * 20.f + 30.f;
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        if (cat == ACTORCAT_PLAYER || cat == ACTORCAT_BG || cat == ACTORCAT_DOOR)
            continue;
        for (Actor* a = play->actorCtx.actors[cat].first; a && sCutCount < ARRAY_COUNT(sCutActors); a = a->next)
        {
            if (!a->update || !a->draw)
                continue;
            sCutActors[sCutCount] = a;
            sCutPos[sCutCount++] = a->world.pos;
            a->world.pos.y += lift;
        }
    }
}

static void Joke_CutPostDraw(void)
{
    while (sCutCount)
    {
        sCutCount--;
        sCutActors[sCutCount]->world.pos = sCutPos[sCutCount];
    }
}

static void Joke_DrawCut(Gfx** dl)
{
    const char* text;
    f32 in;
    f32 w;

    /* The bars slide in */
    in = (sJoke.cutStep < 10) ? sJoke.cutStep * 3.2f : 32.f;
    Art_Fill(dl, 0, 0, SCREEN_W, in, 0x000000ff);
    Art_Fill(dl, 0, SCREEN_H - in, SCREEN_W, SCREEN_H, 0x000000ff);
    if (sJoke.cutKind == 3 && sJoke.cutStep > 2 * FPS)
    {
        /* The disco: spots of light going around over a wash of color */
        Art_Fill(dl, 0, 32, SCREEN_W, SCREEN_H - 32, (kPackColors[(sJoke.cutStep / 6) & 7] & 0xffffff00) | 0x30);
        for (int i = 0; i < 8; ++i)
        {
            s16 a = sJoke.cutStep * 0x280 + i * 0x2000;

            Art_Glow(dl, 160 + Math_SinS(a) * 140.f, 120 + Math_CosS(a * 2 + i * 0x900) * 62.f, 34, (kPackColors[(i + sJoke.cutStep / 6) & 7] & 0xffffff00) | 0xb0);
        }
    }
    if (sJoke.cutStep > FPS)
        Art_Text(dl, (SCREEN_W - Art_TextWidth(kCutLines[sJoke.cutKind], 14.f)) * 0.5f, SCREEN_H - 25, kCutLines[sJoke.cutKind], 0xffffffff, 14.f, ART_SHADOW);
    text = sJoke.cutNope ? "Can't skip!" : ART_A " Skip";
    w = Art_TextWidth(text, 13.f);
    in = sJoke.cutNope ? ((sJoke.cutNope & 2) ? 2.f : -2.f) : 0.f;
    if (sJoke.cutNope || sJoke.cutStep > 10)
    {
        Art_Panel(dl, 296 - w + in, 8, 312 + in, 26, sJoke.cutNope ? 0x801818ff : 0x303038ff, sJoke.cutNope ? 0x500808ff : 0x18181cff, sJoke.cutNope ? 0xff8080ff : 0xffffff60);
        Art_Text(dl, 304 - w + in, 10, text, 0xffffffff, 13.f, ART_SHADOW);
    }
}

/*
 * Every frame
 */
static void Joke_Update(PlayState* play, Player* link)
{
    Input* input;

    input = &play->state.input[0];
    if (sJoke.stonkShow)
        sJoke.stonkShow--;
    Joke_Launch(play);
    if (!link)
        return;
    if (Pack_Running(CHAOS_TO_BE_CONTINUED) || sJoke.tbcLeft)
        Joke_Tbc(play, link, input);
    if (Pack_Running(CHAOS_MUCH_WOW))
        Joke_Wow();
    Joke_Meet(play, link, input);
    if (Pack_Running(CHAOS_STONKS))
        Joke_Stonks();
    if (Pack_Running(CHAOS_THATS_ILLEGAL) || sJoke.illegalWait)
        Joke_Illegal(play, link);
    if (Pack_Running(CHAOS_POWER_LEVEL))
        Joke_Power(play, link, input);
    Joke_Directed(play, input);
    if (Pack_Running(CHAOS_DEEP_FRIED))
        Joke_Fried(play);
    if (Pack_Running(CHAOS_TOUCH_GRASS))
        Joke_Grass(play, link);
    Joke_Cut(play, link, input);
}

static void Joke_PreDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (sJoke.tbcLeft || sJoke.dirStep || sJoke.cutStep || sJoke.meetStep)
        Pack_FullScreen(play);
    if (sJoke.tbcLeft)
        Pack_Mono(0xffd696ff, 0x30);
    if (sJoke.dirStep && !(link->stateFlags1 & P1_FIRST_PERSON))
        Joke_DirectedView(play, link);
    if (sJoke.cutStep)
    {
        Joke_CutView(play, link);
        Joke_CutPreDraw(play);
    }
    Joke_MeetPreDraw(play);
}

static void Joke_PostDraw(PlayState* play)
{
    Joke_MeetPostDraw(play);
    Joke_CutPostDraw();
}

/* Touch Grass: a sign with grass growing along it, swaying */
static void Joke_DrawGrass(Gfx** dl)
{
    f32 x;
    f32 sway;

    for (int i = 0; i < 40; ++i)
    {
        x = 104 + (i * 17 % 40) * 2.85f;
        sway = Math_SinS(gChaosState.ticks * 0x300 + (s16)(x * 163.f)) * 2.5f;
        /* A blade: thick at its foot, bent, thin at its tip; those behind darker */
        Art_Line(dl, x, 180, x + sway * 0.4f, 174 - (i * 7 % 6), 2.4f, i < 20 ? 0x1c6420ff : (i & 1) ? 0x58c83cff : 0x3ca030ff);
        Art_Line(dl, x + sway * 0.4f, 174 - (i * 7 % 6), x + sway + (i % 3 - 1) * 3, 168 - (i * 7 % 6) * 1.3f, 1.2f, i < 20 ? 0x28782cff : (i & 1) ? 0x90e858ff : 0x60c848ff);
    }
    for (int i = 0; i < 2; ++i)
        Art_Panel(dl, 114 + i * 88, 190, 118 + i * 88, 206, 0x885828ff, 0x482c10ff, 0x2c1a08ff);
    Art_Board(dl, ART_WOOD, 102, 177, 218, 198, 0xb8824cff, 0x6c441cff, 0x2c1a08ff);
    for (int i = 0; i < 2; ++i)
        Art_Screw(dl, 107 + i * 106, 187, 1.5f);
    Art_Text(dl, 160 - Art_TextWidth("touch grass", 15.f) * 0.5f, 179, "touch grass", (gChaosState.ticks & 8) ? 0xd8ff90ff : 0xffffffff, 15.f, ART_OUTLINE);
}

static void Joke_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_DEEP_FRIED))
        Joke_DrawFried(play, dl);
    if (Pack_Running(CHAOS_MUCH_WOW))
        Joke_DrawWow(dl);
    if (Pack_Running(CHAOS_STONKS))
        Joke_DrawStonks(dl, 1);
    else if (sJoke.stonkShow)
        Joke_DrawStonks(dl, 0);
    if (sJoke.illegalText)
    {
        /* Police lights, one side then the other */
        int side = (sJoke.illegalText >> 2) & 1;

        Art_Glow(dl, side ? 0 : SCREEN_W, 120, 190, side ? 0xff2020c0 : 0x2050ffc0);
        Art_Text(dl, (SCREEN_W - Art_TextWidth("Wait, that's", 24.f)) * 0.5f, 84, "Wait, that's", 0xffffffff, 24.f, ART_OUTLINE);
        Art_Text(dl, (SCREEN_W - Art_TextWidth("ILLEGAL", 44.f)) * 0.5f, 106, "ILLEGAL", side ? 0xff5048ff : 0x60a0ffff, 44.f, ART_TITLE);
    }
    if (Pack_Running(CHAOS_POWER_LEVEL))
        Joke_DrawPower(dl);
    if (Pack_Running(CHAOS_TOUCH_GRASS) && !sJoke.onGrass)
        Joke_DrawGrass(dl);
    if (sJoke.meetStep)
        Joke_DrawMeet(dl);
    if (sJoke.dirStep)
        Joke_DrawDirected(dl);
    if (sJoke.cutStep)
        Joke_DrawCut(dl);
    if (sJoke.tbcLeft)
        Joke_DrawTbc(dl);
}

static int Joke_WantsLink(void)
{
    return Pack_Running(CHAOS_WIDE_LINK) || (Pack_Running(CHAOS_POWER_LEVEL) && sJoke.charged)
        || (sJoke.cutStep && (sJoke.cutKind == 0 || sJoke.cutKind == 4 || sJoke.cutKind == 6));
}

static void Joke_LinkMatrix(Actor* link, PlayState* play)
{
    f32 s;
    int t;

    if (Pack_Running(CHAOS_WIDE_LINK))
    {
        Matrix_RotateZ(Math_SinS((s16)(gChaosState.ticks * (0x600 + (int)(LINK_SPEED((Player*)link) * 0x100)))) * 0.15f, MTXMODE_APPLY);
        Matrix_Scale(2.6f, 1.f, 1.6f, MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_POWER_LEVEL) && sJoke.charged)
        Meme_LinkLights(play, (gChaosState.ticks & 2) ? 0xffff80ff : 0xffc040ff);
    if (sJoke.cutStep && sJoke.cutStep > 2 * FPS)
    {
        t = sJoke.cutStep - 2 * FPS;
        if (sJoke.cutKind == 0)
            Matrix_RotateY((f32)t * 0.6f, MTXMODE_APPLY);
        else if (sJoke.cutKind == 4)
        {
            s = 1.f + Math_SinS((s16)(t * 0x300)) * 0.8f;
            Matrix_Scale(s, s, s, MTXMODE_APPLY);
        }
        else if (sJoke.cutKind == 6)
        {
            Matrix_Translate(0.f, (t < 60 ? t : 60) * 60.f, 0.f, MTXMODE_APPLY);
            Matrix_RotateX((f32)t * 0.15f, MTXMODE_APPLY);
        }
    }
}

/*
 * The hooks
 */
static int Joke_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_EMERGENCY_MEETING:
    case CHAOS_DIRECTED_BY:
    case CHAOS_UNSKIPPABLE:
        return link && Pack_Standing(link) && !sJoke.meetStep && !sJoke.dirStep && !sJoke.cutStep;
    }
    return 1;
}

static void Joke_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_TO_BE_CONTINUED:
        sJoke.tbcWait = (3 + Pack_Rand(4)) * FPS;
        sJoke.tbcLeft = 0;
        break;
    case CHAOS_MUCH_WOW:
        for (int i = 0; i < WOW_MAX; ++i)
            sJoke.wows[i].life = 0;
        break;
    case CHAOS_STONKS:
        sJoke.stonkCount = 0;
        sJoke.stonkTick = 0;
        sJoke.stonkLast = 0;
        Joke_StonkPoint();
        break;
    case CHAOS_THATS_ILLEGAL:
        sJoke.safeSet = 0;
        sJoke.illegalWait = 0;
        sJoke.illegalText = 0;
        break;
    case CHAOS_POWER_LEVEL:
        sJoke.power = 0;
        sJoke.charged = 0;
        sJoke.overText = 0;
        break;
    case CHAOS_DEEP_FRIED:
        for (int i = 0; i < FLARES; ++i)
            sJoke.flares[i].life = 0;
        break;
    case CHAOS_TOUCH_GRASS:
        sJoke.grassTick = 0;
        sJoke.onGrass = 1;
        break;
    }
}

static void Joke_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STONKS:
        Joke_StonksEnd();
        break;
    case CHAOS_DEEP_FRIED:
        Joke_EnvRestore(play);
        break;
    case CHAOS_POWER_LEVEL:
        sJoke.charged = 0;
        break;
    }
}

static int Joke_Fire(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_EMERGENCY_MEETING:
        return Joke_MeetFire(play, link);
    case CHAOS_DIRECTED_BY:
        if (!Pack_Standing(link) || Joke_Stops())
            return 0;
        sJoke.dirStep = 1;
        sJoke.dirYaw = Pack_Rand(ARRAY_COUNT(kCast));
        return 1;
    case CHAOS_UNSKIPPABLE:
        if (!Pack_Standing(link) || Joke_Stops())
            return 0;
        sJoke.cutStep = 1;
        sJoke.cutKind = Pack_Rand(ARRAY_COUNT(kCutLines));
        sJoke.cutYaw = link->actor.shape.rot.y;
        sJoke.cutNope = 0;
        return 1;
    }
    return -1;
}

static void Joke_NewScene(void)
{
    sJoke.tbcLeft = 0;
    sJoke.meetStep = 0;
    sJoke.memberCount = 0;
    sJoke.safeSet = 0;
    sJoke.illegalWait = 0;
    sJoke.launchStep = 0;
    sJoke.dirStep = 0;
    sJoke.envSaved = 0;
    sJoke.cutStep = 0;
    sCutCount = 0;
}

static int Joke_Busy(void)
{
    return sJoke.meetStep || sJoke.dirStep || sJoke.cutStep || sJoke.stonkShow || sJoke.launchStep;
}

const ChaosPart kMemeJokes = {
    .canPick    = Joke_CanPick,
    .start      = Joke_Start,
    .fire       = Joke_Fire,
    .busy       = Joke_Busy,
    .end        = Joke_End,
    .update     = Joke_Update,
    .newScene   = Joke_NewScene,
    .preDraw    = Joke_PreDraw,
    .postDraw   = Joke_PostDraw,
    .drawHud    = Joke_DrawHud,
    .wantsLink  = Joke_WantsLink,
    .linkMatrix = Joke_LinkMatrix,
};
