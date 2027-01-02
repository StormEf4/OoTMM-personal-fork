/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): the dares.
 * Mirror Damage, Exploding Doors, Laser Grid, Back to Square One, Vampire,
 * No Pause, Cursed Blade, Overheat and Ankle Weights.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/brawl_local.h"

#define DOOR_WAIT       (3 * FPS)       /* The same door does not blow up twice in a row */
#define LASER_REACH     180.f           /* Half a beam's length */
#define LASER_SWEEP     240.f           /* How far a beam sweeps from the middle */
#define LASER_RECENTER  600.f
#define LASER_TOUCH     12.f
#define LASER_HEIGHT    25.f
#define LASER_WAIT      (3 * FPS / 2)
#define VAMPIRE_BURN    (3 * FPS)
#define VAMPIRE_HEAL    (4 * FPS)
#define HEAT_SWING      20
#define HEAT_MAX        100
#define HEAT_LOCK       (5 * FPS)
#define TRIP_WAIT       FPS
#define CHAIN           24.f            /* Ankle Weights: from a foot to its ball */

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
    u8      ballsSet;
    s16     ballRoll;
    Vec3f   balls[2];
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
    Pack_Quake(play, 5, 10);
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

/* The two beams in 3D: a thin bright core, a red glow around it, and an
 * emitter box at each end */
static void Dares_DrawLaser(PlayState* play)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    K3_Begin(play, 0);
    for (int beam = 0; beam < 2; ++beam)
    {
        Dares_LaserEnds(play, beam, &a, &b);
        K3_Frame(&f, &a, 0, Math_Vec3f_Yaw(&a, &b), 0, 1.f);
        K3_Model(K3M_EMITTER, &f, 0);
        K3_Frame(&f, &b, 0, Math_Vec3f_Yaw(&b, &a), 0, 1.f);
        K3_Model(K3M_EMITTER, &f, 0);
    }
    K3_Begin(play, 1);
    for (int beam = 0; beam < 2; ++beam)
    {
        Dares_LaserEnds(play, beam, &a, &b);
        K3_Ray(&a, &b, 15.f, (sDares.laserTime & 2) ? 0xff202070 : 0xff202050);
        K3_Ray(&a, &b, 6.f, 0xff3828ff);
        K3_Halo(&a, 26.f, 0xff3020a0);
        K3_Halo(&b, 26.f, 0xff3020a0);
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
    const char* word;
    f32 x;
    f32 y;
    f32 r;

    x = 292;
    y = 114;
    if (sDares.burning)
    {
        /* A blazing sun, its rays turning; the edges of the screen on fire */
        Art_Vignette(dl, 0.25f, 0xff600000 | (int)(120 + 60 * Math_SinS((s16)(gChaosState.ticks * 0x1000))));
        Art_Glow(dl, x, y, 34, 0xffa020c0);
        for (int i = 0; i < 12; ++i)
        {
            s16 a = (s16)(i * 0x1555 + gChaosState.ticks * 0x180);

            /* Long and short rays, tapering */
            r = (i & 1) ? 15.f : 20.f;
            Art_Line(dl, x + Math_SinS(a) * 10.f, y + Math_CosS(a) * 10.f, x + Math_SinS(a) * (r - 4.f), y + Math_CosS(a) * (r - 4.f), 4.f, 0xff9018ff);
            Art_Line(dl, x + Math_SinS(a) * (r - 4.f), y + Math_CosS(a) * (r - 4.f), x + Math_SinS(a) * r, y + Math_CosS(a) * r, 1.8f, 0xffc030ff);
        }
        Art_Badge(dl, ART_BALL, x, y, 12, 0xffb020ff);
        Art_Flow(dl, ART_CELLS, x - 7, y - 7, x + 7, y + 7, gChaosState.ticks * 0.1f, 0.f, 0.8f, 0xffff9060);
        Art_Glow(dl, x, y, 11, 0xffffa0c0);
        word = "BURN";
    }
    else
    {
        /* A crescent moon, stars by it */
        Art_Glow(dl, x, y, 26, 0x80a0ff80);
        Art_Circle(dl, x, y, 13.5f, 0x080c28ff);
        Art_Badge(dl, ART_BALL, x, y, 12.5f, 0xfff0c0ff);
        Art_Circle(dl, x - 7, y + 4, 1.6f, 0xd0b88890);
        Art_Circle(dl, x - 3, y + 8, 1.2f, 0xd0b88890);
        Art_Circle(dl, x + 5, y - 3, 10.2f, 0x101840ff);
        Art_Icon(dl, ART_SPARK, x + 7, y - 4, 4.f + Math_SinS((s16)(gChaosState.ticks * 0x600)), 0xffffffff);
        Art_Icon(dl, ART_SPARK, x + 3, y + 3, 3, 0xc0d0ffff);
        word = "SAFE";
    }
    Art_Text(dl, x - Art_TextWidth(word, 14.f) * 0.5f, y + 15, word, sDares.burning ? ((gChaosState.ticks & 8) ? 0xff5030ff : 0xffe060ff) : 0xc0d0ffff, 14.f, ART_TITLE);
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
            Pack_Release(input, B_BUTTON);
        }
        if (!(sDares.lockLeft & 3))
        {
            pos = link->bodyPartsPos[BP_L_HAND];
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
    char buf[4];
    f32 k;
    u32 color;
    int blink;

    k = sDares.heat / HEAT_MAX;
    blink = (gChaosState.ticks & 4) != 0;
    if (sDares.lockLeft)
        color = blink ? 0xff3020ff : 0xffa020ff;
    else
        color = k > 0.7f ? 0xff6020ff : 0xffc040ff;
    if (sDares.lockLeft)
        Art_Vignette(dl, 0.15f, 0xff200000 | (blink ? 0xa0 : 0x60));
    /* Between his magic and the buttons, out of the way */
    Art_Board(dl, ART_STEEL, 82, 27, 157, 46, 0x585058f4, 0x1c181cf4, sDares.lockLeft ? color : 0xc8c0c8ff);
    Art_Glow(dl, 92, 36.5f, 8.f + 7.f * k, (color & 0xffffff00) | 0x80);
    Art_Icon(dl, ART_FLAME, 92, 35.5f, 5.f + 3.5f * k, color);
    Art_Bar(dl, 101, 33, sDares.lockLeft ? 138 : 151, 40, k, color);
    if (sDares.lockLeft)
    {
        Pack_Number(buf, (sDares.lockLeft + FPS - 1) / FPS);
        Art_Text(dl, 143, 28, buf, 0xff6050ff, 15.f, ART_OUTLINE);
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
        sDares.ballsSet = 0;
        break;
    }
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_CURSED_BLADE, SIGN_GLOW, 50, { 0 }, 0x180028ff, 0xb050ffa0 },
    { CHAOS_CURSED_BLADE, SIGN_AIR + ART_TEXTURES + ART_SKULL, 4, { 0, 4, 0 }, 0, 0xc080ffc0 },
    { CHAOS_MIRROR_DAMAGE, SIGN_ENEMIES | SIGN_GLOW, 0, { 0 }, 0x101820ff, 0xd8e8ff90 },
    { CHAOS_SQUARE_ONE, SIGN_POOL, 36, { 0 }, 0x303858ff, 0xa8b8ff90 },
    { CHAOS_EXPLODING_DOORS, SIGN_AIR + ART_FLAME, 4, { 0, 7, 0 }, 0, 0xff9030d0 },
};

static void Dares_Update(PlayState* play, Player* link)
{
    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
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
    if (Pack_Running(CHAOS_VAMPIRE))
        Dares_DrawVampire(play, dl);
    if (Pack_Running(CHAOS_OVERHEAT))
        Dares_DrawOverheat(play, dl);
}

/*
 * Ankle Weights: an iron ball on a chain at each foot, dragged along: each
 * follows its foot no closer than the chain is long
 */
static void Dares_Chains(PlayState* play)
{
    static const u8 kFeet[2] = { BP_L_FOOT, BP_R_FOOT };
    Player* link;
    Vec3f foot;
    Vec3f pos;
    Vec3f probe;
    Vec3f* ball;
    MtxF f;
    f32 d;
    f32 floor;
    s16 yaw;

    link = GET_PLAYER(play);
    if (!link->actor.draw || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    K3_Begin(play, 0);
    for (int i = 0; i < 2; ++i)
    {
        foot = link->bodyPartsPos[kFeet[i]];
        ball = &sDares.balls[i];
        d = Math_Vec3f_DistXZ(ball, &foot);
        if (d > 120.f || !sDares.ballsSet)
        {
            /* Just put on, or he was moved far: behind him, one to each side */
            yaw = link->actor.shape.rot.y + 0x8000 + (i ? 0x1c00 : -0x1c00);
            ball->x = foot.x + CHAIN * Math_SinS(yaw);
            ball->z = foot.z + CHAIN * Math_CosS(yaw);
            ball->y = foot.y;
            d = CHAIN;
        }
        if (d > CHAIN)
        {
            ball->x = foot.x + (ball->x - foot.x) * CHAIN / d;
            ball->z = foot.z + (ball->z - foot.z) * CHAIN / d;
            sDares.ballRoll += (s16)((d - CHAIN) * 0x300);
        }
        /* On the ground, or hanging from his foot */
        probe = *ball;
        probe.y = foot.y + 30.f;
        floor = Pack_Floor(play, &probe) + 6.5f;
        if (floor < foot.y - CHAIN)
            floor = foot.y - CHAIN;
        ball->y += (floor - ball->y) * 0.6f;
        yaw = Math_Vec3f_Yaw(&foot, ball);
        /* Its ring toward his foot; it rocks as it is dragged */
        K3_Frame(&f, ball, 0, yaw, 0, 1.f);
        K3_ModelR(K3M_IRON_BALL, &f, 0.f, 0.f, 0.f, -0x4000, 0, (s16)(Math_SinS(sDares.ballRoll) * 0x700), 1.f, 1.f, 1.f, 0);
        for (int k = 1; k <= 5; ++k)
        {
            /* Links, turned one way then the other */
            pos.x = foot.x + (ball->x - foot.x) * k / 6.5f;
            pos.y = foot.y + (ball->y - foot.y) * k / 6.5f - 2.f + ((k - 3) * (k - 3)) * 0.4f;
            pos.z = foot.z + (ball->z - foot.z) * k / 6.5f;
            K3_Frame(&f, &pos, 0, yaw, (s16)((k & 1) ? 0x4000 : 0), 1.f);
            K3_Model(K3M_CHAIN_LINK, &f, 0);
        }
        K3_Frame(&f, &foot, 0, link->actor.shape.rot.y, 0, 1.f);
        K3_ModelR(K3M_SHACKLE, &f, 0.f, 3.f, 0.f, 0, 0, 0, 0.9f, 0.9f, 0.9f, 0);
    }
    sDares.ballsSet = 1;
}

static int Dares_WantsLink(void)
{
    return Pack_Running(CHAOS_LASER_GRID) || Pack_Running(CHAOS_ANKLE_WEIGHTS);
}

static void Dares_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_ANKLE_WEIGHTS))
        Dares_Chains(play);
    if (Pack_Running(CHAOS_LASER_GRID) && sDares.center.x < 1e8f)
        Dares_DrawLaser(play);
}

const ChaosPart kBrawlDares = {
    .canPick   = Dares_CanPick,
    .start     = Dares_Start,
    .update    = Dares_Update,
    .newScene  = Dares_NewScene,
    .drawHud   = Dares_DrawHud,
    .wantsLink = Dares_WantsLink,
    .drawWorld = Dares_DrawWorld,
};
