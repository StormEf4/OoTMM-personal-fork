#ifndef CUSTOM_CHAOS_LOCAL_H
#define CUSTOM_CHAOS_LOCAL_H

/*
 * Fork: Chaos Mode, inside the module (src/common/ovl/actors/Custom_Chaos/).
 *
 * chaos.c     the timer, picking, starting and ending effects, the effects
 *             about chaos itself, and the bar and list on screen
 * controls.c  what the pad says
 * link.c      Link: his body, how he moves, how he is drawn
 * screen.c    the picture: lights, camera, tints, shakes, what goes over it
 * world.c     items, health, rupees, enemies, things that appear, the clock,
 *             the fairy's texts
 * combat.c    weapons: arrows, explosions, what happens when enemies are hit
 * crowd.c     how enemies, people, animals and pots behave and look
 * packlib.c   the helpers every effect pack uses (chaos_lib.h), once
 * k3.c        the 3D kit (chaos_3d.h), for this module and the packs
 *
 * Each file after controls.c has the same hooks: CanPick (whether an effect can
 * be picked now), Start and End (a timed effect begins and ends), Fire (an
 * effect that happens once: 1 done, 0 try again next frame, -1 not mine),
 * Update (every frame, for the running effects) and NewScene.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/actor.h>
#include <combo/chaos.h>
#include <combo/config.h>
#include <combo/dma.h>
#include <combo/draw.h>
#include <combo/item.h>
#include <combo/math.h>
#include <combo/message.h>
#include <combo/player.h>
#include <combo/quake.h>
#include <combo/rand.h>
#include <combo/traps.h>

#define FPS             20
#define SLOTS           10              /* Effects on screen at once */

/* Player state bits (same in both games) */
#define P1_TALKING      (1 << 6)
#define P1_DEAD         (1 << 7)
#define P1_HANGING      (1 << 13)
#define P1_CLIMB_LEDGE  (1 << 14)
#define P1_CLIMBING     (1 << 21)
#define P1_HORSE        (1 << 23)
#define P1_WATER        (1 << 27)
#define P1_CUTSCENE     (1 << 29)
#define P2_CRAWLING     (1 << 18)

/* Link's states where he isn't on his own feet: hanging, climbing, on Epona, dead */
#define P1_NOT_FREE     (P1_HANGING | P1_CLIMB_LEDGE | P1_CLIMBING | P1_HORSE | P1_DEAD | P1_TALKING | P1_CUTSCENE)

#if defined(GAME_OOT)
# define FAIRY_NAME     "Navi"          /* In effect names: "Navi Tips" here, "Tatl Tips" in MM */
#else
# define FAIRY_NAME     "Tatl"
#endif

#if defined(GAME_OOT)
# define LINK_SPEED(l)  ((l)->speedXZ)
# define LINK_YAW(l)    ((l)->yaw)
#else
# define LINK_SPEED(l)  ((l)->linearVelocity)
# define LINK_YAW(l)    ((l)->currentYaw)
#endif

#define SFX_HEY         0x6843          /* NA_SE_VO_NAVY_CALL: Navi's "Hey!", Tatl's chime in MM */
#define SFX_LISTEN      0x6842          /* NA_SE_VO_NAVY_HEAR: Navi's "Listen!" (OoT) */
#define SFX_ALARM       0x481b          /* NA_SE_SY_HITPOINT_ALARM, the low health beep */
#define SFX_HEAL        0x480b          /* NA_SE_SY_HP_RECOVER */
#define SFX_CHIME       0x4802          /* NA_SE_SY_CORRECT_CHIME */
#define SFX_ERROR       0x4806          /* NA_SE_SY_ERROR */
#define SFX_BODY_HIT    0x083e          /* NA_SE_PL_BODY_HIT: Link bonks into a wall */
#define SFX_DEKU_NUT    0x182b          /* NA_SE_IT_DEKU: a Deku Nut's flash */
#define SFX_EARTHQUAKE  0x2898          /* NA_SE_EV_EARTHQUAKE */
#define SFX_LIGHTNING   0x282e          /* NA_SE_EV_LIGHTNING */
#if defined(GAME_MM)
void Play_DisableMotionBlur(void);
void EffectSsDust_Spawn(PlayState* play, u16 drawFlags, Vec3f* pos, Vec3f* velocity, Vec3f* accel, Color_RGBA8* primColor, Color_RGBA8* envColor, s16 scale, s16 scaleStep, s16 life, u8 updateMode);
#endif
#if defined(GAME_MM)
# define SFX_MOON_CRY   0x28b5          /* NA_SE_EV_MOON_CRY */
#else
# define SFX_MOON_CRY   0x398f          /* NA_SE_EN_MGANON_ROAR: OoT has no moon to cry, Ganon roars instead */
#endif

/* An effect's kind */
#define F_TIMED         0x01            /* Lasts its length on the Chaos page */
#define F_SAFE          0x02            /* Happens once, when Link is free to get an item (like the Sabotage Shop's bombs) */
#define F_OOT           0x04            /* Ocarina of Time only (none now: each effect works in both games) */
#define F_MM            0x08            /* Majora's Mask only (none now) */
#define F_TOP           0x10            /* Only picked by the timer, never by another effect (Double Trouble...) */

/* Effects of one group change the same thing: picking one ends the others */
enum
{
    G_NONE,
    G_STICK,
    G_GRAVITY,
    G_SIZE,
    G_LIGHT,
    G_FOV,
    G_ROLL,
    G_BUTTONS,
    G_CITEMS,
    G_MONO,
    G_CAMERA,
    G_QUAKE,
    G_ENEMY_SIZE,
    G_CLOCK,
    G_POSE,
    G_HEALTH,
    G_SPEED,
    G_FAKE,
    G_CHAOS_SPEED,
    G_IRON,
    G_KNOCK,
    G_DAMAGE,
    G_AMMO,
    G_NPC,
    G_ENEMY_DRAW,
    G_POTS,
    G_DURATION,
    /* The effect pack Custom_Chaos_Fun */
    G_BODY,         /* Link's whole pose */
    G_HEAD,
    G_SWORD,
    G_BOMBS,        /* How bombs move */
    G_ENEMY_SCALE,  /* How enemies are drawn stretched */
    G_TEXT,         /* What text boxes say */
    G_GAME,         /* A mini-game in the middle of the screen */
    /* The effect pack Custom_Chaos_Plus */
    G_SWING,        /* What a press of B does */
};

/* An effect's kind (its name is in the ROM: Chaos_Name in chaos.c) */
typedef struct
{
    u8          flags;
    u8          group;
}
ChaosEffect;

extern const ChaosEffect kChaosEffects[CHAOS_MAX];

/* What a slot holds */
enum
{
    SLOT_FREE,
    SLOT_WAIT,      /* Happens once, waiting until it is safe */
    SLOT_TIMED,     /* Running: `left` frames to go */
    SLOT_FLASH,     /* Happened once: listed for `left` more frames */
};

typedef struct
{
    u8  state;
    u16 effect;
    u16 left;
    u16 total;
    u16 age;        /* Frames since it was picked */
}
ChaosSlot;

typedef struct
{
    ChaosConfig config;
    u8          configLoaded;
    ChaosSlot   slots[SLOTS];
    u32         running[CHAOS_WORDS];   /* Bit i: effect i is running (a timed one, in a slot) */
    u32         timer;          /* Half frames of free play since the last effect */
    u32         lastFrames;     /* play->gameplayFrames last frame: it goes back to 0 in a new scene */
    u32         ticks;          /* Frames of free play, for the effects that move */
    s16         health;         /* Health as last seen, after this module's own changes (Double Damage) */
    u8          ctrl;           /* The player has control this frame */
    u16         lastEffect;     /* Encore: the effect picked last (CHAOS_NONE: none yet) */
    u16         history[3];     /* Re-Invoke: the last three effects picked, newest first (CHAOS_NONE: none) */
    u16         suddenLeft;     /* Sudden Death: frames to its next effect */
}
ChaosState;

extern ChaosState gChaosState;

#define CHAOS_NONE      0xffff

/*
 * Effect packs (gChaosPacks in combo/chaos.h): more effects in modules of
 * their own, loaded only while one of their effects is on. A pack is loaded
 * wherever there is room, so it can't call this module's functions or use its
 * data by name (those names point where this module was linked, not where it
 * was loaded): it gets what it needs through ChaosCore, and this module calls
 * it through its ChaosPackApi.
 */
typedef struct ChaosPackLib ChaosPackLib;     /* chaos_lib.h */

typedef struct
{
    ChaosState* state;
    void        (*fling)(s16 yaw, f32 speed, u8 frames);    /* ChaosLink_Fling */
    void        (*safeFall)(void);                          /* ChaosLink_SafeFall */
    void        (*flash)(u8 frames);                        /* ChaosScreen_Flash */
    const ChaosPackLib* lib;                                /* The pack library (chaos_lib.h) */
}
ChaosCore;

typedef struct
{
    void (*init)(const ChaosCore* core);            /* Right after it is loaded */
    int  (*canPick)(PlayState* play, int effect);
    void (*start)(PlayState* play, int effect);     /* A timed effect begins */
    void (*end)(PlayState* play, int effect);
    int  (*fire)(PlayState* play, Player* link, int effect);   /* An effect that happens once: 1 done, 0 try again next frame, -1 not mine */
    int  (*busy)(void);                             /* Still busy with an effect that happened once (an animation...): keep it loaded */
    void (*update)(PlayState* play, Player* link);  /* Every frame, after this module's effects */
    void (*paused)(PlayState* play);
    void (*newScene)(void);
    void (*preDraw)(PlayState* play);               /* After this module's */
    void (*postDraw)(PlayState* play);              /* Before this module's */
    void (*drawHud)(PlayState* play, Gfx** dl);     /* After the effect list */
    int  (*wantsLink)(void);                        /* Link is to be drawn through this module (linkMatrix and limb) */
    void (*linkMatrix)(Actor* link, PlayState* play);   /* Right before Link is drawn */
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
    void (*drawWorld)(PlayState* play);             /* Right after Link is drawn, while wantsLink: things in the world (chaos_3d.h); may be NULL */
}
ChaosPackApi;

/* Vanilla: loads an overlay file and relocates it for where it was loaded */
u32 Overlay_Load(u32 vromStart, u32 vromEnd, u32 vramStart, u32 vramEnd, void* dst);

/* chaos.c */
int         ChaosFx_Running(int effect);
ChaosSlot*  ChaosFx_Slot(int effect);       /* The running effect's slot, or NULL */
int         ChaosFx_Rand(int n);            /* 0 to n - 1 */
f32         ChaosFx_RandF(f32 min, f32 max);
void        ChaosFx_SetHealth(s16 health);  /* Health changed by an effect: not damage for Double Damage */
int         ChaosFx_EnemyCount(PlayState* play);
Actor*      ChaosFx_Enemies(PlayState* play); /* The first enemy (ACTORCAT_ENEMY), then ->next */
int         ChaosFx_LiveEnemy(Actor* actor);
const ChaosPackApi* ChaosFx_Pack(int pack); /* A loaded pack, or NULL */

/* controls.c */
void ChaosCtl_DrawHud(PlayState* play, Gfx** dl);   /* Simon Says' button */
int  ChaosCtl_CanPick(PlayState* play, int effect);
void ChaosCtl_Start(PlayState* play, int effect);
void ChaosCtl_End(PlayState* play, int effect);
void ChaosCtl_Update(PlayState* play, Player* link);
void ChaosCtl_NewScene(void);

/* link.c */
int  ChaosLink_CanPick(PlayState* play, int effect);
void ChaosLink_Start(PlayState* play, int effect);
void ChaosLink_End(PlayState* play, int effect);
int  ChaosLink_Fire(PlayState* play, Player* link, int effect);
void ChaosLink_Update(PlayState* play, Player* link);
void ChaosLink_NewScene(void);
void ChaosLink_PreDraw(PlayState* play);
void ChaosLink_PostDraw(PlayState* play);
void ChaosLink_Trip(PlayState* play, Player* link);         /* He falls flat, unhurt */
void ChaosLink_Fling(s16 yaw, f32 speed, u8 frames);        /* A push for a few frames */
void ChaosLink_SafeFall(void);                              /* No fall damage until he lands */
void ChaosLink_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);

/* screen.c */
int  ChaosScreen_CanPick(PlayState* play, int effect);
void ChaosScreen_Start(PlayState* play, int effect);
void ChaosScreen_End(PlayState* play, int effect);
int  ChaosScreen_Fire(PlayState* play, Player* link, int effect);
void ChaosScreen_Update(PlayState* play, Player* link);
void ChaosScreen_NewScene(void);
void ChaosScreen_PreDraw(PlayState* play, Gfx** dl);   /* Under the HUD, before the bar */
void ChaosScreen_View(PlayState* play);
void ChaosScreen_PostDraw(PlayState* play);
void ChaosScreen_Flash(u8 frames);                    /* A white flash over everything */

/* Player fields with other names in each game */
#if defined(GAME_OOT)
# define ARROW_WINDOW(l)    ((l)->unk_a73)      /* A shot arrow flies only while this is set (EnArrow_Shoot) */
# define LINK_MASK(l)       ((l)->mask)
#else
# define ARROW_WINDOW(l)    ((l)->unk_D57)
# define LINK_MASK(l)       ((l)->currentMask)
#endif

/* EnArrow's params, the same in both games where used here */
#define ARROW_LIT           0               /* A normal arrow on fire: fire damage, no magic */
#define ARROW_PLAIN         2
#define ARROW_LIGHT         5
#if defined(GAME_OOT)
# define ARROW_SEEDS        9               /* ARROW_SEED, then ARROW_NUT */
#else
# define ARROW_SEEDS        6               /* ARROW_TYPE_SLINGSHOT, then the Deku bubble and nut */
#endif

/* chaos.c */
void        ChaosFx_Explode(PlayState* play, const Vec3f* pos);     /* A bomb that goes off at once */
void        ChaosFx_BombFuse(Actor* bomb, s16 frames);              /* A spawned bomb goes off in `frames` */
Actor*      ChaosFx_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);   /* An arrow already shot */
void        ChaosFx_End(int effect);            /* A running timed effect ends next frame */
int         ChaosFx_Npc(Actor* actor);          /* A person or an animal (ACTORCAT_NPC) still there */

/* world.c */
int  ChaosWorld_CanPick(PlayState* play, int effect);
void ChaosWorld_Start(PlayState* play, int effect);
void ChaosWorld_End(PlayState* play, int effect);
int  ChaosWorld_Fire(PlayState* play, Player* link, int effect);
void ChaosWorld_Update(PlayState* play, Player* link);
void ChaosWorld_Paused(PlayState* play);
void ChaosWorld_NewScene(void);
void ChaosWorld_PreDraw(PlayState* play);
void ChaosWorld_PostDraw(PlayState* play);
int  ChaosWorld_SwordHidden(void);
u8   ChaosWorld_CItem(int c);                   /* The item on C button 1 to 3 */

/* combat.c */
int  ChaosCombat_CanPick(PlayState* play, int effect);
void ChaosCombat_Start(PlayState* play, int effect);
void ChaosCombat_End(PlayState* play, int effect);
int  ChaosCombat_Fire(PlayState* play, Player* link, int effect);
void ChaosCombat_Update(PlayState* play, Player* link);
void ChaosCombat_NewScene(void);
void ChaosCombat_Paused(PlayState* play);

/* crowd.c */
int  ChaosCrowd_CanPick(PlayState* play, int effect);
void ChaosCrowd_Start(PlayState* play, int effect);
void ChaosCrowd_End(PlayState* play, int effect);
int  ChaosCrowd_Fire(PlayState* play, Player* link, int effect);
void ChaosCrowd_Update(PlayState* play, Player* link);
void ChaosCrowd_NewScene(void);
void ChaosCrowd_PreDraw(PlayState* play);
void ChaosCrowd_PostDraw(PlayState* play);
int  ChaosCrowd_WantedStars(void);         /* Wanted: stars lit (0 to 5) */
void ChaosCrowd_DrawHud(PlayState* play, Gfx** dl);
void ChaosCrowd_Gild(Actor* a);                 /* Midas Touch: drawn gold while it lasts */

#endif
