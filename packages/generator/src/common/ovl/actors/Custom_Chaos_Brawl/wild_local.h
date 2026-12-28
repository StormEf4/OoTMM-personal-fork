#ifndef CUSTOM_CHAOS_WILD_LOCAL_H
#define CUSTOM_CHAOS_WILD_LOCAL_H

/*
 * Fork: Chaos Mode's "Wild" packs: the effects of the seventh list,
 * CHAOS_ACCORDION_LINK to CHAOS_BOMB_JUGGLER (the last seven, about chaos
 * itself, are in the module). They are Brawl packs (brawl_local.h: each
 * includes brawl.c for the helpers), with a few more helpers here, inlined
 * in the files that use them:
 *   Custom_Chaos_WildBody    body.c    what becomes of Link's body
 *   Custom_Chaos_WildWear    wear.c    what he wears, sits in or is stuck in
 *   Custom_Chaos_WildMoves   moves.c   other ways to get around
 *   Custom_Chaos_WildFoes    foes.c    enemies
 *   Custom_Chaos_WildCrowd   crowd.c   enemies and people
 *   Custom_Chaos_WildBeasts  beasts.c  beasts, and other games' visitors
 *   Custom_Chaos_WildGear    gear.c    Link's weapons and items
 *   Custom_Chaos_WildWorld   world.c   the ground, the water and the sky
 *   Custom_Chaos_WildHaunt   haunt.c   more of them, less friendly
 *   Custom_Chaos_WildMemes   memes.c   memes
 *   Custom_Chaos_WildLens    lens.c    the camera and the picture
 *   Custom_Chaos_WildDares   dares.c   dares and little games
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"

#if defined(GAME_OOT)
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.status[slot].segment)
#else
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.slots[slot].segment)
#endif

/* The actors of a kind (ACTORCAT_...) */
#define EACH_ACTOR(a, play, cat)    for (Actor* a = (play)->actorCtx.actors[cat].first; a; a = a->next)

#define MAX_SWAPS   40
#define SFX_BELL    NA_SE_SY_CARROT_RECOVER     /* (The games' real bells never stop) */

/* The bigger ones: once in a pack, if at all */
#define WILD_SHARED static __attribute__((unused, noinline))

/* A place low on the screen, in its middle: Majora's Mask has its clock there, so above it */
#if defined(GAME_MM)
# define LOW(y)     ((y) - 52)
#else
# define LOW(y)     (y)
#endif

static inline Input* Wild_Input(PlayState* play)
{
    return &play->state.input[0];
}

/* In plain sight: not in first person, nor hidden by the game */
static inline int Wild_Visible(Player* link)
{
    return !(link->stateFlags1 & P1_FIRST_PERSON) && link->actor.draw != NULL;
}

/* The place `d` units from `from` toward yaw */
static inline Vec3f Wild_Ahead(const Vec3f* from, s16 yaw, f32 d, f32 up)
{
    Vec3f p;

    p.x = from->x + Math_SinS(yaw) * d;
    p.y = from->y + up;
    p.z = from->z + Math_CosS(yaw) * d;
    return p;
}

static inline f32 Wild_DistXZ(const Vec3f* a, const Vec3f* b)
{
    f32 x;
    f32 z;

    x = a->x - b->x;
    z = a->z - b->z;
    return sqrtf(x * x + z * z);
}

static inline f32 Wild_Dist(const Vec3f* a, const Vec3f* b)
{
    f32 x;
    f32 y;
    f32 z;

    x = a->x - b->x;
    y = a->y - b->y;
    z = a->z - b->z;
    return sqrtf(x * x + y * y + z * z);
}

static inline s16 Wild_Yaw(const Vec3f* from, const Vec3f* to)
{
    return Math_Vec3f_Yaw((Vec3f*)from, (Vec3f*)to);
}

/* The yaw of a way over the ground */
static inline s16 Wild_Way(f32 x, f32 z)
{
    Vec3f from = { 0.f, 0.f, 0.f };
    Vec3f to = { x, 0.f, z };

    return Math_Vec3f_Yaw(&from, &to);
}

static inline f32 Wild_Clamp(f32 v, f32 lo, f32 hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* A place on the ground r0 to r1 away from `around`, in sight of it. 0: none found */
WILD_SHARED int Wild_Spot(PlayState* play, const Vec3f* around, f32 r0, f32 r1, Vec3f* out)
{
    s16 yaw;
    f32 y;

    for (int i = 0; i < 10; ++i)
    {
        yaw = (s16)Pack_Rand(0x10000);
        *out = Wild_Ahead(around, yaw, Pack_RandF(r0, r1), 0.f);
        y = Brawl_FloorAt(play, out, 60.f);
        if (y < around->y - 120.f || y > around->y + 70.f || Brawl_Blocked(play, around, out))
            continue;
        out->y = y;
        return 1;
    }
    return 0;
}

/* Can't be hurt this frame (and doesn't flicker) */
static inline void Wild_Safe(Player* link)
{
    if (link->invincibilityTimer <= 0 && link->invincibilityTimer > -3)
        link->invincibilityTimer = -3;
}

/* Hurts an enemy, or breaks a pot, from Link's side: an arrow does it, so
 * that each kind takes it as it takes one */
static inline void Wild_Hit(PlayState* play, Actor* a)
{
    Brawl_ShootAt(play, a, 30.f, ARROW_PLAIN);
}

static inline int Wild_IsPot(const Actor* a)
{
    return a->id == ACTOR_OBJ_TSUBO && a->update && a->draw;
}

/*
 * Link's limbs, in a limb hook. A limb drawn bigger has its own matrix
 * scaled, and the limb that hangs from it takes that off again (see
 * Custom_Chaos_BrawlBody/body.c)
 */
typedef struct
{
    Vec3f   scaled[LIMB_MAX];       /* Each limb's own scale in this drawing (x 0: none) */
}
WildLimbs;

static const u8 kWildParent[LIMB_MAX] = {
    0, 0, LIMB_ROOT, LIMB_WAIST,
    LIMB_LOWER, LIMB_R_THIGH, LIMB_R_SHIN,
    LIMB_LOWER, LIMB_L_THIGH, LIMB_L_SHIN,
    LIMB_WAIST, LIMB_UPPER, 0, LIMB_UPPER,
    LIMB_UPPER, LIMB_L_SHOULDER, LIMB_L_FOREARM,
    LIMB_UPPER, LIMB_R_SHOULDER, LIMB_R_FOREARM,
    LIMB_UPPER, LIMB_UPPER,
};

/* Limbs left out of a drawing: all but those in `keep` (1 << LIMB_...) */
static inline void Wild_Only(int limb, u32 keep, Gfx** dl)
{
    if (!(keep & (1 << limb)))
        *dl = NULL;
}

/* From linkMatrix: a new drawing of Link */
static inline void Wild_LimbsBegin(WildLimbs* w)
{
    for (int i = 0; i < LIMB_MAX; ++i)
        w->scaled[i].x = 0.f;
}

/* First thing in the limb hook */
static inline void Wild_LimbEnter(WildLimbs* w, int limb)
{
    const Vec3f* up;

    w->scaled[limb].x = 0.f;
    up = &w->scaled[kWildParent[limb]];
    if (kWildParent[limb] && up->x != 0.f)
        Matrix_Scale(1.f / up->x, 1.f / up->y, 1.f / up->z, MTXMODE_APPLY);
}

/* Last thing in it */
static inline void Wild_LimbScale(WildLimbs* w, int limb, Vec3f* pos, Vec3s* rot, f32 x, f32 y, f32 z)
{
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Scale(x, y, z, MTXMODE_APPLY);
    pos->x = pos->y = pos->z = 0.f;
    rot->x = rot->y = rot->z = 0;
    w->scaled[limb].x = x;
    w->scaled[limb].y = y;
    w->scaled[limb].z = z;
}

/*
 * Actors drawn another way for one frame: their draw function swapped in
 * preDraw, and put back in postDraw
 */
typedef struct
{
    struct
    {
        Actor*      actor;
        ActorFunc   draw;
    }
    list[MAX_SWAPS];
    int count;
}
WildSwaps;

static inline void Wild_Swap(WildSwaps* w, Actor* a, ActorFunc draw)
{
    if (!a->draw || w->count >= MAX_SWAPS)
        return;
    w->list[w->count].actor = a;
    w->list[w->count].draw = (ActorFunc)a->draw;
    w->count++;
    a->draw = draw;
}

/* Its own drawing, called from the one that took its place */
static inline void Wild_OwnDraw(WildSwaps* w, Actor* a, PlayState* play)
{
    for (int i = 0; i < w->count; ++i)
    {
        if (w->list[i].actor == a)
        {
            w->list[i].draw(a, play);
            return;
        }
    }
}

static inline void Wild_SwapsBack(WildSwaps* w)
{
    while (w->count)
    {
        w->count--;
        w->list[w->count].actor->draw = w->list[w->count].draw;
    }
}

/* Lights set for a copy of something are followed by those the next thing
 * needs again: the last set before `now` in a display list from `start` */
WILD_SHARED void Wild_Relight(Gfx** disp, Gfx* start, Gfx* now)
{
    Gfx* from;
    int n;

    from = NULL;
    for (Gfx* g = now - 1; g >= start && g > now - 400; --g)
    {
        if ((g->words.w0 >> 24) == (G_MOVEWORD & 0xff) && ((g->words.w0 >> 16) & 0xff) == G_MW_NUMLIGHT)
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

/*
 * Link once more, somewhere else, in his pose or another (joints), turned and
 * sized; limb: a hook like an actor's override (or NULL). Drawn right after
 * him (drawWorld), while what his model needs (his object, his eyes) is
 * still set. lights NULL: his own. env: his tunic's color (0: the one he wears)
 */
typedef s32 (*WildLimbFunc)(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg);

static inline int Wild_CanDrawLink(Player* link)
{
    return link && link->actor.draw && link->skelAnime.skeleton && link->skelAnime.jointTable && link->actor.objectSlot >= 0;
}

typedef struct
{
    WildLimbFunc    limb;
    void*           arg;
}
WildLimbCall;

static __attribute__((unused)) s32 Wild_LinkLimb(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    WildLimbCall* call;

    call = arg;
    ChaosBase_LinkLimb(limb, dl, pos);
    return call->limb ? call->limb(play, limb, dl, pos, rot, call->arg) : 0;
}

#if defined(GAME_MM)
extern Color_RGB8 sTunicColors[4];      /* src/mm/actors/Player.c */
extern u8 gGerudoTunic;                 /* The Gerudo Mask turns it purple */
#endif

/* The color of what he wears, as the game sets it before it draws him (models drawn since then have changed it) */
static __attribute__((unused)) u32 Wild_TunicColor(Player* link)
{
    const u8* c;

#if defined(GAME_OOT)
    c = (const u8*)0x800f7ad8 + 3 * CLAMP(link->currentTunic, 0, 2);
#else
    c = (const u8*)&sTunicColors[CLAMP(gSaveContext.save.info.itemEquips.tunic, 0, 3)];
    if (gGerudoTunic && !gSaveContext.save.info.itemEquips.tunic && gCustomSave.customMask == PLAYER_CUSTOM_MASK_GERUDO)
        return 0x7800b4ff;
#endif
    return (c[0] << 24) | (c[1] << 16) | (c[2] << 8) | 0xff;
}

WILD_SHARED void Wild_DrawLink(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale, const Lights1* lights, u32 env, Vec3s* joints, WildLimbFunc limb, void* arg)
{
    Player* link;
    Gfx* opa;
    Gfx* xlu;
    Vec3s rot;
    WildLimbCall call;
    u32 segment;

    link = GET_PLAYER(play);
    if (!Wild_CanDrawLink(link))
        return;
    call.limb = limb;
    call.arg = arg;
    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    if (lights)
    {
        gSPSetLights1(POLY_OPA_DISP++, (*(Lights1*)lights));
        gSPSetLights1(POLY_XLU_DISP++, (*(Lights1*)lights));
    }
    else
        Wild_Relight(&POLY_OPA_DISP, play->state.gfxCtx->polyOpa.ptr, opa);
    if (!env)
        env = Wild_TunicColor(link);
    gDPSetEnvColor(POLY_OPA_DISP++, env >> 24, (env >> 16) & 0xff, (env >> 8) & 0xff, 0);
    CLOSE_DISPS();
    segment = gSegments[6];
    Actor_SetObjectDependency(play, &link->actor);
    rot.x = pitch;
    rot.y = yaw;
    rot.z = roll;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(pos->x, pos->y, pos->z, &rot);
    Matrix_Scale(0.01f * scale, 0.01f * scale, 0.01f * scale, MTXMODE_APPLY);
    SkelAnime_DrawFlexOpa(play, link->skelAnime.skeleton, joints ? joints : link->skelAnime.jointTable, link->skelAnime.dListCount, Wild_LinkLimb, NULL, &call);
    Matrix_Pop();
    gSegments[6] = segment;
    OPEN_DISPS(play->state.gfxCtx);
    Wild_Relight(&POLY_OPA_DISP, play->state.gfxCtx->polyOpa.ptr, opa);
    Wild_Relight(&POLY_XLU_DISP, play->state.gfxCtx->polyXlu.ptr, xlu);
    CLOSE_DISPS();
}

/* Another actor once more, somewhere else (Foes_DrawTwins in Custom_Chaos_Brawl/foes.c): from drawWorld */
WILD_SHARED void Wild_DrawActor(PlayState* play, Actor* a, const Vec3f* at, const Vec3s* turn, f32 scale, const Lights1* lights)
{
    Player* link;
    Gfx* opa;
    Gfx* xlu;
    Vec3f pos;
    Vec3s rot;
    Vec3f size;
    u32 segment;

    link = GET_PLAYER(play);
    if (!a->draw || a->objectSlot < 0 || link->actor.objectSlot < 0)
        return;
    pos = a->world.pos;
    rot = a->shape.rot;
    size = a->scale;
    a->world.pos = *at;
    a->shape.rot = *turn;
    a->scale.x *= scale;
    a->scale.y *= scale;
    a->scale.z *= scale;
    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, a->objectSlot));
    gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, a->objectSlot));
    if (lights)
    {
        gSPSetLights1(POLY_OPA_DISP++, (*(Lights1*)lights));
        gSPSetLights1(POLY_XLU_DISP++, (*(Lights1*)lights));
    }
    CLOSE_DISPS();
    segment = gSegments[6];
    Actor_SetObjectDependency(play, a);
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(at->x, at->y + a->shape.yOffset * a->scale.y, at->z, &a->shape.rot);
    Matrix_Scale(a->scale.x, a->scale.y, a->scale.z, MTXMODE_APPLY);
    ((ActorFunc)a->draw)(a, play);
    Matrix_Pop();
    gSegments[6] = segment;
    a->world.pos = pos;
    a->shape.rot = rot;
    a->scale = size;
    OPEN_DISPS(play->state.gfxCtx);
    gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    Wild_Relight(&POLY_OPA_DISP, play->state.gfxCtx->polyOpa.ptr, opa);
    Wild_Relight(&POLY_XLU_DISP, play->state.gfxCtx->polyXlu.ptr, xlu);
    CLOSE_DISPS();
}

/*
 * More for those who hurt, stop or move things
 */
/* Actor_SetColorFilter's colors */
#if defined(GAME_OOT)
# define COLOR_BLUE     0
# define COLOR_GRAY     ((s16)0x8000)
#else
# define COLOR_BLUE     0
# define COLOR_GRAY     0x8000
#endif
#define COLOR_RED       0x4000

/* An enemy that can't move for a while, gray as when a Deku Nut did it */
static inline void Wild_Stun(Actor* a, u8 frames)
{
    a->freezeTimer = frames;
    Actor_SetColorFilter(a, COLOR_GRAY, 200, 0, frames);
}

/* What Link glides on: his own speed over the ground, which only wears off */
typedef struct
{
    f32 x;
    f32 z;
}
WildGlide;

/* Moved by it this frame (its walls are the game's own). 1: he bounced off one */
static inline int Wild_Glide(Player* link, WildGlide* v, f32 keep, f32 bounce)
{
    f32 x;
    f32 z;
    f32 d;
    int hit;

    hit = 0;
    if (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)
    {
        x = Math_SinS(link->actor.wallYaw);
        z = Math_CosS(link->actor.wallYaw);
        d = v->x * x + v->z * z;
        if (d < -0.5f)
        {
            v->x -= (1.f + bounce) * d * x;
            v->z -= (1.f + bounce) * d * z;
            hit = d < -2.f;
        }
    }
    Pack_Push(v->x, v->z);
    v->x *= keep;
    v->z *= keep;
    return hit;
}

/* Sitting: his thighs forward, his shins hanging down by `knees` (0x4000: straight down) */
static inline void Wild_SitLimb(int limb, Vec3s* rot, s16 knees)
{
    if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
    {
        rot->x = 0;
        rot->y = 0;
        rot->z = -0x4400;
    }
    else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
    {
        rot->x = 0;
        rot->y = 0;
        rot->z = knees;
    }
}

/* Bits of something broken, flying */
static inline void Wild_Shards(const Vec3f* at, int count, f32 speed, u32 a, u32 b)
{
    Pack_Burst(at, PART_CONFETTI, count, speed, a);
    Pack_Burst(at, PART_CONFETTI, count / 2, speed * 0.7f, b);
    Pack_Burst(at, PART_SMOKE, count / 4 + 1, speed * 0.4f, 0xd0c8c0a0);
}

/* The picture taken over: nothing drawn for this actor */
static inline void Wild_NoDraw(Actor* actor, PlayState* play)
{
}

/*
 * The camera's view for this frame (the view hook). What the game didn't
 * write again since the last one is still the pack's: Wild_ViewBegin puts the
 * game's own back first, so nothing adds up
 */
typedef struct
{
    u8      set;
    f32     fovy;
    f32     setFovy;
    Vec3f   base[3];        /* eye, at, up */
    Vec3f   now[3];
}
WildView;

WILD_SHARED void Wild_ViewBegin(WildView* w, View* view)
{
    Vec3f* v[3] = { &view->eye, &view->at, &view->up };

    if (w->set)
    {
        for (int i = 0; i < 3; ++i)
        {
            if (v[i]->x == w->now[i].x && v[i]->y == w->now[i].y && v[i]->z == w->now[i].z)
                *v[i] = w->base[i];
        }
        if (view->fovy == w->setFovy)
            view->fovy = w->fovy;
    }
    w->set = 0;
    w->fovy = view->fovy;
    for (int i = 0; i < 3; ++i)
        w->base[i] = *v[i];
}

/* After the changes */
WILD_SHARED void Wild_ViewEnd(WildView* w, View* view)
{
    w->now[0] = view->eye;
    w->now[1] = view->at;
    w->now[2] = view->up;
    w->setFovy = view->fovy;
    w->set = 1;
}

/* The picture turned around its middle */
WILD_SHARED void Wild_ViewRoll(View* view, s16 angle)
{
    Vec3f k;
    Vec3f up;
    f32 len;
    f32 dot;
    f32 s;
    f32 c;

    k.x = view->at.x - view->eye.x;
    k.y = view->at.y - view->eye.y;
    k.z = view->at.z - view->eye.z;
    len = sqrtf(k.x * k.x + k.y * k.y + k.z * k.z);
    if (len <= 1.f)
        return;
    k.x /= len;
    k.y /= len;
    k.z /= len;
    up = view->up;
    s = Math_SinS(angle);
    c = Math_CosS(angle);
    dot = k.x * up.x + k.y * up.y + k.z * up.z;
    view->up.x = up.x * c + (k.y * up.z - k.z * up.y) * s + k.x * dot * (1.f - c);
    view->up.y = up.y * c + (k.z * up.x - k.x * up.z) * s + k.y * dot * (1.f - c);
    view->up.z = up.z * c + (k.x * up.y - k.y * up.x) * s + k.z * dot * (1.f - c);
}

/* Which square of a grid */
static inline int Wild_Cell(f32 v, f32 size)
{
    int n;

    n = (int)(v / size);
    return v < 0.f ? n - 1 : n;
}

/* A hidden number for a place and a round: always the same one */
static inline u32 Wild_Hash(int a, int b, int seed)
{
    u32 h;

    h = (u32)a * 374761393u + (u32)b * 668265263u + (u32)seed * 974711u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h >> 8;
}

/* Light falling from a lamp (or through a lens) onto a round place: `r` wide at each end */
static inline void Wild_LightCone(const Vec3f* from, const Vec3f* to, f32 rFrom, f32 rTo, u32 rgba)
{
    Vec3f p[7];
    f32 k;

    /* A ribbon fades out half its width past its last point: that much sooner, or the ground cuts it off */
    k = 1.f - rTo * 1.5f / (Math_Vec3f_DistXYZ((Vec3f*)from, (Vec3f*)to) + 1.f);
    if (k < 0.3f)
        k = 0.3f;
    for (int i = 0; i < 7; ++i)
    {
        p[i].x = from->x + (to->x - from->x) * k * i / 6.f;
        p[i].y = from->y + (to->y - from->y) * k * i / 6.f;
        p[i].z = from->z + (to->z - from->z) * k * i / 6.f;
    }
    K3_Ribbon(p, 7, rFrom * 3.f, rTo * 3.f, rgba);
}

/* Lightning out of the sky into pos, `age` frames ago (it is gone after five), lighting up the ground there */
static inline void Wild_Strike(const Vec3f* pos, int age, u32 seed)
{
    Vec3f top;
    u32 a;

    a = age < 2 ? 0xff : 0xff - (age - 1) * 0x30;
    top = *pos;
    top.x += (f32)(seed & 0xff) - 128.f;
    top.y += 720.f;
    top.z += (f32)((seed >> 8) & 0xff) - 128.f;
    K3_Pool(pos, 260.f, 0xa0d0ff00 | (a / 2));
    K3_LowHalo(pos, 200.f, 0xa0c8ff00 | (a * 2 / 3));
    K3_Bolt(&top, pos, 30.f, 0x80b8ff00 | a, seed);
}

/* Enemies the game can make one more of: ones whose copies stand on their own
 * (the list of Custom_Chaos_Meme/meme.c) */
WILD_SHARED int Wild_CanCopy(const Actor* a)
{
    static const u16 kCopies[] = {
        ACTOR_EN_FIREFLY, ACTOR_EN_SKB, ACTOR_EN_WF, ACTOR_EN_TITE, ACTOR_EN_BB, ACTOR_EN_RD, ACTOR_EN_DEKUBABA,
        ACTOR_EN_ST, ACTOR_EN_RR, ACTOR_EN_SB, ACTOR_EN_CROW,
#if defined(GAME_OOT)
        ACTOR_EN_DODOJR,
#else
        ACTOR_EN_SLIME, ACTOR_EN_BAT, ACTOR_EN_MKK,
#endif
    };

    for (int i = 0; i < (int)ARRAY_COUNT(kCopies); ++i)
    {
        if (kCopies[i] == a->id)
            return 1;
    }
    return 0;
}

static inline Actor* Wild_Copy(PlayState* play, const Actor* a, const Vec3f* pos, s16 yaw)
{
    return Actor_Spawn(&play->actorCtx, play, a->id, pos->x, pos->y, pos->z, 0, yaw, 0, a->params);
}

/* Its own drawing run without a trace: what it works out as it draws (where
 * its hit spheres are) stays right, the picture shows nothing of it */
static inline void Wild_DrawHidden(WildSwaps* w, Actor* a, PlayState* play)
{
    __typeof__(play->state.gfxCtx) g;
    Gfx* opa[2];
    Gfx* xlu[2];

    g = play->state.gfxCtx;
    opa[0] = g->polyOpa.append;
    opa[1] = g->polyOpa.end;
    xlu[0] = g->polyXlu.append;
    xlu[1] = g->polyXlu.end;
    Wild_OwnDraw(w, a, play);
    g->polyOpa.append = opa[0];
    g->polyOpa.end = opa[1];
    g->polyXlu.append = xlu[0];
    g->polyXlu.end = xlu[1];
}

/* An enemy's middle over its feet, from where it looks */
static inline f32 Wild_Middle(const Actor* a)
{
    return Wild_Clamp((a->focus.pos.y - a->world.pos.y) * 0.6f, 9.f, 45.f);
}

/*
 * The picture's glass, close in front of the camera
 */
#define GLASS       34.f

WILD_SHARED f32 Wild_Tan(s16 angle)
{
    f32 c;

    c = Math_CosS(angle);
    return c > 0.02f || c < -0.02f ? Math_SinS(angle) / c : 50.f;
}

/* Half the picture's height, a unit in front of the camera */
WILD_SHARED f32 Wild_Half(View* view)
{
    return Wild_Tan((s16)(view->fovy * (0x8000 / 360.f)));
}

WILD_SHARED Vec3f Wild_Norm(f32 x, f32 y, f32 z)
{
    Vec3f v;
    f32 len;

    len = sqrtf(x * x + y * y + z * z);
    if (len < 0.001f)
        len = 1.f;
    v.x = x / len;
    v.y = y / len;
    v.z = z / len;
    return v;
}

/* A frame on the glass: its middle at the dot (x, y), its x axis to the
 * right, y up and z toward us; near: that many dots closer to us */
WILD_SHARED void Wild_Glass(PlayState* play, MtxF* f, f32 x, f32 y, f32 near, s16 roll, f32 size)
{
    View* view;
    Vec3f fwd;
    Vec3f right;
    Vec3f up;
    f32 dot;
    f32 k;
    f32 s;
    f32 c;

    view = &play->view;
    fwd = Wild_Norm(view->at.x - view->eye.x, view->at.y - view->eye.y, view->at.z - view->eye.z);
    right = Wild_Norm(fwd.y * view->up.z - fwd.z * view->up.y, fwd.z * view->up.x - fwd.x * view->up.z, fwd.x * view->up.y - fwd.y * view->up.x);
    up.x = right.y * fwd.z - right.z * fwd.y;
    up.y = right.z * fwd.x - right.x * fwd.z;
    up.z = right.x * fwd.y - right.y * fwd.x;
    dot = Wild_Half(view) * GLASS / 120.f;
    x = (x - 160.f) * dot;
    y = (120.f - y) * dot;
    near = GLASS - near * dot;
    k = dot * size;
    s = Math_SinS(roll) * k;
    c = Math_CosS(roll) * k;
    memset(f, 0, sizeof(*f));
    f->ww = 1.f;
    f->xx = right.x * c + up.x * s;
    f->yx = right.y * c + up.y * s;
    f->zx = right.z * c + up.z * s;
    f->xy = up.x * c - right.x * s;
    f->yy = up.y * c - right.y * s;
    f->zy = up.z * c - right.z * s;
    f->xz = -fwd.x * k;
    f->yz = -fwd.y * k;
    f->zz = -fwd.z * k;
    f->xw = view->eye.x + fwd.x * near + right.x * x + up.x * y;
    f->yw = view->eye.y + fwd.y * near + right.y * x + up.y * y;
    f->zw = view->eye.z + fwd.z * near + right.z * x + up.z * y;
}

#endif
