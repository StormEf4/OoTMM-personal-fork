/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode"), in its own module.
 *
 * Made after the chaos mods of other games: GTA V's Chaos Mod (a timer bar at
 * the top of the screen, a random effect each time it fills, timed effects
 * listed on the right with their time left), Super Mario 64 Chaos Edition
 * (random codes switched on and off while playing) and Ship of Harkinian's
 * Crowd Control effects for OoT (Link's size, gravity, wind, reversed
 * controls, no HUD...).
 *
 * The effects themselves are in effect packs (see Chaos_PackLoad): this
 * module only knows their names and kinds, and loads their pack while one of
 * them is on. Only the effects about chaos itself (here) and the few that
 * have to watch the game all the time (base.c) are always loaded.
 *
 * The module is not an actor: it is built like an actor overlay so it stays
 * out of the payload (but in a smaller file of its own kind,
 * packages/tools/src/zovlc.c), and src/common/chaos.c loads it once per boot,
 * in seeds with Chaos Mode on, and calls it through kChaosApi at the end of
 * this file. Being an overlay, it can't hold asm patches or the payload's
 * EXPORT_SYMBOLs: those stay in the payload.
 *
 * Every frame of normal play (Chaos_ModUpdate) the timer runs while the
 * player has control: not paused, no cutscene, no text box, no scene change,
 * not dying. When it fills, an effect the settings allow is picked. Timed
 * effects last their own length (set on the app's Chaos page) of that same
 * time; the others happen once, when it is safe. Effects that change the
 * picture are done between the frame's update and its drawing
 * (Chaos_ModDraw) and right after it (Chaos_ModPostDraw).
 *
 * Nothing here touches the save beyond what the game itself can do in play
 * (health, rupees, ammo, magic, traps, the time of day). What an effect
 * changes in the save only for a while (the items on B and the C buttons) is
 * put back whenever the player doesn't have control (pause menu, text boxes,
 * cutscenes, scene changes: whenever the game could save) and when it ends.
 * A reset or a switch to the other game ends every effect.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_local.h"
#include "chaos_lib.h"
#include "chaos_reader.h"

#define FLASH_FRAMES    (3 * FPS)       /* How long an effect that happens once stays listed */
#define NEW_FRAMES      FPS             /* An effect is listed in yellow for its first second */
#define OVERDRIVE       3               /* "Chaos Overdrive": the timer runs this many times faster */
#define SUDDEN_STEP     (5 * FPS)       /* "Sudden Death": an effect every 5 seconds... */
#define SUDDEN_LENGTH   (5 * FPS)       /* ...lasting 5 seconds */
#define EXTEND_FRAMES   (30 * FPS)      /* "Extend" */
#define CHANNEL_STEP    (4 * FPS)       /* "Chaos Channel Surfing": how long each channel is on, */
#define ZAP_FRAMES      9               /* and the static between two */
#define BRIBE_PRICE     10              /* "Bribe": the first price, */
#define OFFER_FRAMES    (5 * FPS)       /* the time to pay */
#define PAY_FRAMES      16              /* and how long L must be held */
#define AFTER_FRAMES    (30 * FPS)      /* "Aftershocks": how much later, */
#define AFTER_LENGTH    (5 * FPS)       /* for how long, */
#define AFTERS          10              /* and how many can be on their way */
#define SALT_FRAMES     (5 * FPS)       /* "Salt in the Wound" */
#define LATE_FRAMES     (10 * FPS)      /* "Late Notice" */

#define SCREEN_W        320
#define LIST_X          6               /* Left edge of the list of effects... */
#define LIST_Y          56              /* ...under the hearts and the magic meter, clear of the buttons */

/*
 * Each effect's kind and group, in the order of chaos.h. Their names are in
 * the ROM (CHAOS_NAMES_VROM, from the Chaos page's CHAOS_EFFECTS): Chaos_Name
 */
const ChaosEffect kChaosEffects[CHAOS_MAX] = {
    [CHAOS_REVERSE_CONTROLS]    = { F_TIMED,          G_STICK },
    [CHAOS_MIRROR_CONTROLS]     = { F_TIMED,          G_STICK },
    [CHAOS_DRUNK_CONTROLS]      = { F_TIMED,          G_STICK },
    [CHAOS_NO_B]                = { F_TIMED,          G_NONE },
    [CHAOS_NO_Z]                = { F_TIMED,          G_NONE },
    [CHAOS_PHANTOM_BUTTONS]     = { F_TIMED,          G_NONE },
    [CHAOS_MOON_GRAVITY]        = { F_TIMED,          G_GRAVITY },
    [CHAOS_HEAVY_GRAVITY]       = { F_TIMED,          G_GRAVITY },
    [CHAOS_GALE_FORCE]          = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_LINK]          = { F_TIMED,          G_SIZE },
    [CHAOS_TINY_LINK]           = { F_TIMED,          G_SIZE },
    [CHAOS_PAPER_LINK]          = { F_TIMED,          G_SIZE },
    [CHAOS_INVINCIBLE]          = { F_TIMED,          G_NONE },
    [CHAOS_DISCO]               = { F_TIMED,          G_LIGHT },
    [CHAOS_LIGHTS_OUT]          = { F_TIMED,          G_LIGHT },
    [CHAOS_FOG]                 = { F_TIMED,          G_LIGHT },
    [CHAOS_FISHEYE]             = { F_TIMED,          G_FOV },
    [CHAOS_TUNNEL_VISION]       = { F_TIMED,          G_FOV },
    [CHAOS_UPSIDE_DOWN]         = { F_TIMED,          G_ROLL },
    [CHAOS_DRUNK_CAMERA]        = { F_TIMED,          G_ROLL },
    [CHAOS_NO_HUD]              = { F_TIMED,          G_NONE },
    [CHAOS_HEY_LISTEN]          = { F_TIMED,          G_NONE },
    [CHAOS_LOW_HEALTH_ALARM]    = { F_TIMED,          G_NONE },
    [CHAOS_OVERDRIVE]           = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_ICE_TRAP]            = { 0,                G_NONE },
    [CHAOS_SHOCK]               = { 0,                G_NONE },
    [CHAOS_FIRE]                = { 0,                G_NONE },
    [CHAOS_KNOCKBACK]           = { 0,                G_NONE },
    [CHAOS_ANTI_MAGIC]          = { 0,                G_NONE },
    [CHAOS_BOMB_RAIN]           = { F_SAFE,           G_NONE },
    [CHAOS_AMBUSH]              = { F_SAFE,           G_NONE },
    [CHAOS_RUPEE_RAIN]          = { F_SAFE,           G_NONE },
    [CHAOS_RUPEE_TAX]           = { F_SAFE,           G_NONE },
    [CHAOS_FULL_HEAL]           = { F_SAFE,           G_NONE },
    [CHAOS_OUCH]                = { F_SAFE,           G_NONE },
    [CHAOS_DOUBLE_TROUBLE]      = { F_META,           G_NONE },
    [CHAOS_NO_A]                = { F_TIMED,          G_NONE },
    [CHAOS_NO_SHIELD]           = { F_TIMED,          G_NONE },
    [CHAOS_NO_ITEMS]            = { F_TIMED,          G_NONE },
    [CHAOS_AB_SWAP]             = { F_TIMED,          G_BUTTONS },
    [CHAOS_BUTTON_SHUFFLE]      = { F_TIMED,          G_BUTTONS },
    [CHAOS_INPUT_LAG]           = { F_TIMED,          G_NONE },
    [CHAOS_STICKY_STICK]        = { F_TIMED,          G_NONE },
    [CHAOS_SNAIL_PACE]          = { F_TIMED,          G_NONE },
    [CHAOS_TANK_CONTROLS]       = { F_TIMED,          G_STICK },
    [CHAOS_FORCED_Z]            = { F_TIMED,          G_NONE },
    [CHAOS_ROLL_ADDICT]         = { F_TIMED,          G_NONE },
    [CHAOS_C_CAROUSEL]          = { F_TIMED,          G_CITEMS },
    [CHAOS_SUPER_SPEED]         = { F_TIMED,          G_SPEED },
    [CHAOS_SLOW_MOTION]         = { F_TIMED,          G_SPEED },
    [CHAOS_ICE_FLOORS]          = { F_TIMED,          G_NONE },
    [CHAOS_SUPER_JUMP]          = { F_TIMED,          G_NONE },
    [CHAOS_POGO]                = { F_TIMED,          G_NONE },
    [CHAOS_FLOOR_IS_LAVA]       = { F_TIMED,          G_NONE },
    [CHAOS_CONVEYOR]            = { F_TIMED,          G_NONE },
    [CHAOS_WHIRLPOOL]           = { F_TIMED,          G_NONE },
    [CHAOS_ENEMY_MAGNET]        = { F_TIMED,          G_NONE },
    [CHAOS_REPULSOR]            = { F_TIMED,          G_NONE },
    [CHAOS_REWIND]              = { F_SAFE,           G_NONE },
    [CHAOS_RANDOM_BONKS]        = { F_TIMED,          G_NONE },
    [CHAOS_FEATHERWEIGHT]       = { F_TIMED,          G_KNOCK },
    [CHAOS_SPIN_CYCLE]          = { F_TIMED,          G_NONE },
    [CHAOS_INVISIBLE_LINK]      = { F_TIMED,          G_NONE },
    [CHAOS_BIG_HEAD]            = { F_TIMED,          G_NONE },
    [CHAOS_STRETCHED_LINK]      = { F_TIMED,          G_SIZE },
    [CHAOS_HEADSTAND]           = { F_TIMED,          G_POSE },
    [CHAOS_MOONWALK]            = { F_TIMED,          G_POSE },
    [CHAOS_RAINBOW_TUNIC]       = { F_TIMED,          G_NONE },
    [CHAOS_SHADOW_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_JELLY_LINK]          = { F_TIMED,          G_NONE },
    [CHAOS_BARREL_ROLL]         = { F_TIMED,          G_ROLL },
    [CHAOS_DUTCH_ANGLE]         = { F_TIMED,          G_ROLL },
    [CHAOS_CAMERA_SHAKE]        = { F_TIMED,          G_QUAKE },
    [CHAOS_EARTHQUAKE]          = { F_TIMED,          G_QUAKE },
    [CHAOS_WOBBLE_VISION]       = { F_TIMED,          G_FOV },
    [CHAOS_BIRDS_EYE]           = { F_TIMED,          G_CAMERA },
    [CHAOS_FAR_CAMERA]          = { F_TIMED,          G_CAMERA },
    [CHAOS_ORBIT_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_LAGGY_CAMERA]        = { F_TIMED,          G_CAMERA },
    [CHAOS_LETTERBOX]           = { F_TIMED,          G_NONE },
    [CHAOS_FLASHBANG]           = { F_TIMED,          G_NONE },
    [CHAOS_BLINK]               = { F_TIMED,          G_NONE },
    [CHAOS_NIGHT_VISION]        = { F_TIMED,          G_MONO },
    [CHAOS_SEPIA]               = { F_TIMED,          G_MONO },
    [CHAOS_BLOOD_MOON]          = { F_TIMED,          G_LIGHT },
    [CHAOS_NAVI_TIPS]           = { F_TIMED,          G_NONE },
    [CHAOS_BLACK_AND_WHITE]     = { F_TIMED,          G_MONO },
    [CHAOS_HEART_DRAIN]         = { F_TIMED,          G_HEALTH },
    [CHAOS_REGENERATION]        = { F_TIMED,          G_HEALTH },
    [CHAOS_DOUBLE_DAMAGE]       = { F_TIMED,          G_DAMAGE },
    [CHAOS_ONE_HEART]           = { F_TIMED,          G_NONE },
    [CHAOS_MAGIC_DRAIN]         = { F_TIMED,          G_NONE },
    [CHAOS_RUPEE_DRAIN]         = { F_TIMED,          G_NONE },
    [CHAOS_JACKPOT]             = { F_SAFE,           G_NONE },
    [CHAOS_HEART_RAIN]          = { F_SAFE,           G_NONE },
    [CHAOS_FREE_FAIRY]          = { F_SAFE,           G_NONE },
    [CHAOS_AMMO_SPILL]          = { 0,                G_NONE },
    [CHAOS_BOMBCHU_PANIC]       = { F_SAFE,           G_NONE },
    [CHAOS_NO_SWORD]            = { F_TIMED,          G_NONE },
    [CHAOS_ITEM_ROULETTE]       = { F_TIMED,          G_CITEMS },
    [CHAOS_DEKU_FLASH]          = { 0,                G_NONE },
    [CHAOS_CUCCO_STORM]         = { F_SAFE,           G_NONE },
    [CHAOS_ARWING]              = { F_SAFE,           G_NONE },
    [CHAOS_GIANT_ENEMIES]       = { F_TIMED,          G_ENEMY_SIZE },
    [CHAOS_TINY_ENEMIES]        = { F_TIMED,          G_ENEMY_SIZE },
    [CHAOS_IRON_ENEMIES]        = { F_TIMED,          G_IRON },
    [CHAOS_ENEMY_HEAL]          = { 0,                G_NONE },
    [CHAOS_FREEZE_TAG]          = { F_TIMED,          G_NONE },
    [CHAOS_LIKE_LIKE]           = { F_SAFE,           G_NONE },
    [CHAOS_REDEAD]              = { F_SAFE,           G_NONE },
    [CHAOS_STALCHILD]           = { F_SAFE,           G_NONE },
    [CHAOS_FAST_CLOCK]          = { F_TIMED,          G_CLOCK },
    [CHAOS_FROZEN_CLOCK]        = { F_TIMED,          G_CLOCK },
    [CHAOS_DAY_NIGHT_FLIP]      = { 0,                G_NONE },
    [CHAOS_MOON_TREMORS]        = { F_TIMED,          G_QUAKE },
    [CHAOS_TIME_SKIP]           = { 0,                G_NONE },
    [CHAOS_FAKE_CRASH]          = { F_TIMED,          G_FAKE },
    [CHAOS_FAKE_GAME_OVER]      = { F_TIMED,          G_FAKE },
    [CHAOS_RUDE_NAVI]           = { 0,                G_NONE },
    [CHAOS_TRIPLE_TROUBLE]      = { F_META,           G_NONE },
    [CHAOS_SLOWDOWN]            = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_INSTANT_CHAOS]       = { F_META,           G_NONE },
    [CHAOS_ENCORE]              = { F_META,           G_NONE },
    [CHAOS_EXTEND]              = { F_META,           G_NONE },
    [CHAOS_CLEAN_SLATE]         = { F_META,           G_NONE },
    [CHAOS_HIDDEN_CHAOS]        = { F_TIMED | F_META, G_NONE },
    [CHAOS_REROLL]              = { F_META,           G_NONE },
    [CHAOS_SUDDEN_DEATH]        = { F_TIMED | F_META, G_NONE },
    [CHAOS_PACIFIST]            = { F_TIMED,          G_IRON },
    [CHAOS_EXPLOSIVE_COMBAT]    = { F_TIMED,          G_NONE },
    [CHAOS_EXPLOSIVE_ARROWS]    = { F_TIMED,          G_NONE },
    [CHAOS_FLAMETHROWER]        = { F_TIMED,          G_NONE },
    [CHAOS_RAPID_FIRE]          = { F_TIMED,          G_AMMO },
    [CHAOS_ONE_BULLET]          = { F_TIMED,          G_AMMO },
    [CHAOS_AUTO_AIM]            = { F_TIMED,          G_NONE },
    [CHAOS_AIMBOT_ENEMIES]      = { F_TIMED,          G_NONE },
    [CHAOS_ITCHY_TRIGGER]       = { F_TIMED,          G_NONE },
    [CHAOS_HEAVY_RECOIL]        = { F_TIMED,          G_NONE },
    [CHAOS_ONE_HIT_KO]          = { F_TIMED,          G_DAMAGE },
    [CHAOS_USE_THE_FORCE]       = { F_TIMED,          G_NONE },
    [CHAOS_IGNITE]              = { F_SAFE,           G_NONE },
    [CHAOS_SMART_BOMB]          = { F_SAFE,           G_NONE },
    [CHAOS_EXPLOSIVE_KILLS]     = { F_TIMED,          G_NONE },
    [CHAOS_RAGDOLL]             = { F_TIMED,          G_NONE },
    [CHAOS_CUCCO_CANNON]        = { F_TIMED,          G_NONE },
    [CHAOS_RAINBOW_SWORD]       = { F_TIMED,          G_NONE },
    [CHAOS_MIDAS_TOUCH]         = { F_TIMED,          G_NONE },
    [CHAOS_STUCK_DIRECTION]     = { F_TIMED,          G_NONE },
    [CHAOS_LAUNCH]              = { F_SAFE,           G_NONE },
    [CHAOS_U_TURN]              = { F_SAFE,           G_NONE },
    [CHAOS_AUTOPILOT]           = { F_TIMED,          G_STICK },
    [CHAOS_AFK]                 = { F_TIMED,          G_FAKE },
    [CHAOS_SO_TIRED]            = { F_TIMED,          G_NONE },
    [CHAOS_UNTIED_SHOES]        = { F_TIMED,          G_NONE },
    [CHAOS_CRUISE_CONTROL]      = { F_TIMED,          G_NONE },
    [CHAOS_KICKFLIP]            = { F_TIMED,          G_NONE },
    [CHAOS_SENSITIVE_TOUCH]     = { F_TIMED,          G_KNOCK },
    [CHAOS_TELEPORTER]          = { F_TIMED,          G_NONE },
    [CHAOS_LAG]                 = { F_TIMED,          G_NONE },
    [CHAOS_HYPER_LINK]          = { F_TIMED,          G_SPEED },
    [CHAOS_RANDOM_GRAVITY]      = { F_TIMED,          G_GRAVITY },
    [CHAOS_SMOKE_TRAIL]         = { F_TIMED,          G_NONE },
    [CHAOS_BLACK_HOLE]          = { F_TIMED,          G_NONE },
    [CHAOS_SKYFALL]             = { F_SAFE,           G_NONE },
    [CHAOS_NO_OCARINA]          = { F_TIMED,          G_NONE },
    [CHAOS_NO_MASKS]            = { F_TIMED,          G_NONE },
    [CHAOS_GHOST_TOWN]          = { F_TIMED,          G_NPC },
    [CHAOS_RIOT]                = { F_TIMED,          G_NONE },
    [CHAOS_SCAREDY_CATS]        = { F_TIMED,          G_NONE },
    [CHAOS_STOP_AND_STARE]      = { F_TIMED,          G_NONE },
    [CHAOS_WANTED]              = { F_TIMED,          G_NONE },
    [CHAOS_SPINNING_ENEMIES]    = { F_TIMED,          G_NONE },
    [CHAOS_JUMP_JUMP]           = { F_TIMED,          G_NONE },
    [CHAOS_SLIDY_ENEMIES]       = { F_TIMED,          G_NONE },
    [CHAOS_INVISIBLE_ENEMIES]   = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_PROP_HUNT]           = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_DOGGO]               = { F_TIMED,          G_NONE },
    [CHAOS_DANCE_TROUPE]        = { F_TIMED,          G_NONE },
    [CHAOS_FAMOUS]              = { F_TIMED,          G_NPC },
    [CHAOS_FISH_RAIN]           = { F_SAFE,           G_NONE },
    [CHAOS_STORMY_WEATHER]      = { F_TIMED,          G_LIGHT },
    [CHAOS_AIRSTRIKE]           = { F_SAFE,           G_NONE },
    [CHAOS_FIREWORKS]           = { F_TIMED,          G_NONE },
    [CHAOS_BEES]                = { F_SAFE,           G_NONE },
    [CHAOS_SNOW]                = { F_TIMED,          G_LIGHT },
    [CHAOS_JUMPY_POTS]          = { F_TIMED,          G_POTS },
    [CHAOS_FLYING_POTS]         = { F_TIMED,          G_POTS },
    [CHAOS_SIMON_SAYS]          = { F_TIMED,          G_NONE },
    [CHAOS_HEAT_VISION]         = { F_TIMED,          G_LIGHT },
    [CHAOS_LOW_RENDER]          = { F_TIMED,          G_LIGHT },
    [CHAOS_FULLBRIGHT]          = { F_TIMED,          G_LIGHT },
    [CHAOS_NO_SKY]              = { F_TIMED,          G_NONE },
    [CHAOS_SHATTERED_SCREEN]    = { F_TIMED,          G_NONE },
    [CHAOS_TV_STATIC]           = { F_TIMED,          G_NONE },
    [CHAOS_PORTRAIT_MODE]       = { F_TIMED,          G_NONE },
    [CHAOS_AUTO_ROTATE]         = { F_TIMED,          G_ROLL },
    [CHAOS_BINOCULARS]          = { F_TIMED,          G_FOV },
    [CHAOS_LOCK_CAMERA]         = { F_TIMED,          G_CAMERA },
    [CHAOS_NO_MINIMAP]          = { F_TIMED,          G_NONE },
    [CHAOS_NEED_GLASSES]        = { F_TIMED,          G_NONE },
    [CHAOS_DVD_SCREENSAVER]     = { F_TIMED | F_META, G_NONE },
    [CHAOS_ROLL_CREDITS]        = { F_TIMED,          G_NONE },
    [CHAOS_BULLET_TIME]         = { F_TIMED,          G_SPEED },
    [CHAOS_FAKE_TELEPORT]       = { F_TIMED,          G_FAKE },
    [CHAOS_PAUSE]               = { F_SAFE,           G_NONE },
    [CHAOS_NO_CHAOS]            = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_HALF_DURATION]       = { F_TIMED | F_META, G_DURATION },
    [CHAOS_DOUBLE_DURATION]     = { F_TIMED | F_META, G_DURATION },
    [CHAOS_DOOMSDAY]            = { F_TIMED,          G_LIGHT },
    [CHAOS_RE_INVOKE]           = { F_META,           G_NONE },    /* The third list (packs Fun...) */
    [CHAOS_T_POSE]              = { F_TIMED,          G_BODY },
    [CHAOS_TINY_LEGS]           = { F_TIMED,          G_NONE },
    [CHAOS_NOODLE_ARMS]         = { F_TIMED,          G_NONE },
    [CHAOS_BOBBLEHEAD]          = { F_TIMED,          G_HEAD },
    [CHAOS_OWL_HEAD]            = { F_TIMED,          G_HEAD },
    [CHAOS_LONG_NECK]           = { F_TIMED,          G_HEAD },
    [CHAOS_PANCAKE_LANDING]     = { F_TIMED,          G_NONE },
    [CHAOS_BALLOON_LINK]        = { F_TIMED,          G_GRAVITY },
    [CHAOS_HICCUPS]             = { F_TIMED,          G_NONE },
    [CHAOS_SNEEZES]             = { F_TIMED,          G_NONE },
    [CHAOS_DIZZY_ROLLS]         = { F_TIMED,          G_NONE },
    [CHAOS_DRAMA_QUEEN]         = { F_TIMED,          G_NONE },
    [CHAOS_VICTORY_POSE]        = { F_TIMED,          G_BODY },
    [CHAOS_BREAKDANCE]          = { F_TIMED,          G_POSE },
    [CHAOS_GLITCHY_LINK]        = { F_TIMED,          G_BODY },
    [CHAOS_CARTOON_LEDGE]       = { F_TIMED,          G_NONE },
    [CHAOS_PARTY_HATS]          = { F_TIMED,          G_NONE },
    [CHAOS_GOOGLY_EYES]         = { F_TIMED,          G_NONE },
    [CHAOS_MUSTACHE_DAY]        = { F_TIMED,          G_NONE },
    [CHAOS_UPSIDE_DOWN_WORLD]   = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_MOONWALKING_ENEMIES] = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_FLAT_ENEMIES]        = { F_TIMED,          G_ENEMY_SCALE },
    [CHAOS_NOODLE_ENEMIES]      = { F_TIMED,          G_ENEMY_SCALE },
    [CHAOS_JELLY_ENEMIES]       = { F_TIMED,          G_ENEMY_SCALE },
    [CHAOS_HOME_RUN]            = { F_TIMED,          G_NONE },
    [CHAOS_PANCAKE_ENEMIES]     = { F_TIMED,          G_NONE },
    [CHAOS_HUGE_NAVI]           = { F_TIMED,          G_NONE },
    [CHAOS_CLINGY_FAIRY]        = { F_TIMED,          G_NONE },
    [CHAOS_KAMIKAZE]            = { F_TIMED,          G_NONE },
    [CHAOS_TINY_SWORD]          = { F_TIMED,          G_SWORD },
    [CHAOS_GIANT_SWORD]         = { F_TIMED,          G_SWORD },
    [CHAOS_SWORD_BEAM]          = { F_TIMED,          G_NONE },
    [CHAOS_BALLOON_BOMBS]       = { F_TIMED,          G_BOMBS },
    [CHAOS_BOUNCY_BOMBS]        = { F_TIMED,          G_BOMBS },
    [CHAOS_GIANT_BOMBS]         = { F_TIMED,          G_NONE },
    [CHAOS_TICKING_HEAD]        = { F_TIMED,          G_NONE },
    [CHAOS_OCARINA_SOLO]        = { F_TIMED,          G_NONE },
    [CHAOS_RUPEE_SPLASH]        = { F_TIMED,          G_NONE },
    [CHAOS_SHY_ITEMS]           = { F_TIMED,          G_NONE },
    [CHAOS_CONFETTI_SWORD]      = { F_TIMED,          G_NONE },
    [CHAOS_PARTY_POPPERS]       = { F_TIMED,          G_NONE },
    [CHAOS_EXPLOSIVE_LANDING]   = { F_TIMED,          G_NONE },
    [CHAOS_ROCKET_JUMP]         = { F_TIMED,          G_NONE },
    [CHAOS_EXPLODING_RUPEES]    = { F_TIMED,          G_NONE },
    [CHAOS_ACHIEVEMENTS]        = { F_TIMED,          G_NONE },
    [CHAOS_COMMENTATOR]         = { F_TIMED,          G_NONE },
    [CHAOS_DAMAGE_NUMBERS]      = { F_TIMED,          G_NONE },
    [CHAOS_POPUP_ADS]           = { F_TIMED,          G_NONE },
    [CHAOS_FAKE_CHAT]           = { F_TIMED,          G_NONE },
    [CHAOS_MEME_TEXT]           = { F_TIMED,          G_NONE },
    [CHAOS_CENSORED]            = { F_TIMED,          G_NONE },
    [CHAOS_RATE_ROOM]           = { F_TIMED,          G_NONE },
    [CHAOS_TRANSLATION_ERROR]   = { F_TIMED,          G_TEXT },
    [CHAOS_SLOW_TALKER]         = { F_TIMED,          G_NONE },
    [CHAOS_WINGDINGS]           = { F_TIMED,          G_TEXT },
    [CHAOS_LOADING_SCREEN]      = { F_TIMED,          G_FAKE },
    [CHAOS_BUFFERING]           = { F_TIMED,          G_FAKE },
    [CHAOS_EMOJI]               = { F_TIMED,          G_NONE },
    [CHAOS_CAPTCHA]             = { F_TIMED,          G_GAME },
    [CHAOS_SLOT_MACHINE]        = { F_TIMED,          G_GAME },
    [CHAOS_COIN_FLIP]           = { F_TIMED,          G_GAME },
    [CHAOS_ARE_YOU_SURE]        = { F_TIMED,          G_GAME },
    [CHAOS_PINBALL]             = { F_TIMED,          G_NONE },
    [CHAOS_TRAMPOLINE_WALLS]    = { F_TIMED,          G_NONE },
    [CHAOS_HELICOPTER]          = { F_TIMED,          G_NONE },
    [CHAOS_JETPACK]             = { F_TIMED,          G_NONE },
    [CHAOS_TORNADO]             = { F_TIMED,          G_NONE },
    [CHAOS_BUBBLE_LINK]         = { F_TIMED,          G_GRAVITY },
    [CHAOS_RUBBER_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_KILL_CAM]            = { F_TIMED,          G_NONE },
    [CHAOS_HIT_STOP]            = { F_TIMED,          G_NONE },
    [CHAOS_DRAMATIC_ZOOM]       = { F_TIMED,          G_CAMERA },
    [CHAOS_SPEED_LINES]         = { F_TIMED,          G_NONE },
    [CHAOS_CONFETTI_RAIN]       = { F_TIMED,          G_NONE },
    [CHAOS_BUBBLES]             = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_FOOTSTEPS]     = { F_TIMED,          G_NONE },
    [CHAOS_SLIP_N_SLIDE]        = { F_TIMED,          G_NONE },
    /* The fourth list (packs Plus...) */
    [CHAOS_FIRE_TRAIL]          = { F_TIMED,          G_NONE },
    [CHAOS_FROST_TOUCH]         = { F_TIMED,          G_NONE },
    [CHAOS_DINS_HICCUPS]        = { F_TIMED,          G_NONE },
    [CHAOS_LENS_LOCK]           = { F_TIMED,          G_NONE },
    [CHAOS_HOOKSHOT_YANK]       = { F_TIMED,          G_NONE },
    [CHAOS_MEGATON_STEPS]       = { F_TIMED,          G_NONE },
    [CHAOS_SPIN_TO_WIN]         = { F_TIMED,          G_SWING },
    [CHAOS_JUMP_ATTACK_ONLY]    = { F_TIMED,          G_SWING },
    [CHAOS_LEAKY_BOMB_BAG]      = { F_TIMED,          G_NONE },
    [CHAOS_ARROW_RAIN]          = { F_TIMED,          G_NONE },
    [CHAOS_OWL_ADVICE]          = { F_SAFE,           G_NONE },
    [CHAOS_STATUE_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_STORM_CLOUD]         = { F_TIMED,          G_NONE },
    [CHAOS_HEAT_WAVE]           = { F_TIMED,          G_NONE },
    [CHAOS_QUICKSAND]           = { F_TIMED,          G_NONE },
    [CHAOS_NORTHERN_LIGHTS]     = { F_TIMED,          G_LIGHT },
    [CHAOS_ECLIPSE]             = { F_TIMED,          G_LIGHT },
    [CHAOS_REWIND_HOUR]         = { 0,                G_NONE },
    [CHAOS_HAUNTED_ROOM]        = { F_TIMED,          G_LIGHT },
    [CHAOS_HAILSTORM]           = { F_TIMED,          G_NONE },
    [CHAOS_METEOR_SHOWER]       = { F_TIMED,          G_NONE },
    [CHAOS_SNEAKY_BOMB]         = { 0,                G_NONE },
    [CHAOS_FALLING_CRATE]       = { 0,                G_NONE },
    [CHAOS_SHADOW_HAND]         = { F_TIMED,          G_NONE },
    [CHAOS_YOU_DIED]            = { F_TIMED,          G_NONE },
    [CHAOS_STAMINA_BAR]         = { F_TIMED,          G_NONE },
    [CHAOS_DODGE_MASTER]        = { F_TIMED,          G_DAMAGE },
    [CHAOS_GLASS_ANKLES]        = { F_TIMED,          G_NONE },
    [CHAOS_JUMP_BUTTON]         = { F_TIMED,          G_NONE },
    [CHAOS_GOOMBA_STOMP]        = { F_TIMED,          G_NONE },
    [CHAOS_STAR_POWER]          = { F_TIMED,          G_NONE },
    [CHAOS_LIGHTNING_BOLT]      = { F_TIMED,          G_ENEMY_SIZE },
    [CHAOS_STORM_CIRCLE]        = { F_TIMED,          G_NONE },
    [CHAOS_HUNGER]              = { F_TIMED,          G_NONE },
    [CHAOS_NOTHING_PERSONAL]    = { F_TIMED,          G_NONE },
    [CHAOS_SWAP_PLACES]         = { F_TIMED,          G_NONE },
    [CHAOS_STOP_MOTION]         = { F_TIMED,          G_NONE },
    [CHAOS_GRID_WALK]           = { F_TIMED,          G_STICK },
    [CHAOS_ORBIT]               = { F_TIMED,          G_STICK },
    [CHAOS_ROLLING_STONE]       = { F_TIMED,          G_NONE },
    [CHAOS_LUNGE]               = { F_TIMED,          G_NONE },
    [CHAOS_BELLY_FLOP]          = { F_TIMED,          G_NONE },
    [CHAOS_SLIPPERY_GRIP]       = { F_TIMED,          G_NONE },
    [CHAOS_STICKY_WALLS]        = { F_TIMED,          G_NONE },
    [CHAOS_HUMAN_CANNONBALL]    = { F_TIMED,          G_NONE },
    [CHAOS_GLUED_FEET]          = { F_TIMED,          G_NONE },
    [CHAOS_HEALTH_BARS]         = { F_TIMED,          G_NONE },
    [CHAOS_ELITE_ENEMY]         = { F_TIMED,          G_NONE },
    [CHAOS_BOO_RULES]           = { F_TIMED,          G_NONE },
    [CHAOS_SHRINKING_ENEMIES]   = { F_TIMED,          G_ENEMY_SIZE },
    [CHAOS_GROWING_ENEMIES]     = { F_TIMED,          G_ENEMY_SIZE },
    [CHAOS_ENEMY_PINATA]        = { F_TIMED,          G_NONE },
    [CHAOS_ENEMY_SWAP]          = { F_TIMED,          G_NONE },
    [CHAOS_EXPLODING_POTS]      = { F_TIMED,          G_NONE },
    [CHAOS_GRASS_BOMBS]         = { F_TIMED,          G_NONE },
    [CHAOS_LIVING_BUSHES]       = { F_TIMED,          G_NONE },
    [CHAOS_DROP_IN]             = { 0,                G_NONE },
    [CHAOS_RESPECTFUL_ENEMIES]  = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_CLUMSY_ENEMIES]      = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_CRT_SCANLINES]       = { F_TIMED,          G_NONE },
    [CHAOS_SILENT_FILM]         = { F_TIMED,          G_MONO },
    [CHAOS_ENEMY_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_SURVIVAL_HORROR]     = { F_TIMED,          G_CAMERA },
    [CHAOS_SELFIE_CAM]          = { F_TIMED,          G_CAMERA },
    [CHAOS_ANKLE_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_SIDE_SCROLLER]       = { F_TIMED,          G_CAMERA },
    [CHAOS_DOLLY_ZOOM]          = { F_TIMED,          G_FOV },
    [CHAOS_MOUSE_CURSOR]        = { F_TIMED,          G_NONE },
    [CHAOS_INK_SPLATS]          = { F_TIMED,          G_NONE },
    [CHAOS_RAINDROPS]           = { F_TIMED,          G_NONE },
    [CHAOS_DEAL_WITH_IT]        = { F_TIMED,          G_NONE },
    [CHAOS_BUTTON_MASH]         = { F_TIMED,          G_GAME },
    [CHAOS_RED_LIGHT]           = { F_TIMED,          G_NONE },
    [CHAOS_SEARCHLIGHT]         = { F_TIMED,          G_NONE },
    [CHAOS_BALANCE_BEAM]        = { F_TIMED,          G_GAME },
    [CHAOS_QUICK_DRAW]          = { F_TIMED,          G_GAME },
    [CHAOS_BOMB_DEFUSE]         = { F_TIMED,          G_GAME },
    [CHAOS_STARING_CONTEST]     = { F_TIMED,          G_GAME },
    [CHAOS_THICK_SKIN]          = { F_TIMED,          G_DAMAGE },
    [CHAOS_GOLDEN_HOUR]         = { F_TIMED,          G_NONE },
    [CHAOS_AMMO_CRATE]          = { F_SAFE,           G_NONE },
    [CHAOS_MAGIC_REFILL]        = { F_SAFE,           G_NONE },
    [CHAOS_SHARP_SWORD]         = { F_TIMED,          G_NONE },
    [CHAOS_FREE_SHOPPING]       = { F_TIMED,          G_NONE },
    [CHAOS_BODYGUARD_FAIRY]     = { F_TIMED,          G_NONE },
    [CHAOS_TO_BE_CONTINUED]     = { F_TIMED,          G_NONE },
    [CHAOS_MUCH_WOW]            = { F_TIMED,          G_NONE },
    [CHAOS_EMERGENCY_MEETING]   = { 0,                G_NONE },
    [CHAOS_WIDE_LINK]           = { F_TIMED,          G_SIZE },
    [CHAOS_STONKS]              = { F_TIMED,          G_NONE },
    [CHAOS_THATS_ILLEGAL]       = { F_TIMED,          G_NONE },
    [CHAOS_POWER_LEVEL]         = { F_TIMED,          G_NONE },
    [CHAOS_DIRECTED_BY]         = { 0,                G_NONE },
    [CHAOS_DEEP_FRIED]          = { F_TIMED,          G_LIGHT },
    [CHAOS_TOUCH_GRASS]         = { F_TIMED,          G_HEALTH },
    [CHAOS_UNSKIPPABLE]         = { 0,                G_NONE },
    [CHAOS_BLUE_SHELL]          = { 0,                G_NONE },
    [CHAOS_BANANA_PEELS]        = { F_TIMED,          G_NONE },
    [CHAOS_BULLET_BILL]         = { F_TIMED,          G_NONE },
    [CHAOS_KATAMARI]            = { F_TIMED,          G_NONE },
    [CHAOS_FINISH_HIM]          = { F_TIMED,          G_NONE },
    [CHAOS_SMASH_PERCENT]       = { F_TIMED,          G_DAMAGE },
    [CHAOS_SPIN_DASH]           = { F_TIMED,          G_NONE },
    [CHAOS_CARDBOARD_BOX]       = { F_TIMED,          G_NONE },
    [CHAOS_WILD_ENCOUNTER]      = { F_TIMED,          G_NONE },
    [CHAOS_INVASION]            = { F_TIMED,          G_NONE },
    [CHAOS_HONK]                = { F_TIMED,          G_CITEMS },
    [CHAOS_HEARTBEAT]           = { F_TIMED,          G_FOV },
    [CHAOS_COMIC_BOOK]          = { F_TIMED,          G_NONE },
    [CHAOS_DIGITAL_RAIN]        = { F_TIMED,          G_NONE },
    [CHAOS_CAMCORDER]           = { F_TIMED,          G_NONE },
    [CHAOS_SHRINKING_SCREEN]    = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_HUD]           = { F_TIMED,          G_NONE },
    [CHAOS_SPEEDING_TICKET]     = { F_TIMED,          G_NONE },
    [CHAOS_COMMERCIAL_BREAK]    = { 0,                G_NONE },
    [CHAOS_MOTION_BLUR]         = { F_TIMED,          G_NONE },
    [CHAOS_OVER_THE_SHOULDER]   = { F_TIMED,          G_CAMERA },
    [CHAOS_JUMP_CUTS]           = { F_TIMED,          G_CAMERA },
    [CHAOS_FLASHLIGHT]          = { F_TIMED,          G_NONE },
    [CHAOS_NEWS_TICKER]         = { F_TIMED,          G_NONE },
    [CHAOS_GAME_BOY]            = { F_TIMED,          G_MONO },
    [CHAOS_DOUBLE_JUMP]         = { F_TIMED,          G_NONE },
    [CHAOS_BLJ]                 = { F_TIMED,          G_NONE },
    [CHAOS_MOMENTUM]            = { F_TIMED,          G_SPEED },
    [CHAOS_WIDE_TURNS]          = { F_TIMED,          G_STICK },
    [CHAOS_CRAB_WALK]           = { F_TIMED,          G_STICK },
    [CHAOS_SIDEHOPS]            = { F_TIMED,          G_STICK },
    [CHAOS_HYDRA]               = { F_TIMED,          G_NONE },
    [CHAOS_BULLET_HELL]         = { F_TIMED,          G_NONE },
    [CHAOS_PICKPOCKETS]         = { F_TIMED,          G_NONE },
    [CHAOS_PRICE_SURGE]         = { F_TIMED,          G_NONE },
    [CHAOS_PANIC_MODE]          = { F_TIMED,          G_NPC },
    [CHAOS_TRASH_TALK]          = { F_TIMED,          G_NONE },
    [CHAOS_TINY_ARMY]           = { 0,                G_NONE },
    [CHAOS_FLOATING_ENEMIES]    = { F_TIMED,          G_NONE },
    [CHAOS_MAGNETIC_ENEMIES]    = { F_TIMED,          G_NONE },
    [CHAOS_LOVESTRUCK]          = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_NPCS]          = { F_TIMED,          G_NPC },
    [CHAOS_WRONG_LINES]         = { F_TIMED,          G_TEXT },
    [CHAOS_SPREAD_SHOT]         = { F_TIMED,          G_NONE },
    [CHAOS_NEGATIVE_RUPEES]     = { F_TIMED,          G_NONE },
    [CHAOS_SWORD_TOSS]          = { F_TIMED,          G_SWING },
    [CHAOS_BLOOD_MAGIC]         = { F_TIMED,          G_NONE },
    [CHAOS_RUSTY_SWORD]         = { F_TIMED,          G_NONE },
    [CHAOS_BOMBCHU_SWAP]        = { F_TIMED,          G_BOMBS },
    [CHAOS_LONGEST_HOOKSHOT]    = { F_TIMED,          G_NONE },
    [CHAOS_STUCK_MASK]          = { F_TIMED,          G_NONE },
    [CHAOS_HOT_POTATO]          = { F_TIMED,          G_NONE },
    [CHAOS_ELECTRIC_WALLS]      = { F_TIMED,          G_NONE },
    [CHAOS_DONT_STOP]           = { F_TIMED,          G_NONE },
    [CHAOS_BLOODLUST]           = { F_TIMED,          G_NONE },
    [CHAOS_GLASS_CANNON]        = { F_TIMED,          G_DAMAGE },
    [CHAOS_SNIPER_DOT]          = { F_TIMED,          G_NONE },
    [CHAOS_GET_OUT]             = { F_TIMED,          G_NONE },
    [CHAOS_NO_HEALING]          = { F_TIMED,          G_HEALTH },
    [CHAOS_HOLD_IT]             = { F_TIMED,          G_NONE },
    [CHAOS_CURSED_TRAIL]        = { F_TIMED,          G_NONE },
    [CHAOS_MINE_FIELD]          = { F_TIMED,          G_NONE },
    [CHAOS_FORBIDDEN_BUTTON]    = { F_TIMED,          G_NONE },
    [CHAOS_MEDUSA]              = { F_TIMED,          G_NONE },
    [CHAOS_STALKER]             = { F_TIMED,          G_NONE },
    [CHAOS_RUPEE_ARMOR]         = { F_TIMED,          G_DAMAGE },
    [CHAOS_BOMB_PROOF]          = { F_TIMED,          G_DAMAGE },
    [CHAOS_BIG_HEARTS]          = { F_TIMED,          G_HEALTH },
    [CHAOS_THREE_HIT_SHIELD]    = { F_TIMED,          G_DAMAGE },
    [CHAOS_SLOW_ENEMIES]        = { F_TIMED,          G_NONE },
    [CHAOS_UNSHAKABLE]          = { F_TIMED,          G_KNOCK },
    /* The sixth list: memes, borrowed, scenes, the screen (packs Show...) */
    [CHAOS_PRESS_F]             = { F_TIMED,          G_NONE },
    [CHAOS_SUS]                 = { F_TIMED,          G_NONE },
    [CHAOS_HEAD_OUT]            = { F_TIMED,          G_NONE },
    [CHAOS_UNO_REVERSE]         = { F_TIMED,          G_NONE },
    [CHAOS_ONLY_IN_OHIO]        = { F_TIMED,          G_NONE },
    [CHAOS_POV]                 = { F_SAFE,           G_NONE },
    [CHAOS_CLICKBAIT]           = { F_TIMED,          G_NONE },
    [CHAOS_YEET]                = { F_TIMED,          G_NONE },
    [CHAOS_CREEPER]             = { F_TIMED,          G_NONE },
    [CHAOS_TETRIS]              = { F_TIMED,          G_NONE },
    [CHAOS_WEAPON_DURABILITY]   = { F_TIMED,          G_NONE },
    [CHAOS_DOOM_FACE]           = { F_TIMED,          G_NONE },
    [CHAOS_GRUNT_BIRTHDAY]      = { F_TIMED,          G_NONE },
    [CHAOS_HOTLINE]             = { F_TIMED,          G_MONO },
    [CHAOS_KIRBY]               = { F_TIMED,          G_SWING },
    [CHAOS_BATTLE_SCREEN]       = { F_TIMED,          G_NONE },
    [CHAOS_RING_LOSS]           = { F_TIMED,          G_DAMAGE },
    [CHAOS_SMASH_BALL]          = { F_TIMED,          G_NONE },
    [CHAOS_NOOK_LOAN]           = { F_TIMED,          G_NONE },
    [CHAOS_GETTING_OVER_IT]     = { F_TIMED,          G_STICK },
    [CHAOS_QWOP]                = { F_TIMED,          G_STICK },
    [CHAOS_FLASHBACK]           = { F_SAFE,           G_NONE },
    [CHAOS_PLOT_TWIST]          = { 0,                G_NONE },
    [CHAOS_STUDIO_AUDIENCE]     = { F_TIMED,          G_NONE },
    [CHAOS_PREVIOUSLY_ON]       = { F_SAFE,           G_NONE },
    [CHAOS_DRAMATIC_DEATH]      = { F_TIMED,          G_NONE },
    [CHAOS_DREAM_SEQUENCE]      = { F_TIMED,          G_MONO },
    [CHAOS_VILLAIN_MONOLOGUE]   = { F_TIMED,          G_NONE },
    [CHAOS_CLIFFHANGER]         = { F_SAFE,           G_NONE },
    [CHAOS_BEHIND_THE_SCENES]   = { F_TIMED,          G_NONE },
    [CHAOS_OPENING_CREDITS]     = { F_TIMED,          G_NONE },
    [CHAOS_COOL_GUYS]           = { F_TIMED,          G_NONE },
    [CHAOS_PHOTO_FILTERS]       = { F_TIMED,          G_MONO },
    [CHAOS_HELPFUL_ASSISTANT]   = { F_TIMED,          G_NONE },
    [CHAOS_HELMET_CAM]          = { F_TIMED,          G_CAMERA },
    [CHAOS_FILM_NOIR]           = { F_TIMED,          G_MONO },
    [CHAOS_JUMPSCARE]           = { F_TIMED,          G_NONE },
    /* The sixth list: enemies, items, dares, Link's body (packs Brawl...) */
    [CHAOS_GIGACHAD]            = { F_TIMED,          G_MONO },
    [CHAOS_ENEMY_SHIELDS]       = { F_TIMED,          G_NONE },
    [CHAOS_TWINS]               = { F_TIMED,          G_NONE },
    [CHAOS_HUNGRY_ENEMIES]      = { F_TIMED,          G_NONE },
    [CHAOS_SORE_LOSERS]         = { F_TIMED,          G_NONE },
    [CHAOS_HECKLERS]            = { F_TIMED,          G_NONE },
    [CHAOS_BOUNTY_TARGET]       = { F_TIMED,          G_NONE },
    [CHAOS_PACK_TACTICS]        = { F_TIMED,          G_NONE },
    [CHAOS_GRUDGE_HOLDER]       = { F_TIMED,          G_NONE },
    [CHAOS_HEALERS]             = { F_TIMED,          G_NONE },
    [CHAOS_ADAPTIVE_ENEMIES]    = { F_TIMED,          G_NONE },
    [CHAOS_REVENGE]             = { F_TIMED,          G_NONE },
    [CHAOS_HIT_AND_RUN]         = { F_TIMED,          G_NONE },
    [CHAOS_FRONT_ARMOR]         = { F_TIMED,          G_NONE },
    [CHAOS_ELEMENTAL_ENEMIES]   = { F_TIMED,          G_NONE },
    [CHAOS_MEGA_ARROWS]         = { F_TIMED,          G_NONE },
    [CHAOS_STICKY_BOMBS]        = { F_TIMED,          G_NONE },
    [CHAOS_HOMING_BOMBCHUS]     = { F_TIMED,          G_NONE },
    [CHAOS_BOOMERANG_THROWS]    = { F_TIMED,          G_NONE },
    [CHAOS_HEAVY_SWORD]         = { F_TIMED,          G_DAMAGE },
    [CHAOS_MYSTERY_ARROWS]      = { F_TIMED,          G_NONE },
    [CHAOS_ITEM_COOLDOWN]       = { F_TIMED,          G_NONE },
    [CHAOS_LOOT_BOXES]          = { F_TIMED,          G_NONE },
    [CHAOS_PAY_TO_WIN]          = { F_TIMED,          G_NONE },
    [CHAOS_DLC_ITEMS]           = { F_TIMED,          G_NONE },
    [CHAOS_TRIPLE_BOMBS]        = { F_TIMED,          G_NONE },
    [CHAOS_MIRROR_DAMAGE]       = { F_TIMED,          G_NONE },
    [CHAOS_EXPLODING_DOORS]     = { F_TIMED,          G_NONE },
    [CHAOS_LASER_GRID]          = { F_TIMED,          G_NONE },
    [CHAOS_SQUARE_ONE]          = { F_TIMED,          G_NONE },
    [CHAOS_VAMPIRE]             = { F_TIMED,          G_NONE },
    [CHAOS_NO_PAUSE]            = { F_TIMED,          G_NONE },
    [CHAOS_CURSED_BLADE]        = { F_TIMED,          G_NONE },
    [CHAOS_OVERHEAT]            = { F_TIMED,          G_NONE },
    [CHAOS_ANKLE_WEIGHTS]       = { F_TIMED,          G_NONE },
    [CHAOS_MUSCLE_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_PUPPET_STRINGS]      = { F_TIMED,          G_BODY },
    [CHAOS_CUCCO_HEAD]          = { F_TIMED,          G_HEAD },
    [CHAOS_ANIME_RUN]           = { F_TIMED,          G_BODY },
    [CHAOS_SWEATY_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_CLOWN_SHOES]         = { F_TIMED,          G_NONE },
    /* Built later, from the third list (also in Custom_Chaos_Brawl) */
    [CHAOS_TRIVIA_TIME]         = { F_TIMED,          G_NONE },
    [CHAOS_ACCORDION_LINK]      = { F_TIMED,          G_BODY },
    [CHAOS_WRONG_WAY_JOINTS]    = { F_TIMED,          G_BODY },
    [CHAOS_PUDDLE_LINK]         = { F_TIMED,          G_BODY },
    [CHAOS_SNOWBALL_LINK]       = { F_TIMED,          G_NONE },
    [CHAOS_HOT_PANTS]           = { F_TIMED,          G_BODY },
    [CHAOS_STILTS]              = { F_TIMED,          G_SIZE },
    [CHAOS_LONG_NOSE]           = { F_TIMED,          G_HEAD },
    [CHAOS_OVERPACKED]          = { F_TIMED,          G_NONE },
    [CHAOS_PAPER_PLANE]         = { F_TIMED,          G_GRAVITY },
    [CHAOS_SLEEPY_LINK]         = { F_TIMED,          G_NONE },
    [CHAOS_BAD_BEANS]           = { F_TIMED,          G_NONE },
    [CHAOS_SPARE_PARTS]         = { F_TIMED,          G_BODY },
    [CHAOS_TWO_HEADED_LINK]     = { F_TIMED,          G_HEAD },
    [CHAOS_HES_A_PHANTOM]       = { F_TIMED,          G_STEER },
    [CHAOS_OFFICE_CHAIR]        = { F_TIMED,          G_STEER },
    [CHAOS_BUCKET_HEAD]         = { F_TIMED,          G_HEAD },
    [CHAOS_STUCK_IN_A_POT]      = { F_TIMED,          G_BODY },
    [CHAOS_OLD_MAN_LINK]        = { F_TIMED,          G_BODY },
    [CHAOS_BABY_LINK]           = { F_TIMED,          G_BODY },
    [CHAOS_RUBBER_BAND]         = { F_TIMED,          G_NONE },
    [CHAOS_WRECKING_BALL]       = { F_TIMED,          G_NONE },
    [CHAOS_FROG_HOPS]           = { F_TIMED,          G_STEER },
    [CHAOS_GOLF_LINK]           = { F_TIMED,          G_STEER },
    [CHAOS_ROUGH_SEAS]          = { F_TIMED,          G_ROLL },
    [CHAOS_PATCHWORK_FLOOR]     = { F_TIMED,          G_NONE },
    [CHAOS_GRAND_ENTRANCE]      = { F_TIMED,          G_NONE },
    [CHAOS_EPONA_MODE]          = { F_TIMED,          G_STEER },
    [CHAOS_WIND_UP_LINK]        = { F_TIMED,          G_STEER },
    [CHAOS_CAGE_MATCH]          = { F_TIMED,          G_NONE },
    [CHAOS_SLIME_TRAILS]        = { F_TIMED,          G_NONE },
    [CHAOS_EVERYONE_IS_LINK]    = { F_TIMED,          G_ENEMY_DRAW },
    [CHAOS_REINFORCEMENTS]      = { F_TIMED,          G_NONE },
    [CHAOS_TIME_BOMB_ENEMIES]   = { F_TIMED,          G_NONE },
    [CHAOS_VENGEFUL_GHOSTS]     = { F_TIMED,          G_NONE },
    [CHAOS_ROLLING_ENEMIES]     = { F_TIMED,          G_FOES },
    [CHAOS_HONORABLE_DUEL]      = { F_TIMED,          G_FOES },
    [CHAOS_CEILING_CRAWLERS]    = { F_TIMED,          G_FOES },
    [CHAOS_HUG_IT_OUT]          = { F_TIMED,          G_FOES },
    [CHAOS_BURROWERS]           = { F_TIMED,          G_FOES },
    [CHAOS_ON_STRIKE]           = { F_TIMED,          G_FOES },
    [CHAOS_SHAPESHIFTERS]       = { F_TIMED,          G_NONE },
    [CHAOS_BACKWARDS_DAY]       = { F_TIMED,          G_TEXT },
    [CHAOS_HIDE_AND_SEEK]       = { F_TIMED,          G_NPC },
    [CHAOS_WILL_YOU_MARRY_ME]   = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_CUCCO]         = { F_TIMED,          G_NONE },
    [CHAOS_WALK_THE_DOG]        = { F_TIMED,          G_NONE },
    [CHAOS_FLASH_MOB]           = { F_TIMED,          G_FOES },
    [CHAOS_FISH_SLAP]           = { F_TIMED,          G_SWORD },
    [CHAOS_FLAIL]               = { F_TIMED,          G_SWORD },
    [CHAOS_STUCK_SWORD]         = { F_TIMED,          G_SWORD },
    [CHAOS_HEALING_BLADE]       = { F_TIMED,          G_DAMAGE },
    [CHAOS_RIDE_THE_ARROW]      = { F_TIMED,          G_CAMERA },
    [CHAOS_ENDLESS_POTS]        = { F_TIMED,          G_SWING },
    [CHAOS_BOMB_GARDEN]         = { F_TIMED,          G_NONE },
    [CHAOS_TIDAL_WAVE]          = { F_TIMED,          G_NONE },
    [CHAOS_CRUSHING_WALLS]      = { F_TIMED,          G_NONE },
    [CHAOS_RISING_FLOOD]        = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_FOOT]          = { F_TIMED,          G_NONE },
    [CHAOS_FIREFLY_NIGHT]       = { F_TIMED,          G_LIGHT },
    [CHAOS_COBWEBS]             = { F_TIMED,          G_NONE },
    [CHAOS_OVERGROWN]           = { F_TIMED,          G_NONE },
    [CHAOS_POLTERGEIST]         = { F_TIMED,          G_NONE },
    [CHAOS_EYES_EVERYWHERE]     = { F_TIMED,          G_NONE },
    [CHAOS_FAULT_LINE]          = { F_TIMED,          G_NONE },
    [CHAOS_DUST_DEVILS]         = { F_TIMED,          G_NONE },
    [CHAOS_LIGHTNING_ROD]       = { F_TIMED,          G_NONE },
    [CHAOS_ANGRY_SUN]           = { F_TIMED,          G_NONE },
    [CHAOS_SKY_INVADERS]        = { F_TIMED,          G_NONE },
    [CHAOS_CHAINED_TOGETHER]    = { F_TIMED,          G_NONE },
    [CHAOS_BOARD_GAME]          = { F_TIMED,          G_NONE },
    [CHAOS_FLY_SWATTER]         = { F_TIMED,          G_NONE },
    [CHAOS_SHIELD_THROW]        = { F_TIMED,          G_NONE },
    [CHAOS_COFFIN_DANCE]        = { F_TIMED,          G_NONE },
    [CHAOS_SKIBIDI_POTS]        = { F_TIMED,          G_POTS },
    [CHAOS_BONK_JAIL]           = { F_TIMED,          G_NONE },
    [CHAOS_LASER_EYES]          = { F_TIMED,          G_NONE },
    [CHAOS_DOVE_JUMP]           = { F_TIMED,          G_NONE },
    [CHAOS_TROLLEY_PROBLEM]     = { F_SAFE,           G_NONE },
    [CHAOS_BEN]                 = { F_TIMED,          G_NONE },
    [CHAOS_BLANK_WORLD]         = { F_TIMED,          G_NONE },
    [CHAOS_ARROW_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_CLUMSY_CAMERAMAN]    = { F_TIMED,          G_CAMERA },
    [CHAOS_WINDSHIELD]          = { F_TIMED,          G_NONE },
    [CHAOS_FLY_ON_THE_SCREEN]   = { F_TIMED,          G_NONE },
    [CHAOS_FISH_TANK]           = { F_TIMED,          G_NONE },
    [CHAOS_GETTING_CLOSER]      = { F_TIMED,          G_CAMERA },
    [CHAOS_SILHOUETTE]          = { F_TIMED,          G_LIGHT },
    [CHAOS_DOUBLE_VISION]       = { F_TIMED,          G_NONE },
    [CHAOS_YO_YO_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_POISONED]            = { F_TIMED,          G_HEALTH },
    [CHAOS_TOLL_BOOTH]          = { F_TIMED,          G_NONE },
    [CHAOS_DANCE_BATTLE]        = { F_TIMED,          G_GAME },
    [CHAOS_KARMA]               = { F_TIMED,          G_NONE },
    [CHAOS_POP_QUIZ]            = { F_TIMED,          G_GAME },
    [CHAOS_DAMAGE_DICE]         = { F_TIMED,          G_DAMAGE },
    [CHAOS_SPOTLIGHT_HOG]       = { F_TIMED,          G_NONE },
    [CHAOS_RUNNING_OUT_OF_AIR]  = { F_TIMED,          G_NONE },
    [CHAOS_BOMB_JUGGLER]        = { F_TIMED,          G_NONE },
    [CHAOS_FEED_THE_CHAOS]      = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_CHAIN_REACTION]      = { F_TIMED | F_META, G_NONE },
    [CHAOS_BRIBE]               = { F_TIMED | F_META, G_NONE },
    [CHAOS_MOTION_METER]        = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_WHO_KNOWS_HOW_LONG]  = { F_TIMED | F_META, G_DURATION },
    [CHAOS_CHANNEL_SURFING]     = { F_TIMED | F_META, G_NONE },
    [CHAOS_FIGHT_IT_OFF]        = { F_TIMED | F_META, G_NONE },
    /* The eighth list (packs Zany...) */
    [CHAOS_SLINKY_LINK]         = { F_TIMED,          G_BODY },
    [CHAOS_BUBBLEGUM]           = { F_TIMED,          G_NONE },
    [CHAOS_LEAKY_BALLOON]       = { F_TIMED,          G_BODY },
    [CHAOS_TOY_BRICK_LINK]      = { F_TIMED,          G_BODY },
    [CHAOS_SNAIL_SHELL]         = { F_TIMED,          G_BODY },
    [CHAOS_HOT_SAUCE]           = { F_TIMED,          G_NONE },
    [CHAOS_GIANT_HANDS]         = { F_TIMED,          G_BODY },
    [CHAOS_SKELETON_LINK]       = { F_TIMED,          G_BODY },
    [CHAOS_GLASS_LINK]          = { F_TIMED,          G_BODY },
    [CHAOS_BONELESS]            = { F_TIMED,          G_BODY },
    [CHAOS_RUNAWAY_LEGS]        = { F_TIMED,          G_BODY },
    [CHAOS_SUNBURN]             = { F_TIMED,          G_NONE },
    [CHAOS_RUBBER_ARM]          = { F_TIMED,          G_SWORD },
    [CHAOS_GOTTA_GO]            = { F_TIMED,          G_NONE },
    [CHAOS_KITE_LINK]           = { F_TIMED,          G_GRAVITY },
    [CHAOS_BACK_TO_BACK]        = { F_TIMED,          G_STEER },
    [CHAOS_STOP_HITTING_YOURSELF]= { F_TIMED,          G_NONE },
    [CHAOS_BOUNCY_CASTLE]       = { F_TIMED,          G_NONE },
    [CHAOS_FIRECRACKER_SHOES]   = { F_TIMED,          G_NONE },
    [CHAOS_LOG_ROLLING]         = { F_TIMED,          G_STEER },
    [CHAOS_FLYING_CARPET]       = { F_TIMED,          G_STEER },
    [CHAOS_ROPE_SWING]          = { F_TIMED,          G_NONE },
    [CHAOS_SHUFFLEBOARD]        = { F_TIMED,          G_STEER },
    [CHAOS_MIMICS]              = { F_TIMED,          G_NONE },
    [CHAOS_ANGRY_PARENTS]       = { F_TIMED,          G_NONE },
    [CHAOS_FOOD_FIGHT]          = { F_TIMED,          G_NONE },
    [CHAOS_SUBSTITUTION]        = { F_TIMED,          G_NONE },
    [CHAOS_CUCCO_CAVALRY]       = { F_TIMED,          G_NONE },
    [CHAOS_GRABBY_SHADOWS]      = { F_TIMED,          G_NONE },
    [CHAOS_JACK_IN_THE_BOX]     = { F_TIMED,          G_NONE },
    [CHAOS_SUMO_RING]           = { F_TIMED,          G_NONE },
    [CHAOS_CONGA_LINE]          = { F_TIMED,          G_NONE },
    [CHAOS_TAX_COLLECTORS]      = { F_TIMED,          G_DAMAGE },
    [CHAOS_COW_STAMPEDE]        = { F_TIMED,          G_NONE },
    [CHAOS_DOGPILE]             = { F_TIMED,          G_NONE },
    [CHAOS_MIME_ATTACK]         = { F_TIMED,          G_NONE },
    [CHAOS_STRICT_GRANDMA]      = { F_TIMED,          G_NONE },
    [CHAOS_LOUDMOUTH]           = { F_TIMED,          G_NONE },
    [CHAOS_SPECIAL_DELIVERY]    = { F_TIMED,          G_NONE },
    [CHAOS_PUSHY_SALESMAN]      = { F_TIMED,          G_GAME },
    [CHAOS_MISTAKEN_IDENTITY]   = { F_TIMED,          G_NONE },
    [CHAOS_SKUNKED]             = { F_TIMED,          G_NPC },
    [CHAOS_SQUEAKY_HAMMER]      = { F_TIMED,          G_SWORD },
    [CHAOS_OVERGROWN_SWORD]     = { F_TIMED,          G_SWORD },
    [CHAOS_RUBBER_SWORD]        = { F_TIMED,          G_SWORD },
    [CHAOS_PROP_SWORD]          = { F_TIMED,          G_SWORD },
    [CHAOS_FRYING_PAN]          = { F_TIMED,          G_SWORD },
    [CHAOS_PLUNGER]             = { F_TIMED,          G_SWORD },
    [CHAOS_LEAF_BLOWER]         = { F_TIMED,          G_SWORD },
    [CHAOS_BACKFIRE]            = { F_TIMED,          G_NONE },
    [CHAOS_HAUNTED_BACKPACK]    = { F_TIMED,          G_NONE },
    [CHAOS_HEARTS_FOR_AMMO]     = { F_TIMED,          G_AMMO },
    [CHAOS_CAT_TOY]             = { F_TIMED,          G_NONE },
    [CHAOS_CATCH_OF_THE_DAY]    = { F_TIMED,          G_NONE },
    [CHAOS_MAGNIFYING_GLASS]    = { F_TIMED,          G_NONE },
    [CHAOS_DINNER_TABLE]        = { F_TIMED,          G_NONE },
    [CHAOS_GEYSERS]             = { F_TIMED,          G_NONE },
    [CHAOS_VOLCANO]             = { F_TIMED,          G_NONE },
    [CHAOS_SINKHOLES]           = { F_TIMED,          G_NONE },
    [CHAOS_FALLING_UP]          = { F_TIMED,          G_GRAVITY },
    [CHAOS_SWINGING_AXES]       = { F_TIMED,          G_NONE },
    [CHAOS_STEAMROLLER]         = { F_TIMED,          G_NONE },
    [CHAOS_GAS_LEAK]            = { F_TIMED,          G_NONE },
    [CHAOS_LIT_FUSE]            = { F_TIMED,          G_NONE },
    [CHAOS_TURNTABLE]           = { F_TIMED,          G_NONE },
    [CHAOS_LOOSE_PORTALS]       = { F_TIMED,          G_NONE },
    [CHAOS_SOMETHING_IN_THE_FOG]= { F_TIMED,          G_NONE },
    [CHAOS_BALL_PIT]            = { F_TIMED,          G_NONE },
    [CHAOS_ICICLES]             = { F_TIMED,          G_NONE },
    [CHAOS_SLIDING_PUZZLE]      = { F_TIMED,          G_NONE },
    [CHAOS_ECHOLOCATION]        = { F_TIMED,          G_LIGHT },
    [CHAOS_CAT_IN_THE_WAY]      = { F_TIMED,          G_NONE },
    [CHAOS_SWORD_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_WRONG_HERO]          = { F_TIMED,          G_CAMERA },
    [CHAOS_FAIRY_CAM]           = { F_TIMED,          G_CAMERA },
    [CHAOS_MOSAIC]              = { F_TIMED,          G_NONE },
    [CHAOS_HAND_CRANK_LAMP]     = { F_TIMED,          G_LIGHT },
    [CHAOS_THIS_IS_FINE]        = { F_TIMED,          G_STEER },
    [CHAOS_PURPLE_SHAKE]        = { F_SAFE,           G_NONE },
    [CHAOS_FREAK_ACCIDENTS]     = { F_TIMED,          G_NONE },
    [CHAOS_TOAST_CAT]           = { F_TIMED,          G_NONE },
    [CHAOS_GHOST_PEPPER]        = { F_TIMED,          G_GAME },
    [CHAOS_DO_NOT_PRESS]        = { F_TIMED,          G_NONE },
    [CHAOS_TYRANT]              = { F_TIMED,          G_NONE },
    [CHAOS_NIGHT_SHIFT]         = { F_TIMED,          G_LIGHT },
    [CHAOS_POWER_PELLET]        = { F_TIMED,          G_NONE },
    [CHAOS_CROSS_BLAST]         = { F_TIMED,          G_NONE },
    [CHAOS_ANGRY_CUCCOS]        = { F_TIMED,          G_NONE },
    [CHAOS_BONFIRE]             = { F_TIMED,          G_NONE },
    [CHAOS_THWOMPS]             = { F_TIMED,          G_NONE },
    [CHAOS_SANITY_METER]        = { F_TIMED,          G_NONE },
    [CHAOS_TWO_BUTTONS]         = { F_TIMED,          G_GAME },
    [CHAOS_ORDER_IN_THE_COURT]  = { F_TIMED,          G_GAME },
    [CHAOS_WHEEL_OF_MISFORTUNE] = { F_TIMED,          G_GAME },
    [CHAOS_LIBRARY_RULES]       = { F_TIMED,          G_NONE },
    [CHAOS_SOUL_CHAIN]          = { F_TIMED,          G_NONE },
    [CHAOS_CURSED_IDOL]         = { F_TIMED,          G_NONE },
    [CHAOS_PAY_PER_STEP]        = { F_TIMED,          G_NONE },
    [CHAOS_BUTTERFLY_EFFECT]    = { F_TIMED,          G_NONE },
    [CHAOS_HOLD_YOUR_FIRE]      = { F_TIMED,          G_NONE },
    [CHAOS_HOT_SHOWER]          = { F_TIMED,          G_NONE },
    [CHAOS_DAM_BREAK]           = { F_TIMED | F_META, G_NONE },
    [CHAOS_BROKEN_TIMER]        = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_AFTERSHOCKS]         = { F_TIMED | F_META, G_NONE },
    [CHAOS_NEW_ROOM_NEW_RULES]  = { F_TIMED | F_META, G_NONE },
    [CHAOS_BAR_BITES_BACK]      = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_LATE_NOTICE]         = { F_TIMED | F_META, G_NONE },
    [CHAOS_SALT_IN_THE_WOUND]   = { F_TIMED | F_META, G_NONE },
    [CHAOS_NO_REST]             = { F_TIMED | F_META, G_NONE },
    [CHAOS_CHAOS_FORECAST]      = { F_TIMED | F_META, G_NONE },
    [CHAOS_STUCK_ON_REPEAT]     = { F_TIMED | F_META, G_NONE },
    /* The ninth list (packs Loony...) */
    [CHAOS_RUNAWAY_BAR]         = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_KILL_SWITCH]         = { F_TIMED | F_META, G_NONE },
    [CHAOS_ONE_UPPER]           = { F_TIMED | F_META, G_DURATION },
    [CHAOS_MUSICAL_CHAIRS]      = { F_TIMED | F_META, G_NONE },
    [CHAOS_SWING_AND_SWAP]      = { F_TIMED | F_META, G_NONE },
    [CHAOS_RAINING_CHAOS]       = { F_TIMED | F_META, G_NONE },
    [CHAOS_DEADLINE]            = { F_TIMED | F_META, G_NONE },
    [CHAOS_TRIGGER_HAPPY]       = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_NIGHT_OWL]           = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_KICK_HIM_WHEN_DOWN]  = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_CUT_OFF_ONE_HEAD]    = { F_TIMED | F_META, G_NONE },
    [CHAOS_SLEEPER_AGENTS]      = { F_TIMED | F_META, G_NONE },
    [CHAOS_PERFECT_PAIRS]       = { F_TIMED | F_META, G_NONE },
    [CHAOS_CHAOS_GENERATOR]     = { F_TIMED | F_META, G_NONE },
    [CHAOS_SNOWBALL_EFFECT]     = { F_TIMED | F_META, G_NONE },
    [CHAOS_NO_LOITERING]        = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_TRIPWIRES]           = { F_TIMED | F_META, G_NONE },
    [CHAOS_AUTO_RENEWAL]        = { F_TIMED | F_META, G_NONE },
    [CHAOS_SIDE_EFFECTS]        = { F_TIMED | F_META, G_NONE },
    [CHAOS_WINNING_STREAK]      = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_FOUR_LITTLE_BARS]    = { F_TIMED | F_META, G_CHAOS_SPEED },
    [CHAOS_DEAD_MANS_SWITCH]    = { F_TIMED | F_META, G_NONE },
    [CHAOS_VENDING_MACHINE]     = { F_TIMED | F_META, G_NONE },
    [CHAOS_NEEDY_BAR]           = { F_TIMED | F_META, G_NONE },
    [CHAOS_FALSE_ALARMS]        = { F_TIMED | F_META, G_NONE },
    [CHAOS_POPCORN_BELLY]       = { F_TIMED,          G_NONE },
    [CHAOS_TOP_HEAVY]           = { F_TIMED,          G_BODY },
    [CHAOS_MOTH_BRAIN]          = { F_TIMED,          G_NONE },
    [CHAOS_SPONGE_LINK]         = { F_TIMED,          G_BODY },
    [CHAOS_CUCKOO_CLOCK]        = { F_TIMED,          G_NONE },
    [CHAOS_INCHWORM]            = { F_TIMED,          G_BODY },
    [CHAOS_BEEHIVE_HAT]         = { F_TIMED,          G_HEAD },
    [CHAOS_GOLDFISH_BRAIN]      = { F_TIMED,          G_NONE },
    [CHAOS_SHAKEN_SODA]         = { F_TIMED,          G_NONE },
    [CHAOS_LOBSTER_HANDS]       = { F_TIMED,          G_SWORD },
    [CHAOS_FLEAS]               = { F_TIMED,          G_NONE },
    [CHAOS_MOLE_ROLLS]          = { F_TIMED,          G_NONE },
    [CHAOS_TWO_LEFT_FEET]       = { F_TIMED,          G_NONE },
    [CHAOS_HUNGRY_HAT]          = { F_TIMED,          G_HEAD },
    [CHAOS_BURIED_TO_THE_NECK]  = { F_TIMED,          G_BODY },
    [CHAOS_YO_YO_LINK]          = { F_TIMED,          G_NONE },
    [CHAOS_KNOTTED_ARMS]        = { F_TIMED,          G_NONE },
    [CHAOS_HAMSTER_BALL]        = { F_TIMED,          G_STEER },
    [CHAOS_SKIPPING_STONE]      = { F_TIMED,          G_NONE },
    [CHAOS_BALLET]              = { F_TIMED,          G_BODY },
    [CHAOS_DRAGGED_ALONG]       = { F_TIMED,          G_BODY },
    [CHAOS_HOPSCOTCH]           = { F_TIMED,          G_NONE },
    [CHAOS_WRESTLERS]           = { F_TIMED,          G_NONE },
    [CHAOS_GONE_FISHING]        = { F_TIMED,          G_NONE },
    [CHAOS_BELLY_FLOPPERS]      = { F_TIMED,          G_NONE },
    [CHAOS_BAD_BREATH]          = { F_TIMED,          G_NONE },
    [CHAOS_ROCKET_PACKS]        = { F_TIMED,          G_NONE },
    [CHAOS_ON_THE_BEAT]         = { F_TIMED,          G_NONE },
    [CHAOS_MOVING_DAY]          = { F_TIMED,          G_NONE },
    [CHAOS_BOXING_KANGAROO]     = { F_TIMED,          G_NONE },
    [CHAOS_UNDERFOOT]           = { F_TIMED,          G_NONE },
    [CHAOS_KICK_ME]             = { F_TIMED,          G_NONE },
    [CHAOS_ANT_COLONY]          = { F_TIMED,          G_NONE },
    [CHAOS_VACUUM_CLEANER]      = { F_TIMED,          G_SWORD },
    [CHAOS_EGG_BOMBS]           = { F_TIMED,          G_BOMBS },
    [CHAOS_POWER_CHORD]         = { F_TIMED,          G_SWORD },
    [CHAOS_REACTIVE_SHIELD]     = { F_TIMED,          G_NONE },
    [CHAOS_DOWN_CAME_THE_SPIDER]= { F_TIMED,          G_NONE },
    [CHAOS_TUMBLEWEEDS]         = { F_TIMED,          G_NONE },
    [CHAOS_SPRING_CLEANING]     = { F_TIMED,          G_NONE },
    [CHAOS_THIN_ICE]            = { F_TIMED,          G_NONE },
    [CHAOS_BEACH_BALL]          = { F_TIMED,          G_NONE },
    [CHAOS_OPEN_GRAVE]          = { F_TIMED,          G_NONE },
    [CHAOS_SPRINKLERS]          = { F_TIMED,          G_NONE },
    [CHAOS_KALEIDOSCOPE]        = { F_TIMED,          G_NONE },
    [CHAOS_GLASS_FLOOR]         = { F_TIMED,          G_CAMERA },
    [CHAOS_SWING_SET]           = { F_TIMED,          G_CAMERA },
    [CHAOS_STOLEN_CAMERA]       = { F_TIMED,          G_CAMERA },
    [CHAOS_MAP_ONLY]            = { F_TIMED,          G_LIGHT },
    [CHAOS_PERISCOPE]           = { F_TIMED,          G_CAMERA },
    [CHAOS_BORING]              = { F_TIMED,          G_CAMERA },
    [CHAOS_SHARK_IN_THE_GRASS]  = { F_TIMED,          G_NONE },
    [CHAOS_ITS_RAINING_LINKS]   = { F_TIMED,          G_NONE },
    [CHAOS_THIS_IS_HYRULE]      = { F_TIMED,          G_SWORD },
    [CHAOS_HYRULE_MAN]          = { F_TIMED,          G_NONE },
    [CHAOS_SPEAK_TO_THE_MANAGER]= { F_TIMED,          G_NONE },
    [CHAOS_SLAP_CONTEST]        = { F_TIMED,          G_GAME },
    [CHAOS_GET_OVER_HERE]       = { F_TIMED,          G_SWORD },
    [CHAOS_DISAPPEARING_TILES]  = { F_TIMED,          G_NONE },
    [CHAOS_PIRANHA_POTS]        = { F_TIMED,          G_POTS },
    [CHAOS_CLOUD_RIDER]         = { F_TIMED,          G_NONE },
    [CHAOS_DONT_DISTURB_HER]    = { F_TIMED,          G_NONE },
    [CHAOS_GRAVITY_GUN]         = { F_TIMED,          G_SWORD },
    [CHAOS_PONG]                = { F_TIMED,          G_NONE },
    [CHAOS_FRUIT_SLICER]        = { F_TIMED,          G_NONE },
    [CHAOS_JUMP_ROPE]           = { F_TIMED,          G_NONE },
    [CHAOS_MANUAL_BREATHING]    = { F_TIMED,          G_NONE },
    [CHAOS_DETENTION]           = { F_TIMED,          G_GAME },
    [CHAOS_TOWER_OF_PLATES]     = { F_TIMED,          G_NONE },
    [CHAOS_COLOR_CALL]          = { F_TIMED,          G_NONE },
};

ChaosState gChaosState;

/* What the meta effects of the eighth list keep */
enum { GLITCH_NONE, GLITCH_RACE, GLITCH_BACK, GLITCH_STOP, GLITCH_CRAWL, GLITCH_KINDS };

static struct
{
    /* Broken Timer: what the bar is doing, for how many more frames */
    u8          glitch;
    u8          glitchLeft;
    /* Aftershocks on their way (`left` 0: a free place) */
    struct
    {
        u16     effect;
        u16     left;
    }
    after[AFTERS];
    /* New Room, New Rules */
    u8          place;          /* gChaosInfo.places... */
    s16         room;           /* ...and the room he was in */
    /* No Rest: effects that ended this frame */
    u8          ended;
    /* Stuck on Repeat */
    u16         repeat;         /* The effect (CHAOS_NONE: none yet), */
    u16         repeatFrames;   /* how long it lasted last time */
}
sMeta;

static void Chaos_MetaEnd(PlayState* play, int effect);
static void Chaos_Sound(PlayState* play, int effect);

/*
 * Effect packs: each one is loaded, into the custom heap, only while one of
 * its effects is on (or waiting), and freed a little after the last one
 * ends. Each effect is in one pack (kPackOf, from chaos_packs.h), but for
 * those this module does itself (CHAOS_PACK_NONE).
 *
 * Room left for the rest of the game when a pack loads: in MM the custom heap
 * is 256 KB (the module takes a third of it, and the randomizer's own things
 * about 80), so a pack may leave 16 KB there; OoT's heap is 1 MB
 */
#define PACK_IDLE_FRAMES    (2 * FPS)
/* A pack freed early, to make room, has drawn nothing for this long: the
 * picture made the frame it last drew (its shapes, its lights) is done */
#define PACK_SAFE_FRAMES    4
#if defined(GAME_MM)
# define PACK_RESERVE       0x4000
#else
# define PACK_RESERVE       0x8000
#endif

/* An effect of Custom_Chaos_BasicWorld that another pack does in one game,
 * where that game has nothing of its own to do it with: Ocarina of Time has
 * no bees and Majora's Mask no Arwing (Custom_Chaos_DareGear/crossover.c
 * builds them) */
#if defined(GAME_OOT)
# define PACK_BORROWED      CHAOS_BEES
#else
# define PACK_BORROWED      CHAOS_ARWING
#endif

/* (The generator reads it too, through __meta: which packs a seed needs) */
#define PACK_OF(effect, pack)   [(effect)] = (pack),
static const u8 kPackOf[CHAOS_MAX] = {
#include "chaos_packs.h"
    [PACK_BORROWED] = CHAOS_PACK_DARE_GEAR,
};
#undef PACK_OF

static struct
{
    void*                   ram;
    const ChaosPart* const* parts;  /* NULL: not loaded */
    u8                      idle;   /* Frames with none of its effects on */
}
sPacks[CHAOS_PACKS + 1];            /* (The last: CHAOS_PACK_TEST) */

const ChaosPart* gChaosParts[CHAOS_PARTS + 1];

/* Calls one of the hooks (where it is in ChaosPart) of every part that has
 * it, in order. A hook that takes less than this doesn't see the rest */
static void Chaos_CallParts(u32 hook, PlayState* play, void* arg)
{
    void (*call)(PlayState* play, void* arg);

    for (const ChaosPart** p = gChaosParts; *p; ++p)
    {
        call = *(void (**)(PlayState*, void*))((u32)*p + hook);
        if (call)
            call(play, arg);
    }
}

#define CALL_PARTS(hook, play, arg) Chaos_CallParts(offsetof(ChaosPart, hook), play, (void*)(arg))

/* A pack came or went */
static void Chaos_ListParts(void)
{
    const ChaosPart* const* p;
    int n;

    n = 0;
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        for (p = sPacks[i].parts; p && *p && n < CHAOS_PARTS; ++p)
            gChaosParts[n++] = *p;
    }
    gChaosParts[n] = NULL;
}

/* The effect's pack, or -1: this module does it */
static int Chaos_PackOf(int effect)
{
    return kPackOf[effect] == CHAOS_PACK_NONE ? -1 : kPackOf[effect];
}

/* The parts of the effect's pack: none (just the NULL at the end of
 * gChaosParts) if this module does it, or if it isn't loaded */
static const ChaosPart* const* Chaos_PartsOf(int effect)
{
    int i;

    i = Chaos_PackOf(effect);
    return i >= 0 && sPacks[i].parts ? sPacks[i].parts : &gChaosParts[CHAOS_PARTS];
}

/* A loaded pack none of whose effects is on, and that is busy with nothing */
static int Chaos_PackUnused(int i)
{
    for (int j = 0; j < ALL_SLOTS; ++j)
    {
        ChaosSlot* s = &gChaosState.slots[j];
        if ((s->state == SLOT_TIMED || s->state == SLOT_WAIT) && Chaos_PackOf(s->effect) == i)
            return 0;
    }
    for (const ChaosPart* const* p = sPacks[i].parts; *p; ++p)
    {
        if ((*p)->busy && (*p)->busy())
            return 0;
    }
    return 1;
}

static void Chaos_PackUnload(int i)
{
    sPacks[i].parts = NULL;
    free(sPacks[i].ram);
    Chaos_ListParts();
}

/* How long a pack's file is, before it was packed */
static u32 Chaos_PackSize(u32 vrom)
{
    ALIGNED(16) u32 size[4];

    comboDmaLoadFilePartial(size, vrom, 0, sizeof(size));
    return size[0];
}

/* Reads a pack's file. 0: there's no room for it to work */
static int Chaos_PackRead(int i, void* ram)
{
    const ChaosReader* reader;
    int ok;

    reader = Chaos_ReaderGet();
    if (!reader)
        return 0;
    ok = reader->pack(i, ram);
    Chaos_ReaderFree();
    return ok;
}

/* Loads a pack, if it isn't. 0: it isn't in the ROM, or there's no room */
static int Chaos_PackGet(int i)
{
    DmaEntry file;
    void* ram;
    u32 size;

    if (i < 0 || sPacks[i].parts)
        return 1;
    if (!comboDmaLookup(&file, CHAOS_PACK_VROM(i)))
        return 0;
    /* Nothing is lost if there's no room: another effect is picked. It
     * leaves room for what the game itself loads there (the enemy
     * randomizer's memory, the other game's items). Packs waiting to be
     * freed (none of their effects on for a few frames) make room at once */
    size = Chaos_PackSize(file.vstart);
    ram = mallocWithReserve(size, PACK_RESERVE);
    if (!ram)
    {
        K3_ModelsFree(PACK_SAFE_FRAMES);
        ram = mallocWithReserve(size, PACK_RESERVE);
    }
    for (int j = 0; !ram && j < CHAOS_PACKS; ++j)
    {
        if (sPacks[j].parts && sPacks[j].idle >= PACK_SAFE_FRAMES && Chaos_PackUnused(j))
        {
            Chaos_PackUnload(j);
            ram = mallocWithReserve(size, PACK_RESERVE);
        }
    }
    if (!ram)
        return 0;
    if (!Chaos_PackRead(i, ram))
    {
        free(ram);
        return 0;
    }
    sPacks[i].ram = ram;
    sPacks[i].parts = Chaos_LoadModule(ram, size);
    sPacks[i].idle = 0;
    Chaos_ListParts();
    return 1;
}

/* The effect's */
static int Chaos_PackLoad(int effect)
{
    return Chaos_PackGet(Chaos_PackOf(effect));
}

/* Chaos Test Mode's picker (Custom_Chaos_Test), a pack that stays: NULL when the mode is off */
static const ChaosPart* Chaos_Picker(void)
{
    return sPacks[CHAOS_PACK_TEST].parts ? sPacks[CHAOS_PACK_TEST].parts[0] : NULL;
}

/* Packs none of whose effects is on go away after a while, and models no longer drawn */
static void Chaos_PackIdle(void)
{
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (!sPacks[i].parts)
            continue;
        if (!Chaos_PackUnused(i))
            sPacks[i].idle = 0;
        else if (++sPacks[i].idle >= PACK_IDLE_FRAMES)
            Chaos_PackUnload(i);
    }
    K3_ModelsFree(PACK_IDLE_FRAMES);
}

static void Chaos_Refresh(void)
{
    for (int i = 0; i < CHAOS_WORDS; ++i)
        gChaosState.running[i] = 0;
    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED)
            gChaosState.running[s->effect >> 5] |= 1u << (s->effect & 31);
    }
}

static int Chaos_Listed(int effect)
{
    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        if (gChaosState.slots[i].state != SLOT_FREE && gChaosState.slots[i].effect == effect)
            return 1;
    }
    return 0;
}

/* How many main effects are running (not the meta one) */
static int Chaos_TimedCount(void)
{
    int count;

    count = 0;
    for (int i = 0; i < SLOTS; ++i)
    {
        if (gChaosState.slots[i].state == SLOT_TIMED)
            count++;
    }
    return count;
}

/*
 * Starting and ending effects
 */
void Chaos_End(PlayState* play, ChaosSlot* slot)
{
    int effect;

    effect = slot->effect;
    slot->state = SLOT_FREE;
    Chaos_Refresh();

    CALL_PARTS(end, play, effect);
    ChaosBase_End(play);
    Chaos_MetaEnd(play, effect);
}

static int Chaos_TestMode(void)
{
    return Config_Flag(CFG_CUSTOM_CHAOS_TEST_MODE);
}

/* The effect can do something here and now (its switch on the Chaos page aside) */
int Chaos_CanRun(PlayState* play, int effect)
{
    u8 flags;

    flags = kChaosEffects[effect].flags;
#if defined(GAME_OOT)
    if (flags & F_MM)
        return 0;
#else
    if (flags & F_OOT)
        return 0;
#endif

    switch (effect)
    {
    case CHAOS_ENCORE:
        return gChaosState.lastEffect < CHAOS_MAX && Chaos_Allowed(gChaosState.lastEffect);
    case CHAOS_EXTEND:
    case CHAOS_CLEAN_SLATE:
    case CHAOS_REROLL:
        return Chaos_TimedCount() > 0;
    case CHAOS_RE_INVOKE:
        return gChaosState.history[0] < CHAOS_MAX;
    case CHAOS_BRIBE:
        return gSave.info.playerData.rupees >= BRIBE_PRICE;
    }

    return ChaosBase_CanPick(play, effect);
}

static int Chaos_IsMeta(int effect)
{
    return (kChaosEffects[effect].flags & F_META) != 0;
}

/* Held back by Dam Break, or in Chaos Forecast's three */
static int Chaos_IsAhead(int effect)
{
    for (int i = 0; i < gChaosState.aheads; ++i)
    {
        if (gChaosState.ahead[i] == effect)
            return 1;
    }
    return 0;
}

static int Chaos_CanPick(PlayState* play, int effect)
{
    if (!Chaos_Allowed(effect) || Chaos_Listed(effect) || Chaos_IsAhead(effect))
        return 0;
    /* Both take his hands off the controls */
    if ((effect == CHAOS_HYRULE_MAN && Pack_Running(CHAOS_SLAP_CONTEST)) || (effect == CHAOS_SLAP_CONTEST && Pack_Running(CHAOS_HYRULE_MAN)))
        return 0;
    return Chaos_CanRun(play, effect);
}

static ChaosSlot* Chaos_FreeSlot(void)
{
    ChaosSlot* best;

    /* A free slot, or else the one closest to its end */
    best = NULL;
    for (int i = 0; i < SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_FREE)
            return s;
        if (s->state != SLOT_WAIT && (!best || s->left < best->left))
            best = s;
    }
    return best;
}

/* Its length on the Chaos page, in frames */
static u16 Chaos_Length(int effect)
{
    /* The app allows 1 to 600 seconds (600 * FPS still fits in a u16) */
    return CLAMP(gChaosState.config.length[effect], 1, 600) * FPS;
}

/* A meta effect that is in a pack is asked (META_...): 0 without one */
static int Chaos_Ask(PlayState* play, int what, void* arg)
{
    const ChaosSlot* slot;

    slot = &gChaosState.slots[META_SLOT];
    if (slot->state != SLOT_TIMED)
        return 0;
    for (const ChaosPart* const* p = Chaos_PartsOf(slot->effect); *p; ++p)
    {
        if ((*p)->meta)
            return (*p)->meta(play, what, arg);
    }
    return 0;
}

void Chaos_Start(PlayState* play, int effect, u16 frames)
{
    ChaosSlot* slot;

    /* An effect of a pack there's no room for doesn't happen */
    if (!Chaos_PackLoad(effect))
        return;

    if (!Chaos_IsMeta(effect))
    {
        gChaosState.lastEffect = effect;
        gChaosState.history[2] = gChaosState.history[1];
        gChaosState.history[1] = gChaosState.history[0];
        gChaosState.history[0] = effect;
    }

    /* Already running (Encore): it starts over */
    slot = Pack_Slot(effect);
    if (slot)
    {
        slot->left = slot->total;
        slot->age = 0;
        slot->marks &= ~MARK_DONE;
        return;
    }

    /* One effect per group */
    if (kChaosEffects[effect].group != G_NONE)
    {
        for (int i = 0; i < SLOTS; ++i)
        {
            ChaosSlot* s = &gChaosState.slots[i];
            if (s->state == SLOT_TIMED && kChaosEffects[s->effect].group == kChaosEffects[effect].group)
                Chaos_End(play, s);
        }
    }

    slot = Chaos_IsMeta(effect) ? &gChaosState.slots[META_SLOT] : Chaos_FreeSlot();
    if (!slot)
        return;
    if (slot->state == SLOT_TIMED)
        Chaos_End(play, slot);

    slot->effect = effect;
    slot->age = 0;
    slot->marks = 0;
    if (kChaosEffects[effect].flags & F_TIMED)
    {
        if (!frames)
        {
            frames = Chaos_Length(effect);
            /* The meta effects that change how long the others last */
            if (Chaos_IsMeta(effect))
                ;
            else if (Pack_Running(CHAOS_HALF_DURATION))
                frames = (frames + 1) / 2;
            else if (Pack_Running(CHAOS_DOUBLE_DURATION))
                frames *= 2;
            else if (Pack_Running(CHAOS_WHO_KNOWS_HOW_LONG))
            {
                frames = (u16)(3 * FPS + Pack_Rand(177 * FPS + 1));
                slot->marks = MARK_SECRET;
            }
        }
        if (effect == CHAOS_BRIBE)
            gChaosState.price = BRIBE_PRICE;
        else if (effect == CHAOS_CHANNEL_SURFING)
            gChaosState.suddenLeft = FPS;
        if (Chaos_IsMeta(effect))
        {
            gChaosState.aheads = 0;
            sMeta.glitchLeft = 0;
            sMeta.repeat = CHAOS_NONE;
            sMeta.place = gChaosInfo.places;
            sMeta.room = play->roomCtx.curRoom.num;
        }
        slot->state = SLOT_TIMED;
        slot->total = slot->left = frames;
        Chaos_Refresh();

        for (const ChaosPart* const* p = Chaos_PartsOf(effect); *p; ++p)
        {
            if ((*p)->start)
                (*p)->start(play, effect);
        }
        Chaos_Sound(play, effect);
        if (!Chaos_IsMeta(effect))
            Chaos_Ask(play, META_NEW, slot);
    }
    else
    {
        slot->state = SLOT_WAIT;
        slot->total = slot->left = FLASH_FRAMES;
    }
}

/* The pack's own check, with the pack loaded (it stays loaded a while if the
 * effect can't be picked after all) */
int Chaos_PackCanPick(PlayState* play, int effect)
{
    if (!Chaos_PackLoad(effect))
        return 0;
    for (const ChaosPart* const* p = Chaos_PartsOf(effect); *p; ++p)
    {
        if ((*p)->canPick && !(*p)->canPick(play, effect))
            return 0;
    }
    return 1;
}

/* One of the effects that can happen now, a meta one or a main one, with its pack loaded. CHAOS_NONE: none can */
u16 Chaos_Choose(PlayState* play, int meta)
{
    u32 list[CHAOS_WORDS];
    int count;
    int n;
    int i;

    bzero(list, sizeof(list));
    count = 0;
    for (i = 0; i < CHAOS_MAX; ++i)
    {
        if (Chaos_IsMeta(i) == meta && Chaos_CanPick(play, i))
        {
            list[i >> 5] |= 1u << (i & 31);
            count++;
        }
    }
    while (count)
    {
        /* One of those left */
        n = Pack_Rand(count--);
        for (i = 0;; ++i)
        {
            if ((list[i >> 5] & (1u << (i & 31))) && n-- == 0)
                break;
        }
        if (Chaos_PackCanPick(play, i))
            return i;
        list[i >> 5] &= ~(1u << (i & 31));
    }
    return CHAOS_NONE;
}

u16 Chaos_Pick(PlayState* play, int meta, u16 frames)
{
    u16 effect;

    effect = Chaos_Choose(play, meta);
    if (effect != CHAOS_NONE)
        Chaos_Start(play, effect, frames);
    return effect;
}

int Chaos_Ready(PlayState* play, int effect)
{
    return Chaos_CanPick(play, effect) && Chaos_PackCanPick(play, effect);
}

/*
 * Effect names: read from the ROM only when one is shown (the list, Chaos
 * Test Mode), as the game reads its text boxes, and kept in a few lines of
 * memory while they are
 */
#define HINT_SIZE       11.f            /* A hint's letters */
#define NAME_CACHE      24              /* The list's 10 slots, the picker's 7 lines, and room to spare */

#define NAME_ENTRY      (CHAOS_NAME_SIZE + CHAOS_HINT_SIZE)     /* A name, then its hint */

static char sNameText[NAME_CACHE][NAME_ENTRY] ALIGNED(8);
static u16  sNameOf[NAME_CACHE];        /* The effect + 1 (0: none) */
static u8   sNameGlyph[NAME_CACHE];     /* What kind of effect it is (GLYPH_*) */
static u8   sNameNext;

const char* Chaos_Name(int effect)
{
    ALIGNED(16) ChaosNameAt at;
    char* text;
    int end;
    int i;

    for (i = 0; i < NAME_CACHE; ++i)
    {
        if (sNameOf[i] == effect + 1)
            return sNameText[i];
    }
    i = sNameNext;
    sNameNext = (u8)((sNameNext + 1) % NAME_CACHE);
    text = sNameText[i];
    comboDmaLoadFilePartial(&at, CHAOS_NAMES_VROM, effect * sizeof(at), sizeof(at));
    comboDmaLoadFilePartial(text, CHAOS_NAMES_VROM, at.name, NAME_ENTRY);

    /* Its icon, its name and its hint come right after each other: the hint to its place (which can be where the name ends
     * now), then the name */
    sNameGlyph[i] = (u8)text[0] % GLYPH_MAX;
    for (end = 1; text[end]; ++end)
        ;
    memmove(text + CHAOS_NAME_SIZE, text + end + 1, CHAOS_HINT_SIZE - 1);
    text[NAME_ENTRY - 1] = 0;
    memmove(text, text + 1, end - 1);
    text[end - 1] = 0;
#if defined(GAME_MM)
    /* The fairy is Tatl here (FAIRY_NAME) */
    for (int k = 0; text[k] && text[k + 1] && text[k + 2] && text[k + 3]; ++k)
    {
        if (text[k] == 'N' && text[k + 1] == 'a' && text[k + 2] == 'v' && text[k + 3] == 'i')
        {
            memcpy(text + k, "Tatl", 4);
            break;
        }
    }
#endif
    sNameOf[i] = effect + 1;
    return text;
}

/* What an effect that would start in silence starts with (custom-chaos.ts):
 * in the ROM too, next to where its name is. Link's own voice (VOICE_LINK) is
 * the one he has now */
static void Chaos_Sound(PlayState* play, int effect)
{
    ALIGNED(16) ChaosNameAt at;
    u16 sfx;

    comboDmaLoadFilePartial(&at, CHAOS_NAMES_VROM, effect * sizeof(at), sizeof(at));
    sfx = at.sound;
    if ((sfx & ~0x1f) == VOICE_LINK)
        Pack_Voice(GET_PLAYER(play), sfx);
    else if (sfx)
        PlaySound(sfx);
}

/* The kinds' own colors, by glyph */
static const u32 kGlyphColor[GLYPH_MAX] = {
    0xb060ffff, 0x58d070ff, 0xff80c0ff, 0x50d0f0ff, 0xff6050ff, 0xff9838ff, 0xffe050ff, 0x70a0ffff,
    0xf0e8d0ff, 0xb0e040ff, 0x98a8c8ff, 0xffffffff, 0xff5070ff, 0xe06070ff, 0xffc840ff, 0x60ff80ff,
};

/* An effect's coin: what kind it is, in its color. The name is Chaos_Name's */
void Chaos_Coin(Gfx** dl, const char* name, f32 x, f32 y, f32 r, u32 rim)
{
    int glyph;
    u32 color;

    glyph = sNameGlyph[(name - sNameText[0]) / NAME_ENTRY];
    color = kGlyphColor[glyph];
    Art_Circle(dl, x + 0.7f, y + 1.f, r + 0.6f, 0x00000070);
    Art_Circle(dl, x, y, r, Art_Shade(rim, -0.35f));
    Art_Circle(dl, x, y - 0.4f, r - 0.9f, Art_Shade(rim, 0.35f));
    Art_Circle(dl, x, y, r - 1.7f, Art_Shade(color, -0.72f));
    Art_Circle(dl, x, y + r * 0.22f, r * 0.62f, Art_Shade(color, -0.55f));
    Art_Glyph(dl, glyph, x, y, r * 0.62f, Art_Shade(color, 0.35f));
}

/*
 * Meta effects (F_META), those about chaos itself: they change the bar, or
 * the other effects. As in the chaos mods of other games (GTA V's), they are
 * not in the draw with the others: they have a timer of their own, slower
 * than the bar (ChaosConfig.metaInterval), and a slot of their own, so there
 * is only one at a time. The timer waits for it to end.
 *
 * Here are those that happen once, and what the others do every frame; the
 * bar's speed is in Chaos_BarStep.
 */
static int Chaos_Meta(PlayState* play, int effect)
{
    Vec3f* head;
    int count;

    head = &GET_PLAYER(play)->actor.focus.pos;
    switch (effect)
    {
    case CHAOS_DOUBLE_TROUBLE:
    case CHAOS_TRIPLE_TROUBLE:
        count = (effect == CHAOS_DOUBLE_TROUBLE) ? 2 : 3;
        for (int i = 0; i < count; ++i)
            Chaos_Pick(play, 0, 0);
        return 1;
    case CHAOS_INSTANT_CHAOS:
        /* The bar is full: the next effect comes at once */
        gChaosState.timer = (u32)gChaosState.config.interval * FPS * 2;
        Pack_Note(play, "Now!", 0xff60ffff);
        return 1;
    case CHAOS_ENCORE:
        if (gChaosState.lastEffect < CHAOS_MAX)
            Chaos_Start(play, gChaosState.lastEffect, 0);
        Pack_Note(play, "Encore!", 0xffd060ff);
        return 1;
    case CHAOS_RE_INVOKE:
    {
        u16 again[3];

        /* Oldest first, so the list ends as it was */
        for (int i = 0; i < 3; ++i)
            again[i] = gChaosState.history[2 - i];
        for (int i = 0; i < 3; ++i)
        {
            if (again[i] < CHAOS_MAX)
                Chaos_Start(play, again[i], 0);
        }
        Pack_Note(play, "Again!", 0xffd060ff);
        return 1;
    }
    case CHAOS_PAUSE:
        /* As if Start was pressed: the game opens its pause menu */
        play->state.input[0].press.button |= START_BUTTON;
        play->state.input[0].cur.button |= START_BUTTON;
        return 1;
    case CHAOS_EXTEND:
        for (int i = 0; i < SLOTS; ++i)
        {
            ChaosSlot* s = &gChaosState.slots[i];
            if (s->state != SLOT_TIMED)
                continue;
            s->left = (s->left > 0xffff - EXTEND_FRAMES) ? 0xffff : s->left + EXTEND_FRAMES;
            s->total = (s->total > 0xffff - EXTEND_FRAMES) ? 0xffff : s->total + EXTEND_FRAMES;
        }
        Pack_Note(play, "+30 seconds", 0xff9050ff);
        return 1;
    case CHAOS_CLEAN_SLATE:
    case CHAOS_REROLL:
        count = 0;
        for (int i = 0; i < SLOTS; ++i)
        {
            ChaosSlot* s = &gChaosState.slots[i];
            if (s->state == SLOT_TIMED)
            {
                Chaos_End(play, s);
                count++;
            }
        }
        if (effect == CHAOS_REROLL)
        {
            for (int i = 0; i < count; ++i)
                Chaos_Pick(play, 0, 0);
        }
        Pack_Burst(head, PART_STAR, 14, 6.f, effect == CHAOS_REROLL ? 0xd080ffff : 0xa0f0ffff);
        Pack_Note(play, effect == CHAOS_REROLL ? "Reroll!" : "All clear!", effect == CHAOS_REROLL ? 0xd080ffff : 0xa0f0ffff);
        return 1;
    }
    return -1;
}

/* An effect's time is up: Aftershocks remembers it */
static void Chaos_WillReturn(const ChaosSlot* slot)
{
    if (!Pack_Running(CHAOS_AFTERSHOCKS) || Chaos_IsMeta(slot->effect) || (slot->marks & MARK_ECHO))
        return;
    for (int i = 0; i < AFTERS; ++i)
    {
        if (sMeta.after[i].left)
            continue;
        sMeta.after[i].effect = slot->effect;
        sMeta.after[i].left = AFTER_FRAMES;
        break;
    }
}

void Chaos_Later(u16 delay)
{
    for (int i = 0; i < AFTERS; ++i)
    {
        if (sMeta.after[i].left)
            continue;
        sMeta.after[i].effect = CHAOS_NONE;
        sMeta.after[i].left = delay;
        break;
    }
}

/* The aftershocks on their way: they come even once the meta effect is over */
static void Chaos_Aftershocks(PlayState* play)
{
    ChaosSlot* slot;
    int effect;

    for (int i = 0; i < AFTERS; ++i)
    {
        if (!sMeta.after[i].left || --sMeta.after[i].left)
            continue;
        effect = sMeta.after[i].effect;
        if (effect == CHAOS_NONE)
        {
            /* Chaos_Later */
            Chaos_Pick(play, 0, 0);
            Pack_Note(play, "Awake!", 0xff6050ff);
            continue;
        }
        if (!Chaos_CanPick(play, effect) || !Chaos_PackCanPick(play, effect))
            continue;
        Chaos_Start(play, effect, AFTER_LENGTH);
        slot = Pack_Slot(effect);
        if (slot)
            slot->marks |= MARK_ECHO;
        Pack_Note(play, "Aftershock!", 0xffa060ff);
        Pack_Burst(&GET_PLAYER(play)->actor.world.pos, PART_SMOKE, 12, 5.f, 0xb8a890c0);
        ChaosBase_Flash(3);
        PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
        PlaySound(SFX_EXPLOSION);
    }
}

/* Chaos Forecast knows the next ones as soon as they are known */
static void Chaos_Foresee(PlayState* play)
{
    u16 effect;

    while (gChaosState.aheads < FORECAST)
    {
        effect = Chaos_Choose(play, 0);
        if (effect == CHAOS_NONE)
            break;
        gChaosState.ahead[gChaosState.aheads++] = effect;
    }
}

/* The first of those ahead that can still happen (the others are lost): CHAOS_NONE if none can */
static u16 Chaos_TakeAhead(PlayState* play)
{
    u16 effect;

    while (gChaosState.aheads)
    {
        effect = gChaosState.ahead[0];
        gChaosState.aheads--;
        for (int i = 0; i < gChaosState.aheads; ++i)
            gChaosState.ahead[i] = gChaosState.ahead[i + 1];
        if (Chaos_CanPick(play, effect) && Chaos_PackCanPick(play, effect))
            return effect;
    }
    return CHAOS_NONE;
}

/* Dam Break is over: all it held back at once */
static void Chaos_DamBreaks(PlayState* play)
{
    Vec3f at;
    u16 effect;

    if (!gChaosState.aheads)
        return;
    while ((effect = Chaos_TakeAhead(play)) != CHAOS_NONE)
        Chaos_Start(play, effect, 0);
    at = GET_PLAYER(play)->actor.world.pos;
    Pack_Note(play, "The dam broke!", 0x60c0ffff);
    Pack_Burst(&at, PART_DROP, 16, 8.f, 0x80d0ffff);
    Pack_Burst(&at, PART_SMOKE, 12, 6.f, 0xd0e8ffb0);
    ChaosBase_Flash(6);
    PlaySound(SFX_EXPLOSION);
    PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
}

/* Stuck on Repeat: the same one as last time, a quarter longer */
static void Chaos_Again(PlayState* play)
{
    ChaosSlot* slot;
    u16 effect;

    effect = sMeta.repeat;
    slot = effect == CHAOS_NONE ? NULL : Pack_Slot(effect);
    if (effect != CHAOS_NONE)
    {
        sMeta.repeatFrames = sMeta.repeatFrames > 480 * FPS ? 600 * FPS : sMeta.repeatFrames + sMeta.repeatFrames / 4;
        if (slot)
        {
            /* Still running: once more from its start */
            slot->total = slot->left = sMeta.repeatFrames;
            slot->age = 0;
        }
        else if (Chaos_CanPick(play, effect) && Chaos_PackCanPick(play, effect))
            Chaos_Start(play, effect, sMeta.repeatFrames);
        else
            effect = CHAOS_NONE;
    }
    if (effect != CHAOS_NONE)
    {
        Pack_Note(play, "Again!", 0xffd060ff);
        return;
    }
    /* The first time, or the last one can't happen here: another to be stuck on, best one that lasts */
    for (int i = 0; i < 8; ++i)
    {
        effect = Chaos_Choose(play, 0);
        if (effect == CHAOS_NONE || (kChaosEffects[effect].flags & F_TIMED))
            break;
    }
    sMeta.repeat = effect;
    if (effect == CHAOS_NONE)
        return;
    sMeta.repeatFrames = Chaos_Length(effect);
    Chaos_Start(play, effect, sMeta.repeatFrames);
}

/* An effect ended: Fight It Off takes all the others with it */
static void Chaos_MetaEnd(PlayState* play, int effect)
{
    if (effect != CHAOS_FIGHT_IT_OFF)
        return;
    for (int i = 0; i < SLOTS; ++i)
    {
        if (gChaosState.slots[i].state == SLOT_TIMED)
            Chaos_End(play, &gChaosState.slots[i]);
    }
}

/* The main effect that runs since the longest time ago, or since the shortest: NULL if none is */
static ChaosSlot* Chaos_ByAge(int newest)
{
    ChaosSlot* best;
    ChaosSlot* s;

    best = NULL;
    for (int i = 0; i < SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED && (!best || (newest ? s->age < best->age : s->age > best->age)))
            best = s;
    }
    return best;
}

/* Broken Timer: what the bar does now, for a second or three. Now and then it jumps ahead at once */
static int Chaos_GlitchStep(void)
{
    static const s8 kSteps[GLITCH_KINDS] = { 2, 14, -7, 0, 1 };
    u32 interval;

    if (sMeta.glitchLeft)
        sMeta.glitchLeft--;
    if (!sMeta.glitchLeft)
    {
        sMeta.glitch = Pack_Rand(GLITCH_KINDS);
        sMeta.glitchLeft = FPS / 2 + Pack_Rand(2 * FPS);
        if (Pack_Rand(4) == 0)
        {
            interval = (u32)gChaosState.config.interval * FPS * 2;
            gChaosState.timer += interval / 6 + Pack_Rand(interval / 4 + 1);
            gChaosState.fed = FPS;
            PlaySound(NA_SE_EV_ELECTRIC_EXPLOSION);
        }
        else
            PlaySound(NA_SE_SY_METRONOME_2);
    }
    return kSteps[sMeta.glitch];
}

/* How far the bar goes this frame, in half frames (2: its normal speed) */
static int Chaos_BarStep(PlayState* play, Player* link)
{
    static Vec3f sLast;
    f32 moved;
    int step;

    moved = Math_Vec3f_DistXYZ(&sLast, &link->actor.world.pos);
    sLast = link->actor.world.pos;
    /* Chaos Test Mode: only while a meta effect lasts, to see what it does */
    if (Chaos_TestMode() && gChaosState.slots[META_SLOT].state != SLOT_TIMED)
        return 0;
    if (gChaosState.offerLeft || Pack_Running(CHAOS_NO_CHAOS))
        return 0;
    if (Pack_Running(CHAOS_OVERDRIVE))
        return 2 * OVERDRIVE;
    if (Pack_Running(CHAOS_SLOWDOWN))
        return 1;
    /* Twice as fast as normal at a run; a warp is not a run */
    if (Pack_Running(CHAOS_MOTION_METER))
        return (moved < 0.4f || moved > 60.f) ? 0 : (int)(moved * 0.6f + 0.6f);
    if (Pack_Running(CHAOS_BROKEN_TIMER))
        return Chaos_GlitchStep();
    /* It has other things to do (Custom_Chaos_ZanyMeta/bar.c) */
    if (Pack_Running(CHAOS_BAR_BITES_BACK))
        return 1;
    step = 2;
    Chaos_Ask(play, META_STEP, &step);
    return step;
}

/* Bribe: the next effect is named, with a price; L held long enough pays it */
static void Chaos_OfferUpdate(PlayState* play)
{
    Input* input;

    input = &play->state.input[0];
    if (input->cur.button & L_TRIG)
    {
        if (gSave.info.playerData.rupees >= gChaosState.price)
        {
            if (gChaosState.paying++ % 4 == 0)
                PlaySound(0x4803);  /* NA_SE_SY_GET_RUPY */
        }
        else if (input->press.button & L_TRIG)
            PlaySound(SFX_ERROR);
    }
    else
        gChaosState.paying = 0;
    input->cur.button &= ~L_TRIG;
    input->press.button &= ~L_TRIG;
    if (gChaosState.paying >= PAY_FRAMES)
    {
        Pack_AddRupees(-(s16)gChaosState.price);
        gChaosState.price *= 2;
        if (gChaosState.price > 999)
            gChaosState.price = 999;
        gChaosState.offerLeft = 0;
        Pack_Note(play, "Pleasure doing business", 0x60ff80ff);
        PlaySound(SFX_CHIME);
        return;
    }
    if (!Pack_Running(CHAOS_BRIBE))
        gChaosState.offerLeft = 1;
    if (--gChaosState.offerLeft)
        return;
    /* Not paid: here it comes, or another if it can't any more */
    if (Chaos_CanPick(play, gChaosState.offer) && Chaos_PackCanPick(play, gChaosState.offer))
        Chaos_Start(play, gChaosState.offer, 0);
    else
        Chaos_Pick(play, 0, 0);
}

/* The bar is full */
static void Chaos_Next(PlayState* play)
{
    u16 effect;

    gChaosState.timer = 0;
    if (Chaos_Ask(play, META_FULL, NULL))
        return;
    if (Pack_Running(CHAOS_STUCK_ON_REPEAT))
    {
        Chaos_Again(play);
        return;
    }
    if (Pack_Running(CHAOS_DAM_BREAK))
    {
        effect = gChaosState.aheads < CHAOS_AHEAD ? Chaos_Choose(play, 0) : CHAOS_NONE;
        if (effect != CHAOS_NONE)
        {
            gChaosState.ahead[gChaosState.aheads++] = effect;
            Pack_Note(play, "Held back...", 0x60c0ffff);
            PlaySound(SFX_BOUND);
        }
        return;
    }
    if (Pack_Running(CHAOS_CHAOS_FORECAST) && (effect = Chaos_TakeAhead(play)) != CHAOS_NONE)
    {
        Chaos_Start(play, effect, 0);
        Chaos_Foresee(play);
        return;
    }
    if (!Pack_Running(CHAOS_BRIBE))
    {
        Chaos_Pick(play, 0, 0);
        return;
    }
    gChaosState.offer = Chaos_Choose(play, 0);
    if (gChaosState.offer == CHAOS_NONE)
        return;
    gChaosState.offerLeft = OFFER_FRAMES;
    gChaosState.paying = 0;
    PlaySound(0x4804);  /* NA_SE_SY_MESSAGE_WOMAN */
}

/* Those that last, every frame that the player has control, once the frame's events are known */
static void Chaos_MetaUpdate(PlayState* play, Player* link)
{
    ChaosSlot* s;
    u32 interval;
    int more;

    if (gChaosState.fed)
        gChaosState.fed--;
    if (gChaosState.zap)
        gChaosState.zap--;
    if (gChaosState.chainWait)
        gChaosState.chainWait--;

    /* Sudden Death: one more effect every few seconds */
    if (Pack_Running(CHAOS_SUDDEN_DEATH))
    {
        if (gChaosState.suddenLeft)
            gChaosState.suddenLeft--;
        if (!gChaosState.suddenLeft)
        {
            gChaosState.suddenLeft = SUDDEN_STEP;
            Chaos_Pick(play, 0, SUDDEN_LENGTH);
        }
    }
    /* Chaos Channel Surfing: the newest effect makes room for another one */
    if (Pack_Running(CHAOS_CHANNEL_SURFING))
    {
        if (gChaosState.suddenLeft)
            gChaosState.suddenLeft--;
        if (!gChaosState.suddenLeft)
        {
            gChaosState.suddenLeft = CHANNEL_STEP;
            s = Chaos_ByAge(1);
            if (s)
                Chaos_End(play, s);
            Chaos_Pick(play, 0, CHANNEL_STEP + 2);
            gChaosState.zap = ZAP_FRAMES;
            gChaosState.channel = 2 + Pack_Rand(97);
            PlaySound(0x28e1);  /* NA_SE_EV_ELECTRIC_EXPLOSION: the hiss */
        }
    }
    /* Chain Reaction: a hit starts another one */
    if (Pack_Running(CHAOS_CHAIN_REACTION) && gPackEv.hit && !gChaosState.chainWait)
    {
        gChaosState.chainWait = FPS;
        Chaos_Pick(play, 0, 10 * FPS);
        Pack_Note(play, "Chain!", 0xff7040ff);
    }
    /* Feed the Chaos: what Link picks up goes into the bar too */
    if (Pack_Running(CHAOS_FEED_THE_CHAOS))
    {
        more = 0;
        if (gPackEv.rupees > 0)
            more += (gPackEv.rupees >= 100) ? 25 : 5 + gPackEv.rupees / 5;
        if (gPackEv.heart)
            more += 8;
        if (gPackEv.magic)
            more += 10;
        if (more)
        {
            interval = (u32)gChaosState.config.interval * FPS * 2;
            gChaosState.timer += interval * more / 100;
            gChaosState.fed = FPS;
            Pack_Note(play, "Yum!", 0xffd040ff);
            PlaySound(0x4845);  /* NA_SE_SY_CARROT_RECOVER */
        }
    }
    /* Chaos Forecast: always three */
    if (Pack_Running(CHAOS_CHAOS_FORECAST) && gChaosState.ticks % FPS == 0)
        Chaos_Foresee(play);
    /* Salt in the Wound */
    if (Pack_Running(CHAOS_SALT_IN_THE_WOUND) && gPackEv.hit && Chaos_TimedCount())
    {
        for (int i = 0; i < SLOTS; ++i)
        {
            s = &gChaosState.slots[i];
            if (s->state != SLOT_TIMED)
                continue;
            s->left = s->left > 0xffff - SALT_FRAMES ? 0xffff : s->left + SALT_FRAMES;
            s->total = s->total > 0xffff - SALT_FRAMES ? 0xffff : s->total + SALT_FRAMES;
        }
        Pack_Note(play, "+5 seconds", 0xff9050ff);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 14, 4.f, 0xffffffff);
        PlaySound(NA_SE_SY_WARNING_COUNT_E);
    }
    /* No Rest: another for each that ended */
    if (sMeta.ended && Pack_Running(CHAOS_NO_REST))
    {
        for (int i = 0; i < sMeta.ended; ++i)
            Chaos_Pick(play, 0, 0);
        Pack_Note(play, "Next!", 0xff70c0ff);
    }
    sMeta.ended = 0;
    /* New Room, New Rules: as many others, at least one */
    if (Pack_Running(CHAOS_NEW_ROOM_NEW_RULES) && (sMeta.place != gChaosInfo.places || sMeta.room != play->roomCtx.curRoom.num))
    {
        sMeta.place = gChaosInfo.places;
        sMeta.room = play->roomCtx.curRoom.num;
        more = 0;
        for (int i = 0; i < SLOTS; ++i)
        {
            s = &gChaosState.slots[i];
            if (s->state != SLOT_TIMED)
                continue;
            Chaos_End(play, s);
            more++;
        }
        do
            Chaos_Pick(play, 0, 0);
        while (--more > 0);
        Pack_Note(play, "New rules!", 0xd080ffff);
        Pack_Burst(&link->actor.focus.pos, PART_STAR, 14, 6.f, 0xd080ffff);
        PlaySound(SFX_BOX);
    }
    /* Fight It Off: one down for each enemy defeated */
    if (Pack_Running(CHAOS_FIGHT_IT_OFF))
    {
        for (int i = 0; i < gPackEv.kills && (s = Chaos_ByAge(0)); ++i)
        {
            Chaos_End(play, s);
            Pack_Burst(&link->actor.focus.pos, PART_STAR, 14, 6.f, 0x80ffa0ff);
            Pack_Note(play, "One down!", 0x80ffa0ff);
        }
    }
    /* Those with a pack of their own */
    Chaos_Ask(play, META_TICK, link);
}

/* Returns 0 to try again in a later frame */
static int Chaos_Fire(PlayState* play, Player* link, int effect)
{
    int ret;

    if ((kChaosEffects[effect].flags & F_SAFE) && (!Item_SafeToReceive(play) || (link->stateFlags1 & (P1_CLIMBING | P1_DEAD | P1_TALKING))))
        return 0;

    ret = Chaos_Meta(play, effect);
    if (ret < 0)
        ret = ChaosBase_Fire(play, link, effect);
    /* Its pack was loaded when it was picked, and stays loaded while it waits */
    for (const ChaosPart* const* p = Chaos_PartsOf(effect); ret < 0 && *p; ++p)
    {
        if ((*p)->fire)
            ret = (*p)->fire(play, link, effect);
    }
    return ret != 0;
}

/* The player has control: the timer and the effects run */
static int Chaos_Free(PlayState* play, Player* link)
{
    if (!link || play->pauseCtx.state || Player_InCsMode(play) || Message_GetState(&play->msgCtx))
        return 0;
    if (play->transitionTrigger || play->transitionMode || play->gameOverCtx.state)
        return 0;
    if (link->stateFlags1 & P1_DEAD)
        return 0;
    return 1;
}

static void Chaos_LoadConfig(void)
{
    if (gChaosState.configLoaded)
        return;
    Art_Init();
    comboDmaLoadFilePartial(&gChaosState.config, CHAOS_CONFIG_VROM, 0, sizeof(gChaosState.config));
    gChaosState.configLoaded = 1;
    gChaosState.place = gChaosInfo.places;
    gChaosState.lastEffect = CHAOS_NONE;
    for (int i = 0; i < 3; ++i)
        gChaosState.history[i] = CHAOS_NONE;
    /* Where the meta timer was in the other game */
    if (!Config_Flag(CFG_CUSTOM_PRANKS))
        gChaosState.metaTimer = (gComboCtx.prank & 0xfff) * FPS;
}

/*
 * The meta timer is slow: it goes on in the other game after a switch, which
 * loads that game's own copy of this module. Its seconds travel in the spare
 * bits of what the two games share (ComboContext.prank); with Host Pranks on
 * these are taken, and it starts over
 */
static void Chaos_MetaKeep(void)
{
    if (!Config_Flag(CFG_CUSTOM_PRANKS))
        gComboCtx.prank = gChaosState.metaTimer / FPS;
}

/*
 * The hits of this frame, early. The game looks for them (what touches what,
 * and how much it hurts) at the start of its own update and every actor takes
 * its own right after that, so an effect, which runs before the game's update,
 * would never see one: not what is about to hurt Link or an enemy
 * (colChkInfo.damage), nor AC_HIT and AC_BOUNCED. So the same check is done
 * here, just before the effects, and the game's own finds its lists empty.
 */
static void Chaos_Hits(PlayState* play)
{
    CollisionCheckContext* ctx;

    /* The flash of a bomb: no actor moves, so none would take its hit */
    if (play->actorCtx.freezeFlashTimer)
        return;
    ctx = &play->colChkCtx;
    CollisionCheck_AT(play, ctx);
    CollisionCheck_Damage(play, ctx);
    ctx->colATCount = 0;
    ctx->colACCount = 0;
}

static void Chaos_ModUpdate(PlayState* play)
{
    Player* link;
    ChaosSlot* slot;
    ChaosSlot ended;
    u32 interval;
    int step;

    Chaos_LoadConfig();

    if (play->pauseCtx.state)
    {
        /* The pause menu shows the items on the buttons, and can save */
        CALL_PARTS(paused, play, NULL);
        return;
    }

    /* A new scene: its lights, actors and Link are new */
    if (gChaosState.place != gChaosInfo.places)
    {
        gChaosState.place = gChaosInfo.places;
        ChaosBase_NewScene();
        PackLib_NewScene();
        CALL_PARTS(newScene, NULL, NULL);
    }

    link = GET_PLAYER(play);
    gChaosState.ctrl = Chaos_Free(play, link);
    if (!link)
        return;
    /* Chaos Test Mode's picker, before the game and the effects read the pad */
    if (Chaos_TestMode() && Chaos_PackGet(CHAOS_PACK_TEST))
        Chaos_Picker()->update(play, link);

    if (gChaosState.ctrl)
    {
        /* The bar, in half frames, and Bribe's offer before the next effect */
        interval = (u32)gChaosState.config.interval * FPS * 2;
        step = Chaos_BarStep(play, link);
        gChaosState.timer = step < 0 && gChaosState.timer < (u32)-step ? 0 : gChaosState.timer + step;
        if (gChaosState.offerLeft)
            Chaos_OfferUpdate(play);
        else if (interval && gChaosState.timer >= interval)
            Chaos_Next(play);

        /* The meta effects' own timer: it waits while one of them lasts */
        slot = &gChaosState.slots[META_SLOT];
        if (gChaosState.config.metaInterval && !Chaos_TestMode() && slot->state != SLOT_TIMED && slot->state != SLOT_WAIT)
        {
            if (++gChaosState.metaTimer >= (u32)gChaosState.config.metaInterval * FPS)
            {
                gChaosState.metaTimer = 0;
                Chaos_Pick(play, 1, 0);
            }
            Chaos_MetaKeep();
        }

        /* The effects' time */
        for (int i = 0; i < ALL_SLOTS; ++i)
        {
            slot = &gChaosState.slots[i];
            if (slot->state == SLOT_FREE)
                continue;
            if (slot->age < 0xffff)
                slot->age++;
            if (slot->state == SLOT_WAIT)
            {
                if (Chaos_Fire(play, link, slot->effect))
                {
                    Chaos_Sound(play, slot->effect);
                    slot->state = SLOT_FLASH;
                    slot->age = 0;
                    if (Pack_Running(CHAOS_LATE_NOTICE) && i != META_SLOT)
                        slot->left += LATE_FRAMES;
                }
                continue;
            }
            if (slot->state != SLOT_TIMED)
                continue;
            /* Fight It Off: the others don't end by themselves (one that is done, Pack_End, still does) */
            if (slot->left > 1 && i != META_SLOT && Pack_Running(CHAOS_FIGHT_IT_OFF))
                continue;
            if (slot->left > 1 && i != META_SLOT && Chaos_Ask(play, META_HOLD, slot))
                continue;
            if (slot->left)
                slot->left--;
            if (slot->left || (i != META_SLOT && !(slot->marks & MARK_DONE) && Chaos_Ask(play, META_OVER, slot)))
                continue;
            Chaos_WillReturn(slot);
            ended = *slot;
            Chaos_End(play, slot);
            if (i != META_SLOT)
            {
                sMeta.ended++;
                Chaos_Ask(play, META_ENDED, &ended);
            }
            else if (slot->effect == CHAOS_DAM_BREAK)
                Chaos_DamBreaks(play);
        }
        Chaos_Aftershocks(play);
        gChaosState.ticks++;
    }

    if (gChaosParts[0])
        Chaos_Hits(play);
    /* The effects themselves: each checks whether the player has control */
    ChaosBase_Update(play, link);
    /* What happened this frame, once for every pack, and only while one is loaded */
    if (gChaosParts[0] || PackLib_Flying() || gChaosState.slots[META_SLOT].state == SLOT_TIMED)
        PackLib_Update(play, link);
    else
        PackLib_Idle();
    if (gChaosState.ctrl)
        Chaos_MetaUpdate(play, link);
    CALL_PARTS(update, play, link);
    PackLib_ApplyPush(link);
    Signs_End(play);
    gChaosState.health = gSave.info.playerData.health;
    Chaos_PackIdle();
}

/*
 * On screen: a bar at the top that fills up to the next effect, and the
 * effects on the right, each on its own panel with a bar of its time left
 * (art.c draws them)
 */
/* DVD Screensaver: the list's top left corner bounces off the edges (at a
 * width that fits the longest name) */
static void Chaos_Bounce(int* x, int* y)
{
    static s16 sX = 60;
    static s16 sY = 60;
    static s8 sDx = 2;
    static s8 sDy = 1;

    if (gChaosState.ctrl)
    {
        sX += sDx;
        sY += sDy;
        if (sX >= SCREEN_W - 170 || sX <= 8)
            sDx = -sDx;
        if (sY >= 240 - 8 - LIST_LINES * 21 || sY <= 10)
            sDy = -sDy;
    }
    *x = sX;
    *y = sY;
}

/* An effect's hint, from its middle left: text, with the font's button icons,
 * badges and the small stick between. Returns how wide it is; dl NULL: only that */
f32 Chaos_Hint(Gfx** dl, f32 x, f32 y, const char* hint, u32 rgba)
{
    static const u32 kColors[] = { 0xff4858ff, 0x40e860ff, 0xffd840ff, 0xf4f0e4ff };    /* ART_HEART... */
    char text[CHAOS_HINT_SIZE];
    f32 x0;
    int n;

    x0 = x;
    while (*hint)
    {
        if (*hint >= CHAOS_HINT_BADGE && *hint < CHAOS_HINT_BADGE + ARRAY_COUNT(kColors))
        {
            if (dl)
                Art_Badge(dl, *hint - CHAOS_HINT_BADGE, x + 5.f, y, 5.5f, kColors[*hint - CHAOS_HINT_BADGE]);
            x += 11.f;
            hint++;
        }
        else if (*hint == CHAOS_HINT_PAD)
        {
            if (dl)
                Signs_DrawStick(dl, x + 8.f, y, 8.f);
            x += 17.f;
            hint++;
        }
        else
        {
            n = 0;
            do
                text[n++] = *hint++;
            while (*hint && (*hint < CHAOS_HINT_BADGE || *hint >= ' '));
            text[n] = 0;
            if (dl)
                Art_Text(dl, x, y - HINT_SIZE * 0.5f, text, rgba, HINT_SIZE, ART_SHADOW);
            x += Art_TextWidth(text, HINT_SIZE);
        }
    }
    return x - x0;
}

/*
 * Time to the next effect: a bar across the top between a medal with the
 * sign of chaos and a stud, something bright running in it. It throbs when
 * the next one is about to come.
 */
#define BAR_X0          19.f            /* What fills */
#define BAR_X1          309.f
#define BAR_Y0          3.5f
#define BAR_Y1          8.5f

static void Chaos_DrawTimer(Gfx** dl)
{
    static const u32 kGlitches[GLITCH_KINDS] = { 0xa850ffff, 0xff5040ff, 0x4090ffff, 0x80808cff, 0xd0c040ff };
    u32 interval;
    u32 timer;
    u32 accent;
    const ChaosSlot* slot;
    f32 fill;
    f32 fill2;
    f32 end;
    f32 x;
    f32 beat;

    interval = (u32)gChaosState.config.interval * FPS * 2;
    timer = gChaosState.timer > interval ? interval : gChaosState.timer;
    /* Late Notice: where it was 10 seconds ago */
    if (interval && Pack_Running(CHAOS_LATE_NOTICE))
        timer = (timer + interval - LATE_FRAMES * 2 % interval) % interval;
    fill = interval ? (f32)timer / interval : 0.f;
    x = BAR_X0 + (BAR_X1 - BAR_X0) * fill;
    if (Pack_Running(CHAOS_SUDDEN_DEATH))
        accent = (gChaosState.ticks & 8) ? 0xff2828ff : 0xc01010ff;
    else if (Pack_Running(CHAOS_OVERDRIVE))
        accent = 0xff50a0ff;
    else if (Pack_Running(CHAOS_SLOWDOWN))
        accent = 0x4c8cffff;
    else if (Pack_Running(CHAOS_NO_CHAOS))
        accent = 0x70747cff;
    else if (Pack_Running(CHAOS_MOTION_METER))
        accent = 0x30d0a0ff;
    else if (Pack_Running(CHAOS_FEED_THE_CHAOS))
        accent = 0xffa030ff;
    else if (Pack_Running(CHAOS_BROKEN_TIMER))
        accent = kGlitches[sMeta.glitch];
    else if (Pack_Running(CHAOS_DAM_BREAK))
        accent = 0x40a0ffff;
    else
        accent = gChaosState.barColor ? gChaosState.barColor : 0xa850ffff;
    beat = 0.f;
    if (gChaosState.fed)
    {
        /* Fed: it flashes where it grew */
        beat = (f32)gChaosState.fed / FPS;
        Art_Glow(dl, x, 6.f, 12.f + 14.f * beat, 0xffe06000 | (u32)(0xc0 * beat));
        accent = Art_Shade(accent, 0.5f * beat);
    }
    else if (interval && !Pack_Running(CHAOS_NO_CHAOS) && timer + 3 * FPS * 2 > interval && !Pack_Running(CHAOS_BAR_BITES_BACK))
    {
        beat = 0.5f + 0.5f * Math_SinS((s16)(gChaosState.ticks * 0x1800));
        Art_Glow(dl, 10.f, 7.f, 17.f + 5.f * beat, (accent & 0xffffff00) | 0xa0);
        accent = Art_Shade(accent, 0.45f * beat);
    }
    Art_Panel(dl, 8.f, BAR_Y0 - 1.5f, 313.f, BAR_Y1 + 1.5f, 0x08060ef0, 0x1c1630f0, 0x9890b0e0);
    /* The Bar Bites Back: what filled it is out there. barFace: a pack fills it */
    if (x > BAR_X0 + 0.5f && !Pack_Running(CHAOS_BAR_BITES_BACK) && !gChaosState.barFace)
    {
        Art_Gradient(dl, BAR_X0, BAR_Y0, x, BAR_Y1, Art_Shade(accent, 0.2f), Art_Shade(accent, -0.5f));
        Art_Flow(dl, ART_LIQUID, BAR_X0, BAR_Y0, x, BAR_Y1, (f32)((-(int)gChaosState.ticks) & 31), 4.f, 1.f, (Art_Shade(accent, 0.6f) & 0xffffff00) | 0x70);
        Art_Fill(dl, BAR_X0, BAR_Y0, x, BAR_Y0 + 1.f, 0xffffff48);
    }
    /* Its quarters */
    for (int i = 1; i < 4; ++i)
        Art_Fill(dl, BAR_X0 + (BAR_X1 - BAR_X0) * i * 0.25f, BAR_Y0, BAR_X0 + (BAR_X1 - BAR_X0) * i * 0.25f + 1.f, BAR_Y1, 0x00000090);
    /* The meta effects' timer: a gold thread under the bar, with a star at its end. Full and bright while one lasts */
    if (gChaosState.config.metaInterval)
    {
        slot = &gChaosState.slots[META_SLOT];
        if (slot->state == SLOT_TIMED)
            fill2 = 1.f;
        else
            fill2 = (f32)gChaosState.metaTimer / ((u32)gChaosState.config.metaInterval * FPS);
        end = BAR_X0 + 4.f + (BAR_X1 - BAR_X0 - 8.f) * (fill2 > 1.f ? 1.f : fill2);
        Art_Panel(dl, BAR_X0 + 3.f, BAR_Y1 + 2.f, BAR_X1 - 3.f, BAR_Y1 + 5.f, 0x140c02e8, 0x2a1c06e8, 0);
        Art_Gradient(dl, BAR_X0 + 4.f, BAR_Y1 + 2.5f, end, BAR_Y1 + 4.5f, 0xffe890ff, 0xb07010ff);
        Art_Glow(dl, end, BAR_Y1 + 3.5f, slot->state == SLOT_TIMED ? 8.f : 5.f, 0xffd04090);
        Art_Icon(dl, ART_SPARK, end, BAR_Y1 + 3.5f, (gChaosState.ticks & 8) ? 4.5f : 3.5f, 0xfff4c0ff);
    }
    /* The stud at its end, the medal at its start */
    Art_Circle(dl, 312.f, 6.f, 4.6f, 0x9890b0ff);
    Art_Circle(dl, 312.f, 6.f, 3.5f, 0x181228ff);
    Art_Circle(dl, 312.f, 5.6f, 2.2f, fill >= 0.99f ? 0xffffffff : Art_Shade(accent, -0.2f));
    Art_Circle(dl, 11.f, 8.5f, 9.6f, 0x00000080);
    Art_Circle(dl, 10.f, 7.5f, 9.2f, 0x6c6488ff);
    Art_Circle(dl, 10.f, 7.1f, 8.4f, 0xd0c8e8ff);
    Art_Circle(dl, 10.f, 7.5f, 7.4f, 0x140e22ff);
    Art_Circle(dl, 10.f, 9.5f, 4.8f, Art_Shade(accent, -0.65f));
    Art_Glyph(dl, GLYPH_SWIRL, 10.f, 7.5f, 5.8f + beat * 0.8f, Art_Shade(accent, 0.4f));

    if (Pack_Running(CHAOS_NO_CHAOS))
    {
        /* Stopped: a pause sign where it stands */
        x = (x < 28.f) ? 28.f : (x > SCREEN_W - 22.f) ? SCREEN_W - 22.f : x;
        Art_Circle(dl, x, 6.f, 7.f, 0x181c28ff);
        Art_Ring(dl, x, 6.f, 7.f, 1.4f, 0xb0f0c0ff);
        Art_Fill(dl, x - 3.f, 2.5f, x - 1.f, 9.5f, 0xb0f0c0ff);
        Art_Fill(dl, x + 1.f, 2.5f, x + 3.f, 9.5f, 0xb0f0c0ff);
    }
    else if (Pack_Running(CHAOS_OVERDRIVE))
    {
        /* Racing: it burns at the front */
        Art_Glow(dl, x, 6.f, 13.f, 0xff8030b0);
        for (int i = 0; i < 4; ++i)
            Art_Icon(dl, ART_FLAME, x - i * 6.f, 4.f + ((gChaosState.ticks + i) & 1), 7.f - i, (i & 1) ? 0xffc040ff : 0xff7020ff);
    }
    else if (Pack_Running(CHAOS_BROKEN_TIMER))
    {
        /* Short circuits all over it */
        Art_Glow(dl, x, 6.f, 13.f, (accent & 0xffffff00) | 0xc0);
        for (int i = 0; i < 5; ++i)
            Art_Icon(dl, ART_SPARK, i ? Pack_RandF(BAR_X0, BAR_X1) : x, Pack_RandF(3.f, 9.f), Pack_RandF(3.f, 8.f), i & 1 ? 0xffffffd0 : (Art_Shade(accent, 0.5f) & 0xffffff00) | 0xd0);
    }
    else if (fill > 0.02f && !Pack_Running(CHAOS_BAR_BITES_BACK) && !gChaosState.barFace)
    {
        /* A spark where it is */
        Art_Glow(dl, x, 6.f, 9.f, (Art_Shade(accent, 0.5f) & 0xffffff00) | 0x90);
        Art_Icon(dl, ART_SPARK, x, 6.f, (gChaosState.ticks & 2) ? 7.f : 5.5f, 0xffffffd0);
    }
}

/* An effect in the list: its coin, its name on a plate, how long it lasts
 * along the plate's foot, and what to do on a tab beside it */
static f32 Chaos_DrawEntry(Gfx** dl, const ChaosSlot* slot, f32 x, f32 y)
{
    const char* name;
    u32 color;
    u32 accent;
    f32 end;
    f32 text;
    f32 hint;
    f32 slide;
    int fold;
    int meta;

    name = Chaos_Name(slot->effect);
    meta = Chaos_IsMeta(slot->effect);
    /* A new one slides in from the left */
    x += slot->age < 8 ? (8 - slot->age) * (8 - slot->age) * -2.6f : 0.f;
    text = x + 20.f;
    end = text + Art_TextWidth(name, TEXT_SIZE) + 6.f;
    /* Yellow when new, white while it lasts, blue once it happened */
    if (slot->age < NEW_FRAMES)
    {
        color = 0xffff70ff;
        accent = 0xffd040ff;
    }
    else if (meta)
    {
        color = 0xffeeb8ff;
        accent = 0xf0b030ff;
    }
    else if (slot->state == SLOT_TIMED)
    {
        /* Half Duration's and Double Duration's own colors on the time of the others */
        color = 0xffffffff;
        accent = Pack_Running(CHAOS_HALF_DURATION) ? 0x40e080ff : Pack_Running(CHAOS_DOUBLE_DURATION) ? 0xff7040ff : 0xa860ffff;
    }
    else
    {
        color = 0xa0e4ffff;
        accent = 0x50b0ffff;
    }
    /* Over a mini-game or another big box: the coin alone, its time under it */
    fold = x < 24.f && Art_UnderBox(end, y, y + 19.f);
    if (fold)
        end = x + 19.f;
    else if (slot->age < NEW_FRAMES)
        Art_Glow(dl, (x + end) * 0.5f, y + 9.f, (end - x) * 0.5f + 14.f, (accent & 0xffffff00) | (0x70 * (NEW_FRAMES - slot->age) / NEW_FRAMES));
    if (!fold)
    {
        /* A meta effect's plate is gold, with a second rim */
        if (meta)
            Art_Panel(dl, x + 6.5f, y - 0.5f, end + 1.5f, y + 19.5f, 0xffe080c0, 0x7a5010c0, 0);
        Art_Panel(dl, x + 8.f, y + 1.f, end, y + 18.f, meta ? 0x5a4010f0 : 0x2c2446d0, meta ? 0x1e1202f4 : 0x0a0714e0, (accent & 0xffffff00) | 0x98);
        Art_Text(dl, text, y + (slot->state == SLOT_TIMED ? 1.5f : 3.f), name, color, TEXT_SIZE, ART_SHADOW);
    }
    if (slot->state == SLOT_TIMED)
    {
        if (fold)
        {
            text = x + 1.f;
            end = x + 21.f;
            y += 4.f;
        }
        slide = (slot->marks & MARK_SECRET) ? 1.f : (f32)slot->left / (slot->total ? slot->total : 1);
        hint = text + (end - 5.f - text) * slide;
        /* Its last seconds blink */
        if (slot->left < 5 * FPS && (slot->left & 8) && !(slot->marks & MARK_SECRET))
            accent = 0xff6060ff;
        Art_Fill(dl, text - 1.f, y + 14.f, end - 4.f, y + 16.5f, 0x000000b0);
        Art_Gradient(dl, text - 1.f, y + 14.f, hint, y + 16.5f, Art_Shade(accent, 0.5f), Art_Shade(accent, -0.2f));
        if (slot->marks & MARK_SECRET)
        {
            /* Who knows? */
            Art_Flow(dl, ART_LIQUID, text - 1.f, y + 14.f, hint, y + 16.5f, (f32)(gChaosState.ticks & 31), 0.f, 1.f, 0xffffffa0);
            Art_Text(dl, (text + hint) * 0.5f - Art_TextWidth("???", 9.f) * 0.5f, y + 10.f, "???", 0xffff90ff, 9.f, ART_OUTLINE);
        }
        else
            Art_Glow(dl, hint, y + 15.f, 3.5f, (Art_Shade(accent, 0.7f) & 0xffffff00) | 0xc0);
        if (fold)
            y -= 4.f;
    }
    Chaos_Coin(dl, name, x + 9.f, y + 9.5f, 9.f, accent);
    /* Its hint, on a tab of its own that comes out from behind the name */
    if (name[CHAOS_NAME_SIZE] && slot->age > 4 && !fold)
    {
        hint = Chaos_Hint(NULL, 0.f, 0.f, name + CHAOS_NAME_SIZE, 0);
        slide = slot->age < 12 ? (12 - slot->age) * (12 - slot->age) * -0.6f : 0.f;
        Art_Panel(dl, end + 1.f, y + 3.f, end + 9.f + hint + slide, y + 16.f, 0x453868c0, 0x181034d0, (accent & 0xffffff00) | 0x58);
        if (slide > -4.f)
            Chaos_Hint(dl, end + 5.f, y + 9.5f, name + CHAOS_NAME_SIZE, 0xece4ffff);
        end += 9.f + hint;
    }
    return end;
}

/* Bribe's offer, under the bar: the effect about to come, what it costs to
 * send it away, and the time to decide. L held fills it with gold */
static void Chaos_DrawOffer(Gfx** dl)
{
    const char* name;
    char price[8];
    f32 x0;
    f32 x1;
    f32 w;
    f32 x;
    u32 n;
    int len;
    int poor;

    name = Chaos_Name(gChaosState.offer);
    poor = gSave.info.playerData.rupees < gChaosState.price;
    n = gChaosState.price;
    len = (n >= 100) ? 3 : 2;
    price[len] = 0;
    for (int i = len - 1; i >= 0; --i, n /= 10)
        price[i] = '0' + n % 10;
    w = Art_TextWidth(name, 15.f) + 34.f;
    if (w < 112.f)
        w = 112.f;
    x0 = 160.f - w * 0.5f;
    x1 = 160.f + w * 0.5f;
    Art_Glow(dl, 160.f, 42.f, w * 0.6f, 0xffb02050);
    Art_Panel(dl, x0, 20.f, x1, 60.f, 0x3a2c10f0, 0x140c04f8, 0xf0c050ff);
    Chaos_Coin(dl, name, x0 + 14.f, 32.f, 9.f, 0xf0c050ff);
    Art_Text(dl, x0 + 27.f, 24.f, name, 0xffffffff, 15.f, ART_SHADOW);
    /* The price, and the gold that fills it */
    Art_Fill(dl, x0 + 5.f, 41.f, x1 - 5.f, 55.f, 0x00000090);
    if (gChaosState.paying)
        Art_Gradient(dl, x0 + 5.f, 41.f, x0 + 5.f + (w - 10.f) * gChaosState.paying / PAY_FRAMES, 55.f, 0xffe070ff, 0xb07810ff);
    x = 160.f - (Art_TextWidth("Hold " ART_L " to pay ", 12.f) + Art_TextWidth(price, 12.f) + 14.f) * 0.5f;
    Art_Text(dl, x, 42.f, "Hold " ART_L " to pay ", poor ? 0xb0a090ff : 0xffffffff, 12.f, ART_SHADOW);
    x += Art_TextWidth("Hold " ART_L " to pay ", 12.f);
    Art_Text(dl, x, 42.f, price, poor ? 0xff6050ff : 0x80ff90ff, 12.f, ART_SHADOW);
    Art_Badge(dl, ART_RUPEE, x + Art_TextWidth(price, 12.f) + 8.f, 48.f, 5.5f, 0x40e860ff);
    /* The time left */
    Art_Fill(dl, x0 + 5.f, 56.f, x0 + 5.f + (w - 10.f) * gChaosState.offerLeft / OFFER_FRAMES, 58.f, 0xff7040ff);
}

/* Chaos Channel Surfing: static between two channels, then the new one's number */
static void Chaos_DrawChannel(Gfx** dl)
{
    static const char kDigits[] = "0123456789";
    char text[6];
    f32 y;
    u32 gray;

    if (gChaosState.zap)
    {
        Art_Fill(dl, 0.f, 0.f, 320.f, 240.f, 0x18181cc0);
        for (int i = 0; i < 3; ++i)
            Art_Flow(dl, ART_CELLS, 0.f, 0.f, 320.f, 240.f, Pack_RandF(0.f, 32.f), Pack_RandF(0.f, 32.f), 0.5f + 0.35f * i, 0xffffff78);
        for (int i = 0; i < 14; ++i)
        {
            y = Pack_RandF(0.f, 236.f);
            gray = 0x60 + Pack_Rand(0x9f);
            Art_Fill(dl, 0.f, y, 320.f, y + Pack_RandF(1.f, 7.f), (gray << 24) | (gray << 16) | (gray << 8) | 0x90);
        }
    }
    memcpy(text, "CH ", 3);
    text[3] = kDigits[gChaosState.channel / 10 % 10];
    text[4] = kDigits[gChaosState.channel % 10];
    text[5] = 0;
    if (gChaosState.channel && (gChaosState.zap || gChaosState.suddenLeft > CHANNEL_STEP - 2 * FPS))
        Art_Text(dl, 250.f, 60.f, text, 0x50ff60ff, 22.f, ART_OUTLINE);
}

static void Chaos_DrawList(PlayState* play, Gfx** dlp)
{
    const ChaosPart* test;
    Gfx* dl;
    ChaosSlot* slot;
    ChaosSlot late;
    int lines;
    int listX;
    int y;

    dl = *dlp;
    if (Pack_Running(CHAOS_CHANNEL_SURFING))
        Chaos_DrawChannel(&dl);
    if (!gChaosState.barHidden)
        Chaos_DrawTimer(&dl);
    test = Chaos_Picker();
    if (test)
        test->drawUnder(play, &dl);

    /* The effects */
    listX = LIST_X;
    y = LIST_Y;
    if (Pack_Running(CHAOS_DVD_SCREENSAVER))
        Chaos_Bounce(&listX, &y);
    lines = 0;
    /* The meta effect first, apart from the others */
    slot = &gChaosState.slots[META_SLOT];
    if (slot->state != SLOT_FREE)
    {
        PackLib_NameAt(lines++, y, Chaos_DrawEntry(&dl, slot, listX, y));
        y += 25;
    }
    for (int i = 0; i < SLOTS && lines < LIST_LINES; ++i)
    {
        slot = &gChaosState.slots[i];
        if (slot->state == SLOT_FREE)
            continue;
        /* Late Notice: not yet */
        late = *slot;
        if (Pack_Running(CHAOS_LATE_NOTICE))
        {
            if (slot->state != SLOT_FLASH && slot->age < LATE_FRAMES)
                continue;
            if (slot->state == SLOT_FLASH && slot->left > FLASH_FRAMES)
                continue;
            late.age = slot->state == SLOT_FLASH ? FLASH_FRAMES - slot->left : slot->age - LATE_FRAMES;
        }
        PackLib_NameAt(lines++, y, Chaos_DrawEntry(&dl, &late, listX, y));
        y += 22;
    }
    for (; lines < LIST_LINES; ++lines)
        PackLib_NameAt(lines, 0, -400);
    *dlp = dl;
}

static u8 sHud;     /* This frame has a HUD: no text box, photo or cutscene */

/* Drawn into the opaque display list's buffer and called from the overlay's,
 * as the wisps' names are (multi_pos.c): the overlay buffer is small and the
 * game's HUD and text boxes need it. First what goes under the game's HUD
 * (its drawing hasn't begun): tints, darkness, snow */
static void Chaos_DrawUnder(PlayState* play)
{
    Gfx* polyOpa;
    Gfx* dl;

    Room_Begin(play);
    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    PackLib_HudSetup(play, &dl);

    ChaosBase_DrawUnder(play, &dl);
    CALL_PARTS(drawUnder, play, &dl);
    PackLib_HudEnd(&dl);

    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
    Room_End(play);
}

/* Over everything the game drew, its HUD too: the packs' screens, then the
 * timer and the list, which stay readable on top of them */
static void Chaos_DrawHud(PlayState* play)
{
    const ChaosPart* test;
    Gfx* polyOpa;
    Gfx* dl;

    Room_Begin(play);
    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    if (gChaosParts[0] || PackLib_Flying())
    {
        /* What the signs and the floating words show, then each pack's own */
        PackLib_HudSetup(play, &dl);
        Signs_DrawHud(play, &dl);
        PackLib_DrawFloats(play, &dl);
        for (int i = 0; i < CHAOS_PACKS; ++i)
        {
            if (!sPacks[i].parts || !Room_Has(play, dl, ROOM_HUD))
                continue;
            PackLib_HudSetup(play, &dl);
            for (const ChaosPart* const* p = sPacks[i].parts; *p; ++p)
            {
                if ((*p)->drawHud)
                    (*p)->drawHud(play, &dl);
            }
        }
    }
    PackLib_HudSetup(play, &dl);
    if (!Pack_Running(CHAOS_HIDDEN_CHAOS) && !PackLib_FullScreen())
    {
        Chaos_DrawList(play, &dl);
        if (gChaosState.offerLeft)
            Chaos_DrawOffer(&dl);
    }
    Room_Keep(0);
    test = Chaos_Picker();
    if (test && (!gChaosState.picker.open || Room_Has(play, dl, ROOM_PICKER)))
        test->drawHud(play, &dl);
    PackLib_HudEnd(&dl);

    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
    Room_End(play);
}

static void Chaos_ModDraw(PlayState* play, int hud)
{
    ChaosSlot* slot;

    gChaosInfo.hudHidden = 0;
    Room_NewFrame(play);
    if (gChaosState.picker.open)
        Room_Keep(ROOM_PICKER);
    if (play->pauseCtx.state)
        return;

    gChaosState.barHidden = gChaosState.barFace = 0;
    gChaosState.barColor = 0;
    /* The camera's view first, then what changes only for the picture */
    CALL_PARTS(view, play, NULL);
    CALL_PARTS(preDraw, play, NULL);

    /* Listed effects that happened once go away after a while (counted here,
     * as they also go away during text boxes) */
    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        slot = &gChaosState.slots[i];
        if (slot->state == SLOT_FLASH)
        {
            if (slot->left)
                slot->left--;
            if (!slot->left)
                slot->state = SLOT_FREE;
        }
    }

    /* The drawing helpers (art.c): a new frame's letters */
    Art_NewFrame();
    sHud = hud && !Player_InCsMode(play);
    Chaos_DrawUnder(play);
}

static void Chaos_ModPostDraw(PlayState* play)
{
    int n;

    /* While what the packs changed for the picture still holds: the camera
     * they project with is this frame's */
    if (sHud && !play->pauseCtx.state)
        Chaos_DrawHud(play);
    sHud = 0;
    PackLib_ShowHud(play);
    /* What was changed only for the picture goes back, paused or not: the
     * last part first, as they changed things in order (one may have kept
     * what another had put in its place). The Basic pack, last, draws its
     * screen effects over the others' */
    Room_Begin(play);
    for (n = 0; gChaosParts[n]; ++n)
        ;
    while (n--)
    {
        if (gChaosParts[n]->postDraw)
            gChaosParts[n]->postDraw(play);
    }
    /* The white flash, over everything */
    if (!play->pauseCtx.state)
        ChaosBase_PostDraw(play);
    Room_End(play);
    Room_EndFrame();
}

static const ChaosApi kChaosApi = {
    Chaos_ModUpdate,
    Chaos_ModDraw,
    Chaos_ModPostDraw,
    ChaosBase_Limb,
};

/* Type 0x11: the Chaos module for src/common/chaos.c, not an actor (lib/combo/randomizer/custom-chaos.ts, which reads kPackOf) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x11 }, (u32)kPackOf, (void*)&kChaosApi };
