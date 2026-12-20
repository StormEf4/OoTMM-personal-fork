#ifndef CUSTOM_CHAOS_PACK_H
#define CUSTOM_CHAOS_PACK_H

/*
 * Fork: Chaos Mode's effect packs (gChaosPacks in combo/chaos.h): what every
 * pack shares. Each pack (src/common/ovl/actors/Custom_Chaos_<Name>/) has
 * its own copy of the helpers below: its main file includes chaos_pack.inc,
 * whose code they are, and calls Pack_LibInit, Pack_LibUpdate,
 * Pack_LibNewScene, Pack_LibHudBegin and Pack_LibHudEnd from its entry
 * points (ChaosPackApi).
 *
 * Being loaded anywhere there's room, a pack can't use the Chaos module's
 * functions or data by name: the few it needs come through gPackCore
 * (ChaosCore). The macros below give them their usual names, and the names
 * it must not use point nowhere, so using one by mistake doesn't link.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
/*
 * Every pack is linked into the game with the others, so the names its copy
 * of the helpers has are its own: PACK_NAME (defined by the pack before it
 * includes this file) goes in front, Pack_Rect being FunPack_Rect in the
 * Fun pack and PlusPack_Rect in the Plus pack.
 */
#if !defined(PACK_NAME)
# error "Define PACK_NAME (the pack's name, as Fun or Plus) before including chaos_pack.h"
#endif
#define PACK_SYM2(p, n)     p##Pack_##n
#define PACK_SYM(p, n)      PACK_SYM2(p, n)
#define Pack_AddRupees       PACK_SYM(PACK_NAME, AddRupees)
#define Pack_Arrow           PACK_SYM(PACK_NAME, Arrow)
#define Pack_Blast           PACK_SYM(PACK_NAME, Blast)
#define Pack_Box             PACK_SYM(PACK_NAME, Box)
#define Pack_Circle          PACK_SYM(PACK_NAME, Circle)
#define Pack_Color           PACK_SYM(PACK_NAME, Color)
#define Pack_Confetti        PACK_SYM(PACK_NAME, Confetti)
#define Pack_End             PACK_SYM(PACK_NAME, End)
#define Pack_Enemies         PACK_SYM(PACK_NAME, Enemies)
#define Pack_EnemyCount      PACK_SYM(PACK_NAME, EnemyCount)
#define Pack_Explode         PACK_SYM(PACK_NAME, Explode)
#define Pack_FloatText       PACK_SYM(PACK_NAME, FloatText)
#define Pack_Floor           PACK_SYM(PACK_NAME, Floor)
#define Pack_Free            PACK_SYM(PACK_NAME, Free)
#define Pack_FreezeAll       PACK_SYM(PACK_NAME, FreezeAll)
#define Pack_Heal            PACK_SYM(PACK_NAME, Heal)
#define Pack_Hurt            PACK_SYM(PACK_NAME, Hurt)
#define Pack_LibHudBegin     PACK_SYM(PACK_NAME, LibHudBegin)
#define Pack_LibHudEnd       PACK_SYM(PACK_NAME, LibHudEnd)
#define Pack_LibInit         PACK_SYM(PACK_NAME, LibInit)
#define Pack_LibNewScene     PACK_SYM(PACK_NAME, LibNewScene)
#define Pack_LibUpdate       PACK_SYM(PACK_NAME, LibUpdate)
#define Pack_LiveEnemy       PACK_SYM(PACK_NAME, LiveEnemy)
#define Pack_Particle        PACK_SYM(PACK_NAME, Particle)
#define Pack_PeopleCount     PACK_SYM(PACK_NAME, PeopleCount)
#define Pack_Person          PACK_SYM(PACK_NAME, Person)
#define Pack_Project         PACK_SYM(PACK_NAME, Project)
#define Pack_Rand            PACK_SYM(PACK_NAME, Rand)
#define Pack_RandF           PACK_SYM(PACK_NAME, RandF)
#define Pack_Rect            PACK_SYM(PACK_NAME, Rect)
#define Pack_Ring            PACK_SYM(PACK_NAME, Ring)
#define Pack_Rolling         PACK_SYM(PACK_NAME, Rolling)
#define Pack_Room            PACK_SYM(PACK_NAME, Room)
#define Pack_Running         PACK_SYM(PACK_NAME, Running)
#define Pack_SetHealth       PACK_SYM(PACK_NAME, SetHealth)
#define Pack_Slot            PACK_SYM(PACK_NAME, Slot)
#define Pack_Standing        PACK_SYM(PACK_NAME, Standing)
#define Pack_Text            PACK_SYM(PACK_NAME, Text)
#define Pack_TextBig         PACK_SYM(PACK_NAME, TextBig)
#define Pack_TextCentered    PACK_SYM(PACK_NAME, TextCentered)
#define Pack_TextWidth       PACK_SYM(PACK_NAME, TextWidth)
#define Pack_Trip            PACK_SYM(PACK_NAME, Trip)
#define Pack_Voice           PACK_SYM(PACK_NAME, Voice)
#define gPackCore            PACK_SYM(PACK_NAME, gCore)
#define gPackEv              PACK_SYM(PACK_NAME, gEv)
#define kPackColors          PACK_SYM(PACK_NAME, kColors)

#include "chaos_local.h"
#include <combo/custom.h>
#include <combo/effect.h>

extern const ChaosCore* gPackCore;

#define gChaosState         (*gPackCore->state)
#define kChaosEffects       kChaosEffects_is_not_in_the_pack
#define ChaosFx_Slot        Pack_Slot
#define ChaosFx_Running     Pack_Running
#define ChaosFx_Rand        Pack_Rand
#define ChaosFx_RandF       Pack_RandF
#define ChaosFx_End         Pack_End
#define ChaosFx_Explode     Pack_Explode
#define ChaosFx_Arrow       Pack_Arrow
#define ChaosFx_LiveEnemy   Pack_LiveEnemy
#define ChaosFx_Enemies     Pack_Enemies
#define ChaosFx_SetHealth   ChaosFx_SetHealth_is_not_in_the_pack
#define ChaosFx_EnemyCount  ChaosFx_EnemyCount_is_not_in_the_pack
#define ChaosFx_Npc         ChaosFx_Npc_is_not_in_the_pack
#define ChaosFx_BombFuse    ChaosFx_BombFuse_is_not_in_the_pack
#define ChaosFx_Pack        ChaosFx_Pack_is_not_in_the_pack
#define ChaosLink_Trip      Pack_Trip
#define ChaosLink_Fling     gPackCore->fling
#define ChaosLink_SafeFall  gPackCore->safeFall
#define ChaosScreen_Flash   gPackCore->flash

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
/* Link's voice (the adult's number: Pack_Voice picks his age's or form's) */
#define VOICE_DAMAGE    0x6805          /* NA_SE_VO_LI_DAMAGE_S */
#define VOICE_FALL      0x6808          /* NA_SE_VO_LI_FALL_L */
#define VOICE_SNEEZE    0x680e          /* NA_SE_VO_LI_SNEEZE */
#define VOICE_GROAN     0x6813          /* NA_SE_VO_LI_GROAN */
#define VOICE_SURPRISE  0x6816          /* NA_SE_VO_LI_SURPRISE */

/* What happened this frame (only while the player has control) */
#define PACK_HITS        6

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
    Actor*  hitEnemy[PACK_HITS];
    u8      swordHit[PACK_HITS]; /* ...by his sword (it was swinging) */
    u8      hitDamage[PACK_HITS];/* ...losing this much health */
    u8      kills;          /* Enemies defeated this frame */
    Vec3f   killPos[PACK_HITS];
    Actor*  killed[PACK_HITS];
}
PackEvents;

extern PackEvents gPackEv;

/* Helpers like the Chaos module's own */
int         Pack_Running(int effect);
ChaosSlot*  Pack_Slot(int effect);
int         Pack_Rand(int n);
f32         Pack_RandF(f32 min, f32 max);
void        Pack_End(int effect);
void        Pack_Explode(PlayState* play, const Vec3f* pos);
Actor*      Pack_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);
Actor*      Pack_Enemies(PlayState* play);
int         Pack_LiveEnemy(Actor* actor);
int         Pack_EnemyCount(PlayState* play);
int         Pack_PeopleCount(PlayState* play);
int         Pack_Person(Actor* actor);
void        Pack_Trip(PlayState* play, Player* link);
void        Pack_Hurt(PlayState* play, Player* link, s16 damage, int zap);   /* Never down to 0 */
void        Pack_Heal(s16 amount);
void        Pack_SetHealth(s16 health);         /* Health set by an effect: not damage for Double Damage */
void        Pack_AddRupees(s16 n);              /* Rupees added at once, not counted as rupees he got */
void        Pack_Voice(Player* link, u16 sfx);
int         Pack_Standing(Player* link);         /* On his own feet, on the ground, out of water */
int         Pack_Free(Player* link);             /* Not climbing, riding, talking... */
f32         Pack_Floor(PlayState* play, const Vec3f* pos);
void        Pack_FreezeAll(PlayState* play, u8 frames, int link);
void        Pack_Blast(PlayState* play, const Vec3f* pos);   /* Looks and sounds like a bomb, hurts nothing */

/* Drawing on the screen */
int         Pack_Project(PlayState* play, const Vec3f* pos, f32* x, f32* y, f32* w);   /* 0: behind the camera */
int         Pack_Room(Gfx** dl, int commands);   /* The display list still has room */
void        Pack_Color(Gfx** dl, u32 rgba);
void        Pack_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba);
void        Pack_Circle(Gfx** dl, int cx, int cy, int r, u32 rgba);
void        Pack_Ring(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba);
void        Pack_Text(Gfx** dl, int x, int y, const char* str, u32 rgba);
void        Pack_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale);    /* scale: 1 to 3 */
void        Pack_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba);
void        Pack_Box(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border);
int         Pack_TextWidth(const char* str);

/* Confetti, stars and the like, in the world */
enum
{
    PART_CONFETTI,
    PART_STAR,
    PART_SMOKE,
    PART_NOTE,
    PART_BUBBLE,
    PART_FLAME,     /* A flickering flame that rises a little */
    PART_DROP,      /* A falling streak: rain, hail */
};

void        Pack_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba);
void        Pack_Confetti(const Vec3f* pos, int count, f32 speed);
void        Pack_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big);
extern const u32 kPackColors[8];

/* The pack's entry points call these (chaos_pack.inc) */
void        Pack_LibInit(const ChaosCore* core);
void        Pack_LibUpdate(PlayState* play, Player* link);     /* First thing every frame: what happened, particles */
void        Pack_LibNewScene(void);
void        Pack_LibHudBegin(PlayState* play, Gfx** dl);       /* First thing in drawHud: sets up drawing, draws the particles */
void        Pack_LibHudEnd(Gfx** dl);
int         Pack_Rolling(Player* link);                        /* In a roll */

/* Things in the world (a pack that draws them includes chaos_3d.inc in its main file) */
#include "chaos_3d.h"

#endif
