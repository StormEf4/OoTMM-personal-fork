/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * enemies and people. Ceiling Crawlers, Hug It Out, Burrowers, On Strike,
 * Shapeshifters, Backwards Day, Hide and Seek, Will You Marry Me? and Flash
 * Mob.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define MAX_MOBS        20
#define HIGH            430.f           /* Ceiling Crawlers: how far up they wait */
#define HUG_FRAMES      26              /* Hug It Out */
#define HAPPY_FRAMES    (4 * FPS)
#define DIG_FRAMES      12              /* Burrowers */
#define UP_FRAMES       (4 * FPS)       /* ...how long they stay up */
#define RAGE_FRAMES     (6 * FPS)       /* On Strike */
#define KINDS           6               /* Shapeshifters */
#define HIDERS          5               /* Hide and Seek */
#define ASK_FRAMES      (8 * FPS)       /* Will You Marry Me? */
#define BEAT            10              /* Flash Mob: frames a beat */
#define MSG_MAX         200
#define WORDS_MAX       64
#define SFX_CRY         NA_SE_EN_PO_CRY
#define SFX_DRUM        NA_SE_EV_WOOD_HIT
#define SFX_SNAP        0x184d          /* Hands clapping */

/* The text box: its text, decoded */
#if defined(GAME_OOT)
# define MSG_BUF(m)     ((m)->msgBufDecoded)
# define MSG_LEN(m)     ((m)->decodedTextLen)
# define MSG_NEWLINE    0x01
#else
# define MSG_BUF(m)     ((u8*)(m)->decodedBuffer.schar)
# define MSG_LEN(m)     ((m)->unk_11ff0)
# define MSG_NEWLINE    0x11
#endif

enum { MOB_WAIT, MOB_ONE, MOB_TWO, MOB_THREE };

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      seen;
    u8      mode;
    u16     left;
    f32     floor;
    f32     fall;
    Vec3f   pos;
    s16     yaw;
}
WildMob;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      found;
    u8      hop;                /* The thing it hid behind jumps */
    u32     flags;
    Vec3f   pos;
    Vec3f   rock;
    Vec3f   rockV;
    u8      flying;
}
WildHider;

static struct
{
    u16         frames;
    WildMob     mobs[MAX_MOBS];
    WildSwaps   swaps;
    /* Hug It Out */
    Actor*      hugged;
    u8          hug;
    /* On Strike */
    u16         rage;
    /* Shapeshifters */
    s16         kindId[KINDS];
    s16         kindParams[KINDS];
    u8          kinds;
    /* Backwards Day */
    s16         turned;
    /* Hide and Seek */
    WildHider   hiders[HIDERS];
    u8          hiderCount;
    u8          hiderLeft;
    u8          throwing;
    /* Will You Marry Me? */
    Actor*      love;
    s16         loveId;
    u8          loveCat;
    u8          vow;            /* 0 none yet, 1 asking, 2 married, 3 refused */
    u16         ask;
    Vec3f       home;
    s16         homeYaw;
}
sMob;

static int Mob_On(int effect)
{
    return Pack_Running(effect);
}

static WildMob* Mob_Info(PlayState* play, Actor* a)
{
    WildMob* m;
    WildMob* room;

    room = NULL;
    for (int i = 0; i < MAX_MOBS; ++i)
    {
        m = &sMob.mobs[i];
        if (m->actor == a && m->id == a->id)
        {
            m->seen = 2;
            return m;
        }
        if (!m->actor && !room)
            room = m;
    }
    if (!room)
        return NULL;
    memset(room, 0, sizeof(*room));
    room->actor = a;
    room->id = a->id;
    room->seen = 2;
    room->pos = a->world.pos;
    room->floor = Pack_FloorAt(play, &a->world.pos, 20.f);
    room->yaw = (s16)Pack_Rand(0x10000);
    return room;
}

static void Mob_Forget(void)
{
    for (int i = 0; i < MAX_MOBS; ++i)
    {
        if (sMob.mobs[i].actor && !--sMob.mobs[i].seen)
            sMob.mobs[i].actor = NULL;
    }
}

/* Stays as it is, and nothing can hurt it */
static void Mob_Freeze(Actor* a)
{
    a->colChkInfo.damage = 0;
    a->colChkInfo.damageEffect = 0;
    if (a->freezeTimer < 2)
        a->freezeTimer = 2;
}

/*
 * Ceiling Crawlers
 */
static void Mob_Ceiling(PlayState* play, Player* link)
{
    WildMob* m;
    Vec3f to;
    f32 d;

    if (!gChaosState.ctrl)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || (m = Mob_Info(play, a)) == NULL)
            continue;
        d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
        switch (m->mode)
        {
        case MOB_WAIT:
            /* Up it jumps */
            if (m->left)
            {
                m->left--;
                break;
            }
            m->floor = Pack_FloorAt(play, &a->world.pos, 20.f);
            if (m->floor < a->world.pos.y - 300.f)
                m->floor = a->world.pos.y;
            if (d < 900.f)
            {
                PlaySound(SFX_SWING);
                Pack_Burst(&a->world.pos, PART_SMOKE, 6, 3.f, 0xd8d0c0c0);
            }
            m->mode = MOB_ONE;
            break;
        case MOB_ONE:
            /* Up there it crawls, slowly after him */
            Mob_Freeze(a);
            if (a->world.pos.y < m->floor + HIGH)
                a->world.pos.y += 34.f;
            if (d > 20.f && d < 700.f)
            {
                to = Pack_Ahead(&a->world.pos, Wild_Yaw(&a->world.pos, &link->actor.world.pos), 1.7f, 0.f);
                to.y = m->floor;
                d = Pack_FloorAt(play, &to, 60.f);
                if (d > m->floor - 60.f && d < m->floor + 50.f)
                {
                    m->floor = d;
                    a->world.pos.x = to.x;
                    a->world.pos.z = to.z;
                }
            }
            a->prevPos = a->world.pos;
            if (a->world.pos.y < m->floor + HIGH || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 42.f || fabsf(link->actor.world.pos.y - m->floor) > 90.f)
                break;
            m->mode = MOB_TWO;
            m->fall = 0.f;
            PlaySound(SFX_FOUND);
            break;
        case MOB_TWO:
            Mob_Freeze(a);
            m->fall += 3.f;
            a->world.pos.y -= m->fall;
            if (a->world.pos.y > m->floor)
            {
                a->prevPos = a->world.pos;
                break;
            }
            a->world.pos.y = m->floor;
            a->prevPos = a->world.pos;
            a->velocity.y = 0.f;
            a->freezeTimer = 0;
            m->mode = MOB_WAIT;
            m->left = 4 * FPS;
            PlaySound(SFX_THUD);
            Pack_Quake(play, 4, 8);
            Pack_Burst(&a->world.pos, PART_SMOKE, 10, 4.f, 0xd8d0c0d0);
            if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 36.f && fabsf(link->actor.world.pos.y - m->floor) < 60.f)
            {
                Pack_Hurt(play, link, HALF_HEART, 0);
                ChaosBase_Fling(Wild_Yaw(&a->world.pos, &link->actor.world.pos), 8.f, 6);
            }
            break;
        }
    }
}

/* Only their shadows, moving on legs of their own; darker as they come down */
static void Mob_DrawShadows(PlayState* play)
{
    WildMob* m;
    MtxF f;
    Vec3f pos;
    f32 k;
    f32 r;
    u32 color;

    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < MAX_MOBS; ++i)
    {
        m = &sMob.mobs[i];
        if (!m->actor || (m->mode != MOB_ONE && m->mode != MOB_TWO))
            continue;
        pos = m->actor->world.pos;
        k = 1.f - Wild_Clamp((pos.y - m->floor) / HIGH, 0.f, 1.f);
        pos.y = m->floor + 1.2f;
        if (Pack_Outside(play, &pos, 40.f))
            continue;
        r = 34.f - 10.f * k;
        color = 0x00000000 | (u32)(110 + 90 * k);
        K3_Frame(&f, &pos, 0, (s16)(sMob.frames * 0x80 + i * 0x2000), 0, 1.f);
        K3_Pool(&pos, r * 2.9f, color);
        for (int leg = 0; leg < 6; ++leg)
        {
            K3_PartR(K3_BALL, &f, Math_SinS((s16)(leg * 0x2aaa)) * r * 1.05f, 0.f, Math_CosS((s16)(leg * 0x2aaa)) * r * 1.05f, 0,
                (s16)(leg * 0x2aaa + (int)(Math_SinS((s16)(sMob.frames * 0xa00 + leg * 0x5000)) * 0x700)), 0, r * 0.3f, 0.5f, r * 1.1f, color);
        }
    }
}

/*
 * Hug It Out
 */
static void Mob_Hug(PlayState* play, Player* link)
{
    WildMob* m;
    Actor* near;
    Input* input;
    Vec3f pos;
    Vec3f vel;
    f32 best;
    f32 d;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    near = NULL;
    best = 95.f;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (m = Mob_Info(play, a)) == NULL)
            continue;
        Mob_Freeze(a);
        d = Pack_Dist(&a->world.pos, &link->actor.world.pos);
        if (d > 900.f)
            continue;
        if (m->mode == MOB_WAIT)
        {
            if (d < best)
            {
                best = d;
                near = a;
            }
            /* It sobs */
            if ((sMob.frames + m->id) % 3 == 0)
            {
                pos = a->focus.pos;
                pos.x += Pack_RandF(-6.f, 6.f);
                pos.z += Pack_RandF(-6.f, 6.f);
                vel.x = Pack_RandF(-1.f, 1.f);
                vel.y = 1.4f;
                vel.z = Pack_RandF(-1.f, 1.f);
                Pack_Particle(&pos, &vel, PART_DROP, 14, 0x80c8ffff);
            }
            if (d < 400.f && (sMob.frames + (m->yaw & 63)) % 64 == 0)
                PlaySound(SFX_CRY);
        }
        else if (m->mode == MOB_TWO)
        {
            /* Off it goes, happy */
            if (m->left)
                m->left--;
            pos = Pack_Ahead(&a->world.pos, m->yaw, 60.f, 0.f);
            Pack_StepToward(play, a, &pos, 2.6f);
            a->shape.rot.y = m->yaw;
            if (m->left % 9 == 0)
            {
                pos = a->focus.pos;
                pos.y += 14.f;
                vel.x = vel.z = 0.f;
                vel.y = 1.2f;
                Pack_Particle(&pos, &vel, PART_HEART, 24, 0xffa0c0ff);
            }
            if (m->left || !Wild_CanCopy(a))
                continue;
            Pack_Burst(&a->world.pos, PART_HEART, 6, 3.f, 0xffa0c0ff);
            Pack_Burst(&a->world.pos, PART_SMOKE, 6, 2.f, 0xffd0e0c0);
            PlaySound(SFX_POP);
            Actor_Kill(a);
        }
    }
    if (sMob.hug)
    {
        sMob.hug--;
        Brawl_BlockInput(input);
        Brawl_Hold(&link->actor);
        Wild_Safe(link);
        if (!Pack_EnemyOk(play, sMob.hugged))
        {
            sMob.hug = 0;
            return;
        }
        if (sMob.hug % 6 == 0)
        {
            pos = link->bodyPartsPos[BP_HEAD];
            Pack_Burst(&pos, PART_HEART, 2, 2.f, 0xff80b0ff);
        }
        if (sMob.hug)
            return;
        m = Mob_Info(play, sMob.hugged);
        if (m)
        {
            m->mode = MOB_TWO;
            m->left = HAPPY_FRAMES;
            m->yaw = Wild_Yaw(&link->actor.world.pos, &sMob.hugged->world.pos);
        }
        Pack_FloatText(&sMob.hugged->focus.pos, "Thank you!", 0xffb0d0ff, 1);
        PlaySound(SFX_ITEM);
        return;
    }
    if (!near)
        return;
    pos = near->focus.pos;
    pos.y += 20.f;
    if (sMob.frames % 40 == 0)
        Pack_FloatText(&pos, "Hug me!", 0xc0e0ffff, 0);
    if ((input->press.button & A_BUTTON) && Pack_Standing(link))
    {
        sMob.hug = HUG_FRAMES;
        sMob.hugged = near;
        m = Mob_Info(play, near);
        if (m)
            m->mode = MOB_ONE;
        Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &near->world.pos));
        near->shape.rot.y = Wild_Yaw(&near->world.pos, &link->actor.world.pos);
        /* Chest to chest */
        pos = Pack_Ahead(&near->world.pos, near->shape.rot.y, 24.f, 0.f);
        if (!Pack_Blocked(play, &link->actor.world.pos, &pos) && fabsf(near->world.pos.y - link->actor.world.pos.y) < 40.f)
        {
            link->actor.world.pos.x = pos.x;
            link->actor.world.pos.z = pos.z;
        }
        Pack_Note(play, "Aww...", 0xffb0d0ff);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    Pack_Release(input, A_BUTTON);
}

/* A shake with each sob; a squeeze while hugged */
static void Mob_SobDraw(Actor* actor, PlayState* play)
{
    WildMob* m;
    f32 k;

    m = Mob_Info(play, actor);
    if (m && m->mode == MOB_WAIT)
    {
        k = Math_SinS((s16)(sMob.frames * 0x1800 + m->yaw));
        Matrix_Scale(1.f + 0.05f * k, 0.93f - 0.05f * k, 1.f + 0.05f * k, MTXMODE_APPLY);
    }
    else if (m && m->mode == MOB_ONE)
        Matrix_Scale(0.85f, 1.12f, 0.85f, MTXMODE_APPLY);
    else if (m)
        Matrix_RotateZS((s16)(Math_SinS((s16)(sMob.frames * 0xa00)) * 0x900), MTXMODE_APPLY);
    Wild_OwnDraw(&sMob.swaps, actor, play);
}

/*
 * Burrowers
 */
static void Mob_Dirt(const Vec3f* at, int count, f32 speed)
{
    Pack_Burst(at, PART_CONFETTI, count, speed, 0x7c5428ff);
    Pack_Burst(at, PART_SMOKE, count / 2, speed * 0.6f, 0xa88860d0);
}

static void Mob_Burrow(PlayState* play, Player* link)
{
    WildMob* m;
    Vec3f to;
    f32 d;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || (m = Mob_Info(play, a)) == NULL)
            continue;
        d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
        switch (m->mode)
        {
        case MOB_WAIT:
            if (m->left)
            {
                m->left--;
                break;
            }
            if (d > 800.f)
                break;
            m->floor = Pack_FloorAt(play, &a->world.pos, 20.f);
            if (m->floor < a->world.pos.y - 200.f)
                break;
            m->mode = MOB_ONE;
            m->left = DIG_FRAMES;
            m->pos = a->world.pos;
            m->pos.y = m->floor;
            PlaySound(NA_SE_EV_DIG_UP);
            Mob_Dirt(&m->pos, 10, 4.f);
            break;
        case MOB_ONE:
            /* Down */
            Mob_Freeze(a);
            m->left--;
            a->world.pos.y = m->floor - 80.f * (1.f - (f32)m->left / DIG_FRAMES);
            a->prevPos = a->world.pos;
            if (!m->left)
            {
                m->mode = MOB_TWO;
                m->left = 5 * FPS;
            }
            break;
        case MOB_TWO:
            /* Under the ground, after him */
            Mob_Freeze(a);
            m->left--;
            m->yaw = Wild_Yaw(&m->pos, &link->actor.world.pos);
            d = Pack_DistXZ(&m->pos, &link->actor.world.pos);
            to = Pack_Ahead(&m->pos, m->yaw, d < 5.5f ? d : 5.5f, 0.f);
            y = Pack_FloorAt(play, &to, 60.f);
            if (y > m->pos.y - 60.f && y < m->pos.y + 50.f && !Pack_Blocked(play, &m->pos, &to))
            {
                m->pos = to;
                m->pos.y = y;
            }
            a->world.pos = m->pos;
            a->world.pos.y -= 90.f;
            a->prevPos = a->world.pos;
            if (sMob.frames % 12 == 0 && d < 400.f)
                PlaySound(NA_SE_EV_DIG_UP);
            if (sMob.frames % 4 == 0)
                Mob_Dirt(&m->pos, 2, 2.f);
            if (m->left && (d > 16.f || fabsf(link->actor.world.pos.y - m->pos.y) > 40.f))
                break;
            m->mode = MOB_THREE;
            m->left = 7;
            m->floor = m->pos.y;
            break;
        case MOB_THREE:
            /* A tremble, and out */
            Mob_Freeze(a);
            if (--m->left)
            {
                Mob_Dirt(&m->pos, 3, 3.f);
                break;
            }
            a->world.pos = a->prevPos = m->pos;
            a->velocity.y = 0.f;
            a->freezeTimer = 0;
            m->mode = MOB_WAIT;
            m->left = UP_FRAMES;
            PlaySound(NA_SE_EV_EXPLOSION);
            Pack_Quake(play, 5, 8);
            Mob_Dirt(&m->pos, 22, 7.f);
            if (Pack_DistXZ(&m->pos, &link->actor.world.pos) < 42.f && fabsf(link->actor.world.pos.y - m->pos.y) < 50.f)
            {
                Pack_Hurt(play, link, HALF_HEART, 0);
                link->actor.velocity.y = 9.f;
                ChaosBase_Fling(m->yaw, 6.f, 8);
                ChaosBase_SafeFall();
            }
            break;
        }
    }
}

static void Mob_DrawMounds(PlayState* play)
{
    WildMob* m;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < MAX_MOBS; ++i)
    {
        m = &sMob.mobs[i];
        if (!m->actor || m->mode == MOB_WAIT || Pack_Outside(play, &m->pos, 50.f))
            continue;
        k = m->mode == MOB_ONE ? 1.f - (f32)m->left / DIG_FRAMES : m->mode == MOB_THREE ? 1.4f : 1.f;
        k *= 1.f + 0.06f * Math_SinS((s16)(sMob.frames * 0x2000 + i * 0x3000));
        K3_Frame(&f, &m->pos, 0, m->yaw, 0, 1.f);
        K3_ModelR(K3M_DIRT_MOUND, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, k, 1.f, 0);
    }
}

/*
 * On Strike
 */
static void Mob_Strike(PlayState* play, Player* link)
{
    static const char* const kChants[] = { "What do we want?", "Better drops!", "When?", "NOW!", "No more swords!", "Hey hey, ho ho!" };
    Vec3f pos;
    int hit;

    if (!gChaosState.ctrl)
        return;
    hit = gPackEv.enemyHits;
    if (hit && !sMob.rage)
    {
        Brawl_Banner("CHARGE!", 0xff4030ff, 40);
        PlaySound(NA_SE_EV_KID_HORSE_NEIGH);
        PlaySound(SFX_FOUND);
    }
    if (hit)
        sMob.rage = RAGE_FRAMES;
    if (sMob.rage)
        sMob.rage--;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (sMob.rage)
        {
            /* All of them at once */
            if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 60.f)
                Pack_StepToward(play, a, &link->actor.world.pos, 5.f);
            if (sMob.frames % 7 == 0)
            {
                pos = a->focus.pos;
                pos.y += 10.f;
                Pack_Burst(&pos, PART_SMOKE, 1, 1.5f, 0xff6040c0);
            }
            continue;
        }
        Brawl_Hold(a);
        Math_ScaledStepToS(&a->shape.rot.y, Wild_Yaw(&a->world.pos, &link->actor.world.pos), 0x400);
        if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 600.f && Pack_Rand(6 * FPS) == 0)
        {
            pos = a->focus.pos;
            pos.y += 40.f;
            Pack_FloatText(&pos, kChants[(sMob.frames / 40) % ARRAY_COUNT(kChants)], 0xffffffff, 0);
        }
    }
}

static void Mob_DrawPickets(PlayState* play)
{
    static const u8 kSigns[] = { K3M_PICKET_PAY, K3M_PICKET_HITS, K3M_PICKET_DAY, K3M_PICKET_HP };
    MtxF f;
    Vec3f pos;
    int i;
    f32 k;

    if (sMob.rage)
        return;
    K3_Begin(play, 0);
    i = 0;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || i >= 12)
            continue;
        i++;
        if (Pack_Outside(play, &a->focus.pos, 50.f))
            continue;
        k = Math_SinS((s16)(sMob.frames * 0x700 + i * 0x3000));
        pos = Pack_Ahead(&a->world.pos, a->shape.rot.y + 0x4000, 16.f + a->colChkInfo.cylRadius * 0.4f, Wild_Middle(a) + 4.f * fabsf(k));
        K3_Frame(&f, &pos, 0x200, a->shape.rot.y, (s16)(k * 0xa00), 1.f);
        K3_Model(kSigns[(i + a->id) & 3], &f, 0);
    }
}

/*
 * Shapeshifters
 */
static void Mob_Kinds(PlayState* play)
{
    int known;

    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !Wild_CanCopy(a) || sMob.kinds >= KINDS)
            continue;
        known = 0;
        for (int i = 0; i < sMob.kinds; ++i)
            known |= sMob.kindId[i] == a->id;
        if (known)
            continue;
        sMob.kindId[sMob.kinds] = a->id;
        sMob.kindParams[sMob.kinds++] = a->params;
    }
}

static void Mob_Shift(PlayState* play, Player* link)
{
    Actor* a;
    Actor* made;
    Vec3f pos;
    int k;

    if (gPackEv.room)
        sMob.kinds = 0;
    Mob_Kinds(play);
    if (sMob.kinds < 2)
        return;
    for (int i = 0; i < gPackEv.enemyHits; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!Pack_EnemyOk(play, a) || !Pack_LiveEnemy(a) || !Wild_CanCopy(a))
            continue;
        k = Pack_Rand(sMob.kinds);
        if (sMob.kindId[k] == a->id)
            k = (k + 1) % sMob.kinds;
        pos = a->world.pos;
        made = Actor_Spawn(&play->actorCtx, play, sMob.kindId[k], pos.x, pos.y + 5.f, pos.z, 0, a->shape.rot.y, 0, sMob.kindParams[k]);
        if (!made)
            continue;
        Actor_Kill(a);
        pos.y += 20.f;
        Pack_Burst(&pos, PART_SMOKE, 12, 4.f, 0xd0a0ffd0);
        Pack_Burst(&pos, PART_STAR, 8, 5.f, 0xe0b0ffff);
        PlaySound(SFX_POP);
        PlaySound(NA_SE_EN_BUBLE_WING);
        Pack_FloatText(&pos, "Poof!", 0xe0b0ffff, 1);
    }
}

/*
 * Backwards Day
 */
/* The words of one box, last first, in lines no longer than its own were */
static void Mob_TurnText(u8* buf, int len)
{
    char text[MSG_MAX + 1];
    u8 start[WORDS_MAX];
    u8 size[WORDS_MAX];
    int from;
    int to;
    int n;
    int count;
    int wide;
    int line;
    int lines;
    int at;
    u8 c;

    from = 0;
    /* Its codes at the start stay */
    while (from < len && !(buf[from] >= 0x20 && buf[from] < 0x7f))
    {
#if defined(GAME_OOT)
        if (buf[from] == 0x05 || buf[from] == 0x06 || buf[from] == 0x0c || buf[from] == 0x0e || buf[from] == 0x14 || buf[from] == 0x13 || buf[from] == 0x1e)
            from++;
        else if (buf[from] == 0x12 || buf[from] == 0x07 || buf[from] == 0x11)
            from += 2;
#else
        if (buf[from] == 0x14)
            from++;
        else if (buf[from] >= 0x1b && buf[from] <= 0x1f)
            from += 2;
        else if (buf[from] == 0xbf)
            return;
#endif
        from++;
    }
    /* Words, up to the first code that isn't a line or a color */
    n = count = wide = line = lines = 0;
    at = -1;
    for (to = from; to < len; ++to)
    {
        c = buf[to];
        if (c > 0x20 && (c < 0x7f || c >= 0xc0 || (c >= 0x80 && c < 0x9f)))
        {
            if (at < 0)
            {
                if (count >= WORDS_MAX)
                    return;
                at = count++;
                start[at] = n;
                size[at] = 0;
            }
            text[n++] = c;
            size[at]++;
            line++;
            continue;
        }
        at = -1;
        if (c == 0x20)
        {
            line++;
            continue;
        }
        if (c == MSG_NEWLINE)
        {
            lines++;
            wide = line > wide ? line : wide;
            line = 0;
            continue;
        }
#if defined(GAME_OOT)
        if (c == 0x05)
        {
            to++;
            continue;
        }
#else
        if (c <= 0x08)
            continue;
#endif
        break;
    }
    if (to > len)
        to = len;
    wide = line > wide ? line : wide;
    if (count < 2)
        return;
    /* Written again (the colors' room is spaces now, at its end) */
    at = from;
    line = 0;
    for (int i = count - 1; i >= 0 && at < to; --i)
    {
        if (line)
        {
            if (line + 1 + size[i] > wide && lines)
            {
                buf[at++] = MSG_NEWLINE;
                lines--;
                line = 0;
            }
            else
            {
                buf[at++] = ' ';
                line++;
            }
        }
        for (int k = 0; k < size[i] && at < to; ++k)
            buf[at++] = text[start[i] + k];
        line += size[i];
    }
    while (at < to)
        buf[at++] = ' ';
}

static void Mob_Backwards(PlayState* play, Player* link)
{
    MessageContext* msg;
    int len;

    msg = &play->msgCtx;
    if (msg->msgMode != MSGMODE_TEXT_DISPLAYING)
    {
        sMob.turned = 0;
        return;
    }
    len = MSG_LEN(msg);
    if (len > MSG_MAX)
        len = MSG_MAX;
    if (sMob.turned || len < 2)
        return;
    sMob.turned = 1;
    Mob_TurnText(MSG_BUF(msg), len);
}

static void Mob_BackDraw(Actor* actor, PlayState* play)
{
    Matrix_RotateYS(0x8000, MTXMODE_APPLY);
    Wild_OwnDraw(&sMob.swaps, actor, play);
}

/*
 * Hide and Seek
 */
static int Mob_HiderOk(PlayState* play, WildHider* h)
{
    return Pack_ActorOk(play, h->actor, ACTORCAT_NPC) && h->actor->id == h->id;
}

static void Mob_Hide(PlayState* play, Player* link)
{
    WildHider* h;

    sMob.hiderCount = 0;
    EACH_ACTOR(a, play, ACTORCAT_NPC)
    {
        if (sMob.hiderCount >= HIDERS || !Pack_Person(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 1200.f)
            continue;
        h = &sMob.hiders[sMob.hiderCount];
        memset(h, 0, sizeof(*h));
        if (!Pack_Spot(play, &link->actor.world.pos, 170.f, 520.f, &h->pos))
            continue;
        h->actor = a;
        h->id = a->id;
        h->flags = a->flags & 1;
        a->flags &= ~1;                     /* Not there to be talked to */
        Pack_Burst(&a->world.pos, PART_SMOKE, 8, 3.f, 0xffffffc0);
        sMob.hiderCount++;
    }
    sMob.hiderLeft = sMob.hiderCount;
}

static void Mob_ComeBack(PlayState* play, WildHider* h)
{
    if (!h->found && Mob_HiderOk(play, h))
        h->actor->flags |= h->flags;
    h->found = 1;
}

static void Mob_Seek(PlayState* play, Player* link)
{
    static const char* const kSounds[] = { "tee hee", "shh!", "over here!", "you'll never find me" };
    WildHider* h;
    Vec3f pos;

    for (int i = 0; i < sMob.hiderCount; ++i)
    {
        h = &sMob.hiders[i];
        if (h->hop)
            h->hop--;
        if (h->found)
            continue;
        if (!Mob_HiderOk(play, h))
        {
            h->found = 1;
            sMob.hiderLeft--;
            continue;
        }
        h->actor->flags &= ~1;
        if (!gChaosState.ctrl)
            continue;
        pos = h->pos;
        pos.y += 34.f;
        if (Pack_Rand(5 * FPS) == 0)
        {
            Pack_FloatText(&pos, kSounds[Pack_Rand(ARRAY_COUNT(kSounds))], 0xffffffff, 0);
            h->hop = 8;
        }
        if (Pack_DistXZ(&h->pos, &link->actor.world.pos) > 58.f || fabsf(h->pos.y - link->actor.world.pos.y) > 60.f)
            continue;
        /* Got it */
        Mob_ComeBack(play, h);
        sMob.hiderLeft--;
        h->hop = 14;
        PlaySound(SFX_DECIDE);
        PlaySound(SFX_POP);
        Pack_FloatText(&pos, "Found me!", 0xffe060ff, 1);
        Pack_Confetti(&pos, 14, 5.f);
        if (!sMob.hiderLeft)
        {
            Brawl_Banner("Found everyone!", 0x80ff80ff, 50);
            Pack_AddRupees(20);
            PlaySound(SFX_ITEM);
            Pack_End(CHAOS_HIDE_AND_SEEK);
        }
    }
}

static void Mob_ThrowAll(PlayState* play)
{
    WildHider* h;
    int any;

    any = 0;
    for (int i = 0; i < sMob.hiderCount; ++i)
    {
        h = &sMob.hiders[i];
        if (h->found)
            continue;
        Mob_ComeBack(play, h);
        h->flying = 2 * FPS;
        h->rock = h->pos;
        h->rock.y += 30.f;
        h->rockV.y = 11.f;
        any = 1;
    }
    if (!any)
        return;
    sMob.throwing = 2 * FPS + 4;
    Brawl_Banner("TIME'S UP!", 0xff6040ff, 40);
    PlaySound(SFX_SWING);
}

/* All at once, in an arc, to where he stands when they leave the hands */
static void Mob_Rocks(PlayState* play, Player* link)
{
    WildHider* h;
    f32 k;

    sMob.throwing--;
    for (int i = 0; i < sMob.hiderCount; ++i)
    {
        h = &sMob.hiders[i];
        if (!h->flying)
            continue;
        h->flying--;
        k = 1.f / (h->flying > 6 ? h->flying - 5 : 1.f);
        h->rock.x += (link->actor.world.pos.x - h->rock.x) * k;
        h->rock.z += (link->actor.world.pos.z - h->rock.z) * k;
        h->rock.y += h->rockV.y;
        h->rockV.y -= 22.f / (2 * FPS - 6);
        if (h->flying > 5 && (h->flying > 20 || h->rock.y > link->actor.world.pos.y + 30.f))
            continue;
        h->flying = 0;
        PlaySound(SFX_THUD);
        Wild_Shards(&h->rock, 10, 4.f, 0x908070ff, 0x605040ff);
        if (Pack_DistXZ(&h->rock, &link->actor.world.pos) < 40.f)
            Pack_Hurt(play, link, QUARTER_HEART, 0);
    }
}

static void Mob_DrawHiders(PlayState* play)
{
    static const u8 kThings[] = { K3M_CRATE, K3M_CLAY_POT, K3M_HIDE_BUSH };
    static const u8 kSizes[] = { 38, 15, 10 };
    WildHider* h;
    MtxF f;
    Vec3f pos;
    Vec3s rot;
    f32 peek;
    s16 yaw;
    int n;

    for (int i = 0; i < sMob.hiderCount; ++i)
    {
        h = &sMob.hiders[i];
        if (h->flying)
        {
            K3_Begin(play, 0);
            K3_Frame(&f, &h->rock, (s16)(h->flying * 0x900), (s16)(h->flying * 0x500), 0, 0.8f);
            K3_Model(K3M_BOULDER, &f, 0);
        }
        if (h->found && !h->hop && !sMob.throwing)
            continue;
        yaw = Wild_Yaw(&h->pos, &play->view.eye);
        n = i % 3;
        pos = h->pos;
        pos.y += h->hop > 7 ? (14 - h->hop) * 1.5f : h->hop * 1.5f;
        K3_Begin(play, 0);
        K3_Frame(&f, &pos, 0, yaw, h->hop ? (s16)(Math_SinS((s16)(h->hop * 0x2000)) * 0x600) : 0, kSizes[n] / 10.f);
        K3_Model(kThings[n], &f, 0);
        if (h->found || !Mob_HiderOk(play, h) || Pack_Outside(play, &h->pos, 80.f))
            continue;
        /* It looks out from behind now and then: to the left, to the right */
        peek = Math_SinS((s16)(sMob.frames * 0x140 + i * 0x3500));
        peek = peek * fabsf(peek) * 26.f;
        pos = Pack_Ahead(&h->pos, yaw + 0x8000, 22.f, 0.f);
        pos.x += Math_CosS(yaw) * peek;
        pos.z -= Math_SinS(yaw) * peek;
        rot.x = 0;
        rot.y = yaw;
        rot.z = (s16)(-peek * 60.f);
        Wild_DrawActor(play, h->actor, &pos, &rot, 0.8f, NULL);
    }
}

/*
 * Will You Marry Me?
 */
static int Mob_LoveOk(PlayState* play)
{
    return Pack_ActorOk(play, sMob.love, sMob.loveCat) && sMob.love->id == sMob.loveId && (sMob.loveCat != ACTORCAT_ENEMY || Pack_LiveEnemy(sMob.love));
}

static void Mob_FindLove(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_NPC, ACTORCAT_ENEMY };
    f32 best;
    f32 d;

    sMob.love = NULL;
    best = 700.f;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || (c ? !Pack_LiveEnemy(a) : !Pack_Person(a)))
                continue;
            d = Pack_Dist(&a->world.pos, &link->actor.world.pos);
            if (d >= best)
                continue;
            best = d;
            sMob.love = a;
            sMob.loveId = a->id;
            sMob.loveCat = kCats[c];
        }
    }
}

static void Mob_Goodbye(PlayState* play)
{
    /* Back where it was, as nothing happened */
    if (!Mob_LoveOk(play))
        return;
    sMob.love->freezeTimer = 0;
    if (sMob.loveCat != ACTORCAT_ENEMY)
    {
        Pack_Burst(&sMob.love->world.pos, PART_SMOKE, 8, 3.f, 0xffffffc0);
        sMob.love->world.pos = sMob.love->prevPos = sMob.home;
        sMob.love->shape.rot.y = sMob.homeYaw;
    }
}

static void Mob_Marry(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    Vec3f vel;
    s16 yaw;

    if (sMob.vow == 3)
        return;
    if (!sMob.vow)
    {
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        Mob_FindLove(play, link);
        if (!sMob.love)
        {
            Pack_End(CHAOS_WILL_YOU_MARRY_ME);
            return;
        }
        sMob.home = sMob.love->world.pos;
        sMob.homeYaw = sMob.love->shape.rot.y;
        sMob.vow = 1;
        sMob.ask = 0;
        PlaySound(SFX_FOUND);
    }
    if (!Mob_LoveOk(play))
    {
        sMob.vow = 3;
        Pack_End(CHAOS_WILL_YOU_MARRY_ME);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    yaw = Wild_Yaw(&sMob.love->world.pos, &link->actor.world.pos);
    Mob_Freeze(sMob.love);
    Math_ScaledStepToS(&sMob.love->shape.rot.y, yaw, 0xc00);
    if (sMob.vow == 1)
    {
        /* It comes to him, and asks */
        Pack_FreezeAll(play, 2, 0);
        input = Wild_Input(play);
        Brawl_Turn(link, yaw + 0x8000);
        sMob.ask++;
        if (Pack_DistXZ(&sMob.love->world.pos, &link->actor.world.pos) > 60.f && sMob.ask < 3 * FPS)
        {
            Pack_StepToward(play, sMob.love, &link->actor.world.pos, 9.f);
            Brawl_BlockInput(input);
            return;
        }
        if (sMob.ask % 14 == 0)
        {
            pos = sMob.love->focus.pos;
            pos.y += 12.f;
            Pack_Burst(&pos, PART_HEART, 2, 2.f, 0xff90b8ff);
        }
        if ((input->press.button & A_BUTTON) && sMob.ask > 10)
        {
            sMob.vow = 2;
            Brawl_Banner("Just married!", 0xffa0c8ff, 50);
            PlaySound(SFX_BELL);
            PlaySound(SFX_ITEM);
            pos = link->actor.focus.pos;
            Pack_Confetti(&pos, 40, 7.f);
            Pack_Burst(&pos, PART_HEART, 8, 4.f, 0xff80b0ff);
        }
        else if ((input->press.button & B_BUTTON) || sMob.ask > ASK_FRAMES)
        {
            sMob.vow = 3;
            PlaySound(NA_SE_IT_LASH);
            Pack_FloatText(&sMob.love->focus.pos, "Hmph!", 0xff6060ff, 1);
            Pack_Note(play, "SLAP!", 0xff8060ff);
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            ChaosBase_Fling(yaw, 13.f, 9);
            Pack_Burst(&link->actor.focus.pos, PART_STAR, 8, 4.f, 0xffe060ff);
            Mob_Goodbye(play);
            Pack_End(CHAOS_WILL_YOU_MARRY_ME);
        }
        Brawl_BlockInput(input);
        return;
    }
    /* For better, for worse */
    if (Pack_DistXZ(&sMob.love->world.pos, &link->actor.world.pos) > 65.f)
        Pack_StepToward(play, sMob.love, &link->actor.world.pos, 7.f);
    if (Pack_DistXZ(&sMob.love->world.pos, &link->actor.world.pos) > 420.f)
    {
        pos = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x8000, 60.f, 0.f);
        if (!Pack_Blocked(play, &link->actor.world.pos, &pos) && fabsf(Pack_FloorAt(play, &pos, 40.f) - link->actor.world.pos.y) < 50.f)
        {
            sMob.love->world.pos = sMob.love->prevPos = pos;
            Pack_Burst(&pos, PART_HEART, 5, 3.f, 0xff90b8ff);
        }
    }
    if (sMob.frames % 12 == 0)
    {
        pos = sMob.love->focus.pos;
        pos.y += 14.f;
        vel.x = Pack_RandF(-0.8f, 0.8f);
        vel.y = 1.6f;
        vel.z = Pack_RandF(-0.8f, 0.8f);
        Pack_Particle(&pos, &vel, PART_HEART, 26, 0xff80b0ff);
    }
    if (Pack_Rand(8 * FPS) == 0)
    {
        static const char* const kSweet[] = { "Honey!", "Wait for me!", "Did you take the trash out?", "I love you!", "We need to talk." };

        Pack_FloatText(&sMob.love->focus.pos, kSweet[Pack_Rand(ARRAY_COUNT(kSweet))], 0xffc0d8ff, 0);
    }
}

static void Mob_Divorce(PlayState* play)
{
    char buf[24];
    int half;

    if (sMob.vow == 2)
    {
        half = gSave.info.playerData.rupees / 2;
        Pack_AddRupees(-half);
        Brawl_Copy(buf, "Divorced! -");
        Pack_Number(buf + 11, half);
        Brawl_Cat(buf, " rupees");
        Brawl_Banner(buf, 0xff8080ff, 70);
        PlaySound(SFX_RUPEE_COUNT);
        PlaySound(SFX_LAUGH);
    }
    if (sMob.vow == 1 || sMob.vow == 2)
        Mob_Goodbye(play);
    sMob.vow = 0;
}

static void Mob_HudMarry(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    if (sMob.vow != 1 || !Mob_LoveOk(play))
        return;
    pos = sMob.love->focus.pos;
    pos.y += 26.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
    {
        x = 160.f;
        y = 90.f;
    }
    Art_Bubble(dl, Wild_Clamp(x, 70.f, 250.f), Wild_Clamp(y, 60.f, LOW(170.f)), "Will you marry me?", 0xfff0f8f0, 0xa02058ff);
    Art_Panel(dl, 92, LOW(182), 228, LOW(211), 0xa03060f0, 0x400c24f0, 0xffc0d8ff);
    Art_Flow(dl, ART_WEAVE, 94, LOW(184), 226, LOW(209), 0.f, 0.f, 0.5f, 0x30001040);
    for (int i = -1; i <= 1; i += 2)
        Art_Badge(dl, ART_HEART, 160 + i * 68, LOW(183), 8.f + Math_SinS((s16)(gChaosState.ticks * 0x800)), 0xff5080ff);
    Art_Text(dl, 107, LOW(189), ART_A " Yes", 0xffffffff, 15.f, ART_SHADOW);
    Art_Text(dl, 172, LOW(189), ART_B " No", 0xffffffff, 15.f, ART_SHADOW);
}

/*
 * Flash Mob: everyone's steps, the same for all, on the beat
 */
static void Mob_Step(f32 unit)
{
    int beat;
    f32 t;
    f32 bounce;

    beat = (sMob.frames / BEAT) % 16;
    t = (f32)(sMob.frames % BEAT) / BEAT;
    bounce = Math_SinS((s16)(t * 0x8000));
    if (beat < 4)
    {
        /* Step to one side, to the other */
        Matrix_Translate((beat & 1 ? -1.f : 1.f) * (0.5f - 0.5f * Math_CosS((s16)(t * 0x10000))) * 14.f * unit, bounce * 5.f * unit, 0.f, MTXMODE_APPLY);
        Matrix_RotateZS((s16)((beat & 1 ? 1.f : -1.f) * bounce * 0x700), MTXMODE_APPLY);
    }
    else if (beat < 8)
    {
        /* A quarter turn and a clap, all the way around */
        Matrix_RotateYS((s16)((beat - 4 + Wild_Clamp(t * 2.f, 0.f, 1.f)) * 0x4000), MTXMODE_APPLY);
        Matrix_Translate(0.f, bounce * 7.f * unit, 0.f, MTXMODE_APPLY);
    }
    else if (beat < 12)
    {
        /* Down, up, down, up */
        Matrix_Scale(1.f + 0.18f * bounce, 1.f - 0.3f * bounce, 1.f + 0.18f * bounce, MTXMODE_APPLY);
        Matrix_RotateYS((s16)((beat & 1 ? 1 : -1) * 0xa00), MTXMODE_APPLY);
    }
    else if (beat < 15)
        Matrix_RotateXS((s16)(Math_SinS((s16)(t * 0x10000)) * 0x900), MTXMODE_APPLY);
    else
    {
        /* The big one: a jump and a full turn */
        Matrix_Translate(0.f, bounce * 34.f * unit, 0.f, MTXMODE_APPLY);
        Matrix_RotateYS((s16)(t * 0x10000), MTXMODE_APPLY);
    }
}

static void Mob_DanceDraw(Actor* actor, PlayState* play)
{
    Mob_Step(1.f / (actor->scale.y > 0.0001f ? actor->scale.y : 0.01f));
    Wild_OwnDraw(&sMob.swaps, actor, play);
}

static void Mob_Dance(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Vec3f pos;
    s16 cam;
    int beat;

    beat = sMob.frames / BEAT;
    if (sMob.frames % BEAT == 0)
    {
        PlaySound(beat % 4 == 0 ? SFX_DRUM : beat & 1 ? SFX_SNAP : SFX_SKIP);
        if (beat % 16 >= 4 && beat % 16 < 8)
            PlaySound(SFX_TICK);
        for (int i = 0; i < 3; ++i)
        {
            pos = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), Pack_RandF(40.f, 190.f), Pack_RandF(40.f, 100.f));
            Pack_Burst(&pos, PART_NOTE, 1, 1.5f, kPackColors[Pack_Rand(8)]);
        }
    }
    cam = Pack_CamYaw(play) + 0x8000;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a)))
                continue;
            if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 1300.f)
                continue;
            Mob_Freeze(a);
            Math_ScaledStepToS(&a->shape.rot.y, cam, 0x1000);
        }
    }
}

/*
 * The hooks
 */
static int Mob_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_CEILING_CRAWLERS:
    case CHAOS_HUG_IT_OUT:
    case CHAOS_BURROWERS:
    case CHAOS_ON_STRIKE:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_SHAPESHIFTERS:
        sMob.kinds = 0;
        Mob_Kinds(play);
        return sMob.kinds > 1;
    case CHAOS_BACKWARDS_DAY:
        return Pack_PeopleCount(play) > 0;
    case CHAOS_HIDE_AND_SEEK:
        return Pack_PeopleCount(play) > 0 && Pack_Standing(link);
    case CHAOS_WILL_YOU_MARRY_ME:
        if (!Pack_Standing(link))
            return 0;
        Mob_FindLove(play, link);
        return sMob.love != NULL;
    case CHAOS_FLASH_MOB:
        return Pack_PeopleCount(play) + Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Mob_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CEILING_CRAWLERS:
    case CHAOS_HUG_IT_OUT:
    case CHAOS_BURROWERS:
        memset(sMob.mobs, 0, sizeof(sMob.mobs));
        sMob.hug = 0;
        break;
    case CHAOS_ON_STRIKE:
        sMob.rage = 0;
        break;
    case CHAOS_SHAPESHIFTERS:
        sMob.kinds = 0;
        break;
    case CHAOS_BACKWARDS_DAY:
        sMob.turned = 0;
        break;
    case CHAOS_HIDE_AND_SEEK:
        sMob.throwing = 0;
        Mob_Hide(play, GET_PLAYER(play));
        break;
    case CHAOS_WILL_YOU_MARRY_ME:
        sMob.vow = 0;
        break;
    }
}

/* Whoever is up there or down there is on the ground again */
static void Mob_Ground(PlayState* play)
{
    WildMob* m;

    for (int i = 0; i < MAX_MOBS; ++i)
    {
        m = &sMob.mobs[i];
        if (m->actor && m->mode != MOB_WAIT && Pack_EnemyOk(play, m->actor))
        {
            m->actor->world.pos.y = m->floor;
            m->actor->prevPos = m->actor->world.pos;
            m->actor->freezeTimer = 0;
            m->actor->velocity.y = 0.f;
        }
        m->actor = NULL;
    }
}

static void Mob_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CEILING_CRAWLERS:
    case CHAOS_BURROWERS:
        Mob_Ground(play);
        break;
    case CHAOS_HIDE_AND_SEEK:
        Mob_ThrowAll(play);
        break;
    case CHAOS_WILL_YOU_MARRY_ME:
        Mob_Divorce(play);
        break;
    }
}

static void Mob_NewScene(void)
{
    memset(sMob.mobs, 0, sizeof(sMob.mobs));
    sMob.hug = 0;
    sMob.kinds = 0;
    sMob.hiderCount = sMob.throwing = 0;
    /* A marriage ends with the area it was made in */
    if (sMob.vow)
        sMob.vow = 3;
}

static int Mob_Busy(void)
{
    return sMob.throwing != 0;
}

static void Mob_Update(PlayState* play, Player* link)
{
    sMob.frames++;
    Mob_Forget();
    if (Mob_On(CHAOS_CEILING_CRAWLERS))
        Mob_Ceiling(play, link);
    if (Mob_On(CHAOS_HUG_IT_OUT))
        Mob_Hug(play, link);
    if (Mob_On(CHAOS_BURROWERS))
        Mob_Burrow(play, link);
    if (Mob_On(CHAOS_ON_STRIKE))
        Mob_Strike(play, link);
    if (Mob_On(CHAOS_SHAPESHIFTERS))
        Mob_Shift(play, link);
    if (Mob_On(CHAOS_BACKWARDS_DAY))
        Mob_Backwards(play, link);
    if (Mob_On(CHAOS_HIDE_AND_SEEK))
        Mob_Seek(play, link);
    if (sMob.throwing)
        Mob_Rocks(play, link);
    if (Mob_On(CHAOS_WILL_YOU_MARRY_ME))
        Mob_Marry(play, link);
    if (Mob_On(CHAOS_FLASH_MOB))
        Mob_Dance(play, link);
}

static void Mob_PreDraw(PlayState* play)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    WildMob* m;

    if (Mob_On(CHAOS_CEILING_CRAWLERS) || Mob_On(CHAOS_BURROWERS))
    {
        for (int i = 0; i < MAX_MOBS; ++i)
        {
            m = &sMob.mobs[i];
            if (m->actor && Pack_EnemyOk(play, m->actor) && (Mob_On(CHAOS_BURROWERS) ? m->mode > MOB_ONE : m->mode == MOB_ONE))
                Wild_Swap(&sMob.swaps, m->actor, Wild_NoDraw);
        }
    }
    if (Mob_On(CHAOS_HUG_IT_OUT))
    {
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a))
                Wild_Swap(&sMob.swaps, a, Mob_SobDraw);
        }
    }
    if (Mob_On(CHAOS_HIDE_AND_SEEK))
    {
        for (int i = 0; i < sMob.hiderCount; ++i)
        {
            if (!sMob.hiders[i].found && Mob_HiderOk(play, &sMob.hiders[i]))
                Wild_Swap(&sMob.swaps, sMob.hiders[i].actor, Wild_NoDraw);
        }
    }
    if (Mob_On(CHAOS_BACKWARDS_DAY))
    {
        EACH_ACTOR(a, play, ACTORCAT_NPC)
        {
            if (Pack_Person(a) && (a->world.pos.x != a->prevPos.x || a->world.pos.z != a->prevPos.z))
                Wild_Swap(&sMob.swaps, a, Mob_BackDraw);
        }
    }
    if (Mob_On(CHAOS_FLASH_MOB))
    {
        for (int c = 0; c < 2; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (a->draw && (c ? Pack_Person(a) : Pack_LiveEnemy(a)))
                    Wild_Swap(&sMob.swaps, a, Mob_DanceDraw);
            }
        }
    }
}

static void Mob_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sMob.swaps);
}

static void Mob_LinkMatrix(Actor* link, PlayState* play)
{
    if (Mob_On(CHAOS_FLASH_MOB) && LINK_SPEED((Player*)link) < 0.5f && Pack_Standing((Player*)link))
        Mob_Step(100.f);
}

static void Mob_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    /* His arms around it */
    if (Mob_On(CHAOS_HUG_IT_OUT) && sMob.hug)
    {
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = limbIndex == LIMB_L_SHOULDER ? 0x600 : -0x600;
            rot->z = 0x4400;
        }
        else if (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM)
        {
            rot->x = 0;
            rot->y = limbIndex == LIMB_L_FOREARM ? 0x1800 : -0x1800;
            rot->z = 0;
        }
    }
}

static void Mob_DrawWorld(PlayState* play)
{
    if (Mob_On(CHAOS_CEILING_CRAWLERS))
        Mob_DrawShadows(play);
    if (Mob_On(CHAOS_BURROWERS))
        Mob_DrawMounds(play);
    if (Mob_On(CHAOS_ON_STRIKE))
        Mob_DrawPickets(play);
    if (Mob_On(CHAOS_HIDE_AND_SEEK) || sMob.throwing)
        Mob_DrawHiders(play);
}

static void Mob_DrawHud(PlayState* play, Gfx** dl)
{
    char buf[24];

    if (Mob_On(CHAOS_WILL_YOU_MARRY_ME))
        Mob_HudMarry(play, dl);
    if (Mob_On(CHAOS_HIDE_AND_SEEK) && sMob.hiderCount)
    {
        Brawl_Copy(buf, "Found ");
        Pack_Number(buf + 6, sMob.hiderCount - sMob.hiderLeft);
        Brawl_Cat(buf, " of ");
        Pack_Number(buf + strlen(buf), sMob.hiderCount);
        Art_Center(dl, LOW(200), buf, 0xffe080ff, 14.f, ART_TITLE);
    }
}

const ChaosPart kWildCrowd = {
    .canPick    = Mob_CanPick,
    .start      = Mob_Start,
    .busy       = Mob_Busy,
    .end        = Mob_End,
    .update     = Mob_Update,
    .newScene   = Mob_NewScene,
    .preDraw    = Mob_PreDraw,
    .postDraw   = Mob_PostDraw,
    .linkMatrix = Mob_LinkMatrix,
    .limb       = Mob_Limb,
    .drawWorld  = Mob_DrawWorld,
    .drawHud    = Mob_DrawHud,
};
