/*
 * Fork: Chaos Mode's "Dare" packs (see dare_local.h): enemies and
 * people. Hydra, Bullet Hell, Pickpockets, Price Surge, Panic Mode, Trash
 * Talk, Tiny Army, Floating Enemies, Magnetic Enemies, Lovestruck, Giant
 * NPCs and Wrong Lines.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Dare/dare_local.h"
#include <combo/common/actors/En_GirlA.h>

#define MAX_COPIES      16              /* Copies that don't split again */
#define MAX_ORBS        40
#define ORB_SPEED       3.5f
#define ORB_LIFE        90
#define ORB_EVERY       (3 * FPS)
#define MAX_THIEVES     4
#define FLEE_TIME       (3 * FPS)
#define MAX_SHOPS       8
#define SURGE_EVERY     (3 * FPS)
#define MAX_PEOPLE      16
#define MAX_FLOATERS    12
#define ARMY_SIZE       10
#define MSG_MAX         200

/* The text box: its text, decoded */
#if defined(GAME_OOT)
# define MSG_BUF(m)         ((m)->msgBufDecoded)
# define MSG_LEN(m)         ((m)->decodedTextLen)
#else
# define MSG_BUF(m)         ((u8*)(m)->decodedBuffer.schar)
# define MSG_LEN(m)         ((m)->unk_11ff0)
#endif

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u8      life;
}
MobOrb;

typedef struct
{
    Actor*  actor;
    s16     id;
    s16     amount;
    s16     health;
    u8      flee;
    u8      sinceHit;
}
MobThief;

typedef struct
{
    Actor*  actor;
    s16     price;
    u8      factor;     /* Halves: 1 is half the price, 6 three times */
}
MobShop;

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
    Vec3f   scale;
}
MobSaved;

typedef struct
{
    Actor*  actor;
    s16     id;
}
MobFloater;

static const char* const kTaunts[] = {
    "Is that all?",
    "My grandma hits harder.",
    "Nice tunic, nerd.",
    "You call that a sword?",
    "Skill issue.",
    "Come at me, bro!",
    "Your fairy is annoying.",
    "Bring friends next time.",
    "Ha! Missed me!",
    "Is that a butter knife?",
    "Get good, kid.",
    "I've seen Deku Scrubs do better.",
};

/* Wrong Lines: what people say instead */
static const char* const kLines[] = {
    "Hey! Listen!",
    "You've met with a terrible fate, haven't you?",
    "Dodongo dislikes smoke.",
    "Believe in your strengths... Believe...",
    "Hoo hoo! Do you want to hear what I said again?",
    "Tingle, Tingle! Kooloo-Limpah!",
    "Dawn of the first day. 72 hours remain.",
    "Is that so? Hmmm...",
    "Go away! Ya don't have to come back!",
    "I'm not Kafei! Never heard of him!",
    "You're no Kokiri!",
    "Hey! You're the boy with the fairy!",
    "What did you just say? A fairy?!",
    "Hee hee hee! Welcome, young one!",
};

static struct
{
    /* Hydra and Tiny Army: copies that don't split */
    Actor*      copies[MAX_COPIES];
    u8          copyNext;
    /* Bullet Hell */
    MobOrb      orbs[MAX_ORBS];
    u8          orbWait;
    u8          orbHurt;
    /* Pickpockets */
    MobThief    thieves[MAX_THIEVES];
    /* Price Surge */
    MobShop     shops[MAX_SHOPS];
    u8          shopCount;
    u8          surgeWait;
    /* Panic Mode and Giant NPCs: what is changed for the drawing */
    MobSaved    saved[MAX_PEOPLE];
    u8          savedCount;
    /* Floating Enemies */
    MobFloater  floaters[MAX_FLOATERS];
    u8          floaterCount;
    /* Lovestruck */
    u8          angry;
    /* Wrong Lines */
    s16         wrongDone;
    s16         wrongChar;
    u8          wrongLine;
}
sMobs;

static void Mobs_Copy(Actor* a)
{
    sMobs.copies[sMobs.copyNext] = a;
    sMobs.copyNext = (sMobs.copyNext + 1) % MAX_COPIES;
}

static int Mobs_IsCopy(Actor* a)
{
    for (int i = 0; i < MAX_COPIES; ++i)
    {
        if (sMobs.copies[i] == a)
            return 1;
    }
    return 0;
}

static void Mobs_Puff(const Vec3f* at)
{
    Vec3f pos;
    Vec3f vel = { 0.f, 1.f, 0.f };

    pos = *at;
    pos.y += 20.f;
    for (int i = 0; i < 4; ++i)
    {
        vel.x = Pack_RandF(-2.f, 2.f);
        vel.z = Pack_RandF(-2.f, 2.f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0xe0e0e0c0);
    }
}

/* A spot on the ground near `at` (or `at` itself if there is no ground there) */
static void Mobs_Ground(PlayState* play, Vec3f* pos, f32 refY)
{
    Vec3f p;
    f32 y;

    p = *pos;
    p.y = refY + 60.f;
    y = Pack_Floor(play, &p);
    if (y > refY - 150.f && y < refY + 60.f)
        pos->y = y;
    else
        pos->y = refY;
}

/* Moves an actor along the ground, if there is ground there */
static void Mobs_Step(PlayState* play, Actor* a, s16 yaw, f32 step)
{
    Vec3f p;
    f32 y;

    p = a->world.pos;
    p.x += step * Math_SinS(yaw);
    p.z += step * Math_CosS(yaw);
    p.y += 40.f;
    y = Pack_Floor(play, &p);
    if (y < a->world.pos.y - 60.f || y > a->world.pos.y + 40.f)
        return;
    a->world.pos.x = p.x;
    a->world.pos.z = p.z;
}

/*
 * Hydra
 */
static void Mobs_Hydra(PlayState* play, Player* link)
{
    Actor* dead;
    Actor* copy;
    Vec3f pos;
    s16 side;

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        dead = gPackEv.killed[i];
        if (!dead || !Dare_CanClone(dead->id) || Mobs_IsCopy(dead))
            continue;
        side = Math_Vec3f_Yaw(&link->actor.world.pos, &gPackEv.killPos[i]) + 0x4000;
        for (int k = -1; k <= 1; k += 2)
        {
            pos = gPackEv.killPos[i];
            pos.x += k * 35.f * Math_SinS(side);
            pos.z += k * 35.f * Math_CosS(side);
            Mobs_Ground(play, &pos, gPackEv.killPos[i].y);
            copy = Dare_Clone(play, dead->id, dead->params, &pos, 0.6f);
            if (copy)
            {
                Mobs_Copy(copy);
                Mobs_Puff(&pos);
            }
        }
        PlaySound(SFX_FOUND);
    }
}

/*
 * Bullet Hell
 */
static void Mobs_Shoot(Actor* a)
{
    MobOrb* o;
    int fired;
    s16 yaw;

    fired = 0;
    for (int i = 0; i < MAX_ORBS && fired < 8; ++i)
    {
        o = &sMobs.orbs[i];
        if (o->life)
            continue;
        yaw = (s16)(fired * 0x2000 + (a->shape.rot.y & 0x1fff));
        o->pos = a->focus.pos;
        o->vel.x = ORB_SPEED * Math_SinS(yaw);
        o->vel.y = 0.f;
        o->vel.z = ORB_SPEED * Math_CosS(yaw);
        o->life = ORB_LIFE;
        fired++;
    }
}

static void Mobs_BulletHell(PlayState* play, Player* link)
{
    MobOrb* o;
    Vec3f body;
    int shooters;

    if (sMobs.orbHurt)
        sMobs.orbHurt--;
    body = link->actor.world.pos;
    body.y += 25.f;
    for (int i = 0; i < MAX_ORBS; ++i)
    {
        o = &sMobs.orbs[i];
        if (!o->life)
            continue;
        o->life--;
        o->pos.x += o->vel.x;
        o->pos.z += o->vel.z;
        if (gChaosState.ctrl && !sMobs.orbHurt && Math_Vec3f_DistXYZ(&o->pos, &body) < 22.f)
        {
            o->life = 0;
            sMobs.orbHurt = FPS / 2;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
        }
    }
    if (!gChaosState.ctrl || !Pack_Running(CHAOS_BULLET_HELL))
        return;
    if (++sMobs.orbWait < ORB_EVERY)
        return;
    sMobs.orbWait = 0;
    shooters = 0;
    for (Actor* a = Pack_Enemies(play); a && shooters < 3; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 700.f)
            continue;
        Mobs_Shoot(a);
        shooters++;
    }
    if (shooters)
        PlaySound(NA_SE_EN_NUTS_THROW);
}

/* The bullets, in the world: a hot core in a glowing shell */
static void Mobs_WorldOrbs(PlayState* play)
{
    MobOrb* o;
    f32 k;

    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < MAX_ORBS; ++i)
    {
        o = &sMobs.orbs[i];
        if (!o->life)
            continue;
        k = 1.f + 0.15f * Math_SinS((s16)(gChaosState.ticks * 0x2000 + i * 0x1000));
        if (o->life < 8)
            k *= o->life / 8.f;
        K3_Halo(&o->pos, 40.f * k, 0xff1088c0);
        K3_Halo(&o->pos, 24.f * k, 0xff60d0e0);
        K3_At(K3_BALL, &o->pos, 7.f * k, 0xfff0ffff);
    }
}

/*
 * Pickpockets
 */
static MobThief* Mobs_Thief(Actor* a)
{
    for (int i = 0; i < MAX_THIEVES; ++i)
    {
        if (sMobs.thieves[i].actor == a)
            return &sMobs.thieves[i];
    }
    return NULL;
}

static void Mobs_Pickpockets(PlayState* play, Player* link)
{
    MobThief* t;
    Actor* a;
    Vec3f pos;
    char buf[8];
    s16 rupees;
    int give;

    for (int i = 0; i < MAX_THIEVES; ++i)
    {
        t = &sMobs.thieves[i];
        if (!t->actor)
            continue;
        a = t->actor;
        give = 0;
        if (!Dare_EnemyOk(play, a) || a->id != t->id)
            give = t->sinceHit < FPS;
        else if (a->colChkInfo.health == 0)
            give = 1;
        else
        {
            if (a->colChkInfo.health < t->health)
                t->sinceHit = 0;
            else if (t->sinceHit < 255)
                t->sinceHit++;
            t->health = a->colChkInfo.health;
            if (t->flee)
            {
                t->flee--;
                Mobs_Step(play, a, Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos), 4.f);
                a->shape.rot.y = a->world.rot.y = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
            }
            continue;
        }
        if (give)
        {
            Pack_AddRupees(t->amount);
            PlaySound(SFX_RUPEE_COUNT);
            Dare_Copy(buf, "+");
            Dare_Number(buf + 1, t->amount);
            pos = link->actor.world.pos;
            pos.y += 60.f;
            Pack_FloatText(&pos, buf, 0x60ff60ff, 1);
        }
        t->actor = NULL;
    }
    if (!gChaosState.ctrl || !gPackEv.hit || !Pack_Running(CHAOS_PICKPOCKETS))
        return;
    rupees = gSave.info.playerData.rupees;
    a = Dare_NearestEnemy(play, &link->actor.world.pos, 160.f);
    if (!a || rupees <= 0 || Mobs_Thief(a))
        return;
    t = Mobs_Thief(NULL);
    if (!t)
        return;
    t->actor = a;
    t->id = a->id;
    t->amount = 10 + Pack_Rand(21);
    if (t->amount > rupees)
        t->amount = rupees;
    t->health = a->colChkInfo.health;
    t->flee = FLEE_TIME;
    t->sinceHit = 255;
    Pack_AddRupees(-t->amount);
    PlaySound(SFX_LAUGH);
    Dare_Copy(buf, "-");
    Dare_Number(buf + 1, t->amount);
    pos = link->actor.world.pos;
    pos.y += 60.f;
    Pack_FloatText(&pos, buf, 0xffd040ff, 1);
}

static void Mobs_DrawThieves(PlayState* play, Gfx** dl)
{
    MobThief* t;
    Vec3f pos;
    char buf[8];
    f32 x;
    f32 y;
    f32 w;
    f32 half;

    for (int i = 0; i < MAX_THIEVES; ++i)
    {
        t = &sMobs.thieves[i];
        if (!t->actor || !Dare_EnemyOk(play, t->actor))
            continue;
        pos = t->actor->focus.pos;
        pos.y += 25.f;
        if (!Pack_Project(play, &pos, &x, &y, &w))
            continue;
        /* What it has of his: a rupee and how many */
        Dare_Number(buf, t->amount);
        half = Art_TextWidth(buf, 15.f) * 0.5f + 8.f;
        y += 2.f * Math_SinS((s16)(gChaosState.ticks * 0x1000));
        Art_Panel(dl, x - half - 4, y - 18, x + half + 4, y, 0x203828e0, 0x0c1810e0, 0x60ff90c0);
        Art_Badge(dl, ART_RUPEE, x - half + 5, y - 9, 8, 0x40e070ff);
        Art_Text(dl, x - half + 14, y - 17, buf, 0xffffffff, 15.f, ART_SHADOW);
    }
}

/*
 * Price Surge
 */
static void Mobs_Surge(PlayState* play)
{
    Actor_EnGirlA* g;
    MobShop* s;
    int i;
    int price;

    if (sMobs.surgeWait)
    {
        sMobs.surgeWait--;
        return;
    }
    sMobs.surgeWait = SURGE_EVERY;
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_GIRLA || !a->update)
                continue;
            g = (Actor_EnGirlA*)a;
            for (i = 0; i < sMobs.shopCount; ++i)
            {
                if (sMobs.shops[i].actor == a)
                    break;
            }
            if (i == sMobs.shopCount)
            {
                if (sMobs.shopCount >= MAX_SHOPS || g->price <= 0)
                    continue;
                sMobs.shops[i].actor = a;
                sMobs.shops[i].price = g->price;
                sMobs.shopCount++;
            }
            s = &sMobs.shops[i];
            s->factor = 1 + Pack_Rand(6);
            price = s->price * s->factor / 2;
            if (price < 1)
                price = 1;
            if (price > 999)
                price = 999;
            g->price = (s16)price;
        }
    }
    if (sMobs.shopCount)
        PlaySound(SFX_RUPEE_COUNT);
}

static void Mobs_SurgeEnd(PlayState* play)
{
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_GIRLA)
                continue;
            for (int i = 0; i < sMobs.shopCount; ++i)
            {
                if (sMobs.shops[i].actor == a)
                    ((Actor_EnGirlA*)a)->price = sMobs.shops[i].price;
            }
        }
    }
    sMobs.shopCount = 0;
}

static void Mobs_DrawSurge(PlayState* play, Gfx** dl)
{
    MobShop* s;
    Vec3f pos;
    char buf[8];
    f32 x;
    f32 y;
    f32 w;
    f32 k;
    f32 half;
    int sale;

    for (int i = 0; i < sMobs.shopCount; ++i)
    {
        s = &sMobs.shops[i];
        sale = s->factor == 1;
        if ((!sale && s->factor <= 2) || !Dare_ActorOk(play, s->actor, s->actor->category))
            continue;
        pos = s->actor->world.pos;
        pos.y += 20.f;
        if (!Pack_Project(play, &pos, &x, &y, &w))
            continue;
        if (sale)
            Dare_Copy(buf, "SALE");
        else
        {
            Dare_Copy(buf, "x");
            Dare_Number(buf + 1, s->factor / 2);
            if (s->factor & 1)
                Dare_Cat(buf, ".5");
        }
        /* A price tag, as big as the shelf is near: its string, its hole, the words */
        k = 170.f / w;
        k = (k > 1.f) ? 1.f : (k < 0.5f) ? 0.5f : k;
        y -= 20.f * k;
        half = Art_TextWidth(buf, 14.f * k) * 0.5f + 5.f * k;
        Art_Line(dl, x - half, y + 9.f * k, x - half - 7.f * k, y - 3.f * k, k, 0xf0e8d0ff);
        Art_Panel(dl, x - half - 6.f * k, y, x + half, y + 18.f * k, sale ? 0x58d068ff : 0xff6850ff, sale ? 0x1c8030ff : 0xb01c18ff, 0xffffffff);
        Art_Circle(dl, x - half, y + 9.f * k, 2.5f * k, 0x181818ff);
        Art_Text(dl, x - half + 5.f * k, y + k, buf, 0xffffffff, 14.f * k, ART_OUTLINE);
    }
}

/*
 * Panic Mode and Giant NPCs: people changed only while they're drawn
 */
static void Mobs_PeoplePreDraw(PlayState* play, int panic)
{
    Player* link;
    MobSaved* s;
    s16 angle;
    int i;

    link = GET_PLAYER(play);
    sMobs.savedCount = 0;
    if (!link)
        return;
    i = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a && sMobs.savedCount < MAX_PEOPLE; a = a->next)
    {
        if (!Pack_Person(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1500.f)
            continue;
        s = &sMobs.saved[sMobs.savedCount++];
        s->actor = a;
        s->pos = a->world.pos;
        s->rot = a->shape.rot;
        s->scale = a->scale;
        if (panic)
        {
            angle = (s16)(gChaosState.ticks * 0x900 + i * 0x2800);
            a->world.pos.x += 30.f * Math_SinS(angle);
            a->world.pos.z += 30.f * Math_CosS(angle);
            a->shape.rot.y = angle + 0x4000;
        }
        else
        {
            a->scale.x *= 3.f;
            a->scale.y *= 3.f;
            a->scale.z *= 3.f;
        }
        i++;
    }
}

static void Mobs_PeoplePostDraw(void)
{
    MobSaved* s;

    while (sMobs.savedCount)
    {
        s = &sMobs.saved[--sMobs.savedCount];
        s->actor->world.pos = s->pos;
        s->actor->shape.rot = s->rot;
        s->actor->scale = s->scale;
    }
}

static void Mobs_DrawPanic(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 size;
    int n;

    link = GET_PLAYER(play);
    if (!link)
        return;
    n = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a && n < 8; a = a->next)
    {
        if (!Pack_Person(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1200.f)
            continue;
        pos = a->focus.pos;
        pos.y += 30.f;
        if (!Pack_Project(play, &pos, &x, &y, &w))
            continue;
        /* Louder the closer they are, shaking */
        size = 208.f * 18.f / (w < 1.f ? 1.f : w);
        size = size < 12.f ? 12.f : size > 26.f ? 26.f : size;
        Art_Text(dl, x - Art_TextWidth("AAAH!", size) * 0.5f + Pack_Rand(5) - 2, y - size + Pack_Rand(5) - 2, "AAAH!", ((gChaosState.ticks + n) & 4) ? 0xffffffff : 0xffe050ff, size, ART_TITLE);
        n++;
    }
}

/*
 * Trash Talk
 */
static void Mobs_DrawTaunts(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    int n;
    u32 line;

    link = GET_PLAYER(play);
    if (!link)
        return;
    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < 3; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 800.f)
            continue;
        pos = a->focus.pos;
        pos.y += 25.f;
        if (!Pack_Project(play, &pos, &x, &y, &w))
            continue;
        line = ((u32)a >> 4) + gChaosState.ticks / (4 * FPS) + n * 5;
        /* One above the other: they often stand side by side */
        Art_Bubble(dl, x, y - n * 18, kTaunts[line % ARRAY_COUNT(kTaunts)], 0xffffffe8, 0x000000ff);
        n++;
    }
}

/*
 * Tiny Army
 */
static int Mobs_Army(PlayState* play, Player* link)
{
    Actor* model;
    Actor* copy;
    Vec3f pos;
    s16 id;
    s16 params;
    int n;

    model = Dare_Clonable(play, &link->actor.world.pos, 1500.f);
    if (!model)
        return 0;
    id = model->id;
    params = model->params;
    n = 0;
    for (int i = 0; i < ARMY_SIZE; ++i)
    {
        pos = link->actor.world.pos;
        pos.x += 140.f * Math_SinS((s16)(i * 0x10000 / ARMY_SIZE));
        pos.z += 140.f * Math_CosS((s16)(i * 0x10000 / ARMY_SIZE));
        Mobs_Ground(play, &pos, link->actor.world.pos.y);
        copy = Dare_Clone(play, id, params, &pos, 0.35f);
        if (!copy)
            continue;
        copy->colChkInfo.health = 1;
        Mobs_Copy(copy);
        Mobs_Puff(&pos);
        n++;
    }
    if (n)
    {
        PlaySound(SFX_FOUND);
        Dare_Banner("A tiny army appears!", 0xffffffff, 2 * FPS);
    }
    return 1;
}

/*
 * Floating Enemies
 */
static void Mobs_Float(PlayState* play, Player* link)
{
    MobFloater* f;
    Actor* a;
    Vec3f p;
    f32 floor;
    int known;
    int n;

    /* New ones: enemies standing on the ground */
    for (a = Pack_Enemies(play); a && sMobs.floaterCount < MAX_FLOATERS; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !(a->bgCheckFlags & BGCHECKFLAG_GROUND) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1000.f)
            continue;
        known = 0;
        for (int i = 0; i < sMobs.floaterCount; ++i)
        {
            if (sMobs.floaters[i].actor == a)
                known = 1;
        }
        if (known)
            continue;
        sMobs.floaters[sMobs.floaterCount].actor = a;
        sMobs.floaters[sMobs.floaterCount].id = a->id;
        sMobs.floaterCount++;
    }
    n = 0;
    for (int i = 0; i < sMobs.floaterCount; ++i)
    {
        f = &sMobs.floaters[i];
        a = f->actor;
        if (!Dare_EnemyOk(play, a) || a->id != f->id || !Pack_LiveEnemy(a))
            continue;
        sMobs.floaters[n++] = *f;
        p = a->world.pos;
        p.y += 40.f;
        floor = Pack_Floor(play, &p);
        if (floor < a->world.pos.y - 200.f)
            continue;
        a->world.pos.y = floor + 30.f + 15.f * Math_SinS((s16)(gChaosState.ticks * 0x500 + i * 0x2000));
        a->velocity.y = 0.f;
    }
    sMobs.floaterCount = n;
}

/*
 * Magnetic Enemies
 */
static void Mobs_Magnet(PlayState* play, Player* link)
{
    Vec3f mid;
    int n;

    mid.x = mid.y = mid.z = 0.f;
    n = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 900.f)
            continue;
        mid.x += a->world.pos.x;
        mid.z += a->world.pos.z;
        n++;
    }
    if (n < 2)
        return;
    mid.x /= n;
    mid.z /= n;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 900.f)
            continue;
        mid.y = a->world.pos.y;
        if (Math_Vec3f_DistXZ(&a->world.pos, &mid) > 45.f)
            Mobs_Step(play, a, Math_Vec3f_Yaw(&a->world.pos, &mid), 3.f);
    }
}

/*
 * Lovestruck
 */
static void Mobs_Love(PlayState* play, Player* link)
{
    f32 d;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    if (!sMobs.angry && gPackEv.enemyHits)
    {
        sMobs.angry = 1;
        PlaySound(SFX_LAUGH);
        Dare_Banner("You hit one. Now they're ALL angry!", 0xff6060ff, 2 * FPS);
    }
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d > 1200.f)
            continue;
        yaw = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
        if (!sMobs.angry)
        {
            /* Following him around, not attacking */
            Dare_Hold(a);
            if (d > 70.f)
                Mobs_Step(play, a, yaw, 2.2f);
            a->shape.rot.y = a->world.rot.y = yaw;
        }
        else if (d > 60.f)
            Mobs_Step(play, a, yaw, 3.f);
    }
}

/* A heart over each, beating, little ones rising off it; or angry again */
static int Mobs_InLove(PlayState* play, Player* link, Actor* a)
{
    return Pack_LiveEnemy(a) && a->draw && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) <= 1200.f;
}

static void Mobs_WorldLove(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 beat;
    f32 k;
    s16 t;
    s16 yaw;
    int step;

    yaw = Dare_CamYaw(play) + 0x8000;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Mobs_InLove(play, link, a))
            continue;
        t = (s16)(gChaosState.ticks * 0x1000 + ((u32)a >> 3));
        beat = Math_SinS(t);
        beat = beat > 0.f ? beat * beat : 0.f;
        pos = a->focus.pos;
        pos.y += 34.f;
        K3_Begin(play, 0);
        K3_Frame(&f, &pos, 0, yaw + (s16)(Math_SinS(t >> 2) * 0x1000), 0, 2.f + 0.5f * beat);
        K3_Model(K3M_SOUL_HEART, &f, 0xff4078ff);
        for (int i = 0; i < 3; ++i)
        {
            step = (gChaosState.ticks + i * 10 + ((u32)a >> 5)) % 30;
            k = step < 6 ? step / 6.f : (30 - step) / 24.f;
            K3_ModelR(K3M_SOUL_HEART, &f, (i - 1) * 7.f + 2.f * Math_SinS((s16)(step * 0x900)), 2.f + step * 0.8f, 0.f, 0, 0, (s16)((i - 1) * 0x600), 0.42f * k, 0.42f * k, 0.42f * k, 0xff90b8ff);
        }
        K3_Begin(play, 1);
        K3_Halo(&pos, 56.f + 18.f * beat, 0xff508060);
    }
}

static void Mobs_DrawAngry(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    link = GET_PLAYER(play);
    if (!link || !sMobs.angry)
        return;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Mobs_InLove(play, link, a))
            continue;
        pos = a->focus.pos;
        pos.y += 25.f;
        if (!Pack_Project(play, &pos, &x, &y, &w))
            continue;
        Art_Glow(dl, x, y - 14, 20, 0xff200080);
        Art_Text(dl, x - Art_TextWidth("!", 28.f) * 0.5f + (gChaosState.ticks & 1) * 2 - 1, y - 28, "!", 0xff3020ff, 28.f, ART_TITLE);
    }
}

/*
 * Wrong Lines: a famous line in place of the letters (the codes for colors,
 * new lines and choices stay where they are)
 */
static int Mobs_CodeArgs(u8 c)
{
#if defined(GAME_OOT)
    switch (c)
    {
    case 0x05: case 0x06: case 0x0c: case 0x0e: case 0x13: case 0x14: case 0x1e:
        return 1;
    case 0x07: case 0x11: case 0x12:
        return 2;
    case 0x15:
        return 3;
    }
#else
    if (c == 0x14)
        return 1;
    if (c >= 0x1b && c <= 0x1f)
        return 2;
#endif
    return 0;
}

static void Mobs_Wrong(PlayState* play, Player* link)
{
    MessageContext* msg;
    const char* line;
    u8* buf;
    int len;
    int i;
    int n;

    msg = &play->msgCtx;
    if (msg->msgMode != MSGMODE_TEXT_DISPLAYING)
    {
        if (sMobs.wrongDone)
            sMobs.wrongLine = Pack_Rand(ARRAY_COUNT(kLines));
        sMobs.wrongDone = 0;
        sMobs.wrongChar = 0;
        return;
    }
    /* Only people's words: not signs, nor what Link gets */
    if (!link->talkActor || link->talkActor->category != ACTORCAT_NPC)
        return;
    len = MSG_LEN(msg);
    if (len > MSG_MAX)
        len = MSG_MAX;
    if (sMobs.wrongDone >= len)
        return;
    buf = MSG_BUF(msg);
    line = kLines[sMobs.wrongLine % ARRAY_COUNT(kLines)];
    n = (int)strlen(line);
    i = sMobs.wrongDone;
    while (i < len)
    {
        if (buf[i] < 0x20 || buf[i] >= 0x7f)
        {
#if defined(GAME_MM)
            if (buf[i] == 0xbf)
                break;
#endif
            i += 1 + Mobs_CodeArgs(buf[i]);
            continue;
        }
        buf[i] = (sMobs.wrongChar < n) ? line[sMobs.wrongChar] : ' ';
        sMobs.wrongChar++;
        i++;
    }
    sMobs.wrongDone = len;
}

/*
 * The hooks
 */
static int Mobs_CanPick(PlayState* play, int effect)
{
    Player* link;
    int n;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_TINY_ARMY:
    case CHAOS_HYDRA:
        return link && Dare_Clonable(play, &link->actor.world.pos, 1500.f) != NULL;
    case CHAOS_BULLET_HELL:
    case CHAOS_PICKPOCKETS:
    case CHAOS_TRASH_TALK:
    case CHAOS_FLOATING_ENEMIES:
    case CHAOS_LOVESTRUCK:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_MAGNETIC_ENEMIES:
        return Pack_EnemyCount(play) > 1;
    case CHAOS_PANIC_MODE:
    case CHAOS_GIANT_NPCS:
        return Pack_PeopleCount(play) > 0;
    case CHAOS_PRICE_SURGE:
        n = 0;
        for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
        {
            for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
            {
                if (a->id == ACTOR_EN_GIRLA && a->update)
                    n++;
            }
        }
        return n > 0;
    }
    return 1;
}

static void Mobs_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BULLET_HELL:
        sMobs.orbWait = ORB_EVERY - FPS;
        break;
    case CHAOS_PRICE_SURGE:
        sMobs.shopCount = 0;
        sMobs.surgeWait = 0;
        break;
    case CHAOS_FLOATING_ENEMIES:
        sMobs.floaterCount = 0;
        break;
    case CHAOS_LOVESTRUCK:
        sMobs.angry = 0;
        break;
    case CHAOS_WRONG_LINES:
        sMobs.wrongLine = Pack_Rand(ARRAY_COUNT(kLines));
        sMobs.wrongDone = 0;
        sMobs.wrongChar = 0;
        break;
    }
}

static void Mobs_End(PlayState* play, int effect)
{
    if (effect == CHAOS_PRICE_SURGE)
        Mobs_SurgeEnd(play);
    /* The thieves still running got away with it */
    if (effect == CHAOS_PICKPOCKETS)
    {
        for (int i = 0; i < MAX_THIEVES; ++i)
            sMobs.thieves[i].actor = NULL;
    }
}

static int Mobs_Fire(PlayState* play, Player* link, int effect)
{
    if (effect != CHAOS_TINY_ARMY)
        return -1;
    return Mobs_Army(play, link);
}

static void Mobs_Update(PlayState* play, Player* link)
{
    if (!link)
        return;
    if (Pack_Running(CHAOS_HYDRA))
        Mobs_Hydra(play, link);
    Mobs_BulletHell(play, link);
    Mobs_Pickpockets(play, link);
    if (Pack_Running(CHAOS_PRICE_SURGE))
        Mobs_Surge(play);
    if (Pack_Running(CHAOS_FLOATING_ENEMIES))
        Mobs_Float(play, link);
    if (Pack_Running(CHAOS_MAGNETIC_ENEMIES) && gChaosState.ctrl)
        Mobs_Magnet(play, link);
    if (Pack_Running(CHAOS_LOVESTRUCK))
        Mobs_Love(play, link);
    if (Pack_Running(CHAOS_WRONG_LINES))
        Mobs_Wrong(play, link);
}

static void Mobs_NewScene(void)
{
    for (int i = 0; i < MAX_COPIES; ++i)
        sMobs.copies[i] = NULL;
    for (int i = 0; i < MAX_ORBS; ++i)
        sMobs.orbs[i].life = 0;
    for (int i = 0; i < MAX_THIEVES; ++i)
        sMobs.thieves[i].actor = NULL;
    sMobs.shopCount = 0;
    sMobs.surgeWait = 0;
    sMobs.floaterCount = 0;
    sMobs.savedCount = 0;
}

static void Mobs_PreDraw(PlayState* play)
{
    if (Pack_Running(CHAOS_PANIC_MODE))
        Mobs_PeoplePreDraw(play, 1);
    else if (Pack_Running(CHAOS_GIANT_NPCS))
        Mobs_PeoplePreDraw(play, 0);
}

static void Mobs_PostDraw(PlayState* play)
{
    Mobs_PeoplePostDraw();
}

static void Mobs_DrawHud(PlayState* play, Gfx** dl)
{
    Mobs_DrawThieves(play, dl);
    if (Pack_Running(CHAOS_PRICE_SURGE))
        Mobs_DrawSurge(play, dl);
    if (Pack_Running(CHAOS_PANIC_MODE))
        Mobs_DrawPanic(play, dl);
    if (Pack_Running(CHAOS_TRASH_TALK))
        Mobs_DrawTaunts(play, dl);
    if (Pack_Running(CHAOS_LOVESTRUCK))
        Mobs_DrawAngry(play, dl);
}

static int Mobs_Busy(void)
{
    for (int i = 0; i < MAX_ORBS; ++i)
    {
        if (sMobs.orbs[i].life)
            return 1;
    }
    return 0;
}

static int Mobs_WantsLink(void)
{
    return Mobs_Busy() || Pack_Running(CHAOS_LOVESTRUCK);
}

static void Mobs_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Mobs_Busy())
        Mobs_WorldOrbs(play);
    if (link && Pack_Running(CHAOS_LOVESTRUCK) && !sMobs.angry)
        Mobs_WorldLove(play, link);
}

const ChaosPart kDareMobs = {
    .canPick   = Mobs_CanPick,
    .start     = Mobs_Start,
    .fire      = Mobs_Fire,
    .busy      = Mobs_Busy,
    .end       = Mobs_End,
    .update    = Mobs_Update,
    .newScene  = Mobs_NewScene,
    .preDraw   = Mobs_PreDraw,
    .postDraw  = Mobs_PostDraw,
    .drawHud   = Mobs_DrawHud,
    .wantsLink = Mobs_WantsLink,
    .drawWorld = Mobs_DrawWorld,
};
