#ifndef COMBO_CHAOS_H
#define COMBO_CHAOS_H

/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode", and the Custom > Chaos
 * page with a switch and a length for each effect).
 *
 * Every few seconds a random effect hits the player, like the chaos mods of
 * other games (GTA V's Chaos Mod, Super Mario 64 Chaos Edition, Ship of
 * Harkinian's Crowd Control). The effects run in their own module
 * (src/common/ovl/actors/Custom_Chaos/), outside the payload, loaded only in
 * seeds with Chaos Mode on. The payload (src/common/chaos.c) only loads it
 * and calls it: every frame of normal play, and around the frame's drawing.
 * The settings are a file in the ROM (CHAOS_CONFIG_VROM), not in the payload.
 *
 * Notes: docs/custom/chaos-mode.md.
 */

#include <ultra64.h>
#include <combo/math/vec.h>

typedef struct PlayState PlayState;

/* The effects, in the order of CHAOS_EFFECTS in
 * packages/core/src/settings/custom.ts (bit i of ChaosConfig.effects and
 * ChaosConfig.length[i] are effect i). Only add at the end; a new effect also
 * needs its row there, which puts its switch and length on the app's Chaos
 * page. */
#define CHAOS_REVERSE_CONTROLS  0
#define CHAOS_MIRROR_CONTROLS   1
#define CHAOS_DRUNK_CONTROLS    2
#define CHAOS_NO_B              3
#define CHAOS_NO_Z              4
#define CHAOS_PHANTOM_BUTTONS   5
#define CHAOS_MOON_GRAVITY      6
#define CHAOS_HEAVY_GRAVITY     7
#define CHAOS_GALE_FORCE        8
#define CHAOS_GIANT_LINK        9
#define CHAOS_TINY_LINK         10
#define CHAOS_PAPER_LINK        11
#define CHAOS_INVINCIBLE        12
#define CHAOS_DISCO             13
#define CHAOS_LIGHTS_OUT        14
#define CHAOS_FOG               15
#define CHAOS_FISHEYE           16
#define CHAOS_TUNNEL_VISION     17
#define CHAOS_UPSIDE_DOWN       18
#define CHAOS_DRUNK_CAMERA      19
#define CHAOS_NO_HUD            20
#define CHAOS_HEY_LISTEN        21
#define CHAOS_LOW_HEALTH_ALARM  22
#define CHAOS_OVERDRIVE         23
#define CHAOS_ICE_TRAP          24
#define CHAOS_SHOCK             25
#define CHAOS_FIRE              26
#define CHAOS_KNOCKBACK         27
#define CHAOS_ANTI_MAGIC        28
#define CHAOS_BOMB_RAIN         29
#define CHAOS_AMBUSH            30
#define CHAOS_RUPEE_RAIN        31
#define CHAOS_RUPEE_TAX         32
#define CHAOS_FULL_HEAL         33
#define CHAOS_OUCH              34
#define CHAOS_DOUBLE_TROUBLE    35
#define CHAOS_NO_A              36
#define CHAOS_NO_SHIELD         37
#define CHAOS_NO_ITEMS          38
#define CHAOS_AB_SWAP           39
#define CHAOS_BUTTON_SHUFFLE    40
#define CHAOS_INPUT_LAG         41
#define CHAOS_STICKY_STICK      42
#define CHAOS_SNAIL_PACE        43
#define CHAOS_TANK_CONTROLS     44
#define CHAOS_FORCED_Z          45
#define CHAOS_ROLL_ADDICT       46
#define CHAOS_C_CAROUSEL        47
#define CHAOS_SUPER_SPEED       48
#define CHAOS_SLOW_MOTION       49
#define CHAOS_ICE_FLOORS        50
#define CHAOS_SUPER_JUMP        51
#define CHAOS_POGO              52
#define CHAOS_FLOOR_IS_LAVA     53
#define CHAOS_CONVEYOR          54
#define CHAOS_WHIRLPOOL         55
#define CHAOS_ENEMY_MAGNET      56
#define CHAOS_REPULSOR          57
#define CHAOS_REWIND            58
#define CHAOS_RANDOM_BONKS      59
#define CHAOS_FEATHERWEIGHT     60
#define CHAOS_SPIN_CYCLE        61
#define CHAOS_INVISIBLE_LINK    62
#define CHAOS_BIG_HEAD          63
#define CHAOS_STRETCHED_LINK    64
#define CHAOS_HEADSTAND         65
#define CHAOS_MOONWALK          66
#define CHAOS_RAINBOW_TUNIC     67
#define CHAOS_SHADOW_LINK       68
#define CHAOS_JELLY_LINK        69
#define CHAOS_BARREL_ROLL       70
#define CHAOS_DUTCH_ANGLE       71
#define CHAOS_CAMERA_SHAKE      72
#define CHAOS_EARTHQUAKE        73
#define CHAOS_WOBBLE_VISION     74
#define CHAOS_BIRDS_EYE         75
#define CHAOS_FAR_CAMERA        76
#define CHAOS_ORBIT_CAM         77
#define CHAOS_LAGGY_CAMERA      78
#define CHAOS_LETTERBOX         79
#define CHAOS_FLASHBANG         80
#define CHAOS_BLINK             81
#define CHAOS_NIGHT_VISION      82
#define CHAOS_SEPIA             83
#define CHAOS_BLOOD_MOON        84
#define CHAOS_NAVI_TIPS         85
#define CHAOS_BLACK_AND_WHITE   86
#define CHAOS_HEART_DRAIN       87
#define CHAOS_REGENERATION      88
#define CHAOS_DOUBLE_DAMAGE     89
#define CHAOS_ONE_HEART         90
#define CHAOS_MAGIC_DRAIN       91
#define CHAOS_RUPEE_DRAIN       92
#define CHAOS_JACKPOT           93
#define CHAOS_HEART_RAIN        94
#define CHAOS_FREE_FAIRY        95
#define CHAOS_AMMO_SPILL        96
#define CHAOS_BOMBCHU_PANIC     97
#define CHAOS_NO_SWORD          98
#define CHAOS_ITEM_ROULETTE     99
#define CHAOS_DEKU_FLASH        100
#define CHAOS_CUCCO_STORM       101
#define CHAOS_ARWING            102
#define CHAOS_GIANT_ENEMIES     103
#define CHAOS_TINY_ENEMIES      104
#define CHAOS_IRON_ENEMIES      105
#define CHAOS_ENEMY_HEAL        106
#define CHAOS_FREEZE_TAG        107
#define CHAOS_LIKE_LIKE         108
#define CHAOS_REDEAD            109
#define CHAOS_STALCHILD         110
#define CHAOS_FAST_CLOCK        111
#define CHAOS_FROZEN_CLOCK      112
#define CHAOS_DAY_NIGHT_FLIP    113
#define CHAOS_MOON_TREMORS      114
#define CHAOS_TIME_SKIP         115
#define CHAOS_FAKE_CRASH        116
#define CHAOS_FAKE_GAME_OVER    117
#define CHAOS_RUDE_NAVI         118
#define CHAOS_TRIPLE_TROUBLE    119
#define CHAOS_SLOWDOWN          120
#define CHAOS_INSTANT_CHAOS     121
#define CHAOS_ENCORE            122
#define CHAOS_EXTEND            123
#define CHAOS_CLEAN_SLATE       124
#define CHAOS_HIDDEN_CHAOS      125
#define CHAOS_REROLL            126
#define CHAOS_SUDDEN_DEATH      127
#define CHAOS_PACIFIST            128
#define CHAOS_EXPLOSIVE_COMBAT    129
#define CHAOS_EXPLOSIVE_ARROWS    130
#define CHAOS_FLAMETHROWER        131
#define CHAOS_RAPID_FIRE          132
#define CHAOS_ONE_BULLET          133
#define CHAOS_AUTO_AIM            134
#define CHAOS_AIMBOT_ENEMIES      135
#define CHAOS_ITCHY_TRIGGER       136
#define CHAOS_HEAVY_RECOIL        137
#define CHAOS_ONE_HIT_KO          138
#define CHAOS_USE_THE_FORCE       139
#define CHAOS_IGNITE              140
#define CHAOS_SMART_BOMB          141
#define CHAOS_EXPLOSIVE_KILLS     142
#define CHAOS_RAGDOLL             143
#define CHAOS_CUCCO_CANNON        144
#define CHAOS_RAINBOW_SWORD       145
#define CHAOS_MIDAS_TOUCH         146
#define CHAOS_STUCK_DIRECTION     147
#define CHAOS_LAUNCH              148
#define CHAOS_U_TURN              149
#define CHAOS_AUTOPILOT           150
#define CHAOS_AFK                 151
#define CHAOS_SO_TIRED            152
#define CHAOS_UNTIED_SHOES        153
#define CHAOS_CRUISE_CONTROL      154
#define CHAOS_KICKFLIP            155
#define CHAOS_SENSITIVE_TOUCH     156
#define CHAOS_TELEPORTER          157
#define CHAOS_LAG                 158
#define CHAOS_HYPER_LINK          159
#define CHAOS_RANDOM_GRAVITY      160
#define CHAOS_SMOKE_TRAIL         161
#define CHAOS_BLACK_HOLE          162
#define CHAOS_SKYFALL             163
#define CHAOS_NO_OCARINA          164
#define CHAOS_NO_MASKS            165
#define CHAOS_GHOST_TOWN          166
#define CHAOS_RIOT                167
#define CHAOS_SCAREDY_CATS        168
#define CHAOS_STOP_AND_STARE      169
#define CHAOS_WANTED              170
#define CHAOS_SPINNING_ENEMIES    171
#define CHAOS_JUMP_JUMP           172
#define CHAOS_SLIDY_ENEMIES       173
#define CHAOS_INVISIBLE_ENEMIES   174
#define CHAOS_PROP_HUNT           175
#define CHAOS_DOGGO               176
#define CHAOS_DANCE_TROUPE        177
#define CHAOS_FAMOUS              178
#define CHAOS_FISH_RAIN           179
#define CHAOS_STORMY_WEATHER      180
#define CHAOS_AIRSTRIKE           181
#define CHAOS_FIREWORKS           182
#define CHAOS_BEES                183
#define CHAOS_SNOW                184
#define CHAOS_JUMPY_POTS          185
#define CHAOS_FLYING_POTS         186
#define CHAOS_SIMON_SAYS          187
#define CHAOS_HEAT_VISION         188
#define CHAOS_LOW_RENDER          189
#define CHAOS_FULLBRIGHT          190
#define CHAOS_NO_SKY              191
#define CHAOS_SHATTERED_SCREEN    192
#define CHAOS_TV_STATIC           193
#define CHAOS_PORTRAIT_MODE       194
#define CHAOS_AUTO_ROTATE         195
#define CHAOS_BINOCULARS          196
#define CHAOS_LOCK_CAMERA         197
#define CHAOS_NO_MINIMAP          198
#define CHAOS_NEED_GLASSES        199
#define CHAOS_DVD_SCREENSAVER     200
#define CHAOS_ROLL_CREDITS        201
#define CHAOS_BULLET_TIME         202
#define CHAOS_FAKE_TELEPORT       203
#define CHAOS_PAUSE               204
#define CHAOS_NO_CHAOS            205
#define CHAOS_HALF_DURATION       206
#define CHAOS_DOUBLE_DURATION     207
#define CHAOS_DOOMSDAY            208
#define CHAOS_RE_INVOKE           209
#define CHAOS_MAX               210

/* Words of ChaosConfig.effects: room for CHAOS_MAX effects, one bit each */
#define CHAOS_WORDS             ((CHAOS_MAX + 31) / 32)

/* The settings: a file the generator adds at this address
 * (lib/combo/randomizer/custom-chaos.ts), read by the module once */
#define CHAOS_CONFIG_VROM       0xf1600000

typedef struct
{
    u32 effects[CHAOS_WORDS];   /* Bit i: effect i can be picked (its switch on the Chaos page) */
    u16 interval;               /* Seconds between two effects */
    u16 length[CHAOS_MAX];      /* Seconds effect i lasts (0: it happens once) */
}
ChaosConfig;

/* Entry points of the module, called by the payload (src/common/chaos.c) */
typedef struct
{
    void (*update)(PlayState* play);            /* Every frame of normal play, pause included (Multi_Update) */
    void (*draw)(PlayState* play, int hud);     /* After the frame's update, before its drawing. hud: draw the effect timer */
    void (*postDraw)(PlayState* play);          /* Right after the frame's drawing */
}
ChaosApi;

/* Set by the generator (CHAOS_INFO_OOT, CHAOS_INFO_MM): every seed has the module */
typedef struct
{
    u32 vromStart;  /* The module's file */
    u32 vromEnd;
    u32 vramStart;  /* The addresses it was linked for */
    u32 vramEnd;
    u32 api;        /* Its ChaosApi */
    u8  bigHead;    /* Not from the generator: set by the module while it draws Link with "Big Head Mode" */
    u8  unused[3];
}
ChaosInfo;

extern ChaosInfo        gChaosInfo;
extern const ChaosApi*  gChaos;     /* NULL until the module is loaded (Chaos_Load) */

/* src/common/chaos.c */
const ChaosApi* Chaos_Load(void);
void Chaos_Update(PlayState* play);     /* Multi_Update, after Pranks_Update */
void Chaos_PreDraw(PlayState* play);    /* OoT: Play_Main's call of Play_Draw. MM: Play_DrawMainWrapper */
void Chaos_PostDraw(PlayState* play);
void Chaos_BigHead(Vec3f* pos);         /* Link's head limb is about to be drawn (the player's override limb hooks) */

#endif
