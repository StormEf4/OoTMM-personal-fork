/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * people and animals. Moving Day, Boxing Kangaroo, Underfoot, Kick Me and Ant
 * Colony.
 *
 * What Moving Day and the ants carry off (pots, signs, chests, enemies...) is
 * the game's own: it is only put away while the effect runs, and stands where
 * it stood when it is over.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_taken.h"
#include "../Custom_Chaos_Brawl/zany_folk.h"

#define TAKEN           20              /* What was taken away */
/* Moving Day */
#define MOVERS          3
#define PATCHES         8
#define PATCH_SIDE      60.f
enum { MOVE_NONE, MOVE_TO, MOVE_LIFT, MOVE_HAUL, MOVE_HURT };
enum { THING_NONE, THING_ACTOR, THING_TEXTURE, THING_POLYGON, THING_LINK };
enum { PATCH_FREE, PATCH_BARE, PATCH_HALF, PATCH_GONE };
/* Boxing Kangaroo */
enum { ROO_HOP, ROO_JAB, ROO_POUCH, ROO_OUT };
#define ROO_SIZE        1.25f
#define ROO_HP          7
/* Underfoot */
#define CATS            12
#define CAT_ATTACK      (3 * FPS)
/* Kick Me */
#define KICKERS         6
#define KICK_FRAMES     12
/* Ant Colony */
#define ANTS            20
#define TRAIL           10              /* Places along the way between the hill and what they carry */
enum { ANTS_SEEK, ANTS_LOAD, ANTS_LINK, ANTS_UNDER };

typedef struct
{
    ZanyWalker  w;
    u8          state;
    u8          thing;
    u8          time;
    s8          has;        /* sFolk.taken's, or sFolk.patches' */
    Vec3f       to;
}
LoonyMover;

typedef struct
{
    ZanyWalker  w;
    Actor*      actor;      /* One of the game's, or NULL: one of chaos's own */
    s16         id;
    u8          cat;
    u8          on;
    u8          kick;
    u8          wait;
    Vec3f       home;
}
LoonyKicker;

static struct
{
    u16         frames;
    LoonyTaken  taken[TAKEN];
    /* Moving Day */
    LoonyMover  movers[MOVERS];
    u8          moversSet;
    u8          haulLink;               /* Frames Link has been carried */
    struct
    {
        MtxF    f;
        Vec3f   pos;
        u8      state;
    }
    patches[PATCHES];
    /* Boxing Kangaroo */
    ZanyWalker  roo;
    u8          rooOn;
    u8          rooState;
    u8          rooTime;
    u8          rooHp;
    u8          rooHurt;
    u8          rooWait;
    u8          jabs;                   /* That landed, before the pouch */
    f32         rooUp;
    f32         rooRise;
    /* Underfoot */
    ZanyWalker  cats[CATS];
    u8          catsOn;
    u8          catCalm;                /* Before they mind their tails again */
    u8          catAttack;
    MtxF        head;
    u8          headSet;
    /* Kick Me */
    LoonyKicker kickers[KICKERS];
    MtxF        chest;
    u8          chestSet;
    /* Ant Colony */
    Vec3f       hill;
    u8          hillOn;
    u8          antState;
    u8          still;
    u8          free;                   /* How much of him they have lost their grip on */
    u8          under;
    s8          load;
    f32         loadAt;                 /* How far along the way: 1 at its start, 0 at the hill */
    Vec3f       trail[TRAIL];
    u8          trailAge;
}
sFolk;

static int Folk_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Moving Day
 */
static const FolkLook kMover = { K3M_FOLK_MAN, 0x3c70d0ff, 0x28407cff, FOLK_SKIN };

/* The nearest thing nobody has yet */
static Actor* Folk_NextThing(PlayState* play, Player* link, const Vec3f* from)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_CHEST, ACTORCAT_BG, ACTORCAT_ENEMY };
    Actor* best;
    f32 bestD;
    f32 d;

    best = NULL;
    bestD = 520.f;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (kCats[c] == ACTORCAT_ENEMY ? (!Pack_LiveEnemy(a) || Taken_Is(sFolk.taken, TAKEN, a) || Wild_Middle(a) > 40.f) : Taken_Is(sFolk.taken, TAKEN, a) || !Taken_Loose(link, a, LOOSE_ALL))
                continue;
            /* What is right at Link they leave for later, unless it's an enemy */
            d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (d > 560.f || (d < 50.f && c != 3) || fabsf(a->world.pos.y - link->actor.world.pos.y) > 120.f)
                continue;
            d = Pack_DistXZ(from, &a->world.pos) * Pack_RandF(0.8f, 1.2f);
            if (d < bestD)
            {
                bestD = d;
                best = a;
            }
        }
    }
    return best;
}

/* A piece of ground to take: a new one, or one that is bare already. -1: none */
static int Folk_NextPatch(PlayState* play, Player* link)
{
    int i;
    Vec3f at;

    i = Pack_Rand(PATCHES);
    if (sFolk.patches[i].state == PATCH_GONE)
        return -1;
    if (sFolk.patches[i].state)
        return i;
    if (!Pack_Spot(play, &link->actor.world.pos, 50.f, 210.f, &at))
        return -1;
    for (int j = 0; j < PATCHES; ++j)
    {
        if (sFolk.patches[j].state && Pack_DistXZ(&sFolk.patches[j].pos, &at) < PATCH_SIDE * 1.45f)
            return -1;
    }
    if (!Zany_FlatFrame(play, &sFolk.patches[i].f, &at, (s16)(Pack_Rand(4) * 0x4000), 0.8f, 1.f))
        return -1;
    sFolk.patches[i].pos = at;
    return i;
}

static void Folk_NewJob(PlayState* play, Player* link, LoonyMover* m, f32 age)
{
    Actor* a;
    int i;

    m->state = MOVE_NONE;
    m->has = -1;
    /* First what stands around, then the ground itself, then him */
    a = age < 0.5f || Pack_Rand(3) == 0 ? Folk_NextThing(play, link, &m->w.pos) : NULL;
    if (a)
    {
        i = Taken_Add(sFolk.taken, TAKEN, a);
        if (i < 0)
            return;
        /* It is held only once they get there: until then it's still its own */
        m->has = i;
        m->thing = THING_ACTOR;
        m->to = a->world.pos;
        m->state = MOVE_TO;
        m->time = 6 * FPS;
        return;
    }
    i = Folk_NextPatch(play, link);
    if (i < 0)
        return;
    m->has = i;
    m->thing = sFolk.patches[i].state ? THING_POLYGON : THING_TEXTURE;
    m->to = sFolk.patches[i].pos;
    m->state = MOVE_TO;
    m->time = 6 * FPS;
}

static void Folk_Drop(PlayState* play, LoonyMover* m)
{
    if (m->thing == THING_ACTOR && m->has >= 0)
        Taken_Back(play, &sFolk.taken[m->has]);
    m->thing = THING_NONE;
    m->has = -1;
    m->state = MOVE_NONE;
}

/* Out of the way with it: to somewhere behind him, as far as there is */
static void Folk_Exit(PlayState* play, Player* link, LoonyMover* m)
{
    s16 yaw;

    yaw = Wild_Yaw(&link->actor.world.pos, &m->w.pos);
    for (int i = 0; i < 6; ++i)
    {
        m->to = Pack_Ahead(&m->w.pos, (s16)(yaw + Pack_Rand(0x6000) - 0x3000), 360.f, 0.f);
        if (!Pack_Blocked(play, &m->w.pos, &m->to))
            break;
    }
}

static void Folk_HaulLink(PlayState* play, Player* link)
{
    LoonyMover* m;
    Vec3f to;
    f32 d;

    if (!sFolk.haulLink)
        return;
    m = &sFolk.movers[0];
    if (m->state != MOVE_HAUL || m->thing != THING_LINK)
    {
        sFolk.haulLink = 0;
        return;
    }
    sFolk.haulLink++;
    d = Zany_Walk(play, &m->w, &m->to, 6.5f, 0x500);
    if (d < 40.f || m->w.speed <= 0.f)
        Folk_Exit(play, link, m);
    /* On their shoulders, one at his feet and one at his head */
    to = Pack_Ahead(&m->w.pos, m->w.yaw, -25.f, 33.f);
    Zany_Carry(play, link, &to);
    Wild_Safe(link);
    Brawl_Turn(link, m->w.yaw);
    sFolk.movers[1].w = m->w;
    sFolk.movers[1].w.pos = Pack_Ahead(&m->w.pos, m->w.yaw, -52.f, 0.f);
    sFolk.movers[1].w.pos.y = m->w.pos.y;
    sFolk.movers[1].state = MOVE_HAUL;
    sFolk.movers[1].thing = THING_LINK;
    if (sFolk.haulLink % (2 * FPS) == 1)
        Pack_Voice(link, VOICE_FALL);
    if (sFolk.haulLink < 5 * FPS)
        return;
    sFolk.haulLink = 0;
    m->state = sFolk.movers[1].state = MOVE_NONE;
    Pack_Note(play, "Delivered!", 0x90c0ffff);
    PlaySound(NA_SE_SY_CORRECT_CHIME);
    Brawl_VoidOut(play);
    Pack_End(CHAOS_MOVING_DAY);
}

static void Folk_Movers(PlayState* play, Player* link)
{
    LoonyMover* m;
    Vec3f hands;
    Vec3f mid;
    Vec3f was;
    f32 age;
    f32 d;

    if (!gChaosState.ctrl && !sFolk.haulLink)
        return;
    if (!sFolk.moversSet)
    {
        sFolk.moversSet = 1;
        for (int i = 0; i < MOVERS; ++i)
        {
            m = &sFolk.movers[i];
            memset(m, 0, sizeof(*m));
            m->has = -1;
            if (!Zany_SpotSeen(play, 160.f, 300.f, &m->w.pos))
                m->w.pos = link->actor.world.pos;
            m->w.yaw = Wild_Yaw(&m->w.pos, &link->actor.world.pos);
        }
        PlaySound(SFX_BOX);
    }
    /* How far into the day it is */
    age = 0.f;
    EACH_RUNNING(s)
    {
        if (s->effect == CHAOS_MOVING_DAY && s->total)
            age = 1.f - (f32)s->left / s->total;
    }
    for (int i = 0; i < PATCHES; ++i)
    {
        if (sFolk.patches[i].state != PATCH_GONE || sFolk.haulLink || !Pack_Standing(link) || Pack_DistXZ(&sFolk.patches[i].pos, &link->actor.world.pos) > 17.f)
            continue;
        /* There is no ground there any more */
        sFolk.patches[i].state = PATCH_FREE;
        Pack_Note(play, "The ground's gone!", 0xff9060ff);
        Pack_Voice(link, VOICE_FALL);
        Brawl_VoidOut(play);
        return;
    }
    Folk_HaulLink(play, link);
    for (int i = 0; i < MOVERS; ++i)
    {
        m = &sFolk.movers[i];
        m->w.speed = 0.f;
        if (sFolk.haulLink && i < 2)
            continue;
        if (m->time)
            m->time--;
        mid = Pack_Ahead(&m->w.pos, 0, 0.f, 26.f);
        if (m->state != MOVE_HURT && Zany_Struck(play, link, &mid, 44.f))
        {
            Folk_Drop(play, m);
            m->state = MOVE_HURT;
            m->time = 2 * FPS;
            PlaySound(SFX_STRIKE);
            Pack_Burst(&mid, PART_STAR, 6, 4.f, 0xffe060ff);
            continue;
        }
        switch (m->state)
        {
        case MOVE_HURT:
            if (!m->time)
                m->state = MOVE_NONE;
            break;
        case MOVE_NONE:
            if (age > 0.72f && i == 0 && Pack_Free(link))
            {
                m->thing = THING_LINK;
                m->has = -1;
                m->state = MOVE_TO;
                m->time = 12 * FPS;
                break;
            }
            Folk_NewJob(play, link, m, age);
            break;
        case MOVE_TO:
            if (m->thing == THING_LINK)
                m->to = link->actor.world.pos;
            else if (m->thing == THING_ACTOR)
            {
                if (!Taken_Ok(play, &sFolk.taken[m->has]))
                {
                    Folk_Drop(play, m);
                    break;
                }
                m->to = sFolk.taken[m->has].actor->world.pos;
            }
            d = Zany_Walk(play, &m->w, &m->to, m->thing == THING_LINK ? 7.5f : 7.f, 0x1400);
            if (d > 34.f)
            {
                if (!m->time)
                    Folk_Drop(play, m);
                break;
            }
            if (m->thing == THING_LINK)
            {
                if (!Pack_Free(link))
                    break;
                m->state = MOVE_HAUL;
                Folk_Exit(play, link, m);
                sFolk.haulLink = 1;
                PlaySound(NA_SE_PL_PULL_UP_BIGROCK);
                Pack_Voice(link, VOICE_SURPRISE);
                Pack_Note(play, "You too!", 0x90c0ffff);
                break;
            }
            m->state = MOVE_LIFT;
            m->time = 9;
            Zany_SoundAt(play, &m->w.pos, NA_SE_PL_PULL_UP_ROCK);
            break;
        case MOVE_LIFT:
        case MOVE_HAUL:
            hands = Pack_Ahead(&m->w.pos, m->w.yaw, 4.f, m->state == MOVE_LIFT ? 46.f - 4.f * m->time : 46.f);
            if (m->thing == THING_ACTOR)
            {
                if (!Taken_Ok(play, &sFolk.taken[m->has]))
                {
                    Folk_Drop(play, m);
                    break;
                }
                sFolk.taken[m->has].actor->world.pos = hands;
            }
            if (m->state == MOVE_LIFT)
            {
                if (m->time)
                    break;
                if (m->thing == THING_TEXTURE)
                    sFolk.patches[m->has].state = PATCH_BARE;
                else if (m->thing == THING_POLYGON)
                    sFolk.patches[m->has].state++;
                if (m->thing == THING_TEXTURE || m->thing == THING_POLYGON)
                    Zany_SoundAt(play, &m->w.pos, m->thing == THING_TEXTURE ? NA_SE_EV_PASS_AIR : NA_SE_EV_BLOCK_BOUND);
                m->state = MOVE_HAUL;
                m->time = 3 * FPS;
                Folk_Exit(play, link, m);
                break;
            }
            was = m->w.pos;
            d = Zany_Walk(play, &m->w, &m->to, 7.f, 0x1000);
            if (m->thing == THING_ACTOR)
                m->time -= Pack_DistXZ(&was, &m->w.pos) < 0.1f && m->time;
            if (d > 12.f && m->time)
                break;
            if (m->thing == THING_ACTOR)
                sFolk.taken[m->has].away = 1;
            Pack_Burst(&hands, PART_SMOKE, 6, 3.f, 0xd8d0c0b0);
            Zany_SoundAt(play, &m->w.pos, SFX_POP);
            m->thing = THING_NONE;
            m->has = -1;
            m->state = MOVE_NONE;
            break;
        }
    }
}

static void Folk_DrawMovers(PlayState* play)
{
    const LoonyMover* m;
    MtxF f;
    Vec3f at;
    s16 s;
    s16 arms;

    K3_Begin(play, 0);
    for (int i = 0; i < PATCHES; ++i)
    {
        if (!sFolk.patches[i].state || Pack_Outside(play, &sFolk.patches[i].pos, 80.f))
            continue;
        /* No texture on it, then not even that: nothing at all */
        K3_ModelR(K3M_LOOSE_POLYGON, &sFolk.patches[i].f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, sFolk.patches[i].state >= PATCH_HALF ? 0x000000ff : 0xa8a8b0ff);
        K3_ModelR(K3M_LOOSE_POLYGON, &sFolk.patches[i].f, 0.f, 0.f, 0.f, 0, (s16)0x8000, 0, 1.f, 1.f, 1.f, sFolk.patches[i].state >= PATCH_GONE ? 0x000000ff : 0x9898a4ff);
    }
    for (int i = 0; i < MOVERS; ++i)
    {
        m = &sFolk.movers[i];
        if (!sFolk.moversSet || Pack_Outside(play, &m->w.pos, 100.f))
            continue;
        s = m->w.speed > 0.f ? (s16)(Math_SinS(m->w.step) * 0x2400) : 0;
        arms = m->state == MOVE_HAUL ? -0x7a00 : m->state == MOVE_LIFT ? -0x7a00 + 0x500 * m->time : 0;
        Zany_WalkerFrame(&f, &m->w, 3.f, 1.f);
        if (m->state == MOVE_HURT)
            Folk_Pose(&f, &kMover, 0, -0x6800, -0x6800);
        else if (arms)
            Folk_Pose(&f, &kMover, s, arms, arms);
        else
            Folk_Pose(&f, &kMover, s, -s, s);
        K3_Model(K3M_MOVER_CAP, &f, 0);
        if (m->state != MOVE_HAUL)
            continue;
        at = Pack_Ahead(&m->w.pos, m->w.yaw, 2.f, 50.f);
        if (m->thing == THING_TEXTURE)
        {
            K3_Frame(&f, &at, 0, m->w.yaw, 0, 1.6f);
            K3_Model(K3M_BEDROLL, &f, 0);
        }
        else if (m->thing == THING_POLYGON)
        {
            K3_Frame(&f, &at, 0x300, (s16)(m->w.yaw + 0x2000), 0, 1.f);
            K3_Model(K3M_LOOSE_POLYGON, &f, 0xa8a8b0ff);
        }
    }
}

static void Folk_MoversSay(PlayState* play, Gfx** dl)
{
    static const char* const kLines[] = { "Mind your back!", "Where does this go?", "Lift with your legs!", "Who packed this?", "Careful, polygons!", "Almost done here." };
    Vec3f at;
    int n;

    n = sFolk.frames / (2 * FPS);
    if (n % 3 == 0 || !sFolk.moversSet)
        return;
    at = sFolk.movers[n % MOVERS].w.pos;
    at.y += 62.f;
    if (sFolk.haulLink)
        Folk_Say(play, dl, &at, "And up we go!", 0xffffffff, 0x182858ff);
    else if (Pack_DistXZ(&at, &GET_PLAYER(play)->actor.world.pos) < 320.f)
        Folk_Say(play, dl, &at, kLines[Wild_Hash(n, 3, 1) % ARRAY_COUNT(kLines)], 0xffffffff, 0x182858ff);
}

/*
 * Boxing Kangaroo
 */
static void Folk_RooLand(PlayState* play, const Vec3f* pos)
{
    Zany_SoundAt(play, pos, SFX_THUD);
    Pack_Burst(pos, PART_SMOKE, 4, 3.f, 0xd8c8a0a0);
}

/* A hop toward a place. 1: it has just landed */
static int Folk_RooHop(PlayState* play, const Vec3f* to, f32 speed)
{
    if (sFolk.rooUp <= 0.f && sFolk.rooRise <= 0.f)
    {
        sFolk.rooRise = 6.5f;
        Zany_SoundAt(play, &sFolk.roo.pos, NA_SE_PL_SKIP);
    }
    Zany_Walk(play, &sFolk.roo, to, speed, 0x1000);
    sFolk.rooRise -= 1.3f;
    sFolk.rooUp += sFolk.rooRise;
    if (sFolk.rooUp > 0.f)
        return 0;
    sFolk.rooUp = sFolk.rooRise = 0.f;
    Folk_RooLand(play, &sFolk.roo.pos);
    return 1;
}

static void Folk_Roo(PlayState* play, Player* link)
{
    static const char* const kHits[] = { "BAM!", "POW!", "WHAM!" };
    Vec3f to;
    Vec3f mid;
    f32 d;

    if (!gChaosState.ctrl && sFolk.rooState != ROO_POUCH)
        return;
    if (!sFolk.rooOn)
    {
        if (!Zany_SpotSeen(play, 200.f, 300.f, &sFolk.roo.pos))
            return;
        sFolk.roo.yaw = Wild_Yaw(&sFolk.roo.pos, &link->actor.world.pos);
        sFolk.rooOn = 1;
        sFolk.rooState = ROO_HOP;
        sFolk.rooHp = ROO_HP;
        sFolk.jabs = sFolk.rooHurt = sFolk.rooWait = 0;
        sFolk.rooUp = 60.f;
        sFolk.rooRise = 0.f;
        /* Ding ding ding */
        Pack_Tone(NA_SE_EV_BLOCK_BOUND, 9);
        PlaySound(SFX_BELL);
        Pack_Note(play, "Round 1!", 0xffd040ff);
    }
    if (sFolk.rooHurt)
        sFolk.rooHurt--;
    if (sFolk.rooWait)
        sFolk.rooWait--;
    mid = Pack_Ahead(&sFolk.roo.pos, 0, 0.f, 36.f + sFolk.rooUp);
    if (sFolk.rooState < ROO_POUCH && !sFolk.rooHurt && Zany_Struck(play, link, &mid, 54.f))
    {
        sFolk.rooHurt = 16;
        sFolk.rooState = ROO_HOP;
        sFolk.rooWait = FPS;
        PlaySound(SFX_STRIKE);
        Brawl_HitMark(play, HITMARK_WHITE, &mid);
        if (--sFolk.rooHp == 0)
        {
            sFolk.rooState = ROO_OUT;
            sFolk.rooTime = 3 * FPS;
            Pack_Note(play, "K.O.!", 0x90ff90ff);
            PlaySound(SFX_BELL);
            PlaySound(SFX_EXPLOSION);
            Pack_Burst(&mid, PART_STAR, 14, 6.f, 0xffe060ff);
        }
    }
    d = Pack_DistXZ(&sFolk.roo.pos, &link->actor.world.pos);
    switch (sFolk.rooState)
    {
    case ROO_OUT:
        sFolk.roo.speed = 0.f;
        if (!sFolk.rooTime || !--sFolk.rooTime)
        {
            Pack_Burst(&mid, PART_SMOKE, 14, 5.f, 0xffffffc0);
            sFolk.rooOn = 0;
            Pack_End(CHAOS_BOXING_KANGAROO);
        }
        return;
    case ROO_HOP:
        if (d > 620.f)
        {
            sFolk.rooOn = 0;
            return;
        }
        if (sFolk.rooHurt)
        {
            to = Pack_Ahead(&sFolk.roo.pos, Wild_Yaw(&link->actor.world.pos, &sFolk.roo.pos), 60.f, 0.f);
            Folk_RooHop(play, &to, 5.f);
            sFolk.roo.yaw = Wild_Yaw(&sFolk.roo.pos, &link->actor.world.pos);
            return;
        }
        to = link->actor.world.pos;
        if ((d > 46.f || sFolk.rooUp > 0.f) && !Folk_RooHop(play, &to, d > 60.f ? 10.f : 2.f))
            return;
        if (d > 52.f || sFolk.rooWait || !Pack_Free(link))
            return;
        if (sFolk.jabs >= 4)
        {
            /* Enough of him: in he goes */
            sFolk.rooState = ROO_POUCH;
            sFolk.rooTime = 5 * FPS;
            sFolk.jabs = 0;
            PlaySound(NA_SE_PL_PULL_UP_POT);
            Pack_Voice(link, VOICE_SURPRISE);
            Pack_Note(play, "Into the pouch!", 0xffc080ff);
            return;
        }
        sFolk.rooState = ROO_JAB;
        sFolk.rooTime = 9;
        return;
    case ROO_JAB:
        sFolk.rooTime--;
        Math_ScaledStepToS(&sFolk.roo.yaw, Wild_Yaw(&sFolk.roo.pos, &link->actor.world.pos), 0x1000);
        if (sFolk.rooTime == 4)
        {
            PlaySound(SFX_SWING);
            if (d < 62.f && fabsf(link->actor.world.pos.y - sFolk.roo.pos.y) < 50.f && Pack_Free(link))
            {
                sFolk.jabs++;
                Pack_Hurt(play, link, QUARTER_HEART, 0);
                ChaosBase_Fling(sFolk.roo.yaw, sFolk.jabs == 4 ? 15.f : 10.f, 8);
                if (sFolk.jabs == 4)
                    Zany_Launch(link, 9.f);
                Pack_FloatText(&link->bodyPartsPos[BP_HEAD], kHits[Pack_Rand(3)], 0xffd040ff, 1);
                Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 7, 5.f, 0xffe060ff);
                PlaySound(SFX_HAMMER);
                Pack_Voice(link, VOICE_DAMAGE);
                Pack_Quake(play, 2, 6);
            }
        }
        if (!sFolk.rooTime)
        {
            sFolk.rooState = ROO_HOP;
            sFolk.rooWait = 12;
        }
        return;
    case ROO_POUCH:
        sFolk.rooTime--;
        /* All over the place with him */
        if (sFolk.rooTime % 18 == 0)
            sFolk.roo.yaw += (s16)(Pack_Rand(0xa000) - 0x5000);
        to = Pack_Ahead(&sFolk.roo.pos, sFolk.roo.yaw, 100.f, 0.f);
        if (Pack_Blocked(play, &sFolk.roo.pos, &to))
            sFolk.roo.yaw += 0x5000;
        if (Folk_RooHop(play, &to, 9.f))
            Pack_Quake(play, 1, 3);
        to = Pack_Ahead(&sFolk.roo.pos, sFolk.roo.yaw, 9.f * ROO_SIZE, sFolk.rooUp + 5.f);
        Zany_Carry(play, link, &to);
        Wild_Safe(link);
        Brawl_Turn(link, sFolk.roo.yaw);
        if (sFolk.rooTime && Wild_CanDrawLink(link))
            return;
        sFolk.rooState = ROO_HOP;
        sFolk.rooWait = 2 * FPS;
        ChaosBase_Fling(sFolk.roo.yaw, 16.f, 12);
        Zany_Launch(link, 10.f);
        Pack_Voice(link, VOICE_FALL);
        PlaySound(SFX_POP);
        return;
    }
}

static void Folk_DrawRoo(PlayState* play)
{
    MtxF f;
    MtxF g;
    Vec3f at;
    s16 tuck;
    s16 pitch;
    s16 arm;
    u32 fur;

    if (!sFolk.rooOn || Pack_Outside(play, &sFolk.roo.pos, 160.f))
        return;
    at = sFolk.roo.pos;
    at.y += sFolk.rooUp;
    fur = 0xb87848ff;
    /* Leaning back to box, forward as it goes up, down flat when it is out */
    pitch = sFolk.rooState == ROO_OUT ? (s16)(-0x4000 * Wild_Clamp((3 * FPS - sFolk.rooTime) / 8.f, 0.f, 1.f)) : sFolk.rooHurt > 8 ? -0xe00 : (s16)(sFolk.rooRise * 0xe0);
    K3_Begin(play, 0);
    K3_Frame(&f, &at, pitch, sFolk.roo.yaw, 0, ROO_SIZE);
    K3_Model(K3M_ROO_BODY, &f, 0);
    tuck = sFolk.rooUp > 0.f ? (s16)(0x1800 + sFolk.rooRise * 0x180) : 0;
    for (int s = -1; s <= 1; s += 2)
    {
        K3_ModelR(K3M_ROO_LEG, &f, s * 7.f, 17.f, -2.f, tuck, 0, 0, s, 1.f, 1.f, 0);
        /* Its fists up, or one out */
        arm = (s16)(-0x5400 + Math_SinS((s16)(sFolk.frames * 0xc00 + s * 0x4000)) * 0x600);
        if (sFolk.rooState == ROO_JAB && (s > 0) == (sFolk.jabs & 1))
            arm = -0x4400;
        else if (sFolk.rooState == ROO_OUT)
            arm = -0x7000;
        Zany_Sub(&g, &f, s * 7.f, 41.f, 4.f, arm, 0, (s16)(s * 0x500), sFolk.rooState == ROO_JAB && arm == -0x4400 && sFolk.rooTime < 6 ? 1.35f : 0.9f);
        K3_Model(K3M_FOLK_ARM, &g, fur);
        K3_ModelR(K3M_BOXING_GLOVE, &g, 0.f, -11.f, 0.f, 0x4000, 0, 0, 0.62f, 0.62f, 0.62f, 0);
    }
}

/*
 * Underfoot
 */
static const u32 kFurs[] = { 0xe08838ff, 0x383440ff, 0xf0ece4ff, 0x8c8c98ff, 0xb87848ff, 0x5c4438ff };

static void Folk_CatsCome(PlayState* play, Player* link)
{
    for (int i = 0; i < CATS; ++i)
    {
        sFolk.cats[i].pos = Pack_Ahead(&link->actor.world.pos, (s16)(i * 0x1555), 150.f + 14.f * (i % 5), 0.f);
        sFolk.cats[i].pos.y = Wild_Clamp(Pack_FloorAt(play, &sFolk.cats[i].pos, 60.f), link->actor.world.pos.y - 60.f, link->actor.world.pos.y + 60.f);
        sFolk.cats[i].yaw = (s16)(i * 0x1555 + 0x8000);
        sFolk.cats[i].step = (s16)Pack_Rand(0x10000);
    }
    sFolk.catsOn = 1;
    sFolk.catCalm = 3 * FPS;
    sFolk.catAttack = 0;
}

static void Folk_Cats(PlayState* play, Player* link)
{
    ZanyWalker* w;
    Vec3f to;
    Vec3f tail;
    Input* input;
    f32 speed;
    f32 d;
    f32 y;
    s16 a;

    if (!gChaosState.ctrl)
        return;
    if (!sFolk.catsOn || Pack_DistXZ(&sFolk.cats[0].pos, &link->actor.world.pos) > 700.f)
        Folk_CatsCome(play, link);
    if (sFolk.catCalm)
        sFolk.catCalm--;
    if (sFolk.catAttack)
    {
        /* All of them, on his face */
        sFolk.catAttack--;
        input = Wild_Input(play);
        if (sFolk.frames % 7 == 0)
            sFolk.cats[0].step = (s16)Pack_Rand(0x10000);
        if (Pack_Free(link))
            Brawl_StickWorld(play, input, sFolk.cats[0].step, 34.f);
        Pack_Release(input, A_BUTTON | B_BUTTON | R_TRIG);
        if (sFolk.catAttack % 15 == 8)
        {
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Tone(NA_SE_EN_STALTU_LAUGH, 6);
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 5, 4.f, 0xff8060ff);
        }
        if (sFolk.catAttack)
            return;
        sFolk.catCalm = 4 * FPS;
        for (int i = 0; i < CATS; ++i)
        {
            sFolk.cats[i].pos = Pack_Ahead(&link->actor.world.pos, (s16)(i * 0x1555), 34.f + 5.f * (i & 3), 0.f);
            sFolk.cats[i].yaw = (s16)(i * 0x1555);
        }
        return;
    }
    for (int i = 0; i < CATS; ++i)
    {
        w = &sFolk.cats[i];
        /* Round his legs, half of them one way and half the other, in and out */
        a = (s16)(i * 0x1555 + sFolk.frames * (i & 1 ? 0x160 : -0x130));
        to = Pack_Ahead(&link->actor.world.pos, a, 21.f + 13.f * Math_SinS((s16)(sFolk.frames * 0x190 + i * 0x1c00)), 0.f);
        d = Pack_DistXZ(&w->pos, &to);
        speed = Wild_Clamp(d * 0.25f, 0.f, 8.f);
        w->speed = speed > 0.6f ? speed : 0.f;
        if (w->speed > 0.f)
        {
            Math_ScaledStepToS(&w->yaw, Wild_Yaw(&w->pos, &to), 0x1400);
            w->pos.x += (to.x - w->pos.x) / d * w->speed;
            w->pos.z += (to.z - w->pos.z) / d * w->speed;
            w->step += (s16)(w->speed * 0x900);
        }
        if ((sFolk.frames + i) % 4 == 0)
        {
            y = Pack_FloorAt(play, &w->pos, 40.f);
            if (y > link->actor.world.pos.y - 60.f)
                w->pos.y = y;
        }
        w->pos.y += Wild_Clamp(link->actor.world.pos.y - w->pos.y, -40.f, 40.f) * (fabsf(link->actor.world.pos.y - w->pos.y) > 50.f ? 0.3f : 0.f);
        if (sFolk.catCalm || LINK_SPEED(link) < 3.6f || !gPackEv.ground)
            continue;
        /* A tail, a boot */
        tail = Pack_Ahead(&w->pos, w->yaw, -8.f, 0.f);
        if (Pack_DistXZ(&tail, &link->bodyPartsPos[BP_L_FOOT]) > 5.5f && Pack_DistXZ(&tail, &link->bodyPartsPos[BP_R_FOOT]) > 5.5f)
            continue;
        sFolk.catAttack = CAT_ATTACK;
        Pack_Note(play, "MRROWWW!", 0xff8060ff);
        Pack_Tone(NA_SE_EN_STALTU_LAUGH, 9);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    if (sFolk.frames % 37 == 0)
        Pack_Tone(NA_SE_EN_STALTU_LAUGH, 12);
}

/* `mood`: where its tail is in its swish; `angry`: it lashes */
static void Folk_DrawCat(const MtxF* f, s16 step, u32 fur, s16 mood, int angry)
{
    K3_ModelR(K3M_ALLEY_CAT, f, 0.f, 0.3f * Math_CosS((s16)(step * 2)), 0.f, 0, 0, 0, 1.f, 1.f + 0.02f * Math_SinS(mood), 1.f, fur);
    K3_ModelR(K3M_ALLEY_LEGS, f, 0.f, 6.f, 4.6f, step, 0, 0, 1.f, 1.f, 1.f, fur);
    K3_ModelR(K3M_ALLEY_LEGS, f, 0.f, 6.f, -4.6f, -step, 0, 0, 1.f, 1.f, 1.f, fur);
    K3_ModelR(K3M_ALLEY_TAIL, f, 0.f, 8.6f, -6.4f, (s16)(Math_CosS((s16)(mood * 2)) * 0x400), 0, (s16)(Math_SinS(mood) * (angry ? 0x1800 : 0xc00)), angry ? 1.5f : 1.f, 1.f, angry ? 1.5f : 1.f, fur);
}

static void Folk_DrawCats(PlayState* play, Player* link)
{
    const ZanyWalker* w;
    MtxF f;
    Vec3f at;
    Vec3f mid;
    s16 a;
    s16 up;

    if (!sFolk.catsOn)
        return;
    K3_Begin(play, 0);
    mid = link->bodyPartsPos[BP_HEAD];
    mid.y += 5.f;
    for (int i = 0; i < CATS; ++i)
    {
        w = &sFolk.cats[i];
        if (!sFolk.catAttack)
        {
            K3_Frame(&f, &w->pos, 0, w->yaw, w->speed > 0.f ? 0 : (s16)(Math_SinS((s16)(sFolk.frames * 0x300 + i * 0x1000)) * 0x200), 0.9f);
            Folk_DrawCat(&f, w->speed > 0.f ? (s16)(Math_SinS(w->step) * 0x2000) : 0, kFurs[i % ARRAY_COUNT(kFurs)], (s16)(sFolk.frames * (0x400 + (i % 3) * 0x100) + i * 0x2700), 0);
            continue;
        }
        /* In a ball around his head, claws out */
        a = (s16)(i * 0x2aab + (i / 6) * 0x1555 + Math_SinS((s16)(sFolk.frames * 0x1300 + i * 0x2400)) * 0x500);
        up = (s16)(i < 6 ? 0x200 : 0x2000);
        at = Pack_Ahead(&mid, a, (13.f + (CAT_ATTACK - sFolk.catAttack < 6 ? 6.f * (6 - (CAT_ATTACK - sFolk.catAttack)) : 0.f)) * Math_CosS(up), 13.f * Math_SinS(up) - 6.f);
        K3_Frame(&f, &at, (s16)(-0x2800 + Math_SinS((s16)(sFolk.frames * 0x2100 + i * 0x1000)) * 0x600), (s16)(a + 0x8000), 0, 0.72f);
        Folk_DrawCat(&f, (s16)(-0x2000 + Math_SinS((s16)(sFolk.frames * 0x3000 + i * 0x1700)) * 0x1800), kFurs[i % ARRAY_COUNT(kFurs)], (s16)(sFolk.frames * 0x1700 + i * 0x2700), 1);
    }
}

/*
 * Kick Me
 */
static const FolkLook kKickKid = { K3M_FOLK_KID, 0xf0a030ff, 0x3860a0ff, FOLK_SKIN };
static const FolkLook kKickGran = { K3M_FOLK_GRAN, 0x9870b0ff, 0, FOLK_SKIN };
static const FolkLook kKickPost = { K3M_FOLK_POST, 0x3058b0ff, 0x203878ff, FOLK_SKIN };

static int Folk_KickerOk(PlayState* play, const LoonyKicker* k)
{
    return !k->actor || (Pack_ActorOk(play, k->actor, k->cat) && k->actor->id == k->id);
}

static void Folk_Readers(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP };
    LoonyKicker* spare;
    int own;

    own = 0;
    spare = NULL;
    for (int i = 0; i < KICKERS; ++i)
    {
        if (!sFolk.kickers[i].on)
            spare = &sFolk.kickers[i];
        else if (!sFolk.kickers[i].actor)
            own++;
    }
    if (!spare)
        return;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            int known;

            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Pack_Person(a) : (a->id != ACTOR_EN_NIW || !a->update || a->parent))
                continue;
            if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 480.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 90.f)
                continue;
            known = 0;
            for (int i = 0; i < KICKERS; ++i)
                known |= sFolk.kickers[i].on && sFolk.kickers[i].actor == a;
            if (known)
                continue;
            memset(spare, 0, sizeof(*spare));
            spare->actor = a;
            spare->id = a->id;
            spare->cat = a->category;
            spare->home = a->world.pos;
            spare->on = 1;
            spare->wait = Pack_Rand(FPS);
            return;
        }
    }
    /* Someone always comes by */
    if (own >= 3 || !Zany_SpotSeen(play, 200.f, 320.f, &spare->w.pos))
        return;
    spare->actor = NULL;
    spare->on = 1;
    spare->kick = 0;
    spare->wait = Pack_Rand(FPS);
    spare->w.yaw = Wild_Yaw(&spare->w.pos, &link->actor.world.pos);
    Pack_Burst(&spare->w.pos, PART_SMOKE, 6, 3.f, 0xffffffb0);
}

static void Folk_KickMe(PlayState* play, Player* link)
{
    LoonyKicker* k;
    Vec3f* pos;
    Vec3f behind;
    f32 d;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    if (sFolk.frames % 20 == 0)
        Folk_Readers(play, link);
    behind = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -26.f, 0.f);
    for (int i = 0; i < KICKERS; ++i)
    {
        k = &sFolk.kickers[i];
        if (!k->on)
            continue;
        if (!Folk_KickerOk(play, k))
        {
            k->on = 0;
            continue;
        }
        pos = k->actor ? &k->actor->world.pos : &k->w.pos;
        k->w.speed = 0.f;
        d = Pack_DistXZ(pos, &link->actor.world.pos);
        yaw = Wild_Yaw(pos, &link->actor.world.pos);
        if (d > 620.f)
        {
            if (k->actor && k->cat == ACTORCAT_NPC)
                k->actor->world.pos = k->home;
            k->on = 0;
            continue;
        }
        if (!k->actor)
        {
            Vec3f mid = Pack_Ahead(pos, 0, 0.f, 26.f);

            if (Zany_Struck(play, link, &mid, 40.f))
            {
                Pack_Burst(&mid, PART_SMOKE, 10, 4.f, 0xffffffc0);
                PlaySound(SFX_STRIKE);
                k->on = 0;
                continue;
            }
        }
        if (k->kick)
        {
            k->kick--;
            if (k->actor)
                k->actor->shape.rot.x = (s16)(-0x1400 * Math_SinS((s16)(k->kick * 0x8000 / KICK_FRAMES)));
            if (k->kick != KICK_FRAMES / 2)
                continue;
            PlaySound(SFX_SWING);
            if (d > 46.f || Pack_Rolling(link) || !Pack_Free(link))
                continue;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            ChaosBase_Fling(yaw, 12.f, 9);
            Zany_Launch(link, 5.f);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 7, 5.f, 0xffe060ff);
            PlaySound(SFX_HAMMER);
            Pack_FloatText(&link->bodyPartsPos[BP_HEAD], "KICK!", 0xffe060ff, 1);
            continue;
        }
        if (k->wait)
        {
            k->wait--;
            continue;
        }
        if (d < 38.f && fabsf(pos->y - link->actor.world.pos.y) < 50.f)
        {
            if (!Pack_Free(link))
                continue;
            /* It has to be able to read it */
            if (ABS((s16)(yaw - link->actor.shape.rot.y)) < 0x5800)
            {
                k->kick = KICK_FRAMES;
                k->wait = FPS + Pack_Rand(FPS);
            }
        }
        if (!k->actor)
            Zany_Walk(play, &k->w, d < 60.f ? &behind : &link->actor.world.pos, 6.2f, 0x1400);
        else if (d > 30.f)
        {
            Pack_StepToward(play, k->actor, d < 60.f ? &behind : &link->actor.world.pos, 4.6f);
            Math_ScaledStepToS(&k->actor->shape.rot.y, yaw, 0x1000);
        }
    }
}

static void Folk_KickOver(PlayState* play)
{
    LoonyKicker* k;

    for (int i = 0; i < KICKERS; ++i)
    {
        k = &sFolk.kickers[i];
        if (!k->on)
            continue;
        k->on = 0;
        if (!k->actor)
        {
            Pack_Burst(&k->w.pos, PART_SMOKE, 8, 3.f, 0xffffffb0);
            continue;
        }
        if (!Folk_KickerOk(play, k))
            continue;
        k->actor->shape.rot.x = 0;
        if (k->cat == ACTORCAT_NPC)
            k->actor->world.pos = k->home;
    }
}

static void Folk_DrawKickers(PlayState* play)
{
    const FolkLook* const kLooks[] = { &kKickKid, &kKickGran, &kKickPost };
    const LoonyKicker* k;
    MtxF f;
    s16 leg;

    K3_Begin(play, 0);
    /* The sign flaps as he runs */
    if (sFolk.chestSet && !(GET_PLAYER(play)->stateFlags1 & P1_FIRST_PERSON))
        K3_ModelR(K3M_KICK_SIGN, &sFolk.chest, 380.f * THICK, -860.f * THICK, 0.f, 0x4000, -0x4000, (s16)(Math_SinS((s16)(sFolk.frames * 0x900)) * 0x280), 105.f * THICK, 105.f * THICK, 105.f * THICK, 0);
    for (int i = 0; i < KICKERS; ++i)
    {
        k = &sFolk.kickers[i];
        if (!k->on || k->actor || Pack_Outside(play, &k->w.pos, 80.f))
            continue;
        if (!k->kick)
        {
            Folk_Walk(&f, &k->w, kLooks[i % 3], i % 3 == 0 ? 0.85f : 1.f);
            continue;
        }
        leg = k->kick > KICK_FRAMES / 2 ? 0x1c00 : -0x4800;
        K3_Frame(&f, &k->w.pos, -0x800, k->w.yaw, 0, i % 3 == 0 ? 0.85f : 1.f);
        K3_Model(kLooks[i % 3]->body, &f, kLooks[i % 3]->shirt);
        for (int s = -1; s <= 1; s += 2)
        {
            K3_ModelR(K3M_FOLK_LEG, &f, s * 4.f, 17.f, 0.f, s < 0 ? leg : 0, 0, 0, 1.f, 1.f, 1.f, kLooks[i % 3]->trousers ? kLooks[i % 3]->trousers : 0x584868ff);
            K3_ModelR(K3M_FOLK_ARM, &f, s * 7.6f, 30.f, 0.f, -0x1800, 0, (s16)(s * 0x2800), 1.f, 1.f, 1.f, kLooks[i % 3]->shirt);
        }
    }
}

/*
 * Ant Colony
 */
static Vec3f Folk_TrailAt(f32 k)
{
    Vec3f out;
    int i;

    k = Wild_Clamp(k, 0.f, 1.f) * (TRAIL - 1);
    i = (int)k;
    if (i > TRAIL - 2)
        i = TRAIL - 2;
    k -= i;
    out.x = sFolk.trail[i].x + (sFolk.trail[i + 1].x - sFolk.trail[i].x) * k;
    out.y = sFolk.trail[i].y + (sFolk.trail[i + 1].y - sFolk.trail[i].y) * k;
    out.z = sFolk.trail[i].z + (sFolk.trail[i + 1].z - sFolk.trail[i].z) * k;
    return out;
}

/* The way from the hill (0) to somewhere (1), over the ground, not quite straight */
static void Folk_SetTrail(PlayState* play, const Vec3f* to)
{
    Vec3f p;
    f32 k;
    f32 y;
    s16 yaw;

    yaw = (s16)(Wild_Yaw(&sFolk.hill, to) + 0x4000);
    for (int i = 0; i < TRAIL; ++i)
    {
        k = (f32)i / (TRAIL - 1);
        p.x = sFolk.hill.x + (to->x - sFolk.hill.x) * k;
        p.y = sFolk.hill.y + (to->y - sFolk.hill.y) * k;
        p.z = sFolk.hill.z + (to->z - sFolk.hill.z) * k;
        p = Pack_Ahead(&p, yaw, 14.f * Math_SinS((s16)(k * 0x18000)), 0.f);
        y = Pack_FloorAt(play, &p, 50.f);
        p.y = Wild_Clamp(y, p.y - 60.f, p.y + 60.f);
        sFolk.trail[i] = p;
    }
    sFolk.trailAge = 0;
}

static f32 Folk_TrailLong(void)
{
    f32 d;

    d = Pack_DistXZ(&sFolk.trail[0], &sFolk.trail[TRAIL - 1]);
    return d < 40.f ? 40.f : d;
}

/* What lies on the ground: drops, and what stands around loose */
static Actor* Folk_AntFood(PlayState* play, Player* link)
{
    Actor* best;
    f32 bestD;
    f32 d;

    best = NULL;
    bestD = 420.f;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, c ? ACTORCAT_PROP : ACTORCAT_MISC)
        {
            if (c ? !Taken_Loose(link, a, LOOSE_SMALL - 1) : (a->id != ACTOR_EN_ITEM00 || !a->update || !a->draw))
                continue;
            d = Pack_DistXZ(&a->world.pos, &sFolk.hill);
            if (Taken_Is(sFolk.taken, TAKEN, a) || d > bestD || d < 40.f || fabsf(a->world.pos.y - sFolk.hill.y) > 60.f || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 26.f)
                continue;
            bestD = d;
            best = a;
        }
    }
    return best;
}

static void Folk_Ants(PlayState* play, Player* link)
{
    Input* input;
    Actor* food;
    Vec3f to;

    if (!gChaosState.ctrl && sFolk.antState != ANTS_UNDER)
        return;
    if (!sFolk.hillOn || (sFolk.antState < ANTS_LINK && Pack_DistXZ(&sFolk.hill, &link->actor.world.pos) > 420.f))
    {
        if (sFolk.antState == ANTS_LOAD && sFolk.load >= 0)
            Taken_Back(play, &sFolk.taken[sFolk.load]);
        sFolk.antState = ANTS_SEEK;
        sFolk.load = -1;
        if (!Pack_Standing(link) || !Zany_SpotSeen(play, 150.f, 220.f, &sFolk.hill))
        {
            sFolk.hillOn = 0;
            return;
        }
        sFolk.hillOn = 1;
        Folk_SetTrail(play, &link->actor.world.pos);
        Pack_Burst(&sFolk.hill, PART_SMOKE, 8, 3.f, 0xa08060c0);
    }
    if (sFolk.trailAge < 255)
        sFolk.trailAge++;
    /* Two seconds without a step */
    input = Wild_Input(play);
    if (sFolk.antState < ANTS_LINK)
    {
        if (Pack_Standing(link) && LINK_SPEED(link) < 0.5f && Brawl_StickAmount(input) < 10.f)
            sFolk.still++;
        else
            sFolk.still = 0;
        if (sFolk.still >= 2 * FPS && Pack_DistXZ(&sFolk.hill, &link->actor.world.pos) > 60.f)
        {
            if (sFolk.antState == ANTS_LOAD && sFolk.load >= 0)
                Taken_Back(play, &sFolk.taken[sFolk.load]);
            sFolk.load = -1;
            sFolk.antState = ANTS_LINK;
            sFolk.free = sFolk.still = 0;
            sFolk.loadAt = 1.f;
            Folk_SetTrail(play, &link->actor.world.pos);
            Pack_Note(play, "Food!", 0xffa060ff);
            Pack_Voice(link, VOICE_SURPRISE);
            PlaySound(NA_SE_PL_PULL_UP_PLANT);
        }
    }
    switch (sFolk.antState)
    {
    case ANTS_SEEK:
        if (sFolk.frames % 24 == 0)
        {
            food = Folk_AntFood(play, link);
            if (food)
            {
                sFolk.load = Taken_Add(sFolk.taken, TAKEN, food);
                if (sFolk.load >= 0)
                {
                    sFolk.antState = ANTS_LOAD;
                    sFolk.loadAt = 1.f;
                    Folk_SetTrail(play, &food->world.pos);
                    break;
                }
            }
            /* Nothing: they smell him */
            if (sFolk.trailAge > 2 * FPS)
                Folk_SetTrail(play, &link->actor.world.pos);
        }
        break;
    case ANTS_LOAD:
        if (!Taken_Ok(play, &sFolk.taken[sFolk.load]))
        {
            sFolk.antState = ANTS_SEEK;
            sFolk.load = -1;
            break;
        }
        if (sFolk.trailAge < FPS / 2)
            break;
        sFolk.loadAt -= 3.6f / Folk_TrailLong();
        to = Folk_TrailAt(sFolk.loadAt);
        to.y += 5.f + (sFolk.frames & 2 ? 0.7f : 0.f);
        sFolk.taken[sFolk.load].actor->world.pos = to;
        if (sFolk.loadAt > 0.f)
            break;
        Zany_SoundAt(play, &to, NA_SE_EN_DODO_J_EAT);
        Pack_Burst(&to, PART_SMOKE, 5, 2.f, 0xa08060c0);
        sFolk.taken[sFolk.load].away = 1;
        sFolk.load = -1;
        sFolk.antState = ANTS_SEEK;
        break;
    case ANTS_LINK:
        if (!Wild_CanDrawLink(link))
        {
            sFolk.antState = ANTS_SEEK;
            break;
        }
        if (Brawl_StickAmount(input) > 30.f)
            sFolk.free += 2;
        else if (sFolk.free)
            sFolk.free--;
        sFolk.loadAt -= 3.4f / Folk_TrailLong();
        to = Folk_TrailAt(sFolk.loadAt);
        to.y += 5.f + (sFolk.frames & 2 ? 0.7f : 0.f);
        Zany_Carry(play, link, &to);
        Brawl_Turn(link, Wild_Yaw(&to, &sFolk.hill));
        if (sFolk.frames % 9 == 0)
            Pack_Tone(NA_SE_PL_WALK_CONCRETE, 9);
        if (sFolk.free > 2 * FPS)
        {
            sFolk.antState = ANTS_SEEK;
            Zany_Launch(link, 6.f);
            Pack_Voice(link, VOICE_LINK);
            break;
        }
        if (sFolk.loadAt > 0.f)
            break;
        sFolk.antState = ANTS_UNDER;
        sFolk.under = 2 * FPS;
        Pack_Note(play, "Nom nom nom", 0xffa060ff);
        break;
    case ANTS_UNDER:
        /* Down into the pantry, and out again: too big */
        sFolk.under--;
        to = sFolk.hill;
        to.y -= Wild_Clamp((2 * FPS - sFolk.under) * 3.f, 0.f, 60.f);
        link->actor.world.pos = to;
        link->actor.velocity.y = 0.f;
        LINK_SPEED(link) = 0.f;
        Brawl_BlockInput(input);
        Pack_Hold();
        ChaosBase_SafeFall();
        Wild_Safe(link);
        if (sFolk.under % 8 == 0)
        {
            PlaySound(NA_SE_EN_DODO_J_EAT);
            Pack_Burst(&sFolk.hill, PART_SMOKE, 3, 3.f, 0xa08060c0);
        }
        if (sFolk.under)
            break;
        link->actor.world.pos = sFolk.hill;
        link->actor.world.pos.y += 16.f;
        link->invincibilityTimer = 0;
        Pack_Hurt(play, link, HALF_HEART, 0);
        Zany_Launch(link, 13.f);
        ChaosBase_Fling((s16)Pack_Rand(0x10000), 8.f, 10);
        Pack_Note(play, "Yuck!", 0xc0e060ff);
        Pack_Voice(link, VOICE_FALL);
        PlaySound(SFX_EXPLOSION);
        Pack_Burst(&sFolk.hill, PART_SMOKE, 14, 6.f, 0xa08060c0);
        sFolk.antState = ANTS_SEEK;
        break;
    }
}

static void Folk_DrawAnts(PlayState* play)
{
    MtxF f;
    Vec3f at;
    Vec3f next;
    f32 k;
    s16 side;
    int back;
    int under;

    if (!sFolk.hillOn)
        return;
    K3_Begin(play, 0);
    K3_Frame(&f, &sFolk.hill, 0, 0, 0, 1.f);
    K3_Model(K3M_DIRT_MOUND, &f, 0);
    under = sFolk.antState == ANTS_LINK ? 12 : sFolk.antState == ANTS_LOAD ? 5 : 0;
    side = (s16)(Wild_Yaw(&sFolk.trail[0], &sFolk.trail[TRAIL - 1]) + 0x4000);
    for (int i = 0; i < ANTS; ++i)
    {
        if (i < under)
        {
            /* The bearers */
            at = Folk_TrailAt(sFolk.loadAt);
            if (sFolk.antState == ANTS_LINK)
                at = Pack_Ahead(&at, (s16)(side - 0x4000), (i / 2 - 2.5f) * 8.f, 0.f);
            else
                at = Pack_Ahead(&at, (s16)(i * 0x3333), 7.f, 0.f);
            if (sFolk.antState == ANTS_LINK)
                at = Pack_Ahead(&at, side, i & 1 ? 6.f : -6.f, 0.f);
            back = 1;
        }
        else
        {
            back = i & 1;
            k = (f32)((sFolk.frames * 3 + i * (int)Folk_TrailLong() / ANTS * 2) % (int)Folk_TrailLong()) / Folk_TrailLong();
            if (back)
                k = 1.f - k;
            at = Folk_TrailAt(k);
            next = Pack_Ahead(&at, side, (back ? 7.f : -7.f) + 2.f * Math_SinS((s16)(sFolk.frames * 0x300 + i * 0x1900)), 0.f);
            at = next;
        }
        K3_Frame(&f, &at, 0, (s16)(side - 0x4000 + (back ? 0x8000 : 0) + Math_SinS((s16)(sFolk.frames * 0x1800 + i * 0x3000)) * 0x500), (s16)(Math_SinS((s16)(sFolk.frames * 0x3000 + i * 0x2000)) * 0x300), i < under ? 0.8f : 0.95f);
        K3_Model(K3M_ANT, &f, 0);
    }
}

/*
 * The hooks
 */
static int Folk_CanPick(PlayState* play, int effect)
{
    if (effect == CHAOS_MOVING_DAY || effect == CHAOS_ANT_COLONY || effect == CHAOS_BOXING_KANGAROO)
        return Pack_Standing(GET_PLAYER(play));
    return 1;
}

static void Folk_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_MOVING_DAY:
        sFolk.moversSet = sFolk.haulLink = 0;
        for (int i = 0; i < PATCHES; ++i)
            sFolk.patches[i].state = PATCH_FREE;
        break;
    case CHAOS_BOXING_KANGAROO:
        sFolk.rooOn = 0;
        sFolk.rooState = ROO_HOP;
        break;
    case CHAOS_UNDERFOOT:
        sFolk.catsOn = sFolk.catAttack = 0;
        break;
    case CHAOS_KICK_ME:
        memset(sFolk.kickers, 0, sizeof(sFolk.kickers));
        break;
    case CHAOS_ANT_COLONY:
        sFolk.hillOn = 0;
        sFolk.antState = ANTS_SEEK;
        sFolk.still = 0;
        sFolk.load = -1;
        break;
    }
}

static void Folk_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_MOVING_DAY:
        for (int i = 0; i < MOVERS && sFolk.moversSet; ++i)
            Pack_Burst(&sFolk.movers[i].w.pos, PART_SMOKE, 8, 3.f, 0xffffffb0);
        sFolk.moversSet = sFolk.haulLink = 0;
        break;
    case CHAOS_BOXING_KANGAROO:
        if (sFolk.rooOn)
            Pack_Burst(&sFolk.roo.pos, PART_SMOKE, 12, 4.f, 0xffffffb0);
        sFolk.rooOn = 0;
        break;
    case CHAOS_UNDERFOOT:
        for (int i = 0; i < CATS && sFolk.catsOn; i += 3)
            Pack_Burst(&sFolk.cats[i].pos, PART_SMOKE, 4, 3.f, 0xffffffb0);
        sFolk.catsOn = sFolk.catAttack = 0;
        break;
    case CHAOS_KICK_ME:
        Folk_KickOver(play);
        break;
    case CHAOS_ANT_COLONY:
        if (sFolk.antState == ANTS_UNDER)
        {
            GET_PLAYER(play)->actor.world.pos = sFolk.hill;
            GET_PLAYER(play)->actor.world.pos.y += 16.f;
        }
        sFolk.hillOn = 0;
        sFolk.antState = ANTS_SEEK;
        break;
    default:
        return;
    }
    /* Back where it all belongs, unless the other one still has it */
    if ((effect == CHAOS_MOVING_DAY && Folk_On(CHAOS_ANT_COLONY)) || (effect == CHAOS_ANT_COLONY && Folk_On(CHAOS_MOVING_DAY)))
        return;
    for (int i = 0; i < TAKEN; ++i)
        Taken_Back(play, &sFolk.taken[i]);
}

static void Folk_NewScene(void)
{
    memset(sFolk.taken, 0, sizeof(sFolk.taken));
    memset(sFolk.kickers, 0, sizeof(sFolk.kickers));
    for (int i = 0; i < PATCHES; ++i)
        sFolk.patches[i].state = PATCH_FREE;
    sFolk.moversSet = sFolk.haulLink = sFolk.rooOn = sFolk.catsOn = sFolk.catAttack = sFolk.hillOn = sFolk.chestSet = sFolk.headSet = 0;
    sFolk.rooState = ROO_HOP;
    sFolk.antState = ANTS_SEEK;
    sFolk.load = -1;
}

static void Folk_Update(PlayState* play, Player* link)
{
    sFolk.frames++;
    if (Folk_On(CHAOS_MOVING_DAY))
        Folk_Movers(play, link);
    if (Folk_On(CHAOS_ANT_COLONY))
        Folk_Ants(play, link);
    Taken_Keep(play, sFolk.taken, TAKEN);
    if (Folk_On(CHAOS_BOXING_KANGAROO))
        Folk_Roo(play, link);
    if (Folk_On(CHAOS_UNDERFOOT))
        Folk_Cats(play, link);
    if (Folk_On(CHAOS_KICK_ME))
        Folk_KickMe(play, link);
}

static int Folk_Lying(void)
{
    return sFolk.haulLink > 1 || (Folk_On(CHAOS_ANT_COLONY) && sFolk.antState >= ANTS_LINK);
}

static void Folk_LinkMatrix(Actor* link, PlayState* play)
{
    sFolk.chestSet = 0;
    if (Folk_Lying())
        Loony_Lay(560.f, 2200.f, -0x4000);
}

static void Folk_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    int side;

    side = Loony_Side(limb);
    if (Folk_Lying())
    {
        wave = (s16)(Math_SinS((s16)(sFolk.frames * 0xc00 + side * 0x3000)) * 0x500);
        if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x300, wave);
        else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x600);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0xc00, (s16)(0x4800 + wave * 2));
    }
    if (Folk_On(CHAOS_BOXING_KANGAROO) && sFolk.rooState == ROO_POUCH)
    {
        /* His arms over the edge, his legs folded up in there */
        if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x100, -0x6000);
        else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x7000);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1800, 0x5800);
        else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, side * 0x600, 0x1400);
    }
    if (Folk_On(CHAOS_UNDERFOOT) && sFolk.catAttack && (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER))
        Loony_Rot(rot, 0, -side * 0x800, (s16)(0x2800 + Math_SinS((s16)(sFolk.frames * 0x1900 + side * 0x3000)) * 0x1000));
    if (limb == LIMB_UPPER && Folk_On(CHAOS_KICK_ME))
    {
        K3_LimbFrame(&sFolk.chest, pos, rot);
        sFolk.chestSet = 1;
    }
}

static void Folk_DrawHud(PlayState* play, Gfx** dl)
{
    if (Folk_On(CHAOS_MOVING_DAY))
        Folk_MoversSay(play, dl);
    if (Folk_On(CHAOS_ANT_COLONY) && sFolk.antState == ANTS_LINK)
        Loony_Prompt(dl, 94.f, "Shake them off! " ART_STICK, sFolk.free / (2.f * FPS), 0xffa060ff);
}

static void Folk_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Folk_On(CHAOS_MOVING_DAY))
        Folk_DrawMovers(play);
    if (Folk_On(CHAOS_BOXING_KANGAROO))
        Folk_DrawRoo(play);
    if (Folk_On(CHAOS_UNDERFOOT))
        Folk_DrawCats(play, link);
    if (Folk_On(CHAOS_KICK_ME))
        Folk_DrawKickers(play);
    if (Folk_On(CHAOS_ANT_COLONY))
        Folk_DrawAnts(play);
}

const ChaosPart kLoonyFolk = {
    .canPick    = Folk_CanPick,
    .start      = Folk_Start,
    .end        = Folk_End,
    .update     = Folk_Update,
    .newScene   = Folk_NewScene,
    .linkMatrix = Folk_LinkMatrix,
    .limb       = Folk_Limb,
    .drawHud    = Folk_DrawHud,
    .drawWorld  = Folk_DrawWorld,
};
