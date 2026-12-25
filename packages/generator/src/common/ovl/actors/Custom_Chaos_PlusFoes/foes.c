/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): enemies, pots,
 * grass and bushes.
 *
 * Sizes and poses (Elite Enemy, Shrinking and Growing Enemies, Respectful
 * and Clumsy Enemies) are changed right before the frame is drawn and put
 * back right after (Foes_PreDraw, Foes_PostDraw): the game never sees them,
 * and an enemy's hits land where they always did.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"

#define SFX_VANISH      0x3874          /* NA_SE_EN_PO_DISAPPEAR */
#define SFX_DROP_IN     0x3890          /* NA_SE_EN_FALL_AIM: a Wallmaster, about to drop */
#define MAX_SAVED       32
#define MAX_PROPS       24
#define MAX_KUSA        24
#define MAX_TRIPS       6
#define BOW_TIME        FPS
#define TRIP_TIME       (FPS * 3 / 2)

#define DROP_GREEN      0x00
#define DROP_BLUE       0x01
#define DROP_RED        0x02
#define DROP_HEART      0x03

/* Vanilla EnKusa: its collider, and whether it was cut */
#if defined(GAME_OOT)
# define KUSA_AC_FLAGS(a)   (*((u8*)(a) + 0x150 + 0x11))
# define KUSA_CUT(a)        (((a)->flags & ACTOR_FLAG_GRASS_DESTROYED) != 0)
#else
# define KUSA_AC_FLAGS(a)   (*((u8*)(a) + 0x148 + 0x11))
# define KUSA_CUT(a)        (*((u8*)(a) + 0x197) != 0)
#endif
#define AC_HIT              (1 << 1)

/* Majora's Mask's fields of grass: one actor for all their tufts */
#if defined(GAME_MM)
# include <actors/Obj_Grass/Obj_Grass.h>
# define FIELD_DRIFT        120.f       /* Living Bushes: how far a tuft walks from its patch */
static void Foes_Field(PlayState* play, Player* link, ObjGrass* g);
#endif

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
    Vec3f   scale;
}
FoeSaved;

typedef struct
{
    Actor*  actor;
    s16     id;
    Vec3f   pos;
    u8      seen;
    u8      done;       /* Already blew up (picked up) */
}
FoeProp;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      wait;
}
FoeKusa;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      left;
}
FoeTrip;

static struct
{
    /* Drawing */
    FoeSaved    saved[MAX_SAVED];
    u8          savedCount;
    /* Nothing Personal, Swap Places, Enemy Swap */
    u8          teleportWait;
    u8          swapWait;
    u8          shuffleWait;
    /* Elite Enemy */
    Actor*      elite;
    s16         eliteId;
    u8          eliteMax;       /* Its health before */
    u8          eliteHealth;    /* Its health with three times as much, at most */
    void*       eliteDraw;      /* Its own draw, while it is drawn gold */
    /* Growing Enemies */
    u8          ageWait;
    /* Exploding Pots */
    FoeProp     props[MAX_PROPS];
    u8          propCount;
    /* Grass Bombs, Living Bushes */
    FoeKusa     kusa[MAX_KUSA];
    u8          kusaCount;
    u8          fieldWait;
    /* Respectful Enemies */
    u8          bowLeft;
    /* Clumsy Enemies */
    FoeTrip     trips[MAX_TRIPS];
    u8          tripCount;
    u8          tripWait;
}
sFoes;

/*
 * Helpers
 */
static void Foes_Smoke(const Vec3f* at)
{
    Vec3f pos;
    Vec3f vel;

    for (int i = 0; i < 6; ++i)
    {
        pos = *at;
        pos.x += Pack_RandF(-12.f, 12.f);
        pos.y += Pack_RandF(5.f, 40.f);
        pos.z += Pack_RandF(-12.f, 12.f);
        vel.x = Pack_RandF(-1.f, 1.f);
        vel.y = Pack_RandF(0.5f, 1.5f);
        vel.z = Pack_RandF(-1.f, 1.f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0xc0c0c0c0);
    }
}

static void Foes_MoveTo(Actor* a, const Vec3f* pos)
{
    a->world.pos = *pos;
    a->prevPos = *pos;
}

/* A random enemy on the ground, within range of Link */
static Actor* Foes_Random(PlayState* play, Player* link, f32 range, Actor* not)
{
    Actor* list[16];
    int n;

    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < 16; a = a->next)
    {
        if (a == not || !Pack_LiveEnemy(a) || !a->draw || !(a->bgCheckFlags & BGCHECKFLAG_GROUND))
            continue;
        if (Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > range)
            continue;
        list[n++] = a;
    }
    return n ? list[Pack_Rand(n)] : NULL;
}

/* A spot on the floor near where it should be (NULL: none close) */
static int Foes_FloorNear(PlayState* play, Vec3f* pos, f32 refY)
{
    Vec3f p;
    f32 y;

    p = *pos;
    p.y = refY + 60.f;
    y = Pack_Floor(play, &p);
    if (y < refY - 60.f || y > refY + 40.f)
        return 0;
    pos->y = y;
    return 1;
}

/*
 * Nothing Personal, Swap Places, Enemy Swap
 */
static void Foes_Teleport(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f pos;
    s16 yaw;

    if (sFoes.teleportWait)
    {
        sFoes.teleportWait--;
        return;
    }
    sFoes.teleportWait = 4 * FPS + Pack_Rand(2 * FPS);
    if (!Pack_Standing(link))
        return;
    a = Foes_Random(play, link, 1200.f, NULL);
    if (!a)
        return;
    yaw = link->actor.shape.rot.y + 0x8000;
    pos = link->actor.world.pos;
    pos.x += Math_SinS(yaw) * 60.f;
    pos.z += Math_CosS(yaw) * 60.f;
    if (!Foes_FloorNear(play, &pos, link->actor.world.pos.y))
        return;
    Foes_Smoke(&a->world.pos);
    Foes_MoveTo(a, &pos);
    a->shape.rot.y = a->world.rot.y = Math_Vec3f_Yaw(&pos, &link->actor.world.pos);
    Foes_Smoke(&pos);
    PlaySound(SFX_VANISH);
    pos.y += 70.f;
    Pack_FloatText(&pos, "Nothing personnel, kid", 0xd0a0ffff, 0);
}

static void Foes_SwapPlaces(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f mine;
    Vec3f theirs;

    if (sFoes.swapWait)
    {
        sFoes.swapWait--;
        return;
    }
    sFoes.swapWait = 5 * FPS + Pack_Rand(2 * FPS);
    if (!Pack_Standing(link))
        return;
    a = Foes_Random(play, link, 600.f, NULL);
    if (!a)
        return;
    mine = link->actor.world.pos;
    theirs = a->world.pos;
    Foes_Smoke(&mine);
    Foes_Smoke(&theirs);
    link->actor.world.pos = theirs;
    link->actor.prevPos = theirs;
    Foes_MoveTo(a, &mine);
    PlaySound(SFX_VANISH);
}

static void Foes_Shuffle(PlayState* play, Player* link)
{
    Actor* list[8];
    Vec3f first;
    int n;

    if (sFoes.shuffleWait)
    {
        sFoes.shuffleWait--;
        return;
    }
    sFoes.shuffleWait = 5 * FPS + Pack_Rand(2 * FPS);
    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < 8; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || !(a->bgCheckFlags & BGCHECKFLAG_GROUND))
            continue;
        if (Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1500.f)
            continue;
        list[n++] = a;
    }
    if (n < 2)
        return;
    /* Each takes the place of the next */
    first = list[0]->world.pos;
    for (int i = 0; i < n; ++i)
    {
        Foes_Smoke(&list[i]->world.pos);
        if (i + 1 < n)
            Foes_MoveTo(list[i], &list[i + 1]->world.pos);
        else
            Foes_MoveTo(list[i], &first);
    }
    PlaySound(SFX_VANISH);
}

/*
 * Elite Enemy
 */
static int Foes_EliteOk(PlayState* play)
{
    return sFoes.elite && Plus_EnemyOk(play, sFoes.elite) && sFoes.elite->id == sFoes.eliteId;
}

static void Foes_EliteStart(PlayState* play, Player* link)
{
    Actor* a;
    u16 health;

    sFoes.elite = NULL;
    a = Plus_NearestEnemy(play, &link->actor.world.pos, 800.f, 0);
    if (!a)
        return;
    sFoes.elite = a;
    sFoes.eliteId = a->id;
    sFoes.eliteMax = a->colChkInfo.health ? a->colChkInfo.health : 1;
    health = sFoes.eliteMax * 3;
    if (health > 255)
        health = 255;
    sFoes.eliteHealth = (u8)health;
    a->colChkInfo.health = (u8)health;
    PlaySound(SFX_FOUND);
    Foes_Smoke(&a->world.pos);
}

static void Foes_Elite(PlayState* play)
{
    Vec3f pos;
    Vec3f vel;

    /* Defeated: a reward */
    for (int i = 0; i < gPackEv.kills; ++i)
    {
        if (gPackEv.killed[i] != sFoes.elite)
            continue;
        pos = gPackEv.killPos[i];
        Item_DropCollectible(play, &pos, DROP_RED);
        Item_DropCollectible(play, &pos, DROP_RED);
        Item_DropCollectible(play, &pos, DROP_HEART);
        Pack_Confetti(&pos, 20, 3.f);
        PlaySound(SFX_HEART_PIECE);
        sFoes.elite = NULL;
        return;
    }
    if (!Foes_EliteOk(play))
    {
        sFoes.elite = NULL;
        return;
    }
    if ((gChaosState.ticks & 3) == 0)
    {
        pos = sFoes.elite->world.pos;
        pos.x += Pack_RandF(-30.f, 30.f);
        pos.y += Pack_RandF(10.f, 90.f);
        pos.z += Pack_RandF(-30.f, 30.f);
        vel.x = 0.f;
        vel.y = 0.6f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_STAR, 14, 0xffd040ff);
    }
}

/* Drawn gold, the way the game flashes an enemy it hurts */
static Lights1 sFoesGoldLights = gdSPDefLights1(0x70, 0x50, 0x08, 0xff, 0xd0, 0x40, 0x28, 0x50, 0x28);

static void Foes_EliteDraw(Actor* actor, PlayState* play)
{
    if (!sFoes.eliteDraw)
        return;
    K3_Tint(play, 255, 200, 40, 1500, &sFoesGoldLights);
    ((ActorFunc)sFoes.eliteDraw)(actor, play);
    K3_TintEnd(play);
}

static void Foes_EliteEnd(PlayState* play)
{
    Actor* a;
    s16 health;

    if (!Foes_EliteOk(play))
    {
        sFoes.elite = NULL;
        return;
    }
    /* What it has left, back in its own health */
    a = sFoes.elite;
    health = (a->colChkInfo.health * sFoes.eliteMax + sFoes.eliteHealth - 1) / sFoes.eliteHealth;
    if (health < 1 && a->colChkInfo.health)
        health = 1;
    a->colChkInfo.health = (u8)health;
    sFoes.elite = NULL;
}

/*
 * Boo Rules
 */
static void Foes_Boo(PlayState* play, Player* link)
{
    s16 diff;
    f32 d;
    s16 yaw;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d > 1000.f)
            continue;
        yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
        diff = yaw - link->actor.shape.rot.y;
        if (diff > -0x2aaa && diff < 0x2aaa)
        {
            /* Looked at: it doesn't dare move */
            Plus_Hold(a);
            continue;
        }
        if (d < 45.f)
            continue;
        yaw = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
        a->world.pos.x += Math_SinS(yaw) * 1.5f;
        a->world.pos.z += Math_CosS(yaw) * 1.5f;
    }
}

/*
 * Shrinking and Growing Enemies
 */
static void Foes_Shrink(PlayState* play)
{
    u8* hits;
    Actor* a;
    Vec3f pos;

    for (int i = 0; i < gPackEv.enemyHits; ++i)
    {
        a = gPackEv.hitEnemy[i];
        hits = Plus_ActorByte(a, BYTE_HITS, 1);
        if (!hits)
            continue;
        if (*hits < 250)
            (*hits)++;
        if (*hits == 5 && a->colChkInfo.health)
        {
            /* Small enough to pop */
            Plus_Defeat(play, a, ARROW_PLAIN);
            pos = a->focus.pos;
            Pack_Confetti(&pos, 10, 2.f);
            PlaySound(SFX_POP);
        }
    }
}

static f32 Foes_ShrinkScale(Actor* a)
{
    u8* hits;
    f32 s;

    hits = Plus_ActorByte(a, BYTE_HITS, 0);
    s = 1.f;
    if (hits)
    {
        for (int i = 0; i < *hits && i < 5; ++i)
            s *= 0.8f;
    }
    return s;
}

static void Foes_Grow(PlayState* play)
{
    u8* age;

    if (sFoes.ageWait)
    {
        sFoes.ageWait--;
        return;
    }
    sFoes.ageWait = FPS;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a))
            continue;
        age = Plus_ActorByte(a, BYTE_AGE, 1);
        if (age && *age < 40)
            (*age)++;
    }
}

/*
 * Enemy Pinata
 */
static void Foes_Pinata(PlayState* play)
{
    static const u8 kDrops[] = { DROP_GREEN, DROP_GREEN, DROP_BLUE, DROP_RED, DROP_HEART };
    Vec3f pos;

    for (int i = 0; i < gPackEv.kills; ++i)
    {
        pos = gPackEv.killPos[i];
        for (int j = 0, n = 3 + Pack_Rand(3); j < n; ++j)
            Item_DropCollectible(play, &pos, kDrops[Pack_Rand(ARRAY_COUNT(kDrops))]);
        Pack_Confetti(&pos, 16, 3.f);
        PlaySound(SFX_FIVE);
    }
}

/*
 * Exploding Pots: pots and crates that break or are picked up
 */
static int Foes_IsProp(Actor* a)
{
    return a->id == ACTOR_OBJ_TSUBO || a->id == ACTOR_OBJ_KIBAKO || a->id == ACTOR_OBJ_KIBAKO2;
}

static void Foes_Pots(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_BG, ACTORCAT_ITEMACTION };
    FoeProp* p;
    int found;
    int n;

    if (gPackEv.room)
    {
        /* A new room: what was left behind is unloaded, not broken */
        sFoes.propCount = 0;
    }
    for (int i = 0; i < sFoes.propCount; ++i)
        sFoes.props[i].seen = 0;

    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        for (Actor* a = play->actorCtx.actors[kCats[c]].first; a; a = a->next)
        {
            if (!a->update || !Foes_IsProp(a))
                continue;
            found = 0;
            for (int i = 0; i < sFoes.propCount; ++i)
            {
                p = &sFoes.props[i];
                if (p->actor == a && p->id == a->id)
                {
                    found = 1;
                    p->seen = 1;
                    p->pos = a->world.pos;
                    if (!p->done && a->parent == &link->actor)
                    {
                        /* Picked up: it blows up in his hands */
                        p->done = 1;
                        Pack_Explode(play, &link->actor.world.pos);
                    }
                    break;
                }
            }
            if (found || sFoes.propCount >= MAX_PROPS)
                continue;
            if (Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1500.f)
                continue;
            p = &sFoes.props[sFoes.propCount++];
            p->actor = a;
            p->id = a->id;
            p->pos = a->world.pos;
            p->seen = 1;
            p->done = (a->parent != NULL);
        }
    }

    /* Gone: broken */
    n = 0;
    for (int i = 0; i < sFoes.propCount; ++i)
    {
        p = &sFoes.props[i];
        if (!p->seen)
        {
            if (!p->done && Math_Vec3f_DistXYZ(&p->pos, &link->actor.world.pos) < 1200.f)
                Pack_Explode(play, &p->pos);
            continue;
        }
        sFoes.props[n++] = *p;
    }
    sFoes.propCount = n;
}

/*
 * Grass Bombs and Living Bushes
 */
static int Foes_InCat(PlayState* play, int cat, Actor* actor)
{
    for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
    {
        if (a == actor)
            return a->update != NULL;
    }
    return 0;
}

static FoeKusa* Foes_Kusa(Actor* a)
{
    FoeKusa* k;

    for (int i = 0; i < sFoes.kusaCount; ++i)
    {
        k = &sFoes.kusa[i];
        if (k->actor == a && k->id == a->id)
            return k;
    }
    if (sFoes.kusaCount >= MAX_KUSA)
        return NULL;
    k = &sFoes.kusa[sFoes.kusaCount++];
    k->actor = a;
    k->id = a->id;
    k->wait = 0;
    return k;
}

static void Foes_Grass(PlayState* play, Player* link)
{
    FoeKusa* k;
    Actor* bomb;
    Vec3f pos;
    f32 d;
    s16 yaw;
    int bombs;
    int n;

    /* Forget the ones that are gone */
    n = 0;
    for (int i = 0; i < sFoes.kusaCount; ++i)
    {
        k = &sFoes.kusa[i];
        if (!Foes_InCat(play, ACTORCAT_PROP, k->actor) || k->actor->id != k->id)
            continue;
        if (k->wait)
            k->wait--;
        sFoes.kusa[n++] = *k;
    }
    sFoes.kusaCount = n;

    bombs = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->id == ACTOR_EN_BOM)
            bombs++;
    }

    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_KUSA || !a->update)
            continue;
        d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d > 800.f)
            continue;

        if (Pack_Running(CHAOS_GRASS_BOMBS) && (KUSA_AC_FLAGS(a) & AC_HIT) && bombs < 3)
        {
            k = Foes_Kusa(a);
            if (k && !k->wait)
            {
                k->wait = 2 * FPS;
                bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, a->world.pos.x, a->world.pos.y, a->world.pos.z, 0, 0, 0, 0);
                if (bomb)
                {
                    BOMB_TIMER(bomb) = 40;
                    bombs++;
                }
            }
        }

        if (Pack_Running(CHAOS_LIVING_BUSHES) && !KUSA_CUT(a) && a->parent == NULL && d > 45.f && d < 600.f)
        {
            /* A little shuffle toward him, along the floor */
            yaw = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
            pos = a->world.pos;
            pos.x += Math_SinS(yaw) * 0.7f;
            pos.z += Math_CosS(yaw) * 0.7f;
            if (Foes_FloorNear(play, &pos, a->world.pos.y))
                a->world.pos = pos;
        }
    }
#if defined(GAME_MM)
    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id == ACTOR_OBJ_GRASS && a->update)
            Foes_Field(play, link, (ObjGrass*)a);
    }
#endif
}

#if defined(GAME_MM)
/* The same in a field of grass: a tuft cut sets off a bomb, and the tufts
 * shuffle toward Link (never far from their patch) */
static void Foes_Field(PlayState* play, Player* link, ObjGrass* g)
{
    ObjGrassGroup* group;
    ObjGrassElement* e;
    Actor* bomb;
    Actor* a;
    s16 yaw;
    int bombs;

    if (sFoes.fieldWait)
        sFoes.fieldWait--;
    if (Pack_Running(CHAOS_GRASS_BOMBS) && !sFoes.fieldWait)
    {
        bombs = 0;
        for (a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
        {
            if (a->id == ACTOR_EN_BOM)
                bombs++;
        }
        for (int i = 0; i < OBJ_GRASS_NEAREST_ELEM_MAX && bombs < 3; ++i)
        {
            e = g->grassElemColliders[i].entity;
            if (!e || !(g->grassElemColliders[i].collider.base.acFlags & AC_HIT))
                continue;
            bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, e->pos.x, e->pos.y, e->pos.z, 0, 0, 0, 0);
            if (bomb)
            {
                BOMB_TIMER(bomb) = 40;
                bombs++;
                sFoes.fieldWait = FPS / 2;
            }
        }
    }
    if (Pack_Running(CHAOS_LIVING_BUSHES))
    {
        for (int i = 0; i < g->activeGrassGroups && i < ARRAY_COUNT(g->grassGroups); ++i)
        {
            group = &g->grassGroups[i];
            if (Math_Vec3f_DistXZ(&group->homePos, &link->actor.world.pos) > 700.f)
                continue;
            for (int j = 0; j < group->count && j < OBJ_GRASS_GROUP_ELEM_COUNT_MAX; ++j)
            {
                e = &group->elements[j];
                if (e->flags & OBJ_GRASS_ELEM_REMOVED)
                    continue;
                if (Math_Vec3f_DistXZ(&e->pos, &link->actor.world.pos) < 45.f)
                    continue;
                yaw = Math_Vec3f_Yaw(&e->pos, &link->actor.world.pos);
                e->pos.x += Math_SinS(yaw) * 0.5f;
                e->pos.z += Math_CosS(yaw) * 0.5f;
                if (Math_Vec3f_DistXZ(&e->pos, &group->homePos) > FIELD_DRIFT)
                {
                    e->pos.x -= Math_SinS(yaw) * 0.5f;
                    e->pos.z -= Math_CosS(yaw) * 0.5f;
                }
            }
        }
    }
}
#endif

/*
 * Drop In
 */
static int Foes_DropIn(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 angle;
    int n;

    n = 0;
    angle = (s16)Pack_Rand(0x10000);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 600.f)
            continue;
        /* What stands still on the ground (Deku Babas...) stays put */
        if ((a->bgCheckFlags & BGCHECKFLAG_GROUND) && a->gravity >= 0.f)
            continue;
        Foes_Smoke(&a->world.pos);
        pos = link->actor.world.pos;
        pos.x += Math_SinS(angle) * Pack_RandF(90.f, 150.f);
        pos.z += Math_CosS(angle) * Pack_RandF(90.f, 150.f);
        pos.y += 300.f;
        Foes_MoveTo(a, &pos);
        a->velocity.y = 0.f;
        angle += 0x10000 / 6;
        n++;
    }
    if (n)
        PlaySound(SFX_DROP_IN);
    return 1;
}

/*
 * Clumsy Enemies
 */
static FoeTrip* Foes_Trip(Actor* a)
{
    for (int i = 0; i < sFoes.tripCount; ++i)
    {
        if (sFoes.trips[i].actor == a && sFoes.trips[i].id == a->id)
            return &sFoes.trips[i];
    }
    return NULL;
}

static void Foes_Clumsy(PlayState* play, Player* link)
{
    FoeTrip* t;
    Actor* a;
    int n;

    n = 0;
    for (int i = 0; i < sFoes.tripCount; ++i)
    {
        t = &sFoes.trips[i];
        if (!t->left || !Plus_EnemyOk(play, t->actor) || t->actor->id != t->id)
            continue;
        t->left--;
        sFoes.trips[n++] = *t;
    }
    sFoes.tripCount = n;

    if (sFoes.tripWait)
    {
        sFoes.tripWait--;
        return;
    }
    sFoes.tripWait = 4 * FPS + Pack_Rand(3 * FPS);
    a = Foes_Random(play, link, 900.f, NULL);
    if (!a || Foes_Trip(a) || sFoes.tripCount >= MAX_TRIPS)
        return;
    t = &sFoes.trips[sFoes.tripCount++];
    t->actor = a;
    t->id = a->id;
    t->left = TRIP_TIME;
    Plus_Stun(a, TRIP_TIME, COLOR_NONE, 0);
    Actor_PlaySfx(a, SFX_THUD);
    Foes_Smoke(&a->world.pos);
}

static void Foes_Update(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;

    if (Pack_Running(CHAOS_NOTHING_PERSONAL))
        Foes_Teleport(play, link);
    if (Pack_Running(CHAOS_SWAP_PLACES))
        Foes_SwapPlaces(play, link);
    if (Pack_Running(CHAOS_ENEMY_SWAP))
        Foes_Shuffle(play, link);
    if (Pack_Running(CHAOS_ELITE_ENEMY) && sFoes.elite)
        Foes_Elite(play);
    if (Pack_Running(CHAOS_HEALTH_BARS))
    {
        u8* most;
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a))
                continue;
            most = Plus_ActorByte(a, BYTE_MAX_HEALTH, 1);
            if (most && a->colChkInfo.health > *most)
                *most = a->colChkInfo.health;
        }
    }
    if (Pack_Running(CHAOS_BOO_RULES))
        Foes_Boo(play, link);
    if (Pack_Running(CHAOS_SHRINKING_ENEMIES))
        Foes_Shrink(play);
    if (Pack_Running(CHAOS_GROWING_ENEMIES))
        Foes_Grow(play);
    if (Pack_Running(CHAOS_ENEMY_PINATA))
        Foes_Pinata(play);
    if (Pack_Running(CHAOS_EXPLODING_POTS))
        Foes_Pots(play, link);
    if (Pack_Running(CHAOS_GRASS_BOMBS) || Pack_Running(CHAOS_LIVING_BUSHES))
        Foes_Grass(play, link);
    if (Pack_Running(CHAOS_RESPECTFUL_ENEMIES))
    {
        if (gPackEv.swung)
            sFoes.bowLeft = BOW_TIME;
        else if (sFoes.bowLeft)
            sFoes.bowLeft--;
    }
    if (Pack_Running(CHAOS_CLUMSY_ENEMIES))
        Foes_Clumsy(play, link);
}

/*
 * Drawing
 */
static FoeSaved* Foes_Save(Actor* a)
{
    FoeSaved* s;

    for (int i = 0; i < sFoes.savedCount; ++i)
    {
        if (sFoes.saved[i].actor == a)
            return &sFoes.saved[i];
    }
    if (sFoes.savedCount >= MAX_SAVED)
        return NULL;
    s = &sFoes.saved[sFoes.savedCount++];
    s->actor = a;
    s->pos = a->world.pos;
    s->rot = a->shape.rot;
    s->scale = a->scale;
    return s;
}

static void Foes_Scale(Actor* a, f32 s)
{
    a->scale.x *= s;
    a->scale.y *= s;
    a->scale.z *= s;
}

static void Foes_PreDraw(PlayState* play)
{
    FoeTrip* t;
    u8* age;
    f32 s;
    s16 bow;
    int any;

    sFoes.savedCount = 0;
    any = Pack_Running(CHAOS_ELITE_ENEMY) || Pack_Running(CHAOS_SHRINKING_ENEMIES) || Pack_Running(CHAOS_GROWING_ENEMIES)
        || (Pack_Running(CHAOS_RESPECTFUL_ENEMIES) && sFoes.bowLeft) || (Pack_Running(CHAOS_CLUMSY_ENEMIES) && sFoes.tripCount);
    if (!any)
        return;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update || !a->draw)
            continue;
        if (!Foes_Save(a))
            break;
        if (Pack_Running(CHAOS_ELITE_ENEMY) && a == sFoes.elite)
        {
            Foes_Scale(a, 2.f);
            sFoes.eliteDraw = a->draw;
            a->draw = (void*)Foes_EliteDraw;
        }
        if (Pack_Running(CHAOS_SHRINKING_ENEMIES))
            Foes_Scale(a, Foes_ShrinkScale(a));
        if (Pack_Running(CHAOS_GROWING_ENEMIES))
        {
            age = Plus_ActorByte(a, BYTE_AGE, 0);
            if (age)
                Foes_Scale(a, 1.f + *age / 20.f);
        }
        if (Pack_Running(CHAOS_RESPECTFUL_ENEMIES) && sFoes.bowLeft)
        {
            /* Down, held, and back up */
            s = (f32)(BOW_TIME - sFoes.bowLeft) / BOW_TIME;
            bow = (s16)(Math_SinS((s16)(s * 0x8000)) * 0x2800);
            a->shape.rot.x += bow;
        }
        if (Pack_Running(CHAOS_CLUMSY_ENEMIES))
        {
            t = Foes_Trip(a);
            if (t)
            {
                /* Flat on its face, then back up at the end */
                s = (t->left > 10) ? 1.f : t->left / 10.f;
                if (TRIP_TIME - t->left < 6)
                    s = (TRIP_TIME - t->left) / 6.f;
                a->shape.rot.x += (s16)(0x4000 * s);
            }
        }
    }
}

static void Foes_PostDraw(PlayState* play)
{
    FoeSaved* s;

    if (sFoes.eliteDraw)
    {
        if (sFoes.elite && sFoes.elite->draw == (void*)Foes_EliteDraw)
            sFoes.elite->draw = sFoes.eliteDraw;
        sFoes.eliteDraw = NULL;
    }

    for (int i = sFoes.savedCount - 1; i >= 0; --i)
    {
        s = &sFoes.saved[i];
        s->actor->world.pos = s->pos;
        s->actor->shape.rot = s->rot;
        s->actor->scale = s->scale;
    }
    sFoes.savedCount = 0;
}


static f32 Foes_Share(int health, int most)
{
    return (most < 1 || health >= most) ? 1.f : (f32)health / most;
}

static void Foes_DrawHud(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    u8* most;
    f32 x;
    f32 y;
    f32 w;
    f32 k;
    int shown;

    if (Pack_Running(CHAOS_HEALTH_BARS))
    {
        shown = 0;
        for (Actor* a = Pack_Enemies(play); a && shown < 12; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || !a->draw || !a->colChkInfo.health)
                continue;
            pos = a->focus.pos;
            pos.y += 25.f;
            if (!Pack_Project(play, &pos, &x, &y, &w) || w > 1500.f)
                continue;
            /* Green, then yellow, then red; wider up close */
            most = Plus_ActorByte(a, BYTE_MAX_HEALTH, 0);
            k = Foes_Share(a->colChkInfo.health, most ? *most : a->colChkInfo.health);
            w = 5200.f / w;
            w = w < 13.f ? 13.f : w > 26.f ? 26.f : w;
            Art_Bar(dl, x - w, y - 4, x + w, y + 3, k, k > 0.6f ? 0x48e050ff : k > 0.3f ? 0xffd030ff : 0xff4030ff);
            shown++;
        }
    }

    if (Pack_Running(CHAOS_ELITE_ENEMY) && Foes_EliteOk(play))
    {
        k = Foes_Share(sFoes.elite->colChkInfo.health, sFoes.eliteHealth);
        Art_Center(dl, 138, "ELITE ENEMY", 0xffd850ff, 18.f, ART_TITLE);
        Art_Panel(dl, 62, 158, 258, 172, 0x584010ff, 0x281800ff, 0xffd860ff);
        Art_Bar(dl, 66, 161, 254, 169, k, 0xe83828ff);
        for (int i = -1; i <= 1; i += 2)
            Art_Badge(dl, ART_SKULL, 160 + i * 101, 164, 11, 0xffe080ff);
    }
}

/*
 * The hooks
 */
static int Foes_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_NOTHING_PERSONAL:
    case CHAOS_SWAP_PLACES:
    case CHAOS_HEALTH_BARS:
    case CHAOS_BOO_RULES:
    case CHAOS_SHRINKING_ENEMIES:
    case CHAOS_GROWING_ENEMIES:
    case CHAOS_ENEMY_PINATA:
    case CHAOS_RESPECTFUL_ENEMIES:
    case CHAOS_CLUMSY_ENEMIES:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_ELITE_ENEMY:
        return link && Plus_NearestEnemy(play, &link->actor.world.pos, 800.f, 0) != NULL;
    case CHAOS_ENEMY_SWAP:
        return Pack_EnemyCount(play) > 1;
    case CHAOS_DROP_IN:
        return link && Plus_NearestEnemy(play, &link->actor.world.pos, 600.f, 0) != NULL;
    case CHAOS_GRASS_BOMBS:
    case CHAOS_LIVING_BUSHES:
#if defined(GAME_MM)
        if (Plus_FindActor(play, ACTORCAT_PROP, ACTOR_OBJ_GRASS))
            return 1;
#endif
        return Plus_FindActor(play, ACTORCAT_PROP, ACTOR_EN_KUSA) != NULL;
    case CHAOS_EXPLODING_POTS:
        return Plus_FindActor(play, ACTORCAT_PROP, ACTOR_OBJ_TSUBO) || Plus_FindActor(play, ACTORCAT_PROP, ACTOR_OBJ_KIBAKO)
            || Plus_FindActor(play, ACTORCAT_BG, ACTOR_OBJ_KIBAKO2) || Plus_FindActor(play, ACTORCAT_PROP, ACTOR_OBJ_KIBAKO2);
    }
    return 1;
}

static void Foes_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_NOTHING_PERSONAL:
        sFoes.teleportWait = 2 * FPS;
        break;
    case CHAOS_SWAP_PLACES:
        sFoes.swapWait = 2 * FPS;
        break;
    case CHAOS_ENEMY_SWAP:
        sFoes.shuffleWait = 2 * FPS;
        break;
    case CHAOS_ELITE_ENEMY:
        if (link)
            Foes_EliteStart(play, link);
        break;
    case CHAOS_GROWING_ENEMIES:
        sFoes.ageWait = FPS;
        break;
    case CHAOS_EXPLODING_POTS:
        sFoes.propCount = 0;
        break;
    case CHAOS_GRASS_BOMBS:
    case CHAOS_LIVING_BUSHES:
        sFoes.kusaCount = 0;
        break;
    case CHAOS_RESPECTFUL_ENEMIES:
        sFoes.bowLeft = 0;
        break;
    case CHAOS_CLUMSY_ENEMIES:
        sFoes.tripCount = 0;
        sFoes.tripWait = FPS;
        break;
    }
}

static void Foes_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ELITE_ENEMY:
        Foes_EliteEnd(play);
        break;
    case CHAOS_RESPECTFUL_ENEMIES:
        sFoes.bowLeft = 0;
        break;
    case CHAOS_CLUMSY_ENEMIES:
        sFoes.tripCount = 0;
        break;
    }
}

static int Foes_Fire(PlayState* play, Player* link, int effect)
{
    if (effect == CHAOS_DROP_IN)
        return Foes_DropIn(play, link);
    return -1;
}

static void Foes_NewScene(void)
{
    sFoes.savedCount = 0;
    sFoes.elite = NULL;
    sFoes.propCount = 0;
    sFoes.kusaCount = 0;
    sFoes.tripCount = 0;
    sFoes.bowLeft = 0;
}

const ChaosPart kPlusFoes = {
    .canPick  = Foes_CanPick,
    .start    = Foes_Start,
    .fire     = Foes_Fire,
    .end      = Foes_End,
    .update   = Foes_Update,
    .newScene = Foes_NewScene,
    .preDraw  = Foes_PreDraw,
    .postDraw = Foes_PostDraw,
    .drawHud  = Foes_DrawHud,
};
