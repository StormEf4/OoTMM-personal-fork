#ifndef CUSTOM_CHAOS_LIB_H
#define CUSTOM_CHAOS_LIB_H

/*
 * Fork: Chaos Mode's pack library: the helpers every effect pack uses
 * (drawing on the screen, confetti, signs, what happened this frame: hits, jumps,
 * kills, rupees...) and the 3D kit (chaos_3d.h). Their code is in the Chaos
 * module, once (packlib.c, art.c, signs.c, k3.c), kept in memory with it: each
 * pack is that much smaller, and what happened this frame is worked out once,
 * not once per pack. Packs call them by name, as the module does: loading a
 * pack puts in where they are (Chaos_LoadModule in src/common/chaos.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_local.h"
#include <combo/custom.h>
#include <combo/effect.h>

#if defined(GAME_OOT)
f32 BgCheck_EntityRaycastFloor1(CollisionContext* colCtx, CollisionPoly** outPoly, Vec3f* pos);
#endif

/* The square root is one instruction: no call for it (-fno-math-errno in
 * CMakeLists.txt lets the compiler) */
#define sqrtf(v)        __builtin_sqrtf(v)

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
# define BOMB_TIMER(a)  (*(s16*)((u8*)(a) + 0x1e8))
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

/* All below, to the module's own part at the end, is what the packs use */
#pragma GCC visibility push(default)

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
    u8      heart;          /* His health started to go up: a heart, a bottle... */
    u8      magic;          /* His magic did: a magic jar... */
}
PackEvents;

extern PackEvents gPackEv;

/* Helpers like the Chaos module's own */
static inline __attribute__((always_inline)) int Pack_Running(int effect)
{
    return (gChaosState.running[effect >> 5] >> (effect & 31)) & 1;
}
ChaosSlot*  Pack_Slot(int effect);
int         Pack_Rand(int n);
f32         Pack_RandF(f32 min, f32 max);
void        Chaos_Reset(PlayState* play);           /* To the file select screen: Get Out, Trivia Time */
void        Pack_End(int effect);
void        Pack_Explode(PlayState* play, const Vec3f* pos);
Actor*      Pack_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params);   /* SHOT_MADE */

/* What is known of an arrow, a seed or a bomb, written on it where nothing looks (Link's come with 0). Never remember one by
 * its address to know it again: the next one Link shoots is likely to get the same. One that is made out of another (Spread
 * Shot, Mystery Arrows) takes over its flags and its maker's, and is as good as Link's own if that was */
#define SHOT_FLAGS(a)   ((a)->home.rot.z)
#define SHOT_MADE       1       /* An effect's, not Link's: none of those about what he shoots */
#define SHOT_RAPID      2       /* These have seen to it: Rapid Fire */
#define SHOT_SPREAD     4       /* ...Spread Shot */
#define SHOT_MYSTERY    8       /* ...Mystery Arrows */
#define SHOT_TRIPLE     16      /* ...Triple Bombs */
#define SHOT_SWAPPED    32      /* ...Bombchu Swap */
#define SHOT_BACKFIRE   64      /* ...Backfire */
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
void        Pack_Tone(u16 sfx, int semitones);  /* A sound, that much higher or lower (-12 to 12): notes of a tune */
int         Pack_Standing(Player* link);         /* On his own feet, on the ground, out of water */
int         Pack_Free(Player* link);             /* Not climbing, riding, talking... nor in the hands of an effect of another file */
void        Pack_Hold(void);                     /* ...this one's, in each frame that it carries him off, or stops everything to ask something */
int         Pack_Taken(void);                    /* An effect of another file has him, or has stopped everything */
f32         Pack_Floor(PlayState* play, const Vec3f* pos);
void        Pack_FreezeAll(PlayState* play, u8 frames, int link);
void        Pack_Camera(PlayState* play, const Vec3f* at, Vec3f* eye, int swing);     /* A camera at eye, kept out of the walls (swing: it may go around to a side with more room) */
void        Pack_Blast(PlayState* play, const Vec3f* pos);   /* Looks and sounds like a bomb, hurts nothing */
void        Pack_Push(f32 x, f32 z);             /* Pushes Link this frame (every effect's push adds up: PackLib_ApplyPush) */

/* Moving about, and where things are */
int         Pack_ActorOk(PlayState* play, Actor* a, int cat);   /* Still there (the pointer may be stale) */
int         Pack_EnemyOk(PlayState* play, Actor* a);
void        Pack_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed);  /* Along the floor, never through a wall */
f32         Pack_FloorAt(PlayState* play, const Vec3f* pos, f32 up);     /* The floor below the place that far over it */
int         Pack_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to);   /* A wall or a ceiling between */
int         Pack_Spot(PlayState* play, const Vec3f* around, f32 r0, f32 r1, Vec3f* out);     /* A place on the ground r0 to r1 away from `around`, in sight of it. 0: none found */
void        Pack_PromptAt(f32* x, f32* y, f32 half);                    /* Where a panel that says what to press goes, asked for in every frame: its middle, half its width */
Vec3f       Pack_Place(PlayState* play, const Vec3f* from, s16 yaw, f32 d);     /* The same on the ground, nearer if a wall or a drop is in between: for what appears around Link */
void        Pack_Rise(PlayState* play, Vec3f* pos, f32 up);                 /* `pos` goes up, but stays under the ceiling: for what falls from above */
void        Pack_Land(PlayState* play, Actor* a);                          /* On the floor below, if there is one: an enemy let go of */
Vec3f       Pack_Ahead(const Vec3f* from, s16 yaw, f32 d, f32 up);       /* The place `d` units from `from` toward yaw */
f32         Pack_Dist(const Vec3f* a, const Vec3f* b);
f32         Pack_DistXZ(const Vec3f* a, const Vec3f* b);
int         Pack_Outside(PlayState* play, const Vec3f* pos, f32 margin); /* Off the screen */
s16         Pack_CamYaw(PlayState* play);
void        Pack_Quake(PlayState* play, s16 y, s16 frames);
void        Pack_Release(Input* input, u16 buttons);
void        Pack_Number(char* buf, int n);

/* Drawing on the screen */
void        Pack_HideHud(PlayState* play);       /* From preDraw: the game's HUD isn't drawn this frame */
void        Pack_FullScreen(PlayState* play);    /* Nor the timer bar and the list (play NULL: only those, from drawHud) */
void        Pack_Mono(u32 rgba, u8 gain);        /* From preDraw: this frame in shades of one color (alpha: how much of it), gain (up to 127) of 255 brighter */
u16*        Pack_FrameBuffer(void);              /* From drawUnder: this frame's picture so far, 320 across, 16 bits a dot; NULL where it can't be read back (some emulators) */
int         Pack_BringBack(PlayState* play);     /* Bonfire: the enemies of this area that he has beaten are there again. How many (base.c) */
int         Pack_PotsBroken(void);              /* Pots broken since the game was switched on, by whatever (base.c) */
int         Pack_Project(PlayState* play, const Vec3f* pos, f32* x, f32* y, f32* w);   /* 0: behind the camera */
int         Pack_Room(Gfx** dl, int commands);   /* The display list still has room */
void        Pack_Color(Gfx** dl, u32 rgba);
void        Pack_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba);
void        Pack_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale);    /* scale: 1 to 3 */
void        Pack_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba);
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
    ART_WOOD,       /* What things are made of, repeating too: over a panel, faint, black or white (Art_Flow)... */
    ART_PAPER,
    ART_STEEL,
    ART_WEAVE,
    ART_DOTS,       /* ...print, as in a comic */
    ART_GLYPHS,     /* The glyphs (Art_Glyph) */
    ART_GLYPHS_END = ART_GLYPHS + 15,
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
    ART_BALL,       /* Anything round: a lamp, a knob, a head */
    ART_COIN,       /* Blank: its picture goes on it */
    ART_KNOB,       /* A button in its ring (Art_Button) */
    ART_BOMB,
    ART_BOLT,
    ART_LOCK,
    ART_CROWN,
    ART_BELL,
    ART_MEAT,
    ART_CLOCK,      /* A dial without its hands */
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

#define ART_FOOT(half, shift)   (((u32)(u16)(shift) << 16) | (u16)(half))

enum
{
    ART_FILL,
    ART_RAMP,
    ART_PANEL,
    ART_OVAL,
    ART_RING,
    ART_TRIANGLE,   /* Its tip at (x, y), w its base's half, h its height (< 0: the tip down) */
    ART_TAPER,      /* Straight sides: its top's middle at (x, y), w half as wide as its top, h its height; ART_FOOT(half its bottom's width, how far right that is) as the third color */
    ART_SOFT,       /* + ART_GLOW, ART_SPARK...; ART_WOOD and on: from (x, y) to (w, h) */
    ART_MIRROR = 0x40,
    ART_SHADED = 0x80,  /* + ART_HEART...: a badge */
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

#define TEXT_SIZE       12.f            /* The list's letters, Pack_TextCentered's...: a line 12 pixels high */

u32         Art_Mix(u32 a, u32 b, f32 k);                   /* From a (k = 0) to b (1) */
u32         Art_Shade(u32 rgba, f32 amount);                /* Lighter toward white (> 0) or darker (< 0) */
void        Art_Fill(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 rgba);
void        Art_Gradient(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom);
void        Art_Circle(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
void        Art_Oval(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba);
void        Art_Ring(Gfx** dl, f32 cx, f32 cy, f32 r, f32 thick, u32 rgba);
void        Art_Glow(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba);
void        Art_GlowWide(Gfx** dl, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba);
void        Art_Icon(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);      /* One of the textures above, flat */
void        Art_Flow(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, f32 s, f32 t, f32 zoom, u32 rgba);  /* One of those that repeat, over a rectangle, from (s, t), zoom texels a pixel */
void        Art_Vignette(Gfx** dl, f32 reach, u32 rgba);                         /* The screen's edges darkened: reach 0 (corners) to 1 */
void        Art_Line(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, u32 rgba);
void        Art_Triangle(Gfx** dl, f32 x, f32 y, f32 w, f32 h, u32 rgba);       /* Its tip at (x, y), w its base's half, h its height (< 0: the tip down) */
void        Art_Taper(Gfx** dl, f32 cx, f32 y, f32 w0, f32 w1, f32 h, f32 shift, u32 top, u32 bottom);  /* From 2 * w0 wide to 2 * w1, `shift` further right */
void        Art_Pieces(Gfx** dl, const ArtPiece* p, int count, f32 cx, f32 cy, f32 k);    /* A drawing at (cx, cy), k times its size */
void        Art_Spot(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba);       /* Dark but a clear oval (smooth edge) */
void        Art_Dark(Gfx** dl, f32 cx, f32 cy, f32 hw, f32 hh, u32 rgba);       /* The same as light has it: darker and darker toward hw and hh */
void        Art_Badge(Gfx** dl, int kind, f32 cx, f32 cy, f32 r, u32 rgba);       /* A badge (ART_HEART...), r its half size */
void        Art_BadgeWide(Gfx** dl, int kind, f32 cx, f32 cy, f32 rx, f32 ry, u32 rgba);   /* ...narrower or lower: a coin turning */
void        Art_Lamp(Gfx** dl, f32 cx, f32 cy, f32 r, u32 rgba, int lit);           /* A lamp, lit or dark */
void        Art_Screw(Gfx** dl, f32 cx, f32 cy, f32 r);
void        Art_Button(Gfx** dl, const char* icon, f32 cx, f32 cy, f32 r, int pressed);   /* A button of the controller (ART_A...), r its half size */
void        Art_Glyph(Gfx** dl, int glyph, f32 cx, f32 cy, f32 r, u32 rgba);      /* A glyph (GLYPH_SWIRL...), r its half size */
void        Art_Panel(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border);
void        Art_Board(Gfx** dl, int kind, f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, u32 border);   /* A panel of something: ART_WOOD, ART_PAPER, ART_STEEL, ART_WEAVE */
void        Art_Bar(Gfx** dl, f32 x0, f32 y0, f32 x1, f32 y1, f32 fill, u32 rgba);
void        Art_Picture(Gfx** dl, const void* tex, int fmt, int siz, int tw, int th, f32 x, f32 y, f32 w, f32 h, u32 rgba); /* 8, 16 or 32 bits a texel */
void        Art_Text(Gfx** dl, f32 x, f32 y, const char* str, u32 rgba, f32 size, int style);
f32         Art_TextWidth(const char* str, f32 size);
void        Art_Mark(Gfx** dl, f32 cx, f32 cy, const char* str, u32 rgba, f32 size, int style);   /* Its middle at (cx, cy) */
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
    PART_DROP,      /* A drop, falling: rain, sweat, tears, a splash */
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
void        Pack_SignAir(int picture, int count, f32 vx, f32 vy, f32 vz, u32 rgba);           /* Around Link, that fast a frame */
void        Pack_SignButtons(u16 buttons);                                                    /* Crossed out on the HUD: A_BUTTON, L_CBUTTONS..., D_JPAD: the D-pad */
void        Pack_SignTable(PlayState* play, const SignRow* rows, int count);                    /* Those of the effects that run now */

/* Sparks and flames add their light to what is behind them */
#define RM_ADD2     (Z_CMP | IM_RD | CVG_DST_FULL | ZMODE_XLU | FORCE_BL | GBL_c2(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_1))

int         Pack_Rolling(Player* link);                        /* In a roll */
void        PackLib_HudSetup(PlayState* play, Gfx** dl);       /* Before drawing on the screen outside of a drawHud or drawUnder hook (which begin so)... */
void        PackLib_HudEnd(Gfx** dl);                          /* ...and after it */

/* Things in the world: the 3D kit (k3.c) */
#include "chaos_3d.h"

#pragma GCC visibility pop

/*
 * Run by the module, not by the packs
 */
/* packlib.c */
extern const ChaosPart* gPackPart;                  /* The part whose update, canPick or fire runs, for Pack_Hold */
void        PackLib_Update(PlayState* play, Player* link);     /* Every frame while a pack is loaded, before the packs' update */
void        PackLib_Idle(void);                                 /* Every frame while none is: the next frame seen starts afresh */
void        PackLib_NewScene(void);
void        PackLib_DrawFloats(PlayState* play, Gfx** dl);     /* Before the packs' drawHud: the floating words */
#define LIST_LINES  7                                              /* How many names of effects fit on the screen */
void        PackLib_NameAt(int line, int y, int end);          /* Where one of them is: the floating words stay beside it */
int         PackLib_FullScreen(void);                           /* Something covers the screen this frame */
void        PackLib_ShowHud(PlayState* play);                   /* After the drawing: undoes Pack_HideHud */
void        PackLib_ApplyPush(Player* link);                   /* After the packs' update: this frame's pushes, on Link's own pushed speed */
int         PackLib_Flying(void);                               /* Particles or floating words left */
int         PackLib_WorldBusy(void);                           /* Particles to draw in the world (Link is drawn through the module) */
void        PackLib_DrawWorld(PlayState* play);                /* After Link: the particles, in the world */
/* art.c */
void        Art_Init(void);
void        Art_Open(Gfx* end);                                 /* What is drawn next goes into a display list that has to end before `end` (NULL: nothing is) */
void        Art_Begin(void);                                    /* What the drawing helpers know of the RDP's state is no longer so */
void        Art_NewFrame(void);                                 /* Once a frame, before drawing */
const u8*   Art_Texture(int kind);                              /* One of the textures (ART_GLOW...), 32x32 I4 */
#define     BADGE_SCALE 0xc000                                      /* gSPTexture's, for a badge on something with texture coordinates of 0 to 32 */
Gfx*        Art_BadgeTiles(Gfx* dl, int kind);                 /* A badge into both tiles: TEXEL0 its light and cover, TEXEL1 its shine. NULL: no room for it now */
int         Art_UnderBox(f32 x1, f32 y0, f32 y1);              /* What is at the left of the screen, up to x1, would cover a big box already drawn in this frame */
/* signs.c */
void        Signs_Begin(PlayState* play, Player* link);        /* Before the packs' update... */
void        Signs_End(PlayState* play);                        /* ...and after it */
void        Signs_NewScene(void);
int         Signs_Busy(void);
void        Signs_DrawWorld(PlayState* play);
void        Signs_DrawHud(PlayState* play, Gfx** dl);
void        Signs_DrawStick(Gfx** dl, f32 cx, f32 cy, f32 r);
/* k3.c */
void        K3_ModelsFree(u32 unused);                         /* Gives back the memory of the models not drawn for as many frames */

#endif
