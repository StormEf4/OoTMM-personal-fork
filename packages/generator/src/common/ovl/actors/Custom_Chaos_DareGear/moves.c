/*
 * Fork: Chaos Mode's "Dare" packs (see dare_local.h): how Link moves.
 * Double Jump, Backwards Long Jump, Momentum, Wide Turns, Crab Walk and
 * Sidehops.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Dare/dare_local.h"

#define JUMP_SPEED      9.f
#define BLJ_GAIN        0.6f
#define BLJ_MAX         40.f
#define MOMENTUM_MAX    3.f
#define MOMENTUM_GAIN   0.025f
#define TURN_RATE       0x180           /* Wide Turns: the most Link turns in a frame */
#define CRAB_TURN       10              /* Crab Walk: turn per unit of the stick up or down */
#define HOP_WAIT        10
#define STICK_DEAD      8

static struct
{
    /* Double Jump */
    u8      jumped;
    /* Backwards Long Jump */
    f32     blj;
    /* Momentum */
    f32     momentum;
    s16     lastYaw;
    /* Wide Turns */
    s16     turnYaw;
    u8      turning;
    /* Crab Walk and Sidehops: Z held */
    u8      zHeld;
    s16     hopYaw;
    u8      hopWait;
}
sMoves;

static int Moves_Free(Player* link)
{
    return gChaosState.ctrl && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER | P1_FIRST_PERSON));
}

/* Link turned to face a new way (as Tank Controls turn him) */
static void Moves_Face(Player* link, s16 yaw)
{
    link->actor.shape.rot.y = yaw;
    link->actor.world.rot.y = yaw;
    LINK_YAW(link) = yaw;
}

/* Z held, as if the player held it: Link sidesteps, his facing fixed */
static void Moves_HoldZ(Input* input)
{
    if (!sMoves.zHeld)
        Dare_Press(input, Z_TRIG);
    else
        input->cur.button |= Z_TRIG;
    sMoves.zHeld = 1;
}

/*
 * Double Jump
 */
static void Moves_DoubleJump(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;
    Vec3f vel = { 0.f, -1.f, 0.f };

    if (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND)
    {
        sMoves.jumped = 0;
        return;
    }
    if (sMoves.jumped || !Moves_Free(link) || !(input->press.button & A_BUTTON) || link->actor.velocity.y > 6.f)
        return;
    /* Not while the hookshot pulls him along */
    for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = a->next)
    {
        if (a->id == ACTOR_ARMS_HOOK && a->update)
            return;
    }
    sMoves.jumped = 1;
    Dare_Release(input, A_BUTTON);
    link->actor.velocity.y = JUMP_SPEED;
    Pack_Voice(link, VOICE_ATTACK);
    PlaySound(SFX_SKIP);
    pos = link->actor.world.pos;
    for (int i = 0; i < 4; ++i)
    {
        vel.x = Pack_RandF(-1.5f, 1.5f);
        vel.z = Pack_RandF(-1.5f, 1.5f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 14, 0xffffffc0);
    }
}

/*
 * Backwards Long Jump: backing up while Z-targeting builds speed
 */
static void Moves_Blj(PlayState* play, Player* link, Input* input)
{
    s16 diff;

    if (Moves_Free(link) && (link->stateFlags1 & P1_Z_TARGET) && Dare_StickAmount(input) > 40.f)
    {
        diff = (s16)(Dare_StickYaw(play, input) - link->actor.shape.rot.y);
        if (diff > 0x6000 || diff < -0x6000)
        {
            sMoves.blj += BLJ_GAIN;
            if (sMoves.blj > BLJ_MAX)
                sMoves.blj = BLJ_MAX;
            if ((gChaosState.ticks % 6) == 0)
                PlaySound(SFX_SKIP);
            ChaosLink_Fling(link->actor.shape.rot.y + 0x8000, sMoves.blj, 1);
            return;
        }
    }
    sMoves.blj *= 0.85f;
    if (sMoves.blj < 0.5f)
        sMoves.blj = 0.f;
    else
        ChaosLink_Fling(link->actor.shape.rot.y + 0x8000, sMoves.blj, 1);
}

/*
 * Momentum: faster the longer he runs straight, and a trip on a sharp turn
 */
static void Moves_Momentum(PlayState* play, Player* link)
{
    f32 speed;
    s16 turn;

    speed = LINK_SPEED(link);
    turn = (s16)(LINK_YAW(link) - sMoves.lastYaw);
    sMoves.lastYaw = LINK_YAW(link);
    if (turn < 0)
        turn = -turn;
    if (!Moves_Free(link) || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || speed < 3.f)
    {
        sMoves.momentum -= 0.1f;
        if (sMoves.momentum < 1.f)
            sMoves.momentum = 1.f;
        return;
    }
    if (turn > 0x2000 && sMoves.momentum > 1.8f)
    {
        sMoves.momentum = 1.f;
        Pack_Trip(play, link);
        PlaySound(NA_SE_PL_SLIPDOWN);
        return;
    }
    if (turn < 0x300)
    {
        sMoves.momentum += MOMENTUM_GAIN;
        if (sMoves.momentum > MOMENTUM_MAX)
            sMoves.momentum = MOMENTUM_MAX;
    }
    else
    {
        sMoves.momentum -= 0.05f;
        if (sMoves.momentum < 1.f)
            sMoves.momentum = 1.f;
    }
    if (sMoves.momentum > 1.01f)
        ChaosLink_Fling(LINK_YAW(link), speed * (sMoves.momentum - 1.f), 1);
}

/*
 * Wide Turns: the way he goes follows the stick slowly
 */
static void Moves_WideTurns(PlayState* play, Player* link, Input* input)
{
    s16 want;
    s16 diff;
    f32 amount;

    amount = Dare_StickAmount(input);
    if (!Moves_Free(link) || amount < STICK_DEAD)
    {
        sMoves.turning = 0;
        return;
    }
    want = Dare_StickYaw(play, input);
    if (!sMoves.turning)
    {
        sMoves.turnYaw = link->actor.shape.rot.y;
        sMoves.turning = 1;
    }
    diff = (s16)(want - sMoves.turnYaw);
    if (diff > TURN_RATE)
        diff = TURN_RATE;
    if (diff < -TURN_RATE)
        diff = -TURN_RATE;
    sMoves.turnYaw += diff;
    Dare_StickWorld(play, input, sMoves.turnYaw, amount);
}

/*
 * Crab Walk: left and right sidestep, up and down turn him
 */
static void Moves_Crab(PlayState* play, Player* link, Input* input)
{
    s8 x;
    s8 y;
    s16 yaw;

    if (!Moves_Free(link))
    {
        sMoves.zHeld = 0;
        return;
    }
    x = input->rel.stick_x;
    y = input->rel.stick_y;
    Moves_HoldZ(input);
    if (y > STICK_DEAD || y < -STICK_DEAD)
        Moves_Face(link, link->actor.shape.rot.y - y * CRAB_TURN);
    yaw = link->actor.shape.rot.y;
    if (x > STICK_DEAD)
        Dare_StickWorld(play, input, yaw - 0x4000, x);
    else if (x < -STICK_DEAD)
        Dare_StickWorld(play, input, yaw + 0x4000, -x);
    else
        Dare_SetStick(input, 0, 0);
}

/*
 * Sidehops: he goes where the stick points, one sidehop after another
 */
static void Moves_Sidehops(PlayState* play, Player* link, Input* input)
{
    f32 amount;

    if (!Moves_Free(link))
    {
        sMoves.zHeld = 0;
        return;
    }
    amount = Dare_StickAmount(input);
    Moves_HoldZ(input);
    if (sMoves.hopWait)
        sMoves.hopWait--;
    if (!(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
    {
        /* In a hop: on the same way */
        Dare_StickWorld(play, input, sMoves.hopYaw, 127.f);
        return;
    }
    if (amount < 30.f)
    {
        Dare_SetStick(input, 0, 0);
        return;
    }
    Dare_Release(input, A_BUTTON);
    if (sMoves.hopWait)
    {
        Dare_SetStick(input, 0, 0);
        return;
    }
    /* Turned so that the way to go is on his right, and a hop right */
    sMoves.hopYaw = Dare_StickYaw(play, input);
    Moves_Face(link, sMoves.hopYaw + 0x4000);
    Dare_StickWorld(play, input, sMoves.hopYaw, 127.f);
    Dare_Press(input, A_BUTTON);
    sMoves.hopWait = HOP_WAIT;
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_MOMENTUM, SIGN_STREAKS, 1, { 0 }, 0xff4010ff, 0xffd870c0 },
    { CHAOS_BLJ, SIGN_STREAKS, 1, { 0 }, 0x4040ffff, 0xffe060c0 },
    { CHAOS_WIDE_TURNS, SIGN_STRIP, 10, { 0 }, 0x201814ff, 0x6c6058a0 },
    { CHAOS_DOUBLE_JUMP, SIGN_AIR + AIR_FEATHER, 5, { 1, 4, 1 }, 0, 0xf4f8ffe0 },
};

static void Moves_Update(PlayState* play, Player* link)
{
    Input* input;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    input = &play->state.input[0];
    if (!link)
        return;
    if (Pack_Running(CHAOS_DOUBLE_JUMP))
        Moves_DoubleJump(play, link, input);
    if (Pack_Running(CHAOS_BLJ) || sMoves.blj > 0.f)
        Moves_Blj(play, link, input);
    if (Pack_Running(CHAOS_MOMENTUM))
        Moves_Momentum(play, link);
    if (Pack_Running(CHAOS_WIDE_TURNS))
        Moves_WideTurns(play, link, input);
    if (Pack_Running(CHAOS_CRAB_WALK))
        Moves_Crab(play, link, input);
    else if (Pack_Running(CHAOS_SIDEHOPS))
        Moves_Sidehops(play, link, input);
    else
        sMoves.zHeld = 0;
}

static void Moves_DrawHud(PlayState* play, Gfx** dl)
{
    char buf[16];
    f32 k;

    if (sMoves.blj >= 1.f)
    {
        /* Bigger the faster */
        Dare_Copy(buf, "BLJ x");
        Dare_Number(buf + 5, (int)sMoves.blj);
        k = 20.f + (sMoves.blj > 14.f ? 14.f : sMoves.blj);
        Art_Center(dl, 160 - k * 0.5f, buf, (gChaosState.ticks & 2) ? 0xffe040ff : 0xff9020ff, k, ART_TITLE);
    }
    if (Pack_Running(CHAOS_MOMENTUM) && sMoves.momentum > 1.05f)
    {
        /* A bar that fills up to triple speed, burning at the end */
        k = (sMoves.momentum - 1.f) / (MOMENTUM_MAX - 1.f);
        Art_Board(dl, ART_STEEL, 100, 150, 220, 177, 0x384868e8, 0x101828e8, 0xb0c8f0ff);
        Art_Text(dl, 106, 152.5f, "MOMENTUM", 0xffffffff, 11.f, ART_SHADOW);
        Art_Bar(dl, 106, 163, 214, 173, k, Art_Mix(0xffd040ff, 0xff3020ff, k > 1.f ? 1.f : k));
        for (int i = 1; i < 6; ++i)
            Art_Fill(dl, 106 + i * 18, 164, 107 + i * 18, 172, 0x00000060);
        if (k > 0.75f)
            Art_Icon(dl, ART_FLAME, 106 + 108 * k, 164 + (gChaosState.ticks & 2), 12, 0xff9020ff);
    }
}

static void Moves_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_DOUBLE_JUMP:
        sMoves.jumped = 0;
        break;
    case CHAOS_MOMENTUM:
        sMoves.momentum = 1.f;
        if (link)
            sMoves.lastYaw = LINK_YAW(link);
        break;
    case CHAOS_WIDE_TURNS:
        sMoves.turning = 0;
        break;
    case CHAOS_CRAB_WALK:
    case CHAOS_SIDEHOPS:
        sMoves.zHeld = 0;
        sMoves.hopWait = 0;
        break;
    }
}

static void Moves_NewScene(void)
{
    sMoves.blj = 0.f;
    sMoves.momentum = 1.f;
    sMoves.turning = 0;
    sMoves.zHeld = 0;
}

const ChaosPart kDareMoves = {
    .start    = Moves_Start,
    .update   = Moves_Update,
    .newScene = Moves_NewScene,
    .drawHud  = Moves_DrawHud,
};
