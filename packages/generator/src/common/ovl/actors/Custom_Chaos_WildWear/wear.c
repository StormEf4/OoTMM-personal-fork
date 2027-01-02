/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * what Link wears, sits in or is stuck in. Snowball Link, Stilts, Overpacked,
 * Paper Plane, Sleepy Link, Bad Beans, Office Chair, Bucket Head and Stuck in
 * a Pot.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define SNOW_START      13.f            /* Snowball Link: the ball's radius at first, and at most */
#define SNOW_MAX        62.f
#define STILT           4500.f          /* Stilts: how much taller, in his own units (100 of them are 1 of the world's) */
#define FALL_FRAMES     (7 * FPS / 2)   /* ...and how long he lies flat on his face */
#define PIECES          6               /* Overpacked: what is in the tower */
#define DROP_FRAMES     (3 * FPS)       /* ...and how long it lies around */
#define AWAKE_FRAMES    (15 * FPS)      /* Sleepy Link */
#define WAKE_PRESSES    6
#define GAS_WARN        14              /* Bad Beans: frames his stomach grumbles first */
#define PUSH_EVERY      13              /* Office Chair: frames between two kicks */
#define POT_AGAIN       (5 * FPS)       /* Stuck in a Pot */
#define SFX_CREAK       NA_SE_EV_TREE_SWING
#define SFX_CLANG       NA_SE_EV_METAL_BOX_BOUND
#define ALL_C           (L_CBUTTONS | D_CBUTTONS | R_CBUTTONS)

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     spin;
}
WearPiece;

static struct
{
    u16         frames;
    MtxF        head;
    u8          headSet;
    /* Snowball Link */
    f32         snow;           /* 0: no ball */
    s16         snowYaw;
    s16         snowSpin;
    u8          snowWait;       /* Enemies aren't hit twice at once */
    /* Stilts */
    u16         fall;           /* Frames until he stands again */
    u8          bump;
    /* Overpacked */
    f32         lean;           /* Radians, to his right */
    f32         leanV;
    s16         lastYaw;
    u16         dropped;
    WearPiece   pieces[PIECES];
    /* Paper Plane */
    u8          plane;
    u8          planeAge;
    s16         bank;
    /* Sleepy Link */
    u16         awake;
    u8          asleep;
    u8          presses;
    u16         sleptFor;
    /* Bad Beans */
    u16         gas;
    /* Office Chair */
    WildGlide   chair;
    u8          sitting;
    u8          pushWait;
    s16         turn;           /* The seat's, from where he faces */
    f32         turnV;
    /* Bucket Head */
    u8          bonks;
    u8          bonkWait;
    /* Stuck in a Pot */
    u8          pot;            /* It is on him */
    u16         potWait;
    f32         potUp;          /* How high above him it still is */
    f32         potV;
}
sWear;

static int Wear_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Snowball Link
 */
static void Wear_SnowBurst(Player* link, int wall)
{
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y += sWear.snow;
    Pack_Burst(&pos, PART_SMOKE, 14, sWear.snow * 0.12f, 0xffffffe0);
    Pack_Burst(&pos, PART_CONFETTI, 18, sWear.snow * 0.16f, 0xe8f4ffff);
    Pack_Burst(&pos, PART_STAR, 6, sWear.snow * 0.1f, 0xc0e8ffff);
    PlaySound(NA_SE_EV_ICE_BROKEN);
    if (wall)
    {
        Pack_Quake(gPlay, 5, 10);
        PlaySound(SFX_THUD);
        ChaosBase_Fling(sWear.snowYaw + 0x8000, 7.f, 7);
        Pack_Voice(link, VOICE_DAMAGE);
    }
    sWear.snow = 0.f;
}

static void Wear_Snowball(PlayState* play, Player* link)
{
    Input* input;
    Vec3f from;
    Vec3f to;
    f32 speed;

    if (sWear.snowWait)
        sWear.snowWait--;
    if (sWear.snow == 0.f)
    {
        if (!gPackEv.rolled || !gChaosState.ctrl)
            return;
        sWear.snow = SNOW_START;
        sWear.snowYaw = link->actor.shape.rot.y;
        sWear.snowSpin = 0;
        PlaySound(SFX_SKIP);
    }
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        Wear_SnowBurst(link, 0);
        return;
    }
    /* Off it goes: the stick only bends its way */
    input = Wild_Input(play);
    if (Brawl_StickAmount(input) > 20.f)
        Math_ScaledStepToS(&sWear.snowYaw, Brawl_StickYaw(play, input), (s16)(0x380 - (int)(sWear.snow * 6.f)));
    Brawl_BlockInput(input);
    Brawl_StickWorld(play, input, sWear.snowYaw, 70.f);
    speed = 4.f + sWear.snow * 0.09f;
    Brawl_Push(link, sWear.snowYaw, speed);
    Wild_Safe(link);
    if (gPackEv.ground && sWear.snow < SNOW_MAX)
        sWear.snow += 0.32f;
    sWear.snowSpin += (s16)((speed + 5.f) / sWear.snow * 10430.f);
    if (sWear.frames % 8 == 0)
        PlaySound(NA_SE_PL_WALK_SAND);
    if (sWear.frames % 3 == 0)
    {
        from = Pack_Ahead(&link->actor.world.pos, sWear.snowYaw, -sWear.snow * 0.6f, 4.f);
        to.x = to.z = 0.f;
        to.y = 1.2f;
        Pack_Particle(&from, &to, PART_SMOKE, 14, 0xf4faffc0);
    }
    /* A wall in its way */
    from = link->actor.world.pos;
    from.y += 28.f;
    to = Pack_Ahead(&from, sWear.snowYaw, sWear.snow * 0.55f + 16.f, 0.f);
    if (Pack_Blocked(play, &from, &to))
    {
        Wear_SnowBurst(link, 1);
        return;
    }
    /* Whoever is in its way */
    if (sWear.snowWait)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > sWear.snow + 22.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > sWear.snow * 2.f)
            continue;
        sWear.snowWait = 9;
        PlaySound(SFX_THUD);
        Pack_Blast(play, &a->world.pos);
        Wild_Hit(play, a);
        Brawl_Knock(a, sWear.snowYaw, 90.f);
        break;
    }
}

static void Wear_DrawSnow(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y += sWear.snow * 0.93f;
    K3_Frame(&f, &pos, sWear.snowSpin, sWear.snowYaw, 0, sWear.snow / 10.f);
    K3_Begin(play, 0);
    K3_Model(K3M_SNOWBALL, &f, 0);
}

/*
 * Stilts
 */
static f32 Wear_Ceiling(PlayState* play, Player* link, f32 up)
{
    CollisionPoly* poly;
    Vec3f a;
    Vec3f b;
    Vec3f hit;
    s32 bgId;

    a = link->actor.world.pos;
    a.y += 20.f;
    b = a;
    b.y = link->actor.world.pos.y + up;
    if (BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &poly, 0, 0, 1, 1, &bgId))
        return hit.y - link->actor.world.pos.y;
    return up;
}

static f32 Wear_Height(Player* link)
{
    return link->actor.focus.pos.y - link->actor.world.pos.y;
}

static void Wear_Stilts(PlayState* play, Player* link)
{
    Actor* a;
    f32 tall;
    f32 room;

    if (sWear.bump)
        sWear.bump--;
    if (!gChaosState.ctrl)
        return;
    if (sWear.fall)
    {
        sWear.fall--;
        Brawl_BlockInput(Wild_Input(play));
        Brawl_Hold(&link->actor);
        if (sWear.fall == FALL_FRAMES - 7)
        {
            PlaySound(SFX_THUD);
            PlaySound(NA_SE_EV_WOODPLATE_BOUND);
            Pack_Quake(play, 4, 8);
            Pack_Voice(link, VOICE_GROAN);
        }
        return;
    }
    if (Brawl_HitPending(link))
    {
        /* The small ones run through between them */
        a = link->cylinder.base.ac;
        if (a && a->update && a->category == ACTORCAT_ENEMY && a->focus.pos.y - link->actor.world.pos.y < 40.f)
        {
            Brawl_CancelHit(link);
            link->cylinder.base.acFlags &= ~AC_HIT;
        }
    }
    if (gPackEv.hit)
    {
        sWear.fall = FALL_FRAMES;
        Pack_Note(play, "Timber!", 0xffd080ff);
        PlaySound(NA_SE_EV_TREE_SWING);
        Pack_Voice(link, VOICE_FALL);
        return;
    }
    if (LINK_SPEED(link) > 1.f && sWear.frames % 11 == 0)
        PlaySound(NA_SE_EV_WOOD_BOUND);
    /* His head hits what is lower than he is now: no way through */
    tall = 45.f + (Wear_Height(link) > 70.f ? 62.f : 46.f);
    room = Wear_Ceiling(play, link, tall);
    if (room >= tall - 1.f)
        return;
    if (!sWear.bump)
    {
        sWear.bump = 16;
        PlaySound(NA_SE_PL_BODY_HIT);
        Pack_Burst(&link->actor.focus.pos, PART_STAR, 7, 3.f, 0xffe060ff);
        Pack_Voice(link, VOICE_DAMAGE);
    }
    LINK_SPEED(link) = 0.f;
    Brawl_Push(link, LINK_YAW(link) + 0x8000, 7.f);
}

/* 0: up; 1: flat on his face */
static f32 Wear_Fallen(void)
{
    f32 k;

    if (!sWear.fall)
        return 0.f;
    if (sWear.fall > FALL_FRAMES - 8)
    {
        k = (FALL_FRAMES - sWear.fall) / 8.f;
        return k * k;
    }
    return sWear.fall < 14 ? sWear.fall / 14.f : 1.f;
}

static void Wear_DrawStilts(PlayState* play, Player* link)
{
    static const u8 kFeet[2] = { BP_L_FOOT, BP_R_FOOT };
    MtxF f;
    Vec3f pos;
    f32 k;

    K3_Begin(play, 0);
    k = Wear_Fallen();
    for (int i = 0; i < 2; ++i)
    {
        pos = link->bodyPartsPos[kFeet[i]];
        pos.y -= 2.f * (1.f - k);
        K3_Frame(&f, &pos, (s16)(0x4000 * k), link->actor.shape.rot.y, (s16)((i ? 0x240 : -0x240) * (1.f - k)), 1.f);
        K3_Model(K3M_STILT, &f, 0);
    }
}

/*
 * Overpacked
 */
static const struct
{
    u8  model;
    u8  high;           /* How much of the tower it is */
    u8  size;           /* Tenths of the model's */
    s8  turn;
}
kPieces[PIECES] = {
    { K3M_CRATE,        13, 13, 6 },
    { K3M_BEDROLL,      8,  12, -10 },
    { K3M_CHEST,        11, 10, 0 },
    { K3M_CLAY_POT,     13, 4,  0 },
    { K3M_CRATE,        9,  9,  -14 },
    { K3M_LANTERN,      9,  10, 20 },
};

static void Wear_PieceAt(Player* link, int n, Vec3f* pos, s16* roll)
{
    f32 a;
    f32 side;
    f32 up;

    *pos = Pack_Ahead(&link->bodyPartsPos[9], link->actor.shape.rot.y, -11.f, -13.f);
    side = up = 0.f;
    a = 0.f;
    for (int i = 0; i <= n; ++i)
    {
        /* Each leans a little more than the one under it */
        a = sWear.lean * (0.25f + 0.34f * i) + 0.03f * Math_SinS((s16)(sWear.frames * 0x700 + i * 0x2000));
        if (i == n)
            break;
        side += Math_SinS((s16)(a * 10430.f)) * kPieces[i].high;
        up += Math_CosS((s16)(a * 10430.f)) * kPieces[i].high;
    }
    pos->x += Math_CosS(link->actor.shape.rot.y) * -side;
    pos->z += Math_SinS(link->actor.shape.rot.y) * side;
    pos->y += up;
    *roll = (s16)(a * 10430.f);
}

static void Wear_Pack(PlayState* play, Player* link)
{
    WearPiece* p;
    s16 turned;
    s16 roll;
    f32 floor;

    if (sWear.dropped)
    {
        sWear.dropped--;
        for (int i = 0; i < PIECES; ++i)
        {
            p = &sWear.pieces[i];
            p->pos.x += p->vel.x;
            p->pos.y += p->vel.y;
            p->pos.z += p->vel.z;
            p->vel.y -= 1.2f;
            floor = Pack_FloorAt(play, &p->pos, 30.f);
            if (floor > p->pos.y)
            {
                p->pos.y = floor;
                if (p->vel.y < -4.f)
                    PlaySound(i & 1 ? NA_SE_EV_WOOD_BOUND : NA_SE_EV_WOODPLATE_BOUND);
                p->vel.y = p->vel.y < -3.f ? -p->vel.y * 0.35f : 0.f;
                p->vel.x *= 0.6f;
                p->vel.z *= 0.6f;
                p->spin = 0;
            }
        }
        if (!sWear.dropped)
        {
            PlaySound(SFX_POP);
            sWear.lean = sWear.leanV = 0.f;
        }
        sWear.lastYaw = link->actor.shape.rot.y;
        return;
    }
    turned = link->actor.shape.rot.y - sWear.lastYaw;
    sWear.lastYaw = link->actor.shape.rot.y;
    if (!gChaosState.ctrl || !Pack_Free(link))
        turned = 0;
    /* It wants to go on as it was going */
    sWear.leanV += turned * (0.35f + LINK_SPEED(link) * 0.14f) * 0.000019f;
    sWear.leanV -= sWear.lean * 0.05f;
    sWear.leanV *= 0.93f;
    sWear.lean += sWear.leanV;
    if (fabsf(sWear.lean) > 0.35f && sWear.frames % 10 == 0)
        PlaySound(SFX_CREAK);
    if (fabsf(sWear.lean) < 0.62f || !Pack_Standing(link))
        return;
    for (int i = 0; i < PIECES; ++i)
    {
        p = &sWear.pieces[i];
        Wear_PieceAt(link, i, &p->pos, &roll);
        p->vel.x = Math_CosS(link->actor.shape.rot.y) * (sWear.lean > 0.f ? -1.f : 1.f) * (1.f + i * 1.1f) + Pack_RandF(-1.f, 1.f);
        p->vel.z = Math_SinS(link->actor.shape.rot.y) * (sWear.lean > 0.f ? 1.f : -1.f) * (1.f + i * 1.1f) + Pack_RandF(-1.f, 1.f);
        p->vel.y = Pack_RandF(1.f, 4.f);
        p->spin = (s16)Pack_Rand(0x10000);
    }
    sWear.dropped = DROP_FRAMES;
    Pack_Trip(play, link);
    PlaySound(NA_SE_EV_WOODBOX_BREAK);
    Pack_Quake(play, 4, 10);
    Pack_Note(play, "Crash!", 0xffc060ff);
}

static void Wear_DrawPack(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    s16 roll;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < PIECES; ++i)
    {
        k = kPieces[i].size / 10.f;
        if (sWear.dropped)
            K3_Frame(&f, &sWear.pieces[i].pos, sWear.pieces[i].spin ? (s16)(sWear.dropped * 0x900) : 0, sWear.pieces[i].spin + i * 0x2300, 0, k);
        else
        {
            Wear_PieceAt(link, i, &pos, &roll);
            K3_Frame(&f, &pos, 0, link->actor.shape.rot.y + kPieces[i].turn * 0x100, roll, k);
        }
        K3_Model(kPieces[i].model, &f, 0);
    }
}

/*
 * Paper Plane
 */
static void Wear_Plane(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    Vec3f vel;
    s16 before;

    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sWear.plane = 0;
        return;
    }
    if (!sWear.plane)
    {
        if (gPackEv.ground || !(gPackEv.jumped || gPackEv.airFrames > 3))
            return;
        sWear.plane = 1;
        sWear.planeAge = 0;
        sWear.bank = 0;
        PlaySound(NA_SE_EN_BUBLE_WING);
        PlaySound(SFX_SKIP);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 8, 3.f, 0xf0fff0ff);
    }
    if (gPackEv.ground)
    {
        /* Unfolded again */
        sWear.plane = 0;
        PlaySound(SFX_SKIP);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 10, 3.f, 0xf0fff0ff);
        return;
    }
    if (sWear.planeAge < 255)
        sWear.planeAge++;
    input = Wild_Input(play);
    before = LINK_YAW(link);
    if (Brawl_StickAmount(input) > 15.f)
        Math_ScaledStepToS(&LINK_YAW(link), Brawl_StickYaw(play, input), 0x480);
    Math_ScaledStepToS(&sWear.bank, (s16)((s16)(LINK_YAW(link) - before) * 10), 0x500);
    Brawl_Turn(link, LINK_YAW(link));
    LINK_SPEED(link) = 9.5f;
    /* A puff under its wings first, then down very slowly, on a little wave */
    link->actor.velocity.y = sWear.planeAge < 9 ? 4.5f : -1.3f + 0.9f * Math_SinS((s16)(sWear.planeAge * 0x700));
    ChaosBase_SafeFall();
    Brawl_BlockInput(input);
    if (sWear.frames & 1)
        return;
    pos = Pack_Ahead(&link->actor.world.pos, LINK_YAW(link), -20.f, 30.f);
    vel.x = vel.y = vel.z = 0.f;
    Pack_Particle(&pos, &vel, PART_SMOKE, 10, 0xffffff50);
}

static void Wear_DrawPlane(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y += 32.f;
    K3_Frame(&f, &pos, (s16)(-link->actor.velocity.y * 0x260), LINK_YAW(link), -sWear.bank, 1.3f);
    K3_Begin(play, 0);
    K3_Model(K3M_PAPER_PLANE, &f, 0);
}

/*
 * Sleepy Link
 */
static void Wear_Sleepy(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;

    if (!sWear.asleep)
    {
        if (!gChaosState.ctrl)
            return;
        if (sWear.awake)
            sWear.awake--;
        if (sWear.awake == FPS)
            Pack_Voice(link, VOICE_GROAN);          /* A yawn first */
        if (sWear.awake || !Pack_Standing(link))
            return;
        sWear.asleep = 1;
        sWear.presses = 0;
        sWear.sleptFor = 0;
    }
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    sWear.sleptFor++;
    if (input->press.button & A_BUTTON)
    {
        sWear.presses++;
        PlaySound(SFX_CURSOR);
    }
    Brawl_BlockInput(input);
    if (sWear.presses >= WAKE_PRESSES || gPackEv.hit || (link->stateFlags1 & P1_WATER))
    {
        /* Pop */
        sWear.asleep = 0;
        sWear.awake = AWAKE_FRAMES;
        pos = link->bodyPartsPos[BP_HEAD];
        Pack_Burst(&pos, PART_BUBBLE, 8, 2.5f, 0xd0f0ffff);
        PlaySound(SFX_POP);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    if (Pack_Standing(link))
        Brawl_Hold(&link->actor);
    if (sWear.sleptFor % 15 == 1)
    {
        pos = link->bodyPartsPos[BP_HEAD];
        pos.x += Pack_RandF(-6.f, 6.f);
        pos.y += 14.f;
        Pack_FloatText(&pos, sWear.sleptFor % 30 == 1 ? "Z" : "z", 0xc0d8ffff, sWear.sleptFor % 30 == 1);
    }
    if (sWear.sleptFor % 40 == 20)
        PlaySound(NA_SE_EN_AWA_BOUND);
}

/* At his nose: it grows as he breathes out */
static void Wear_DrawSnot(PlayState* play)
{
    f32 k;

    k = 130.f + 480.f * (0.5f - 0.5f * Math_CosS((s16)(sWear.sleptFor * 0x666)));
    K3_Begin(play, 1);
    K3_ModelR(K3M_AIR_BUBBLE, &sWear.head, 800.f + k * 0.45f, -110.f + k * 0.3f, 70.f, 0, 0, 0, k / 40.f, k / 40.f, k / 40.f, 0xc8ecffb0);
}

/*
 * Bad Beans
 */
static void Wear_Beans(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;
    s16 yaw;
    s16 back;

    if (!gChaosState.ctrl)
        return;
    if (sWear.gas > 1 || (sWear.gas == 1 && Pack_Free(link)))
        sWear.gas--;
    if (sWear.gas > GAS_WARN)
        return;
    if (sWear.gas == GAS_WARN)
    {
        PlaySound(NA_SE_EV_FROG_CRY_0);
        Pack_Voice(link, VOICE_GROAN);
    }
    if (sWear.gas)
        return;
    sWear.gas = 3 * FPS + Pack_Rand(3 * FPS);
    yaw = link->actor.shape.rot.y;
    PlaySound(NA_SE_EN_AWA_BREAK);
    PlaySound(NA_SE_IT_BOMB_UNEXPLOSION);
    ChaosBase_Fling(yaw, 15.f, 9);
    if (gPackEv.ground)
        link->actor.velocity.y = 5.f;
    ChaosBase_SafeFall();
    Pack_Quake(play, 3, 8);
    for (int i = 0; i < 22; ++i)
    {
        back = yaw + 0x8000 + (s16)Pack_Rand(0x3400) - 0x1a00;
        pos = Pack_Ahead(&link->bodyPartsPos[BP_WAIST], yaw, -6.f, -2.f);
        vel.x = Math_SinS(back) * Pack_RandF(2.f, 9.f);
        vel.y = Pack_RandF(-0.5f, 2.f);
        vel.z = Math_CosS(back) * Pack_RandF(2.f, 9.f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 24 + Pack_Rand(16), (i & 1) ? 0x90c040d0 : 0x508020c0);
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 190.f)
            continue;
        back = Wild_Yaw(&link->actor.world.pos, &a->world.pos) - (s16)(yaw + 0x8000);
        if (back > 0x3000 || back < -0x3000)
            continue;
        Wild_Stun(a, 3 * FPS);
        Pack_FloatText(&a->focus.pos, "Ugh!", 0xa0e050ff, 1);
    }
}

/*
 * Office Chair
 */
static void Wear_Chair(PlayState* play, Player* link)
{
    Input* input;
    f32 speed;
    s16 yaw;

    sWear.sitting = gChaosState.ctrl && Pack_Standing(link) && !link->heldActor;
    if (!sWear.sitting)
    {
        sWear.chair.x = sWear.chair.z = 0.f;
        return;
    }
    input = Wild_Input(play);
    if (sWear.pushWait)
        sWear.pushWait--;
    if (Brawl_StickAmount(input) > 20.f && !sWear.pushWait)
    {
        /* A kick, and off he rolls */
        yaw = Brawl_StickYaw(play, input);
        sWear.chair.x = sWear.chair.x * 0.8f + Math_SinS(yaw) * 6.f;
        sWear.chair.z = sWear.chair.z * 0.8f + Math_CosS(yaw) * 6.f;
        sWear.pushWait = PUSH_EVERY;
        sWear.turnV += Pack_RandF(-900.f, 900.f);
        PlaySound(SFX_SKIP);
        if (!(input->cur.button & Z_TRIG))
            Brawl_Turn(link, yaw);
    }
    speed = sqrtf(sWear.chair.x * sWear.chair.x + sWear.chair.z * sWear.chair.z);
    if (speed > 13.f)
    {
        sWear.chair.x *= 13.f / speed;
        sWear.chair.z *= 13.f / speed;
    }
    if (speed > 2.f)
        PlaySound(SFX_LOOP(NA_SE_EV_ROLL_STAND));
    if (Wild_Glide(link, &sWear.chair, 0.982f, 0.85f))
    {
        sWear.turnV += Pack_RandF(0.f, 1.f) < 0.5f ? -speed * 600.f : speed * 600.f;
        PlaySound(SFX_CLANG);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 6, 3.f, 0xffe880ff);
        if (speed > 8.f)
            Pack_Voice(link, VOICE_DAMAGE);
    }
    sWear.turn += (s16)sWear.turnV;
    sWear.turnV *= 0.95f;
    if (fabsf(sWear.turnV) < 300.f)
        Math_ScaledStepToS(&sWear.turn, 0, 0x200);
    Brawl_SetStick(input, 0, 0);
    /* Whoever he rolls into */
    if (speed < 5.f)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 42.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 40.f)
            continue;
        yaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
        Brawl_Knock(a, yaw, speed * 9.f);
        Wild_Stun(a, FPS);
        sWear.chair.x -= Math_SinS(yaw) * speed * 1.2f;
        sWear.chair.z -= Math_CosS(yaw) * speed * 1.2f;
        PlaySound(SFX_THUD);
        break;
    }
}

static void Wear_DrawChair(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;

    k = (link->bodyPartsPos[BP_WAIST].y - link->actor.world.pos.y) / 22.f;
    K3_Frame(&f, &link->actor.world.pos, 0, link->actor.shape.rot.y + sWear.turn, 0, Wild_Clamp(k, 0.6f, 1.3f));
    K3_Begin(play, 0);
    K3_Model(K3M_OFFICE_CHAIR, &f, 0);
}

/*
 * Bucket Head
 */
static void Wear_Bucket(PlayState* play, Player* link)
{
    static const char* const kSays[] = { "BONK! 2 more", "BONK! 1 more", "Free!" };
    Vec3f pos;

    if (sWear.bonkWait)
        sWear.bonkWait--;
    if (sWear.bonkWait || !gChaosState.ctrl || !Pack_Rolling(link) || !(link->actor.bgCheckFlags & BGCHECKFLAG_WALL))
        return;
    sWear.bonkWait = 22;
    sWear.bonks++;
    PlaySound(SFX_CLANG);
    Pack_Note(play, kSays[(sWear.bonks - 1) % 3], 0xffe060ff);
    pos = link->bodyPartsPos[BP_HEAD];
    Pack_Burst(&pos, PART_STAR, 8, 4.f, 0xffe060ff);
    if (sWear.bonks < 3)
        return;
    pos.y += 10.f;
    Wild_Shards(&pos, 14, 5.f, 0x9098a0ff, 0x606870ff);
    PlaySound(NA_SE_EV_WOODBOX_BREAK);
    Pack_End(CHAOS_BUCKET_HEAD);
}

/* From inside it: a slit between two dents, its rim bright, a bit wider with each bonk */
static void Wear_DrawBucket(PlayState* play, Gfx** dl)
{
    f32 sway;
    f32 open;
    f32 mid;
    f32 top;
    f32 bottom;
    Player* link;

    link = GET_PLAYER(play);
    sway = Math_SinS((s16)(sWear.frames * 0x480)) * (link && LINK_SPEED(link) > 2.f ? 6.f : 1.5f);
    if (sWear.bonkWait > 10)
        sway += (sWear.bonkWait & 2) ? 9.f : -9.f;
    open = 25.f + sWear.bonks * 9.f;
    mid = 122.f + sway;
    top = mid - open;
    bottom = mid + open;
    Art_Gradient(dl, 0, 0, 320, top - 5, 0x0c0e12ff, 0x2a3038ff);
    Art_Gradient(dl, 0, bottom + 5, 320, 240, 0x323a42ff, 0x0a0c10ff);
    /* Brushed steel, its dents; the hoops of the bucket, over the dark */
    Art_Flow(dl, ART_STEEL, 0, 0, 320, top - 5, 0.f, 0.f, 0.4f, 0xb0c8e030);
    Art_Flow(dl, ART_STEEL, 0, bottom + 5, 320, 240, 0.f, 20.f, 0.4f, 0xb0c8e030);
    Art_Gradient(dl, 0, top - 52, 320, top - 44, 0x3c444cff, 0x14181cff);
    Art_Gradient(dl, 0, bottom + 46, 320, bottom + 54, 0x3c444cff, 0x14181cff);
    for (int i = 0; i < 6; ++i)
    {
        Art_Screw(dl, 28.f + i * 53.f, top - 48.f, 3.f);
        Art_Screw(dl, 28.f + i * 53.f, bottom + 50.f, 3.f);
    }
    /* The torn edge */
    Art_Gradient(dl, 0, top - 5, 320, top, 0x2a3038ff, 0x8c98a4ff);
    Art_Gradient(dl, 0, bottom, 320, bottom + 5, 0xa4b0bcff, 0x323a42ff);
    for (int i = 0; i < 11; ++i)
    {
        Art_Triangle(dl, 14.f + i * 29.f, top + 5.f + (i * 7) % 6, 13.f, -6.f - (i * 7) % 6, 0x7c8894ff);
        Art_Triangle(dl, 4.f + i * 31.f, bottom - 4.f - (i * 5) % 5, 13.f, 5.f + (i * 5) % 5, 0x909ca8ff);
    }
    Art_Gradient(dl, 0, top, 320, top + 12, 0x00000090, 0x00000000);
    Art_Gradient(dl, 0, bottom - 9, 320, bottom, 0x00000000, 0x00000070);
}

/*
 * Stuck in a Pot
 */
static void Wear_Pot(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;

    if (!sWear.pot)
    {
        if (!gChaosState.ctrl)
            return;
        if (sWear.potWait)
        {
            sWear.potWait--;
            if (!sWear.potWait)
            {
                sWear.potUp = 260.f;
                sWear.potV = 0.f;
            }
            return;
        }
        /* The next one, from above */
        Pack_Sign(NULL, SIGN_WAVE, -40.f, (s16)(sWear.frames * 0x1000), 0x30180800, 0x804020a0);
        sWear.potV += 2.2f;
        sWear.potUp -= sWear.potV;
        if (sWear.potUp > 0.f)
            return;
        sWear.potUp = 0.f;
        sWear.pot = 1;
        PlaySound(SFX_THUD);
        PlaySound(NA_SE_EV_WOOD_HIT);
        Pack_Voice(link, VOICE_SURPRISE);
        Pack_Quake(play, 3, 6);
        pos = link->actor.world.pos;
        Pack_Burst(&pos, PART_SMOKE, 8, 3.f, 0xc8a070c0);
        return;
    }
    if (Brawl_HitPending(link) && gChaosState.ctrl)
    {
        /* The pot takes it */
        Brawl_CancelHit(link);
        link->cylinder.base.acFlags &= ~AC_HIT;
        link->invincibilityTimer = -20;
        sWear.pot = 0;
        sWear.potWait = POT_AGAIN;
        pos = link->bodyPartsPos[BP_WAIST];
        PlaySound(NA_SE_EV_POT_BROKEN);
        Wild_Shards(&pos, 26, 6.f, 0xc87038ff, 0x8c4820ff);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    /* No hands, and short steps */
    input = Wild_Input(play);
    if (Pack_Free(link))
        Pack_Release(input, B_BUTTON | R_TRIG | ALL_C);
    Pack_SignButtons(B_BUTTON | ALL_C);
    if (Pack_Standing(link) && LINK_SPEED(link) > 3.8f)
        LINK_SPEED(link) = 3.8f;
    if (LINK_SPEED(link) > 1.f && sWear.frames % 12 == 0)
        PlaySound(NA_SE_EV_WOOD_BOUND);
}

static void Wear_DrawPot(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 k;

    pos = link->actor.world.pos;
    /* From his ankles to his chin */
    k = (link->bodyPartsPos[BP_HEAD].y - pos.y - 8.f) / 40.f;
    k = Wild_Clamp(k, 0.55f, 1.4f);
    pos.y += 6.f + sWear.potUp;
    K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, sWear.pot && LINK_SPEED(link) > 1.f ? (s16)(Math_SinS((s16)(sWear.frames * 0xaaa)) * 0x700) : 0, k);
    K3_Begin(play, 0);
    K3_Model(K3M_GREAT_POT, &f, 0);
}

/*
 * The hooks
 */
static int Wear_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    if (effect == CHAOS_STILTS)
        return Wear_Ceiling(play, link, 130.f) >= 128.f;
    return 1;
}

static void Wear_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SNOWBALL_LINK:
        sWear.snow = 0.f;
        sWear.snowWait = 0;
        break;
    case CHAOS_STILTS:
        sWear.fall = 0;
        sWear.bump = 0;
        break;
    case CHAOS_OVERPACKED:
        sWear.lean = sWear.leanV = 0.f;
        sWear.lastYaw = GET_PLAYER(play)->actor.shape.rot.y;
        sWear.dropped = 0;
        break;
    case CHAOS_PAPER_PLANE:
        sWear.plane = 0;
        break;
    case CHAOS_SLEEPY_LINK:
        sWear.awake = 2 * FPS;
        sWear.asleep = 0;
        break;
    case CHAOS_BAD_BEANS:
        sWear.gas = 2 * FPS;
        break;
    case CHAOS_OFFICE_CHAIR:
        sWear.chair.x = sWear.chair.z = 0.f;
        sWear.turn = 0;
        sWear.turnV = 2500.f;
        sWear.pushWait = 0;
        break;
    case CHAOS_BUCKET_HEAD:
        sWear.bonks = 0;
        sWear.bonkWait = 0;
        break;
    case CHAOS_STUCK_IN_A_POT:
        sWear.pot = 0;
        sWear.potWait = 1;
        break;
    }
}

static void Wear_NewScene(void)
{
    sWear.snow = 0.f;
    sWear.fall = 0;
    sWear.dropped = 0;
    sWear.plane = 0;
    sWear.asleep = 0;
    sWear.chair.x = sWear.chair.z = 0.f;
}

static void Wear_Update(PlayState* play, Player* link)
{
    sWear.frames++;
    if (Wear_On(CHAOS_SNOWBALL_LINK))
        Wear_Snowball(play, link);
    if (Wear_On(CHAOS_STILTS))
        Wear_Stilts(play, link);
    if (Wear_On(CHAOS_OVERPACKED))
        Wear_Pack(play, link);
    if (Wear_On(CHAOS_PAPER_PLANE))
        Wear_Plane(play, link);
    if (Wear_On(CHAOS_SLEEPY_LINK))
        Wear_Sleepy(play, link);
    if (Wear_On(CHAOS_BAD_BEANS))
        Wear_Beans(play, link);
    if (Wear_On(CHAOS_OFFICE_CHAIR))
        Wear_Chair(play, link);
    if (Wear_On(CHAOS_BUCKET_HEAD))
        Wear_Bucket(play, link);
    if (Wear_On(CHAOS_STUCK_IN_A_POT))
        Wear_Pot(play, link);
}

static void Wear_PreDraw(PlayState* play)
{
    if (Wear_On(CHAOS_PAPER_PLANE) && sWear.plane)
        ChaosBase_HideLink();
}

static void Wear_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    sWear.headSet = 0;
    if (Wear_On(CHAOS_SNOWBALL_LINK) && sWear.snow != 0.f)
    {
        /* Around with the ball, his middle in its middle */
        k = sWear.snow * 93.f;
        Matrix_Translate(0.f, k, 0.f, MTXMODE_APPLY);
        Matrix_RotateYS(sWear.snowYaw - link->shape.rot.y, MTXMODE_APPLY);
        Matrix_RotateXS(sWear.snowSpin, MTXMODE_APPLY);
        Matrix_Translate(0.f, -3000.f, 0.f, MTXMODE_APPLY);
    }
    if (Wear_On(CHAOS_STILTS))
    {
        k = Wear_Fallen();
        Matrix_RotateXS((s16)(0x4000 * k), MTXMODE_APPLY);
        Matrix_Translate(0.f, STILT, k * -500.f, MTXMODE_APPLY);
    }
    if (Wear_On(CHAOS_BAD_BEANS) && sWear.gas <= GAS_WARN && sWear.gas)
        Matrix_RotateZS((s16)((sWear.gas & 1) ? 0x240 : -0x240), MTXMODE_APPLY);
    if (Wear_On(CHAOS_OFFICE_CHAIR) && sWear.sitting)
    {
        Matrix_RotateYS(sWear.turn, MTXMODE_APPLY);
        Matrix_Translate(0.f, -500.f, 0.f, MTXMODE_APPLY);
    }
    if (Wear_On(CHAOS_STUCK_IN_A_POT) && sWear.pot && LINK_SPEED((Player*)link) > 1.f)
        Matrix_RotateZS((s16)(Math_SinS((s16)(sWear.frames * 0xaaa)) * 0x700), MTXMODE_APPLY);
}

static void Wear_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (Wear_On(CHAOS_SLEEPY_LINK) && sWear.asleep)
    {
        /* Nodding off, again and again */
        if (limbIndex == LIMB_HEAD)
            rot->z += 0x1300 + (s16)(Math_SinS((s16)(sWear.sleptFor * 0x666)) * 0x500);
        else if (limbIndex == LIMB_UPPER)
            rot->z += 0x700;
    }
    if (Wear_On(CHAOS_BAD_BEANS) && sWear.gas && sWear.gas <= GAS_WARN && limbIndex == LIMB_UPPER)
        rot->z += 0x1c00;
    if (Wear_On(CHAOS_OFFICE_CHAIR) && sWear.sitting)
        Wild_SitLimb(limbIndex, rot, sWear.pushWait > PUSH_EVERY - 5 ? 0x1000 : 0x3a00);
    if (limbIndex == LIMB_HEAD)
        sWear.headSet = Pack_HeadFrame(GET_PLAYER(play), &sWear.head, pos, rot);
    if (Wear_On(CHAOS_STUCK_IN_A_POT) && sWear.pot)
        Wild_Only(limbIndex, 1 << LIMB_HEAD | 1 << LIMB_HAT | 1 << LIMB_L_FOOT | 1 << LIMB_R_FOOT, dList);
}

static void Wear_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Wear_On(CHAOS_SNOWBALL_LINK) && sWear.snow != 0.f)
        Wear_DrawSnow(play, link);
    if (Wear_On(CHAOS_STILTS))
        Wear_DrawStilts(play, link);
    if (Wear_On(CHAOS_OVERPACKED))
        Wear_DrawPack(play, link);
    if (Wear_On(CHAOS_PAPER_PLANE) && sWear.plane)
        Wear_DrawPlane(play, link);
    if (Wear_On(CHAOS_SLEEPY_LINK) && sWear.asleep && sWear.headSet)
        Wear_DrawSnot(play);
    if (Wear_On(CHAOS_OFFICE_CHAIR) && sWear.sitting)
        Wear_DrawChair(play, link);
    if (Wear_On(CHAOS_BUCKET_HEAD) && sWear.headSet)
    {
        K3_Begin(play, 0);
        K3_Model(K3M_BUCKET, &sWear.head, 0);
    }
    if (Wear_On(CHAOS_STUCK_IN_A_POT) && (sWear.pot || !sWear.potWait))
        Wear_DrawPot(play, link);
}

static void Wear_DrawUnder(PlayState* play, Gfx** dl)
{
    if (Wear_On(CHAOS_BUCKET_HEAD))
        Wear_DrawBucket(play, dl);
}

static void Wear_DrawHud(PlayState* play, Gfx** dl)
{
    if (Wear_On(CHAOS_SLEEPY_LINK) && sWear.asleep && gChaosState.ctrl)
        Art_Bar(dl, 128, LOW(186), 192, LOW(193), (f32)sWear.presses / WAKE_PRESSES, 0x80c0ffff);
}

const ChaosPart kWildWear = {
    .canPick    = Wear_CanPick,
    .start      = Wear_Start,
    .update     = Wear_Update,
    .newScene   = Wear_NewScene,
    .preDraw    = Wear_PreDraw,
    .linkMatrix = Wear_LinkMatrix,
    .limb       = Wear_Limb,
    .drawWorld  = Wear_DrawWorld,
    .drawUnder  = Wear_DrawUnder,
    .drawHud    = Wear_DrawHud,
};
