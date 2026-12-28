#ifndef CUSTOM_CHAOS_LOONY_LOCAL_H
#define CUSTOM_CHAOS_LOONY_LOCAL_H

/*
 * Fork: Chaos Mode's "Loony" packs: the effects of the ninth list,
 * CHAOS_RUNAWAY_BAR to CHAOS_COLOR_CALL. They are Brawl packs like the Wild
 * and Zany ones (wild_local.h, zany_local.h), with a few more helpers here,
 * inlined in the files that use them:
 *   Custom_Chaos_LoonyMeta    rules.c   chaos itself: other rules
 *   Custom_Chaos_LoonyThings  things.c  chaos itself, as things in the world
 *   Custom_Chaos_LoonyBody    body.c    what becomes of Link's body
 *   Custom_Chaos_LoonyLimbs   limbs.c   what is on him, or wrong with him
 *   Custom_Chaos_LoonyMoves   moves.c   other ways to get around
 *   Custom_Chaos_LoonyFoes    foes.c    enemies
 *   Custom_Chaos_LoonyFolk    folk.c    people and animals
 *   Custom_Chaos_LoonyGear    gear.c    Link's sword and items
 *   Custom_Chaos_LoonyWorld   world.c   the area
 *   Custom_Chaos_LoonyLens    lens.c    the camera and the picture
 *   Custom_Chaos_LoonyMemes   memes.c   memes (two more: LoonyMoves' manager.c
 *                                       and LoonyLimbs' slap.c)
 *   Custom_Chaos_LoonyGames   games.c   from other games
 *   Custom_Chaos_LoonyDares   dares.c   dares and punishments
 *
 * The meta effects answer what the module asks them (ChaosPart.meta): how
 * fast the bar goes, what a full one does, how long the others last.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "zany_local.h"

#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif
#define HIPS            (GROWN ? 3560.f : 2300.f)       /* How high they are when he stands */
#define THICK           (GROWN ? 1.45f : 1.f)           /* His limbs, next to the child's */
#define TALL            (GROWN ? 64.f : 46.f)           /* He himself, in the world */

/* His own body, not another form's: for what bends its limbs */
static inline int Loony_OwnBody(PlayState* play)
{
#if defined(GAME_OOT)
    return !gCustomSave.playerForm;
#else
    return GET_PLAYER(play)->transformation == MM_PLAYER_FORM_HUMAN;
#endif
}

/*
 * Poses. Link's limbs run along x; as he stands, a leg's z of 0 is straight
 * down, -0x4000 straight ahead, a shin's 0x4000 bent all the way back to a
 * right angle; an arm's z of 0 is straight up, 0x4000 ahead, 0x8000 down, and
 * its y (Loony_Side times) turns it outward under 0, inward over it. His chest
 * leans forward by its y under 0, his head nods by its z over 0
 */
static inline int Loony_Side(int limb)
{
    if ((limb >= LIMB_L_THIGH && limb <= LIMB_L_FOOT) || (limb >= LIMB_L_SHOULDER && limb <= LIMB_L_HAND))
        return 1;
    return -1;
}

static inline void Loony_Rot(Vec3s* rot, s16 x, s16 y, s16 z)
{
    rot->x = x;
    rot->y = y;
    rot->z = z;
}

/* Toward a pose: 0 as he was, 1 there */
WILD_SHARED void Loony_Bend(Vec3s* rot, s16 x, s16 y, s16 z, f32 k)
{
    rot->x += (s16)((s16)(x - rot->x) * k);
    rot->y += (s16)((s16)(y - rot->y) * k);
    rot->z += (s16)((s16)(z - rot->z) * k);
}

/* From linkMatrix: laid down, or upside down, the child's units */
static inline void Loony_Lay(f32 y, f32 z, s16 pitch)
{
    f32 k;

    k = HIPS / 2300.f;
    Matrix_Translate(0.f, y * k, z * k, MTXMODE_APPLY);
    Matrix_RotateXS(pitch, MTXMODE_APPLY);
}

/* A model on his head (in Pack_HeadFrame's frame, set by the limb hook): its +z the way
 * he looks, its +y up, its +x to his left; (fwd, up, left) in the frame's units, size 1: the world's */
static inline void Loony_OnHead(int model, const MtxF* head, f32 fwd, f32 up, f32 left, f32 sx, f32 sy, f32 sz, u32 rgba)
{
    K3_ModelR(model, head, fwd, -up, left, (s16)0x8000, -0x4000, 0, sx * 100.f, sy * 100.f, sz * 100.f, rgba);
}

/* What is under his hat, once that is off: without it his head is open behind. Within K3_Begin(play, 0) */
static inline void Loony_Hair(const MtxF* head)
{
    Loony_OnHead(K3M_BARE_HAIR, head, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 0);
}

/* ...and on his chest (LIMB_UPPER's frame, K3_LimbFrame): (up from his hips, fwd, left) */
static inline void Loony_OnChest(int model, const MtxF* chest, f32 up, f32 fwd, f32 left, f32 sx, f32 sy, f32 sz, u32 rgba)
{
    K3_ModelR(model, chest, up * THICK, fwd * THICK, left * THICK, -0x4000, -0x4000, 0, sx * 100.f * THICK, sy * 100.f * THICK, sz * 100.f * THICK, rgba);
}

/* Something broken up in the air, or popped out of him: each its own way, down onto the floor */
typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     yaw;
    u8      left;       /* Frames, 0: free */
    u8      kind;
}
LoonyBit;

WILD_SHARED void Loony_Toss(LoonyBit* bits, int count, const Vec3f* from, s16 yaw, s16 spread, f32 speed, f32 up, int kind)
{
    LoonyBit* b;

    b = bits;
    for (int i = 0; i < count; ++i)
    {
        if (!bits[i].left)
        {
            b = &bits[i];
            break;
        }
        if (bits[i].left < b->left)
            b = &bits[i];
    }
    yaw += (s16)((Pack_RandF(0.f, 2.f) - 1.f) * spread);
    b->pos = *from;
    b->vel.x = Math_SinS(yaw) * speed;
    b->vel.y = up;
    b->vel.z = Math_CosS(yaw) * speed;
    b->yaw = (s16)Pack_Rand(0x10000);
    b->left = 3 * FPS;
    b->kind = kind;
}

WILD_SHARED void Loony_Bits(PlayState* play, LoonyBit* bits, int count, f32 bounce)
{
    f32 floor;

    for (LoonyBit* b = bits; b < bits + count; ++b)
    {
        if (!b->left)
            continue;
        b->left--;
        b->vel.y -= 1.1f;
        b->pos.x += b->vel.x;
        b->pos.y += b->vel.y;
        b->pos.z += b->vel.z;
        if (b->vel.y > 0.f)
            continue;
        floor = Pack_FloorAt(play, &b->pos, 40.f);
        if (b->pos.y > floor + 2.f)
            continue;
        if (b->pos.y < floor - 60.f)
            continue;
        b->pos.y = floor + 2.f;
        b->vel.y = b->vel.y < -2.f ? -b->vel.y * bounce : 0.f;
        b->vel.x *= 0.6f;
        b->vel.z *= 0.6f;
    }
}

/* Enemies flat as pancakes for a while */
typedef struct
{
    Actor*  actor;
    f32     tall;       /* scale.y as it was */
    u8      left;
}
LoonyFlat;

WILD_SHARED void Loony_Squash(LoonyFlat* list, int count, Actor* a, u8 frames)
{
    LoonyFlat* at;

    at = NULL;
    for (int i = 0; i < count; ++i)
    {
        if (list[i].left && list[i].actor == a)
        {
            list[i].left = frames;
            return;
        }
        if (!list[i].left)
            at = &list[i];
    }
    if (!at)
        return;
    at->actor = a;
    at->tall = a->scale.y;
    at->left = frames;
}

/* Every frame, and with `over` when the effect ends: up again */
WILD_SHARED void Loony_Flats(PlayState* play, LoonyFlat* list, int count, int over)
{
    for (LoonyFlat* f = list; f < list + count; ++f)
    {
        if (!f->left)
            continue;
        if (!Pack_EnemyOk(play, f->actor))
        {
            f->left = 0;
            continue;
        }
        f->left = over ? 0 : f->left - 1;
        if (!f->left)
        {
            f->actor->scale.y = f->tall;
            continue;
        }
        f->actor->scale.y = f->tall * (f->left < 8 ? 1.f - f->left * 0.11f : 0.14f);
        Brawl_Hold(f->actor);
    }
}

/* The main effects that run now */
#define EACH_RUNNING(s) \
    for (ChaosSlot* s = gChaosState.slots; s < gChaosState.slots + SLOTS; ++s) \
        if (s->state == SLOT_TIMED)

/* A full bar, in gChaosState.timer's half frames */
static inline u32 Loony_FullBar(void)
{
    return (u32)gChaosState.config.interval * FPS * 2;
}

static inline f32 Loony_BarFill(void)
{
    f32 fill;

    fill = (f32)gChaosState.timer / (Loony_FullBar() + 1);
    return fill > 1.f ? 1.f : fill;
}

/* Between two colors, k from 0 to 1 */
WILD_SHARED u32 Loony_Mix(u32 a, u32 b, f32 k)
{
    u32 out;
    int from;
    int to;

    out = 0;
    for (int i = 0; i < 32; i += 8)
    {
        from = (a >> i) & 0xff;
        to = (b >> i) & 0xff;
        out |= (u32)(from + (int)((to - from) * k)) << i;
    }
    return out;
}

/* A number and what it counts: "35 s" */
WILD_SHARED void Loony_Count(char* out, const char* before, int n, const char* after)
{
    char num[12];

    Brawl_Copy(out, before);
    Pack_Number(num, n);
    Brawl_Cat(out, num);
    Brawl_Cat(out, after);
}

/* Held out of something solid that stands there */
WILD_SHARED void Loony_Solid(Player* link, const Vec3f* at, f32 r)
{
    f32 d;
    s16 yaw;

    d = Pack_DistXZ(at, &link->actor.world.pos);
    if (d >= r || fabsf(at->y - link->actor.world.pos.y) > 100.f)
        return;
    yaw = d < 1.f ? link->actor.shape.rot.y : Wild_Yaw(at, &link->actor.world.pos);
    Pack_Push(Math_SinS(yaw) * (r - d) * 0.8f, Math_CosS(yaw) * (r - d) * 0.8f);
}

/* A shaft of light over something to find, from the ground up */
WILD_SHARED void Loony_Beacon(const Vec3f* at, f32 high, u32 rgba)
{
    Vec3f top;

    top = *at;
    top.y += high;
    K3_Ray(at, &top, 16.f, rgba);
    K3_Pool(at, 60.f, rgba);
}

/* A tune: a semitone (TUNE_REST: none) and how many beats it lasts, `step` frames each */
#define TUNE_REST       99
typedef struct
{
    s8  tone;
    u8  beats;
}
LoonyNote;

typedef struct
{
    u16 at;             /* The next note */
    u8  left;           /* Frames to it */
}
LoonyTune;

/* Every frame while it plays. 1: a note begins; 2: that was all, it starts over */
WILD_SHARED int Loony_Play(LoonyTune* t, const LoonyNote* notes, int count, int step, u16 sfx)
{
    int over;

    if (t->left)
    {
        t->left--;
        return 0;
    }
    over = t->at >= count;
    if (over)
        t->at = 0;
    if (notes[t->at].tone != TUNE_REST)
        Pack_Tone(sfx, notes[t->at].tone);
    t->left = notes[t->at].beats * step - 1;
    t->at++;
    return over ? 2 : 1;
}

/* A little sign at the right of the screen, under the buttons: a glyph on a coin, and a line of text */
WILD_SHARED void Loony_Plaque(Gfx** dl, f32 y, int glyph, const char* text, u32 accent)
{
    f32 w;

    w = Art_TextWidth(text, 11.f);
    Art_Panel(dl, 294.f - w, y - 7.f, 316.f, y + 7.f, 0x2c2446e0, 0x0a0714e8, (accent & 0xffffff00) | 0xb0);
    Art_Text(dl, 299.f - w, y - 5.5f, text, 0xffffffff, 11.f, ART_SHADOW);
    Art_Circle(dl, 307.f, y, 6.4f, Art_Shade(accent, -0.3f));
    Art_Circle(dl, 307.f, y - 0.4f, 5.6f, Art_Shade(accent, -0.72f));
    Art_Glyph(dl, glyph, 307.f, y, 4.f, Art_Shade(accent, 0.3f));
}

/* What the player is asked to do, low in the middle: text (its button icons too), and a bar if fill >= 0. In Majora's
 * Mask, where the clock is there, on the right and no wider than what is free beside Link */
WILD_SHARED void Loony_Prompt(Gfx** dl, f32 y, const char* text, f32 fill, u32 accent)
{
    f32 x;
    f32 w;
    f32 size;

    x = 160.f;
    size = 13.f;
    w = Art_TextWidth(text, size) * 0.5f;
#if defined(GAME_MM)
    if (y > 120.f && w > 58.f)
    {
        size *= 58.f / w;
        w = 58.f;
    }
#endif
    if (fill >= 0.f && w < 50.f)
        w = 50.f;
    Pack_PromptAt(&x, &y, w + 8.f);
    Art_Panel(dl, x - 8.f - w, y - 9.f, x + 8.f + w, fill >= 0.f ? y + 18.f : y + 9.f, 0x2c2446e8, 0x0a0714f0, (accent & 0xffffff00) | 0xc0);
    Art_Text(dl, x - Art_TextWidth(text, size) * 0.5f, y - 0.5f - size * 0.5f, text, 0xffffffff, size, ART_SHADOW);
    if (fill >= 0.f)
        Art_Bar(dl, x - w, y + 8.f, x + w, y + 13.f, fill > 1.f ? 1.f : fill, accent);
}

#endif
