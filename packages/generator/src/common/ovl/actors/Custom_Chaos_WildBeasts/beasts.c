/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * beasts, and visitors from other games. Giant Cucco, Walk the Dog, Angry
 * Sun, Sky Invaders, Chained Together, Board Game and Fly Swatter.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define HEN_SIZE        8.5f            /* Giant Cucco: 255 units tall */
#define HEN_REACH       190.f
#define PECK_FRAMES     26
#define LEASH           105.f           /* Walk the Dog */
#define VISITED         6
#define SUN_HIGH        230.f           /* Angry Sun */
#define SWOOP_FRAMES    46
#define COLS            5               /* Sky Invaders */
#define ROWS            3
#define SHOTS           4
#define INV_GAP         46.f
#define CHAIN           140.f           /* Chained Together */
#define PACE            58.f            /* Board Game: how far a step goes */
#define ROLL_FRAMES     30
#define SPACES          7
#define SWAT_EVERY      (3 * FPS)       /* Fly Swatter */
#define SWAT_AIM        16
#define SWAT_REACH      58.f
#define SFX_BARK        NA_SE_EV_SMALL_DOG_BARK
#define SFX_CLUCK       0x2811          /* NA_SE_EV_CHICKEN_CRY_N */
#define SFX_CROW        0x2813          /* NA_SE_EV_CHICKEN_CRY_M */
#define SFX_BEEP        0x4814

typedef struct
{
    Vec3f   pos;
    u8      kind;               /* 0 none, 1 good, 2 bad, 3 a star */
    u8      age;
}
BeastSpace;

static struct
{
    u16         frames;
    /* Giant Cucco */
    Vec3f       hen;
    Vec3f       henTo;
    Vec3f       peckAt;
    s16         henYaw;
    u8          henSet;
    u8          peck;
    u8          henWait;
    /* Walk the Dog */
    Vec3f       dog;
    s16         dogYaw;
    u8          dogSet;
    u8          dogRun;
    Actor*      prey;
    s16         preyId;
    u8          preyCat;
    Actor*      visited[VISITED];
    u8          visitedAt;
    u16         dogTired;
    /* Angry Sun */
    Vec3f       sun;
    Vec3f       swoopFrom;
    Vec3f       swoopTo;
    u8          swoop;
    u8          sunWait;
    u8          sunSet;
    u8          sunHit;
    s16         sunAngle;
    /* Sky Invaders */
    Vec3f       fleet;
    s16         fleetYaw;
    u8          alive[ROWS][COLS];
    u8          fleetSet;
    s8          fleetWay;
    f32         fleetSide;
    u8          fleetTick;
    u8          wave;
    u8          fleetWait;
    struct { Vec3f pos; u8 on; } shots[SHOTS];
    /* Chained Together */
    Actor*      mate;
    s16         mateId;
    u8          mateCat;
    /* Board Game */
    u8          steps;
    u8          roll;
    u8          face;
    f32         walked;
    Vec3f       last;
    BeastSpace  spaces[SPACES];
    u8          spaceAt;
    /* Fly Swatter */
    Vec3f       swat;
    u16         swatWait;
    u8          slam;           /* Frames since it came down */
    u8          swatSet;
}
sBeast;

static int Beast_On(int effect)
{
    return Pack_Running(effect);
}

/* How loud and strong something is, for him, that far away */
static void Beast_Shake(PlayState* play, Player* link, const Vec3f* at, s16 y)
{
    f32 d;

    d = Wild_DistXZ(at, &link->actor.world.pos);
    y = (s16)(y * Wild_Clamp(1.3f - d / 900.f, 0.f, 1.f));
    if (y > 0)
        Brawl_Quake(play, y, 8);
}

/*
 * Giant Cucco
 */
static void Beast_Hen(PlayState* play, Player* link)
{
    Actor* best;
    Vec3f at;
    Vec3f to;
    f32 d;
    f32 range;
    f32 y;
    s16 yaw;
    int mover;

    if (!sBeast.henSet)
    {
        if (!gChaosState.ctrl)
            return;
        if (!Wild_Spot(play, &link->actor.world.pos, 380.f, 700.f, &sBeast.hen) && !Wild_Spot(play, &link->actor.world.pos, 200.f, 420.f, &sBeast.hen))
            return;
        /* Best where he sees her come */
        for (int i = 0; i < 12; ++i)
        {
            yaw = Wild_Yaw(&link->actor.world.pos, &sBeast.hen) - Brawl_CamYaw(play);
            if (yaw < 0x1400 && yaw > -0x1400)
                break;
            if (Wild_Spot(play, &link->actor.world.pos, 300.f, 600.f, &to))
                sBeast.hen = to;
        }
        sBeast.henSet = 1;
        sBeast.henTo = sBeast.hen;
        sBeast.henYaw = Wild_Yaw(&sBeast.hen, &link->actor.world.pos);
        sBeast.peck = 0;
        PlaySound(SFX_CROW);
    }
    if (!gChaosState.ctrl)
        return;
    if (Wild_DistXZ(&sBeast.hen, &link->actor.world.pos) > 1900.f)
    {
        sBeast.henSet = 0;
        return;
    }
    if (sBeast.peck)
    {
        /* The head goes back, then down */
        sBeast.peck--;
        if (sBeast.peck != PECK_FRAMES / 2)
            return;
        Beast_Shake(play, link, &sBeast.peckAt, 7);
        PlaySound(SFX_HAMMER);
        PlaySound(SFX_CLUCK);
        Pack_Burst(&sBeast.peckAt, PART_SMOKE, 10, 4.f, 0xd8d0c0d0);
        if (Wild_DistXZ(&sBeast.peckAt, &link->actor.world.pos) < 48.f && fabsf(sBeast.peckAt.y - link->actor.world.pos.y) < 80.f && link->invincibilityTimer == 0)
        {
            Pack_Hurt(play, link, ONE_HEART, 0);
            ChaosBase_Fling(sBeast.henYaw, 11.f, 9);
        }
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_DistXZ(&sBeast.peckAt, &a->world.pos) < 60.f)
            {
                Wild_Hit(play, a);
                Brawl_Knock(a, sBeast.henYaw, 90.f);
                break;
            }
        }
        return;
    }
    if (sBeast.henWait)
        sBeast.henWait--;
    /* What moves near her */
    mover = 0;
    range = 520.f;
    if (LINK_SPEED(link) > 2.f)
    {
        d = Wild_DistXZ(&sBeast.hen, &link->actor.world.pos);
        if (d < range)
        {
            range = d;
            at = link->actor.world.pos;
            mover = 1;
        }
    }
    best = NULL;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Wild_DistXZ(&a->world.pos, &a->prevPos) < 1.f)
            continue;
        d = Wild_DistXZ(&sBeast.hen, &a->world.pos);
        if (d < range)
        {
            range = d;
            best = a;
        }
    }
    if (best)
    {
        at = best->world.pos;
        mover = 1;
    }
    if (mover)
    {
        sBeast.henTo = at;
        if (range < HEN_REACH && !sBeast.henWait)
        {
            yaw = Wild_Yaw(&sBeast.hen, &at) - sBeast.henYaw;
            if (yaw < 0x1800 && yaw > -0x1800)
            {
                sBeast.henYaw = Wild_Yaw(&sBeast.hen, &at);
                sBeast.peckAt = at;
                sBeast.peck = PECK_FRAMES;
                sBeast.henWait = FPS + FPS / 2;
                PlaySound(SFX_CLUCK);
                return;
            }
        }
    }
    else if (Wild_DistXZ(&sBeast.hen, &sBeast.henTo) < 60.f)
    {
        if (!Wild_Spot(play, &link->actor.world.pos, 120.f, 700.f, &sBeast.henTo))
            sBeast.henTo = sBeast.hen;
    }
    /* On she walks: two steps a second, the ground shakes with each */
    d = Wild_DistXZ(&sBeast.hen, &sBeast.henTo);
    Math_ScaledStepToS(&sBeast.henYaw, Wild_Yaw(&sBeast.hen, &sBeast.henTo), 0x280);
    if (d > (mover ? HEN_REACH - 40.f : 50.f))
    {
        to = Wild_Ahead(&sBeast.hen, sBeast.henYaw, mover ? 4.6f : 3.f, 0.f);
        y = Brawl_FloorAt(play, &to, 120.f);
        if (y > sBeast.hen.y - 150.f && y < sBeast.hen.y + 120.f)
        {
            sBeast.hen.x = to.x;
            sBeast.hen.z = to.z;
            sBeast.hen.y += Wild_Clamp(y - sBeast.hen.y, -8.f, 8.f);
        }
        else
            sBeast.henTo = sBeast.hen;
        if (sBeast.frames % 10 == 0)
        {
            Beast_Shake(play, link, &sBeast.hen, 5);
            if (Wild_DistXZ(&sBeast.hen, &link->actor.world.pos) < 900.f)
                PlaySound(SFX_THUD);
        }
    }
    if (Pack_Rand(5 * FPS) == 0)
        PlaySound(Pack_Rand(3) ? SFX_CLUCK : SFX_CROW);
    /* Her feet are where they are */
    d = Wild_DistXZ(&sBeast.hen, &link->actor.world.pos);
    if (d < 62.f && link->actor.world.pos.y < sBeast.hen.y + 180.f)
        Brawl_Push(link, Wild_Yaw(&sBeast.hen, &link->actor.world.pos), 9.f);
}

static void Beast_DrawHen(PlayState* play)
{
    MtxF f;
    f32 t;
    s16 pitch;
    s16 roll;
    int moving;

    moving = !sBeast.peck && Wild_DistXZ(&sBeast.hen, &sBeast.henTo) > 50.f;
    pitch = 0;
    roll = moving ? (s16)(Math_SinS((s16)(sBeast.frames * 0xccc)) * 0x500) : 0;
    if (sBeast.peck)
    {
        t = (PECK_FRAMES - sBeast.peck) / (f32)(PECK_FRAMES / 2);
        /* Back a little, then all the way down, then up again */
        pitch = t < 0.7f ? (s16)(-0x900 * t / 0.7f) : t < 1.f ? (s16)(-0x900 + (0x3a00 + 0x900) * (t - 0.7f) / 0.3f) : (s16)(0x3a00 * (2.f - t));
    }
    K3_Frame(&f, &sBeast.hen, pitch, sBeast.henYaw, roll, HEN_SIZE);
    K3_Begin(play, 0);
    K3_Cucco(&f, sBeast.peck ? 0x1800 : (s16)(Math_SinS((s16)(sBeast.frames * 0x800)) * 0x400 + 0x400), 0xffffffff);
}

/*
 * Walk the Dog
 */
static int Beast_Seen(Actor* a)
{
    for (int i = 0; i < VISITED; ++i)
    {
        if (sBeast.visited[i] == a)
            return 1;
    }
    return 0;
}

static void Beast_FindPrey(PlayState* play)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    f32 best;
    f32 d;

    sBeast.prey = NULL;
    best = 900.f;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || Beast_Seen(a) || (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a)))
                continue;
            d = Wild_DistXZ(&a->world.pos, &sBeast.dog);
            if (d >= best || fabsf(a->world.pos.y - sBeast.dog.y) > 150.f || Brawl_Blocked(play, &sBeast.dog, &a->world.pos))
                continue;
            best = d;
            sBeast.prey = a;
            sBeast.preyId = a->id;
            sBeast.preyCat = kCats[c];
        }
    }
    if (sBeast.prey)
    {
        PlaySound(SFX_BARK);
        Pack_FloatText(&(Vec3f){ sBeast.dog.x, sBeast.dog.y + 60.f, sBeast.dog.z }, "!", 0xffe040ff, 1);
    }
}

static void Beast_Dog(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f pos;
    f32 d;
    f32 y;
    f32 speed;
    s16 yaw;

    if (!sBeast.dogSet)
    {
        if (!Pack_Standing(link))
            return;
        sBeast.dog = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x2000, 60.f, 0.f);
        if (Brawl_Blocked(play, &link->actor.world.pos, &sBeast.dog))
            sBeast.dog = link->actor.world.pos;
        sBeast.dogYaw = link->actor.shape.rot.y;
        sBeast.dogSet = 1;
        sBeast.prey = NULL;
        sBeast.dogTired = FPS;
        memset(sBeast.visited, 0, sizeof(sBeast.visited));
    }
    if (!gChaosState.ctrl)
        return;
    if (sBeast.prey && (!Brawl_ActorOk(play, sBeast.prey, sBeast.preyCat) || sBeast.prey->id != sBeast.preyId))
        sBeast.prey = NULL;
    if (sBeast.dogTired)
        sBeast.dogTired--;
    else if (!sBeast.prey && sBeast.frames % 10 == 0)
    {
        Beast_FindPrey(play);
        if (!sBeast.prey && sBeast.frames % 100 == 0)
            memset(sBeast.visited, 0, sizeof(sBeast.visited));
    }
    d = Wild_DistXZ(&sBeast.dog, &link->actor.world.pos);
    speed = 0.f;
    if (sBeast.prey)
    {
        to = sBeast.prey->world.pos;
        speed = 10.f;
        if (Wild_DistXZ(&to, &sBeast.dog) < 42.f)
        {
            /* Got it */
            pos = sBeast.prey->focus.pos;
            PlaySound(SFX_BARK);
            if (sBeast.preyCat == ACTORCAT_NPC)
            {
                Pack_FloatText(&pos, "*lick*", 0xffa0c0ff, 1);
                Pack_Burst(&pos, PART_HEART, 4, 2.5f, 0xffa0c0ff);
            }
            else
            {
                Wild_Hit(play, sBeast.prey);
                if (sBeast.preyCat == ACTORCAT_ENEMY)
                    Brawl_Knock(sBeast.prey, sBeast.dogYaw, 70.f);
                Pack_FloatText(&pos, "CHOMP", 0xffffffff, 1);
            }
            sBeast.visited[sBeast.visitedAt] = sBeast.prey;
            sBeast.visitedAt = (sBeast.visitedAt + 1) % VISITED;
            sBeast.prey = NULL;
            sBeast.dogTired = FPS / 2;
            speed = 0.f;
        }
    }
    else
    {
        /* Nothing to run after: beside him, a bit ahead */
        to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x1800, 75.f, 0.f);
        d = Wild_DistXZ(&to, &sBeast.dog);
        if (d > 40.f)
            speed = Wild_Clamp(d * 0.12f, 2.f, 9.f);
    }
    sBeast.dogRun = speed > 0.f;
    if (speed > 0.f)
    {
        yaw = Wild_Yaw(&sBeast.dog, &to);
        Math_ScaledStepToS(&sBeast.dogYaw, yaw, 0xc00);
        pos = Wild_Ahead(&sBeast.dog, sBeast.dogYaw, speed, 0.f);
        y = Brawl_FloorAt(play, &pos, 60.f);
        if (y > sBeast.dog.y - 90.f && !Brawl_Blocked(play, &sBeast.dog, &pos))
        {
            sBeast.dog = pos;
            sBeast.dog.y += Wild_Clamp(y - sBeast.dog.y, -12.f, 12.f);
        }
        else
            sBeast.prey = NULL;
        if (sBeast.frames % 6 == 0 && speed > 6.f)
            Pack_Burst(&sBeast.dog, PART_SMOKE, 1, 1.5f, 0xc8c0b0a0);
    }
    /* The leash is tight: he goes along, on his belly if need be */
    d = Wild_DistXZ(&sBeast.dog, &link->actor.world.pos);
    if (d > LEASH)
    {
        yaw = Wild_Yaw(&link->actor.world.pos, &sBeast.dog);
        Brawl_Push(link, yaw, Wild_Clamp((d - LEASH) * 0.5f, 0.f, 13.f));
        if (d > LEASH + 14.f && sBeast.frames % 14 == 0)
        {
            Pack_Voice(link, VOICE_SURPRISE);
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 3, 2.f, 0xc8c0b0c0);
        }
        if (d > LEASH * 4.f)
        {
            /* A wall between them */
            sBeast.dog = link->actor.world.pos;
            sBeast.prey = NULL;
        }
    }
}

static void Beast_DrawDog(PlayState* play, Player* link)
{
    static const s8 kLegs[4][2] = { { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
    MtxF f;
    Vec3f pos;
    Vec3f a;
    Vec3f b;
    Vec3f p;
    Vec3f q;
    f32 swing;
    f32 t;
    f32 sag;
    f32 d;

    pos = sBeast.dog;
    swing = sBeast.dogRun ? Math_SinS((s16)(sBeast.frames * 0x2400)) : 0.f;
    pos.y += fabsf(swing) * 5.f;
    K3_Frame(&f, &pos, (s16)(swing * 0x500), sBeast.dogYaw, 0, 1.6f);
    K3_Begin(play, 0);
    K3_Model(K3M_DOG, &f, 0);
    for (int i = 0; i < 4; ++i)
        K3_ModelR(K3M_DOG_LEG, &f, kLegs[i][0] * 6.2f, 14.f, kLegs[i][1] * 11.f, (s16)(swing * (kLegs[i][1] > 0 ? 0x2400 : -0x2400) + kLegs[i][0] * 0x300), 0, 0, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_DOG_TAIL, &f, 0.f, 24.f, -17.f, 0, (s16)(Math_SinS((s16)(sBeast.frames * 0x2800)) * 0x1800), 0, 1.f, 1.f, 1.f, 0);
    /* The leash, from his hand to its collar */
    a = link->bodyPartsPos[BP_R_HAND];
    b = Wild_Ahead(&pos, sBeast.dogYaw, 25.f, 44.f);
    d = Wild_Dist(&a, &b);
    sag = Wild_Clamp((LEASH - d) * 0.4f, 0.f, 30.f);
    p = a;
    for (int i = 1; i <= 6; ++i)
    {
        t = i / 6.f;
        q.x = a.x + (b.x - a.x) * t;
        q.y = a.y + (b.y - a.y) * t - sag * 4.f * t * (1.f - t);
        q.z = a.z + (b.z - a.z) * t;
        K3_Beam(&p, &q, 1.7f, 0xc02828ff);
        p = q;
    }
}

/*
 * Angry Sun
 */
static void Beast_Sun(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f vel;
    f32 t;
    f32 k;

    if (sBeast.sunHit)
        sBeast.sunHit--;
    to = Wild_Ahead(&link->actor.world.pos, sBeast.sunAngle, 150.f, SUN_HIGH);
    if (!sBeast.sunSet)
    {
        /* Down from the sky */
        sBeast.sun = to;
        sBeast.sun.y += 500.f;
        sBeast.sunSet = 1;
        sBeast.sunWait = 4 * FPS;
        sBeast.swoop = 0;
    }
    if (!gChaosState.ctrl)
        return;
    if (!sBeast.swoop)
    {
        sBeast.sunAngle += 0xc0;
        k = sBeast.sunWait > 3 * FPS ? 0.09f : 0.16f;
        sBeast.sun.x += (to.x - sBeast.sun.x) * k;
        sBeast.sun.y += (to.y - sBeast.sun.y) * k;
        sBeast.sun.z += (to.z - sBeast.sun.z) * k;
        if (sBeast.sunWait)
            sBeast.sunWait--;
        if (sBeast.sunWait == FPS)
            PlaySound(NA_SE_EN_PO_LAUGH);
        if (sBeast.sunWait)
            return;
        /* Through where he is, and up again on the other side */
        sBeast.swoop = SWOOP_FRAMES;
        sBeast.swoopFrom = sBeast.sun;
        sBeast.swoopTo = link->actor.world.pos;
        PlaySound(SFX_IGNITE);
        PlaySound(SFX_SWING);
        return;
    }
    sBeast.swoop--;
    t = 1.f - (f32)sBeast.swoop / SWOOP_FRAMES;
    k = 2.f * t - 1.f;
    sBeast.sun.x = sBeast.swoopFrom.x + (sBeast.swoopTo.x - sBeast.swoopFrom.x) * 2.f * t;
    sBeast.sun.z = sBeast.swoopFrom.z + (sBeast.swoopTo.z - sBeast.swoopFrom.z) * 2.f * t;
    sBeast.sun.y = sBeast.swoopTo.y + 28.f + (sBeast.swoopFrom.y - sBeast.swoopTo.y - 28.f) * k * k;
    vel.x = vel.z = 0.f;
    vel.y = 1.f;
    Pack_Particle(&sBeast.sun, &vel, PART_FLAME, 14, 0xff9020ff);
    to = link->actor.world.pos;
    to.y += 24.f;
    if (Wild_Dist(&sBeast.sun, &to) < 48.f && !sBeast.sunHit && link->invincibilityTimer == 0)
    {
        sBeast.sunHit = FPS;
        Pack_Hurt(play, link, ONE_HEART, 0);
        ChaosBase_Fling(Wild_Yaw(&sBeast.swoopFrom, &sBeast.swoopTo), 12.f, 8);
        PlaySound(NA_SE_EV_FLAME_IGNITION);
        Pack_Burst(&to, PART_FLAME, 12, 4.f, 0xff8020ff);
    }
    if (!sBeast.swoop)
    {
        sBeast.sunWait = 3 * FPS + Pack_Rand(2 * FPS);
        sBeast.sunAngle = Wild_Yaw(&link->actor.world.pos, &sBeast.sun);
    }
}

static void Beast_DrawSun(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;

    k = 1.f + 0.05f * Math_SinS((s16)(sBeast.frames * 0x900));
    if (!sBeast.swoop && sBeast.sunWait < FPS)
        k += 0.12f * Math_SinS((s16)(sBeast.frames * 0x4000));     /* Shaking with anger */
    K3_Begin(play, 1);
    K3_Halo(&sBeast.sun, 190.f * k, 0xff902070);
    K3_Halo(&sBeast.sun, 110.f * k, 0xffd04090);
    K3_Frame(&f, &sBeast.sun, (s16)(sBeast.swoop ? 0x200 : 0xc00), Wild_Yaw(&sBeast.sun, &link->actor.world.pos), 0, 1.5f * k);
    K3_Begin(play, 0);
    K3_Model(K3M_ANGRY_SUN, &f, 0);
    K3_ModelR(K3M_SUN_RAYS, &f, 0.f, 0.f, 0.f, 0, 0, (s16)(sBeast.frames * 0x180), 1.f, 1.f, 1.f, 0);
}

/*
 * Sky Invaders
 */
static Vec3f Beast_Alien(int row, int col)
{
    Vec3f p;

    p = Wild_Ahead(&sBeast.fleet, sBeast.fleetYaw + 0x4000, (col - (COLS - 1) * 0.5f) * INV_GAP + sBeast.fleetSide, (ROWS - 1 - row) * INV_GAP * 0.8f);
    return p;
}

static void Beast_FleetOut(PlayState* play, Player* link)
{
    sBeast.fleetYaw = Brawl_CamYaw(play);
    sBeast.fleet = Wild_Ahead(&link->actor.world.pos, sBeast.fleetYaw, 300.f, 100.f);
    memset(sBeast.alive, 1, sizeof(sBeast.alive));
    memset(sBeast.shots, 0, sizeof(sBeast.shots));
    sBeast.fleetSet = 1;
    sBeast.fleetWay = 1;
    sBeast.fleetSide = 0.f;
    sBeast.fleetTick = 0;
}

static void Beast_Fleet(PlayState* play, Player* link)
{
    static const u8 kArrows[] = { ACTORCAT_ITEMACTION, ACTORCAT_EXPLOSIVE };
    Vec3f pos;
    Vec3f body;
    f32 floor;
    int left;
    int hit;
    int n;

    if (!gChaosState.ctrl)
        return;
    if (!sBeast.fleetSet)
    {
        if (sBeast.fleetWait)
        {
            sBeast.fleetWait--;
            return;
        }
        Beast_FleetOut(play, link);
    }
    if (Wild_DistXZ(&sBeast.fleet, &link->actor.world.pos) > 700.f)
    {
        sBeast.fleetSet = 0;
        return;
    }
    left = 0;
    for (int r = 0; r < ROWS; ++r)
    {
        for (int c = 0; c < COLS; ++c)
            left += sBeast.alive[r][c] != 0;
    }
    if (!left)
    {
        sBeast.wave++;
        sBeast.fleetSet = 0;
        sBeast.fleetWait = 2 * FPS;
        Brawl_Banner("Wave cleared!", 0x80ff80ff, 40);
        PlaySound(SFX_ITEM);
        Pack_AddRupees(20);
        return;
    }
    /* A step to the side, then one down: faster the fewer there are */
    if (++sBeast.fleetTick >= 5 + left)
    {
        sBeast.fleetTick = 0;
        PlaySound((sBeast.frames & 1) ? SFX_BEEP : SFX_TICK);
        sBeast.fleetSide += sBeast.fleetWay * 15.f;
        if (fabsf(sBeast.fleetSide) > 75.f)
        {
            sBeast.fleetWay = -sBeast.fleetWay;
            sBeast.fleet.y -= 26.f;
        }
    }
    floor = link->actor.world.pos.y;
    /* What hits them */
    for (int r = 0; r < ROWS; ++r)
    {
        for (int c = 0; c < COLS; ++c)
        {
            if (!sBeast.alive[r][c])
                continue;
            pos = Beast_Alien(r, c);
            hit = 0;
            body = link->bodyPartsPos[BP_L_HAND];
            if (link->meleeWeaponState && Wild_Dist(&pos, &body) < 78.f)
                hit = 1;
            for (int k = 0; k < 2 && !hit; ++k)
            {
                EACH_ACTOR(a, play, kArrows[k])
                {
                    if (a->update && Wild_Dist(&a->world.pos, &pos) < 34.f)
                    {
                        hit = 1;
                        break;
                    }
                }
            }
            if (hit)
            {
                sBeast.alive[r][c] = 0;
                PlaySound(SFX_POP);
                PlaySound(NA_SE_EN_AWA_BREAK);
                Pack_Burst(&pos, PART_CONFETTI, 12, 5.f, r == 0 ? 0xff50c0ff : r == 1 ? 0x50e0ffff : 0x70ff60ff);
                continue;
            }
            if (pos.y > floor + 24.f)
                continue;
            /* Landed */
            Brawl_Banner("INVADED!", 0xff4040ff, 40);
            Pack_Hurt(play, link, ONE_HEART, 0);
            ChaosBase_Flash(6);
            PlaySound(SFX_EXPLOSION);
            sBeast.fleetSet = 0;
            sBeast.fleetWait = 3 * FPS;
            return;
        }
    }
    /* What they drop: from the lowest of a column */
    for (int i = 0; i < SHOTS; ++i)
    {
        if (!sBeast.shots[i].on)
        {
            if (Pack_Rand(2 * FPS) != 0)
                continue;
            n = Pack_Rand(COLS);
            for (int r = ROWS - 1; r >= 0; --r)
            {
                if (!sBeast.alive[r][n])
                    continue;
                sBeast.shots[i].pos = Beast_Alien(r, n);
                sBeast.shots[i].on = 1;
                PlaySound(SFX_BEEP);
                break;
            }
            continue;
        }
        /* Down, and a little toward him */
        sBeast.shots[i].pos.y -= 7.f;
        sBeast.shots[i].pos.x += Wild_Clamp(link->actor.world.pos.x - sBeast.shots[i].pos.x, -5.f, 5.f);
        sBeast.shots[i].pos.z += Wild_Clamp(link->actor.world.pos.z - sBeast.shots[i].pos.z, -5.f, 5.f);
        body = link->bodyPartsPos[BP_WAIST];
        if (Wild_Dist(&sBeast.shots[i].pos, &body) < 28.f)
        {
            sBeast.shots[i].on = 0;
            if (link->stateFlags1 & P1_SHIELDING)
                PlaySound(NA_SE_IT_SHIELD_BOUND);
            else if (link->invincibilityTimer == 0)
                Pack_Hurt(play, link, HALF_HEART, 1);
        }
        else if (sBeast.shots[i].pos.y < floor - 20.f)
            sBeast.shots[i].on = 0;
    }
}

static void Beast_DrawFleet(PlayState* play)
{
    static const u8 kModels[ROWS] = { K3M_INVADER_A, K3M_INVADER_B, K3M_INVADER_A };
    static const u32 kColors[ROWS] = { 0xff50c0ff, 0x50e0ffff, 0x70ff60ff };
    MtxF f;
    Vec3f pos;
    Vec3f tip;
    int pose;

    K3_Begin(play, 0);
    pose = ((int)sBeast.fleetSide / 15) & 1;
    for (int r = 0; r < ROWS; ++r)
    {
        for (int c = 0; c < COLS; ++c)
        {
            if (!sBeast.alive[r][c])
                continue;
            pos = Beast_Alien(r, c);
            K3_Frame(&f, &pos, 0, sBeast.fleetYaw + 0x8000, pose ? 0x280 : -0x280, 1.f);
            K3_ModelR(kModels[r], &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, pose ? 1.f : 0.86f, 1.f, kColors[r]);
        }
    }
    K3_Begin(play, 1);
    for (int i = 0; i < SHOTS; ++i)
    {
        if (!sBeast.shots[i].on)
            continue;
        K3_Halo(&sBeast.shots[i].pos, 40.f, 0xffff6080);
        K3_Glow(1);
        tip = pos = sBeast.shots[i].pos;
        tip.y += 8.f;
        for (int k = 0; k < 3; ++k)
        {
            tip.x = sBeast.shots[i].pos.x + ((k + sBeast.frames / 2) & 1 ? 3.f : -3.f);
            tip.y = pos.y + 7.f;
            K3_Beam(&pos, &tip, 2.2f, 0xffffa0ff);
            pos = tip;
        }
    }
}

/*
 * Chained Together
 */
static int Beast_MateOk(PlayState* play)
{
    return Brawl_ActorOk(play, sBeast.mate, sBeast.mateCat) && sBeast.mate->id == sBeast.mateId && (sBeast.mateCat != ACTORCAT_ENEMY || Pack_LiveEnemy(sBeast.mate));
}

static void Beast_Chain(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    f32 best;
    f32 d;
    s16 yaw;

    if (!Beast_MateOk(play))
    {
        sBeast.mate = NULL;
        if (!gChaosState.ctrl || sBeast.frames % 10)
            return;
        best = 800.f;
        for (int c = 0; c < 2; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (!a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a)))
                    continue;
                d = Wild_Dist(&a->world.pos, &link->actor.world.pos);
                if (d >= best)
                    continue;
                best = d;
                sBeast.mate = a;
                sBeast.mateId = a->id;
                sBeast.mateCat = kCats[c];
            }
        }
        if (sBeast.mate)
        {
            PlaySound(NA_SE_EV_CHAIN_KEY_UNLOCK_B);
            PlaySound(NA_SE_EV_METALDOOR_CLOSE);
            Pack_FloatText(&sBeast.mate->focus.pos, "Clink!", 0xd0d8e8ff, 1);
        }
        return;
    }
    if (!gChaosState.ctrl)
        return;
    d = Wild_DistXZ(&sBeast.mate->world.pos, &link->actor.world.pos);
    if (d <= CHAIN)
        return;
    /* Tight: each drags the other */
    yaw = Wild_Yaw(&link->actor.world.pos, &sBeast.mate->world.pos);
    if (Pack_Free(link))
        Brawl_Push(link, yaw, Wild_Clamp((d - CHAIN) * 0.12f, 0.f, 7.f));
    Brawl_StepToward(play, sBeast.mate, &link->actor.world.pos, Wild_Clamp((d - CHAIN) * 0.3f, 1.f, 9.f));
    if (sBeast.frames % 10 == 0)
    {
        PlaySound(NA_SE_EV_CHAIN_KEY_UNLOCK_B);
        Pack_Burst(&sBeast.mate->world.pos, PART_SMOKE, 2, 1.5f, 0xc8c0b0a0);
    }
}

static void Beast_DrawChain(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f p;
    f32 d;
    f32 t;
    f32 sag;
    s16 yaw;
    int links;

    a = link->bodyPartsPos[BP_L_FOOT];
    a.y += 4.f;
    b = sBeast.mate->world.pos;
    b.y += 6.f;
    d = Wild_Dist(&a, &b);
    yaw = Wild_Yaw(&a, &b);
    sag = Wild_Clamp((CHAIN - d) * 0.25f, 0.f, 4.f);
    K3_Begin(play, 0);
    K3_Frame(&f, &a, 0, link->actor.shape.rot.y, 0, 1.f);
    K3_Model(K3M_SHACKLE, &f, 0);
    K3_Frame(&f, &b, 0, sBeast.mate->shape.rot.y, 0, 1.5f);
    K3_Model(K3M_SHACKLE, &f, 0);
    links = (int)(d / 11.f);
    if (links > 18)
        links = 18;
    for (int i = 0; i < links; ++i)
    {
        t = (i + 0.5f) / links;
        p.x = a.x + (b.x - a.x) * t;
        p.y = a.y + (b.y - a.y) * t - sag * 4.f * t * (1.f - t);
        p.z = a.z + (b.z - a.z) * t;
        K3_Frame(&f, &p, 0, yaw, (i & 1) ? 0x4000 : 0, d / links / 5.f);
        K3_Model(K3M_CHAIN_LINK, &f, 0);
    }
}

/*
 * Board Game
 */
static void Beast_Space(PlayState* play, Player* link)
{
    BeastSpace* s;
    Vec3f pos;
    char buf[8];
    int n;

    s = &sBeast.spaces[sBeast.spaceAt];
    sBeast.spaceAt = (sBeast.spaceAt + 1) % SPACES;
    s->pos = link->actor.world.pos;
    s->age = 0;
    n = Pack_Rand(16);
    s->kind = n == 0 ? 3 : n < 9 ? 1 : 2;
    pos = link->actor.focus.pos;
    pos.y += 14.f;
    if (s->kind == 2)
    {
        n = gSave.info.playerData.rupees < 3 ? gSave.info.playerData.rupees : 3;
        Brawl_Copy(buf, "-");
        PlaySound(SFX_CANCEL);
        Pack_AddRupees(-n);
    }
    else
    {
        n = s->kind == 3 ? 50 : 3;
        Brawl_Copy(buf, "+");
        PlaySound(s->kind == 3 ? SFX_ITEM : SFX_RUPEE_COUNT);
        Pack_AddRupees(n);
        if (s->kind == 3)
            Pack_Confetti(&pos, 30, 6.f);
    }
    Brawl_Number(buf + 1, n);
    Pack_FloatText(&pos, buf, s->kind == 2 ? 0xff6060ff : s->kind == 3 ? 0xffe040ff : 0x60a0ffff, 1);
}

static void Beast_Board(PlayState* play, Player* link)
{
    f32 d;

    for (int i = 0; i < SPACES; ++i)
    {
        if (sBeast.spaces[i].age < 255)
            sBeast.spaces[i].age++;
    }
    if (!gChaosState.ctrl)
    {
        sBeast.last = link->actor.world.pos;
        return;
    }
    if (sBeast.roll)
    {
        /* He waits for it */
        Brawl_SetStick(Wild_Input(play), 0, 0);
        if (Pack_Standing(link))
            LINK_SPEED(link) = 0.f;
        sBeast.roll--;
        if (sBeast.roll % 4 == 0 && sBeast.roll > 6)
        {
            sBeast.face = 1 + Pack_Rand(6);
            PlaySound(SFX_CURSOR);
        }
        if (sBeast.roll)
            return;
        sBeast.steps = sBeast.face;
        sBeast.walked = 0.f;
        sBeast.last = link->actor.world.pos;
        PlaySound(SFX_DECIDE);
        return;
    }
    d = Wild_DistXZ(&link->actor.world.pos, &sBeast.last);
    sBeast.last = link->actor.world.pos;
    if (d < 60.f && Pack_Standing(link))
        sBeast.walked += d;
    if (sBeast.walked < PACE)
        return;
    sBeast.walked = 0.f;
    Beast_Space(play, link);
    if (--sBeast.steps)
        return;
    sBeast.roll = ROLL_FRAMES;
    PlaySound(SFX_BOX);
}

static void Beast_DrawBoard(PlayState* play, Player* link)
{
    /* The turn that brings each number to the front */
    static const s16 kFaces[7][2] = { { 0, 0 }, { 0, 0 }, { 0, -0x4000 }, { 0x4000, 0 }, { -0x4000, 0 }, { 0, 0x4000 }, { 0, (s16)0x8000 } };
    BeastSpace* s;
    MtxF f;
    Vec3f pos;
    f32 k;
    s16 cam;

    K3_Begin(play, 0);
    for (int i = 0; i < SPACES; ++i)
    {
        s = &sBeast.spaces[i];
        if (!s->kind || Brawl_Outside(play, &s->pos, 40.f))
            continue;
        k = s->age < 7 ? s->age / 7.f * 1.2f : 1.f;
        pos = s->pos;
        pos.y += 0.6f;
        K3_Frame(&f, &pos, 0, 0, 0, k);
        K3_Model(K3M_BOARD_SPACE, &f, s->kind == 3 ? 0xffc820ff : s->kind == 1 ? 0x3878f0ff : 0xe83030ff);
    }
    cam = Brawl_CamYaw(play) + 0x8000;
    pos = link->actor.focus.pos;
    pos.y += 38.f + (sBeast.roll ? fabsf(Math_SinS((s16)(sBeast.roll * 0x1000))) * 14.f : 0.f);
    if (sBeast.roll > 6)
        K3_Frame(&f, &pos, (s16)(sBeast.frames * 0x1700), (s16)(sBeast.frames * 0x1100), 0, 1.f);
    else
    {
        K3_Frame(&f, &pos, 0x500, cam + 0x900, 0, 1.f);
        K3_ModelR(K3M_DIE, &f, 0.f, 0.f, 0.f, kFaces[sBeast.roll ? sBeast.face : sBeast.steps][0], kFaces[sBeast.roll ? sBeast.face : sBeast.steps][1], 0, 1.f, 1.f, 1.f, 0);
        return;
    }
    K3_Model(K3M_DIE, &f, 0);
}

/*
 * Fly Swatter
 */
static void Beast_Swat(PlayState* play, Player* link)
{
    Vec3f at;

    if (!sBeast.swatSet)
    {
        sBeast.swat = link->actor.world.pos;
        sBeast.swatSet = 1;
        sBeast.swatWait = SWAT_EVERY;
        sBeast.slam = 0;
    }
    if (!gChaosState.ctrl)
        return;
    if (sBeast.slam)
    {
        /* It lies there, then goes up again */
        if (++sBeast.slam > 26)
        {
            sBeast.slam = 0;
            sBeast.swatWait = SWAT_EVERY - FPS + Pack_Rand(2 * FPS);
        }
        return;
    }
    sBeast.swatWait--;
    if (sBeast.swatWait > SWAT_AIM)
    {
        /* Over him, never quite steady */
        at = link->actor.world.pos;
        at.x += Math_SinS((s16)(sBeast.frames * 0x500)) * 20.f;
        at.z += Math_CosS((s16)(sBeast.frames * 0x380)) * 20.f;
        sBeast.swat.x += (at.x - sBeast.swat.x) * 0.17f;
        sBeast.swat.z += (at.z - sBeast.swat.z) * 0.17f;
        sBeast.swat.y += (at.y - sBeast.swat.y) * 0.3f;
        return;
    }
    if (sBeast.swatWait == SWAT_AIM)
        PlaySound(SFX_FOUND);
    if (sBeast.swatWait)
        return;
    sBeast.slam = 1;
    PlaySound(NA_SE_IT_LASH);
    PlaySound(SFX_HAMMER);
    Beast_Shake(play, link, &sBeast.swat, 9);
    for (int i = 0; i < 10; ++i)
    {
        at = Wild_Ahead(&sBeast.swat, (s16)(i * 0x1999), 50.f, 3.f);
        Pack_Burst(&at, PART_SMOKE, 1, 4.f, 0xe0d8d0d0);
    }
    if (Wild_DistXZ(&sBeast.swat, &link->actor.world.pos) < SWAT_REACH && link->actor.world.pos.y < sBeast.swat.y + 60.f && link->invincibilityTimer == 0)
    {
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Trip(play, link);
        Pack_Note(play, "SWAT!", 0xff8060ff);
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_DistXZ(&sBeast.swat, &a->world.pos) < SWAT_REACH)
            Wild_Hit(play, a);
    }
}

static void Beast_DrawSwat(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 up;
    f32 r;
    s16 pitch;
    s16 yaw;

    yaw = Brawl_CamYaw(play);
    if (sBeast.slam)
    {
        up = sBeast.slam < 12 ? 2.f : 2.f + (sBeast.slam - 12) * 9.f;
        pitch = sBeast.slam < 12 ? 0 : (s16)(-(sBeast.slam - 12) * 0x280);
    }
    else if (sBeast.swatWait < 4)
    {
        up = 2.f + sBeast.swatWait * 45.f;
        pitch = (s16)(-sBeast.swatWait * 0xb00);
    }
    else
    {
        up = 128.f + 8.f * Math_SinS((s16)(sBeast.frames * 0x400)) + (sBeast.swatWait < SWAT_AIM ? 40.f : 0.f);
        pitch = sBeast.swatWait < SWAT_AIM ? -0x2c00 : -0x2000;
    }
    /* Its shadow: smaller and darker the lower it is */
    pos = sBeast.swat;
    pos.y += 1.5f;
    r = 90.f + up * 0.35f;
    K3_Begin(play, 1);
    K3_Glow(1);
    K3_Frame(&f, &pos, 0, yaw, 0, 1.f);
    K3_Part(K3_CUBE, &f, 0.f, 0.f, 0.f, r, 0.5f, r, 0x00000000 | (u32)Wild_Clamp(150.f - up * 0.4f, 50.f, 150.f));
    pos = sBeast.swat;
    pos.y += up;
    K3_Frame(&f, &pos, pitch, yaw + 0x8000, 0, 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_FLY_SWATTER, &f, 0);
}

/*
 * The hooks
 */
static int Beast_CanPick(PlayState* play, int effect)
{
    Player* link;
    Vec3f spot;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_GIANT_CUCCO:
        return Wild_Spot(play, &link->actor.world.pos, 200.f, 700.f, &spot);
    case CHAOS_WALK_THE_DOG:
        return Pack_Standing(link);
    case CHAOS_CHAINED_TOGETHER:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    }
    return 1;
}

static void Beast_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_GIANT_CUCCO:
        sBeast.henSet = sBeast.henWait = 0;
        break;
    case CHAOS_WALK_THE_DOG:
        sBeast.dogSet = 0;
        break;
    case CHAOS_ANGRY_SUN:
        sBeast.sunSet = 0;
        break;
    case CHAOS_SKY_INVADERS:
        sBeast.fleetSet = sBeast.fleetWait = sBeast.wave = 0;
        break;
    case CHAOS_CHAINED_TOGETHER:
        sBeast.mate = NULL;
        break;
    case CHAOS_BOARD_GAME:
        memset(sBeast.spaces, 0, sizeof(sBeast.spaces));
        sBeast.roll = ROLL_FRAMES;
        sBeast.face = 1;
        sBeast.steps = 0;
        break;
    case CHAOS_FLY_SWATTER:
        sBeast.swatSet = 0;
        break;
    }
}

static void Beast_NewScene(void)
{
    sBeast.henSet = sBeast.dogSet = sBeast.sunSet = sBeast.fleetSet = sBeast.swatSet = 0;
    sBeast.prey = sBeast.mate = NULL;
    memset(sBeast.spaces, 0, sizeof(sBeast.spaces));
}

static void Beast_Update(PlayState* play, Player* link)
{
    sBeast.frames++;
    if (Beast_On(CHAOS_GIANT_CUCCO))
        Beast_Hen(play, link);
    if (Beast_On(CHAOS_WALK_THE_DOG))
        Beast_Dog(play, link);
    if (Beast_On(CHAOS_ANGRY_SUN))
        Beast_Sun(play, link);
    if (Beast_On(CHAOS_SKY_INVADERS))
        Beast_Fleet(play, link);
    if (Beast_On(CHAOS_CHAINED_TOGETHER))
        Beast_Chain(play, link);
    if (Beast_On(CHAOS_BOARD_GAME))
        Beast_Board(play, link);
    if (Beast_On(CHAOS_FLY_SWATTER))
        Beast_Swat(play, link);
}

/* One arm out, held by the leash */
static void Beast_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!Beast_On(CHAOS_WALK_THE_DOG) || !sBeast.dogSet || link->heldActor || link->meleeWeaponState || (link->stateFlags1 & P1_SHIELDING))
        return;
    if (limbIndex == LIMB_R_SHOULDER)
    {
        rot->x = 0;
        rot->y = 0;
        rot->z = 0x4800;
    }
    else if (limbIndex == LIMB_R_FOREARM)
        rot->x = rot->y = rot->z = 0;
}

static void Beast_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Beast_On(CHAOS_GIANT_CUCCO) && sBeast.henSet)
        Beast_DrawHen(play);
    if (Beast_On(CHAOS_WALK_THE_DOG) && sBeast.dogSet)
        Beast_DrawDog(play, link);
    if (Beast_On(CHAOS_ANGRY_SUN) && sBeast.sunSet)
        Beast_DrawSun(play, link);
    if (Beast_On(CHAOS_SKY_INVADERS) && sBeast.fleetSet)
        Beast_DrawFleet(play);
    if (Beast_On(CHAOS_CHAINED_TOGETHER) && Beast_MateOk(play))
        Beast_DrawChain(play, link);
    if (Beast_On(CHAOS_BOARD_GAME))
        Beast_DrawBoard(play, link);
    if (Beast_On(CHAOS_FLY_SWATTER) && sBeast.swatSet)
        Beast_DrawSwat(play);
}

const ChaosPart kWildBeasts = {
    .canPick    = Beast_CanPick,
    .start      = Beast_Start,
    .update     = Beast_Update,
    .newScene   = Beast_NewScene,
    .limb       = Beast_Limb,
    .drawWorld  = Beast_DrawWorld,
};
