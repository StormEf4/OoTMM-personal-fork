/*
 * Fork: Chaos Mode's effect pack "Meme" (see meme_local.h): the memes. To Be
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
    sJoke.tbcLeft = TBC_FREEZE;
    PlaySound(NA_SE_SY_TRE_BOX_APPEAR);
}

static void Joke_DrawTbc(Gfx** dl)
{
    int t;
    int x;
    int w;
    int y;

    t = TBC_FREEZE - sJoke.tbcLeft;
    /* The arrow slides in from the left, pointing left */
    w = 170;
    x = 12 - w + (w + 12) * ((t < 10) ? t : 10) / 10;
    y = 196;
    for (int i = 0; i < 13; ++i)
        Pack_Rect(dl, x + 13 - i, y + 13 - i, x + 14, y + 14 + i, 0x5a4a1cf0);
    Pack_Rect(dl, x + 14, y, x + w, y + 27, 0x5a4a1cf0);
    Pack_Rect(dl, x + 14, y + 2, x + w - 2, y + 25, 0xb09a50f0);
    Pack_Text(dl, x + 26, y + 8, "To Be Continued", 0x3a2a08ff);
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
    u32 a;

    for (int i = 0; i < WOW_MAX; ++i)
    {
        w = &sJoke.wows[i];
        if (!w->life)
            continue;
        a = (w->life < 10) ? w->life * 25 : 250;
        if (w->word == 0)
            Pack_TextBig(dl, w->x, w->y, kWows[w->word], (kPackColors[w->color] & 0xffffff00) | a, 2);
        else
            Pack_Text(dl, w->x, w->y, kWows[w->word], (kPackColors[w->color] & 0xffffff00) | a);
    }
}

/*
 * Emergency Meeting
 */
static int Joke_MeetFire(PlayState* play, Player* link)
{
    int enemies;
    f32 d;

    if (!Pack_Standing(link) || sJoke.meetStep)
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
    if (sJoke.meetStep == MEET_VOTE)
    {
        PlaySound(SFX_HEAVEN);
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

static void Joke_DrawMeet(Gfx** dl)
{
    char buf[24];
    int y;
    int n;
    int e;

    if (sJoke.meetStep < MEET_ALARM)
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, (sJoke.meetStep & 4) ? 0xc0000060 : 0x60000030);
        Meme_BigCentered(dl, 90, "EMERGENCY", 0xff3030ff, 3);
        Meme_BigCentered(dl, 130, "MEETING", 0xff3030ff, 3);
        return;
    }
    if (sJoke.meetStep < MEET_VOTE)
    {
        Pack_Box(dl, 196, 26, 314, 46 + 14 * (sJoke.memberCount + 1), 0x203040e0, 0xc0c0c0ff);
        Pack_Text(dl, 202, 30, "Who is sus?", 0xffffffff);
        y = 46;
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
            Pack_Text(dl, 202, y, buf, 0xe0e0e0ff);
            for (int v = 0; v < sJoke.votes[i + 1]; ++v)
                Pack_Circle(dl, 270 + v * 5, y + 5, 2, kPackColors[(i + v) & 7]);
            y += 14;
        }
        return;
    }
    Pack_Rect(dl, 0, 96, SCREEN_W, 140, 0x000000c0);
    if (sJoke.victim < 0)
    {
        Meme_TextCentered(dl, 104, "Link was ejected.", 0xffffffff);
        Meme_TextCentered(dl, 120, "Link was not The Impostor.", 0xc0c0c0ff);
    }
    else
    {
        Meme_TextCentered(dl, 104, "The enemy was ejected.", 0xffffffff);
        Meme_TextCentered(dl, 120, "It was The Impostor.", 0xff6060ff);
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

static void Joke_DrawStonks(Gfx** dl, int live)
{
    char buf[16];
    s16 lo;
    s16 hi;
    int x0;
    int y0;
    int y;
    u32 color;

    x0 = 212;
    y0 = 52;
    Pack_Box(dl, x0, y0, x0 + 100, y0 + 62, 0x101820d0, 0x80a0c0ff);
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
    color = (sJoke.stonkLast >= 0) ? 0x40ff60ff : 0xff4040ff;
    for (int i = 0; i < sJoke.stonkCount; ++i)
    {
        y = y0 + 54 - (sJoke.stonks[i] - lo) * 40 / (hi - lo);
        Pack_Rect(dl, x0 + 4 + i * 4, y, x0 + 8 + i * 4, y + 3, color);
    }
    Meme_Copy(buf, (sJoke.stonkLast >= 0) ? "STONKS +" : "STONKS ");
    Meme_Number(buf + strlen(buf), sJoke.stonkLast);
    Pack_Text(dl, x0 + 4, y0 + 2, buf, color);
    if (!live)
    {
        Meme_BigCentered(dl, 100, (sJoke.stonkLast >= 0) ? "STONKS" : "NOT STONKS", color, 3);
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
    char buf[24];

    /* The scouter */
    Pack_Box(dl, 8, 180, 120, 198, 0x00401880, 0x40ff80ff);
    Meme_Copy(buf, "POWER ");
    Meme_Number(buf + 6, sJoke.power);
    Pack_Text(dl, 14, 184, buf, 0x80ff80ff);
    if (sJoke.overText)
        Meme_BigCentered(dl, 70, "IT'S OVER 9000!!!", (gChaosState.ticks & 2) ? 0xffff40ff : 0xff8020ff, 2);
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
        /* Slowly onto his face, from in front */
        t = (f32)sJoke.dirStep / DIR_ZOOM;
        t = t * t;
        yaw = link->actor.shape.rot.y;
        view->at.x += (face.x - view->at.x) * t;
        view->at.y += (face.y - view->at.y) * t;
        view->at.z += (face.z - view->at.z) * t;
        view->eye.x += (face.x + Math_SinS(yaw) * 45.f - view->eye.x) * t;
        view->eye.y += (face.y + 4.f - view->eye.y) * t;
        view->eye.z += (face.z + Math_CosS(yaw) * 45.f - view->eye.z) * t;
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
}

static void Joke_DrawDirected(Gfx** dl)
{
    int t;
    int card;
    int x;
    u32 bg;

    if (sJoke.dirStep < DIR_ZOOM)
        return;
    if (sJoke.dirStep < DIR_CARD)
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
        Meme_TextCentered(dl, 96, "Directed by", 0xffffffff);
        Meme_BigCentered(dl, 116, FAIRY_NAME, 0xffffffff, 3);
        return;
    }
    /* A sitcom's opening over the frozen picture: the title, then the cast */
    t = sJoke.dirStep - DIR_CARD;
    Pack_Rect(dl, 0, 0, SCREEN_W, 18, 0xff80c0ff);
    Pack_Rect(dl, 0, SCREEN_H - 18, SCREEN_W, SCREEN_H, 0x60c0ffff);
    for (int i = 0; i < 8; ++i)
        Pack_Rect(dl, i * 40 + ((t * 2) % 40), 4, i * 40 + ((t * 2) % 40) + 10, 14, 0xffff80ff);
    if (sJoke.dirStep < DIR_TITLE)
    {
        Pack_Box(dl, 40, 70, 280, 150, 0xffd060f0, 0xff4080ff);
        Meme_BigCentered(dl, 84, "HYRULE", 0xd02060ff, 3);
        Meme_BigCentered(dl, 122, "& FRIENDS", 0x2060d0ff, 2);
        return;
    }
    card = (sJoke.dirStep - DIR_TITLE) / DIR_CAST_TIME;
    if (card >= DIR_CAST_COUNT)
    {
        Meme_BigCentered(dl, 104, "...and " FAIRY_NAME "!", 0xffffffff, 2);
        return;
    }
    card = (card + sJoke.dirYaw) % ARRAY_COUNT(kCast);
    t = (sJoke.dirStep - DIR_TITLE) % DIR_CAST_TIME;
    x = (t < 6) ? -200 + t * 40 : 40;
    bg = kPackColors[card & 7];
    Pack_Box(dl, x, 168, x + 240, 212, (bg & 0xffffff00) | 0xd0, 0xffffffff);
    Pack_TextBig(dl, x + 10, 172, kCast[card][0], 0xffffffff, 2);
    Pack_Text(dl, x + 12, 198, kCast[card][1], 0x202020ff);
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
    Pack_Circle(dl, x, y, r * 2, (color & 0xffffff00) | 0x30);
    Pack_Circle(dl, x, y, r, (color & 0xffffff00) | 0x90);
    Pack_Circle(dl, x, y, r / 2 + 1, 0xffffffe0);
    Pack_Rect(dl, x - r * 4, y - 1, x + r * 4, y + 1, (color & 0xffffff00) | 0x80);
    Pack_Rect(dl, x - 1, y - r * 3, x + 1, y + r * 3, (color & 0xffffff00) | 0x60);
}

static void Joke_DrawFried(PlayState* play, Gfx** dl)
{
    Player* link;
    JokeFlare* f;
    Vec3f eyes;
    f32 x;
    f32 y;
    f32 w;
    int r;
    s16 yaw;

    /* Crust: blocks of too much color */
    for (int i = 0; i < 14; ++i)
    {
        r = (gChaosState.ticks / 3 + i * 37) & 0xff;
        Pack_Rect(dl, (r * 53) % SCREEN_W, (r * 29) % SCREEN_H, (r * 53) % SCREEN_W + 8, (r * 29) % SCREEN_H + 8, (kPackColors[i & 7] & 0xffffff00) | 0x28);
    }
    Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0xff600018);
    for (int i = 0; i < FLARES; ++i)
    {
        f = &sJoke.flares[i];
        if (f->life)
            Joke_DrawFlare(dl, f->x, f->y, f->size, (i & 1) ? 0xffe080ff : 0x80c0ffff);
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
    Pack_Rect(dl, 0, 0, SCREEN_W, 32, 0x000000ff);
    Pack_Rect(dl, 0, SCREEN_H - 32, SCREEN_W, SCREEN_H, 0x000000ff);
    if (sJoke.cutKind == 3 && sJoke.cutStep > 2 * FPS)
        Pack_Rect(dl, 0, 32, SCREEN_W, SCREEN_H - 32, (kPackColors[(sJoke.cutStep / 6) & 7] & 0xffffff00) | 0x50);
    if (sJoke.cutStep > FPS)
        Meme_TextCentered(dl, SCREEN_H - 24, kCutLines[sJoke.cutKind], 0xffffffff);
    if (sJoke.cutNope)
        Pack_Text(dl, 230, 12, "Can't skip!", 0xff6060ff);
    else if (gChaosState.ticks & 16)
        Pack_Text(dl, 214, 12, "Press A to skip", 0xc0c0c0ff);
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
    if (sJoke.tbcLeft)
        Meme_Mono(255, 214, 150, 255);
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
        Meme_BigCentered(dl, 90, "WAIT, THAT'S", 0xff4040ff, 2);
        Meme_BigCentered(dl, 120, "ILLEGAL", 0xff4040ff, 3);
    }
    if (Pack_Running(CHAOS_POWER_LEVEL))
        Joke_DrawPower(dl);
    if (Pack_Running(CHAOS_TOUCH_GRASS) && !sJoke.onGrass && (gChaosState.ticks & 8))
        Meme_TextCentered(dl, 200, "touch grass", 0x60ff60ff);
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
        if (!Pack_Standing(link) || sJoke.dirStep)
            return 0;
        sJoke.dirStep = 1;
        sJoke.dirYaw = Pack_Rand(ARRAY_COUNT(kCast));
        return 1;
    case CHAOS_UNSKIPPABLE:
        if (!Pack_Standing(link) || sJoke.cutStep)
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

const MemePart kMemeJokes = {
    Joke_CanPick,
    Joke_Start,
    Joke_End,
    Joke_Fire,
    Joke_Update,
    Joke_NewScene,
    Joke_PreDraw,
    Joke_PostDraw,
    Joke_DrawHud,
    Joke_WantsLink,
    Joke_LinkMatrix,
    Joke_Busy,
};
