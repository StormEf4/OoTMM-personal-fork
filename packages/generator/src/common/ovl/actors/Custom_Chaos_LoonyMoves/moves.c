/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * other ways to get around. Yo-Yo Link, Hamster Ball, Skipping Stone, Ballet,
 * Dragged Along and Hopscotch.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"

#define STRING          290.f           /* Yo-Yo Link: how far he gets */
#define HAND_UP         210.f
#define SLEEP_FRAMES    (FPS * 5 / 4)   /* ...spinning at its end */
#define BALL_R          40.f            /* Hamster Ball */
#define BALL_TOP        17.f
#define FLATS           6
#define LEAP_FRAMES     22              /* Ballet */
#define TWIRL_FRAMES    18
#define ROPE            96.f            /* Dragged Along: from the horse to his foot */
#define HORSE_SPEED     13.5f
#define CUTS            5
#define CELL            60.f            /* Hopscotch */
#define CELLS           8
#define LINE_NEAR       3.6f

enum { YO_OUT, YO_SLEEP, YO_BACK };

/* The court's squares, from where he stands: how far ahead, how far to the side */
static const s8 kCourt[CELLS][2] = { { 1, 0 }, { 2, 0 }, { 3, -1 }, { 3, 1 }, { 4, 0 }, { 5, -1 }, { 5, 1 }, { 6, 0 } };

static struct
{
    u16         frames;
    /* Yo-Yo Link */
    u8          yo;
    u8          yoLeft;
    s16         yoSpin;
    Vec3f       hand;
    u8          handOn;
    /* Hamster Ball */
    WildGlide   roll;
    s16         rollYaw;
    f32         rolled;                 /* How far it has turned, */
    f32         round;                  /* and he with it */
    LoonyFlat   flats[FLATS];
    /* Skipping Stone */
    u8          skips;
    u8          skipOf;
    f32         skipSpeed;
    s16         skipYaw;
    s16         skipSpin;
    /* Ballet */
    u8          leap;
    u8          twirl;
    s16         twirlTurn;
    f32         dance;                  /* 0 standing, 1 dancing */
    LoonyTune   tune;
    MtxF        waist;
    u8          waistSet;
    /* Dragged Along */
    ZanyWalker  horse;
    u8          horseState;             /* 0 none, 1 on its way to him, 2 off with him, 3 without him */
    u8          horseLeft;
    u8          cuts;
    u8          lost;                   /* Frames without him */
    s16         horseTurn;
    /* Hopscotch */
    Vec3f       court;
    s16         courtYaw;
    u8          courtOn;
    u8          courtAge;
    u8          tripped;
    u8          feet;                   /* Down: which of them */
    MtxF        cells[CELLS];
}
sMoves;

static int Moves_On(int effect)
{
    return Pack_Running(effect);
}

/* Steep ground: how much (0: flat), and which way down */
static f32 Moves_Slope(Player* link, s16* yaw)
{
    CollisionPoly* poly;
    f32 ny;

    poly = link->actor.floorPoly;
    if (!poly || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        return 0.f;
    ny = poly->normal.y * (1.f / 32767.f);
    if (ny > 0.992f || ny < 0.4f)
        return 0.f;
    *yaw = Wild_Way(poly->normal.x, poly->normal.z);
    return 1.f - ny;
}

/*
 * Yo-Yo Link
 */
static void Moves_YoYo(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    f32 step;

    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    if (!sMoves.handOn || Pack_DistXZ(&sMoves.hand, &link->actor.world.pos) > STRING * 2.f)
    {
        sMoves.hand = link->actor.world.pos;
        sMoves.handOn = 1;
        sMoves.yo = YO_OUT;
    }
    d = Pack_DistXZ(&sMoves.hand, &link->actor.world.pos);
    sMoves.hand.y += (link->actor.world.pos.y - sMoves.hand.y) * 0.1f;
    switch (sMoves.yo)
    {
    case YO_OUT:
        sMoves.yoSpin += (s16)(LINK_SPEED(link) * 0x140);
        if (d < STRING)
            break;
        /* The end of the string: he sleeps, as they call it */
        sMoves.yo = YO_SLEEP;
        sMoves.yoLeft = SLEEP_FRAMES;
        PlaySound(NA_SE_IT_LASH);
        Pack_Note(play, "TWANG!", 0xffe060ff);
        break;
    case YO_SLEEP:
        sMoves.yoLeft--;
        sMoves.yoSpin += 0x1d00;
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        if (sMoves.yoLeft % 4 == 0)
            PlaySound(NA_SE_IT_ROLLING_CUT);
        if (sMoves.yoLeft)
            break;
        sMoves.yo = YO_BACK;
        PlaySound(NA_SE_IT_PULL_FISHING_ROD);
        Pack_Voice(link, VOICE_FALL);
        break;
    case YO_BACK:
        sMoves.yoSpin -= 0x2400;
        Brawl_BlockInput(Wild_Input(play));
        ChaosBase_SafeFall();
        LINK_SPEED(link) = 0.f;
        step = 21.f;
        /* Home, or as far as the walls let him */
        if (d < 40.f || sMoves.yoLeft > 30)
        {
            sMoves.yo = YO_OUT;
            sMoves.yoLeft = 0;
            PlaySound(SFX_THUD);
            Pack_Trip(play, link);
            /* The hand comes along a bit, or he never gets anywhere */
            to = Pack_Ahead(&sMoves.hand, link->actor.shape.rot.y, 130.f, 0.f);
            if (!Pack_Blocked(play, &sMoves.hand, &to))
                sMoves.hand = to;
            break;
        }
        sMoves.yoLeft++;
        Brawl_Push(link, Wild_Yaw(&link->actor.world.pos, &sMoves.hand), step);
        break;
    }
}

static void Moves_DrawYoYo(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    Vec3f top;
    f32 k;
    f32 pull;

    if (!sMoves.handOn)
        return;
    k = THICK;
    at = link->actor.world.pos;
    at.y += 23.f * k;
    /* The hand jerks when it calls him back */
    pull = sMoves.yo == YO_BACK ? 36.f * Math_SinS((s16)(Wild_Clamp(sMoves.yoLeft, 0.f, 16.f) * 0x800)) : 6.f * Math_SinS((s16)(sMoves.frames * 0x300));
    top = sMoves.hand;
    top.y += HAND_UP + pull;
    K3_Begin(play, 0);
    K3_Frame(&f, &top, 0, (s16)(link->actor.shape.rot.y + 0x8000), 0, 1.7f);
    K3_Model(K3M_POINT_HAND, &f, 0);
    top.y += 4.f;
    /* The string, but not right past the camera's nose */
    pull = Wild_Clamp((Pack_Dist(&play->view.eye, &at) - 30.f) / (Pack_Dist(&top, &at) + 1.f), 0.2f, 1.f);
    if (Pack_Dist(&play->view.eye, &top) < Pack_Dist(&play->view.eye, &at))
    {
        top.x = at.x + (top.x - at.x) * pull;
        top.y = at.y + (top.y - at.y) * pull;
        top.z = at.z + (top.z - at.z) * pull;
    }
    K3_Beam(&top, &at, 0.9f, 0xf8f4e8ff);
    K3_Frame(&f, &at, sMoves.yoSpin, link->actor.shape.rot.y, 0, k);
    /* A half on each side of him, a loop of string between them */
    K3_ModelR(K3M_YOYO_HALF, &f, 9.5f, 0.f, 0.f, 0, 0x4000, 0, 0.94f, 0.94f, 0.7f, 0xe02840ff);
    K3_ModelR(K3M_YOYO_HALF, &f, -9.5f, 0.f, 0.f, 0, -0x4000, 0, 0.94f, 0.94f, 0.7f, 0xe02840ff);
}

/*
 * Hamster Ball
 */
static void Moves_Ball(PlayState* play, Player* link)
{
    Input* input;
    f32 k;
    f32 d;
    s16 yaw;

    Loony_Flats(play, sMoves.flats, FLATS, 0);
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sMoves.roll.x = sMoves.roll.z = 0.f;
        sMoves.round *= 0.7f;
        return;
    }
    input = Wild_Input(play);
    k = Brawl_StickAmount(input);
    if (k > 12.f)
    {
        yaw = Brawl_StickYaw(play, input);
        sMoves.roll.x += Math_SinS(yaw) * k * 0.0075f;
        sMoves.roll.z += Math_CosS(yaw) * k * 0.0075f;
    }
    d = Moves_Slope(link, &yaw);
    if (d > 0.f)
    {
        sMoves.roll.x += Math_SinS(yaw) * d * 7.5f;
        sMoves.roll.z += Math_CosS(yaw) * d * 7.5f;
    }
    d = sqrtf(sMoves.roll.x * sMoves.roll.x + sMoves.roll.z * sMoves.roll.z);
    if (d > BALL_TOP)
    {
        sMoves.roll.x *= BALL_TOP / d;
        sMoves.roll.z *= BALL_TOP / d;
        d = BALL_TOP;
    }
    if (Wild_Glide(link, &sMoves.roll, 0.982f, 0.8f))
    {
        PlaySound(NA_SE_EN_AWA_BOUND);
        Pack_Quake(play, 2, 5);
    }
    /* No sword and no rolls in there */
    Pack_Release(input, A_BUTTON | B_BUTTON | R_TRIG);
    if (LINK_SPEED(link) > 4.f)
        LINK_SPEED(link) = 4.f;
    d += LINK_SPEED(link);
    if (d > 0.5f)
        Math_ScaledStepToS(&sMoves.rollYaw, Wild_Way(sMoves.roll.x + Math_SinS(LINK_YAW(link)) * LINK_SPEED(link), sMoves.roll.z + Math_CosS(LINK_YAW(link)) * LINK_SPEED(link)), 0x1000);
    d /= BALL_R;
    sMoves.rolled += d;
    if (sMoves.rolled > 6.2831853f)
        sMoves.rolled -= 6.2831853f;
    /* He stops, it doesn't: up the side he goes, and over */
    if (k <= 12.f && d * BALL_R > 2.2f)
    {
        sMoves.round += d;
        if (sMoves.round > 6.2831853f)
        {
            sMoves.round -= 6.2831853f;
            Pack_Voice(link, VOICE_GROAN);
        }
        if (sMoves.frames % 8 == 0)
            PlaySound(SFX_THUD);
    }
    else if (sMoves.round > 0.f)
    {
        sMoves.round = sMoves.round > 3.1415927f ? sMoves.round + 0.35f : sMoves.round * 0.72f;
        if (sMoves.round > 6.2831853f || sMoves.round < 0.03f)
            sMoves.round = 0.f;
    }
    if (d * BALL_R > 3.f && sMoves.frames % 7 == 0)
        PlaySound(NA_SE_EV_FLOOR_ROLLING);
    if (d * BALL_R < 5.f)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Pack_Dist(&a->world.pos, &link->actor.world.pos) > BALL_R + 14.f)
            continue;
        if (sMoves.frames % 8 == 0)
        {
            Wild_Hit(play, a);
            PlaySound(SFX_HAMMER);
        }
        Loony_Squash(sMoves.flats, FLATS, a, 2 * FPS);
    }
}

static void Moves_DrawBall(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    f32 k;
    s16 pitch;

    k = GROWN ? 1.25f : 1.f;
    at = link->actor.world.pos;
    at.y += BALL_R * k - 2.f;
    pitch = (s16)(int)(sMoves.rolled * (0x8000 / 3.1415927f));
    K3_Begin(play, 0);
    K3_Frame(&f, &at, pitch, sMoves.rollYaw, 0, k);
    K3_Model(K3M_HAMSTER_BALL, &f, 0);
    K3_Begin(play, 1);
    Zany_Shadow(&link->actor.world.pos, 70.f * k, 0x70);
    K3_Frame(&f, &at, 0, 0, 0, k);
    K3_ModelR(K3M_AIR_BUBBLE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.96f, 1.96f, 1.96f, 0xa0e0ff58);
}

/*
 * Skipping Stone
 */
static void Moves_Skip(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMoves.skips = 0;
        return;
    }
    if (!sMoves.skips)
    {
        if (!gPackEv.landed || gPackEv.airFrames < 5)
            return;
        sMoves.skips = sMoves.skipOf = 4 + Pack_Rand(2);
        sMoves.skipYaw = LINK_YAW(link);
        sMoves.skipSpeed = 15.f;
        Pack_Note(play, "Wheee...", 0xa0e0ffff);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    else
    {
        sMoves.skipSpin += 0x1800;
        Brawl_BlockInput(Wild_Input(play));
        Brawl_Push(link, sMoves.skipYaw, sMoves.skipSpeed);
        ChaosBase_SafeFall();
        if (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)
        {
            sMoves.skipYaw = (s16)(2 * link->actor.wallYaw - sMoves.skipYaw + 0x8000);
            PlaySound(SFX_THUD);
        }
        if (!gPackEv.landed && !(gPackEv.ground && sMoves.frames % 4 == 0))
            return;
        sMoves.skips--;
    }
    /* Plink. Plink. Plink, plink, plink */
    Pack_Tone(NA_SE_EV_WATERDROP, 10 - 2 * sMoves.skips);
    PlaySound(NA_SE_EV_BOMB_DROP_WATER);
    Pack_Burst(&link->actor.world.pos, PART_SMOKE, 6, 4.f, 0xe0d8c0b0);
    Pack_SignAt(&link->actor.world.pos, SIGN_WAVE, 60.f, 0, 0xffffff00, 0xffffffc0);
    if (sMoves.skips > 1)
    {
        sMoves.skipSpeed = 7.f + 9.f * sMoves.skips / sMoves.skipOf;
        Zany_Launch(link, 4.5f + 5.f * sMoves.skips / sMoves.skipOf);
        return;
    }
    sMoves.skips = 0;
    Pack_Trip(play, link);
    PlaySound(SFX_THUD);
}

/*
 * Ballet
 */
#define SWAN_BEAT       5
static const LoonyNote kSwan[] = {
    { 7, 4 }, { 0, 1 }, { 2, 1 }, { 3, 1 }, { 5, 1 }, { 7, 3 }, { 3, 1 }, { 7, 3 }, { 3, 1 }, { 7, 3 }, { 0, 1 }, { 3, 1 }, { 0, 1 }, { -4, 1 }, { 3, 1 }, { 0, 3 },
    { TUNE_REST, 1 }, { 5, 1 }, { 3, 1 }, { 2, 1 },
};

/* Kicked by a leg in the air */
static void Moves_Kick(PlayState* play, Player* link)
{
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Pack_Dist(&a->world.pos, &link->actor.world.pos) > 52.f)
            continue;
        Wild_Hit(play, a);
        Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 100.f);
        Pack_Burst(&a->world.pos, PART_STAR, 6, 4.f, 0xffc0e0ff);
        PlaySound(SFX_STRIKE);
    }
}

static void Moves_Ballet(PlayState* play, Player* link)
{
    Input* input;
    f32 amount;

    if (gChaosState.ctrl)
        Loony_Play(&sMoves.tune, kSwan, ARRAY_COUNT(kSwan), SWAN_BEAT, SFX_CURSOR);
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMoves.leap = sMoves.twirl = 0;
        sMoves.dance *= 0.7f;
        return;
    }
    input = Wild_Input(play);
    amount = Brawl_StickAmount(input);
    if (!sMoves.leap && !sMoves.twirl)
    {
        if (amount < 14.f || !gPackEv.ground)
        {
            sMoves.dance *= 0.8f;
            return;
        }
        /* Up into a great leap: always further than he wanted */
        Brawl_Turn(link, Brawl_StickYaw(play, input));
        sMoves.leap = LEAP_FRAMES;
        Zany_Launch(link, 8.6f);
        PlaySound(NA_SE_PL_SKIP);
        Pack_Burst(&link->actor.world.pos, PART_STAR, 5, 3.f, 0xffc0e0ff);
    }
    sMoves.dance += (1.f - sMoves.dance) * 0.4f;
    Brawl_SetStick(input, 0, 0);
    Pack_Release(input, A_BUTTON | R_TRIG);
    LINK_SPEED(link) = 0.f;
    ChaosBase_SafeFall();
    if (sMoves.leap)
    {
        sMoves.leap--;
        Brawl_Push(link, LINK_YAW(link), 11.5f);
        if (sMoves.leap % 6 == 3)
            Moves_Kick(play, link);
        if (sMoves.leap < LEAP_FRAMES - 6 && gPackEv.ground)
            sMoves.leap = 0;
        if (sMoves.leap)
            return;
        sMoves.twirl = TWIRL_FRAMES;
        PlaySound(NA_SE_IT_ROLLING_CUT);
        return;
    }
    /* ...and round and round out of it */
    sMoves.twirl--;
    sMoves.twirlTurn += 0x1c71;
    Brawl_Push(link, LINK_YAW(link), 5.f * sMoves.twirl / TWIRL_FRAMES);
    if (sMoves.twirl % 6 == 3)
        Moves_Kick(play, link);
    Pack_Sign(NULL, SIGN_WHIRL, 34.f, 0, 0xff90c840, 0xffe0f0a0);
    if (!sMoves.twirl)
        sMoves.twirlTurn = 0;
}

static void Moves_BalletLimb(int limb, Vec3s* rot)
{
    f32 k;
    int side;

    k = sMoves.dance;
    if (k < 0.03f)
        return;
    side = Loony_Side(limb);
    if (sMoves.leap)
    {
        switch (limb)
        {
        case LIMB_UPPER: rot->y += (s16)(0x400 * k); break;
        case LIMB_HEAD: rot->z -= (s16)(0x700 * k); break;
        case LIMB_L_THIGH: Loony_Bend(rot, 0, 0x400, -0x4800, k); break;
        case LIMB_R_THIGH: Loony_Bend(rot, 0, -0x400, 0x3c00, k); break;
        case LIMB_L_SHIN: Loony_Bend(rot, 0, 0, 0, k); break;
        case LIMB_R_SHIN: Loony_Bend(rot, 0, 0, 0x200, k); break;
        case LIMB_L_FOOT:
        case LIMB_R_FOOT: Loony_Bend(rot, 0, 0, 0, k); break;
        case LIMB_L_SHOULDER: Loony_Bend(rot, 0, -0x1800, 0x2400, k); break;
        case LIMB_R_SHOULDER: Loony_Bend(rot, 0, 0x3800, 0x4800, k); break;
        case LIMB_L_FOREARM:
        case LIMB_R_FOREARM: Loony_Bend(rot, 0, 0, 0, k); break;
        }
        return;
    }
    switch (limb)
    {
    case LIMB_L_THIGH:
    case LIMB_L_SHIN: Loony_Bend(rot, 0, 0, 0, k); break;
    case LIMB_L_FOOT: Loony_Bend(rot, 0, 0, -0x800, k); break;
    case LIMB_R_THIGH: Loony_Bend(rot, 0, -0x2800, -0x1c00, k); break;
    case LIMB_R_SHIN: Loony_Bend(rot, 0, 0x2000, 0x5800, k); break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER: Loony_Bend(rot, 0, -side * 0x1000, 0x800, k); break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM: Loony_Bend(rot, 0, side * 0x2400, 0x400, k); break;
    }
}

/*
 * Dragged Along
 */
static void Moves_Horse(PlayState* play, Player* link)
{
    ZanyWalker* w;
    Input* input;
    Vec3f to;
    Vec3f from;
    f32 d;
    f32 was;

    w = &sMoves.horse;
    if (!gChaosState.ctrl)
        return;
    if (!sMoves.horseState)
    {
        /* Out of nowhere */
        if (!Zany_SpotSeen(play, 260.f, 420.f, &w->pos) || !Pack_Free(link))
            return;
        w->yaw = Wild_Yaw(&w->pos, &link->actor.world.pos);
        sMoves.horseState = 1;
        sMoves.horseLeft = 3 * FPS;
        sMoves.cuts = CUTS;
        PlaySound(NA_SE_EV_HORSE_NEIGH);
        Pack_Burst(&w->pos, PART_SMOKE, 10, 4.f, 0xd0c0a0c0);
        return;
    }
    if (sMoves.frames % 6 == 0)
        Zany_SoundAt(play, &w->pos, NA_SE_EV_HORSE_RUN);
    if (sMoves.horseState == 1)
    {
        /* Right past him, and the rope's end finds his foot */
        d = Zany_Walk(play, w, &link->actor.world.pos, 12.f, 0x1400);
        if (sMoves.horseLeft)
            sMoves.horseLeft--;
        if ((d > 46.f && sMoves.horseLeft) || !Pack_Free(link))
            return;
        if (d > 200.f)
        {
            sMoves.horseState = 0;
            return;
        }
        sMoves.horseState = 2;
        sMoves.horseTurn = 0;
        PlaySound(NA_SE_IT_LASH);
        Pack_Voice(link, VOICE_FALL);
        Pack_Note(play, "WHOOOAAA!", 0xffc060ff);
        return;
    }
    if (sMoves.horseState == 3)
    {
        to = Pack_Ahead(&w->pos, w->yaw, 100.f, 0.f);
        Zany_Walk(play, w, &to, 17.f, 0x400);
        if (!sMoves.horseLeft || !--sMoves.horseLeft)
            sMoves.horseState = 0;
        return;
    }
    /* A blow, a talk: it waits for him a while */
    if (!Pack_Free(link) || Pack_DistXZ(&w->pos, &link->actor.world.pos) > 500.f)
    {
        w->speed = 0.f;
        if (++sMoves.lost > 2 * FPS)
            sMoves.horseState = 0;
        return;
    }
    sMoves.lost = 0;
    if (sMoves.frames % 17 == 0)
        sMoves.horseTurn = (s16)(Pack_Rand(0xe00) - 0x700);
    from = w->pos;
    to = Pack_Ahead(&w->pos, (s16)(w->yaw + sMoves.horseTurn * 4), 140.f, 0.f);
    /* Not over an edge: he comes after it */
    d = Pack_FloorAt(play, &to, 60.f);
    if (d < w->pos.y - 70.f || Pack_Blocked(play, &w->pos, &to))
        sMoves.horseTurn = sMoves.horseTurn < 0 ? -0x1000 : 0x1000;
    Zany_Walk(play, w, &to, HORSE_SPEED, 0x900);
    if (w->speed <= 0.f)
    {
        w->yaw += 0x2400;
        w->pos = from;
    }
    /* Behind it, wherever the rope takes him */
    was = Pack_DistXZ(&w->pos, &link->actor.world.pos);
    Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &w->pos));
    Brawl_Stop(play, Wild_Input(play));
    input = Wild_Input(play);
    LINK_SPEED(link) = 0.f;
    if (was > ROPE)
    {
        d = was - ROPE;
        if (d > 24.f)
            d = 24.f;
        Pack_Push(Math_SinS(link->actor.shape.rot.y) * d, Math_CosS(link->actor.shape.rot.y) * d);
    }
    ChaosBase_SafeFall();
    Pack_Sign(NULL, SIGN_STRIP, 12.f, 0, 0x60482890, 0xc0a070c0);
    if (sMoves.frames % 4 == 0)
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 1, 3.f, 0xd8c8a0b0);
    if (sMoves.frames % (2 * FPS) == 0)
    {
        /* A stone */
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        Pack_Voice(link, VOICE_DAMAGE);
        PlaySound(SFX_THUD);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 4, 3.f, 0xffe060ff);
    }
    (void)input;
}

/* B, before the game's stop takes it away */
static void Moves_Cut(PlayState* play, Player* link)
{
    if (sMoves.horseState != 2 || !gChaosState.ctrl || !(Wild_Input(play)->press.button & B_BUTTON))
        return;
    PlaySound(SFX_SWING);
    Pack_Tone(NA_SE_IT_SWORD_STRIKE, CUTS - sMoves.cuts);
    Pack_Burst(&link->bodyPartsPos[BP_L_FOOT], PART_STAR, 4, 4.f, 0xffffc0ff);
    if (--sMoves.cuts)
        return;
    sMoves.horseState = 3;
    sMoves.horseLeft = 3 * FPS;
    PlaySound(NA_SE_IT_SWORD_STRIKE_HARD);
    PlaySound(NA_SE_EV_HORSE_NEIGH);
    Pack_Note(play, "SNAP!", 0xa0ff90ff);
    Pack_Trip(play, link);
    Pack_End(CHAOS_DRAGGED_ALONG);
}

static void Moves_DrawHorse(PlayState* play, Player* link)
{
    const ZanyWalker* w;
    MtxF f;
    Vec3f a;
    Vec3f b;
    f32 up;
    s16 step;

    w = &sMoves.horse;
    if (!sMoves.horseState)
        return;
    K3_Begin(play, 0);
    /* A gallop: front and back in turn, its body going with it */
    step = (s16)(sMoves.frames * 0x1300);
    up = 4.f + 5.f * Math_SinS(step);
    a = w->pos;
    a.y += up;
    K3_Frame(&f, &a, (s16)(Math_CosS(step) * 0x500), w->yaw, 0, 1.f);
    K3_Model(K3M_HORSE_BODY, &f, 0);
    for (int i = 0; i < 4; ++i)
        K3_ModelR(K3M_HORSE_LEG, &f, i & 1 ? 7.f : -7.f, 34.f, i & 2 ? 20.f : -20.f, (s16)(Math_SinS((s16)(step + (i & 2 ? 0x5000 : 0) + (i & 1 ? 0xc00 : 0))) * 0x2600), 0, 0, 1.f, 1.f, 1.f, 0);
    if (sMoves.horseState == 3)
        return;
    a = Pack_Ahead(&w->pos, w->yaw, -26.f, 46.f + up);
    if (sMoves.horseState == 2)
        b = link->bodyPartsPos[BP_L_FOOT];
    else
    {
        b = Pack_Ahead(&w->pos, (s16)(w->yaw + Math_SinS((s16)(sMoves.frames * 0x900)) * 0x900), -88.f, 3.f);
    }
    K3_Beam(&a, &b, 2.2f, 0xc8a060ff);
}

static void Moves_CutHud(Gfx** dl)
{
    if (sMoves.horseState == 2)
        Loony_Prompt(dl, 94.f, "Cut the rope! " ART_B, 1.f - (f32)sMoves.cuts / CUTS, 0xffc060ff);
}

/*
 * Hopscotch
 */
static void Moves_NewCourt(PlayState* play, Player* link)
{
    Vec3f at;

    sMoves.court = link->actor.world.pos;
    sMoves.courtYaw = LINK_YAW(link);
    sMoves.courtOn = 0;
    sMoves.courtAge = 0;
    /* As far as the ground goes */
    for (int i = 0; i < CELLS; ++i)
    {
        at = Pack_Ahead(&sMoves.court, sMoves.courtYaw, kCourt[i][0] * CELL, 0.f);
        at = Pack_Ahead(&at, sMoves.courtYaw + 0x4000, -kCourt[i][1] * CELL * 0.5f, 0.f);
        if (!Zany_FlatFrame(play, &sMoves.cells[i], &at, sMoves.courtYaw, 0.7f, 1.f))
            break;
        sMoves.courtOn++;
    }
    PlaySound(NA_SE_PL_SIT_ON_HORSE);
}

/* On a line: how close, over the ground, in the court's own directions */
static int Moves_OnLine(const Vec3f* foot)
{
    Vec3f d;
    f32 ahead;
    f32 side;
    f32 s;
    f32 c;
    f32 a;
    f32 b;

    d.x = foot->x - sMoves.court.x;
    d.z = foot->z - sMoves.court.z;
    s = Math_SinS(sMoves.courtYaw);
    c = Math_CosS(sMoves.courtYaw);
    ahead = d.x * s + d.z * c;
    side = -(d.x * c - d.z * s);
    for (int i = 0; i < sMoves.courtOn; ++i)
    {
        a = fabsf(ahead - kCourt[i][0] * CELL) - CELL * 0.5f;
        b = fabsf(side - kCourt[i][1] * CELL * 0.5f) - CELL * 0.5f;
        if ((fabsf(a) < LINE_NEAR && b < LINE_NEAR) || (fabsf(b) < LINE_NEAR && a < LINE_NEAR))
            return 1;
    }
    return 0;
}

static void Moves_Hopscotch(PlayState* play, Player* link)
{
    static const u8 kFeet[] = { BP_L_FOOT, BP_R_FOOT };
    f32 d;

    if (sMoves.tripped)
        sMoves.tripped--;
    if (!gChaosState.ctrl || !Pack_Standing(link))
        return;
    if (sMoves.courtAge < 200)
        sMoves.courtAge++;
    d = Pack_DistXZ(&sMoves.court, &link->actor.world.pos);
    /* Off to somewhere else, or at its end: the next one */
    if ((!sMoves.courtOn && sMoves.frames % 10 == 0) || d > CELL * 7.2f
        || (d > CELL * 1.5f && ABS((s16)(Wild_Yaw(&sMoves.court, &link->actor.world.pos) - sMoves.courtYaw)) > 0x1c00))
    {
        if (LINK_SPEED(link) > 1.f || !sMoves.courtOn)
            Moves_NewCourt(play, link);
        return;
    }
    /* Only where a foot comes down counts: over a line is fine */
    for (int i = 0; i < 2; ++i)
    {
        const Vec3f* foot = &link->bodyPartsPos[kFeet[i]];
        int was = sMoves.feet >> i & 1;

        sMoves.feet &= ~(1 << i);
        if (foot->y > link->actor.world.pos.y + 4.5f * THICK)
            continue;
        sMoves.feet |= 1 << i;
        if (was || sMoves.tripped || LINK_SPEED(link) < 0.6f || sMoves.courtAge < 2 * CELLS || !Moves_OnLine(foot))
            continue;
        sMoves.tripped = FPS * 7 / 2;
        Pack_Trip(play, link);
        Pack_Note(play, "On the line!", 0xff9080ff);
        PlaySound(SFX_CANCEL);
        PlaySound(SFX_THUD);
        return;
    }
}

/* Digits as chalk strokes: top, upper left, upper right, middle, lower left, lower right, bottom */
static const u8 kStrokes[CELLS] = { 0x24, 0x5d, 0x6d, 0x2e, 0x6b, 0x7b, 0x25, 0x7f };

static void Moves_DrawCourt(PlayState* play)
{
    static const s8 kStroke[7][3] = { { 0, 14, 0 }, { -8, 7, 1 }, { 8, 7, 1 }, { 0, 0, 0 }, { -8, -7, 1 }, { 8, -7, 1 }, { 0, -14, 0 } };
    const MtxF* f;
    u32 chalk;
    f32 h;

    h = CELL * 0.5f;
    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < sMoves.courtOn && i * 2 < sMoves.courtAge; ++i)
    {
        f = &sMoves.cells[i];
        chalk = sMoves.tripped > 3 * FPS && (sMoves.frames & 4) ? 0xff9080e0 : 0xf8f8f0d8;
        K3_Part(K3_CUBE, f, 0.f, 0.f, -h, CELL, 0.6f, 2.6f, chalk);
        K3_Part(K3_CUBE, f, 0.f, 0.f, h, CELL, 0.6f, 2.6f, chalk);
        K3_Part(K3_CUBE, f, -h, 0.f, 0.f, 2.6f, 0.6f, CELL, chalk);
        K3_Part(K3_CUBE, f, h, 0.f, 0.f, 2.6f, 0.6f, CELL, chalk);
        for (int s = 0; s < 7; ++s)
        {
            if (kStrokes[i] >> s & 1)
                K3_Part(K3_CUBE, f, -kStroke[s][0], 0.f, kStroke[s][1], kStroke[s][2] ? 2.6f : 15.f, 0.6f, kStroke[s][2] ? 13.f : 2.6f, chalk);
        }
    }
    K3_Glow(0);
}

/*
 * The hooks
 */
static int Moves_CanPick(PlayState* play, int effect)
{
    if (effect == CHAOS_HOPSCOTCH || effect == CHAOS_YO_YO_LINK || effect == CHAOS_HAMSTER_BALL)
        return 1;
    return Loony_OwnBody(play);
}

static void Moves_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_YO_YO_LINK:
        sMoves.handOn = sMoves.yo = sMoves.yoLeft = 0;
        sMoves.yoSpin = 0;
        break;
    case CHAOS_HAMSTER_BALL:
        sMoves.roll.x = sMoves.roll.z = 0.f;
        sMoves.round = sMoves.rolled = 0.f;
        sMoves.rollYaw = LINK_YAW(GET_PLAYER(play));
        memset(sMoves.flats, 0, sizeof(sMoves.flats));
        break;
    case CHAOS_SKIPPING_STONE:
        sMoves.skips = 0;
        break;
    case CHAOS_BALLET:
        sMoves.leap = sMoves.twirl = 0;
        sMoves.twirlTurn = 0;
        sMoves.dance = 0.f;
        sMoves.tune.at = 0;
        sMoves.tune.left = 0;
        break;
    case CHAOS_DRAGGED_ALONG:
        sMoves.horseState = 0;
        break;
    case CHAOS_HOPSCOTCH:
        sMoves.courtOn = 0;
        sMoves.tripped = FPS;
        break;
    }
}

static int Moves_Busy(void)
{
    /* It still has to run off */
    return sMoves.horseState == 3;
}

static void Moves_End(PlayState* play, int effect)
{
    if (effect == CHAOS_HAMSTER_BALL)
        Loony_Flats(play, sMoves.flats, FLATS, 1);
    if (effect == CHAOS_DRAGGED_ALONG && sMoves.horseState)
    {
        sMoves.horseState = 3;
        sMoves.horseLeft = 3 * FPS;
    }
}

static void Moves_NewScene(void)
{
    sMoves.handOn = sMoves.horseState = sMoves.courtOn = sMoves.skips = sMoves.leap = sMoves.twirl = sMoves.waistSet = 0;
    sMoves.roll.x = sMoves.roll.z = 0.f;
    memset(sMoves.flats, 0, sizeof(sMoves.flats));
}

static void Moves_Update(PlayState* play, Player* link)
{
    sMoves.frames++;
    if (Moves_On(CHAOS_YO_YO_LINK))
        Moves_YoYo(play, link);
    if (Moves_On(CHAOS_HAMSTER_BALL))
        Moves_Ball(play, link);
    if (Moves_On(CHAOS_SKIPPING_STONE))
        Moves_Skip(play, link);
    if (Moves_On(CHAOS_BALLET))
        Moves_Ballet(play, link);
    if (Moves_On(CHAOS_DRAGGED_ALONG))
    {
        Moves_Cut(play, link);
        if (Moves_On(CHAOS_DRAGGED_ALONG))
            Moves_Horse(play, link);
    }
    else if (sMoves.horseState == 3)
        Moves_Horse(play, link);
    if (Moves_On(CHAOS_HOPSCOTCH))
        Moves_Hopscotch(play, link);
}

static void Moves_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    k = HIPS / 2300.f;
    sMoves.waistSet = 0;
    if (Moves_On(CHAOS_YO_YO_LINK) && sMoves.yo != YO_OUT)
    {
        Matrix_Translate(0.f, 2300.f * k, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(sMoves.yoSpin, MTXMODE_APPLY);
        Matrix_Translate(0.f, -2300.f * k, 0.f, MTXMODE_APPLY);
    }
    if (Moves_On(CHAOS_HAMSTER_BALL) && sMoves.round > 0.f)
    {
        /* Around the ball's middle, the way it rolls */
        s16 way = (s16)(sMoves.rollYaw - link->shape.rot.y);

        Matrix_Translate(0.f, (BALL_R - 2.f) * 100.f * (GROWN ? 1.25f : 1.f), 0.f, MTXMODE_APPLY);
        Matrix_RotateYS(way, MTXMODE_APPLY);
        Matrix_RotateXS((s16)(int)(sMoves.round * (0x8000 / 3.1415927f)), MTXMODE_APPLY);
        Matrix_RotateYS(-way, MTXMODE_APPLY);
        Matrix_Translate(0.f, (2.f - BALL_R) * 100.f * (GROWN ? 1.25f : 1.f), 0.f, MTXMODE_APPLY);
    }
    if (Moves_On(CHAOS_SKIPPING_STONE) && sMoves.skips)
    {
        Matrix_RotateYS(sMoves.skipSpin, MTXMODE_APPLY);
        Loony_Lay(900.f, -2300.f, 0x4000);
    }
    if (Moves_On(CHAOS_BALLET))
    {
        if (sMoves.twirl)
            Matrix_RotateYS(sMoves.twirlTurn, MTXMODE_APPLY);
        if (sMoves.leap)
            Matrix_Translate(0.f, 300.f, 0.f, MTXMODE_APPLY);
    }
    if (Moves_On(CHAOS_DRAGGED_ALONG) && sMoves.horseState == 2)
        Loony_Lay(520.f + 120.f * fabsf(Math_SinS((s16)(sMoves.frames * 0xd00))), 2400.f, -0x4000);
}

static void Moves_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    int side;

    side = Loony_Side(limbIndex);
    if (Moves_On(CHAOS_BALLET))
    {
        Moves_BalletLimb(limbIndex, rot);
        if (limbIndex == LIMB_WAIST)
        {
            K3_LimbFrame(&sMoves.waist, pos, rot);
            sMoves.waistSet = 1;
        }
    }
    if (Moves_On(CHAOS_SKIPPING_STONE) && sMoves.skips)
    {
        if (limbIndex == LIMB_HEAD)
            rot->z -= 0x3000;
        else if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x4000, 0x4000);
        else if (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM || limbIndex == LIMB_L_SHIN || limbIndex == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x100);
        else if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x1000, 0);
    }
    if (Moves_On(CHAOS_DRAGGED_ALONG) && sMoves.horseState == 2)
    {
        wave = (s16)(Math_SinS((s16)(sMoves.frames * 0xb00 + side * 0x3000)) * 0x700);
        if (limbIndex == LIMB_HEAD)
            rot->z += 0x1000;
        else if (limbIndex == LIMB_L_THIGH)
            Loony_Rot(rot, 0, 0x200, -0x900);
        else if (limbIndex == LIMB_L_SHIN)
            Loony_Rot(rot, 0, 0, 0);
        else if (limbIndex == LIMB_R_THIGH)
            Loony_Rot(rot, 0, -0x1000, (s16)(-0x1c00 + wave));
        else if (limbIndex == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x2400);
        else if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0xc00, (s16)(0x600 + wave));
        else if (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, 0, 0x600);
    }
}

static void Moves_DrawHud(PlayState* play, Gfx** dl)
{
    if (Moves_On(CHAOS_DRAGGED_ALONG))
        Moves_CutHud(dl);
}

static void Moves_DrawWorld(PlayState* play)
{
    Player* link;
    MtxF f;
    Vec3f at;
    f32 k;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Moves_On(CHAOS_HOPSCOTCH) && sMoves.courtOn)
        Moves_DrawCourt(play);
    if (sMoves.horseState)
        Moves_DrawHorse(play, link);
    if (link->stateFlags1 & P1_FIRST_PERSON)
        return;
    if (Moves_On(CHAOS_BALLET) && sMoves.waistSet)
    {
        at.x = sMoves.waist.xw;
        at.y = sMoves.waist.yw - 2.f * THICK;
        at.z = sMoves.waist.zw;
        K3_Begin(play, 0);
        K3_Frame(&f, &at, (s16)(sMoves.leap ? 0x600 : 0), (s16)(link->actor.shape.rot.y + sMoves.twirlTurn), 0, 0.86f * THICK);
        /* It flies up as he comes down, and swings on for a moment */
        k = sMoves.leap ? Math_SinS((s16)(sMoves.frames * 0xe00)) * 0.6f : Math_SinS((s16)(sMoves.frames * 0x1000)) * 0.18f;
        K3_ModelR(K3M_TUTU, &f, 0.f, k, 0.f, 0, 0, 0, 1.f - 0.06f * k, 1.f + k, 1.f - 0.06f * k, 0);
    }
    if (Moves_On(CHAOS_YO_YO_LINK))
        Moves_DrawYoYo(play, link);
    /* The see-through one last */
    if (Moves_On(CHAOS_HAMSTER_BALL))
        Moves_DrawBall(play, link);
}

const ChaosPart kLoonyMoves = {
    .canPick    = Moves_CanPick,
    .start      = Moves_Start,
    .busy       = Moves_Busy,
    .end        = Moves_End,
    .update     = Moves_Update,
    .newScene   = Moves_NewScene,
    .linkMatrix = Moves_LinkMatrix,
    .limb       = Moves_Limb,
    .drawHud    = Moves_DrawHud,
    .drawWorld  = Moves_DrawWorld,
};
