/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): how Link moves.
 * Most of these hold or turn the stick for him, or push him (the Chaos
 * module's fling) the way the game pushes him when he is hit.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"

#define MOTION_STEP     4               /* Stop Motion: a new pose every 4 frames (15 a second) */
#define MAX_JOINTS      32
#define MAX_PUSHES      6
#define STICK_TIME      FPS             /* Sticky Walls: stuck this long */

/* Player state bits (the same in both games) */
#define P1_HANGING      (1 << 13)       /* Hanging from a ledge */
#define P1_CLIMBING     (1 << 21)       /* On a ladder or a vine */

typedef struct
{
    Actor*  actor;
    s16     id;
    s16     yaw;
    u8      left;
}
MotionPush;

static struct
{
    /* Stop Motion */
    Vec3s       joints[MAX_JOINTS];
    Vec3s       jointsSaved[MAX_JOINTS];
    Vec3f       pos;
    Vec3s       rot;
    Vec3f       posSaved;
    Vec3s       rotSaved;
    u8          jointCount;
    u8          motionSet;
    u8          motionSwapped;
    u8          motionWait;
    s8          swingState;     /* His meleeWeaponState, while the held pose is drawn */
    u8          swinging;
    u8          redrawing;
    /* Orbit */
    s8          orbitWay;
    /* Rolling Stone */
    u8          rolling;
    u8          rollFrames;
    /* Belly Flop */
    u8          jumping;
    MotionPush  pushes[MAX_PUSHES];
    u8          pushCount;
    /* Slippery Grip */
    u8          gripFrames;
    /* Sticky Walls */
    u8          stuckLeft;
    u8          stuckWait;
    /* Human Cannonball */
    u8          cannonWait;
}
sMotion;

/*
 * Grid Walk: eight ways only
 */
static void Motion_Grid(Input* input)
{
    Vec3f zero = { 0.f, 0.f, 0.f };
    Vec3f stick;
    f32 amount;
    s16 yaw;

    amount = Plus_StickAmount(input);
    if (amount < STICK_DEAD)
        return;
    stick.x = input->rel.stick_x;
    stick.y = 0.f;
    stick.z = input->rel.stick_y;
    yaw = Math_Vec3f_Yaw(&zero, &stick);
    yaw = (s16)(((yaw + 0x1000) & 0xe000));
    Plus_SetStick(input, (s8)(amount * Math_SinS(yaw)), (s8)(amount * Math_CosS(yaw)));
}

/*
 * Orbit: around the closest enemy
 */
static void Motion_Orbit(PlayState* play, Player* link, Input* input)
{
    Actor* enemy;
    f32 d;
    s16 out;
    s16 yaw;

    if (!Pack_Standing(link))
        return;
    enemy = Plus_NearestEnemy(play, &link->actor.world.pos, 600.f, 0);
    if (!enemy)
        return;
    if (input->rel.stick_x > 30)
        sMotion.orbitWay = 1;
    else if (input->rel.stick_x < -30)
        sMotion.orbitWay = -1;
    if (!sMotion.orbitWay)
        sMotion.orbitWay = 1;

    /* Along the circle, drawn in or out to keep about 120 away */
    out = Math_Vec3f_Yaw(&enemy->world.pos, &link->actor.world.pos);
    d = Math_Vec3f_DistXZ(&enemy->world.pos, &link->actor.world.pos);
    yaw = out + sMotion.orbitWay * 0x4000;
    if (d > 150.f)
        yaw -= sMotion.orbitWay * 0x1000;
    else if (d < 90.f)
        yaw += sMotion.orbitWay * 0x1000;
    Plus_StickWorld(play, input, yaw, 60.f);
}

/*
 * Rolling Stone: one roll after another, until a wall
 */
static void Motion_Rolling(PlayState* play, Player* link, Input* input)
{
    s16 yaw;

    if (gPackEv.rolled)
    {
        sMotion.rolling = 1;
        sMotion.rollFrames = 0;
    }
    if (!sMotion.rolling)
        return;
    if (sMotion.rollFrames < 255)
        sMotion.rollFrames++;
    if ((sMotion.rollFrames > 6 && (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)) || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMotion.rolling = 0;
        return;
    }
    /* The stick only steers */
    if (Plus_StickAmount(input) > 30.f)
        yaw = Plus_CamYaw(play) + Math_Vec3f_Yaw(&(Vec3f){ 0.f, 0.f, 0.f }, &(Vec3f){ -input->rel.stick_x, 0.f, input->rel.stick_y });
    else
        yaw = link->actor.shape.rot.y;
    Plus_StickWorld(play, input, yaw, 80.f);
    if (!Pack_Rolling(link) && Pack_Standing(link))
        Plus_Press(input, A_BUTTON);
}

/*
 * Belly Flop: the pushes it gives the enemies around
 */
static void Motion_BellyFlop(PlayState* play, Player* link)
{
    MotionPush* p;
    Vec3f pos;
    Vec3f vel;
    int n;

    if (gPackEv.jumped)
        sMotion.jumping = 1;
    if (gPackEv.landed && sMotion.jumping)
    {
        sMotion.jumping = 0;
        if (!(link->stateFlags1 & P1_WATER))
        {
            Pack_Trip(play, link);
            Actor_PlaySfx(&link->actor, SFX_THUD);
            Plus_Quake(play, 4, 8);
            for (int i = 0; i < 8; ++i)
            {
                pos = link->actor.world.pos;
                vel.x = Math_SinS((s16)(i * 0x2000)) * 3.f;
                vel.y = 0.5f;
                vel.z = Math_CosS((s16)(i * 0x2000)) * 3.f;
                Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0xc0b090c0);
            }
            sMotion.pushCount = 0;
            for (Actor* a = Pack_Enemies(play); a && sMotion.pushCount < MAX_PUSHES; a = a->next)
            {
                if (!Pack_LiveEnemy(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 130.f)
                    continue;
                p = &sMotion.pushes[sMotion.pushCount++];
                p->actor = a;
                p->id = a->id;
                p->yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
                p->left = 8;
                Plus_Stun(a, FPS, COLOR_NONE, 0);
            }
        }
    }

    n = 0;
    for (int i = 0; i < sMotion.pushCount; ++i)
    {
        p = &sMotion.pushes[i];
        if (!p->left || !Plus_EnemyOk(play, p->actor) || p->actor->id != p->id)
            continue;
        p->left--;
        p->actor->world.pos.x += Math_SinS(p->yaw) * 6.f;
        p->actor->world.pos.z += Math_CosS(p->yaw) * 6.f;
        sMotion.pushes[n++] = *p;
    }
    sMotion.pushCount = n;
}

/*
 * Slippery Grip
 */
static void Motion_Grip(PlayState* play, Player* link, Input* input)
{
    if (link->stateFlags1 & P1_CLIMBING)
    {
        /* A second of climbing, then half a second sliding back down */
        sMotion.gripFrames++;
        if (sMotion.gripFrames > FPS + FPS / 2)
            sMotion.gripFrames = 0;
        if (sMotion.gripFrames > FPS)
            Plus_SetStick(input, 0, -70);
        return;
    }
    if (link->stateFlags1 & P1_HANGING)
    {
        /* A second hanging on, then he lets go */
        if (sMotion.gripFrames < 255)
            sMotion.gripFrames++;
        if (sMotion.gripFrames > FPS)
        {
            Plus_StickWorld(play, input, link->actor.shape.rot.y + 0x8000, 70.f);
            Plus_Release(input, A_BUTTON);
        }
        return;
    }
    sMotion.gripFrames = 0;
}

/*
 * Sticky Walls
 */
static void Motion_Sticky(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;

    if (sMotion.stuckLeft)
    {
        sMotion.stuckLeft--;
        Plus_SetStick(input, 0, 0);
        Plus_Release(input, A_BUTTON | B_BUTTON);
        LINK_SPEED(link) = 0.f;
        if (!sMotion.stuckLeft)
            sMotion.stuckWait = FPS;
        return;
    }
    if (sMotion.stuckWait)
    {
        sMotion.stuckWait--;
        return;
    }
    if (!Pack_Standing(link) || !(link->actor.bgCheckFlags & BGCHECKFLAG_WALL) || Plus_StickAmount(input) < 40.f)
        return;
    sMotion.stuckLeft = STICK_TIME;
    Actor_PlaySfx(&link->actor, SFX_DIRT);
    pos = link->actor.world.pos;
    pos.y += 55.f;
    Pack_FloatText(&pos, "*stuck*", 0xa0ff80ff, 0);
}

/*
 * Human Cannonball
 */
static void Motion_Cannon(PlayState* play, Player* link)
{
    Vec3f pos;

    if (sMotion.cannonWait)
    {
        sMotion.cannonWait--;
        return;
    }
    if (!Pack_Standing(link))
        return;
    sMotion.cannonWait = 5 * FPS + Pack_Rand(2 * FPS);
    pos = link->actor.world.pos;
    Pack_Blast(play, &pos);
    ChaosLink_Fling(link->actor.shape.rot.y, 22.f, 12);
    link->actor.velocity.y = 12.f;
    ChaosLink_SafeFall();
    Pack_Voice(link, VOICE_SURPRISE);
}

/*
 * Glued Feet: no step off a ledge, no jump
 */
static void Motion_Glued(PlayState* play, Player* link, Input* input)
{
    Vec3f ahead;
    f32 dist;
    f32 floor;

    if (!Pack_Standing(link))
        return;
    if (link->stateFlags1 & P1_Z_TARGET)
        Plus_Release(input, A_BUTTON);
    if (LINK_SPEED(link) < 0.5f)
        return;
    dist = LINK_SPEED(link) * 3.f;
    if (dist < 25.f)
        dist = 25.f;
    ahead = link->actor.world.pos;
    ahead.x += Math_SinS(LINK_YAW(link)) * dist;
    ahead.z += Math_CosS(LINK_YAW(link)) * dist;
    ahead.y += 40.f;
    floor = Pack_Floor(play, &ahead);
    if (floor > link->actor.world.pos.y - 40.f)
        return;
    /* A drop ahead: not a step further */
    LINK_SPEED(link) = 0.f;
    link->actor.speed = 0.f;
    Plus_SetStick(input, 0, 0);
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_LUNGE, SIGN_STREAKS, 1, { 0 }, 0xff8020ff, 0xffe0a0b0 },
    { CHAOS_ROLLING_STONE, SIGN_STREAKS, 1, { 0 }, 0x806040ff, 0xe0c8a0a0 },
    { CHAOS_SLIPPERY_GRIP, SIGN_AIR + ART_BUBBLE, 8, { 0, 5, 0 }, 0, 0xd0f0ffd0 },
    { CHAOS_STICKY_WALLS, SIGN_AIR + ART_BUBBLE, 6, { 0, -3, 0 }, 0, 0x90e060e0 },
    { CHAOS_GLUED_FEET, SIGN_LIQUID, 34, { 0 }, 0xc8902cff, 0xfff4c8f0 },
    { CHAOS_GLUED_FEET, SIGN_STRIP, 7, { 0 }, 0xc8901cff, 0xfff0a0c0 },
};

static void Motion_Update(PlayState* play, Player* link)
{
    Input* input;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    if (!gChaosState.ctrl)
        return;
    input = &play->state.input[0];

    if (Pack_Running(CHAOS_GRID_WALK))
        Motion_Grid(input);
    if (Pack_Running(CHAOS_ORBIT))
        Motion_Orbit(play, link, input);
    if (Pack_Running(CHAOS_ROLLING_STONE))
        Motion_Rolling(play, link, input);
    else
        sMotion.rolling = 0;
    if (Pack_Running(CHAOS_LUNGE) && gPackEv.swung && !gPackEv.spin && Pack_Standing(link))
        ChaosLink_Fling(link->actor.shape.rot.y, 9.f, 6);
    if (Pack_Running(CHAOS_BELLY_FLOP) || sMotion.pushCount)
        Motion_BellyFlop(play, link);
    if (Pack_Running(CHAOS_SLIPPERY_GRIP))
        Motion_Grip(play, link, input);
    if (Pack_Running(CHAOS_STICKY_WALLS))
        Motion_Sticky(play, link, input);
    else
        sMotion.stuckLeft = 0;
    if (Pack_Running(CHAOS_HUMAN_CANNONBALL))
        Motion_Cannon(play, link);
    if (Pack_Running(CHAOS_GLUED_FEET))
        Motion_Glued(play, link, input);
}

/*
 * Stop Motion: Link drawn in the pose he had a few frames ago, where he was
 * then. While he swings, the sword's reach (worked out as he is drawn) must
 * still be where it really is: the held pose is drawn with the swing off,
 * then he is drawn again where he really is, with the swing on, and that
 * picture dropped (Motion_DrawWorld)
 */
static int Motion_CanFreeze(PlayState* play, Player* link)
{
    return Pack_Free(link) && !Player_InCsMode(play) && link->skelAnime.jointTable && link->skelAnime.limbCount + 1 <= MAX_JOINTS;
}

static void Motion_PreDraw(PlayState* play)
{
    Player* link;
    int n;

    sMotion.motionSwapped = 0;
    sMotion.swinging = 0;
    link = GET_PLAYER(play);
    if (!Pack_Running(CHAOS_STOP_MOTION) || !link || !Motion_CanFreeze(play, link))
    {
        sMotion.motionSet = 0;
        return;
    }
    n = link->skelAnime.limbCount + 1;
    if (!sMotion.motionSet || ++sMotion.motionWait >= MOTION_STEP || sMotion.jointCount != n)
    {
        /* A new pose */
        memcpy(sMotion.joints, link->skelAnime.jointTable, n * sizeof(Vec3s));
        sMotion.pos = link->actor.world.pos;
        sMotion.rot = link->actor.shape.rot;
        sMotion.jointCount = n;
        sMotion.motionSet = 1;
        sMotion.motionWait = 0;
        return;
    }
    /* Too far from the pose (a warp, a fall): no freeze */
    if (Math_Vec3f_DistXYZ(&sMotion.pos, &link->actor.world.pos) > 60.f)
    {
        sMotion.motionSet = 0;
        return;
    }
    memcpy(sMotion.jointsSaved, link->skelAnime.jointTable, n * sizeof(Vec3s));
    sMotion.posSaved = link->actor.world.pos;
    sMotion.rotSaved = link->actor.shape.rot;
    memcpy(link->skelAnime.jointTable, sMotion.joints, n * sizeof(Vec3s));
    link->actor.world.pos = sMotion.pos;
    link->actor.shape.rot = sMotion.rot;
    sMotion.motionSwapped = 1;
    if (link->meleeWeaponState != 0)
    {
        sMotion.swingState = link->meleeWeaponState;
        sMotion.swinging = 1;
        link->meleeWeaponState = 0;
    }
}

/* Where he really is, as he really is */
static void Motion_Restore(Player* link)
{
    memcpy(link->skelAnime.jointTable, sMotion.jointsSaved, sMotion.jointCount * sizeof(Vec3s));
    link->actor.world.pos = sMotion.posSaved;
    link->actor.shape.rot = sMotion.rotSaved;
    if (sMotion.swinging)
    {
        link->meleeWeaponState = sMotion.swingState;
        sMotion.swinging = 0;
    }
}

static int Motion_WantsLink(void)
{
    return Pack_Running(CHAOS_STOP_MOTION);
}

static void Motion_DrawWorld(PlayState* play)
{
    Player* link;
    Gfx* opa;
    Gfx* xlu;

    if (!sMotion.motionSwapped || !sMotion.swinging || sMotion.redrawing)
        return;
    link = GET_PLAYER(play);
    if (!link || !link->actor.draw)
        return;
    Motion_Restore(link);
    sMotion.motionSwapped = 0;

    /* Drawn again with the swing on, as Actor_Draw does it, and dropped */
    sMotion.redrawing = 1;
    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(link->actor.world.pos.x, link->actor.world.pos.y + link->actor.shape.yOffset * link->actor.scale.y,
        link->actor.world.pos.z, &link->actor.shape.rot);
    Matrix_Scale(link->actor.scale.x, link->actor.scale.y, link->actor.scale.z, MTXMODE_APPLY);
    ((ActorFunc)link->actor.draw)(&link->actor, play);
    Matrix_Pop();
    POLY_OPA_DISP = opa;
    POLY_XLU_DISP = xlu;
    CLOSE_DISPS();
    sMotion.redrawing = 0;
}

static void Motion_PostDraw(PlayState* play)
{
    Player* link;

    if (!sMotion.motionSwapped)
        return;
    sMotion.motionSwapped = 0;
    link = GET_PLAYER(play);
    if (!link)
        return;
    Motion_Restore(link);
}

/*
 * The hooks
 */
static int Motion_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ORBIT:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Motion_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STOP_MOTION:
        sMotion.motionSet = 0;
        break;
    case CHAOS_ORBIT:
        sMotion.orbitWay = 0;
        break;
    case CHAOS_ROLLING_STONE:
        sMotion.rolling = 0;
        break;
    case CHAOS_BELLY_FLOP:
        sMotion.jumping = 0;
        break;
    case CHAOS_SLIPPERY_GRIP:
        sMotion.gripFrames = 0;
        break;
    case CHAOS_STICKY_WALLS:
        sMotion.stuckLeft = 0;
        sMotion.stuckWait = 0;
        break;
    case CHAOS_HUMAN_CANNONBALL:
        sMotion.cannonWait = 2 * FPS;
        break;
    }
}

static void Motion_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STOP_MOTION:
        sMotion.motionSet = 0;
        break;
    case CHAOS_ROLLING_STONE:
        sMotion.rolling = 0;
        break;
    case CHAOS_STICKY_WALLS:
        sMotion.stuckLeft = 0;
        break;
    }
}

static void Motion_NewScene(void)
{
    sMotion.motionSet = 0;
    sMotion.motionSwapped = 0;
    sMotion.swinging = 0;
    sMotion.rolling = 0;
    sMotion.jumping = 0;
    sMotion.pushCount = 0;
    sMotion.stuckLeft = 0;
    sMotion.gripFrames = 0;
}

const ChaosPart kPlusMotion = {
    .canPick   = Motion_CanPick,
    .start     = Motion_Start,
    .end       = Motion_End,
    .update    = Motion_Update,
    .newScene  = Motion_NewScene,
    .preDraw   = Motion_PreDraw,
    .postDraw  = Motion_PostDraw,
    .wantsLink = Motion_WantsLink,
    .drawWorld = Motion_DrawWorld,
};
