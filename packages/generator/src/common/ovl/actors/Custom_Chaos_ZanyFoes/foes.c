/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * enemies with new tricks. Mimics, Angry Parents, Substitution, Cucco Cavalry,
 * Grabby Shadows, Jack-in-the-Box and Sumo Ring.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_imp.h"

#define MIMICS          6
#define MIMIC_WAKES     95.f
#define PARENTS         3
#define PARENT_SIZE     2.6f
#define SUBS            16
#define SUB_BOOST       60              /* Health lent until the first hit, so that it can't be the last */
#define RIDERS          3
#define HEN_SIZE        2.f
#define HEN_SEAT        (19.f * HEN_SIZE)
#define SHADOWS         4
#define SHADOW_FAR      360.f
#define SHADOW_BIT      26.f
#define BOXES           4
#define BOX_SIDE        34.f
#define JACK_IMPS       3
#define RING_R          150.f
#define RING_BITS       16
#define BOULDER_HIGH    260.f

/* Mimics */
enum { MIMIC_ASLEEP, MIMIC_AWAKE, MIMIC_GONE };

typedef struct
{
    ZanyWalker  w;
    Actor*      pot;            /* One of the game's, or NULL: a pot or crate of chaos's own */
    u8          state;
    u8          crate;
    u8          bite;           /* Frames until it bites again */
    u8          hurt;
    u8          hp;
    f32         up;
    f32         rise;
    s16         jaw;
}
ZanyMimic;

/* Substitution */
typedef struct
{
    Actor*  actor;
    s16     id;
    u8      health;             /* What it had */
    u8      used;
}
ZanySub;

/* Cucco Cavalry */
enum { RIDE_ROUND, RIDE_CHARGE, RIDE_LOST };

typedef struct
{
    ZanyWalker  w;
    Actor*      rider;          /* An enemy that was around, or NULL: an imp */
    u32         color;
    u16         wait;
    u8          on;
    u8          state;
    u8          hit;
    s16         round;          /* Its place around Link */
    Vec3f       fall;           /* The rider once it fell off */
    Vec3f       fallV;
    u8          falls;
}
ZanyRider;

/* Grabby Shadows */
enum { SHADE_WAIT, SHADE_REACH, SHADE_HOLD, SHADE_HURT };

typedef struct
{
    Actor*  actor;
    Vec3f   end;
    f32     len;
    u8      state;
    u8      wait;
    u8      tries;
}
ZanyShade;

/* Jack-in-the-Box */
enum { JACK_DROP, JACK_WIND, JACK_OPEN };
enum { JACK_FOE, JACK_GLOVE, JACK_NOTHING };

typedef struct
{
    Vec3f   pos;
    f32     up;
    f32     fall;
    f32     reach;              /* How far the spring is out */
    u16     time;
    s16     yaw;
    s16     crank;
    s16     lid;
    u8      on;
    u8      state;
    u8      holds;
    u8      hit;
}
ZanyJack;

static struct
{
    u16         frames;
    ZanyMimic   mimics[MIMICS];
    u8          mimicsSet;
    /* Angry Parents */
    struct
    {
        Actor*  actor;
        s16     id;
        u8      on;
        u8      step;
    }
    parents[PARENTS];
    ZanyImp     mother;         /* Of those that can't be copied */
    /* Substitution */
    ZanySub     subs[SUBS];
    struct
    {
        Vec3f   pos;
        s16     yaw;
        s16     tilt;
        u8      life;
    }
    logs[3];
    /* Cucco Cavalry */
    ZanyRider   riders[RIDERS];
    u8          charge;         /* Before the next one's turn */
    /* Grabby Shadows */
    ZanyShade   shades[SHADOWS];
    Vec3f       held;
    /* Jack-in-the-Box */
    ZanyJack    boxes[BOXES];
    ZanyImp     jacks[JACK_IMPS];
    u8          boxWait;
    /* Sumo Ring */
    struct
    {
        Vec3f   mid;
        Actor*  foe;
        ZanyImp imp;
        s16     id;
        u8      health;
        u8      on;
        u8      wait;
        u8      charge;
        u8      hold;           /* Frames an end stays on screen */
        Vec3f   rock;
        f32     rockUp;
        u8      rockOn;         /* 1: for the enemy, 2: for Link */
    }
    ring;
}
sFoe;

static int Foe_On(int effect)
{
    return Pack_Running(effect);
}

/* A hit from something of chaos's own: health, a push and stars */
static void Foe_Strike(PlayState* play, Player* link, s16 damage, s16 yaw, f32 speed)
{
    Pack_Hurt(play, link, damage, 0);
    ChaosBase_Fling(yaw, speed, 8);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
}

/*
 * Mimics
 */
static void Foe_MimicsSet(PlayState* play, Player* link)
{
    ZanyMimic* m;
    int n;

    memset(sFoe.mimics, 0, sizeof(sFoe.mimics));
    n = 0;
    /* Every other pot of the area... */
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (n >= MIMICS - 2)
            break;
        if (!Wild_IsPot(a) || (Wild_Hash((int)a->home.pos.x, (int)a->home.pos.z, 7) & 1))
            continue;
        m = &sFoe.mimics[n++];
        m->pot = a;
        m->w.pos = a->world.pos;
        m->w.yaw = a->shape.rot.y;
        m->hp = 1;
    }
    /* ...and a few that weren't there before */
    for (; n < MIMICS; ++n)
    {
        m = &sFoe.mimics[n];
        if (!Wild_Spot(play, &link->actor.world.pos, 110.f + n * 25.f, 170.f + n * 45.f, &m->w.pos))
        {
            m->state = MIMIC_GONE;
            continue;
        }
        m->w.yaw = (s16)Pack_Rand(0x10000);
        m->crate = Pack_Rand(2);
        m->hp = 2;
    }
    sFoe.mimicsSet = 1;
}

static void Foe_MimicOut(PlayState* play, ZanyMimic* m)
{
    Vec3f at;

    at = m->w.pos;
    at.y += 14.f + m->up;
    if (m->pot && Brawl_ActorOk(play, m->pot, ACTORCAT_PROP))
        Wild_Hit(play, m->pot);
    else
    {
        Wild_Shards(&at, 14, 5.f, m->crate ? 0xb88048ff : 0xc87848ff, m->crate ? 0x8c5c2cff : 0xf0dcb0ff);
        PlaySound(m->crate ? NA_SE_EV_WOODBOX_BREAK : NA_SE_EV_POT_BROKEN);
    }
    Pack_Burst(&at, PART_SMOKE, 6, 3.f, 0x8040a0c0);
    m->state = MIMIC_GONE;
}

static void Foe_Mimics(PlayState* play, Player* link)
{
    ZanyMimic* m;
    Vec3f mid;
    Vec3f to;
    f32 d;

    if (!sFoe.mimicsSet)
    {
        if (Pack_Standing(link))
            Foe_MimicsSet(play, link);
        return;
    }
    for (int i = 0; i < MIMICS; ++i)
    {
        m = &sFoe.mimics[i];
        if (m->state == MIMIC_GONE)
            continue;
        if (m->pot && !Brawl_ActorOk(play, m->pot, ACTORCAT_PROP))
        {
            /* Broken: that was that */
            m->state = MIMIC_GONE;
            continue;
        }
        if (m->pot && m->pot == link->heldActor)
        {
            /* He picked one up. It minds */
            if (m->bite)
                m->bite--;
            m->state = MIMIC_AWAKE;
            m->w.pos = m->pot->world.pos;
            m->jaw = (s16)(0x1800 + Math_SinS((s16)(sFoe.frames * 0x2000)) * 0x1400);
            if (!m->bite)
            {
                m->bite = FPS;
                Pack_Hurt(play, link, QUARTER_HEART, 0);
                PlaySound(NA_SE_EN_BUBLE_BITE);
            }
            continue;
        }
        mid = m->w.pos;
        mid.y += 14.f + m->up;
        d = Wild_DistXZ(&m->w.pos, &link->actor.world.pos);
        if (m->state == MIMIC_ASLEEP)
        {
            m->jaw = 0;
            if (m->pot)
                m->w.pos = m->pot->world.pos;
            else if (Zany_Struck(play, link, &mid, 44.f))
                Foe_MimicOut(play, m);
            if (m->state || d > MIMIC_WAKES || !gChaosState.ctrl || fabsf(m->w.pos.y - link->actor.world.pos.y) > 60.f)
                continue;
            m->state = MIMIC_AWAKE;
            m->rise = 7.f;
            m->bite = FPS / 2;
            m->w.yaw = Wild_Yaw(&m->w.pos, &link->actor.world.pos);
            PlaySound(NA_SE_EN_BUBLE_MOUTH);
            PlaySound(SFX_LAUGH);
            continue;
        }
        if (m->hurt)
            m->hurt--;
        if (m->bite)
            m->bite--;
        if (!m->pot && !m->hurt && Zany_Struck(play, link, &mid, 44.f))
        {
            PlaySound(SFX_STRIKE);
            Brawl_HitMark(play, HITMARK_WHITE, &mid);
            m->hurt = 12;
            m->rise = 6.f;
            if (!--m->hp)
            {
                Foe_MimicOut(play, m);
                continue;
            }
        }
        /* Hop, hop, hop */
        m->jaw = (s16)(0x1c00 + Math_SinS((s16)(sFoe.frames * 0x1800 + i * 0x2000)) * 0x1000);
        if (m->up > 0.f || m->rise > 0.f)
        {
            m->rise -= 1.3f;
            m->up += m->rise;
            if (m->hurt)
            {
                to = Wild_Ahead(&m->w.pos, Wild_Yaw(&link->actor.world.pos, &m->w.pos), 5.f, 0.f);
                if (!Brawl_Blocked(play, &m->w.pos, &to))
                    m->w.pos = to;
            }
            else if (gChaosState.ctrl && d > 18.f)
                Zany_Walk(play, &m->w, &link->actor.world.pos, 5.4f, 0xa00);
            if (m->up <= 0.f)
            {
                m->up = m->rise = 0.f;
                if (d < 500.f)
                    PlaySound(m->crate ? NA_SE_EV_WOODPLATE_BOUND : NA_SE_EV_BOMB_BOUND);
            }
        }
        else if (gChaosState.ctrl && d < 900.f)
            m->rise = 6.f;
        if (!m->bite && d < 30.f && gChaosState.ctrl && fabsf(m->w.pos.y + m->up - link->actor.world.pos.y) < 50.f)
        {
            m->bite = FPS * 3 / 2;
            m->jaw = 0;
            Foe_Strike(play, link, HALF_HEART, m->w.yaw, 6.f);
            PlaySound(NA_SE_EN_BUBLE_BITE);
            Pack_FloatText(&mid, "CHOMP!", 0xff6040ff, 1);
        }
        if (m->pot)
        {
            m->pot->world.pos = m->w.pos;
            m->pot->world.pos.y += m->up;
            m->pot->velocity.y = 0.f;
            m->pot->shape.rot.y = m->w.yaw;
        }
    }
}

static void Foe_DrawMimics(PlayState* play)
{
    ZanyMimic* m;
    MtxF f;
    Vec3f pos;
    f32 lean;

    K3_Begin(play, 0);
    for (int i = 0; i < MIMICS; ++i)
    {
        m = &sFoe.mimics[i];
        if (m->state == MIMIC_GONE || Brawl_Outside(play, &m->w.pos, 50.f))
            continue;
        pos = m->w.pos;
        pos.y += m->up;
        lean = m->state == MIMIC_AWAKE ? Math_SinS((s16)(sFoe.frames * 0xe00 + i * 0x3000)) * 0x500 : 0.f;
        K3_Frame(&f, &pos, 0, m->w.yaw, (s16)lean, 1.f);
        if (!m->pot)
            K3_ModelR(m->crate ? K3M_CRATE : K3M_CLAY_POT, &f, 0.f, 0.f, 0.f, 0, 0, 0, m->crate ? 2.7f : 0.9f, m->crate ? 2.7f : 0.9f, m->crate ? 2.7f : 0.9f, 0);
        if (m->state != MIMIC_AWAKE)
            continue;
        /* The upper half of its mouth is a lid of teeth, hinged at the back */
        if (m->crate)
        {
            K3_ModelR(K3M_MIMIC_TEETH, &f, 0.f, 27.f, 0.f, 0, 0x2000, 0, 1.35f, 1.35f, 1.35f, 0);
            K3_ModelR(K3M_MIMIC_LID, &f, 0.f, 28.f, -11.f, -m->jaw, 0, 0, 1.35f, 1.35f, 1.35f, 0);
        }
        else
        {
            K3_ModelR(K3M_MIMIC_TEETH, &f, 0.f, m->pot ? 23.f : 27.6f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
            K3_ModelR(K3M_MIMIC_LID, &f, 0.f, m->pot ? 24.f : 28.6f, -8.f, -m->jaw, 0, 0, 1.f, 1.f, 1.f, 0);
        }
    }
}

/*
 * Angry Parents
 */
static void Foe_Parents(PlayState* play, Player* link)
{
    Actor* killed;
    Actor* a;
    Vec3f pos;
    int own;
    int slot;

    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        killed = gPackEv.killed[i];
        own = slot = -1;
        for (int n = 0; n < PARENTS; ++n)
        {
            if (sFoe.parents[n].on && sFoe.parents[n].actor == killed)
                own = n;
            else if (!sFoe.parents[n].on)
                slot = n;
        }
        if (own >= 0)
        {
            /* No grandparents */
            sFoe.parents[own].on = 0;
            Pack_FloatText(&gPackEv.killPos[i], "...sorry...", 0xff9080ff, 1);
            continue;
        }
        if (!killed || !Wild_Spot(play, &link->actor.world.pos, 230.f, 380.f, &pos))
            continue;
        if (slot >= 0 && Wild_CanCopy(killed))
        {
            a = Wild_Copy(play, killed, &pos, Wild_Yaw(&pos, &link->actor.world.pos));
            if (!a)
                continue;
            a->scale.x *= PARENT_SIZE;
            a->scale.y *= PARENT_SIZE;
            a->scale.z *= PARENT_SIZE;
            a->colChkInfo.health = (u8)Wild_Clamp(a->colChkInfo.health * 3 + 5, 1.f, 120.f);
            sFoe.parents[slot].actor = a;
            sFoe.parents[slot].id = a->id;
            sFoe.parents[slot].on = 1;
        }
        else if (!sFoe.mother.on)
        {
            Imp_Set(&sFoe.mother, &pos, Wild_Yaw(&pos, &link->actor.world.pos), 3.f, 5);
            sFoe.mother.wait = FPS;
        }
        else
            continue;
        pos.y += 90.f;
        Pack_FloatText(&pos, "WHO DID THIS?!", 0xff5040ff, 1);
        PlaySound(NA_SE_EN_DODO_M_CRY);
        PlaySound(SFX_FOUND);
        Brawl_Quake(play, 6, 12);
    }
    for (int n = 0; n < PARENTS; ++n)
    {
        if (!sFoe.parents[n].on)
            continue;
        a = sFoe.parents[n].actor;
        if (!Brawl_EnemyOk(play, a) || a->id != sFoe.parents[n].id)
        {
            sFoe.parents[n].on = 0;
            continue;
        }
        if (!gChaosState.ctrl || Wild_DistXZ(&a->world.pos, &link->actor.world.pos) < 60.f)
            continue;
        /* Straight at him, the ground shaking under every step */
        Brawl_StepToward(play, a, &link->actor.world.pos, 2.6f);
        a->shape.rot.y = Wild_Yaw(&a->world.pos, &link->actor.world.pos);
        if (++sFoe.parents[n].step < 15)
            continue;
        sFoe.parents[n].step = 0;
        PlaySound(SFX_THUD);
        Brawl_Quake(play, 4, 7);
        Pack_Burst(&a->world.pos, PART_SMOKE, 6, 4.f, 0xc8b8a0b0);
    }
    if (sFoe.mother.on)
    {
        if (!Imp_Update(play, link, &sFoe.mother, 4.4f))
            return;
        if (sFoe.mother.w.speed > 0.f && sFoe.frames % 14 == 0)
        {
            PlaySound(SFX_THUD);
            Brawl_Quake(play, 4, 7);
            Pack_Burst(&sFoe.mother.w.pos, PART_SMOKE, 6, 4.f, 0xc8b8a0b0);
        }
    }
}

/*
 * Substitution
 */
static ZanySub* Foe_Sub(Actor* a)
{
    ZanySub* free;

    free = NULL;
    for (int i = 0; i < SUBS; ++i)
    {
        if (sFoe.subs[i].actor == a && sFoe.subs[i].id == a->id)
            return &sFoe.subs[i];
        if (!sFoe.subs[i].actor)
            free = &sFoe.subs[i];
    }
    if (free)
    {
        free->actor = a;
        free->id = a->id;
        free->used = 0;
        free->health = a->colChkInfo.health;
        if (free->health > 120)
            free->used = 1;             /* Too strong for tricks */
        else
            a->colChkInfo.health += SUB_BOOST;
    }
    return free;
}

/* The health it lent it takes back */
static void Foe_SubsBack(PlayState* play)
{
    ZanySub* s;

    for (int i = 0; i < SUBS; ++i)
    {
        s = &sFoe.subs[i];
        if (s->actor && !s->used && Brawl_EnemyOk(play, s->actor) && s->actor->id == s->id && s->actor->colChkInfo.health > SUB_BOOST)
            s->actor->colChkInfo.health -= SUB_BOOST;
        s->actor = NULL;
    }
}

static void Foe_Subs(PlayState* play, Player* link)
{
    ZanySub* s;
    Actor* a;
    Vec3f to;
    int n;

    for (int i = 0; i < SUBS; ++i)
    {
        s = &sFoe.subs[i];
        if (s->actor && (!Brawl_EnemyOk(play, s->actor) || s->actor->id != s->id))
            s->actor = NULL;
    }
    EACH_ACTOR(e, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(e))
            Foe_Sub(e);
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || !Brawl_EnemyOk(play, a))
            continue;
        s = Foe_Sub(a);
        if (!s || s->used)
            continue;
        s->used = 1;
        a->colChkInfo.health = s->health ? s->health : 1;
        /* A log where it was... */
        for (n = 0; n < (int)ARRAY_COUNT(sFoe.logs) - 1 && sFoe.logs[n].life; ++n)
            ;
        sFoe.logs[n].pos = a->world.pos;
        sFoe.logs[n].yaw = link->actor.shape.rot.y;
        sFoe.logs[n].tilt = 0;
        sFoe.logs[n].life = 2 * FPS;
        to = a->world.pos;
        to.y += 20.f;
        Pack_Burst(&to, PART_SMOKE, 16, 5.f, 0xf0f0f8e0);
        /* ...and it behind him */
        for (int k = 0; k < 4; ++k)
        {
            static const s16 kSides[4] = { (s16)0x8000, 0x6000, (s16)0xa000, 0x4000 };

            to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + kSides[k], 62.f, 0.f);
            to.y = Brawl_FloorAt(play, &to, 40.f);
            if (fabsf(to.y - link->actor.world.pos.y) < 50.f && !Brawl_Blocked(play, &link->actor.world.pos, &to))
                break;
            to = a->world.pos;
        }
        to.y += Wild_Clamp(a->world.pos.y - Brawl_FloorAt(play, &a->world.pos, 10.f), 0.f, 60.f);
        a->world.pos = to;
        a->prevPos = to;
        a->shape.rot.y = a->world.rot.y = Wild_Yaw(&to, &link->actor.world.pos);
        to.y += 20.f;
        Pack_Burst(&to, PART_SMOKE, 12, 4.f, 0xf0f0f8e0);
        PlaySound(NA_SE_EV_WOODPLATE_BOUND);
        PlaySound(NA_SE_EN_NUTS_DAMAGE);
        Pack_FloatText(&to, "Substitution!", 0xffe080ff, 1);
    }
    for (n = 0; n < (int)ARRAY_COUNT(sFoe.logs); ++n)
    {
        if (!sFoe.logs[n].life)
            continue;
        sFoe.logs[n].life--;
        if (sFoe.logs[n].life > 2 * FPS - 8 || sFoe.logs[n].tilt >= 0x4000)
            continue;
        /* It tips over */
        sFoe.logs[n].tilt += 0x100 + sFoe.logs[n].tilt / 6;
        if (sFoe.logs[n].tilt < 0x4000)
            continue;
        sFoe.logs[n].tilt = 0x4000;
        PlaySound(NA_SE_EV_WOODPLATE_BOUND);
    }
}

static void Foe_DrawLogs(PlayState* play)
{
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int n = 0; n < (int)ARRAY_COUNT(sFoe.logs); ++n)
    {
        if (!sFoe.logs[n].life)
            continue;
        k = sFoe.logs[n].life < 8 ? sFoe.logs[n].life / 8.f : 1.f;
        K3_Frame(&f, &sFoe.logs[n].pos, sFoe.logs[n].tilt, sFoe.logs[n].yaw, 0, 0.42f * k);
        K3_ModelR(K3M_GIANT_LOG, &f, 0.f, 48.f, 0.f, 0, 0, 0x4000, 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Cucco Cavalry
 */
static void Foe_RiderNew(PlayState* play, Player* link, ZanyRider* r)
{
    int taken;

    if (!Wild_Spot(play, &link->actor.world.pos, 200.f, 340.f, &r->w.pos))
    {
        r->wait = FPS;
        return;
    }
    r->on = 1;
    r->state = RIDE_ROUND;
    r->hit = r->falls = 0;
    r->round = Wild_Yaw(&link->actor.world.pos, &r->w.pos);
    r->w.yaw = r->round + 0x8000;
    r->color = kImpColors[Pack_Rand(4)];
    r->rider = NULL;
    /* An enemy of the area climbs on, if there is one that would fit */
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !Wild_CanCopy(a) || Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > 900.f)
            continue;
        taken = 0;
        for (int i = 0; i < RIDERS; ++i)
            taken |= sFoe.riders[i].on && sFoe.riders[i].rider == a;
        if (taken)
            continue;
        r->rider = a;
        break;
    }
    Pack_Burst(&r->w.pos, PART_SMOKE, 12, 5.f, 0xf0f0f0d0);
    PlaySound(NA_SE_EV_CHICKEN_CRY_A);
}

static void Foe_RiderOff(PlayState* play, Player* link, ZanyRider* r)
{
    s16 yaw;

    r->state = RIDE_LOST;
    r->wait = 3 * FPS;
    PlaySound(NA_SE_EV_CHICKEN_CRY_M);
    Pack_Burst(&r->w.pos, PART_CONFETTI, 14, 6.f, 0xffffffff);
    yaw = Wild_Yaw(&link->actor.world.pos, &r->w.pos);
    if (r->rider && Brawl_EnemyOk(play, r->rider))
    {
        r->rider->freezeTimer = 0;
        Brawl_Knock(r->rider, yaw, 80.f);
        r->rider->world.pos.y = Brawl_FloorAt(play, &r->rider->world.pos, 10.f);
        Wild_Stun(r->rider, 30);
    }
    else
    {
        r->falls = 30;
        r->fall = r->w.pos;
        r->fall.y += HEN_SEAT;
        r->fallV.x = Math_SinS(yaw) * 7.f;
        r->fallV.y = 9.f;
        r->fallV.z = Math_CosS(yaw) * 7.f;
        PlaySound(NA_SE_EN_STAL_DEAD);
    }
    r->rider = NULL;
}

static void Foe_Riders(PlayState* play, Player* link)
{
    ZanyRider* r;
    Vec3f to;
    Vec3f mid;
    f32 d;
    int turn;
    int hit;

    if (sFoe.charge && gChaosState.ctrl)
        sFoe.charge--;
    turn = -1;
    for (int i = 0; i < RIDERS; ++i)
        if (sFoe.riders[i].on && sFoe.riders[i].state == RIDE_CHARGE)
            turn = i;
    for (int i = 0; i < RIDERS; ++i)
    {
        r = &sFoe.riders[i];
        if (!r->on)
        {
            if (r->wait)
                r->wait--;
            else if (gChaosState.ctrl)
                Foe_RiderNew(play, link, r);
            continue;
        }
        if (r->rider && (!Brawl_EnemyOk(play, r->rider) || !Pack_LiveEnemy(r->rider)))
        {
            r->rider = NULL;
            Foe_RiderOff(play, link, r);
            r->falls = 0;
        }
        d = Wild_DistXZ(&r->w.pos, &link->actor.world.pos);
        if (r->falls)
        {
            r->falls--;
            r->fallV.y -= 1.f;
            r->fall.x += r->fallV.x;
            r->fall.y += r->fallV.y;
            r->fall.z += r->fallV.z;
            if (!r->falls)
                Pack_Burst(&r->fall, PART_SMOKE, 8, 3.f, 0x604080d0);
        }
        switch (r->state)
        {
        case RIDE_ROUND:
            if (!gChaosState.ctrl)
                break;
            /* Around him, waiting for its turn */
            r->round += 0x120;
            to = Wild_Ahead(&link->actor.world.pos, r->round, 190.f, 0.f);
            to.y = r->w.pos.y;
            Zany_Walk(play, &r->w, &to, d > 500.f ? 12.f : 6.5f, 0x800);
            if (d > 1400.f)
            {
                r->on = 0;
                r->rider = NULL;
                break;
            }
            if (sFoe.charge || turn >= 0 || d > 420.f)
                break;
            turn = i;
            r->state = RIDE_CHARGE;
            r->wait = 0;
            r->hit = 0;
            PlaySound(NA_SE_EV_CHICKEN_CRY_A);
            PlaySound(NA_SE_EV_HORSE_NEIGH);
            to = r->w.pos;
            to.y += 60.f;
            Pack_FloatText(&to, "CHARGE!", 0xffd040ff, 1);
            break;
        case RIDE_CHARGE:
            if (!gChaosState.ctrl)
                break;
            r->wait++;
            if (r->wait < 14)
            {
                /* It scrapes the ground */
                Math_ScaledStepToS(&r->w.yaw, Wild_Yaw(&r->w.pos, &link->actor.world.pos), 0x1000);
                r->w.speed = 1.f;
                r->w.step += 0x2400;
                break;
            }
            to = Wild_Ahead(&r->w.pos, r->w.yaw, 200.f, 0.f);
            if (!r->hit && d > 70.f)
                to = link->actor.world.pos;
            Zany_Walk(play, &r->w, &to, 12.5f, 0x180);
            if (r->wait % 3 == 0)
                Pack_Burst(&r->w.pos, PART_SMOKE, 2, 2.f, 0xc8b8a0a0);
            if (!r->hit && d < 40.f && fabsf(r->w.pos.y - link->actor.world.pos.y) < 60.f)
            {
                r->hit = 1;
                Foe_Strike(play, link, ONE_HEART, r->w.yaw, 13.f);
                PlaySound(SFX_HAMMER);
                PlaySound(NA_SE_EV_CHICKEN_CRY_M);
            }
            if (r->wait > 60 || (r->hit && d > 160.f) || (r->wait > 20 && r->w.speed == 0.f))
            {
                r->state = RIDE_ROUND;
                r->round = Wild_Yaw(&link->actor.world.pos, &r->w.pos);
                sFoe.charge = FPS * 3 / 2;
            }
            break;
        case RIDE_LOST:
            /* The cucco goes home */
            to = Wild_Ahead(&r->w.pos, Wild_Yaw(&link->actor.world.pos, &r->w.pos), 200.f, 0.f);
            Zany_Walk(play, &r->w, &to, 13.f, 0x900);
            if (r->wait)
                r->wait--;
            if (r->wait)
                break;
            Pack_Burst(&r->w.pos, PART_SMOKE, 8, 4.f, 0xf0f0f0c0);
            r->on = 0;
            r->wait = 4 * FPS;
            break;
        }
        if (!r->on || r->state == RIDE_LOST)
            continue;
        mid = r->w.pos;
        mid.y += HEN_SEAT;
        hit = Zany_Struck(play, link, &mid, 66.f);
        if (r->rider)
        {
            for (int k = 0; k < gPackEv.enemyHits && k < PACK_HITS; ++k)
                hit |= gPackEv.hitEnemy[k] == r->rider;
            /* Carried along, too busy holding on to do anything itself */
            r->rider->world.pos = r->w.pos;
            r->rider->world.pos.y += HEN_SEAT - 4.f + (r->w.speed > 0.f ? fabsf(Math_SinS(r->w.step)) * 7.f : 0.f);
            r->rider->shape.rot.y = r->rider->world.rot.y = r->w.yaw;
            r->rider->velocity.y = 0.f;
            r->rider->prevPos = r->rider->world.pos;
            Brawl_Hold(r->rider);
        }
        if (hit)
        {
            Brawl_HitMark(play, HITMARK_WHITE, &mid);
            PlaySound(SFX_STRIKE);
            Foe_RiderOff(play, link, r);
        }
    }
}

static void Foe_DrawRiders(PlayState* play)
{
    ZanyRider* r;
    MtxF f;
    MtxF g;
    s16 flap;

    K3_Begin(play, 0);
    for (int i = 0; i < RIDERS; ++i)
    {
        r = &sFoe.riders[i];
        if (r->falls)
        {
            K3_Frame(&f, &r->fall, (s16)(r->falls * -0xc00), r->w.yaw, 0, 1.15f);
            Imp_Pose(&f, 0x1000, -0x6000, -0x6000, r->color, 0);
        }
        if (!r->on || Brawl_Outside(play, &r->w.pos, 90.f))
            continue;
        Zany_WalkerFrame(&f, &r->w, 7.f / HEN_SIZE, HEN_SIZE);
        flap = r->state != RIDE_ROUND ? (s16)(0x1800 + Math_SinS((s16)(sFoe.frames * 0x3000)) * 0x1400) : 0;
        K3_Cucco(&f, flap, 0xffffffff);
        /* Its reins */
        K3_ModelR(K3M_HEN_REINS, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        if (r->state == RIDE_LOST || r->rider)
            continue;
        Zany_Sub(&g, &f, 0.f, 19.6f - 8.4f * 0.58f, -1.5f, r->state == RIDE_CHARGE ? 0x600 : 0, 0, 0, 0.58f);
        K3_Model(K3M_IMP_BODY, &g, r->color);
        K3_ModelR(K3M_IMP_LEG, &g, 3.6f, 9.f, 0.f, -0x1c00, 0, 0x2a00, 1.f, 1.f, 1.f, r->color);
        K3_ModelR(K3M_IMP_LEG, &g, -3.6f, 9.f, 0.f, -0x1c00, 0, -0x2a00, 1.f, 1.f, 1.f, r->color);
        K3_ModelR(K3M_IMP_ARM, &g, 5.8f, 18.f, 0.f, -0x3000, 0, -0x400, 1.f, 1.f, 1.f, r->color);
        K3_ModelR(K3M_IMP_ARM, &g, -5.8f, 18.f, 0.f, -0x2a00, 0, 0, 1.f, 1.f, 1.f, r->color);
        /* Its lance, down for the charge */
        K3_ModelR(K3M_IMP_LANCE, &g, -7.f, 14.f, 7.f, r->state == RIDE_CHARGE ? 0x200 : -0x2c00, 0, 0, 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Grabby Shadows
 */
static void Foe_ShadeOut(ZanyShade* s, int wait)
{
    s->state = SHADE_WAIT;
    s->wait = wait;
    s->len = 0.f;
}

static void Foe_Shades(PlayState* play, Player* link)
{
    ZanyShade* s;
    Input* input;
    Vec3f to;
    f32 d;
    s16 yaw;
    int taken;
    int hit;

    /* One for each enemy near him */
    for (int i = 0; i < SHADOWS; ++i)
    {
        s = &sFoe.shades[i];
        if (s->actor && Brawl_EnemyOk(play, s->actor) && Pack_LiveEnemy(s->actor))
            continue;
        s->actor = NULL;
        Foe_ShadeOut(s, FPS);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (!Pack_LiveEnemy(a) || Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > SHADOW_FAR + 100.f)
                continue;
            taken = 0;
            for (int k = 0; k < SHADOWS; ++k)
                taken |= sFoe.shades[k].actor == a;
            if (taken)
                continue;
            s->actor = a;
            break;
        }
    }
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    for (int i = 0; i < SHADOWS; ++i)
    {
        s = &sFoe.shades[i];
        if (!s->actor)
            continue;
        if (s->wait)
            s->wait--;
        d = Wild_DistXZ(&s->actor->world.pos, &link->actor.world.pos);
        yaw = Wild_Yaw(&s->actor->world.pos, &link->actor.world.pos);
        switch (s->state)
        {
        case SHADE_WAIT:
            if (s->wait || d > SHADOW_FAR || d < 20.f || !Pack_Standing(link) || fabsf(s->actor->world.pos.y - link->actor.world.pos.y) > 90.f)
                break;
            s->state = SHADE_REACH;
            s->len = 6.f;
            PlaySound(NA_SE_EN_PO_LAUGH2);
            break;
        case SHADE_REACH:
            s->len += 8.5f;
            if (d > SHADOW_FAR + 90.f)
            {
                Foe_ShadeOut(s, FPS);
                break;
            }
            if (s->len < d - 6.f)
                break;
            if (!gPackEv.ground)
            {
                /* Over it he jumps */
                s->len = d;
                break;
            }
            s->state = SHADE_HOLD;
            s->tries = 0;
            sFoe.held = link->actor.world.pos;
            PlaySound(NA_SE_EN_FALL_CATCH);
            PlaySound(NA_SE_EN_FANTOM_VOICE);
            Pack_Voice(link, VOICE_SURPRISE);
            Pack_Note(play, "Got you!", 0xa060e0ff);
            break;
        case SHADE_HOLD:
            s->len = d;
            if (!Pack_Free(link) || Wild_Dist(&link->actor.world.pos, &sFoe.held) > 80.f)
            {
                Foe_ShadeOut(s, 3 * FPS);
                break;
            }
            /* His feet stay where they are */
            to = sFoe.held;
            to.y = link->actor.world.pos.y;
            link->actor.world.pos = to;
            LINK_SPEED(link) = 0.f;
            /* A swing that way; without a sword he has to struggle */
            hit = gPackEv.swung && Math_CosS(yaw + 0x8000 - link->actor.shape.rot.y) > 0.1f;
            if (!Brawl_SwordOnB() && (input->press.button & (A_BUTTON | B_BUTTON)) && ++s->tries >= 8)
                hit = 1;
            Brawl_Release(input, A_BUTTON);
            if (!hit)
                break;
            s->state = SHADE_HURT;
            s->wait = 12;
            PlaySound(SFX_STRIKE);
            PlaySound(NA_SE_EN_PO_DAMAGE);
            to = Wild_Ahead(&link->actor.world.pos, yaw + 0x8000, 24.f, 4.f);
            Pack_Burst(&to, PART_SMOKE, 12, 4.f, 0x301848f0);
            Wild_Stun(s->actor, 20);
            break;
        case SHADE_HURT:
            s->len *= 0.82f;
            if (!s->wait)
                Foe_ShadeOut(s, 4 * FPS);
            break;
        }
    }
}

static void Foe_DrawShades(PlayState* play, Player* link)
{
    ZanyShade* s;
    MtxF f;
    Vec3f pos;
    f32 d;
    f32 side;
    s16 yaw;
    u32 color;

    K3_Begin(play, 1);
    for (int i = 0; i < SHADOWS; ++i)
    {
        s = &sFoe.shades[i];
        if (!s->actor || s->len < 1.f || !s->actor->update)
            continue;
        yaw = Wild_Yaw(&s->actor->world.pos, &link->actor.world.pos);
        color = s->state == SHADE_HURT && (s->wait & 2) ? 0xc02040d8 : 0x100818d8;
        /* It winds a little, thinnest in the middle */
        for (d = 0.f; d < s->len - 16.f; d += SHADOW_BIT)
        {
            side = Math_SinS((s16)(d * 0x120 - sFoe.frames * 0x700)) * Wild_Clamp((s->len - d) * 0.1f, 0.f, 7.f) * (d > 20.f ? 1.f : 0.f);
            pos = Wild_Ahead(&s->actor->world.pos, yaw, d + SHADOW_BIT * 0.5f, 0.f);
            pos.x += Math_CosS(yaw) * side;
            pos.z -= Math_SinS(yaw) * side;
            pos.y = s->actor->world.pos.y + (link->actor.world.pos.y - s->actor->world.pos.y) * (d / s->len);
            if (Brawl_Outside(play, &pos, 30.f) || !Zany_FlatFrame(play, &f, &pos, yaw, 1.f, 1.f))
                continue;
            K3_ModelR(K3M_SHADOW_ARM, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.5f - Wild_Clamp(d / 90.f, 0.f, 0.75f), 1.f, 1.f, color);
        }
        pos = Wild_Ahead(&s->actor->world.pos, yaw, s->len - 14.f, 0.f);
        pos.y = link->actor.world.pos.y;
        if (Zany_FlatFrame(play, &f, &pos, yaw, 1.2f, 1.f))
        {
            /* Its fingers close */
            d = s->state == SHADE_HOLD ? 0.86f + 0.05f * Math_SinS((s16)(sFoe.frames * 0x1800)) : 1.f + 0.1f * Math_SinS((s16)(sFoe.frames * 0x900));
            K3_ModelR(K3M_SHADOW_HAND, &f, 0.f, 0.f, 0.f, 0, 0, 0, d, 1.f, 1.f, color);
        }
        if (s->state == SHADE_HOLD)
        {
            /* And reach up his legs */
            pos = link->actor.world.pos;
            for (int k = 0; k < 5; ++k)
            {
                K3_Frame(&f, &pos, 0, (s16)(k * 0x3333 + yaw), 0, 1.f);
                K3_ModelR(K3M_SHADOW_ARM, &f, 0.f, 9.f, 9.f, 0x4a00, 0, 0, 0.32f, 1.f, 0.8f, color);
            }
        }
    }
}

/*
 * Jack-in-the-Box
 */
static void Foe_JackOpen(PlayState* play, Player* link, ZanyJack* j)
{
    Actor* model;
    Actor* a;
    Vec3f pos;

    j->state = JACK_OPEN;
    j->time = 0;
    j->hit = 0;
    PlaySound(SFX_BOX);
    PlaySound(NA_SE_EV_JUMP_CONC);
    pos = j->pos;
    pos.y += BOX_SIDE;
    Pack_Confetti(&pos, 14, 7.f);
    if (j->holds != JACK_FOE)
        return;
    model = Brawl_NearestEnemy(play, &j->pos, 1500.f);
    if (model && Wild_CanCopy(model) && Pack_EnemyCount(play) < 9 && Pack_Rand(2))
    {
        a = Wild_Copy(play, model, &pos, Wild_Yaw(&pos, &link->actor.world.pos));
        if (a)
            return;
    }
    for (int i = 0; i < JACK_IMPS; ++i)
    {
        if (sFoe.jacks[i].on)
            continue;
        pos.y -= BOX_SIDE;
        Imp_Set(&sFoe.jacks[i], &pos, Wild_Yaw(&pos, &link->actor.world.pos), 1.15f, 2);
        sFoe.jacks[i].up = BOX_SIDE;
        sFoe.jacks[i].rise = 11.f;
        PlaySound(SFX_LAUGH);
        return;
    }
    j->holds = JACK_GLOVE;
}

static void Foe_Boxes(PlayState* play, Player* link)
{
    ZanyJack* j;
    Vec3f mid;
    Vec3f vel;
    f32 d;
    int t;

    for (int i = 0; i < JACK_IMPS; ++i)
        Imp_Update(play, link, &sFoe.jacks[i], 4.6f);
    if (sFoe.boxWait)
        sFoe.boxWait--;
    for (int i = 0; i < BOXES; ++i)
    {
        j = &sFoe.boxes[i];
        if (!j->on)
        {
            if (sFoe.boxWait || !gChaosState.ctrl || !Wild_Spot(play, &link->actor.world.pos, 70.f, 190.f, &mid))
                continue;
            memset(j, 0, sizeof(*j));
            j->pos = mid;
            j->on = 1;
            j->up = 260.f;
            j->yaw = Wild_Yaw(&j->pos, &link->actor.world.pos);
            j->holds = Pack_Rand(3);
            sFoe.boxWait = FPS + Pack_Rand(2 * FPS);
            continue;
        }
        j->time++;
        mid = j->pos;
        mid.y += BOX_SIDE * 0.6f;
        d = Wild_DistXZ(&j->pos, &link->actor.world.pos);
        /* Too solid to walk through */
        if (j->state != JACK_DROP && d < 28.f && fabsf(link->actor.world.pos.y - j->pos.y) < BOX_SIDE)
            Pack_Push(Math_SinS(Wild_Yaw(&j->pos, &link->actor.world.pos)) * 4.f, Math_CosS(Wild_Yaw(&j->pos, &link->actor.world.pos)) * 4.f);
        switch (j->state)
        {
        case JACK_DROP:
            j->fall += 1.6f;
            j->up -= j->fall;
            if (j->up > 0.f)
                break;
            j->up = 0.f;
            if (j->fall > 6.f)
            {
                j->fall *= -0.35f;
                PlaySound(NA_SE_EV_WOODPLATE_BOUND);
                Pack_Burst(&j->pos, PART_SMOKE, 6, 3.f, 0xd8d0c0b0);
                break;
            }
            j->state = JACK_WIND;
            j->time = 0;
            break;
        case JACK_WIND:
            /* Its tune: a turn of the crank to each note, faster and faster */
            t = j->time;
            j->crank += (s16)(0x300 + t * 0x18);
            if (t % (t > 3 * FPS ? 5 : 9) == 0)
            {
                PlaySound(t & 1 ? NA_SE_SY_CARROT_RECOVER : NA_SE_SY_CURSOR);
                vel.x = Pack_RandF(-1.f, 1.f);
                vel.y = 2.f;
                vel.z = Pack_RandF(-1.f, 1.f);
                mid.y += 16.f;
                Pack_Particle(&mid, &vel, PART_NOTE, 18, kPackColors[(t / 9) & 7]);
            }
            if (t > 4 * FPS + FPS / 2 || Zany_Struck(play, link, &mid, 46.f))
                Foe_JackOpen(play, link, j);
            break;
        case JACK_OPEN:
            j->lid = j->lid < 0x6000 ? j->lid + 0x1800 : 0x6000;
            if (j->holds == JACK_GLOVE)
            {
                /* It aims, then it is out before he sees it, three times */
                t = j->time % 26;
                if (t < 12)
                {
                    j->reach *= 0.7f;
                    j->hit = 0;
                    Math_ScaledStepToS(&j->yaw, Wild_Yaw(&j->pos, &link->actor.world.pos), 0xc00);
                }
                else if (t < 16)
                {
                    if (t == 12)
                        PlaySound(SFX_SWING);
                    j->reach += (120.f - j->reach) * 0.6f;
                    vel = Wild_Ahead(&j->pos, j->yaw, j->reach, 0.f);
                    if (!j->hit && gChaosState.ctrl && Wild_DistXZ(&vel, &link->actor.world.pos) < 34.f && fabsf(link->actor.world.pos.y - j->pos.y) < 50.f)
                    {
                        j->hit = 1;
                        Foe_Strike(play, link, ONE_HEART, j->yaw, 16.f);
                        PlaySound(SFX_HAMMER);
                        Pack_Note(play, "POW!", 0xff4030ff);
                    }
                }
                else
                    j->reach *= 0.8f;
                if (j->time < 78)
                    break;
            }
            else
            {
                if (j->holds == JACK_NOTHING && j->time == 12)
                {
                    mid.y += 24.f;
                    Pack_FloatText(&mid, "...nothing.", 0xd0d0e0ff, 1);
                    PlaySound(SFX_CANCEL);
                }
                if (j->time < 2 * FPS + 10)
                    break;
            }
            Pack_Burst(&mid, PART_SMOKE, 10, 4.f, 0xf0e0f0d0);
            j->on = 0;
            sFoe.boxWait = FPS;
            break;
        }
    }
}

static void Foe_DrawBoxes(PlayState* play)
{
    ZanyJack* j;
    MtxF f;
    MtxF g;
    f32 shake;
    f32 up;

    K3_Begin(play, 0);
    for (int i = 0; i < JACK_IMPS; ++i)
        Imp_Draw(play, &sFoe.jacks[i]);
    for (int i = 0; i < BOXES; ++i)
    {
        j = &sFoe.boxes[i];
        if (!j->on || Brawl_Outside(play, &j->pos, 140.f))
            continue;
        shake = j->state == JACK_WIND && j->time > 3 * FPS ? Math_SinS((s16)(j->time * 0x5000)) * 0x240 : 0.f;
        K3_Frame(&f, &j->pos, 0, j->yaw, (s16)shake, 1.f);
        f.yw += j->up;
        K3_Model(K3M_JACK_BOX, &f, kPackColors[i * 2]);
        K3_ModelR(K3M_JACK_LID, &f, 0.f, BOX_SIDE, -BOX_SIDE * 0.5f, -j->lid, 0, 0, 1.f, 1.f, 1.f, kPackColors[i * 2]);
        K3_ModelR(K3M_JACK_CRANK, &f, BOX_SIDE * 0.5f, BOX_SIDE * 0.5f, 0.f, j->crank, 0, 0, 1.f, 1.f, 1.f, 0);
        if (j->state != JACK_OPEN)
            continue;
        if (j->holds == JACK_GLOVE)
        {
            /* Up out of the box, then along to him */
            up = Wild_Clamp(j->time * 5.f, 0.f, 16.f);
            Zany_Sub(&g, &f, 0.f, BOX_SIDE - 6.f + up, 0.f, 0, 0, 0, 1.f);
            K3_ModelR(K3M_COIL, &f, 0.f, 6.f, 0.f, 0, 0, 0, 2.2f, 2.f + up * 0.1f, 2.2f, 0);
            K3_ModelR(K3M_COIL, &g, 0.f, 0.f, 0.f, 0x4000, 0, 0, 2.2f, 0.4f + j->reach * 0.1f, 2.2f, 0);
            K3_ModelR(K3M_BOXING_GLOVE, &g, 0.f, 0.f, 3.f + j->reach, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        }
        else if (j->holds == JACK_NOTHING)
        {
            /* An empty spring, wobbling */
            K3_ModelR(K3M_COIL, &f, 0.f, 6.f, 0.f, (s16)(Math_SinS((s16)(j->time * 0x1a00)) * Wild_Clamp(0x1400 - j->time * 0x50, 0.f, 0x1400)), 0, 0, 2.2f, 4.6f, 2.2f, 0);
        }
    }
}

/*
 * Sumo Ring
 */
static void Foe_RingEnd(PlayState* play)
{
    if (sFoe.ring.foe && Brawl_EnemyOk(play, sFoe.ring.foe) && sFoe.ring.foe->id == sFoe.ring.id)
        sFoe.ring.foe->colChkInfo.health = sFoe.ring.health;
    sFoe.ring.foe = NULL;
    sFoe.ring.imp.on = 0;
    sFoe.ring.on = 0;
}

static void Foe_Rock(const Vec3f* at, int who)
{
    sFoe.ring.rock = *at;
    sFoe.ring.rockUp = BOULDER_HIGH;
    sFoe.ring.rockOn = who;
    PlaySound(NA_SE_EV_FALL_DOWN_DIRT);
}

static void Foe_Ring(PlayState* play, Player* link)
{
    Actor* foe;
    Vec3f at;
    f32 mine;
    f32 its;
    s16 yaw;
    int hit;

    if (sFoe.ring.hold)
        sFoe.ring.hold--;
    foe = sFoe.ring.foe;
    if (foe && (!Brawl_EnemyOk(play, foe) || foe->id != sFoe.ring.id))
        foe = sFoe.ring.foe = NULL;
    if (sFoe.ring.rockOn)
    {
        /* On the head of who is out, wherever he is by now */
        if (sFoe.ring.rockOn == 2)
        {
            sFoe.ring.rock.x = link->actor.world.pos.x;
            sFoe.ring.rock.z = link->actor.world.pos.z;
            sFoe.ring.rock.y = link->actor.world.pos.y;
        }
        else if (foe)
            sFoe.ring.rock = foe->world.pos;
        else if (sFoe.ring.imp.on)
            sFoe.ring.rock = sFoe.ring.imp.w.pos;
        sFoe.ring.rockUp -= 15.f;
        if (sFoe.ring.rockUp > 34.f)
            return;
        at = sFoe.ring.rock;
        at.y += 30.f;
        Wild_Shards(&at, 16, 6.f, 0xa09078ff, 0x706050ff);
        PlaySound(NA_SE_EV_ROCK_BROKEN);
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 6, 10);
        if (sFoe.ring.rockOn == 2)
        {
            Foe_Strike(play, link, 2 * ONE_HEART, link->actor.shape.rot.y + 0x8000, 3.f);
            Pack_Trip(play, link);
        }
        else if (foe)
        {
            foe->colChkInfo.health = 1;
            sFoe.ring.foe = NULL;
            Brawl_Defeat(play, foe, ARROW_PLAIN);
        }
        else if (sFoe.ring.imp.on)
            Imp_Out(&sFoe.ring.imp);
        sFoe.ring.rockOn = 0;
        Foe_RingEnd(play);
        sFoe.ring.wait = 2 * FPS;
        return;
    }
    if (!sFoe.ring.on)
    {
        if (sFoe.ring.wait)
        {
            sFoe.ring.wait--;
            return;
        }
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        /* The next match: here, against whoever is near */
        sFoe.ring.mid = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 60.f, 0.f);
        if (Brawl_Blocked(play, &link->actor.world.pos, &sFoe.ring.mid) || fabsf(Brawl_FloorAt(play, &sFoe.ring.mid, 40.f) - link->actor.world.pos.y) > 30.f)
            sFoe.ring.mid = link->actor.world.pos;
        at = Wild_Ahead(&sFoe.ring.mid, link->actor.shape.rot.y, 50.f, 0.f);
        at.y = Brawl_FloorAt(play, &at, 40.f);
        if (Brawl_Blocked(play, &sFoe.ring.mid, &at))
            at = sFoe.ring.mid;
        foe = Brawl_NearestEnemy(play, &link->actor.world.pos, 700.f);
        if (foe && foe->colChkInfo.health <= 160 && foe->colChkInfo.mass != MASS_IMMOVABLE)
        {
            sFoe.ring.foe = foe;
            sFoe.ring.id = foe->id;
            sFoe.ring.health = foe->colChkInfo.health;
            foe->world.pos = at;
            foe->prevPos = at;
            foe->shape.rot.y = Wild_Yaw(&at, &link->actor.world.pos);
        }
        else
            Imp_Set(&sFoe.ring.imp, &at, Wild_Yaw(&at, &link->actor.world.pos), 1.7f, 99);
        Pack_Burst(&at, PART_SMOKE, 12, 5.f, 0xf0f0f0d0);
        sFoe.ring.on = 1;
        sFoe.ring.charge = 2 * FPS;
        sFoe.ring.hold = FPS;
        PlaySound(NA_SE_EN_GOLON_CRY);
        PlaySound(SFX_BOX);
        return;
    }
    if (!foe && !sFoe.ring.imp.on)
    {
        /* Gone some other way */
        Foe_RingEnd(play);
        sFoe.ring.wait = 2 * FPS;
        return;
    }
    if (!gChaosState.ctrl)
        return;
    at = foe ? foe->world.pos : sFoe.ring.imp.w.pos;
    yaw = Wild_Yaw(&link->actor.world.pos, &at);
    /* What it gets is a push, never a scratch */
    if (foe)
    {
        foe->colChkInfo.health = 200;
        hit = 0;
        for (int k = 0; k < gPackEv.enemyHits && k < PACK_HITS; ++k)
            hit |= gPackEv.hitEnemy[k] == foe;
        if (hit)
            Brawl_Knock(foe, yaw, 62.f);
    }
    else
    {
        at.y += 26.f;
        hit = !sFoe.ring.imp.hurt && Zany_Struck(play, link, &at, 62.f);
        at.y -= 26.f;
        if (hit)
            sFoe.ring.imp.hurt = 14;
        if (sFoe.ring.imp.hurt)
        {
            sFoe.ring.imp.hurt--;
            at = Wild_Ahead(&at, yaw, sFoe.ring.imp.hurt * 0.7f, 0.f);
            if (!Brawl_Blocked(play, &sFoe.ring.imp.w.pos, &at))
                sFoe.ring.imp.w.pos = at;
        }
        else
            Zany_Walk(play, &sFoe.ring.imp.w, &link->actor.world.pos, Wild_DistXZ(&at, &link->actor.world.pos) > 44.f ? 3.f : 0.f, 0x900);
    }
    if (hit)
    {
        PlaySound(SFX_HAMMER);
        Pack_Burst(&at, PART_STAR, 8, 5.f, 0xffe060ff);
        Pack_FloatText(&at, "HMPF!", 0xffffffff, 0);
    }
    /* Its turn: a slap with both hands */
    if (sFoe.ring.charge)
        sFoe.ring.charge--;
    if (foe && sFoe.ring.charge < 20 && !hit)
        Brawl_StepToward(play, foe, &link->actor.world.pos, 5.f);
    if (!sFoe.ring.charge && Wild_DistXZ(&at, &link->actor.world.pos) < 56.f)
    {
        sFoe.ring.charge = FPS + Pack_Rand(FPS);
        sFoe.ring.imp.swing = 10;
        ChaosBase_Fling(yaw + 0x8000, 12.f, 9);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
        Pack_Voice(link, VOICE_DAMAGE);
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 3, 6);
    }
    if (sFoe.ring.imp.swing)
        sFoe.ring.imp.swing--;
    /* Its own hits only shove, too */
    if (Brawl_HitPending(link))
        Brawl_CancelHit(link);
    mine = Wild_DistXZ(&link->actor.world.pos, &sFoe.ring.mid);
    its = Wild_DistXZ(&at, &sFoe.ring.mid);
    if (mine < RING_R && its < RING_R)
        return;
    sFoe.ring.hold = FPS * 3 / 2;
    PlaySound(NA_SE_EN_GOLON_CRY);
    at.y = mine >= RING_R ? link->actor.world.pos.y + 60.f : at.y + 50.f;
    Pack_FloatText(mine >= RING_R ? &link->bodyPartsPos[BP_HEAD] : &at, "OUT!", 0xff4030ff, 1);
    Foe_Rock(mine >= RING_R ? &link->actor.world.pos : &at, mine >= RING_R ? 2 : 1);
}

static void Foe_DrawRing(PlayState* play)
{
    ZanyImp* m;
    MtxF f;
    Vec3f pos;
    s16 yaw;
    s16 step;

    K3_Begin(play, 0);
    if (sFoe.ring.on)
    {
        /* Rolls of straw all around, two white lines in the middle */
        for (int i = 0; i < RING_BITS; ++i)
        {
            yaw = (s16)(i * (0x10000 / RING_BITS));
            pos = Wild_Ahead(&sFoe.ring.mid, yaw, RING_R, 0.f);
            if (Brawl_Outside(play, &pos, 50.f) || !Zany_FlatFrame(play, &f, &pos, yaw, 1.5f, 1.f))
                continue;
            K3_Model(K3M_STRAW_ROLL, &f, 0);
        }
        for (int i = 0; i < 2; ++i)
        {
            pos = Wild_Ahead(&sFoe.ring.mid, i ? 0 : (s16)0x8000, 22.f, 0.f);
            if (Zany_FlatFrame(play, &f, &pos, 0, 0.8f, 1.f))
                K3_Part(K3_CUBE, &f, 0.f, 0.f, 0.f, 34.f, 0.6f, 4.f, 0xf0f0e8ff);
        }
    }
    m = &sFoe.ring.imp;
    if (m->on)
    {
        /* Wide, low, in a belt: a wrestler */
        step = m->w.speed > 0.f ? Math_SinS(m->w.step) * 0x1600 : 0;
        K3_Frame(&f, &m->w.pos, m->hurt ? -0xc00 : 0x400, m->w.yaw, step / 5, m->size);
        Matrix_Push();
        Matrix_Put(&f);
        Matrix_Scale(1.35f, 1.f, 1.3f, MTXMODE_APPLY);
        Matrix_Get(&f);
        Matrix_Pop();
        Imp_Pose(&f, step, m->swing ? -0x4000 : -0x2800, m->swing ? -0x4000 : -0x2800, m->hurt & 2 ? 0xffffffff : 0xe8a878ff, 0);
        K3_Model(K3M_SUMO_BELT, &f, 0);
    }
    if (sFoe.ring.rockOn)
    {
        pos = sFoe.ring.rock;
        pos.y += sFoe.ring.rockUp + 20.f;
        K3_Frame(&f, &pos, (s16)(sFoe.ring.rockUp * 0x60), 0, 0, 3.f);
        K3_Model(K3M_BOULDER, &f, 0);
    }
}

/*
 * The hooks
 */
static int Foe_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ANGRY_PARENTS:
    case CHAOS_SUBSTITUTION:
    case CHAOS_GRABBY_SHADOWS:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Foe_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_MIMICS:
        sFoe.mimicsSet = 0;
        break;
    case CHAOS_ANGRY_PARENTS:
        memset(sFoe.parents, 0, sizeof(sFoe.parents));
        sFoe.mother.on = 0;
        break;
    case CHAOS_SUBSTITUTION:
        memset(sFoe.subs, 0, sizeof(sFoe.subs));
        memset(sFoe.logs, 0, sizeof(sFoe.logs));
        break;
    case CHAOS_CUCCO_CAVALRY:
        memset(sFoe.riders, 0, sizeof(sFoe.riders));
        for (int i = 0; i < RIDERS; ++i)
            sFoe.riders[i].wait = i * FPS;
        sFoe.charge = 2 * FPS;
        break;
    case CHAOS_GRABBY_SHADOWS:
        memset(sFoe.shades, 0, sizeof(sFoe.shades));
        break;
    case CHAOS_JACK_IN_THE_BOX:
        memset(sFoe.boxes, 0, sizeof(sFoe.boxes));
        memset(sFoe.jacks, 0, sizeof(sFoe.jacks));
        sFoe.boxWait = 0;
        break;
    case CHAOS_SUMO_RING:
        memset(&sFoe.ring, 0, sizeof(sFoe.ring));
        break;
    }
}

static void Foe_End(PlayState* play, int effect)
{
    if (effect == CHAOS_SUBSTITUTION)
        Foe_SubsBack(play);
    if (effect == CHAOS_SUMO_RING)
        Foe_RingEnd(play);
    if (effect == CHAOS_CUCCO_CAVALRY)
    {
        for (int i = 0; i < RIDERS; ++i)
        {
            Actor* a = sFoe.riders[i].on ? sFoe.riders[i].rider : NULL;

            if (!a || !Brawl_EnemyOk(play, a))
                continue;
            a->freezeTimer = 0;
            a->world.pos.y = Brawl_FloorAt(play, &a->world.pos, 10.f);
        }
    }
}

static void Foe_NewScene(void)
{
    /* The enemies of the old area are gone, and what followed him from there */
    sFoe.mimicsSet = 0;
    memset(sFoe.mimics, 0, sizeof(sFoe.mimics));
    memset(sFoe.parents, 0, sizeof(sFoe.parents));
    memset(sFoe.subs, 0, sizeof(sFoe.subs));
    memset(sFoe.logs, 0, sizeof(sFoe.logs));
    memset(sFoe.riders, 0, sizeof(sFoe.riders));
    memset(sFoe.shades, 0, sizeof(sFoe.shades));
    memset(sFoe.boxes, 0, sizeof(sFoe.boxes));
    memset(sFoe.jacks, 0, sizeof(sFoe.jacks));
    memset(&sFoe.ring, 0, sizeof(sFoe.ring));
    sFoe.mother.on = 0;
}

static void Foe_Update(PlayState* play, Player* link)
{
    sFoe.frames++;
    if (Foe_On(CHAOS_MIMICS))
        Foe_Mimics(play, link);
    if (Foe_On(CHAOS_ANGRY_PARENTS))
        Foe_Parents(play, link);
    if (Foe_On(CHAOS_SUBSTITUTION))
        Foe_Subs(play, link);
    if (Foe_On(CHAOS_CUCCO_CAVALRY))
        Foe_Riders(play, link);
    if (Foe_On(CHAOS_GRABBY_SHADOWS))
        Foe_Shades(play, link);
    if (Foe_On(CHAOS_JACK_IN_THE_BOX))
        Foe_Boxes(play, link);
    if (Foe_On(CHAOS_SUMO_RING))
        Foe_Ring(play, link);
}

static void Foe_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Foe_On(CHAOS_MIMICS))
        Foe_DrawMimics(play);
    if (Foe_On(CHAOS_ANGRY_PARENTS) && sFoe.mother.on)
    {
        K3_Begin(play, 0);
        Imp_Draw(play, &sFoe.mother);
    }
    if (Foe_On(CHAOS_SUBSTITUTION))
        Foe_DrawLogs(play);
    if (Foe_On(CHAOS_CUCCO_CAVALRY))
        Foe_DrawRiders(play);
    if (Foe_On(CHAOS_JACK_IN_THE_BOX))
        Foe_DrawBoxes(play);
    if (Foe_On(CHAOS_SUMO_RING))
        Foe_DrawRing(play);
    if (Foe_On(CHAOS_GRABBY_SHADOWS))
        Foe_DrawShades(play, link);
}

const ChaosPart kZanyFoes = {
    .canPick    = Foe_CanPick,
    .start      = Foe_Start,
    .end        = Foe_End,
    .update     = Foe_Update,
    .newScene   = Foe_NewScene,
    .drawWorld  = Foe_DrawWorld,
};
