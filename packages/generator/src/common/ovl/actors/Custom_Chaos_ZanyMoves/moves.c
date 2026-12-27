/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * other ways to get around. Bouncy Castle, Firecracker Shoes, Log Rolling,
 * Flying Carpet, Rope Swing, Shuffleboard, Falling Up, Turntable
 * and Loose Portals.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"

#define BOUNCERS        14              /* Bouncy Castle, Falling Up: enemies and pots in the air at once */
#define TILE            100.f           /* Bouncy Castle: a square of its floor */
#define STEP            36.f            /* Firecracker Shoes: a step */
#define STEPS_MOST      18              /* and the last one of a run */
#define LOG_R           19.f            /* Log Rolling */
#define CARPET_HIGH     42.f            /* Flying Carpet */
#define CARPET_STRIPS   7
#define CARPET_EVERY    (6 * FPS)
#define CARPET_GONE     (3 * FPS)
#define ROPE            185.f           /* Rope Swing: how long it is */
#define ROPE_MOST       (9 * FPS)
#define ROPE_PARTS      9
#define FALL_EVERY      (10 * FPS)      /* Falling Up */
#define FALL_FRAMES     (3 * FPS)
#define FALL_WARN       (FPS + FPS / 2)
#define FALL_HIGH       260.f
#define RECORD          620.f           /* Turntable: how far it carries things along */
#define WEDGES          10
#define PAIRS           2               /* Loose Portals */
#define PORTAL_LIFE     (13 * FPS)
#define PORTAL_HIGH     50.f
#define TRIPS           8
#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif
#define THICK           (GROWN ? 1.45f : 1.f)
#define HIPS            (GROWN ? 3560.f : 2300.f)

typedef struct
{
    Actor*  actor;
    u8      cat;
    u8      times;
    f32     high;
    f32     speed;
}
Bouncer;

static struct
{
    u16         frames;
    Bouncer     all[BOUNCERS];
    /* Bouncy Castle */
    u8          bounces;
    u8          rest;           /* Frames on the ground */
    f32         dent;           /* The floor under him, still wobbling */
    f32         dentV;
    f32         airV;
    /* Firecracker Shoes */
    f32         walked;
    u8          steps;
    u8          idle;
    MtxF        foot[2];
    u8          feetSet;
    /* Log Rolling */
    u8          onLog;
    f32         logV;
    s16         logYaw;
    s16         logRoll;
    s16         sway;
    /* Flying Carpet */
    u8          flying;
    u16         carpetWait;
    u8          dump;
    s16         carpetYaw;
    s16         bank;
    Vec3f       carpet;
    /* Rope Swing */
    u8          hang;
    u16         hung;
    Vec3f       hook;
    Vec3f       swing;
    u8          ropeLeft;       /* The rope after he let go */
    Vec3f       ropeEnd;
    /* Shuffleboard */
    u8          charging;
    u8          sliding;
    u16         power;
    s16         aim;
    s16         puckSpin;
    WildGlide   shot;
    /* Falling Up */
    u16         fallWait;
    u8          fall;
    f32         fallV;
    /* Turntable */
    Vec3f       mid;
    u8          midSet;
    s16         spin;
    s16         spinAt;
    /* Loose Portals */
    struct
    {
        u16     life;
        s16     yaw[2];
        Vec3f   pos[2];
    }
    pair[PAIRS];
    struct
    {
        Actor*  actor;
        u8      t;
    }
    trip[TRIPS];
}
sMove;

static int Move_On(int effect)
{
    return Pack_Running(effect);
}

/* Enemies and pots nearby that something happens to at once: each in a place of its own */
static void Move_Gather(PlayState* play, Player* link, f32 range)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Bouncer* free;
    Bouncer* b;

    for (int i = 0; i < BOUNCERS; ++i)
    {
        b = &sMove.all[i];
        if (b->actor && (!Brawl_ActorOk(play, b->actor, b->cat) || (b->cat == ACTORCAT_ENEMY && !Pack_LiveEnemy(b->actor)) || b->actor == link->heldActor))
            b->actor = NULL;
    }
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c ? !Wild_IsPot(a) || a == link->heldActor : !Pack_LiveEnemy(a))
                continue;
            if (Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > range)
                continue;
            free = NULL;
            for (int i = 0; i < BOUNCERS; ++i)
            {
                b = &sMove.all[i];
                if (b->actor == a)
                {
                    free = NULL;
                    break;
                }
                if (!b->actor && !free)
                    free = b;
            }
            if (!free)
                continue;
            free->actor = a;
            free->cat = kCats[c];
            free->high = free->speed = 0.f;
            free->times = 0;
        }
    }
}

/*
 * Bouncy Castle
 */
static void Move_Castle(PlayState* play, Player* link)
{
    Bouncer* b;
    f32 floor;

    /* The floor under him gives way and comes back */
    sMove.dentV = (sMove.dentV - sMove.dent * 0.22f) * 0.86f;
    sMove.dent += sMove.dentV;
    if (!gChaosState.ctrl)
        return;
    if (gPackEv.landed)
    {
        sMove.dentV = -3.f - sMove.bounces * 0.6f;
        PlaySound(NA_SE_EN_AWA_BOUND);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 4, 3.f, 0xffd0f0a0);
        sMove.rest = 0;
    }
    if (Pack_Standing(link))
    {
        if (++sMove.rest == 4)
        {
            /* Up again, higher */
            if (sMove.bounces < 11)
                sMove.bounces++;
            Zany_Launch(link, 4.5f + sMove.bounces * 1.15f);
            PlaySound(sMove.bounces > 7 ? NA_SE_EV_FROG_JUMP : NA_SE_EV_JUMP_CONC);
        }
    }
    else if (!gPackEv.ground)
        ChaosBase_SafeFall();
    if (sMove.frames % 10 == 0)
        Move_Gather(play, link, 600.f);
    for (int i = 0; i < BOUNCERS; ++i)
    {
        b = &sMove.all[i];
        if (!b->actor || !Brawl_ActorOk(play, b->actor, b->cat))
        {
            b->actor = NULL;
            continue;
        }
        floor = Brawl_FloorAt(play, &b->actor->world.pos, 20.f);
        b->speed -= 1.f;
        b->high += b->speed;
        if (b->high <= 0.f)
        {
            b->high = 0.f;
            if (b->times < 12)
                b->times++;
            b->speed = 3.5f + b->times * 1.05f + (i & 3) * 0.4f;
        }
        if (floor < b->actor->world.pos.y - 300.f)
            continue;
        b->actor->world.pos.y = floor + b->high;
        b->actor->velocity.y = 0.f;
    }
}

static void Move_DrawCastle(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 dent;
    int gx;
    int gz;

    gx = Wild_Cell(link->actor.world.pos.x, TILE);
    gz = Wild_Cell(link->actor.world.pos.z, TILE);
    K3_Begin(play, 0);
    for (int i = -2; i <= 2; ++i)
    {
        for (int j = -2; j <= 2; ++j)
        {
            pos.x = (gx + i + 0.5f) * TILE;
            pos.y = link->actor.world.pos.y - (gPackEv.ground ? 0.f : 40.f);
            pos.z = (gz + j + 0.5f) * TILE;
            if ((i || j) && Brawl_Outside(play, &pos, 90.f))
                continue;
            dent = sMove.dent / (1.f + (i * i + j * j) * 1.6f);
            if (!Zany_FlatFrame(play, &f, &pos, 0, 0.6f, TILE / 100.f))
                continue;
            K3_ModelR(K3M_BOUNCE_TILE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f + Wild_Clamp(dent * 0.09f, -0.7f, 0.8f), 1.f, kPackColors[(gx + i + (gz + j) * 3) & 7]);
        }
    }
}

/*
 * Firecracker Shoes
 */
static void Move_Crackers(PlayState* play, Player* link)
{
    Vec3f at;
    f32 k;

    if (!gChaosState.ctrl)
        return;
    if (LINK_SPEED(link) < 1.f)
    {
        /* Cooling down */
        if (++sMove.idle > FPS / 2)
            sMove.steps = 0;
    }
    else
        sMove.idle = 0;
    at = link->bodyPartsPos[sMove.steps & 1 ? BP_L_FOOT : BP_R_FOOT];
    if (sMove.frames & 1)
    {
        Vec3f vel = { Pack_RandF(-1.f, 1.f), 1.5f, Pack_RandF(-1.f, 1.f) };

        Pack_Particle(&at, &vel, PART_STAR, 7, 0xffc040ff);
    }
    if (!Pack_Standing(link))
        return;
    sMove.walked += LINK_SPEED(link);
    if (sMove.walked < STEP)
        return;
    sMove.walked = 0.f;
    sMove.steps++;
    k = (f32)sMove.steps / STEPS_MOST;
    Pack_Burst(&at, PART_STAR, 5 + (int)(8 * k), 3.f + 4.f * k, sMove.steps & 1 ? 0xffd040ff : 0xff5080ff);
    Pack_Burst(&at, PART_SMOKE, 3, 2.f + 2.f * k, 0xe0d8d0c0);
    if (sMove.steps < STEPS_MOST)
    {
        PlaySound(sMove.steps & 1 ? NA_SE_IT_BOMB_UNEXPLOSION : NA_SE_IT_SLING_REFLECT);
        Zany_Launch(link, 2.f + 6.f * k);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (k > 0.4f && Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &at) < 60.f)
                Wild_Hit(play, a);
        }
        return;
    }
    /* The big one */
    sMove.steps = 0;
    Pack_Blast(play, &at);
    Zany_Launch(link, 21.f);
    ChaosBase_Fling(link->actor.shape.rot.y, 7.f, 20);
    Pack_Voice(link, VOICE_FALL);
    Pack_Note(play, "LIFTOFF!", 0xffd040ff);
    Pack_Confetti(&at, 24, 9.f);
    Brawl_Quake(play, 5, 10);
}

static void Move_DrawCrackers(PlayState* play)
{
    if (!sMove.feetSet)
        return;
    K3_Begin(play, 0);
    for (int i = 0; i < 2; ++i)
    {
        /* Tied to the outside of each boot */
        K3_ModelR(K3M_FIRECRACKER, &sMove.foot[i], 60.f, 120.f, i ? -230.f : 230.f, 0, 0, 0, 100.f * THICK, 100.f * THICK, 100.f * THICK, 0);
        K3_ModelR(K3M_FIRECRACKER, &sMove.foot[i], 60.f, -30.f, i ? -230.f : 230.f, 0, 0, 0, 100.f * THICK, 100.f * THICK, 100.f * THICK, 0);
    }
}

/*
 * Log Rolling
 */
static void Move_Log(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Input* input;
    Vec3f to;
    Vec3f ground;
    s16 yaw;
    f32 floor;
    f32 amount;

    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.onLog = 0;
        return;
    }
    if (!sMove.onLog)
    {
        if (!Pack_Standing(link))
            return;
        /* It rolls in under him */
        sMove.onLog = 1;
        sMove.logV = 0.f;
        sMove.logYaw = link->actor.shape.rot.y;
        PlaySound(NA_SE_EV_WOODPLATE_BOUND);
    }
    if (sMove.onLog < 10)
        sMove.onLog++;
    input = Wild_Input(play);
    amount = Brawl_StickAmount(input) * (1.f / 60.f);
    if (amount > 0.2f)
    {
        /* His feet walk one way, the log goes the other */
        yaw = Brawl_StickYaw(play, input);
        if (sMove.logV > -2.f)
            Math_ScaledStepToS(&sMove.logYaw, yaw, 0x500);
        else
            Math_ScaledStepToS(&sMove.logYaw, yaw, 0x280);
        sMove.logV -= 0.42f * amount * Math_CosS(yaw - sMove.logYaw);
    }
    sMove.logV = Wild_Clamp(sMove.logV * 0.982f, -12.f, 12.f);
    sMove.logRoll += (s16)(sMove.logV / LOG_R * 10430.f);
    sMove.sway = (s16)(Math_SinS((s16)(sMove.frames * 0x5c0)) * (0x300 + fabsf(sMove.logV) * 0x60));
    ground = link->actor.world.pos;
    to = Wild_Ahead(&ground, sMove.logYaw, sMove.logV, 0.f);
    floor = Brawl_FloorAt(play, &to, 10.f);
    if (Brawl_Blocked(play, &ground, &to))
    {
        if (fabsf(sMove.logV) > 3.f)
        {
            PlaySound(SFX_HAMMER);
            Brawl_Quake(play, 4, 8);
            Pack_Burst(&to, PART_SMOKE, 6, 4.f, 0xc8b8a0d0);
        }
        sMove.logV *= -0.7f;
        to = ground;
        floor = Brawl_FloorAt(play, &to, 10.f);
    }
    /* Over the ground, down a drop with it */
    to.y = ground.y + Wild_Clamp(floor + 2.f * LOG_R - ground.y, -14.f, 7.f);
    link->actor.world.pos = to;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    Brawl_Turn(link, sMove.logYaw);
    Brawl_BlockInput(input);
    ChaosBase_SafeFall();
    if (fabsf(sMove.logV) > 2.f && sMove.frames % 8 == 0)
        PlaySound(NA_SE_EV_FLOOR_ROLLING);
    if (fabsf(sMove.logV) < 3.f)
        return;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            f32 d;
            s16 way;

            if (c ? !Wild_IsPot(a) : !Pack_LiveEnemy(a))
                continue;
            d = Wild_DistXZ(&a->world.pos, &to);
            way = Wild_Yaw(&to, &a->world.pos) - sMove.logYaw;
            if (d > 62.f || fabsf(Math_CosS(way)) * d > LOG_R + 16.f || fabsf(a->world.pos.y - floor) > 50.f || sMove.frames % 5)
                continue;
            Wild_Hit(play, a);
            if (!c)
                Brawl_Knock(a, sMove.logV > 0.f ? sMove.logYaw : sMove.logYaw + 0x8000, 70.f);
            PlaySound(SFX_HAMMER);
            Pack_Burst(&a->world.pos, PART_STAR, 6, 5.f, 0xffe060ff);
        }
    }
}

static void Move_DrawLog(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y -= LOG_R;
    K3_Frame(&f, &pos, sMove.logRoll, sMove.logYaw, 0, 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_GIANT_LOG, &f, 0);
}

/* His feet on it: quick little steps */
static void Move_LogLimb(int limb, Vec3s* rot)
{
    s16 step;
    int side;

    side = limb == LIMB_L_THIGH || limb == LIMB_L_SHIN || limb == LIMB_L_SHOULDER ? 1 : -1;
    step = (s16)(Math_SinS((s16)(sMove.logRoll * 5)) * side * Wild_Clamp(fabsf(sMove.logV) * 0x300, 0.f, 0x1600));
    switch (limb)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = -0x400 + step;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = 0xa00 + (step < 0 ? -step : 0);
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* His arms out, flailing for balance */
        rot->x = 0;
        rot->y = (s16)(-side * (0x3400 + side * sMove.sway * 2));
        rot->z = (s16)(Math_SinS((s16)(sMove.frames * 0xd00)) * side * 0x600);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_UPPER:
        rot->y += sMove.sway;
        break;
    }
}

/*
 * Flying Carpet
 */
static void Move_Carpet(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    s16 before;
    f32 floor;
    f32 high;

    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.flying = sMove.dump = 0;
        return;
    }
    if (!sMove.flying)
    {
        /* Off he fell; back it comes, from behind */
        ChaosBase_SafeFall();
        if (sMove.carpetWait)
            sMove.carpetWait--;
        to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -(f32)sMove.carpetWait * 6.f, 6.f + sMove.carpetWait * 1.4f);
        sMove.carpet.x += (to.x - sMove.carpet.x) * 0.16f;
        sMove.carpet.y += (to.y - sMove.carpet.y) * 0.16f;
        sMove.carpet.z += (to.z - sMove.carpet.z) * 0.16f;
        Math_ScaledStepToS(&sMove.carpetYaw, link->actor.shape.rot.y, 0x500);
        sMove.bank = 0;
        if (sMove.carpetWait || !Pack_Standing(link))
            return;
        sMove.flying = 1;
        sMove.carpetWait = CARPET_EVERY + Pack_Rand(3 * FPS);
        sMove.carpetYaw = link->actor.shape.rot.y;
        PlaySound(NA_SE_EV_FLUTTER_FLAG);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    input = Wild_Input(play);
    if (sMove.dump)
    {
        /* It has had enough of him: over it goes */
        sMove.dump--;
        sMove.bank += 0x8000 / 12;
        if (!sMove.dump)
        {
            sMove.flying = 0;
            sMove.carpetWait = CARPET_GONE;
            ChaosBase_Fling(sMove.carpetYaw, 8.f, 14);
            ChaosBase_SafeFall();
            Pack_Note(play, "Out you go!", 0xffa0e0ff);
            Pack_Voice(link, VOICE_FALL);
            return;
        }
    }
    else
    {
        if (sMove.carpetWait)
            sMove.carpetWait--;
        else
        {
            sMove.dump = 12;
            PlaySound(SFX_SWING);
        }
        before = sMove.carpetYaw;
        if (Brawl_StickAmount(input) > 15.f)
            Math_ScaledStepToS(&sMove.carpetYaw, Brawl_StickYaw(play, input), 0x380);
        /* And where it feels like going */
        sMove.carpetYaw += (s16)(Math_SinS((s16)(sMove.frames * 0x2a0)) * 0x260 + Math_SinS((s16)(sMove.frames * 0x710)) * 0x180);
        Math_ScaledStepToS(&sMove.bank, (s16)((s16)(sMove.carpetYaw - before) * -9), 0x300);
    }
    high = CARPET_HIGH + 24.f * Math_SinS((s16)(sMove.frames * 0x3c0)) + 9.f * Math_SinS((s16)(sMove.frames * 0xa00));
    to = Wild_Ahead(&link->actor.world.pos, sMove.carpetYaw, 8.5f, 0.f);
    floor = Brawl_FloorAt(play, &to, 50.f);
    if (Brawl_Blocked(play, &link->actor.world.pos, &to))
    {
        sMove.carpetYaw += 0x3000;
        to = link->actor.world.pos;
        PlaySound(NA_SE_EV_FLUTTER_FLAG);
    }
    to.y = link->actor.world.pos.y;
    if (floor > to.y - 500.f)
        to.y += Wild_Clamp(floor + high - to.y, -7.f, 8.f);
    link->actor.world.pos = to;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    Brawl_Turn(link, sMove.carpetYaw);
    Brawl_BlockInput(input);
    ChaosBase_SafeFall();
    sMove.carpet = to;
    if (sMove.frames % 22 == 0)
        PlaySound(NA_SE_EV_FLUTTER_FLAG);
}

static void Move_DrawCarpet(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    Vec3f was;
    f32 d;

    K3_Begin(play, 0);
    /* Waves run through it, strip after strip */
    for (int i = 0; i <= CARPET_STRIPS; ++i)
    {
        d = (CARPET_STRIPS * 0.5f - i) * 9.f * THICK;
        pos = Wild_Ahead(&sMove.carpet, sMove.carpetYaw, d, -2.f + 2.6f * Math_SinS((s16)(sMove.frames * 0x1000 - i * 0x2000)));
        if (i)
        {
            K3_Frame(&f, &pos, Wild_Way(pos.y - was.y, 9.f * THICK), sMove.carpetYaw, sMove.bank, 1.f);
            K3_ModelR(i == 1 || i == CARPET_STRIPS ? K3M_CARPET_END : K3M_CARPET_STRIP, &f, 0.f, 0.f, 4.5f * THICK, 0, i == 1 ? 0 : (s16)0x8000, 0, THICK, THICK, THICK, 0);
        }
        was = pos;
    }
}

/*
 * Rope Swing
 */
static void Move_LetGo(Player* link, int thrown)
{
    f32 v;

    sMove.hang = 0;
    sMove.ropeLeft = FPS;
    sMove.ropeEnd = link->bodyPartsPos[BP_L_HAND];
    if (!thrown)
        return;
    v = sqrtf(sMove.swing.x * sMove.swing.x + sMove.swing.z * sMove.swing.z);
    if (v > 1.f)
        ChaosBase_Fling(Wild_Way(sMove.swing.x, sMove.swing.z), Wild_Clamp(v * 1.1f, 3.f, 17.f), 22);
    Zany_Launch(link, Wild_Clamp(sMove.swing.y + 5.f, 3.f, 13.f));
    PlaySound(SFX_SWING);
}

static void Move_Rope(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Vec3f from;
    f32 d;
    f32 out;
    f32 floor;
    s16 yaw;

    if (sMove.ropeLeft)
        sMove.ropeLeft--;
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.hang = 0;
        return;
    }
    if (!sMove.hang)
    {
        if (!gPackEv.jumped || sMove.ropeLeft > 12)
            return;
        /* There it is, a little ahead */
        yaw = LINK_YAW(link);
        sMove.hang = 1;
        sMove.hung = 0;
        sMove.hook = Wild_Ahead(&link->actor.world.pos, yaw, 75.f, 0.f);
        sMove.hook.y = link->actor.world.pos.y + 14.f + sqrtf(ROPE * ROPE - 75.f * 75.f);
        d = Wild_Clamp(LINK_SPEED(link), 3.f, 9.f);
        sMove.swing.x = Math_SinS(yaw) * d;
        sMove.swing.y = 0.f;
        sMove.swing.z = Math_CosS(yaw) * d;
        PlaySound(NA_SE_IT_HOOKSHOT_RECEIVE);
        PlaySound(NA_SE_PL_CLIMB_CLIFF);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    sMove.hung++;
    input = Wild_Input(play);
    from = link->actor.world.pos;
    /* A pendulum the stick pushes along */
    if (Brawl_StickAmount(input) > 15.f)
    {
        yaw = Brawl_StickYaw(play, input);
        sMove.swing.x += Math_SinS(yaw) * 0.3f;
        sMove.swing.z += Math_CosS(yaw) * 0.3f;
    }
    sMove.swing.y -= 0.9f;
    to.x = from.x + sMove.swing.x;
    to.y = from.y + sMove.swing.y;
    to.z = from.z + sMove.swing.z;
    d = Wild_Dist(&to, &sMove.hook);
    if (d < 1.f)
        d = 1.f;
    out = ROPE / d;
    to.x = sMove.hook.x + (to.x - sMove.hook.x) * out;
    to.y = sMove.hook.y + (to.y - sMove.hook.y) * out;
    to.z = sMove.hook.z + (to.z - sMove.hook.z) * out;
    floor = Brawl_FloorAt(play, &to, 40.f);
    if (to.y < floor + 3.f && floor < from.y + 40.f)
    {
        /* His boots along the ground: the rope is a little shorter there */
        to.y = floor + 3.f;
    }
    if (Brawl_Blocked(play, &from, &to))
    {
        if (fabsf(sMove.swing.x) + fabsf(sMove.swing.z) > 6.f)
        {
            PlaySound(SFX_THUD);
            Pack_Burst(&to, PART_SMOKE, 5, 3.f, 0xd0c8b8c0);
        }
        sMove.swing.x *= -0.6f;
        sMove.swing.z *= -0.6f;
        to = from;
    }
    else
    {
        sMove.swing.x = (to.x - from.x) * 0.996f;
        sMove.swing.y = (to.y - from.y) * 0.996f;
        sMove.swing.z = (to.z - from.z) * 0.996f;
    }
    link->actor.world.pos = to;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    if (fabsf(sMove.swing.x) + fabsf(sMove.swing.z) > 4.f)
        Math_ScaledStepToS(&link->actor.shape.rot.y, Wild_Way(sMove.swing.x, sMove.swing.z), 0x300);
    Brawl_Turn(link, link->actor.shape.rot.y);
    ChaosBase_SafeFall();
    if (sMove.frames % 24 == 0)
        PlaySound(NA_SE_EV_TREE_SWING);
    if (sMove.hung > 8 && ((input->press.button & A_BUTTON) || sMove.hung > ROPE_MOST))
        Move_LetGo(link, 1);
    Brawl_BlockInput(input);
}

static void Move_DrawRope(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f p;
    Vec3f q;
    Vec3f end;
    Vec3f down;
    f32 t;
    f32 wave;

    end = sMove.hang ? link->bodyPartsPos[BP_L_HAND] : sMove.ropeEnd;
    /* What hangs below his hands */
    down.x = end.x + (end.x - sMove.hook.x) * 0.16f;
    down.y = end.y + (end.y - sMove.hook.y) * 0.16f;
    down.z = end.z + (end.z - sMove.hook.z) * 0.16f;
    wave = sMove.hang ? 0.f : (FPS - sMove.ropeLeft) * 0.8f;
    K3_Begin(play, 0);
    p = down;
    for (int i = 1; i <= ROPE_PARTS; ++i)
    {
        t = (f32)i / ROPE_PARTS;
        q.x = down.x + (sMove.hook.x - down.x) * t + Math_SinS((s16)(i * 0x3000 + sMove.frames * 0x1000)) * wave * (1.f - t);
        q.y = down.y + (sMove.hook.y + 30.f - down.y) * t;
        q.z = down.z + (sMove.hook.z - down.z) * t;
        K3_Frame(&f, &p, -Wild_Way(q.y - p.y, Wild_DistXZ(&p, &q)), Wild_Yaw(&p, &q), 0, 1.f);
        K3_ModelR(K3M_ROPE_PIECE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, Wild_Dist(&p, &q) * 0.05f, 0);
        p = q;
    }
    /* Nowhere: a small cloud */
    K3_Frame(&f, &p, 0, 0, 0, 0.45f);
    K3_Model(K3M_THUNDERCLOUD, &f, 0xf0f4ffff);
}

/*
 * Shuffleboard
 */
static void Move_Puck(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Input* input;
    f32 k;
    f32 v;

    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.sliding = sMove.charging = 0;
        return;
    }
    input = Wild_Input(play);
    if (!sMove.sliding)
    {
        if (gPackEv.ground)
        {
            if (Brawl_StickAmount(input) > 15.f)
                Math_ScaledStepToS(&sMove.aim, Brawl_StickYaw(play, input), 0x900);
            if ((input->press.button & A_BUTTON) && !sMove.charging)
            {
                sMove.charging = 1;
                sMove.power = 0;
            }
            if (sMove.charging)
            {
                sMove.power += 0x380;
                if (sMove.frames % 6 == 0)
                    PlaySound(SFX_CURSOR);
            }
            k = 0.5f - 0.5f * Math_CosS((s16)sMove.power);
            Pack_Sign(NULL, SIGN_ARROWS, 60.f + (sMove.charging ? 110.f * k : 0.f), sMove.aim, 0x10206000, sMove.charging ? 0x60d0ffe0 : 0xffffffa0);
            if (sMove.charging && !(input->cur.button & A_BUTTON))
            {
                sMove.charging = 0;
                sMove.sliding = 1;
                sMove.shot.x = Math_SinS(sMove.aim) * (4.f + 24.f * k);
                sMove.shot.z = Math_CosS(sMove.aim) * (4.f + 24.f * k);
                PlaySound(SFX_STRIKE);
                PlaySound(SFX_SWING);
                Pack_Voice(link, VOICE_SURPRISE);
            }
        }
        Brawl_Turn(link, sMove.aim);
        Brawl_BlockInput(input);
        LINK_SPEED(link) = 0.f;
        return;
    }
    if (Wild_Glide(link, &sMove.shot, 0.972f, 0.85f))
    {
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 3, 6);
        Pack_Burst(&link->actor.world.pos, PART_STAR, 8, 5.f, 0x80d0ffff);
    }
    v = sqrtf(sMove.shot.x * sMove.shot.x + sMove.shot.z * sMove.shot.z);
    sMove.puckSpin += (s16)(v * 0x60);
    Brawl_Turn(link, link->actor.shape.rot.y + (s16)(v * 0x60));
    Brawl_BlockInput(input);
    LINK_SPEED(link) = 0.f;
    ChaosBase_SafeFall();
    if (sMove.frames % 7 == 0)
        PlaySound(NA_SE_PL_SLIP_ICE);
    for (int c = 0; c < 3 && v > 3.f; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a))
                continue;
            if (Wild_Dist(&a->world.pos, &link->actor.world.pos) > 44.f || sMove.frames % 4)
                continue;
            if (c < 2)
                Wild_Hit(play, a);
            if (c != 1)
                Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 40.f + v * 6.f);
            Pack_Burst(&a->world.pos, PART_STAR, 6, 5.f, 0xffe060ff);
            PlaySound(SFX_HAMMER);
        }
    }
    if (v > 0.9f)
        return;
    sMove.sliding = 0;
    sMove.aim = link->actor.shape.rot.y;
}

static void Move_DrawPuck(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y -= gPackEv.ground ? 0.f : 1.f;
    if (gPackEv.ground)
        Zany_FlatFrame(play, &f, &pos, sMove.puckSpin, 0.2f, THICK);
    else
        K3_Frame(&f, &pos, 0, sMove.puckSpin, 0, THICK);
    K3_Begin(play, 0);
    K3_Model(K3M_PUCK, &f, 0);
}

/*
 * Falling Up
 */
static void Move_FallUp(PlayState* play, Player* link)
{
    Bouncer* b;
    Vec3f to;
    f32 floor;

    if (!gChaosState.ctrl)
        return;
    if (!sMove.fall)
    {
        if (sMove.fallWait)
            sMove.fallWait--;
        if (sMove.fallWait < FALL_WARN)
        {
            /* Small stones go first */
            Pack_Sign(NULL, SIGN_STONES, 150.f, 0, 0x807060ff, 0xd0c0b0ff);
            Pack_Sign(NULL, SIGN_WAVE, -120.f, (s16)(sMove.frames * 0x1000), 0x8040c040, 0xd0a0ffc0);
            if (sMove.fallWait % 10 == 0)
                PlaySound(SFX_TICK);
        }
        if (sMove.fallWait || !Pack_Free(link))
            return;
        sMove.fall = FALL_FRAMES;
        sMove.fallV = 0.f;
        memset(sMove.all, 0, sizeof(sMove.all));
        Move_Gather(play, link, 700.f);
        Pack_Voice(link, VOICE_FALL);
        PlaySound(NA_SE_EN_FALL_UP);
        Pack_Note(play, "Whoa-", 0xd0a0ffff);
    }
    if (sMove.fall == 1 || !Pack_Free(link))
    {
        /* And down again */
        sMove.fall = 0;
        sMove.fallWait = FALL_EVERY;
        Pack_Note(play, "-aaaah!", 0xd0a0ffff);
        Pack_Voice(link, VOICE_FALL);
        for (int i = 0; i < BOUNCERS; ++i)
        {
            b = &sMove.all[i];
            if (b->actor && Brawl_ActorOk(play, b->actor, b->cat) && b->cat == ACTORCAT_ENEMY)
                Wild_Stun(b->actor, FPS);
        }
        ChaosBase_SafeFall();
        return;
    }
    sMove.fall--;
    sMove.fallV = Wild_Clamp(sMove.fallV + 0.55f, 0.f, 11.f);
    to = link->actor.world.pos;
    floor = Brawl_FloorAt(play, &to, 10.f);
    to.y += sMove.fallV;
    if (to.y > floor + FALL_HIGH)
        to.y = floor + FALL_HIGH;
    /* A ceiling: his boots on it */
    to.y += 50.f;
    if (Brawl_Blocked(play, &link->actor.world.pos, &to))
        to = link->actor.world.pos;
    else
        to.y -= 50.f;
    Zany_Carry(play, link, &to);
    for (int i = 0; i < BOUNCERS; ++i)
    {
        b = &sMove.all[i];
        if (!b->actor || !Brawl_ActorOk(play, b->actor, b->cat))
        {
            b->actor = NULL;
            continue;
        }
        floor = Brawl_FloorAt(play, &b->actor->world.pos, 10.f);
        b->high = Wild_Clamp(b->high + sMove.fallV * (0.7f + (i & 3) * 0.15f), 0.f, FALL_HIGH - 30.f);
        if (floor > b->actor->world.pos.y - 600.f)
            b->actor->world.pos.y = floor + b->high;
        b->actor->velocity.y = 0.f;
        if (b->cat == ACTORCAT_ENEMY)
            Brawl_Hold(b->actor);
    }
}

/*
 * Turntable
 */
static void Move_Turn(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Vec3f to;
    f32 d;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    d = sMove.midSet ? Wild_DistXZ(&link->actor.world.pos, &sMove.mid) : 0.f;
    if (!sMove.midSet || d > RECORD + 250.f)
    {
        /* Not quite where he stands: he would only spin */
        if (!Pack_Standing(link))
            return;
        if (!Wild_Spot(play, &link->actor.world.pos, 70.f, 110.f, &sMove.mid))
            sMove.mid = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 60.f, 0.f);
        sMove.midSet = 1;
        sMove.spin = 0x20;
        d = Wild_DistXZ(&link->actor.world.pos, &sMove.mid);
        PlaySound(SFX_LOOP(NA_SE_EV_WOOD_GEAR));
    }
    /* Faster and faster */
    if (sMove.spin < 0x2c0 && sMove.frames % 2 == 0)
        sMove.spin++;
    sMove.spinAt += sMove.spin;
    if (gPackEv.ground && Pack_Free(link) && d < RECORD)
    {
        yaw = Wild_Yaw(&sMove.mid, &link->actor.world.pos);
        to = Wild_Ahead(&sMove.mid, yaw + sMove.spin, d, 0.f);
        Pack_Push(Wild_Clamp(to.x - link->actor.world.pos.x, -16.f, 16.f), Wild_Clamp(to.z - link->actor.world.pos.z, -16.f, 16.f));
        Brawl_Turn(link, link->actor.shape.rot.y + sMove.spin);
    }
    for (int c = 0; c < 3; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) || a == link->heldActor : !Pack_Person(a))
                continue;
            d = Wild_DistXZ(&a->world.pos, &sMove.mid);
            if (d > RECORD || d < 4.f)
                continue;
            to = Wild_Ahead(&sMove.mid, Wild_Yaw(&sMove.mid, &a->world.pos) + sMove.spin, d, 0.f);
            Brawl_StepToward(play, a, &to, 18.f);
            a->shape.rot.y += sMove.spin;
        }
    }
    if (sMove.frames % 40 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_WOOD_GEAR));
}

static void Move_DrawRecord(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    s16 yaw;

    K3_Begin(play, 0);
    if (Zany_FlatFrame(play, &f, &sMove.mid, sMove.spinAt, 0.9f, 1.f))
        K3_Model(K3M_RECORD_LABEL, &f, 0);
    for (int i = 0; i < WEDGES; ++i)
    {
        yaw = (s16)(sMove.spinAt + i * (0x10000 / WEDGES));
        pos = Wild_Ahead(&sMove.mid, yaw, 95.f, 0.f);
        if (Brawl_Outside(play, &pos, 70.f) || !Zany_FlatFrame(play, &f, &pos, yaw, 0.6f, 1.f))
            continue;
        K3_Model(K3M_RECORD_WEDGE, &f, 0);
    }
    /* Its arm stays where it is */
    pos = Wild_Ahead(&sMove.mid, 0x2000, 168.f, 0.f);
    if (Zany_FlatFrame(play, &f, &pos, 0, 0.f, 1.f))
    {
        K3_Frame(&f, &pos, 0, (s16)(0x2000 + 0x8000 + Math_SinS((s16)(sMove.frames * 0x300)) * 0x180), 0, 1.f);
        f.yw = Brawl_FloorAt(play, &pos, 60.f);
        K3_Model(K3M_RECORD_ARM, &f, 0);
    }
}

/*
 * Loose Portals
 */
static const u32 kPortals[PAIRS][2] = { { 0xff8020ff, 0x3090ffff }, { 0x50e040ff, 0xd050ffff } };

/* Not twice in a row through the same one */
static int Move_Tripped(Actor* a, int now)
{
    int free;

    free = 0;
    for (int i = 0; i < TRIPS; ++i)
    {
        if (sMove.trip[i].actor == a && sMove.trip[i].t)
            return 1;
        if (!sMove.trip[i].t)
            free = i;
    }
    if (now)
    {
        sMove.trip[free].actor = a;
        sMove.trip[free].t = 24;
    }
    return 0;
}

/* Into one, out of the other. 1: it went */
static int Move_Through(PlayState* play, Actor* a, f32 speed)
{
    __typeof__(&sMove.pair[0]) p;
    f32 x;
    f32 z;
    f32 ahead;
    f32 side;
    s16 turn;
    f32 vx;

    for (int i = 0; i < PAIRS; ++i)
    {
        p = &sMove.pair[i];
        if (p->life < 10 || p->life > PORTAL_LIFE - 8)
            continue;
        for (int k = 0; k < 2; ++k)
        {
            x = a->world.pos.x - p->pos[k].x;
            z = a->world.pos.z - p->pos[k].z;
            ahead = x * Math_SinS(p->yaw[k]) + z * Math_CosS(p->yaw[k]);
            side = x * Math_CosS(p->yaw[k]) - z * Math_SinS(p->yaw[k]);
            if (fabsf(ahead) > 9.f + speed * 0.6f || fabsf(side) > 30.f || fabsf(a->world.pos.y + 20.f - p->pos[k].y - PORTAL_HIGH) > 62.f)
                continue;
            if (Move_Tripped(a, 1))
                return 0;
            /* What goes in at the front comes out at the front of the other */
            turn = (s16)(p->yaw[!k] - p->yaw[k] + (ahead > 0.f ? 0x8000 : 0));
            a->world.pos = Wild_Ahead(&p->pos[!k], p->yaw[!k], 22.f + speed * 0.5f, a->world.pos.y - p->pos[k].y);
            a->world.rot.y += turn;
            a->shape.rot.y += turn;
            vx = a->velocity.x;
            a->velocity.x = vx * Math_CosS(turn) + a->velocity.z * Math_SinS(turn);
            a->velocity.z = a->velocity.z * Math_CosS(turn) - vx * Math_SinS(turn);
            a->prevPos = a->world.pos;
            Pack_Burst(&a->world.pos, PART_STAR, 8, 4.f, kPortals[i][!k]);
            Zany_SoundAt(play, &a->world.pos, NA_SE_EV_LINK_WARP_OUT);
            return 1;
        }
    }
    return 0;
}

static void Move_Portals(PlayState* play, Player* link)
{
    __typeof__(&sMove.pair[0]) p;

    for (int i = 0; i < TRIPS; ++i)
    {
        if (sMove.trip[i].t)
            sMove.trip[i].t--;
    }
    for (int i = 0; i < PAIRS; ++i)
    {
        p = &sMove.pair[i];
        if (p->life)
        {
            p->life--;
            continue;
        }
        if ((sMove.frames + i * 17) % 30 || !gChaosState.ctrl)
            continue;
        /* One of them in his way, the other wherever */
        p->pos[0] = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 120.f, 0.f);
        p->pos[0].y = Brawl_FloorAt(play, &p->pos[0], 60.f);
        if (fabsf(p->pos[0].y - link->actor.world.pos.y) > 60.f || Brawl_Blocked(play, &link->actor.world.pos, &p->pos[0]))
        {
            if (!Zany_SpotSeen(play, 90.f, 170.f, &p->pos[0]))
                continue;
        }
        if (!Zany_SpotSeen(play, 220.f, 430.f, &p->pos[1]) && !Zany_SpotSeen(play, 100.f, 220.f, &p->pos[1]))
            continue;
        p->yaw[0] = Wild_Yaw(&p->pos[0], &link->actor.world.pos);
        p->yaw[1] = Wild_Yaw(&p->pos[1], &link->actor.world.pos);
        p->life = PORTAL_LIFE;
        PlaySound(NA_SE_IT_GOODS_APPEAR);
    }
    if (gChaosState.ctrl && Pack_Free(link) && Move_Through(play, &link->actor, LINK_SPEED(link)))
    {
        ChaosBase_Fling(link->actor.shape.rot.y, 5.f, 6);
        ChaosBase_Flash(2);
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a))
            Move_Through(play, a, a->speed);
    }
    EACH_ACTOR(a, play, ACTORCAT_EXPLOSIVE)
    {
        if (a != link->heldActor && !a->parent)
            Move_Through(play, a, a->speed);
    }
    EACH_ACTOR(a, play, ACTORCAT_ITEMACTION)
    {
        if (a->id == ACTOR_EN_ARROW && !a->parent)
            Move_Through(play, a, a->speed);
    }
}

static void Move_DrawPortals(PlayState* play)
{
    __typeof__(&sMove.pair[0]) p;
    Vec3f pos;
    MtxF f;
    MtxF swirl;
    f32 k;

    for (int i = 0; i < PAIRS; ++i)
    {
        p = &sMove.pair[i];
        if (!p->life)
            continue;
        k = p->life > PORTAL_LIFE - 8 ? (PORTAL_LIFE - p->life) / 8.f : p->life < 8 ? p->life / 8.f : 1.f;
        for (int n = 0; n < 2; ++n)
        {
            pos = p->pos[n];
            pos.y += PORTAL_HIGH;
            if (Brawl_Outside(play, &pos, 80.f))
                continue;
            K3_Begin(play, 0);
            K3_Frame(&f, &pos, 0, p->yaw[n], 0, 1.f);
            K3_ModelR(K3M_PORTAL_RING, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, 1.f, kPortals[i][n]);
            /* Only its ring where it would hide him */
            if (Zany_InTheWay(play, &pos, 75.f))
                continue;
            for (int s = 0; s < 2; ++s)
            {
                /* Two whirls, one deeper than the other, squeezed into its oval */
                Matrix_Push();
                Matrix_Put(&f);
                Matrix_Scale(0.68f * k, 0.94f * k, 1.f, MTXMODE_APPLY);
                Matrix_RotateZS((s16)(sMove.frames * (s ? 0x700 : 0x400)), MTXMODE_APPLY);
                Matrix_Get(&swirl);
                Matrix_Pop();
                K3_ModelR(K3M_PORTAL_SWIRL, &swirl, 0.f, 0.f, s ? 1.f : -0.5f, 0, 0, 0, s ? 0.62f : 1.f, s ? 0.62f : 1.f, 1.f, s ? 0xffffffff : kPortals[i][n]);
            }
            K3_Begin(play, 1);
            K3_Halo(&pos, 170.f * k, (kPortals[i][n] & ~0xffu) | 0x68);
        }
    }
}

/*
 * The hooks
 */
static int Move_CanPick(PlayState* play, int effect)
{
    return 1;
}

static void Move_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_BOUNCY_CASTLE:
        memset(sMove.all, 0, sizeof(sMove.all));
        sMove.bounces = sMove.rest = 0;
        sMove.dent = sMove.dentV = 0.f;
        break;
    case CHAOS_FIRECRACKER_SHOES:
        sMove.steps = sMove.idle = 0;
        sMove.walked = 0.f;
        break;
    case CHAOS_LOG_ROLLING:
        sMove.onLog = 0;
        break;
    case CHAOS_FLYING_CARPET:
        sMove.flying = sMove.dump = 0;
        sMove.carpetWait = FPS;
        sMove.carpet = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -200.f, 90.f);
        sMove.carpetYaw = link->actor.shape.rot.y;
        break;
    case CHAOS_ROPE_SWING:
        sMove.hang = sMove.ropeLeft = 0;
        break;
    case CHAOS_SHUFFLEBOARD:
        sMove.charging = sMove.sliding = 0;
        sMove.aim = link->actor.shape.rot.y;
        break;
    case CHAOS_FALLING_UP:
        sMove.fall = 0;
        sMove.fallWait = 2 * FPS;
        break;
    case CHAOS_TURNTABLE:
        sMove.midSet = 0;
        break;
    case CHAOS_LOOSE_PORTALS:
        memset(sMove.pair, 0, sizeof(sMove.pair));
        memset(sMove.trip, 0, sizeof(sMove.trip));
        break;
    }
}

static void Move_NewScene(void)
{
    memset(sMove.all, 0, sizeof(sMove.all));
    memset(sMove.pair, 0, sizeof(sMove.pair));
    memset(sMove.trip, 0, sizeof(sMove.trip));
    sMove.onLog = sMove.flying = sMove.dump = sMove.hang = sMove.ropeLeft = sMove.sliding = sMove.charging = sMove.fall = sMove.midSet = sMove.feetSet = 0;
    sMove.carpetWait = FPS;
    if (sMove.fallWait < 2 * FPS)
        sMove.fallWait = 2 * FPS;
    if (GET_PLAYER(gPlay))
        sMove.carpet = GET_PLAYER(gPlay)->actor.world.pos;
}

static void Move_Update(PlayState* play, Player* link)
{
    sMove.frames++;
    if (Move_On(CHAOS_BOUNCY_CASTLE))
        Move_Castle(play, link);
    if (Move_On(CHAOS_FIRECRACKER_SHOES))
        Move_Crackers(play, link);
    if (Move_On(CHAOS_LOG_ROLLING))
        Move_Log(play, link);
    if (Move_On(CHAOS_FLYING_CARPET))
        Move_Carpet(play, link);
    if (Move_On(CHAOS_ROPE_SWING))
        Move_Rope(play, link);
    if (Move_On(CHAOS_SHUFFLEBOARD))
        Move_Puck(play, link);
    if (Move_On(CHAOS_FALLING_UP))
        Move_FallUp(play, link);
    if (Move_On(CHAOS_TURNTABLE))
        Move_Turn(play, link);
    if (Move_On(CHAOS_LOOSE_PORTALS))
        Move_Portals(play, link);
}

static void Move_LinkMatrix(Actor* link, PlayState* play)
{
    sMove.feetSet = 0;
    if (Move_On(CHAOS_LOG_ROLLING) && sMove.onLog)
        Matrix_RotateZS(sMove.sway, MTXMODE_APPLY);
    if (Move_On(CHAOS_FLYING_CARPET) && sMove.flying)
        Matrix_RotateZS(sMove.bank, MTXMODE_APPLY);
    if (Move_On(CHAOS_ROPE_SWING) && sMove.hang)
    {
        /* In line with the rope, from his hands */
        f32 x = sMove.hook.x - link->world.pos.x;
        f32 z = sMove.hook.z - link->world.pos.z;
        s16 yaw = link->shape.rot.y;
        f32 ahead = x * Math_SinS(yaw) + z * Math_CosS(yaw);
        f32 side = x * Math_CosS(yaw) - z * Math_SinS(yaw);

        Matrix_RotateXS(Wild_Way(ahead, ROPE), MTXMODE_APPLY);
        Matrix_RotateZS(-Wild_Way(side, ROPE), MTXMODE_APPLY);
    }
    if (Move_On(CHAOS_FALLING_UP) && sMove.fall)
    {
        /* Head over heels as he goes */
        s16 over = (s16)Wild_Clamp((FALL_FRAMES - sMove.fall) * 0x600, 0.f, 0x7fff);

        Matrix_Translate(0.f, HIPS, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(over, MTXMODE_APPLY);
        Matrix_Translate(0.f, -HIPS, 0.f, MTXMODE_APPLY);
    }
}

static void Move_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    int side;

    side = limbIndex == LIMB_L_THIGH || limbIndex == LIMB_L_SHIN || limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_L_FOREARM ? 1 : -1;
    if (Move_On(CHAOS_FIRECRACKER_SHOES) && (limbIndex == LIMB_L_FOOT || limbIndex == LIMB_R_FOOT))
    {
        K3_LimbFrame(&sMove.foot[limbIndex == LIMB_R_FOOT], pos, rot);
        sMove.feetSet = 1;
    }
    if (Move_On(CHAOS_LOG_ROLLING) && sMove.onLog)
        Move_LogLimb(limbIndex, rot);
    if (Move_On(CHAOS_FLYING_CARPET) && sMove.flying)
    {
        /* Knees bent, arms out */
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = (s16)(-side * 0x2c00 + sMove.bank / 2);
            rot->z = 0x400;
        }
    }
    if (Move_On(CHAOS_ROPE_SWING) && sMove.hang)
    {
        switch (limbIndex)
        {
        case LIMB_L_SHOULDER:
        case LIMB_R_SHOULDER:
            rot->x = 0;
            rot->y = side * 0x500;
            rot->z = side > 0 ? 0x7400 : 0x6c00;
            break;
        case LIMB_L_FOREARM:
        case LIMB_R_FOREARM:
            rot->x = rot->y = 0;
            rot->z = 0x800;
            break;
        case LIMB_L_THIGH:
        case LIMB_R_THIGH:
            /* Around the rope with his knees */
            rot->x = 0;
            rot->y = -side * 0x300;
            rot->z = -0x1800;
            break;
        case LIMB_L_SHIN:
        case LIMB_R_SHIN:
            rot->x = rot->y = 0;
            rot->z = 0x2c00;
            break;
        }
    }
    if (Move_On(CHAOS_FALLING_UP) && sMove.fall && (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER))
    {
        rot->x = 0;
        rot->y = -side * 0x3000;
        rot->z = (s16)(0x2000 + side * Math_SinS((s16)(sMove.frames * 0x1300)) * 0x1800);
    }
    if (Move_On(CHAOS_SHUFFLEBOARD) && sMove.sliding && (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER))
    {
        rot->x = 0;
        rot->y = -side * 0x2800;
        rot->z = 0;
    }
}

static void Move_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Move_On(CHAOS_BOUNCY_CASTLE))
        Move_DrawCastle(play, link);
    if (Move_On(CHAOS_FIRECRACKER_SHOES))
        Move_DrawCrackers(play);
    if (Move_On(CHAOS_LOG_ROLLING) && sMove.onLog)
        Move_DrawLog(play, link);
    if (Move_On(CHAOS_FLYING_CARPET))
        Move_DrawCarpet(play);
    if (Move_On(CHAOS_ROPE_SWING) && (sMove.hang || sMove.ropeLeft))
        Move_DrawRope(play, link);
    if (Move_On(CHAOS_SHUFFLEBOARD))
        Move_DrawPuck(play, link);
    if (Move_On(CHAOS_TURNTABLE) && sMove.midSet)
        Move_DrawRecord(play);
    if (Move_On(CHAOS_LOOSE_PORTALS))
        Move_DrawPortals(play);
}

const ChaosPart kZanyMoves = {
    .canPick    = Move_CanPick,
    .start      = Move_Start,
    .update     = Move_Update,
    .newScene   = Move_NewScene,
    .linkMatrix = Move_LinkMatrix,
    .limb       = Move_Limb,
    .drawWorld  = Move_DrawWorld,
};
