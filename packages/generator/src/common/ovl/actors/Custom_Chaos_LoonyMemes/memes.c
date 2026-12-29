/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * memes. Shark in the Grass, It's Raining Links, This Is Hyrule! and Hyrule
 * Man. (Two more had no room here: Speak to the Manager is in
 * Custom_Chaos_LoonyMoves/manager.c, Slap Contest in Custom_Chaos_LoonyLimbs/slap.c.)
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_foe.h"

/* Shark in the Grass */
enum { SHARK_AWAY, SHARK_CIRCLE, SHARK_DIVE, SHARK_JUMP };
#define SHARK_HUNT      (8 * FPS)
#define SHARK_FLIGHT    26
/* It's Raining Links */
enum { RAIN_WAIT, RAIN_FALL, RAIN_FLAT, RAIN_UP, RAIN_RUN };
#define RAINS           5
/* This Is Hyrule! */
#define KICK_FRAMES     16
#define KICK_HITS       8               /* Frames left when it lands */
#define WELLS           3
#define WELL_FALL       10              /* Frames through the air into it */
#define WELL_GONE       34
#define WELL_BACK       (3 * FPS)       /* People climb out again */
#define WELL_WIDE       42.f
/* Hyrule Man */
enum { DO_CUCCO, DO_WALL, DO_ROLLS, DO_BOMB, DO_CLOUD, DO_NAP, DO_RUPEES, DO_ENEMY, DOINGS, DO_NOTHING = 0xff };
#define READ_IT         FPS             /* The headline before he does it */
#define NEXT_ISSUE      (4 * FPS)

typedef struct
{
    Vec3f   pos;
    f32     up;
    f32     rise;
    s16     yaw;
    s16     to;
    u8      state;
    u16     time;
}
LoonyRain;

typedef struct
{
    Vec3f       at;
    Vec3f       from;
    Vec3f       home;
    Actor*      actor;      /* Who falls into it, NULL: Link or an imp */
    LoonyFoe*   foe;        /* The imp */
    s16         id;
    u8          cat;
    u8          age;        /* 0: none */
    u8          link;
}
LoonyWell;

static struct
{
    u16         frames;
    /* Shark in the Grass */
    u8          shark;
    u8          note;
    u8          beat;
    u8          bitten;
    u16         sharkTime;
    s16         sharkAt;            /* Around him */
    s16         sharkYaw;
    s16         sharkPitch;
    Vec3f       sharkMid;           /* What it circles around */
    Vec3f       sharkPos;
    Vec3f       jumpFrom;
    /* It's Raining Links */
    LoonyRain   rain[RAINS];
    u8          bumped;
    /* This Is Hyrule! */
    LoonyFoes   foes;
    LoonyWell   well[WELLS];
    u8          kick;
    u8          words;
    /* Hyrule Man */
    u8          doing;
    u8          lastDone;
    u16         doTime;
    u16         issue;              /* Frames to the next one */
    u8          paper;              /* How far the paper is up */
    u8          pecks;
    u16         cuccoTime;          /* It is after him */
    ZanyWalker  cucco;
    u8          cuccoOn;
    Vec3f       doAt;
    s16         doYaw;
}
sMemes;

static int Memes_On(int effect)
{
    return Pack_Running(effect);
}

static int Memes_LinkInWell(void)
{
    for (int i = 0; i < WELLS; ++i)
    {
        if (sMemes.well[i].age && sMemes.well[i].link && sMemes.well[i].age <= WELL_GONE)
            return 1;
    }
    return 0;
}

/* Something of ours has him already */
static int Memes_Busy(Player* link)
{
    return sMemes.doing != DO_NOTHING || Memes_LinkInWell() || !Pack_Free(link);
}

/*
 * Shark in the Grass
 */
static void Memes_Shark(PlayState* play, Player* link)
{
    Vec3f was;
    f32 k;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    sMemes.sharkTime++;
    was = sMemes.sharkPos;
    switch (sMemes.shark)
    {
    case SHARK_AWAY:
        if (sMemes.sharkTime < 2 * FPS || !gPackEv.ground)
            return;
        sMemes.shark = SHARK_CIRCLE;
        sMemes.sharkTime = 0;
        sMemes.sharkAt = (s16)(Wild_Yaw(&play->view.eye, &link->actor.world.pos) + 0x2000);
        sMemes.sharkMid = link->actor.world.pos;
        sMemes.sharkPos = Pack_Ahead(&sMemes.sharkMid, sMemes.sharkAt, 270.f, 0.f);
        sMemes.beat = 0;
        break;
    case SHARK_CIRCLE:
        k = Wild_Clamp((f32)sMemes.sharkTime / SHARK_HUNT, 0.f, 1.f);
        sMemes.sharkMid.x += (link->actor.world.pos.x - sMemes.sharkMid.x) * 0.16f;
        sMemes.sharkMid.z += (link->actor.world.pos.z - sMemes.sharkMid.z) * 0.16f;
        sMemes.sharkMid.y = link->actor.world.pos.y;
        sMemes.sharkAt += (s16)(0x140 + k * 0x2c0);
        sMemes.sharkPos = Pack_Ahead(&sMemes.sharkMid, sMemes.sharkAt, 250.f - 130.f * k, 0.f);
        y = Pack_FloorAt(play, &sMemes.sharkPos, 110.f);
        sMemes.sharkPos.y = y < link->actor.world.pos.y - 160.f ? was.y : y;
        Math_ScaledStepToS(&sMemes.sharkYaw, Wild_Yaw(&was, &sMemes.sharkPos), 0x900);
        if (sMemes.frames % 3 == 0)
            Pack_Burst(&sMemes.sharkPos, PART_SMOKE, 1, 2.f, 0x8a6a44c0);
        /* Two notes, a semitone apart */
        if (sMemes.beat)
            sMemes.beat--;
        else
        {
            sMemes.note ^= 1;
            Pack_Tone(SFX_CURSOR, sMemes.note ? -11 : -12);
            Pack_Tone(SFX_BOUND, sMemes.note ? -7 : -8);
            sMemes.beat = (u8)(k < 0.15f && sMemes.note ? 26 : 19.f - 16.f * k);
        }
        if (sMemes.sharkTime < SHARK_HUNT || !gPackEv.ground || Memes_Busy(link))
            break;
        sMemes.shark = SHARK_DIVE;
        sMemes.sharkTime = 0;
        break;
    case SHARK_DIVE:
        /* Not a sound. Then */
        if (sMemes.sharkTime < 14)
            break;
        sMemes.shark = SHARK_JUMP;
        sMemes.sharkTime = 0;
        sMemes.bitten = 0;
        sMemes.sharkYaw = (s16)(sMemes.sharkAt + 0x8000);
        sMemes.jumpFrom = Pack_Ahead(&link->actor.world.pos, sMemes.sharkYaw, -120.f, 0.f);
        y = Pack_FloorAt(play, &sMemes.jumpFrom, 90.f);
        if (y > link->actor.world.pos.y - 120.f)
            sMemes.jumpFrom.y = y;
        PlaySound(NA_SE_EV_DIG_UP);
        PlaySound(NA_SE_EN_DODO_J_CRY);
        Pack_Quake(play, 5, 10);
        Pack_Burst(&sMemes.jumpFrom, PART_SMOKE, 16, 8.f, 0x8a6a44e0);
        Pack_Burst(&sMemes.jumpFrom, PART_CONFETTI, 14, 9.f, 0x6a4824ff);
        break;
    case SHARK_JUMP:
        k = (f32)sMemes.sharkTime / SHARK_FLIGHT;
        sMemes.sharkPos = Pack_Ahead(&sMemes.jumpFrom, sMemes.sharkYaw, 240.f * k, -46.f + 98.f * Math_SinS((s16)(k * 0x7fff)));
        sMemes.sharkPitch = (s16)(-0x2c00 * Math_CosS((s16)(k * 0x7fff)));
        if (!sMemes.bitten && Zany_Struck(play, link, &sMemes.sharkPos, 78.f))
        {
            /* Right on the nose */
            Brawl_HitMark(play, HITMARK_WHITE, &sMemes.sharkPos);
            PlaySound(SFX_STRIKE);
            Pack_FloatText(&sMemes.sharkPos, "BONK!", 0xffe070ff, 1);
            sMemes.bitten = 2;
        }
        was = link->actor.world.pos;
        was.y += TALL * 0.6f;
        if (!sMemes.bitten && Pack_Dist(&was, &sMemes.sharkPos) < 46.f && !Pack_Rolling(link))
        {
            sMemes.bitten = 1;
            PlaySound(NA_SE_EN_DODO_J_EAT);
            Pack_Hurt(play, link, ONE_HEART, 0);
            ChaosBase_Fling(sMemes.sharkYaw, 13.f, 10);
            Zany_Launch(link, 7.f);
            Pack_Voice(link, VOICE_FALL);
            Pack_Note(play, "CHOMP!", 0xff6060ff);
            Pack_Burst(&was, PART_STAR, 8, 6.f, 0xffe060ff);
        }
        if (sMemes.sharkTime < SHARK_FLIGHT)
            break;
        Pack_Burst(&sMemes.sharkPos, PART_SMOKE, 14, 7.f, 0x8a6a44e0);
        PlaySound(SFX_THUD);
        sMemes.shark = SHARK_AWAY;
        sMemes.sharkTime = 0;
        break;
    }
}

static void Memes_DrawShark(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 k;

    if (sMemes.shark == SHARK_JUMP)
    {
        K3_Begin(play, 0);
        K3_Frame(&f, &sMemes.sharkPos, sMemes.sharkPitch, sMemes.sharkYaw, (s16)(Math_SinS((s16)(sMemes.frames * 0x1800)) * 0x300), GROWN ? 1.3f : 1.1f);
        K3_Model(K3M_SHARK, &f, 0);
        return;
    }
    if (sMemes.shark == SHARK_DIVE)
    {
        /* Something big under him */
        pos = link->actor.world.pos;
        pos.y = link->actor.floorHeight;
        K3_Begin(play, 1);
        Zany_Shadow(&pos, 40.f + sMemes.sharkTime * 9.f, 190);
        return;
    }
    if (sMemes.shark != SHARK_CIRCLE)
        return;
    k = sMemes.sharkTime < 12 ? sMemes.sharkTime / 12.f : 1.f;
    pos = sMemes.sharkPos;
    pos.y -= 30.f * (1.f - k);
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, 0, sMemes.sharkYaw, (s16)(0x380 + Math_SinS((s16)(sMemes.frames * 0x900)) * 0x300), GROWN ? 1.5f : 1.25f);
    K3_Model(K3M_SHARK_FIN, &f, 0);
}

/*
 * It's Raining Links
 */
static void Memes_Rain(PlayState* play, Player* link)
{
    LoonyRain* r;
    Vec3f to;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    if (sMemes.bumped)
        sMemes.bumped--;
    for (int i = 0; i < RAINS; ++i)
    {
        r = &sMemes.rain[i];
        r->time++;
        switch (r->state)
        {
        case RAIN_WAIT:
            if (r->time < 10 + i * 24)
                break;
            if (!Zany_SpotSeen(play, 20.f, 230.f, &r->pos))
            {
                r->time = 0;
                break;
            }
            r->state = RAIN_FALL;
            r->time = 0;
            r->up = 460.f;
            r->rise = -4.f;
            r->yaw = (s16)Pack_Rand(0x10000);
            Zany_SoundAt(play, &r->pos, NA_SE_VO_LI_TAKEN_AWAY + (GROWN ? 0 : 0x20));
            break;
        case RAIN_FALL:
            r->rise -= 1.2f;
            r->up += r->rise;
            if (r->up > 40.f || r->time < 3)
                break;
            if (Pack_DistXZ(&r->pos, &link->actor.world.pos) < 26.f && fabsf(r->pos.y - link->actor.world.pos.y) < 40.f && !Memes_Busy(link))
            {
                /* One on his head */
                Pack_Hurt(play, link, HALF_HEART, 0);
                Pack_Trip(play, link);
                Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 8, 5.f, 0xffe060ff);
            }
            r->up = 0.f;
            r->state = RAIN_FLAT;
            r->time = 0;
            Zany_SoundAt(play, &r->pos, NA_SE_PL_BODY_HIT);
            Zany_SoundAt(play, &r->pos, SFX_THUD);
            Pack_Burst(&r->pos, PART_SMOKE, 10, 6.f, 0xc8b898d0);
            break;
        case RAIN_FLAT:
            if (r->time < FPS + i * 2)
                break;
            r->state = RAIN_UP;
            r->time = 0;
            break;
        case RAIN_UP:
            if (r->time < 10)
                break;
            r->state = RAIN_RUN;
            r->time = 0;
            r->to = r->yaw;
            to = r->pos;
            to.y += 60.f;
            Pack_FloatText(&to, i & 1 ? "HYAAAA!" : "AAAAH!", 0xffe880ff, 0);
            Zany_SoundAt(play, &r->pos, VOICE_SURPRISE + (GROWN ? 0 : 0x20));
            break;
        case RAIN_RUN:
            Math_ScaledStepToS(&r->yaw, r->to, 0xc00);
            to = Pack_Ahead(&r->pos, r->yaw, 7.4f, 0.f);
            y = Pack_FloorAt(play, &to, 45.f);
            if (y < r->pos.y - 70.f || y > r->pos.y + 45.f || Pack_Blocked(play, &r->pos, &to))
                r->to = (s16)(r->yaw + 0x5000 + Pack_Rand(0x6000));
            else
            {
                r->pos = to;
                r->pos.y = y;
            }
            if (Pack_Rand(22) == 0)
                r->to = (s16)(r->yaw + Pack_Rand(0x9000) - 0x4800);
            /* Not out of sight */
            if (Pack_DistXZ(&r->pos, &link->actor.world.pos) > 330.f)
                r->to = Wild_Yaw(&r->pos, &link->actor.world.pos);
            if (r->time % 5 == 0)
                Zany_SoundAt(play, &r->pos, NA_SE_PL_WALK_GRASS);
            if (!sMemes.bumped && Pack_DistXZ(&r->pos, &link->actor.world.pos) < 24.f && fabsf(r->pos.y - link->actor.world.pos.y) < 40.f && !Memes_Busy(link))
            {
                sMemes.bumped = 2 * FPS;
                Pack_Trip(play, link);
                PlaySound(NA_SE_PL_BODY_HIT);
                r->to = (s16)(r->yaw + 0x8000);
            }
            if (r->time < 8 * FPS)
                break;
            to = r->pos;
            to.y += 24.f;
            Pack_Burst(&to, PART_SMOKE, 12, 4.f, 0xffffffc0);
            Zany_SoundAt(play, &to, SFX_POP);
            r->state = RAIN_WAIT;
            r->time = i * 24;
            break;
        }
    }
}

static s32 Memes_RainLimb(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    const LoonyRain* r;
    s16 beat;
    s16 swing;
    int side;

    r = arg;
    side = Loony_Side(limb);
    beat = (s16)(sMemes.frames * 0x1900 + (s16)(s32)(r - sMemes.rain) * 0x2900);
    swing = (s16)(Math_SinS(beat) * side * 0x2800);
    if (r->state != RAIN_RUN)
        swing = r->state == RAIN_FALL ? (s16)(Math_SinS((s16)(beat * 2 + side * 0x2000)) * 0x1000) : 0;
    switch (limb)
    {
    case LIMB_ROOT:
        pos->x = pos->z = 0.f;
        pos->y = HIPS;
        break;
    case LIMB_HEAD:
        if (r->state == RAIN_RUN)
            rot->x = (s16)(Math_SinS((s16)(beat / 2)) * 0x1000);
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        Loony_Rot(rot, 0, r->state == RAIN_RUN ? 0 : side * 0xa00, r->state == RAIN_RUN ? (s16)(swing - 0x800) : swing / 2);
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        Loony_Rot(rot, 0, 0, r->state == RAIN_RUN ? (s16)(0x800 + (swing > 0 ? swing : 0)) : (s16)(0x200 + ABS(swing)));
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* Up in the air as he runs, out to the sides as he falls */
        if (r->state == RAIN_RUN)
            Loony_Rot(rot, 0, -side * 0x900, (s16)(Math_SinS((s16)(beat * 2 + side * 0x1800)) * 0x900));
        else
            Loony_Rot(rot, 0, -side * 0x3000, (s16)(0x1800 + swing));
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        Loony_Rot(rot, 0, 0, 0);
        break;
    }
    return 0;
}

static void Memes_DrawRain(PlayState* play, Player* link)
{
    static const u32 kTunics[RAINS] = { 0, 0xb02020ff, 0x2048b0ff, 0xa040a0ff, 0xc08818ff };
    const LoonyRain* r;
    Vec3f pos;
    f32 size;
    f32 k;
    s16 pitch;

    if (!Wild_CanDrawLink(link))
        return;
    size = link->actor.scale.y * 100.f;
    if (size < 0.2f)
        size = 1.f;
    for (int i = 0; i < RAINS; ++i)
    {
        r = &sMemes.rain[i];
        if (r->state == RAIN_WAIT || Pack_Outside(play, &r->pos, r->state == RAIN_FALL ? 500.f : 90.f))
            continue;
        k = r->state == RAIN_RUN ? 0.f : r->state == RAIN_UP ? 1.f - r->time / 10.f : 1.f;
        pitch = r->state == RAIN_RUN ? 0x800 : (s16)(0x4000 * k);
        pos = Pack_Ahead(&r->pos, r->yaw, -HIPS * 0.01f * k, r->up + 4.f * k);
        Wild_DrawLink(play, &pos, pitch, r->yaw, 0, size, NULL, kTunics[i], NULL, Memes_RainLimb, (void*)r);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < RAINS; ++i)
    {
        r = &sMemes.rain[i];
        if (r->state != RAIN_WAIT)
            Zany_Shadow(&r->pos, r->state == RAIN_FALL ? 30.f + 40.f * (1.f - r->up / 460.f) : 40.f, 120);
    }
}

/*
 * This Is Hyrule!
 */
/* Kicked that way: a well opens behind them. 0: no room for one */
static int Memes_Kicked(PlayState* play, Vec3f* pos, s16 yaw, Actor* a, LoonyFoe* foe, int link)
{
    LoonyWell* w;
    Vec3f at;
    f32 y;

    w = NULL;
    for (int i = 0; i < WELLS; ++i)
    {
        if (!sMemes.well[i].age)
            w = &sMemes.well[i];
    }
    if (!w)
        return 0;
    for (f32 d = 105.f; d > 40.f; d -= 22.f)
    {
        at = Pack_Ahead(pos, yaw, d, 0.f);
        y = Pack_FloorAt(play, &at, 50.f);
        if (y < pos->y - 70.f || y > pos->y + 50.f || Pack_Blocked(play, pos, &at))
            continue;
        memset(w, 0, sizeof(*w));
        w->at = at;
        w->at.y = y;
        w->from = w->home = *pos;
        w->actor = a;
        w->foe = foe;
        w->link = link;
        if (a)
        {
            w->id = a->id;
            w->cat = a->category;
        }
        w->age = 1;
        return 1;
    }
    return 0;
}

static void Memes_Wells(PlayState* play, Player* link)
{
    LoonyWell* w;
    Vec3f to;
    f32 k;

    for (int i = 0; i < WELLS; ++i)
    {
        w = &sMemes.well[i];
        if (!w->age)
            continue;
        if (w->actor && (!Pack_ActorOk(play, w->actor, w->cat) || w->actor->id != w->id))
            w->actor = NULL;
        if (!gChaosState.ctrl)
        {
            if (w->actor)
                w->actor->freezeTimer = 3;
            continue;
        }
        if (w->age++ < 12)
            PlaySound(SFX_LOOP(NA_SE_EV_BLOCKSINK));
        k = w->age < WELL_FALL ? (f32)w->age / WELL_FALL : 1.f;
        to.x = w->from.x + (w->at.x - w->from.x) * k;
        to.z = w->from.z + (w->at.z - w->from.z) * k;
        to.y = w->from.y + (w->at.y - w->from.y) * k + 34.f * Math_SinS((s16)(k * 0x7fff));
        if (w->age == WELL_FALL)
            PlaySound(NA_SE_VO_LI_TAKEN_AWAY + (GROWN || !w->link ? 0 : 0x20));
        if (w->age > WELL_FALL)
            to.y -= (w->age - WELL_FALL) * (w->age - WELL_FALL) * 0.4f;
        if (w->link && w->age <= WELL_GONE)
        {
            /* The ground holds him: it is only drawn (Memes_LinkMatrix) */
            to.y = w->at.y;
            Zany_Carry(play, link, &to);
            Wild_Safe(link);
            if (w->age < WELL_GONE)
                continue;
            /* And out of it again */
            Pack_Hurt(play, link, ONE_HEART, 0);
            Zany_Launch(link, 13.f);
            ChaosBase_Fling((s16)(link->actor.shape.rot.y), 7.f, 12);
            Pack_Voice(link, VOICE_FALL);
            Pack_Burst(&w->at, PART_SMOKE, 12, 6.f, 0x604830d0);
            continue;
        }
        if (w->foe && w->foe->on && !w->foe->actor)
        {
            if (w->age < WELL_GONE)
            {
                w->foe->imp.w.pos = to;
                w->foe->imp.w.speed = 0.f;
                w->foe->time = 0;
            }
            else
            {
                w->foe->on = w->foe->imp.on = 0;
                w->foe = NULL;
            }
        }
        if (w->actor)
        {
            w->actor->freezeTimer = 3;
            if (w->age < WELL_GONE)
                w->actor->world.pos = to;
            else if (w->cat == ACTORCAT_ENEMY)
            {
                /* Gone for good: it leaves what it leaves where the well was */
                w->actor->world.pos = w->at;
                w->actor->freezeTimer = 0;
                Brawl_Defeat(play, w->actor, 0);
                w->actor = NULL;
            }
            else if (w->age < WELL_BACK)
                w->actor->world.pos.y = w->at.y - 400.f;
            else
            {
                w->actor->world.pos = w->home;
                w->actor->freezeTimer = 0;
                w->actor = NULL;
                Pack_Burst(&w->home, PART_SMOKE, 12, 5.f, 0xffffffc0);
            }
        }
        if (w->age > WELL_GONE + 10 && !w->actor)
            w->age = 0;
    }
}

static void Memes_WellsOver(PlayState* play, Player* link)
{
    LoonyWell* w;

    for (int i = 0; i < WELLS; ++i)
    {
        w = &sMemes.well[i];
        if (!w->age)
            continue;
        if (w->actor && Pack_ActorOk(play, w->actor, w->cat) && w->actor->id == w->id)
        {
            w->actor->world.pos = w->home;
            w->actor->freezeTimer = 0;
        }
        if (w->link && w->age <= WELL_GONE && link)
            Zany_Launch(link, 10.f);
        w->age = 0;
    }
}

/* The first one his foot reaches */
static void Memes_KickLands(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Vec3f foot;
    s16 yaw;

    yaw = link->actor.shape.rot.y;
    foot = Pack_Ahead(&link->actor.world.pos, yaw, GROWN ? 44.f : 34.f, TALL * 0.5f);
    Pack_Burst(&foot, PART_STAR, 4, 4.f, 0xffe060ff);
    EACH_FOE(f, &sMemes.foes)
    {
        if (f->actor || f->state || Pack_DistXZ(Foe_Pos(f), &foot) > 38.f || fabsf(Foe_Pos(f)->y - link->actor.world.pos.y) > 50.f)
            continue;
        f->state = 1;
        f->imp.hurt = WELL_GONE;
        if (!Memes_Kicked(play, Foe_Pos(f), yaw, NULL, f, 0))
        {
            Imp_Out(&f->imp);
            f->on = 0;
        }
        PlaySound(SFX_HAMMER);
        return;
    }
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if ((c == 0 ? !Pack_LiveEnemy(a) : !Pack_Person(a)) || !a->draw || a->freezeTimer)
                continue;
            if (Pack_DistXZ(&a->world.pos, &foot) > 44.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 70.f)
                continue;
            PlaySound(SFX_HAMMER);
            if (c == 0 && Wild_Middle(a) > 45.f)
            {
                /* Too big for a well */
                Wild_Hit(play, a);
                Brawl_Knock(a, yaw, 90.f);
                return;
            }
            if (!Memes_Kicked(play, &a->world.pos, yaw, a, NULL, 0) && c == 0)
                Wild_Hit(play, a);
            return;
        }
    }
}

static void Memes_Hyrule(PlayState* play, Player* link)
{
    Input* input;
    Vec3f* pos;
    f32 d;
    s16 yaw;

    Foes_Sync(play, link, &sMemes.foes, 2, 1.25f);
    Memes_Wells(play, link);
    if (!gChaosState.ctrl)
        return;
    if (sMemes.words)
        sMemes.words--;
    input = Wild_Input(play);
    if (sMemes.kick)
    {
        sMemes.kick--;
        LINK_SPEED(link) = 0.f;
        Brawl_BlockInput(input);
        if (sMemes.kick == KICK_HITS)
        {
            PlaySound(SFX_SWING);
            Memes_KickLands(play, link);
        }
    }
    else if ((input->press.button & B_BUTTON) && gPackEv.ground && !Memes_Busy(link))
    {
        sMemes.kick = KICK_FRAMES;
        sMemes.words = 26;
        Pack_Voice(link, VOICE_LINK);
    }
    Pack_Release(input, B_BUTTON);
    /* Whoever hits him: a kick too */
    if (gPackEv.hit && gPackEv.hurt > 0 && !Memes_Busy(link))
    {
        Actor* a = Brawl_NearestEnemy(play, &link->actor.world.pos, 200.f);

        if (a && Memes_Kicked(play, &link->actor.world.pos, Wild_Yaw(&a->world.pos, &link->actor.world.pos), NULL, NULL, 1))
            return;
    }
    EACH_FOE(f, &sMemes.foes)
    {
        if (f->actor || f->state)
            continue;
        pos = Foe_Pos(f);
        d = Pack_DistXZ(pos, &link->actor.world.pos);
        yaw = Wild_Yaw(pos, &link->actor.world.pos);
        Imp_Fall(&f->imp);
        if (f->time)
        {
            f->imp.w.speed = 0.f;
            if (--f->time != KICK_HITS)
                continue;
            PlaySound(SFX_SWING);
            if (d > 48.f || Memes_Busy(link) || Pack_Rolling(link))
                continue;
            PlaySound(SFX_HAMMER);
            Pack_Voice(link, VOICE_DAMAGE);
            sMemes.words = 26;
            if (!Memes_Kicked(play, &link->actor.world.pos, yaw, NULL, NULL, 1))
            {
                Pack_Hurt(play, link, HALF_HEART, 0);
                ChaosBase_Fling(yaw, 13.f, 9);
            }
            /* The others have seen it: a while to get up again */
            EACH_FOE(e, &sMemes.foes)
                e->wait = 5 * FPS;
            continue;
        }
        Zany_Walk(play, &f->imp.w, &link->actor.world.pos, d < 34.f ? 0.f : 4.2f, 0x1000);
        if (d < 40.f && !f->wait && !Memes_Busy(link))
        {
            f->time = KICK_FRAMES + 4;
            f->wait = 2 * FPS;
        }
    }
}

static void Memes_DrawHyrule(PlayState* play)
{
    const LoonyWell* w;
    MtxF f;
    Vec3f pos;
    f32 k;
    s16 leg;

    K3_Begin(play, 0);
    for (int i = 0; i < WELLS; ++i)
    {
        w = &sMemes.well[i];
        if (!w->age || w->age > WELL_GONE + 10)
            continue;
        k = w->age < 7 ? w->age / 7.f : w->age > WELL_GONE + 2 ? (WELL_GONE + 10 - w->age) / 8.f : 1.f;
        if (k > 0.f && Zany_FlatFrame(play, &f, &w->at, (s16)(i * 0x1700), 1.f, k))
            K3_Model(K3M_WELL_HOLE, &f, 0);
    }
    EACH_FOE(e, &sMemes.foes)
    {
        if (e->actor)
            continue;
        if (!e->time || e->state)
        {
            Foe_DrawImp(play, e, e->state ? -0x1800 : 0, e->state ? (s16)-0x7000 : 0, e->state ? (s16)-0x6800 : 0, 0);
            continue;
        }
        /* One foot far out */
        leg = e->time > KICK_HITS ? 0x1c00 : -0x5000;
        pos = e->imp.w.pos;
        K3_Frame(&f, &pos, leg < 0 ? -0xa00 : 0x500, e->imp.w.yaw, 0, e->imp.size);
        K3_Model(K3M_IMP_BODY, &f, e->imp.color);
        for (int s = -1; s <= 1; s += 2)
        {
            K3_ModelR(K3M_IMP_LEG, &f, s * 3.3f, 9.f, 0.f, s < 0 ? leg : 0, 0, 0, 1.f, s < 0 && leg < 0 ? 1.5f : 1.f, 1.f, e->imp.color);
            K3_ModelR(K3M_IMP_ARM, &f, s * 5.8f, 18.f, 0.f, -0x1400, 0, (s16)(s * 0x2c00), 1.f, 1.f, 1.f, e->imp.color);
        }
    }
}

/*
 * Hyrule Man
 */
/* What he did, in two lines */
static const char* const kHeadlines[DOINGS][2] = {
    { "Picks Fight", "With Cucco" },
    { "Walks Straight", "Into Wall" },
    { "Rolls All The", "Way, Still Late" },
    { "Lights Bomb,", "Stays To Watch" },
    { "Yells At Cloud,", "Cloud Answers" },
    { "Falls Asleep", "In Middle Of Road" },
    { "Throws Away", "Savings, Feels Rich" },
    { "Attacks Enemy", "With Own Face" },
};

static int Memes_CanDo(PlayState* play, Player* link, int what)
{
    Vec3f from;
    Vec3f to;
    Actor* a;

    switch (what)
    {
    case DO_CUCCO:
        if (sMemes.cuccoOn || !Zany_SpotSeen(play, 80.f, 120.f, &to))
            return 0;
        sMemes.cucco.pos = to;
        sMemes.cucco.yaw = (s16)Pack_Rand(0x10000);
        sMemes.cucco.speed = 0.f;
        sMemes.cuccoOn = 1;
        sMemes.cuccoTime = sMemes.pecks = 0;
        return 1;
    case DO_WALL:
        from = link->actor.world.pos;
        from.y += 26.f;
        for (f32 d = 120.f; d < 420.f; d += 100.f)
        {
            for (int i = 0; i < 12; ++i)
            {
                sMemes.doYaw = (s16)(link->actor.shape.rot.y + i * 0x1555);
                to = Pack_Ahead(&from, sMemes.doYaw, d, 0.f);
                if (Pack_Blocked(play, &from, &to))
                    return 1;
            }
        }
        return 0;
    case DO_RUPEES:
        return gSave.info.playerData.rupees >= 10;
    case DO_ENEMY:
        a = Brawl_NearestEnemy(play, &link->actor.world.pos, 420.f);
        return a && fabsf(a->world.pos.y - link->actor.world.pos.y) < 60.f;
    }
    return 1;
}

static void Memes_Done(void)
{
    sMemes.lastDone = sMemes.doing;
    sMemes.doing = DO_NOTHING;
    sMemes.issue = NEXT_ISSUE;
}

static void Memes_Cucco(PlayState* play, Player* link)
{
    Vec3f mid;
    f32 d;

    if (!sMemes.cuccoOn || !sMemes.cuccoTime)
        return;
    /* It fights back */
    d = Zany_Walk(play, &sMemes.cucco, &link->actor.world.pos, Pack_DistXZ(&sMemes.cucco.pos, &link->actor.world.pos) < 18.f ? 0.f : 7.6f, 0x1800);
    mid = sMemes.cucco.pos;
    mid.y += 16.f;
    if (sMemes.cuccoTime % 14 == 0)
        Zany_SoundAt(play, &mid, sMemes.cuccoTime % 28 ? NA_SE_EV_CHICKEN_CRY_A : NA_SE_EV_CHICKEN_CRY_M);
    if (d < 24.f && sMemes.cuccoTime % 16 == 0 && !Memes_LinkInWell())
    {
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        PlaySound(NA_SE_PL_BODY_HIT);
        Pack_Voice(link, VOICE_DAMAGE);
        Pack_Burst(&mid, PART_CONFETTI, 5, 5.f, 0xffffffff);
    }
    if (--sMemes.cuccoTime)
        return;
    sMemes.cuccoOn = 0;
    Pack_Burst(&mid, PART_CONFETTI, 12, 6.f, 0xffffffff);
    Pack_Burst(&mid, PART_SMOKE, 8, 3.f, 0xffffffb0);
}

static void Memes_Do(PlayState* play, Player* link, Input* input)
{
    Vec3f head;
    Actor* a;
    f32 d;
    int t;

    t = sMemes.doTime - READ_IT;
    head = link->actor.world.pos;
    head.y += TALL + 8.f;
    Brawl_BlockInput(input);
    switch (sMemes.doing)
    {
    case DO_CUCCO:
        d = Pack_DistXZ(&sMemes.cucco.pos, &link->actor.world.pos);
        sMemes.doYaw = Wild_Yaw(&link->actor.world.pos, &sMemes.cucco.pos);
        if (t > 5 * FPS)
            sMemes.pecks = 3;
        if (d > 42.f && sMemes.pecks < 3)
        {
            Brawl_StickWorld(play, input, sMemes.doYaw, 72.f);
            break;
        }
        Brawl_Turn(link, sMemes.doYaw);
        if (sMemes.pecks < 3)
        {
            if (t % 12)
                break;
            /* His sword if he has one, else a good shove */
            Brawl_Press(input, B_BUTTON);
            sMemes.pecks++;
            head = sMemes.cucco.pos;
            head.y += 16.f;
            Pack_Burst(&head, PART_CONFETTI, 6, 5.f, 0xffffffff);
            Brawl_HitMark(play, HITMARK_WHITE, &head);
            PlaySound(NA_SE_EV_CHICKEN_CRY_A);
            break;
        }
        Pack_FloatText(&sMemes.cucco.pos, "BWOOOK!!", 0xff5040ff, 1);
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
        sMemes.cuccoTime = 7 * FPS;
        Memes_Done();
        break;
    case DO_WALL:
        Brawl_StickWorld(play, input, sMemes.doYaw, 78.f);
        head = link->actor.world.pos;
        head.y += 26.f;
        head = Pack_Ahead(&head, sMemes.doYaw, 26.f, 0.f);
        if (t < 6 * FPS)
        {
            Vec3f mid = link->actor.world.pos;

            mid.y += 26.f;
            if (!Pack_Blocked(play, &mid, &head))
                break;
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 10, 5.f, 0xffe060ff);
            Pack_Note(play, "BONK!", 0xffe070ff);
            PlaySound(SFX_HAMMER);
            Pack_Quake(play, 4, 8);
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Trip(play, link);
        }
        Memes_Done();
        break;
    case DO_ROLLS:
        if (t % 18 == 0)
            sMemes.doYaw += (s16)(0x3000 + Pack_Rand(0x5000));
        Brawl_StickWorld(play, input, sMemes.doYaw, 78.f);
        if (t % 9 == 5)
            Brawl_Press(input, A_BUTTON);
        if (t > 5 * FPS)
            Memes_Done();
        break;
    case DO_BOMB:
        if (t == 0)
        {
            sMemes.doAt = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 26.f, 0.f);
            sMemes.doAt.y = Pack_FloorAt(play, &sMemes.doAt, 30.f);
            PlaySound(SFX_IGNITE);
        }
        PlaySound(SFX_FUSE);
        if (t == FPS)
            Pack_FloatText(&head, "Ooh.", 0xffe880ff, 0);
        if (t < 3 * FPS)
            break;
        Pack_Blast(play, &sMemes.doAt);
        Pack_Hurt(play, link, HALF_HEART, 0);
        ChaosBase_Fling((s16)(link->actor.shape.rot.y + 0x8000), 13.f, 10);
        Zany_Launch(link, 9.f);
        Pack_Voice(link, VOICE_FALL);
        Memes_Done();
        break;
    case DO_CLOUD:
        if (t == 8 || t == 28)
        {
            Pack_FloatText(&head, t == 8 ? "HEY! YOU!" : "GO AWAY!", 0xffe880ff, 0);
            Pack_Voice(link, VOICE_LINK);
        }
        if (t == 48)
        {
            Pack_Hurt(play, link, HALF_HEART, 1);
            PlaySound(NA_SE_EV_LIGHTNING);
            PlaySound(NA_SE_EN_BIRI_SPARK);
            ChaosBase_Flash(6);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 10, 7.f, 0xfff080ff);
        }
        if (t > 62)
            Memes_Done();
        break;
    case DO_NAP:
        if (t % 26 == 12)
        {
            head.y -= TALL * 0.6f;
            Pack_FloatText(&head, "Zzz...", 0xc0d8ffff, 0);
            Pack_Voice(link, VOICE_GROAN);
        }
        if (t > 5 * FPS)
        {
            Pack_Voice(link, VOICE_SURPRISE);
            Memes_Done();
        }
        break;
    case DO_RUPEES:
        if (t % 6 == 0 && gSave.info.playerData.rupees > 1)
        {
            Pack_AddRupees(-2);
            Pack_Burst(&link->bodyPartsPos[t % 12 ? BP_L_HAND : BP_R_HAND], PART_RUPEE, 4, 8.f, 0x40e060ff);
            PlaySound(SFX_RUPEE_COUNT);
        }
        if (t > 3 * FPS)
            Memes_Done();
        break;
    case DO_ENEMY:
        a = Brawl_NearestEnemy(play, &link->actor.world.pos, 600.f);
        if (!a || t > 6 * FPS)
        {
            Memes_Done();
            break;
        }
        sMemes.doYaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
        Brawl_StickWorld(play, input, sMemes.doYaw, 78.f);
        if (Pack_DistXZ(&link->actor.world.pos, &a->world.pos) > 42.f)
            break;
        Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 10, 5.f, 0xffe060ff);
        Pack_Note(play, "HEADBUTT!", 0xffe070ff);
        PlaySound(SFX_HAMMER);
        Pack_Hurt(play, link, HALF_HEART, 0);
        ChaosBase_Fling((s16)(sMemes.doYaw + 0x8000), 11.f, 9);
        Wild_Hit(play, a);
        Brawl_Knock(a, sMemes.doYaw, 60.f);
        Memes_Done();
        break;
    }
}

static void Memes_HyruleMan(PlayState* play, Player* link)
{
    int pick;

    if (!gChaosState.ctrl)
        return;
    Memes_Cucco(play, link);
    if (sMemes.doing == DO_NOTHING)
    {
        if (sMemes.paper)
            sMemes.paper--;
        if (sMemes.issue)
            sMemes.issue--;
        if (sMemes.issue || !Pack_Standing(link) || Memes_Busy(link))
            return;
        for (int i = 0; i < 10; ++i)
        {
            pick = Pack_Rand(DOINGS);
            if (pick == sMemes.lastDone || !Memes_CanDo(play, link, pick))
                continue;
            sMemes.doing = pick;
            sMemes.doTime = 0;
            PlaySound(NA_SE_SY_WIN_SCROLL_LEFT);
            PlaySound(SFX_DECIDE);
            return;
        }
        sMemes.issue = FPS;
        return;
    }
    if (sMemes.paper < 8)
        sMemes.paper++;
    if (++sMemes.doTime >= READ_IT)
        Memes_Do(play, link, Wild_Input(play));
}

static void Memes_DrawPaper(Gfx** dl)
{
    int n;
    f32 x;
    f32 y;
    f32 w;

    n = sMemes.doing == DO_NOTHING ? sMemes.lastDone : sMemes.doing;
    if (!sMemes.paper || n >= DOINGS)
        return;
    x = 8.f - (8 - sMemes.paper) * 17.f;
    y = 114.f;
    /* A front page, in from the left */
    Art_Fill(dl, x + 3.f, y + 3.f, x + 125.f, y + 77.f, 0x00000070);
    Art_Gradient(dl, x, y, x + 122.f, y + 74.f, 0xf8f4e4ff, 0xd4c8a8ff);
    Art_Flow(dl, ART_PAPER, x, y, x + 122.f, y + 74.f, 0.f, 0.f, 0.5f, 0x40300850);
    Art_Fill(dl, x, y + 72.f, x + 122.f, y + 74.f, 0xa89c7cff);
    w = Art_TextWidth("The Hyrule Times", 12.f);
    Art_Text(dl, x + 61.f - w * 0.5f, y + 2.f, "The Hyrule Times", 0x181410ff, 12.f, 0);
    Art_Fill(dl, x + 5.f, y + 15.f, x + 117.f, y + 15.8f, 0x181410ff);
    Art_Fill(dl, x + 5.f, y + 17.f, x + 117.f, y + 17.5f, 0x181410ff);
    /* The picture that goes with it */
    Art_Gradient(dl, x + 5.5f, y + 20.5f, x + 34.5f, y + 45.5f, 0x181410ff, 0x181410ff);
    Art_Gradient(dl, x + 6.f, y + 21.f, x + 34.f, y + 45.f, 0xd8d4ccff, 0x605c58ff);
    Art_Flow(dl, ART_DOTS, x + 6.f, y + 21.f, x + 34.f, y + 45.f, 0.f, 0.f, 1.6f, 0x20180c60);
    Art_Glyph(dl, n == DO_BOMB ? GLYPH_BOMB : n == DO_ENEMY ? GLYPH_SWORD : n == DO_NAP ? GLYPH_EYE : n == DO_CLOUD ? GLYPH_TALK : GLYPH_MASK, x + 20.f, y + 33.f, 10.f, 0x201c18ff);
    Art_Text(dl, x + 38.f, y + 20.f, "Hyrule Man", 0x100c08ff, 11.f, 0);
    Art_Text(dl, x + 38.f, y + 32.f, kHeadlines[n][0], 0x100c08ff, 11.f, 0);
    Art_Text(dl, x + 6.f, y + 46.f, kHeadlines[n][1], 0x100c08ff, 11.f, 0);
    /* Small print */
    for (int i = 0; i < 3; ++i)
    {
        for (int k = 0; k < 8; ++k)
            Art_Fill(dl, x + 6.f + k * 14.f, y + 60.f + i * 3.6f, x + 13.f + k * 14.f + (k * 5 + i * 3) % 5, y + 61.f + i * 3.6f, 0x605848c0);
    }
}

static void Memes_DrawMan(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    Vec3f top;
    int t;

    t = sMemes.doTime - READ_IT;
    K3_Begin(play, 0);
    if (sMemes.cuccoOn)
    {
        pos = sMemes.cucco.pos;
        if (sMemes.cuccoTime)
            pos.y += 9.f * fabsf(Math_SinS((s16)(sMemes.frames * 0x1800)));
        K3_Frame(&f, &pos, 0, sMemes.cucco.yaw, 0, sMemes.cuccoTime ? 1.5f : 1.f);
        K3_Cucco(&f, sMemes.cuccoTime ? (s16)(Math_SinS((s16)(sMemes.frames * 0x3000)) * 0x3000) : 0, sMemes.cuccoTime ? 0xffb0a0ff : 0xfff8f0ff);
    }
    if (sMemes.doing == DO_BOMB && t >= 0)
    {
        pos = sMemes.doAt;
        pos.y += 10.f;
        K3_Frame(&f, &pos, 0, 0, 0, 1.f);
        K3_Bomb(&f, t > 2 * FPS && (t & 2));
    }
    if (sMemes.doing != DO_CLOUD)
        return;
    pos = link->actor.world.pos;
    pos.y += TALL + 74.f + 3.f * Math_SinS((s16)(sMemes.frames * 0x400));
    if (sMemes.doTime < 10)
        pos.y += (10 - sMemes.doTime) * 12.f;
    K3_Frame(&f, &pos, 0, (s16)(Pack_CamYaw(play)), 0, 0.9f);
    K3_Model(K3M_THUNDERCLOUD, &f, t > 40 ? 0x585870ff : 0xd8dce8ff);
    if (t < 48 || t > 54)
        return;
    top = pos;
    pos = link->actor.world.pos;
    K3_Begin(play, 1);
    K3_Bolt(&top, &pos, 16.f, 0xfff4a0ff, (u32)(sMemes.frames / 2));
    K3_LowHalo(&pos, 160.f, 0xfff08080);
}

/*
 * The hooks
 */
static void Memes_Start(PlayState* play, int effect)
{
    if (!Memes_On(CHAOS_HYRULE_MAN) || effect == CHAOS_HYRULE_MAN)
        sMemes.doing = DO_NOTHING;
    switch (effect)
    {
    case CHAOS_SHARK_IN_THE_GRASS:
        sMemes.shark = SHARK_AWAY;
        sMemes.sharkTime = FPS;
        break;
    case CHAOS_ITS_RAINING_LINKS:
        memset(sMemes.rain, 0, sizeof(sMemes.rain));
        break;
    case CHAOS_THIS_IS_HYRULE:
        memset(sMemes.well, 0, sizeof(sMemes.well));
        memset(&sMemes.foes, 0, sizeof(sMemes.foes));
        sMemes.kick = sMemes.words = 0;
        break;
    case CHAOS_HYRULE_MAN:
        sMemes.lastDone = DO_NOTHING;
        sMemes.issue = FPS;
        sMemes.paper = sMemes.cuccoOn = 0;
        break;
    }
}

static void Memes_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SHARK_IN_THE_GRASS:
        sMemes.shark = SHARK_AWAY;
        break;
    case CHAOS_ITS_RAINING_LINKS:
        for (int i = 0; i < RAINS; ++i)
        {
            if (sMemes.rain[i].state)
                Pack_Burst(&sMemes.rain[i].pos, PART_SMOKE, 8, 4.f, 0xffffffb0);
            sMemes.rain[i].state = RAIN_WAIT;
        }
        break;
    case CHAOS_THIS_IS_HYRULE:
        Memes_WellsOver(play, link);
        Foes_Over(play, &sMemes.foes);
        break;
    case CHAOS_HYRULE_MAN:
        sMemes.doing = DO_NOTHING;
        sMemes.cuccoOn = sMemes.paper = 0;
        break;
    }
}

static void Memes_NewScene(void)
{
    sMemes.shark = SHARK_AWAY;
    sMemes.sharkTime = 0;
    memset(sMemes.rain, 0, sizeof(sMemes.rain));
    memset(sMemes.well, 0, sizeof(sMemes.well));
    memset(&sMemes.foes, 0, sizeof(sMemes.foes));
    sMemes.kick = sMemes.words = 0;
    sMemes.doing = DO_NOTHING;
    sMemes.issue = 2 * FPS;
    sMemes.cuccoOn = 0;
}

static void Memes_Update(PlayState* play, Player* link)
{
    sMemes.frames++;
    if (Memes_On(CHAOS_SHARK_IN_THE_GRASS))
        Memes_Shark(play, link);
    if (Memes_On(CHAOS_ITS_RAINING_LINKS))
        Memes_Rain(play, link);
    if (Memes_On(CHAOS_THIS_IS_HYRULE))
        Memes_Hyrule(play, link);
    if (Memes_On(CHAOS_HYRULE_MAN))
        Memes_HyruleMan(play, link);
}

static int Memes_Napping(void)
{
    return sMemes.doing == DO_NAP && sMemes.doTime > READ_IT;
}

static void Memes_LinkMatrix(Actor* link, PlayState* play)
{
    const LoonyWell* w;
    f32 up;

    if (Memes_Napping())
        Loony_Lay(620.f, 2200.f, -0x4000);
    for (int i = 0; i < WELLS; ++i)
    {
        w = &sMemes.well[i];
        if (!w->age || !w->link || w->age > WELL_GONE)
            continue;
        up = w->age < WELL_FALL ? 3400.f * Math_SinS((s16)(w->age * 0x7fff / WELL_FALL)) : -(w->age - WELL_FALL) * (w->age - WELL_FALL) * 40.f;
        Matrix_Translate(0.f, up, 0.f, MTXMODE_APPLY);
    }
}

static void Memes_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    int side;

    if (!Loony_OwnBody(play))
        return;
    side = Loony_Side(limb);
    wave = (s16)(Math_SinS((s16)(sMemes.frames * 0x1800 + side * 0x2400)) * 0xa00);
    if (Memes_LinkInWell())
    {
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1400, wave);
        else if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x600, (s16)(-0x1800 + wave));
        return;
    }
    if (sMemes.kick && Memes_On(CHAOS_THIS_IS_HYRULE))
    {
        /* Wound up, then out with it */
        if (limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, 0, sMemes.kick > KICK_HITS + 1 ? -0x5400 : -0x4c00);
        else if (limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, sMemes.kick > KICK_HITS + 1 ? 0x5800 : 0);
        else if (limb == LIMB_L_THIGH)
            Loony_Rot(rot, 0, 0, 0x500);
        else if (limb == LIMB_L_SHIN)
            Loony_Rot(rot, 0, 0, 0x600);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x2800, 0x6000);
        return;
    }
    if (Memes_Napping())
    {
        if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x700, 0);
        else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x200);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x2400, 0x1400);
        else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, 0, 0);
        return;
    }
    if (sMemes.doing == DO_CLOUD && sMemes.doTime > READ_IT)
    {
        if (limb == LIMB_HEAD)
            rot->z -= 0x1a00;
        else if (limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, 0x300, wave / 2);
        return;
    }
    if (sMemes.doing == DO_RUPEES && sMemes.doTime > READ_IT)
    {
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1400, (s16)(0xc00 + wave));
    }
}

static void Memes_DrawHud(PlayState* play, Gfx** dl)
{
    static const char* const kWords[] = { "HYRULE!", "IS!", "THIS!" };
    int n;

    if (!gChaosState.ctrl)
        return;
    if (Memes_On(CHAOS_THIS_IS_HYRULE) && sMemes.words)
    {
        n = sMemes.words > 21 ? 2 : sMemes.words > 16 ? 1 : 0;
        Art_Center(dl, LOW(178.f), kWords[n], n ? 0xffe0a0ff : 0xff5030ff, n ? 26.f : 38.f, ART_TITLE);
    }
    if (Memes_On(CHAOS_HYRULE_MAN))
        Memes_DrawPaper(dl);
}

static void Memes_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Memes_On(CHAOS_ITS_RAINING_LINKS))
        Memes_DrawRain(play, link);
    if (Memes_On(CHAOS_THIS_IS_HYRULE))
        Memes_DrawHyrule(play);
    if (Memes_On(CHAOS_HYRULE_MAN))
        Memes_DrawMan(play, link);
    if (Memes_On(CHAOS_SHARK_IN_THE_GRASS))
        Memes_DrawShark(play, link);
}

const ChaosPart kLoonyMemes = {
    .start      = Memes_Start,
    .end        = Memes_End,
    .update     = Memes_Update,
    .newScene   = Memes_NewScene,
    .linkMatrix = Memes_LinkMatrix,
    .limb       = Memes_Limb,
    .drawHud    = Memes_DrawHud,
    .drawWorld  = Memes_DrawWorld,
};
