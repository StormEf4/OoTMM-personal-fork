#ifndef CUSTOM_CHAOS_MEME_LOCAL_H
#define CUSTOM_CHAOS_MEME_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Meme" (CHAOS_PACK_MEME): the memes, the
 * effects borrowed from other games and the screen effects of the fifth list,
 * CHAOS_TO_BE_CONTINUED to CHAOS_GAME_BOY. The Chaos module
 * (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one of
 * them is on, and frees it a little after the last one ends.
 *
 * meme.c    the pack's entry points (kMemeApi), what its files share (the
 *           view, the black and white filter and the picture's box changed
 *           for one frame, enemies held still, the stick, drawing), and the
 *           helpers every pack shares (Custom_Chaos/chaos_pack.inc)
 * jokes.c   the memes: To Be Continued, Stonks, Over 9000, Directed By...
 * games.c   what comes from other games: Mario Kart, Smash, Metal Gear,
 *           Pokemon, Dark Souls, Mortal Kombat...
 * tv.c      the picture, the HUD and the camera
 *
 * Each file gives its hooks in a MemePart (any of them may be NULL), which
 * meme.c calls in turn.
 *
 * The files are split in packs small enough to load in MM's heap, each with
 * its own copy of meme.c (which says at its top which files it calls):
 *   Custom_Chaos_Meme: games.c
 *   Custom_Chaos_MemeJokes: jokes.c
 *   Custom_Chaos_MemeTv: tv.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define PACK_NAME Meme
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
    void (*drawWorld)(PlayState* play);                        /* Things in the world (chaos_3d.h), while wantsLink */
}
MemePart;

extern const MemePart kMemeJokes;
extern const MemePart kMemeGames;
extern const MemePart kMemeTv;

#define QUARTER_HEART   0x04
#define HALF_HEART      0x08
#define ONE_HEART       0x10

#if defined(GAME_OOT)
# define COLOR_GRAY     ((s16)0x8000)
#else
# define COLOR_GRAY     0x8000
#endif
#define COLOR_RED       0x4000

/* Sounds (the same numbers in both games; the others by their NA_SE_ names, combo/sfx_id.h) */
#define SFX_HAMMER      0x180a          /* NA_SE_IT_HAMMER_HIT */
#define SFX_STRIKE      0x1811          /* NA_SE_IT_SWORD_STRIKE */
#define SFX_SKIP        0x083d          /* NA_SE_PL_SKIP */
#define SFX_THUD        0x2896          /* NA_SE_EV_HUMAN_BOUND */
#define SFX_FOUND       0x482c          /* NA_SE_SY_FOUND */
#define SFX_CANCEL      0x480a          /* NA_SE_SY_CANCEL */
#define SFX_TICK        0x4819          /* NA_SE_SY_WARNING_COUNT_N */
#define SFX_STAR        0x4843          /* NA_SE_SY_KINSTA_MARK_APPEAR */
#define SFX_RUPEE_COUNT 0x482f          /* NA_SE_SY_RUPY_COUNT */
#define SFX_LAUGH       0x386a          /* NA_SE_EN_STALTU_LAUGH */
#define SFX_GHOST       0x38ec          /* NA_SE_EN_PO_LAUGH */
#define SFX_WIND        0x2857          /* NA_SE_EV_WIND_TRAP */
#define SFX_HEAVEN      0x2886          /* NA_SE_EV_GOTO_HEAVEN */
#define SFX_TARGET      0x480c          /* NA_SE_SY_ATTENTION_ON */
#define SFX_HEART_PIECE 0x4823          /* NA_SE_SY_PIECE_OF_HEART */
#define SFX_PLAYER_BOUND 0x0850         /* NA_SE_PL_BOUND */
#define VOICE_ATTACK    0x6800          /* NA_SE_VO_LI_SWORD_N: Link's yell as he swings (Pack_Voice) */

/* Player state bits (the same in both games) */
#define P1_SHIELDING    (1 << 22)
#define P1_CARRYING     (1 << 11)
#define P1_FIRST_PERSON (1 << 20)

#if defined(GAME_OOT)
# define A_DO_ACTION(play)  ((play)->interfaceCtx.unk_1ee)
#else
# define A_DO_ACTION(play)  ((play)->interfaceCtx.aButtonDoAction)
#endif

/*
 * meme.c: what the files share
 */
void    Meme_Hold(Actor* a);                    /* Held still this frame, but a hit still lands */
int     Meme_EnemyOk(PlayState* play, Actor* a);    /* Still there (the pointer may be stale) */
void    Meme_ShootAt(PlayState* play, Actor* target, f32 back, s16 params);
void    Meme_Defeat(PlayState* play, Actor* a, s16 params);    /* Down to its last bit of health, and an arrow */
s16     Meme_CamYaw(PlayState* play);
void    Meme_SetStick(Input* input, s8 x, s8 y);
void    Meme_Release(Input* input, u16 buttons);
f32     Meme_StickAmount(Input* input);
void    Meme_BlockInput(Input* input);          /* No stick, no button (nor START) */
int     Meme_Pixels(f32 units, f32 w);
Actor*  Meme_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range);
void    Meme_Quake(PlayState* play, s16 y, s16 frames);
void    Meme_Number(char* buf, int n);
void    Meme_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba);
void    Meme_LinkLights(PlayState* play, u32 rgb);
void    Meme_TextCentered(Gfx** dl, int y, const char* str, u32 rgba);
void    Meme_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale);
void    Meme_Cat(char* dst, const char* src);   /* src added at the end of dst */
void    Meme_Copy(char* dst, const char* src);
f32     Meme_FloorAt(PlayState* play, const Vec3f* pos, f32 up);   /* The floor under pos (from up units above it) */
int     Meme_Clone(PlayState* play, Actor* model, const Vec3f* pos, f32 scale);  /* A copy of that enemy, if it's one the game can copy */
Actor*  Meme_Clonable(PlayState* play, const Vec3f* near);   /* The nearest enemy that can be copied */
u32     Meme_Floor(PlayState* play, Player* link);     /* What Link stands on (SURFACE_MATERIAL_*), or 0xff */

/* The view (eye, at, up, field of view): a part's preDraw changes play->view
 * after Meme_View; it goes back right after the frame is drawn */
View*   Meme_View(PlayState* play);
/* The black and white filter's color for this frame (alpha 0: off) */
void    Meme_Mono(u8 r, u8 g, u8 b, u8 a);
/* The picture drawn in that box for this frame */
void    Meme_Viewport(PlayState* play, int x0, int y0, int x1, int y1);

#define SURFACE_TALL_GRASS  6
#define SURFACE_GRASS       8

#endif
