/*
 * Fork: Chaos Mode's effect pack "Brawl" (see brawl_local.h): the dares.
 * Mirror Damage, Exploding Doors, Laser Grid, Back to Square One, Vampire,
 * No Pause, Cursed Blade, Overheat and Ankle Weights.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"

#define DOOR_WAIT       (3 * FPS)       /* The same door does not blow up twice in a row */
#define LASER_REACH     180.f           /* Half a beam's length */
#define LASER_SWEEP     240.f           /* How far a beam sweeps from the middle */
#define LASER_RECENTER  600.f
#define LASER_TOUCH     12.f
#define LASER_HEIGHT    25.f
#define LASER_WAIT      (3 * FPS / 2)
#define LASER_PIECES    8
#define VAMPIRE_BURN    (3 * FPS)
#define VAMPIRE_HEAL    (4 * FPS)
#define HEAT_SWING      20
#define HEAT_MAX        100
#define HEAT_LOCK       (5 * FPS)
#define TRIP_WAIT       FPS

static struct
{
    /* Exploding Doors */
    Actor*  door;
    u8      doorWait;
    /* Laser Grid */
    Vec3f   center;
    u16     laserTime;
    u8      laserWait;
    /* Back to Square One */
    u8      voided;
    /* Vampire */
    u8      vampireTime;
    u8      burning;
    /* Overheat */
    f32     heat;
    u8      lockLeft;
    /* Ankle Weights */
    u8      tripWait;
}
sDares;

static Input* Dares_Input(PlayState* play)
{
    return &play->state.input[0];
}

/* Health taken by a dare: never his last quarter heart, and no knockback */
static void Dares_Drain(s16 amount)
{
    s16 health;
    s16 floor;

    health = gSave.info.playerData.health;
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= amount;
    if (health < floor)
        health = floor;
    Pack_SetHealth(health);
}

static int Dares_Outdoors(PlayState* play)
{
    return play->skyboxId != 0 && !play->envCtx.skyboxDisabled;
}

/*
 * Mirror Damage: what he deals, he takes
 */
static void Dares_Mirror(PlayState* play, Player* link)
{
    int damage;

    damage = 0;
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        damage += gPackEv.hitDamage[i] * QUARTER_HEART;
    if (!damage)
        return;
    Dares_Drain((s16)damage);
    Pack_Voice(link, VOICE_DAMAGE);
    Brawl_HitMark(play, HITMARK_WHITE, &link->bodyPartsPos[BP_WAIST]);
}

/*
 * Exploding Doors: the door he opens blows up in his face (once per door:
 * after it he can go through)
 */
static void Dares_Doors(PlayState* play, Player* link)
{
    Input* input;
    Actor* door;
    Vec3f pos;
    int opening;

    if (sDares.doorWait)
    {
        sDares.doorWait--;
        if (!sDares.doorWait)
            sDares.door = NULL;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    door = link->doorActor;
    if (link->doorType <= 0 || !door || door == sDares.door)
        return;
    input = Dares_Input(play);
    /* A handle door opens with A; a sliding one may open as he walks into it */
    opening = (input->press.button & A_BUTTON) || (link->doorType >= 2 && LINK_SPEED(link) > 2.f);
    if (!opening)
        return;
    input->press.button &= ~A_BUTTON;
    sDares.door = door;
    sDares.doorWait = DOOR_WAIT;
    pos = door->world.pos;
    pos.y += 50.f;
    Pack_Blast(play, &pos);
    Brawl_Quake(play, 5, 10);
    Pack_Hurt(play, link, ONE_HEART, 0);
    ChaosLink_Fling(Math_Vec3f_Yaw(&door->world.pos, &link->actor.world.pos), 9.f, 8);
}

/*
 * Laser Grid: two red beams sweep across the area
 */
static void Dares_LaserEnds(PlayState* play, int beam, Vec3f* a, Vec3f* b)
{
    f32 t;
    f32 off;
    f32 y;

    t = (f32)sDares.laserTime;
    y = sDares.center.y;
    if (beam == 0)
    {
        /* Along x, sweeping along z */
        off = Math_SinS((s16)(t * 0x180)) * LASER_SWEEP;
        a->x = sDares.center.x - LASER_REACH;
        b->x = sDares.center.x + LASER_REACH;
        a->z = b->z = sDares.center.z + off;
    }
    else
    {
        /* Along z, sweeping along x, a little slower */
        off = Math_CosS((s16)(t * 0x110)) * LASER_SWEEP;
        a->z = sDares.center.z - LASER_REACH;
        b->z = sDares.center.z + LASER_REACH;
        a->x = b->x = sDares.center.x + off;
    }
    a->y = b->y = y;
}

/* How far p is from the segment a-b, on the ground */
static f32 Dares_SegmentDist(const Vec3f* p, const Vec3f* a, const Vec3f* b)
{
    f32 dx;
    f32 dz;
    f32 len;
    f32 t;
    f32 x;
    f32 z;

    dx = b->x - a->x;
    dz = b->z - a->z;
    len = dx * dx + dz * dz;
    t = (len > 0.f) ? ((p->x - a->x) * dx + (p->z - a->z) * dz) / len : 0.f;
    if (t < 0.f)
        t = 0.f;
    if (t > 1.f)
        t = 1.f;
    x = a->x + dx * t - p->x;
    z = a->z + dz * t - p->z;
    return sqrtf(x * x + z * z);
}

static void Dares_LaserStart(Player* link)
{
    sDares.center = link->actor.world.pos;
    sDares.center.y = link->actor.floorHeight + LASER_HEIGHT;
    sDares.laserTime = 0;
    sDares.laserWait = 0;
}

static void Dares_Laser(PlayState* play, Player* link)
{
    Vec3f a;
    Vec3f b;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    sDares.laserTime++;
    if (sDares.laserWait)
        sDares.laserWait--;
    /* The grid follows him: across the room, and up and down the floors */
    if (Math_Vec3f_DistXZ(&sDares.center, &link->actor.world.pos) > LASER_RECENTER)
        Dares_LaserStart(link);
    y = link->actor.floorHeight + LASER_HEIGHT;
    if (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND)
        Math_StepToF(&sDares.center.y, y, 6.f);
    if (sDares.laserWait || !Pack_Free(link))
        return;
    /* Touching it: in reach on the ground, and not above it */
    if (link->actor.world.pos.y > sDares.center.y || link->actor.world.pos.y + 50.f < sDares.center.y)
        return;
    for (int beam = 0; beam < 2; ++beam)
    {
        Dares_LaserEnds(play, beam, &a, &b);
        if (Dares_SegmentDist(&link->actor.world.pos, &a, &b) > LASER_TOUCH)
            continue;
        sDares.laserWait = LASER_WAIT;
        PlaySound(NA_SE_EV_LIGHTNING);
        Pack_Hurt(play, link, HALF_HEART, 1);
        ChaosLink_Fling(link->actor.shape.rot.y + 0x8000, 8.f, 6);
        break;
    }
}

static void Dares_DrawLaser(PlayState* play, Gfx** dl)
{
    Vec3f a;
    Vec3f b;
    Vec3f p;
    f32 x;
    f32 y;
    f32 w;
    f32 lastX;
    f32 lastY;
    int last;
    u32 glow;

    glow = (sDares.laserTime & 2) ? 0xff404070 : 0xff404050;
    for (int beam = 0; beam < 2; ++beam)
    {
        Dares_LaserEnds(play, beam, &a, &b);
        /* In pieces: a beam half behind the camera is still drawn where it shows */
        last = 0;
        lastX = lastY = 0.f;
        for (int i = 0; i <= LASER_PIECES; ++i)
        {
            p.x = a.x + (b.x - a.x) * i / LASER_PIECES;
            p.y = a.y;
            p.z = a.z + (b.z - a.z) * i / LASER_PIECES;
            if (!Pack_Project(play, &p, &x, &y, &w) || w < 10.f)
            {
                last = 0;
                continue;
            }
            if (last)
            {
                Brawl_Line(dl, (int)lastX, (int)lastY, (int)x, (int)y, 5, glow);
                Brawl_Line(dl, (int)lastX, (int)lastY, (int)x, (int)y, 2, 0xff2020ff);
            }
            /* The emitters at the ends */
            if (i == 0 || i == LASER_PIECES)
                Pack_Circle(dl, (int)x, (int)y, 3, 0x802020ff);
            last = 1;
            lastX = x;
            lastY = y;
        }
    }
}

/*
 * Back to Square One: any hit sends him back to where he came into the area
 */
static void Dares_SquareOne(PlayState* play, Player* link)
{
    if (sDares.voided || !Brawl_HurtTaken())
        return;
    if (gSave.info.playerData.health <= 0)
        return;
    sDares.voided = 1;
    Brawl_Banner("BACK TO SQUARE ONE", 0xff8080ff, 2 * FPS);
    PlaySound(NA_SE_SY_ERROR);
    Brawl_VoidOut(play);
}

/*
 * Vampire: daylight burns, the dark heals
 */
static void Dares_Vampire(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;

    if (!gChaosState.ctrl)
        return;
    sDares.burning = Dares_Outdoors(play) && !gSave.isNight;
    sDares.vampireTime++;
    if (sDares.burning)
    {
        /* Smoke off him all the time */
        if (!(sDares.vampireTime & 3))
        {
            pos = link->bodyPartsPos[Pack_Rand(2) ? BP_HEAD : BP_WAIST];
            vel.x = Pack_RandF(-0.6f, 0.6f);
            vel.y = Pack_RandF(1.f, 2.f);
            vel.z = Pack_RandF(-0.6f, 0.6f);
            Pack_Particle(&pos, &vel, PART_SMOKE, 20, 0x606060c0);
        }
        if (sDares.vampireTime >= VAMPIRE_BURN)
        {
            sDares.vampireTime = 0;
            if (gSave.info.playerData.health > QUARTER_HEART)
            {
                Dares_Drain(QUARTER_HEART);
                PlaySound(SFX_IGNITE);
                Pack_Voice(link, VOICE_DAMAGE);
            }
        }
    }
    else if (sDares.vampireTime >= VAMPIRE_HEAL)
    {
        sDares.vampireTime = 0;
        Pack_Heal(QUARTER_HEART);
    }
}

static void Dares_DrawVampire(PlayState* play, Gfx** dl)
{
    int x;
    int y;

    x = 300;
    y = 60;
    if (sDares.burning)
    {
        /* A sun, and a warning */
        Pack_Circle(dl, x, y, 9, 0xffd040ff);
        Pack_Ring(dl, x, y, 12, 2, (gChaosState.ticks & 4) ? 0xff8000ff : 0xffd040ff);
        Pack_TextCentered(dl, x - 4, y + 15, "BURN", (gChaosState.ticks & 8) ? 0xff4040ff : 0xffa0a0ff);
    }
    else
    {
        /* A moon */
        Pack_Circle(dl, x, y, 9, 0xe0e0ffff);
        Pack_Circle(dl, x + 5, y - 3, 7, 0x202048ff);
        Pack_TextCentered(dl, x - 4, y + 15, "SAFE", 0xc0c0ffff);
    }
}

/*
 * No Pause
 */
static void Dares_NoPause(PlayState* play, Player* link)
{
    Input* input;

    if (play->pauseCtx.state)
        return;
    input = Dares_Input(play);
    if (input->press.button & START_BUTTON)
        PlaySound(NA_SE_SY_ERROR);
    input->press.button &= ~START_BUTTON;
    input->cur.button &= ~START_BUTTON;
}

/*
 * Cursed Blade: each swing costs, each hit heals
 */
static void Dares_Cursed(PlayState* play, Player* link)
{
    int heals;

    if (!gChaosState.ctrl)
        return;
    if (gPackEv.swung && gSave.info.playerData.health > QUARTER_HEART)
    {
        Dares_Drain(QUARTER_HEART);
        PlaySound(SFX_LAUGH);
    }
    heals = 0;
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        if (gPackEv.swordHit[i])
            heals++;
    }
    if (heals)
        Pack_Heal(HALF_HEART * heals);
}

/*
 * Overheat: every swing heats the sword up; too hot, it locks
 */
static void Dares_Overheat(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    Vec3f vel;

    if (sDares.lockLeft)
    {
        sDares.lockLeft--;
        if (Brawl_SwordOnB())
        {
            input = Dares_Input(play);
            if (input->press.button & B_BUTTON)
                PlaySound(NA_SE_SY_ERROR);
            Brawl_Release(input, B_BUTTON);
        }
        if (!(sDares.lockLeft & 3))
        {
            pos = link->bodyPartsPos[BP_R_HAND];
            vel.x = 0.f;
            vel.y = 1.5f;
            vel.z = 0.f;
            Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0x808080c0);
        }
        if (!sDares.lockLeft)
            sDares.heat = 0.f;
        return;
    }
    if (gChaosState.ctrl && gPackEv.swung)
        sDares.heat += HEAT_SWING;
    if (sDares.heat >= HEAT_MAX)
    {
        sDares.heat = HEAT_MAX;
        sDares.lockLeft = HEAT_LOCK;
        PlaySound(SFX_IGNITE);
        Brawl_Banner("OVERHEATED!", 0xff6020ff, FPS);
        return;
    }
    sDares.heat -= 0.5f;
    if (sDares.heat < 0.f)
        sDares.heat = 0.f;
}

static void Dares_DrawOverheat(PlayState* play, Gfx** dl)
{
    int x0;
    int y0;
    int w;
    u32 color;
    char buf[4];

    x0 = 26;
    y0 = 58;
    w = (int)(sDares.heat * 80.f / HEAT_MAX);
    if (sDares.lockLeft)
        color = (gChaosState.ticks & 4) ? 0xff2020ff : 0xffa020ff;
    else if (sDares.heat > 70.f)
        color = 0xff6020ff;
    else
        color = 0xffc040ff;
    Pack_Text(dl, x0 - 22, y0 - 1, "HEAT", 0xffffffff);
    Pack_Box(dl, x0 + 8, y0, x0 + 90, y0 + 7, 0x000000a0, 0xffffffff);
    if (w > 0)
        Pack_Rect(dl, x0 + 9, y0 + 1, x0 + 9 + w, y0 + 6, color);
    if (sDares.lockLeft)
    {
        Brawl_Number(buf, (sDares.lockLeft + FPS - 1) / FPS);
        Pack_Text(dl, x0 + 94, y0 - 1, buf, 0xff4040ff);
    }
}

/*
 * Ankle Weights: no rolling, no jumping
 */
static void Dares_Ankles(PlayState* play, Player* link)
{
    if (sDares.tripWait)
    {
        sDares.tripWait--;
        return;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    if (!gPackEv.rolled && !gPackEv.jumped)
        return;
    sDares.tripWait = TRIP_WAIT;
    PlaySound(SFX_THUD);
    Pack_Trip(play, link);
}

/*
 * The hooks
 */
static int Dares_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CURSED_BLADE:
    case CHAOS_OVERHEAT:
        return Brawl_SwordOnB();
    case CHAOS_VAMPIRE:
        /* Only where it can burn or heal for a while: not with full health in the dark */
        return Dares_Outdoors(play) || gSave.info.playerData.health < gSave.info.playerData.healthCapacity;
    }
    return 1;
}

static void Dares_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_EXPLODING_DOORS:
        sDares.door = NULL;
        sDares.doorWait = 0;
        break;
    case CHAOS_LASER_GRID:
        if (link)
            Dares_LaserStart(link);
        break;
    case CHAOS_SQUARE_ONE:
        sDares.voided = 0;
        break;
    case CHAOS_VAMPIRE:
        sDares.vampireTime = 0;
        sDares.burning = 0;
        break;
    case CHAOS_OVERHEAT:
        sDares.heat = 0.f;
        sDares.lockLeft = 0;
        break;
    case CHAOS_ANKLE_WEIGHTS:
        sDares.tripWait = 0;
        break;
    }
}

static void Dares_Update(PlayState* play, Player* link)
{
    if (!link)
        return;
    if (Pack_Running(CHAOS_MIRROR_DAMAGE) && gChaosState.ctrl)
        Dares_Mirror(play, link);
    if (Pack_Running(CHAOS_EXPLODING_DOORS))
        Dares_Doors(play, link);
    if (Pack_Running(CHAOS_LASER_GRID))
        Dares_Laser(play, link);
    if (Pack_Running(CHAOS_SQUARE_ONE))
        Dares_SquareOne(play, link);
    if (Pack_Running(CHAOS_VAMPIRE))
        Dares_Vampire(play, link);
    if (Pack_Running(CHAOS_NO_PAUSE))
        Dares_NoPause(play, link);
    if (Pack_Running(CHAOS_CURSED_BLADE))
        Dares_Cursed(play, link);
    if (Pack_Running(CHAOS_OVERHEAT))
        Dares_Overheat(play, link);
    if (Pack_Running(CHAOS_ANKLE_WEIGHTS))
        Dares_Ankles(play, link);
}

static void Dares_NewScene(void)
{
    sDares.door = NULL;
    sDares.doorWait = 0;
    sDares.voided = 0;
    sDares.laserWait = 0;
    /* The grid starts again where he comes in */
    sDares.center.x = sDares.center.z = 1e9f;
}

static void Dares_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_LASER_GRID) && sDares.center.x < 1e8f)
        Dares_DrawLaser(play, dl);
    if (Pack_Running(CHAOS_VAMPIRE))
        Dares_DrawVampire(play, dl);
    if (Pack_Running(CHAOS_OVERHEAT))
        Dares_DrawOverheat(play, dl);
}

const BrawlPart kBrawlDares = {
    Dares_CanPick,
    Dares_Start,
    NULL,
    Dares_Update,
    Dares_NewScene,
    NULL,
    Dares_DrawHud,
    NULL,
    NULL,
    NULL,
};
