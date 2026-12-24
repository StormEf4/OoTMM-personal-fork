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
 * out of the payload, and src/common/chaos.c loads it once per boot, in seeds
 * with Chaos Mode on, and calls it through kChaosApi at the end of this file.
 * Being an overlay, it can't hold asm patches or exported symbols: those stay
 * in the payload.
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

#define FLASH_FRAMES    (3 * FPS)       /* How long an effect that happens once stays listed */
#define NEW_FRAMES      FPS             /* An effect is listed in yellow for its first second */
#define OVERDRIVE       3               /* "Chaos Overdrive": the timer runs this many times faster */
#define SUDDEN_STEP     (5 * FPS)       /* "Sudden Death": an effect every 5 seconds... */
#define SUDDEN_LENGTH   (5 * FPS)       /* ...lasting 5 seconds */
#define EXTEND_FRAMES   (30 * FPS)      /* "Extend" */

#define SCREEN_W        320
#define LIST_X          6               /* Left edge of the list of effects... */
#define LIST_Y          56              /* ...under the hearts and the magic meter, clear of the buttons */
#define LIST_LINES      7
#define TEST_HINT_FRAMES    (10 * FPS)  /* "hold L" shown this long in each new place */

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
    [CHAOS_OVERDRIVE]           = { F_TIMED,          G_CHAOS_SPEED },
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
    [CHAOS_DOUBLE_TROUBLE]      = { F_TOP,            G_NONE },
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
    [CHAOS_TRIPLE_TROUBLE]      = { F_TOP,            G_NONE },
    [CHAOS_SLOWDOWN]            = { F_TIMED,          G_CHAOS_SPEED },
    [CHAOS_INSTANT_CHAOS]       = { 0,                G_NONE },
    [CHAOS_ENCORE]              = { 0,                G_NONE },
    [CHAOS_EXTEND]              = { 0,                G_NONE },
    [CHAOS_CLEAN_SLATE]         = { 0,                G_NONE },
    [CHAOS_HIDDEN_CHAOS]        = { F_TIMED,          G_NONE },
    [CHAOS_REROLL]              = { 0,                G_NONE },
    [CHAOS_SUDDEN_DEATH]        = { F_TIMED | F_TOP,  G_NONE },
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
    [CHAOS_DVD_SCREENSAVER]     = { F_TIMED,          G_NONE },
    [CHAOS_ROLL_CREDITS]        = { F_TIMED,          G_NONE },
    [CHAOS_BULLET_TIME]         = { F_TIMED,          G_SPEED },
    [CHAOS_FAKE_TELEPORT]       = { F_TIMED,          G_FAKE },
    [CHAOS_PAUSE]               = { F_SAFE,           G_NONE },
    [CHAOS_NO_CHAOS]            = { F_TIMED,          G_CHAOS_SPEED },
    [CHAOS_HALF_DURATION]       = { F_TIMED,          G_DURATION },
    [CHAOS_DOUBLE_DURATION]     = { F_TIMED,          G_DURATION },
    [CHAOS_DOOMSDAY]            = { F_TIMED,          G_LIGHT },
    [CHAOS_RE_INVOKE]           = { 0,                G_NONE },    /* The third list (packs Fun...) */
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
};

ChaosState gChaosState;

static void Chaos_Pick(PlayState* play, int nested, u16 frames);
static void Chaos_Sound(PlayState* play, int effect);

/*
 * Effect packs: each one is loaded, into the custom heap, only while one of
 * its effects is on (or waiting), and freed a little after the last one
 * ends. Each effect is in one pack (kPackOf, from chaos_packs.h), but for
 * those this module does itself (CHAOS_PACK_NONE).
 *
 * Room left for the rest of the game when a pack loads: in MM the custom heap
 * is 256 KB (the module takes about 95 of it, and the randomizer's own things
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

#define PACK_OF(effect, pack)   [(effect)] = (pack),
static const u8 kPackOf[CHAOS_MAX] = {
#include "chaos_packs.h"
};
#undef PACK_OF

static struct
{
    void*               ram;
    const ChaosPackApi* api;
    u8                  idle;   /* Frames with none of its effects on */
}
sPacks[CHAOS_PACKS];

static const ChaosCore kChaosCore = {
    &gChaosState,
    ChaosBase_Fling,
    ChaosBase_SafeFall,
    ChaosBase_Flash,
    &kChaosPackLib,
};

/* An effect of Custom_Chaos_BasicWorld that another pack does in one game,
 * where that game has nothing of its own to do it with: Ocarina of Time has
 * no bees and Majora's Mask no Arwing (Custom_Chaos_DareGear/crossover.c
 * builds them) */
#if defined(GAME_OOT)
# define PACK_BORROWED      CHAOS_BEES
#else
# define PACK_BORROWED      CHAOS_ARWING
#endif

static int Chaos_PackOf(int effect)
{
    if (effect == PACK_BORROWED)
        return CHAOS_PACK_DARE_GEAR;
    if (effect < CHAOS_MAX && kPackOf[effect] != CHAOS_PACK_NONE)
        return kPackOf[effect];
    return -1;
}

const ChaosPackApi* ChaosFx_Pack(int pack)
{
    return sPacks[pack].api;
}

/* The effect's pack is loaded (or it needs none) */
/* A loaded pack none of whose effects is on, and that is busy with nothing */
static int Chaos_PackUnused(int i)
{
    for (int j = 0; j < SLOTS; ++j)
    {
        ChaosSlot* s = &gChaosState.slots[j];
        if ((s->state == SLOT_TIMED || s->state == SLOT_WAIT) && Chaos_PackOf(s->effect) == i)
            return 0;
    }
    return !sPacks[i].api->busy();
}

static void Chaos_PackUnload(int i)
{
    sPacks[i].api = NULL;
    free(sPacks[i].ram);
    sPacks[i].ram = NULL;
}

static int Chaos_PackLoad(int effect)
{
    ChaosPackInfo* info;
    u32 size;
    u32 reserve;
    int i;

    i = Chaos_PackOf(effect);
    if (i < 0 || sPacks[i].api)
        return 1;
    info = &gChaosPacks[i];
    if (!info->vramStart)
        return 0;
    /* Nothing is lost if there's no room: another effect is picked. It
     * leaves room for what the game itself loads there (the enemy
     * randomizer's memory, the other game's items). Packs waiting to be
     * freed (none of their effects on for a few frames) make room at once */
    size = info->vramEnd - info->vramStart;
    /* (More than an eighth of a pack is its relocations, gone once it's loaded) */
    reserve = PACK_RESERVE - size / 8;
    sPacks[i].ram = mallocWithReserve(size, reserve);
    if (!sPacks[i].ram)
    {
        K3_ModelsFree(PACK_SAFE_FRAMES);
        sPacks[i].ram = mallocWithReserve(size, reserve);
    }
    for (int j = 0; !sPacks[i].ram && j < CHAOS_PACKS; ++j)
    {
        if (sPacks[j].api && sPacks[j].idle >= PACK_SAFE_FRAMES && Chaos_PackUnused(j))
        {
            Chaos_PackUnload(j);
            sPacks[i].ram = mallocWithReserve(size, reserve);
        }
    }
    if (!sPacks[i].ram)
        return 0;
    Overlay_LoadTrim(info->vromStart, info->vromEnd, info->vramStart, info->vramEnd, sPacks[i].ram);
    sPacks[i].api = (const ChaosPackApi*)((u32)sPacks[i].ram + (info->api - info->vramStart));
    sPacks[i].idle = 0;
    sPacks[i].api->init(&kChaosCore);
    return 1;
}

static int Chaos_PacksLoaded(void)
{
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            return 1;
    }
    return 0;
}

/* Packs none of whose effects is on go away after a while, and models no longer drawn */
static void Chaos_PackIdle(void)
{
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (!sPacks[i].api)
            continue;
        if (!Chaos_PackUnused(i))
        {
            sPacks[i].idle = 0;
            continue;
        }
        if (++sPacks[i].idle >= PACK_IDLE_FRAMES)
            Chaos_PackUnload(i);
    }
    K3_ModelsFree(PACK_IDLE_FRAMES);
}

static void Chaos_Refresh(void)
{
    for (int i = 0; i < CHAOS_WORDS; ++i)
        gChaosState.running[i] = 0;
    for (int i = 0; i < SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED)
            gChaosState.running[s->effect >> 5] |= 1u << (s->effect & 31);
    }
}

static int Chaos_Listed(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
    {
        if (gChaosState.slots[i].state != SLOT_FREE && gChaosState.slots[i].effect == effect)
            return 1;
    }
    return 0;
}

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
static void Chaos_End(PlayState* play, ChaosSlot* slot)
{
    int effect;

    effect = slot->effect;
    slot->state = SLOT_FREE;
    Chaos_Refresh();

    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->end(play, effect);
    }
    ChaosBase_End(play);
}

static int Chaos_Allowed(int effect)
{
    return (gChaosState.config.effects[effect >> 5] >> (effect & 31)) & 1;
}

/* The effect can do something here and now (its switch on the Chaos page aside) */
static int Chaos_CanRun(PlayState* play, int effect)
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
        return gChaosState.lastEffect < CHAOS_MAX && gChaosState.lastEffect != CHAOS_ENCORE && Chaos_Allowed(gChaosState.lastEffect);
    case CHAOS_EXTEND:
    case CHAOS_CLEAN_SLATE:
    case CHAOS_REROLL:
        return Chaos_TimedCount() > 0;
    case CHAOS_RE_INVOKE:
        return gChaosState.history[0] < CHAOS_MAX;
    }

    return ChaosBase_CanPick(play, effect);
}

static int Chaos_CanPick(PlayState* play, int effect, int nested)
{
    if (!Chaos_Allowed(effect) || Chaos_Listed(effect))
        return 0;
    if (nested && (kChaosEffects[effect].flags & F_TOP))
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

/* frames: how long a timed effect lasts, 0 for its length on the Chaos page */
static void Chaos_Start(PlayState* play, int effect, u16 frames)
{
    ChaosSlot* slot;
    int pack;

    /* An effect of a pack there's no room for doesn't happen */
    if (!Chaos_PackLoad(effect))
        return;
    pack = Chaos_PackOf(effect);

    if (effect != CHAOS_ENCORE && effect != CHAOS_RE_INVOKE)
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

    slot = Chaos_FreeSlot();
    if (!slot)
        return;
    if (slot->state == SLOT_TIMED)
        Chaos_End(play, slot);

    slot->effect = effect;
    slot->age = 0;
    if (kChaosEffects[effect].flags & F_TIMED)
    {
        if (!frames)
        {
            u16 seconds = gChaosState.config.length[effect];

            /* The app allows 1 to 600 seconds (600 * FPS still fits in a u16) */
            if (seconds < 1)
                seconds = 1;
            if (seconds > 600)
                seconds = 600;
            frames = seconds * FPS;
            if (Pack_Running(CHAOS_HALF_DURATION) && effect != CHAOS_HALF_DURATION && effect != CHAOS_DOUBLE_DURATION)
                frames = (frames + 1) / 2;
            else if (Pack_Running(CHAOS_DOUBLE_DURATION) && effect != CHAOS_HALF_DURATION && effect != CHAOS_DOUBLE_DURATION)
                frames *= 2;
        }
        slot->state = SLOT_TIMED;
        slot->total = slot->left = frames;
        Chaos_Refresh();

        if (pack >= 0)
            sPacks[pack].api->start(play, effect);
        Chaos_Sound(play, effect);
    }
    else
    {
        slot->state = SLOT_WAIT;
        slot->total = slot->left = FLASH_FRAMES;
    }
}

/* The pack's own check, with the pack loaded (it stays loaded a while if the
 * effect can't be picked after all) */
static int Chaos_PackCanPick(PlayState* play, int effect)
{
    int pack;

    pack = Chaos_PackOf(effect);
    if (pack < 0)
        return 1;
    return Chaos_PackLoad(effect) && sPacks[pack].api->canPick(play, effect);
}

static void Chaos_Pick(PlayState* play, int nested, u16 frames)
{
    u32 list[CHAOS_WORDS];
    int count;
    int n;
    int i;

    bzero(list, sizeof(list));
    count = 0;
    for (i = 0; i < CHAOS_MAX; ++i)
    {
        if (Chaos_CanPick(play, i, nested))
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
        {
            Chaos_Start(play, i, frames);
            return;
        }
        list[i >> 5] &= ~(1u << (i & 31));
    }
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
static u8   sNameGlyph[NAME_CACHE];     /* What kind of effect it is (GLYPH_*): the entry's last byte */
static u8   sNameNext;

static const char* Chaos_Name(int effect)
{
    char* text;
    int i;

    for (i = 0; i < NAME_CACHE; ++i)
    {
        if (sNameOf[i] == effect + 1)
            return sNameText[i];
    }
    i = sNameNext;
    sNameNext = (u8)((sNameNext + 1) % NAME_CACHE);
    text = sNameText[i];
    comboDmaLoadFilePartial(text, CHAOS_NAMES_VROM, effect * NAME_ENTRY, NAME_ENTRY);
    text[CHAOS_NAME_SIZE - 1] = 0;
    sNameGlyph[i] = (u8)text[NAME_ENTRY - 1] % GLYPH_MAX;
    text[NAME_ENTRY - 1] = 0;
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
 * in the ROM too, after all the names. Read with its 7 neighbors, a whole
 * line of the cache. Link's own voice (VOICE_LINK) is the one he has now */
static void Chaos_Sound(PlayState* play, int effect)
{
    u16 ids[8] ALIGNED(16);
    u16 sfx;

    comboDmaLoadFilePartial(ids, CHAOS_NAMES_VROM, CHAOS_MAX * NAME_ENTRY + (effect & ~7) * 2, sizeof(ids));
    sfx = ids[effect & 7];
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
static void Chaos_Coin(Gfx** dl, const char* name, f32 x, f32 y, f32 r, u32 rim)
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
 * Test Mode ("Chaos Test Mode" next to Chaos Mode in the app): the timer never
 * picks an effect on its own, and holding L opens a list of every effect, to
 * run any one of them (even one switched off on the Chaos page) and end them
 */
#define TEST_BUTTONS    (L_TRIG | A_BUTTON | B_BUTTON | U_JPAD | D_JPAD | L_JPAD | R_JPAD)
#define TEST_NOTE       (2 * FPS)       /* How long "Started" / "Can't run here now" shows */
#define TEST_FIRST      8               /* A D-pad direction held: frames to the first repeat... */
#define TEST_AGAIN      2               /* ...and between the next ones */
#define TEST_LINES      7               /* Effects shown, the chosen one in the middle */
#define TEST_X          16
#define TEST_Y          42
#define TEST_LINE       14
#define TEST_W          236
#if defined(GAME_OOT)
# define TEST_NOTE_Y    222             /* The note: at the bottom, clear of the rupees and the minimap */
#else
# define TEST_NOTE_Y    224             /* ...and of the clock */
#endif


static struct
{
    u16     cursor;
    u16     noteEffect;
    u8      open;
    u8      noteLeft;
    u8      noteBad;
    u8      held;
}
sTest;

static int Chaos_TestMode(void)
{
    return Config_Flag(CFG_CUSTOM_CHAOS_TEST_MODE);
}

static void Chaos_TestNote(int effect, int bad)
{
    sTest.noteEffect = effect;
    sTest.noteBad = bad;
    sTest.noteLeft = TEST_NOTE;
}

/* Chaos_Start took it (it may not: no room for its pack) */
static int Chaos_TestStarted(int effect)
{
    ChaosSlot* s;

    for (int i = 0; i < SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if ((s->state == SLOT_TIMED || s->state == SLOT_WAIT) && s->effect == effect && s->age == 0)
            return 1;
    }
    return 0;
}

static void Chaos_TestRun(PlayState* play)
{
    int effect;

    effect = sTest.cursor;
    if (!gChaosState.ctrl || !Chaos_CanRun(play, effect) || !Chaos_PackCanPick(play, effect))
    {
        Chaos_TestNote(effect, 1);
        PlaySound(0x4806);     /* NA_SE_SY_ERROR */
        return;
    }
    Chaos_Start(play, effect, 0);
    Chaos_TestNote(effect, !Chaos_TestStarted(effect));
    PlaySound(0x4808);         /* NA_SE_SY_DECIDE */
}

/* Every effect in play ends (one waiting to happen never does) */
static void Chaos_TestStop(PlayState* play)
{
    ChaosSlot* s;

    for (int i = 0; i < SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED)
            Chaos_End(play, s);
        else
            s->state = SLOT_FREE;
    }
    Chaos_Refresh();
    PlaySound(0x480a);         /* NA_SE_SY_CANCEL */
}

/* Before the game and the effects read the pad: while L is held the picker
 * has L, A, B and the D-pad to itself. It opens even while Link isn't free
 * (knocked down, shocked, dead, in a text box), so B can always end what's
 * running; A only starts an effect while he is free */
static void Chaos_TestUpdate(PlayState* play)
{
    Input* input;
    u16 cur;
    u16 press;
    int step;

    if (sTest.noteLeft)
        sTest.noteLeft--;
    input = &play->state.input[0];
    cur = input->cur.button;
    press = input->press.button;
    sTest.open = (cur & L_TRIG) && !play->transitionTrigger && !play->transitionMode;
    if (!sTest.open)
    {
        sTest.held = 0;
        return;
    }
    input->cur.button &= ~TEST_BUTTONS;
    input->press.button &= ~TEST_BUTTONS;
    input->rel.button &= ~TEST_BUTTONS;

    /* Up and down: one effect; left and right: ten. Held, it repeats */
    step = 0;
    if (cur & (U_JPAD | D_JPAD | L_JPAD | R_JPAD))
    {
        if (press & (U_JPAD | D_JPAD | L_JPAD | R_JPAD))
            sTest.held = TEST_FIRST;
        else if (sTest.held)
            sTest.held--;
        if ((press & (U_JPAD | D_JPAD | L_JPAD | R_JPAD)) || !sTest.held)
        {
            if (!sTest.held)
                sTest.held = TEST_AGAIN;
            if (cur & U_JPAD)
                step = -1;
            else if (cur & D_JPAD)
                step = 1;
            else if (cur & L_JPAD)
                step = -10;
            else
                step = 10;
        }
    }
    else
        sTest.held = 0;
    if (step)
    {
        sTest.cursor = (u16)((sTest.cursor + step + CHAOS_MAX) % CHAOS_MAX);
        PlaySound(0x4809);     /* NA_SE_SY_CURSOR */
    }
    if (press & A_BUTTON)
        Chaos_TestRun(play);
    else if (press & B_BUTTON)
        Chaos_TestStop(play);
}

static void Chaos_TestNumber(char* buf, int n)
{
    char tmp[6];
    int len;

    len = 0;
    do
    {
        tmp[len++] = '0' + n % 10;
        n /= 10;
    }
    while (n && len < 5);
    while (len)
        *buf++ = tmp[--len];
    *buf = 0;
}

static f32 Chaos_Hint(Gfx** dl, f32 x, f32 y, const char* hint, u32 rgba);

/* A scroll bar standing at x, its handle `at` (0 to 1) of the way down */
static void Chaos_Rail(Gfx** dl, f32 x, f32 y0, f32 y1, f32 at, u32 rgba)
{
    Art_Panel(dl, x - 1.5f, y0, x + 1.5f, y1, 0x000000b0, 0x18142490, 0);
    y0 += (y1 - y0 - 16.f) * at;
    Art_Panel(dl, x - 2.f, y0, x + 2.f, y0 + 16.f, Art_Shade(rgba, 0.4f), Art_Shade(rgba, -0.3f), 0);
}

/* The list (numbers as on the Chaos page's order, from 1), and the note */
static void Chaos_TestDraw(Gfx** dlp)
{
    Gfx* dl;
    char line[16];
    const char* name;
    const char* note;
    int effect;
    f32 x;
    f32 y;
    f32 slide;
    f32 w;
    u32 color;

    dl = *dlp;
    if (sTest.open)
    {
        Draw_Init2D(&dl);
        Art_Panel(&dl, TEST_X - 6.f, TEST_Y - 6.f, TEST_X + TEST_W + 6.f, TEST_Y + (TEST_LINES + 2) * TEST_LINE + 24.f, 0x2c2048f0, 0x0c0816f8, 0xa070ffff);
        /* Its title, and how far down the list this is */
        Art_Glyph(&dl, GLYPH_SWIRL, TEST_X + 10.f, TEST_Y + 6.f, 6.5f, 0xd0a0ffff);
        Art_Text(&dl, TEST_X + 21.f, TEST_Y - 2.f, "CHAOS TEST", 0xff90ffff, 15.f, ART_TITLE);
        Chaos_TestNumber(line, sTest.cursor + 1);
        Art_Text(&dl, TEST_X + TEST_W - 42.f - Art_TextWidth(line, 11.f), TEST_Y + 1.f, line, 0xffff80ff, 11.f, ART_SHADOW);
        Chaos_TestNumber(line, CHAOS_MAX);
        Art_Text(&dl, TEST_X + TEST_W - 38.f, TEST_Y + 1.f, "/", 0xa090c0ff, 11.f, ART_SHADOW);
        Art_Text(&dl, TEST_X + TEST_W - 31.f, TEST_Y + 1.f, line, 0xa090c0ff, 11.f, ART_SHADOW);
        Art_Gradient(&dl, TEST_X, TEST_Y + 14.f, TEST_X + TEST_W, TEST_Y + 15.f, 0xa070ff90, 0xa070ff90);
        /* The chosen one's row */
        y = TEST_Y + 3.f + (TEST_LINES / 2 + 1) * TEST_LINE;
        Art_Panel(&dl, TEST_X - 1.f, y - 1.f, TEST_X + TEST_W - 8.f, y + TEST_LINE, 0x9458ffe8, 0x4a2098f0, 0xe0c0ffd0);
        for (int i = 0; i < TEST_LINES; ++i)
        {
            effect = (sTest.cursor + i - TEST_LINES / 2 + CHAOS_MAX) % CHAOS_MAX;
            Chaos_TestNumber(line, effect + 1);
            name = Chaos_Name(effect);
            if (effect == sTest.cursor)
                color = 0xffff80ff;
            else if (Chaos_Allowed(effect))
                color = 0xf0ecffff;
            else
                color = 0x908ca0ff;     /* Switched off on the Chaos page (A still runs it) */
            y = TEST_Y + 3.f + (i + 1) * TEST_LINE;
            Art_Text(&dl, TEST_X + 22.f - Art_TextWidth(line, 10.f), y + 1.f, line, (color & 0xffffff00) | 0x98, 10.f, ART_SHADOW);
            Chaos_Coin(&dl, name, TEST_X + 32.f, y + 6.5f, 6.4f, effect == sTest.cursor ? 0xffe080ff : 0x7060a0ff);
            Art_Text(&dl, TEST_X + 43.f, y + 0.5f, name, color, 11.5f, ART_SHADOW);
        }
        /* Where in the list, at its side */
        y = TEST_Y + 3.f + TEST_LINE;
        Chaos_Rail(&dl, TEST_X + TEST_W - 4.f, y, y + TEST_LINES * TEST_LINE - 1.f, (f32)sTest.cursor / (CHAOS_MAX - 1), 0xb080ffff);
        /* What the chosen one asks for */
        y += TEST_LINES * TEST_LINE + 2.f;
        name = Chaos_Name(sTest.cursor);
        x = TEST_X + 4.f;
        if (!Chaos_Allowed(sTest.cursor))
            Art_Text(&dl, x, y, "Off on the Chaos page", 0xff9080ff, 11.f, ART_SHADOW);
        else if (name[CHAOS_NAME_SIZE])
        {
            Art_Text(&dl, x, y, "Hint: ", 0xa090c0ff, 11.f, ART_SHADOW);
            Chaos_Hint(&dl, x + Art_TextWidth("Hint: ", 11.f), y + 5.5f, name + CHAOS_NAME_SIZE, 0xe8e0ffff);
        }
        y += TEST_LINE;
        Art_Gradient(&dl, TEST_X, y - 1.f, TEST_X + TEST_W, y, 0xa070ff60, 0xa070ff60);
        Art_Text(&dl, x, y + 1.f, "D-pad: choose    " ART_A " run    " ART_B " stop all", 0xb0e4ffff, 11.f, ART_SHADOW);
    }
    if (sTest.noteLeft)
    {
        /* What A did: started, or not here and now (see its rule on the Chaos
         * page). A small one that slides up from the bottom and back */
        name = Chaos_Name(sTest.noteEffect);
        note = sTest.noteBad ? "Can't run here now: " : "Started: ";
        slide = (sTest.noteLeft > TEST_NOTE - 5) ? sTest.noteLeft - (TEST_NOTE - 5) : (sTest.noteLeft < 5) ? 5 - sTest.noteLeft : 0;
        y = TEST_NOTE_Y + slide * slide * 0.8f;
        w = Art_TextWidth(note, 11.f);
        color = sTest.noteBad ? 0xff6060ff : 0x60f080ff;
        x = 14.f;
        Draw_Init2D(&dl);
        Art_Panel(&dl, x, y, x + 20.f + w + Art_TextWidth(name, 11.f), y + 14.f, 0x201c30e8, 0x08060ff0, (color & 0xffffff00) | 0xa0);
        Art_Circle(&dl, x, y + 7.f, 8.f, Art_Shade(color, -0.6f));
        Art_Ring(&dl, x, y + 7.f, 8.f, 1.3f, color);
        Art_Glyph(&dl, sTest.noteBad ? GLYPH_SKULL : GLYPH_CHECK, x, y + 7.f, 5.f, Art_Shade(color, 0.3f));
        Art_Text(&dl, x + 12.f, y + 1.f, note, Art_Shade(color, 0.15f), 11.f, ART_SHADOW);
        Art_Text(&dl, x + 12.f + w, y + 1.f, name, 0xffffffff, 11.f, ART_SHADOW);
    }
    *dlp = dl;
}

/*
 * Effects about chaos itself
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
            Chaos_Pick(play, 1, 0);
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
            if (again[i] < CHAOS_MAX && again[i] != CHAOS_RE_INVOKE)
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
                Chaos_Pick(play, 1, 0);
        }
        Pack_Burst(head, PART_STAR, 14, 6.f, effect == CHAOS_REROLL ? 0xd080ffff : 0xa0f0ffff);
        Pack_Note(play, effect == CHAOS_REROLL ? "Reroll!" : "All clear!", effect == CHAOS_REROLL ? 0xd080ffff : 0xa0f0ffff);
        return 1;
    }
    return -1;
}

/* Returns 0 to try again in a later frame */
static int Chaos_Fire(PlayState* play, Player* link, int effect)
{
    int ret;
    int pack;

    if ((kChaosEffects[effect].flags & F_SAFE) && (!Item_SafeToReceive(play) || (link->stateFlags1 & (P1_CLIMBING | P1_DEAD | P1_TALKING))))
        return 0;

    ret = Chaos_Meta(play, effect);
    if (ret < 0)
        ret = ChaosBase_Fire(play, link, effect);
    if (ret < 0)
    {
        /* Its pack was loaded when it was picked, and stays loaded while it waits */
        pack = Chaos_PackOf(effect);
        if (pack >= 0 && sPacks[pack].api)
            ret = sPacks[pack].api->fire(play, link, effect);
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
    comboDmaLoadFilePartial(&gChaosState.config, CHAOS_CONFIG_VROM, 0, sizeof(gChaosState.config));
    gChaosState.configLoaded = 1;
    gChaosState.lastEffect = CHAOS_NONE;
    for (int i = 0; i < 3; ++i)
        gChaosState.history[i] = CHAOS_NONE;
}

static void Chaos_ModUpdate(PlayState* play)
{
    Player* link;
    ChaosSlot* slot;
    u32 interval;
    u32 step;

    Chaos_LoadConfig();
    Art_Init();

    if (play->pauseCtx.state)
    {
        /* The pause menu shows the items on the buttons, and can save */
        for (int i = 0; i < CHAOS_PACKS; ++i)
        {
            if (sPacks[i].api)
                sPacks[i].api->paused(play);
        }
        return;
    }

    /* A new scene: its lights, actors and Link are new */
    if (play->gameplayFrames < gChaosState.lastFrames)
    {
        ChaosBase_NewScene();
        PackLib_NewScene();
        for (int i = 0; i < CHAOS_PACKS; ++i)
        {
            if (sPacks[i].api)
                sPacks[i].api->newScene();
        }
    }
    gChaosState.lastFrames = play->gameplayFrames;

    link = GET_PLAYER(play);
    gChaosState.ctrl = Chaos_Free(play, link);
    if (!link)
        return;
    if (Chaos_TestMode())
        Chaos_TestUpdate(play);

    if (gChaosState.ctrl)
    {
        /* The timer, in half frames */
        interval = (u32)gChaosState.config.interval * FPS * 2;
        step = 2;
        if (Pack_Running(CHAOS_OVERDRIVE))
            step = 2 * OVERDRIVE;
        else if (Pack_Running(CHAOS_SLOWDOWN))
            step = 1;
        else if (Pack_Running(CHAOS_NO_CHAOS))
            step = 0;
        if (Chaos_TestMode())
            step = 0;
        gChaosState.timer += step;
        if (interval && gChaosState.timer >= interval)
        {
            gChaosState.timer = 0;
            Chaos_Pick(play, 0, 0);
        }

        /* Sudden Death: one more effect every few seconds */
        if (Pack_Running(CHAOS_SUDDEN_DEATH))
        {
            if (gChaosState.suddenLeft)
                gChaosState.suddenLeft--;
            if (!gChaosState.suddenLeft)
            {
                gChaosState.suddenLeft = SUDDEN_STEP;
                Chaos_Pick(play, 1, SUDDEN_LENGTH);
            }
        }

        /* The effects' time */
        for (int i = 0; i < SLOTS; ++i)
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
                }
                continue;
            }
            if (slot->state != SLOT_TIMED)
                continue;
            if (slot->left)
                slot->left--;
            if (!slot->left)
                Chaos_End(play, slot);
        }
        gChaosState.ticks++;
    }

    /* The effects themselves: each checks whether the player has control */
    ChaosBase_Update(play, link);
    /* What happened this frame, once for every pack, and only while one is loaded */
    if (Chaos_PacksLoaded() || PackLib_Flying())
        PackLib_Update(play, link);
    else
        PackLib_Idle();
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->update(play, link);
    }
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
static f32 Chaos_Hint(Gfx** dl, f32 x, f32 y, const char* hint, u32 rgba)
{
    static const u32 kColors[ART_BADGES] = { 0xff4858ff, 0x40e860ff, 0xffd840ff, 0xf0f0f0ff };
    char text[CHAOS_HINT_SIZE];
    f32 x0;
    int n;

    x0 = x;
    while (*hint)
    {
        if (*hint >= CHAOS_HINT_BADGE && *hint < CHAOS_HINT_BADGE + ART_BADGES)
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
    u32 interval;
    u32 accent;
    f32 fill;
    f32 x;
    f32 beat;

    interval = (u32)gChaosState.config.interval * FPS * 2;
    fill = interval ? (f32)(gChaosState.timer > interval ? interval : gChaosState.timer) / interval : 0.f;
    x = BAR_X0 + (BAR_X1 - BAR_X0) * fill;
    if (Pack_Running(CHAOS_SUDDEN_DEATH))
        accent = (gChaosState.ticks & 8) ? 0xff2828ff : 0xc01010ff;
    else if (Pack_Running(CHAOS_OVERDRIVE))
        accent = 0xff50a0ff;
    else if (Pack_Running(CHAOS_SLOWDOWN))
        accent = 0x4c8cffff;
    else if (Pack_Running(CHAOS_NO_CHAOS))
        accent = 0x70747cff;
    else
        accent = 0xa850ffff;
    beat = 0.f;
    if (interval && !Pack_Running(CHAOS_NO_CHAOS) && gChaosState.timer + 3 * FPS * 2 > interval)
    {
        beat = 0.5f + 0.5f * Math_SinS((s16)(gChaosState.ticks * 0x1800));
        Art_Glow(dl, 10.f, 7.f, 17.f + 5.f * beat, (accent & 0xffffff00) | 0xa0);
        accent = Art_Shade(accent, 0.45f * beat);
    }
    Art_Panel(dl, 8.f, BAR_Y0 - 1.5f, 313.f, BAR_Y1 + 1.5f, 0x08060ef0, 0x1c1630f0, 0x9890b0e0);
    if (x > BAR_X0 + 0.5f)
    {
        Art_Gradient(dl, BAR_X0, BAR_Y0, x, BAR_Y1, Art_Shade(accent, 0.2f), Art_Shade(accent, -0.5f));
        Art_Flow(dl, ART_LIQUID, BAR_X0, BAR_Y0, x, BAR_Y1, (f32)((-(int)gChaosState.ticks) & 31), 4.f, 1.f, (Art_Shade(accent, 0.6f) & 0xffffff00) | 0x70);
        Art_Fill(dl, BAR_X0, BAR_Y0, x, BAR_Y0 + 1.f, 0xffffff48);
    }
    /* Its quarters */
    for (int i = 1; i < 4; ++i)
        Art_Fill(dl, BAR_X0 + (BAR_X1 - BAR_X0) * i * 0.25f, BAR_Y0, BAR_X0 + (BAR_X1 - BAR_X0) * i * 0.25f + 1.f, BAR_Y1, 0x00000090);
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
    else if (fill > 0.02f)
    {
        /* A spark where it is */
        Art_Glow(dl, x, 6.f, 9.f, (Art_Shade(accent, 0.5f) & 0xffffff00) | 0x90);
        Art_Icon(dl, ART_SPARK, x, 6.f, (gChaosState.ticks & 2) ? 7.f : 5.5f, 0xffffffd0);
    }
}

/* An effect in the list: its coin, its name on a plate, how long it lasts
 * along the plate's foot, and what to do on a tab beside it */
static void Chaos_DrawEntry(Gfx** dl, const ChaosSlot* slot, f32 x, f32 y)
{
    const char* name;
    u32 color;
    u32 accent;
    f32 end;
    f32 text;
    f32 hint;
    f32 slide;
    int fold;

    name = Chaos_Name(slot->effect);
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
        Art_Panel(dl, x + 8.f, y + 1.f, end, y + 18.f, 0x2c2446d0, 0x0a0714e0, (accent & 0xffffff00) | 0x98);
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
        slide = (f32)slot->left / (slot->total ? slot->total : 1);
        hint = text + (end - 5.f - text) * slide;
        /* Its last seconds blink */
        if (slot->left < 5 * FPS && (slot->left & 8))
            accent = 0xff6060ff;
        Art_Fill(dl, text - 1.f, y + 14.f, end - 4.f, y + 16.5f, 0x000000b0);
        Art_Gradient(dl, text - 1.f, y + 14.f, hint, y + 16.5f, Art_Shade(accent, 0.5f), Art_Shade(accent, -0.2f));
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
    }
}

static void Chaos_DrawList(PlayState* play, Gfx** dlp)
{
    Gfx* dl;
    ChaosSlot* slot;
    int lines;
    int listX;
    int y;

    dl = *dlp;
    Draw_Init2D(&dl);

    Chaos_DrawTimer(&dl);
    if (Chaos_TestMode() && !sTest.open && !sTest.noteLeft && play->gameplayFrames < TEST_HINT_FRAMES)
    {
        /* For a while in each new place, at the bottom (above MM's clock),
         * then it fades away */
        u32 left = TEST_HINT_FRAMES - play->gameplayFrames;
        u32 a = (left < 40) ? left * 6 : 240;
#if defined(GAME_OOT)
        const f32 y = 223.f;
#else
        const f32 y = 154.f;
#endif

        Art_Panel(&dl, 108.f, y, 118.f + Art_TextWidth("CHAOS TEST: hold " ART_L, 11.f), y + 14.f, 0x20183800 | (a * 13 / 16), 0x08060f00 | (a * 14 / 16), 0x9060ff00 | (a * 10 / 16));
        Art_Text(&dl, 113.f, y, "CHAOS TEST: hold " ART_L, 0xff90ff00 | a, 11.f, ART_SHADOW);
    }

    /* The effects */
    listX = LIST_X;
    y = LIST_Y;
    if (Pack_Running(CHAOS_DVD_SCREENSAVER))
        Chaos_Bounce(&listX, &y);
    lines = 0;
    for (int i = 0; i < SLOTS && lines < LIST_LINES; ++i)
    {
        slot = &gChaosState.slots[i];
        if (slot->state == SLOT_FREE)
            continue;
        lines++;
        Chaos_DrawEntry(&dl, slot, listX, y);
        y += 22;
    }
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
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api && sPacks[i].api->drawUnder)
            sPacks[i].api->drawUnder(play, &dl);
    }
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
    Gfx* polyOpa;
    Gfx* dl;

    Room_Begin(play);
    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    if (Chaos_PacksLoaded() || PackLib_Flying())
    {
        /* The packs' confetti and such, then each pack's own */
        PackLib_HudBegin(play, &dl);
        for (int i = 0; i < CHAOS_PACKS; ++i)
        {
            if (sPacks[i].api && Room_Has(play, dl, ROOM_HUD))
                sPacks[i].api->drawHud(play, &dl);
        }
        PackLib_HudEnd(&dl);
    }
    PackLib_HudSetup(play, &dl);
    if (!Pack_Running(CHAOS_HIDDEN_CHAOS) && !PackLib_FullScreen())
        Chaos_DrawList(play, &dl);
    Room_Keep(0);
    if (Chaos_TestMode() && (!sTest.open || Room_Has(play, dl, ROOM_PICKER)))
        Chaos_TestDraw(&dl);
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
    if (Chaos_TestMode() && sTest.open)
        Room_Keep(ROOM_PICKER);
    if (play->pauseCtx.state)
        return;

    /* The camera's view first, then what changes only for the picture */
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api && sPacks[i].api->view)
            sPacks[i].api->view(play);
    }
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->preDraw(play);
    }

    /* Listed effects that happened once go away after a while (counted here,
     * as they also go away during text boxes) */
    for (int i = 0; i < SLOTS; ++i)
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
    /* While what the packs changed for the picture still holds: the camera
     * they project with is this frame's */
    if (sHud && !play->pauseCtx.state)
        Chaos_DrawHud(play);
    sHud = 0;
    PackLib_ShowHud(play);
    /* What was changed only for the picture goes back, paused or not: the
     * last pack first, as they changed things in order (one may have kept
     * what another had put in its place). The Basic pack, last, draws its
     * screen effects over the others' */
    Room_Begin(play);
    for (int i = CHAOS_PACKS - 1; i >= 0; --i)
    {
        if (sPacks[i].api)
            sPacks[i].api->postDraw(play);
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

/* Type 0x11: the Chaos module for src/common/chaos.c, not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x11 }, 0, (void*)&kChaosApi };
