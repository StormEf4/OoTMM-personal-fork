/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * what becomes of Link's body. Popcorn Belly, Top-Heavy, Moth Brain, Sponge
 * Link, Cuckoo Clock, Inchworm, Goldfish Brain and Shaken Soda.
 *
 * Moth Brain and Popcorn Belly need fires: where the area has too few, two
 * torches of the pack's own stand around.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include <combo/enemy_actor_layout.h>

#define KERNELS         26              /* Popcorn Belly */
#define POP_FRAMES      (FPS * 3 / 2)
#define TORCHES         2
#define TORCH_HIGH      56.f
#define DAZZLED         (4 * FPS)       /* Moth Brain: how long he has enough of lights after one burned him */
#define TIP_AFTER       5               /* Top-Heavy: frames he stands still before he goes over */
#define ROCK_UP         0x2a00          /* ...and how far he has to rock */
#define CLOUD_EVERY     (11 * FPS)      /* Sponge Link: its little rain cloud */
#define CLOUD_RAIN      (6 * FPS)
#define JET_FRAMES      16
#define CUCKOO_EVERY    (10 * FPS)
#define CUCKOO_FRAMES   34
#define CUCKOO_REACH    78.f
#define WORM_STEP       26              /* Inchworm: frames from fold to fold */
#define FORGET_EVERY    (8 * FPS)       /* Goldfish Brain */
#define FORGET_LOOK     (2 * FPS)
#define FORGET_STROLL   (3 * FPS)
#define BLOW_FRAMES     (5 * FPS / 2)   /* Shaken Soda */

static struct
{
    u16         frames;
    WildLimbs   limbs;
    MtxF        chest;                  /* Where his chest and his head are, as drawn */
    MtxF        head;
    u8          chestSet;
    u8          headSet;
    Vec3f       torch[TORCHES];
    u8          torchOn[TORCHES];
    /* Popcorn Belly */
    f32         heat;
    u8          pop;
    WildGlide   shove;
    LoonyBit    kernels[KERNELS];
    /* Top-Heavy */
    u8          moved;                  /* Frames he has been going */
    u8          still;
    u8          down;
    f32         over;                   /* 0 on his feet, 1 on his head */
    f32         rock;
    f32         rockV;
    /* Moth Brain */
    u8          dazzled;
    u8          drawn;                  /* A light has him */
    Vec3f       light;
    /* Sponge Link */
    f32         wet;
    Vec3f       cloud;
    u16         cloudWait;
    u8          jet;
    s16         jetYaw;
    /* Cuckoo Clock */
    u16         cuckooWait;
    u8          cuckoo;
    f32         out;                    /* How far the bird is */
    /* Inchworm */
    u8          worm;
    f32         arch;
    /* Goldfish Brain */
    u16         forgetWait;
    u8          look;
    u8          stroll;
    s16         strollYaw;
    /* Shaken Soda */
    u8          shakes;
    u16         calm;
    u8          blow;
    s16         blowYaw;
    s16         blowTurn;
    Vec3f       cap;                    /* His hat, off and away */
    Vec3f       capV;
    u8          capOn;
}
sBody;

static int Body_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Lights
 */
static void Body_Torches(PlayState* play, Player* link)
{
    for (int i = 0; i < TORCHES; ++i)
    {
        if (sBody.torchOn[i] && Pack_DistXZ(&sBody.torch[i], &link->actor.world.pos) < 900.f)
            continue;
        sBody.torchOn[i] = 0;
        if (sBody.frames % 10 == i * 5 && Zany_SpotSeen(play, 170.f, 380.f, &sBody.torch[i]))
        {
            sBody.torchOn[i] = 1;
            Pack_Burst(&sBody.torch[i], PART_SMOKE, 6, 3.f, 0xd0c8c0b0);
            PlaySound(SFX_IGNITE);
        }
    }
}

/* The nearest light: a flame (or a fairy too). How far it is, `range` if there's none in it */
static f32 Body_Light(PlayState* play, Player* link, f32 range, int fairies, Vec3f* out)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_BG, ACTORCAT_ITEMACTION };
    Vec3f at;
    f32 best;
    f32 d;

    best = range;
    for (int i = 0; i < TORCHES; ++i)
    {
        d = Pack_DistXZ(&sBody.torch[i], &link->actor.world.pos);
        if (sBody.torchOn[i] && d < best)
        {
            best = d;
            *out = sBody.torch[i];
            out->y += TORCH_HIGH;
        }
    }
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            at = a->world.pos;
            if (a->id == ACTOR_OBJ_SYOKUDAI && ((EnemyNativeTorch*)a)->litTimer)
                at.y += 52.f;
            else if (!fairies || a->id != ACTOR_EN_ELF || a == LINK_FAIRY(link))
                continue;
            d = Pack_DistXZ(&at, &link->actor.world.pos);
            if (d >= best || fabsf(at.y - link->actor.world.pos.y) > 130.f || Pack_Blocked(play, &link->actor.world.pos, &at))
                continue;
            best = d;
            *out = at;
        }
    }
    return best;
}

static void Body_DrawTorches(PlayState* play)
{
    MtxF f;
    Vec3f at;

    K3_Begin(play, 0);
    for (int i = 0; i < TORCHES; ++i)
    {
        if (!sBody.torchOn[i] || Pack_Outside(play, &sBody.torch[i], 60.f))
            continue;
        K3_Frame(&f, &sBody.torch[i], 0, i * 0x5000, 0, 1.f);
        K3_Model(K3M_TALL_TORCH, &f, 0);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < TORCHES; ++i)
    {
        if (!sBody.torchOn[i] || Pack_Outside(play, &sBody.torch[i], 60.f))
            continue;
        at = sBody.torch[i];
        at.y += TORCH_HIGH;
        Zany_Fire(&at, 0.42f, sBody.frames, i * 0x3700);
        K3_Pool(&sBody.torch[i], 130.f, 0xffa04058);
    }
}

/*
 * Popcorn Belly
 */
static void Body_Popcorn(PlayState* play, Player* link)
{
    Vec3f at;
    f32 d;
    f32 speed;
    s16 yaw;

    Loony_Bits(play, sBody.kernels, KERNELS, 0.45f);
    if (!gChaosState.ctrl)
        return;
    at = link->bodyPartsPos[BP_WAIST];
    if (sBody.pop)
    {
        sBody.pop--;
        sBody.heat = (f32)sBody.pop / POP_FRAMES;
        if (sBody.pop % 3 == 0)
        {
            /* Out it comes, and he goes the other way */
            yaw = (s16)Pack_Rand(0x10000);
            speed = Pack_RandF(4.f, 7.5f);
            sBody.shove.x -= Math_SinS(yaw) * speed;
            sBody.shove.z -= Math_CosS(yaw) * speed;
            for (int i = 0; i < 3; ++i)
                Loony_Toss(sBody.kernels, KERNELS, &at, yaw, 0x1800, Pack_RandF(4.f, 9.f), Pack_RandF(5.f, 11.f), 0);
            Pack_Burst(&at, PART_SMOKE, 2, 2.f, 0xfff8e0a0);
            Pack_Tone(NA_SE_EN_AWA_BREAK, Pack_Rand(9) - 2);
            if (gPackEv.ground && (sBody.pop % 9) == 0)
                Zany_Launch(link, 5.f);
        }
        Wild_Glide(link, &sBody.shove, 0.84f, 0.6f);
        return;
    }
    Wild_Glide(link, &sBody.shove, 0.8f, 0.6f);
    /* Running warms it up, a fire does in no time */
    if (LINK_SPEED(link) > 4.f && gPackEv.ground)
        sBody.heat += 1.f / (4 * FPS);
    else
        sBody.heat -= 1.f / (6 * FPS);
    d = Body_Light(play, link, 100.f, 0, &at);
    if (d < 100.f || link->isBurning)
        sBody.heat += 1.f / (FPS * 5 / 4);
    sBody.heat = Wild_Clamp(sBody.heat, 0.f, 1.f);
    if (sBody.heat > 0.35f)
    {
        /* It sizzles, one goes off early */
        if (sBody.frames % (sBody.heat > 0.7f ? 7 : 13) == 0)
        {
            Pack_Tone(SFX_POP, Pack_Rand(6) - 3);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 1, 1.5f, 0xffffff70);
        }
        Pack_Sign(NULL, SIGN_LIGHT, 20.f + 18.f * sBody.heat, 0, 0xff602000 | (u32)(0x60 * sBody.heat), 0xffc04000 | (u32)(0x70 * sBody.heat));
    }
    if (sBody.heat < 1.f)
        return;
    sBody.pop = POP_FRAMES;
    Pack_Note(play, "POP! POP! POP!", 0xfff0a0ff);
    PlaySound(SFX_EXPLOSION);
    Pack_Voice(link, VOICE_SURPRISE);
}

static void Body_DrawPopcorn(PlayState* play)
{
    MtxF f;
    LoonyBit* b;

    K3_Begin(play, 0);
    for (int i = 0; i < KERNELS; ++i)
    {
        b = &sBody.kernels[i];
        if (!b->left || (b->left < 15 && (b->left & 1)))
            continue;
        K3_Frame(&f, &b->pos, (s16)(b->yaw + b->vel.y * 0x700), b->yaw, 0, 1.5f + 0.1f * (i & 3));
        K3_Model(K3M_POPCORN, &f, 0);
    }
}

/*
 * Top-Heavy
 */
static void Body_Tip(PlayState* play, Player* link)
{
    Input* input;
    f32 push;

    input = Wild_Input(play);
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sBody.down = sBody.moved = 0;
        sBody.over *= 0.7f;
        return;
    }
    if (!sBody.down)
    {
        sBody.over *= 0.72f;
        if (LINK_SPEED(link) > 2.5f && sBody.moved < 100)
            sBody.moved++;
        if (LINK_SPEED(link) > 0.8f || !Pack_Standing(link))
        {
            sBody.still = 0;
            return;
        }
        if (sBody.moved < 8 || ++sBody.still < TIP_AFTER)
            return;
        sBody.down = 1;
        sBody.rock = 0.f;
        sBody.rockV = Pack_Rand(2) ? 500.f : -500.f;
        Pack_Voice(link, VOICE_FALL);
        return;
    }
    Brawl_BlockInput(input);
    LINK_SPEED(link) = 0.f;
    if (sBody.over < 0.995f)
    {
        sBody.over += 0.03f + sBody.over * 0.14f;
        if (sBody.over < 1.f)
            return;
        sBody.over = 1.f;
        PlaySound(SFX_THUD);
        PlaySound(NA_SE_PL_WALK_SAND);
        Pack_Quake(play, 2, 6);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 8, 3.f, 0xe0c890c0);
        Pack_Note(play, "DONK!", 0xffd070ff);
        return;
    }
    /* A pendulum on his head: only pushes in time with it add up */
    push = input->rel.stick_x * 1.45f;
    sBody.rockV = (sBody.rockV + push - sBody.rock * 0.045f) * 0.985f;
    if ((sBody.rock > 0.f) != (sBody.rock + sBody.rockV > 0.f) && fabsf(sBody.rockV) > 260.f)
    {
        Pack_Tone(NA_SE_PL_WALK_SAND, 0);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 2, 2.f, 0xe0c890a0);
    }
    sBody.rock += sBody.rockV;
    if (fabsf(sBody.rock) < ROCK_UP)
        return;
    sBody.down = sBody.moved = sBody.still = 0;
    PlaySound(NA_SE_PL_JUMP_SAND);
    PlaySound(SFX_BOX);
    Pack_Note(play, "Up again!", 0xa0ff90ff);
    Pack_Burst(&link->actor.world.pos, PART_STAR, 8, 4.f, 0xffe080ff);
}

static void Body_TipMatrix(void)
{
    f32 p;
    f32 t;
    f32 y;
    f32 z;
    s16 pitch;

    if (sBody.over < 0.02f)
        return;
    if (sBody.over > 0.6f)
    {
        Matrix_Translate(0.f, 900.f * THICK, 0.f, MTXMODE_APPLY);
        Matrix_RotateZS((s16)-sBody.rock, MTXMODE_APPLY);
        Matrix_Translate(0.f, -900.f * THICK, 0.f, MTXMODE_APPLY);
    }
    /* Over his feet down to the ground, then up over his head */
    p = sBody.over > 1.f ? 2.f : sBody.over * 2.f;
    pitch = (s16)(u16)(p * 0x4000);
    if (p < 1.f)
        Loony_Lay(500.f * p, 0.f, pitch);
    else
    {
        t = p - 1.f;
        y = -4900.f * Math_CosS(pitch);
        z = 4900.f * (1.f - Math_SinS(pitch)) - 5200.f * t;
        Loony_Lay(y + 500.f * (1.f - t), z, pitch);
    }
}

static void Body_TipLimb(int limb, Vec3s* rot)
{
    f32 k;
    s16 wave;
    int side;

    k = Wild_Clamp(sBody.over * 1.6f - 0.6f, 0.f, 1.f);
    if (k <= 0.f)
        return;
    side = Loony_Side(limb);
    wave = (s16)(Math_SinS((s16)(sBody.frames * 0x1100 + side * 0x2000)) * 0x900);
    switch (limb)
    {
    case LIMB_HEAD:
        rot->z -= (s16)(0x2000 * k);
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        Loony_Bend(rot, 0, -side * 0x1800, 0x5000 + wave, k);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        Loony_Bend(rot, 0, 0, 0x1000 - wave, k);
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        Loony_Bend(rot, 0, side * 0x800, -0x800 + wave, k);
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        Loony_Bend(rot, 0, 0, 0x1400 + wave, k);
        break;
    }
}

/*
 * Moth Brain
 */
static void Body_Moth(PlayState* play, Player* link)
{
    f32 d;

    if (sBody.dazzled)
        sBody.dazzled--;
    sBody.drawn = 0;
    if (!gChaosState.ctrl || sBody.dazzled || !Pack_Free(link))
        return;
    d = Body_Light(play, link, 420.f, 1, &sBody.light);
    if (d >= 420.f)
        return;
    sBody.drawn = 1;
    /* His legs do it by themselves; far from it he can still pull the other way a little */
    if (d < 260.f)
        Brawl_StickWorld(play, Wild_Input(play), Wild_Yaw(&link->actor.world.pos, &sBody.light), d > 90.f ? 78.f : 60.f);
    else
        Brawl_Push(link, Wild_Yaw(&link->actor.world.pos, &sBody.light), 3.4f);
    if (sBody.frames % 9 == 0)
        PlaySound(NA_SE_EN_KAICHO_FLUTTER);
    if (d > 34.f)
        return;
    sBody.dazzled = DAZZLED;
    if (sBody.light.y - link->actor.world.pos.y < 30.f)
        return;
    Zany_Burn(play, link, QUARTER_HEART);
    ChaosBase_Fling(Wild_Yaw(&sBody.light, &link->actor.world.pos), 10.f, 9);
    Pack_Note(play, "Bzzt! So pretty...", 0xffd060ff);
    Pack_Burst(&sBody.light, PART_FLAME, 8, 4.f, 0xffa040ff);
}

static void Body_DrawMoth(PlayState* play, Player* link)
{
    MtxF g;
    s16 flap;
    s16 sway;
    f32 k;

    k = THICK;
    sway = (s16)(Math_SinS((s16)(sBody.frames * (sBody.drawn ? 0x1900 : 0x500))) * (sBody.drawn ? 0x500 : 0x300));
    if (sBody.headSet)
    {
        /* What feels the light, on his brow; the ones that want it lean its way */
        K3_ModelR(K3M_MOTH_FEELER, &sBody.head, 640.f, -860.f, 130.f, (s16)(0x8000 + sway), -0x4000, 0, 100.f, 100.f, 100.f, 0);
        K3_ModelR(K3M_MOTH_FEELER, &sBody.head, 640.f, -860.f, -130.f, (s16)(0x8000 - sway), -0x4000, 0, -100.f, 100.f, 100.f, 0);
    }
    if (!sBody.chestSet)
        return;
    flap = (s16)(Math_SinS((s16)(sBody.frames * (sBody.drawn ? 0x3000 : 0x700))) * (sBody.drawn ? 0x2000 : 0xa00));
    for (int i = -1; i <= 1; i += 2)
    {
        Zany_Sub(&g, &sBody.chest, 760.f * k, -330.f * k, 60.f * i * k, (s16)(-i * (0xa00 + flap)), 0, 0, 1.f);
        K3_ModelR(K3M_BUTTER_WING, &g, 0.f, 0.f, 0.f, 0, -0x4000, 0, 260.f * i * k, 260.f * k, 230.f * k, 0xc8a070ff);
    }
}

/*
 * Sponge Link
 */
static void Body_Sponge(PlayState* play, Player* link)
{
    Vec3f at;
    Vec3f vel;
    f32 cap;
    s16 yaw;

    if (sBody.jet)
        sBody.jet--;
    if (!gChaosState.ctrl)
        return;
    if ((link->stateFlags1 & P1_WATER) || (gPackEv.ground && (link->actor.bgCheckFlags & BGCHECKFLAG_WATER) && link->actor.depthInWater > 4.f))
        sBody.wet += 1.f / (FPS * 2);
    /* A cloud of his own, for where there's no water */
    if (sBody.cloudWait)
    {
        sBody.cloudWait--;
        if (!sBody.cloudWait)
            sBody.cloudWait = CLOUD_EVERY + CLOUD_RAIN;
        if (sBody.cloudWait == CLOUD_RAIN)
        {
            sBody.cloud = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), 200.f, TALL + 70.f);
            PlaySound(NA_SE_EV_LIGHTNING);
        }
        if (sBody.cloudWait <= CLOUD_RAIN)
        {
            yaw = Wild_Yaw(&sBody.cloud, &link->actor.world.pos);
            cap = Pack_DistXZ(&sBody.cloud, &link->actor.world.pos);
            if (cap > 6.f)
            {
                sBody.cloud.x += Math_SinS(yaw) * 5.2f;
                sBody.cloud.z += Math_CosS(yaw) * 5.2f;
            }
            sBody.cloud.y += (link->actor.world.pos.y + TALL + 70.f - sBody.cloud.y) * 0.1f;
            at = sBody.cloud;
            at.x += Pack_RandF(-32.f, 32.f);
            at.z += Pack_RandF(-32.f, 32.f);
            vel.x = vel.z = 0.f;
            vel.y = -7.f;
            Pack_Particle(&at, &vel, PART_DROP, 14, 0x90c8ffff);
            if (sBody.cloudWait % 8 == 0)
                PlaySound(NA_SE_EV_WATERDROP);
            if (cap < 42.f)
                sBody.wet += 1.f / (FPS * 5 / 2);
        }
    }
    sBody.wet = Wild_Clamp(sBody.wet - 1.f / (40 * FPS), 0.f, 1.f);
    if (sBody.wet > 0.15f)
    {
        /* Heavy, and dripping all over */
        cap = 6.2f - 3.9f * sBody.wet;
        if (gPackEv.ground && LINK_SPEED(link) > cap)
            LINK_SPEED(link) = cap;
        if (sBody.frames % 4 == 0)
        {
            at = link->bodyPartsPos[BP_WAIST];
            at.x += Pack_RandF(-9.f, 9.f);
            at.z += Pack_RandF(-9.f, 9.f);
            vel.x = vel.z = 0.f;
            vel.y = -1.f;
            Pack_Particle(&at, &vel, PART_DROP, 12, 0xa0d8ffff);
        }
        if (sBody.frames % 23 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_BUBBLE, 1, 1.5f, 0xf0f8ffff);
        if (LINK_SPEED(link) > 1.f && sBody.frames % 12 == 0)
            PlaySound(NA_SE_PL_WALK_WATER1);
        Pack_Sign(NULL, SIGN_STRIP, 9.f + 8.f * sBody.wet, 0, 0x2860a040, 0xa0d8ff60);
    }
    if (!gPackEv.hit)
        return;
    if (sBody.wet < 0.2f)
    {
        PlaySound(NA_SE_PL_FACE_UP);
        return;
    }
    /* Squeezed: out of his front, all of it, and he goes the other way */
    sBody.jet = JET_FRAMES;
    sBody.jetYaw = link->actor.shape.rot.y;
    ChaosBase_Fling(sBody.jetYaw + 0x8000, 10.f + 16.f * sBody.wet, JET_FRAMES);
    ChaosBase_SafeFall();
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 190.f
            && ABS((s16)(Wild_Yaw(&link->actor.world.pos, &a->world.pos) - sBody.jetYaw)) < 0x1a00)
            Brawl_Knock(a, sBody.jetYaw, 130.f);
    }
    Pack_Note(play, "SQUISH!", 0x90d8ffff);
    PlaySound(NA_SE_EV_DIVE_WATER);
    PlaySound(NA_SE_EV_FOUNTAIN & ~0x800);
}

static void Body_DrawSponge(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f p[8];
    Vec3f v;
    f32 k;
    f32 t;
    f32 squeeze;

    if (sBody.jet == JET_FRAMES)
        sBody.wet = 0.f;
    if (sBody.chestSet)
    {
        /* Darker and rounder the more is in it */
        k = 0.92f + 0.75f * sBody.wet;
        squeeze = sBody.jet ? 0.5f + 0.5f * (1.f - (f32)sBody.jet / JET_FRAMES) : 1.f;
        /* Soft: it bulges with every step, and after a squeeze */
        t = Math_SinS((s16)(sBody.frames * 0x1800)) * (sBody.jet ? 0.12f : LINK_SPEED(link) > 0.5f ? 0.03f + 0.05f * sBody.wet : 0.015f);
        K3_Begin(play, 0);
        K3_ModelR(K3M_SPONGE_BODY, &sBody.chest, 480.f * THICK, 0.f, 0.f, 0x4000, 0, 0, 74.f * THICK * (1.f + 0.2f * sBody.wet - t), 88.f * THICK * k * (1.f + t), 100.f * THICK * k * squeeze * (1.f + t),
            Loony_Mix(0xffe058ff, 0xb08828ff, sBody.wet));
    }
    K3_Begin(play, 0);
    if (sBody.cloudWait && sBody.cloudWait <= CLOUD_RAIN && !Pack_Outside(play, &sBody.cloud, 60.f))
    {
        t = Wild_Clamp((sBody.cloudWait < CLOUD_RAIN / 2 ? sBody.cloudWait : CLOUD_RAIN - sBody.cloudWait) / 12.f, 0.f, 1.f);
        K3_Frame(&f, &sBody.cloud, 0, (s16)(sBody.frames * 0x60), 0, 0.8f * t);
        K3_Model(K3M_THUNDERCLOUD, &f, 0x8898b8ff);
    }
    if (!sBody.jet)
        return;
    /* The jet, falling as it goes */
    K3_Begin(play, 1);
    t = 1.f - (f32)sBody.jet / JET_FRAMES;
    v = link->actor.world.pos;
    v.y += TALL * 0.5f;
    for (int i = 0; i < 8; ++i)
    {
        k = (f32)i / 7.f;
        p[i] = Pack_Ahead(&v, sBody.jetYaw, 14.f + 170.f * k * (0.4f + 0.6f * t), 4.f * k * 7.f - 46.f * k * k);
    }
    K3_Ribbon(p, 8, 26.f * (1.f - t) + 6.f, 90.f * (1.f - t) + 10.f, 0xb8e8ffe0);
    K3_Ribbon(p, 8, 14.f * (1.f - t) + 3.f, 50.f * (1.f - t) + 5.f, 0xffffffd0);
    for (int i = 2; i < 8; i += 2)
    {
        v.x = Pack_RandF(-3.f, 3.f);
        v.y = Pack_RandF(0.f, 4.f);
        v.z = Pack_RandF(-3.f, 3.f);
        Pack_Particle(&p[i], &v, PART_DROP, 14, 0xc0ecffff);
    }
}

/*
 * Cuckoo Clock
 */
static void Body_Cuckoo(PlayState* play, Player* link)
{
    Vec3f at;
    s16 yaw;

    if (!gChaosState.ctrl)
    {
        sBody.cuckoo = 0;
        sBody.out = 0.f;
        return;
    }
    if (!sBody.cuckoo)
    {
        if (sBody.cuckooWait)
        {
            sBody.cuckooWait--;
            if (sBody.cuckooWait % FPS == 0)
                Pack_Tone(NA_SE_SY_METRONOME, sBody.cuckooWait > 3 * FPS ? (sBody.cuckooWait / FPS & 1 ? 0 : -3) : 5);
            return;
        }
        if (!Pack_Free(link))
            return;
        sBody.cuckoo = CUCKOO_FRAMES;
        PlaySound(NA_SE_EV_WOODDOOR_OPEN);
        return;
    }
    sBody.cuckoo--;
    yaw = link->actor.shape.rot.y;
    if (sBody.cuckoo == CUCKOO_FRAMES - 5)
    {
        PlaySound(NA_SE_EV_JUMP_CONC);
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
        Pack_Note(play, "CUCKOO!", 0xffe070ff);
        at = Pack_Ahead(&link->actor.world.pos, yaw, CUCKOO_REACH, TALL * 0.4f);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (!Pack_LiveEnemy(a) || Pack_DistXZ(&a->world.pos, &at) > 70.f || fabsf(a->world.pos.y - at.y) > 90.f)
                continue;
            Wild_Hit(play, a);
            Brawl_Knock(a, yaw, 130.f);
            PlaySound(SFX_HAMMER);
        }
        EACH_ACTOR(a, play, ACTORCAT_PROP)
        {
            if (Wild_IsPot(a) && Pack_DistXZ(&a->world.pos, &at) < 60.f)
                Wild_Hit(play, a);
        }
        Pack_Burst(&at, PART_STAR, 8, 5.f, 0xffe070ff);
    }
    /* What throws a bird out ahead throws him back */
    if (sBody.cuckoo == CUCKOO_FRAMES - 9 && Pack_Free(link))
    {
        ChaosBase_Fling(yaw + 0x8000, 11.f, 8);
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        Pack_Trip(play, link);
        PlaySound(SFX_THUD);
    }
    if (sBody.cuckoo > CUCKOO_FRAMES - 4)
        sBody.out = 0.f;
    else if (sBody.cuckoo > 10)
        sBody.out += (1.f - sBody.out) * 0.5f;
    else
        sBody.out *= 0.72f;
    if (sBody.cuckoo)
        return;
    sBody.cuckooWait = CUCKOO_EVERY - CUCKOO_FRAMES;
    PlaySound(NA_SE_EV_DOOR_CLOSE);
}

static void Body_DrawCuckoo(PlayState* play, Player* link)
{
    MtxF f;
    MtxF g;
    MtxF d;
    Vec3f from;
    Vec3f bird;
    f32 open;
    f32 k;
    f32 swing;
    s16 yaw;
    s16 bob;

    if (!sBody.chestSet)
        return;
    k = THICK;
    open = sBody.cuckoo ? Wild_Clamp(sBody.cuckoo > 10 ? (CUCKOO_FRAMES - sBody.cuckoo) / 4.f : sBody.cuckoo / 6.f, 0.f, 1.f) : 0.f;
    K3_Begin(play, 0);
    Loony_OnChest(K3M_CLOCK_FACE, &sBody.chest, 720.f, 330.f, 0.f, 0.62f, 0.62f, 0.8f, 0);
    /* The minute hand goes around to the next one, a jump each second */
    K3_ModelR(K3M_CLOCK_HAND, &sBody.chest, 720.f * k, 425.f * k, 0.f, -0x4000, (s16)(-0x4000 + sBody.cuckooWait / (FPS / 2) * (0x10000 / (CUCKOO_EVERY / (FPS / 2)))), 0, 58.f * k, 58.f * k, 80.f * k, 0);
    /* The pendulum behind him, and the weights at his hips: one goes up as the other goes down */
    swing = Math_SinS((s16)(sBody.frames * (0x8000 / FPS)));
    K3_ModelR(K3M_CLOCK_SWING, &sBody.chest, 150.f * k, -520.f * k, 0.f, -0x4000, (s16)(-0x4000 + swing * 0xf00), 0, 66.f * k, 66.f * k, 66.f * k, 0);
    for (int i = -1; i <= 1; i += 2)
        K3_ModelR(K3M_CLOCK_WEIGHT, &sBody.chest, (60.f + i * 170.f * (0.5f - (f32)sBody.cuckooWait / CUCKOO_EVERY)) * k, -120.f * k, 560.f * i * k, -0x4000, (s16)(-0x4000 - swing * 0x300), 0, 46.f * k, 46.f * k, 46.f * k, 0);
    /* The doors, under it: a leaf to each side */
    for (int i = -1; i <= 1; i += 2)
    {
        Zany_Sub(&g, &sBody.chest, 30.f * k, 350.f * k, 260.f * i * k, 0, 0, 0, 1.f);
        Matrix_Push();
        Matrix_Put(&g);
        Matrix_RotateXS((s16)(i * open * 0x5800), MTXMODE_APPLY);
        Matrix_Get(&d);
        Matrix_Pop();
        K3_ModelR(K3M_CUCKOO_DOOR, &d, 0.f, 0.f, 0.f, -0x4000, -0x4000, 0, -52.f * i * k, 52.f * k, 52.f * k, 0);
    }
    if (!sBody.cuckoo || sBody.out <= 0.02f)
        return;
    from.x = sBody.chest.xw;
    from.y = sBody.chest.yw + 3.f;
    from.z = sBody.chest.zw;
    yaw = link->actor.shape.rot.y;
    bob = (s16)(Math_SinS((s16)(sBody.cuckoo * 0x2400)) * 0x900);
    from = Pack_Ahead(&from, yaw, 4.f, 0.f);
    bird = Pack_Ahead(&from, yaw, CUCKOO_REACH * sBody.out, 5.f * sBody.out + Math_SinS(bob) * 6.f);
    K3_Frame(&f, &from, (s16)(0x4000 - 5.f * 0xa0), yaw, 0, 1.f);
    K3_ModelR(K3M_COIL, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.2f, Pack_Dist(&from, &bird) * 0.1f, 1.2f, 0);
    bird.y -= 9.f;
    K3_Frame(&f, &bird, 0, yaw, bob, 0.72f);
    K3_Cucco(&f, (s16)(Math_SinS((s16)(sBody.cuckoo * 0x3000)) * 0x3000), 0xfff4d8ff);
}

/*
 * Inchworm
 */
static void Body_Worm(PlayState* play, Player* link)
{
    Input* input;
    f32 want;
    f32 push;

    if (!gChaosState.ctrl || !Pack_Standing(link))
    {
        sBody.arch *= 0.8f;
        return;
    }
    input = Wild_Input(play);
    if (Brawl_StickAmount(input) > 14.f || sBody.worm % WORM_STEP)
    {
        if (Brawl_StickAmount(input) > 14.f)
        {
            Math_ScaledStepToS(&LINK_YAW(link), Brawl_StickYaw(play, input), 0x480);
            Brawl_Turn(link, LINK_YAW(link));
        }
        sBody.worm = (sBody.worm + 1) % WORM_STEP;
    }
    want = 0.5f - 0.5f * Math_CosS((s16)(sBody.worm * (0x10000 / WORM_STEP)));
    /* The lurch: as he stretches out */
    push = want < sBody.arch ? (sBody.arch - want) * 118.f : 0.f;
    if (push > 0.f)
        Pack_Push(Math_SinS(LINK_YAW(link)) * push, Math_CosS(LINK_YAW(link)) * push);
    sBody.arch = want;
    if (sBody.worm == WORM_STEP / 2 + 1)
        PlaySound(NA_SE_PL_FACE_UP);
    if (sBody.worm == WORM_STEP - 2)
    {
        PlaySound(NA_SE_EN_AWA_BOUND);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 2, 2.f, 0xd0c8a890);
    }
    Brawl_SetStick(input, 0, 0);
    LINK_SPEED(link) = 0.f;
}

static void Body_WormLimb(int limb, Vec3s* rot)
{
    f32 k;

    k = sBody.arch;
    switch (limb)
    {
    case LIMB_UPPER:
        rot->y -= (s16)(0x2800 * k);
        break;
    case LIMB_HEAD:
        rot->z -= (s16)(0x3400 + 0x1c00 * k);
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        Loony_Rot(rot, 0, 0, (s16)(0x1000 + 0x1000 * k));
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        Loony_Rot(rot, 0, 0, 0);
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        Loony_Rot(rot, 0, 0, (s16)(-0x2a00 * k));
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        Loony_Rot(rot, 0, 0, 0x200);
        break;
    case LIMB_L_FOOT:
    case LIMB_R_FOOT:
        Loony_Rot(rot, 0, 0, (s16)(-0x1000 - 0x2000 * k));
        break;
    }
}

/*
 * Goldfish Brain
 */
static void Body_Forget(PlayState* play, Player* link)
{
    static const char* const kWhat[] = { "Where was I?", "Who am I?", "Ooh, a castle!", "Hello! ...Hello!", "What was that?", "Is this food?" };
    Input* input;

    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sBody.look = sBody.stroll = 0;
        return;
    }
    input = Wild_Input(play);
    if (sBody.look)
    {
        sBody.look--;
        Brawl_BlockInput(input);
        LINK_SPEED(link) *= 0.6f;
        if (sBody.look % 20 == 10)
            PlaySound(NA_SE_PL_IN_BUBBLE);
        if (!sBody.look)
        {
            /* Anywhere but where he was going */
            sBody.stroll = FORGET_STROLL;
            sBody.strollYaw = link->actor.shape.rot.y + 0x4000 + (s16)Pack_Rand(0x8000);
        }
        return;
    }
    if (sBody.stroll)
    {
        sBody.stroll--;
        Brawl_BlockInput(input);
        sBody.strollYaw += (s16)(Math_SinS((s16)(sBody.frames * 0x400)) * 0x180);
        Brawl_StickWorld(play, input, sBody.strollYaw, 44.f);
        if (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)
            sBody.strollYaw += 0x3000;
        if (!sBody.stroll)
        {
            Pack_Note(play, "Oh, right!", 0xa0ff90ff);
            PlaySound(SFX_POP);
        }
        return;
    }
    if (sBody.forgetWait)
    {
        sBody.forgetWait--;
        return;
    }
    sBody.forgetWait = FORGET_EVERY - FORGET_LOOK - FORGET_STROLL;
    sBody.look = FORGET_LOOK;
    Pack_Note(play, kWhat[Pack_Rand(ARRAY_COUNT(kWhat))], 0xffb060ff);
    PlaySound(SFX_CANCEL);
}

static void Body_DrawBowl(PlayState* play)
{
    MtxF f;
    Vec3f at;
    s16 a;
    f32 k;
    f32 up;

    if (!sBody.headSet)
        return;
    k = THICK;
    /* The fish that does his thinking, around his head in its bowl */
    a = (s16)(sBody.frames * (sBody.look ? 0x900 : 0x300));
    at.x = 330.f;
    at.y = -470.f;
    at.z = 0.f;
    Matrix_Push();
    Matrix_Put(&sBody.head);
    Matrix_MultVec3f(&at, &at);
    Matrix_Pop();
    up = at.y;
    at = Pack_Ahead(&at, a, 13.5f * k, 3.f * Math_SinS((s16)(sBody.frames * 0x280)));
    K3_Begin(play, 0);
    K3_Frame(&f, &at, 0, a, 0, 0.26f * k);
    K3_ModelR(K3M_TANK_FISH, &f, 0.f, 0.f, 0.f, 0, 0, (s16)(Math_SinS((s16)(sBody.frames * 0x1800)) * 0x400), 1.f, 1.f, 1.f, 0xff8020ff);
    K3_Begin(play, 1);
    at.x = 330.f;
    at.y = -470.f;
    at.z = 0.f;
    Matrix_Push();
    Matrix_Put(&sBody.head);
    Matrix_MultVec3f(&at, &at);
    Matrix_Pop();
    at.y = up;
    K3_Frame(&f, &at, 0, 0, 0, 1.f);
    K3_ModelR(K3M_AIR_BUBBLE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.88f * k, 0.8f * k, 0.88f * k, 0x90d8f060);
}

/*
 * Shaken Soda
 */
static void Body_Soda(PlayState* play, Player* link)
{
    static const char* const kNotes[] = { "fizz...", "FIZZ!!" };
    Vec3f to;
    Vec3f back;
    Vec3f vel;
    f32 y;

    if (sBody.capOn)
    {
        sBody.capV.y -= 0.7f;
        sBody.cap.x += sBody.capV.x;
        sBody.cap.y += sBody.capV.y;
        sBody.cap.z += sBody.capV.z;
        if (sBody.cap.y < link->actor.world.pos.y - 60.f)
            sBody.capOn = 0;
    }
    if (!gChaosState.ctrl)
        return;
    if (!sBody.blow)
    {
        if (sBody.calm)
            sBody.calm--;
        else if (sBody.shakes)
        {
            sBody.shakes--;
            sBody.calm = 8 * FPS;
        }
        if (sBody.shakes && sBody.frames % (sBody.shakes > 1 ? 8 : 16) == 0)
        {
            back = link->bodyPartsPos[BP_HEAD];
            Pack_Burst(&back, PART_BUBBLE, 2, 2.f, 0xfff0d8ff);
            if (sBody.shakes > 1)
                PlaySound(NA_SE_EV_WATER_BUBBLE);
        }
        if (!gPackEv.rolled || Pack_Taken())
            return;
        sBody.shakes++;
        sBody.calm = 8 * FPS;
        PlaySound(NA_SE_EV_WATER_BUBBLE);
        if (sBody.shakes < 3)
        {
            Pack_Note(play, kNotes[sBody.shakes - 1], 0xffd0a0ff);
            return;
        }
        sBody.shakes = 0;
        sBody.blow = BLOW_FRAMES;
        sBody.blowYaw = link->actor.shape.rot.y;
        sBody.blowTurn = 0;
        sBody.cap = link->bodyPartsPos[BP_HEAD];
        sBody.capV.x = Pack_RandF(-3.f, 3.f);
        sBody.capV.z = Pack_RandF(-3.f, 3.f);
        sBody.capV.y = 15.f;
        sBody.capOn = 1;
        Pack_Note(play, "PSSSHHHHHH!", 0xffffffff);
        Pack_Voice(link, VOICE_SURPRISE);
        PlaySound(NA_SE_EN_AWA_BREAK);
        PlaySound(SFX_EXPLOSION);
        Pack_Quake(play, 3, 10);
        return;
    }
    /* Feet first, on what comes out of the top of him */
    sBody.blow--;
    if (sBody.blow % 13 == 0)
        sBody.blowTurn = (s16)(Pack_Rand(0xd00) - 0x680);
    if (Brawl_StickAmount(Wild_Input(play)) > 20.f)
        Math_ScaledStepToS(&sBody.blowYaw, Brawl_StickYaw(play, Wild_Input(play)), 0x240);
    sBody.blowYaw += sBody.blowTurn;
    to = Pack_Ahead(&link->actor.world.pos, sBody.blowYaw, 7.f + 11.f * sBody.blow / BLOW_FRAMES, 0.f);
    y = Pack_FloorAt(play, &to, 60.f);
    if (y < link->actor.world.pos.y - 500.f || Pack_Blocked(play, &link->actor.world.pos, &to))
    {
        sBody.blowYaw += 0x6000 + (s16)Pack_Rand(0x4000);
        PlaySound(SFX_THUD);
        Pack_Quake(play, 2, 5);
        to = link->actor.world.pos;
        y = Pack_FloorAt(play, &to, 60.f);
    }
    to.y += Wild_Clamp(y + 20.f + 13.f * Math_SinS((s16)(sBody.blow * 0x900)) - to.y, -9.f, 9.f);
    Zany_Carry(play, link, &to);
    Wild_Safe(link);
    Brawl_Turn(link, sBody.blowYaw);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && sBody.blow % 5 == 0 && Pack_Dist(&a->world.pos, &to) < 55.f)
        {
            Wild_Hit(play, a);
            Brawl_Knock(a, sBody.blowYaw, 90.f);
        }
    }
    back = Pack_Ahead(&to, sBody.blowYaw, -TALL, 9.f);
    vel.x = -Math_SinS(sBody.blowYaw) * 6.f + Pack_RandF(-2.f, 2.f);
    vel.z = -Math_CosS(sBody.blowYaw) * 6.f + Pack_RandF(-2.f, 2.f);
    vel.y = Pack_RandF(-1.f, 3.f);
    Pack_Particle(&back, &vel, PART_BUBBLE, 18, 0xfff4e0ff);
    if (sBody.blow % 4 == 0)
        PlaySound(NA_SE_EV_PASS_AIR);
    Pack_Sign(NULL, SIGN_STRIP, 16.f, 0, 0xc09060a0, 0xfff8e8d0);
    if (sBody.blow)
        return;
    Zany_Launch(link, 4.f);
    Pack_Trip(play, link);
    PlaySound(SFX_THUD);
    Pack_Burst(&to, PART_BUBBLE, 10, 4.f, 0xfff4e0ff);
}

static void Body_DrawSoda(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    f32 k;
    f32 shake;

    K3_Begin(play, 0);
    if (sBody.chestSet)
    {
        /* His chest is the can: it swells and rattles with every shake */
        shake = sBody.shakes ? 0.04f * sBody.shakes * Math_SinS((s16)(sBody.frames * 0x3800)) : 0.f;
        k = 100.f * THICK * (2.2f + 0.2f * sBody.shakes + shake);
        K3_ModelR(K3M_POP_CAN, &sBody.chest, 420.f * THICK, 0.f, 0.f, 0, 0, 0, 136.f * THICK * (1.f - shake), k, k, 0xe03838ff);
    }
    if (sBody.headSet && sBody.shakes && !sBody.blow)
    {
        /* Foam comes out from under his cap, more of it with every shake, and lifts it */
        for (int i = 0; i < 9; ++i)
        {
            s16 a = (s16)(i * 0x1c71);
            f32 s = (0.55f + 0.45f * Math_SinS((s16)(sBody.frames * 0x700 + i * 0x2e00))) * sBody.shakes;
            K3_Part(K3_BALL, &sBody.head, 60.f + 520.f * Math_CosS(a), -(620.f - 60.f * s), 540.f * Math_SinS(a), 190.f + 90.f * s, 170.f + 110.f * s, 190.f + 90.f * s, i & 1 ? 0xfff8ecff : 0xffecd0ff);
        }
    }
    if (sBody.capOn)
    {
        K3_Frame(&f, &sBody.cap, (s16)(sBody.frames * 0x1300), (s16)(sBody.frames * 0x700), 0, THICK);
        K3_Model(K3M_LINK_CAP, &f, Wild_TunicColor(link));
    }
    if (!sBody.blow)
        return;
    at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -TALL * 0.62f, 9.f);
    k = Wild_Clamp(sBody.blow / 14.f, 0.f, 1.f) * (0.9f + 0.1f * Math_SinS((s16)(sBody.frames * 0x2e00)));
    K3_Begin(play, 1);
    K3_Frame(&f, &at, -0x4000 - 0x200, link->actor.shape.rot.y, 0, 1.f);
    K3_ModelR(K3M_STEAM_PLUME, &f, 0.f, 0.f, 0.f, 0, (s16)(sBody.frames * 0x1300), 0, 0.62f * k, 0.95f * k, 0.62f * k, 0xffe8c8e8);
    K3_ModelR(K3M_STEAM_PLUME, &f, 0.f, 0.f, 0.f, 0, (s16)(-sBody.frames * 0xf00), 0, 0.92f * k, 0.8f * k, 0.92f * k, 0xffffff90);
}

/*
 * The hooks
 */
static int Body_CanPick(PlayState* play, int effect)
{
    return Loony_OwnBody(play);
}

static void Body_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_POPCORN_BELLY:
        sBody.heat = 0.25f;
        sBody.pop = 0;
        sBody.shove.x = sBody.shove.z = 0.f;
        memset(sBody.kernels, 0, sizeof(sBody.kernels));
        break;
    case CHAOS_TOP_HEAVY:
        sBody.moved = 20;
        sBody.still = sBody.down = 0;
        sBody.over = 0.f;
        break;
    case CHAOS_MOTH_BRAIN:
        sBody.dazzled = FPS;
        break;
    case CHAOS_SPONGE_LINK:
        sBody.wet = 0.1f;
        sBody.jet = 0;
        sBody.cloudWait = CLOUD_RAIN + 2 * FPS;
        break;
    case CHAOS_CUCKOO_CLOCK:
        sBody.cuckoo = 0;
        sBody.cuckooWait = 4 * FPS;
        sBody.out = 0.f;
        break;
    case CHAOS_INCHWORM:
        sBody.worm = 0;
        sBody.arch = 0.f;
        break;
    case CHAOS_GOLDFISH_BRAIN:
        sBody.look = sBody.stroll = 0;
        sBody.forgetWait = 3 * FPS;
        break;
    case CHAOS_SHAKEN_SODA:
        sBody.shakes = sBody.blow = sBody.capOn = 0;
        break;
    }
}

static void Body_NewScene(void)
{
    sBody.chestSet = sBody.headSet = sBody.pop = sBody.down = sBody.blow = sBody.capOn = sBody.cuckoo = sBody.look = sBody.stroll = 0;
    sBody.over = 0.f;
    if (sBody.cloudWait)
        sBody.cloudWait = CLOUD_EVERY;
    memset(sBody.torchOn, 0, sizeof(sBody.torchOn));
    memset(sBody.kernels, 0, sizeof(sBody.kernels));
}

static void Body_Update(PlayState* play, Player* link)
{
    sBody.frames++;
    if (Body_On(CHAOS_POPCORN_BELLY) || Body_On(CHAOS_MOTH_BRAIN))
        Body_Torches(play, link);
    if (Body_On(CHAOS_POPCORN_BELLY))
        Body_Popcorn(play, link);
    if (Body_On(CHAOS_TOP_HEAVY))
        Body_Tip(play, link);
    if (Body_On(CHAOS_MOTH_BRAIN))
        Body_Moth(play, link);
    if (Body_On(CHAOS_SPONGE_LINK))
        Body_Sponge(play, link);
    if (Body_On(CHAOS_CUCKOO_CLOCK))
        Body_Cuckoo(play, link);
    if (Body_On(CHAOS_INCHWORM))
        Body_Worm(play, link);
    if (Body_On(CHAOS_GOLDFISH_BRAIN))
        Body_Forget(play, link);
    if (Body_On(CHAOS_SHAKEN_SODA))
        Body_Soda(play, link);
}

static void Body_LinkMatrix(Actor* link, PlayState* play)
{
    Wild_LimbsBegin(&sBody.limbs);
    sBody.chestSet = sBody.headSet = 0;
    if (Body_On(CHAOS_TOP_HEAVY))
        Body_TipMatrix();
    if (Body_On(CHAOS_INCHWORM))
        Loony_Lay(350.f + 1500.f * sBody.arch, -2300.f + 900.f * sBody.arch, 0x4000);
    if (Body_On(CHAOS_SHAKEN_SODA) && sBody.blow)
        Loony_Lay(700.f, 2000.f, -0x4000);
    if (Body_On(CHAOS_SPONGE_LINK) && sBody.wet > 0.15f && LINK_SPEED((Player*)link) > 0.5f)
        Matrix_RotateZS((s16)(Math_SinS((s16)(sBody.frames * 0xa00)) * 0x500 * sBody.wet), MTXMODE_APPLY);
}

static void Body_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    f32 k;
    int side;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;
    side = Loony_Side(limbIndex);
    Wild_LimbEnter(&sBody.limbs, limbIndex);
    if (Body_On(CHAOS_INCHWORM))
        Body_WormLimb(limbIndex, rot);
    if (Body_On(CHAOS_TOP_HEAVY))
        Body_TipLimb(limbIndex, rot);
    if (Body_On(CHAOS_GOLDFISH_BRAIN) && limbIndex == LIMB_HEAD && sBody.look)
        rot->y += (s16)(Math_SinS((s16)(sBody.look * 0xc00)) * 0x2200);
    if (Body_On(CHAOS_CUCKOO_CLOCK) && limbIndex == LIMB_HEAD)
        rot->y += (s16)(Math_SinS((s16)(sBody.frames * (0x8000 / FPS))) * 0x700);
    if (Body_On(CHAOS_MOTH_BRAIN) && sBody.drawn && (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER))
        Loony_Rot(rot, 0, side * 0x300, (s16)(0x3c00 + Math_SinS((s16)(sBody.frames * 0x900 + side * 0x4000)) * 0x500));
    if (Body_On(CHAOS_SHAKEN_SODA) && sBody.blow)
    {
        wave = (s16)(Math_SinS((s16)(sBody.frames * 0x1700 + side * 0x2800)) * 0x900);
        if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x500, wave);
        else if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x3000, 0x4000 + wave);
        else if (limbIndex == LIMB_HEAD)
            rot->z -= 0x1000;
        else if (limbIndex == LIMB_HAT)
            *dList = NULL;
    }
    if (limbIndex == LIMB_UPPER)
    {
        K3_LimbFrame(&sBody.chest, pos, rot);
        sBody.chestSet = 1;
    }
    if (limbIndex == LIMB_HEAD)
    {
        sBody.headSet = Pack_HeadFrame(GET_PLAYER(play), &sBody.head, pos, rot);
        if (Body_On(CHAOS_TOP_HEAVY))
            Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, 1.24f, 1.24f, 1.24f);
    }
    if (Body_On(CHAOS_POPCORN_BELLY) && (limbIndex == LIMB_TORSO || limbIndex == LIMB_WAIST))
    {
        k = 1.05f + 0.4f * sBody.heat + (sBody.heat > 0.3f ? 0.04f * Math_SinS((s16)(sBody.frames * 0x3a00)) : 0.f);
        Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, 1.f, k * 1.08f, k);
    }
}

static void Body_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Body_On(CHAOS_POPCORN_BELLY) || Body_On(CHAOS_MOTH_BRAIN))
        Body_DrawTorches(play);
    if (Body_On(CHAOS_POPCORN_BELLY))
        Body_DrawPopcorn(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Body_On(CHAOS_MOTH_BRAIN))
    {
        K3_Begin(play, 0);
        Body_DrawMoth(play, link);
    }
    if (Body_On(CHAOS_SPONGE_LINK))
        Body_DrawSponge(play, link);
    if (Body_On(CHAOS_CUCKOO_CLOCK))
        Body_DrawCuckoo(play, link);
    if (Body_On(CHAOS_SHAKEN_SODA))
        Body_DrawSoda(play, link);
    if (Body_On(CHAOS_SHAKEN_SODA) && sBody.blow && sBody.headSet)
    {
        K3_Begin(play, 0);
        Loony_Hair(&sBody.head);
    }
    if (Body_On(CHAOS_GOLDFISH_BRAIN))
        Body_DrawBowl(play);
}

const ChaosPart kLoonyBody = {
    .canPick    = Body_CanPick,
    .start      = Body_Start,
    .update     = Body_Update,
    .newScene   = Body_NewScene,
    .linkMatrix = Body_LinkMatrix,
    .limb       = Body_Limb,
    .drawWorld  = Body_DrawWorld,
};
