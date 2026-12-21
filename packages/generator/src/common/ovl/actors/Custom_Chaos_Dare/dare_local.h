#ifndef CUSTOM_CHAOS_DARE_LOCAL_H
#define CUSTOM_CHAOS_DARE_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Dare" (CHAOS_PACK_DARE): how Link moves,
 * the enemies and people, the gear, the dares and punishments and the lucky
 * breaks of the fifth list, CHAOS_DOUBLE_JUMP to CHAOS_UNSHAKABLE, and two of
 * the module's own effects in the game that has nothing of its own for them
 * (Bees in Ocarina of Time, Arwing Attack in Majora's Mask). The Chaos
 * module (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one
 * of them is on, and frees it a little after the last one ends.
 *
 * dare.c    the pack's entry points (kDareApi), what its files share (the
 *           stick and buttons, enemies held still or copied, Link's
 *           colors, drawing), and the helpers every pack shares
 *           (Custom_Chaos/chaos_pack.inc)
 * moves.c   how Link moves: Double Jump, Backwards Long Jump, Momentum...
 * mobs.c    enemies and people: Hydra, Bullet Hell, Pickpockets...
 * items.c   the gear: Spread Shot, Sword Toss, Blood Magic...
 * dares.c   the dares and punishments: Hot Potato, Get Out, Medusa...
 * luck.c    the lucky breaks: Rupee Armor, Three-Hit Shield...
 * crossover.c  Bees (OoT) and Arwing Attack (MM), built of our own
 *
 * Each file gives its hooks in a DarePart (any of them may be NULL), which
 * dare.c calls in turn.
 *
 * The files are split in packs small enough to load in MM's heap, each with
 * its own copy of dare.c (which says at its top which files it calls):
 *   Custom_Chaos_Dare: mobs.c, dares.c
 *   Custom_Chaos_DareGear: moves.c, items.c, luck.c, crossover.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define PACK_NAME Dare
#include "../Custom_Chaos/chaos_pack.h"

typedef struct
{
    int  (*canPick)(PlayState* play, int effect);
    void (*start)(PlayState* play, int effect);
    void (*end)(PlayState* play, int effect);
    int  (*fire)(PlayState* play, Player* link, int effect);   /* 1 done, 0 try again, -1 not mine */
    void (*update)(PlayState* play, Player* link);             /* Every frame, control or not */
    void (*newScene)(void);
    void (*preDraw)(PlayState* play);
    void (*postDraw)(PlayState* play);
    void (*drawHud)(PlayState* play, Gfx** dl);
    int  (*wantsLink)(void);
    void (*linkMatrix)(Actor* link, PlayState* play);
    int  (*busy)(void);
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);    /* While wantsLink */
    void (*drawWorld)(PlayState* play);                         /* Things in the world (chaos_3d.h), while wantsLink */
}
DarePart;

extern const DarePart kDareMoves;
extern const DarePart kDareMobs;
extern const DarePart kDareItems;
extern const DarePart kDareDares;
extern const DarePart kDareLuck;
extern const DarePart kDareCrossover;

#define QUARTER_HEART   0x04
#define HALF_HEART      0x08
#define ONE_HEART       0x10

/* Sounds (the same numbers in both games; the others by their NA_SE_ names, combo/sfx_id.h) */
#define SFX_SKIP        0x083d          /* NA_SE_PL_SKIP */
#define SFX_THUD        0x2896          /* NA_SE_EV_HUMAN_BOUND */
#define SFX_TICK        0x4819          /* NA_SE_SY_WARNING_COUNT_N */
#define SFX_TICK_END    0x481a          /* NA_SE_SY_WARNING_COUNT_E */
#define SFX_GHOST       0x38ec          /* NA_SE_EN_PO_LAUGH */
#define SFX_TARGET      0x480c          /* NA_SE_SY_ATTENTION_ON */
#define SFX_CANCEL      0x480a          /* NA_SE_SY_CANCEL */
#define SFX_STONE       0x2893          /* NA_SE_EV_STONEDOOR_STOP */
#define SFX_FREEZE      0x28b2          /* NA_SE_EV_ICE_FREEZE */
#define SFX_ICE_BREAK   0x183b          /* NA_SE_IT_EXPLOSION_ICE */
#define SFX_LAUGH       0x386a          /* NA_SE_EN_STALTU_LAUGH */
#define SFX_ARROW       0x1804          /* NA_SE_IT_ARROW_SHOT */
#define SFX_STRIKE      0x1811          /* NA_SE_IT_SWORD_STRIKE */
#define SFX_HAMMER      0x180a          /* NA_SE_IT_HAMMER_HIT */
#define SFX_FOUND       0x482c          /* NA_SE_SY_FOUND */
#define SFX_RUPEE_COUNT 0x482f          /* NA_SE_SY_RUPY_COUNT */
#define VOICE_ATTACK    0x6800          /* NA_SE_VO_LI_SWORD_N: Link's yell as he swings (Pack_Voice) */

/* Player state bits (the same in both games) */
#define P1_SHIELDING    (1 << 22)
#define P1_FIRST_PERSON (1 << 20)

/* Arrows: shot by Link's bow or slingshot, and the hookshot (OoT ArmsHook / MM Actor_ArmsHook) */
#if defined(GAME_OOT)
# define HOOK_TIMER(a)      (*(s16*)((u8*)(a) + 0x210))
# define HOOK_GRABBED(a)    (*(Actor**)((u8*)(a) + 0x200))
#else
# define HOOK_TIMER(a)      (*(s16*)((u8*)(a) + 0x20a))
# define HOOK_GRABBED(a)    (*(Actor**)((u8*)(a) + 0x1f8))
#endif

/*
 * dare.c: what the files share
 */
void    Dare_Hold(Actor* a);                    /* Held still this frame, but a hit still lands */
int     Dare_EnemyOk(PlayState* play, Actor* a);    /* Still there (the pointer may be stale) */
int     Dare_ActorOk(PlayState* play, Actor* a, int cat);
void    Dare_ShootAt(PlayState* play, Actor* target, f32 back, s16 params);
s16     Dare_CamYaw(PlayState* play);
void    Dare_SetStick(Input* input, s8 x, s8 y);
void    Dare_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount);
s16     Dare_StickYaw(PlayState* play, Input* input);     /* Where the stick points, in the world */
f32     Dare_StickAmount(Input* input);
void    Dare_Press(Input* input, u16 buttons);
void    Dare_Release(Input* input, u16 buttons);
void    Dare_BlockInput(Input* input);
int     Dare_Pixels(f32 units, f32 w);
Actor*  Dare_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range);
void    Dare_Number(char* buf, int n);
void    Dare_Cat(char* dst, const char* src);
void    Dare_Copy(char* dst, const char* src);
void    Dare_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba);
void    Dare_LinkLights(PlayState* play, u32 rgb);
void    Dare_TextCentered(Gfx** dl, int y, const char* str, u32 rgba);
void    Dare_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale);
void    Dare_Heart(Gfx** dl, int x, int y, int px, u32 rgba);
void    Dare_Bubble(Gfx** dl, int cx, int bottom, const char* text, u32 fill, u32 ink);
Actor*  Dare_Clonable(PlayState* play, const Vec3f* near, f32 range);
Actor*  Dare_Clone(PlayState* play, s16 id, s16 params, const Vec3f* pos, f32 scale);
int     Dare_CanClone(s16 id);
int     Dare_SwordOnB(void);
u8      Dare_CItem(int button);                 /* The item on a C button (1 to 3) */
void    Dare_Hurt(PlayState* play, Player* link, s16 damage, int zap);   /* Pack_Hurt, at most once a second */
int     Dare_Hurting(void);
void    Dare_Banner(const char* text, u32 rgba, u8 frames);
int     Dare_HurtTaken(void);                   /* Health lost this frame (vs. the last frame) */

#endif
