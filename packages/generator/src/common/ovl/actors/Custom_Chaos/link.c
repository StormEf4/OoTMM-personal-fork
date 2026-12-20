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
 * and Big Head Mode move his sword's reach with what is drawn. The effect
 * packs draw Link through here too (their linkMatrix and limb hooks).
 */
#include "chaos_local.h"
#include <combo/effect.h>

#define SCALE_NORMAL    0.01f
#define REWIND_STEPS    20                      /* Positions kept for Rewind... */
#define REWIND_EVERY    (5 * FPS / REWIND_STEPS) /* ...one every this many frames: 5 seconds */
#define DAMAGE_SMALL    0x02                    /* PLAYER_HIT_RESPONSE_KNOCKBACK_SMALL */
#define DAMAGE_LARGE    0x01                    /* PLAYER_HIT_RESPONSE_KNOCKBACK_LARGE: he falls flat */
#define LAG_STEPS       (FPS / 2)               /* Lag: where Link was half a second ago */
#define SKYFALL_HEIGHT  600.f
#define LAUNCH_SPEED    24.f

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

    /* Launch and Skyfall: no fall damage until he lands (2: not off the ground yet) */
    u8          safeFall;
    u8          safeWait;

    /* Sensitive Touch and Heavy Recoil: flying off */
    s16         flyYaw;
    u8          flyLeft;
    f32         flySpeed;

    /* Untied Shoes, Teleporter Malfunction, Lag */
    u8          tripLeft;
    u8          blinkLeft;
    Vec3f       lagPos[LAG_STEPS];
    s16         lagYaw[LAG_STEPS];
    u8          lagIndex;
    u8          lagCount;
    u8          lagLeft;

    /* Hyper Link: the animation speeds as last set */
    f32         hyperSpeed[2];

    /* Random Gravity: 0 floaty, 1 normal, 2 heavy */
    u8          gravityMode;
    u8          gravityLeft;

    u8          smokeLeft;

    /* AFK: how far he has sat down (SIT_FRAMES: on the ground) */
    u8          sit;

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
    if (sLink.flyLeft)
    {
        sLink.flyLeft--;
        Chaos_Push(&vx, &vz, sLink.flySpeed, sLink.flyYaw);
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

/* Untied Shoes and Ragdoll Everyone: he falls flat, without being hurt */
void ChaosLink_Trip(PlayState* play, Player* link)
{
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, DAMAGE_LARGE, 4.f, 4.f, link->actor.shape.rot.y + 0x8000, 15);
}

/* A push for a few frames (with the others, through his own "pushed" speed) */
void ChaosLink_Fling(s16 yaw, f32 speed, u8 frames)
{
    sLink.flyYaw = yaw;
    sLink.flySpeed = speed;
    sLink.flyLeft = frames;
}

/* The two animations of Link (body and arms) */
static SkelAnime* Chaos_Skel(Player* link, int i)
{
#if defined(GAME_OOT)
    return i ? &link->upperSkelAnime : &link->skelAnime;
#else
    return i ? &link->skelAnimeUpper : &link->skelAnime;
#endif
}

/* Hyper Link: each speed the game sets, twice as fast (a speed still as
 * this module left it is already doubled) */
static void Chaos_Hyper(Player* link)
{
    SkelAnime* skel;
    f32 speed;

    for (int i = 0; i < 2; ++i)
    {
        skel = Chaos_Skel(link, i);
        if (skel->playSpeed == sLink.hyperSpeed[i])
            continue;
        speed = skel->playSpeed * 2.f;
        if (speed > 3.f)
            speed = 3.f;
        if (speed < -3.f)
            speed = -3.f;
        skel->playSpeed = speed;
        sLink.hyperSpeed[i] = speed;
    }
}

static void Chaos_HyperEnd(Player* link)
{
    SkelAnime* skel;

    for (int i = 0; i < 2; ++i)
    {
        skel = Chaos_Skel(link, i);
        if (link && skel->playSpeed == sLink.hyperSpeed[i])
            skel->playSpeed = sLink.hyperSpeed[i] * 0.5f;
        sLink.hyperSpeed[i] = 0.f;
    }
}

/* A spot `dist` away that Link can stand on: a floor not much higher or
 * lower than his, and no wall on the way */
static int Chaos_FreeSpot(PlayState* play, Player* link, s16 yaw, f32 dist, Vec3f* out)
{
    CollisionPoly* poly;
    Vec3f from;
    Vec3f to;
    Vec3f hit;
    s32 bgId;
    f32 floor;

    from = link->actor.world.pos;
    from.y += 40.f;
    to.x = from.x + dist * Math_SinS(yaw);
    to.y = from.y;
    to.z = from.z + dist * Math_CosS(yaw);
    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, 1, 0, 0, 1, &bgId))
        return 0;
    floor = BgCheck_EntityRaycastDown4(&play->colCtx, &poly, &bgId, &link->actor, &to);
    if (floor < link->actor.world.pos.y - 80.f || floor > link->actor.world.pos.y + 50.f)
        return 0;
    out->x = to.x;
    out->y = floor;
    out->z = to.z;
    return 1;
}

static void Chaos_MoveTo(Player* link, const Vec3f* pos, s16 yaw, int keepYaw)
{
    link->actor.world.pos = *pos;
    link->actor.prevPos = *pos;
    link->fallStartHeight = (s16)pos->y;
    if (!keepYaw)
        link->actor.shape.rot.y = link->actor.world.rot.y = LINK_YAW(link) = yaw;
}

/* Teleporter Malfunction: a few steps any way he can go */
static void Chaos_Blink(PlayState* play, Player* link)
{
    Vec3f to;
    s16 yaw;

    for (int i = 0; i < 6; ++i)
    {
        yaw = (s16)Rand_Next();
        if (Chaos_FreeSpot(play, link, yaw, ChaosFx_RandF(80.f, 160.f), &to))
        {
            Chaos_MoveTo(link, &to, 0, 1);
            PlaySound(SFX_DEKU_NUT);
            return;
        }
    }
}

/* Lag: where he was half a second ago, every frame on the ground */
static void Chaos_LagRecord(Player* link)
{
    if (!(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        sLink.lagCount = 0;
        return;
    }
    sLink.lagPos[sLink.lagIndex] = link->actor.world.pos;
    sLink.lagYaw[sLink.lagIndex] = link->actor.shape.rot.y;
    sLink.lagIndex = (sLink.lagIndex + 1) % LAG_STEPS;
    if (sLink.lagCount < LAG_STEPS)
        sLink.lagCount++;
}

static void Chaos_LagBack(Player* link)
{
    int i;

    if (sLink.lagCount < LAG_STEPS)
        return;
    i = sLink.lagIndex;
    Chaos_MoveTo(link, &sLink.lagPos[i], sLink.lagYaw[i], 0);
    sLink.lagCount = 0;
}

/* Launch and Skyfall: he can't be hurt by the fall. While he is in the air,
 * his fall starts where he is now, so it is never a long one */
void ChaosLink_SafeFall(void)
{
    sLink.safeFall = 2;
    sLink.safeWait = 0;
}

static void Chaos_SafeFall(Player* link, int ground)
{
    if (!sLink.safeFall)
        return;
    if (!ground)
    {
        sLink.safeFall = 1;
        link->fallStartHeight = (s16)link->actor.world.pos.y;
        return;
    }
    if (sLink.safeFall == 1 || ++sLink.safeWait > 10)
        sLink.safeFall = 0;
}

static void Chaos_Smoke(PlayState* play, Player* link)
{
    static Color_RGBA8 kPrim = { 200, 200, 200, 255 };
    static Color_RGBA8 kEnv = { 90, 90, 90, 255 };
    Vec3f pos;
    Vec3f vel = { 0.f, 1.2f, 0.f };
    Vec3f accel = { 0.f, 0.1f, 0.f };

    if (sLink.smokeLeft)
    {
        sLink.smokeLeft--;
        return;
    }
    sLink.smokeLeft = 2;
    pos = link->actor.world.pos;
    pos.x += ChaosFx_RandF(-8.f, 8.f);
    pos.y += 10.f;
    pos.z += ChaosFx_RandF(-8.f, 8.f);
    EffectSsDust_Spawn(play, 0, &pos, &vel, &accel, &kPrim, &kEnv, 400, 30, 30, 0);
}

/*
 * Drawing
 */
static int Chaos_PackWantsLink(void)
{
    const ChaosPackApi* pack;

    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack && pack->wantsLink())
            return 1;
    }
    return 0;
}

static int Chaos_DrawEffects(void)
{
    return sLink.sit || ChaosFx_Running(CHAOS_INVISIBLE_LINK) || ChaosFx_Running(CHAOS_BIG_HEAD)
        || ChaosFx_Running(CHAOS_HEADSTAND) || ChaosFx_Running(CHAOS_MOONWALK)
        || ChaosFx_Running(CHAOS_SHADOW_LINK) || ChaosFx_Running(CHAOS_JELLY_LINK)
        || Chaos_PackWantsLink();
}

/* Link's head is drawn three times as big, around its joint: scaling first,
 * then moving to the joint by a third of the way, puts it where it was */
static void Chaos_BigHead(Vec3f* pos)
{
    Matrix_Scale(3.f, 3.f, 3.f, MTXMODE_APPLY);
    pos->x *= (1.f / 3.f);
    pos->y *= (1.f / 3.f);
    pos->z *= (1.f / 3.f);
}

/* AFK: sitting on the ground, his legs straight out in front. Read from the
 * game's own animations (the same in both games): a thigh's z bends the hip
 * forward as it goes down, a shin's z bends the knee as it goes up, and the
 * root's y is how high his hips are */
#define SIT_FRAMES      12
#define SIT_ROOT        1
#define SIT_R_THIGH     4
#define SIT_R_SHIN      5
#define SIT_L_THIGH     7
#define SIT_L_SHIN      8

static void Chaos_Sit(int limbIndex, Vec3f* pos, Vec3s* rot)
{
    f32 t;

    t = (f32)sLink.sit / SIT_FRAMES;
    t = t * t * (3.f - 2.f * t);
    switch (limbIndex)
    {
    case SIT_ROOT:
        pos->y -= pos->y * 0.78f * t;
        break;
    case SIT_R_THIGH:
    case SIT_L_THIGH:
        rot->z -= (s16)(0x4000 * t);
        break;
    case SIT_R_SHIN:
    case SIT_L_SHIN:
        rot->z += (s16)(3000 * t);
        break;
    }
}

/* A limb of Link, after the game's own changes (src/common/chaos.c), while
 * he is drawn through Chaos_LinkDraw */
void ChaosLink_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    const ChaosPackApi* pack;

    if (limbIndex == PLAYER_LIMB_HEAD && ChaosFx_Running(CHAOS_BIG_HEAD))
        Chaos_BigHead(pos);
    if (sLink.sit)
        Chaos_Sit(limbIndex, pos, rot);
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack)
            pack->limb(play, limbIndex, dList, pos, rot);
    }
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
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        const ChaosPackApi* pack = ChaosFx_Pack(i);
        if (pack && pack->wantsLink())
            pack->linkMatrix(actor, play);
    }
    gChaosInfo.limbHook = 1;

    sLink.linkDraw(actor, play);

    gChaosInfo.limbHook = 0;
    if (invisible)
    {
        /* Everything he drew is dropped; his shadow is drawn after him */
        POLY_OPA_DISP = opa;
        POLY_XLU_DISP = xlu;
    }
    CLOSE_DISPS();

    /* What the packs put in the world (chaos_3d.h), with the scene's camera */
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        const ChaosPackApi* pack = ChaosFx_Pack(i);
        if (pack && pack->drawWorld && pack->wantsLink())
            pack->drawWorld(play);
    }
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

/* Link stands on his own feet, on the ground, out of the water */
static int Chaos_Standing(Player* link)
{
    return (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER));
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
    case CHAOS_BULLET_TIME:
        sLink.slowSkip = 0;
        break;
    case CHAOS_UNTIED_SHOES:
        sLink.tripLeft = 2 * FPS;
        break;
    case CHAOS_TELEPORTER:
        sLink.blinkLeft = FPS;
        break;
    case CHAOS_LAG:
        sLink.lagCount = 0;
        sLink.lagLeft = 2 * FPS;
        break;
    case CHAOS_HYPER_LINK:
        sLink.hyperSpeed[0] = sLink.hyperSpeed[1] = 0.f;
        break;
    case CHAOS_RANDOM_GRAVITY:
        sLink.gravityMode = 0;
        sLink.gravityLeft = 3 * FPS;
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
    if (effect == CHAOS_HYPER_LINK && link)
        Chaos_HyperEnd(link);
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
    case CHAOS_LAUNCH:
        if (!Chaos_Standing(link))
            return 0;
        link->actor.velocity.y = LAUNCH_SPEED;
        sLink.safeFall = 2;
        sLink.safeWait = 0;
        PlaySound(SFX_BODY_HIT);
        return 1;
    case CHAOS_SKYFALL:
    {
        CollisionPoly* poly;
        Vec3f pos;
        s32 bgId;
        f32 ceiling;
        f32 lift;

        if (!Chaos_Standing(link))
            return 0;
        /* As high as the room allows, but at least three times his height */
        pos = link->actor.world.pos;
        lift = SKYFALL_HEIGHT;
        if (BgCheck_EntityCheckCeiling(&play->colCtx, &ceiling, &pos, SKYFALL_HEIGHT + 60.f, &poly, &bgId, &link->actor))
            lift = ceiling - pos.y - 60.f;
        if (lift < 180.f)
            return 1;
        pos.y += lift;
        Chaos_MoveTo(link, &pos, 0, 1);
        link->actor.velocity.y = 0.f;
        sLink.safeFall = 2;
        sLink.safeWait = 0;
        return 1;
    }
    case CHAOS_U_TURN:
        if (link->stateFlags1 & P1_NOT_FREE)
            return 0;
        link->actor.shape.rot.y += 0x8000;
        link->actor.world.rot.y += 0x8000;
        LINK_YAW(link) += 0x8000;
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
    sLink.safeFall = 0;
    sLink.flyLeft = 0;
    sLink.lagCount = 0;
    sLink.sit = 0;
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

    /* AFK: standing still, he sits down (drawn), and gets up when he moves */
    if (ChaosFx_Running(CHAOS_AFK) && gChaosState.ctrl && ground && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER))
        && !link->heldActor && LINK_SPEED(link) < 0.5f && LINK_SPEED(link) > -0.5f)
    {
        if (sLink.sit < SIT_FRAMES)
            sLink.sit++;
    }
    else
        sLink.sit = (sLink.sit > 3) ? sLink.sit - 3 : 0;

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
    if (ChaosFx_Running(CHAOS_RANDOM_GRAVITY))
    {
        /* Floaty, normal or heavy, a new one every 3 to 5 seconds */
        if (sLink.gravityLeft)
            sLink.gravityLeft--;
        else
        {
            sLink.gravityMode = (sLink.gravityMode + 1 + ChaosFx_Rand(2)) % 3;
            sLink.gravityLeft = 3 * FPS + ChaosFx_Rand(2 * FPS);
        }
    }
    if (!ground && link->actor.gravity < 0.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        if (ChaosFx_Running(CHAOS_MOON_GRAVITY) || (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 0))
            link->actor.velocity.y -= link->actor.gravity * 0.65f;
        else if (ChaosFx_Running(CHAOS_HEAVY_GRAVITY) || (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 2))
            link->actor.velocity.y += link->actor.gravity * 1.5f;
    }
    Chaos_SafeFall(link, ground);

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
    if (link->invincibilityTimer > 0 && sLink.lastInvincibility <= 0 && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        if (ChaosFx_Running(CHAOS_FEATHERWEIGHT))
        {
            LINK_SPEED(link) *= 3.f;
            link->actor.speed *= 3.f;
            link->actor.velocity.y *= 1.5f;
        }
        else if (ChaosFx_Running(CHAOS_SENSITIVE_TOUCH))
        {
            /* Away from the closest enemy (or backward), high and far */
            Actor* enemy = Chaos_NearestEnemy(play, link, 400.f);

            ChaosLink_Fling(enemy ? Math_Vec3f_Yaw(&enemy->world.pos, &link->actor.world.pos) : (s16)(link->actor.shape.rot.y + 0x8000), 12.f, 15);
            link->actor.velocity.y = 12.f;
            sLink.safeFall = 2;
            sLink.safeWait = 0;
        }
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

    if ((ChaosFx_Running(CHAOS_SLOW_MOTION) || ChaosFx_Running(CHAOS_BULLET_TIME)) && !(link->stateFlags1 & P1_NOT_FREE))
        Chaos_SlowMotion(play, link);

    if (ChaosFx_Running(CHAOS_HYPER_LINK))
        Chaos_Hyper(link);

    if (ChaosFx_Running(CHAOS_UNTIED_SHOES))
    {
        /* Every 3 to 6 seconds of running */
        if (Chaos_Standing(link) && LINK_SPEED(link) > 4.f)
        {
            if (sLink.tripLeft)
                sLink.tripLeft--;
            else
            {
                ChaosLink_Trip(play, link);
                sLink.tripLeft = 3 * FPS + ChaosFx_Rand(3 * FPS);
            }
        }
    }

    if (ChaosFx_Running(CHAOS_TELEPORTER))
    {
        if (sLink.blinkLeft)
            sLink.blinkLeft--;
        else if (Chaos_Standing(link))
        {
            Chaos_Blink(play, link);
            sLink.blinkLeft = 3 * FPS + ChaosFx_Rand(3 * FPS);
        }
    }

    if (ChaosFx_Running(CHAOS_LAG))
    {
        Chaos_LagRecord(link);
        if (sLink.lagLeft)
            sLink.lagLeft--;
        else
        {
            Chaos_LagBack(link);
            sLink.lagLeft = 2 * FPS + ChaosFx_Rand(3 * FPS);
        }
    }

    if (ChaosFx_Running(CHAOS_SMOKE_TRAIL) && (LINK_SPEED(link) > 1.f || LINK_SPEED(link) < -1.f || !ground))
        Chaos_Smoke(play, link);

    sLink.wasGround = ground;
    sLink.lastInvincibility = link->invincibilityTimer;
}
