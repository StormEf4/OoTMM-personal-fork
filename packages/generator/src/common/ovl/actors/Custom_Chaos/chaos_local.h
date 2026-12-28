#ifndef CUSTOM_CHAOS_LOCAL_H
#define CUSTOM_CHAOS_LOCAL_H

/*
 * Fork: Chaos Mode, inside the module (src/common/ovl/actors/Custom_Chaos/).
 *
 * chaos.c     the timer, picking, starting and ending effects, the effects
 *             about chaos itself, the bar and list on screen, and the effect
 *             packs: loading them while one of their effects runs, calling
 *             their parts' hooks
 * base.c      what the effects build on (how Link is drawn, pushes, safe
 *             falls, the white flash) and the effects that watch the game
 *             all the time (Rewind, Enemy Heal), with Invisible Link
 * packlib.c   the helpers every effect pack uses (chaos_lib.h): what happened
 *             this frame, confetti, words, cameras...
 * art.c       drawing on the screen, for all of them (chaos_lib.h)
 * signs.c     what shows an effect that only changes how things play
 * k3.c        the 3D kit (chaos_3d.h)
 * room.c      memory to draw in
 *
 * Every other effect is in an effect pack (Custom_Chaos_<Name>/, the pack
 * of each effect in chaos_packs.h): the first two lists' in Custom_Chaos_Basic
 * and Custom_Chaos_BasicWorld, which were in this module until they moved to
 * packs of their own, as the later lists' are.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/actor.h>
#include <combo/chaos.h>
#include <combo/config.h>
#include <combo/context.h>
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
#define META_SLOT       SLOTS           /* The meta effect's own slot, after theirs */
#define ALL_SLOTS       (SLOTS + 1)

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
#define SFX_LISTEN      0x6873          /* Navi's "Listen!" (OoT), what she says when he calls her */
#define SFX_ALARM       0x481b          /* NA_SE_SY_HITPOINT_ALARM, the low health beep */
#define SFX_HEAL        0x480b          /* NA_SE_SY_HP_RECOVER */
#define SFX_CHIME       0x4802          /* NA_SE_SY_CORRECT_CHIME */
#define SFX_ERROR       0x4806          /* NA_SE_SY_ERROR */
#define SFX_BODY_HIT    0x083e          /* NA_SE_PL_BODY_HIT: Link bonks into a wall */
#define SFX_DEKU_NUT    0x182b          /* NA_SE_IT_DEKU: a Deku Nut's flash */
#define SFX_EARTHQUAKE  SFX_LOOP(0x2898) /* NA_SE_EV_EARTHQUAKE */
#define SFX_LIGHTNING   0x282e          /* NA_SE_EV_LIGHTNING */
#if defined(GAME_MM)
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
#define F_META          0x10            /* About chaos itself (Double Trouble...): picked by the meta timer only, in a slot of its own */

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
    /* The Wild packs */
    G_STEER,        /* How Link gets around */
    G_FOES,         /* What every enemy does instead of fighting */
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
    u8  marks;      /* MARK_...: */
    u16 effect;
    u16 left;
    u16 total;
    u16 age;        /* Frames since it was picked */
}
ChaosSlot;

#define MARK_SECRET     (1 << 0)        /* "Who Knows How Long": its time isn't shown */
#define MARK_ECHO       (1 << 1)        /* "Aftershocks": it has been here before */
#define MARK_DONE       (1 << 2)        /* Pack_End: it has done what it does, no meta effect makes it last */

/* Chaos Test Mode's picker (Custom_Chaos_Test) */
typedef struct
{
    u16 cursor;         /* The effect chosen */
    u16 noteEffect;     /* "Started" or "Can't run here now": which, for how many more frames */
    u8  open;
    u8  noteLeft;
    u8  noteBad;
    u8  held;           /* A D-pad direction held: frames to its next step */
}
ChaosPicker;

#define CHAOS_AHEAD     8
#define FORECAST        3               /* "Chaos Forecast": how many it knows */

typedef struct
{
    ChaosConfig config;
    u8          configLoaded;
    ChaosSlot   slots[ALL_SLOTS];
    u32         running[CHAOS_WORDS];   /* Bit i: effect i is running (a timed one, in a slot) */
    u32         timer;          /* Half frames of free play since the last effect */
    u8          place;          /* gChaosInfo.places last frame: it changes with a new scene */
    u32         ticks;          /* Frames of free play, for the effects that move */
    s16         health;         /* Health as last seen, after this module's own changes (Double Damage) */
    u8          ctrl;           /* The player has control this frame */
    u16         lastEffect;     /* Encore: the effect picked last (CHAOS_NONE: none yet) */
    u16         history[3];     /* Re-Invoke: the last three effects picked, newest first (CHAOS_NONE: none) */
    u16         suddenLeft;     /* Sudden Death: frames to its next effect; Chaos Channel Surfing: to its next channel */
    u32         metaTimer;      /* Frames of free play since the last meta effect ended */
    u16         offer;          /* Bribe: the effect that is about to come, */
    u16         price;          /* what it costs to send it away (it doubles), */
    u8          offerLeft;      /* the frames left to pay (0: no offer) */
    u8          paying;         /* and for how many of them L has been held */
    u8          fed;            /* Feed the Chaos: the bar just got more, for this many frames */
    u8          chainWait;      /* Chain Reaction: frames before a hit counts again */
    u8          zap;            /* Chaos Channel Surfing: frames of static left, */
    u8          channel;        /* and the channel it is on */
    u16         ahead[CHAOS_AHEAD]; /* Dam Break: the effects held back; Chaos Forecast: the next ones, the first first */
    u8          aheads;         /* How many */
    ChaosPicker picker;
    u8          barHidden;      /* The bar isn't at the top of the screen: set by a pack's preDraw, for one frame */
    u8          barFace;        /* The same: its frame only, what fills it is drawn by the pack */
    u32         barColor;       /* The bar's own color for one frame (0: violet) */
}
ChaosState;

/* What packs use by name, in this header, chaos_lib.h and chaos_3d.h: the
 * module exports it (everything else it has stays its own) */
#pragma GCC visibility push(default)
extern ChaosState gChaosState;
void ChaosBase_Fling(s16 yaw, f32 speed, u8 frames);    /* base.c: a push for a few frames */
void ChaosBase_HideLink(void);                          /* ...from preDraw: this picture is without Link, not without what the packs draw */
void ChaosBase_LinkLimb(int limb, Gfx** dList, Vec3f* pos); /* What the game draws for this limb of his, and how high his hips are */
void ChaosBase_SafeFall(void);                          /* No fall damage until he lands */
void ChaosBase_Flash(u8 frames);                        /* A white flash over everything */

/* chaos.c, for the picker */
int  Chaos_CanRun(PlayState* play, int effect);             /* It can do something here and now, */
int  Chaos_PackCanPick(PlayState* play, int effect);        /* and its pack agrees (loaded for it) */
void Chaos_Start(PlayState* play, int effect, u16 frames);  /* frames: how long a timed effect lasts, 0 for its length on the Chaos page */
u16  Chaos_Choose(PlayState* play, int meta);               /* One that can happen now, its pack loaded (CHAOS_NONE: none can) */
u16  Chaos_Pick(PlayState* play, int meta, u16 frames);     /* ...started. Which it was */
void Chaos_Later(u16 delay);                                /* One that is picked after as many frames, even if the meta effect is over by then */
int  Chaos_Ready(PlayState* play, int effect);              /* Switched on, not running, and it can happen here and now (its pack is loaded) */
void Chaos_End(PlayState* play, ChaosSlot* slot);
const char* Chaos_Name(int effect);                         /* Its hint is CHAOS_NAME_SIZE further */
void Chaos_Coin(Gfx** dl, const char* name, f32 x, f32 y, f32 r, u32 rim);
f32  Chaos_Hint(Gfx** dl, f32 x, f32 y, const char* hint, u32 rgba);
#pragma GCC visibility pop

/* Its switch on the Chaos page is on */
static inline int Chaos_Allowed(int effect)
{
    return (gChaosState.config.effects[effect >> 5] >> (effect & 31)) & 1;
}

#define CHAOS_NONE      0xffff

/*
 * Effect packs (CHAOS_PACKS in combo/chaos.h): more effects in modules of
 * their own, loaded only while one of their effects is on.
 *
 * A pack is a list of parts (CHAOS_PACK in chaos_pack.h): each of its files is
 * one, and what its family does before and after them can be two more. This
 * module calls the parts' hooks: pack after pack, and in the order of their
 * list. A part only has the hooks it needs.
 */
#define CHAOS_PACK_NONE 0xff    /* chaos_packs.h: an effect this module does itself (base.c, chaos.c) */

typedef struct
{
    /* For an effect of its own pack */
    int  (*canPick)(PlayState* play, int effect);               /* Every part has to agree */
    void (*start)(PlayState* play, int effect);                 /* A timed effect begins */
    int  (*fire)(PlayState* play, Player* link, int effect);    /* An effect that happens once: 1 done, 0 try again next frame, -1 not mine */
    int  (*busy)(void);                                         /* Still busy with an effect that happened once (an animation...), or still has something to put back: keep the pack loaded */
    /* While its pack is loaded */
    void (*end)(PlayState* play, int effect);                   /* A timed effect ended, of any pack */
    void (*update)(PlayState* play, Player* link);              /* Every frame, whether or not the player has control */
    void (*paused)(PlayState* play);                            /* Every frame of the pause menu, instead */
    void (*newScene)(void);
    void (*view)(PlayState* play);                              /* Before every preDraw: the camera's view for this frame */
    void (*preDraw)(PlayState* play);
    void (*postDraw)(PlayState* play);                          /* In the reverse order: each puts back what it changed, the last one first */
    void (*drawUnder)(PlayState* play, Gfx** dl);               /* Under the game's HUD */
    void (*drawHud)(PlayState* play, Gfx** dl);                 /* Over it, under the timer and the list */
    int  (*wantsLink)(void);                                    /* Link is to be drawn through this module, with these (without this hook, a part with drawWorld always is): */
    void (*linkMatrix)(Actor* link, PlayState* play);           /* ...right before him */
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);  /* ...for each limb (up to LIMB_MAX in chaos_lib.h) */
    void (*drawWorld)(PlayState* play);                         /* ...right after him: things in the world (chaos_3d.h) */
    /* While a meta effect of its pack lasts: what the bar and the other effects do (META_...) */
    int  (*meta)(PlayState* play, int what, void* arg);
}
ChaosPart;

/* What a meta effect is asked, and what it answers */
enum
{
    META_TICK,      /* Player*: every frame the player has control. Here, not in update, is where it starts and ends effects */
    META_STEP,      /* int*: how far the bar goes this frame, in half frames (2: its normal speed), to change */
    META_FULL,      /* The bar is full: 1 if that is taken care of, 0 for one more effect as always */
    META_NEW,       /* ChaosSlot*: a main effect that lasts has just started */
    META_HOLD,      /* ChaosSlot*: 1 if its time stands still this frame */
    META_OVER,      /* ChaosSlot*: its time is up: 1 if it goes on (its `left` is more than 0 again) */
    META_ENDED,     /* ChaosSlot*: it has ended by itself */
};

/* chaos.c */
#define CHAOS_PARTS     96
extern const ChaosPart* gChaosParts[CHAOS_PARTS + 1];   /* The parts of the loaded packs, in their order; then NULL */

/* room.c: memory to draw in, and whether there is enough left for one more (a
 * full list stops the picture). In bytes of the opaque list; what is drawn
 * first leaves some to what comes after it: the packs' screens, the list
 * and the Basic pack's screen effects; in Majora's Mask, where all share the
 * game's own list, the game's drawing too */
#if defined(GAME_OOT)
# define ROOM_WORLD     0xb000          /* Before a pack draws in the world */
# define ROOM_HUD       0x9000          /* Before a pack draws on the screen */
#else
# define ROOM_WORLD     0x7000
# define ROOM_HUD       0x5800
#endif
#define ROOM_PICKER     0x6400          /* The picker: 24 KB */
#define ROOM_XLU_MIN    0x800
void Room_NewFrame(PlayState* play);
void Room_Keep(int keep);               /* Bytes that Room_Has leaves alone from here on */
int  Room_Has(PlayState* play, Gfx* dl, int size);   /* dl: where drawing is now, if not (yet) in the list; or NULL */
#if defined(GAME_OOT)
void Room_EndFrame(void);
void Room_Begin(PlayState* play);
void Room_End(PlayState* play);
#else
# define Room_EndFrame()        ((void)0)
# define Room_Begin(play)       ((void)0)
# define Room_End(play)         ((void)0)
#endif

/* base.c */
int  ChaosBase_CanPick(PlayState* play, int effect);
int  ChaosBase_Fire(PlayState* play, Player* link, int effect);
void ChaosBase_End(PlayState* play);
void ChaosBase_NewScene(void);
void ChaosBase_Update(PlayState* play, Player* link);
void ChaosBase_DrawUnder(PlayState* play, Gfx** dl);
void ChaosBase_PostDraw(PlayState* play);
void ChaosBase_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);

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

#endif
