/*
 * Fork: Chaos Mode's effect pack "Dare" (see dare_local.h): the two effects
 * of the Chaos module that one game has nothing of its own for
 * (Custom_Chaos/chaos.c, PACK_BORROWED).
 *
 * Majora's Mask, Arwing Attack: Ocarina of Time sends its own Arwing
 * (EnClearTag); Majora's Mask has none, so a fighter ship of our own design
 * (red and cream, forward-swept wings, a gold canopy) makes strafing runs at
 * Link and fires twin lasers. Two hits from an arrow, the hookshot or the
 * sword bring it down; after 20 seconds it flies off.
 *
 * Ocarina of Time, Bees: Majora's Mask sends the bees of its beehives
 * (EnBee); Ocarina of Time has no bees, so a swarm of five of our own chases
 * him and stings for a quarter heart. A sword swing or anything he shoots
 * swats them; after 12 seconds the rest fly off.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Dare/dare_local.h"

/* The game's own fixed-size hit mark (linked in both games). */
void EnemyNativeFixedHitMark(PlayState* play, s32 type, Vec3f* pos);

#define HITMARK_WHITE   0               /* EFFECT_HITMARK_WHITE */
#define RAD_TO_BIN      10430.378f      /* 0x10000 / (2 pi) */

static int Cross_Shot(PlayState* play, Vec3f* pos, f32 reach, int keep)
{
    for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = a->next)
    {
        if (!a->update || Math_Vec3f_DistXYZ(&a->world.pos, pos) > reach)
            continue;
        /* An arrow stops in it; the hookshot and the rest go on */
        if (a->id == ACTOR_EN_ARROW && !keep)
            Actor_Kill(a);
        return 1;
    }
    return 0;
}

/* His sword (or fist) swinging, the thing in front of him and in reach */
static int Cross_Swung(Player* link, Vec3f* pos, f32 reach, f32 high)
{
    s16 diff;
    f32 dy;

    if (!gChaosState.ctrl || !link->meleeWeaponState)
        return 0;
    dy = pos->y - link->actor.world.pos.y;
    if (dy < -20.f || dy > high || Math_Vec3f_DistXZ(&link->actor.world.pos, pos) > reach)
        return 0;
    diff = Math_Vec3f_Yaw(&link->actor.world.pos, pos) - link->actor.shape.rot.y;
    return ABS(diff) < 0x4000;
}

#if defined(GAME_MM)
/*
 * Arwing Attack (Majora's Mask): a fighter ship of our own
 */
#define SHIP_LIFE       (20 * FPS)
#define SHIP_SPEED      14.f
#define SHIP_TURN       0x0300          /* Most it turns in a frame */
#define SHIP_HIGH       150.f           /* Above him, far off */
#define SHIP_LOW        80.f            /* Above him, as it passes over (his sword reaches it) */
#define SHIP_PASS       (2 * FPS)       /* Flying on past him before it turns back */
#define SHIP_AWAY       (3 * FPS)       /* Flying off */
#define SHIP_CRASH      (2 * FPS)
#define SHIP_HITS       2
#define LASER_MAX       8
#define LASER_SPEED     40.f
#define LASER_LIFE      25
#define LASER_REACH     28.f
#define LASER_LONG      60.f
#define SFX_LASER       0x3971          /* NA_SE_EN_BIMOS_LAZER */
#define SFX_FLY_BY      0x1810          /* NA_SE_IT_BOOMERANG_FLY */

enum
{
    SHIP_OFF,
    SHIP_ATTACK,
    SHIP_ON_PAST,
    SHIP_FALL,
    SHIP_LEAVE,
};

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u8      life;
}
Laser;

static struct
{
    u8      stage;
    u8      hits;
    u8      hitWait;
    u8      fireWait;
    u16     left;
    u16     stageLeft;
    Vec3f   pos;
    f32     vy;
    s16     yaw;
    s16     pitch;
    s16     roll;
    s16     spin;
    f32     floor;
    Laser   lasers[LASER_MAX];
}
sShip;

static int Ship_Outdoors(PlayState* play)
{
    return play->skyboxId != 0 && !play->envCtx.skyboxDisabled;
}

static void Ship_Start(PlayState* play, Player* link)
{
    s16 from;

    from = (s16)Pack_Rand(0x10000);
    sShip.pos = link->actor.world.pos;
    sShip.pos.x += Math_SinS(from) * 400.f;
    sShip.pos.z += Math_CosS(from) * 400.f;
    sShip.pos.y += 200.f;
    sShip.yaw = from + 0x8000;
    sShip.pitch = 0;
    sShip.roll = 0;
    sShip.spin = 0;
    sShip.vy = 0.f;
    sShip.floor = -32000.f;
    sShip.stage = SHIP_ATTACK;
    sShip.left = SHIP_LIFE;
    sShip.hits = 0;
    sShip.hitWait = 0;
    sShip.fireWait = FPS;
    for (int i = 0; i < LASER_MAX; ++i)
        sShip.lasers[i].life = 0;
    PlaySound(SFX_FLY_BY);
}

/* A wing gun, in the world (side -1 or 1) */
static void Ship_Gun(int side, Vec3f* out)
{
    *out = sShip.pos;
    out->x += Math_CosS(sShip.yaw) * side * 22.f + Math_SinS(sShip.yaw) * 20.f;
    out->z += -Math_SinS(sShip.yaw) * side * 22.f + Math_CosS(sShip.yaw) * 20.f;
    out->y -= 4.f;
}

static void Ship_Fire(Player* link)
{
    Vec3f gun;
    Vec3f aim;
    f32 len;
    Laser* l;

    for (int side = -1; side <= 1; side += 2)
    {
        l = NULL;
        for (int i = 0; i < LASER_MAX; ++i)
        {
            if (!sShip.lasers[i].life)
            {
                l = &sShip.lasers[i];
                break;
            }
        }
        if (!l)
            return;
        Ship_Gun(side, &gun);
        aim = link->actor.world.pos;
        aim.x += Pack_RandF(-12.f, 12.f);
        aim.y += 30.f + Pack_RandF(-8.f, 8.f);
        aim.z += Pack_RandF(-12.f, 12.f);
        aim.x -= gun.x;
        aim.y -= gun.y;
        aim.z -= gun.z;
        len = sqrtf(aim.x * aim.x + aim.y * aim.y + aim.z * aim.z);
        if (len < 1.f)
            continue;
        l->pos = gun;
        l->vel.x = aim.x * LASER_SPEED / len;
        l->vel.y = aim.y * LASER_SPEED / len;
        l->vel.z = aim.z * LASER_SPEED / len;
        l->life = LASER_LIFE;
    }
    PlaySound(SFX_LASER);
}

/* The lasers fly on; one that reaches his chest hurts him, the floor stops them */
static void Ship_Lasers(PlayState* play, Player* link)
{
    Vec3f chest;
    Vec3f p;
    Vec3f zero = { 0.f, 0.f, 0.f };
    Laser* l;

    chest = link->actor.world.pos;
    chest.y += 30.f;
    for (int i = 0; i < LASER_MAX; ++i)
    {
        l = &sShip.lasers[i];
        if (!l->life)
            continue;
        l->life--;
        l->pos.x += l->vel.x;
        l->pos.y += l->vel.y;
        l->pos.z += l->vel.z;
        /* Three points along the frame's flight, so it can't skip past him */
        for (int k = 0; k < 3; ++k)
        {
            p.x = l->pos.x - l->vel.x * k / 3.f;
            p.y = l->pos.y - l->vel.y * k / 3.f;
            p.z = l->pos.z - l->vel.z * k / 3.f;
            if (Math_Vec3f_DistXYZ(&p, &chest) < LASER_REACH)
            {
                if (gChaosState.ctrl)
                    Dare_Hurt(play, link, HALF_HEART, 0);
                l->life = 0;
                break;
            }
        }
        if (l->life && (l->life & 1) && l->pos.y < Pack_Floor(play, &l->pos))
        {
            Pack_Particle(&l->pos, &zero, PART_STAR, 8, 0x60ff60ff);
            l->life = 0;
        }
    }
}

/* Two hits from an arrow, the hookshot or the sword and it goes down */
static void Ship_Hits(PlayState* play, Player* link)
{
    if (sShip.hitWait)
    {
        sShip.hitWait--;
        return;
    }
    if (!Cross_Shot(play, &sShip.pos, 45.f, 0) && !Cross_Swung(link, &sShip.pos, 100.f, 130.f))
        return;
    sShip.hitWait = 10;
    EnemyNativeFixedHitMark(play, HITMARK_WHITE, &sShip.pos);
    PlaySound(SFX_STRIKE);
    if (++sShip.hits < SHIP_HITS)
        return;
    sShip.stage = SHIP_FALL;
    sShip.stageLeft = SHIP_CRASH;
    sShip.vy = 2.f;
    PlaySound(SFX_FLY_BY);
}

static void Ship_Fly(PlayState* play, s16 want, f32 wantY)
{
    s16 diff;
    s16 turn;
    f32 vy;

    diff = want - sShip.yaw;
    turn = (diff > SHIP_TURN) ? SHIP_TURN : (diff < -SHIP_TURN) ? -SHIP_TURN : diff;
    sShip.yaw += turn;
    sShip.roll += (s16)((-turn * 8 - sShip.roll) / 4);
    /* Never into the ground under it */
    if (wantY < sShip.floor + 60.f)
        wantY = sShip.floor + 60.f;
    vy = (wantY - sShip.pos.y) * 0.08f;
    if (vy > 5.f)
        vy = 5.f;
    if (vy < -5.f)
        vy = -5.f;
    sShip.vy = vy;
    sShip.pitch = (s16)(-(vy / SHIP_SPEED) * RAD_TO_BIN);
    sShip.pos.x += Math_SinS(sShip.yaw) * SHIP_SPEED;
    sShip.pos.z += Math_CosS(sShip.yaw) * SHIP_SPEED;
    sShip.pos.y += vy;
}

static void Ship_Update(PlayState* play, Player* link)
{
    Vec3f aim;
    Vec3f vel;
    s16 want;
    f32 dist;
    f32 wantY;

    if (sShip.stage == SHIP_OFF)
        return;
    Ship_Lasers(play, link);
    if (!gChaosState.ctrl)
        return;
    sShip.spin += 0x2000;
    if ((sShip.spin & 0x6000) == 0)
        sShip.floor = Pack_Floor(play, &sShip.pos);
    aim = link->actor.world.pos;
    dist = Math_Vec3f_DistXZ(&sShip.pos, &aim);
    want = sShip.yaw;
    wantY = aim.y + SHIP_HIGH;
    switch (sShip.stage)
    {
    case SHIP_ATTACK:
        want = Math_Vec3f_Yaw(&sShip.pos, &aim);
        /* It swoops low as it nears him */
        wantY = aim.y + SHIP_LOW + (dist - 100.f) * 0.25f;
        if (wantY > aim.y + SHIP_HIGH)
            wantY = aim.y + SHIP_HIGH;
        if (wantY < aim.y + SHIP_LOW)
            wantY = aim.y + SHIP_LOW;
        if (sShip.fireWait)
            sShip.fireWait--;
        else if (dist > 150.f && dist < 800.f && ABS((s16)(want - sShip.yaw)) < 0x1000)
        {
            Ship_Fire(link);
            sShip.fireWait = 24 + Pack_Rand(16);
        }
        if (dist < 100.f)
        {
            sShip.stage = SHIP_ON_PAST;
            sShip.stageLeft = SHIP_PASS;
            PlaySound(SFX_FLY_BY);
        }
        break;
    case SHIP_ON_PAST:
        if (!--sShip.stageLeft || dist > 450.f)
            sShip.stage = SHIP_ATTACK;
        break;
    case SHIP_LEAVE:
        wantY = sShip.pos.y + 100.f;
        if (!--sShip.stageLeft)
            sShip.stage = SHIP_OFF;
        break;
    case SHIP_FALL:
        /* Spinning, smoking, down it goes */
        sShip.vy -= 1.2f;
        sShip.roll += 0x1400;
        if (sShip.pitch < 0x2000)
            sShip.pitch += 0x0200;
        sShip.pos.x += Math_SinS(sShip.yaw) * SHIP_SPEED * 0.7f;
        sShip.pos.z += Math_CosS(sShip.yaw) * SHIP_SPEED * 0.7f;
        sShip.pos.y += sShip.vy;
        if ((sShip.stageLeft & 1) == 0)
        {
            vel.x = 0.f;
            vel.y = 1.f;
            vel.z = 0.f;
            Pack_Particle(&sShip.pos, &vel, PART_SMOKE, 20, 0x404040c0);
        }
        if (!--sShip.stageLeft || sShip.pos.y < sShip.floor + 10.f)
        {
            Pack_Blast(play, &sShip.pos);
            sShip.stage = SHIP_OFF;
        }
        return;
    }
    if (sShip.stage == SHIP_ATTACK || sShip.stage == SHIP_ON_PAST)
    {
        if (sShip.left)
            sShip.left--;
        if (!sShip.left)
        {
            sShip.stage = SHIP_LEAVE;
            sShip.stageLeft = SHIP_AWAY;
            PlaySound(SFX_FLY_BY);
        }
    }
    if (sShip.stage == SHIP_OFF)
        return;
    Ship_Fly(play, want, wantY);
    Ship_Hits(play, link);
}

/* The ship: a red and cream fighter, its nose +z. A cream body with a red
 * nose cone and a gold canopy; red forward-swept wings with cream stripes;
 * twin red tail fins; two engines that glow orange */
static void Ship_DrawShip(PlayState* play)
{
    MtxF f;
    u32 flame;

    K3_Frame(&f, &sShip.pos, sShip.pitch, sShip.yaw, sShip.roll, 1.f);
    /* Body */
    K3_PartR(K3_CYL, &f, 0.f, 0.f, -4.f, 0x4000, 0, 0, 16.f, 44.f, 14.f, 0xf0e6ccff);
    K3_PartR(K3_CONE, &f, 0.f, 0.f, 26.f, 0x4000, 0, 0, 15.f, 20.f, 13.f, 0xc8281eff);
    K3_Part(K3_BALL, &f, 0.f, 7.f, 6.f, 9.f, 8.f, 18.f, 0xe0b030ff);
    K3_Part(K3_CUBE, &f, 0.f, -6.f, -10.f, 12.f, 4.f, 24.f, 0x8c1a14ff);
    for (int side = -1; side <= 1; side += 2)
    {
        /* Wings, their tips swept forward */
        K3_PartR(K3_CUBE, &f, side * 22.f, -2.f, -6.f, 0, (s16)(side * 0x1000), (s16)(side * 0x0300), 34.f, 2.5f, 16.f, 0xc8281eff);
        K3_PartR(K3_CUBE, &f, side * 22.f, -0.6f, -6.f, 0, (s16)(side * 0x1000), (s16)(side * 0x0300), 34.f, 1.f, 4.f, 0xf0e6ccff);
        /* Guns at the wing roots */
        K3_PartR(K3_CYL, &f, side * 12.f, -4.f, 14.f, 0x4000, 0, 0, 2.5f, 14.f, 2.5f, 0x404048ff);
        /* Tail fins, leaning out */
        K3_PartR(K3_CUBE, &f, side * 6.f, 8.f, -22.f, 0, 0, (s16)(side * -0x0800), 2.f, 14.f, 12.f, 0xc8281eff);
        /* Engines */
        K3_PartR(K3_CYL, &f, side * 7.f, -1.f, -27.f, 0x4000, 0, 0, 8.f, 8.f, 8.f, 0x58585eff);
    }
    flame = (sShip.spin & 0x2000) ? 0xffa030ff : 0xffd060ff;
    K3_Glow(1);
    for (int side = -1; side <= 1; side += 2)
        K3_Part(K3_BALL, &f, side * 7.f, -1.f, -32.f, 6.f, 6.f, 6.f, flame);
    K3_Glow(0);
}

static void Ship_DrawWorld(PlayState* play)
{
    Vec3f tail;
    Laser* l;
    int any;

    K3_Begin(play, 0);
    if (sShip.stage != SHIP_OFF)
        Ship_DrawShip(play);
    any = 0;
    K3_Glow(1);
    for (int i = 0; i < LASER_MAX; ++i)
    {
        l = &sShip.lasers[i];
        if (!l->life)
            continue;
        any = 1;
        tail.x = l->pos.x - l->vel.x * (LASER_LONG / LASER_SPEED);
        tail.y = l->pos.y - l->vel.y * (LASER_LONG / LASER_SPEED);
        tail.z = l->pos.z - l->vel.z * (LASER_LONG / LASER_SPEED);
        K3_Beam(&tail, &l->pos, 1.5f, 0xd0ffd0ff);
    }
    if (!any)
        return;
    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < LASER_MAX; ++i)
    {
        l = &sShip.lasers[i];
        if (!l->life)
            continue;
        tail.x = l->pos.x - l->vel.x * (LASER_LONG / LASER_SPEED);
        tail.y = l->pos.y - l->vel.y * (LASER_LONG / LASER_SPEED);
        tail.z = l->pos.z - l->vel.z * (LASER_LONG / LASER_SPEED);
        K3_Beam(&tail, &l->pos, 5.f, 0x30ff3070);
    }
}

static int Ship_On(void)
{
    if (sShip.stage != SHIP_OFF)
        return 1;
    for (int i = 0; i < LASER_MAX; ++i)
    {
        if (sShip.lasers[i].life)
            return 1;
    }
    return 0;
}

static void Ship_NewScene(void)
{
    sShip.stage = SHIP_OFF;
    for (int i = 0; i < LASER_MAX; ++i)
        sShip.lasers[i].life = 0;
}

#else
/*
 * Bees (Ocarina of Time): a swarm of our own
 */
#define BEE_COUNT       5
#define BEE_LIFE        (12 * FPS)
#define BEE_AWAY        (2 * FPS)       /* Flying off */
#define BEE_SPEED       7.f
#define BEE_PULL        1.1f
#define BEE_STING       16.f            /* From his chest */
#define BEE_BUZZ        10              /* Frames between buzzes */
#define SFX_BUZZ        0x3984          /* NA_SE_EN_PIHAT_SM_FLY */

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     phase;
    s16     yaw;
    u8      alive;
}
Bee;

static struct
{
    Bee     bees[BEE_COUNT];
    u16     left;
    u8      away;
    u8      buzz;
    s16     flap;
}
sBees;

static void Bee_Start(PlayState* play, Player* link)
{
    s16 angle;
    Bee* b;

    for (int i = 0; i < BEE_COUNT; ++i)
    {
        b = &sBees.bees[i];
        angle = (s16)(link->actor.shape.rot.y + i * (0x10000 / BEE_COUNT));
        b->pos = link->actor.world.pos;
        b->pos.x += Math_SinS(angle) * 140.f;
        b->pos.y += 60.f + Pack_RandF(0.f, 40.f);
        b->pos.z += Math_CosS(angle) * 140.f;
        b->vel.x = 0.f;
        b->vel.y = 0.f;
        b->vel.z = 0.f;
        b->phase = (s16)Pack_Rand(0x10000);
        b->yaw = angle + 0x8000;
        b->alive = 1;
    }
    sBees.left = BEE_LIFE;
    sBees.away = 0;
    sBees.buzz = 0;
}

static void Bee_Swat(PlayState* play, Bee* b)
{
    Vec3f vel;

    b->alive = 0;
    EnemyNativeFixedHitMark(play, HITMARK_WHITE, &b->pos);
    PlaySound(SFX_STRIKE);
    for (int k = 0; k < 3; ++k)
    {
        vel.x = Pack_RandF(-1.f, 1.f);
        vel.y = Pack_RandF(0.f, 1.f);
        vel.z = Pack_RandF(-1.f, 1.f);
        Pack_Particle(&b->pos, &vel, PART_SMOKE, 10, 0xe0e0e0c0);
    }
}

static void Bee_Update(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f chest;
    f32 len;
    f32 speed;
    int alive;
    Bee* b;

    if (!sBees.left && !sBees.away)
        return;
    if (!gChaosState.ctrl)
        return;
    sBees.flap += 0x3800;
    if (sBees.left && !--sBees.left)
        sBees.away = BEE_AWAY;
    else if (sBees.away && !--sBees.away)
    {
        for (int i = 0; i < BEE_COUNT; ++i)
            sBees.bees[i].alive = 0;
        return;
    }
    chest = link->actor.world.pos;
    chest.y += 32.f;
    alive = 0;
    for (int i = 0; i < BEE_COUNT; ++i)
    {
        b = &sBees.bees[i];
        if (!b->alive)
            continue;
        alive = 1;
        b->phase += 0x0900 + i * 0x0180;
        /* At his head and chest, weaving; off and up once their time is up */
        to = chest;
        if (sBees.away)
            to.y += 600.f;
        to.x += Math_SinS(b->phase) * 22.f;
        to.y += Math_SinS(b->phase * 2) * 12.f + 6.f;
        to.z += Math_CosS(b->phase) * 22.f;
        to.x -= b->pos.x;
        to.y -= b->pos.y;
        to.z -= b->pos.z;
        len = sqrtf(to.x * to.x + to.y * to.y + to.z * to.z);
        if (len > 1.f)
        {
            b->vel.x += to.x * BEE_PULL / len;
            b->vel.y += to.y * BEE_PULL / len;
            b->vel.z += to.z * BEE_PULL / len;
        }
        speed = sqrtf(b->vel.x * b->vel.x + b->vel.y * b->vel.y + b->vel.z * b->vel.z);
        if (speed > BEE_SPEED)
        {
            b->vel.x *= BEE_SPEED / speed;
            b->vel.y *= BEE_SPEED / speed;
            b->vel.z *= BEE_SPEED / speed;
        }
        b->pos.x += b->vel.x;
        b->pos.y += b->vel.y;
        b->pos.z += b->vel.z;
        if (b->vel.x != 0.f || b->vel.z != 0.f)
            b->yaw = Math_Atan2S(b->vel.z, b->vel.x);
        if (sBees.away)
            continue;
        /* Swatted by his sword, or hit by anything he shoots */
        if (Cross_Swung(link, &b->pos, 70.f, 90.f) || Cross_Shot(play, &b->pos, 30.f, 1))
        {
            Bee_Swat(play, b);
            continue;
        }
        /* A sting, then it backs off a little */
        if (Math_Vec3f_DistXYZ(&b->pos, &chest) < BEE_STING)
        {
            Dare_Hurt(play, link, QUARTER_HEART, 0);
            b->vel.x = -b->vel.x;
            b->vel.y = 2.f;
            b->vel.z = -b->vel.z;
        }
    }
    if (!alive)
    {
        sBees.left = 0;
        sBees.away = 0;
        return;
    }
    if (++sBees.buzz >= BEE_BUZZ)
    {
        sBees.buzz = 0;
        PlaySound(SFX_BUZZ);
    }
}

/* A bee: a striped yellow body, a black head, a stinger, wings that beat */
static void Bee_DrawWorld(PlayState* play)
{
    MtxF f;
    Bee* b;

    K3_Begin(play, 0);
    for (int i = 0; i < BEE_COUNT; ++i)
    {
        b = &sBees.bees[i];
        if (!b->alive)
            continue;
        K3_Frame(&f, &b->pos, 0, b->yaw, 0, 1.f);
        K3_Part(K3_BALL, &f, 0.f, 0.f, -3.f, 7.f, 7.f, 10.f, 0xf0c020ff);
        K3_PartR(K3_CYL, &f, 0.f, 0.f, -1.5f, 0x4000, 0, 0, 7.4f, 1.6f, 7.4f, 0x181008ff);
        K3_PartR(K3_CYL, &f, 0.f, 0.f, -5.f, 0x4000, 0, 0, 6.4f, 1.6f, 6.4f, 0x181008ff);
        K3_Part(K3_BALL, &f, 0.f, 0.5f, 4.f, 5.f, 5.f, 5.f, 0x281a0cff);
        K3_PartR(K3_CONE, &f, 0.f, 0.f, -9.f, -0x4000, 0, 0, 2.f, 4.f, 2.f, 0x181008ff);
        for (int side = -1; side <= 1; side += 2)
            K3_PartR(K3_BALL, &f, side * 4.f, 4.f, 0.5f, 0, 0, (s16)(side * (Math_SinS(sBees.flap + i * 0x1800) * 0x1800)), 8.f, 1.f, 4.f, 0xdce8f8ff);
    }
}

static int Bee_On(void)
{
    return sBees.left || sBees.away;
}

static void Bee_NewScene(void)
{
    sBees.left = 0;
    sBees.away = 0;
    for (int i = 0; i < BEE_COUNT; ++i)
        sBees.bees[i].alive = 0;
}
#endif

/*
 * The part's hooks
 */
static int Cross_CanPick(PlayState* play, int effect)
{
#if defined(GAME_MM)
    if (effect == CHAOS_ARWING)
        return Ship_Outdoors(play) && !Ship_On();
#else
    if (effect == CHAOS_BEES)
        return !Bee_On();
#endif
    return 1;
}

static int Cross_Fire(PlayState* play, Player* link, int effect)
{
#if defined(GAME_MM)
    if (effect == CHAOS_ARWING)
    {
        Ship_Start(play, link);
        return 1;
    }
#else
    if (effect == CHAOS_BEES)
    {
        Bee_Start(play, link);
        return 1;
    }
#endif
    return -1;
}

static void Cross_Update(PlayState* play, Player* link)
{
#if defined(GAME_MM)
    Ship_Update(play, link);
#else
    Bee_Update(play, link);
#endif
}

static void Cross_NewScene(void)
{
#if defined(GAME_MM)
    Ship_NewScene();
#else
    Bee_NewScene();
#endif
}

static int Cross_On(void)
{
#if defined(GAME_MM)
    return Ship_On();
#else
    return Bee_On();
#endif
}

static void Cross_DrawWorld(PlayState* play)
{
#if defined(GAME_MM)
    Ship_DrawWorld(play);
#else
    Bee_DrawWorld(play);
#endif
}

const DarePart kDareCrossover = {
    Cross_CanPick,
    NULL,
    NULL,
    Cross_Fire,
    Cross_Update,
    Cross_NewScene,
    NULL,
    NULL,
    NULL,
    Cross_On,
    NULL,
    Cross_On,
    NULL,
    Cross_DrawWorld,
};
