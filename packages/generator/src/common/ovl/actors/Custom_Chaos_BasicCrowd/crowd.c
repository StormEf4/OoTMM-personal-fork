/*
 * Fork: Chaos Mode, how enemies, people, animals and pots behave and look.
 *
 * How they look: between the frame's update and its drawing
 * (BasicCrowd_PreDraw) an actor's position, rotation or draw function can be
 * changed for the picture only, and it is put back right after
 * (BasicCrowd_PostDraw): spinning, hopping, hidden, drawn as a pot...
 *
 * How they behave: freezing uses the game's own Actor.freezeTimer (an actor
 * with it set skips its update, as one a Deku Nut stuns). People that are
 * hidden or moved away are put back when the effect ends. What this file
 * spawns (a dog, dancing cuccos) only appears where the scene has its model
 * loaded, and goes away when the effect ends.
 *
 * Pack BasicCrowd (see Custom_Chaos_Basic/basic_local.h). The pot for
 * Prop Hunt comes from the 3D kit (Custom_Chaos/k3.c).
 */
#include "../Custom_Chaos_Basic/basic_local.h"
#include <combo/effect.h>
#define MESH_WORLD 1
#include "../Custom_Chaos/chaos_mesh.inc"

#define MAX_SAVED       64
#define MAX_PEOPLE      24
#define MAX_SLIDERS     32
#define MAX_TROUPE      6

#define RIOT_DAMAGE     8               /* Half a heart */
#define HOLE_RANGE      600.f
#define QUARTER_HEART   4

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

}
sCrowd;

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
    Vec3f pos;
    int n;

    /* Everyone is furious: red, a dark cloud over each head */
    n = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a && n < 6; a = a->next)
    {
        if (!a->update || !a->draw || a->xzDistToPlayer > 500.f)
            continue;
        Pack_Sign(a, SIGN_GLOW, 46.f, n * 0x2700, 0x600000ff, 0xff5030b0);
        if (!((gChaosState.ticks + n * 7) % 14))
        {
            pos = a->focus.pos;
            pos.y += 18.f;
            Pack_Burst(&pos, PART_SMOKE, 2, 0.8f, 0x603038c0);
        }
        n++;
    }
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
static int Crowd_WantedStars(void)
{
    ChaosSlot* slot;
    int stars;

    slot = ChaosFx_Slot(CHAOS_WANTED);
    if (!slot || !slot->total)
        return 0;
    stars = (int)(slot->total - slot->left) * 8 / slot->total + 1;
    return (stars > 5) ? 5 : stars;
}

/* Hits hurt a quarter more for each star, never down to 0: the game decides
 * when Link dies */
static void Crowd_WantedDamage(int stars)
{
    s16 health;
    s16 floor;

    health = gSave.info.playerData.health;
    if (health <= 0 || health >= gChaosState.health)
        return;
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= ((gChaosState.health - health) * stars + 3) / 4;
    ChaosFx_SetHealth((health < floor) ? floor : health);
}

/* `count` actors in a circle around Link, facing him */
static int Crowd_SpawnAround(PlayState* play, Player* link, s16 id, u16 params, int count, f32 radius, f32 height)
{
    int spawned;
    s16 angle;

    spawned = 0;
    angle = (s16)Rand_Next();
    for (int i = 0; i < count; ++i)
    {
        if (Actor_Spawn(&play->actorCtx, play, id,
            link->actor.world.pos.x + radius * Math_SinS(angle),
            link->actor.world.pos.y + height,
            link->actor.world.pos.z + radius * Math_CosS(angle),
            0, angle + 0x8000, 0, params))
        {
            spawned++;
        }
        angle += 0x10000 / count;
    }
    return spawned;
}

static void Crowd_WantedSpawn(PlayState* play, Player* link)
{
    Actor* model;
    int spawned;

    /* A copy of an enemy that is here; or three Keese, or a Wallmaster,
     * where the scene allows them */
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
        spawned = Crowd_SpawnAround(play, link, model->id, model->params, 2, 150.f, 20.f);
        sCrowd.clones += spawned;
    }
    if (!spawned && !Crowd_SpawnAround(play, link, ACTOR_EN_FIREFLY, 2, 3, 80.f, 60.f))
        Crowd_SpawnAround(play, link, ACTOR_EN_WALLMAS, 0, 1, 0.f, 0.f);
}

static void Crowd_Wanted(PlayState* play, Player* link)
{
    int stars;
    f32 extra;
    f32 dx;
    f32 dz;

    stars = Crowd_WantedStars();
    Crowd_WantedDamage(stars);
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
        /* Sweating (and shaking: BasicCrowd_PreDraw) */
        if (!((gChaosState.ticks + (((uintptr_t)a >> 4) & 7)) & 7))
            Pack_Burst(&a->focus.pos, PART_DROP, 2, 2.2f, 0xa0e0ffff);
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

#define HOLE_SIDES      20              /* Around a ring; in loads of HOLE_COLS columns */
#define HOLE_COLS       6
#define HOLE_ROWS       5
#define HOLE_BITS       12

typedef struct
{
    u8  radius;
    u8  alpha;
    u32 rgb;
}
HoleRing;

/*
 * A disc of light from ring to ring, in the plane of u and v around the
 * hole; swirl: brighter along that many arms, wound up and turning.
 */
static Gfx* Crowd_HoleDisc(PlayState* play, Gfx* dl, const HoleRing* rings, const Vec3f* u, const Vec3f* v, int swirl)
{
    Vtx* vtx;
    Vtx* p;
    f32 c;
    f32 s;
    f32 r;
    f32 a;
    s16 angle;

    for (int i = 0; i < HOLE_SIDES; i += HOLE_COLS - 1)
    {
        vtx = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * HOLE_COLS * HOLE_ROWS);
        p = vtx;
        for (int j = i; j < i + HOLE_COLS; ++j)
        {
            angle = (s16)(j * 0x10000 / HOLE_SIDES);
            c = Math_CosS(angle);
            s = Math_SinS(angle);
            for (int k = 0; k < HOLE_ROWS; ++k)
            {
                /* Times 8: the vertices are whole numbers */
                r = rings[k].radius * 8.f;
                a = rings[k].alpha;
                if (swirl)
                    a *= 0.62f + 0.38f * Math_SinS((s16)(angle * swirl + gChaosState.ticks * 0x900 + k * 0x2800));
                Mesh_Vtx(p++, (u->x * c + v->x * s) * r, (u->y * c + v->y * s) * r, (u->z * c + v->z * s) * r, rings[k].rgb, a);
            }
        }
        dl = Mesh_Quads(dl, vtx, HOLE_COLS, HOLE_ROWS);
    }
    return dl;
}

/* A black ball, the light bent around it, a tilted disc of what it eats, and crumbs falling in */
static void Crowd_WorldHole(PlayState* play)
{
    static const HoleRing kHalo[HOLE_ROWS] = {
        { 30, 255, 0xfff0d8 }, { 35, 255, 0xffd8a0 }, { 41, 150, 0xf07840 }, { 62, 70, 0x8030c0 }, { 100, 0, 0x4010a0 },
    };
    static const HoleRing kDisc[HOLE_ROWS] = {
        { 38, 0, 0xffffff }, { 44, 255, 0xfff4d0 }, { 62, 220, 0xffa040 }, { 88, 120, 0xd04888 }, { 122, 0, 0x6020a0 },
    };
    ChaosSlot* slot;
    MtxF f;
    Vec3f u;
    Vec3f v;
    Vec3f n;
    Vec3f side;
    Vec3f pos;
    f32 size;
    f32 len;
    f32 t;
    f32 r;
    s16 tilt;
    s16 angle;
    Gfx* dl;

    slot = ChaosFx_Slot(CHAOS_BLACK_HOLE);
    if (!slot)
        return;
    /* It opens, throbs, and closes */
    size = 1.f + 0.05f * Math_SinS((s16)(gChaosState.ticks * 0x900));
    if (slot->age < FPS / 2)
        size *= (f32)(slot->age + 1) / (FPS / 2);
    if (slot->left < FPS / 2)
        size *= (f32)slot->left / (FPS / 2);
    if (size < 0.02f)
        return;

    K3_Begin(play, 0);
    K3_Frame(&f, &sCrowd.hole, Math_Vec3f_Pitch(&sCrowd.hole, &play->view.eye), Math_Vec3f_Yaw(&sCrowd.hole, &play->view.eye), 0, 3.2f * size);
    /* (A little toward the camera: the ring's own flat glow is around its middle) */
    K3_ModelR(K3M_DISC, &f, 0.f, 0.f, 1.5f, 0, 0, 0, 1.f, 1.f, 1.f, 0x000000ff);
    /* From it to the camera: how far across the ground, and to the side */
    n.x = play->view.eye.x - sCrowd.hole.x;
    n.y = play->view.eye.y - sCrowd.hole.y;
    n.z = play->view.eye.z - sCrowd.hole.z;
    len = sqrtf(n.x * n.x + n.z * n.z);
    if (len < 0.1f)
    {
        n.z = 0.1f;
        len = 0.1f;
    }
    side.x = n.z / len;
    side.y = 0.f;
    side.z = -n.x / len;
    /* The disc's plane: its near edge lower, so that it is seen from above, and leaning to a side, wobbling slowly */
    tilt = (s16)(0x0a00 + 0x300 * Math_SinS((s16)(gChaosState.ticks * 0x120)));
    u.x = side.x * Math_CosS(tilt);
    u.y = Math_SinS(tilt);
    u.z = side.z * Math_CosS(tilt);
    v.x = n.x / len * 0.95f;
    v.y = -0.31f;
    v.z = n.z / len * 0.95f;
    for (int i = 0; i < HOLE_BITS; ++i)
    {
        /* Each from the rim to the middle in two seconds, faster as it nears */
        t = (f32)((gChaosState.ticks + i * 17) % (2 * FPS)) / (2 * FPS);
        r = (125.f - 95.f * t * t) * size;
        angle = (s16)(i * 0x3700 - (gChaosState.ticks + i * 17) / (2 * FPS) * 0x2900 - (s32)(t * t * 0x18000));
        pos.x = sCrowd.hole.x + (u.x * Math_CosS(angle) + v.x * Math_SinS(angle)) * r;
        pos.y = sCrowd.hole.y + (u.y * Math_CosS(angle) + v.y * Math_SinS(angle)) * r + ((i % 3) - 1) * 5.f * (1.f - t);
        pos.z = sCrowd.hole.z + (u.z * Math_CosS(angle) + v.z * Math_SinS(angle)) * r;
        K3_Frame(&f, &pos, (s16)(gChaosState.ticks * 0x700 + i * 0x1000), (s16)(gChaosState.ticks * 0x500), 0, 1.f);
        len = (4.5f + (i & 1) * 2.f) * (1.f - 0.7f * t) * size;
        len *= 0.055f;
        K3_ModelR(K3M_BOULDER, &f, 0.f, 0.f, 0.f, 0, 0, 0, len, len * (1.f + (i % 3) * 0.4f), len, 0);
    }

    dl = Mesh_Begin(play);
    K3_Frame(&f, &sCrowd.hole, 0, 0, 0, size / 8.f);
    Matrix_Put(&f);
    gSPMatrix(dl++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    dl = Crowd_HoleDisc(play, dl, kDisc, &u, &v, 3);
    /* The halo faces the camera */
    len = 1.f / sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    v.x = n.y * len * side.z;
    v.y = (n.z * side.x - n.x * side.z) * len;
    v.z = -n.y * len * side.x;
    dl = Crowd_HoleDisc(play, dl, kHalo, &side, &v, 0);
    Mesh_End(play, dl);
}

static void BasicCrowd_DrawWorld(PlayState* play)
{
    if (ChaosFx_Running(CHAOS_BLACK_HOLE))
        Crowd_WorldHole(play);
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
        K3_Model(K3M_CLAY_POT, &f, 0);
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
static int BasicCrowd_CanPick(PlayState* play, int effect)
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

static void BasicCrowd_Start(PlayState* play, int effect)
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

static void BasicCrowd_End(PlayState* play, int effect)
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
    }
}

static int BasicCrowd_Fire(PlayState* play, Player* link, int effect)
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

static void BasicCrowd_Update(PlayState* play, Player* link)
{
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
}

static void BasicCrowd_NewScene(void)
{
    sCrowd.savedCount = 0;
    sCrowd.peopleCount = 0;
    sCrowd.sliderCount = 0;
    sCrowd.dog = NULL;
    sCrowd.pot = NULL;
    sCrowd.potDraw = NULL;
    for (int i = 0; i < MAX_TROUPE; ++i)
        sCrowd.troupe[i] = NULL;
}

/* For the picture only, put back by BasicCrowd_PostDraw */
static void BasicCrowd_PreDraw(PlayState* play)
{
    CrowdSaved* s;
    Player* link;
    int i;
    f32 lift;

    sCrowd.savedCount = 0;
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
        {
            a->shape.rot.y = a->yawTowardsPlayer + 0x8000;
            a->shape.rot.z += (gChaosState.ticks & 1) ? 0x200 : -0x200;
        }
        if (ChaosFx_Running(CHAOS_JUMP_JUMP))
            a->world.pos.y += fabsf(Math_SinS((s16)(gChaosState.ticks * 0x900 + i * 0x2400))) * 40.f;
        if (ChaosFx_Running(CHAOS_RAGDOLL))
        {
            a->shape.rot.z += 0x4000;
            a->world.pos.y += 8.f;
        }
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

static void BasicCrowd_PostDraw(PlayState* play)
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
}

/* Wanted's stars, the newest one flashing */
static void BasicCrowd_DrawHud(PlayState* play, Gfx** dl)
{
    int stars;
    f32 x;

    if (!ChaosFx_Running(CHAOS_WANTED))
        return;
    stars = Crowd_WantedStars();
    /* Red and blue light in turn past the third star */
    if (stars >= 3)
    {
        Art_Glow(dl, 112, 59, 34, (gChaosState.ticks & 8) ? 0xff202080 : 0);
        Art_Glow(dl, 208, 59, 34, (gChaosState.ticks & 8) ? 0 : 0x2050ff90);
    }
    Art_Board(dl, ART_STEEL, 108, 46, 212, 72, 0x2c3448e0, 0x0c1018e0, 0x8898b8c0);
    for (int i = 0; i < 5; ++i)
    {
        x = 122 + i * 19;
        if (i < stars)
        {
            if (i == stars - 1 && (gChaosState.ticks & 8))
            {
                Art_Glow(dl, x, 59, 18, 0xffe080a0);
                Art_Badge(dl, ART_STAR, x, 59, 11, 0xffffffff);
            }
            else
                Art_Badge(dl, ART_STAR, x, 59, 9, 0xffd040ff);
        }
        else
            Art_Badge(dl, ART_STAR, x, 59, 8, 0x40485ca0);
    }
}

/* What it puts in the world after him: the Black Hole */
static int BasicCrowd_WantsLink(void)
{
    return ChaosFx_Running(CHAOS_BLACK_HOLE);
}

const ChaosPart kBasicCrowd = {
    .canPick   = BasicCrowd_CanPick,
    .start     = BasicCrowd_Start,
    .fire      = BasicCrowd_Fire,
    .end       = BasicCrowd_End,
    .update    = BasicCrowd_Update,
    .newScene  = BasicCrowd_NewScene,
    .preDraw   = BasicCrowd_PreDraw,
    .postDraw  = BasicCrowd_PostDraw,
    .drawHud   = BasicCrowd_DrawHud,
    .wantsLink = BasicCrowd_WantsLink,
    .drawWorld = BasicCrowd_DrawWorld,
};
