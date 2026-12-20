#ifndef CUSTOM_CHAOS_FUN_LOCAL_H
#define CUSTOM_CHAOS_FUN_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Fun" (CHAOS_PACK_FUN): the effects from the
 * third list, CHAOS_T_POSE to CHAOS_SLIP_N_SLIDE. The Chaos module
 * (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one of
 * them is on, and frees it a little after the last one ends.
 *
 * fun.c    the pack's entry points (kFunApi), what happened this frame (hits,
 *          jumps, landings, kills...), and what the other files share:
 *          drawing on the screen, confetti and the like, numbers that fly
 * body.c   Link's body and his own antics: limbs, poses, hiccups...
 * props.c  enemies, people, the fairy, swords, bombs and rupees
 * gags.c   what goes over the picture: pop-ups, captions, chat, text boxes,
 *          mini-games
 * moves.c  how Link moves, the camera, confetti and bubbles
 *
 * Being loaded anywhere there's room, the pack can't use the Chaos module's
 * functions or data by name: the few it needs come through gFunCore
 * (ChaosCore). The macros below give them their usual names, and the names
 * it must not use point nowhere, so using one by mistake doesn't link.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_local.h"
#include <combo/custom.h>
#include <combo/effect.h>

extern const ChaosCore* gFunCore;

#define gChaosState         (*gFunCore->state)
#define kChaosEffects       kChaosEffects_is_not_in_the_pack
#define ChaosFx_Slot        Fun_Slot
#define ChaosFx_Running     Fun_Running
#define ChaosFx_Rand        Fun_Rand
#define ChaosFx_RandF       Fun_RandF
#define ChaosFx_End         Fun_End
#define ChaosFx_Explode     Fun_Explode
#define ChaosFx_Arrow       Fun_Arrow
#define ChaosFx_LiveEnemy   Fun_LiveEnemy
#define ChaosFx_Enemies     Fun_Enemies
#define ChaosFx_SetHealth   ChaosFx_SetHealth_is_not_in_the_pack
#define ChaosFx_EnemyCount  ChaosFx_EnemyCount_is_not_in_the_pack
#define ChaosFx_Npc         ChaosFx_Npc_is_not_in_the_pack
#define ChaosFx_BombFuse    ChaosFx_BombFuse_is_not_in_the_pack
#define ChaosFx_Pack        ChaosFx_Pack_is_not_in_the_pack
#define ChaosLink_Trip      Fun_Trip
#define ChaosLink_Fling     gFunCore->fling
#define ChaosLink_SafeFall  gFunCore->safeFall
#define ChaosScreen_Flash   gFunCore->flash

#if defined(GAME_OOT)
f32 BgCheck_EntityRaycastFloor1(CollisionContext* colCtx, CollisionPoly** outPoly, Vec3f* pos);
#endif

#define SCREEN_W        320
#define SCREEN_H        240

/* Link's limbs (the same in both games) */
#define LIMB_ROOT       1
#define LIMB_WAIST      2
#define LIMB_LOWER      3
#define LIMB_R_THIGH    4
#define LIMB_R_SHIN     5
#define LIMB_R_FOOT     6
#define LIMB_L_THIGH    7
#define LIMB_L_SHIN     8
#define LIMB_L_FOOT     9
#define LIMB_UPPER      10
#define LIMB_HEAD       11
#define LIMB_HAT        12
#define LIMB_COLLAR     13
#define LIMB_L_SHOULDER 14
#define LIMB_L_FOREARM  15
#define LIMB_L_HAND     16
#define LIMB_R_SHOULDER 17
#define LIMB_R_FOREARM  18
#define LIMB_R_HAND     19
#define LIMB_SHEATH     20
#define LIMB_TORSO      21
#define LIMB_MAX        22

#define P1_CHARGING     (1 << 12)       /* Holding B for a spin attack (both games) */
#define P1_Z_TARGET     ((1 << 4) | (1 << 17))
#define P2_OCARINA      (1 << 27)       /* Playing the ocarina (both games) */

#if defined(GAME_OOT)
# define LINK_FAIRY(l)  ((l)->naviActor)
#else
# define LINK_FAIRY(l)  ((l)->tatlActor)
#endif

/* Vanilla EnBom: the frames to its explosion */
#if defined(GAME_OOT)
# define BOMB_TIMER(a)  (*(s16*)((u8*)(a) + 0x1f8))
#else
# define BOMB_TIMER(a)  (*(s16*)((u8*)(a) + 0x1f0))
#endif

/* Sounds (the same numbers in both games) */
#define SFX_EXPLOSION   0x180e          /* NA_SE_IT_BOMB_EXPLOSION */
#define SFX_FUSE        0x180d          /* NA_SE_IT_BOMB_IGNIT */
#define SFX_BOUND       0x282f          /* NA_SE_EV_BOMB_BOUND */
#define SFX_DECIDE      0x4808          /* NA_SE_SY_DECIDE */
#define SFX_CURSOR      0x4809          /* NA_SE_SY_CURSOR */
#define SFX_ZOOM        0x4813          /* NA_SE_SY_CAMERA_ZOOM_UP */
#define SFX_POP         0x4818          /* NA_SE_SY_MESSAGE_PASS */
#define SFX_ITEM        0x4824          /* NA_SE_SY_GET_ITEM */
#define SFX_SWING       0x1801          /* NA_SE_IT_SWORD_SWING */
#define SFX_BOX         0x4807          /* NA_SE_SY_TRE_BOX_APPEAR */
#define SFX_FIVE        0x28e8          /* NA_SE_EV_FIVE_COUNT_LUPY */
/* Link's voice (the adult's number: Fun_Voice picks his age's or form's) */
#define VOICE_DAMAGE    0x6805          /* NA_SE_VO_LI_DAMAGE_S */
#define VOICE_FALL      0x6808          /* NA_SE_VO_LI_FALL_L */
#define VOICE_SNEEZE    0x680e          /* NA_SE_VO_LI_SNEEZE */
#define VOICE_GROAN     0x6813          /* NA_SE_VO_LI_GROAN */
#define VOICE_SURPRISE  0x6816          /* NA_SE_VO_LI_SURPRISE */

/* What happened this frame (only while the player has control) */
#define FUN_HITS        6

typedef struct
{
    u8      hit;            /* Link was hit */
    s16     hurt;           /* Health he lost to it */
    u8      jumped;         /* He left the ground going up */
    u8      landed;         /* He landed... */
    u8      airFrames;      /* ...after this many frames in the air (so far, while in the air) */
    f32     drop;           /* ...from this high above */
    u8      rolled;         /* A roll began */
    u8      swung;          /* A swing of his sword (or punch, or kick) began */
    u8      spin;           /* A spin attack began */
    u8      hammer;         /* A swing of the Megaton Hammer began */
    s16     rupees;         /* Rupees he got */
    u8      room;           /* A new room or a new scene */
    u8      talked;         /* A text box opened */
    u8      used;           /* He pressed B or a C button */
    u8      ground;         /* On the ground now */
    u8      enemyHits;      /* Enemies hurt this frame... */
    Actor*  hitEnemy[FUN_HITS];
    u8      swordHit[FUN_HITS]; /* ...by his sword (it was swinging) */
    u8      kills;          /* Enemies defeated this frame */
    Vec3f   killPos[FUN_HITS];
    Actor*  killed[FUN_HITS];
}
FunEvents;

extern FunEvents gFunEv;

/* fun.c */
int         Fun_Running(int effect);
ChaosSlot*  Fun_Slot(int effect);
int         Fun_Rand(int n);
f32         Fun_RandF(f32 min, f32 max);
void        Fun_End(int effect);
void        Fun_Explode(PlayState* play, const Vec3f* pos);
Actor*      Fun_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);
Actor*      Fun_Enemies(PlayState* play);
int         Fun_LiveEnemy(Actor* actor);
int         Fun_EnemyCount(PlayState* play);
int         Fun_PeopleCount(PlayState* play);
int         Fun_Person(Actor* actor);
void        Fun_Trip(PlayState* play, Player* link);
void        Fun_Hurt(PlayState* play, Player* link, s16 damage, int zap);   /* Never down to 0 */
void        Fun_Heal(s16 amount);
void        Fun_Voice(Player* link, u16 sfx);
int         Fun_Standing(Player* link);         /* On his own feet, on the ground, out of water */
int         Fun_Free(Player* link);             /* Not climbing, riding, talking... */
f32         Fun_Floor(PlayState* play, const Vec3f* pos);
void        Fun_FreezeAll(PlayState* play, u8 frames, int link);
void        Fun_Blast(PlayState* play, const Vec3f* pos);   /* Looks and sounds like a bomb, hurts nothing */

/* Drawing on the screen (fun.c) */
int         Fun_Project(PlayState* play, const Vec3f* pos, f32* x, f32* y, f32* w);   /* 0: behind the camera */
int         Fun_Room(Gfx** dl, int commands);   /* The display list still has room */
void        Fun_Color(Gfx** dl, u32 rgba);
void        Fun_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba);
void        Fun_Circle(Gfx** dl, int cx, int cy, int r, u32 rgba);
void        Fun_Ring(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba);
void        Fun_Text(Gfx** dl, int x, int y, const char* str, u32 rgba);
void        Fun_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale);    /* scale: 1 to 3 */
void        Fun_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba);
void        Fun_Box(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border);
int         Fun_TextWidth(const char* str);

/* Confetti, stars and the like, in the world (fun.c) */
enum
{
    PART_CONFETTI,
    PART_STAR,
    PART_SMOKE,
    PART_NOTE,
    PART_BUBBLE,
};

void        Fun_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba);
void        Fun_Confetti(const Vec3f* pos, int count, f32 speed);
void        Fun_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big);
extern const u32 kFunColors[8];

/* body.c */
int  FunBody_CanPick(PlayState* play, int effect);
void FunBody_Start(PlayState* play, int effect);
void FunBody_End(PlayState* play, int effect);
void FunBody_Update(PlayState* play, Player* link);
void FunBody_NewScene(void);
void FunBody_DrawHud(PlayState* play, Gfx** dl);
int  FunBody_WantsLink(void);
void FunBody_LinkMatrix(Actor* link, PlayState* play);
void FunBody_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);

/* props.c */
int  FunProps_CanPick(PlayState* play, int effect);
void FunProps_Start(PlayState* play, int effect);
void FunProps_End(PlayState* play, int effect);
void FunProps_Update(PlayState* play, Player* link);
void FunProps_NewScene(void);
void FunProps_PreDraw(PlayState* play);
void FunProps_PostDraw(PlayState* play);
void FunProps_DrawHud(PlayState* play, Gfx** dl);
int  FunProps_WantsLink(void);
void FunProps_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
void FunProps_Paused(PlayState* play);

/* gags.c */
int  FunGags_CanPick(PlayState* play, int effect);
void FunGags_Start(PlayState* play, int effect);
void FunGags_End(PlayState* play, int effect);
void FunGags_Update(PlayState* play, Player* link);
void FunGags_NewScene(void);
void FunGags_DrawHud(PlayState* play, Gfx** dl);

/* moves.c */
int  FunMoves_CanPick(PlayState* play, int effect);
void FunMoves_Start(PlayState* play, int effect);
void FunMoves_End(PlayState* play, int effect);
void FunMoves_Update(PlayState* play, Player* link);
void FunMoves_NewScene(void);
void FunMoves_PreDraw(PlayState* play);
void FunMoves_PostDraw(PlayState* play);
void FunMoves_DrawHud(PlayState* play, Gfx** dl);
int  FunMoves_WantsLink(void);
void FunMoves_LinkMatrix(Actor* link, PlayState* play);

#endif
