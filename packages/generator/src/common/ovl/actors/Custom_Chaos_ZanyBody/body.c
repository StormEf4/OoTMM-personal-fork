/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): what
 * becomes of Link's body. Slinky Link, Leaky Balloon, Toy Brick Link, Snail
 * Shell, Skeleton Link, Glass Link, Boneless and Runaway Legs.
 *
 * His own model comes apart cleanly at the waist only: LIMB_TORSO and what
 * hangs from LIMB_UPPER share no corner with the skirt and the legs (the other
 * limbs do with the one they hang from). Three of these are dolls: none of his
 * model, but one of this pack's for each limb, where the game has that limb.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define RINGS           15              /* Slinky Link */
#define SLINKY_REACH    52.f            /* How far his legs get before the rest follows */
#define TUMBLE_MOST     (5 * FPS)
#define WHIZZ_FRAMES    (4 * FPS)       /* Leaky Balloon: how long the air lasts, */
#define EMPTY_FRAMES    (FPS + 10)      /* flat, and blown up again */
#define BLOW_FRAMES     (2 * FPS)
#define BRICKS          12              /* Toy Brick Link: loose ones on the ground */
#define BRICK_LIFE      (14 * FPS)
#define FLOP_EVERY      (10 * FPS)      /* Boneless */
#define FLOP_FRAMES     (3 * FPS)
#define LEGS_TOGETHER   (4 * FPS)       /* Runaway Legs: how long he keeps them */
#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif
#define HIPS            (GROWN ? 3560.f : 2300.f)       /* How high they are when he stands */
#define THICK           (GROWN ? 1.45f : 1.f)           /* His limbs, next to the child's */
#define SFX_TWANG       NA_SE_EV_KAKASHI_SWING

/* A doll's parts: a limb, and the one at its other end */
enum { PART_HEAD, PART_CHEST, PART_HIPS, PART_LIMBS, DOLL_PARTS = PART_LIMBS + 12 };

typedef struct
{
    u8  limb;
    u8  to;
}
DollPart;

static const DollPart kDoll[DOLL_PARTS] = {
    { LIMB_HEAD, 0 }, { LIMB_UPPER, LIMB_HEAD }, { LIMB_WAIST, LIMB_LOWER },
    { LIMB_L_THIGH, LIMB_L_SHIN }, { LIMB_L_SHIN, LIMB_L_FOOT }, { LIMB_L_FOOT, 0 },
    { LIMB_R_THIGH, LIMB_R_SHIN }, { LIMB_R_SHIN, LIMB_R_FOOT }, { LIMB_R_FOOT, 0 },
    { LIMB_L_SHOULDER, LIMB_L_FOREARM }, { LIMB_L_FOREARM, LIMB_L_HAND }, { LIMB_L_HAND, 0 },
    { LIMB_R_SHOULDER, LIMB_R_FOREARM }, { LIMB_R_FOREARM, LIMB_R_HAND }, { LIMB_R_HAND, 0 },
};

/* A part that flew off */
typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    Vec3s   rot;
    Vec3s   spin;
}
Loose;

typedef struct
{
    Vec3f   pos;
    f32     fall;
    s16     yaw;
    u16     left;           /* 0: free */
    u8      color;
}
Brick;

static struct
{
    u16         frames;
    WildLimbs   limbs;
    /* Slinky Link: where his top half is, from where it belongs */
    Vec3f       top;
    Vec3f       topV;
    Vec3f       last;           /* Where he was last frame */
    u8          lastSet;
    u8          snap;
    u8          tumble;
    u8          tumbleWait;
    s16         roll;
    Vec3f       hips;           /* The coil's two ends, as drawn */
    Vec3f       chest;
    u8          coilSet;
    /* Leaky Balloon */
    u8          whizz;
    u8          empty;
    u8          blow;
    s16         airYaw;
    s16         airTurn;
    s16         airSpin;
    f32         airUp;
    /* The dolls */
    MtxF        limb[LIMB_MAX]; /* Where the game has each limb */
    f32         len[DOLL_PARTS];
    u8          dollSet;
    u8          held;           /* A sword in his hand */
    u8          apart;          /* Frames until his parts are back together, */
    u8          apartAll;       /* of this many */
    Loose       loose[DOLL_PARTS];
    Brick       bricks[BRICKS];
    u8          brickNext;
    u8          brickHurt;
    u8          cracks;
    s16         crackTurn[3];
    /* Snail Shell */
    u8          inside;
    f32         shellIn;        /* 0 out, 1 in */
    s16         shellRoll;
    WildGlide   slide;
    /* Boneless */
    u16         flopWait;
    u8          flop;
    f32         limp;           /* 0 upright, 1 on the ground */
    /* Runaway Legs */
    u8          legsAway;
    u8          legsSet;
    u16         legsWait;
    ZanyWalker  legs;
    s16         legsTurn;
}
sBody;

static int Body_On(int effect)
{
    return Pack_Running(effect);
}

static int Body_Doll(void)
{
    return Body_On(CHAOS_TOY_BRICK_LINK) || Body_On(CHAOS_SKELETON_LINK) || Body_On(CHAOS_GLASS_LINK);
}

/* How steep the ground is here (0: flat), and which way it goes down */
static f32 Body_Slope(Player* link, s16* yaw)
{
    CollisionPoly* poly;
    f32 ny;

    poly = link->actor.floorPoly;
    if (!poly || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        return 0.f;
    ny = poly->normal.y * (1.f / 32767.f);
    if (ny > 0.985f || ny < 0.4f)
        return 0.f;
    *yaw = Wild_Way(poly->normal.x, poly->normal.z);
    return 1.f - ny;
}

/* On his belly, his feet behind him: from linkMatrix */
static void Body_Prone(f32 much, f32 high)
{
    Matrix_Translate(0.f, high * THICK * much, -HIPS * much, MTXMODE_APPLY);
    Matrix_RotateXS((s16)(0x4000 * much), MTXMODE_APPLY);
}

/* His top half moved this far from where it belongs: in the limb hook, at LIMB_UPPER */
static void Body_MoveTop(const Vec3f* by)
{
    MtxF m;

    Matrix_Get(&m);
    m.xw += by->x;
    m.yw += by->y;
    m.zw += by->z;
    Matrix_Put(&m);
}

/*
 * Slinky Link
 */
static void Body_Slinky(PlayState* play, Player* link)
{
    const Vec3f* at;
    f32 d;
    f32 k;
    s16 yaw;

    at = &link->actor.world.pos;
    if (!sBody.lastSet || Wild_Dist(at, &sBody.last) > 120.f)
    {
        sBody.top.x = sBody.top.y = sBody.top.z = 0.f;
        sBody.topV = sBody.top;
        sBody.lastSet = 1;
        sBody.last = *at;
    }
    if (sBody.tumbleWait)
        sBody.tumbleWait--;
    /* The top half stays where it was, until the coil is long enough */
    sBody.top.x -= at->x - sBody.last.x;
    sBody.top.y -= (at->y - sBody.last.y) * 0.7f;
    sBody.top.z -= at->z - sBody.last.z;
    sBody.last = *at;
    d = sqrtf(sBody.top.x * sBody.top.x + sBody.top.z * sBody.top.z);
    if (!sBody.snap && (d > SLINKY_REACH || (d > 6.f && LINK_SPEED(link) < 1.f)))
    {
        sBody.snap = 26;
        PlaySound(SFX_TWANG);
    }
    if (d > SLINKY_REACH * 1.5f)
    {
        sBody.top.x *= SLINKY_REACH * 1.5f / d;
        sBody.top.z *= SLINKY_REACH * 1.5f / d;
    }
    if (sBody.snap)
    {
        /* After them, past them, and back */
        sBody.snap--;
        k = 0.17f;
        sBody.topV.x = (sBody.topV.x - sBody.top.x * k) * 0.84f;
        sBody.topV.z = (sBody.topV.z - sBody.top.z * k) * 0.84f;
        sBody.top.x += sBody.topV.x;
        sBody.top.z += sBody.topV.z;
        if (sBody.snap == 20)
            PlaySound(NA_SE_EV_JUMP_CONC);
    }
    sBody.topV.y = (sBody.topV.y - (sBody.top.y + d * 0.12f) * 0.2f) * 0.82f;
    sBody.top.y = Wild_Clamp(sBody.top.y + sBody.topV.y, -26.f, 30.f);
    if (!gChaosState.ctrl)
    {
        sBody.tumble = 0;
        return;
    }
    /* A slope: over and over, all the way down */
    k = Body_Slope(link, &yaw);
    if (!sBody.tumble)
    {
        if (k > 0.045f && !sBody.tumbleWait && Pack_Standing(link))
        {
            sBody.tumble = TUMBLE_MOST;
            sBody.roll = 0;
            Pack_Voice(link, VOICE_FALL);
        }
        return;
    }
    sBody.tumble--;
    if (sBody.tumble > 8 && k < 0.02f && gPackEv.ground)
        sBody.tumble = 8;
    if (!Pack_Free(link))
        sBody.tumble = 0;
    if (!sBody.tumble)
    {
        sBody.tumbleWait = 2 * FPS;
        return;
    }
    if (k > 0.f)
        Math_ScaledStepToS(&LINK_YAW(link), yaw, 0x900);
    Brawl_Turn(link, LINK_YAW(link));
    Brawl_BlockInput(Wild_Input(play));
    ChaosBase_SafeFall();
    LINK_SPEED(link) = 0.f;
    d = 5.5f + k * 26.f;
    Pack_Push(Math_SinS(LINK_YAW(link)) * d, Math_CosS(LINK_YAW(link)) * d);
    sBody.roll += 0x900;
    /* Its arch: whichever end is behind swings over the other */
    k = Math_SinS(sBody.roll) * 30.f;
    sBody.top.x = Math_SinS(LINK_YAW(link)) * k;
    sBody.top.z = Math_CosS(LINK_YAW(link)) * k;
    if ((sBody.roll & 0x7fff) < 0x900)
    {
        PlaySound(SFX_TWANG);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 3, 2.f, 0xc8c0a8a0);
    }
}

static void Body_DrawSlinky(PlayState* play)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f p;
    Vec3f was;
    f32 t;
    f32 up;
    f32 d;

    /* From his hips up and over to his chest */
    a = sBody.hips;
    b = sBody.chest;
    d = Wild_DistXZ(&a, &b);
    up = d * 0.75f + 6.f * THICK;
    was = a;
    was.y -= 1.f;
    K3_Begin(play, 0);
    for (int i = 0; i < RINGS; ++i)
    {
        t = (f32)i / (RINGS - 1);
        p.x = a.x + (b.x - a.x) * t * t * (3.f - 2.f * t);
        p.z = a.z + (b.z - a.z) * t * t * (3.f - 2.f * t);
        p.y = a.y + (b.y - a.y) * t + up * 4.f * t * (1.f - t) * Wild_Clamp(d / 18.f, 0.f, 1.f);
        K3_Frame(&f, &p, (s16)(0x4000 - Wild_Way(p.y - was.y, Wild_DistXZ(&p, &was))), d > 1.f ? Wild_Yaw(&a, &b) : 0, 0, THICK);
        K3_Model(K3M_SLINKY_RING, &f, kPackColors[i & 7]);
        was = p;
    }
}

/*
 * Leaky Balloon
 */
static void Body_Balloon(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f back;
    Vec3f vel;
    f32 k;
    f32 y;

    if (sBody.blow)
        sBody.blow--;
    if (sBody.empty && gChaosState.ctrl)
    {
        /* Nothing left in him */
        sBody.empty--;
        Brawl_BlockInput(Wild_Input(play));
        Wild_Safe(link);
        LINK_SPEED(link) = 0.f;
        if (!sBody.empty)
        {
            sBody.blow = BLOW_FRAMES;
            PlaySound(NA_SE_EN_FALL_UP);
        }
        return;
    }
    if (sBody.blow && sBody.blow % 14 == 0)
        PlaySound(NA_SE_PL_FACE_UP);
    if (!sBody.whizz)
    {
        if (!gPackEv.hit || !gChaosState.ctrl || !Pack_Free(link))
            return;
        sBody.whizz = WHIZZ_FRAMES;
        sBody.airYaw = (s16)Pack_Rand(0x10000);
        sBody.airTurn = 0x700;
        sBody.airUp = 5.f;
        Pack_Note(play, "POP! Pffffft...", 0xff80a0ff);
        PlaySound(NA_SE_EN_AWA_BREAK);
        return;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sBody.whizz = 0;
        return;
    }
    sBody.whizz--;
    /* Round and round, up and down, whatever way the hole blows him */
    k = 6.f + 8.f * sBody.whizz / WHIZZ_FRAMES;
    if (sBody.frames % 11 == 0)
    {
        sBody.airTurn = (s16)(Pack_Rand(0x1800) - 0xc00);
        sBody.airUp = Pack_RandF(-4.f, 6.f);
    }
    sBody.airYaw += sBody.airTurn;
    sBody.airSpin += 0xd00;
    to = Wild_Ahead(&link->actor.world.pos, sBody.airYaw, k, sBody.airUp + Math_SinS(sBody.airSpin) * 3.f);
    y = Brawl_FloorAt(play, &to, 20.f);
    if (to.y < y + 14.f)
    {
        to.y = y + 14.f;
        sBody.airUp = 5.f;
    }
    if (to.y > y + 150.f)
        sBody.airUp = -4.f;
    if (y < link->actor.world.pos.y - 400.f || Brawl_Blocked(play, &link->actor.world.pos, &to))
    {
        /* Boing */
        sBody.airYaw += 0x6000 + (s16)Pack_Rand(0x4000);
        PlaySound(NA_SE_EN_AWA_BOUND);
        to = link->actor.world.pos;
    }
    Zany_Carry(play, link, &to);
    Wild_Safe(link);
    Brawl_Turn(link, sBody.airYaw);
    back = Wild_Ahead(&to, sBody.airYaw, -14.f, 16.f);
    vel.x = -Math_SinS(sBody.airYaw) * 5.f;
    vel.z = -Math_CosS(sBody.airYaw) * 5.f;
    vel.y = Pack_RandF(-1.f, 1.f);
    Pack_Particle(&back, &vel, PART_SMOKE, 12, 0xffffffb0);
    if (sBody.whizz % 4 == 0)
        PlaySound(sBody.whizz & 4 ? NA_SE_IT_SLING_DRAW : NA_SE_EV_PASS_AIR);
    if (sBody.whizz)
        return;
    sBody.empty = EMPTY_FRAMES;
    Pack_Burst(&to, PART_SMOKE, 6, 2.f, 0xffffff90);
    PlaySound(SFX_THUD);
}

/* How full he is */
static f32 Body_Air(void)
{
    if (sBody.whizz)
        return 0.35f + 0.65f * sBody.whizz / WHIZZ_FRAMES;
    if (sBody.empty)
        return 0.f;
    if (sBody.blow)
        return 1.f - (f32)sBody.blow / BLOW_FRAMES + 0.06f * Math_SinS((s16)(sBody.blow * 0x1240));
    return 1.f;
}

/*
 * The dolls
 */
/* A frame between two */
static void Body_Blend(MtxF* out, const MtxF* a, const MtxF* b, f32 t)
{
    const f32* p;
    const f32* q;
    f32* r;

    p = (const f32*)a;
    q = (const f32*)b;
    r = (f32*)out;
    for (int i = 0; i < 16; ++i)
        r[i] = p[i] + (q[i] - p[i]) * t;
}

/* His parts all over the place, for as long */
static void Body_Scatter(PlayState* play, Player* link, int frames, f32 speed)
{
    Loose* p;
    const MtxF* m;
    s16 yaw;

    for (int i = 0; i < DOLL_PARTS; ++i)
    {
        p = &sBody.loose[i];
        m = &sBody.limb[kDoll[i].limb];
        p->pos.x = m->xw;
        p->pos.y = m->yw;
        p->pos.z = m->zw;
        if (!sBody.dollSet)
            p->pos = link->bodyPartsPos[BP_WAIST];
        yaw = (s16)(i * 0x4c00 + Pack_Rand(0x2000));
        p->vel.x = Math_SinS(yaw) * Pack_RandF(0.4f, 1.f) * speed;
        p->vel.z = Math_CosS(yaw) * Pack_RandF(0.4f, 1.f) * speed;
        p->vel.y = Pack_RandF(4.f, 9.f);
        p->rot.x = (s16)Pack_Rand(0x10000);
        p->rot.y = yaw;
        p->rot.z = 0;
        p->spin.x = (s16)(Pack_Rand(0x2000) - 0x1000);
        p->spin.y = (s16)(Pack_Rand(0x2000) - 0x1000);
        p->spin.z = (s16)(Pack_Rand(0x2000) - 0x1000);
    }
    sBody.apart = sBody.apartAll = frames;
}

static void Body_Apart(PlayState* play, Player* link)
{
    Loose* p;
    Vec3f next;
    f32 floor;

    if (!sBody.apart)
        return;
    if (!gChaosState.ctrl)
    {
        if (!Pack_Free(link))
            sBody.apart = 0;
        return;
    }
    sBody.apart--;
    Brawl_BlockInput(Wild_Input(play));
    LINK_SPEED(link) = 0.f;
    Wild_Safe(link);
    for (int i = 0; i < DOLL_PARTS; ++i)
    {
        p = &sBody.loose[i];
        floor = Pack_Floor(play, &p->pos);
        if (floor < link->actor.world.pos.y - 150.f || floor > link->actor.world.pos.y + 100.f)
            floor = link->actor.world.pos.y;
        floor += 2.f;
        p->vel.y -= 1.1f;
        next = p->pos;
        next.x += p->vel.x;
        next.y += p->vel.y;
        next.z += p->vel.z;
        if (Brawl_Blocked(play, &p->pos, &next))
        {
            next.x = p->pos.x;
            next.z = p->pos.z;
            p->vel.x *= -0.5f;
            p->vel.z *= -0.5f;
        }
        p->pos = next;
        p->rot.x += p->spin.x;
        p->rot.y += p->spin.y;
        p->rot.z += p->spin.z;
        if (p->pos.y > floor)
            continue;
        p->pos.y = floor;
        if (p->vel.y < -2.5f)
            PlaySound(Body_On(CHAOS_SKELETON_LINK) ? NA_SE_EN_STAL_WALK : NA_SE_EV_WOOD_BOUND);
        p->vel.y = p->vel.y < -2.5f ? p->vel.y * -0.45f : 0.f;
        p->vel.x *= 0.7f;
        p->vel.z *= 0.7f;
        p->spin.x = p->spin.x / 2;
        p->spin.y = p->spin.y / 2;
        p->spin.z = p->spin.z / 2;
        /* Bones shake as they crawl back */
        if (Body_On(CHAOS_SKELETON_LINK) && sBody.apart < sBody.apartAll * 6 / 10)
            p->rot.y += (s16)(Math_SinS((s16)(sBody.frames * 0x2800 + i * 0x3000)) * 0x700);
    }
    if (Body_On(CHAOS_SKELETON_LINK) && sBody.apart < sBody.apartAll * 6 / 10 && sBody.apart % 5 == 0)
        PlaySound(NA_SE_EN_STALKID_WALK);
    if (sBody.apart)
        return;
    PlaySound(Body_On(CHAOS_TOY_BRICK_LINK) ? NA_SE_IT_SHIELD_BOUND : SFX_POP);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffffa0ff);
}

/* Where a part is drawn: on him, loose, or on its way back */
static int Body_PartFrame(int i, MtxF* out)
{
    MtxF at;
    const MtxF* home;
    f32 t;

    home = &sBody.limb[kDoll[i].limb];
    if (!sBody.apart)
    {
        *out = *home;
        return sBody.dollSet;
    }
    K3_Frame(&at, &sBody.loose[i].pos, sBody.loose[i].rot.x, sBody.loose[i].rot.y, sBody.loose[i].rot.z, 0.01f);
    /* Back over the last part of it: bones crawl along the ground, then up; bricks fly, one after the other */
    t = 1.f - (f32)sBody.apart / sBody.apartAll;
    if (Body_On(CHAOS_SKELETON_LINK))
    {
        t = Wild_Clamp((t - 0.45f) / 0.55f, 0.f, 1.f);
        Body_Blend(out, &at, home, t);
        out->yw = at.yw + (home->yw - at.yw) * Wild_Clamp((t - 0.7f) / 0.3f, 0.f, 1.f);
        return 1;
    }
    t = Wild_Clamp((t - 0.55f - 0.012f * i) / 0.24f, 0.f, 1.f);
    Body_Blend(out, &at, home, t * t * (3.f - 2.f * t));
    return 1;
}

/* A limb's own size: ten units of model along it, w wide */
static void Body_DollLimb(int model, const MtxF* f, f32 len, f32 w, u32 rgba)
{
    w *= 100.f * THICK;
    K3_ModelR(model, f, 0.f, 0.f, 0.f, 0, 0, 0, len * 0.1f, w, w, rgba);
}

static void Body_DrawSwordHeld(PlayState* play)
{
    void* obj;
    u32 dl;
    f32 half;

    if (sBody.held && !sBody.apart && sBody.dollSet && Gear_SwordModel(&obj, &dl, &half))
        Gear_DrawSword(play, &sBody.limb[LIMB_L_HAND], obj, dl, 0.f);
}

/* From one joint to another, straight: x along it, z across him */
static void Body_Straight(MtxF* f, const MtxF* a, const MtxF* b)
{
    Vec3f x;
    Vec3f y;
    f32 d;
    f32 k;

    *f = *a;
    d = sqrtf((b->xw - a->xw) * (b->xw - a->xw) + (b->yw - a->yw) * (b->yw - a->yw) + (b->zw - a->zw) * (b->zw - a->zw));
    k = sqrtf(a->xz * a->xz + a->yz * a->yz + a->zz * a->zz);
    if (d < 0.01f)
        return;
    x.x = (b->xw - a->xw) / d;
    x.y = (b->yw - a->yw) / d;
    x.z = (b->zw - a->zw) / d;
    y.x = (a->yz * x.z - a->zz * x.y) / k;
    y.y = (a->zz * x.x - a->xz * x.z) / k;
    y.z = (a->xz * x.y - a->yz * x.x) / k;
    f->xx = x.x * k;
    f->yx = x.y * k;
    f->zx = x.z * k;
    f->xy = y.x * k;
    f->yy = y.y * k;
    f->zy = y.z * k;
}

/*
 * Toy Brick Link
 */
static void Body_DropBrick(PlayState* play, const Vec3f* from, f32 r0, f32 r1)
{
    Brick* b;
    Vec3f at;

    if (!Wild_Spot(play, from, r0, r1, &at))
        return;
    b = &sBody.bricks[sBody.brickNext];
    sBody.brickNext = (sBody.brickNext + 1) % BRICKS;
    b->pos = at;
    b->fall = Pack_RandF(30.f, 60.f);
    b->yaw = (s16)Pack_Rand(0x10000);
    b->left = BRICK_LIFE;
    b->color = Pack_Rand(8);
}

static void Body_Toy(PlayState* play, Player* link)
{
    Brick* b;

    if (sBody.brickHurt)
        sBody.brickHurt--;
    if (gPackEv.hit && !sBody.apart)
    {
        Body_Scatter(play, link, 2 * FPS, 7.f);
        for (int i = 0; i < 7; ++i)
            Body_DropBrick(play, &link->actor.world.pos, 40.f, 130.f);
        for (int i = 0; i < 6; ++i)
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 4, 6.f, kPackColors[i]);
        Pack_Note(play, "CLATTER!", 0xffd040ff);
        PlaySound(NA_SE_EV_WOODBOX_BREAK);
    }
    if (!gChaosState.ctrl)
        return;
    /* One falls off him now and then */
    if (sBody.frames % (3 * FPS) == 0 && LINK_SPEED(link) > 3.f)
        Body_DropBrick(play, &link->actor.world.pos, 26.f, 60.f);
    for (int i = 0; i < BRICKS; ++i)
    {
        b = &sBody.bricks[i];
        if (!b->left)
            continue;
        b->left--;
        if (b->fall > 0.f)
        {
            b->fall -= 6.f;
            if (b->fall <= 0.f)
                PlaySound(NA_SE_EV_WOOD_BOUND);
            continue;
        }
        if (sBody.brickHurt || sBody.apart || !Pack_Standing(link) || Wild_Dist(&b->pos, &link->actor.world.pos) > 13.f)
            continue;
        /* Everyone knows how that feels */
        sBody.brickHurt = FPS;
        Pack_Hurt(play, link, HALF_HEART, 0);
        Zany_Launch(link, 6.f);
        Pack_Note(play, "OW! A BRICK!", 0xff5040ff);
        PlaySound(NA_SE_PL_BODY_HIT);
    }
}

static void Body_DrawToy(PlayState* play)
{
    MtxF f;
    MtxF at;
    MtxF foot;
    f32 k;

    k = 100.f * THICK;
    K3_Begin(play, 0);
    for (int i = 0; i < DOLL_PARTS; ++i)
    {
        if (!Body_PartFrame(i, &f))
            break;
        switch (kDoll[i].limb)
        {
        case LIMB_HEAD:
            K3_ModelR(K3M_TOY_HEAD, &f, 0.f, 0.f, 0.f, 0, 0, 0, THICK, THICK, THICK, 0);
            break;
        case LIMB_UPPER:
            K3_ModelR(K3M_TOY_CHEST, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, Wild_TunicColor(GET_PLAYER(play)));
            break;
        case LIMB_WAIST:
            K3_ModelR(K3M_TOY_HIPS, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        case LIMB_L_THIGH:
        case LIMB_R_THIGH:
            /* One leg, as stiff as they are */
            if (!sBody.apart)
            {
                Body_PartFrame(i + 2, &foot);
                Body_Straight(&at, &f, &foot);
                f = at;
            }
            K3_ModelR(K3M_TOY_LEG, &f, 0.f, 0.f, 0.f, 0, 0, 0, (sBody.len[i] + sBody.len[i + 1]) * (1.f / 15.2f), k, k, 0);
            break;
        case LIMB_L_SHOULDER:
        case LIMB_R_SHOULDER:
            Body_DollLimb(K3M_TOY_ARM, &f, sBody.len[i], 1.f, Wild_TunicColor(GET_PLAYER(play)));
            break;
        case LIMB_L_FOREARM:
        case LIMB_R_FOREARM:
            Body_DollLimb(K3M_TOY_ARM, &f, sBody.len[i], 0.9f, Wild_TunicColor(GET_PLAYER(play)));
            break;
        case LIMB_L_HAND:
        case LIMB_R_HAND:
            K3_ModelR(K3M_TOY_HAND, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        }
    }
    for (int i = 0; i < BRICKS; ++i)
    {
        Brick* b = &sBody.bricks[i];
        Vec3f pos = b->pos;

        if (!b->left || (b->left < 2 * FPS && (b->left & 2)))
            continue;
        pos.y += b->fall > 0.f ? b->fall : 0.f;
        K3_Frame(&at, &pos, b->fall > 0.f ? (s16)(b->fall * 0x500) : 0, b->yaw, 0, 1.f);
        K3_Model(K3M_TOY_BRICK, &at, kPackColors[b->color]);
    }
    Body_DrawSwordHeld(play);
}

/*
 * Skeleton Link
 */
static void Body_Bones(PlayState* play, Player* link)
{
    if (gPackEv.hit && !sBody.apart)
    {
        Body_Scatter(play, link, 4 * FPS, 6.f);
        Pack_Note(play, "RATTLE!", 0xf0f0e0ff);
        PlaySound(NA_SE_EN_STALKID_DEAD);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 8, 3.f, 0xe0e0d8c0);
    }
    if (gChaosState.ctrl && !sBody.apart && LINK_SPEED(link) > 4.f && gPackEv.ground && sBody.frames % 7 == 0)
        PlaySound(NA_SE_EN_STAL_WALK);
}

static void Body_DrawBones(PlayState* play)
{
    MtxF f;
    f32 k;

    k = 100.f * THICK;
    K3_Begin(play, 0);
    for (int i = 0; i < DOLL_PARTS; ++i)
    {
        if (!Body_PartFrame(i, &f))
            break;
        switch (kDoll[i].limb)
        {
        case LIMB_HEAD:
            K3_ModelR(K3M_BONE_SKULL, &f, 0.f, 0.f, 0.f, 0, 0, 0, THICK, THICK, THICK, 0);
            break;
        case LIMB_UPPER:
            K3_ModelR(K3M_BONE_RIBS, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        case LIMB_WAIST:
            K3_ModelR(K3M_BONE_HIPS, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        case LIMB_L_FOOT:
        case LIMB_R_FOOT:
            K3_ModelR(K3M_BONE_FOOT, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        case LIMB_L_HAND:
        case LIMB_R_HAND:
            K3_ModelR(K3M_BONE_HAND, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
            break;
        default:
            Body_DollLimb(K3M_BONE_LONG, &f, sBody.len[i], kDoll[i].limb >= LIMB_L_SHOULDER ? 0.8f : 1.f, 0);
            break;
        }
    }
    Body_DrawSwordHeld(play);
}

/*
 * Glass Link
 */
static void Body_Glass(PlayState* play, Player* link)
{
    static const char* const kNotes[] = { "crick!", "CRACK!" };

    if (sBody.apart || !gChaosState.ctrl)
        return;
    if (LINK_SPEED(link) > 4.f && gPackEv.ground && sBody.frames % 8 == 0)
        PlaySound(NA_SE_PL_WALK_GLASS);
    if (!gPackEv.hit && !(gPackEv.landed && gPackEv.drop > 75.f))
        return;
    sBody.crackTurn[sBody.cracks % 3] = (s16)Pack_Rand(0x10000);
    sBody.cracks++;
    if (sBody.cracks < 3)
    {
        Pack_Note(play, kNotes[sBody.cracks - 1], 0xc0f0ffff);
        PlaySound(NA_SE_EV_ICE_BROKEN);
        Wild_Shards(&link->bodyPartsPos[BP_WAIST], 8, 4.f, 0xd0f8ffff, 0x80d0e8ff);
        return;
    }
    sBody.cracks = 0;
    Pack_Hurt(play, link, 3 * ONE_HEART, 0);
    Body_Scatter(play, link, 3 * FPS, 9.f);
    Pack_Note(play, "SHATTERED!", 0xff6050ff);
    PlaySound(NA_SE_EV_ICE_BROKEN);
    PlaySound(NA_SE_EV_POT_BROKEN);
    Wild_Shards(&link->bodyPartsPos[BP_WAIST], 24, 8.f, 0xe0fcffff, 0x80d0e8ff);
    ChaosBase_Flash(3);
}

static void Body_DrawGlass(PlayState* play)
{
    static const u32 kGlass = 0x90e0e8a8;
    MtxF f;
    f32 k;

    /* The sword first: it is seen through him */
    Body_DrawSwordHeld(play);
    k = 100.f * THICK;
    K3_Begin(play, 1);
    for (int i = 0; i < DOLL_PARTS; ++i)
    {
        if (!Body_PartFrame(i, &f))
            break;
        switch (kDoll[i].limb)
        {
        case LIMB_HEAD:
            K3_ModelR(K3M_GLASS_HEAD, &f, 0.f, 0.f, 0.f, 0, 0, 0, THICK, THICK, THICK, kGlass);
            break;
        case LIMB_UPPER:
            K3_ModelR(K3M_GLASS_CHEST, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, kGlass);
            break;
        case LIMB_WAIST:
            K3_ModelR(K3M_GLASS_HIPS, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, kGlass);
            break;
        case LIMB_L_FOOT:
        case LIMB_R_FOOT:
            K3_ModelR(K3M_GLASS_FOOT, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, kGlass);
            break;
        case LIMB_L_HAND:
        case LIMB_R_HAND:
            Body_DollLimb(K3M_GLASS_LIMB, &f, 400.f, 1.2f, kGlass);
            break;
        default:
            Body_DollLimb(K3M_GLASS_LIMB, &f, sBody.len[i], kDoll[i].limb >= LIMB_L_SHOULDER ? 0.85f : 1.15f, kGlass);
            break;
        }
    }
    if (sBody.apart || !sBody.dollSet)
        return;
    /* The cracks: one over his chest, one more down his back, over his head */
    if (sBody.cracks)
    {
        K3_ModelR(K3M_GLASS_CRACK, &sBody.limb[LIMB_UPPER], 560.f * THICK, 300.f * THICK, 0.f, -0x4000, sBody.crackTurn[0], 0, k, k, k, 0xffffffff);
        K3_ModelR(K3M_GLASS_CRACK, &sBody.limb[LIMB_UPPER], 520.f * THICK, -300.f * THICK, 0.f, 0x4000, sBody.crackTurn[0], 0, k, k, k, 0xffffffff);
    }
    if (sBody.cracks > 1)
        K3_ModelR(K3M_GLASS_CRACK, &sBody.limb[LIMB_HEAD], 720.f * THICK, -300.f * THICK, 0.f, 0, 0x4000, 0, k * 0.8f, k * 0.8f, k * 0.8f, 0xffffffff);
}

/*
 * Snail Shell
 */
static void Body_Snail(PlayState* play, Player* link)
{
    Input* input;
    f32 k;
    f32 d;
    s16 yaw;
    int was;

    input = Wild_Input(play);
    was = sBody.inside;
    sBody.inside = gChaosState.ctrl && Pack_Free(link) && !(link->stateFlags1 & P1_WATER) && (input->cur.button & R_TRIG);
    if (was != sBody.inside)
    {
        PlaySound(sBody.inside ? NA_SE_EN_STALTU_UP : NA_SE_EN_STALTU_DOWN);
        PlaySound(SFX_THUD);
    }
    sBody.shellIn += ((sBody.inside ? 1.f : 0.f) - sBody.shellIn) * 0.35f;
    if (!gChaosState.ctrl)
        return;
    if (!sBody.inside)
    {
        sBody.slide.x = sBody.slide.z = 0.f;
        if (Pack_Standing(link) && LINK_SPEED(link) > 2.4f)
            LINK_SPEED(link) = 2.4f;
        Pack_Sign(NULL, SIGN_STRIP, 11.f, 0, 0x90b04060, 0xe8ffb0b0);
        return;
    }
    Brawl_BlockInput(input);
    Brawl_Release(input, R_TRIG);
    Wild_Safe(link);
    LINK_SPEED(link) = 0.f;
    k = Body_Slope(link, &yaw);
    if (k > 0.f)
    {
        /* Down it goes, faster and faster */
        sBody.slide.x += Math_SinS(yaw) * k * 9.f;
        sBody.slide.z += Math_CosS(yaw) * k * 9.f;
    }
    d = sqrtf(sBody.slide.x * sBody.slide.x + sBody.slide.z * sBody.slide.z);
    if (d > 19.f)
    {
        sBody.slide.x *= 19.f / d;
        sBody.slide.z *= 19.f / d;
        d = 19.f;
    }
    if (Wild_Glide(link, &sBody.slide, 0.965f, 0.7f))
    {
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 3, 6);
    }
    if (d > 0.8f)
        Brawl_Turn(link, Wild_Way(sBody.slide.x, sBody.slide.z));
    sBody.shellRoll += (s16)(d * 0x1c0);
    if (d > 3.f && sBody.frames % 6 == 0)
        PlaySound(NA_SE_EV_FLOOR_ROLLING);
    if (d < 6.f || sBody.frames % 4)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &link->actor.world.pos) < 45.f)
        {
            Wild_Hit(play, a);
            Brawl_Knock(a, link->actor.shape.rot.y, 90.f);
            PlaySound(SFX_HAMMER);
        }
    }
}

static void Body_DrawSnail(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 k;
    f32 in;

    k = THICK;
    in = sBody.shellIn;
    pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -4.f * k * (1.f - in), (8.f - 8.f * in + 20.f * in) * k);
    pos.y += (1.f - in) * fabsf(Math_SinS((s16)(sBody.frames * 0x800))) * (LINK_SPEED(link) > 0.5f ? 1.2f : 0.f);
    K3_Begin(play, 0);
    /* Around its own middle as it rolls */
    K3_Frame(&f, &pos, in > 0.5f ? sBody.shellRoll : 0, link->actor.shape.rot.y, 0, 1.f);
    K3_ModelR(K3M_SNAIL_SHELL, &f, 0.f, -20.f * k * in, 0.f, 0, 0, 0, k, k, k, 0);
    if (in < 0.5f && sBody.dollSet)
    {
        /* His eyes went for a look around */
        K3_ModelR(K3M_SNAIL_STALK, &sBody.limb[LIMB_HEAD], 250.f, -780.f, 200.f, (s16)(0x4000 + Math_SinS((s16)(sBody.frames * 0x500)) * 0x500), 0, 0, 100.f * k, 100.f * k, 100.f * k, 0);
        K3_ModelR(K3M_SNAIL_STALK, &sBody.limb[LIMB_HEAD], 250.f, -780.f, -200.f, (s16)(0x4000 + Math_SinS((s16)(sBody.frames * 0x470 + 0x3000)) * 0x500), 0, 0, 100.f * k, 100.f * k, 100.f * k, 0);
    }
}

/*
 * Boneless
 */
static void Body_Flop(PlayState* play, Player* link)
{
    Input* input;
    f32 pull;

    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sBody.flop = 0;
        sBody.limp *= 0.6f;
        return;
    }
    sBody.limp += ((sBody.flop ? 1.f : 0.f) - sBody.limp) * (sBody.flop ? 0.3f : 0.2f);
    if (!sBody.flop)
    {
        if (sBody.flopWait)
            sBody.flopWait--;
        if (sBody.flopWait || !Pack_Standing(link))
            return;
        sBody.flop = FLOP_FRAMES;
        sBody.flopWait = FLOP_EVERY;
        Pack_Note(play, "...floop.", 0xffc0a0ff);
        PlaySound(NA_SE_EN_AWA_BOUND);
        PlaySound(SFX_THUD);
        Pack_Voice(link, VOICE_GROAN);
        return;
    }
    /* Along the floor, a pull at a time, like a wet towel */
    sBody.flop--;
    input = Wild_Input(play);
    pull = Math_SinS((s16)(sBody.flop * 0xc00));
    if (Brawl_StickAmount(input) > 15.f)
    {
        Math_ScaledStepToS(&LINK_YAW(link), Brawl_StickYaw(play, input), 0x500);
        Brawl_Turn(link, LINK_YAW(link));
        if (pull > 0.f)
            Pack_Push(Math_SinS(LINK_YAW(link)) * pull * 3.2f, Math_CosS(LINK_YAW(link)) * pull * 3.2f);
        if (sBody.flop % 21 == 0)
            PlaySound(NA_SE_PL_CRAWL_WATER0);
    }
    Brawl_BlockInput(input);
    LINK_SPEED(link) = 0.f;
    Pack_Sign(NULL, SIGN_STRIP, 13.f, 0, 0x3068a050, 0x90c8f080);
    if (sBody.flop)
        return;
    PlaySound(SFX_POP);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_BUBBLE, 8, 3.f, 0xa0d8ffff);
}

static void Body_FlopLimb(int limb, Vec3s* rot)
{
    f32 k;
    s16 wave;
    int side;

    k = sBody.limp;
    wave = (s16)(Math_SinS((s16)(sBody.frames * 0xc00 + limb * 0x2300)) * 0x900 * k);
    side = limb == LIMB_L_THIGH || limb == LIMB_L_SHIN || limb == LIMB_L_FOOT || (limb >= LIMB_L_SHOULDER && limb <= LIMB_L_HAND) ? 1 : -1;
    switch (limb)
    {
    case LIMB_HEAD:
        /* Flat on his cheek */
        rot->x += (s16)(0x2800 * k);
        rot->z -= (s16)(0x1800 * k + wave);
        return;
    case LIMB_UPPER:
        rot->z += wave / 2;
        return;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->y = (s16)(rot->y * (1.f - k) + side * 0xc00 * k);
        rot->z = (s16)(rot->z * (1.f - k)) + wave / 2;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->y = (s16)(rot->y * (1.f - k)) + wave * 2;
        rot->z = (s16)(rot->z * (1.f - k)) + wave;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* His arms ahead of him, one then the other */
        rot->y = (s16)(rot->y * (1.f - k) - side * 0x1000 * k);
        rot->z = (s16)(rot->z * (1.f - k) + (0x7400 + side * Math_SinS((s16)(sBody.flop * 0xc00)) * 0x1000) * k);
        break;
    }
}

/*
 * Runaway Legs
 */
static void Body_LegsBolt(PlayState* play, Player* link)
{
    sBody.legsAway = 1;
    sBody.legsSet = 1;
    sBody.legsWait = 0;
    sBody.legs.pos = link->actor.world.pos;
    sBody.legs.yaw = link->actor.shape.rot.y + (s16)(Pack_Rand(0x6000) - 0x3000);
    sBody.legsTurn = 0;
    Pack_Note(play, "MY LEGS!", 0xffe060ff);
    Pack_Voice(link, VOICE_SURPRISE);
    PlaySound(NA_SE_EN_AWA_BREAK);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 10, 5.f, 0xffe060ff);
}

static void Body_Legs(PlayState* play, Player* link)
{
    ZanyWalker* w;
    Vec3f to;
    f32 d;

    w = &sBody.legs;
    if (!gChaosState.ctrl)
        return;
    if (!sBody.legsAway)
    {
        if (sBody.legsWait)
            sBody.legsWait--;
        else if (Pack_Standing(link))
            Body_LegsBolt(play, link);
        return;
    }
    sBody.legsWait++;
    d = Wild_DistXZ(&w->pos, &link->actor.world.pos);
    if (d > 1100.f)
    {
        /* Another place: they came along */
        sBody.legsAway = 0;
        sBody.legsWait = FPS;
        return;
    }
    if (d < 26.f && sBody.legsWait > FPS && Pack_Free(link))
    {
        sBody.legsAway = 0;
        sBody.legsWait = LEGS_TOGETHER;
        Pack_Note(play, "Got you!", 0x90ff90ff);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 12, 4.f, 0x90ff90ff);
        PlaySound(SFX_BOX);
        PlaySound(SFX_POP);
        return;
    }
    /* Fast at first, then in circles just ahead of him: they tire in the end */
    if (sBody.frames % 16 == 0)
        sBody.legsTurn = (s16)(Pack_Rand(0x5000) - 0x2800);
    to = Wild_Ahead(&w->pos, Wild_Yaw(&link->actor.world.pos, &w->pos) + sBody.legsTurn, 60.f, 0.f);
    Zany_Walk(play, w, &to, sBody.legsWait < 2 * FPS ? 8.f : d < 150.f ? 4.6f - Wild_Clamp(sBody.legsWait * 0.006f, 0.f, 3.4f) : 1.6f, 0xb00);
    if (w->speed <= 0.f)
        w->yaw += 0x1800;
    else if (sBody.frames % 5 == 0)
        PlaySound(NA_SE_PL_WALK_DIRT);
    /* What is left of him pulls itself along */
    if (Pack_Standing(link) && LINK_SPEED(link) > 3.4f)
        LINK_SPEED(link) = 3.4f;
}

static s32 Body_LegsLimb(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    s16 step;
    int side;

    if (limb >= LIMB_UPPER)
        *dl = NULL;
    side = limb >= LIMB_L_THIGH && limb <= LIMB_L_FOOT ? 1 : -1;
    step = (s16)(Math_SinS((s16)(sBody.legs.step + (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN ? 0x2800 : 0))) * side * 0x2600);
    if (sBody.legs.speed <= 0.f)
        step = 0;
    switch (limb)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = -0x500 - step;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = 0xe00 + (step > 0 ? step : 0);
        break;
    }
    return 0;
}

static void Body_DrawLegs(PlayState* play)
{
    Vec3f pos;

    pos = sBody.legs.pos;
    pos.y += fabsf(Math_SinS(sBody.legs.step)) * (sBody.legs.speed > 0.f ? 3.f : 0.f);
    Wild_DrawLink(play, &pos, 0, sBody.legs.yaw, 0, 1.f, NULL, 0, NULL, Body_LegsLimb, NULL);
}

/* The hands that carry him, one ahead of the other */
static void Body_HandsLimb(Player* link, int limb, Vec3s* rot)
{
    s16 step;
    int side;

    side = limb >= LIMB_L_SHOULDER && limb <= LIMB_L_HAND ? 1 : -1;
    step = LINK_SPEED(link) > 0.4f ? (s16)(Math_SinS((s16)(sBody.frames * 0x1100)) * side * 0x1400) : 0;
    switch (limb)
    {
    case LIMB_UPPER:
        rot->z += 0x1c00;
        break;
    case LIMB_HEAD:
        rot->z -= 0x1400;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = -side * 0x800;
        rot->z = 0x2600 + step;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = 0;
        rot->z = step > 0 ? step / 2 : 0;
        break;
    }
}

/*
 * The hooks
 */
static int Body_CanPick(PlayState* play, int effect)
{
    /* His own body, not another form's */
#if defined(GAME_OOT)
    return !gCustomSave.playerForm;
#else
    return GET_PLAYER(play)->transformation == MM_PLAYER_FORM_HUMAN;
#endif
}

static void Body_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    sBody.dollSet = sBody.apart = 0;
    switch (effect)
    {
    case CHAOS_SLINKY_LINK:
        sBody.lastSet = sBody.tumble = sBody.tumbleWait = sBody.snap = sBody.coilSet = 0;
        break;
    case CHAOS_LEAKY_BALLOON:
        sBody.whizz = sBody.empty = 0;
        sBody.blow = BLOW_FRAMES;
        break;
    case CHAOS_TOY_BRICK_LINK:
        memset(sBody.bricks, 0, sizeof(sBody.bricks));
        sBody.brickHurt = 0;
        for (int i = 0; i < 5; ++i)
            Body_DropBrick(play, &link->actor.world.pos, 60.f, 180.f);
        break;
    case CHAOS_SNAIL_SHELL:
        sBody.inside = 0;
        sBody.shellIn = 0.f;
        sBody.slide.x = sBody.slide.z = 0.f;
        break;
    case CHAOS_GLASS_LINK:
        sBody.cracks = 0;
        break;
    case CHAOS_BONELESS:
        sBody.flop = 0;
        sBody.flopWait = FPS;
        sBody.limp = 0.f;
        break;
    case CHAOS_RUNAWAY_LEGS:
        sBody.legsAway = 0;
        sBody.legsWait = FPS;
        break;
    }
}

static void Body_NewScene(void)
{
    sBody.lastSet = sBody.dollSet = sBody.coilSet = sBody.legsAway = sBody.apart = sBody.whizz = 0;
    sBody.legsWait = 2 * FPS;
    memset(sBody.bricks, 0, sizeof(sBody.bricks));
}

static void Body_Update(PlayState* play, Player* link)
{
    sBody.frames++;
    Body_Apart(play, link);
    if (Body_On(CHAOS_SLINKY_LINK))
        Body_Slinky(play, link);
    if (Body_On(CHAOS_LEAKY_BALLOON))
        Body_Balloon(play, link);
    if (Body_On(CHAOS_TOY_BRICK_LINK))
        Body_Toy(play, link);
    if (Body_On(CHAOS_SKELETON_LINK))
        Body_Bones(play, link);
    if (Body_On(CHAOS_GLASS_LINK))
        Body_Glass(play, link);
    if (Body_On(CHAOS_SNAIL_SHELL))
        Body_Snail(play, link);
    if (Body_On(CHAOS_BONELESS))
        Body_Flop(play, link);
    if (Body_On(CHAOS_RUNAWAY_LEGS))
        Body_Legs(play, link);
}

static void Body_PreDraw(PlayState* play)
{
    if (Body_On(CHAOS_SNAIL_SHELL) && sBody.shellIn > 0.6f)
        ChaosBase_HideLink();
}

static void Body_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    Wild_LimbsBegin(&sBody.limbs);
    if (Body_On(CHAOS_SLINKY_LINK) && sBody.tumble)
    {
        Matrix_Translate(0.f, HIPS * 0.8f, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(sBody.roll, MTXMODE_APPLY);
        Matrix_Translate(0.f, -HIPS, 0.f, MTXMODE_APPLY);
    }
    if (Body_On(CHAOS_LEAKY_BALLOON))
    {
        k = Body_Air();
        if (sBody.whizz)
        {
            /* Head first, spinning */
            Matrix_Translate(0.f, 1400.f, 0.f, MTXMODE_APPLY);
            Matrix_RotateXS(0x3800 + (s16)(Math_SinS(sBody.airSpin) * 0xc00), MTXMODE_APPLY);
            Matrix_RotateYS(sBody.airSpin * 2, MTXMODE_APPLY);
            Matrix_Translate(0.f, -HIPS, 0.f, MTXMODE_APPLY);
        }
        else if (k < 0.5f)
            Body_Prone(1.f - k * 2.f, 160.f);
        k = 0.3f + 0.75f * k;
        Matrix_Scale(1.f, 1.f, k > 1.f ? 1.f : k, MTXMODE_APPLY);
    }
    if (Body_On(CHAOS_SNAIL_SHELL))
        Body_Prone(1.f, 420.f + 60.f * Math_SinS((s16)(sBody.frames * 0x800)));
    if (Body_On(CHAOS_BONELESS) && sBody.limp > 0.02f)
    {
        Body_Prone(sBody.limp, 260.f);
        Matrix_Scale(1.f + 0.2f * sBody.limp, 1.f, 1.f - 0.5f * sBody.limp, MTXMODE_APPLY);
    }
    /* Down to where his waist sits on the ground */
    if (Body_On(CHAOS_RUNAWAY_LEGS) && sBody.legsAway)
        Matrix_Translate(0.f, -HIPS + 420.f + 130.f * fabsf(Math_SinS((s16)(sBody.frames * 0x1100))) * (LINK_SPEED((Player*)link) > 0.4f), 0.f, MTXMODE_APPLY);
}

/* Crawling: his arms pull, his legs trail */
static void Body_CrawlLimb(Player* link, int limb, Vec3s* rot)
{
    s16 step;
    int side;

    side = limb == LIMB_L_THIGH || limb == LIMB_L_SHIN || (limb >= LIMB_L_SHOULDER && limb <= LIMB_L_HAND) ? 1 : -1;
    step = LINK_SPEED(link) > 0.4f ? (s16)(Math_SinS((s16)(sBody.frames * 0x900)) * side * 0x1400) : 0;
    switch (limb)
    {
    case LIMB_HEAD:
        rot->z -= 0x3800;
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = 0;
        rot->y = side * 0x700;
        rot->z = 0;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = 0x500 + step / 3;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = -side * 0x1400;
        rot->z = 0x6800 + step;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = 0;
        rot->z = 0x600 - step / 2;
        break;
    }
}

static void Body_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    static Vec3f kNone = { 0.f, 0.f, 0.f };
    Player* link;
    MtxF m;
    Vec3f at;
    f32 k;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;
    link = GET_PLAYER(play);
    Wild_LimbEnter(&sBody.limbs, limbIndex);
    if (Body_On(CHAOS_SLINKY_LINK) && limbIndex == LIMB_UPPER)
    {
        /* The coil's ends: his hips, and what it holds up */
        Matrix_MultVec3f(&kNone, &sBody.hips);
        sBody.hips.y += 2.f * THICK;
        at = sBody.top;
        at.y += 9.f * THICK;
        Body_MoveTop(&at);
        Matrix_Push();
        Matrix_TranslateRotateZYX(pos, rot);
        Matrix_MultVec3f(&kNone, &sBody.chest);
        Matrix_Pop();
        sBody.coilSet = 1;
    }
    if (Body_On(CHAOS_SNAIL_SHELL))
        Body_CrawlLimb(link, limbIndex, rot);
    if (Body_On(CHAOS_BONELESS) && sBody.limp > 0.02f)
        Body_FlopLimb(limbIndex, rot);
    if (Body_On(CHAOS_RUNAWAY_LEGS) && sBody.legsAway)
    {
        if (limbIndex < LIMB_UPPER)
            *dList = NULL;
        else
            Body_HandsLimb(link, limbIndex, rot);
    }
    if (Body_On(CHAOS_LEAKY_BALLOON))
    {
        /* Round where the air is */
        k = 1.f + 0.32f * Body_Air();
        if (limbIndex == LIMB_WAIST || limbIndex == LIMB_TORSO)
            Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, 1.f, k * 1.12f, k * 1.05f);
        else if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH || limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER || limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM)
            Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, 1.f, k, k);
        return;
    }
    if (!Body_Doll() && !(Body_On(CHAOS_SNAIL_SHELL) && limbIndex == LIMB_HEAD))
        return;
    /* Where the dolls' limbs go */
    K3_LimbFrame(&m, pos, rot);
    if (limbIndex == LIMB_ROOT)
        sBody.dollSet = 0;
    sBody.limb[limbIndex] = m;
    if (limbIndex == LIMB_HEAD && Body_On(CHAOS_SNAIL_SHELL))
    {
        sBody.dollSet = 1;
        return;
    }
    if (limbIndex == LIMB_L_HAND)
        sBody.held = Gear_EmptyHand(link, dList);
    if (limbIndex == LIMB_TORSO)
    {
        sBody.dollSet = 1;
        for (int i = PART_LIMBS; i < DOLL_PARTS && !sBody.apart; ++i)
        {
            const MtxF* a = &sBody.limb[kDoll[i].limb];
            const MtxF* b = &sBody.limb[kDoll[i].to];

            if (kDoll[i].to)
                sBody.len[i] = sqrtf((b->xw - a->xw) * (b->xw - a->xw) + (b->yw - a->yw) * (b->yw - a->yw) + (b->zw - a->zw) * (b->zw - a->zw)) / link->actor.scale.x;
        }
    }
    /* What he carries on his back stays, and the shield he holds up; the bones keep his cap */
    if (limbIndex == LIMB_SHEATH && !sBody.apart)
        return;
    if (limbIndex == LIMB_R_HAND && (link->stateFlags1 & P1_SHIELDING) && !sBody.apart)
        return;
    *dList = NULL;
}

static void Body_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Body_On(CHAOS_SLINKY_LINK) && sBody.coilSet)
        Body_DrawSlinky(play);
    if (Body_On(CHAOS_TOY_BRICK_LINK))
        Body_DrawToy(play);
    if (Body_On(CHAOS_SKELETON_LINK))
        Body_DrawBones(play);
    if (Body_On(CHAOS_GLASS_LINK))
        Body_DrawGlass(play);
    if (Body_On(CHAOS_SNAIL_SHELL))
        Body_DrawSnail(play, link);
    if (Body_On(CHAOS_RUNAWAY_LEGS) && sBody.legsAway && sBody.legsSet)
        Body_DrawLegs(play);
}

const ChaosPart kZanyBody = {
    .canPick    = Body_CanPick,
    .start      = Body_Start,
    .update     = Body_Update,
    .newScene   = Body_NewScene,
    .preDraw    = Body_PreDraw,
    .linkMatrix = Body_LinkMatrix,
    .limb       = Body_Limb,
    .drawWorld  = Body_DrawWorld,
};
