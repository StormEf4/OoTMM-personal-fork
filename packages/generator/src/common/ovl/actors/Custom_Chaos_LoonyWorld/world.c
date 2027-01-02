/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * the area. Down Came the Spider, Tumbleweeds, Spring Cleaning, Thin Ice,
 * Beach Ball, Open Grave and Sprinklers.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_taken.h"

/* Down Came the Spider */
enum { SPIDER_AWAY, SPIDER_DOWN, SPIDER_WRAP, SPIDER_HANG, SPIDER_FLEE };
#define THREAD          520.f
#define SPIDER          1.5f
#define WRAP_FRAMES     (FPS * 3 / 2)
#define HANG_UP         62.f
#define WRIGGLES        16
/* Tumbleweeds */
#define WEEDS           4
#define STUCK           8
#define WEED_SPEED      9.f
#define WEED_RIDE       (3 * FPS)
/* Spring Cleaning */
#define SWEEP_EVERY     (10 * FPS)
#define SWEPT           10
#define BROOM           9.f
#define BROOM_SPEED     13.f
#define BROOM_WIDE      230.f
/* Thin Ice */
#define FLOES           5               /* Rows and columns of them around him */
#define FLOE_X          77.f
#define FLOE_Z          89.f
#define CRACK_FRAMES    (FPS * 3 / 2)
#define SUNK_FRAMES     (FPS * 7 / 4)
#define ICE_HOLES       3
/* Beach Ball */
#define BALL_R          150.f
/* Open Grave */
#define GRAVES          5
#define GRAVE_EVERY     (2 * FPS)
#define DIGS            13
/* Sprinklers */
#define SPRINKLERS      5
#define JET             185.f

typedef struct
{
    Vec3f   pos;        /* On the ground */
    f32     up;
    f32     rise;
    f32     r;
    s16     yaw;
    s16     spin;
    u8      on;
    u8      n;          /* Times it went around something */
}
LoonyWeed;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      cat;
    u8      weed;
    s16     at;         /* Where on it, around its axis */
    Vec3s   rot;
}
LoonyStuck;

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    u8      on;
    u8      age;        /* Up to 60 */
    u8      going;      /* Frames, counted down: it closes */
}
LoonyGrave;

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    s16     turn;
    u8      on;
    u8      age;
    u8      green;
    u8      broken;
}
LoonySprinkler;

static struct
{
    u16             frames;
    /* Down Came the Spider */
    u8              spider;
    u16             spiderTime;
    f32             spiderUp;           /* Its middle, over the floor under it */
    Vec3f           spiderAt;           /* On the floor */
    s16             spiderYaw;
    s16             swing;
    u8              wriggles;
    s8              side;
    f32             hung;               /* How high he hangs */
    /* Tumbleweeds */
    LoonyWeed       weed[WEEDS];
    LoonyStuck      stuck[STUCK];
    s16             wind;
    s8              ride;               /* The one Link is on, -1: none */
    s16             rideAt;
    u8              rideLeft;
    u8              rideFree;           /* None takes him for a while */
    /* Spring Cleaning */
    LoonyTaken      swept[SWEPT];
    Vec3f           corner;
    Vec3f           sweepFrom;
    s16             sweepYaw;
    f32             sweepGo;            /* How far the broom is */
    f32             sweepTo;
    u16             sweepWait;
    u8              sweeping;
    u8              cornerSet;
    u8              dusted;
    /* Thin Ice */
    struct { s16 x; s16 z; u8 set; u8 there; Vec3f at; s16 pitch; s16 roll; } floe[FLOES * FLOES];
    struct { Vec3f at; u8 left; } hole[ICE_HOLES];
    u8              crack;
    Vec3f           crackAt;
    s16             crackYaw;
    u8              sunk;
    WildGlide       slip;
    /* Beach Ball */
    Vec3f           ball;               /* Its lowest point */
    Vec3f           ballVel;
    s16             ballYaw;
    s16             ballSpin;
    u8              ballOn;
    u8              ballFlat;           /* Squashed by the ground, frames */
    u8              ballWait;           /* Before it hits Link again */
    /* Open Grave */
    LoonyGrave      grave[GRAVES];
    LoonyGrave*     in;
    u8              fallen;             /* Frames since he fell in */
    u8              digs;
    u8              dug;
    /* Sprinklers */
    LoonySprinkler  sprinkler[SPRINKLERS];
    u8              wet;
    u8              green;
}
sWorld;

static int World_On(int effect)
{
    return Pack_Running(effect);
}

/* Something else has Link already */
static int World_LinkBusy(void)
{
    return sWorld.spider == SPIDER_WRAP || sWorld.spider == SPIDER_HANG || sWorld.ride >= 0 || sWorld.sunk || sWorld.in;
}

/*
 * Down Came the Spider
 */
static void World_SpiderGoes(int wait)
{
    sWorld.spider = SPIDER_FLEE;
    sWorld.spiderTime = wait;
}

static void World_LetDown(PlayState* play, Player* link)
{
    ChaosBase_SafeFall();
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 18, 6.f, 0xf4f4ffff);
    PlaySound(NA_SE_IT_LASH);
    PlaySound(SFX_THUD);
}

static void World_Spider(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Vec3f mid;
    f32 floor;
    f32 d;
    int side;

    sWorld.spiderTime++;
    if (sWorld.spider == SPIDER_FLEE)
    {
        sWorld.spiderUp += 16.f;
        if (sWorld.spiderUp > THREAD + 120.f && sWorld.spiderTime > 6 * FPS)
        {
            sWorld.spider = SPIDER_AWAY;
            sWorld.spiderTime = 0;
        }
        return;
    }
    if (!gChaosState.ctrl)
        return;
    d = Pack_DistXZ(&sWorld.spiderAt, &link->actor.world.pos);
    switch (sWorld.spider)
    {
    case SPIDER_AWAY:
        if (sWorld.spiderTime < FPS || !gPackEv.ground || !Pack_Free(link) || World_LinkBusy())
            break;
        sWorld.spider = SPIDER_DOWN;
        sWorld.spiderTime = 0;
        sWorld.spiderUp = THREAD;
        sWorld.spiderAt = link->actor.world.pos;
        PlaySound(SFX_LAUGH);
        break;
    case SPIDER_DOWN:
        /* Over him all the way down, but not as fast as he runs */
        if (d > 3.f)
        {
            to = Pack_Ahead(&sWorld.spiderAt, Wild_Yaw(&sWorld.spiderAt, &link->actor.world.pos), d < 4.6f ? d : 4.6f, 0.f);
            to.y = link->actor.world.pos.y;
            sWorld.spiderAt = to;
        }
        sWorld.spiderYaw += 0x60;
        if (sWorld.spiderUp > 105.f)
            sWorld.spiderUp -= 5.5f;
        PlaySound(SFX_LOOP(NA_SE_IT_HOOKSHOT_CHAIN));
        mid = sWorld.spiderAt;
        mid.y += sWorld.spiderUp;
        if (Zany_Struck(play, link, &mid, 80.f))
        {
            Brawl_HitMark(play, HITMARK_WHITE, &mid);
            PlaySound(SFX_STRIKE);
            Pack_FloatText(&mid, "SKREEE!", 0xff8060ff, 1);
            World_SpiderGoes(0);
            break;
        }
        if (sWorld.spiderUp > 110.f || d > 34.f || !gPackEv.ground || !Pack_Free(link) || World_LinkBusy())
        {
            if (sWorld.spiderTime > 14 * FPS)
                World_SpiderGoes(4 * FPS);
            break;
        }
        sWorld.spider = SPIDER_WRAP;
        sWorld.spiderTime = 0;
        sWorld.wriggles = WRIGGLES;
        sWorld.side = 0;
        sWorld.hung = 0.f;
        sWorld.spiderAt = link->actor.world.pos;
        Pack_Note(play, "GOTCHA!", 0xf0f0ffff);
        Pack_Voice(link, VOICE_SURPRISE);
        PlaySound(NA_SE_IT_LASH);
        break;
    case SPIDER_WRAP:
        /* Around and around him */
        Zany_Carry(play, link, &sWorld.spiderAt);
        link->actor.shape.rot.y += 0x1c00;
        sWorld.spiderYaw -= 0x1200;
        if (sWorld.spiderTime % 5 == 0)
            PlaySound(NA_SE_IT_LASH);
        if (sWorld.spiderTime % 2 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 1, 3.f, 0xf0f0ffff);
        if (sWorld.spiderTime < WRAP_FRAMES)
            break;
        sWorld.spider = SPIDER_HANG;
        sWorld.spiderTime = 0;
        Pack_Voice(link, VOICE_GROAN);
        break;
    case SPIDER_HANG:
        input = Wild_Input(play);
        side = input->rel.stick_x > 35 ? 1 : input->rel.stick_x < -35 ? -1 : 0;
        to = sWorld.spiderAt;
        floor = to.y;
        if (sWorld.hung < HANG_UP)
        {
            to.y += sWorld.hung + 26.f;
            if (!Pack_Blocked(play, &link->actor.world.pos, &to))
                sWorld.hung += 5.f;
            to.y = floor;
        }
        to.y += sWorld.hung;
        Zany_Carry(play, link, &to);
        link->actor.shape.rot.y += 0x80;
        Math_ScaledStepToS(&sWorld.swing, 0, 0x60);
        if (side && side != sWorld.side)
        {
            sWorld.side = side;
            sWorld.swing = (s16)(side * 0xe00);
            PlaySound(sWorld.wriggles & 1 ? NA_SE_IT_LASH : SFX_CURSOR);
            if (sWorld.wriggles % 5 == 0)
                Pack_Voice(link, VOICE_GROAN);
            if (sWorld.wriggles)
                sWorld.wriggles--;
        }
        if (sWorld.wriggles)
            break;
        World_LetDown(play, link);
        Pack_Voice(link, VOICE_FALL);
        World_SpiderGoes(0);
        break;
    }
}

static void World_DrawSpider(PlayState* play, Player* link)
{
    static const s16 kSpread[] = { 0x1a00, 0x900, -0x700, -0x1700 };
    MtxF f;
    MtxF leg;
    Vec3f mid;
    Vec3f top;
    f32 k;
    s16 beat;
    s16 fold;

    if (sWorld.spider == SPIDER_AWAY)
        return;
    k = GROWN ? 1.35f : 1.f;
    mid = sWorld.spiderAt;
    mid.y += sWorld.spiderUp;
    if (sWorld.spider == SPIDER_HANG)
        mid.y = link->actor.world.pos.y + 120.f * k;
    top = mid;
    top.y += THREAD + 60.f;
    K3_Begin(play, 0);
    K3_Beam(&mid, &top, 1.2f, 0xf0f0ffff);
    if (sWorld.spider == SPIDER_HANG)
    {
        top = mid;
        top.y = link->actor.world.pos.y + 46.f * k;
        K3_Beam(&top, &mid, 1.6f, 0xf0f0ffff);
    }
    /* Head down, its belly to him */
    K3_Frame(&f, &mid, (s16)(0x8000 + Math_SinS((s16)(sWorld.frames * 0x500)) * 0x300), sWorld.spiderYaw, 0, SPIDER);
    K3_Model(K3M_SPIDER_BODY, &f, 0);
    for (int i = 0; i < 8; ++i)
    {
        beat = (s16)(Math_SinS((s16)(sWorld.frames * (sWorld.spider == SPIDER_WRAP ? 0x1800 : 0x700) + i * 0x3100)) * (sWorld.spider == SPIDER_HANG ? 0x180 : 0x500));
        fold = sWorld.spider == SPIDER_WRAP ? 0x1000 : 0;
        Matrix_Push();
        Matrix_Put(&f);
        if (i & 1)
            Matrix_Scale(-1.f, 1.f, 1.f, MTXMODE_APPLY);
        Matrix_Translate(5.f, 9.f + (3 - i / 2) * 3.6f, 2.f, MTXMODE_APPLY);
        Matrix_RotateZS((s16)(kSpread[i / 2] + beat), MTXMODE_APPLY);
        Matrix_RotateXS(-0x4000, MTXMODE_APPLY);
        Matrix_RotateZS((s16)(-fold + beat / 2), MTXMODE_APPLY);
        Matrix_Get(&leg);
        Matrix_Pop();
        K3_ModelR(K3M_SPIDER_LEG, &leg, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    }
    if ((sWorld.spider == SPIDER_WRAP || sWorld.spider == SPIDER_HANG) && Wild_Visible(link))
    {
        /* More and more of it around him */
        K3_Frame(&f, &link->actor.world.pos, 0, link->actor.shape.rot.y, sWorld.swing, k);
        beat = sWorld.spider == SPIDER_WRAP ? sWorld.spiderTime : WRAP_FRAMES;
        K3_ModelR(K3M_COCOON, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.96f, Wild_Clamp(0.25f + 0.75f * beat / WRAP_FRAMES, 0.f, 1.f) * 0.92f, 0.96f, 0);
        if (sWorld.spider == SPIDER_WRAP)
        {
            for (int i = 0; i < 3; ++i)
            {
                top = Pack_Ahead(&link->actor.world.pos, (s16)(sWorld.frames * 0x1c00 + i * 0x5555), 13.f * k, (8.f + 11.f * i) * k);
                K3_Beam(&top, &mid, 0.7f, 0xf0f0ffff);
            }
        }
    }
    if (sWorld.spider == SPIDER_DOWN)
    {
        K3_Begin(play, 1);
        Zany_Shadow(&sWorld.spiderAt, 60.f + 70.f * (1.f - Wild_Clamp(sWorld.spiderUp / THREAD, 0.f, 1.f)), 150);
    }
}

/*
 * Tumbleweeds
 */
static void World_Unstick(PlayState* play, int weed)
{
    LoonyStuck* s;
    f32 y;

    for (int i = 0; i < STUCK; ++i)
    {
        s = &sWorld.stuck[i];
        if (!s->actor || (weed >= 0 && s->weed != weed))
            continue;
        if (Pack_ActorOk(play, s->actor, s->cat) && s->actor->id == s->id)
        {
            y = Pack_FloorAt(play, &s->actor->world.pos, 60.f);
            if (y > s->actor->world.pos.y - 260.f)
                s->actor->world.pos.y = y;
            else
                s->actor->world.pos = s->actor->home.pos;
            s->actor->shape.rot.x = s->rot.x;
            s->actor->shape.rot.z = s->rot.z;
            s->actor->freezeTimer = 0;
        }
        s->actor = NULL;
    }
}

static void World_ThrowOff(PlayState* play, Player* link)
{
    int i;

    i = sWorld.ride;
    if (i < 0)
        return;
    sWorld.ride = -1;
    sWorld.rideFree = 3 * FPS;
    if (!link)
        return;
    ChaosBase_Fling((s16)(sWorld.weed[i].yaw + 0x2000), 9.f, 8);
    Zany_Launch(link, 7.f);
    Pack_Voice(link, VOICE_FALL);
    PlaySound(SFX_BOUND);
}

static void World_WeedBreaks(PlayState* play, Player* link, int i)
{
    LoonyWeed* w;
    Vec3f mid;

    w = &sWorld.weed[i];
    mid = w->pos;
    mid.y += w->r + w->up;
    Wild_Shards(&mid, 22, 8.f, 0xb08850ff, 0x806030ff);
    Zany_SoundAt(play, &mid, NA_SE_EV_WOODBOX_BREAK);
    World_Unstick(play, i);
    if (sWorld.ride == i)
        World_ThrowOff(play, link);
    w->on = 0;
}

/* Upwind of him, off to a side */
static void World_NewWeed(PlayState* play, Player* link, LoonyWeed* w)
{
    Vec3f at;
    f32 y;

    for (int i = 0; i < 5; ++i)
    {
        at = Pack_Ahead(&link->actor.world.pos, (s16)(sWorld.wind + 0x8000), Pack_RandF(240.f, 520.f), 0.f);
        at = Pack_Ahead(&at, (s16)(sWorld.wind + 0x4000), Pack_RandF(-170.f, 170.f), 0.f);
        y = Pack_FloorAt(play, &at, 90.f);
        if (y < link->actor.world.pos.y - 200.f || y > link->actor.world.pos.y + 90.f || Pack_Blocked(play, &link->actor.world.pos, &at))
            continue;
        memset(w, 0, sizeof(*w));
        w->pos = at;
        w->pos.y = y;
        w->r = Pack_RandF(32.f, 46.f);
        w->yaw = (s16)(Wild_Yaw(&at, &link->actor.world.pos) + Pack_Rand(0x1000) - 0x800);
        w->up = 60.f;
        w->on = 1;
        return;
    }
}

static void World_Weeds(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP };
    LoonyWeed* w;
    LoonyStuck* s;
    Vec3f next;
    Vec3f mid;
    f32 floor;
    f32 speed;
    int slot;

    Pack_SignAir(AIR_STREAK, 12, 12.f * Math_SinS(sWorld.wind), 0.3f, 12.f * Math_CosS(sWorld.wind), 0xf4e4c0a0);
    if (!gChaosState.ctrl)
        return;
    if (sWorld.frames % 9 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_WIND_TRAP));
    if (sWorld.rideFree)
        sWorld.rideFree--;
    for (int i = 0; i < WEEDS; ++i)
    {
        w = &sWorld.weed[i];
        if (!w->on)
        {
            if (sWorld.frames % 24 == i * 6)
                World_NewWeed(play, link, w);
            continue;
        }
        if (Pack_DistXZ(&w->pos, &link->actor.world.pos) > 760.f)
        {
            World_Unstick(play, i);
            w->on = 0;
            continue;
        }
        Math_ScaledStepToS(&w->yaw, sWorld.wind, 0x40);
        speed = WEED_SPEED * (1.f + 0.2f * Math_SinS((s16)(sWorld.frames * 0x180 + i * 0x4000)));
        next = Pack_Ahead(&w->pos, w->yaw, speed, 0.f);
        floor = Pack_FloorAt(play, &next, 60.f);
        mid = next;
        mid.y += 20.f;
        if (floor < w->pos.y - 400.f || Pack_Blocked(play, &w->pos, &mid))
        {
            /* Around it, or that was that */
            w->yaw += 0x2800;
            if (++w->n > 5)
                World_WeedBreaks(play, link, i);
            continue;
        }
        w->up += w->pos.y - floor;
        next.y = floor;
        w->pos = next;
        w->rise -= 1.f;
        w->up += w->rise;
        w->spin += (s16)(speed / w->r * 10430.f);
        if (w->up <= 0.f)
        {
            w->up = 0.f;
            w->rise = w->rise < -3.f ? -w->rise * 0.45f : Pack_Rand(12) == 0 ? Pack_RandF(4.f, 8.f) : 0.f;
        }
        mid = w->pos;
        mid.y += w->r + w->up;
        if (Zany_Struck(play, link, &mid, w->r + 14.f))
        {
            PlaySound(SFX_STRIKE);
            World_WeedBreaks(play, link, i);
            continue;
        }
        /* Who is in its way sticks to it */
        if (sWorld.ride < 0 && !sWorld.rideFree && !World_LinkBusy() && Pack_Free(link) && Pack_DistXZ(&w->pos, &link->actor.world.pos) < w->r * 0.75f && fabsf(link->actor.world.pos.y - w->pos.y - w->up) < w->r * 1.2f)
        {
            sWorld.ride = i;
            sWorld.rideLeft = WEED_RIDE;
            sWorld.rideAt = (s16)(0x3000 - w->spin);
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Note(play, "OUCH! STUCK!", 0xffd080ff);
            Pack_Voice(link, VOICE_DAMAGE);
        }
        for (int c = 0; c < 3; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (c == 0 ? !Pack_LiveEnemy(a) || Wild_Middle(a) > 40.f : c == 1 ? !Pack_Person(a) : !Taken_Loose(link, a, LOOSE_SMALL))
                    continue;
                if (Pack_DistXZ(&w->pos, &a->world.pos) > w->r * 0.9f || fabsf(a->world.pos.y - w->pos.y) > w->r * 1.4f)
                    continue;
                slot = -1;
                for (int j = 0; j < STUCK; ++j)
                {
                    if (sWorld.stuck[j].actor == a)
                    {
                        slot = -1;
                        break;
                    }
                    if (!sWorld.stuck[j].actor)
                        slot = j;
                }
                if (slot < 0)
                    continue;
                s = &sWorld.stuck[slot];
                s->actor = a;
                s->id = a->id;
                s->cat = kCats[c];
                s->weed = i;
                s->at = (s16)(0x3000 - w->spin);
                s->rot = a->shape.rot;
                Zany_SoundAt(play, &a->world.pos, NA_SE_EV_WOODBOX_BREAK);
            }
        }
        if (sWorld.ride != i)
            continue;
        /* Around with it */
        next = w->pos;
        next.y += 2.f;
        Zany_Carry(play, link, &next);
        Brawl_Turn(link, w->yaw);
        Wild_Safe(link);
        if (sWorld.rideLeft % 14 == 0)
            PlaySound(NA_SE_PL_WALK_GROUND);
        if (!--sWorld.rideLeft)
            World_ThrowOff(play, link);
    }
    for (int i = 0; i < STUCK; ++i)
    {
        s = &sWorld.stuck[i];
        if (!s->actor)
            continue;
        if (!Pack_ActorOk(play, s->actor, s->cat) || s->actor->id != s->id)
        {
            s->actor = NULL;
            continue;
        }
        w = &sWorld.weed[s->weed];
        s->actor->freezeTimer = 3;
        slot = (s16)(w->spin + s->at);
        s->actor->world.pos = Pack_Ahead(&w->pos, w->yaw, Math_SinS((s16)slot) * w->r * 0.8f, w->r + w->up + Math_CosS((s16)slot) * w->r * 0.8f);
        s->actor->shape.rot.x = (s16)slot;
        s->actor->shape.rot.y = w->yaw;
    }
}

static void World_DrawWeeds(PlayState* play)
{
    const LoonyWeed* w;
    MtxF f;
    Vec3f mid;

    K3_Begin(play, 0);
    for (int i = 0; i < WEEDS; ++i)
    {
        w = &sWorld.weed[i];
        if (!w->on || Pack_Outside(play, &w->pos, w->r * 1.5f))
            continue;
        mid = w->pos;
        mid.y += w->r + w->up;
        /* Not all over the picture when it comes past the camera */
        if (Pack_Dist(&mid, &play->view.eye) < w->r + 60.f)
            continue;
        K3_Frame(&f, &mid, w->spin, w->yaw, 0, w->r / 40.f);
        K3_Model(K3M_TUMBLEWEED, &f, 0);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < WEEDS; ++i)
    {
        w = &sWorld.weed[i];
        if (w->on && !Pack_Outside(play, &w->pos, w->r * 1.5f))
            Zany_Shadow(&w->pos, w->r * 1.7f, 130);
    }
}

/*
 * Spring Cleaning
 */
/* Where the ground goes on, that way, up to `far` */
static f32 World_Way(PlayState* play, const Vec3f* from, s16 yaw, f32 far, Vec3f* out)
{
    Vec3f next;
    f32 d;
    f32 y;

    *out = *from;
    for (d = 0.f; d < far; d += 40.f)
    {
        next = Pack_Ahead(out, yaw, 40.f, 0.f);
        y = Pack_FloorAt(play, &next, 45.f);
        if (y < out->y - 50.f || Pack_Blocked(play, out, &next))
            break;
        next.y = y;
        *out = next;
    }
    return d;
}

/* The corner he is farthest from ending up in: one with a wall behind it, if there is any */
static void World_Corner(PlayState* play, Player* link)
{
    Vec3f at;
    f32 best;
    f32 d;
    s16 yaw;

    best = -1.f;
    yaw = (s16)Pack_Rand(0x10000);
    for (int i = 0; i < 8; ++i)
    {
        d = World_Way(play, &link->actor.world.pos, (s16)(yaw + i * 0x2000), 440.f, &at);
        if (d < 440.f)
            d += 500.f;
        if (d > 640.f && d < best + 1.f && best > 640.f)
            continue;
        if (d <= best)
            continue;
        best = d;
        sWorld.corner = at;
    }
    sWorld.cornerSet = 1;
}

static void World_Sweep(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP, ACTORCAT_MISC };
    Vec3f front;
    Vec3f to;
    f32 along;
    f32 across;
    f32 x;
    f32 z;
    f32 s;
    f32 c;
    int n;

    if (!gChaosState.ctrl)
        return;
    if (!sWorld.sweeping)
    {
        if (sWorld.sweepWait)
        {
            sWorld.sweepWait--;
            if (sWorld.sweepWait == FPS)
                Pack_Tone(SFX_FOUND, -4);
            return;
        }
        if (!sWorld.cornerSet || Pack_DistXZ(&sWorld.corner, &link->actor.world.pos) < 170.f || Pack_DistXZ(&sWorld.corner, &link->actor.world.pos) > 700.f || fabsf(sWorld.corner.y - link->actor.world.pos.y) > 150.f)
            World_Corner(play, link);
        sWorld.sweepYaw = Wild_Yaw(&link->actor.world.pos, &sWorld.corner);
        World_Way(play, &link->actor.world.pos, (s16)(sWorld.sweepYaw + 0x8000), 230.f, &sWorld.sweepFrom);
        sWorld.sweepTo = Pack_DistXZ(&sWorld.sweepFrom, &sWorld.corner);
        sWorld.sweepGo = -40.f;
        sWorld.sweeping = 1;
        sWorld.dusted = 0;
        return;
    }
    s = Math_SinS(sWorld.sweepYaw);
    c = Math_CosS(sWorld.sweepYaw);
    sWorld.sweepGo += BROOM_SPEED;
    if (sWorld.frames % 12 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_SAND_STORM));
    if (sWorld.frames % 12 == 3)
        PlaySound(NA_SE_IT_SWORD_SWING_HARD);
    front = Pack_Ahead(&sWorld.sweepFrom, sWorld.sweepYaw, sWorld.sweepGo + 60.f, 0.f);
    front.y = Pack_FloorAt(play, &front, 80.f);
    if (front.y < sWorld.sweepFrom.y - 200.f)
        front.y = sWorld.sweepFrom.y;
    /* Dust before it, all the way across */
    for (int i = 0; i < 3; ++i)
    {
        to = Pack_Ahead(&front, (s16)(sWorld.sweepYaw + 0x4000), Pack_RandF(-150.f, 150.f), 6.f);
        Pack_Burst(&to, PART_SMOKE, 1, 4.f, 0xc8b898c0);
    }
    x = link->actor.world.pos.x - sWorld.sweepFrom.x;
    z = link->actor.world.pos.z - sWorld.sweepFrom.z;
    along = x * s + z * c;
    across = x * c - z * s;
    if (along > sWorld.sweepGo - 30.f && along < sWorld.sweepGo + 70.f && fabsf(across) < BROOM_WIDE && fabsf(link->actor.world.pos.y - front.y) < 90.f && !World_LinkBusy())
    {
        if (!sWorld.dusted)
        {
            sWorld.dusted = 1;
            Pack_Note(play, "OUT WITH THE DUST!", 0xf0e0b0ff);
            Pack_Voice(link, VOICE_SURPRISE);
        }
        LINK_SPEED(link) = 0.f;
        Brawl_Turn(link, (s16)(link->actor.shape.rot.y + 0x1400));
        Brawl_Push(link, sWorld.sweepYaw, Wild_Clamp(sWorld.sweepGo + 76.f - along, 4.f, 26.f));
        Brawl_Push(link, (s16)(sWorld.sweepYaw + 0x4000), -across * 0.05f);
    }
    n = 0;
    for (int k = 0; k < (int)ARRAY_COUNT(kCats); ++k)
    {
        EACH_ACTOR(a, play, kCats[k])
        {
            if (k == 0 ? !Pack_LiveEnemy(a) : k == 1 ? !Pack_Person(a) : k == 2 ? !Taken_Loose(link, a, LOOSE_SMALL) : a->id != ACTOR_EN_ITEM00 || !a->update || !a->draw)
                continue;
            x = a->world.pos.x - sWorld.sweepFrom.x;
            z = a->world.pos.z - sWorld.sweepFrom.z;
            along = x * s + z * c;
            across = x * c - z * s;
            if (along < sWorld.sweepGo - 40.f || along > sWorld.sweepGo + 84.f + (n % 4) * 9.f || fabsf(across) > BROOM_WIDE || fabsf(a->world.pos.y - front.y) > 90.f)
                continue;
            if (k == 2 && !Taken_Is(sWorld.swept, SWEPT, a) && Taken_Add(sWorld.swept, SWEPT, a) < 0)
                continue;
            if (k == 0)
                Brawl_Hold(a);
            else
                a->freezeTimer = 3;
            /* Tumbling along before it, closer and closer together */
            across *= 0.95f;
            along = sWorld.sweepGo + 80.f + (n % 4) * 9.f;
            if (along > sWorld.sweepTo - 10.f)
                along = sWorld.sweepTo - 10.f;
            to.x = sWorld.sweepFrom.x + along * s + across * c;
            to.z = sWorld.sweepFrom.z + along * c - across * s;
            to.y = a->world.pos.y;
            to.y = Pack_FloorAt(play, &to, 60.f);
            if (to.y > a->world.pos.y - 120.f && !Pack_Blocked(play, &a->world.pos, &to))
                a->world.pos = to;
            a->shape.rot.y += 0x1200;
            n++;
        }
    }
    if (sWorld.sweepGo < sWorld.sweepTo - 70.f)
        return;
    /* There. All of it in a heap */
    sWorld.sweeping = 0;
    sWorld.sweepWait = SWEEP_EVERY - (u16)(sWorld.sweepTo / BROOM_SPEED);
    to = sWorld.corner;
    to.y += 10.f;
    Pack_Burst(&to, PART_SMOKE, 24, 9.f, 0xc8b898e0);
    Pack_Burst(&to, PART_CONFETTI, 10, 7.f, 0x90805cff);
    Zany_SoundAt(play, &to, SFX_THUD);
    Zany_SoundAt(play, &to, NA_SE_EV_WOODBOX_BREAK);
    Pack_Quake(play, 4, 8);
    if (!sWorld.dusted || Pack_DistXZ(&sWorld.corner, &link->actor.world.pos) > 150.f)
        return;
    Pack_Trip(play, link);
    if (Pack_Rand(2))
        Pack_Voice(link, VOICE_SNEEZE);
}

static void World_DrawBroom(PlayState* play)
{
    MtxF f;
    Vec3f at;
    Vec3f top;
    s16 stroke;
    f32 lift;

    if (!sWorld.sweeping)
        return;
    /* From side to side as it comes, its bristles on the ground (its stick is along its x) */
    stroke = (s16)(sWorld.frames * 0xa00);
    at = Pack_Ahead(&sWorld.sweepFrom, sWorld.sweepYaw, sWorld.sweepGo + 24.f * Math_CosS((s16)(stroke * 2)), 0.f);
    at = Pack_Ahead(&at, (s16)(sWorld.sweepYaw + 0x4000), 120.f * Math_SinS(stroke), 0.f);
    top = at;
    lift = Pack_FloorAt(play, &at, 90.f);
    at.y = lift > at.y - 200.f ? lift : sWorld.sweepFrom.y;
    lift = 9.f * fabsf(Math_CosS(stroke));
    at.y += lift;
    K3_Begin(play, 0);
    K3_Frame(&f, &at, (s16)(-0xa00 + 0x500 * Math_CosS((s16)(stroke * 2))), sWorld.sweepYaw, (s16)(-Math_CosS(stroke) * 0x900), BROOM);
    K3_ModelR(K3M_PROP_BROOM, &f, 0.f, 45.f, 0.f, 0, 0, -0x4000, 1.f, 1.f, 1.f, 0);
    K3_Begin(play, 1);
    Zany_Shadow(&top, 190.f, 140);
}

/*
 * Thin Ice
 */
static void World_Floes(PlayState* play, Player* link)
{
    __typeof__(&sWorld.floe[0]) f;
    int cx;
    int cz;
    int x;
    int z;
    int looked;

    /* The sheets around him, each looked at once */
    cx = Wild_Cell(link->actor.world.pos.x + FLOE_X * 0.5f, FLOE_X);
    cz = Wild_Cell(link->actor.world.pos.z + FLOE_Z * 0.5f, FLOE_Z);
    looked = 0;
    for (int i = 0; i < FLOES * FLOES; ++i)
    {
        x = cx + i % FLOES - FLOES / 2;
        z = cz + i / FLOES - FLOES / 2;
        f = &sWorld.floe[((x % FLOES + FLOES) % FLOES) + FLOES * ((z % FLOES + FLOES) % FLOES)];
        if (f->set && f->x == x && f->z == z)
            continue;
        if (++looked > 8)
            break;
        f->set = 1;
        f->x = x;
        f->z = z;
        f->at.x = x * FLOE_X;
        f->at.y = link->actor.world.pos.y;
        f->at.z = z * FLOE_Z + (x & 1 ? FLOE_Z * 0.5f : 0.f);
        f->there = Zany_Lie(play, &f->at, &f->pitch, &f->roll) && fabsf(f->at.y - link->actor.world.pos.y) < 140.f;
    }
}

static void World_Ice(PlayState* play, Player* link)
{
    Input* input;
    f32 d;

    World_Floes(play, link);
    for (int i = 0; i < ICE_HOLES; ++i)
    {
        if (sWorld.hole[i].left)
            sWorld.hole[i].left--;
    }
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (sWorld.sunk)
    {
        /* In the water, up to his neck */
        sWorld.sunk++;
        Zany_Carry(play, link, &sWorld.crackAt);
        Wild_Safe(link);
        if (sWorld.sunk % 9 == 0)
        {
            Pack_Burst(&link->actor.world.pos, PART_DROP, 7, 6.f, 0xc0e8ffff);
            PlaySound(NA_SE_EV_DIVE_INTO_WATER);
        }
        if (sWorld.sunk < SUNK_FRAMES)
            return;
        sWorld.sunk = 0;
        d = 64.f;
        link->actor.world.pos = Pack_Ahead(&sWorld.crackAt, link->actor.shape.rot.y, 0.f, 1.f);
        ChaosBase_Fling(link->actor.shape.rot.y, d / 9.f, 9);
        Pack_Note(play, "BRRRR!", 0xa0e0ffff);
        Zany_Ice(play, link, HALF_HEART);
        return;
    }
    if (!gPackEv.ground || !Pack_Free(link) || World_LinkBusy())
    {
        sWorld.slip.x = sWorld.slip.z = 0.f;
        return;
    }
    /* A little of the way he went goes on by itself */
    d = Brawl_StickAmount(input);
    if (LINK_SPEED(link) > 3.f)
    {
        sWorld.slip.x = Math_SinS(link->actor.world.rot.y) * LINK_SPEED(link) * 0.55f;
        sWorld.slip.z = Math_CosS(link->actor.world.rot.y) * LINK_SPEED(link) * 0.55f;
    }
    else
        Wild_Glide(link, &sWorld.slip, 0.93f, 0.4f);
    if (LINK_SPEED(link) > 1.5f && (d > 20.f || Pack_Rolling(link)))
    {
        if (sWorld.crack && Pack_DistXZ(&sWorld.crackAt, &link->actor.world.pos) > 34.f)
            sWorld.crack = 0;
        return;
    }
    if (!sWorld.crack || Pack_DistXZ(&sWorld.crackAt, &link->actor.world.pos) > 34.f)
    {
        sWorld.crackAt = link->actor.world.pos;
        sWorld.crackYaw = (s16)Pack_Rand(0x10000);
        sWorld.crack = 1;
    }
    sWorld.crackAt.y = link->actor.world.pos.y;
    if (sWorld.crack++ % 8 == 3)
    {
        Pack_Tone(NA_SE_EV_ICE_BROKEN, 7 - sWorld.crack / 6);
        Pack_Burst(&link->actor.world.pos, PART_CONFETTI, 2, 3.f, 0xe8f8ffff);
    }
    if (sWorld.crack < CRACK_FRAMES)
        return;
    /* And through */
    for (int i = 0; i < ICE_HOLES; ++i)
    {
        if (sWorld.hole[i].left && i < ICE_HOLES - 1)
            continue;
        sWorld.hole[i].at = sWorld.crackAt;
        sWorld.hole[i].left = 160;
        break;
    }
    sWorld.crack = 0;
    sWorld.sunk = 1;
    sWorld.slip.x = sWorld.slip.z = 0.f;
    PlaySound(NA_SE_EV_ICE_BROKEN);
    PlaySound(NA_SE_EV_DIVE_INTO_WATER);
    Pack_Voice(link, VOICE_FALL);
    Pack_Burst(&sWorld.crackAt, PART_CONFETTI, 16, 7.f, 0xe0f4ffff);
    Pack_Burst(&sWorld.crackAt, PART_DROP, 16, 9.f, 0xc0e8ffff);
}

static void World_DrawIce(PlayState* play)
{
    const __typeof__(sWorld.floe[0])* e;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < FLOES * FLOES; ++i)
    {
        e = &sWorld.floe[i];
        if (!e->set || !e->there || Pack_Outside(play, &e->at, 70.f))
            continue;
        K3_Frame(&f, &e->at, e->pitch, 0, e->roll, 1.f);
        K3_ModelR(K3M_ICE_FLOE, &f, 0.f, 0.5f, 0.f, 0, (s16)(((e->x * 5 + e->z * 3) % 6) * 0x2aab), 0, 1.f, 1.f, 1.f, 0);
    }
    for (int i = 0; i < ICE_HOLES; ++i)
    {
        if (!sWorld.hole[i].left)
            continue;
        k = Wild_Clamp(sWorld.hole[i].left / 14.f, 0.f, 1.f);
        if (Zany_FlatFrame(play, &f, &sWorld.hole[i].at, (s16)(i * 0x3300), 1.f, k))
            K3_Model(K3M_ICE_HOLE, &f, 0);
    }
    if (sWorld.crack > 1 && Zany_FlatFrame(play, &f, &sWorld.crackAt, sWorld.crackYaw, 1.f, 0.25f + 0.75f * sWorld.crack / CRACK_FRAMES))
        K3_Model(K3M_ICE_CRACKS, &f, 0);
}

/*
 * Beach Ball
 */
static void World_BallHits(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP };
    Vec3f mid;
    Vec3f to;
    Vec3f at;
    f32 d;
    s16 yaw;

    mid = sWorld.ball;
    mid.y += BALL_R;
    at = link->actor.world.pos;
    at.y += TALL * 0.5f;
    if (sWorld.ballWait)
        sWorld.ballWait--;
    else if (Pack_Dist(&mid, &at) < BALL_R + 8.f && !World_LinkBusy())
    {
        d = Pack_DistXZ(&mid, &at);
        yaw = d < 20.f ? sWorld.ballYaw : Wild_Yaw(&mid, &at);
        sWorld.ballWait = FPS;
        PlaySound(SFX_BOUND);
        Pack_Tone(SFX_BOUND, -8);
        Pack_Burst(&at, PART_STAR, 8, 6.f, 0xfff0a0ff);
        if (link->actor.world.pos.y > sWorld.ball.y + BALL_R * 1.4f)
        {
            /* On top of it: boing */
            Zany_Launch(link, 14.f);
            Pack_Note(play, "BOING!", 0xffe070ff);
            return;
        }
        ChaosBase_Fling(yaw, 13.f, 10);
        Zany_Launch(link, 8.f);
        Pack_Note(play, "BOWLED OVER!", 0xffe070ff);
        Pack_Voice(link, VOICE_FALL);
    }
    for (int c = 0; c < 3; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Pack_Person(a) : !Wild_IsPot(a))
                continue;
            at = a->world.pos;
            at.y += 14.f;
            if (Pack_Dist(&mid, &at) > BALL_R + 6.f)
                continue;
            yaw = Wild_Yaw(&mid, &at);
            if (c == 1)
            {
                to = Pack_Ahead(&a->world.pos, yaw, 60.f, 0.f);
                Pack_StepToward(play, a, &to, 24.f);
                continue;
            }
            if (sWorld.frames % 8 == 0)
                Wild_Hit(play, a);
            if (c == 0)
                Brawl_Knock(a, yaw, 140.f);
        }
    }
}

static void World_Ball(PlayState* play, Player* link)
{
    Vec3f next;
    Vec3f mid;
    f32 floor;
    f32 speed;
    int struck;

    if (!gChaosState.ctrl)
        return;
    if (sWorld.ballOn && (Pack_DistXZ(&sWorld.ball, &link->actor.world.pos) > 900.f || sWorld.ball.y < link->actor.world.pos.y - 700.f))
        sWorld.ballOn = 0;
    if (!sWorld.ballOn)
    {
        /* Out of the sky */
        if (!Zany_SpotSeen(play, 190.f, 300.f, &next))
            return;
        sWorld.ball = next;
        sWorld.ball.y += 420.f;
        sWorld.ballVel.x = sWorld.ballVel.z = sWorld.ballVel.y = 0.f;
        sWorld.ballYaw = Wild_Yaw(&next, &link->actor.world.pos);
        sWorld.ballOn = 1;
        return;
    }
    if (sWorld.ballFlat)
        sWorld.ballFlat--;
    sWorld.ballVel.y -= 0.85f;
    next.x = sWorld.ball.x + sWorld.ballVel.x;
    next.y = sWorld.ball.y + 30.f;
    next.z = sWorld.ball.z + sWorld.ballVel.z;
    mid = sWorld.ball;
    mid.y += 30.f;
    /* Its side meets the walls, not its middle */
    speed = sqrtf(sWorld.ballVel.x * sWorld.ballVel.x + sWorld.ballVel.z * sWorld.ballVel.z);
    if (speed > 0.5f)
    {
        Vec3f side = Pack_Ahead(&mid, sWorld.ballYaw, 90.f, 0.f);

        if (Pack_Blocked(play, &mid, &side))
        {
            sWorld.ballYaw += (s16)(0x8000 + Pack_Rand(0x3000) - 0x1800);
            sWorld.ballVel.x = Math_SinS(sWorld.ballYaw) * speed;
            sWorld.ballVel.z = Math_CosS(sWorld.ballYaw) * speed;
            next = mid;
            Pack_Tone(SFX_BOUND, -5);
        }
    }
    sWorld.ball.x = next.x;
    sWorld.ball.z = next.z;
    sWorld.ball.y += sWorld.ballVel.y;
    sWorld.ballSpin += (s16)(speed / BALL_R * 10430.f);
    mid = sWorld.ball;
    mid.y += BALL_R;
    struck = !sWorld.ballWait && Zany_Struck(play, link, &mid, BALL_R + 16.f);
    if (struck)
    {
        /* Boing, the other way */
        sWorld.ballYaw = Wild_Yaw(&link->actor.world.pos, &sWorld.ball);
        sWorld.ballVel.x = Math_SinS(sWorld.ballYaw) * 13.f;
        sWorld.ballVel.y = 11.f;
        sWorld.ballVel.z = Math_CosS(sWorld.ballYaw) * 13.f;
        sWorld.ballWait = FPS;
        PlaySound(SFX_STRIKE);
        Pack_Tone(SFX_BOUND, -8);
    }
    floor = Pack_FloorAt(play, &sWorld.ball, 90.f);
    if (floor < link->actor.world.pos.y - 600.f)
        floor = sWorld.ball.y - 100.f;
    if (sWorld.ball.y <= floor && sWorld.ballVel.y < 0.f)
    {
        /* Up again, mostly toward him */
        sWorld.ball.y = floor;
        sWorld.ballFlat = 7;
        sWorld.ballVel.y = Pack_RandF(12.f, 17.f);
        sWorld.ballYaw = (s16)(Wild_Yaw(&sWorld.ball, &link->actor.world.pos) + Pack_Rand(0x4000) - 0x2000);
        speed = Wild_Clamp(Pack_DistXZ(&sWorld.ball, &link->actor.world.pos) / 26.f, 6.f, 13.f);
        sWorld.ballVel.x = Math_SinS(sWorld.ballYaw) * speed;
        sWorld.ballVel.z = Math_CosS(sWorld.ballYaw) * speed;
        Zany_SoundAt(play, &sWorld.ball, SFX_BOUND);
        Pack_Tone(SFX_BOUND, -9);
        Pack_Burst(&sWorld.ball, PART_SMOKE, 12, 9.f, 0xe0d4b8b0);
        Pack_Quake(play, 4, 6);
    }
    World_BallHits(play, link);
}

static void World_DrawBall(PlayState* play)
{
    MtxF f;
    Vec3f mid;
    Vec3f shadow;
    f32 flat;
    f32 y;

    if (!sWorld.ballOn)
        return;
    mid = sWorld.ball;
    mid.y += BALL_R;
    if (Pack_Dist(&mid, &play->view.eye) < BALL_R * 1.12f || Pack_Outside(play, &mid, BALL_R * 1.3f))
        return;
    flat = 1.f - 0.2f * Math_SinS((s16)(sWorld.ballFlat * 0x1249));
    K3_Begin(play, 0);
    /* Flat along the ground, turned within that */
    K3_Frame(&f, &sWorld.ball, 0, sWorld.ballYaw, 0, BALL_R / 50.f);
    Matrix_Push();
    Matrix_Put(&f);
    Matrix_Scale(2.f - flat, flat, 2.f - flat, MTXMODE_APPLY);
    Matrix_Translate(0.f, 50.f, 0.f, MTXMODE_APPLY);
    Matrix_RotateXS(sWorld.ballSpin, MTXMODE_APPLY);
    Matrix_RotateZS(0x1800, MTXMODE_APPLY);
    Matrix_Get(&f);
    Matrix_Pop();
    K3_Model(K3M_BEACH_BALL, &f, 0);
    shadow = sWorld.ball;
    y = Pack_FloorAt(play, &shadow, 60.f);
    if (y < shadow.y - 900.f)
        return;
    shadow.y = y;
    K3_Begin(play, 1);
    Zany_Shadow(&shadow, 260.f, 170);
}

/*
 * Open Grave
 */
static int World_InGrave(const LoonyGrave* g, const Vec3f* p)
{
    f32 x;
    f32 z;
    f32 s;
    f32 c;

    x = p->x - g->pos.x;
    z = p->z - g->pos.z;
    s = Math_SinS(g->yaw);
    c = Math_CosS(g->yaw);
    return fabsf(x * c - z * s) < 17.f && fabsf(x * s + z * c) < 32.f && fabsf(p->y - g->pos.y) < 24.f;
}

static void World_Graves(PlayState* play, Player* link)
{
    LoonyGrave* g;
    LoonyGrave* free;
    Input* input;
    Vec3f at;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    free = NULL;
    for (g = sWorld.grave; g < sWorld.grave + GRAVES; ++g)
    {
        if (!g->on)
        {
            free = g;
            continue;
        }
        if (g->going)
        {
            if (!--g->going)
                g->on = 0;
            continue;
        }
        if (g->age < 60)
            g->age++;
        if (g->age == 60 && g != sWorld.in && Pack_DistXZ(&g->pos, &link->actor.world.pos) > 320.f)
            g->going = 12;
        if (g->age < 12)
        {
            at = Pack_Ahead(&g->pos, (s16)Pack_Rand(0x10000), 24.f, 2.f);
            Pack_Burst(&at, PART_SMOKE, 1, 3.f, 0x806040c0);
            continue;
        }
        /* The others aren't more careful than him */
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (!Pack_LiveEnemy(a) || Wild_Middle(a) > 32.f || !World_InGrave(g, &a->world.pos))
                continue;
            Wild_Hit(play, a);
            a->world.pos = Pack_Place(play, &a->world.pos, g->yaw, 60.f);
            Pack_Burst(&a->world.pos, PART_SMOKE, 6, 4.f, 0x806040c0);
        }
        if (!sWorld.in && gPackEv.ground && Pack_Free(link) && !World_LinkBusy() && !sWorld.dug && World_InGrave(g, &link->actor.world.pos))
        {
            sWorld.in = g;
            sWorld.fallen = 0;
            sWorld.digs = DIGS;
            Pack_Voice(link, VOICE_FALL);
            PlaySound(NA_SE_EV_DROP_FALL);
        }
    }
    if (sWorld.dug)
        sWorld.dug--;
    if (sWorld.in)
    {
        g = sWorld.in;
        input = Wild_Input(play);
        if (sWorld.fallen < 250)
            sWorld.fallen++;
        if (sWorld.fallen == 14)
        {
            Pack_Burst(&g->pos, PART_SMOKE, 16, 6.f, 0x806040d0);
            PlaySound(SFX_THUD);
            PlaySound(NA_SE_EV_DIG_UP);
            Pack_Note(play, "R.I.P.", 0xd0d8e0ff);
        }
        if (sWorld.fallen > 14 && (input->press.button & A_BUTTON))
        {
            if (sWorld.digs)
                sWorld.digs--;
            PlaySound(NA_SE_EV_DIG_UP);
            Pack_Burst(&g->pos, PART_SMOKE, 3, 5.f, 0x806040c0);
            Pack_Burst(&g->pos, PART_CONFETTI, 3, 6.f, 0x70502cff);
        }
        if (sWorld.fallen > 14 && sWorld.fallen % (2 * FPS) == 0)
        {
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_GROAN);
        }
        if (sWorld.fallen == 250)
            sWorld.fallen = 250 - 2 * FPS;
        Zany_Carry(play, link, &g->pos);
        Wild_Safe(link);
        if (sWorld.digs)
            return;
        /* Out he comes, all over earth */
        sWorld.in = NULL;
        sWorld.dug = FPS;
        g->going = 12;
        Zany_Launch(link, 10.f);
        ChaosBase_Fling((s16)(g->yaw + 0x8000), 5.f, 12);
        Pack_Burst(&g->pos, PART_SMOKE, 18, 8.f, 0x806040d0);
        Pack_Burst(&g->pos, PART_CONFETTI, 14, 8.f, 0x70502cff);
        PlaySound(NA_SE_EV_ROCK_BROKEN);
        Pack_Voice(link, VOICE_LINK);
        return;
    }
    if (sWorld.frames % GRAVE_EVERY || !free || !gPackEv.ground || !Pack_Free(link))
        return;
    /* Right where he is going */
    at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, LINK_SPEED(link) > 3.f ? 150.f : 85.f, 0.f);
    y = Pack_FloorAt(play, &at, 40.f);
    if (fabsf(y - link->actor.world.pos.y) > 45.f || Pack_Blocked(play, &link->actor.world.pos, &at))
        return;
    at.y = y;
    for (g = sWorld.grave; g < sWorld.grave + GRAVES; ++g)
    {
        if (g->on && Pack_DistXZ(&g->pos, &at) < 90.f)
            return;
    }
    memset(free, 0, sizeof(*free));
    free->on = 1;
    free->pos = at;
    free->yaw = (s16)(link->actor.shape.rot.y + 0x8000);
    PlaySound(NA_SE_EV_ROCK_BROKEN);
    PlaySound(NA_SE_EV_BLOCK_SHAKE);
}

static void World_DrawGraves(PlayState* play)
{
    const LoonyGrave* g;
    MtxF f;
    f32 k;
    f32 shake;

    K3_Begin(play, 0);
    for (g = sWorld.grave; g < sWorld.grave + GRAVES; ++g)
    {
        if (!g->on || Pack_Outside(play, &g->pos, 90.f))
            continue;
        k = g->going ? g->going / 12.f : Wild_Clamp(g->age / 12.f, 0.05f, 1.f);
        if (!Zany_FlatFrame(play, &f, &g->pos, g->yaw, 0.6f, 1.f))
            continue;
        if (g != sWorld.in || sWorld.fallen < 14)
            K3_ModelR(K3M_GRAVE_PIT, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
        else
        {
            /* Filled in, and something stirs in it */
            shake = 1.f + 0.05f * Math_SinS((s16)(sWorld.frames * 0x2400)) + 0.02f * (DIGS - sWorld.digs);
            K3_ModelR(K3M_DIRT_MOUND, &f, 0.f, -2.f, 0.f, 0, 0, 0, 0.85f * shake, 1.f * shake, 1.45f * shake, 0);
        }
        /* Up out of the ground behind his head (its writing toward who comes) */
        K3_ModelR(K3M_GRAVESTONE, &f, 0.f, -46.f * (1.f - k), -46.f, 0, 0, (s16)(g->age < 12 ? Math_SinS((s16)(g->age * 0x5000)) * 0x200 : 0), 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Sprinklers
 */
static void World_Sprinkle(PlayState* play, Player* link)
{
    LoonySprinkler* s;
    Vec3f at;
    f32 d;
    s16 yaw;
    s16 off;

    if (sWorld.wet)
        sWorld.wet--;
    if (sWorld.green)
    {
        sWorld.green--;
        if (sWorld.green % 6 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_BUBBLE, 1, 3.f, 0x70d020ff);
    }
    if (!gChaosState.ctrl)
        return;
    if (sWorld.frames % 8 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_WATER_WALL));
    for (int i = 0; i < SPRINKLERS; ++i)
    {
        s = &sWorld.sprinkler[i];
        d = Pack_DistXZ(&s->pos, &link->actor.world.pos);
        if (!s->on)
        {
            if (sWorld.frames % 20 != i * 4 || !Pack_Spot(play, &link->actor.world.pos, 90.f, 260.f, &s->pos))
                continue;
            for (int j = 0; j < SPRINKLERS; ++j)
            {
                if (j != i && sWorld.sprinkler[j].on && Pack_DistXZ(&sWorld.sprinkler[j].pos, &s->pos) < 110.f)
                    d = -1.f;
            }
            if (d < 0.f)
                continue;
            s->on = 1;
            s->age = s->green = s->broken = 0;
            s->yaw = (s16)Pack_Rand(0x10000);
            s->turn = (i & 1 ? 1 : -1) * (0x2c0 + Pack_Rand(0x180));
            Pack_Burst(&s->pos, PART_SMOKE, 5, 3.f, 0x907850c0);
            Zany_SoundAt(play, &s->pos, SFX_POP);
            continue;
        }
        if (d > 460.f || (s->broken && !--s->broken))
        {
            s->on = 0;
            continue;
        }
        if (s->age < 200)
            s->age++;
        if (s->broken)
        {
            /* Its pipe is open */
            at = s->pos;
            at.y += 10.f;
            Pack_Burst(&at, PART_DROP, 3, 8.f, 0xc0e8ffff);
            if (d < 34.f && gPackEv.ground)
                Zany_Launch(link, 13.f);
            continue;
        }
        s->yaw += s->turn;
        if (s->green)
            s->green--;
        else if (sWorld.frames % (7 * FPS) == 40 && i == sWorld.frames / (7 * FPS) % SPRINKLERS)
        {
            s->green = 5 * FPS;
            Zany_SoundAt(play, &s->pos, NA_SE_EN_AWA_BOUND);
        }
        at = s->pos;
        at.y += 12.f;
        if (s->age > 14 && link->meleeWeaponState && Pack_Dist(&at, &link->bodyPartsPos[BP_L_HAND]) < 44.f)
        {
            s->broken = 3 * FPS;
            PlaySound(SFX_STRIKE);
            Zany_SoundAt(play, &at, NA_SE_EV_ROCK_BROKEN);
            continue;
        }
        if (s->age < 16)
            continue;
        yaw = Wild_Yaw(&s->pos, &link->actor.world.pos);
        off = (s16)(yaw - s->yaw);
        /* Two of them, either way */
        if (off > 0x4000 || off < -0x4000)
            off += 0x8000;
        if (d < 24.f || d > JET || fabsf(off) > 0x500 + 60000.f / (d + 20.f) || fabsf(link->actor.world.pos.y - s->pos.y) > 60.f || World_LinkBusy())
            continue;
        Brawl_Push(link, yaw, 11.f - 4.f * d / JET);
        Brawl_Push(link, (s16)(yaw + (s->turn > 0 ? 0x4000 : -0x4000)), 3.f);
        if (sWorld.frames % 2 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_DROP, 2, 5.f, s->green ? 0x80e030ff : 0xc0e8ffff);
        if (!sWorld.wet)
            PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        sWorld.wet = 12;
        if (!s->green || sWorld.green > FPS)
            continue;
        sWorld.green = 4 * FPS;
        Pack_Hurt(play, link, HALF_HEART, 0);
        Pack_Note(play, "THAT'S NOT WATER!", 0x90f040ff);
        Pack_Voice(link, VOICE_SNEEZE);
    }
}

static void World_DrawSprinklers(PlayState* play)
{
    const LoonySprinkler* s;
    MtxF f;
    Vec3f jet[7];
    Vec3f from;
    f32 k;
    u32 water;
    u32 thick;

    K3_Begin(play, 0);
    for (int i = 0; i < SPRINKLERS; ++i)
    {
        s = &sWorld.sprinkler[i];
        if (!s->on || s->broken || Pack_Outside(play, &s->pos, 30.f))
            continue;
        k = Wild_Clamp(s->age / 12.f, 0.f, 1.f);
        from = s->pos;
        from.y -= 26.f * (1.f - k);
        K3_Frame(&f, &from, 0, (s16)(s->yaw - 0x4000), 0, 1.7f);
        K3_Model(K3M_SPRINKLER, &f, 0);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < SPRINKLERS; ++i)
    {
        s = &sWorld.sprinkler[i];
        if (!s->on || Pack_Outside(play, &s->pos, JET))
            continue;
        water = s->green ? 0x60d01000 : 0x90d0ff00;
        thick = s->green ? 0xc8ff6000 : 0xf0fcff00;
        if (s->broken)
        {
            for (int p = 0; p < 7; ++p)
            {
                jet[p] = s->pos;
                jet[p].y += p * 15.f;
            }
            K3_Ribbon(jet, 7, 20.f, 34.f, water | 0xa0);
            K3_Ribbon(jet, 7, 8.f, 16.f, thick | 0xd0);
            continue;
        }
        if (s->age < 16)
            continue;
        k = Wild_Clamp((s->age - 15) / 12.f, 0.f, 1.f);
        for (int side = 0; side < 2; ++side)
        {
            /* It bends back behind the turning head, and comes down */
            for (int p = 0; p < 7; ++p)
            {
                f32 t = p / 6.f * k;

                jet[p] = Pack_Ahead(&s->pos, (s16)(s->yaw + side * 0x8000 - s->turn * 5.f * t), 14.f + (JET - 14.f) * t, 22.f + 92.f * t * (1.f - t) - 18.f * t);
            }
            /* It comes in pulses, breaks up into drops, and splashes where it lands */
            K3_Ribbon(jet, 7, 7.f, 40.f, water | (sWorld.frames & 2 ? 0x90 : 0x68));
            K3_Ribbon(jet, 6, 4.f, 10.f, thick | 0xe0);
            K3_Halo(&jet[6], 46.f + 8.f * Math_SinS((s16)(sWorld.frames * 0x2000 + i * 0x3000)), thick | 0x78);
            K3_Glow(1);
            for (int d = 0; d < 8; ++d)
            {
                f32 t = ((sWorld.frames * 3 + d * 8) & 63) / 64.f;
                int p = (int)(t * 6.f);

                t = t * 6.f - p;
                from.x = jet[p].x + (jet[p + 1].x - jet[p].x) * t;
                from.y = jet[p].y + (jet[p + 1].y - jet[p].y) * t + 5.f * Math_SinS((s16)(d * 0x5b00)) * (p + t) / 6.f;
                from.z = jet[p].z + (jet[p + 1].z - jet[p].z) * t;
                K3_At(K3_BALL, &from, 2.2f + 0.45f * (p + t), thick | 0xf0);
            }
            K3_Glow(0);
        }
    }
    for (int i = 0; i < SPRINKLERS; ++i)
    {
        s = &sWorld.sprinkler[i];
        if (s->on && s->age > 20 && !Pack_Outside(play, &s->pos, 90.f))
            K3_Pool(&s->pos, 110.f, s->green ? 0x50a01070 : 0x4080b060);
    }
}

/*
 * The hooks
 */
static int World_CanPick(PlayState* play, int effect)
{
    if (effect == CHAOS_DOWN_CAME_THE_SPIDER || effect == CHAOS_TUMBLEWEEDS || effect == CHAOS_OPEN_GRAVE || effect == CHAOS_THIN_ICE)
        return Loony_OwnBody(play) && Pack_Standing(GET_PLAYER(play));
    return 1;
}

static void World_Start(PlayState* play, int effect)
{
    /* 0 is one of the weeds */
    if (effect == CHAOS_TUMBLEWEEDS || !World_On(CHAOS_TUMBLEWEEDS))
        sWorld.ride = -1;
    switch (effect)
    {
    case CHAOS_DOWN_CAME_THE_SPIDER:
        sWorld.spider = SPIDER_AWAY;
        sWorld.spiderTime = 0;
        sWorld.swing = 0;
        break;
    case CHAOS_TUMBLEWEEDS:
        memset(sWorld.weed, 0, sizeof(sWorld.weed));
        memset(sWorld.stuck, 0, sizeof(sWorld.stuck));
        /* Across the picture, a little toward us */
        sWorld.wind = (s16)(Pack_CamYaw(play) + (Pack_Rand(2) ? 0x5800 : -0x5800));
        sWorld.rideFree = FPS;
        break;
    case CHAOS_SPRING_CLEANING:
        memset(sWorld.swept, 0, sizeof(sWorld.swept));
        sWorld.sweeping = sWorld.cornerSet = 0;
        sWorld.sweepWait = 2 * FPS;
        break;
    case CHAOS_THIN_ICE:
        memset(sWorld.floe, 0, sizeof(sWorld.floe));
        memset(sWorld.hole, 0, sizeof(sWorld.hole));
        sWorld.crack = sWorld.sunk = 0;
        sWorld.slip.x = sWorld.slip.z = 0.f;
        break;
    case CHAOS_BEACH_BALL:
        sWorld.ballOn = sWorld.ballFlat = 0;
        sWorld.ballWait = FPS;
        break;
    case CHAOS_OPEN_GRAVE:
        memset(sWorld.grave, 0, sizeof(sWorld.grave));
        sWorld.in = NULL;
        sWorld.dug = 0;
        break;
    case CHAOS_SPRINKLERS:
        memset(sWorld.sprinkler, 0, sizeof(sWorld.sprinkler));
        sWorld.wet = sWorld.green = 0;
        break;
    }
}

static void World_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_DOWN_CAME_THE_SPIDER:
        if (link && sWorld.spider == SPIDER_HANG)
            World_LetDown(play, link);
        sWorld.spider = SPIDER_AWAY;
        break;
    case CHAOS_TUMBLEWEEDS:
        World_ThrowOff(play, link);
        World_Unstick(play, -1);
        break;
    case CHAOS_SPRING_CLEANING:
        for (int i = 0; i < SWEPT; ++i)
            Taken_Back(play, &sWorld.swept[i]);
        sWorld.sweeping = 0;
        break;
    case CHAOS_THIN_ICE:
        if (link && sWorld.sunk)
        {
            Zany_Launch(link, 8.f);
            Pack_Burst(&link->actor.world.pos, PART_DROP, 12, 7.f, 0xc0e8ffff);
        }
        sWorld.sunk = sWorld.crack = 0;
        break;
    case CHAOS_OPEN_GRAVE:
        if (link && sWorld.in)
        {
            Zany_Launch(link, 9.f);
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 12, 6.f, 0x806040d0);
        }
        sWorld.in = NULL;
        break;
    }
}

static void World_NewScene(void)
{
    memset(sWorld.weed, 0, sizeof(sWorld.weed));
    memset(sWorld.stuck, 0, sizeof(sWorld.stuck));
    memset(sWorld.swept, 0, sizeof(sWorld.swept));
    memset(sWorld.floe, 0, sizeof(sWorld.floe));
    memset(sWorld.hole, 0, sizeof(sWorld.hole));
    memset(sWorld.grave, 0, sizeof(sWorld.grave));
    memset(sWorld.sprinkler, 0, sizeof(sWorld.sprinkler));
    sWorld.spider = SPIDER_AWAY;
    sWorld.spiderTime = 0;
    sWorld.ride = -1;
    sWorld.in = NULL;
    sWorld.sunk = sWorld.crack = sWorld.ballOn = sWorld.sweeping = sWorld.cornerSet = 0;
}

static void World_Update(PlayState* play, Player* link)
{
    sWorld.frames++;
    if (World_On(CHAOS_DOWN_CAME_THE_SPIDER))
        World_Spider(play, link);
    if (World_On(CHAOS_TUMBLEWEEDS))
        World_Weeds(play, link);
    if (World_On(CHAOS_SPRING_CLEANING))
        World_Sweep(play, link);
    if (World_On(CHAOS_THIN_ICE))
        World_Ice(play, link);
    if (World_On(CHAOS_BEACH_BALL))
        World_Ball(play, link);
    if (World_On(CHAOS_OPEN_GRAVE))
        World_Graves(play, link);
    if (World_On(CHAOS_SPRINKLERS))
        World_Sprinkle(play, link);
}

static void World_PreDraw(PlayState* play)
{
    /* Under the ground */
    if (sWorld.in && sWorld.fallen >= 14)
        ChaosBase_HideLink();
}

static void World_LinkMatrix(Actor* link, PlayState* play)
{
    const LoonyWeed* w;

    if (sWorld.ride >= 0 && World_On(CHAOS_TUMBLEWEEDS))
    {
        /* On his back on it, all the way around */
        w = &sWorld.weed[sWorld.ride];
        Matrix_Translate(0.f, (w->r + w->up) * 100.f, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS((s16)(w->spin + sWorld.rideAt), MTXMODE_APPLY);
        Matrix_Translate(0.f, w->r * 78.f, 0.f, MTXMODE_APPLY);
        Loony_Lay(520.f, 2200.f, -0x4000);
    }
    if (sWorld.in)
        Matrix_Translate(0.f, -sWorld.fallen * 420.f, 0.f, MTXMODE_APPLY);
    if (sWorld.sunk && World_On(CHAOS_THIN_ICE))
        Matrix_Translate(0.f, (-2900.f + 260.f * Math_SinS((s16)(sWorld.frames * 0x900))) * HIPS / 2300.f, 0.f, MTXMODE_APPLY);
    if (sWorld.spider == SPIDER_HANG && World_On(CHAOS_DOWN_CAME_THE_SPIDER))
        Matrix_RotateZS(sWorld.swing, MTXMODE_APPLY);
}

static void World_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 side;
    s16 wave;

    side = Loony_Side(limb);
    if (World_On(CHAOS_DOWN_CAME_THE_SPIDER) && sWorld.spider == SPIDER_HANG)
    {
        /* His head is all there is to see of him */
        Wild_Only(limb, 1 << LIMB_HEAD | 1 << LIMB_HAT, dList);
        if (limb == LIMB_HEAD)
            rot->x += (s16)(Math_SinS((s16)(sWorld.frames * 0x600)) * 0x900);
        return;
    }
    if (World_On(CHAOS_DOWN_CAME_THE_SPIDER) && sWorld.spider == SPIDER_WRAP)
    {
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, 0, -0x7c00);
        else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, 0, 0);
        return;
    }
    wave = (s16)(Math_SinS((s16)(sWorld.frames * 0x1600 + side * 0x2400)) * 0xa00);
    if (sWorld.ride >= 0 && World_On(CHAOS_TUMBLEWEEDS))
    {
        if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0xc00, wave / 2);
        else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x600);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x3000, (s16)(0x3000 + wave));
        else if (limb == LIMB_HEAD)
            rot->z += wave / 2;
        return;
    }
    if (sWorld.sunk && World_On(CHAOS_THIN_ICE))
    {
        /* Arms out of the water */
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1600, (s16)(0x1400 + wave));
        else if (limb == LIMB_HEAD)
        {
            rot->z -= 0x700;
            rot->x += wave / 4;
        }
        return;
    }
    if (sWorld.in && sWorld.fallen < 14 && (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER))
        Loony_Rot(rot, 0, -side * 0x800, wave);
}

static void World_DrawHud(PlayState* play, Gfx** dl)
{
    if (World_On(CHAOS_DOWN_CAME_THE_SPIDER) && sWorld.spider == SPIDER_HANG)
        Loony_Prompt(dl, LOW(200.f), "Wriggle " ART_STICK, 1.f - (f32)sWorld.wriggles / WRIGGLES, 0xe0e0f8ff);
    if (World_On(CHAOS_OPEN_GRAVE) && sWorld.in && sWorld.fallen >= 14)
        Loony_Prompt(dl, LOW(200.f), "Dig " ART_A, 1.f - (f32)sWorld.digs / DIGS, 0xc09050ff);
}

static void World_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (World_On(CHAOS_THIN_ICE))
        World_DrawIce(play);
    if (World_On(CHAOS_OPEN_GRAVE))
        World_DrawGraves(play);
    if (World_On(CHAOS_SPRING_CLEANING))
        World_DrawBroom(play);
    if (World_On(CHAOS_BEACH_BALL))
        World_DrawBall(play);
    if (World_On(CHAOS_TUMBLEWEEDS))
        World_DrawWeeds(play);
    if (World_On(CHAOS_DOWN_CAME_THE_SPIDER))
        World_DrawSpider(play, link);
    if (World_On(CHAOS_SPRINKLERS))
        World_DrawSprinklers(play);
}

const ChaosPart kLoonyWorld = {
    .canPick    = World_CanPick,
    .start      = World_Start,
    .end        = World_End,
    .update     = World_Update,
    .newScene   = World_NewScene,
    .preDraw    = World_PreDraw,
    .linkMatrix = World_LinkMatrix,
    .limb       = World_Limb,
    .drawHud    = World_DrawHud,
    .drawWorld  = World_DrawWorld,
};
