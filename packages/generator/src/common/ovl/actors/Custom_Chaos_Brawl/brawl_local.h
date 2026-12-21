#ifndef CUSTOM_CHAOS_BRAWL_LOCAL_H
#define CUSTOM_CHAOS_BRAWL_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Brawl" (CHAOS_PACK_BRAWL): the enemies,
 * items, dares and Link's body of the sixth list, CHAOS_GIGACHAD to
 * CHAOS_CLOWN_SHOES, and the effects added after them (CHAOS_TRIVIA_TIME). The Chaos module (src/common/ovl/actors/Custom_Chaos/)
 * loads this pack only while one of them is on, and frees it a little after
 * the last one ends.
 *
 * brawl.c   the pack's entry points (kBrawlApi), what its files share
 *           (enemies held still or knocked away, arrows and bombs of its own,
 *           Link's push, drawing), and the helpers every pack shares
 *           (Custom_Chaos/chaos_pack.inc)
 * foes.c    the enemies: Enemy Shields, Twins, Hungry Enemies, Sore Losers,
 *           Hecklers, Bounty Target, Pack Tactics, Grudge Holder, Healers...
 * gear.c    Link's items: Mega Arrows, Sticky Bombs, Homing Bombchus,
 *           Boomerang Throws, Heavy Sword, Loot Boxes, DLC Items...
 * dares.c   the dares: Mirror Damage, Exploding Doors, Laser Grid, Back to
 *           Square One, Vampire, No Pause, Cursed Blade, Overheat...
 * body.c    Link's body: Gigachad, Muscle Link, Puppet Strings, Cucco Head,
 *           Anime Run, Sweaty Link and Clown Shoes
 * trivia.c  Trivia Time (built later, from the third list)
 *
 * Each file gives its hooks in a BrawlPart (any of them may be NULL), which
 * brawl.c calls in turn.
 *
 * The files are split in packs small enough to load in MM's heap, each with
 * its own copy of brawl.c (which says at its top which files it calls):
 *   Custom_Chaos_Brawl: foes.c, trivia.c
 *   Custom_Chaos_BrawlGear: gear.c, body.c, dares.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define PACK_NAME Brawl
#include "../Custom_Chaos/chaos_pack.h"

typedef struct
{
    int  (*canPick)(PlayState* play, int effect);
    void (*start)(PlayState* play, int effect);
    void (*end)(PlayState* play, int effect);
    void (*update)(PlayState* play, Player* link);             /* Every frame, control or not */
    void (*newScene)(void);
    void (*preDraw)(PlayState* play);
    void (*drawHud)(PlayState* play, Gfx** dl);
    int  (*wantsLink)(void);                                   /* Link is drawn through the hooks below */
    void (*linkMatrix)(Actor* link, PlayState* play);
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
    void (*drawWorld)(PlayState* play);                         /* Things in the world (chaos_3d.h), while wantsLink */
}
BrawlPart;

extern const BrawlPart kBrawlFoes;
extern const BrawlPart kBrawlGear;
extern const BrawlPart kBrawlDares;
extern const BrawlPart kBrawlBody;
extern const BrawlPart kBrawlTrivia;

int     BrawlTrivia_Busy(void);                 /* A question or its answer is on the screen */

#define QUARTER_HEART   0x04
#define HALF_HEART      0x08
#define ONE_HEART       0x10

/* Sounds (the same numbers in both games; the others by their NA_SE_ names, combo/sfx_id.h) */
#define SFX_SKIP        0x083d          /* NA_SE_PL_SKIP */
#define SFX_THUD        0x2896          /* NA_SE_EV_HUMAN_BOUND */
#define SFX_TICK        0x4819          /* NA_SE_SY_WARNING_COUNT_N */
#define SFX_TARGET      0x480c          /* NA_SE_SY_ATTENTION_ON */
#define SFX_CANCEL      0x480a          /* NA_SE_SY_CANCEL */
#define SFX_STRIKE      0x1811          /* NA_SE_IT_SWORD_STRIKE */
#define SFX_HAMMER      0x180a          /* NA_SE_IT_HAMMER_HIT */
#define SFX_FOUND       0x482c          /* NA_SE_SY_FOUND */
#define SFX_LAUGH       0x386a          /* NA_SE_EN_STALTU_LAUGH */
#define SFX_FREEZE      0x28b2          /* NA_SE_EV_ICE_FREEZE */
#define SFX_IGNITE      0x2822          /* NA_SE_EV_FLAME_IGNITION */
#define SFX_RUPEE_COUNT 0x482f          /* NA_SE_SY_RUPY_COUNT */

/* Player state bits (the same in both games) */
#define P1_SHIELDING    (1 << 22)
#define P1_CARRYING     (1 << 11)
#define P1_FIRST_PERSON (1 << 20)

/* Link's body parts (bodyPartsPos), the same in both games */
#define BP_WAIST        0
#define BP_R_FOOT       3
#define BP_L_FOOT       6
#define BP_HEAD         7
#define BP_L_HAND       12
#define BP_R_HAND       15

/* The arrow kinds (EnArrow's params) of both games */
#define ARROW_FIRE      3
#define ARROW_ICE       4

/* The kind of hit spark (EnemyNativeFixedHitMark) */
#define HITMARK_WHITE   0
#define HITMARK_METAL   3

/*
 * brawl.c: what the files share
 */
void    Brawl_Hold(Actor* a);                   /* Held still this frame, but a hit still lands */
int     Brawl_ActorOk(PlayState* play, Actor* a, int cat);  /* Still there (the pointer may be stale) */
int     Brawl_EnemyOk(PlayState* play, Actor* a);
void    Brawl_ShootAt(PlayState* play, Actor* target, f32 back, s16 params);
void    Brawl_Defeat(PlayState* play, Actor* a, s16 params);
Actor*  Brawl_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range);
s16     Brawl_CamYaw(PlayState* play);
void    Brawl_SetStick(Input* input, s8 x, s8 y);
void    Brawl_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount);
s16     Brawl_StickYaw(PlayState* play, Input* input);
f32     Brawl_StickAmount(Input* input);
void    Brawl_Press(Input* input, u16 buttons);
void    Brawl_Release(Input* input, u16 buttons);
void    Brawl_BlockInput(Input* input);
void    Brawl_Turn(Player* link, s16 yaw);
void    Brawl_Stop(PlayState* play, Input* input);
int     Brawl_Pixels(f32 units, f32 w);
void    Brawl_Quake(PlayState* play, s16 y, s16 frames);
void    Brawl_Number(char* buf, int n);
void    Brawl_Cat(char* dst, const char* src);
void    Brawl_Copy(char* dst, const char* src);
void    Brawl_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba);
void    Brawl_Line(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba);
void    Brawl_TextCentered(Gfx** dl, int y, const char* str, u32 rgba);
void    Brawl_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale);
void    Brawl_Bubble(Gfx** dl, int cx, int bottom, const char* text, u32 fill, u32 ink);
void    Brawl_Banner(const char* text, u32 rgba, u8 frames);
int     Brawl_HurtTaken(void);                  /* Health lost this frame (vs. the last frame) */
int     Brawl_HitPending(Player* link);         /* A hit on Link the game is about to count */
void    Brawl_CancelHit(Player* link);          /* That hit costs him no health */
f32     Brawl_FloorAt(PlayState* play, const Vec3f* pos, f32 up);
int     Brawl_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to);   /* A wall between */
void    Brawl_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed);  /* Along the floor, never through a wall */
int     Brawl_Outside(PlayState* play, const Vec3f* pos, f32 margin);   /* Off the screen */
int     Brawl_SwordOnB(void);
void    Brawl_VoidOut(PlayState* play);         /* Back to where Link came into the area, as from a pit */
void    Brawl_Mono(u8 r, u8 g, u8 b, u8 a);     /* The black and white filter's color for this frame (alpha 0: off) */

void    Brawl_Knock(Actor* a, s16 yaw, f32 dist);   /* Slid that far away over a few frames, never through a wall */
Actor*  Brawl_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);   /* An arrow of this pack's, not Link's */
void    Brawl_Mine(Actor* a);                   /* An arrow or bomb this pack made */
int     Brawl_IsMine(Actor* a);
void    Brawl_Push(Player* link, s16 yaw, f32 speed);   /* Moved that way this frame, as by a current */
void    Brawl_HitMark(PlayState* play, int type, const Vec3f* pos);
u8      Brawl_CItem(int c);                     /* The item on C-left (1), C-down (2) or C-right (3) */
void    Brawl_Cucco(Gfx** dl, int x, int y, int r, int facing, u32 eye);  /* A cucco, drawn; facing -1 left, 1 right */
int     Brawl_ScaleLimb(PlayState* play, Gfx** dList, Vec3f* pos, Vec3s* rot, f32 x, f32 y, f32 z);  /* Drawn bigger, its own matrix: its children as they were */

#endif
