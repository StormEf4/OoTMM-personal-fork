/*
 * Fork: Chaos Mode, Link: his size, how he moves and how he is drawn.
 *
 * Pushes (wind, conveyor, whirlpool, magnets, ice, super speed, stumbles)
 * all go through the player's own "pushed" speed, the one water currents and
 * conveyor floors use: they add up into one push, set every frame before the
 * player's update, which adds it to his movement once.
 *
 * How he is drawn: while one of those effects runs, Link's draw function is
 * this module's (Chaos_LinkDraw), which changes the picture around the
 * game's own. His colliders and the spots the game measures on his body are
 * still worked out by the game's own drawing, so only Headstand, Moonwalk
 * and Big Head Mode move his sword's reach with what is drawn.
 */
#include "chaos_local.h"

#define SCALE_NORMAL    0.01f
#define REWIND_STEPS    20                      /* Positions kept for Rewind... */
#define REWIND_EVERY    (5 * FPS / REWIND_STEPS) /* ...one every this many frames: 5 seconds */
#define DAMAGE_SMALL    0x02                    /* PLAYER_HIT_RESPONSE_KNOCKBACK_SMALL */

#if defined(GAME_OOT)
/* Vanilla: the tunics' colors (Kokiri, Goron, Zora), read every time Link is drawn */
# define TUNIC_COLORS   ((u8*)0x800f7ad8)
# define TUNIC_BYTES    9
#else
/* src/mm/actors/Player.c: the tunics' colors (none, Kokiri, Goron, Zora) */
extern Color_RGB8 sTunicColors[4];
# define TUNIC_COLORS   ((u8*)sTunicColors)
# define TUNIC_BYTES    12
#endif

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

/* Shadow Link: no light at all, so every lit part of Link is black */
static Lights1 kChaosBlackLights = gdSPDefLights1(0, 0, 0, 0, 0, 0, 0x49, 0x49, 0x49);

static struct
{
    /* Size as this module last set it */
    u8          sizeSet;
    Vec3f       sizeLast;

    /* Pushes */
    s16         windYaw;
    u8          windLeft;
    s16         conveyorYaw;
    f32         iceX;
    f32         iceZ;
    u8          iceOn;
    s16         stumbleYaw;
    u8          stumbleLeft;

    /* Jumps and floors */
    u8          wasGround;
    u8          pogoWait;
    u8          stillFrames;
    u8          lavaWait;
    u8          bonkLeft;
    s8          lastInvincibility;

    /* Slow Motion Link */
    u8          slowSkip;
    u16         slowPress;

    /* Rewind */
    Vec3f       rewindPos[REWIND_STEPS];
    s16         rewindYaw[REWIND_STEPS];
    s8          rewindRoom[REWIND_STEPS];
    u8          rewindIndex;
    u8          rewindCount;
    u8          rewindTick;

    /* Drawing */
    ActorDrawFunc linkDraw;     /* The game's draw function of Link, while it is replaced */
    u8          tunicSaved;
    u8          tunic[TUNIC_BYTES];
}
sLink;

/*
 * Link's size
 */
static int Chaos_SameVec(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static int Chaos_NormalScale(const Vec3f* s)
{
    return s->x == SCALE_NORMAL && s->y == SCALE_NORMAL && s->z == SCALE_NORMAL;
}

/* Only a size that is the normal one or this module's: the Giant's Mask and
 * the forms set their own, and those are left alone */
static void Chaos_SetScale(Player* link, f32 x, f32 y, f32 z)
{
    Vec3f* s;

    s = &link->actor.scale;
    if (!Chaos_NormalScale(s) && !(sLink.sizeSet && Chaos_SameVec(s, &sLink.sizeLast)))
        return;
    s->x = x;
    s->y = y;
    s->z = z;
    sLink.sizeLast = *s;
    sLink.sizeSet = 1;
}

static void Chaos_SizeApply(Player* link)
{
    /* Normal size on ladders and vines, in crawlspaces and in cutscenes, as
     * Ship of Harkinian does: the game's checks there expect it */
    if ((link->stateFlags1 & (P1_CLIMBING | P1_CUTSCENE)) || (link->stateFlags2 & P2_CRAWLING))
    {
        Chaos_SetScale(link, SCALE_NORMAL, SCALE_NORMAL, SCALE_NORMAL);
        return;
    }

    if (ChaosFx_Running(CHAOS_GIANT_LINK))
        Chaos_SetScale(link, 0.02f, 0.02f, 0.02f);
    else if (ChaosFx_Running(CHAOS_TINY_LINK))
        Chaos_SetScale(link, 0.004f, 0.004f, 0.004f);
    else if (ChaosFx_Running(CHAOS_PAPER_LINK))
        Chaos_SetScale(link, 0.001f, SCALE_NORMAL, SCALE_NORMAL);
    else if (ChaosFx_Running(CHAOS_STRETCHED_LINK))
        Chaos_SetScale(link, 0.0065f, 0.018f, 0.0065f);
}

static void Chaos_SizeRestore(Player* link)
{
    if (link && sLink.sizeSet && Chaos_SameVec(&link->actor.scale, &sLink.sizeLast))
        link->actor.scale.x = link->actor.scale.y = link->actor.scale.z = SCALE_NORMAL;
    sLink.sizeSet = 0;
}

/*
 * Pushes
 */
static void Chaos_Push(f32* vx, f32* vz, f32 speed, s16 yaw)
{
    *vx += speed * Math_SinS(yaw);
    *vz += speed * Math_CosS(yaw);
}

static Actor* Chaos_NearestEnemy(PlayState* play, Player* link, f32 range)
{
    Actor* best;
    f32 bestDist;
    f32 d;

    best = NULL;
    bestDist = range;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a))
            continue;
        d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d < bestDist)
        {
            bestDist = d;
            best = a;
        }
    }
    return best;
}

static void Chaos_Pushes(PlayState* play, Player* link)
{
    f32 vx;
    f32 vz;
    f32 ownX;
    f32 ownZ;
    f32 dx;
    f32 dz;
    f32 d;
    f32 speed;
    int ground;
    Actor* enemy;

    vx = 0.f;
    vz = 0.f;
    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    speed = LINK_SPEED(link);

    if (ChaosFx_Running(CHAOS_GALE_FORCE))
    {
        /* A wind from a new direction every 4 seconds */
        if (!sLink.windLeft)
        {
            sLink.windYaw = (s16)Rand_Next();
            sLink.windLeft = 4 * FPS;
        }
        sLink.windLeft--;
        Chaos_Push(&vx, &vz, 3.5f, sLink.windYaw);
    }
    if (ChaosFx_Running(CHAOS_CONVEYOR))
        Chaos_Push(&vx, &vz, 2.5f, sLink.conveyorYaw);
    if (ChaosFx_Running(CHAOS_WHIRLPOOL))
        Chaos_Push(&vx, &vz, 3.f, (s16)(gChaosState.ticks * 0x380));
    if (ChaosFx_Running(CHAOS_ENEMY_MAGNET))
    {
        enemy = Chaos_NearestEnemy(play, link, 1000.f);
        if (enemy && Math_Vec3f_DistXZ(&enemy->world.pos, &link->actor.world.pos) > 50.f)
            Chaos_Push(&vx, &vz, 3.f, Math_Vec3f_Yaw(&link->actor.world.pos, &enemy->world.pos));
    }
    if (ChaosFx_Running(CHAOS_REPULSOR))
    {
        for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
        {
            if (!ChaosFx_LiveEnemy(a))
                continue;
            d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (d < 200.f)
                Chaos_Push(&vx, &vz, 7.f * (1.f - d / 200.f), Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos));
        }
    }
    if (sLink.stumbleLeft)
    {
        sLink.stumbleLeft--;
        Chaos_Push(&vx, &vz, 4.f, sLink.stumbleYaw);
    }
    if (ChaosFx_Running(CHAOS_SUPER_SPEED) && ground && (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
    {
        /* As much again as he moves by himself: twice as fast */
        Chaos_Push(&vx, &vz, speed, LINK_YAW(link));
    }
    if (ChaosFx_Running(CHAOS_ICE_FLOORS) && ground && !(link->stateFlags1 & P1_WATER))
    {
        /* Link really moves at a speed that only slowly follows the one he
         * wants, like the game's own ice: he slides and is slow to turn */
        ownX = speed * Math_SinS(LINK_YAW(link));
        ownZ = speed * Math_CosS(LINK_YAW(link));
        if (!sLink.iceOn)
        {
            sLink.iceX = ownX;
            sLink.iceZ = ownZ;
            sLink.iceOn = 1;
        }
        dx = ownX - sLink.iceX;
        dz = ownZ - sLink.iceZ;
        d = sqrtf(dx * dx + dz * dz);
        if (d > 0.3f)
        {
            sLink.iceX += dx * 0.3f / d;
            sLink.iceZ += dz * 0.3f / d;
        }
        else
        {
            sLink.iceX = ownX;
            sLink.iceZ = ownZ;
        }
        vx += sLink.iceX - ownX;
        vz += sLink.iceZ - ownZ;
    }
    else
        sLink.iceOn = 0;

    d = sqrtf(vx * vx + vz * vz);
    if (d > 0.01f)
    {
        Vec3f origin = { 0.f, 0.f, 0.f };
        Vec3f dir = { vx, 0.f, vz };

        link->pushedSpeed = d;
        link->pushedYaw = Math_Vec3f_Yaw(&origin, &dir);
    }
}

/*
 * Rewind: where Link stood, every quarter second, for 5 seconds
 */
static void Chaos_RewindRecord(PlayState* play, Player* link)
{
    if (++sLink.rewindTick < REWIND_EVERY)
        return;
    sLink.rewindTick = 0;
    if (!(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
        return;
    sLink.rewindPos[sLink.rewindIndex] = link->actor.world.pos;
    sLink.rewindYaw[sLink.rewindIndex] = link->actor.shape.rot.y;
    sLink.rewindRoom[sLink.rewindIndex] = play->roomCtx.curRoom.num;
    sLink.rewindIndex = (sLink.rewindIndex + 1) % REWIND_STEPS;
    if (sLink.rewindCount < REWIND_STEPS)
        sLink.rewindCount++;
}

/* The oldest spot (the next one to be written over) */
static int Chaos_RewindReady(PlayState* play)
{
    return sLink.rewindCount == REWIND_STEPS && sLink.rewindRoom[sLink.rewindIndex] == play->roomCtx.curRoom.num;
}

/*
 * Slow Motion Link: the game skips his update every other frame
 * (Actor.freezeTimer), as it does for enemies a Deku Nut stuns
 */
static void Chaos_SlowMotion(PlayState* play, Player* link)
{
    Input* input;

    input = &play->state.input[0];
    if (link->actor.freezeTimer)
        return;
    /* A hit is handled by his update the frame after it: never skip that one */
    if ((link->cylinder.base.acFlags & AC_HIT) || link->actor.colChkInfo.damage)
    {
        sLink.slowSkip = 0;
        return;
    }
    if (sLink.slowSkip)
    {
        /* Presses of the skipped frame aren't lost */
        input->press.button |= sLink.slowPress;
        sLink.slowPress = 0;
        sLink.slowSkip = 0;
        return;
    }
    sLink.slowPress = input->press.button;
    link->actor.freezeTimer = 2;
    sLink.slowSkip = 1;
}

static void Chaos_Bonk(PlayState* play, Player* link)
{
    s16 quake;

    if (link->invincibilityTimer || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
        return;
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, DAMAGE_SMALL, 0.f, 0.f, link->actor.shape.rot.y, 10);
    PlaySound(SFX_BODY_HIT);
    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, 2, 0, 0, 0);
    Quake_SetDuration(quake, 8);
}

/*
 * Drawing
 */
static int Chaos_DrawEffects(void)
{
    return ChaosFx_Running(CHAOS_INVISIBLE_LINK) || ChaosFx_Running(CHAOS_BIG_HEAD)
        || ChaosFx_Running(CHAOS_HEADSTAND) || ChaosFx_Running(CHAOS_MOONWALK)
        || ChaosFx_Running(CHAOS_SHADOW_LINK) || ChaosFx_Running(CHAOS_JELLY_LINK);
}

static void Chaos_LinkDraw(Actor* actor, PlayState* play)
{
    Gfx* opa;
    Gfx* xlu;
    f32 height;
    f32 wobble;
    int invisible;

    if (!sLink.linkDraw)
        return;

    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    invisible = ChaosFx_Running(CHAOS_INVISIBLE_LINK);

    /* The matrix is the actor's: its position, its rotation and its size */
    if (ChaosFx_Running(CHAOS_HEADSTAND))
    {
        /* Turned over around the middle of his height: his head where his feet were */
        height = (actor->focus.pos.y - actor->world.pos.y) / (actor->scale.y ? actor->scale.y : SCALE_NORMAL);
        if (height < 2000.f || height > 8000.f)
            height = 4500.f;
        Matrix_Translate(0.f, height, 0.f, MTXMODE_APPLY);
        Matrix_RotateZ(M_PI, MTXMODE_APPLY);
    }
    else if (ChaosFx_Running(CHAOS_MOONWALK))
        Matrix_RotateY(M_PI, MTXMODE_APPLY);
    if (ChaosFx_Running(CHAOS_JELLY_LINK))
    {
        wobble = Math_SinS((s16)(gChaosState.ticks * 0x1800)) * 0.18f;
        Matrix_Scale(1.f + wobble, 1.f - wobble, 1.f + wobble, MTXMODE_APPLY);
    }
    if (ChaosFx_Running(CHAOS_SHADOW_LINK))
    {
        gSPSetLights1(POLY_OPA_DISP++, kChaosBlackLights);
        gSPSetLights1(POLY_XLU_DISP++, kChaosBlackLights);
    }
    gChaosInfo.bigHead = ChaosFx_Running(CHAOS_BIG_HEAD);

    sLink.linkDraw(actor, play);

    gChaosInfo.bigHead = 0;
    if (invisible)
    {
        /* Everything he drew is dropped; his shadow is drawn after him */
        POLY_OPA_DISP = opa;
        POLY_XLU_DISP = xlu;
    }
    CLOSE_DISPS();
}

/* While a drawing effect runs, Link is drawn through Chaos_LinkDraw */
static void Chaos_DrawHook(Player* link)
{
    void* draw;

    draw = link->actor.draw;
    if (Chaos_DrawEffects())
    {
        if (draw && draw != (void*)Chaos_LinkDraw)
        {
            sLink.linkDraw = (ActorDrawFunc)draw;
            link->actor.draw = (void*)Chaos_LinkDraw;
        }
    }
    else if (draw == (void*)Chaos_LinkDraw)
        link->actor.draw = (void*)sLink.linkDraw;
}

void ChaosLink_PreDraw(PlayState* play)
{
    u8 r;
    u8 g;
    u8 b;
    s16 hue;

    if (!ChaosFx_Running(CHAOS_RAINBOW_TUNIC))
        return;

    /* The tunic's color for this frame's drawing only (ChaosLink_PostDraw) */
    hue = (s16)(gChaosState.ticks * 0x600);
    r = (u8)(127.f + Math_SinS(hue) * 127.f);
    g = (u8)(127.f + Math_SinS(hue + 0x5555) * 127.f);
    b = (u8)(127.f + Math_SinS(hue + 0xaaaa) * 127.f);
    if (!sLink.tunicSaved)
    {
        memcpy(sLink.tunic, TUNIC_COLORS, TUNIC_BYTES);
        sLink.tunicSaved = 1;
    }
    for (int i = 0; i < TUNIC_BYTES; i += 3)
    {
        TUNIC_COLORS[i + 0] = r;
        TUNIC_COLORS[i + 1] = g;
        TUNIC_COLORS[i + 2] = b;
    }
}

void ChaosLink_PostDraw(PlayState* play)
{
    if (sLink.tunicSaved)
    {
        memcpy(TUNIC_COLORS, sLink.tunic, TUNIC_BYTES);
        sLink.tunicSaved = 0;
    }
}

/*
 * The hooks
 */
int ChaosLink_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_REWIND:
        return Chaos_RewindReady(play);
    case CHAOS_ENEMY_MAGNET:
    case CHAOS_REPULSOR:
        return ChaosFx_EnemyCount(play) > 0;
    }
    return 1;
}

void ChaosLink_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CONVEYOR:
        sLink.conveyorYaw = (s16)Rand_Next();
        break;
    case CHAOS_ICE_FLOORS:
        sLink.iceOn = 0;
        break;
    case CHAOS_FLOOR_IS_LAVA:
        sLink.stillFrames = 0;
        sLink.lavaWait = 0;
        break;
    case CHAOS_RANDOM_BONKS:
        sLink.bonkLeft = 2 * FPS;
        break;
    case CHAOS_SLOW_MOTION:
        sLink.slowSkip = 0;
        break;
    }
}

void ChaosLink_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (kChaosEffects[effect].group)
    {
    case G_SIZE:
        Chaos_SizeRestore(link);
        break;
    }
    if (link && Chaos_DrawEffects() == 0)
        Chaos_DrawHook(link);
}

int ChaosLink_Fire(PlayState* play, Player* link, int effect)
{
    int i;

    switch (effect)
    {
    case CHAOS_REWIND:
        if (!Chaos_RewindReady(play))
            return 1;
        i = sLink.rewindIndex;
        link->actor.world.pos = sLink.rewindPos[i];
        link->actor.prevPos = sLink.rewindPos[i];
        link->actor.velocity.x = link->actor.velocity.y = link->actor.velocity.z = 0.f;
        link->actor.shape.rot.y = link->actor.world.rot.y = LINK_YAW(link) = sLink.rewindYaw[i];
        LINK_SPEED(link) = 0.f;
        link->actor.speed = 0.f;
        /* From there, the 5 seconds start over */
        sLink.rewindCount = 0;
        PlaySound(SFX_CHIME);
        return 1;
    }
    return -1;
}

void ChaosLink_NewScene(void)
{
    sLink.sizeSet = 0;
    sLink.rewindCount = 0;
    sLink.iceOn = 0;
    sLink.stumbleLeft = 0;
    sLink.slowSkip = 0;
}

void ChaosLink_Update(PlayState* play, Player* link)
{
    int ground;

    /* Size and drawing, whether or not the player has control */
    if (ChaosFx_Running(CHAOS_GIANT_LINK) || ChaosFx_Running(CHAOS_TINY_LINK) || ChaosFx_Running(CHAOS_PAPER_LINK) || ChaosFx_Running(CHAOS_STRETCHED_LINK))
        Chaos_SizeApply(link);
    Chaos_DrawHook(link);
    if (ChaosFx_Running(CHAOS_INVINCIBLE))
    {
        /* A negative timer stops damage without the blinking */
        if (link->invincibilityTimer <= 0)
            link->invincibilityTimer = -5;
    }

    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    if (!gChaosState.ctrl)
    {
        sLink.wasGround = ground;
        sLink.lastInvincibility = link->invincibilityTimer;
        return;
    }

    Chaos_RewindRecord(play, link);

    /* Gravity: in the air only, this frame's fall speed gets part of the
     * gravity the game is about to add taken back (a third of it is
     * left), or added again (2.5 times as much) */
    if ((ChaosFx_Running(CHAOS_MOON_GRAVITY) || ChaosFx_Running(CHAOS_HEAVY_GRAVITY))
        && !ground && link->actor.gravity < 0.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        if (ChaosFx_Running(CHAOS_MOON_GRAVITY))
            link->actor.velocity.y -= link->actor.gravity * 0.65f;
        else
            link->actor.velocity.y += link->actor.gravity * 1.5f;
    }

    /* Jumps: off a ledge (on the ground last frame, going up now) */
    if (ChaosFx_Running(CHAOS_SUPER_JUMP) && sLink.wasGround && !ground && link->actor.velocity.y > 0.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        link->actor.velocity.y *= 1.45f;
        LINK_SPEED(link) *= 1.6f;
        link->actor.speed *= 1.6f;
    }
    if (ChaosFx_Running(CHAOS_POGO))
    {
        if (!ground || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
            sLink.pogoWait = 4;
        else if (sLink.pogoWait)
            sLink.pogoWait--;
        else
        {
            /* Up again: the game sees him in the air and lets him fall */
            link->actor.velocity.y = 7.f;
            sLink.pogoWait = 4;
        }
    }

    if (ChaosFx_Running(CHAOS_FLOOR_IS_LAVA))
    {
        if (sLink.lavaWait)
            sLink.lavaWait--;
        if (ground && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) && LINK_SPEED(link) < 0.5f && LINK_SPEED(link) > -0.5f)
        {
            if (sLink.stillFrames < 255)
                sLink.stillFrames++;
        }
        else
            sLink.stillFrames = 0;
        if (sLink.stillFrames > FPS && !sLink.lavaWait)
        {
            if (gSharedCustomSave.traps[TRAP_FIRE] < 255)
                gSharedCustomSave.traps[TRAP_FIRE]++;
            sLink.lavaWait = 4 * FPS;
            sLink.stillFrames = 0;
        }
    }

    if (ChaosFx_Running(CHAOS_RANDOM_BONKS))
    {
        if (sLink.bonkLeft)
            sLink.bonkLeft--;
        else
        {
            Chaos_Bonk(play, link);
            sLink.bonkLeft = 2 * FPS + ChaosFx_Rand(3 * FPS);
        }
    }

    /* Hits: the game just set his knockback and started his invincibility */
    if (ChaosFx_Running(CHAOS_FEATHERWEIGHT) && link->invincibilityTimer > 0 && sLink.lastInvincibility <= 0 && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        LINK_SPEED(link) *= 3.f;
        link->actor.speed *= 3.f;
        link->actor.velocity.y *= 1.5f;
    }

    if (ChaosFx_Running(CHAOS_SPIN_CYCLE) && ground && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) && LINK_SPEED(link) < 0.5f && LINK_SPEED(link) > -0.5f)
    {
        link->actor.shape.rot.y += 0x700;
        link->actor.world.rot.y += 0x700;
        LINK_YAW(link) += 0x700;
    }

    if (ChaosFx_Running(CHAOS_EARTHQUAKE) && !sLink.stumbleLeft && ground && !ChaosFx_Rand(2 * FPS))
    {
        /* A stumble, now and then */
        sLink.stumbleYaw = (s16)Rand_Next();
        sLink.stumbleLeft = FPS / 2;
    }

    if (!(link->stateFlags1 & (P1_NOT_FREE)) && !Player_InCsMode(play))
        Chaos_Pushes(play, link);

    if (ChaosFx_Running(CHAOS_SLOW_MOTION) && !(link->stateFlags1 & P1_NOT_FREE))
        Chaos_SlowMotion(play, link);

    sLink.wasGround = ground;
    sLink.lastInvincibility = link->invincibilityTimer;
}
