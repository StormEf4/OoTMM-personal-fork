/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): the enemies.
 * Enemy Shields, Twins, Hungry Enemies, Sore Losers, Hecklers, Bounty Target,
 * Pack Tactics, Grudge Holder, Healers, Adaptive Enemies, Revenge, Hit and
 * Run, Front Armor and Elemental Enemies.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"
#include <combo/save.h>
#include <combo/common/actors/En_Item00.h>
#define MESH_WORLD 1
#include "../Custom_Chaos/chaos_mesh.inc"

#if defined(GAME_OOT)
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.status[slot].segment)
#else
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.slots[slot].segment)
#endif

#define MAX_FOES        16
#define MAX_TWINS       4
#define MAX_LOSERS      9
#define MAX_ROCKS       4
#define MAX_READY       8
#define TWIN_RANGE      700.f
#define LOSER_LIFE      (15 * FPS)
#define GRUDGE_TRIES    3
#define TOUCH_COOL      (3 * FPS)

enum
{
    GROW_HUNGRY = 1 << 0,
    GROW_REVENGE = 1 << 1,
};

enum
{
    ELEMENT_NONE,
    ELEMENT_FIRE,
    ELEMENT_ICE,
};

enum
{
    TACTICS_GATHER,
    TACTICS_RUSH,
    TACTICS_REST,
};

enum
{
    RUN_WAIT,
    RUN_DASH,
    RUN_FLEE,
};

/* What this pack keeps about an enemy */
typedef struct
{
    Actor*  actor;
    Vec3f   scale0;         /* Its size before it grew */
    f32     grow;
    u8      grown;          /* GROW_* */
    u8      health0;
    u8      shield;         /* Enemy Shields: still up */
    u8      level;          /* Adaptive Enemies: each hit Link lands */
    u8      rage;           /* Revenge */
    u8      element;
    u8      bubble;         /* Revenge's line, frames left */
}
FoeInfo;

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    s16     yaw;
    u8      cool;
}
FoeTwin;

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    u8      state;          /* 0 none, 1 chasing, 2 shooed away */
    u8      peck;
    u16     life;
}
FoeLoser;

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u8      life;
}
FoeRock;

static const char* const kHeckles[] = {
    "HA HA HA!", "Loser!", "Nice hat!", "Get a job!", "Boo!", "Go home!", "Elf boy!", "Nerd!",
};

static struct
{
    FoeInfo     info[MAX_FOES];
    /* Twins */
    FoeTwin     twins[MAX_TWINS];
    u8          twinCount;
    /* Sore Losers */
    FoeLoser    losers[MAX_LOSERS];
    /* Hecklers */
    FoeRock     rocks[MAX_ROCKS];
    Actor*      heckler;
    u8          hecklerCat;
    u8          heckleLine;
    u8          heckleLeft;
    u8          heckleWait;
    /* Bounty Target */
    Actor*      bounty;
    u8          bountyHealth0;
    u8          bountyWait;
    /* Pack Tactics */
    Actor*      ready[MAX_READY];
    u8          readyCount;
    u8          tactics;
    u8          tacticsWait;
    u8          tacticsTime;
    /* Grudge Holder */
    u8          grudgeSet;
    Actor*      grudge;
    s16         grudgeId;
    s16         grudgeParams;
    u8          grudgeWait;
    u8          grudgeTries;
    /* Healers */
    Actor*      healer;
    u8          healWait;
    /* Hit and Run */
    Actor*      runner;
    u8          run;
    u8          runLeft;
    u8          runWait;
    s16         runYaw;
    /* Elemental Enemies */
    u8          touchCool;
    u8          particleTick;
}
sFoes;

/*
 * What this pack keeps about enemies
 */
static FoeInfo* Foes_Info(PlayState* play, Actor* a, int create)
{
    FoeInfo* free;

    free = NULL;
    for (int i = 0; i < MAX_FOES; ++i)
    {
        if (sFoes.info[i].actor == a)
            return &sFoes.info[i];
        if (!free && (!sFoes.info[i].actor || !Brawl_EnemyOk(play, sFoes.info[i].actor)))
            free = &sFoes.info[i];
    }
    if (!create || !free)
        return NULL;
    memset(free, 0, sizeof(*free));
    free->actor = a;
    free->scale0 = a->scale;
    free->grow = 1.f;
    free->health0 = a->colChkInfo.health;
    free->element = 1 + Pack_Rand(2);
    return free;
}

static void Foes_Grow(FoeInfo* f, f32 by, u8 why)
{
    f->grow *= by;
    if (f->grow > 2.f)
        f->grow = 2.f;
    f->grown |= why;
    f->actor->scale.x = f->scale0.x * f->grow;
    f->actor->scale.y = f->scale0.y * f->grow;
    f->actor->scale.z = f->scale0.z * f->grow;
}

static void Foes_Shrink(PlayState* play, u8 why)
{
    FoeInfo* f;

    for (int i = 0; i < MAX_FOES; ++i)
    {
        f = &sFoes.info[i];
        if (!f->actor || !(f->grown & why))
            continue;
        f->grown &= ~why;
        if (f->grown || !Brawl_EnemyOk(play, f->actor))
            continue;
        f->grow = 1.f;
        f->actor->scale = f->scale0;
    }
}

/* Some extra steps toward Link: faster than it would be */
static void Foes_Chase(PlayState* play, Player* link, Actor* a, f32 speed)
{
    if (speed <= 0.f || a->xzDistToPlayer < 45.f || a->xzDistToPlayer > 700.f)
        return;
    Brawl_StepToward(play, a, &link->actor.world.pos, speed);
}

static int Foes_Pending(Actor* a)
{
    return a->colChkInfo.damage || a->colChkInfo.damageEffect;
}

static void Foes_Block(PlayState* play, Actor* a)
{
    a->colChkInfo.damage = 0;
    a->colChkInfo.damageEffect = 0;
    Brawl_HitMark(play, HITMARK_METAL, &a->focus.pos);
    PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
}

static int Foes_Killed(Actor* a)
{
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        if (gPackEv.killed[i] == a)
            return 1;
    }
    return 0;
}

static int Foes_Screen(PlayState* play, const Vec3f* pos, f32 up, f32* x, f32* y, f32* w)
{
    Vec3f p;

    p = *pos;
    p.y += up;
    return Pack_Project(play, &p, x, y, w);
}

/*
 * Enemy Shields: the first hit is blocked
 */
static void Foes_Shields(PlayState* play, Player* link)
{
    FoeInfo* f;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a))
            continue;
        f = Foes_Info(play, a, 0);
        if (!f)
        {
            /* A new enemy: its shield up */
            f = Foes_Info(play, a, 1);
            if (!f)
                continue;
            f->shield = 1;
        }
        if (f->shield && Foes_Pending(a))
        {
            Foes_Block(play, a);
            f->shield = 0;
            Pack_FloatText(&a->focus.pos, "BLOCKED", 0x80e0ffff, 0);
        }
    }
}

/* An enemy's size, from its collision cylinder (or a guess), up to its head at least: a Stalchild's cylinder ends at its hips */
static void Foes_Size(Actor* a, f32* radius, f32* height)
{
    *radius = a->colChkInfo.cylRadius ? a->colChkInfo.cylRadius : 20.f;
    *height = a->colChkInfo.cylHeight ? a->colChkInfo.cylHeight : 40.f;
    if (*height < a->focus.pos.y - a->world.pos.y + 14.f)
        *height = a->focus.pos.y - a->world.pos.y + 14.f;
    if (*radius < 12.f)
        *radius = 12.f;
    if (*radius > 90.f)
        *radius = 90.f;
    if (*height < 20.f)
        *height = 20.f;
    if (*height > 160.f)
        *height = 160.f;
}

#define BUBBLE_SIDES    15              /* In loads of BUBBLE_COLS columns */
#define BUBBLE_COLS     6
#define BUBBLE_ROWS     4
#define MAX_BUBBLES     6               /* A bubble's vertices are over a KB */

/* A bubble around it: clear in the middle, bright at the rim, light running along it */
static void Foes_DrawShields(PlayState* play)
{
    static const struct { u8 radius; u8 alpha; u32 rgb; } kRows[BUBBLE_ROWS] = {
        { 0, 26, 0x4090ff }, { 78, 62, 0x50b0ff }, { 98, 230, 0xc8f4ff }, { 108, 0, 0x60c0ff },
    };
    FoeInfo* f;
    Actor* a;
    MtxF frame;
    Vec3f mid;
    Vtx* v;
    Vtx* p;
    Gfx* dl;
    f32 radius;
    f32 height;
    f32 r;
    f32 light;
    s16 yaw;
    s16 pitch;
    s16 ang;
    int count;

    count = 0;
    dl = Mesh_Begin(play);
    for (int i = 0; i < MAX_FOES && count < MAX_BUBBLES; ++i)
    {
        f = &sFoes.info[i];
        a = f->actor;
        if (!a || !f->shield || !Brawl_EnemyOk(play, a) || !a->draw || a->xzDistToPlayer > 1200.f)
            continue;
        count++;
        Foes_Size(a, &radius, &height);
        mid = a->world.pos;
        mid.y += height * 0.5f;
        r = (radius > height * 0.5f ? radius : height * 0.5f) + 8.f;
        /* Facing the camera, in front of what it holds */
        yaw = Math_Vec3f_Yaw(&mid, &play->view.eye);
        pitch = Math_Vec3f_Pitch(&mid, &play->view.eye);
        mid.x += Math_SinS(yaw) * radius * 0.8f;
        mid.z += Math_CosS(yaw) * radius * 0.8f;
        K3_Frame(&frame, &mid, pitch, yaw, 0, r / 100.f);
        Matrix_Put(&frame);
        gSPMatrix(dl++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        for (int k = 0; k < BUBBLE_SIDES; k += BUBBLE_COLS - 1)
        {
            v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * BUBBLE_COLS * BUBBLE_ROWS);
            p = v;
            for (int c = k; c < k + BUBBLE_COLS; ++c)
            {
                ang = (s16)(c * 0x10000 / BUBBLE_SIDES);
                light = 0.7f + 0.3f * Math_SinS((s16)(ang * 2 + gChaosState.ticks * 0xa00 + i * 0x3000));
                for (int n = 0; n < BUBBLE_ROWS; ++n)
                    Mesh_Vtx(p++, Math_SinS(ang) * kRows[n].radius, Math_CosS(ang) * kRows[n].radius, 0.f, kRows[n].rgb, kRows[n].alpha * light);
            }
            dl = Mesh_Quads(dl, v, BUBBLE_COLS, BUBBLE_ROWS);
        }
    }
    Mesh_End(play, dl);
}


/*
 * Twins: a dark copy of each enemy, on the other side of Link
 */
static void Foes_Twins(PlayState* play, Player* link)
{
    FoeTwin* t;
    Actor* list[MAX_TWINS];
    f32 dist[MAX_TWINS];
    Vec3f pos;
    f32 d;
    f32 y0;
    f32 y1;
    s16 diff;
    int n;
    int k;

    /* The nearest few enemies */
    n = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || a->objectSlot < 0)
            continue;
        d = a->xzDistToPlayer;
        if (d > TWIN_RANGE || d < 20.f)
            continue;
        k = n;
        if (n < MAX_TWINS)
            n++;
        else if (d >= dist[MAX_TWINS - 1])
            continue;
        else
            k = MAX_TWINS - 1;
        while (k > 0 && dist[k - 1] > d)
        {
            list[k] = list[k - 1];
            dist[k] = dist[k - 1];
            k--;
        }
        list[k] = a;
        dist[k] = d;
    }
    /* Each twin where its enemy would be, seen in a mirror at Link */
    for (int i = 0; i < n; ++i)
    {
        t = NULL;
        for (int j = 0; j < sFoes.twinCount; ++j)
        {
            if (sFoes.twins[j].actor == list[i])
                t = &sFoes.twins[j];
        }
        if (!t)
        {
            t = &sFoes.twins[i];
            t->cool = 0;
        }
        else if (t != &sFoes.twins[i])
        {
            FoeTwin tmp = sFoes.twins[i];
            sFoes.twins[i] = *t;
            *t = tmp;
            t = &sFoes.twins[i];
        }
        t->actor = list[i];
        pos.x = 2.f * link->actor.world.pos.x - list[i]->world.pos.x;
        pos.z = 2.f * link->actor.world.pos.z - list[i]->world.pos.z;
        pos.y = list[i]->world.pos.y;
        if (list[i]->gravity != 0.f)
        {
            y0 = Brawl_FloorAt(play, &list[i]->world.pos, 30.f);
            y1 = Brawl_FloorAt(play, &pos, 80.f);
            if (y0 > -30000.f && y1 > -30000.f)
                pos.y += y1 - y0;
        }
        t->pos = pos;
        t->yaw = list[i]->shape.rot.y + 0x8000;
    }
    sFoes.twinCount = n;
    /* His sword against a twin: the real one is hurt */
    for (int i = 0; i < sFoes.twinCount; ++i)
    {
        t = &sFoes.twins[i];
        if (t->cool)
        {
            t->cool--;
            continue;
        }
        if (!gChaosState.ctrl || !link->meleeWeaponState)
            continue;
        d = Math_Vec3f_DistXZ(&link->actor.world.pos, &t->pos);
        diff = Math_Vec3f_Yaw(&link->actor.world.pos, &t->pos) - link->actor.shape.rot.y;
        if (d > 90.f || ABS(diff) > 0x3800 || fabsf(t->pos.y - link->actor.world.pos.y) > 80.f)
            continue;
        t->cool = 15;
        pos = t->pos;
        pos.y += 30.f;
        Brawl_HitMark(play, HITMARK_WHITE, &pos);
        PlaySound(SFX_STRIKE);
        Brawl_ShootAt(play, t->actor, 35.f, 2);
    }
}

/* The lights Link was given, set again after a twin is drawn with its own */
static void Foes_RelightAfter(Gfx** disp, Gfx* start, Gfx* now)
{
    Gfx* from;
    int n;

    from = NULL;
    for (Gfx* g = now - 1; g >= start && g >= now - 80; --g)
    {
        if ((g->words.w0 >> 24) == G_MOVEWORD && ((g->words.w0 >> 16) & 0xff) == G_MW_NUMLIGHT)
        {
            from = g;
            break;
        }
    }
    if (!from)
        return;
    n = 0;
    *(*disp)++ = *from++;
    while (from < now && (from->words.w0 >> 24) == G_MOVEMEM && n < 8)
    {
        *(*disp)++ = *from++;
        n++;
    }
}

static Lights1 sTwinLights = gdSPDefLights1(0x10, 0x08, 0x18, 0x40, 0x28, 0x50, 0x49, 0x49, 0x49);

/* Drawn while Link is: before the enemies, so what an enemy's drawing keeps
 * (where its hit spheres are) is its own again when it is drawn. Its object
 * is put in segment 6 for the CPU too, as Actor_Draw does: an enemy reads its
 * skeleton through it, and through Link's object it read garbage (a Southern
 * Swamp dragonfly's twin froze Majora's Mask) */
static void Foes_DrawTwins(Actor* linkActor, PlayState* play)
{
    FoeTwin* t;
    Actor* a;
    Gfx* opa;
    Gfx* xlu;
    Vec3f pos;
    Vec3s rot;
    u32 segment;

    for (int i = 0; i < sFoes.twinCount; ++i)
    {
        t = &sFoes.twins[i];
        a = t->actor;
        if (!Brawl_EnemyOk(play, a) || !a->draw || a->objectSlot < 0)
            continue;
        pos = a->world.pos;
        rot = a->shape.rot;
        a->world.pos = t->pos;
        a->shape.rot.y = t->yaw;
        OPEN_DISPS(play->state.gfxCtx);
        opa = POLY_OPA_DISP;
        xlu = POLY_XLU_DISP;
        gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, a->objectSlot));
        gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, a->objectSlot));
        gSPSetLights1(POLY_OPA_DISP++, sTwinLights);
        gSPSetLights1(POLY_XLU_DISP++, sTwinLights);
        CLOSE_DISPS();
        segment = gSegments[6];
        Actor_SetObjectDependency(play, a);
        Matrix_Push();
        Matrix_SetTranslateRotateYXZ(t->pos.x, t->pos.y + a->shape.yOffset * a->scale.y, t->pos.z, &a->shape.rot);
        Matrix_Scale(a->scale.x, a->scale.y, a->scale.z, MTXMODE_APPLY);
        ((ActorFunc)a->draw)(a, play);
        Matrix_Pop();
        gSegments[6] = segment;
        a->world.pos = pos;
        a->shape.rot = rot;
        OPEN_DISPS(play->state.gfxCtx);
        gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, linkActor->objectSlot));
        gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, linkActor->objectSlot));
        Foes_RelightAfter(&POLY_OPA_DISP, play->state.gfxCtx->polyOpa.ptr, opa);
        Foes_RelightAfter(&POLY_XLU_DISP, play->state.gfxCtx->polyXlu.ptr, xlu);
        CLOSE_DISPS();
    }
}

/*
 * Hungry Enemies: they eat dropped rupees and hearts, and grow
 */
static int Foes_Food(Actor* a)
{
    Actor_EnItem00* item;
    int type;

    if (a->id != ACTOR_EN_ITEM00 || !a->update)
        return 0;
    item = (Actor_EnItem00*)a;
    /* Only a drop: never an item placed in the room (a check) */
    if (item->collectibleFlag || item->isExtended)
        return 0;
    type = a->params & 0xff;
    return type == ITEM00_RUPEE_GREEN || type == ITEM00_RUPEE_BLUE || type == ITEM00_RUPEE_RED
        || type == ITEM00_RECOVERY_HEART || type == ITEM00_RUPEE_PURPLE || type == ITEM00_RUPEE_ORANGE;
}

static void Foes_Hungry(PlayState* play, Player* link)
{
    FoeInfo* f;
    Actor* food;
    f32 best;
    f32 d;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        food = NULL;
        best = 400.f;
        for (Actor* m = play->actorCtx.actors[ACTORCAT_MISC].first; m; m = m->next)
        {
            if (!Foes_Food(m))
                continue;
            d = Math_Vec3f_DistXZ(&a->world.pos, &m->world.pos);
            if (d < best)
            {
                best = d;
                food = m;
            }
        }
        if (!food)
            continue;
        Brawl_StepToward(play, a, &food->world.pos, 4.f);
        a->shape.rot.y = a->world.rot.y = Math_Vec3f_Yaw(&a->world.pos, &food->world.pos);
        if (best > 25.f || fabsf(a->world.pos.y - food->world.pos.y) > 60.f)
            continue;
        f = Foes_Info(play, a, 1);
        Actor_Kill(food);
        PlaySound(SFX_POP);
        Pack_FloatText(&a->focus.pos, "Nom!", 0xffe060ff, 0);
        if (!f)
            continue;
        Foes_Grow(f, 1.15f, GROW_HUNGRY);
        if (a->colChkInfo.health < 250)
            a->colChkInfo.health += 2;
    }
}

/*
 * Sore Losers: three angry cuccos from each defeated enemy
 */
static void Foes_LoserSpawn(const Vec3f* pos)
{
    int n;

    n = 0;
    for (int i = 0; i < MAX_LOSERS && n < 3; ++i)
    {
        if (sFoes.losers[i].state)
            continue;
        sFoes.losers[i].state = 1;
        sFoes.losers[i].pos = *pos;
        sFoes.losers[i].pos.x += Pack_RandF(-20.f, 20.f);
        sFoes.losers[i].pos.z += Pack_RandF(-20.f, 20.f);
        sFoes.losers[i].yaw = (s16)Rand_Next();
        sFoes.losers[i].peck = FPS;
        sFoes.losers[i].life = LOSER_LIFE;
        n++;
    }
    if (n)
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
}

static void Foes_LoserMove(PlayState* play, FoeLoser* c, s16 yaw, f32 speed)
{
    Vec3f next;
    f32 y;

    next = c->pos;
    next.x += Math_SinS(yaw) * speed;
    next.z += Math_CosS(yaw) * speed;
    y = Brawl_FloorAt(play, &next, 40.f);
    if (y < c->pos.y - 60.f || y > c->pos.y + 40.f || Brawl_Blocked(play, &c->pos, &next))
        return;
    next.y = y;
    c->pos = next;
}

static void Foes_Losers(PlayState* play, Player* link)
{
    FoeLoser* c;
    f32 d;
    s16 yaw;
    s16 diff;

    if (gChaosState.ctrl)
    {
        for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
            Foes_LoserSpawn(&gPackEv.killPos[i]);
    }
    for (int i = 0; i < MAX_LOSERS; ++i)
    {
        c = &sFoes.losers[i];
        if (!c->state)
            continue;
        if (!--c->life)
        {
            c->state = 0;
            continue;
        }
        if (c->state == 2)
        {
            /* Shooed: off it flies */
            c->pos.x += Math_SinS(c->yaw) * 8.f;
            c->pos.z += Math_CosS(c->yaw) * 8.f;
            c->pos.y += 4.f;
            if (c->life > 20)
                c->life = 20;
            continue;
        }
        if (!gChaosState.ctrl)
            continue;
        if (c->peck)
            c->peck--;
        d = Math_Vec3f_DistXZ(&c->pos, &link->actor.world.pos);
        yaw = Math_Vec3f_Yaw(&c->pos, &link->actor.world.pos);
        c->yaw = yaw;
        /* A swing at it shoos it away */
        diff = (s16)(yaw + 0x8000) - link->actor.shape.rot.y;
        if (gPackEv.swung && d < 80.f && ABS(diff) < 0x3000)
        {
            c->state = 2;
            c->yaw = yaw + 0x8000;
            PlaySound(NA_SE_EV_CHICKEN_CRY_A);
            continue;
        }
        if (d > 22.f)
            Foes_LoserMove(play, c, yaw, 3.2f);
        else if (!c->peck && fabsf(c->pos.y - link->actor.world.pos.y) < 40.f)
        {
            c->peck = 2 * FPS;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            PlaySound(NA_SE_EV_CHICKEN_CRY_M);
        }
    }
}

static void Foes_DrawLosers(PlayState* play)
{
    FoeLoser* c;
    MtxF frame;
    Vec3f pos;
    s16 flap;

    K3_Begin(play, 0);
    for (int i = 0; i < MAX_LOSERS; ++i)
    {
        c = &sFoes.losers[i];
        if (!c->state)
            continue;
        pos = c->pos;
        if (c->state == 2)
            flap = (s16)(Math_SinS((s16)(gChaosState.ticks * 0x3000 + i * 0x1000)) * 0x2800);
        else
        {
            /* A hop at each step, wings up when it pecks */
            pos.y += fabsf(Math_SinS((s16)(gChaosState.ticks * 0x1800 + i * 0x2000))) * 3.f;
            flap = c->peck > 2 * FPS - 8 ? 0x2000 : (s16)(Math_SinS((s16)(gChaosState.ticks * 0x2000)) * 0x600);
        }
        K3_Frame(&frame, &pos, (c->peck > 2 * FPS - 6) ? 0x1800 : 0, c->yaw, 0, 1.f);
        K3_Cucco(&frame, flap, 0xfff8f0ff);
    }
}

/*
 * Hecklers: people throw rocks and laugh
 */
static Actor* Foes_PickHeckler(PlayState* play, Player* link)
{
    Actor* list[8];
    int n;

    n = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a && n < 8; a = a->next)
    {
        if (!Pack_Person(a) || !a->draw || a->xzDistToPlayer > 700.f || a->xzDistToPlayer < 40.f)
            continue;
        if (Brawl_Outside(play, &a->focus.pos, 0.f))
            continue;
        list[n++] = a;
    }
    return n ? list[Pack_Rand(n)] : NULL;
}

static void Foes_Throw(PlayState* play, Player* link, Actor* from)
{
    FoeRock* r;
    Vec3f to;
    f32 t;

    r = NULL;
    for (int i = 0; i < MAX_ROCKS; ++i)
    {
        if (!sFoes.rocks[i].life)
            r = &sFoes.rocks[i];
    }
    if (!r)
        return;
    r->pos = from->focus.pos;
    r->pos.y += 10.f;
    to = link->actor.focus.pos;
    t = Math_Vec3f_DistXYZ(&r->pos, &to) / 12.f;
    if (t < 4.f)
        t = 4.f;
    r->vel.x = (to.x - r->pos.x) / t;
    r->vel.z = (to.z - r->pos.z) / t;
    r->vel.y = (to.y - r->pos.y) / t + 0.3f * t;
    r->life = (u8)(t + 20.f);
    PlaySound(SFX_SKIP);
}

static void Foes_Hecklers(PlayState* play, Player* link)
{
    FoeRock* r;
    Actor* who;

    if (sFoes.heckleLeft)
        sFoes.heckleLeft--;
    for (int i = 0; i < MAX_ROCKS; ++i)
    {
        r = &sFoes.rocks[i];
        if (!r->life)
            continue;
        r->life--;
        r->pos.x += r->vel.x;
        r->pos.y += r->vel.y;
        r->pos.z += r->vel.z;
        r->vel.y -= 0.6f;
        if (gChaosState.ctrl && Math_Vec3f_DistXYZ(&r->pos, &link->actor.focus.pos) < 28.f)
        {
            r->life = 0;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            PlaySound(SFX_THUD);
            Pack_FloatText(&link->actor.focus.pos, "BONK", 0xffffffff, 1);
            continue;
        }
        if (r->vel.y < 0.f && r->pos.y < Brawl_FloorAt(play, &r->pos, 20.f))
        {
            Vec3f still = { 0.f, 0.f, 0.f };
            Pack_Particle(&r->pos, &still, PART_SMOKE, 12, 0xa09080c0);
            r->life = 0;
        }
    }
    if (sFoes.heckleWait)
    {
        sFoes.heckleWait--;
        return;
    }
    if (!gChaosState.ctrl)
        return;
    sFoes.heckleWait = 2 * FPS + Pack_Rand(3 * FPS / 2);
    who = Foes_PickHeckler(play, link);
    if (!who)
        return;
    Foes_Throw(play, link, who);
    sFoes.heckler = who;
    sFoes.hecklerCat = who->category;
    sFoes.heckleLine = Pack_Rand(ARRAY_COUNT(kHeckles));
    sFoes.heckleLeft = 2 * FPS;
    if (Pack_Rand(2))
        PlaySound(SFX_LAUGH);
}

/* The rocks, tumbling as they fly */
static void Foes_DrawRocks(PlayState* play)
{
    FoeRock* r;
    MtxF frame;
    s16 spin;

    K3_Begin(play, 0);
    for (int i = 0; i < MAX_ROCKS; ++i)
    {
        r = &sFoes.rocks[i];
        if (!r->life)
            continue;
        spin = (s16)(r->life * 0x1400 + i * 0x2b00);
        K3_Frame(&frame, &r->pos, spin, (s16)(i * 0x3100), (s16)(spin / 2), 1.f);
        K3_Part(K3_BALL, &frame, 0.f, 0.f, 0.f, 10.f, 8.f, 9.f, 0x7a6a58ff);
        K3_PartR(K3_CUBE, &frame, 2.5f, 2.f, 1.f, 0x1000, 0x2000, 0, 5.f, 5.f, 6.f, 0x8a7a66ff);
        K3_PartR(K3_CUBE, &frame, -2.f, -1.5f, -2.f, 0x2400, 0, 0x1200, 4.f, 4.f, 5.f, 0x62564aff);
    }
}

static void Foes_DrawHecklers(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;

    if (sFoes.heckleLeft && Brawl_ActorOk(play, sFoes.heckler, sFoes.hecklerCat)
        && Foes_Screen(play, &sFoes.heckler->focus.pos, 25.f, &x, &y, &w))
        Art_Bubble(dl, x, y, kHeckles[sFoes.heckleLine], 0xffffffe8, 0x000000ff);
}

/*
 * Bounty Target
 */
static void Foes_BountyPick(PlayState* play, Player* link)
{
    Actor* a;

    a = Brawl_NearestEnemy(play, &link->actor.world.pos, 1500.f);
    sFoes.bounty = a;
    if (!a)
        return;
    sFoes.bountyHealth0 = a->colChkInfo.health;
    a->colChkInfo.health = (a->colChkInfo.health * 2 + 4 > 255) ? 255 : a->colChkInfo.health * 2 + 4;
    PlaySound(SFX_FOUND);
}

static void Foes_Bounty(PlayState* play, Player* link)
{
    Vec3f pos;

    if (sFoes.bounty && Foes_Killed(sFoes.bounty))
    {
        pos = gPackEv.killPos[0];
        pos.y += 20.f;
        Pack_Confetti(&pos, 20, 5.f);
        Pack_AddRupees(100);
        PlaySound(SFX_ITEM);
        Brawl_Banner("Bounty collected: 100 rupees!", 0xffd040ff, 50);
        sFoes.bounty = NULL;
        Pack_End(CHAOS_BOUNTY_TARGET);
        return;
    }
    if (!sFoes.bounty || !Brawl_EnemyOk(play, sFoes.bounty))
    {
        sFoes.bounty = NULL;
        if (sFoes.bountyWait)
        {
            sFoes.bountyWait--;
            return;
        }
        sFoes.bountyWait = FPS;
        if (gChaosState.ctrl)
            Foes_BountyPick(play, link);
        return;
    }
    if (gChaosState.ctrl)
        Foes_Chase(play, link, sFoes.bounty, 1.6f);
}

static void Foes_DrawBounty(PlayState* play, Gfx** dl)
{
    /* A wanted poster: worn paper with its nail, a skull, the reward */
    static const ArtPiece kPoster[] = {
        { ART_PANEL, -25, -58, 25, 0, { 0xf4e2b0ff, 0xcfae70ff, 0x6a4818ff } },
        { ART_SOFT + ART_GLOW, -16, -8, 14, 9, { 0x80501860 } },
        { ART_SOFT + ART_GLOW, 18, -44, 11, 14, { 0x80501850 } },
        { ART_FILL, -21, -44, 21, -43, { 0x6a4818c0 } },
        { ART_FILL, -21, -17, 21, -16, { 0x6a4818c0 } },
        { ART_OVAL, 0, -56, 3, 3, { 0x404048ff } },
        { ART_OVAL, -1, -57, 1, 1, { 0xf0f0f0ff } },
    };
    f32 x;
    f32 y;
    f32 w;

    if (!sFoes.bounty || !Brawl_EnemyOk(play, sFoes.bounty) || !Foes_Screen(play, &sFoes.bounty->focus.pos, 40.f, &x, &y, &w))
        return;
    if (y < 62.f)
        y = 62.f;
    Art_Pieces(dl, kPoster, ARRAY_COUNT(kPoster), x, y, 1.f);
    Art_Text(dl, x - Art_TextWidth("WANTED", 12.f) * 0.5f, y - 56, "WANTED", 0x8c1010ff, 12.f, 0);
    Art_Badge(dl, ART_SKULL, x, y - 30, 11, 0xfff4e0ff);
    Art_Badge(dl, ART_RUPEE, x - 14, y - 8, 6, 0xc060f0ff);
    Art_Text(dl, x - 6, y - 15, "100", 0x382008ff, 13.f, 0);
}

/*
 * Pack Tactics: they wait for each other, then rush him together
 */
static int Foes_IsReady(Actor* a)
{
    for (int i = 0; i < sFoes.readyCount; ++i)
    {
        if (sFoes.ready[i] == a)
            return 1;
    }
    return 0;
}

static void Foes_Tactics(PlayState* play, Player* link)
{
    Actor* next;
    f32 best;
    int i;

    /* The ones that left are dropped */
    for (i = 0; i < sFoes.readyCount;)
    {
        if (!Brawl_EnemyOk(play, sFoes.ready[i]) || !Pack_LiveEnemy(sFoes.ready[i]))
            sFoes.ready[i] = sFoes.ready[--sFoes.readyCount];
        else
            i++;
    }
    if (sFoes.tacticsTime < 255)
        sFoes.tacticsTime++;
    switch (sFoes.tactics)
    {
    case TACTICS_GATHER:
        for (i = 0; i < sFoes.readyCount; ++i)
            Brawl_Hold(sFoes.ready[i]);
        if (sFoes.tacticsWait)
        {
            sFoes.tacticsWait--;
            return;
        }
        sFoes.tacticsWait = FPS;
        next = NULL;
        best = 800.f;
        if (sFoes.readyCount < MAX_READY)
        {
            for (Actor* a = Pack_Enemies(play); a; a = a->next)
            {
                if (!Pack_LiveEnemy(a) || !a->draw || Foes_IsReady(a) || a->xzDistToPlayer > best)
                    continue;
                best = a->xzDistToPlayer;
                next = a;
            }
        }
        if (next)
        {
            sFoes.ready[sFoes.readyCount++] = next;
            Brawl_Hold(next);
            PlaySound(SFX_TARGET);
            if (sFoes.tacticsTime < 8 * FPS)
                return;
        }
        if (!sFoes.readyCount)
            return;
        /* All of them are ready (or it took too long): now */
        sFoes.tactics = TACTICS_RUSH;
        sFoes.tacticsWait = 3 * FPS;
        PlaySound(SFX_LAUGH);
        break;
    case TACTICS_RUSH:
        if (gChaosState.ctrl)
        {
            for (i = 0; i < sFoes.readyCount; ++i)
                Foes_Chase(play, link, sFoes.ready[i], 5.f);
        }
        if (--sFoes.tacticsWait)
            return;
        sFoes.tactics = TACTICS_REST;
        sFoes.tacticsWait = 3 * FPS;
        break;
    default:
        if (--sFoes.tacticsWait)
            return;
        sFoes.tactics = TACTICS_GATHER;
        sFoes.readyCount = 0;
        sFoes.tacticsTime = 0;
        sFoes.tacticsWait = 0;
        break;
    }
}

static void Foes_DrawTactics(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;

    if (sFoes.tactics == TACTICS_REST)
        return;
    for (int i = 0; i < sFoes.readyCount; ++i)
    {
        if (!Foes_Screen(play, &sFoes.ready[i]->focus.pos, 25.f, &x, &y, &w))
            continue;
        if (sFoes.tactics == TACTICS_RUSH)
            Art_Bubble(dl, x, y, "CHARGE!", 0xff4040e8, 0xffffffff);
        else
            Art_Bubble(dl, x, y, "Ready!", 0xffffffe8, 0x000000ff);
    }
}

/*
 * Grudge Holder: the first enemy Link hits follows him everywhere
 */
static void Foes_Grudge(PlayState* play, Player* link)
{
    Vec3f pos;
    Actor* a;
    s16 yaw;

    if (!sFoes.grudgeSet)
    {
        if (!gChaosState.ctrl)
            return;
        for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        {
            a = gPackEv.hitEnemy[i];
            if (!a || Foes_Killed(a))
                continue;
            sFoes.grudgeSet = 1;
            sFoes.grudge = a;
            sFoes.grudgeId = a->id;
            sFoes.grudgeParams = a->params;
            sFoes.grudgeTries = 0;
            Pack_FloatText(&a->focus.pos, "GRUDGE", 0xff2020ff, 1);
            PlaySound(SFX_LAUGH);
            return;
        }
        return;
    }
    if (sFoes.grudge && Foes_Killed(sFoes.grudge))
    {
        Brawl_Banner("Grudge settled.", 0xffffffff, 40);
        sFoes.grudge = NULL;
        Pack_End(CHAOS_GRUDGE_HOLDER);
        return;
    }
    if (sFoes.grudge && Brawl_EnemyOk(play, sFoes.grudge))
        return;
    /* Gone (another room, another area): it comes after him */
    sFoes.grudge = NULL;
    if (gPackEv.room)
        sFoes.grudgeTries = 0;
    if (sFoes.grudgeWait)
    {
        sFoes.grudgeWait--;
        return;
    }
    sFoes.grudgeWait = FPS;
    if (!gChaosState.ctrl || sFoes.grudgeTries >= GRUDGE_TRIES || !Pack_Standing(link))
        return;
    yaw = link->actor.shape.rot.y + 0x8000;
    pos = link->actor.world.pos;
    pos.x += Math_SinS(yaw) * 150.f;
    pos.z += Math_CosS(yaw) * 150.f;
    pos.y = Brawl_FloorAt(play, &pos, 60.f);
    if (pos.y < link->actor.world.pos.y - 80.f || pos.y > link->actor.world.pos.y + 60.f
        || Brawl_Blocked(play, &link->actor.world.pos, &pos))
        return;
    a = Actor_Spawn(&play->actorCtx, play, sFoes.grudgeId, pos.x, pos.y, pos.z, 0, yaw + 0x8000, 0, sFoes.grudgeParams);
    if (!a)
        return;
    sFoes.grudgeTries++;
    sFoes.grudge = a;
    Brawl_Banner("It followed you!", 0xff6060ff, 40);
    PlaySound(SFX_LAUGH);
}

static void Foes_DrawGrudge(PlayState* play, Gfx** dl)
{
    /* A furious face, steam coming off it */
    static const ArtPiece kAngry[] = {
        { ART_SOFT + ART_GLOW, 0, 0, 30, 30, { 0xff200080 } },
        { ART_OVAL, 0, 0, 13, 13, { 0x701008ff } },
        { ART_OVAL, 0, 0, 12, 12, { 0xe83820ff } },
        { ART_SOFT + ART_GLOW, -3, -6, 9, 6, { 0xffb08090 } },
        { ART_OVAL | ART_MIRROR, 5, -1, 3, 3, { 0xffffffff } },
        { ART_OVAL | ART_MIRROR, 4, 0, 1, 2, { 0x201010ff } },
        { ART_OVAL, 0, 8, 6, 3, { 0x501008ff } },
        { ART_FILL, -5, 6, 5, 8, { 0xffffffff } },
    };
    f32 x;
    f32 y;
    f32 w;
    f32 puff;

    if (!sFoes.grudge || !Brawl_EnemyOk(play, sFoes.grudge) || !Foes_Screen(play, &sFoes.grudge->focus.pos, 30.f, &x, &y, &w))
        return;
    y -= 14.f;
    x += (gChaosState.ticks & 1) ? 0.7f : -0.7f;
    puff = (gChaosState.ticks % 14) / 14.f;
    for (int i = -1; i <= 1; i += 2)
        Art_Icon(dl, ART_SMOKE, x + i * (13.f + puff * 10.f), y - 6.f - puff * 8.f, 5.f + puff * 6.f, 0xffffff00 | (u32)(220 * (1.f - puff)));
    Art_Pieces(dl, kAngry, ARRAY_COUNT(kAngry), x, y, 1.f);
    /* Its brows, slanting in */
    for (int i = -1; i <= 1; i += 2)
        Art_Line(dl, x + i * 9, y - 7, x + i * 2, y - 3, 2.5f, 0x400804ff);
}

/*
 * Healers: none of the others can die while the healer stands
 */
static void Foes_HealerPick(PlayState* play, Player* link)
{
    Actor* best;
    f32 far;

    best = NULL;
    far = -1.f;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || a->xzDistToPlayer > 1200.f)
            continue;
        if (a->xzDistToPlayer > far)
        {
            far = a->xzDistToPlayer;
            best = a;
        }
    }
    sFoes.healer = best;
    if (best)
        Pack_FloatText(&best->focus.pos, "HEALER", 0x40ff40ff, 1);
}

static void Foes_Healers(PlayState* play, Player* link)
{
    FoeInfo* f;
    Vec3f pos;
    Vec3f vel;
    int heal;

    if (!sFoes.healer)
        return;
    if (Foes_Killed(sFoes.healer) || !Brawl_EnemyOk(play, sFoes.healer))
    {
        if (Foes_Killed(sFoes.healer))
            Brawl_Banner("The healer is down!", 0x40ff40ff, 40);
        sFoes.healer = NULL;
        return;
    }
    heal = 0;
    if (sFoes.healWait)
        sFoes.healWait--;
    else
    {
        sFoes.healWait = 2 * FPS;
        heal = 1;
    }
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (a == sFoes.healer || !Pack_LiveEnemy(a))
            continue;
        /* Never the last of its health */
        if (a->colChkInfo.damage >= a->colChkInfo.health)
            a->colChkInfo.damage = (a->colChkInfo.health > 1) ? a->colChkInfo.health - 1 : 0;
        if (!heal)
            continue;
        f = Foes_Info(play, a, 1);
        if (!f || a->colChkInfo.health >= f->health0)
            continue;
        a->colChkInfo.health++;
        pos = a->focus.pos;
        vel.x = 0.f;
        vel.y = 1.5f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_STAR, 20, 0x40ff40ff);
    }
}

static void Foes_DrawHealer(PlayState* play, Gfx** dl)
{
    static const ArtPiece kCross[] = {
        { ART_SOFT + ART_GLOW, 0, 0, 26, 26, { 0x40ff6090 } },
        { ART_FILL, -4, -11, 4, 11, { 0x084818ff } },
        { ART_FILL, -11, -4, 11, 4, { 0x084818ff } },
        { ART_FILL, -3, -10, 3, 10, { 0x30d850ff } },
        { ART_FILL, -10, -3, 10, 3, { 0x30d850ff } },
        { ART_FILL, -3, -10, 0, 0, { 0xa0ffb0ff } },
        { ART_FILL, -10, -3, 0, 0, { 0xa0ffb0ff } },
    };
    f32 x;
    f32 y;
    f32 w;
    f32 t;
    f32 r;

    if (!sFoes.healer || !Brawl_EnemyOk(play, sFoes.healer) || !Foes_Screen(play, &sFoes.healer->focus.pos, 30.f, &x, &y, &w))
        return;
    /* Waves of light going out from it */
    r = 30.f * 208.f / (w < 1.f ? 1.f : w);
    for (int i = 0; i < 2; ++i)
    {
        t = ((gChaosState.ticks + i * 15) % 30) / 30.f;
        Art_Ring(dl, x, y + 20, 4.f + r * 1.3f * t, 2.f, 0x60ff8000 | (u32)(200 * (1.f - t)));
    }
    Art_Pieces(dl, kCross, ARRAY_COUNT(kCross), x, y - 8, 0.85f + 0.1f * Math_SinS((s16)(gChaosState.ticks * 0xc00)));
}

/*
 * Adaptive Enemies and Revenge: tougher and faster
 */
static void Foes_Adaptive(PlayState* play, Player* link)
{
    FoeInfo* f;
    Actor* a;
    char buf[8];

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || Foes_Killed(a))
            continue;
        f = Foes_Info(play, a, 1);
        if (!f || f->level >= 5)
            continue;
        f->level++;
        buf[0] = 'L';
        buf[1] = 'V';
        buf[2] = ' ';
        Brawl_Number(buf + 3, f->level + 1);
        Pack_FloatText(&a->focus.pos, buf, 0xffa040ff, 0);
    }
    /* The ones that learned hit harder */
    if (gPackEv.hit && link->cylinder.base.ac)
    {
        f = Foes_Info(play, link->cylinder.base.ac, 0);
        if (f && f->level)
            Pack_Hurt(play, link, f->level * 2, 0);
    }
}

static void Foes_Revenge(PlayState* play, Player* link)
{
    FoeInfo* f;
    Actor* a;

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        a = NULL;
        {
            f32 best = 1500.f;
            for (Actor* e = Pack_Enemies(play); e; e = e->next)
            {
                if (!Pack_LiveEnemy(e) || !e->draw || Foes_Killed(e))
                    continue;
                f32 d = Math_Vec3f_DistXZ(&e->world.pos, &gPackEv.killPos[i]);
                if (d < best)
                {
                    best = d;
                    a = e;
                }
            }
        }
        if (!a)
            continue;
        f = Foes_Info(play, a, 1);
        if (!f)
            continue;
        Foes_Grow(f, 1.3f, GROW_REVENGE);
        if (f->rage < 4)
            f->rage++;
        f->bubble = 5 * FPS / 2;
        PlaySound(SFX_FOUND);
    }
}

static void Foes_Faster(PlayState* play, Player* link)
{
    FoeInfo* f;
    f32 speed;

    for (int i = 0; i < MAX_FOES; ++i)
    {
        f = &sFoes.info[i];
        if (!f->actor)
            continue;
        if (f->bubble)
            f->bubble--;
        if (!gChaosState.ctrl || !Brawl_EnemyOk(play, f->actor))
            continue;
        speed = 0.f;
        if (Pack_Running(CHAOS_ADAPTIVE_ENEMIES))
            speed += f->level * 0.6f;
        if (Pack_Running(CHAOS_REVENGE))
            speed += f->rage * 0.8f;
        Foes_Chase(play, link, f->actor, speed);
    }
}

static void Foes_DrawRevenge(PlayState* play, Gfx** dl)
{
    FoeInfo* f;
    f32 x;
    f32 y;
    f32 w;

    for (int i = 0; i < MAX_FOES; ++i)
    {
        f = &sFoes.info[i];
        if (!f->actor || !f->bubble || !Brawl_EnemyOk(play, f->actor))
            continue;
        if (Foes_Screen(play, &f->actor->focus.pos, 30.f, &x, &y, &w))
            Art_Bubble(dl, x, y, "You killed my brother!", 0xffe0e0f0, 0xa00000ff);
    }
}

/*
 * Hit and Run: one at a time, they dash in, hit, and run
 */
static void Foes_HitAndRun(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f to;
    f32 d;

    if (sFoes.run != RUN_WAIT && (!Brawl_EnemyOk(play, sFoes.runner) || !Pack_LiveEnemy(sFoes.runner)))
    {
        sFoes.run = RUN_WAIT;
        sFoes.runWait = 2 * FPS;
    }
    switch (sFoes.run)
    {
    case RUN_WAIT:
        if (sFoes.runWait)
        {
            sFoes.runWait--;
            return;
        }
        if (!gChaosState.ctrl)
            return;
        sFoes.runWait = FPS;
        a = NULL;
        {
            Actor* list[8];
            int n = 0;
            for (Actor* e = Pack_Enemies(play); e && n < 8; e = e->next)
            {
                if (Pack_LiveEnemy(e) && e->draw && e->xzDistToPlayer < 1000.f && e->xzDistToPlayer > 100.f)
                    list[n++] = e;
            }
            if (n)
                a = list[Pack_Rand(n)];
        }
        if (!a)
            return;
        sFoes.runner = a;
        sFoes.run = RUN_DASH;
        sFoes.runLeft = 3 * FPS;
        Pack_FloatText(&a->focus.pos, "!", 0xff4040ff, 1);
        PlaySound(SFX_TARGET);
        break;
    case RUN_DASH:
        a = sFoes.runner;
        Brawl_Hold(a);
        if (!gChaosState.ctrl)
            return;
        d = a->xzDistToPlayer;
        a->shape.rot.y = a->world.rot.y = a->yawTowardsPlayer;
        if (d > 38.f)
        {
            to = a->world.pos;
            Brawl_StepToward(play, a, &link->actor.world.pos, 9.f);
            if ((to.x == a->world.pos.x && to.z == a->world.pos.z) || !--sFoes.runLeft)
            {
                /* Stuck: it gives up */
                sFoes.run = RUN_WAIT;
                sFoes.runWait = 2 * FPS;
            }
            return;
        }
        Pack_Hurt(play, link, HALF_HEART, 0);
        gPackCore->fling(a->yawTowardsPlayer, 8.f, 6);
        PlaySound(SFX_STRIKE);
        sFoes.run = RUN_FLEE;
        sFoes.runLeft = 3 * FPS / 2;
        sFoes.runYaw = a->yawTowardsPlayer + 0x8000;
        break;
    default:
        a = sFoes.runner;
        Brawl_Hold(a);
        to = a->world.pos;
        to.x += Math_SinS(sFoes.runYaw) * 10.f;
        to.z += Math_CosS(sFoes.runYaw) * 10.f;
        Brawl_StepToward(play, a, &to, 9.f);
        a->shape.rot.y = a->world.rot.y = sFoes.runYaw;
        if (!--sFoes.runLeft)
        {
            sFoes.run = RUN_WAIT;
            sFoes.runWait = 2 * FPS + Pack_Rand(2 * FPS);
        }
        break;
    }
}

/*
 * Front Armor: no damage from the front
 */
static void Foes_FrontArmor(PlayState* play, Player* link)
{
    s16 diff;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !Foes_Pending(a))
            continue;
        diff = a->yawTowardsPlayer - a->shape.rot.y;
        if (ABS(diff) > 0x3000)
            continue;
        Foes_Block(play, a);
        Pack_FloatText(&a->focus.pos, "BLOCK", 0xc0c0c0ff, 0);
    }
}

/* A steel breastplate in front of each enemy: bent back at the sides, a gold trim and star, rivets */
static void Foes_DrawArmor(PlayState* play)
{
    MtxF frame;
    Vec3f mid;
    f32 radius;
    f32 height;
    f32 w;
    f32 h;
    f32 z;
    f32 rim;

    K3_Begin(play, 0);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || a->xzDistToPlayer > 1200.f)
            continue;
        Foes_Size(a, &radius, &height);
        mid = a->world.pos;
        mid.y += height * 0.5f;
        K3_Frame(&frame, &mid, 0, a->shape.rot.y, 0, 1.f);
        h = height * 0.66f;
        w = radius * 1.3f;
        /* Broad enough for its height */
        if (w < h * 0.6f)
            w = h * 0.6f;
        z = radius * 0.8f + 6.f;
        rim = 2.f + h * 0.02f;
        K3_Part(K3_CUBE, &frame, 0.f, 0.f, z, w, h, 3.f, 0xc4ccdcff);
        K3_PartR(K3_CUBE, &frame, w * 0.66f, 0.f, z - w * 0.13f, 0, 0x1a00, 0, w * 0.42f, h * 0.92f, 3.f, 0xa8b0c4ff);
        K3_PartR(K3_CUBE, &frame, -w * 0.66f, 0.f, z - w * 0.13f, 0, -0x1a00, 0, w * 0.42f, h * 0.92f, 3.f, 0xa8b0c4ff);
        for (int k = -1; k <= 1; k += 2)
        {
            K3_Part(K3_CUBE, &frame, 0.f, k * h * 0.5f, z + 0.6f, w * 1.04f, rim, 4.5f, 0xe0b040ff);
            K3_PartR(K3_CUBE, &frame, w * 0.66f, k * h * 0.46f, z - w * 0.13f, 0, 0x1a00, 0, w * 0.44f, rim, 4.5f, 0xc89830ff);
            K3_PartR(K3_CUBE, &frame, -w * 0.66f, k * h * 0.46f, z - w * 0.13f, 0, -0x1a00, 0, w * 0.44f, rim, 4.5f, 0xc89830ff);
            K3_Part(K3_BALL, &frame, k * w * 0.4f, h * 0.38f, z + 1.8f, 3.6f, 3.6f, 3.f, 0xf0f4ffff);
            K3_Part(K3_BALL, &frame, k * w * 0.4f, -h * 0.38f, z + 1.8f, 3.6f, 3.6f, 3.f, 0xf0f4ffff);
        }
        K3_Part(K3_BALL, &frame, 0.f, h * 0.04f, z, w * 0.7f, h * 0.5f, 9.f, 0xd4dcecff);
        K3_Part(K3_STAR, &frame, 0.f, h * 0.04f, z + 5.5f, w * 0.42f, w * 0.42f, 3.f, 0xffd050ff);
    }
}

/*
 * Elemental Enemies: fire or ice, and a touch sets Link on fire or freezes him
 */
static void Foes_Elemental(PlayState* play, Player* link)
{
    FoeInfo* f;
    Vec3f pos;
    Vec3f vel;
    int spark;

    if (sFoes.touchCool)
        sFoes.touchCool--;
    spark = (++sFoes.particleTick & 3) == 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || a->xzDistToPlayer > 1500.f)
            continue;
        f = Foes_Info(play, a, 1);
        if (!f)
            continue;
        if (spark)
        {
            pos = a->focus.pos;
            pos.x += Pack_RandF(-20.f, 20.f);
            pos.y += Pack_RandF(-20.f, 10.f);
            pos.z += Pack_RandF(-20.f, 20.f);
            vel.x = 0.f;
            vel.z = 0.f;
            if (f->element == ELEMENT_FIRE)
            {
                vel.y = 1.5f;
                Pack_Particle(&pos, &vel, PART_FLAME, 14, 0xff8020ff);
            }
            else
            {
                vel.y = -0.5f;
                Pack_Particle(&pos, &vel, PART_STAR, 16, 0xc0f0ffff);
            }
        }
        if (!gChaosState.ctrl || sFoes.touchCool || a->xzDistToPlayer > 42.f
            || fabsf(a->world.pos.y - link->actor.world.pos.y) > 60.f)
            continue;
        sFoes.touchCool = TOUCH_COOL;
        if (f->element == ELEMENT_FIRE)
        {
            if (gSharedCustomSave.traps[TRAP_FIRE] < 255)
                gSharedCustomSave.traps[TRAP_FIRE]++;
        }
        else if (gSharedCustomSave.traps[TRAP_ICE] < 255)
            gSharedCustomSave.traps[TRAP_ICE]++;
    }
}

/*
 * The hooks
 */
static int Foes_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ENEMY_SHIELDS:
    case CHAOS_TWINS:
    case CHAOS_HUNGRY_ENEMIES:
    case CHAOS_SORE_LOSERS:
    case CHAOS_BOUNTY_TARGET:
    case CHAOS_PACK_TACTICS:
    case CHAOS_GRUDGE_HOLDER:
    case CHAOS_ADAPTIVE_ENEMIES:
    case CHAOS_REVENGE:
    case CHAOS_HIT_AND_RUN:
    case CHAOS_FRONT_ARMOR:
    case CHAOS_ELEMENTAL_ENEMIES:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_HEALERS:
        return Pack_EnemyCount(play) > 1;
    case CHAOS_HECKLERS:
        return Pack_PeopleCount(play) > 0;
    }
    return 1;
}

static void Foes_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_ENEMY_SHIELDS:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoes.info[i].shield = 0;
        /* The enemies already here get theirs */
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            FoeInfo* f;
            if (Pack_LiveEnemy(a) && (f = Foes_Info(play, a, 1)))
                f->shield = 1;
        }
        break;
    case CHAOS_TWINS:
        sFoes.twinCount = 0;
        break;
    case CHAOS_SORE_LOSERS:
        for (int i = 0; i < MAX_LOSERS; ++i)
            sFoes.losers[i].state = 0;
        break;
    case CHAOS_HECKLERS:
        sFoes.heckleWait = FPS;
        sFoes.heckleLeft = 0;
        for (int i = 0; i < MAX_ROCKS; ++i)
            sFoes.rocks[i].life = 0;
        break;
    case CHAOS_BOUNTY_TARGET:
        sFoes.bounty = NULL;
        sFoes.bountyWait = 0;
        if (link)
            Foes_BountyPick(play, link);
        break;
    case CHAOS_PACK_TACTICS:
        sFoes.tactics = TACTICS_GATHER;
        sFoes.readyCount = 0;
        sFoes.tacticsWait = 0;
        sFoes.tacticsTime = 0;
        break;
    case CHAOS_GRUDGE_HOLDER:
        sFoes.grudgeSet = 0;
        sFoes.grudge = NULL;
        sFoes.grudgeWait = 0;
        break;
    case CHAOS_HEALERS:
        sFoes.healWait = 2 * FPS;
        if (link)
            Foes_HealerPick(play, link);
        break;
    case CHAOS_ADAPTIVE_ENEMIES:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoes.info[i].level = 0;
        break;
    case CHAOS_REVENGE:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoes.info[i].rage = 0;
        break;
    case CHAOS_HIT_AND_RUN:
        sFoes.run = RUN_WAIT;
        sFoes.runWait = FPS;
        break;
    case CHAOS_ELEMENTAL_ENEMIES:
        sFoes.touchCool = 0;
        break;
    }
}

static void Foes_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ENEMY_SHIELDS:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoes.info[i].shield = 0;
        break;
    case CHAOS_TWINS:
        sFoes.twinCount = 0;
        break;
    case CHAOS_HUNGRY_ENEMIES:
        Foes_Shrink(play, GROW_HUNGRY);
        break;
    case CHAOS_REVENGE:
        Foes_Shrink(play, GROW_REVENGE);
        for (int i = 0; i < MAX_FOES; ++i)
        {
            sFoes.info[i].rage = 0;
            sFoes.info[i].bubble = 0;
        }
        break;
    case CHAOS_ADAPTIVE_ENEMIES:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoes.info[i].level = 0;
        break;
    case CHAOS_BOUNTY_TARGET:
        if (sFoes.bounty && Brawl_EnemyOk(play, sFoes.bounty) && sFoes.bounty->colChkInfo.health > sFoes.bountyHealth0)
            sFoes.bounty->colChkInfo.health = sFoes.bountyHealth0;
        sFoes.bounty = NULL;
        break;
    case CHAOS_PACK_TACTICS:
        sFoes.readyCount = 0;
        break;
    case CHAOS_GRUDGE_HOLDER:
        sFoes.grudge = NULL;
        sFoes.grudgeSet = 0;
        break;
    case CHAOS_HEALERS:
        sFoes.healer = NULL;
        break;
    case CHAOS_HIT_AND_RUN:
        sFoes.run = RUN_WAIT;
        break;
    }
}

static void Foes_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_ENEMY_SHIELDS))
        Foes_Shields(play, link);
    if (Pack_Running(CHAOS_FRONT_ARMOR))
        Foes_FrontArmor(play, link);
    if (Pack_Running(CHAOS_HEALERS))
        Foes_Healers(play, link);
    if (Pack_Running(CHAOS_TWINS))
        Foes_Twins(play, link);
    if (Pack_Running(CHAOS_HUNGRY_ENEMIES) && gChaosState.ctrl)
        Foes_Hungry(play, link);
    if (Pack_Running(CHAOS_SORE_LOSERS))
        Foes_Losers(play, link);
    if (Pack_Running(CHAOS_HECKLERS))
        Foes_Hecklers(play, link);
    if (Pack_Running(CHAOS_BOUNTY_TARGET))
        Foes_Bounty(play, link);
    if (Pack_Running(CHAOS_PACK_TACTICS))
        Foes_Tactics(play, link);
    if (Pack_Running(CHAOS_GRUDGE_HOLDER))
        Foes_Grudge(play, link);
    if (Pack_Running(CHAOS_ADAPTIVE_ENEMIES))
        Foes_Adaptive(play, link);
    if (Pack_Running(CHAOS_REVENGE))
        Foes_Revenge(play, link);
    if (Pack_Running(CHAOS_ADAPTIVE_ENEMIES) || Pack_Running(CHAOS_REVENGE))
        Foes_Faster(play, link);
    if (Pack_Running(CHAOS_HIT_AND_RUN))
        Foes_HitAndRun(play, link);
    if (Pack_Running(CHAOS_ELEMENTAL_ENEMIES))
        Foes_Elemental(play, link);
}

static void Foes_NewScene(void)
{
    /* Every enemy is new: what was kept about the old ones goes */
    for (int i = 0; i < MAX_FOES; ++i)
        sFoes.info[i].actor = NULL;
    sFoes.twinCount = 0;
    for (int i = 0; i < MAX_LOSERS; ++i)
        sFoes.losers[i].state = 0;
    for (int i = 0; i < MAX_ROCKS; ++i)
        sFoes.rocks[i].life = 0;
    sFoes.heckler = NULL;
    sFoes.heckleLeft = 0;
    sFoes.bounty = NULL;
    sFoes.readyCount = 0;
    sFoes.tactics = TACTICS_GATHER;
    sFoes.grudge = NULL;
    sFoes.grudgeTries = 0;
    sFoes.healer = NULL;
    sFoes.run = RUN_WAIT;
    sFoes.runner = NULL;
}

static void Foes_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_HECKLERS))
        Foes_DrawHecklers(play, dl);
    if (Pack_Running(CHAOS_BOUNTY_TARGET))
        Foes_DrawBounty(play, dl);
    if (Pack_Running(CHAOS_PACK_TACTICS))
        Foes_DrawTactics(play, dl);
    if (Pack_Running(CHAOS_GRUDGE_HOLDER))
        Foes_DrawGrudge(play, dl);
    if (Pack_Running(CHAOS_HEALERS))
        Foes_DrawHealer(play, dl);
    if (Pack_Running(CHAOS_REVENGE))
        Foes_DrawRevenge(play, dl);
}

static int Foes_WantsLink(void)
{
    return (Pack_Running(CHAOS_TWINS) && sFoes.twinCount) || Pack_Running(CHAOS_ENEMY_SHIELDS) || Pack_Running(CHAOS_FRONT_ARMOR)
        || Pack_Running(CHAOS_SORE_LOSERS) || Pack_Running(CHAOS_HECKLERS);
}

/* The shields, armor, cuccos and rocks: 3D things in the world (chaos_3d.h) */
static void Foes_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_ENEMY_SHIELDS))
        Foes_DrawShields(play);
    if (Pack_Running(CHAOS_FRONT_ARMOR))
        Foes_DrawArmor(play);
    if (Pack_Running(CHAOS_SORE_LOSERS))
        Foes_DrawLosers(play);
    if (Pack_Running(CHAOS_HECKLERS))
        Foes_DrawRocks(play);
}

static void Foes_LinkMatrix(Actor* link, PlayState* play)
{
    if (Pack_Running(CHAOS_TWINS) && sFoes.twinCount)
        Foes_DrawTwins(link, play);
}

const BrawlPart kBrawlFoes = {
    Foes_CanPick,
    Foes_Start,
    Foes_End,
    Foes_Update,
    Foes_NewScene,
    NULL,
    Foes_DrawHud,
    Foes_WantsLink,
    Foes_LinkMatrix,
    NULL,
    Foes_DrawWorld,
};
