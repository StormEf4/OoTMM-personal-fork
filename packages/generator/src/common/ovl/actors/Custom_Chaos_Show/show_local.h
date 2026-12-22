#ifndef CUSTOM_CHAOS_SHOW_LOCAL_H
#define CUSTOM_CHAOS_SHOW_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Show" (CHAOS_PACK_SHOW): the memes, the
 * effects borrowed from other games, the fake cutscenes and the screen
 * effects of the sixth list, CHAOS_PRESS_F to CHAOS_JUMPSCARE. The Chaos
 * module (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one
 * of them is on, and frees it a little after the last one ends.
 *
 * show.c    the pack's entry points (kShowApi), what its files share (the
 *           view and the black and white filter changed for one frame, the
 *           stick and buttons, enemies held still, a banner, drawing), and
 *           the helpers every pack shares (in the module: Custom_Chaos/chaos_lib.h)
 * memes.c   the memes: Press F, Sus, UNO Reverse, POV, Yeet...
 * games.c   what comes from other games: Minecraft's creeper, Tetris,
 *           Doom, Kirby, Pokemon, Sonic, Smash, Animal Crossing, QWOP...
 * scenes.c  the fake cutscenes: Flashback, Plot Twist, Dream Sequence,
 *           Cliffhanger, Opening Credits...
 * screen.c  the picture and the camera: Photo Filters, Streamer Mode, the
 *           paperclip, Helmet Cam, Film Noir and the Jumpscare
 *
 * Each file gives its hooks in a ShowPart (any of them may be NULL), which
 * show.c calls in turn.
 *
 * The files are split in packs small enough for MM to run a few at once, each
 * with its own copy of show.c (which says at its top which files it calls):
 *   Custom_Chaos_Show: games.c
 *   Custom_Chaos_ShowMemes: memes.c
 *   Custom_Chaos_ShowScenes: scenes.c
 *   Custom_Chaos_ShowScreen: screen.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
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
    int  (*busy)(void);
    int  (*wantsLink)(void);                                   /* Link is drawn through the hooks below */
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
    void (*drawWorld)(PlayState* play);                        /* Things in the world (chaos_3d.h), while wantsLink */
}
ShowPart;

extern const ShowPart kShowMemes;
extern const ShowPart kShowGames;
extern const ShowPart kShowScenes;
extern const ShowPart kShowScreen;

#define QUARTER_HEART   0x04
#define HALF_HEART      0x08
#define ONE_HEART       0x10

/* Sounds (the same numbers in both games; the others by their NA_SE_ names, combo/sfx_id.h) */
#define SFX_SKIP        0x083d          /* NA_SE_PL_SKIP */
#define SFX_THUD        0x2896          /* NA_SE_EV_HUMAN_BOUND */
#define SFX_TICK        0x4819          /* NA_SE_SY_WARNING_COUNT_N */
#define SFX_TICK_END    0x481a          /* NA_SE_SY_WARNING_COUNT_E */
#define SFX_TARGET      0x480c          /* NA_SE_SY_ATTENTION_ON */
#define SFX_CANCEL      0x480a          /* NA_SE_SY_CANCEL */
#define SFX_STRIKE      0x1811          /* NA_SE_IT_SWORD_STRIKE */
#define SFX_FOUND       0x482c          /* NA_SE_SY_FOUND */
#define SFX_STAR        0x4843          /* NA_SE_SY_KINSTA_MARK_APPEAR */
#define SFX_RUPEE_COUNT 0x482f          /* NA_SE_SY_RUPY_COUNT */
#define SFX_LAUGH       0x386a          /* NA_SE_EN_STALTU_LAUGH */
#define SFX_GHOST       0x38ec          /* NA_SE_EN_PO_LAUGH */
#define SFX_HEAVEN      0x2886          /* NA_SE_EV_GOTO_HEAVEN */
#define SFX_HEART_PIECE 0x4823          /* NA_SE_SY_PIECE_OF_HEART */
#define VOICE_ATTACK    0x6800          /* NA_SE_VO_LI_SWORD_N (Pack_Voice) */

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

/*
 * show.c: what the files share
 */
void    Show_Hold(Actor* a);                    /* Held still this frame, but a hit still lands */
int     Show_ActorOk(PlayState* play, Actor* a, int cat);  /* Still there (the pointer may be stale) */
int     Show_EnemyOk(PlayState* play, Actor* a);
void    Show_ShootAt(PlayState* play, Actor* target, f32 back, s16 params);
void    Show_Defeat(PlayState* play, Actor* a, s16 params);    /* Down to its last bit of health, and an arrow */
Actor*  Show_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range);
s16     Show_CamYaw(PlayState* play);
void    Show_SetStick(Input* input, s8 x, s8 y);
void    Show_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount);
s16     Show_StickYaw(PlayState* play, Input* input);
f32     Show_StickAmount(Input* input);
void    Show_Press(Input* input, u16 buttons);
void    Show_Release(Input* input, u16 buttons);
void    Show_BlockInput(Input* input);          /* No stick, no button (nor START) */
void    Show_Turn(Player* link, s16 yaw);        /* Link faces that way */
void    Show_Stop(PlayState* play, Input* input);   /* Everything, Link too, holds still this frame */
int     Show_Pixels(f32 units, f32 w);
void    Show_Quake(PlayState* play, s16 y, s16 frames);
void    Show_Number(char* buf, int n);
void    Show_Cat(char* dst, const char* src);
void    Show_Copy(char* dst, const char* src);
void    Show_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba);
void    Show_Line(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba);
void    Show_Arrow(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba);  /* Pointing at (x1, y1) */
void    Show_TextCentered(Gfx** dl, int y, const char* str, u32 rgba);
void    Show_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale);
void    Show_TextBox(Gfx** dl, const char* text, int chars);   /* A text box at the bottom, the first `chars` letters of text ('\n': a new line) */
void    Show_Face(Gfx** dl, int cx, int cy, int size, int mood);    /* Link's face, drawn */
void    Show_Banner(const char* text, u32 rgba, u8 frames);
int     Show_HurtTaken(void);                   /* Health lost this frame (vs. the last frame) */
int     Show_HitPending(Player* link);          /* A hit on Link the game is about to count */
void    Show_LethalHit(Player* link);           /* That hit kills him (the game's own death: fairies work) */
void    Show_CancelHit(Player* link);           /* That hit costs him no health */
f32     Show_FloorAt(PlayState* play, const Vec3f* pos, f32 up);
int     Show_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to);   /* A wall between */
void    Show_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed);  /* Along the floor, never through a wall */
int     Show_Outside(PlayState* play, const Vec3f* pos, f32 margin);   /* Off the screen */
int     Show_SwordOnB(void);
void    Show_VoidOut(PlayState* play);          /* Back to where Link came into the area, as from a pit */

/* Faces for Show_Face */
enum
{
    FACE_CALM,
    FACE_SHOCK,
    FACE_GRIN,
    FACE_HURT,
};

/* The view (eye, at, up, field of view): a part's preDraw changes play->view
 * after Show_View; it goes back right after the frame is drawn */
View*   Show_View(PlayState* play);
/* The black and white filter's color for this frame (alpha 0: off) */
void    Show_Mono(u8 r, u8 g, u8 b, u8 a);

#endif
