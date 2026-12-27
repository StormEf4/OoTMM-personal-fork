/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): what
 * comes down from above. Cat Toy, Catch of the Day, Magnifying Glass, Dinner
 * Table, Swinging Axes, Icicles and Thwomps.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"

#define CAT_FAR         640.f           /* Cat Toy: where the paw comes from */
#define CAT_HIGH        250.f
#define CAT_LEGS        6
#define HOOKS           3               /* Catch of the Day */
#define LINE            900.f
#define WEIGH_HIGH      210.f
#define WEIGH_AT        (2 * FPS + FPS / 2)
#define THROW_AT        (5 * FPS)
#define LENS_HIGH       185.f           /* Magnifying Glass */
#define LENS_R          52.f
#define SPOT_R          24.f
#define SCORCHES        14
#define CUTLERY_HIGH    230.f           /* Dinner Table */
#define AIM_FRAMES      (2 * FPS)
#define AXES            5               /* Swinging Axes */
#define AXE_TOP         272.f
#define AXE_LONG        238.f
#define ICICLES         16
#define ICE_LONG        64.f
#define THWOMPS         5
#define THWOMP_HIGH     175.f
#define THWOMP_W        78.f

enum { CAT_WAIT, CAT_REACH, CAT_WIGGLE, CAT_SWIPE, CAT_LIFT, CAT_SLAM, CAT_HOLD, CAT_BACK };
enum { DINNER_WAIT, DINNER_AIM, DINNER_DOWN, DINNER_STUCK, DINNER_UP };
enum { ICE_NONE, ICE_GROW, ICE_HANG, ICE_SHAKE, ICE_FALL, ICE_STUCK };
enum { THWOMP_NONE, THWOMP_HOVER, THWOMP_ANGRY, THWOMP_FALL, THWOMP_REST, THWOMP_RISE };

typedef struct
{
    u8      step;
    u8      spears;         /* The fork: Link is on it */
    u16     t;
    f32     high;
    s16     yaw;
    Vec3f   at;
}
Cutlery;

typedef struct
{
    u8      on;
    u8      hit;            /* Frames until it can hit again */
    s16     yaw;
    s16     phase;
    Vec3f   pos;
}
Axe;

typedef struct
{
    u8      step;
    u8      t;
    u8      hp;
    f32     size;
    f32     grown;
    f32     high;           /* Its top over the ground */
    f32     v;
    s16     yaw;
    Vec3f   pos;
}
Icicle;

typedef struct
{
    u8      step;
    u8      t;
    f32     high;
    f32     v;
    s16     yaw;
    Vec3f   pos;
}
Thwomp;

static struct
{
    u16     frames;
    u8      squashed;       /* Frames Link is flat for */
    /* Cat Toy */
    struct
    {
        u8      step;
        u8      t;
        u8      swipes;
        u8      slam;
        s8      side;
        u16     wait;
        s16     from;
        Vec3f   base;
        Vec3f   paw;
        Vec3f   start;
        Vec3f   aim;
    }
    cat;
    /* Catch of the Day */
    struct
    {
        u8      on;
        f32     high;
        s16     turn;
        Vec3f   pos;
    }
    hook[HOOKS];
    u8      caught;         /* 1 + which hook */
    u8      thrown;
    u16     caughtFor;
    Vec3f   caughtAt;
    s16     dangle;
    /* Magnifying Glass */
    u8      heat;
    u8      scorches;
    s16     sunYaw;
    Vec3f   spot;
    Vec3f   lens;
    WildGlide   spotV;
    struct
    {
        Vec3f   pos;
        u8      left;
    }
    scorch[SCORCHES];
    Vec3f   lastScorch;
    /* Dinner Table */
    Cutlery fork;
    Cutlery knife;
    /* The others */
    Axe     axe[AXES];
    Icicle  ice[ICICLES];
    Thwomp  thwomp[THWOMPS];
}
sSky;

static int Sky_On(int effect)
{
    return Pack_Running(effect);
}

/* Held out of something solid that stands there */
static void Sky_PushOut(Player* link, const Vec3f* at, f32 r)
{
    f32 d;
    s16 yaw;

    d = Wild_DistXZ(at, &link->actor.world.pos);
    if (d >= r)
        return;
    yaw = d < 1.f ? link->actor.shape.rot.y : Wild_Yaw(at, &link->actor.world.pos);
    Pack_Push(Math_SinS(yaw) * (r - d) * 0.8f, Math_CosS(yaw) * (r - d) * 0.8f);
}

/* Enemies and pots around this place take a hit */
static void Sky_HitAround(PlayState* play, const Vec3f* at, f32 r, int kill)
{
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Wild_DistXZ(at, &a->world.pos) > r || fabsf(at->y - a->world.pos.y) > 90.f)
            continue;
        if (kill)
            Brawl_Defeat(play, a, ARROW_PLAIN);
        else
            Wild_Hit(play, a);
    }
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (Wild_IsPot(a) && Wild_DistXZ(at, &a->world.pos) < r && fabsf(at->y - a->world.pos.y) < 60.f)
            Wild_Hit(play, a);
    }
}

/* A frame whose y axis points from a to b */
static void Sky_Upward(MtxF* f, const Vec3f* a, const Vec3f* b, f32 scale)
{
    K3_Frame(f, a, (s16)(0x4000 + Math_Vec3f_Pitch((Vec3f*)a, (Vec3f*)b)), Wild_Yaw(a, b), 0, scale);
}

static void Sky_Toward(Vec3f* p, const Vec3f* to, f32 part)
{
    p->x += (to->x - p->x) * part;
    p->y += (to->y - p->y) * part;
    p->z += (to->z - p->z) * part;
}

/* Dust all around where something heavy landed */
static void Sky_Land(PlayState* play, const Vec3f* at, s16 quake)
{
    Pack_Burst(at, PART_SMOKE, 12, 5.f, 0xc8b8a0b0);
    Brawl_Quake(play, quake, 10);
}

/*
 * Cat Toy
 */
static void Sky_CatHits(PlayState* play, Player* link, s16 yaw, f32 speed)
{
    Pack_Hurt(play, link, QUARTER_HEART, 0);
    Pack_Voice(link, VOICE_DAMAGE);
    PlaySound(NA_SE_PL_BODY_HIT);
    ChaosBase_Fling(yaw, speed, 11);
    Zany_Launch(link, 8.f);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 5.f, 0xfff080ff);
}

static void Sky_Cat(PlayState* play, Player* link)
{
    __typeof__(sSky.cat)* c;
    Vec3f to;
    Vec3f side;
    s16 yaw;
    f32 k;

    c = &sSky.cat;
    if (c->step == CAT_WAIT)
    {
        if (!Pack_Free(link) || c->wait-- > 0)
            return;
        /* In from the far side of the picture, where he can see it come */
        c->from = (s16)(Brawl_CamYaw(play) + Pack_Rand(0x7000) - 0x3800);
        c->base = Wild_Ahead(&link->actor.world.pos, c->from, CAT_FAR, CAT_HIGH);
        c->paw = c->base;
        c->side = Pack_Rand(2) ? 1 : -1;
        c->swipes = c->t = 0;
        c->slam = 0;
        c->step = CAT_REACH;
        PlaySound(NA_SE_EN_STALTU_LAUGH);
        return;
    }
    c->t++;
    yaw = (s16)(c->from + 0x4000);
    side.x = Math_SinS(yaw) * c->side;
    side.z = Math_CosS(yaw) * c->side;
    switch (c->step)
    {
    case CAT_REACH:
        /* Beside him, low, ready to pounce */
        to = Wild_Ahead(&link->actor.world.pos, c->from, 40.f, 34.f);
        to.x += side.x * 105.f;
        to.z += side.z * 105.f;
        Sky_Toward(&c->paw, &to, 0.2f);
        if (c->t > 12 && (Wild_Dist(&c->paw, &to) < 26.f || c->t > 50))
        {
            c->step = CAT_WIGGLE;
            c->t = 0;
        }
        if (Wild_DistXZ(&link->actor.world.pos, &c->base) > CAT_FAR + 420.f)
            c->step = CAT_BACK;
        break;
    case CAT_WIGGLE:
        to = Wild_Ahead(&link->actor.world.pos, c->from, 40.f, 34.f + (c->t & 2 ? 6.f : 0.f));
        to.x += side.x * (112.f + Math_SinS((s16)(c->t * 0x3000)) * 14.f);
        to.z += side.z * (112.f + Math_SinS((s16)(c->t * 0x3000)) * 14.f);
        if (c->t < 13)
            Sky_Toward(&c->paw, &to, 0.45f);
        else if (c->t == 13)
        {
            c->aim = link->actor.world.pos;
            c->start = c->paw;
        }
        else if (c->t > 17)
        {
            c->t = 0;
            c->step = c->slam ? CAT_LIFT : CAT_SWIPE;
            PlaySound(c->slam ? NA_SE_IT_HAMMER_SWING : NA_SE_IT_SWORD_SWING_HARD);
        }
        break;
    case CAT_SWIPE:
        /* Right through where he stood, claws in */
        k = c->t / 7.f;
        c->paw.x = c->start.x + (c->aim.x - side.x * 130.f - c->start.x) * k;
        c->paw.z = c->start.z + (c->aim.z - side.z * 130.f - c->start.z) * k;
        c->paw.y = c->aim.y + 14.f + (k - 0.5f) * (k - 0.5f) * 90.f;
        if (Wild_DistXZ(&c->paw, &link->actor.world.pos) < 50.f && link->actor.world.pos.y < c->paw.y + 55.f && c->swipes < 0x80)
        {
            Sky_CatHits(play, link, Wild_Way(-side.x, -side.z), 15.f);
            c->swipes |= 0x80;
        }
        if (c->t >= 7)
            c->t = 0, c->step = CAT_REACH, c->side = -c->side, c->swipes = (c->swipes & 0x7f) + 1;
        break;
    case CAT_LIFT:
        to = c->aim;
        to.y += 165.f;
        Sky_Toward(&c->paw, &to, 0.3f);
        if (c->t >= 14)
            c->t = 0, c->step = CAT_SLAM, c->start = c->paw;
        break;
    case CAT_SLAM:
        k = c->t / 4.f;
        c->paw = c->start;
        c->paw.y = c->start.y + (c->aim.y + 10.f - c->start.y) * k * k;
        if (c->t < 4)
            break;
        c->t = 0;
        c->swipes++;
        Sky_Land(play, &c->aim, 5);
        PlaySound(NA_SE_EV_STONEDOOR_STOP);
        Sky_HitAround(play, &c->aim, 55.f, 0);
        if (Wild_DistXZ(&c->aim, &link->actor.world.pos) < 46.f && link->actor.world.pos.y < c->aim.y + 40.f && Pack_Free(link))
        {
            c->step = CAT_HOLD;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_GROAN);
            Pack_Note(play, "GOTCHA", 0xffb040ff);
        }
        else
            c->step = CAT_REACH;
        break;
    case CAT_HOLD:
        /* Under its paw, dragged back and forth, then let go to be caught again */
        sSky.squashed = 2;
        if (c->t > 10 && c->t < 44)
        {
            to = c->paw;
            to.x += side.x * Math_SinS((s16)(c->t * 0x900)) * 5.f;
            to.z += side.z * Math_SinS((s16)(c->t * 0x900)) * 5.f;
            if (!Brawl_Blocked(play, &link->actor.world.pos, &to))
            {
                c->paw.x = to.x;
                c->paw.z = to.z;
            }
        }
        to = c->paw;
        to.y = Brawl_FloorAt(play, &link->actor.world.pos, 40.f);
        Zany_Carry(play, link, &to);
        if (c->t >= 46)
        {
            c->t = 0;
            c->step = CAT_REACH;
            Sky_CatHits(play, link, (s16)(c->from + 0x8000 + Pack_Rand(0x4000) - 0x2000), 13.f);
        }
        break;
    case CAT_BACK:
        Sky_Toward(&c->paw, &c->base, 0.1f);
        if (c->t >= 34)
        {
            c->step = CAT_WAIT;
            c->wait = 2 * FPS + Pack_Rand(2 * FPS);
        }
        return;
    }
    if (c->step == CAT_REACH && c->t == 0)
    {
        if (c->swipes >= 4)
        {
            c->step = CAT_BACK;
            return;
        }
        c->slam = c->swipes >= 2 || Pack_Rand(3) == 0;
        /* It keeps its distance from what it plays with */
        c->base = Wild_Ahead(&link->actor.world.pos, c->from, CAT_FAR, CAT_HIGH);
    }
}

static void Sky_DrawCat(PlayState* play)
{
    __typeof__(sSky.cat)* c;
    Vec3f p;
    Vec3f next;
    MtxF f;
    f32 k;
    s16 yaw;
    s16 pitch;

    c = &sSky.cat;
    if (c->step == CAT_WAIT)
        return;
    yaw = Wild_Yaw(&c->base, &c->paw);
    pitch = c->step == CAT_LIFT ? -0x1000 : c->step == CAT_WIGGLE ? 0x500 : 0;
    K3_Begin(play, 0);
    K3_Frame(&f, &c->paw, pitch, yaw, c->step == CAT_SWIPE ? (s16)(c->side * 0x1400) : 0, 1.f);
    K3_Model(K3M_CAT_PAW, &f, 0);
    /* Its leg, in a bow over the ground to where nobody sees the rest */
    p = Wild_Ahead(&c->paw, yaw, -30.f, 16.f);
    for (int i = 1; i <= CAT_LEGS; ++i)
    {
        k = (f32)i / CAT_LEGS;
        next = Wild_Ahead(&c->paw, yaw, -30.f, 16.f);
        Sky_Toward(&next, &c->base, k);
        next.y += 4.f * k * (1.f - k) * 60.f;
        K3_Frame(&f, &next, Math_Vec3f_Pitch(&next, &p), Wild_Yaw(&next, &p), 0, 1.f);
        K3_ModelR(K3M_CAT_LEG, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + k * 0.6f, 1.f + k * 0.6f, Wild_Dist(&next, &p) * 0.0104f, 0);
        p = next;
    }
    K3_Begin(play, 1);
    p = c->paw;
    p.y = Brawl_FloorAt(play, &p, 60.f);
    Zany_Shadow(&p, 74.f, 0x70);
}

/*
 * Catch of the Day
 */
static void Sky_Lines(PlayState* play, Player* link)
{
    static const char* const kWeights[] = { "1 LB 3 OZ", "HALF A POUND", "2 LB 1 OZ", "9 OUNCES" };
    Vec3f to;
    f32 top;
    f32 d;
    int i;

    if (sSky.thrown)
    {
        if (gPackEv.landed || (gPackEv.ground && ++sSky.thrown > 40))
        {
            sSky.thrown = 0;
            Pack_Trip(play, link);
            Pack_Hurt(play, link, HALF_HEART, 0);
            Sky_Land(play, &link->actor.world.pos, 2);
        }
    }
    if (sSky.caught)
    {
        i = sSky.caught - 1;
        sSky.caughtFor++;
        Brawl_BlockInput(Wild_Input(play));
        Wild_Safe(link);
        to = sSky.caughtAt;
        top = WEIGH_HIGH;
        d = sSky.caughtFor < WEIGH_AT ? (f32)sSky.caughtFor / WEIGH_AT : 1.f;
        to.y += top * d * d * (3.f - 2.f * d);
        to.x += Math_SinS((s16)(sSky.caughtFor * 0x380)) * 9.f;
        to.z += Math_CosS((s16)(sSky.caughtFor * 0x2c0)) * 6.f;
        Zany_Carry(play, link, &to);
        sSky.hook[i].pos.x = link->actor.world.pos.x;
        sSky.hook[i].pos.z = link->actor.world.pos.z;
        sSky.dangle += 0x700;
        if (sSky.caughtFor < WEIGH_AT && sSky.caughtFor % 5 == 0)
            PlaySound(NA_SE_IT_FISHING_REEL_HIGH);
        if (sSky.caughtFor == WEIGH_AT + FPS)
        {
            to.y += 118.f;
            PlaySound(SFX_BELL);
            Pack_FloatText(&to, kWeights[Pack_Rand(ARRAY_COUNT(kWeights))], 0xffffffff, 1);
        }
        if (sSky.caughtFor == WEIGH_AT + FPS + FPS / 2)
        {
            PlaySound(NA_SE_SY_ERROR);
            Brawl_Banner("TOO SMALL! THROW IT BACK!", 0xff6040ff, 50);
        }
        if (sSky.caughtFor >= THROW_AT || !Pack_Slot(CHAOS_CATCH_OF_THE_DAY))
        {
            ChaosBase_Fling((s16)Pack_Rand(0x10000), 16.f, 16);
            Zany_Launch(link, 7.f);
            Pack_Voice(link, VOICE_FALL);
            PlaySound(NA_SE_IT_PULL_FISHING_ROD);
            sSky.caught = 0;
            sSky.thrown = 1;
            sSky.hook[i].on = 0;
        }
        return;
    }
    for (i = 0; i < HOOKS; ++i)
    {
        __typeof__(sSky.hook[0])* h = &sSky.hook[i];

        h->turn += 0x180;
        if (!h->on)
        {
            if ((sSky.frames + i * 13) % 40 || !Wild_Spot(play, &link->actor.world.pos, 110.f, 330.f, &h->pos))
                continue;
            h->on = 1;
            h->high = 420.f;
        }
        h->high += (17.f + Math_SinS((s16)(sSky.frames * 0x500 + i * 0x5000)) * 4.f - h->high) * 0.07f;
        d = Wild_DistXZ(&h->pos, &link->actor.world.pos);
        if (d > 620.f)
        {
            h->on = 0;
            continue;
        }
        /* Dragged past him, a little closer each time */
        to = Wild_Ahead(&h->pos, (s16)(Wild_Yaw(&h->pos, &link->actor.world.pos) + Math_SinS((s16)(sSky.frames * 0x140 + i * 0x4000)) * 0x4000), 2.2f, 0.f);
        d = Brawl_FloorAt(play, &to, 60.f);
        if (d > h->pos.y - 60.f && d < h->pos.y + 60.f && !Brawl_Blocked(play, &h->pos, &to))
        {
            to.y = d;
            h->pos = to;
        }
        to = h->pos;
        to.y += h->high;
        if (gChaosState.ctrl && Pack_Free(link) && Wild_DistXZ(&to, &link->actor.world.pos) < 24.f && to.y > link->actor.world.pos.y - 10.f && to.y < link->actor.world.pos.y + 60.f)
        {
            /* A bite! He keeps the rupee, at least */
            sSky.caught = 1 + i;
            sSky.caughtFor = 0;
            sSky.caughtAt = link->actor.world.pos;
            Pack_AddRupees(5);
            PlaySound(NA_SE_SY_GET_RUPY);
            PlaySound(NA_SE_IT_FISHING_HIT);
            Pack_Voice(link, VOICE_SURPRISE);
            return;
        }
    }
}

static void Sky_DrawLines(PlayState* play, Player* link)
{
    static const u32 kBaits[HOOKS] = { 0x30d850ff, 0x4080ffff, 0xf04050ff };
    Vec3f pos;
    Vec3f top;
    MtxF f;
    MtxF needle;
    int caught;
    s16 yaw;

    yaw = (s16)(Brawl_CamYaw(play) + 0x8000);
    for (int i = 0; i < HOOKS; ++i)
    {
        __typeof__(sSky.hook[0])* h = &sSky.hook[i];

        if (!h->on)
            continue;
        caught = sSky.caught == 1 + i;
        pos = h->pos;
        if (caught)
            pos = link->bodyPartsPos[BP_HEAD], pos.y -= 9.f;
        else
            pos.y += h->high;
        K3_Begin(play, 0);
        K3_Frame(&f, &pos, 0, caught ? (s16)(link->actor.shape.rot.y + 0x4000) : h->turn, 0, 1.f);
        K3_Model(K3M_FISH_HOOK, &f, 0);
        if (!caught)
            K3_ModelR(K3M_BAIT_RUPEE, &f, 11.f, 9.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, kBaits[i]);
        pos.y += 45.f;
        top = pos;
        top.y += LINE;
        K3_Beam(&pos, &top, 0.9f, 0xf0f4ffff);
        if (caught)
        {
            /* The scales on the line */
            pos.y += 22.f;
            K3_Frame(&f, &pos, 0, yaw, 0, 1.f);
            K3_Model(K3M_WEIGH_DIAL, &f, 0);
            Zany_Sub(&needle, &f, 0.f, 0.f, 4.f, 0, 0, sSky.caughtFor < WEIGH_AT ? 0 : (s16)(-0x1c00 - Math_CosS((s16)((sSky.caughtFor - WEIGH_AT) * 0x1400)) * Wild_Clamp(0x1800 - (sSky.caughtFor - WEIGH_AT) * 0x100, 0.f, 0x1800)), 1.f);
            K3_Part(K3_CUBE, &needle, 0.f, 6.f, 0.f, 1.4f, 13.f, 0.8f, 0xe02020ff);
        }
    }
    K3_Begin(play, 1);
    for (int i = 0; i < HOOKS; ++i)
    {
        if (!sSky.hook[i].on)
            continue;
        pos = sSky.hook[i].pos;
        Zany_Shadow(&pos, 20.f, 0x80);
        if (sSky.caught != 1 + i)
        {
            pos.y += sSky.hook[i].high + 9.f;
            K3_Halo(&pos, 46.f, (kBaits[i] & ~0xffu) | 0x60);
        }
    }
}

/*
 * Magnifying Glass
 */
static void Sky_Glass(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    f32 pull;
    f32 y;
    s16 yaw;

    to = link->actor.world.pos;
    d = Wild_DistXZ(&sSky.spot, &to);
    if (d > 900.f || !gChaosState.ctrl)
    {
        if (d > 900.f)
            sSky.spot = Wild_Ahead(&to, (s16)Pack_Rand(0x10000), 260.f, 0.f);
        return;
    }
    /* It slides after him, and past him when he turns */
    yaw = Wild_Yaw(&sSky.spot, &to);
    pull = 0.62f + Wild_Clamp(sSky.frames * 0.0002f, 0.f, 0.16f);
    sSky.spotV.x = (sSky.spotV.x + Math_SinS(yaw) * pull) * 0.9f;
    sSky.spotV.z = (sSky.spotV.z + Math_CosS(yaw) * pull) * 0.9f;
    sSky.spot.x += sSky.spotV.x;
    sSky.spot.z += sSky.spotV.z;
    sSky.spot.y = link->actor.world.pos.y;
    y = Brawl_FloorAt(play, &sSky.spot, 60.f);
    if (fabsf(y - link->actor.world.pos.y) < 140.f)
        sSky.spot.y = y;
    Zany_SoundAt(play, &sSky.spot, SFX_LOOP(NA_SE_EV_FIRE_PILLAR));
    if (sSky.frames % 3 == 0)
        Pack_Burst(&sSky.spot, PART_SMOKE, 1, 1.5f, 0x908880a0);
    if (Wild_DistXZ(&sSky.spot, &sSky.lastScorch) > 26.f)
    {
        /* The ground is black where it was */
        sSky.lastScorch = sSky.spot;
        sSky.scorch[sSky.scorches].pos = sSky.spot;
        sSky.scorch[sSky.scorches].left = 200;
        sSky.scorches = (sSky.scorches + 1) % SCORCHES;
    }
    for (int i = 0; i < SCORCHES; ++i)
    {
        if (sSky.scorch[i].left)
            sSky.scorch[i].left -= 2;
    }
    if (d < SPOT_R + 5.f && fabsf(link->actor.world.pos.y - sSky.spot.y) < 70.f)
    {
        if (++sSky.heat % 4 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_SMOKE, 2, 1.5f, 0xc0c0c0b0);
        if (sSky.heat >= 14)
        {
            sSky.heat = 2;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            PlaySound(SFX_IGNITE);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_FLAME, 9, 3.f, 0xffa030ff);
        }
    }
    else if (sSky.heat)
        sSky.heat--;
    if (sSky.frames % 18 == 0)
        Sky_HitAround(play, &sSky.spot, SPOT_R + 14.f, 0);
}

static void Sky_DrawGlass(PlayState* play)
{
    Vec3f to;
    MtxF f;
    u32 a;

    to = Wild_Ahead(&sSky.spot, sSky.sunYaw, 92.f + Math_SinS((s16)(sSky.frames * 0x240)) * 5.f, LENS_HIGH + Math_SinS((s16)(sSky.frames * 0x340)) * 6.f);
    if (Wild_Dist(&to, &sSky.lens) > 700.f)
        sSky.lens = to;
    Sky_Toward(&sSky.lens, &to, 0.3f);
    K3_Begin(play, 0);
    Sky_Upward(&f, &sSky.lens, &sSky.spot, 1.f);
    K3_Model(K3M_MAGNIFY_GLASS, &f, 0);
    K3_Begin(play, 1);
    for (int i = 0; i < SCORCHES; ++i)
    {
        if (sSky.scorch[i].left)
            Zany_Shadow(&sSky.scorch[i].pos, 38.f + (i * 7) % 12, (u8)Wild_Clamp(sSky.scorch[i].left * 1.4f, 0.f, 200.f));
    }
    K3_Part(K3_BALL, &f, 0.f, 0.f, 0.f, LENS_R * 1.96f, 13.f, LENS_R * 1.96f, 0xb8e8ff50);
    K3_Glow(1);
    /* A window's shine on the glass, and the light gathered under it */
    K3_PartR(K3_BALL, &f, -LENS_R * 0.4f, -5.f, -LENS_R * 0.4f, 0, 0x2000, 0, 34.f, 3.f, 9.f, 0xffffff90);
    a = 0x60 + (u32)(Math_SinS((s16)(sSky.frames * 0x1900)) * 0x10);
    K3_ModelR(K3M_LIGHT_CONE, &f, 0.f, 0.f, 0.f, 0, 0, 0, LENS_R * 0.0185f, Wild_Dist(&sSky.lens, &sSky.spot) * 0.0106f, LENS_R * 0.0185f, 0xfff0a000 | a);
    to = sSky.spot;
    K3_Frame(&f, &to, 0, 0, 0, 1.f);
    K3_Part(K3_BALL, &f, 0.f, 1.5f, 0.f, SPOT_R * 2.f, 1.2f, SPOT_R * 2.f, 0xffc84070);
    K3_Part(K3_BALL, &f, 0.f, 2.f, 0.f, SPOT_R, 1.4f, SPOT_R, 0xfffff0e0);
    to.y += 4.f;
    K3_Halo(&to, 92.f + (sSky.frames & 3) * 4.f, 0xffd860a0);
}

/*
 * Dinner Table
 */
static void Sky_ForkUp(PlayState* play, Player* link, Cutlery* c)
{
    Vec3f to;

    /* Up on the fork, looked at from all sides, shaken off */
    to = c->at;
    to.y += c->high - 8.f;
    if (c->t > 34 && c->t < 56)
        to.x += (c->t & 2) ? 7.f : -7.f;
    Zany_Carry(play, link, &to);
    Wild_Safe(link);
    if (c->t == 34)
    {
        to.y += 74.f;
        Pack_FloatText(&to, "NEEDS SALT", 0xffffffff, 1);
    }
    if (c->t > 34 && c->t < 56 && c->t % 3 == 0)
    {
        to.y += 80.f;
        Pack_Burst(&to, PART_CONFETTI, 3, 1.5f, 0xffffffff);
        PlaySound(NA_SE_EV_LAND_DIRT);
    }
    if (c->t >= 58)
    {
        c->spears = 0;
        sSky.thrown = 1;
        Zany_Launch(link, 3.f);
        ChaosBase_Fling((s16)Pack_Rand(0x10000), 6.f, 10);
        Pack_Voice(link, VOICE_FALL);
    }
}

static void Sky_Utensil(PlayState* play, Player* link, Cutlery* c, int knife)
{
    Vec3f to;
    f32 along;
    f32 across;
    f32 x;
    f32 z;

    c->t++;
    switch (c->step)
    {
    case DINNER_WAIT:
        if (c->t < (knife ? 34 : 16) || !gChaosState.ctrl)
            return;
        c->at = link->actor.world.pos;
        c->yaw = knife ? (s16)Pack_Rand(0x10000) : Brawl_CamYaw(play);
        c->high = 520.f;
        c->t = 0;
        c->step = DINNER_AIM;
        break;
    case DINNER_AIM:
        c->high += (CUTLERY_HIGH - c->high) * 0.14f;
        if (c->t < AIM_FRAMES - 9)
        {
            /* A little ahead of where he runs */
            to = Wild_Ahead(&link->actor.world.pos, link->actor.world.rot.y, LINK_SPEED(link) * 5.f, 0.f);
            to.y = link->actor.world.pos.y;
            Sky_Toward(&c->at, &to, 0.2f);
        }
        if (c->t < AIM_FRAMES)
            break;
        c->at.y = Brawl_FloorAt(play, &c->at, 60.f);
        if (fabsf(c->at.y - link->actor.world.pos.y) > 300.f)
            c->at.y = link->actor.world.pos.y;
        c->t = 0;
        c->step = DINNER_DOWN;
        PlaySound(knife ? NA_SE_IT_SWORD_SWING_HARD : NA_SE_IT_HAMMER_SWING);
        break;
    case DINNER_DOWN:
        c->high = CUTLERY_HIGH * (1.f - c->t * c->t / 25.f);
        if (c->t < 5)
            break;
        c->high = knife ? 0.f : -12.f;
        c->t = 0;
        c->step = DINNER_STUCK;
        PlaySound(knife ? NA_SE_IT_SWORD_STRIKE_HARD : NA_SE_IT_SWORD_STICK_STN);
        Sky_Land(play, &c->at, 4);
        Sky_HitAround(play, &c->at, knife ? 60.f : 34.f, 0);
        x = link->actor.world.pos.x - c->at.x;
        z = link->actor.world.pos.z - c->at.z;
        along = fabsf(x * Math_SinS(c->yaw) + z * Math_CosS(c->yaw));
        across = x * Math_CosS(c->yaw) - z * Math_SinS(c->yaw);
        if (link->actor.world.pos.y > c->at.y + 60.f || !gChaosState.ctrl)
            break;
        if (knife && along < 74.f && fabsf(across) < 17.f)
        {
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            ChaosBase_Fling((s16)(c->yaw + (across < 0.f ? -0x4000 : 0x4000)), 11.f, 9);
            Zany_Launch(link, 5.f);
        }
        else if (!knife && along * along + across * across < 30.f * 30.f && Pack_Free(link))
        {
            c->spears = 1;
            c->t = 0;
            c->step = DINNER_UP;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_SURPRISE);
        }
        break;
    case DINNER_STUCK:
        if (knife && c->t < 25)
        {
            /* It cuts right through, whatever it is */
            if (c->t % 8 == 1)
                PlaySound(NA_SE_IT_SWORD_REFLECT_MG);
            c->at.x += Math_SinS(c->yaw) * Math_SinS((s16)(c->t * 0x2000)) * 7.f;
            c->at.z += Math_CosS(c->yaw) * Math_SinS((s16)(c->t * 0x2000)) * 7.f;
        }
        if (c->t >= 27)
        {
            c->t = 0;
            c->step = DINNER_UP;
        }
        break;
    case DINNER_UP:
        c->high += c->spears ? (165.f - c->high) * 0.12f : 14.f;
        if (c->spears)
            Sky_ForkUp(play, link, c);
        else if (c->high > 500.f)
        {
            c->t = Pack_Rand(8);
            c->step = DINNER_WAIT;
        }
        break;
    }
}

static void Sky_Dinner(PlayState* play, Player* link)
{
    if (sSky.thrown && gPackEv.landed && !Sky_On(CHAOS_CATCH_OF_THE_DAY))
    {
        sSky.thrown = 0;
        Pack_Trip(play, link);
        Pack_Hurt(play, link, QUARTER_HEART, 0);
    }
    Sky_Utensil(play, link, &sSky.fork, 0);
    if (!sSky.fork.spears)
        Sky_Utensil(play, link, &sSky.knife, 1);
}

static void Sky_DrawDinner(PlayState* play)
{
    Cutlery* c;
    Vec3f pos;
    MtxF f;
    f32 k;

    for (int i = 0; i < 2; ++i)
    {
        c = i ? &sSky.knife : &sSky.fork;
        if (c->step == DINNER_WAIT)
            continue;
        K3_Begin(play, 0);
        pos = c->at;
        pos.y += c->high;
        if (c->spears && c->t > 34 && c->t < 56)
            pos.x += (c->t & 2) ? 7.f : -7.f;
        K3_Frame(&f, &pos, i || c->spears ? 0 : (s16)(Math_SinS((s16)(c->t * 0x900)) * (c->step == DINNER_AIM ? 0x300 : 0)), c->yaw, 0, 1.f);
        K3_Model(i ? K3M_GIANT_KNIFE : K3M_GIANT_FORK, &f, 0);
        if (c->step > DINNER_DOWN)
            continue;
        /* Its shadow on the table, darker the closer it comes */
        K3_Begin(play, 1);
        pos.y = Brawl_FloorAt(play, &c->at, 60.f);
        k = c->step == DINNER_AIM ? Wild_Clamp((f32)c->t / AIM_FRAMES, 0.2f, 1.f) : 1.f;
        K3_Frame(&f, &pos, 0, c->yaw, 0, 1.f);
        K3_Glow(1);
        if (i)
            K3_Part(K3_BALL, &f, 0.f, 1.4f, 0.f, 16.f + 10.f * (1.f - k), 0.8f, 160.f, (u32)(k * 0xb0));
        else
        {
            for (int t = -3; t <= 3; t += 2)
                K3_Part(K3_BALL, &f, t * 6.f, 1.4f, 0.f, 15.f, 0.8f, 26.f, (u32)(k * 0xa0));
        }
        K3_Glow(0);
    }
}

/*
 * Swinging Axes
 */
static void Sky_Axes(PlayState* play, Player* link)
{
    Axe* a;
    Vec3f blade;
    Vec3f at;
    s16 angle;
    s16 last;
    f32 x;
    f32 z;
    f32 along;
    f32 y;

    for (int i = 0; i < AXES; ++i)
    {
        a = &sSky.axe[i];
        if (a->on && Wild_DistXZ(&a->pos, &link->actor.world.pos) > 760.f)
            a->on = 0;
        if (!a->on)
        {
            if ((sSky.frames + i) % 6 || !Wild_Spot(play, &link->actor.world.pos, i ? 150.f : 90.f, 420.f, &at))
                continue;
            for (int j = 0; j < AXES; ++j)
            {
                if (sSky.axe[j].on && Wild_DistXZ(&sSky.axe[j].pos, &at) < 170.f)
                    at.y = -32000.f;
            }
            if (at.y < -30000.f)
                continue;
            a->on = 1;
            a->hit = 0;
            a->pos = at;
            a->phase = (s16)(i * 0x3400);
            /* Its swing goes across the way to it */
            a->yaw = (s16)(Wild_Yaw(&link->actor.world.pos, &at) + 0x4000 + Pack_Rand(0x2000) - 0x1000);
        }
        last = a->phase;
        a->phase += 0x3c0;
        if (a->hit)
            a->hit--;
        angle = (s16)(Math_SinS(a->phase) * 0x3000);
        blade = Wild_Ahead(&a->pos, a->yaw, Math_SinS(angle) * AXE_LONG, AXE_TOP - Math_CosS(angle) * AXE_LONG);
        if ((last ^ a->phase) & 0x8000)
            Zany_SoundAt(play, &a->pos, NA_SE_IT_HAMMER_SWING);
        if (a->hit)
            continue;
        x = link->actor.world.pos.x - blade.x;
        z = link->actor.world.pos.z - blade.z;
        along = x * Math_SinS(a->yaw) + z * Math_CosS(a->yaw);
        y = link->actor.world.pos.y + 22.f - blade.y;
        if (fabsf(x * Math_CosS(a->yaw) - z * Math_SinS(a->yaw)) < 17.f && along * along + y * y < 40.f * 40.f)
        {
            a->hit = 22;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            PlaySound(NA_SE_IT_SWORD_STRIKE_HARD);
            ChaosBase_Fling((s16)(a->yaw + (Math_CosS(a->phase) < 0.f ? 0x8000 : 0)), 14.f, 10);
            Zany_Launch(link, 6.f);
            Brawl_HitMark(play, HITMARK_WHITE, &blade);
        }
        else if (blade.y < a->pos.y + 60.f && (sSky.frames & 3) == 0)
        {
            EACH_ACTOR(e, play, ACTORCAT_ENEMY)
            {
                if (Pack_LiveEnemy(e) && Wild_DistXZ(&e->world.pos, &blade) < 44.f)
                {
                    a->hit = 14;
                    Wild_Hit(play, e);
                    break;
                }
            }
        }
    }
}

static void Sky_DrawAxes(PlayState* play)
{
    Axe* a;
    Vec3f pos;
    MtxF f;
    MtxF swing;
    s16 angle;

    for (int i = 0; i < AXES; ++i)
    {
        a = &sSky.axe[i];
        pos = a->pos;
        pos.y += 130.f;
        if (!a->on || Brawl_Outside(play, &pos, 190.f))
            continue;
        K3_Begin(play, 0);
        K3_Frame(&f, &a->pos, 0, a->yaw, 0, 1.f);
        K3_Model(K3M_AXE_GATE, &f, 0);
        angle = (s16)(Math_SinS(a->phase) * 0x3000);
        Zany_Sub(&swing, &f, 0.f, AXE_TOP, 0.f, (s16)-angle, 0, 0, 1.f);
        K3_Model(K3M_PENDULUM_AXE, &swing, 0);
        K3_Begin(play, 1);
        pos = Wild_Ahead(&a->pos, a->yaw, Math_SinS(angle) * AXE_LONG, 0.f);
        pos.y = Brawl_FloorAt(play, &pos, 50.f);
        Zany_Shadow(&pos, 50.f, 0x70);
    }
}

/*
 * Icicles
 */
static void Sky_IceBreaks(PlayState* play, const Icicle* c)
{
    Vec3f at;

    at = c->pos;
    at.y += 26.f;
    Wild_Shards(&at, 14, 6.f, 0xc8f0ffff, 0x80c8f0ff);
    Zany_SoundAt(play, &at, NA_SE_EV_ICE_BROKEN);
}

static void Sky_Ice(PlayState* play, Player* link)
{
    Icicle* c;
    Vec3f top;
    f32 d;

    for (int i = 0; i < ICICLES; ++i)
    {
        c = &sSky.ice[i];
        d = Wild_DistXZ(&c->pos, &link->actor.world.pos);
        if (c->step != ICE_NONE && d > 700.f)
            c->step = ICE_NONE;
        if (c->t)
            c->t--;
        switch (c->step)
        {
        case ICE_NONE:
            if ((sSky.frames + i * 5) % 12 || !gChaosState.ctrl || !Wild_Spot(play, &link->actor.world.pos, 50.f, 380.f, &c->pos))
                break;
            c->size = Pack_RandF(1.f, 1.7f);
            c->high = Pack_RandF(185.f, 215.f);
            top = c->pos;
            top.y += c->high + 10.f;
            if (Brawl_Blocked(play, &c->pos, &top))
                break;
            c->yaw = (s16)Pack_Rand(0x10000);
            c->grown = 0.1f;
            c->v = 0.f;
            c->hp = 2;
            c->step = ICE_GROW;
            break;
        case ICE_GROW:
            c->grown += 0.04f;
            if (c->grown >= 1.f)
            {
                c->grown = 1.f;
                c->step = ICE_HANG;
            }
            break;
        case ICE_HANG:
            /* Over him: a creak, and down it comes */
            if ((d < 42.f && link->actor.world.pos.y < c->pos.y + 90.f) || Pack_Rand(600) == 0)
            {
                c->step = ICE_SHAKE;
                c->t = 9;
                Zany_SoundAt(play, &c->pos, NA_SE_EV_ICE_SWING);
            }
            break;
        case ICE_SHAKE:
            if (!c->t)
                c->step = ICE_FALL;
            break;
        case ICE_FALL:
            c->v += 3.f;
            c->high -= c->v;
            if (c->high > ICE_LONG * c->size - 7.f)
                break;
            c->high = ICE_LONG * c->size - 7.f;
            c->step = ICE_STUCK;
            Zany_SoundAt(play, &c->pos, NA_SE_IT_SWORD_STICK_STN);
            Pack_Burst(&c->pos, PART_CONFETTI, 8, 4.f, 0xd8f4ffff);
            Sky_HitAround(play, &c->pos, 32.f, 0);
            if (d < 27.f && fabsf(link->actor.world.pos.y - c->pos.y) < 50.f)
            {
                Pack_Hurt(play, link, HALF_HEART, 0);
                Pack_Voice(link, VOICE_DAMAGE);
                PlaySound(NA_SE_PL_FREEZE_S);
                Pack_Trip(play, link);
            }
            break;
        case ICE_STUCK:
            if (fabsf(link->actor.world.pos.y - c->pos.y) < 60.f)
                Sky_PushOut(link, &c->pos, 13.f + 13.f * c->size);
            if (c->t || d > 90.f)
                break;
            top = c->pos;
            top.y += 30.f;
            if (Zany_Struck(play, link, &top, 46.f))
            {
                c->t = 12;
                Zany_SoundAt(play, &c->pos, NA_SE_IT_WALL_HIT_HARD);
                Pack_Burst(&top, PART_CONFETTI, 5, 4.f, 0xd8f4ffff);
                if (!--c->hp)
                {
                    Sky_IceBreaks(play, c);
                    c->step = ICE_NONE;
                }
            }
            break;
        }
    }
}

static void Sky_DrawIce(PlayState* play)
{
    Icicle* c;
    Vec3f pos;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < ICICLES; ++i)
    {
        c = &sSky.ice[i];
        if (c->step == ICE_NONE || Brawl_Outside(play, &c->pos, 110.f))
            continue;
        pos = c->pos;
        pos.y += c->high;
        k = c->size * c->grown;
        if (c->step == ICE_SHAKE)
            pos.x += (c->t & 1) ? 2.5f : -2.5f;
        K3_Frame(&f, &pos, c->step == ICE_STUCK ? 0x500 : 0, c->yaw, 0, 1.f);
        K3_ModelR(K3M_ICICLE, &f, 0.f, 0.f, 0.f, 0, 0, 0, c->size * (0.5f + c->grown * 0.5f), k, c->size * (0.5f + c->grown * 0.5f), 0);
        if (c->step < ICE_FALL)
        {
            pos = c->pos;
            pos.y += c->high;
            K3_Frame(&f, &pos, 0, c->yaw, 0, c->size);
            K3_Model(K3M_FROST_CAP, &f, 0);
        }
    }
    K3_Begin(play, 1);
    for (int i = 0; i < ICICLES; ++i)
    {
        c = &sSky.ice[i];
        if (c->step != ICE_NONE && c->step != ICE_STUCK && !Brawl_Outside(play, &c->pos, 40.f))
            Zany_Shadow(&c->pos, 26.f * c->size * (0.4f + 0.6f * c->grown), c->step == ICE_HANG ? 0x70 : 0xa0);
    }
}

/*
 * Thwomps
 */
static void Sky_ThwompLands(PlayState* play, Player* link, Thwomp* b, f32 d)
{
    b->high = 0.f;
    b->t = 26;
    b->step = THWOMP_REST;
    Sky_Land(play, &b->pos, d < 300.f ? 9 : 4);
    Zany_SoundAt(play, &b->pos, NA_SE_EV_STONEDOOR_STOP);
    Zany_SoundAt(play, &b->pos, NA_SE_EV_BLOCK_BOUND);
    Sky_HitAround(play, &b->pos, THWOMP_W * 0.55f, 1);
    if (d < THWOMP_W * 0.58f && link->actor.world.pos.y < b->pos.y + 40.f && link->actor.world.pos.y > b->pos.y - 40.f && gChaosState.ctrl)
    {
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Voice(link, VOICE_GROAN);
        sSky.squashed = 2 * FPS;
    }
}

static void Sky_Thwomps(PlayState* play, Player* link)
{
    Thwomp* b;
    Vec3f top;
    f32 d;

    for (int i = 0; i < THWOMPS; ++i)
    {
        b = &sSky.thwomp[i];
        d = Wild_DistXZ(&b->pos, &link->actor.world.pos);
        if (b->t)
            b->t--;
        if (b->step == THWOMP_HOVER && d > 560.f)
            b->step = THWOMP_NONE;
        switch (b->step)
        {
        case THWOMP_NONE:
            if ((sSky.frames + i * 3) % 9 || !Wild_Spot(play, &link->actor.world.pos, 120.f, 400.f, &top))
                break;
            b->pos = top;
            top.y += THWOMP_HIGH + 60.f;
            if (Brawl_Blocked(play, &b->pos, &top))
                break;
            for (int j = 0; j < THWOMPS; ++j)
            {
                if (j != i && sSky.thwomp[j].step != THWOMP_NONE && Wild_DistXZ(&sSky.thwomp[j].pos, &b->pos) < 130.f)
                    top.y = -32000.f;
            }
            if (top.y < -30000.f)
                break;
            b->high = 480.f;
            b->v = 0.f;
            b->yaw = Wild_Yaw(&b->pos, &link->actor.world.pos);
            b->step = THWOMP_HOVER;
            break;
        case THWOMP_HOVER:
            b->high += (THWOMP_HIGH + Math_SinS((s16)(sSky.frames * 0x500 + i * 0x3000)) * 6.f - b->high) * 0.12f;
            Math_ScaledStepToS(&b->yaw, Wild_Yaw(&b->pos, &link->actor.world.pos), 0x300);
            if (d < 48.f && b->high < THWOMP_HIGH + 40.f && gChaosState.ctrl && fabsf(link->actor.world.pos.y - b->pos.y) < 80.f)
            {
                b->step = THWOMP_ANGRY;
                b->t = 8;
                Zany_SoundAt(play, &b->pos, NA_SE_EV_BLOCK_SHAKE);
            }
            break;
        case THWOMP_ANGRY:
            if (!b->t)
            {
                b->step = THWOMP_FALL;
                b->v = 6.f;
            }
            break;
        case THWOMP_FALL:
            b->v += 4.f;
            b->high -= b->v;
            if (b->high <= 0.f)
                Sky_ThwompLands(play, link, b, d);
            break;
        case THWOMP_REST:
            if (!b->t)
            {
                b->step = THWOMP_RISE;
                Zany_SoundAt(play, &b->pos, NA_SE_EV_BLOCK_RISING);
            }
            break;
        case THWOMP_RISE:
            b->high += 3.6f;
            if (b->high >= THWOMP_HIGH)
                b->step = THWOMP_HOVER;
            break;
        }
        /* It is stone: no way through while it is down */
        if ((b->step == THWOMP_REST || b->step == THWOMP_RISE) && b->high < 44.f && !sSky.squashed && link->actor.world.pos.y < b->pos.y + b->high + 80.f && link->actor.world.pos.y > b->pos.y - 60.f)
            Sky_PushOut(link, &b->pos, THWOMP_W * 0.72f);
    }
}

static void Sky_DrawThwomps(PlayState* play)
{
    Thwomp* b;
    Vec3f pos;
    MtxF f;
    int angry;

    for (int i = 0; i < THWOMPS; ++i)
    {
        b = &sSky.thwomp[i];
        if (b->step == THWOMP_NONE)
            continue;
        pos = b->pos;
        pos.y += b->high + 40.f;
        if (Brawl_Outside(play, &pos, 90.f) && Brawl_Outside(play, &b->pos, 60.f))
            continue;
        pos.y -= 40.f;
        angry = b->step == THWOMP_ANGRY || b->step == THWOMP_FALL || b->step == THWOMP_REST;
        if (b->step == THWOMP_ANGRY)
            pos.x += (b->t & 1) ? 3.f : -3.f;
        K3_Begin(play, 0);
        K3_Frame(&f, &pos, 0, b->yaw, 0, 1.f);
        K3_Model(K3M_STONE_FACE, &f, angry ? 0xff3010ff : 0xffd060ff);
        K3_ModelR(K3M_STONE_BROWS, &f, 0.f, angry ? -5.f : 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        K3_Begin(play, 1);
        if (b->high > 4.f)
            Zany_Shadow(&b->pos, THWOMP_W * 1.15f, (u8)(0x50 + Wild_Clamp((THWOMP_HIGH - b->high) * 0.7f, 0.f, 90.f)));
        if (angry)
        {
            pos = Wild_Ahead(&pos, b->yaw, 44.f, 56.f);
            K3_Halo(&pos, 74.f, 0xff401070);
        }
    }
}

/*
 * The pack's hooks
 */
static int Sky_CanPick(PlayState* play, int effect)
{
    if (!Pack_Standing(GET_PLAYER(play)))
        return 0;
    /* One thing at a time holds him up */
    if (effect == CHAOS_CATCH_OF_THE_DAY || effect == CHAOS_DINNER_TABLE)
        return !Sky_On(CHAOS_CATCH_OF_THE_DAY) && !Sky_On(CHAOS_DINNER_TABLE);
    return 1;
}

static void Sky_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_CAT_TOY:
        memset(&sSky.cat, 0, sizeof(sSky.cat));
        sSky.cat.wait = FPS;
        break;
    case CHAOS_CATCH_OF_THE_DAY:
        memset(sSky.hook, 0, sizeof(sSky.hook));
        sSky.caught = sSky.thrown = 0;
        break;
    case CHAOS_MAGNIFYING_GLASS:
        sSky.sunYaw = (s16)(Brawl_CamYaw(play) + 0x1400);
        sSky.spot = Wild_Ahead(&link->actor.world.pos, sSky.sunYaw, 230.f, 0.f);
        sSky.lens = Wild_Ahead(&sSky.spot, sSky.sunYaw, 300.f, 600.f);
        sSky.spotV.x = sSky.spotV.z = 0.f;
        sSky.heat = 0;
        memset(sSky.scorch, 0, sizeof(sSky.scorch));
        break;
    case CHAOS_DINNER_TABLE:
        memset(&sSky.fork, 0, sizeof(sSky.fork));
        memset(&sSky.knife, 0, sizeof(sSky.knife));
        sSky.thrown = 0;
        break;
    case CHAOS_SWINGING_AXES:
        memset(sSky.axe, 0, sizeof(sSky.axe));
        break;
    case CHAOS_ICICLES:
        memset(sSky.ice, 0, sizeof(sSky.ice));
        break;
    case CHAOS_THWOMPS:
        memset(sSky.thwomp, 0, sizeof(sSky.thwomp));
        break;
    }
}

static void Sky_End(PlayState* play, int effect)
{
    if (effect == CHAOS_CATCH_OF_THE_DAY || effect == CHAOS_DINNER_TABLE)
    {
        sSky.caught = sSky.thrown = sSky.fork.spears = 0;
        ChaosBase_SafeFall();
    }
}

static void Sky_NewScene(void)
{
    memset(&sSky, 0, sizeof(sSky));
    sSky.cat.wait = 2 * FPS;
}

static void Sky_Update(PlayState* play, Player* link)
{
    sSky.frames++;
    if (sSky.squashed)
    {
        sSky.squashed--;
        Brawl_BlockInput(Wild_Input(play));
        Brawl_Stop(play, Wild_Input(play));
    }
    if (Sky_On(CHAOS_CAT_TOY))
        Sky_Cat(play, link);
    if (Sky_On(CHAOS_CATCH_OF_THE_DAY))
        Sky_Lines(play, link);
    if (Sky_On(CHAOS_MAGNIFYING_GLASS))
        Sky_Glass(play, link);
    if (Sky_On(CHAOS_DINNER_TABLE))
        Sky_Dinner(play, link);
    if (Sky_On(CHAOS_SWINGING_AXES))
        Sky_Axes(play, link);
    if (Sky_On(CHAOS_ICICLES))
        Sky_Ice(play, link);
    if (Sky_On(CHAOS_THWOMPS))
        Sky_Thwomps(play, link);
}

static void Sky_LinkMatrix(Actor* link, PlayState* play)
{
    if (sSky.squashed)
        Matrix_Scale(1.35f, 0.16f, 1.35f, MTXMODE_APPLY);
}

static void Sky_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    int side;
    s16 kick;

    if (!sSky.caught && !sSky.fork.spears)
        return;
    /* Hanging there, kicking */
    side = limbIndex == LIMB_L_THIGH || limbIndex == LIMB_L_SHIN || limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_L_FOREARM ? 1 : -1;
    kick = (s16)(Math_SinS((s16)(sSky.frames * 0x1100)) * side * 0x1400);
    switch (limbIndex)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = kick;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = 0x1000 + kick / 2;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = -side * 0x1800;
        rot->z = (s16)(0x1000 - kick);
        break;
    }
}

static void Sky_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Sky_On(CHAOS_CAT_TOY))
        Sky_DrawCat(play);
    if (Sky_On(CHAOS_CATCH_OF_THE_DAY))
        Sky_DrawLines(play, link);
    if (Sky_On(CHAOS_MAGNIFYING_GLASS))
        Sky_DrawGlass(play);
    if (Sky_On(CHAOS_DINNER_TABLE))
        Sky_DrawDinner(play);
    if (Sky_On(CHAOS_SWINGING_AXES))
        Sky_DrawAxes(play);
    if (Sky_On(CHAOS_ICICLES))
        Sky_DrawIce(play);
    if (Sky_On(CHAOS_THWOMPS))
        Sky_DrawThwomps(play);
}

const ChaosPart kZanySky = {
    .canPick    = Sky_CanPick,
    .start      = Sky_Start,
    .end        = Sky_End,
    .update     = Sky_Update,
    .newScene   = Sky_NewScene,
    .linkMatrix = Sky_LinkMatrix,
    .limb       = Sky_Limb,
    .drawWorld  = Sky_DrawWorld,
};
