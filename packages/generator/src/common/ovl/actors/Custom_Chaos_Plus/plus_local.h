#ifndef CUSTOM_CHAOS_PLUS_LOCAL_H
#define CUSTOM_CHAOS_PLUS_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Plus" (CHAOS_PACK_PLUS): the effects from
 * the fourth list, CHAOS_FIRE_TRAIL to CHAOS_BODYGUARD_FAIRY. The Chaos
 * module (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one
 * of them is on, and frees it a little after the last one ends.
 *
 * plus.c    the pack's entry points (kPlusApi), what its files share
 *           (enemies held still, arrows that finish enemies off, the stick
 *           pointed a way in the world, sending Link back to where he came
 *           in), and the helpers every pack shares
 *           (in the module: Custom_Chaos/chaos_lib.h)
 * gear.c    Zelda's items and magic, and the lucky breaks
 * sky.c     places and weather: clouds, heat, sand, lights, hail, stars,
 *           the storm circle, hunger
 * arcade.c  what comes from other games: Mario, Dark Souls, Minecraft...
 * foes.c    enemies, pots, grass and bushes
 * motion.c  how Link moves
 * view.c    the picture and the camera
 * trials.c  challenges and mini-games
 *
 * Each file gives its hooks in a PlusPart (any of them may be NULL), which
 * plus.c calls in turn.
 *
 * The files are split in packs small enough for MM to run a few at once, each
 * with its own copy of plus.c (which says at its top which files it calls):
 *   Custom_Chaos_Plus: view.c
 *   Custom_Chaos_PlusArcade: arcade.c, motion.c
 *   Custom_Chaos_PlusFoes: foes.c
 *   Custom_Chaos_PlusGear: gear.c
 *   Custom_Chaos_PlusSky: sky.c
 *   Custom_Chaos_PlusTrials: trials.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_pack.h"
#include <combo/text.h>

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
    void (*drawWorld)(PlayState* play);         /* Things in the world (chaos_3d.h), while wantsLink */
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);      /* Before each of Link's limbs, while wantsLink */
}
PlusPart;

extern const PlusPart kPlusGear;
extern const PlusPart kPlusSky;
extern const PlusPart kPlusArcade;
extern const PlusPart kPlusFoes;
extern const PlusPart kPlusMotion;
extern const PlusPart kPlusView;
extern const PlusPart kPlusTrials;

/* Actor_SetColorFilter's colors */
#if defined(GAME_OOT)
# define COLOR_BLUE     0
# define COLOR_GRAY     ((s16)0x8000)
#else
# define COLOR_BLUE     0
# define COLOR_GRAY     0x8000
#endif
#define COLOR_RED       0x4000
#define COLOR_NONE      0xffff

#define QUARTER_HEART   0x04
#define HALF_HEART      0x08
#define ONE_HEART       0x10

/* Sounds (the same numbers in both games) */
#define SFX_HOOKSHOT    0x180b          /* NA_SE_IT_HOOKSHOT_CHAIN */
#define SFX_HAMMER      0x180a          /* NA_SE_IT_HAMMER_HIT */
#define SFX_FREEZE      0x28b2          /* NA_SE_EV_ICE_FREEZE */
#define SFX_ICE_BREAK   0x183b          /* NA_SE_IT_EXPLOSION_ICE */
#define SFX_GHOST       0x38ec          /* NA_SE_EN_PO_LAUGH */
#define SFX_LAUGH       0x386a          /* NA_SE_EN_STALTU_LAUGH */
#define SFX_ROCK        0x2852          /* NA_SE_EV_ROCK_BROKEN */
#define SFX_WOOD        0x28c9          /* NA_SE_EV_WOOD_BOUND */
#define SFX_IGNITE      0x2822          /* NA_SE_EV_FLAME_IGNITION */
#define SFX_TICK        0x4819          /* NA_SE_SY_WARNING_COUNT_N */
#define SFX_TICK_END    0x481a          /* NA_SE_SY_WARNING_COUNT_E */
#define SFX_LIGHT_HIT   0x3836          /* NA_SE_EN_LIGHT_ARROW_HIT */
#define SFX_WIND        0x2857          /* NA_SE_EV_WIND_TRAP */
#define SFX_THUD        0x2896          /* NA_SE_EV_HUMAN_BOUND */
#define SFX_FOUND       0x482c          /* NA_SE_SY_FOUND */
#define SFX_OWL         0x38b6          /* NA_SE_EN_KAICHO_CRY */
#define SFX_STRIKE      0x1811          /* NA_SE_IT_SWORD_STRIKE */
#define SFX_PILLAR      0x2833          /* NA_SE_EV_FIRE_PILLAR */
#define SFX_LASH        0x181e          /* NA_SE_IT_LASH */
#define SFX_BLOCK       0x2835          /* NA_SE_EV_BLOCK_BOUND */
#define SFX_DIRT        0x2870          /* NA_SE_EV_FALL_DOWN_DIRT */
#define SFX_STONE       0x2893          /* NA_SE_EV_STONEDOOR_STOP */
#define SFX_HEAVEN      0x2886          /* NA_SE_EV_GOTO_HEAVEN */
#define SFX_TARGET      0x480c          /* NA_SE_SY_ATTENTION_ON */
#define SFX_HEART_PIECE 0x4823          /* NA_SE_SY_PIECE_OF_HEART */
#define SFX_SKIP        0x083d          /* NA_SE_PL_SKIP */
#define SFX_METRONOME   0x4836          /* NA_SE_SY_METRONOME */
#define SFX_CANCEL      0x480a          /* NA_SE_SY_CANCEL */
#define SFX_ARROW       0x1804          /* NA_SE_IT_ARROW_SHOT */
#define SFX_STAR        0x4843          /* NA_SE_SY_KINSTA_MARK_APPEAR */
#define SFX_RUPEE_COUNT 0x482f          /* NA_SE_SY_RUPY_COUNT */
#define SFX_PLAYER_BOUND 0x0850         /* NA_SE_PL_BOUND */

/* Player state bits (the same in both games) */
#define P1_SHIELDING    (1 << 22)
#define P1_CARRYING     (1 << 11)

/* The sword is in Link's hand (PLAYER_IA_SWORD_*) */
#if defined(GAME_OOT)
# define SWORD_IN_HAND(l)   ((l)->heldItemAction >= 3 && (l)->heldItemAction <= 5)
#else
# define SWORD_IN_HAND(l)   ((l)->heldItemAction >= 3 && (l)->heldItemAction <= 6)
#endif

#define STICK_DEAD      8

/*
 * plus.c: what the files share
 */
int     Plus_SwordOnB(void);                    /* A sword is the B button's item */
void    Plus_Hold(Actor* a);                    /* Held still this frame, but a hit still lands */
void    Plus_Stun(Actor* a, u16 frames, u16 color, u8 ice);   /* Held still for a while (ice: in a block of ice) */
int     Plus_Stunned(Actor* a);
void    Plus_ShootAt(PlayState* play, Actor* target, f32 back, s16 params);    /* An arrow from close by into it */
void    Plus_Defeat(PlayState* play, Actor* a, s16 params);  /* Down to its last bit of health, and an arrow: gone, unless arrows can't hurt it */
void    Plus_VoidOut(PlayState* play);          /* Back to where Link came into the area, as when he falls into a pit */
s16     Plus_CamYaw(PlayState* play);           /* Which way the stick's up points */
void    Plus_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount);   /* The stick that walks Link that way */
void    Plus_SetStick(Input* input, s8 x, s8 y);
void    Plus_Press(Input* input, u16 buttons);
void    Plus_Release(Input* input, u16 buttons);
f32     Plus_StickAmount(Input* input);
int     Plus_Pixels(f32 units, f32 w);          /* How big that many units look, that far away (Pack_Project's w) */
Actor*  Plus_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range, int ground);
int     Plus_EnemyOk(PlayState* play, Actor* a);   /* Still there (the pointer may be stale) */
Actor*  Plus_FindActor(PlayState* play, int cat, s16 id);
void    Plus_SetHealth(s16 health);             /* Health set by an effect: not damage for Double Damage */
u8*     Plus_ActorByte(Actor* a, u8 tag, u8 make);  /* A byte of the pack's own for that enemy (NULL: no room) */

/* Plus_ActorByte's tags */
enum
{
    BYTE_FIRE = 1,      /* Fire Trail: frames to its next burn */
    BYTE_MAX_HEALTH,    /* Health Bars: the most health seen */
    BYTE_HITS,          /* Shrinking Enemies: hits taken */
    BYTE_AGE,           /* Growing Enemies: seconds alive */
    BYTE_PINATA,        /* Enemy Pinata: the health it had */
    BYTE_STAR,          /* Star Power and Goomba Stomp: frames before it can be hit again */
};
void    Plus_AddRupees(s16 n);                  /* Rupees added at once, not counted as picked up */
void    Plus_Quake(PlayState* play, s16 y, s16 frames);
void    Plus_Number(char* buf, int n);          /* n written in decimal */
void    Plus_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba);
void    Plus_LinkLights(PlayState* play, u32 rgb);     /* Link drawn lit in that color (from a linkMatrix hook) */
void    Plus_TextCentered(Gfx** dl, int y, const char* str, u32 rgba);
void    Plus_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale);

#endif
