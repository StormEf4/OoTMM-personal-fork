/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * memes. This Is Fine, Purple Shake, Freak Accidents, Ghost Pepper Challenge, Do
 * Not Press and Butterfly Effect. (Toast Cat: crowd.c.)
 *
 * What falls on him, rolls at him or strikes him is a Mishap: Freak Accidents
 * sends them one by one, the disasters of Do Not Press and Butterfly Effect
 * are made of them too.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_folk.h"

#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif

#define TEA_SITS        (8 * FPS)       /* This Is Fine: that long nothing gets him up */
#define FIRES           18
#define SHAKE_DRINK     (2 * FPS)       /* Purple Shake */
#define SHAKE_CUT       (SHAKE_DRINK + 6)
#define SHAKE_WAKE      (SHAKE_CUT + FPS + 6)
#define SHAKE_UP        (SHAKE_WAKE + 3 * FPS)
#define SHAKE_END       (SHAKE_UP + 10)
#define MISHAPS         8
#define FALL_FROM       430.f
#define PEPPERS         7
#define BUTTON_WAIT     (4 * FPS)       /* Do Not Press: between two disasters at least */
#define PRESSERS        3
#define FLIES           14              /* Butterfly Effect */

/* What can happen to him */
enum { MIS_NONE, MIS_SIGN, MIS_POT, MIS_RAKE, MIS_BOLT, MIS_FLOWERS, MIS_PIANO, MIS_METEOR, MIS_ROCK };
#define ACCIDENTS       6               /* The first of them: Freak Accidents */

/* Something terrible */
enum { BAD_METEORS, BAD_THUNDER, BAD_BOMBS, BAD_PIANOS, BAD_FIRE, BAD_ICE, BAD_ROBBED, BAD_TWISTER, BAD_QUAKE, BAD_HEARTS, DISASTERS };

typedef struct
{
    u8      kind;
    u8      age;
    Vec3f   pos;
    Vec3f   vel;        /* Falling: y is how fast */
    f32     up;         /* ...and how high above pos it still is */
    s16     yaw;
    s16     spin;
}
Mishap;

typedef struct
{
    ZanyWalker  w;
    u8          on;     /* 0: not here, 1: on the way, 2: sent flying */
    u8          look;
    u16         time;
    Vec3f       vel;
}
Presser;

static struct
{
    u16         frames;
    /* This Is Fine */
    u16         tea;            /* Frames he has sat there */
    Vec3f       teaPos;
    s16         teaYaw;
    u8          scorched;       /* Frames until fire burns him again */
    Vec3f       fires[FIRES];
    Vec3f       cup;
    u8          cupSet;
    MtxF        head;
    u8          headSet;
    /* Purple Shake */
    u16         shake;
    Vec3f       shakeTo;
    s16         shakeYaw;
    /* Mishaps */
    Mishap      mishaps[MISHAPS];
    u16         freakWait;
    u8          freaks;
    u8          lastFreak;
    u8          struck;         /* Frames until the next one may hit */
    /* Disasters */
    u16         used;           /* Which there were already */
    u8          bad;            /* Which one goes on (+ 1) */
    u16         badTime;
    /* Ghost Pepper Challenge */
    u8          pepper;
    u8          pepperStep;     /* 0: between two, 1: press it, 2: eaten, 3: not */
    u8          pepperTime;
    u8          pepperMost;
    u8          pepperKey;
    f32         heat;
    /* Do Not Press */
    Vec3f       button;
    u8          buttonOn;
    s16         buttonYaw;
    u8          pressed;        /* Frames it is still down */
    u16         buttonWait;
    Presser     pressers[PRESSERS];
    struct
    {
        Actor*  actor;
        s16     id;
        Vec3f   home;
    }
    people[2];
    /* Butterfly Effect */
    struct
    {
        Vec3f   pos;
        Vec3f   to;
        s16     yaw;
        u8      gone;
    }
    flies[FLIES];
    u16         flyWait;
}
sMemes;

static int Memes_On(int effect)
{
    return Pack_Running(effect);
}

static void Memes_Strike(PlayState* play, Player* link, s16 damage, s16 yaw, f32 speed)
{
    if (damage)
        Pack_Hurt(play, link, damage, 0);
    ChaosBase_Fling(yaw, speed, 8);
    Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 8, 4.f, 0xffe060ff);
    sMemes.struck = FPS;
}

/* Where he will be in `frames` if he goes on like that */
static Vec3f Memes_Lead(PlayState* play, Player* link, f32 frames)
{
    Vec3f to;

    to = Wild_Ahead(&link->actor.world.pos, link->actor.world.rot.y, LINK_SPEED(link) * frames, 0.f);
    if (Brawl_Blocked(play, &link->actor.world.pos, &to))
        to = link->actor.world.pos;
    to.y = Brawl_FloorAt(play, &to, 45.f);
    if (fabsf(to.y - link->actor.world.pos.y) > 260.f)
        to.y = link->actor.world.pos.y;
    return to;
}

/*
 * Mishaps
 */
static const struct
{
    u16     model;
    f32     size;
    f32     reach;
    s16     damage;
}
kFalls[] = {
    [MIS_FLOWERS]   = { K3M_FLOWER_POT, 1.3f, 24.f, HALF_HEART },
    [MIS_PIANO]     = { K3M_GRAND_PIANO, 1.25f, 54.f, ONE_HEART },
    [MIS_METEOR]    = { K3M_BOULDER, 2.6f, 0.f, 0 },
    [MIS_ROCK]      = { K3M_BOULDER, 1.7f, 26.f, HALF_HEART },
};

/* Another one, at `at` (falling: where it lands) */
static Mishap* Memes_Mishap(int kind, const Vec3f* at, s16 yaw)
{
    Mishap* m;

    for (int i = 0; i < MISHAPS; ++i)
    {
        m = &sMemes.mishaps[i];
        if (m->kind)
            continue;
        m->kind = kind;
        m->age = 0;
        m->pos = *at;
        m->yaw = yaw;
        m->spin = 0;
        m->vel.x = m->vel.y = m->vel.z = 0.f;
        m->up = kind >= MIS_FLOWERS ? FALL_FROM : 0.f;
        return m;
    }
    return NULL;
}

static void Memes_Freak(PlayState* play, Player* link, int kind)
{
    Vec3f at;
    s16 yaw;

    yaw = Brawl_CamYaw(play) + (Pack_Rand(2) ? 0x4000 : -0x4000) + (s16)Pack_Rand(0x2800) - 0x1400;
    switch (kind)
    {
    case MIS_SIGN:
    case MIS_POT:
        /* From one side, as far away as there is room */
        for (f32 d = 380.f; d > 120.f; d -= 60.f)
        {
            at = Wild_Ahead(&link->actor.world.pos, yaw, d, 0.f);
            if (Brawl_Blocked(play, &link->actor.world.pos, &at))
                continue;
            at.y = Brawl_FloorAt(play, &at, 60.f);
            if (fabsf(at.y - link->actor.world.pos.y) > 90.f)
                continue;
            if (kind == MIS_SIGN)
                at.y = link->actor.world.pos.y;
            Memes_Mishap(kind, &at, yaw + 0x8000);
            PlaySound(kind == MIS_SIGN ? NA_SE_EV_WOODPLATE_BOUND : NA_SE_EV_POT_MOVE_START);
            return;
        }
        kind = MIS_FLOWERS;
        break;
    case MIS_RAKE:
        /* Right where he is about to step */
        at = Memes_Lead(play, link, 14.f);
        if (Wild_DistXZ(&at, &link->actor.world.pos) < 40.f)
            at = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 55.f, 0.f);
        at.y = Brawl_FloorAt(play, &at, 40.f);
        if (fabsf(at.y - link->actor.world.pos.y) < 50.f && !Brawl_Blocked(play, &link->actor.world.pos, &at))
        {
            Memes_Mishap(kind, &at, Wild_Yaw(&at, &link->actor.world.pos));
            PlaySound(NA_SE_EV_WOOD_BOUND);
            return;
        }
        kind = MIS_BOLT;
        break;
    }
    at = Memes_Lead(play, link, kind == MIS_BOLT ? 12.f : 20.f);
    Memes_Mishap(kind, &at, (s16)Pack_Rand(0x10000));
    if (kind != MIS_BOLT)
        PlaySound(NA_SE_EV_DROP_FALL);
}

/* It has come down */
static void Memes_Land(PlayState* play, Player* link, Mishap* m)
{
    Vec3f at;
    f32 d;

    at = m->pos;
    at.y += 14.f;
    d = Wild_DistXZ(&m->pos, &link->actor.world.pos);
    if (fabsf(m->pos.y - link->actor.world.pos.y) > 60.f)
        d = 9999.f;
    switch (m->kind)
    {
    case MIS_FLOWERS:
        Wild_Shards(&at, 14, 5.f, 0xd07840ff, 0xf05080ff);
        Zany_SoundAt(play, &at, NA_SE_EV_POT_BROKEN);
        break;
    case MIS_PIANO:
        Wild_Shards(&at, 26, 9.f, 0x282430ff, 0xfffcf4ff);
        Pack_Burst(&at, PART_NOTE, 12, 7.f, 0x80c0ffff);
        Zany_SoundAt(play, &at, NA_SE_EV_WOODBOX_BREAK);
        Zany_SoundAt(play, &at, NA_SE_EV_BLOCK_BOUND);
        Zany_SoundAt(play, &at, NA_SE_SY_OCARINA_ERROR);
        Brawl_Quake(play, 6, 12);
        break;
    case MIS_METEOR:
        Pack_Explode(play, &at);
        Pack_Burst(&at, PART_FLAME, 12, 6.f, 0xff8020ff);
        Brawl_Quake(play, 4, 8);
        break;
    case MIS_ROCK:
        Wild_Shards(&at, 14, 6.f, 0xa09078ff, 0x54483cff);
        Zany_SoundAt(play, &at, NA_SE_EV_ROCK_BROKEN);
        break;
    }
    if (d < kFalls[m->kind].reach && !sMemes.struck)
    {
        Memes_Strike(play, link, kFalls[m->kind].damage, Wild_Yaw(&m->pos, &link->actor.world.pos), 5.f);
        if (m->kind == MIS_PIANO)
            Pack_Trip(play, link);
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &m->pos) < kFalls[m->kind].reach + 8.f)
            Wild_Hit(play, a);
    }
    m->kind = MIS_NONE;
}

static void Memes_MishapUpdate(PlayState* play, Player* link, Mishap* m)
{
    Vec3f next;
    f32 d;
    f32 y;

    m->age++;
    d = Wild_DistXZ(&m->pos, &link->actor.world.pos);
    y = fabsf(m->pos.y - link->actor.world.pos.y);
    switch (m->kind)
    {
    case MIS_SIGN:
        /* Rattles, comes off, and whirls across */
        if (m->age < 14)
        {
            m->yaw = Wild_Yaw(&m->pos, &link->actor.world.pos);
            return;
        }
        if (m->age == 14)
            Zany_SoundAt(play, &m->pos, NA_SE_IT_MASTER_SWORD_SWING);
        m->spin += 0x1500;
        next = Wild_Ahead(&m->pos, m->yaw, 15.f, 0.f);
        if (m->age % 8 == 0)
            Zany_SoundAt(play, &m->pos, SFX_SWING);
        if (d < 34.f && y < 50.f && !sMemes.struck)
            Memes_Strike(play, link, HALF_HEART, m->yaw, 9.f);
        else if (!Brawl_Blocked(play, &m->pos, &next) && m->age < 80)
        {
            m->pos = next;
            return;
        }
        next.y += 26.f;
        Wild_Shards(&next, 14, 5.f, 0xc89458ff, 0x8c5c2cff);
        Zany_SoundAt(play, &m->pos, NA_SE_EV_WOODBOX_BREAK);
        m->kind = MIS_NONE;
        return;
    case MIS_POT:
        if (m->age < 90)
            Math_ScaledStepToS(&m->yaw, Wild_Yaw(&m->pos, &link->actor.world.pos), 0x90);
        m->spin += 0x700;
        next = Wild_Ahead(&m->pos, m->yaw, 9.5f, 0.f);
        y = Brawl_FloorAt(play, &next, 50.f);
        if (m->age % 7 == 0)
            Zany_SoundAt(play, &m->pos, NA_SE_EV_BIGBALL_ROLL);
        if (d < 36.f && fabsf(m->pos.y - link->actor.world.pos.y) < 50.f && !sMemes.struck)
        {
            Memes_Strike(play, link, HALF_HEART, m->yaw, 11.f);
            Zany_Launch(link, 8.f);
        }
        else if (m->age < 110 && y > m->pos.y - 120.f && !Brawl_Blocked(play, &m->pos, &next))
        {
            m->pos.x = next.x;
            m->pos.z = next.z;
            m->pos.y += Wild_Clamp(y - m->pos.y, -9.f, 12.f);
            return;
        }
        m->pos.y += 18.f;
        Wild_Shards(&m->pos, 18, 7.f, 0xc87440ff, 0xe8d0a0ff);
        Zany_SoundAt(play, &m->pos, NA_SE_EV_POT_BROKEN);
        m->kind = MIS_NONE;
        return;
    case MIS_RAKE:
        if (m->spin)
        {
            /* Stood up; it lies down again, and so does he */
            if (++m->spin > 26)
                m->kind = MIS_NONE;
            return;
        }
        if (m->age > 6 * FPS)
        {
            Pack_Burst(&m->pos, PART_SMOKE, 6, 2.f, 0xe0d8d0c0);
            m->kind = MIS_NONE;
            return;
        }
        if (d > 17.f || !gPackEv.ground || y > 20.f)
            return;
        m->spin = 1;
        m->yaw = link->actor.shape.rot.y + 0x8000;
        PlaySound(NA_SE_EV_WOOD_HIT);
        PlaySound(SFX_SWING);
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        Pack_Trip(play, link);
        Pack_Note(play, "BONK!", 0xffd040ff);
        Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 10, 4.f, 0xffe060ff);
        return;
    case MIS_BOLT:
        if (m->age == 1)
            PlaySound(NA_SE_EN_BIRI_JUMP);
        if (m->age > 26)
            m->kind = MIS_NONE;
        if (m->age != 18)
            return;
        ChaosBase_Flash(4);
        Zany_SoundAt(play, &m->pos, NA_SE_EV_LIGHTNING);
        Pack_Burst(&m->pos, PART_SMOKE, 5, 3.f, 0x808080c0);
        if (d < 34.f && y < 70.f && !sMemes.struck)
        {
            Pack_Hurt(play, link, ONE_HEART, 1);
            sMemes.struck = FPS;
        }
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &m->pos) < 42.f)
                Wild_Hit(play, a);
        }
        return;
    default:
        m->vel.y += 1.15f;
        m->up -= m->vel.y;
        m->spin += m->kind == MIS_PIANO ? 0x60 : 0x500;
        if (m->up <= 0.f)
            Memes_Land(play, link, m);
        return;
    }
}

static void Memes_DrawBolt(const Mishap* m)
{
    Vec3f a;
    Vec3f b;
    u32 h;
    f32 out;

    if (m->age < 18)
    {
        /* Something is in the air there */
        K3_Halo(&m->pos, 30.f + m->age * 4.f, 0x90c0ff80);
        K3_Glow(1);
        for (int k = 0; k < 4; ++k)
        {
            a = Wild_Ahead(&m->pos, (s16)(k * 0x4000 + sMemes.frames * 0x1300), 20.f, 2.f);
            b = Wild_Ahead(&m->pos, (s16)(k * 0x4000 + sMemes.frames * 0x1300 + 0x1800), 11.f, 12.f + Pack_RandF(0.f, 12.f));
            K3_Beam(&a, &b, 1.3f, 0xc0e0ffff);
        }
        K3_Glow(0);
        return;
    }
    if (m->age > 23)
        return;
    K3_Halo(&m->pos, 200.f, 0xa0c8ff90);
    K3_Glow(1);
    a = m->pos;
    h = Wild_Hash(m->yaw, sMemes.frames / 2, 1032);
    for (int k = 0; k < 9; ++k)
    {
        out = k == 8 ? 0.f : 2.6f;
        b.x = m->pos.x + (((h >> k) & 31) - 15.f) * out;
        b.y = m->pos.y + (k + 1) * 78.f;
        b.z = m->pos.z + (((h >> (k + 5)) & 31) - 15.f) * out;
        K3_Beam(&a, &b, 11.f, 0x70a8ff70);
        K3_Beam(&a, &b, 4.f, 0xf0f8ffff);
        a = b;
    }
    K3_Glow(0);
}

static void Memes_DrawMishaps(PlayState* play)
{
    Mishap* m;
    MtxF f;
    Vec3f pos;
    f32 k;
    int any;

    any = 0;
    K3_Begin(play, 0);
    for (int i = 0; i < MISHAPS; ++i)
    {
        m = &sMemes.mishaps[i];
        any |= m->kind;
        pos = m->pos;
        switch (m->kind)
        {
        case MIS_NONE:
        case MIS_BOLT:
            break;
        case MIS_SIGN:
            pos.y += 27.f + (m->age < 14 ? 14.f : 0.f);
            k = m->age < 14 ? 1.f : 0.f;
            K3_Frame(&f, &pos, (s16)(k > 0.f ? 0x4000 : 0x300), (s16)(m->yaw + m->spin), (s16)(k * Math_SinS((s16)(sMemes.frames * 0x3000)) * 0x700), 1.15f);
            K3_Model(K3M_LOOSE_SIGN, &f, 0);
            break;
        case MIS_POT:
            /* On its side, over and over */
            pos.y += 20.f;
            K3_Frame(&f, &pos, m->spin, m->yaw, 0, 1.15f);
            K3_ModelR(K3M_GREAT_POT, &f, 20.f, 0.f, 0.f, 0, 0, 0x4000, 1.f, 1.f, 1.f, 0);
            break;
        case MIS_RAKE:
            /* Its handle away from him, then up between his eyes */
            k = !m->spin ? 0.f : m->spin < 5 ? m->spin / 5.f : m->spin > 16 ? (26 - m->spin) / 10.f : 1.f;
            K3_Frame(&f, &pos, (s16)(k * 0x3c00), (s16)(m->yaw + (m->spin ? 0x8000 : 0)), 0, GROWN ? 1.2f : 0.95f);
            K3_Model(K3M_GARDEN_RAKE, &f, 0);
            break;
        default:
            pos.y += m->up;
            if (m->kind == MIS_PIANO)
                K3_Frame(&f, &pos, (s16)(Math_SinS((s16)(m->age * 0x500)) * 0x500), m->yaw, (s16)(m->spin * 4), kFalls[m->kind].size);
            else
            {
                pos.y += 10.f * kFalls[m->kind].size;
                K3_Frame(&f, &pos, m->spin, m->yaw, m->spin / 2, kFalls[m->kind].size);
            }
            K3_Model(kFalls[m->kind].model, &f, 0);
            break;
        }
    }
    if (!any)
        return;
    K3_Begin(play, 1);
    for (int i = 0; i < MISHAPS; ++i)
    {
        m = &sMemes.mishaps[i];
        if (m->kind == MIS_BOLT)
            Memes_DrawBolt(m);
        else if (m->kind >= MIS_FLOWERS)
        {
            /* The nearer, the darker */
            k = 1.f - m->up / FALL_FROM;
            Zany_Shadow(&m->pos, (kFalls[m->kind].reach + 14.f) * (0.7f + k), (u8)(60 + k * 130.f));
            if (m->kind != MIS_METEOR)
                continue;
            pos = m->pos;
            pos.y += m->up + 26.f;
            K3_Halo(&pos, 150.f, 0xff7020b0);
            K3_Glow(1);
            for (int j = 0; j < 3; ++j)
            {
                K3_Frame(&f, &pos, (s16)(0x4000 + (j - 1) * 0x500), (s16)(j * 0x5555), (s16)(sMemes.frames * 0x1100), 1.f);
                K3_ModelR(K3M_FLAME, &f, 0.f, 0.f, -6.f, 0, 0, 0, 4.f, 4.f, 4.6f + Math_SinS((s16)(sMemes.frames * 0x3000 + j * 0x5000)), 0xff7020c0);
            }
            K3_Glow(0);
        }
    }
}

/*
 * Something terrible
 */
static const char* const kBadNames[DISASTERS] = {
    "METEORS!", "THUNDER!", "BOMBS!", "PIANOS!", "FIRE!", "ICE AGE!", "ROBBED!", "TWISTER!", "EARTHQUAKE!", "HEARTBREAK!",
};

/* One there hasn't been, for as long as there are any */
static void Memes_Disaster(PlayState* play, Player* link)
{
    s16 n;
    int k;

    if (sMemes.used == (1 << DISASTERS) - 1)
        sMemes.used = 0;
    do
    {
        k = Pack_Rand(DISASTERS);
    }
    while (sMemes.used & (1 << k));
    sMemes.used |= 1 << k;
    sMemes.bad = k + 1;
    sMemes.badTime = 0;
    Brawl_Banner(kBadNames[k], 0xff5040ff, 40);
    PlaySound(NA_SE_EN_LAST_DAMAGE);
    switch (k)
    {
    case BAD_FIRE:
        Zany_Burn(play, link, HALF_HEART);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_FLAME, 20, 6.f, 0xff8020ff);
        break;
    case BAD_ICE:
        Zany_Ice(play, link, ONE_HEART);
        break;
    case BAD_ROBBED:
        n = gSave.info.playerData.rupees / 2;
        Pack_AddRupees(-n);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_RUPEE, 20, 8.f, 0x60ff80ff);
        PlaySound(SFX_FIVE);
        break;
    case BAD_HEARTS:
        if (gSave.info.playerData.health > ONE_HEART)
            Pack_SetHealth(ONE_HEART);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 16, 7.f, 0xff4060ff);
        Pack_Voice(link, VOICE_GROAN);
        break;
    }
}

/* Goes on with it. 0: over */
static int Memes_BadGoesOn(PlayState* play, Player* link)
{
    Vec3f at;
    Actor* a;
    int t;

    if (!sMemes.bad)
        return 0;
    t = sMemes.badTime++;
    switch (sMemes.bad - 1)
    {
    case BAD_METEORS:
    case BAD_THUNDER:
    case BAD_PIANOS:
        if (t % 12 == 0)
        {
            at = Memes_Lead(play, link, Pack_RandF(0.f, 24.f));
            if (t % 24)
                Wild_Spot(play, &link->actor.world.pos, 30.f, 130.f, &at);
            Memes_Mishap(sMemes.bad - 1 == BAD_METEORS ? MIS_METEOR : sMemes.bad - 1 == BAD_THUNDER ? MIS_BOLT : MIS_PIANO, &at, (s16)Pack_Rand(0x10000));
            PlaySound(NA_SE_EV_DROP_FALL);
        }
        if (t < 60)
            return 1;
        break;
    case BAD_BOMBS:
        if (t % 7 == 0 && Wild_Spot(play, &link->actor.world.pos, 20.f, 120.f, &at))
        {
            a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, at.x, at.y + 170.f, at.z, 0, 0, 0, 0);
            if (a)
                BOMB_TIMER(a) = 34;
        }
        if (t < 50)
            return 1;
        break;
    case BAD_TWISTER:
        if (t == 0)
        {
            sMemes.teaPos = link->actor.world.pos;
            Pack_Voice(link, VOICE_FALL);
        }
        PlaySound(SFX_LOOP(NA_SE_EV_WIND_TRAP));
        if (t < 34 && Pack_Free(link))
        {
            at = Wild_Ahead(&sMemes.teaPos, (s16)(t * 0x1a00), 14.f + t * 0.9f, t * 6.f);
            Zany_Carry(play, link, &at);
            Brawl_Turn(link, (s16)(t * 0x1a00 + 0x4000));
        }
        if (t == 34)
        {
            ChaosBase_Fling((s16)Pack_Rand(0x10000), 15.f, 16);
            Pack_Hurt(play, link, HALF_HEART, 0);
        }
        if (t < 44)
            return 1;
        break;
    case BAD_QUAKE:
        if (t % 10 == 0)
            Brawl_Quake(play, 7, 14);
        PlaySound(SFX_LOOP(NA_SE_EV_EARTHQUAKE));
        if ((t == 14 || t == 48) && Pack_Standing(link))
            Pack_Trip(play, link);
        if (t % 11 == 5 && Wild_Spot(play, &link->actor.world.pos, 0.f, 150.f, &at))
            Memes_Mishap(MIS_ROCK, &at, 0);
        if (t < 80)
            return 1;
        break;
    }
    sMemes.bad = 0;
    return 0;
}

static void Memes_DrawTwister(PlayState* play)
{
    MtxF f;
    f32 k;

    if (sMemes.bad != BAD_TWISTER + 1)
        return;
    k = Wild_Clamp(sMemes.badTime / 6.f, 0.f, 1.f) * Wild_Clamp((44 - sMemes.badTime) / 8.f, 0.f, 1.f);
    K3_Begin(play, 1);
    K3_Frame(&f, &sMemes.teaPos, 0, (s16)(sMemes.frames * -0x1900), 0, 1.5f);
    K3_ModelR(K3M_TWISTER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.7f * k, 1.2f, 0.7f * k, 0xe0d4b8a0);
    K3_Frame(&f, &sMemes.teaPos, 0, (s16)(sMemes.frames * -0x1100 + 0x4000), 0, 1.6f);
    K3_ModelR(K3M_TWISTER, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, 1.1f, k, 0xc8b89078);
}

/*
 * This Is Fine
 */
static int Memes_Sitting(void)
{
    return Memes_On(CHAOS_THIS_IS_FINE) && sMemes.tea && sMemes.tea < TEA_SITS;
}

/* 0 to 1: how near his mouth the cup is */
static f32 Memes_Sip(void)
{
    int t;

    t = sMemes.tea % 62;
    if (t < 30)
        return 0.f;
    if (t < 38)
        return (t - 30) / 8.f;
    return t < 54 ? 1.f : (62 - t) / 8.f;
}

static void Memes_Fine(PlayState* play, Player* link)
{
    Input* input;
    f32 d;

    if (!sMemes.tea)
    {
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        sMemes.teaPos = link->actor.world.pos;
        sMemes.teaYaw = link->actor.shape.rot.y;
        for (int i = 0; i < FIRES; ++i)
        {
            if (!Wild_Spot(play, &sMemes.teaPos, 58.f, i < 8 ? 130.f : 340.f, &sMemes.fires[i]))
                sMemes.fires[i] = Wild_Ahead(&sMemes.teaPos, (s16)(i * 0x10000 / FIRES), 75.f, 0.f);
        }
        PlaySound(SFX_IGNITE);
        PlaySound(NA_SE_EV_EXPLOSION);
    }
    if (gChaosState.ctrl)
        sMemes.tea++;
    if (sMemes.scorched)
        sMemes.scorched--;
    if (sMemes.frames % 9 == 0)
        PlaySound(NA_SE_EV_BURNING);
    if (sMemes.frames % 3 == 0)
        Pack_Particle(&sMemes.fires[Pack_Rand(FIRES)], &(Vec3f){ 0.f, 2.6f, 0.f }, PART_SMOKE, 30, 0x40383880);
    if (Memes_Sitting())
    {
        input = Wild_Input(play);
        Brawl_Stop(play, input);
        Brawl_BlockInput(input);
        link->actor.world.pos.x = sMemes.teaPos.x;
        link->actor.world.pos.z = sMemes.teaPos.z;
        Brawl_Turn(link, sMemes.teaYaw);
        if (sMemes.tea % 62 == 46)
            PlaySound(NA_SE_IT_SCOOP_UP_WATER);
        if (sMemes.tea % 62 == 0)
            PlaySound(NA_SE_PL_PUT_DOWN_POT);
        return;
    }
    if (sMemes.tea == TEA_SITS)
        Pack_Voice(link, VOICE_SURPRISE);
    for (int i = 0; i < FIRES; ++i)
    {
        d = Wild_DistXZ(&sMemes.fires[i], &link->actor.world.pos);
        if (d < 24.f && !sMemes.scorched && fabsf(sMemes.fires[i].y - link->actor.world.pos.y) < 30.f)
        {
            sMemes.scorched = 2 * FPS;
            Zany_Burn(play, link, QUARTER_HEART);
        }
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (sMemes.frames % 20 == 0 && Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &sMemes.fires[i]) < 30.f)
                Wild_Hit(play, a);
        }
    }
}

static void Memes_DrawFine(PlayState* play, Player* link)
{
    MtxF f;
    MtxF g;
    Vec3f pos;
    f32 k;
    f32 sip;
    u32 h;

    if (!sMemes.tea)
        return;
    K3_Begin(play, 0);
    K3_Frame(&f, &sMemes.teaPos, 0, sMemes.teaYaw, 0, GROWN ? 1.4f : 1.f);
    K3_ModelR(K3M_TEA_CHAIR, &f, 0.f, 0.f, -4.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_TEA_TABLE, &f, 0.f, 0.f, 27.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    sip = Memes_Sip();
    if (Memes_Sitting() && sMemes.cupSet)
    {
        K3_Frame(&g, &sMemes.cup, (s16)(sip * -0xc00), sMemes.teaYaw, 0, GROWN ? 1.4f : 1.1f);
        K3_ModelR(K3M_TEA_CUP, &g, 2.f, -1.f, 2.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        if (sMemes.headSet)
            K3_ModelR(K3M_BOWLER, &sMemes.head, 100.f, -880.f, 0.f, 0, 0, (s16)0x8000, 95.f, 95.f, 95.f, 0);
    }
    else
        K3_ModelR(K3M_TEA_CUP, &f, 2.f, 20.f, 18.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_Begin(play, 1);
    for (int i = 0; i < FIRES; ++i)
    {
        if (Brawl_Outside(play, &sMemes.fires[i], 60.f))
            continue;
        h = Wild_Hash(i, 1, 1024);
        k = Wild_Clamp((sMemes.tea - i) / 12.f, 0.f, 1.f) * (1.f + (h & 7) * 0.1f);
        /* None right at the camera: it would hide everything */
        pos = sMemes.fires[i];
        if (k > 0.f && Wild_DistXZ(&pos, &play->view.eye) > 70.f && !Zany_InTheWay(play, &pos, 45.f))
            Zany_Fire(&pos, k * 0.9f, sMemes.frames, i * 0x2300);
    }
}

/*
 * Purple Shake
 */
static int Memes_ShakeFire(PlayState* play, Player* link)
{
    if (sMemes.shake)
        return 1;
    if (!Pack_Standing(link) || !Pack_Free(link) || !Wild_Spot(play, &link->actor.world.pos, 220.f, 620.f, &sMemes.shakeTo))
        return 0;
    sMemes.shake = 1;
    sMemes.shakeYaw = Brawl_CamYaw(play) + 0x8000;
    PlaySound(NA_SE_EV_BOTTLE_CAP_OPEN);
    Pack_Note(play, "Ooh, purple!", 0xc880f0ff);
    return 1;
}

static void Memes_Shake(PlayState* play, Player* link)
{
    Input* input;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    Brawl_Stop(play, input);
    Brawl_BlockInput(input);
    if (sMemes.shake < SHAKE_DRINK)
    {
        Brawl_Turn(link, sMemes.shakeYaw);
        if (sMemes.shake % 11 == 9)
            PlaySound(NA_SE_IT_SCOOP_UP_WATER);
    }
    if (sMemes.shake == SHAKE_CUT)
    {
        PlaySound(NA_SE_EN_FANTOM_VOICE);
        link->actor.world.pos = sMemes.shakeTo;
        link->actor.prevPos = sMemes.shakeTo;
        Brawl_Turn(link, (s16)Pack_Rand(0x10000));
        if (gSave.info.playerData.health > ONE_HEART)
            Pack_SetHealth(ONE_HEART);
    }
    if (sMemes.shake == SHAKE_UP)
    {
        Pack_Voice(link, VOICE_GROAN);
        Pack_Note(play, "...what was in that?", 0xc880f0ff);
    }
    if (++sMemes.shake > SHAKE_END)
        sMemes.shake = 0;
}

/* 0 to 1: how flat he lies */
static f32 Memes_Flat(void)
{
    if (sMemes.shake <= SHAKE_CUT)
        return 0.f;
    return sMemes.shake < SHAKE_UP ? 1.f : Wild_Clamp((SHAKE_END - sMemes.shake) / 10.f, 0.f, 1.f);
}

static void Memes_DrawShake(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    if (!sMemes.shake)
        return;
    K3_Begin(play, 0);
    if (sMemes.shake <= SHAKE_CUT)
    {
        if (!sMemes.cupSet)
            return;
        K3_Frame(&f, &sMemes.cup, sMemes.shake > 14 ? -0xa00 : 0, link->actor.shape.rot.y, 0, GROWN ? 1.2f : 0.95f);
        K3_ModelR(K3M_SHAKE_CUP, &f, 0.f, -8.f, 3.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        return;
    }
    /* What is left of it */
    pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x1c00, 38.f, 1.f);
    if (Zany_FlatFrame(play, &f, &pos, sMemes.shakeYaw, 0.6f, 1.15f))
        K3_Model(K3M_PUDDLE, &f, 0xa040d8ff);
    pos.y += 4.f;
    K3_Frame(&f, &pos, 0x4000, link->actor.shape.rot.y + 0x5000, 0, 1.f);
    K3_Model(K3M_SHAKE_CUP, &f, 0);
}

/*
 * Freak Accidents
 */
static void Memes_Accidents(PlayState* play, Player* link)
{
    int kind;

    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    if (sMemes.freakWait)
    {
        sMemes.freakWait--;
        return;
    }
    do
    {
        kind = MIS_SIGN + Pack_Rand(ACCIDENTS);
    }
    while (kind == sMemes.lastFreak);
    sMemes.lastFreak = kind;
    Memes_Freak(play, link, kind);
    /* More and more of them */
    sMemes.freakWait = 3 * FPS - sMemes.freaks * 3;
    if (sMemes.freaks < 9)
        sMemes.freaks++;
}

/*
 * Ghost Pepper Challenge
 */
static const struct
{
    const char* name;
    u32         color;
    u8          time;
}
kPeppers[PEPPERS] = {
    { "SWEET PEPPER", 0xf0c020ff, 44 },
    { "JALAPENO", 0x40a030ff, 38 },
    { "CAYENNE", 0xe83020ff, 33 },
    { "HABANERO", 0xff8010ff, 28 },
    { "SCOTCH BONNET", 0xffb020ff, 24 },
    { "GHOST PEPPER", 0xe8f0ffff, 20 },
    { "DRAGON'S BREATH", 0xa01030ff, 17 },
};
static const u16 kPepperKeys[] = { A_BUTTON, B_BUTTON, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
static const char* const kPepperIcons[] = { ART_A, ART_B, ART_CLEFT, ART_CDOWN, ART_CRIGHT };
#define PEPPER_KEYS     (A_BUTTON | B_BUTTON | L_CBUTTONS | D_CBUTTONS | R_CBUTTONS)

static void Memes_Pepper(PlayState* play, Player* link)
{
    Input* input;
    u16 pressed;
    int n;

    sMemes.heat += ((sMemes.pepperStep == 2 ? sMemes.pepper * 0.14f : sMemes.pepper * 0.09f) - sMemes.heat) * 0.06f;
    if (!gChaosState.ctrl)
        return;
    if (sMemes.pepperTime)
        sMemes.pepperTime--;
    n = sMemes.pepper < PEPPERS ? sMemes.pepper : PEPPERS - 1;
    input = Wild_Input(play);
    switch (sMemes.pepperStep)
    {
    case 0:
        if (sMemes.pepperTime)
            return;
        sMemes.pepperStep = 1;
        sMemes.pepperKey = Pack_Rand(ARRAY_COUNT(kPepperKeys));
        sMemes.pepperTime = sMemes.pepperMost = kPeppers[n].time;
        PlaySound(SFX_TARGET);
        return;
    case 1:
        pressed = input->press.button & PEPPER_KEYS;
        Brawl_Release(input, PEPPER_KEYS);
        if (pressed == kPepperKeys[sMemes.pepperKey])
        {
            sMemes.pepperStep = 2;
            sMemes.pepperTime = FPS;
            sMemes.pepper++;
            PlaySound(NA_SE_EN_DODO_J_EAT);
            PlaySound(SFX_DECIDE);
            Pack_Voice(link, sMemes.pepper > 3 ? VOICE_GROAN : VOICE_SURPRISE);
            return;
        }
        if (!pressed && sMemes.pepperTime)
            return;
        sMemes.pepperStep = 3;
        sMemes.pepperTime = FPS + FPS / 2;
        PlaySound(NA_SE_SY_ERROR);
        Pack_Voice(link, VOICE_FALL);
        if (!Zany_Burn(play, link, HALF_HEART))
            Pack_Hurt(play, link, HALF_HEART, 0);
        return;
    default:
        if (sMemes.pepperStep == 2 && sMemes.pepper > 1 && sMemes.pepperTime > 6)
        {
            /* It shows: a little fire of his own */
            Pack_Particle(&link->actor.focus.pos, &(Vec3f){ Math_SinS(link->actor.shape.rot.y) * 4.f, 0.6f, Math_CosS(link->actor.shape.rot.y) * 4.f }, PART_FLAME, 9 + sMemes.pepper, 0xff9030ff);
            if (sMemes.pepperTime == 16)
                PlaySound(NA_SE_EV_FIRE_PLATE);
        }
        if (sMemes.pepperTime)
            return;
        sMemes.pepperStep = 0;
        sMemes.pepperTime = 14;
        return;
    }
}

static void Memes_PepperDark(Gfx** dl)
{
    if (sMemes.heat > 0.05f)
        Art_Vignette(dl, 0.35f + sMemes.heat * 0.4f, 0xff300000 | (u32)(Wild_Clamp(sMemes.heat, 0.f, 0.9f) * 200.f));
}

static void Memes_DrawPepper(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;
    f32 y;
    int n;

    if (!sMemes.pepperStep)
        return;
    n = sMemes.pepperStep == 2 ? sMemes.pepper - 1 : sMemes.pepper;
    n = n < PEPPERS ? n : PEPPERS - 1;
    k = 1.f;
    y = LOW(118.f);
    if (sMemes.pepperStep == 2)
        /* Down it goes, bite by bite */
        k = Wild_Clamp((sMemes.pepperTime - 6) / 14.f, 0.f, 1.f);
    else if (sMemes.pepperStep == 3)
        y += (30 - sMemes.pepperTime) * (30 - sMemes.pepperTime) * 0.4f;
    if (k < 0.05f)
        return;
    K3_Begin(play, 0);
    Wild_Glass(play, &f, 160.f, y + 4.f, 40.f, 0, 1.5f);
    K3_ModelR(K3M_HOT_PEPPER, &f, 0.f, 0.f, 0.f, 0, (s16)(sMemes.frames * 0x500), (s16)(Math_SinS((s16)(sMemes.frames * 0x900)) * 0x500), k, k, k, kPeppers[n].color);
}

static void Memes_PepperHud(Gfx** dl)
{
    f32 y;
    f32 k;
    int n;

    n = sMemes.pepper < PEPPERS ? sMemes.pepper : PEPPERS - 1;
    if (sMemes.pepperStep == 2)
        n = sMemes.pepper - 1 < PEPPERS ? sMemes.pepper - 1 : PEPPERS - 1;
    if (!sMemes.pepperStep)
        return;
    y = LOW(198.f);
    Art_Text(dl, 160.f - Art_TextWidth(kPeppers[n].name, 13.f) * 0.5f, LOW(198.f) > 170.f ? 94.f : 84.f, kPeppers[n].name, Art_Shade(kPeppers[n].color, 0.25f), 13.f, ART_TITLE);
    if (sMemes.pepperStep != 1)
    {
        Art_Text(dl, 160.f - Art_TextWidth(sMemes.pepperStep == 2 ? "GULP!" : "HOT! HOT! HOT!", 14.f) * 0.5f, y - 7.f, sMemes.pepperStep == 2 ? "GULP!" : "HOT! HOT! HOT!", sMemes.pepperStep == 2 ? 0x80ff80ff : 0xff6030ff, 14.f, ART_TITLE);
        return;
    }
    k = (f32)sMemes.pepperTime / sMemes.pepperMost;
    Art_Glow(dl, 160.f, y, 34.f, 0x00000090);
    Art_Ring(dl, 160.f, y, 13.f + k * 26.f, 3.f, k > 0.35f ? 0xffe060ff : 0xff5030ff);
    Art_Ring(dl, 160.f, y, 13.f, 1.6f, 0xffffffc0);
    Art_Text(dl, 160.f - Art_TextWidth(kPepperIcons[sMemes.pepperKey], 18.f) * 0.5f, y - 9.f, kPepperIcons[sMemes.pepperKey], 0xffffffff, 18.f, 0);
}

/*
 * Do Not Press
 */
static const FolkLook kPressers[3] = {
    { K3M_FOLK_MAN, 0x589840ff, 0x504838ff, FOLK_SKIN },
    { K3M_FOLK_KID, 0x3878d0ff, 0x804830ff, FOLK_SKIN },
    { K3M_FOLK_MAN, 0xc84870ff, 0x303848ff, FOLK_SKIN },
};

static void Memes_Pressed(PlayState* play, Player* link)
{
    sMemes.pressed = FPS;
    sMemes.buttonWait = BUTTON_WAIT;
    PlaySound(NA_SE_EV_FOOT_SWITCH);
    PlaySound(NA_SE_SY_WARNING_COUNT_E);
    Memes_Disaster(play, link);
}

static void Memes_Button(PlayState* play, Player* link)
{
    Presser* p;
    Vec3f mid;
    f32 d;
    int n;

    if (!sMemes.buttonOn)
    {
        if (!gChaosState.ctrl || !Zany_SpotSeen(play, 90.f, 170.f, &sMemes.button))
            return;
        sMemes.buttonOn = 1;
        sMemes.buttonWait = 3 * FPS;
        sMemes.buttonYaw = Wild_Yaw(&sMemes.button, &link->actor.world.pos);
        PlaySound(SFX_BOX);
        Pack_Burst(&sMemes.button, PART_SMOKE, 10, 3.f, 0xe0e0e0c0);
        for (int i = 0; i < PRESSERS; ++i)
        {
            sMemes.pressers[i].on = 0;
            sMemes.pressers[i].time = 2 * FPS + i * 4 * FPS;
        }
        n = 0;
        EACH_ACTOR(a, play, ACTORCAT_NPC)
        {
            if (n < 2 && Pack_Person(a) && Wild_DistXZ(&a->world.pos, &sMemes.button) < 700.f)
            {
                sMemes.people[n].actor = a;
                sMemes.people[n].id = a->id;
                sMemes.people[n++].home = a->world.pos;
            }
        }
        for (; n < 2; ++n)
            sMemes.people[n].actor = NULL;
    }
    if (sMemes.pressed)
        sMemes.pressed--;
    if (!gChaosState.ctrl)
        return;
    if (sMemes.buttonWait)
        sMemes.buttonWait--;
    n = 0;
    /* Enemies */
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        d = Wild_DistXZ(&a->world.pos, &sMemes.button);
        if (!Pack_LiveEnemy(a) || d > 750.f || a->colorFilterTimer)
            continue;
        if (d > 24.f && !sMemes.buttonWait)
        {
            Brawl_StepToward(play, a, &sMemes.button, 4.f);
            a->shape.rot.y = Wild_Yaw(&a->world.pos, &sMemes.button);
        }
        else if (d <= 24.f)
            n = 1;
    }
    /* People */
    for (int i = 0; i < 2; ++i)
    {
        if (!sMemes.people[i].actor)
            continue;
        if (!Brawl_ActorOk(play, sMemes.people[i].actor, ACTORCAT_NPC) || sMemes.people[i].actor->id != sMemes.people[i].id)
        {
            sMemes.people[i].actor = NULL;
            continue;
        }
        d = Wild_DistXZ(&sMemes.people[i].actor->world.pos, &sMemes.button);
        if (d > 28.f && !sMemes.buttonWait)
        {
            Brawl_StepToward(play, sMemes.people[i].actor, &sMemes.button, 3.2f);
            sMemes.people[i].actor->shape.rot.y = Wild_Yaw(&sMemes.people[i].actor->world.pos, &sMemes.button);
        }
        n |= d <= 28.f;
    }
    /* And whoever happens to pass by */
    for (int i = 0; i < PRESSERS; ++i)
    {
        p = &sMemes.pressers[i];
        if (p->time)
            p->time--;
        if (!p->on)
        {
            if (p->time || !Wild_Spot(play, &sMemes.button, 300.f, 480.f, &p->w.pos))
                continue;
            p->on = 1;
            p->look = Pack_Rand(3);
            p->w.yaw = Wild_Yaw(&p->w.pos, &sMemes.button);
            continue;
        }
        if (p->on == 2)
        {
            /* Sent packing */
            p->w.pos.x += p->vel.x;
            p->w.pos.y += p->vel.y;
            p->w.pos.z += p->vel.z;
            p->vel.y -= 1.1f;
            p->w.step += 0x1300;
            if (p->time)
                continue;
            Pack_Burst(&p->w.pos, PART_SMOKE, 6, 3.f, 0xe0e0e0c0);
            p->on = 0;
            p->time = 4 * FPS + Pack_Rand(4 * FPS);
            continue;
        }
        d = Zany_Walk(play, &p->w, &sMemes.button, sMemes.buttonWait && Wild_DistXZ(&p->w.pos, &sMemes.button) < 70.f ? 0.f : 5.2f, 0x700);
        n |= d < 26.f;
        mid = p->w.pos;
        mid.y += 24.f;
        if (Zany_Struck(play, link, &mid, 44.f) || (Pack_Rolling(link) && Wild_DistXZ(&p->w.pos, &link->actor.world.pos) < 28.f))
        {
            p->on = 2;
            p->time = FPS + 6;
            p->vel = Wild_Ahead(&(Vec3f){ 0.f, 0.f, 0.f }, Wild_Yaw(&link->actor.world.pos, &p->w.pos), 9.f, 10.f);
            PlaySound(SFX_STRIKE);
            Pack_Burst(&mid, PART_STAR, 8, 4.f, 0xffe060ff);
        }
    }
    /* He is no better */
    if (gPackEv.ground && Wild_DistXZ(&link->actor.world.pos, &sMemes.button) < 18.f && fabsf(link->actor.world.pos.y - sMemes.button.y) < 20.f)
        n = 1;
    if (n && !sMemes.buttonWait && !sMemes.bad)
        Memes_Pressed(play, link);
}

static void Memes_ButtonEnd(PlayState* play)
{
    for (int i = 0; i < 2; ++i)
    {
        if (play && sMemes.people[i].actor && Brawl_ActorOk(play, sMemes.people[i].actor, ACTORCAT_NPC) && sMemes.people[i].actor->id == sMemes.people[i].id)
            sMemes.people[i].actor->world.pos = sMemes.people[i].home;
        sMemes.people[i].actor = NULL;
    }
    if (sMemes.buttonOn)
        Pack_Burst(&sMemes.button, PART_SMOKE, 10, 3.f, 0xe0e0e0c0);
    sMemes.buttonOn = 0;
}

static void Memes_DrawButton(PlayState* play)
{
    Presser* p;
    MtxF f;
    Vec3f pos;
    f32 k;

    if (!sMemes.buttonOn)
        return;
    K3_Begin(play, 0);
    K3_Frame(&f, &sMemes.button, 0, sMemes.buttonYaw, 0, 1.15f);
    K3_Model(K3M_RED_BUTTON, &f, 0);
    k = sMemes.pressed ? -5.f : 0.f;
    K3_ModelR(K3M_BUTTON_CAP, &f, 0.f, 13.6f + k, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, (sMemes.pressed & 4) ? 0xff9080ff : 0xe02020ff);
    pos = Wild_Ahead(&sMemes.button, sMemes.buttonYaw + 0x4000, 38.f, 6.f);
    K3_Frame(&f, &pos, 0, (s16)(sMemes.buttonYaw - 0x800), 0x180, 1.3f);
    K3_Model(K3M_PRESS_SIGN, &f, 0);
    for (int i = 0; i < PRESSERS; ++i)
    {
        p = &sMemes.pressers[i];
        if (!p->on || Brawl_Outside(play, &p->w.pos, 60.f))
            continue;
        if (p->on == 2)
        {
            K3_Frame(&f, &p->w.pos, p->w.step, p->w.yaw, 0, 1.f);
            Folk_Pose(&f, &kPressers[p->look], 0x2000, -0x7000, -0x7000);
            continue;
        }
        /* Running, one hand out already */
        Zany_WalkerFrame(&f, &p->w, 3.f, 1.f);
        Folk_Pose(&f, &kPressers[p->look], p->w.speed > 0.f ? (s16)(Math_SinS(p->w.step) * 0x2800) : 0, -0x3c00, (s16)(Math_SinS(p->w.step) * 0x2000));
    }
    if (!sMemes.pressed)
        return;
    pos = sMemes.button;
    pos.y += 24.f;
    K3_Begin(play, 1);
    K3_Halo(&pos, 130.f + (sMemes.pressed & 3) * 20.f, 0xff3020a0);
}

static void Memes_ButtonSay(PlayState* play, Gfx** dl)
{
    static const char* const kSay[3] = { "Ooh, a button!", "What does it do?", "Just once!" };
    Vec3f at;

    for (int i = 0; i < PRESSERS; ++i)
    {
        if (sMemes.pressers[i].on != 1 || (sMemes.frames / 50 + i) % 3)
            continue;
        at = sMemes.pressers[i].w.pos;
        at.y += 56.f;
        if (!Brawl_Outside(play, &at, 0.f))
            Folk_Say(play, dl, &at, kSay[i], 0xfffff0f0, 0x302820ff);
    }
}

/*
 * Butterfly Effect
 */
static void Memes_FlyTo(Player* link, int i, f32 r0, f32 r1)
{
    sMemes.flies[i].to = Wild_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), Pack_RandF(r0, r1), Pack_RandF(14.f, 52.f));
}

static void Memes_Butterflies(PlayState* play, Player* link)
{
    Vec3f* p;
    Vec3f mid;
    f32 d;

    if (sMemes.flyWait)
        sMemes.flyWait--;
    mid = link->actor.world.pos;
    mid.y += 26.f;
    for (int i = 0; i < FLIES; ++i)
    {
        p = &sMemes.flies[i].pos;
        if (sMemes.flies[i].gone)
        {
            if (--sMemes.flies[i].gone)
                continue;
            Memes_FlyTo(link, i, 170.f, 240.f);
            *p = sMemes.flies[i].to;
        }
        d = Wild_Dist(p, &sMemes.flies[i].to);
        if (d < 12.f || Wild_DistXZ(p, &link->actor.world.pos) > 330.f || Pack_Rand(70) == 0)
            Memes_FlyTo(link, i, 34.f, 190.f);
        Math_ScaledStepToS(&sMemes.flies[i].yaw, Wild_Yaw(p, &sMemes.flies[i].to), 0x900);
        *p = Wild_Ahead(p, sMemes.flies[i].yaw, 2.1f, Wild_Clamp((sMemes.flies[i].to.y - p->y) * 0.05f, -1.4f, 1.4f) + Math_SinS((s16)(sMemes.frames * 0x1500 + i * 0x1300)) * 1.3f);
        if (!gChaosState.ctrl || sMemes.flyWait || sMemes.bad || !Pack_Free(link))
            continue;
        if (Wild_DistXZ(p, &mid) > 15.f || fabsf(p->y - mid.y) > 30.f)
        {
            if (!Zany_Struck(play, link, p, 26.f))
                continue;
        }
        /* That one mattered */
        Pack_Burst(p, PART_STAR, 12, 4.f, 0xffd060ff);
        PlaySound(NA_SE_EV_BUTTERFRY_TO_FAIRY);
        sMemes.flies[i].gone = 5 * FPS;
        sMemes.flyWait = 3 * FPS;
        Memes_Disaster(play, link);
    }
}

static void Memes_DrawFlies(PlayState* play)
{
    static const u32 kColors[4] = { 0xff9820ff, 0x58b0ffff, 0xffe050ff, 0xf070c0ff };
    MtxF f;
    s16 flap;

    K3_Begin(play, 0);
    for (int i = 0; i < FLIES; ++i)
    {
        if (sMemes.flies[i].gone || Brawl_Outside(play, &sMemes.flies[i].pos, 20.f))
            continue;
        flap = (s16)(0x1800 + Math_SinS((s16)(sMemes.frames * 0x2f00 + i * 0x2700)) * 0x2400);
        K3_Frame(&f, &sMemes.flies[i].pos, 0x400, (s16)(sMemes.flies[i].yaw + 0x8000), 0, 1.15f);
        K3_Model(K3M_BUTTER_BODY, &f, 0);
        K3_ModelR(K3M_BUTTER_WING, &f, 0.f, 0.f, 0.f, 0, 0, flap, 1.f, 1.f, 1.f, kColors[i & 3]);
        K3_ModelR(K3M_BUTTER_WING, &f, 0.f, 0.f, 0.f, 0, 0, (s16)-flap, -1.f, 1.f, 1.f, kColors[i & 3]);
    }
}

/*
 * The hooks
 */
static int Memes_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    if (effect == CHAOS_THIS_IS_FINE || effect == CHAOS_PURPLE_SHAKE)
        return Pack_Standing(link);
    return 1;
}

static void Memes_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_THIS_IS_FINE:
        sMemes.tea = sMemes.cupSet = 0;
        break;
    case CHAOS_FREAK_ACCIDENTS:
        sMemes.freakWait = FPS;
        sMemes.freaks = sMemes.lastFreak = 0;
        break;
    case CHAOS_GHOST_PEPPER:
        sMemes.pepper = sMemes.pepperStep = 0;
        sMemes.pepperTime = 2 * FPS;
        sMemes.heat = 0.f;
        break;
    case CHAOS_DO_NOT_PRESS:
        sMemes.buttonOn = 0;
        break;
    case CHAOS_BUTTERFLY_EFFECT:
        sMemes.flyWait = 3 * FPS;
        for (int i = 0; i < FLIES; ++i)
        {
            Memes_FlyTo(GET_PLAYER(play), i, 60.f, 200.f);
            sMemes.flies[i].pos = sMemes.flies[i].to;
            sMemes.flies[i].gone = 0;
        }
        break;
    }
}

static int Memes_Fire(PlayState* play, Player* link, int effect)
{
    if (effect == CHAOS_PURPLE_SHAKE)
        return Memes_ShakeFire(play, link);
    return -1;
}

static int Memes_Busy(void)
{
    if (sMemes.shake || sMemes.bad)
        return 1;
    for (int i = 0; i < MISHAPS; ++i)
    {
        if (sMemes.mishaps[i].kind)
            return 1;
    }
    return 0;
}

static void Memes_End(PlayState* play, int effect)
{
    if (effect == CHAOS_DO_NOT_PRESS)
        Memes_ButtonEnd(play);
}

static void Memes_NewScene(void)
{
    sMemes.shake = sMemes.bad = sMemes.tea = sMemes.buttonOn = 0;
    for (int i = 0; i < MISHAPS; ++i)
        sMemes.mishaps[i].kind = MIS_NONE;
    for (int i = 0; i < 2; ++i)
        sMemes.people[i].actor = NULL;
    for (int i = 0; i < FLIES; ++i)
        sMemes.flies[i].gone = 1 + i;
}

static void Memes_Update(PlayState* play, Player* link)
{
    sMemes.frames++;
    if (sMemes.struck)
        sMemes.struck--;
    if (Memes_On(CHAOS_THIS_IS_FINE))
        Memes_Fine(play, link);
    if (sMemes.shake)
        Memes_Shake(play, link);
    if (Memes_On(CHAOS_FREAK_ACCIDENTS))
        Memes_Accidents(play, link);
    if (Memes_On(CHAOS_GHOST_PEPPER))
        Memes_Pepper(play, link);
    if (Memes_On(CHAOS_DO_NOT_PRESS))
        Memes_Button(play, link);
    if (Memes_On(CHAOS_BUTTERFLY_EFFECT))
        Memes_Butterflies(play, link);
    if (!gChaosState.ctrl)
        return;
    Memes_BadGoesOn(play, link);
    for (int i = 0; i < MISHAPS; ++i)
    {
        if (sMemes.mishaps[i].kind)
            Memes_MishapUpdate(play, link, &sMemes.mishaps[i]);
    }
}

static void Memes_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (Memes_Sitting())
        Matrix_Translate(0.f, GROWN ? -1000.f : -500.f, 0.f, MTXMODE_APPLY);
    k = Memes_Flat();
    if (k > 0.f)
    {
        Matrix_Translate(0.f, 700.f * k, -1900.f * k, MTXMODE_APPLY);
        Matrix_RotateXS((s16)(0x4000 * k), MTXMODE_APPLY);
    }
}

static void Memes_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    MtxF f;
    f32 up;

    up = 0.f;
    if (Memes_Sitting())
    {
        Wild_SitLimb(limbIndex, rot, 0x4400);
        up = Memes_Sip();
    }
    else if (sMemes.shake && sMemes.shake <= SHAKE_CUT)
        up = Wild_Clamp(sMemes.shake / 12.f, 0.f, 1.f);
    else
        return;
    switch (limbIndex)
    {
    case LIMB_HEAD:
        sMemes.headSet = Pack_HeadFrame(GET_PLAYER(play), &sMemes.head, pos, rot);
        break;
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = 0x700;
        rot->z = (s16)(0x2000 + up * 0x1400);
        break;
    case LIMB_R_FOREARM:
        rot->x = 0;
        rot->y = 0;
        rot->z = (s16)(0x1800 + up * 0x3c00);
        break;
    case LIMB_R_HAND:
        rot->x = rot->y = rot->z = 0;
        K3_LimbFrame(&f, pos, rot);
        sMemes.cup.x = f.xx * 420.f + f.xw;
        sMemes.cup.y = f.yx * 420.f + f.yw;
        sMemes.cup.z = f.zx * 420.f + f.zw;
        sMemes.cupSet = 1;
        break;
    }
}

static void Memes_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Memes_On(CHAOS_THIS_IS_FINE))
        Memes_DrawFine(play, link);
    if (Memes_On(CHAOS_DO_NOT_PRESS))
        Memes_DrawButton(play);
    if (Memes_On(CHAOS_BUTTERFLY_EFFECT))
        Memes_DrawFlies(play);
    Memes_DrawShake(play, link);
    Memes_DrawMishaps(play);
    Memes_DrawTwister(play);
    if (Memes_On(CHAOS_GHOST_PEPPER) && gChaosState.ctrl)
        Memes_DrawPepper(play, link);
}

static void Memes_DrawUnder(PlayState* play, Gfx** dl)
{
    if (Memes_On(CHAOS_THIS_IS_FINE) && sMemes.tea)
    {
        Art_Gradient(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0xff600030, 0xff300050);
        Art_Vignette(dl, 0.7f, 0xc02000b0);
        if (Memes_Sitting() && sMemes.tea > 2 * FPS && sMemes.tea < 5 * FPS && gChaosState.ctrl)
            Folk_Say(play, dl, &(Vec3f){ sMemes.teaPos.x, sMemes.teaPos.y + (GROWN ? 72.f : 58.f), sMemes.teaPos.z }, "This is fine.", 0xfffff0f0, 0x302820ff);
    }
    if (Memes_On(CHAOS_GHOST_PEPPER))
        Memes_PepperDark(dl);
    if (Memes_On(CHAOS_DO_NOT_PRESS) && gChaosState.ctrl)
        Memes_ButtonSay(play, dl);
}

static void Memes_DrawHud(PlayState* play, Gfx** dl)
{
    if (Memes_On(CHAOS_GHOST_PEPPER) && gChaosState.ctrl)
        Memes_PepperHud(dl);
    if (sMemes.shake >= SHAKE_DRINK && sMemes.shake < SHAKE_WAKE)
    {
        Pack_FullScreen(NULL);
        Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0x000000ff);
    }
    else if (sMemes.shake >= SHAKE_WAKE && sMemes.shake < SHAKE_WAKE + 24)
        /* Two slow blinks */
        Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, (u32)(Wild_Clamp(1.f - (sMemes.shake - SHAKE_WAKE) % 12 / 9.f, 0.f, 1.f) * 255.f));
}

const ChaosPart kZanyMemes = {
    .canPick    = Memes_CanPick,
    .start      = Memes_Start,
    .fire       = Memes_Fire,
    .busy       = Memes_Busy,
    .end        = Memes_End,
    .update     = Memes_Update,
    .newScene   = Memes_NewScene,
    .linkMatrix = Memes_LinkMatrix,
    .limb       = Memes_Limb,
    .drawWorld  = Memes_DrawWorld,
    .drawUnder  = Memes_DrawUnder,
    .drawHud    = Memes_DrawHud,
};
