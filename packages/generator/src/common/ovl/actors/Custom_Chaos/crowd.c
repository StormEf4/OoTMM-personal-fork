/*
 * Fork: Chaos Mode, how enemies, people, animals and pots behave and look.
 *
 * How they look: between the frame's update and its drawing
 * (ChaosCrowd_PreDraw) an actor's position, rotation or draw function can be
 * changed for the picture only, and it is put back right after
 * (ChaosCrowd_PostDraw): spinning, hopping, hidden, drawn as a pot...
 *
 * How they behave: freezing uses the game's own Actor.freezeTimer (an actor
 * with it set skips its update, as one a Deku Nut stuns). People that are
 * hidden or moved away are put back when the effect ends. What this file
 * spawns (a dog, dancing cuccos) only appears where the scene has its model
 * loaded, and goes away when the effect ends.
 */
#include "chaos_local.h"
#include <combo/effect.h>

/* A pot of its own for Prop Hunt, and the tints (chaos_3d.h) */
#define K3_SOME
#define K3_WITH_POT
#include "chaos_3d.inc"

#define MAX_SAVED       64
#define MAX_PEOPLE      24
#define MAX_SLIDERS     32
#define MAX_TROUPE      6
#define MAX_GOLD        24
#define MAX_TINTED      32
#define SCREEN_W        320

#define RIOT_DAMAGE     8               /* Half a heart */
#define HOLE_RANGE      600.f

#if defined(GAME_OOT)
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.status[slot].segment)
# define ACTOR_DOG      ACTOR_EN_DOG
# define DOG_PARAMS     0x0ef0          /* No path, not the lost dog */
#else
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.slots[slot].segment)
# define ACTOR_DOG      ACTOR_EN_DG
# define DOG_PARAMS     0xfc00          /* No path */
#endif

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

/* What was changed for the picture only */
typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
    void*   draw;
}
CrowdSaved;

/* Drawn tinted for the picture (Crowd_TintDraw), its own draw inside */
typedef struct
{
    Actor*          actor;
    ActorDrawFunc   draw;
    u8              tint;
}
CrowdTinted;

enum
{
    TINT_GOLD,
    TINT_HEAT,
};

/* People: hidden (Ghost Town) or brought over (You Are Famous) */
typedef struct
{
    Actor*  actor;
    s16     id;
    Vec3f   pos;
    s16     yaw;
    u8      attention;
}
CrowdPerson;

typedef struct
{
    Actor*  actor;
    s16     id;
    f32     vx;
    f32     vz;
}
CrowdSlider;

static struct
{
    CrowdSaved      saved[MAX_SAVED];
    u8              savedCount;

    CrowdPerson     people[MAX_PEOPLE];
    u8              peopleCount;
    u8              peopleEffect;   /* The effect that took them */

    CrowdSlider     sliders[MAX_SLIDERS];
    u8              sliderCount;

    /* Prop Hunt: a pot of the scene, drawn in each enemy's place */
    Actor*          pot;
    ActorDrawFunc   potDraw;
    void*           potSegment;

    /* Wanted */
    u8              stars;
    u8              clones;

    /* Spawned: a dog, a ring of cuccos */
    Actor*          dog;
    Actor*          troupe[MAX_TROUPE];

    u8              riotWait;
    u16             potsAge;

    /* Black Hole */
    Vec3f           hole;

    /* Midas Touch: enemies turned gold */
    Actor*          gold[MAX_GOLD];
    s16             goldId[MAX_GOLD];
    u8              goldCount;

    CrowdTinted     tinted[MAX_TINTED];
    u8              tintedCount;
}
sCrowd;

/* Gold: a gold glare and gold light; Heat Vision: glowing orange */
static Lights1 sCrowdGoldLights = gdSPDefLights1(0x70, 0x50, 0x08, 0xff, 0xd0, 0x40, 0x28, 0x50, 0x28);
static Lights1 sCrowdHeatLights = gdSPDefLights1(0xc0, 0x50, 0x00, 0xff, 0x90, 0x10, 0x28, 0x50, 0x28);

/* Wanted: enemies that can be copied next to Link (their model is loaded,
 * since one is there) */
static const u16 kClones[] = {
    ACTOR_EN_FIREFLY,
    ACTOR_EN_SKB,
    ACTOR_EN_WF,
    ACTOR_EN_TITE,
    ACTOR_EN_BB,
    ACTOR_EN_RD,
    ACTOR_EN_DEKUBABA,
    ACTOR_EN_ST,
    ACTOR_EN_RR,
    ACTOR_EN_SB,
    ACTOR_EN_CROW,
#if defined(GAME_OOT)
    ACTOR_EN_DODOJR,
#else
    ACTOR_EN_SLIME,
    ACTOR_EN_BAT,
    ACTOR_EN_MKK,
#endif
};

/* Jumpy Pots and Flying Pots */
static const u16 kPots[] = {
    ACTOR_OBJ_TSUBO,
    ACTOR_OBJ_KIBAKO,
    ACTOR_OBJ_KIBAKO2,
    ACTOR_EN_ISHI,
#if defined(GAME_MM)
    ACTOR_OBJ_TARU,
    ACTOR_OBJ_FLOWERPOT,
#endif
};

/*
 * Helpers
 */
static int Crowd_InList(u16 id, const u16* list, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (list[i] == id)
            return 1;
    }
    return 0;
}

static int Crowd_Exists(PlayState* play, Actor* actor)
{
    if (!actor)
        return 0;
    for (Actor* a = play->actorCtx.actors[actor->category < ACTORCAT_MAX ? actor->category : 0].first; a; a = a->next)
    {
        if (a == actor)
            return a->update != NULL;
    }
    return 0;
}

static int Crowd_ObjectLoaded(PlayState* play, s16 objectId)
{
    int slot;

    slot = Object_GetSlot(&play->objectCtx, objectId);
    return slot >= 0 && Object_IsLoaded(&play->objectCtx, slot);
}

static Actor* Crowd_Find(PlayState* play, int cat, u16 id)
{
    for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
    {
        if (a->id == id && a->update)
            return a;
    }
    return NULL;
}

/* A person or an animal */
static int Crowd_IsPerson(Actor* a)
{
    return a->update && (a->category == ACTORCAT_NPC || a->id == ACTOR_EN_NIW);
}

static void Crowd_Freeze(Actor* a)
{
    if (a->freezeTimer < 2)
        a->freezeTimer = 2;
}

static void Crowd_FreezeAll(PlayState* play, int cat)
{
    for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
    {
        if (a->update)
            Crowd_Freeze(a);
    }
}

static CrowdSaved* Crowd_Save(Actor* a)
{
    CrowdSaved* s;

    for (int i = 0; i < sCrowd.savedCount; ++i)
    {
        if (sCrowd.saved[i].actor == a)
            return &sCrowd.saved[i];
    }
    if (sCrowd.savedCount >= MAX_SAVED)
        return NULL;
    s = &sCrowd.saved[sCrowd.savedCount++];
    s->actor = a;
    s->pos = a->world.pos;
    s->rot = a->shape.rot;
    s->draw = a->draw;
    return s;
}

/* A spot on a circle around Link */
static void Crowd_Around(Player* link, s16 angle, f32 radius, Vec3f* out)
{
    out->x = link->actor.world.pos.x + radius * Math_SinS(angle);
    out->y = link->actor.world.pos.y;
    out->z = link->actor.world.pos.z + radius * Math_CosS(angle);
}

/* Moves `a` up to `step` toward `to` (on the ground plane), facing that way */
static void Crowd_Walk(Actor* a, const Vec3f* to, f32 step)
{
    f32 d;
    s16 yaw;

    d = Math_Vec3f_DistXZ(&a->world.pos, to);
    if (d < 1.f)
        return;
    if (step > d)
        step = d;
    yaw = Math_Vec3f_Yaw(&a->world.pos, to);
    a->world.pos.x += step * Math_SinS(yaw);
    a->world.pos.z += step * Math_CosS(yaw);
    a->world.rot.y = a->shape.rot.y = yaw;
}

/*
 * People: hidden or brought over, and put back
 */
static void Crowd_PeopleRestore(PlayState* play)
{
    CrowdPerson* p;

    for (int i = 0; i < sCrowd.peopleCount; ++i)
    {
        p = &sCrowd.people[i];
        if (!Crowd_Exists(play, p->actor) || p->actor->id != p->id)
            continue;
        if (sCrowd.peopleEffect == CHAOS_GHOST_TOWN)
            p->actor->flags |= p->attention;
        else
        {
            p->actor->world.pos = p->pos;
            p->actor->prevPos = p->pos;
            p->actor->world.rot.y = p->actor->shape.rot.y = p->yaw;
        }
    }
    sCrowd.peopleCount = 0;
}

static int Crowd_PersonIndex(PlayState* play, Actor* a)
{
    CrowdPerson* p;

    for (int i = 0; i < sCrowd.peopleCount; ++i)
    {
        if (sCrowd.people[i].actor == a)
            return i;
    }
    if (sCrowd.peopleCount >= MAX_PEOPLE)
        return -1;
    p = &sCrowd.people[sCrowd.peopleCount];
    p->actor = a;
    p->id = a->id;
    p->pos = a->world.pos;
    p->yaw = a->shape.rot.y;
    p->attention = a->flags & ACTOR_FLAG_ATTENTION_ENABLED;
    return sCrowd.peopleCount++;
}

static void Crowd_GhostTown(PlayState* play)
{
    for (int cat = ACTORCAT_NPC; cat <= ACTORCAT_PROP; cat += ACTORCAT_PROP - ACTORCAT_NPC)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (!Crowd_IsPerson(a) || Crowd_PersonIndex(play, a) < 0)
                continue;
            /* Gone: not updated (no talking, no bumping into them), not targeted */
            Crowd_Freeze(a);
            a->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
        }
    }
}

static void Crowd_Famous(PlayState* play, Player* link)
{
    Vec3f to;
    int i;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (!a->update)
            continue;
        i = Crowd_PersonIndex(play, a);
        if (i < 0)
            continue;
        /* Each to their own spot around Link, the ring turning slowly */
        Crowd_Around(link, (s16)(i * 0x2800 + gChaosState.ticks * 0x60), 80.f + (i & 3) * 25.f, &to);
        Crowd_Walk(a, &to, 6.f);
    }
}

/* Riot: touching anyone hurts */
static void Crowd_Riot(PlayState* play, Player* link)
{
    s16 health;

    if (sCrowd.riotWait)
    {
        sCrowd.riotWait--;
        return;
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (!a->update || a->xzDistToPlayer > 40.f || a->yDistanceFromLink > 60.f || a->yDistanceFromLink < -60.f)
            continue;
        link->actor.colChkInfo.damage = 0;
        Player_ApplyDamage(play, link, 0x02, 6.f, 4.f, Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos), 20);
        health = gSave.info.playerData.health - RIOT_DAMAGE;
        gSave.info.playerData.health = (health < 0) ? 0 : health;
        sCrowd.riotWait = FPS;
        return;
    }
}

/*
 * Enemies
 */

/* Slidy Enemies: an enemy's real speed only slowly follows the one it wants */
static void Crowd_Slide(PlayState* play)
{
    CrowdSlider* s;
    f32 dx;
    f32 dz;
    f32 cx;
    f32 cz;
    int i;

    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a) || a->freezeTimer)
            continue;
        for (i = 0; i < sCrowd.sliderCount; ++i)
        {
            if (sCrowd.sliders[i].actor == a && sCrowd.sliders[i].id == a->id)
                break;
        }
        dx = a->world.pos.x - a->prevPos.x;
        dz = a->world.pos.z - a->prevPos.z;
        if (i == sCrowd.sliderCount)
        {
            if (sCrowd.sliderCount >= MAX_SLIDERS)
                continue;
            s = &sCrowd.sliders[sCrowd.sliderCount++];
            s->actor = a;
            s->id = a->id;
            s->vx = dx;
            s->vz = dz;
            continue;
        }
        s = &sCrowd.sliders[i];
        s->vx += (dx - s->vx) * 0.06f;
        s->vz += (dz - s->vz) * 0.06f;
        cx = s->vx - dx;
        cz = s->vz - dz;
        if (cx > 12.f) cx = 12.f;
        if (cx < -12.f) cx = -12.f;
        if (cz > 12.f) cz = 12.f;
        if (cz < -12.f) cz = -12.f;
        a->world.pos.x += cx;
        a->world.pos.z += cz;
    }
}

/* Wanted: how many stars are lit. The fifth at five eighths of its time */
int ChaosCrowd_WantedStars(void)
{
    ChaosSlot* slot;
    int stars;

    slot = ChaosFx_Slot(CHAOS_WANTED);
    if (!slot || !slot->total)
        return 0;
    stars = (int)(slot->total - slot->left) * 8 / slot->total + 1;
    return (stars > 5) ? 5 : stars;
}

static void Crowd_WantedSpawn(PlayState* play, Player* link)
{
    Actor* model;
    int spawned;
    s16 angle;

    /* A copy of an enemy that is here, or else what Ambush! brings */
    model = NULL;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (ChaosFx_LiveEnemy(a) && Crowd_InList(a->id, kClones, ARRAY_COUNT(kClones)))
        {
            model = a;
            break;
        }
    }
    spawned = 0;
    if (model && sCrowd.clones < 10)
    {
        for (int i = 0; i < 2; ++i)
        {
            angle = (s16)Rand_Next();
            if (Actor_Spawn(&play->actorCtx, play, model->id,
                link->actor.world.pos.x + 150.f * Math_SinS(angle),
                link->actor.world.pos.y + 20.f,
                link->actor.world.pos.z + 150.f * Math_CosS(angle),
                0, angle + 0x8000, 0, model->params))
            {
                spawned++;
                sCrowd.clones++;
            }
        }
    }
    if (!spawned)
        ChaosWorld_Fire(play, link, CHAOS_AMBUSH);
}

static void Crowd_Wanted(PlayState* play, Player* link)
{
    int stars;
    f32 extra;
    f32 dx;
    f32 dz;

    stars = ChaosCrowd_WantedStars();
    if (stars > sCrowd.stars)
    {
        sCrowd.stars = stars;
        PlaySound(SFX_ALARM);
        Crowd_WantedSpawn(play, link);
    }

    /* Faster: a fifth more of their own movement for each star */
    extra = stars * 0.2f;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a) || a->freezeTimer)
            continue;
        dx = (a->world.pos.x - a->prevPos.x) * extra;
        dz = (a->world.pos.z - a->prevPos.z) * extra;
        if (dx * dx + dz * dz > 64.f)
            continue;
        a->world.pos.x += dx;
        a->world.pos.z += dz;
    }
}

/* Scaredy Cats: enemies near Link are pushed away */
static void Crowd_Scared(PlayState* play, Player* link)
{
    s16 yaw;
    f32 push;

    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a) || a->xzDistToPlayer > 250.f)
            continue;
        yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
        push = 6.f * (1.f - a->xzDistToPlayer / 250.f) + 1.f;
        a->world.pos.x += push * Math_SinS(yaw);
        a->world.pos.z += push * Math_CosS(yaw);
    }
}

/*
 * Spawned: the dog and the cuccos
 */
static void Crowd_Doggo(PlayState* play, Player* link)
{
    Vec3f to;

    if (!Crowd_Exists(play, sCrowd.dog))
    {
        sCrowd.dog = NULL;
        return;
    }
    /* A little behind Link */
    Crowd_Around(link, link->actor.shape.rot.y + 0x6000, 60.f, &to);
    if (Math_Vec3f_DistXZ(&sCrowd.dog->world.pos, &to) > 20.f)
        Crowd_Walk(sCrowd.dog, &to, (sCrowd.dog->xzDistToPlayer > 250.f) ? 12.f : 5.f);
}

static void Crowd_Troupe(PlayState* play, Player* link)
{
    Actor* niw;
    Vec3f to;
    s16 angle;

    for (int i = 0; i < MAX_TROUPE; ++i)
    {
        niw = sCrowd.troupe[i];
        if (!Crowd_Exists(play, niw))
        {
            sCrowd.troupe[i] = NULL;
            continue;
        }
        angle = (s16)(gChaosState.ticks * 0x300 + i * (0x10000 / MAX_TROUPE));
        Crowd_Around(link, angle, 90.f, &to);
        niw->world.pos.x = to.x;
        niw->world.pos.z = to.z;
        niw->world.pos.y = link->actor.world.pos.y + fabsf(Math_SinS((s16)(gChaosState.ticks * 0xc00 + i * 0x2000))) * 25.f;
        niw->velocity.y = 0.f;
        niw->world.rot.y = niw->shape.rot.y = angle + 0x4000;
    }
}

static void Crowd_KillSpawned(PlayState* play, int effect)
{
    if (effect == CHAOS_DOGGO)
    {
        if (Crowd_Exists(play, sCrowd.dog))
            Actor_Kill(sCrowd.dog);
        sCrowd.dog = NULL;
    }
    if (effect == CHAOS_DANCE_TROUPE)
    {
        for (int i = 0; i < MAX_TROUPE; ++i)
        {
            if (Crowd_Exists(play, sCrowd.troupe[i]))
                Actor_Kill(sCrowd.troupe[i]);
            sCrowd.troupe[i] = NULL;
        }
    }
}

/*
 * Black Hole: it pulls in enemies, pots and what lies around
 */
static void Crowd_BlackHole(PlayState* play)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_MISC, ACTORCAT_EXPLOSIVE };
    f32 d;
    f32 step;
    s16 yaw;

    for (int i = 0; i < ARRAY_COUNT(kCats); ++i)
    {
        for (Actor* a = play->actorCtx.actors[kCats[i]].first; a; a = a->next)
        {
            if (!a->update)
                continue;
            d = Math_Vec3f_DistXZ(&a->world.pos, &sCrowd.hole);
            if (d > HOLE_RANGE || d < 20.f)
                continue;
            step = 3.f + 7.f * (1.f - d / HOLE_RANGE);
            yaw = Math_Vec3f_Yaw(&a->world.pos, &sCrowd.hole);
            a->world.pos.x += step * Math_SinS(yaw);
            a->world.pos.z += step * Math_CosS(yaw);
        }
    }
}

/* Drawn over the picture where the orb is: no depth, it is a hole in the world */
static void Crowd_DrawHole(PlayState* play, Gfx** dl)
{
    MtxF* m;
    Vec3f* p;
    f32 x;
    f32 y;
    f32 w;
    int cx;
    int cy;
    int r;
    int half;
    f32 pulse;

    m = &play->viewProjectionMtxF;
    p = &sCrowd.hole;
    w = m->ww + p->x * m->wx + p->y * m->wy + p->z * m->wz;
    if (w < 10.f)
        return;
    x = m->xw + p->x * m->xx + p->y * m->xy + p->z * m->xz;
    y = m->yw + p->x * m->yx + p->y * m->yy + p->z * m->yz;
    cx = (int)(160.f + x / w * 160.f);
    cy = (int)(120.f - y / w * 120.f);
    pulse = 1.f + Math_SinS((s16)(gChaosState.ticks * 0x900)) * 0.1f;
    r = (int)(35.f * 280.f / w * pulse);
    if (r < 3)
        r = 3;
    if (r > 90)
        r = 90;
    if (cx < -r || cx > SCREEN_W + r || cy < -r || cy > 240 + r)
        return;

    Draw_Init2D(dl);
    gDPPipeSync((*dl)++);
    gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    for (int pass = 0; pass < 2; ++pass)
    {
        int rr = pass ? r : r + r / 3 + 2;

        if (pass)
        {
            gDPSetPrimColor((*dl)++, 0, 0, 0, 0, 0, 255);
        }
        else
        {
            gDPSetPrimColor((*dl)++, 0, 0, 140, 40, 200, 110);
        }
        for (int dy = -rr; dy < rr; dy += 2)
        {
            half = (int)sqrtf((f32)(rr * rr - dy * dy));
            if (cy + dy < 0 || cy + dy >= 240)
                continue;
            gDPFillRectangle((*dl)++, (cx - half < 0) ? 0 : cx - half, cy + dy, (cx + half > SCREEN_W) ? SCREEN_W : cx + half, cy + dy + 2);
        }
    }
}

/*
 * Prop Hunt: an enemy drawn as the scene's pot (the pot's draw only uses its
 * params and its model's segment), or as a pot of its own where the scene
 * has none
 */
static void Crowd_PotDraw(Actor* actor, PlayState* play)
{
    MtxF f;
    f32 s;

    if (!sCrowd.potDraw || !Crowd_Exists(play, sCrowd.pot))
    {
        K3_Frame(&f, &actor->world.pos, 0, actor->shape.rot.y, 0, 1.f);
        K3_Begin(play, 0);
        K3_Part(K3_POT, &f, 0.f, 16.f, 0.f, 28.f, 32.f, 28.f, 0xc8784cff);
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    gSPSegment(POLY_OPA_DISP++, 0x06, sCrowd.potSegment);
    gSPSegment(POLY_XLU_DISP++, 0x06, sCrowd.potSegment);
    CLOSE_DISPS();
    /* The pot's own size, whatever the enemy's */
    s = (actor->scale.x != 0.f) ? sCrowd.pot->scale.x / actor->scale.x : 1.f;
    Matrix_Scale(s, s, s, MTXMODE_APPLY);
    sCrowd.potDraw(sCrowd.pot, play);
}

/*
 * Tints: an actor drawn gold (Midas Touch) or glowing (Heat Vision), the way
 * the game flashes one it hurts
 */
static void Crowd_TintDraw(Actor* actor, PlayState* play)
{
    CrowdTinted* t;

    t = NULL;
    for (int i = 0; i < sCrowd.tintedCount; ++i)
    {
        if (sCrowd.tinted[i].actor == actor)
        {
            t = &sCrowd.tinted[i];
            break;
        }
    }
    if (!t)
        return;
    if (t->tint == TINT_GOLD)
        K3_Tint(play, 255, 200, 40, 1500, &sCrowdGoldLights);
    else
        K3_Tint(play, 255, 110, 0, 1300, &sCrowdHeatLights);
    t->draw(actor, play);
    K3_TintEnd(play);
}

static void Crowd_Tint(Actor* a, int tint)
{
    CrowdTinted* t;

    if (!a->draw || a->draw == (void*)Crowd_TintDraw || sCrowd.tintedCount >= MAX_TINTED || !Crowd_Save(a))
        return;
    t = &sCrowd.tinted[sCrowd.tintedCount++];
    t->actor = a;
    t->draw = (ActorDrawFunc)a->draw;
    t->tint = tint;
    a->draw = (void*)Crowd_TintDraw;
}

static int Crowd_IsGold(Actor* a)
{
    for (int i = 0; i < sCrowd.goldCount; ++i)
    {
        if (sCrowd.gold[i] == a && sCrowd.goldId[i] == a->id)
            return 1;
    }
    return 0;
}

/* Midas Touch: an enemy Link hits stays gold while the effect lasts */
void ChaosCrowd_Gild(Actor* a)
{
    if (Crowd_IsGold(a) || sCrowd.goldCount >= MAX_GOLD)
        return;
    sCrowd.gold[sCrowd.goldCount] = a;
    sCrowd.goldId[sCrowd.goldCount] = a->id;
    sCrowd.goldCount++;
}

static int Crowd_FindPot(PlayState* play)
{
    Actor* pot;

    pot = Crowd_Find(play, ACTORCAT_PROP, ACTOR_OBJ_TSUBO);
    if (!pot || !pot->draw || pot->objectSlot < 0 || !Object_IsLoaded(&play->objectCtx, pot->objectSlot))
        return 0;
    sCrowd.pot = pot;
    sCrowd.potDraw = (ActorDrawFunc)pot->draw;
    sCrowd.potSegment = OBJ_SEGMENT(play, pot->objectSlot);
    return 1;
}

/*
 * The hooks
 */
int ChaosCrowd_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SCAREDY_CATS:
    case CHAOS_SPINNING_ENEMIES:
    case CHAOS_JUMP_JUMP:
    case CHAOS_SLIDY_ENEMIES:
    case CHAOS_INVISIBLE_ENEMIES:
    case CHAOS_RAGDOLL:
        return ChaosFx_EnemyCount(play) > 0;
    case CHAOS_PROP_HUNT:
        return ChaosFx_EnemyCount(play) > 0;
    case CHAOS_GHOST_TOWN:
    case CHAOS_RIOT:
    case CHAOS_FAMOUS:
        return play->actorCtx.actors[ACTORCAT_NPC].first != NULL;
    case CHAOS_DOGGO:
        return Crowd_ObjectLoaded(play, OBJECT_DOG);
    case CHAOS_DANCE_TROUPE:
        return Crowd_ObjectLoaded(play, OBJECT_NIW);
#if defined(GAME_MM)
    case CHAOS_BEES:
        return Crowd_ObjectLoaded(play, OBJECT_BEE);
#endif
    }
    return 1;
}

void ChaosCrowd_Start(PlayState* play, int effect)
{
    Player* link;
    s16 angle;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_GHOST_TOWN:
    case CHAOS_FAMOUS:
        sCrowd.peopleCount = 0;
        sCrowd.peopleEffect = effect;
        break;
    case CHAOS_WANTED:
        sCrowd.stars = 0;
        sCrowd.clones = 0;
        break;
    case CHAOS_SLIDY_ENEMIES:
        sCrowd.sliderCount = 0;
        break;
    case CHAOS_JUMPY_POTS:
    case CHAOS_FLYING_POTS:
        sCrowd.potsAge = 0;
        break;
    case CHAOS_RAGDOLL:
        if (link && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
            ChaosLink_Trip(play, link);
        break;
    case CHAOS_BLACK_HOLE:
        if (link)
        {
            angle = link->actor.shape.rot.y;
            sCrowd.hole.x = link->actor.world.pos.x + 160.f * Math_SinS(angle);
            sCrowd.hole.y = link->actor.world.pos.y + 50.f;
            sCrowd.hole.z = link->actor.world.pos.z + 160.f * Math_CosS(angle);
        }
        break;
    case CHAOS_DOGGO:
        if (link && Crowd_ObjectLoaded(play, OBJECT_DOG))
        {
            angle = link->actor.shape.rot.y + 0x8000;
            sCrowd.dog = Actor_Spawn(&play->actorCtx, play, ACTOR_DOG,
                link->actor.world.pos.x + 80.f * Math_SinS(angle), link->actor.world.pos.y + 10.f,
                link->actor.world.pos.z + 80.f * Math_CosS(angle), 0, link->actor.shape.rot.y, 0, DOG_PARAMS);
        }
        break;
    case CHAOS_DANCE_TROUPE:
        if (link && Crowd_ObjectLoaded(play, OBJECT_NIW))
        {
            for (int i = 0; i < MAX_TROUPE; ++i)
            {
                Vec3f to;

                Crowd_Around(link, (s16)(i * (0x10000 / MAX_TROUPE)), 90.f, &to);
                sCrowd.troupe[i] = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_NIW, to.x, to.y + 10.f, to.z, 0, 0, 0, 0);
            }
        }
        break;
    }
}

void ChaosCrowd_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_GHOST_TOWN:
    case CHAOS_FAMOUS:
        if (sCrowd.peopleEffect == effect)
            Crowd_PeopleRestore(play);
        break;
    case CHAOS_DOGGO:
    case CHAOS_DANCE_TROUPE:
        Crowd_KillSpawned(play, effect);
        break;
    case CHAOS_MIDAS_TOUCH:
        sCrowd.goldCount = 0;
        break;
    }
}

int ChaosCrowd_Fire(PlayState* play, Player* link, int effect)
{
    Vec3f pos;
    s16 angle;
    f32 dist;

    switch (effect)
    {
    case CHAOS_FISH_RAIN:
        for (int i = 0; i < 8; ++i)
        {
            angle = (s16)Rand_Next();
            dist = ChaosFx_RandF(30.f, 200.f);
            pos.x = link->actor.world.pos.x + dist * Math_SinS(angle);
            pos.y = link->actor.world.pos.y + ChaosFx_RandF(200.f, 320.f);
            pos.z = link->actor.world.pos.z + dist * Math_CosS(angle);
            Actor_Spawn(&play->actorCtx, play, ACTOR_EN_FISH, pos.x, pos.y, pos.z, 0, angle, 0, 0);
        }
        return 1;
#if defined(GAME_MM)
    case CHAOS_BEES:
        if (Crowd_ObjectLoaded(play, OBJECT_BEE))
        {
            for (int i = 0; i < 5; ++i)
            {
                angle = (s16)(link->actor.shape.rot.y + i * (0x10000 / 5));
                Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BEE,
                    link->actor.world.pos.x + 120.f * Math_SinS(angle), link->actor.world.pos.y + 60.f,
                    link->actor.world.pos.z + 120.f * Math_CosS(angle), 0, angle + 0x8000, 0, 0);
            }
        }
        return 1;
#endif
    }
    return -1;
}

void ChaosCrowd_Update(PlayState* play, Player* link)
{
    int odd;

    if (!gChaosState.ctrl)
        return;

    if (ChaosFx_Running(CHAOS_GHOST_TOWN))
        Crowd_GhostTown(play);
    else if (ChaosFx_Running(CHAOS_FAMOUS))
        Crowd_Famous(play, link);
    if (ChaosFx_Running(CHAOS_RIOT))
        Crowd_Riot(play, link);

    if (ChaosFx_Running(CHAOS_STOP_AND_STARE))
    {
        Crowd_FreezeAll(play, ACTORCAT_ENEMY);
        Crowd_FreezeAll(play, ACTORCAT_NPC);
    }
    if (ChaosFx_Running(CHAOS_RAGDOLL))
        Crowd_FreezeAll(play, ACTORCAT_ENEMY);
    if (ChaosFx_Running(CHAOS_SLIDY_ENEMIES))
        Crowd_Slide(play);
    if (ChaosFx_Running(CHAOS_WANTED))
        Crowd_Wanted(play, link);
    if (ChaosFx_Running(CHAOS_SCAREDY_CATS))
        Crowd_Scared(play, link);
    if (ChaosFx_Running(CHAOS_DOGGO))
        Crowd_Doggo(play, link);
    if (ChaosFx_Running(CHAOS_DANCE_TROUPE))
        Crowd_Troupe(play, link);
    if (ChaosFx_Running(CHAOS_BLACK_HOLE))
        Crowd_BlackHole(play);
    if (ChaosFx_Running(CHAOS_JUMPY_POTS) || ChaosFx_Running(CHAOS_FLYING_POTS))
        sCrowd.potsAge++;

    if (ChaosFx_Running(CHAOS_BULLET_TIME))
    {
        /* Everyone else skips every other frame (Link: link.c) */
        odd = gChaosState.ticks & 1;
        for (int cat = 0; cat < ACTORCAT_MAX && odd; ++cat)
        {
            if (cat != ACTORCAT_PLAYER)
                Crowd_FreezeAll(play, cat);
        }
    }
}

void ChaosCrowd_NewScene(void)
{
    sCrowd.savedCount = 0;
    sCrowd.peopleCount = 0;
    sCrowd.sliderCount = 0;
    sCrowd.dog = NULL;
    sCrowd.pot = NULL;
    sCrowd.potDraw = NULL;
    sCrowd.goldCount = 0;
    sCrowd.tintedCount = 0;
    for (int i = 0; i < MAX_TROUPE; ++i)
        sCrowd.troupe[i] = NULL;
}

/* For the picture only, put back by ChaosCrowd_PostDraw */
void ChaosCrowd_PreDraw(PlayState* play)
{
    CrowdSaved* s;
    Player* link;
    int i;
    f32 lift;

    sCrowd.savedCount = 0;
    sCrowd.tintedCount = 0;
    link = GET_PLAYER(play);
    if (!link)
        return;

    /* Enemies */
    if (ChaosFx_Running(CHAOS_PROP_HUNT) && !Crowd_FindPot(play))
        sCrowd.potDraw = NULL;
    i = 0;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next, ++i)
    {
        if (!a->update || !a->draw)
            continue;
        if (!(ChaosFx_Running(CHAOS_SPINNING_ENEMIES) || ChaosFx_Running(CHAOS_JUMP_JUMP) || ChaosFx_Running(CHAOS_INVISIBLE_ENEMIES)
            || ChaosFx_Running(CHAOS_PROP_HUNT) || ChaosFx_Running(CHAOS_SCAREDY_CATS) || ChaosFx_Running(CHAOS_STOP_AND_STARE)
            || ChaosFx_Running(CHAOS_RAGDOLL)))
            break;
        s = Crowd_Save(a);
        if (!s)
            break;
        if (ChaosFx_Running(CHAOS_INVISIBLE_ENEMIES))
            a->draw = NULL;
        else if (ChaosFx_Running(CHAOS_PROP_HUNT))
            a->draw = (void*)Crowd_PotDraw;
        if (ChaosFx_Running(CHAOS_SPINNING_ENEMIES))
            a->shape.rot.y += (s16)(gChaosState.ticks * 0x1400 + i * 0x3000);
        if (ChaosFx_Running(CHAOS_STOP_AND_STARE))
            a->shape.rot.y = a->yawTowardsPlayer;
        else if (ChaosFx_Running(CHAOS_SCAREDY_CATS) && a->xzDistToPlayer < 300.f)
            a->shape.rot.y = a->yawTowardsPlayer + 0x8000;
        if (ChaosFx_Running(CHAOS_JUMP_JUMP))
            a->world.pos.y += fabsf(Math_SinS((s16)(gChaosState.ticks * 0x900 + i * 0x2400))) * 40.f;
        if (ChaosFx_Running(CHAOS_RAGDOLL))
        {
            a->shape.rot.z += 0x4000;
            a->world.pos.y += 8.f;
        }
    }

    /* Gold (Midas Touch) and warm bodies (Heat Vision): Link glows too */
    if (ChaosFx_Running(CHAOS_HEAT_VISION) || sCrowd.goldCount)
    {
        for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
        {
            if (!a->update)
                continue;
            if (ChaosFx_Running(CHAOS_HEAT_VISION))
                Crowd_Tint(a, TINT_HEAT);
            else if (Crowd_IsGold(a))
                Crowd_Tint(a, TINT_GOLD);
        }
        if (ChaosFx_Running(CHAOS_HEAT_VISION))
            Crowd_Tint(&link->actor, TINT_HEAT);
    }

    /* People and animals */
    if (gChaosState.ctrl && (ChaosFx_Running(CHAOS_GHOST_TOWN) || ChaosFx_Running(CHAOS_STOP_AND_STARE) || ChaosFx_Running(CHAOS_FAMOUS)))
    {
        for (int cat = ACTORCAT_NPC; cat <= ACTORCAT_PROP; cat += ACTORCAT_PROP - ACTORCAT_NPC)
        {
            for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
            {
                if (!Crowd_IsPerson(a) || !a->draw)
                    continue;
                s = Crowd_Save(a);
                if (!s)
                    break;
                if (ChaosFx_Running(CHAOS_GHOST_TOWN))
                    a->draw = NULL;
                else if (a->category == ACTORCAT_NPC)
                    a->shape.rot.y = a->yawTowardsPlayer;
            }
        }
    }

    /* Pots, crates and rocks */
    if (ChaosFx_Running(CHAOS_JUMPY_POTS) || ChaosFx_Running(CHAOS_FLYING_POTS))
    {
        lift = sCrowd.potsAge * 4.f;
        if (lift > 140.f)
            lift = 140.f;
        i = 0;
        for (int cat = ACTORCAT_BG; cat <= ACTORCAT_PROP; cat += ACTORCAT_PROP - ACTORCAT_BG)
        {
            for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next, ++i)
            {
                if (!a->update || !a->draw || !Crowd_InList(a->id, kPots, ARRAY_COUNT(kPots)))
                    continue;
                s = Crowd_Save(a);
                if (!s)
                    break;
                if (ChaosFx_Running(CHAOS_JUMPY_POTS))
                    a->world.pos.y += fabsf(Math_SinS((s16)(gChaosState.ticks * 0xa00 + i * 0x3100))) * 30.f;
                else
                {
                    a->world.pos.y += lift + Math_SinS((s16)(gChaosState.ticks * 0x500 + i * 0x2700)) * 12.f;
                    a->shape.rot.y += (s16)(gChaosState.ticks * 0x200 + i * 0x1000);
                }
            }
        }
    }
}

void ChaosCrowd_PostDraw(PlayState* play)
{
    CrowdSaved* s;

    for (int i = 0; i < sCrowd.savedCount; ++i)
    {
        s = &sCrowd.saved[i];
        s->actor->world.pos = s->pos;
        s->actor->shape.rot = s->rot;
        s->actor->draw = s->draw;
    }
    sCrowd.savedCount = 0;
    sCrowd.tintedCount = 0;
}

/* Wanted's stars under the bar, and the Black Hole */
void ChaosCrowd_DrawHud(PlayState* play, Gfx** dl)
{
    int stars;
    int x;

    if (ChaosFx_Running(CHAOS_BLACK_HOLE))
        Crowd_DrawHole(play, dl);

    if (!ChaosFx_Running(CHAOS_WANTED))
        return;
    stars = ChaosCrowd_WantedStars();
    Draw_Init2D(dl);
    gDPPipeSync((*dl)++);
    gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    for (int i = 0; i < 5; ++i)
    {
        x = SCREEN_W - 16 - (4 - i) * 14;
        /* A star: a plus and a smaller square turned into its middle */
        if (i < stars)
        {
            gDPSetPrimColor((*dl)++, 0, 0, 255, 220, 40, 255);
        }
        else
        {
            gDPSetPrimColor((*dl)++, 0, 0, 60, 60, 60, 200);
        }
        gDPFillRectangle((*dl)++, x + 4, 10, x + 7, 21);
        gDPFillRectangle((*dl)++, x, 14, x + 11, 17);
        gDPFillRectangle((*dl)++, x + 2, 12, x + 9, 19);
    }
}
