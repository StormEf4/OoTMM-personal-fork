/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * other ways to get around. Rubber Band, Wrecking Ball, Frog Hops, Golf Link,
 * Rough Seas, Patchwork Floor, Grand Entrance, Epona Mode and Wind-Up Link.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define BAND_SLACK      110.f           /* Rubber Band: it doesn't pull yet */
#define BAND_PARTS      7
#define CHAIN           125.f           /* Wrecking Ball */
#define BALL_R          19.f
#define FLAT_FRAMES     (2 * FPS)
#define HOP_MAX         24              /* Frog Hops: frames of holding the stick for the farthest one */
#define CUP             24.f            /* Golf Link: the hole's radius */
#define TILE            110.f           /* Patchwork Floor */
#define TILE_ROUND      (10 * FPS)
#define TILE_SIDE       5               /* Tiles drawn each way around him */
#define LOAD_FRAMES     18              /* Grand Entrance: how long he sits in the cannon */
#define EPONA_HIPS      2300.f          /* Epona Mode */
#define CARROTS         6               /* Epona Mode */
#define BURST_FRAMES    (FPS + FPS / 2)
#define WHEEZE_FRAMES   (4 * FPS)
#define SPRING_FULL     (9 * FPS)       /* Wind-Up Link: frames that a full spring lasts */
#define SFX_TWANG       NA_SE_EV_KAKASHI_SWING
#define SFX_CREAK       NA_SE_EV_TREE_SWING
#define SFX_HOOF        NA_SE_EV_HORSE_RUN
/* Between his shoulders, from his collar's joint (at his hips) */
#if defined(GAME_OOT)
# define KEY_HIGH       (gSave.age == AGE_ADULT ? 5.f : 3.f)
#else
# define KEY_HIGH       3.f
#endif
#define SFX_RATCHET     NA_SE_EV_CHAIN_KEY_UNLOCK_B

enum { TILE_ICE, TILE_MUD, TILE_SPRING, TILE_SPEED, TILES };

static struct
{
    u16         frames;
    WildView    view;
    /* Rubber Band */
    Vec3f       stake;
    u8          staked;
    u8          sling;
    WildGlide   band;
    /* Wrecking Ball */
    Vec3f       ball;
    Vec3f       ballV;
    s16         ballSpin;
    u8          ballSet;
    u8          ballWait;
    u8          flat;
    /* Frog Hops */
    u8          crouch;
    u8          hold;
    s16         hopYaw;
    /* Golf Link */
    u8          golf;           /* He is a ball now */
    WildGlide   shot;
    f32         golfV;
    u8          rolling;
    u8          charging;
    u16         power;
    s16         aim;
    s16         golfPitch;
    Vec3f       hole;
    u8          holeSet;
    u8          strokes;
    u8          golfHit;
    /* Rough Seas */
    s16         seaYaw;         /* The way the ship lies */
    /* Patchwork Floor */
    u8          round;
    u16         roundLeft;
    u8          on;             /* The tile he is on */
    WildGlide   ice;
    /* Grand Entrance */
    s16         room;
    s16         scene;
    u8          load;
    u8          smoke;
    s16         gunYaw;
    Vec3f       gun;
    /* Epona Mode */
    u8          carrots;
    u8          carrotWait;
    u8          burst;
    u8          wheeze;
    /* Wind-Up Link */
    u16         spring;
    s16         key;
}
sMove;

static int Move_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Rubber Band
 */
static void Move_Band(PlayState* play, Player* link)
{
    Vec3f* at;
    f32 d;
    f32 pull;
    s16 yaw;

    at = &link->actor.world.pos;
    if (!sMove.staked)
    {
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        sMove.stake = *at;
        sMove.staked = 1;
        sMove.sling = 0;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sMove.sling = 0;
        return;
    }
    d = Pack_DistXZ(at, &sMove.stake);
    yaw = Wild_Yaw(at, &sMove.stake);
    if (d > 1600.f)
    {
        /* Somewhere else at once (a hole, a warp): tied up here instead */
        sMove.staked = 0;
        return;
    }
    if (sMove.sling)
    {
        /* On his way back, and past it */
        sMove.sling--;
        sMove.band.x += Math_SinS(yaw) * d * 0.012f;
        sMove.band.z += Math_CosS(yaw) * d * 0.012f;
        if (Wild_Glide(link, &sMove.band, 0.965f, 0.4f))
        {
            PlaySound(NA_SE_PL_BODY_HIT);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 6, 3.f, 0xffe060ff);
        }
        ChaosBase_SafeFall();
        Brawl_SetStick(Wild_Input(play), 0, 0);
        LINK_SPEED(link) = 0.f;
        if (sMove.band.x * sMove.band.x + sMove.band.z * sMove.band.z < 9.f && d < BAND_SLACK)
            sMove.sling = 0;
        return;
    }
    if (d < BAND_SLACK)
        return;
    if (Brawl_StickAmount(Wild_Input(play)) < 12.f && d > BAND_SLACK + 50.f)
    {
        /* Let go */
        sMove.sling = 2 * FPS;
        pull = Wild_Clamp(d * 0.075f, 9.f, 34.f);
        sMove.band.x = Math_SinS(yaw) * pull;
        sMove.band.z = Math_CosS(yaw) * pull;
        if (gPackEv.ground)
            link->actor.velocity.y = Wild_Clamp(d * 0.018f, 4.f, 10.f);
        PlaySound(SFX_TWANG);
        PlaySound(SFX_BOUND);
        Pack_Voice(link, VOICE_FALL);
        return;
    }
    pull = (d - BAND_SLACK) * 0.02f;
    Brawl_Push(link, yaw, pull > 9.f ? 9.f : pull);
    if (d > BAND_SLACK * 2.f && sMove.frames % 13 == 0)
        PlaySound(SFX_CREAK);
}

static void Move_DrawBand(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f p;
    Vec3f q;
    f32 d;
    f32 thick;
    f32 sag;
    f32 t;
    f32 off;

    d = Pack_DistXZ(&link->actor.world.pos, &sMove.stake);
    thick = Wild_Clamp(4.6f - d * 0.006f, 1.3f, 4.6f);
    sag = Wild_Clamp((BAND_SLACK - d) * 0.35f, 0.f, 34.f);
    K3_Begin(play, 0);
    K3_Frame(&f, &sMove.stake, (s16)Wild_Clamp((d - BAND_SLACK) * 14.f, 0.f, 0x1000), Wild_Yaw(&sMove.stake, &link->actor.world.pos), 0, 1.f);
    K3_Model(K3M_STAKE, &f, 0);
    for (int side = -1; side <= 1; side += 2)
    {
        a = sMove.stake;
        a.y += 26.f;
        b = link->bodyPartsPos[BP_WAIST];
        off = side * 7.f;
        b.x += Math_CosS(link->actor.shape.rot.y) * off;
        b.z -= Math_SinS(link->actor.shape.rot.y) * off;
        p = a;
        for (int i = 1; i <= BAND_PARTS; ++i)
        {
            t = (f32)i / BAND_PARTS;
            q.x = a.x + (b.x - a.x) * t;
            q.z = a.z + (b.z - a.z) * t;
            q.y = a.y + (b.y - a.y) * t - sag * 4.f * t * (1.f - t) + (sMove.sling ? Math_SinS((s16)(sMove.frames * 0x5000 + i * 0x3000)) * 5.f : 0.f);
            K3_Beam(&p, &q, thick, d > 420.f ? 0xf08070ff : 0xd06050ff);
            p = q;
        }
    }
    /* Around his waist */
    a = link->bodyPartsPos[BP_WAIST];
    a.y -= 2.f;
    K3_Frame(&f, &a, 0, link->actor.shape.rot.y, 0, 1.f);
    K3_Model(K3M_BELT, &f, 0);
}

/*
 * Wrecking Ball
 */
static void Move_Ball(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Vec3f hand;
    Vec3f to;
    f32 d;
    f32 v;
    f32 speed;
    f32 floor;
    s16 yaw;

    if (sMove.ballWait)
        sMove.ballWait--;
    if (sMove.flat && gChaosState.ctrl)
    {
        sMove.flat--;
        Brawl_BlockInput(Wild_Input(play));
        Brawl_Hold(&link->actor);
        if (!sMove.flat)
        {
            PlaySound(SFX_POP);
            sMove.ballWait = FPS;
        }
    }
    hand = link->actor.world.pos;
    if (!sMove.ballSet || Pack_DistXZ(&hand, &sMove.ball) > 900.f)
    {
        /* Beside him, not between him and the camera */
        sMove.ball = Pack_Ahead(&hand, link->actor.shape.rot.y + 0x3400, 80.f, BALL_R);
        sMove.ballV.x = sMove.ballV.y = sMove.ballV.z = 0.f;
        sMove.ballSet = 1;
    }
    if (!gChaosState.ctrl)
        return;
    /* On its own way until the chain is tight, then around him */
    to.x = sMove.ball.x + sMove.ballV.x;
    to.z = sMove.ball.z + sMove.ballV.z;
    to.y = sMove.ball.y;
    d = Pack_DistXZ(&to, &hand);
    if (d > CHAIN)
    {
        yaw = Wild_Yaw(&hand, &to);
        v = sMove.ballV.x * Math_SinS(yaw) + sMove.ballV.z * Math_CosS(yaw);
        if (v > 0.f)
        {
            sMove.ballV.x -= v * Math_SinS(yaw);
            sMove.ballV.z -= v * Math_CosS(yaw);
        }
        /* The chain pulls: what it is short of becomes speed */
        v = Wild_Clamp((d - CHAIN) * 0.45f, 0.f, 9.f);
        sMove.ballV.x -= v * Math_SinS(yaw);
        sMove.ballV.z -= v * Math_CosS(yaw);
        to.x -= (d - CHAIN) * Math_SinS(yaw);
        to.z -= (d - CHAIN) * Math_CosS(yaw);
        if (v > 4.f && sMove.frames % 6 == 0)
            PlaySound(NA_SE_EV_CHAIN_KEY_UNLOCK_B);
    }
    sMove.ballV.x *= 0.975f;
    sMove.ballV.z *= 0.975f;
    if (Pack_Blocked(play, &sMove.ball, &to))
    {
        if (fabsf(sMove.ballV.x) + fabsf(sMove.ballV.z) > 6.f)
        {
            PlaySound(SFX_HAMMER);
            Pack_Quake(play, 3, 6);
            Pack_Burst(&to, PART_SMOKE, 6, 3.f, 0xb0a898c0);
        }
        sMove.ballV.x *= -0.4f;
        sMove.ballV.z *= -0.4f;
    }
    else
    {
        sMove.ball.x = to.x;
        sMove.ball.z = to.z;
    }
    floor = Pack_FloorAt(play, &sMove.ball, 40.f) + BALL_R;
    if (floor > hand.y + 90.f || floor < hand.y - 400.f)
        floor = hand.y + BALL_R;
    sMove.ballV.y -= 2.f;
    sMove.ball.y += sMove.ballV.y;
    if (sMove.ball.y < floor)
    {
        if (sMove.ballV.y < -9.f)
        {
            PlaySound(SFX_HAMMER);
            Pack_Quake(play, 4, 8);
        }
        sMove.ball.y = floor;
        sMove.ballV.y = 0.f;
    }
    speed = sqrtf(sMove.ballV.x * sMove.ballV.x + sMove.ballV.z * sMove.ballV.z);
    sMove.ballSpin += (s16)(speed / BALL_R * 10430.f);
    if (speed > 3.f && sMove.frames % 7 == 0)
        PlaySound(NA_SE_EV_FLOOR_ROLLING);
    if (speed < 4.5f)
        return;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats) && !sMove.ballWait; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c ? !Wild_IsPot(a) : !Pack_LiveEnemy(a))
                continue;
            if (Pack_DistXZ(&a->world.pos, &sMove.ball) > BALL_R + 24.f || fabsf(a->world.pos.y + 15.f - sMove.ball.y) > 60.f)
                continue;
            PlaySound(SFX_HAMMER);
            Pack_Blast(play, &a->world.pos);
            Wild_Hit(play, a);
            if (!c)
                Brawl_Knock(a, Wild_Way(sMove.ballV.x, sMove.ballV.z), 120.f);
            sMove.ballWait = 8;
            break;
        }
    }
    /* And Link, when it catches up with him */
    if (sMove.flat || sMove.ballWait || speed < 7.f || !Pack_Standing(link) || Pack_DistXZ(&hand, &sMove.ball) > BALL_R + 10.f)
        return;
    if (sMove.ballV.x * (hand.x - sMove.ball.x) + sMove.ballV.z * (hand.z - sMove.ball.z) < 0.f)
        return;
    sMove.flat = FLAT_FRAMES;
    Pack_Hurt(play, link, HALF_HEART, 0);
    PlaySound(SFX_HAMMER);
    PlaySound(NA_SE_EN_AWA_BREAK);
    Pack_Quake(play, 7, 12);
    Pack_Note(play, "SPLAT!", 0xff8060ff);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 10, 4.f, 0xffe060ff);
}

static void Move_DrawBall(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f a;
    Vec3f p;
    f32 d;
    f32 t;
    f32 sag;
    s16 yaw;
    int links;

    yaw = Wild_Way(sMove.ballV.x, sMove.ballV.z);
    K3_Begin(play, 0);
    K3_Frame(&f, &sMove.ball, sMove.ballSpin, yaw, 0, BALL_R / 7.5f);
    K3_Model(K3M_IRON_BALL, &f, 0);
    a = link->bodyPartsPos[BP_WAIST];
    d = Pack_Dist(&a, &sMove.ball);
    yaw = Wild_Yaw(&a, &sMove.ball);
    sag = Wild_Clamp((CHAIN - d) * 0.6f, 0.f, 30.f);
    links = (int)((d - BALL_R + 4.f) / 11.f);
    if (links > 14)
        links = 14;
    for (int i = 0; i < links; ++i)
    {
        t = (i + 0.5f) / links * (d - BALL_R) / (d + 0.1f);
        p.x = a.x + (sMove.ball.x - a.x) * t;
        p.y = a.y + (sMove.ball.y - a.y) * t - sag * 4.f * t * (1.f - t);
        p.z = a.z + (sMove.ball.z - a.z) * t;
        if (p.y < sMove.ball.y - BALL_R + 2.f)
            p.y = sMove.ball.y - BALL_R + 2.f;
        K3_Frame(&f, &p, (s16)(0x700 * (1.f - 2.f * t)), yaw, (i & 1) ? 0x4000 : 0, 2.f);
        K3_Model(K3M_CHAIN_LINK, &f, 0);
    }
    a.y -= 2.f;
    K3_Frame(&f, &a, 0, link->actor.shape.rot.y, 0, 1.f);
    K3_Model(K3M_BELT, &f, 0);
}

/*
 * Frog Hops
 */
static void Move_Frog(PlayState* play, Player* link)
{
    Input* input;
    f32 k;

    sMove.crouch = 0;
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.hold = 0;
        return;
    }
    input = Wild_Input(play);
    if (!gPackEv.ground)
    {
        Brawl_SetStick(input, 0, 0);
        ChaosBase_SafeFall();
        return;
    }
    sMove.crouch = 1;
    if (gPackEv.landed)
    {
        PlaySound(NA_SE_EV_FROG_CRY_1);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 5, 2.f, 0xd0c8b0a0);
    }
    if (Brawl_StickAmount(input) > 20.f)
    {
        sMove.hopYaw = Brawl_StickYaw(play, input);
        if (sMove.hold < HOP_MAX)
        {
            sMove.hold++;
            if (sMove.hold % 6 == 0)
                PlaySound(SFX_CURSOR);
        }
        Pack_Sign(NULL, SIGN_ARROWS, 30.f + sMove.hold * 5.f, sMove.hopYaw, 0x20601800, 0x80f050c0);
        Math_ScaledStepToS(&link->actor.shape.rot.y, sMove.hopYaw, 0x1000);
        Brawl_Turn(link, link->actor.shape.rot.y);
    }
    else if (sMove.hold)
    {
        /* Let go: off he goes */
        k = (f32)sMove.hold / HOP_MAX;
        sMove.hold = 0;
        ChaosBase_Fling(sMove.hopYaw, 5.f + 11.f * k, (u8)(8 + 15.f * k));
        link->actor.velocity.y = 6.f + 5.5f * k;
        ChaosBase_SafeFall();
        PlaySound(NA_SE_EV_FROG_JUMP);
        PlaySound(NA_SE_EV_FROG_CRY_0);
    }
    Brawl_SetStick(input, 0, 0);
    LINK_SPEED(link) = 0.f;
}

/*
 * Golf Link
 */
static void Move_NewHole(PlayState* play, Player* link)
{
    sMove.holeSet = Pack_Spot(play, &link->actor.world.pos, 260.f, 620.f, &sMove.hole) || Pack_Spot(play, &link->actor.world.pos, 130.f, 300.f, &sMove.hole);
    sMove.strokes = 0;
}

static void Move_Golf(PlayState* play, Player* link)
{
    static const char* const kIn[] = { "HOLE IN ONE!", "Birdie!", "Par!", "In!" };
    static const u8 kPrize[] = { 100, 50, 20, 5 };
    Input* input;
    Vec3f pos;
    char buf[16];
    f32 speed;
    f32 k;
    int n;

    if (sMove.golfHit)
        sMove.golfHit--;
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMove.golf = sMove.rolling = 0;
        sMove.shot.x = sMove.shot.z = 0.f;
        return;
    }
    if (!sMove.golf)
    {
        sMove.golf = 1;
        sMove.charging = 0;
        sMove.aim = link->actor.shape.rot.y;
        PlaySound(SFX_POP);
    }
    if (!sMove.holeSet && sMove.frames % 20 == 0)
        Move_NewHole(play, link);
    input = Wild_Input(play);
    ChaosBase_SafeFall();
    speed = sqrtf(sMove.shot.x * sMove.shot.x + sMove.shot.z * sMove.shot.z);
    if (!sMove.rolling)
    {
        /* The tee: aim, then hold A */
        if (Brawl_StickAmount(input) > 20.f)
            Math_ScaledStepToS(&sMove.aim, Brawl_StickYaw(play, input), 0x700);
        Brawl_Turn(link, sMove.aim);
        if (input->cur.button & A_BUTTON)
        {
            if (!sMove.charging && (input->press.button & A_BUTTON))
            {
                sMove.charging = 1;
                sMove.power = 0;
            }
            sMove.power += 0x300;
            if (sMove.charging && sMove.frames % 5 == 0)
                PlaySound(SFX_CURSOR);
        }
        k = 0.5f - 0.5f * Math_CosS((s16)sMove.power);
        Pack_Sign(NULL, SIGN_ARROWS, 60.f + (sMove.charging ? 90.f * k : 0.f), sMove.aim, 0x60201000, sMove.charging ? 0xff8040d0 : 0xffffffa0);
        if (sMove.charging && !(input->cur.button & A_BUTTON))
        {
            sMove.charging = 0;
            sMove.rolling = 1;
            sMove.strokes++;
            sMove.shot.x = Math_SinS(sMove.aim) * (5.f + 19.f * k);
            sMove.shot.z = Math_CosS(sMove.aim) * (5.f + 19.f * k);
            sMove.golfV = 4.f + 10.f * k;
            link->actor.velocity.y = sMove.golfV;
            PlaySound(SFX_STRIKE);
            PlaySound(SFX_SWING);
            Pack_Voice(link, VOICE_FALL);
            Pack_Burst(&link->actor.world.pos, PART_CONFETTI, 8, 4.f, 0x60a040ff);
        }
    }
    else
    {
        if (!gPackEv.ground)
            sMove.golfV = link->actor.velocity.y;
        else if (sMove.golfV < -4.f)
        {
            /* A bounce */
            link->actor.velocity.y = -sMove.golfV * 0.52f;
            sMove.golfV = 0.f;
            PlaySound(SFX_BOUND);
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 4, 2.f, 0xc8c0a0a0);
        }
        if (Wild_Glide(link, &sMove.shot, gPackEv.ground ? 0.955f : 0.996f, 0.7f))
        {
            PlaySound(SFX_THUD);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 6, 3.f, 0xffe060ff);
        }
        sMove.golfPitch += (s16)(speed / 13.f * 10430.f);
        if (speed > 6.f && !sMove.golfHit)
        {
            EACH_ACTOR(a, play, ACTORCAT_ENEMY)
            {
                if (!Pack_LiveEnemy(a) || Pack_Dist(&a->world.pos, &link->actor.world.pos) > 55.f)
                    continue;
                sMove.golfHit = 12;
                Wild_Hit(play, a);
                Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 90.f);
                PlaySound(SFX_THUD);
                break;
            }
        }
        if (gPackEv.ground && speed < 0.7f)
            sMove.rolling = 0;
        /* The hole */
        if (sMove.holeSet && speed < 13.f && fabsf(link->actor.world.pos.y - sMove.hole.y) < 30.f && Pack_DistXZ(&link->actor.world.pos, &sMove.hole) < CUP)
        {
            n = sMove.strokes < 4 ? sMove.strokes - 1 : 3;
            n = n < 0 ? 0 : n;
            pos = sMove.hole;
            pos.y += 30.f;
            Brawl_Banner(kIn[n], 0xffe060ff, 2 * FPS);
            Brawl_Copy(buf, "+");
            Pack_Number(buf + 1, kPrize[n]);
            Pack_FloatText(&pos, buf, 0x80ff80ff, 1);
            Pack_Confetti(&pos, 40, 7.f);
            PlaySound(SFX_ITEM);
            Pack_AddRupees(kPrize[n]);
            sMove.rolling = 0;
            sMove.shot.x = sMove.shot.z = 0.f;
            Move_NewHole(play, link);
        }
    }
    LINK_SPEED(link) = 0.f;
    Brawl_BlockInput(input);
}

static void Move_DrawGolf(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    K3_Begin(play, 0);
    if (sMove.holeSet)
    {
        K3_Frame(&f, &sMove.hole, 0, 0, 0, 1.f);
        K3_Model(K3M_GOLF_HOLE, &f, 0);
        /* The flag waves */
        K3_ModelR(K3M_GOLF_FLAG, &f, 0.f, 0.f, 0.f, 0, (s16)(Math_SinS((s16)(sMove.frames * 0x300)) * 0x900), 0, 1.f, 1.f, 1.f, 0);
    }
    if (!sMove.golf)
        return;
    pos = link->actor.world.pos;
    pos.y += 13.f;
    K3_Frame(&f, &pos, sMove.golfPitch, sMove.rolling ? Wild_Way(sMove.shot.x, sMove.shot.z) : sMove.aim, 0, 1.f);
    K3_Model(K3M_GOLF_BALL, &f, 0);
}

/*
 * Rough Seas
 */
static f32 Move_Tilt(void)
{
    ChaosSlot* slot;
    f32 t;

    slot = Pack_Slot(CHAOS_ROUGH_SEAS);
    if (!slot)
        return 0.f;
    t = slot->age < 2 * FPS ? slot->age / (2.f * FPS) : 1.f;
    if (slot->left < 2 * FPS)
        t *= slot->left / (2.f * FPS);
    return t * (Math_SinS((s16)(slot->age * 0x1a0)) + 0.25f * Math_SinS((s16)(slot->age * 0x430)));
}

static void Move_Seas(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Vec3f to;
    Vec3f vel;
    f32 tilt;
    f32 slide;
    s16 yaw;

    tilt = Move_Tilt();
    slide = tilt * tilt * (tilt < 0.f ? -9.f : 9.f);
    yaw = slide < 0.f ? (s16)(sMove.seaYaw + 0x8000) : sMove.seaYaw;
    slide = fabsf(slide);
    if (sMove.frames % 45 == 0)
        PlaySound(SFX_CREAK);
    if (sMove.frames % (6 * FPS) == 1)
        PlaySound(SFX_BELL);
    if (sMove.frames % 75 == 30)
        PlaySound(NA_SE_EV_JUMP_OUT_WATER);
    if (!gChaosState.ctrl)
        return;
    if (Pack_Standing(link) && slide > 0.6f)
        Brawl_Push(link, yaw, slide);
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a))
                continue;
            if (slide < 0.6f || a == link->heldActor)
                continue;
            to = Pack_Ahead(&a->world.pos, yaw, 60.f, 0.f);
            Pack_StepToward(play, a, &to, slide * (c == 2 ? 0.45f : 0.9f));
        }
    }
    /* Spray over the low side */
    if (slide > 4.f)
    {
        to = Pack_Ahead(&link->actor.world.pos, yaw, 190.f, 60.f);
        to.x += Pack_RandF(-160.f, 160.f);
        to.z += Pack_RandF(-160.f, 160.f);
        vel.x = -Math_SinS(yaw) * 5.f;
        vel.y = 4.f;
        vel.z = -Math_CosS(yaw) * 5.f;
        Pack_Particle(&to, &vel, PART_BUBBLE, 16, 0xd8f0ffc0);
        Pack_Particle(&to, &vel, PART_DROP, 16, 0xc0e0ffc0);
    }
}

static void Move_View(PlayState* play)
{
    View* view;
    f32 tilt;
    s16 yaw;

    view = &play->view;
    Wild_ViewBegin(&sMove.view, view);
    if (!Move_On(CHAOS_ROUGH_SEAS))
        return;
    tilt = Move_Tilt();
    /* Seen along the ship it rolls, from its side it goes up and down */
    yaw = Pack_CamYaw(play) - sMove.seaYaw;
    Wild_ViewRoll(view, (s16)(Math_SinS(yaw) * tilt * -0xc00));
    view->at.y += Math_CosS(yaw) * tilt * -34.f + tilt * 6.f;
    view->eye.y += Math_CosS(yaw) * tilt * 20.f;
    Wild_ViewEnd(&sMove.view, view);
}

/*
 * Patchwork Floor
 */
static int Move_TileAt(int gx, int gz)
{
    return Wild_Hash(gx, gz, sMove.round) % TILES;
}

static void Move_Patch(PlayState* play, Player* link)
{
    int tile;
    s16 yaw;

    if (sMove.roundLeft)
        sMove.roundLeft--;
    if (!sMove.roundLeft)
    {
        sMove.round++;
        sMove.roundLeft = TILE_ROUND;
        PlaySound(NA_SE_EV_FIVE_COUNT_LUPY);
        Pack_Quake(play, 2, 6);
    }
    if (!gChaosState.ctrl || !Pack_Standing(link))
    {
        sMove.on = TILES;
        sMove.ice.x = sMove.ice.z = 0.f;
        return;
    }
    tile = Move_TileAt(Wild_Cell(link->actor.world.pos.x, TILE), Wild_Cell(link->actor.world.pos.z, TILE));
    yaw = LINK_YAW(link);
    switch (tile)
    {
    case TILE_ICE:
        /* What speed he came with goes on; his feet hardly change it */
        if (sMove.on != TILE_ICE)
        {
            sMove.ice.x = Math_SinS(yaw) * (LINK_SPEED(link) + 2.f);
            sMove.ice.z = Math_CosS(yaw) * (LINK_SPEED(link) + 2.f);
        }
        sMove.ice.x += Math_SinS(yaw) * LINK_SPEED(link) * 0.05f;
        sMove.ice.z += Math_CosS(yaw) * LINK_SPEED(link) * 0.05f;
        if (LINK_SPEED(link) > 1.5f)
            LINK_SPEED(link) = 1.5f;
        Wild_Glide(link, &sMove.ice, 0.985f, 0.6f);
        if (sMove.frames % 14 == 0)
            PlaySound(NA_SE_EV_ICE_SWING);
        break;
    case TILE_MUD:
        if (LINK_SPEED(link) > 1.8f)
            LINK_SPEED(link) = 1.8f;
        if (LINK_SPEED(link) > 0.5f && sMove.frames % 12 == 0)
        {
            PlaySound(NA_SE_EV_FROG_JUMP);
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 3, 1.5f, 0x684828d0);
        }
        break;
    case TILE_SPRING:
        link->actor.velocity.y = 12.5f;
        ChaosBase_SafeFall();
        PlaySound(SFX_BOUND);
        Pack_Burst(&link->actor.world.pos, PART_STAR, 5, 3.f, 0xffd040ff);
        break;
    case TILE_SPEED:
        if (LINK_SPEED(link) > 1.f)
        {
            Brawl_Push(link, yaw, 7.5f);
            Pack_Sign(NULL, SIGN_STREAKS, 1.f, yaw, 0, 0xffc040b0);
            if (sMove.on != TILE_SPEED)
                PlaySound(SFX_ZOOM);
        }
        break;
    }
    sMove.on = tile;
}

static void Move_DrawPatch(PlayState* play, Player* link)
{
    static const u8 kModels[TILES] = { K3M_TILE_ICE, K3M_TILE_MUD, K3M_TILE_SPRING, K3M_TILE_SPEED };
    MtxF f;
    Vec3f pos;
    Vec3f p;
    f32 y[2];
    f32 y0;
    f32 pop;
    int gx;
    int gz;
    int age;
    s16 pitch;
    s16 roll;

    gx = Wild_Cell(link->actor.world.pos.x, TILE);
    gz = Wild_Cell(link->actor.world.pos.z, TILE);
    age = TILE_ROUND - sMove.roundLeft;
    K3_Begin(play, 0);
    for (int i = -TILE_SIDE / 2; i <= TILE_SIDE / 2; ++i)
    {
        for (int j = -TILE_SIDE / 2; j <= TILE_SIDE / 2; ++j)
        {
            pos.x = (gx + i + 0.5f) * TILE;
            pos.z = (gz + j + 0.5f) * TILE;
            pos.y = link->actor.world.pos.y;
            y0 = Pack_FloorAt(play, &pos, 70.f);
            if (y0 < pos.y - 160.f || y0 > pos.y + 80.f)
                continue;
            if (Pack_Outside(play, &(Vec3f){ pos.x, y0, pos.z }, 80.f) && (i || j))
                continue;
            /* Lying on the slope there */
            p = pos;
            p.x += 30.f;
            y[0] = Pack_FloorAt(play, &p, 70.f) - y0;
            p.x = pos.x;
            p.z += 30.f;
            y[1] = Pack_FloorAt(play, &p, 70.f) - y0;
            if (fabsf(y[0]) > 40.f || fabsf(y[1]) > 40.f)
                y[0] = y[1] = 0.f;
            pitch = (s16)(-y[1] * 340.f);
            roll = (s16)(y[0] * 340.f);
            /* Turned over, one after the other, when the pattern changes */
            pop = Wild_Clamp((age - ((i < 0 ? -i : i) + (j < 0 ? -j : j)) * 2) / 8.f, 0.f, 1.f);
            pos.y = y0 + 0.8f + (1.f - pop) * pop * 60.f;
            K3_Frame(&f, &pos, pitch + (s16)((1.f - pop) * 0x8000), 0, roll, TILE / 100.f);
            K3_Model(kModels[Move_TileAt(gx + i, gz + j)], &f, 0);
        }
    }
}

/*
 * Grand Entrance
 */
static void Move_Entrance(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f vel;
    f32 d;
    s16 yaw;

    if (sMove.smoke)
        sMove.smoke--;
    if (play->roomCtx.curRoom.num != sMove.room || play->sceneId != sMove.scene)
    {
        if (play->roomCtx.status)
            return;
        sMove.room = play->roomCtx.curRoom.num;
        sMove.scene = play->sceneId;
        sMove.load = LOAD_FRAMES + 1;
    }
    if (!sMove.load || !gChaosState.ctrl)
        return;
    if (sMove.load == LOAD_FRAMES + 1)
    {
        /* Through the door, and into the barrel */
        if (!Pack_Standing(link))
            return;
        sMove.gun = link->actor.world.pos;
        sMove.gunYaw = link->actor.shape.rot.y;
        PlaySound(NA_SE_EV_METAL_BOX_BOUND);
    }
    sMove.load--;
    Brawl_BlockInput(Wild_Input(play));
    Pack_Hold();
    Brawl_Hold(&link->actor);
    Brawl_Turn(link, sMove.gunYaw);
    Wild_Safe(link);
    if (sMove.load % 3 == 0)
    {
        to = Pack_Ahead(&sMove.gun, sMove.gunYaw, -30.f, 44.f);
        vel.x = vel.z = 0.f;
        vel.y = 1.5f;
        Pack_Particle(&to, &vel, PART_FLAME, 8, 0xffb040ff);
        PlaySound(SFX_FUSE);
    }
    if (sMove.load)
        return;
    sMove.smoke = 2 * FPS;
    /* As far as there is a floor, and no wall */
    d = 0.f;
    for (int i = 1; i <= 7; ++i)
    {
        to = Pack_Ahead(&sMove.gun, sMove.gunYaw, i * 55.f, 0.f);
        if (Pack_FloorAt(play, &to, 60.f) < sMove.gun.y - 180.f)
            break;
        d = i;
    }
    yaw = sMove.gunYaw;
    link->actor.freezeTimer = 0;
    ChaosBase_Fling(yaw, 6.f + d * 2.2f, 18);
    link->actor.velocity.y = 9.f + d * 0.5f;
    ChaosBase_SafeFall();
    PlaySound(SFX_EXPLOSION);
    Pack_Voice(link, VOICE_FALL);
    Pack_Quake(play, 7, 12);
    to = Pack_Ahead(&sMove.gun, yaw, 40.f, 50.f);
    Pack_Burst(&to, PART_SMOKE, 16, 6.f, 0xe0dcd8e0);
    Pack_Confetti(&to, 30, 8.f);
}

static void Move_DrawGun(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;

    /* (When he is out of it, it stays for a moment, then sinks) */
    k = sMove.load ? 1.f : sMove.smoke > 15 ? 1.f : sMove.smoke / 15.f;
    if (sMove.load > LOAD_FRAMES || k <= 0.f)
        return;
    K3_Frame(&f, &sMove.gun, 0, sMove.gunYaw, 0, k * (sMove.smoke > 2 * FPS - 6 ? 1.15f : 1.f));
    K3_Begin(play, 0);
    K3_Model(K3M_BIG_CANNON, &f, 0);
}

/*
 * Epona Mode
 */
static void Move_Epona(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (sMove.wheeze)
    {
        sMove.wheeze--;
        if (LINK_SPEED(link) > 2.f)
            LINK_SPEED(link) = 2.f;
        if (sMove.wheeze % 22 == 0)
        {
            Pack_Voice(link, VOICE_GROAN);
            pos = Pack_Ahead(&link->bodyPartsPos[BP_HEAD], link->actor.shape.rot.y, 12.f, 0.f);
            Pack_Burst(&pos, PART_SMOKE, 4, 1.2f, 0xffffffa0);
        }
        if (!sMove.wheeze)
        {
            sMove.carrots = 2;
            PlaySound(NA_SE_SY_CARROT_RECOVER);
        }
        return;
    }
    if (sMove.carrots < CARROTS && !sMove.burst && ++sMove.carrotWait >= 3 * FPS)
    {
        sMove.carrotWait = 0;
        sMove.carrots++;
        PlaySound(NA_SE_SY_CARROT_RECOVER);
    }
    if (sMove.burst)
        sMove.burst--;
    if (!Pack_Standing(link) || LINK_SPEED(link) < 1.5f)
        return;
    yaw = LINK_YAW(link);
    if ((input->press.button & A_BUTTON) && !(input->cur.button & Z_TRIG))
    {
        sMove.carrots--;
        sMove.carrotWait = 0;
        sMove.burst = BURST_FRAMES;
        PlaySound(sMove.carrots & 1 ? NA_SE_EV_KID_HORSE_NEIGH : NA_SE_IT_LASH);
        if (!sMove.carrots)
        {
            sMove.burst = 0;
            sMove.wheeze = WHEEZE_FRAMES;
            Pack_Note(play, "Pfff...", 0xc0c0c0ff);
            PlaySound(NA_SE_EV_KID_HORSE_GROAN);
            return;
        }
    }
    Pack_Release(input, A_BUTTON);         /* No rolling at a gallop */
    Brawl_Push(link, yaw, sMove.burst ? 9.5f : 3.5f);
    if (sMove.burst)
        Pack_Sign(NULL, SIGN_STREAKS, 1.f, yaw, 0, 0xffffff90);
    if (sMove.frames % (sMove.burst ? 6 : 9) == 0)
    {
        PlaySound(SFX_HOOF);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 2, 1.5f, 0xc8b890a0);
    }
}

/* On all fours, front and back legs in turn */
static void Move_EponaLimb(int limb, Vec3s* rot)
{
    s16 swing;

    swing = (s16)(Math_SinS((s16)(sMove.frames * (sMove.burst ? 0x2aaa : 0x1c71))) * (sMove.burst ? 0x2400 : 0x1a00));
    switch (limb)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = (s16)(0xc800 + swing + (limb == LIMB_L_THIGH ? 0x400 : -0x400));
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = swing > 0 ? 0x1800 + swing : 0x1000;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = limb == LIMB_L_SHOULDER ? -0x200 : 0x200;
        rot->z = (s16)(0x4400 - swing);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_HEAD:
        rot->z += -0x2c00;
        break;
    }
}

static int Move_Galloping(Player* link)
{
    return Move_On(CHAOS_EPONA_MODE) && !sMove.wheeze && gChaosState.ctrl && Pack_Standing(link) && LINK_SPEED(link) > 1.5f && !link->meleeWeaponState && !link->heldActor;
}

/* As when riding her: a row of carrots, those spent only a shadow */
static void Move_DrawCarrots(Gfx** dl)
{
    f32 x;
    f32 y;
    int full;

    for (int i = 0; i < CARROTS; ++i)
    {
#if defined(GAME_MM)
        /* (Its clock is in the middle, and he is over that) */
        x = 244.f + i % 3 * 21.f;
        y = i < 3 ? 182.f : 208.f;
#else
        /* Under his feet */
        x = 106.f + i * 21.f;
        y = 221.f;
#endif
        y += (sMove.burst && i == sMove.carrots ? 3.f * Math_SinS((s16)(sMove.frames * 0x3000)) : 0.f);
        full = i < sMove.carrots;
        Art_Icon(dl, ART_LEAF, x - 4.f, y - 11.f, 7.f, full ? 0x307820ff : 0x10201060);
        Art_Icon(dl, ART_LEAF, x + 3.5f, y - 12.f, 7.f, full ? 0x60d048ff : 0x10201060);
        Art_Taper(dl, x, y - 5.f, 6.6f, 0.8f, 18.f, 0.f, full ? 0xa84000ff : 0x20100870, full ? 0x802c00ff : 0x20100870);
        Art_Oval(dl, x, y - 5.f, 6.6f, 3.6f, full ? 0xa84000ff : 0x20100870);
        if (!full)
            continue;
        /* Rounder toward its left, where the light is; its rings */
        Art_Taper(dl, x, y - 5.f, 5.6f, 0.4f, 16.5f, 0.f, 0xff9838ff, 0xf07010ff);
        Art_Oval(dl, x, y - 5.f, 5.6f, 2.8f, 0xffa848ff);
        Art_Taper(dl, x - 2.6f, y - 5.f, 1.1f, 0.3f, 12.f, 1.8f, 0xffe0b0ff, 0xffb06000 | 0x40);
        Art_Fill(dl, x - 4.6f, y - 1.f, x - 0.5f, y - 0.2f, 0xb04800ff);
        Art_Fill(dl, x + 0.3f, y + 3.f, x + 3.f, y + 3.8f, 0xb04800ff);
        Art_Fill(dl, x - 2.f, y + 6.6f, x, y + 7.2f, 0xb04800ff);
    }
}

/*
 * Wind-Up Link
 */
static void Move_WindUp(PlayState* play, Player* link)
{
    Input* input;
    f32 cap;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (input->press.button & R_TRIG)
    {
        if (sMove.spring == 0)
            Pack_Voice(link, VOICE_SURPRISE);
        sMove.spring += SPRING_FULL / 9;
        if (sMove.spring > SPRING_FULL)
            sMove.spring = SPRING_FULL;
        sMove.key -= 0x1800;
        PlaySound(SFX_RATCHET);
    }
    Pack_Release(input, R_TRIG);
    if (!sMove.spring)
    {
        /* Wound down */
        Brawl_BlockInput(input);
        if (Pack_Standing(link))
            Brawl_Hold(&link->actor);
        if (sMove.frames % (2 * FPS) == 0)
            Pack_Note(play, "mash R", 0xffe080ff);
        return;
    }
    if (LINK_SPEED(link) > 0.5f || link->meleeWeaponState || !(sMove.frames & 3))
    {
        sMove.spring--;
        sMove.key += 0x180 + (s16)(LINK_SPEED(link) * 0x60);
        if (!sMove.spring)
        {
            PlaySound(SFX_CANCEL);
            return;
        }
    }
    if (LINK_SPEED(link) > 0.5f && sMove.frames % 5 == 0)
        PlaySound(SFX_TICK);
    cap = 1.f + 9.f * sMove.spring / (SPRING_FULL * 0.6f);
    if (LINK_SPEED(link) > cap && Pack_Free(link))
        LINK_SPEED(link) = cap;
}

static void Move_DrawKey(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    pos = Pack_Ahead(&link->bodyPartsPos[9], link->actor.shape.rot.y, -7.f, KEY_HIGH);
    K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, 0, 1.f);
    K3_Begin(play, 0);
    K3_ModelR(K3M_WINDUP_KEY, &f, 0.f, 0.f, 0.f, 0, 0, sMove.key, 1.f, 1.f, 1.f, 0);
}

/*
 * The hooks
 */
static int Move_CanPick(PlayState* play, int effect)
{
    Vec3f spot;

    /* A place for a hole */
    if (effect == CHAOS_GOLF_LINK)
        return Pack_Spot(play, &GET_PLAYER(play)->actor.world.pos, 150.f, 500.f, &spot);
    return 1;
}

static void Move_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_RUBBER_BAND:
        sMove.staked = sMove.sling = 0;
        break;
    case CHAOS_WRECKING_BALL:
        sMove.ballSet = sMove.ballWait = sMove.flat = 0;
        break;
    case CHAOS_FROG_HOPS:
        sMove.hold = 0;
        break;
    case CHAOS_GOLF_LINK:
        sMove.golf = sMove.rolling = sMove.charging = sMove.holeSet = 0;
        sMove.shot.x = sMove.shot.z = 0.f;
        break;
    case CHAOS_ROUGH_SEAS:
        sMove.seaYaw = Pack_CamYaw(play) + 0x4000;
        break;
    case CHAOS_PATCHWORK_FLOOR:
        sMove.round = (u8)Pack_Rand(200);
        sMove.roundLeft = 1;
        sMove.on = TILES;
        break;
    case CHAOS_GRAND_ENTRANCE:
        sMove.room = play->roomCtx.curRoom.num;
        sMove.scene = play->sceneId;
        sMove.load = sMove.smoke = 0;
        break;
    case CHAOS_EPONA_MODE:
        sMove.carrots = CARROTS;
        sMove.carrotWait = sMove.burst = sMove.wheeze = 0;
        break;
    case CHAOS_WIND_UP_LINK:
        sMove.spring = SPRING_FULL * 2 / 3;
        break;
    }
}

static void Move_NewScene(void)
{
    sMove.staked = sMove.sling = 0;
    sMove.ballSet = sMove.flat = 0;
    sMove.hold = 0;
    sMove.golf = sMove.rolling = sMove.charging = sMove.holeSet = 0;
    sMove.shot.x = sMove.shot.z = 0.f;
    sMove.load = sMove.smoke = 0;
    sMove.view.set = 0;
}

static void Move_Update(PlayState* play, Player* link)
{
    sMove.frames++;
    if (Move_On(CHAOS_RUBBER_BAND))
        Move_Band(play, link);
    if (Move_On(CHAOS_WRECKING_BALL))
        Move_Ball(play, link);
    if (Move_On(CHAOS_FROG_HOPS))
        Move_Frog(play, link);
    if (Move_On(CHAOS_GOLF_LINK))
        Move_Golf(play, link);
    if (Move_On(CHAOS_ROUGH_SEAS))
        Move_Seas(play, link);
    if (Move_On(CHAOS_PATCHWORK_FLOOR))
        Move_Patch(play, link);
    if (Move_On(CHAOS_GRAND_ENTRANCE))
        Move_Entrance(play, link);
    if (Move_On(CHAOS_EPONA_MODE))
        Move_Epona(play, link);
    if (Move_On(CHAOS_WIND_UP_LINK))
        Move_WindUp(play, link);
}

static void Move_PreDraw(PlayState* play)
{
    if (Move_On(CHAOS_GOLF_LINK) && sMove.golf)
        ChaosBase_HideLink();
}

static void Move_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (Move_On(CHAOS_WRECKING_BALL) && sMove.flat)
    {
        /* Flat, then popping up again */
        k = sMove.flat < 8 ? 1.f - sMove.flat / 8.f : 0.f;
        Matrix_Scale(1.7f - 0.7f * k, 0.06f + 0.94f * k, 1.7f - 0.7f * k, MTXMODE_APPLY);
    }
    if (Move_On(CHAOS_FROG_HOPS) && sMove.crouch)
        Matrix_Translate(0.f, -1500.f - sMove.hold * 22.f, 0.f, MTXMODE_APPLY);
    if (Move_Galloping((Player*)link))
    {
        k = Math_SinS((s16)(sMove.frames * (sMove.burst ? 0x2aaa : 0x1c71) + 0x4000));
        /* Around his hips */
        Matrix_Translate(0.f, EPONA_HIPS + 250.f * k, -700.f, MTXMODE_APPLY);
        Matrix_RotateXS((s16)(0x3600 + k * 0x500), MTXMODE_APPLY);
        Matrix_Translate(0.f, -EPONA_HIPS, 0.f, MTXMODE_APPLY);
    }
    /* In the barrel, up at its angle */
    if (Move_On(CHAOS_GRAND_ENTRANCE) && sMove.load && sMove.load <= LOAD_FRAMES)
    {
        Matrix_Translate(0.f, 2100.f, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(0x2400, MTXMODE_APPLY);
        Matrix_Translate(0.f, -700.f, 0.f, MTXMODE_APPLY);
    }
}

static void Move_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Move_On(CHAOS_FROG_HOPS))
    {
        if (sMove.crouch)
        {
            if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
            {
                rot->x = 0;
                rot->y = limbIndex == LIMB_L_THIGH ? -0x1c00 : 0x1c00;
                rot->z = 0x3400;
            }
            else if (limbIndex == LIMB_L_SHIN || limbIndex == LIMB_R_SHIN)
                rot->z = 0x7000;
            else if (limbIndex == LIMB_UPPER)
                rot->z += 0x800;
        }
        else if (!gPackEv.ground && gChaosState.ctrl && (limbIndex == LIMB_L_SHIN || limbIndex == LIMB_R_SHIN))
            rot->z = 0x400;
    }
    if (Move_Galloping(link))
        Move_EponaLimb(limbIndex, rot);
    if (Move_On(CHAOS_WIND_UP_LINK) && limbIndex != LIMB_ROOT)
    {
        /* Tin joints: they jump from one place to the next */
        rot->x = (s16)((rot->x + 0x600) & ~0xbff);
        rot->z = (s16)((rot->z + 0x600) & ~0xbff);
    }
}

static void Move_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Move_On(CHAOS_RUBBER_BAND) && sMove.staked)
        Move_DrawBand(play, link);
    if (Move_On(CHAOS_WRECKING_BALL) && sMove.ballSet)
        Move_DrawBall(play, link);
    if (Move_On(CHAOS_GOLF_LINK))
        Move_DrawGolf(play, link);
    if (Move_On(CHAOS_PATCHWORK_FLOOR))
        Move_DrawPatch(play, link);
    if (Move_On(CHAOS_GRAND_ENTRANCE) && (sMove.load || sMove.smoke))
        Move_DrawGun(play, link);
    if (Move_On(CHAOS_WIND_UP_LINK))
        Move_DrawKey(play, link);
}

static void Move_DrawHud(PlayState* play, Gfx** dl)
{
    char buf[24];

    if (Move_On(CHAOS_EPONA_MODE))
        Move_DrawCarrots(dl);
    if (Move_On(CHAOS_WIND_UP_LINK))
        Art_Bar(dl, 118, LOW(196), 202, LOW(204), (f32)sMove.spring / SPRING_FULL, sMove.spring < SPRING_FULL / 4 && (sMove.frames & 4) ? 0xff4030ff : 0xf0c040ff);
    if (Move_On(CHAOS_GOLF_LINK) && sMove.golf)
    {
        if (sMove.charging)
            Art_Bar(dl, 110, LOW(196), 210, LOW(206), 0.5f - 0.5f * Math_CosS((s16)sMove.power), 0xff9040ff);
        Brawl_Copy(buf, "Stroke ");
        Pack_Number(buf + 7, sMove.strokes + !sMove.rolling);
        Art_Center(dl, LOW(210), buf, 0xffffffff, 12.f, ART_SHADOW);
    }
}

const ChaosPart kWildMoves = {
    .canPick    = Move_CanPick,
    .start      = Move_Start,
    .update     = Move_Update,
    .newScene   = Move_NewScene,
    .view       = Move_View,
    .preDraw    = Move_PreDraw,
    .linkMatrix = Move_LinkMatrix,
    .limb       = Move_Limb,
    .drawWorld  = Move_DrawWorld,
    .drawHud    = Move_DrawHud,
};
