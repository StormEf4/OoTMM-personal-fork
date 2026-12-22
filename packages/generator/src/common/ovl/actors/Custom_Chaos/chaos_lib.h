#ifndef CUSTOM_CHAOS_LIB_H
#define CUSTOM_CHAOS_LIB_H

/*
 * Fork: Chaos Mode's pack library: the helpers every effect pack uses
 * (drawing on the screen, confetti, what happened this frame: hits, jumps,
 * kills, rupees...) and the 3D kit (chaos_3d.h). Their code is in the Chaos
 * module, once (packlib.c, k3.c): the module calls them by name, and a pack
 * calls them through gPackCore->lib (chaos_pack.h), since a pack can't call
 * the module by name. One copy for every pack, kept in memory with the
 * module: each pack is that much smaller, and what happened this frame is
 * worked out once, not once per pack.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_local.h"
#include <combo/custom.h>
#include <combo/effect.h>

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
void        Pack_Push(f32 x, f32 z);             /* Pushes Link this frame (every effect's push adds up: PackLib_ApplyPush) */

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

/* Run by the Chaos module (packlib.c), not by the packs */
void        PackLib_Update(PlayState* play, Player* link);     /* Every frame while a pack is loaded, before the packs' update */
void        PackLib_Idle(void);                                 /* Every frame while none is: the next frame seen starts afresh */
void        PackLib_NewScene(void);
void        PackLib_HudBegin(PlayState* play, Gfx** dl);       /* Before the packs' drawHud: sets up drawing, draws the particles */
void        PackLib_HudSetup(PlayState* play, Gfx** dl);       /* A pack's drawHud begins: sets up drawing */
void        PackLib_HudEnd(Gfx** dl);                          /* After each pack's drawHud */
int         Pack_Rolling(Player* link);                        /* In a roll */
void        PackLib_ApplyPush(Player* link);                   /* After the packs' update: this frame's pushes, on Link's own pushed speed */

/* Things in the world: the 3D kit (k3.c) */
#include "chaos_3d.h"

/*
 * What a pack gets through gPackCore->lib: the helpers above, by pointer
 */
struct ChaosPackLib
{
    PackEvents* ev;
    const u32*  colors;
    int         (*running)(int effect);
    ChaosSlot*  (*slot)(int effect);
    int         (*rand)(int n);
    f32         (*randF)(f32 min, f32 max);
    void        (*end)(int effect);
    void        (*explode)(PlayState* play, const Vec3f* pos);
    Actor*      (*arrow)(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);
    Actor*      (*enemies)(PlayState* play);
    int         (*liveEnemy)(Actor* actor);
    int         (*enemyCount)(PlayState* play);
    int         (*peopleCount)(PlayState* play);
    int         (*person)(Actor* actor);
    void        (*trip)(PlayState* play, Player* link);
    void        (*hurt)(PlayState* play, Player* link, s16 damage, int zap);
    void        (*heal)(s16 amount);
    void        (*setHealth)(s16 health);
    void        (*addRupees)(s16 n);
    void        (*voice)(Player* link, u16 sfx);
    int         (*standing)(Player* link);
    int         (*free)(Player* link);
    f32         (*floor)(PlayState* play, const Vec3f* pos);
    void        (*freezeAll)(PlayState* play, u8 frames, int link);
    void        (*blast)(PlayState* play, const Vec3f* pos);
    int         (*project)(PlayState* play, const Vec3f* pos, f32* x, f32* y, f32* w);
    int         (*room)(Gfx** dl, int commands);
    void        (*color)(Gfx** dl, u32 rgba);
    void        (*rect)(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba);
    void        (*circle)(Gfx** dl, int cx, int cy, int r, u32 rgba);
    void        (*ring)(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba);
    void        (*text)(Gfx** dl, int x, int y, const char* str, u32 rgba);
    void        (*textBig)(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale);
    void        (*textCentered)(Gfx** dl, int cx, int y, const char* str, u32 rgba);
    void        (*box)(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border);
    int         (*textWidth)(const char* str);
    void        (*particle)(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba);
    void        (*confetti)(const Vec3f* pos, int count, f32 speed);
    void        (*floatText)(const Vec3f* pos, const char* text, u32 rgba, u8 big);
    int         (*rolling)(Player* link);
    void        (*hudSetup)(PlayState* play, Gfx** dl);
    void        (*hudEnd)(Gfx** dl);
    /* The 3D kit */
    void        (*k3Begin)(PlayState* play, int xlu);
    void        (*k3Glow)(int on);
    void        (*k3Shape)(int shape, u32 rgba);
    void        (*k3Frame)(MtxF* out, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale);
    void        (*k3LimbFrame)(MtxF* out, Vec3f* pos, Vec3s* rot);
    void        (*k3Part)(int shape, const MtxF* f, f32 x, f32 y, f32 z, f32 w, f32 h, f32 d, u32 rgba);
    void        (*k3PartR)(int shape, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 w, f32 h, f32 d, u32 rgba);
    void        (*k3Beam)(const Vec3f* a, const Vec3f* b, f32 thick, u32 rgba);
    void        (*k3At)(int shape, const Vec3f* pos, f32 size, u32 rgba);
    void        (*k3Cucco)(const MtxF* f, s16 flap, u32 body);
    void        (*k3Tint)(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights);
    void        (*k3TintEnd)(PlayState* play);
    void        (*push)(f32 x, f32 z);
};

extern const ChaosPackLib kChaosPackLib;

#endif
