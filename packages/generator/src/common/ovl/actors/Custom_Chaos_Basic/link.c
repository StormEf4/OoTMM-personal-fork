/*
 * Fork: Chaos Mode's "Basic" packs (see basic_local.h): Link, his
 * size, how he moves and how he is drawn.
 *
 * Pushes (wind, conveyor, whirlpool, magnets, ice, super speed)
 * all go through the player's own "pushed" speed, the one water currents and
 * conveyor floors use: they add up with the other effects' into one push
 * (Pack_Push), set every frame before the player's update, which adds it to
 * his movement.
 *
 * How he is drawn: while one of those effects runs, Link's draw function is
 * the Chaos module's (Custom_Chaos/base.c), which calls this pack's
 * linkMatrix and limb hooks around the game's own drawing. His colliders and
 * the spots the game measures on his body are still worked out by the game's
 * own drawing, so only Headstand, Moonwalk and Big Head Mode move his
 * sword's reach with what is drawn.
 *
 * What he feels but wouldn't see (the wind, the gravity, the ice...) is shown
 * by signs (Custom_Chaos/signs.c): those that never change are in kSigns,
 * the others where their effect is.
 */
#include "basic_local.h"
#include <combo/effect.h>

#define SCALE_NORMAL    0.01f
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

/* Floating stones and sparks going up, or air streaming down: Moon and Heavy
 * Gravity, and Random Gravity's turns of each */
#define STONE_DARK      0x5c5448ff
#define STONE_LIGHT     0x9c9280ff
#define SPARK_UP        0xc8d8ffd0
#define WEIGHT          0xb8a0ff98

static const SignRow kSigns[] = {
    { CHAOS_MOON_GRAVITY,   SIGN_STONES,            52, { 0 },          STONE_DARK, STONE_LIGHT },
    { CHAOS_MOON_GRAVITY,   SIGN_AIR + ART_SPARK,   8,  { 0, 8, 0 },    0,          SPARK_UP },
    { CHAOS_HEAVY_GRAVITY,  SIGN_AIR + AIR_STREAK,  14, { 0, -72, 0 },  0,          WEIGHT },
    { CHAOS_INVINCIBLE,     SIGN_GLOW,              52, { 0 },          0x502800ff, 0xffd860c8 },
    { CHAOS_INVINCIBLE,     SIGN_AIR + ART_SPARK,   8,  { 0, 6, 0 },    0,          0xfff0a0ff },
    { CHAOS_SUPER_SPEED,    SIGN_STREAKS,           1,  { 0 },          0x2060ffff, 0xa0e8ffd8 },
    { CHAOS_HYPER_LINK,     SIGN_STREAKS,           1,  { 0 },          0xff3010ff, 0xffd060d0 },
    { CHAOS_HYPER_LINK,     SIGN_AIR + ART_SPARK,   8,  { 0, 16, 0 },   0,          0xffb040ff },
    { CHAOS_SNAIL_PACE,     SIGN_STRIP,             9,  { 0 },          0x4c6420ff, 0xd0e880d0 },
    { CHAOS_SLOW_MOTION,    SIGN_WAVE,              64, { 0 },          0x102848ff, 0x90b8ffc0 },
    { CHAOS_BULLET_TIME,    SIGN_WAVE,              90, { 0 },          0x103820ff, 0x80ffb0c0 },
    { CHAOS_BULLET_TIME,    SIGN_AIR + ART_SPARK,   7,  { 0, 1, 0 },    0,          0xa0ffc0e0 },
    { CHAOS_ICE_FLOORS,     SIGN_POOL,              62, { 0 },          0x4c8cc0ff, 0xf4fcffd8 },
    { CHAOS_WHIRLPOOL,      SIGN_WHIRL,             74, { 0 },          0x0c3c74ff, 0xa8e4ffd8 },
    { CHAOS_ENEMY_MAGNET,   SIGN_WAVE,              -72, { 0 },         0x400810ff, 0xff5060e0 },
    { CHAOS_ENEMY_MAGNET,   SIGN_ENEMIES | SIGN_WAVE, 1, { 0 },         0x400810ff, 0xff5060d0 },
    { CHAOS_REPULSOR,       SIGN_WAVE,              84, { 0 },          0x082048ff, 0x60a8ffe0 },
    { CHAOS_FEATHERWEIGHT,  SIGN_AIR + AIR_FEATHER, 10, { 3, -5, 2 },   0,          0xf4f4ffe8 },
    { CHAOS_TELEPORTER,     SIGN_AIR + ART_SPARK,   9,  { 0, 10, 0 },   0,          0xd880ffff },
    { CHAOS_SENSITIVE_TOUCH, SIGN_GLOW,             44, { 0 },          0x400000ff, 0xff606070 },
    { CHAOS_CRUISE_CONTROL, SIGN_STREAKS,           1,  { 0 },          0x108040ff, 0x90ffb0b0 },
};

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

    u8          primed;     /* A frame was seen since the pack was loaded */

    /* Drawing */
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
        Pack_SignAir(AIR_STREAK, 14, 11.f * Math_SinS(sLink.windYaw), 0.2f, 11.f * Math_CosS(sLink.windYaw), 0xe8f4ffb0);
        Pack_SignAir(AIR_LEAF, 7, 7.f * Math_SinS(sLink.windYaw), -0.4f, 7.f * Math_CosS(sLink.windYaw), 0x88b040f0);
    }
    if (ChaosFx_Running(CHAOS_CONVEYOR))
    {
        Chaos_Push(&vx, &vz, 2.5f, sLink.conveyorYaw);
        Pack_Sign(NULL, SIGN_ARROWS, 62.f, sLink.conveyorYaw, 0xd07000ff, 0xffe040d8);
    }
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

    if (vx != 0.f || vz != 0.f)
        Pack_Push(vx, vz);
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
    Pack_Burst(&link->actor.focus.pos, PART_STAR, 9, 5.f, 0xffe060ff);
    Pack_Note(play, "BONK!", 0xffe060ff);
    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, 2, 0, 0, 0);
    Quake_SetDuration(quake, 8);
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

/* Around the middle of him */
static void Chaos_Puff(Player* link, int kind, u32 rgba)
{
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y += (kind == PART_SMOKE) ? 4.f : 28.f;
    Pack_Burst(&pos, kind, 10, 4.f, rgba);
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
            /* Sparks where he was, and where he is now */
            Chaos_Puff(link, PART_STAR, 0xd880ffff);
            Chaos_MoveTo(link, &to, 0, 1);
            Chaos_Puff(link, PART_STAR, 0xf0c0ffff);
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

static void Chaos_LagBack(PlayState* play, Player* link)
{
    int i;

    if (sLink.lagCount < LAG_STEPS)
        return;
    i = sLink.lagIndex;
    Chaos_Puff(link, PART_CONFETTI, 0x60ff80ff);
    Chaos_MoveTo(link, &sLink.lagPos[i], sLink.lagYaw[i], 0);
    Pack_Note(play, ChaosFx_Rand(2) ? "LAG!" : "999 ms", 0xff6060ff);
    sLink.lagCount = 0;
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
 * Drawing (through the Chaos module's draw function of Link: base.c)
 */
static int BasicLink_WantsLink(void)
{
    return sLink.sit || ChaosFx_Running(CHAOS_BIG_HEAD) || ChaosFx_Running(CHAOS_HEADSTAND) || ChaosFx_Running(CHAOS_MOONWALK)
        || ChaosFx_Running(CHAOS_SHADOW_LINK) || ChaosFx_Running(CHAOS_JELLY_LINK)
        || ChaosFx_Running(CHAOS_POGO) || ChaosFx_Running(CHAOS_SUPER_JUMP) || ChaosFx_Running(CHAOS_UNTIED_SHOES) || ChaosFx_Running(CHAOS_AUTOPILOT);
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

/* A limb of Link, after the game's own changes */
static void BasicLink_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (limbIndex == PLAYER_LIMB_HEAD && ChaosFx_Running(CHAOS_BIG_HEAD))
        Chaos_BigHead(pos);
    if (sLink.sit)
        Chaos_Sit(limbIndex, pos, rot);
}

/*
 * Things he wears or rides, in the world: a pogo stick, springs under his
 * shoes, loose laces, an antenna
 */
/* A coil from y0 up to y1 */
static void Chaos_Spring(const MtxF* f, f32 x, f32 z, f32 y0, f32 y1, f32 wide)
{
    K3_ModelR(K3M_COIL, f, x, y0, z, 0, 0, 0, wide * 0.2f, (y1 - y0) * 0.1f, wide * 0.2f, 0);
}

static void Chaos_DrawPogo(Player* link, int ground)
{
    MtxF f;
    f32 low;
    f32 k;

    /* As tall as he is */
    k = (link->actor.focus.pos.y - link->actor.world.pos.y) * (1.f / 44.f);
    k = (k < 0.5f) ? 0.5f : (k > 2.f) ? 2.f : k;
    low = ground ? 4.f : 9.f;       /* The spring's length: pressed on the ground */
    K3_Frame(&f, &link->actor.world.pos, 0, link->actor.shape.rot.y, 0, k);
    K3_ModelR(K3M_RUBBER_FOOT, &f, 0.f, 6.f - low, 8.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    Chaos_Spring(&f, 0.f, 8.f, 8.f - low, 9.f, 5.f);
    K3_Model(K3M_POGO, &f, 0);
}

static void BasicLink_DrawWorld(PlayState* play)
{
    static const u8 kFeet[2] = { BP_L_FOOT, BP_R_FOOT };
    Player* link;
    MtxF f;
    Vec3f a;
    Vec3f b;
    f32 out;
    s16 yaw;
    int ground;

    link = GET_PLAYER(play);
    if (!link->actor.draw || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    K3_Begin(play, 0);
    if (ChaosFx_Running(CHAOS_POGO))
        Chaos_DrawPogo(link, ground);
    if (ChaosFx_Running(CHAOS_SUPER_JUMP))
    {
        /* Pressed flat on the ground, long in the air */
        for (int i = 0; i < 2; ++i)
        {
            K3_Frame(&f, &link->bodyPartsPos[kFeet[i]], 0, link->actor.shape.rot.y, 0, 1.f);
            Chaos_Spring(&f, 0.f, 2.f, ground ? -3.f : -13.f, -1.f, 7.f);
            K3_ModelR(K3M_RUBBER_FOOT, &f, 0.f, ground ? -4.f : -14.f, 2.f, 0, 0, 0, 1.4f, 0.7f, 1.4f, 0);
        }
    }
    if (ChaosFx_Running(CHAOS_UNTIED_SHOES))
    {
        /* Two laces a shoe, flapping as he runs */
        for (int i = 0; i < 4; ++i)
        {
            a = link->bodyPartsPos[kFeet[i >> 1]];
            yaw = link->actor.shape.rot.y + ((i & 1) ? 0x2000 : -0x2000) + (s16)(Math_SinS((s16)(gChaosState.ticks * 0xc00 + i * 0x3000)) * 0x1000);
            a.x += 4.f * Math_SinS(link->actor.shape.rot.y);
            a.y += 1.f;
            a.z += 4.f * Math_CosS(link->actor.shape.rot.y);
            out = 9.f;
            b.x = a.x + out * Math_SinS(yaw);
            b.y = a.y - 1.5f + 1.5f * Math_SinS((s16)(gChaosState.ticks * 0x1100 + i * 0x4000));
            b.z = a.z + out * Math_CosS(yaw);
            K3_Beam(&a, &b, 0.9f, 0xffffffff);
            K3_At(K3_BALL, &b, 1.7f, 0xff4040ff);
        }
    }
    if (ChaosFx_Running(CHAOS_AUTOPILOT))
    {
        /* On his head, a dish turning and a light blinking */
        a = link->bodyPartsPos[BP_HEAD];
        a.y += 10.5f;
        b = a;
        b.y += 14.5f;
        K3_Frame(&f, &a, 0, (s16)(gChaosState.ticks * 0x700), 0, 0.72f);
        K3_Model(K3M_ANTENNA, &f, 0);
        K3_Glow(1);
        K3_At(K3_BALL, &b, 2.4f, (gChaosState.ticks & 8) ? 0xff5040ff : 0x601010ff);
        if (gChaosState.ticks & 8)
        {
            K3_Begin(play, 1);
            K3_Halo(&b, 22.f, 0xff3020e0);
        }
    }
}

/* Right before Link is drawn: the matrix is the actor's (its position, its
 * rotation and its size) */
static void BasicLink_LinkMatrix(Actor* actor, PlayState* play)
{
    f32 height;
    f32 wobble;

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
        OPEN_DISPS(play->state.gfxCtx);
        gSPSetLights1(POLY_OPA_DISP++, kChaosBlackLights);
        gSPSetLights1(POLY_XLU_DISP++, kChaosBlackLights);
        CLOSE_DISPS();
    }
}

/* AFK: he gets up again after it ends */
static int BasicLink_Busy(void)
{
    return sLink.sit != 0;
}

static void BasicLink_PreDraw(PlayState* play)
{
    u8 r;
    u8 g;
    u8 b;
    s16 hue;

    if (!ChaosFx_Running(CHAOS_RAINBOW_TUNIC))
        return;

    /* The tunic's color for this frame's drawing only (BasicLink_PostDraw) */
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

static void BasicLink_PostDraw(PlayState* play)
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
/* Link stands on his own feet, on the ground, out of the water */
static int Chaos_Standing(Player* link)
{
    return Pack_Standing(link);
}

static int BasicLink_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_LAUNCH:
    case CHAOS_SKYFALL:
        /* (Not while he swims: those would pile up until he gets out) */
        return Chaos_Standing(GET_PLAYER(play));
    case CHAOS_ENEMY_MAGNET:
    case CHAOS_REPULSOR:
        return ChaosFx_EnemyCount(play) > 0;
    }
    return 1;
}

static void BasicLink_Start(PlayState* play, int effect)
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

static void BasicLink_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_GIANT_LINK:
    case CHAOS_TINY_LINK:
    case CHAOS_PAPER_LINK:
    case CHAOS_STRETCHED_LINK:
        Chaos_SizeRestore(link);
        break;
    }
    if (effect == CHAOS_HYPER_LINK && link)
        Chaos_HyperEnd(link);
}

static int BasicLink_Fire(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_LAUNCH:
        if (!Chaos_Standing(link))
            return 0;
        link->actor.velocity.y = LAUNCH_SPEED;
        Chaos_Puff(link, PART_SMOKE, 0xe8e0d0d0);
        Chaos_Puff(link, PART_STAR, 0xffc040ff);
        ChaosLink_SafeFall();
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
        ChaosLink_SafeFall();
        return 1;
    }
    case CHAOS_U_TURN:
        if (link->stateFlags1 & P1_NOT_FREE)
            return 0;
        link->actor.shape.rot.y += 0x8000;
        link->actor.world.rot.y += 0x8000;
        LINK_YAW(link) += 0x8000;
        Chaos_Puff(link, PART_SMOKE, 0xe8e0d0c0);
        Pack_Note(play, "U-turn!", 0xffffffff);
        return 1;
    }
    return -1;
}

static void BasicLink_NewScene(void)
{
    sLink.sizeSet = 0;
    sLink.iceOn = 0;
    sLink.slowSkip = 0;
    sLink.lagCount = 0;
    sLink.sit = 0;
}

static void BasicLink_Update(PlayState* play, Player* link)
{
    int ground;
    int i;

    /* Size, whether or not the player has control */
    if (ChaosFx_Running(CHAOS_GIANT_LINK) || ChaosFx_Running(CHAOS_TINY_LINK) || ChaosFx_Running(CHAOS_PAPER_LINK) || ChaosFx_Running(CHAOS_STRETCHED_LINK))
        Chaos_SizeApply(link);
    if (ChaosFx_Running(CHAOS_INVINCIBLE))
    {
        /* A negative timer stops damage without the blinking */
        if (link->invincibilityTimer <= 0)
            link->invincibilityTimer = -5;
    }

    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;

    /* The pack was just loaded: last frame wasn't seen */
    if (!sLink.primed)
    {
        sLink.wasGround = ground;
        sLink.lastInvincibility = link->invincibilityTimer;
        sLink.primed = 1;
    }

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
            static const char* const kMode[3] = { "Light!", "Normal", "Heavy!" };

            sLink.gravityMode = (sLink.gravityMode + 1 + ChaosFx_Rand(2)) % 3;
            Pack_Note(play, kMode[sLink.gravityMode], sLink.gravityMode == 0 ? SPARK_UP | 0xff : sLink.gravityMode == 2 ? WEIGHT | 0xff : 0xffffffff);
            sLink.gravityLeft = 3 * FPS + ChaosFx_Rand(2 * FPS);
        }
    }
    if (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 0)
    {
        Pack_Sign(NULL, SIGN_STONES, 52.f, 0, STONE_DARK, STONE_LIGHT);
        Pack_SignAir(ART_SPARK, 8, 0.f, 1.f, 0.f, SPARK_UP);
    }
    else if (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 2)
        Pack_SignAir(AIR_STREAK, 14, 0.f, -9.f, 0.f, WEIGHT);
    if (gPackEv.landed && gPackEv.airFrames > 6 && (ChaosFx_Running(CHAOS_HEAVY_GRAVITY) || (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 2)))
    {
        Chaos_Puff(link, PART_SMOKE, 0xc8b898e0);
        PlaySound(SFX_BODY_HIT);
    }
    if (!ground && link->actor.gravity < 0.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        if (ChaosFx_Running(CHAOS_MOON_GRAVITY) || (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 0))
            link->actor.velocity.y -= link->actor.gravity * 0.65f;
        else if (ChaosFx_Running(CHAOS_HEAVY_GRAVITY) || (ChaosFx_Running(CHAOS_RANDOM_GRAVITY) && sLink.gravityMode == 2))
            link->actor.velocity.y += link->actor.gravity * 1.5f;
    }

    /* Jumps: off a ledge (on the ground last frame, going up now) */
    if (ChaosFx_Running(CHAOS_SUPER_JUMP) && sLink.wasGround && !ground && link->actor.velocity.y > 0.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        Chaos_Puff(link, PART_SMOKE, 0xf0f0e0c0);
        Pack_Note(play, "Boing!", 0xa0ffa0ff);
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
        /* The ground glows hotter the longer he stands, and spits flames before it burns him */
        i = sLink.stillFrames * 160 / FPS;
        if (i > 160)
            i = 160;
        Pack_Sign(NULL, SIGN_POOL, 62.f, 0, (0x50 + i) << 24 | (i / 3) << 16 | 0x00ff, 0xff000000 | (0x70 + i * 4 / 5) << 16 | (0x10 + i / 2) << 8 | 0xe0);
        if (!(gChaosState.ticks % (i > 80 ? 2 : 6)))
        {
            Vec3f pos = link->actor.world.pos;
            Vec3f vel = { 0.f, 1.6f, 0.f };

            pos.x += ChaosFx_RandF(-40.f, 40.f);
            pos.z += ChaosFx_RandF(-40.f, 40.f);
            pos.y += 4.f;
            Pack_Particle(&pos, &vel, PART_FLAME, 14, 0xff9030ff);
        }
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
            Chaos_Puff(link, PART_CONFETTI, 0xffffffff);
            LINK_SPEED(link) *= 3.f;
            link->actor.speed *= 3.f;
            link->actor.velocity.y *= 1.5f;
        }
        else if (ChaosFx_Running(CHAOS_SENSITIVE_TOUCH))
        {
            /* Away from the closest enemy (or backward), high and far */
            Actor* enemy = Chaos_NearestEnemy(play, link, 400.f);

            Chaos_Puff(link, PART_STAR, 0xff6050ff);
            Pack_Note(play, "OUCH!!", 0xff5040ff);
            ChaosLink_Fling(enemy ? Math_Vec3f_Yaw(&enemy->world.pos, &link->actor.world.pos) : (s16)(link->actor.shape.rot.y + 0x8000), 12.f, 15);
            link->actor.velocity.y = 12.f;
            ChaosLink_SafeFall();
        }
    }

    if (ChaosFx_Running(CHAOS_SPIN_CYCLE) && ground && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) && LINK_SPEED(link) < 0.5f && LINK_SPEED(link) > -0.5f)
    {
        link->actor.shape.rot.y += 0x700;
        link->actor.world.rot.y += 0x700;
        LINK_YAW(link) += 0x700;
    }

    if (!(link->stateFlags1 & (P1_NOT_FREE)) && !Player_InCsMode(play))
        Chaos_Pushes(play, link);

    if ((ChaosFx_Running(CHAOS_SLOW_MOTION) || ChaosFx_Running(CHAOS_BULLET_TIME)) && !(link->stateFlags1 & P1_NOT_FREE))
        Chaos_SlowMotion(play, link);
    if (ChaosFx_Running(CHAOS_BULLET_TIME) && (gChaosState.ticks & 1))
    {
        /* Everyone else skips every other frame too */
        for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
        {
            if (cat == ACTORCAT_PLAYER)
                continue;
            for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
            {
                if (a->update && a->freezeTimer < 2)
                    a->freezeTimer = 2;
            }
        }
    }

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
                Pack_Note(play, "Oops!", 0xffffffff);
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
            Chaos_LagBack(play, link);
            sLink.lagLeft = 2 * FPS + ChaosFx_Rand(3 * FPS);
        }
    }

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    if (ChaosFx_Running(CHAOS_SMOKE_TRAIL) && (LINK_SPEED(link) > 1.f || LINK_SPEED(link) < -1.f || !ground))
        Chaos_Smoke(play, link);

    sLink.wasGround = ground;
    sLink.lastInvincibility = link->invincibilityTimer;
}

const ChaosPart kBasicLink = {
    .canPick    = BasicLink_CanPick,
    .start      = BasicLink_Start,
    .fire       = BasicLink_Fire,
    .busy       = BasicLink_Busy,
    .end        = BasicLink_End,
    .update     = BasicLink_Update,
    .newScene   = BasicLink_NewScene,
    .preDraw    = BasicLink_PreDraw,
    .postDraw   = BasicLink_PostDraw,
    .wantsLink  = BasicLink_WantsLink,
    .linkMatrix = BasicLink_LinkMatrix,
    .limb       = BasicLink_Limb,
    .drawWorld  = BasicLink_DrawWorld,
};
