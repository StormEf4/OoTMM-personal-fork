/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): what
 * comes out of the ground. Geysers, Volcano, Sinkholes, Steamroller, Gas Leak,
 * Lit Fuse, Something in the Fog and Ball Pit.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_imp.h"

#define VENTS           9               /* Geysers */
#define VENT_REST       (3 * FPS)
#define VENT_WARN       FPS
#define VENT_BLOW       (FPS + FPS / 2)
#define THROWN          6
#define LAVA            24              /* Volcano */
#define LAVA_EVERY      28
#define LAVA_R          40.f
#define ROCKS           4
#define ROCK_FRAMES     42
#define ROCK_G          0.9f
#define VOLCANO_R       62.f
#define HOLES           7               /* Sinkholes */
#define HOLE_WARN       (2 * FPS)
#define HOLE_OPEN       (9 * FPS)
#define HOLE_R          38.f
#define FALL_FRAMES     18
#define FLAT_FRAMES     (5 * FPS)       /* Steamroller */
#define FLAT_DOWN       (FPS + 8)
#define GAS_FRAMES      (20 * FPS)      /* Gas Leak */
#define GAS_CELL        140.f
#define FUSE_KNOTS      36              /* Lit Fuse */
#define FUSE_STEP       21.f
#define FUSE_FRAMES     (22 * FPS)
#define FUSE_STAMP      7
#define FOG_DEEP        470.f           /* Something in the Fog */
#define FOG_GRABS       (2 * FPS + FPS / 2)
#define FOG_HOLDS       (2 * FPS)
#define PIT_TILE        90.f            /* Ball Pit */
#define PIT_BALLS       14
#define LURKERS         2
#if defined(GAME_OOT)
# define WAIST          (gSave.age == AGE_ADULT ? 36.f : 25.f)
#else
# define WAIST          25.f
#endif

enum { HOLE_NONE, HOLE_CRACKS, HOLE_IS_OPEN, HOLE_CLOSES };

static struct
{
    u16     frames;
    /* Geysers */
    struct
    {
        u8      on;
        u16     t;
        s16     yaw;
        Vec3f   pos;
    }
    vent[VENTS];
    struct
    {
        Actor*  actor;
        u8      cat;
        f32     high;
        f32     speed;
    }
    thrown[THROWN];
    /* Volcano */
    struct
    {
        u8      on;
        u8      burnt;          /* Frames until the lava burns him again */
        u8      count;
        f32     up;             /* How much of it is out of the ground */
        Vec3f   pos;
    }
    volcano;
    struct
    {
        Vec3f   pos;
        s16     yaw;
        f32     size;
    }
    lava[LAVA];
    struct
    {
        u8      on;
        Vec3f   pos;
        Vec3f   vel;
    }
    rock[ROCKS];
    /* Sinkholes */
    struct
    {
        u8      step;
        u16     t;
        f32     size;
        s16     yaw;
        Vec3f   pos;
    }
    hole[HOLES];
    u8      fall;               /* Frames of going down */
    u8      dropped;            /* On his way down from the sky */
    Vec3f   fallTo;
    /* Steamroller */
    ZanyWalker  roller;
    f32     rollerSpeed;
    s16     drum;
    u16     flat;               /* Frames he stays flat */
    /* Gas Leak */
    f32     gas;
    u8      boom;
    u8      clang;              /* Frames until the hammer lands */
    /* Lit Fuse */
    Vec3f   knot[FUSE_KNOTS];
    u8      knots;
    u8      stamped;
    u8      blast;
    f32     burnt;
    /* Something in the Fog */
    Vec3f   fogFrom;
    s16     fogYaw;
    f32     fogWay;
    f32     veil;
    u16     inside;
    u8      held;
    u8      heldYet;
    Vec3f   heldAt;
    /* Ball Pit */
    f32     pit;
    struct
    {
        u8      on;
        u8      color;
        Vec3f   pos;
        Vec3f   vel;
    }
    ball[PIT_BALLS];
    u8      nextBall;
    struct
    {
        u8      wait;
        u8      nice;
        s16     bob;
        Vec3f   pos;
    }
    lurk[LURKERS];
}
sGround;

static int Ground_On(int effect)
{
    return Pack_Running(effect);
}

/* Held out of something solid that stands there */
static void Ground_PushOut(Player* link, const Vec3f* at, f32 r)
{
    f32 d;
    s16 yaw;

    d = Wild_DistXZ(at, &link->actor.world.pos);
    if (d >= r || fabsf(at->y - link->actor.world.pos.y) > 120.f)
        return;
    yaw = d < 1.f ? link->actor.shape.rot.y : Wild_Yaw(at, &link->actor.world.pos);
    Pack_Push(Math_SinS(yaw) * (r - d) * 0.8f, Math_CosS(yaw) * (r - d) * 0.8f);
}

/* Enemies around this place are done for; its pots break */
static void Ground_Clear(PlayState* play, const Vec3f* at, f32 r)
{
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_DistXZ(at, &a->world.pos) < r && fabsf(at->y - a->world.pos.y) < 120.f)
            Brawl_Defeat(play, a, ARROW_PLAIN);
    }
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (Wild_IsPot(a) && Wild_DistXZ(at, &a->world.pos) < r && fabsf(at->y - a->world.pos.y) < 80.f)
            Wild_Hit(play, a);
    }
}

/* A hit that sends him off, away from where it was */
static void Ground_Strike(PlayState* play, Player* link, const Vec3f* from, s16 damage, f32 speed, f32 up)
{
    Pack_Hurt(play, link, damage, 0);
    Pack_Voice(link, VOICE_DAMAGE);
    ChaosBase_Fling(Wild_Yaw(from, &link->actor.world.pos), speed, 10);
    Zany_Launch(link, up);
}

/*
 * Geysers
 */
static void Ground_Throw(Actor* a, int cat, f32 speed)
{
    for (int i = 0; i < THROWN; ++i)
    {
        if (sGround.thrown[i].actor == a)
            return;
    }
    for (int i = 0; i < THROWN; ++i)
    {
        if (sGround.thrown[i].actor)
            continue;
        sGround.thrown[i].actor = a;
        sGround.thrown[i].cat = cat;
        sGround.thrown[i].high = 0.f;
        sGround.thrown[i].speed = speed;
        return;
    }
}

static void Ground_Flying(PlayState* play)
{
    Actor* a;
    f32 floor;

    for (int i = 0; i < THROWN; ++i)
    {
        a = sGround.thrown[i].actor;
        if (!a)
            continue;
        if (!Brawl_ActorOk(play, a, sGround.thrown[i].cat) || (sGround.thrown[i].cat == ACTORCAT_ENEMY && !Pack_LiveEnemy(a)))
        {
            sGround.thrown[i].actor = NULL;
            continue;
        }
        sGround.thrown[i].speed -= 1.1f;
        sGround.thrown[i].high += sGround.thrown[i].speed;
        floor = Brawl_FloorAt(play, &a->world.pos, 20.f);
        if (floor < a->world.pos.y - 900.f)
            floor = a->home.pos.y;
        a->world.pos.y = floor + Wild_Clamp(sGround.thrown[i].high, 0.f, 900.f);
        a->velocity.y = 0.f;
        a->shape.rot.y += 0x1200;
        if (sGround.thrown[i].high > 0.f || sGround.thrown[i].speed > 0.f)
            continue;
        /* And down again, hard */
        Pack_Burst(&a->world.pos, PART_SMOKE, 6, 4.f, 0xd0c0a0b0);
        Wild_Hit(play, a);
        sGround.thrown[i].actor = NULL;
    }
}

static void Ground_Geysers(PlayState* play, Player* link)
{
    __typeof__(&sGround.vent[0]) v;
    Vec3f at;
    int blow;

    for (int i = 0; i < VENTS; ++i)
    {
        v = &sGround.vent[i];
        if (v->on && Wild_DistXZ(&v->pos, &link->actor.world.pos) > 620.f)
            v->on = 0;
        if (!v->on)
        {
            if ((sGround.frames + i * 2) % 8 || !Wild_Spot(play, &link->actor.world.pos, 40.f, 400.f, &v->pos))
                continue;
            for (int j = 0; j < VENTS; ++j)
            {
                if (j != i && sGround.vent[j].on && Wild_DistXZ(&sGround.vent[j].pos, &v->pos) < 95.f)
                    v->pos.y = -32000.f;
            }
            if (v->pos.y < -30000.f)
                continue;
            v->on = 1;
            v->yaw = (s16)Pack_Rand(0x10000);
            v->t = Pack_Rand(VENT_REST);
        }
        v->t++;
        at = v->pos;
        at.y += 12.f;
        if (v->t < VENT_REST)
        {
            /* Somebody on it: it won't wait much longer */
            if (Wild_DistXZ(&v->pos, &link->actor.world.pos) < 26.f && v->t < VENT_REST - 6)
                v->t += 3;
            if (v->t % 14 == 0)
                Pack_Burst(&at, PART_SMOKE, 1, 1.f, 0xf0f8ff90);
            if (v->t >= VENT_REST)
                v->t = VENT_REST;
            continue;
        }
        if (v->t == VENT_REST)
            Zany_SoundAt(play, &v->pos, NA_SE_EV_WATER_BUBBLE);
        if (v->t < VENT_REST + VENT_WARN)
        {
            if (v->t % 3 == 0)
                Pack_Burst(&at, PART_SMOKE, 1, 2.5f, 0xf0f8ffc0);
            continue;
        }
        blow = v->t - VENT_REST - VENT_WARN;
        if (blow == 0)
        {
            Zany_SoundAt(play, &v->pos, NA_SE_EV_VOLCANO);
            Pack_Burst(&at, PART_DROP, 10, 7.f, 0xc8f0ffff);
        }
        if (blow >= VENT_BLOW)
        {
            v->t = Pack_Rand(FPS);
            continue;
        }
        if (blow > VENT_BLOW - 8)
            continue;
        if (Wild_DistXZ(&v->pos, &link->actor.world.pos) < 27.f && link->actor.world.pos.y < v->pos.y + 90.f && link->actor.world.pos.y > v->pos.y - 30.f && link->actor.velocity.y < 10.f && Pack_Free(link))
        {
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_FALL);
            Zany_Launch(link, 23.f);
            PlaySound(NA_SE_EV_JUMP_OUT_WATER);
        }
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_DistXZ(&v->pos, &a->world.pos) < 32.f && fabsf(a->world.pos.y - v->pos.y) < 70.f)
                Ground_Throw(a, ACTORCAT_ENEMY, 19.f);
        }
        EACH_ACTOR(a, play, ACTORCAT_PROP)
        {
            if (Wild_IsPot(a) && a != link->heldActor && Wild_DistXZ(&v->pos, &a->world.pos) < 32.f && fabsf(a->world.pos.y - v->pos.y) < 50.f)
                Ground_Throw(a, ACTORCAT_PROP, 21.f);
        }
    }
    Ground_Flying(play);
}

static void Ground_DrawGeysers(PlayState* play)
{
    __typeof__(&sGround.vent[0]) v;
    MtxF f;
    f32 k;
    f32 wide;
    int blow;

    K3_Begin(play, 0);
    for (int i = 0; i < VENTS; ++i)
    {
        v = &sGround.vent[i];
        if (v->on && !Brawl_Outside(play, &v->pos, 60.f) && Zany_FlatFrame(play, &f, &v->pos, v->yaw, 0.f, 1.f))
            K3_Model(K3M_GEYSER_VENT, &f, 0);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < VENTS; ++i)
    {
        v = &sGround.vent[i];
        blow = v->t - VENT_REST - VENT_WARN;
        if (!v->on || blow < 0 || blow >= VENT_BLOW)
            continue;
        /* Up in a few frames, thinner as it dies down; two columns that turn past each other */
        k = blow < 5 ? (blow + 1) / 5.f : blow > VENT_BLOW - 10 ? (VENT_BLOW - blow) / 10.f : 1.f;
        wide = 0.55f + 0.1f * Math_SinS((s16)(blow * 0x1700));
        K3_Frame(&f, &v->pos, 0, (s16)(blow * 0x700), 0, 1.f);
        K3_ModelR(K3M_STEAM_PLUME, &f, 0.f, 4.f, 0.f, 0, 0, 0, wide, k * 2.1f, wide, 0xd8f0ff00 | (u32)(0xb0 * k));
        K3_ModelR(K3M_STEAM_PLUME, &f, 0.f, 0.f, 0.f, 0, (s16)(-blow * 0x1500), 0, wide * 1.5f, k * 1.8f, wide * 1.5f, 0xffffff00 | (u32)(0x68 * k));
    }
}

/*
 * Volcano
 */
static void Ground_Pour(PlayState* play)
{
    Vec3f best;
    Vec3f p;
    const Vec3f* from;
    s16 yaw;
    f32 y;
    f32 low;
    int n;

    n = sGround.volcano.count;
    if (n >= LAVA)
        return;
    /* The first ones out of the crater all around, then on from one of those: downhill if it can */
    from = n < 5 ? &sGround.volcano.pos : &sGround.lava[Pack_Rand(n)].pos;
    low = 32000.f;
    for (int i = 0; i < 4; ++i)
    {
        yaw = n < 5 ? (s16)(n * 0x3333 + Pack_Rand(0x1000)) : (s16)(Wild_Yaw(&sGround.volcano.pos, from) + Pack_Rand(0x7000) - 0x3800);
        p = Wild_Ahead(from, yaw, n < 5 ? VOLCANO_R + 8.f : LAVA_R * 1.15f, 0.f);
        y = Brawl_FloorAt(play, &p, 30.f);
        if (y < from->y - 90.f || Brawl_Blocked(play, from, &p))
            continue;
        p.y = y;
        for (int j = 0; j < n; ++j)
        {
            if (Wild_DistXZ(&sGround.lava[j].pos, &p) < LAVA_R * 0.7f)
                y = 32000.f;
        }
        if (y < low)
        {
            low = y;
            best = p;
        }
    }
    if (low > 30000.f)
        return;
    sGround.lava[n].pos = best;
    sGround.lava[n].size = 0.1f;
    sGround.lava[n].yaw = (s16)Pack_Rand(0x10000);
    sGround.volcano.count++;
}

static void Ground_Volcano(PlayState* play, Player* link)
{
    __typeof__(&sGround.volcano) v;
    Vec3f top;
    Vec3f to;
    f32 t;
    int i;

    v = &sGround.volcano;
    if (v->on && Wild_DistXZ(&v->pos, &link->actor.world.pos) > 1100.f)
        v->on = 0;
    if (!v->on)
    {
        if (!Pack_Standing(link) || !Zany_SpotSeen(play, 170.f, 270.f, &v->pos))
            return;
        memset(sGround.rock, 0, sizeof(sGround.rock));
        v->on = 1;
        v->up = 0.f;
        v->count = 0;
        PlaySound(NA_SE_EV_STONE_GROW_UP);
    }
    if (v->burnt)
        v->burnt--;
    top = v->pos;
    top.y += 100.f * v->up;
    if (v->up < 1.f)
    {
        v->up += 0.018f;
        Brawl_Quake(play, 3, 3);
        if (sGround.frames % 4 == 0)
        {
            to = Wild_Ahead(&v->pos, (s16)Pack_Rand(0x10000), VOLCANO_R * 0.9f, 6.f);
            Pack_Burst(&to, PART_SMOKE, 2, 3.f, 0x907860d0);
        }
        if (v->up >= 1.f)
        {
            v->up = 1.f;
            PlaySound(SFX_EXPLOSION);
            Pack_Burst(&top, PART_FLAME, 16, 8.f, 0xff8020ff);
        }
    }
    else
    {
        if (sGround.frames % 5 == 0)
            Pack_Burst(&top, PART_SMOKE, 1, 2.f, 0x605850c0);
        if (sGround.frames % LAVA_EVERY == 0)
            Ground_Pour(play);
        for (i = 0; i < ROCKS; ++i)
        {
            if (sGround.rock[i].on || sGround.frames % 23 || !gChaosState.ctrl)
                continue;
            /* One more at him, more or less */
            to = Wild_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), Pack_RandF(0.f, 110.f), 0.f);
            sGround.rock[i].on = 1;
            sGround.rock[i].pos = top;
            sGround.rock[i].vel.x = (to.x - top.x) / ROCK_FRAMES;
            sGround.rock[i].vel.y = (to.y - top.y) / ROCK_FRAMES + ROCK_G * ROCK_FRAMES * 0.5f;
            sGround.rock[i].vel.z = (to.z - top.z) / ROCK_FRAMES;
            Pack_Burst(&top, PART_FLAME, 7, 6.f, 0xff9030ff);
            Zany_SoundAt(play, &v->pos, NA_SE_IT_BOMB_UNEXPLOSION);
            Zany_SoundAt(play, &v->pos, NA_SE_EV_STONE_LAUNCH);
            break;
        }
    }
    for (i = 0; i < ROCKS; ++i)
    {
        if (!sGround.rock[i].on)
            continue;
        to = sGround.rock[i].pos;
        sGround.rock[i].vel.y -= ROCK_G;
        to.x += sGround.rock[i].vel.x;
        to.y += sGround.rock[i].vel.y;
        to.z += sGround.rock[i].vel.z;
        sGround.rock[i].pos = to;
        if (sGround.frames & 1)
            Pack_Burst(&to, PART_FLAME, 1, 1.f, 0xff7020ff);
        t = Brawl_FloorAt(play, &to, 60.f);
        if (sGround.rock[i].vel.y > 0.f || to.y > t + 8.f)
            continue;
        sGround.rock[i].on = 0;
        Pack_Burst(&to, PART_FLAME, 12, 5.f, 0xff8020ff);
        Pack_Burst(&to, PART_SMOKE, 6, 4.f, 0x706050c0);
        Zany_SoundAt(play, &to, NA_SE_EV_ROCK_BROKEN);
        if (Wild_Dist(&to, &link->actor.world.pos) < 40.f)
            Ground_Strike(play, link, &to, HALF_HEART, 9.f, 6.f);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_Dist(&to, &a->world.pos) < 46.f)
                Wild_Hit(play, a);
        }
    }
    /* The lava: over the ground, slowly, and hot */
    for (i = 0; i < v->count; ++i)
    {
        if (sGround.lava[i].size < 1.f)
            sGround.lava[i].size += 0.02f;
        if (v->burnt || !gPackEv.ground || Wild_DistXZ(&sGround.lava[i].pos, &link->actor.world.pos) > LAVA_R * 0.82f * sGround.lava[i].size || fabsf(sGround.lava[i].pos.y - link->actor.world.pos.y) > 40.f)
            continue;
        v->burnt = 14;
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        Pack_Voice(link, VOICE_DAMAGE);
        PlaySound(SFX_IGNITE);
        Zany_Launch(link, 8.f);
        Pack_Burst(&link->bodyPartsPos[BP_L_FOOT], PART_FLAME, 10, 3.f, 0xff9030ff);
    }
    if (v->count && sGround.frames % 24 == 0)
    {
        i = Pack_Rand(v->count);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_DistXZ(&sGround.lava[i].pos, &a->world.pos) < LAVA_R)
                Wild_Hit(play, a);
        }
    }
    Ground_PushOut(link, &v->pos, VOLCANO_R * v->up);
}

static void Ground_DrawVolcano(PlayState* play)
{
    __typeof__(&sGround.volcano) v;
    Vec3f pos;
    MtxF f;
    f32 k;

    v = &sGround.volcano;
    if (!v->on)
        return;
    K3_Begin(play, 0);
    pos = v->pos;
    pos.y -= (1.f - v->up) * 104.f;
    if (v->up < 1.f)
        pos.x += (sGround.frames & 1) ? 1.2f : -1.2f;
    K3_Frame(&f, &pos, 0, 0, 0, 1.f);
    K3_Model(K3M_VOLCANO, &f, 0);
    for (int i = 0; i < v->count; ++i)
    {
        k = sGround.lava[i].size;
        if (Brawl_Outside(play, &sGround.lava[i].pos, 60.f) || !Zany_FlatFrame(play, &f, &sGround.lava[i].pos, sGround.lava[i].yaw, 0.8f + (i % 5) * 0.35f, k * LAVA_R / 40.f * (1.f + 0.02f * Math_SinS((s16)(sGround.frames * 0x500 + i * 0x2300)))))
            continue;
        K3_Model(K3M_LAVA_POOL, &f, 0);
    }
    for (int i = 0; i < ROCKS; ++i)
    {
        if (!sGround.rock[i].on)
            continue;
        K3_Frame(&f, &sGround.rock[i].pos, (s16)(sGround.frames * 0x1100), (s16)(sGround.frames * 0x700 + i * 0x4000), 0, 1.1f);
        K3_Model(K3M_LAVA_ROCK, &f, 0);
    }
    K3_Begin(play, 1);
    if (v->up >= 1.f)
    {
        pos.y += 96.f;
        K3_Halo(&pos, 120.f + Math_SinS((s16)(sGround.frames * 0x900)) * 14.f, 0xff701080);
    }
    for (int i = 0; i < ROCKS; ++i)
    {
        if (!sGround.rock[i].on)
            continue;
        K3_Halo(&sGround.rock[i].pos, 60.f, 0xff802090);
        pos = sGround.rock[i].pos;
        pos.y = Brawl_FloorAt(play, &pos, 60.f);
        Zany_Shadow(&pos, 30.f, 0x90);
    }
}

/*
 * Sinkholes
 */
static void Ground_FallIn(PlayState* play, Player* link)
{
    static const f32 kHigh[] = { 420.f, 260.f, 130.f, 50.f };
    Vec3f to;
    Vec3f up;

    sGround.fall++;
    Brawl_BlockInput(Wild_Input(play));
    LINK_SPEED(link) = 0.f;
    Pack_Push((sGround.fallTo.x - link->actor.world.pos.x) * 0.3f, (sGround.fallTo.z - link->actor.world.pos.z) * 0.3f);
    if (sGround.fall < FALL_FRAMES)
        return;
    /* Gone. And back, out of the sky, a little way off */
    sGround.fall = 0;
    sGround.dropped = 1;
    if (!Wild_Spot(play, &sGround.fallTo, 70.f, 140.f, &to))
        to = sGround.fallTo;
    for (int i = 0; i < 4; ++i)
    {
        up = to;
        up.y += kHigh[i];
        if (!Brawl_Blocked(play, &to, &up))
            break;
    }
    link->actor.world.pos = up;
    link->actor.velocity.y = 0.f;
    ChaosBase_SafeFall();
    Pack_Hurt(play, link, ONE_HEART, 0);
    Pack_Voice(link, VOICE_FALL);
    PlaySound(NA_SE_EV_BUTTERFRY_TO_FAIRY);
    Pack_Burst(&up, PART_SMOKE, 10, 5.f, 0xf0f4ffd0);
}

static void Ground_Holes(PlayState* play, Player* link)
{
    __typeof__(&sGround.hole[0]) h;
    f32 d;

    if (sGround.dropped)
    {
        ChaosBase_SafeFall();
        if (gPackEv.ground)
        {
            sGround.dropped = 0;
            Pack_Trip(play, link);
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 10, 5.f, 0xc8b8a0b0);
            PlaySound(SFX_THUD);
        }
    }
    if (sGround.fall)
        Ground_FallIn(play, link);
    for (int i = 0; i < HOLES; ++i)
    {
        h = &sGround.hole[i];
        h->t++;
        d = Wild_DistXZ(&h->pos, &link->actor.world.pos);
        if (h->step && d > 640.f)
            h->step = HOLE_NONE;
        switch (h->step)
        {
        case HOLE_NONE:
            if ((sGround.frames + i * 9) % 30 || !gChaosState.ctrl || !gPackEv.ground)
                break;
            if (i % 3 == 0)
                h->pos = link->actor.world.pos;     /* Right under him */
            else if (!Wild_Spot(play, &link->actor.world.pos, 50.f, 320.f, &h->pos))
                break;
            for (int j = 0; j < HOLES; ++j)
            {
                if (j != i && sGround.hole[j].step && Wild_DistXZ(&sGround.hole[j].pos, &h->pos) < HOLE_R * 2.4f)
                    d = -1.f;
            }
            if (d < 0.f)
                break;
            h->step = HOLE_CRACKS;
            h->t = 0;
            h->size = Pack_RandF(0.85f, 1.25f);
            h->yaw = (s16)Pack_Rand(0x10000);
            Zany_SoundAt(play, &h->pos, NA_SE_EV_BLOCK_SHAKE);
            break;
        case HOLE_CRACKS:
            if (h->t % 5 == 0)
            {
                Vec3f at = Wild_Ahead(&h->pos, (s16)Pack_Rand(0x10000), HOLE_R * h->size * 0.7f, 2.f);

                Pack_Burst(&at, PART_SMOKE, 1, 1.5f, 0xb8a080b0);
            }
            if (h->t < HOLE_WARN)
                break;
            h->step = HOLE_IS_OPEN;
            h->t = 0;
            Pack_Burst(&h->pos, PART_SMOKE, 12, 4.f, 0xa08868d0);
            Zany_SoundAt(play, &h->pos, NA_SE_EV_ROCK_BROKEN);
            Ground_Clear(play, &h->pos, HOLE_R * h->size);
            break;
        case HOLE_IS_OPEN:
            if (h->t > HOLE_OPEN)
            {
                h->step = HOLE_CLOSES;
                h->t = 0;
            }
            if (!sGround.fall && !sGround.dropped && gPackEv.ground && gChaosState.ctrl && d < HOLE_R * h->size * 0.78f && fabsf(link->actor.world.pos.y - h->pos.y) < 30.f && Pack_Free(link))
            {
                sGround.fall = 1;
                sGround.fallTo = h->pos;
                Pack_Voice(link, VOICE_SURPRISE);
                PlaySound(NA_SE_EV_DROP_FALL);
            }
            if (h->t % 20 == i)
                Ground_Clear(play, &h->pos, HOLE_R * h->size * 0.8f);
            break;
        case HOLE_CLOSES:
            if (h->t > 14 && !sGround.fall)
                h->step = HOLE_NONE;
            break;
        }
    }
}

static void Ground_DrawHoles(PlayState* play)
{
    __typeof__(&sGround.hole[0]) h;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < HOLES; ++i)
    {
        h = &sGround.hole[i];
        if (!h->step || Brawl_Outside(play, &h->pos, 70.f))
            continue;
        k = h->step == HOLE_CRACKS ? Wild_Clamp(h->t / 26.f, 0.2f, 1.f) : h->step == HOLE_CLOSES ? 1.f - h->t / 16.f : Wild_Clamp(0.4f + h->t * 0.12f, 0.f, 1.f);
        if (k > 0.05f && Zany_FlatFrame(play, &f, &h->pos, h->yaw, 0.7f, h->size * k * HOLE_R / 40.f))
            K3_Model(h->step == HOLE_CRACKS ? K3M_HOLE_CRACKS : K3M_SINK_HOLE, &f, 0);
    }
}

/*
 * Steamroller
 */
static void Ground_Roller(PlayState* play, Player* link)
{
    Vec3f stack;
    Vec3f front;
    f32 d;

    if (sGround.flat)
    {
        sGround.flat--;
        if (sGround.flat > FLAT_FRAMES - FLAT_DOWN)
            Brawl_BlockInput(Wild_Input(play));
        else
        {
            /* Up again, but thin as paper: a light step, a slow fall */
            Brawl_Release(Wild_Input(play), B_BUTTON | A_BUTTON);
            if (link->actor.velocity.y < -2.5f)
                link->actor.velocity.y = -2.5f;
        }
        if (sGround.flat == FLAT_FRAMES - FLAT_DOWN)
            PlaySound(NA_SE_EV_FLUTTER_FLAG);
        if (!sGround.flat)
        {
            PlaySound(SFX_POP);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 6, 4.f, 0xffffffd0);
        }
    }
    if (!Ground_On(CHAOS_STEAMROLLER))
        return;
    d = Wild_DistXZ(&sGround.roller.pos, &link->actor.world.pos);
    if (d > 900.f || fabsf(sGround.roller.pos.y - link->actor.world.pos.y) > 260.f)
    {
        if (!Zany_SpotSeen(play, 300.f, 460.f, &sGround.roller.pos))
            return;
        sGround.roller.yaw = Wild_Yaw(&sGround.roller.pos, &link->actor.world.pos);
        PlaySound(NA_SE_EV_METALDOOR_OPEN);
        d = 300.f;
    }
    if (!gChaosState.ctrl)
        return;
    if (sGround.rollerSpeed < 5.f)
        sGround.rollerSpeed += 0.012f;
    Zany_Walk(play, &sGround.roller, &link->actor.world.pos, d > 24.f ? sGround.rollerSpeed : 0.f, 0x1c0);
    sGround.drum += (s16)(sGround.roller.speed * 460.f);
    Zany_SoundAt(play, &sGround.roller.pos, SFX_LOOP(NA_SE_EV_ROLL_STAND));
    if (sGround.frames % 22 == 0)
    {
        stack = Wild_Ahead(&sGround.roller.pos, sGround.roller.yaw, 4.f, 92.f);
        Pack_Burst(&stack, PART_SMOKE, 3, 2.f, 0x505050d0);
        Zany_SoundAt(play, &stack, NA_SE_EV_STONE_ROLLING);
    }
    front = Wild_Ahead(&sGround.roller.pos, sGround.roller.yaw, 34.f, 0.f);
    if (sGround.frames % 6 == 0)
        Ground_Clear(play, &front, 34.f);
    if (!sGround.flat && (Wild_DistXZ(&front, &link->actor.world.pos) < 31.f || d < 26.f) && fabsf(link->actor.world.pos.y - front.y) < 34.f)
    {
        sGround.flat = FLAT_FRAMES;
        Pack_Hurt(play, link, HALF_HEART, 0);
        Pack_Voice(link, VOICE_GROAN);
        PlaySound(NA_SE_EV_STONEDOOR_STOP);
        LINK_SPEED(link) = 0.f;
        /* It goes on over him, and has to turn around */
        sGround.rollerSpeed = 3.4f;
    }
}

static void Ground_DrawRoller(PlayState* play)
{
    Vec3f pos;
    MtxF f;
    MtxF sub;
    s16 shake;

    pos = sGround.roller.pos;
    if (Brawl_Outside(play, &pos, 120.f))
        return;
    shake = (s16)(Math_SinS((s16)(sGround.frames * 0x3000)) * 0x60);
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, 0, sGround.roller.yaw, shake, 1.f);
    K3_Model(K3M_ROLLER_BODY, &f, 0);
    K3_ModelR(K3M_ROLLER_DRUM, &f, 0.f, 24.f, 38.f, sGround.drum, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_ROLLER_WHEEL, &f, 27.f, 20.f, -26.f, sGround.drum, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_ROLLER_WHEEL, &f, -27.f, 20.f, -26.f, sGround.drum, 0, 0, -1.f, 1.f, 1.f, 0);
    /* Who drives it, both hands on the wheel */
    Zany_Sub(&sub, &f, 0.f, 45.f, -20.f, 0, (s16)(Math_SinS((s16)(sGround.frames * 0x700)) * 0x900), 0, 1.35f);
    Imp_Pose(&sub, -0x3400, -0x4c00, -0x4c00, kImpColors[1], 0);
    K3_Begin(play, 1);
    Zany_Shadow(&pos, 86.f, 0x90);
}

/*
 * Gas Leak
 */
static int Ground_IsFire(const Actor* a)
{
#if defined(GAME_OOT)
    if (a->id == ACTOR_MAGIC_FIRE)
        return 1;
#endif
    return a->id == ACTOR_EN_ARROW && a->params == ARROW_FIRE;
}

/* A spark somewhere in it: a lit bomb, fire, steel on stone */
static int Ground_Spark(PlayState* play, Player* link, Vec3f* at)
{
    EACH_ACTOR(a, play, ACTORCAT_EXPLOSIVE)
    {
        if (a->id != ACTOR_EN_BOM && a->id != ACTOR_EN_BOM_CHU)
            continue;
        *at = a->world.pos;
        return 1;
    }
    EACH_ACTOR(a, play, ACTORCAT_ITEMACTION)
    {
        if (!Ground_IsFire(a))
            continue;
        *at = a->world.pos;
        return 1;
    }
    if (link->meleeWeaponState > 0 && Brawl_Blocked(play, &link->bodyPartsPos[BP_WAIST], &link->meleeWeaponInfo[0].tip))
    {
        *at = link->meleeWeaponInfo[0].tip;
        Brawl_HitMark(play, HITMARK_METAL, at);
        return 1;
    }
    if (gPackEv.hammer)
        sGround.clang = 12;
    if (sGround.clang && !--sGround.clang)
    {
        *at = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 40.f, 0.f);
        return 1;
    }
    return 0;
}

static void Ground_Gas(PlayState* play, Player* link)
{
    Vec3f at;
    f32 strong;

    if (sGround.boom)
    {
        /* All of it, one cloud after the other */
        sGround.boom--;
        at = Wild_Ahead(&link->actor.world.pos, (s16)(sGround.boom * 0x2b00), 60.f + sGround.boom * 22.f, 20.f);
        Pack_Blast(play, &at);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    if (sGround.gas < 1.f)
        sGround.gas += 1.f / GAS_FRAMES;
    if (sGround.frames % 30 == 0)
        Zany_SoundAt(play, &link->actor.world.pos, NA_SE_EV_PASS_AIR);
    if (sGround.gas > 0.6f && sGround.frames % (5 * FPS) == 0)
        Pack_Voice(link, VOICE_SNEEZE);
    if (sGround.gas < 0.12f || !Ground_Spark(play, link, &at))
        return;
    strong = sGround.gas;
    sGround.gas = 0.f;
    sGround.boom = 12;
    ChaosBase_Flash(5);
    Brawl_Quake(play, 12, 20);
    Pack_Blast(play, &at);
    PlaySound(NA_SE_EV_EXPLOSION);
    Ground_Strike(play, link, &at, (s16)(ONE_HEART * (0.5f + strong * 2.f)), 10.f + strong * 9.f, 7.f + strong * 7.f);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_FLAME, 18, 9.f, 0xa0ff40ff);
    if (strong > 0.35f)
        Ground_Clear(play, &link->actor.world.pos, 180.f + strong * 240.f);
}

static void Ground_DrawGas(PlayState* play, Player* link)
{
    Vec3f pos;
    u32 h;
    f32 k;
    int gx;
    int gz;

    if (sGround.gas < 0.03f)
        return;
    gx = Wild_Cell(link->actor.world.pos.x, GAS_CELL);
    gz = Wild_Cell(link->actor.world.pos.z, GAS_CELL);
    K3_Begin(play, 1);
    for (int i = -2; i <= 2; ++i)
    {
        for (int j = -2; j <= 2; ++j)
        {
            /* Each patch of ground has its cloud: low, slowly rolling, thicker with time */
            h = Wild_Hash(gx + i, gz + j, 990);
            k = Wild_Clamp(sGround.gas * 2.2f - (h & 0xff) / 256.f, 0.f, 1.f);
            if (k <= 0.f)
                continue;
            pos.x = (gx + i + 0.5f) * GAS_CELL + Math_SinS((s16)(sGround.frames * 0xb0 + h)) * 40.f;
            pos.z = (gz + j + 0.5f) * GAS_CELL + Math_CosS((s16)(sGround.frames * 0x90 + (h >> 4))) * 40.f;
            pos.y = link->actor.world.pos.y + 24.f + ((h >> 8) & 0x1f) + sGround.gas * 18.f;
            if (Brawl_Outside(play, &pos, 120.f))
                continue;
            K3_LowHalo(&pos, 170.f + ((h >> 12) & 0x3f) + sGround.gas * 60.f, 0x70d83000 | (u32)(k * 0x88));
        }
    }
}

/*
 * Lit Fuse
 */
static int Ground_LayFuse(PlayState* play, Player* link)
{
    Vec3f p;
    s16 yaw;
    f32 y;
    int n;

    if (!Zany_SpotSeen(play, 90.f, 190.f, &sGround.knot[0]))
        return 0;
    yaw = (s16)Pack_Rand(0x10000);
    n = 1;
    for (int tries = 0; n < FUSE_KNOTS && tries < 160; ++tries)
    {
        yaw += (s16)(Pack_Rand(0x2400) - 0x1200);
        p = Wild_Ahead(&sGround.knot[n - 1], yaw, FUSE_STEP, 0.f);
        y = Brawl_FloorAt(play, &p, 30.f);
        /* Never out of his sight, never through a wall */
        if (fabsf(y - sGround.knot[n - 1].y) > 24.f || Wild_DistXZ(&p, &link->actor.world.pos) > 330.f || Brawl_Blocked(play, &sGround.knot[n - 1], &p))
        {
            yaw += 0x2f00;
            continue;
        }
        p.y = y;
        sGround.knot[n++] = p;
    }
    sGround.knots = n;
    sGround.burnt = 0.f;
    sGround.stamped = sGround.blast = 0;
    return n > 8;
}

static Vec3f Ground_Flame(void)
{
    Vec3f p;
    f32 at;
    int i;

    at = Wild_Clamp((sGround.knots - 1) * (1.f - sGround.burnt), 0.f, sGround.knots - 1.01f);
    i = (int)at;
    at -= i;
    p.x = sGround.knot[i].x + (sGround.knot[i + 1].x - sGround.knot[i].x) * at;
    p.y = sGround.knot[i].y + (sGround.knot[i + 1].y - sGround.knot[i].y) * at;
    p.z = sGround.knot[i].z + (sGround.knot[i + 1].z - sGround.knot[i].z) * at;
    return p;
}

static void Ground_Fuse(PlayState* play, Player* link)
{
    Vec3f at;
    f32 d;

    if (!sGround.knots)
    {
        if (Pack_Standing(link) && sGround.frames % 5 == 0 && !Ground_LayFuse(play, link))
            sGround.knots = 0;
        return;
    }
    if (sGround.blast)
    {
        /* Keg after keg */
        sGround.blast--;
        at = Wild_Ahead(&sGround.knot[0], (s16)(sGround.blast * 0x3700), 20.f + sGround.blast * 7.f, 20.f);
        Pack_Blast(play, &at);
        if (!sGround.blast)
            Pack_End(CHAOS_LIT_FUSE);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    sGround.burnt += 1.f / FUSE_FRAMES;
    at = Ground_Flame();
    if (sGround.frames & 1)
        Pack_Burst(&at, PART_STAR, 1, 3.f, 0xffd040ff);
    Zany_SoundAt(play, &at, SFX_FUSE);
    if (gPackEv.ground && Wild_DistXZ(&at, &link->actor.world.pos) < 16.f)
    {
        /* Out with it: a few steps on it do */
        if (++sGround.stamped % 3 == 1)
        {
            PlaySound(NA_SE_PL_WALK_DIRT);
            Pack_Burst(&at, PART_SMOKE, 3, 2.f, 0xd0d0d0c0);
        }
        if (sGround.stamped >= FUSE_STAMP)
        {
            PlaySound(NA_SE_EV_BURN_OUT);
            Pack_Burst(&at, PART_SMOKE, 10, 3.f, 0xe0e0e0d0);
            Brawl_Banner("PHEW! JUST IN TIME!", 0x70ff90ff, 50);
            Pack_End(CHAOS_LIT_FUSE);
        }
        return;
    }
    if (sGround.burnt < 0.985f)
        return;
    sGround.blast = 9;
    at = sGround.knot[0];
    Brawl_Quake(play, 14, 26);
    ChaosBase_Flash(4);
    PlaySound(NA_SE_EV_EXPLOSION);
    Ground_Clear(play, &at, 260.f);
    d = Wild_Dist(&at, &link->actor.world.pos);
    if (d < 270.f)
        Ground_Strike(play, link, &at, d < 110.f ? 2 * ONE_HEART : ONE_HEART, 19.f - d * 0.03f, 13.f - d * 0.02f);
}

static void Ground_DrawFuse(PlayState* play)
{
    static const s8 kKegs[6][3] = { { -21, 0, -12 }, { 21, 0, -12 }, { 0, 0, 22 }, { -11, 34, 4 }, { 11, 34, -7 }, { 0, 66, -2 } };
    Vec3f a;
    Vec3f b;
    MtxF f;
    int lit;

    if (!sGround.knots)
        return;
    K3_Begin(play, 0);
    lit = (int)((sGround.knots - 1) * (1.f - sGround.burnt));
    for (int i = 0; i + 1 < sGround.knots; ++i)
    {
        a = sGround.knot[i];
        b = i == lit ? Ground_Flame() : sGround.knot[i + 1];
        if (Brawl_Outside(play, &a, 40.f))
            continue;
        a.y += i <= lit ? 1.8f : 0.4f;
        b.y += i <= lit ? 1.8f : 0.4f;
        K3_Beam(&a, &b, i <= lit ? 3.4f : 1.8f, i <= lit ? (i & 1 ? 0xc8a868ff : 0xb08c50ff) : 0x18140fff);
    }
    if (sGround.blast > 6 || !sGround.blast)
    {
        K3_Frame(&f, &sGround.knot[0], 0, 0x1200, 0, 1.f);
        for (int i = 0; i < 6; ++i)
            K3_ModelR(K3M_POWDER_KEG, &f, kKegs[i][0], kKegs[i][1], kKegs[i][2], 0, (s16)(i * 0x2700), 0, 1.f, 1.f, 1.f, 0);
    }
    if (sGround.blast)
        return;
    a = Ground_Flame();
    a.y += 5.f;
    K3_Begin(play, 1);
    K3_LowHalo(&a, 60.f + (sGround.frames & 3) * 9.f, 0xffa030c0);
    K3_Halo(&a, 26.f, 0xfffff0ff);
    Zany_Shadow(&sGround.knot[0], 100.f, 0x70);
}

/*
 * Something in the Fog
 */
static void Ground_FogStart(PlayState* play, Player* link)
{
    /* From somewhere ahead, toward him */
    sGround.fogYaw = (s16)(Brawl_CamYaw(play) + 0x8000 + Pack_Rand(0x6000) - 0x3000);
    sGround.fogFrom = Wild_Ahead(&link->actor.world.pos, (s16)(sGround.fogYaw + 0x8000), 430.f, 0.f);
    sGround.fogWay = 0.f;
    sGround.inside = sGround.held = 0;
}

/* How deep in the fog: under 0 before it, over FOG_DEEP behind it */
static f32 Ground_FogDepth(const Vec3f* p)
{
    return sGround.fogWay - (p->x - sGround.fogFrom.x) * Math_SinS(sGround.fogYaw) - (p->z - sGround.fogFrom.z) * Math_CosS(sGround.fogYaw);
}

static void Ground_Fog(PlayState* play, Player* link)
{
    Vec3f to;
    f32 depth;
    int in;

    depth = Ground_FogDepth(&link->actor.world.pos);
    in = depth > 24.f && depth < FOG_DEEP;
    sGround.veil += ((in ? sGround.held ? 0.5f : 1.f : 0.f) - sGround.veil) * 0.12f;
    if (gChaosState.ctrl && !sGround.held)
        sGround.fogWay += 2.3f;
    if (!sGround.held && (depth > FOG_DEEP + 260.f || depth < -900.f))
        Ground_FogStart(play, link);
    if (sGround.held)
    {
        /* Up in its claw, then out where the fog ends */
        sGround.held++;
        Wild_Safe(link);
        to = sGround.heldAt;
        to.y += Wild_Clamp((sGround.held - 8) * 6.f, 0.f, 84.f);
        if (sGround.held > 18)
        {
            to.x += Math_SinS((s16)(sGround.held * 0x2c00)) * 9.f;
            to.z += Math_CosS((s16)(sGround.held * 0x2400)) * 9.f;
        }
        Zany_Carry(play, link, &to);
        if (sGround.held % 11 == 0)
            Pack_Voice(link, VOICE_DAMAGE);
        if (sGround.held < FOG_HOLDS)
            return;
        sGround.held = 0;
        sGround.inside = 0;
        sGround.heldYet = 1;
        ChaosBase_Fling(sGround.fogYaw, 23.f, 17);
        Zany_Launch(link, 9.f);
        Pack_Hurt(play, link, HALF_HEART, 0);
        Pack_Voice(link, VOICE_FALL);
        PlaySound(NA_SE_EV_HEAVY_THROW);
        /* It draws back a little from where he lands */
        sGround.fogWay -= 90.f;
        return;
    }
    if (!in || !gChaosState.ctrl)
    {
        if (sGround.inside)
            sGround.inside--;
        return;
    }
    sGround.inside++;
    if (sGround.inside == FPS / 2)
        PlaySound(NA_SE_EN_FANTOM_VOICE);
    if (sGround.inside % 16 == 15)
    {
        /* Steps, closer each time */
        Brawl_Quake(play, 1 + sGround.inside / 16, 6);
        PlaySound(NA_SE_EN_VALVAISA_LAND);
    }
    if (sGround.inside >= FOG_GRABS && Pack_Free(link))
    {
        sGround.held = 1;
        sGround.heldAt = link->actor.world.pos;
        PlaySound(NA_SE_EN_LAST_DAMAGE);
        Pack_Voice(link, VOICE_SURPRISE);
    }
}

static void Ground_DrawFog(PlayState* play, Player* link)
{
    static const s16 kRows[3][3] = { { 20, 46, 0x90 }, { 60, 128, 0x78 }, { 210, 70, 0x90 } };
    Vec3f pos;
    MtxF f;
    f32 side;
    f32 way;
    int at;

    if (sGround.held)
    {
        K3_Begin(play, 0);
        pos = link->actor.world.pos;
        pos.y += 22.f;
        way = Wild_Clamp((8 - sGround.held) * 30.f, 0.f, 240.f);
        pos.y += way;
        K3_Frame(&f, &pos, 0, (s16)(sGround.fogYaw + 0x8000), 0, 1.f);
        K3_Model(sGround.held < 8 ? K3M_FOG_CLAW_OPEN : K3M_FOG_CLAW, &f, 0);
    }
    if (sGround.veil > 0.9f)
        return;     /* Nothing but fog all around: the veil is all there is to see */
    K3_Begin(play, 1);
    side = (link->actor.world.pos.x - sGround.fogFrom.x) * Math_CosS(sGround.fogYaw) - (link->actor.world.pos.z - sGround.fogFrom.z) * Math_SinS(sGround.fogYaw);
    at = Wild_Cell(side, 100.f);
    for (int r = 0; r < 3; ++r)
    {
        for (int i = -4; i <= 4; ++i)
        {
            u32 h = Wild_Hash(at + i, r, 997);

            pos = Wild_Ahead(&sGround.fogFrom, sGround.fogYaw, sGround.fogWay - kRows[r][0] - (h & 0x1f) + Math_SinS((s16)(sGround.frames * 0x120 + h)) * 16.f, 0.f);
            way = (at + i + 0.5f) * 100.f;
            pos.x += Math_CosS(sGround.fogYaw) * way;
            pos.z -= Math_SinS(sGround.fogYaw) * way;
            pos.y = link->actor.world.pos.y + kRows[r][1] + ((h >> 6) & 0x1f);
            if (Brawl_Outside(play, &pos, 170.f))
                continue;
            K3_LowHalo(&pos, 250.f + ((h >> 11) & 0x3f), 0xc8d0dc00 | (u32)kRows[r][2]);
        }
    }
}

static void Ground_Veil(PlayState* play, Gfx** dl)
{
    Vec3f eyes;
    f32 x;
    f32 y;
    f32 w;
    f32 r;
    f32 near;

    if (sGround.veil < 0.02f)
        return;
    Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0xc0c8d400 | (u32)(sGround.veil * 0xc0));
    if (sGround.inside < 6 && !sGround.held)
        return;
    /* Two eyes in there, high up, coming closer */
    near = sGround.held ? 1.f : Wild_Clamp((f32)sGround.inside / FOG_GRABS, 0.f, 1.f);
    eyes = Wild_Ahead(&GET_PLAYER(play)->actor.world.pos, (s16)(sGround.fogYaw + 0x8000 + Math_SinS((s16)(sGround.frames * 0x300)) * 0x800), 300.f - near * 190.f, 150.f + Math_SinS((s16)(sGround.frames * 0x900)) * 8.f);
    if (!Pack_Project(play, &eyes, &x, &y, &w))
    {
        x = 160.f + Math_SinS((s16)(sGround.frames * 0x260)) * 40.f;
        y = 50.f;
        w = 200.f;
    }
    x = Wild_Clamp(x, 40.f, 280.f);
    y = Wild_Clamp(y, 34.f, 150.f);
    r = 7.f + near * 9.f;
    for (int e = -1; e <= 1; e += 2)
    {
        Art_Glow(dl, x + e * r * 2.4f, y, r * 2.6f, 0xff302000 | (u32)(sGround.veil * (0x50 + near * 0xa0)));
        Art_Oval(dl, x + e * r * 2.4f, y, r * 0.8f, r * (sGround.frames % 70 < 4 ? 0.1f : 0.5f), 0xffe08000 | (u32)(sGround.veil * (0x60 + near * 0x90)));
        Art_Oval(dl, x + e * r * 2.4f, y, r * 0.18f, r * (sGround.frames % 70 < 4 ? 0.1f : 0.45f), 0x20000000 | (u32)(sGround.veil * (0x60 + near * 0x90)));
    }
}

/*
 * Ball Pit
 */
static const u32 kBalls[5] = { 0xf04040ff, 0x3888f8ff, 0xf8d030ff, 0x48c850ff, 0xf080d0ff };

static void Ground_Toss(const Vec3f* at, int count, f32 speed)
{
    __typeof__(&sGround.ball[0]) b;
    s16 yaw;

    for (int i = 0; i < count; ++i)
    {
        b = &sGround.ball[sGround.nextBall];
        sGround.nextBall = (sGround.nextBall + 1) % PIT_BALLS;
        yaw = (s16)Pack_Rand(0x10000);
        b->on = 1;
        b->color = Pack_Rand(5);
        b->pos = *at;
        b->vel.x = Math_SinS(yaw) * speed * 0.5f;
        b->vel.y = speed * Pack_RandF(0.7f, 1.2f);
        b->vel.z = Math_CosS(yaw) * speed * 0.5f;
    }
}

static void Ground_Pit(PlayState* play, Player* link)
{
    __typeof__(&sGround.lurk[0]) l;
    Vec3f at;
    f32 top;
    f32 d;
    s16 yaw;

    if (sGround.pit < 1.f)
    {
        sGround.pit += 0.025f;
        if (sGround.frames % 8 == 0)
            PlaySound(NA_SE_EN_AWA_BOUND);
    }
    top = Pack_Floor(play, &link->actor.world.pos) + WAIST * sGround.pit;
    for (int i = 0; i < PIT_BALLS; ++i)
    {
        if (!sGround.ball[i].on)
            continue;
        sGround.ball[i].vel.y -= 0.9f;
        sGround.ball[i].pos.x += sGround.ball[i].vel.x;
        sGround.ball[i].pos.y += sGround.ball[i].vel.y;
        sGround.ball[i].pos.z += sGround.ball[i].vel.z;
        if (sGround.ball[i].vel.y < 0.f && sGround.ball[i].pos.y < top)
            sGround.ball[i].on = 0;
    }
    if (!gChaosState.ctrl || !gPackEv.ground)
        return;
    /* Wading: slow, with balls pushed up in front of him */
    if (LINK_SPEED(link) > 3.1f)
        LINK_SPEED(link) = 3.1f;
    if (LINK_SPEED(link) > 1.5f && sGround.frames % 5 == 0)
    {
        at = Wild_Ahead(&link->actor.world.pos, link->actor.world.rot.y, 16.f, WAIST);
        Ground_Toss(&at, 1, 5.f);
        if (sGround.frames % 10 == 0)
            PlaySound(NA_SE_EV_WOODPLATE_BOUND);
    }
    if (gPackEv.swung)
    {
        at = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 30.f, WAIST);
        Ground_Toss(&at, 6, 9.f);
    }
    for (int i = 0; i < LURKERS; ++i)
    {
        l = &sGround.lurk[i];
        l->bob += 0x900;
        if (l->wait)
        {
            if (!--l->wait && !Wild_Spot(play, &link->actor.world.pos, 150.f, 260.f, &l->pos))
                l->wait = 10;
            continue;
        }
        d = Wild_DistXZ(&l->pos, &link->actor.world.pos);
        if (d > 420.f || fabsf(l->pos.y - link->actor.world.pos.y) > 90.f)
        {
            l->wait = 10;
            continue;
        }
        yaw = (s16)(Wild_Yaw(&l->pos, &link->actor.world.pos) + Math_SinS(l->bob / 4) * 0x2000);
        at = Wild_Ahead(&l->pos, yaw, 2.5f, 0.f);
        at.y = Brawl_FloorAt(play, &at, 40.f);
        if (fabsf(at.y - l->pos.y) < 40.f && !Brawl_Blocked(play, &l->pos, &at))
            l->pos = at;
        if (d > 19.f)
            continue;
        /* What was in there? */
        l->wait = 3 * FPS + Pack_Rand(FPS);
        at.y += WAIST;
        Ground_Toss(&at, 7, 11.f);
        l->nice = !l->nice && Pack_Rand(3) == 0;
        if (l->nice)
        {
            Pack_AddRupees(20);
            PlaySound(SFX_ITEM);
            Pack_Note(play, "something shiny!", 0x80ff90ff);
        }
        else
        {
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            Zany_Launch(link, 11.f);
            PlaySound(NA_SE_EN_DEKU_MOUTH);
            Pack_Note(play, "it bites!", 0xff8060ff);
        }
    }
}

static void Ground_DrawPit(PlayState* play, Player* link)
{
    __typeof__(&sGround.lurk[0]) l;
    Vec3f pos;
    MtxF f;
    f32 up;
    f32 bump;
    int gx;
    int gz;
    int near;

    gx = Wild_Cell(link->actor.world.pos.x, PIT_TILE);
    gz = Wild_Cell(link->actor.world.pos.z, PIT_TILE);
    up = WAIST * sGround.pit - 9.f;
    K3_Begin(play, 0);
    for (int i = -4; i <= 4; ++i)
    {
        for (int j = -4; j <= 4; ++j)
        {
            if (i * i + j * j > 18)
                continue;
            pos.x = (gx + i + 0.5f) * PIT_TILE;
            pos.y = link->actor.world.pos.y;
            pos.z = (gz + j + 0.5f) * PIT_TILE;
            near = i >= -1 && i <= 1 && j >= -1 && j <= 1;
            if (!near && Brawl_Outside(play, &pos, 80.f))
                continue;
            if (Zany_FlatFrame(play, &f, &pos, (s16)((Wild_Hash(gx + i, gz + j, 998) & 3) << 14), up + Math_SinS((s16)(sGround.frames * 0x300 + (gx + i) * 0x3100 + (gz + j) * 0x1900)) * 1.4f, 1.f))
                K3_Model(near ? K3M_BALL_PATCH : K3M_BALL_PATCH_FAR, &f, 0);
        }
    }
    for (int i = 0; i < PIT_BALLS; ++i)
    {
        if (sGround.ball[i].on)
            K3_At(K3_BALL, &sGround.ball[i].pos, 17.f, kBalls[sGround.ball[i].color]);
    }
    for (int i = 0; i < LURKERS; ++i)
    {
        /* A hump goes through them */
        l = &sGround.lurk[i];
        if (l->wait || sGround.pit < 1.f)
            continue;
        for (int b = 0; b < 7; ++b)
        {
            pos = b ? Wild_Ahead(&l->pos, (s16)(b * 0x2aab + (l->bob >> 4)), 15.f, 0.f) : l->pos;
            bump = (b ? 2.f : 9.f) + Math_SinS((s16)(l->bob + b * 0x2300)) * 2.5f;
            pos.y = l->pos.y + up + 5.f + bump;
            K3_At(K3_BALL, &pos, 17.5f, kBalls[(b + i * 2) % 5]);
        }
    }
}

/*
 * The pack's hooks
 */
static int Ground_CanPick(PlayState* play, int effect)
{
    if (!Pack_Standing(GET_PLAYER(play)))
        return 0;
    /* What takes him somewhere, one at a time */
    if (effect == CHAOS_SOMETHING_IN_THE_FOG)
        return !Ground_On(CHAOS_SINKHOLES);
    if (effect == CHAOS_SINKHOLES)
        return !Ground_On(CHAOS_SOMETHING_IN_THE_FOG) && !Ground_On(CHAOS_BALL_PIT);
    if (effect == CHAOS_BALL_PIT)
        return !Ground_On(CHAOS_SINKHOLES);
    return 1;
}

static void Ground_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_GEYSERS:
        memset(sGround.vent, 0, sizeof(sGround.vent));
        memset(sGround.thrown, 0, sizeof(sGround.thrown));
        break;
    case CHAOS_VOLCANO:
        memset(&sGround.volcano, 0, sizeof(sGround.volcano));
        break;
    case CHAOS_SINKHOLES:
        memset(sGround.hole, 0, sizeof(sGround.hole));
        sGround.fall = sGround.dropped = 0;
        break;
    case CHAOS_STEAMROLLER:
        sGround.roller.pos.y = -32000.f;
        sGround.rollerSpeed = 3.4f;
        break;
    case CHAOS_GAS_LEAK:
        sGround.gas = 0.f;
        sGround.boom = sGround.clang = 0;
        break;
    case CHAOS_LIT_FUSE:
        sGround.knots = 0;
        break;
    case CHAOS_SOMETHING_IN_THE_FOG:
        sGround.veil = 0.f;
        Ground_FogStart(play, link);
        break;
    case CHAOS_BALL_PIT:
        sGround.pit = 0.f;
        memset(sGround.ball, 0, sizeof(sGround.ball));
        for (int i = 0; i < LURKERS; ++i)
            sGround.lurk[i].wait = 2 * FPS + i * FPS;
        break;
    }
}

static int Ground_Busy(void)
{
    return sGround.flat != 0;
}

static void Ground_NewScene(void)
{
    u16 flat;

    flat = sGround.flat;
    memset(&sGround, 0, sizeof(sGround));
    sGround.flat = flat;
    sGround.roller.pos.y = -32000.f;
    sGround.rollerSpeed = 3.4f;
    sGround.fogWay = 5000.f;    /* It starts again from where he is now */
    for (int i = 0; i < LURKERS; ++i)
        sGround.lurk[i].wait = 2 * FPS;
}

static void Ground_Update(PlayState* play, Player* link)
{
    sGround.frames++;
    if (Ground_On(CHAOS_GEYSERS))
        Ground_Geysers(play, link);
    if (Ground_On(CHAOS_VOLCANO))
        Ground_Volcano(play, link);
    if (Ground_On(CHAOS_SINKHOLES))
        Ground_Holes(play, link);
    if (Ground_On(CHAOS_STEAMROLLER) || sGround.flat)
        Ground_Roller(play, link);
    if (Ground_On(CHAOS_GAS_LEAK))
        Ground_Gas(play, link);
    if (Ground_On(CHAOS_LIT_FUSE))
        Ground_Fuse(play, link);
    if (Ground_On(CHAOS_SOMETHING_IN_THE_FOG))
        Ground_Fog(play, link);
    if (Ground_On(CHAOS_BALL_PIT))
        Ground_Pit(play, link);
}

static void Ground_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (Ground_On(CHAOS_SINKHOLES) && sGround.fall)
    {
        /* Down and around, the ground closing over him */
        Matrix_Translate(0.f, sGround.fall * -330.f, 0.f, MTXMODE_APPLY);
        Matrix_RotateYS((s16)(sGround.fall * 0x900), MTXMODE_APPLY);
    }
    if (!sGround.flat)
        return;
    if (sGround.flat > FLAT_FRAMES - FLAT_DOWN)
        Matrix_Scale(1.45f, 0.05f, 1.45f, MTXMODE_APPLY);
    else
    {
        /* On its edge, swaying in the wind */
        k = Math_SinS((s16)(sGround.frames * 0xc00));
        Matrix_RotateXS((s16)(k * 0x700), MTXMODE_APPLY);
        Matrix_RotateYS((s16)(Math_SinS((s16)(sGround.frames * 0x500)) * 0x1000), MTXMODE_APPLY);
        Matrix_Scale(1.12f, 1.f, 0.05f, MTXMODE_APPLY);
    }
}

static void Ground_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    int side;

    if (!sGround.held && !sGround.dropped && !(sGround.flat && sGround.flat > FLAT_FRAMES - FLAT_DOWN))
        return;
    /* Arms and legs out */
    side = limbIndex == LIMB_L_THIGH || limbIndex == LIMB_L_SHOULDER ? 1 : -1;
    if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
    {
        rot->x = 0;
        rot->y = -side * 0x3400;
        rot->z = (s16)(0x800 + side * Math_SinS((s16)(sGround.frames * 0x1300)) * (sGround.flat ? 0 : 0x1400));
    }
    else if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
    {
        rot->x = 0;
        rot->y = side * 0x900;
        rot->z = (s16)(side * Math_SinS((s16)(sGround.frames * 0x1100)) * (sGround.flat ? 0 : 0x1200));
    }
}

static void Ground_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Ground_On(CHAOS_BALL_PIT))
        Ground_DrawPit(play, link);
    if (Ground_On(CHAOS_GEYSERS))
        Ground_DrawGeysers(play);
    if (Ground_On(CHAOS_VOLCANO))
        Ground_DrawVolcano(play);
    if (Ground_On(CHAOS_SINKHOLES))
        Ground_DrawHoles(play);
    if (Ground_On(CHAOS_STEAMROLLER) && sGround.roller.pos.y > -30000.f)
        Ground_DrawRoller(play);
    if (Ground_On(CHAOS_LIT_FUSE))
        Ground_DrawFuse(play);
    if (Ground_On(CHAOS_SOMETHING_IN_THE_FOG))
        Ground_DrawFog(play, link);
    if (Ground_On(CHAOS_GAS_LEAK))
        Ground_DrawGas(play, link);
}

static void Ground_DrawUnder(PlayState* play, Gfx** dl)
{
    if (Ground_On(CHAOS_GAS_LEAK) && sGround.gas > 0.f)
        Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0x58a02000 | (u32)(sGround.gas * 0x44));
    if (Ground_On(CHAOS_SOMETHING_IN_THE_FOG))
        Ground_Veil(play, dl);
}

const ChaosPart kZanyGround = {
    .canPick    = Ground_CanPick,
    .start      = Ground_Start,
    .busy       = Ground_Busy,
    .update     = Ground_Update,
    .newScene   = Ground_NewScene,
    .linkMatrix = Ground_LinkMatrix,
    .limb       = Ground_Limb,
    .drawWorld  = Ground_DrawWorld,
    .drawUnder  = Ground_DrawUnder,
};
