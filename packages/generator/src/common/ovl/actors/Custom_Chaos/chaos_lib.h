#ifndef CUSTOM_CHAOS_LIB_H
#define CUSTOM_CHAOS_LIB_H

/*
 * Fork: Chaos Mode's pack library: the helpers every effect pack uses
 * (drawing on the screen, confetti, signs, what happened this frame: hits, jumps,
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

/* Link's body parts (bodyPartsPos), the same in both games */
#define BP_WAIST        0
#define BP_R_FOOT       3
#define BP_L_FOOT       6
#define BP_HEAD         7
#define BP_L_HAND       12
#define BP_R_HAND       15

#define P1_FIRST_PERSON (1 << 20)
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

/* A sound that goes on for as long as it is asked for: each frame, as the
 * game does with a bomb's fuse. Without the 0x800 bit (which the other sounds
 * have) it stops by itself after that; with it, it would never stop */
#define SFX_LOOP(sfx)   ((sfx) & ~0x800)

/* Sounds (the same numbers in both games) */
#define SFX_EXPLOSION   0x180e          /* NA_SE_IT_BOMB_EXPLOSION */
#define SFX_FUSE        SFX_LOOP(0x180d) /* NA_SE_IT_BOMB_IGNIT */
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
#define VOICE_LINK      0x6800          /* The first of the 32 that each has */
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
void        Pack_Camera(PlayState* play, const Vec3f* at, Vec3f* eye, int swing);     /* A camera at eye, kept out of the walls (swing: it may go around to a side with more room) */
void        Pack_Blast(PlayState* play, const Vec3f* pos);   /* Looks and sounds like a bomb, hurts nothing */
void        Pack_Push(f32 x, f32 z);             /* Pushes Link this frame (every effect's push adds up: PackLib_ApplyPush) */

/* Drawing on the screen */
void        Pack_HideHud(PlayState* play);       /* From preDraw: the game's HUD isn't drawn this frame */
void        Pack_FullScreen(PlayState* play);    /* Nor the timer bar and the list (play NULL: only those, from drawHud) */
void        Pack_Mono(u32 rgba, u8 gain);        /* From preDraw: this frame in shades of one color (alpha: how much of it), gain (up to 127) of 255 brighter */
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

/*
 * How things look (art.c): the game's own letters, smooth circles, rings and
 * glows, rounded shaded panels and bars, a pack's own pictures
 */
enum
{
    ART_GLOW,       /* Textures of its own: a soft round glow... */
    ART_SPARK,      /* ...a four-pointed sparkle */
    ART_SMOKE,
    ART_NOTE,       /* A music note */
    ART_BUBBLE,
    ART_FLAME,
    ART_LENS,       /* Clear in the middle, full toward the rim (Art_Vignette) */
    ART_CELLS,      /* These three repeat without a seam (signs.c): cells with bright veins between them... */
    ART_STREAM,     /* ...streaks from top to bottom... */
    ART_LIQUID,     /* ...and swirls with a line of light along each */
    ART_LEAF,       /* A leaf, narrow a feather */
    ART_GLYPHS,     /* The glyphs, four to a picture (Art_Glyph) */
    ART_GLYPHS_END = ART_GLYPHS + 3,
    ART_TEXTURES,
};

/* Glyphs: little signs of one color (Art_Glyph). The first are what kind of
 * effect it is (CHAOS_GLYPHS in custom-chaos.ts) */
enum
{
    GLYPH_SWIRL,
    GLYPH_BOOT,
    GLYPH_MASK,
    GLYPH_EYE,
    GLYPH_SWORD,
    GLYPH_BOMB,
    GLYPH_SUN,
    GLYPH_GLASS,
    GLYPH_TALK,
    GLYPH_DIE,
    GLYPH_PAD,
    GLYPH_CORNER,   /* A box's top left corner, ornate */
    GLYPH_HEART,
    GLYPH_SKULL,
    GLYPH_STAR,
    GLYPH_CHECK,
    GLYPH_MAX,
};

/* Badges: little shaded pictures (Art_Badge), times a color */
enum
{
    ART_HEART,
    ART_RUPEE,
    ART_STAR,
    ART_SKULL,
    ART_BADGES,
};

/*
 * A drawing as data (Art_Pieces): its shapes in order. Rectangles go from
 * (x, y) to (w, h); ovals, rings and soft shapes are at (x, y), w and h their
 * half sizes (a ring's: its radius and thickness).
 */
typedef struct
{
    s16 kind;       /* ART_FILL..., | ART_MIRROR: also on the other side of x = 0 */
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    u32 color[3];   /* A ramp's top and bottom; a panel's top, bottom and border */
}
ArtPiece;

enum
{
    ART_FILL,
    ART_RAMP,
    ART_PANEL,
    ART_OVAL,
    ART_RING,
    ART_TRIANGLE,   /* Its tip at (x, y), w its base's half, h its height (< 0: the tip down) */
    ART_SOFT,       /* + ART_GLOW, ART_SPARK... */
    ART_MIRROR = 0x40,
};

/* Text styles (Art_Text) */
#define ART_SHADOW      (1 << 0)        /* A soft shadow down and right */
#define ART_OUTLINE     (1 << 1)        /* A dark rim all around (big letters) */
#define ART_SHINE       (1 << 2)        /* Lighter at the top, deeper at the bottom */
#define ART_DARK_INK    (1 << 3)        /* The shadow or rim light: for dark letters on light */
#define ART_TITLE       (ART_OUTLINE | ART_SHINE)

/* The game's button icons, in text: "Press " ART_A " now" (each its own string) */
#define ART_A           "\x01"
#define ART_B           "\x02"
#define ART_C           "\x03"
#define ART_L           "\x04"
#define ART_R           "\x05"
#define ART_Z           "\x06"
#define ART_CUP         "\x07"
#define ART_CDOWN       "\x08"
#define ART_CLEFT       "\x09"
#define ART_CRIGHT      "\x0e"          /* (0x0a is a new line) */
#define ART_STICK       "\x0c"

#define TEXT_SIZE       12.f            /* Pack_Text's letters: a line 12 pixels high */

int         Art_Init(void);
void        Art_Begin(void);
void        Art_NewFrame(void);                             /* Once a frame, before drawing */
const u8*   Art_Texture(int kind);                          /* 32x32 I4 */
u32         Art_Shade(u32 rgba, f32 amount);                /* Lighter toward white (> 0) or darker (< 0) */
void        Art_Fill(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 rgba);
void        Art_Gradient(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom);
void        Art_Circle(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
void        Art_Oval(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba);
void        Art_Ring(Gfx** dl, f32 cx, f32 cy, f32 r, f32 thick, u32 rgba);
void        Art_Glow(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
void        Art_Icon(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);      /* One of the textures above, flat */
void        Art_Vignette(Gfx** dl, f32 reach, u32 rgba);                         /* The screen's edges darkened: reach 0 (corners) to 1 */
void        Art_Line(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, u32 rgba);
void        Art_Triangle(Gfx** dl, f32 x, f32 y, f32 w, f32 h, u32 rgba);       /* Its tip at (x, y), w its base's half, h its height (< 0: the tip down) */
void        Art_Pieces(Gfx** dl, const ArtPiece* p, int count, f32 cx, f32 cy, f32 k);    /* A drawing at (cx, cy), k times its size */
void        Art_Spot(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba);       /* Dark but a clear oval (smooth edge) */
void        Art_Badge(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);       /* A badge (ART_HEART...), r its half size */
int         Art_UnderBox(f32 x1, f32 y0, f32 y1);              /* What is at the left of the screen, up to x1, would cover a big box already drawn in this frame (the module) */
void        Art_Glyph(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, u32 rgba);      /* A glyph (GLYPH_SWIRL...), r its half size */
void        Art_Flow(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, f32 s, f32 t, f32 zoom, u32 rgba);  /* One of the textures that repeat, over a rectangle, from (s, t), zoom texels a pixel */
void        Art_Panel(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border);
void        Art_Bar(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 fill, u32 rgba);
void        Art_Picture(Gfx** dl, const void* tex, int fmt, int siz, int tw, int th, f32 x, f32 y, f32 w, f32 h, u32 rgba); /* 8, 16 or 32 bits a texel */
void        Art_Text(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, int style);
f32         Art_TextWidth(const char* str, f32 size);
void        Art_Center(Gfx** dl, f32 y, const char* str, u32 rgba, f32 size, int style);        /* In the middle of the screen */
void        Art_Bubble(Gfx** dl, f32 cx, f32 bottom, const char* text, u32 fill, u32 ink);      /* A speech bubble, its tail's tip at (cx, bottom) */
void        Art_Banner(Gfx** dl, const char* text, u32 rgba, int left);                         /* A ribbon across the screen, fading out in its last 10 frames */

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
    PART_HEART,     /* Badges, small: slowing down... */
    PART_RUPEE,     /* ...falling */
    PART_KINDS,
};

void        Pack_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba);
void        Pack_Confetti(const Vec3f* pos, int count, f32 speed);
void        Pack_Burst(const Vec3f* pos, int kind, int count, f32 speed, u32 rgba);     /* `count` of them, all around */
void        Pack_Note(PlayState* play, const char* text, u32 rgba);                      /* What an effect just did to Link, over his head */
void        Pack_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big);
extern const u32 kPackColors[8];

/*
 * Signs (signs.c): what shows an effect that only changes how things play.
 * Asked for every frame, from a pack's update; at most 12 at once
 */
enum
{
    /* On the ground: size is how far it reaches from the middle */
    SIGN_POOL,      /* Ground of another kind, in cells: lava, ice, cracks */
    SIGN_LIQUID,    /* The same, wet and slowly moving: glue, soap */
    SIGN_WHIRL,     /* Turning around him */
    SIGN_WAVE,      /* A ring going out, again and again (yaw: when, 0x10000 a turn); size < 0: coming in */
    SIGN_ARROWS,    /* Arrows moving toward yaw */
    SIGN_HAND,      /* A hand's shadow, its fingers toward yaw; dark's last byte: how closed */
    /* Around him */
    SIGN_GLOW,      /* Light rising: size is how tall he is, about */
    SIGN_STONES,    /* Floating up from the ground */
    SIGN_LIGHT,     /* A soft ball of light, size its radius, `dark` the light around it */
    /* Where he just was */
    SIGN_STRIP,     /* On the ground, size half its width */
    SIGN_STREAKS,   /* Behind him through the air, size 1 */
    SIGN_AIR,       /* + a picture: Pack_SignAir */
    SIGN_BUTTONS = 0x7f,    /* In a SignRow: Pack_SignButtons(dark) */
    SIGN_ENEMIES = 0x80,    /* In a SignRow, with one of the above: on the enemies around instead of Link */
};
/* What Pack_SignAir makes fly: ART_SPARK..., ART_TEXTURES + ART_HEART..., or */
#define AIR_STREAK      0x40            /* Streaks along their way */
#define AIR_SNOW        0x41            /* Soft flakes that sway, far around him */
#define AIR_LEAF        0x42            /* These tumble: leaves... */
#define AIR_FEATHER     0x43
#define AIR_FLAKE       0x44            /* ...and bits of rust and such */

/* An effect's sign as data: a pack lists those that never change in a table */
typedef struct
{
    u16     effect;
    u8      kind;
    s8      size;           /* Or how many, in the air */
    s8      vel[3];         /* In the air: how fast, in eighths of a unit a frame */
    u32     dark;
    u32     light;
}
SignRow;

void        Pack_Sign(const Actor* on, int kind, f32 size, s16 yaw, u32 dark, u32 light);      /* on: NULL for Link. light's alpha is the sign's */
void        Pack_SignAt(const Vec3f* pos, int kind, f32 size, s16 yaw, u32 dark, u32 light);     /* At a place of its own */
void        Pack_SignEnemies(PlayState* play, int kind, u32 dark, u32 light);                 /* On the enemies around, as big as each is */
void        Pack_SignAir(int picture, int count, f32 vx, f32 vy, f32 vz, u32 rgba);           /* Around Link, that fast a frame */
void        Pack_SignButtons(u16 buttons);                                                    /* Crossed out on the HUD: A_BUTTON, L_CBUTTONS..., D_JPAD: the D-pad */
void        Pack_SignTable(PlayState* play, const SignRow* rows, int count);                    /* Those of the effects that run now */
void        Signs_Begin(PlayState* play, Player* link);        /* packlib.c: before the packs' update... */
void        Signs_End(PlayState* play);                        /* ...and after it */
void        Signs_NewScene(void);
int         Signs_Busy(void);
void        Signs_DrawWorld(PlayState* play);
void        Signs_DrawHud(PlayState* play, Gfx** dl);
void        Signs_DrawStick(Gfx** dl, f32 cx, f32 cy, f32 r);

/* Sparks and flames add their light to what is behind them */
#define RM_ADD2     (Z_CMP | IM_RD | CVG_DST_FULL | ZMODE_XLU | FORCE_BL | GBL_c2(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_1))

/* Run by the Chaos module (packlib.c), not by the packs */
void        PackLib_Update(PlayState* play, Player* link);     /* Every frame while a pack is loaded, before the packs' update */
void        PackLib_Idle(void);                                 /* Every frame while none is: the next frame seen starts afresh */
void        PackLib_NewScene(void);
void        PackLib_HudBegin(PlayState* play, Gfx** dl);       /* Before the packs' drawHud: sets up drawing, draws the particles */
void        PackLib_HudSetup(PlayState* play, Gfx** dl);       /* A pack's drawHud begins: sets up drawing */
int         PackLib_FullScreen(void);                           /* Something covers the screen this frame */
void        PackLib_ShowHud(PlayState* play);                   /* After the drawing: undoes Pack_HideHud */
void        PackLib_HudEnd(Gfx** dl);                          /* After each pack's drawHud */
int         Pack_Rolling(Player* link);                        /* In a roll */
void        PackLib_ApplyPush(Player* link);                   /* After the packs' update: this frame's pushes, on Link's own pushed speed */
int         PackLib_Flying(void);                               /* Particles or floating words left */
int         PackLib_WorldBusy(void);                           /* Particles to draw in the world (Link is drawn through the module) */
void        PackLib_DrawWorld(PlayState* play);                /* After Link: the particles, in the world */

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
    /* How things look (art.c) */
    u32         (*artShade)(u32 rgba, f32 amount);
    void        (*artFill)(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 rgba);
    void        (*artGradient)(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom);
    void        (*artCircle)(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
    void        (*artRing)(Gfx** dl, f32 cx, f32 cy, f32 r, f32 thick, u32 rgba);
    void        (*artGlow)(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
    void        (*artIcon)(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);
    void        (*artPanel)(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border);
    void        (*artBar)(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 fill, u32 rgba);
    void        (*artPicture)(Gfx** dl, const void* tex, int fmt, int siz, int tw, int th, f32 x, f32 y, f32 w, f32 h, u32 rgba);
    void        (*artText)(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, int style);
    f32         (*artTextWidth)(const char* str, f32 size);
    const u8*   (*artTexture)(int kind);
    void        (*artVignette)(Gfx** dl, f32 reach, u32 rgba);
    void        (*artBadge)(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);
    void        (*artOval)(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba);
    void        (*artSpot)(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba);
    void        (*artPieces)(Gfx** dl, const ArtPiece* p, int count, f32 cx, f32 cy, f32 k);
    void        (*artLine)(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, u32 rgba);
    void        (*artTriangle)(Gfx** dl, f32 x, f32 y, f32 w, f32 h, u32 rgba);
    void        (*hideHud)(PlayState* play);
    void        (*artCenter)(Gfx** dl, f32 y, const char* str, u32 rgba, f32 size, int style);
    void        (*artBubble)(Gfx** dl, f32 cx, f32 bottom, const char* text, u32 fill, u32 ink);
    void        (*artBanner)(Gfx** dl, const char* text, u32 rgba, int left);
    void        (*k3Bomb)(const MtxF* f, int hot);
    void        (*artGlyph)(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, u32 rgba);
    void        (*artFlow)(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, f32 s, f32 t, f32 zoom, u32 rgba);
    void        (*k3Halo)(const Vec3f* pos, f32 size, u32 rgba);
    void        (*k3Model)(int model, const MtxF* f, u32 rgba);
    void        (*k3ModelR)(int model, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 sx, f32 sy, f32 sz, u32 rgba);
    void        (*fullScreen)(PlayState* play);
    /* Signs (signs.c) */
    void        (*sign)(const Actor* on, int kind, f32 size, s16 yaw, u32 dark, u32 light);
    void        (*signAir)(int picture, int count, f32 vx, f32 vy, f32 vz, u32 rgba);
    void        (*signButtons)(u16 buttons);
    void        (*signTable)(PlayState* play, const SignRow* rows, int count);
    void        (*signAt)(const Vec3f* pos, int kind, f32 size, s16 yaw, u32 dark, u32 light);
    void        (*signEnemies)(PlayState* play, int kind, u32 dark, u32 light);
    void        (*burst)(const Vec3f* pos, int kind, int count, f32 speed, u32 rgba);
    void        (*camera)(PlayState* play, const Vec3f* at, Vec3f* eye, int swing);
    void        (*note)(PlayState* play, const char* text, u32 rgba);
    void        (*mono)(u32 rgba, u8 gain);
};

extern const ChaosPackLib kChaosPackLib;

#endif
