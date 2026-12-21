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
 * Effects past the first 210 are in effect packs (see Chaos_PackLoad): this
 * module only knows their names and kinds, and loads their pack while one of
 * them is on.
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

#define FLASH_FRAMES    (3 * FPS)       /* How long an effect that happens once stays listed */
#define NEW_FRAMES      FPS             /* An effect is listed in yellow for its first second */
#define OVERDRIVE       3               /* "Chaos Overdrive": the timer runs this many times faster */
#define SUDDEN_STEP     (5 * FPS)       /* "Sudden Death": an effect every 5 seconds... */
#define SUDDEN_LENGTH   (5 * FPS)       /* ...lasting 5 seconds */
#define EXTEND_FRAMES   (30 * FPS)      /* "Extend" */

#define SCREEN_W        320
#define LIST_X          312             /* Right edge of the list of effects */
#define LIST_Y          70              /* Below the C buttons */
#define LIST_LINES      7

const ChaosEffect kChaosEffects[CHAOS_MAX] = {
    [CHAOS_REVERSE_CONTROLS]    = { "Reverse Controls",   F_TIMED, G_STICK },
    [CHAOS_MIRROR_CONTROLS]     = { "Mirror Controls",    F_TIMED, G_STICK },
    [CHAOS_DRUNK_CONTROLS]      = { "Drunk Controls",     F_TIMED, G_STICK },
    [CHAOS_NO_B]                = { "No B Button",        F_TIMED, G_NONE },
    [CHAOS_NO_Z]                = { "No Z-Targeting",     F_TIMED, G_NONE },
    [CHAOS_PHANTOM_BUTTONS]     = { "Phantom Buttons",    F_TIMED, G_NONE },
    [CHAOS_MOON_GRAVITY]        = { "Moon Gravity",       F_TIMED, G_GRAVITY },
    [CHAOS_HEAVY_GRAVITY]       = { "Heavy Gravity",      F_TIMED, G_GRAVITY },
    [CHAOS_GALE_FORCE]          = { "Gale Force Winds",   F_TIMED, G_NONE },
    [CHAOS_GIANT_LINK]          = { "Giant Link",         F_TIMED, G_SIZE },
    [CHAOS_TINY_LINK]           = { "Tiny Link",          F_TIMED, G_SIZE },
    [CHAOS_PAPER_LINK]          = { "Paper Link",         F_TIMED, G_SIZE },
    [CHAOS_INVINCIBLE]          = { "Invincible",         F_TIMED, G_NONE },
    [CHAOS_DISCO]               = { "Disco Fever",        F_TIMED, G_LIGHT },
    [CHAOS_LIGHTS_OUT]          = { "Lights Out",         F_TIMED, G_LIGHT },
    [CHAOS_FOG]                 = { "Pea Soup Fog",       F_TIMED, G_LIGHT },
    [CHAOS_FISHEYE]             = { "Fisheye",            F_TIMED, G_FOV },
    [CHAOS_TUNNEL_VISION]       = { "Tunnel Vision",      F_TIMED, G_FOV },
    [CHAOS_UPSIDE_DOWN]         = { "Upside Down",        F_TIMED, G_ROLL },
    [CHAOS_DRUNK_CAMERA]        = { "Drunk Camera",       F_TIMED, G_ROLL },
    [CHAOS_NO_HUD]              = { "No HUD",             F_TIMED, G_NONE },
    [CHAOS_HEY_LISTEN]          = { "Hey! Listen!",       F_TIMED, G_NONE },
    [CHAOS_LOW_HEALTH_ALARM]    = { "Low Health Panic",   F_TIMED, G_NONE },
    [CHAOS_OVERDRIVE]           = { "Chaos Overdrive",    F_TIMED, G_CHAOS_SPEED },
    [CHAOS_ICE_TRAP]            = { "Ice Trap",           0,       G_NONE },
    [CHAOS_SHOCK]               = { "Shocking!",          0,       G_NONE },
    [CHAOS_FIRE]                = { "On Fire!",           0,       G_NONE },
    [CHAOS_KNOCKBACK]           = { "Knockback",          0,       G_NONE },
    [CHAOS_ANTI_MAGIC]          = { "Anti-Magic",         0,       G_NONE },
    [CHAOS_BOMB_RAIN]           = { "Bomb Rain",          F_SAFE,  G_NONE },
    [CHAOS_AMBUSH]              = { "Ambush!",            F_SAFE,  G_NONE },
    [CHAOS_RUPEE_RAIN]          = { "Rupee Rain",         F_SAFE,  G_NONE },
    [CHAOS_RUPEE_TAX]           = { "Rupee Tax",          F_SAFE,  G_NONE },
    [CHAOS_FULL_HEAL]           = { "Full Heal",          F_SAFE,  G_NONE },
    [CHAOS_OUCH]                = { "Ouch!",              F_SAFE,  G_NONE },
    [CHAOS_DOUBLE_TROUBLE]      = { "Double Trouble",     F_TOP,   G_NONE },
    [CHAOS_NO_A]                = { "No A Button",        F_TIMED, G_NONE },
    [CHAOS_NO_SHIELD]           = { "No Shield",          F_TIMED, G_NONE },
    [CHAOS_NO_ITEMS]            = { "No Items",           F_TIMED, G_NONE },
    [CHAOS_AB_SWAP]             = { "A/B Swap",           F_TIMED, G_BUTTONS },
    [CHAOS_BUTTON_SHUFFLE]      = { "Button Shuffle",     F_TIMED, G_BUTTONS },
    [CHAOS_INPUT_LAG]           = { "Input Lag",          F_TIMED, G_NONE },
    [CHAOS_STICKY_STICK]        = { "Sticky Stick",       F_TIMED, G_NONE },
    [CHAOS_SNAIL_PACE]          = { "Snail Pace",         F_TIMED, G_NONE },
    [CHAOS_TANK_CONTROLS]       = { "Tank Controls",      F_TIMED, G_STICK },
    [CHAOS_FORCED_Z]            = { "Forced Z",           F_TIMED, G_NONE },
    [CHAOS_ROLL_ADDICT]         = { "Roll Addict",        F_TIMED, G_NONE },
    [CHAOS_C_CAROUSEL]          = { "C-Button Carousel",  F_TIMED, G_CITEMS },
    [CHAOS_SUPER_SPEED]         = { "Super Speed",        F_TIMED, G_SPEED },
    [CHAOS_SLOW_MOTION]         = { "Slow Motion Link",   F_TIMED, G_SPEED },
    [CHAOS_ICE_FLOORS]          = { "Ice Floors",         F_TIMED, G_NONE },
    [CHAOS_SUPER_JUMP]          = { "Super Jump",         F_TIMED, G_NONE },
    [CHAOS_POGO]                = { "Pogo Link",          F_TIMED, G_NONE },
    [CHAOS_FLOOR_IS_LAVA]       = { "Floor Is Lava",      F_TIMED, G_NONE },
    [CHAOS_CONVEYOR]            = { "Conveyor Belt",      F_TIMED, G_NONE },
    [CHAOS_WHIRLPOOL]           = { "Whirlpool",          F_TIMED, G_NONE },
    [CHAOS_ENEMY_MAGNET]        = { "Enemy Magnet",       F_TIMED, G_NONE },
    [CHAOS_REPULSOR]            = { "Repulsor",           F_TIMED, G_NONE },
    [CHAOS_REWIND]              = { "Rewind",             F_SAFE,  G_NONE },
    [CHAOS_RANDOM_BONKS]        = { "Random Bonks",       F_TIMED, G_NONE },
    [CHAOS_FEATHERWEIGHT]       = { "Featherweight",      F_TIMED, G_KNOCK },
    [CHAOS_SPIN_CYCLE]          = { "Spin Cycle",         F_TIMED, G_NONE },
    [CHAOS_INVISIBLE_LINK]      = { "Invisible Link",     F_TIMED, G_NONE },
    [CHAOS_BIG_HEAD]            = { "Big Head Mode",      F_TIMED, G_NONE },
    [CHAOS_STRETCHED_LINK]      = { "Stretched Link",     F_TIMED, G_SIZE },
    [CHAOS_HEADSTAND]           = { "Headstand",          F_TIMED, G_POSE },
    [CHAOS_MOONWALK]            = { "Moonwalk",           F_TIMED, G_POSE },
    [CHAOS_RAINBOW_TUNIC]       = { "Rainbow Tunic",      F_TIMED, G_NONE },
    [CHAOS_SHADOW_LINK]         = { "Shadow Link",        F_TIMED, G_NONE },
    [CHAOS_JELLY_LINK]          = { "Jelly Link",         F_TIMED, G_NONE },
    [CHAOS_BARREL_ROLL]         = { "Barrel Roll",        F_TIMED, G_ROLL },
    [CHAOS_DUTCH_ANGLE]         = { "Dutch Angle",        F_TIMED, G_ROLL },
    [CHAOS_CAMERA_SHAKE]        = { "Camera Shake",       F_TIMED, G_QUAKE },
    [CHAOS_EARTHQUAKE]          = { "Earthquake",         F_TIMED, G_QUAKE },
    [CHAOS_WOBBLE_VISION]       = { "Wobble Vision",      F_TIMED, G_FOV },
    [CHAOS_BIRDS_EYE]           = { "Bird's Eye",         F_TIMED, G_CAMERA },
    [CHAOS_FAR_CAMERA]          = { "Far Camera",         F_TIMED, G_CAMERA },
    [CHAOS_ORBIT_CAM]           = { "Orbit Cam",          F_TIMED, G_CAMERA },
    [CHAOS_LAGGY_CAMERA]        = { "Laggy Camera",       F_TIMED, G_CAMERA },
    [CHAOS_LETTERBOX]           = { "Letterbox",          F_TIMED, G_NONE },
    [CHAOS_FLASHBANG]           = { "Flashbang",          F_TIMED, G_NONE },
    [CHAOS_BLINK]               = { "Blink",              F_TIMED, G_NONE },
    [CHAOS_NIGHT_VISION]        = { "Night Vision",       F_TIMED, G_MONO },
    [CHAOS_SEPIA]               = { "Sepia",              F_TIMED, G_MONO },
    [CHAOS_BLOOD_MOON]          = { "Blood Moon",         F_TIMED, G_LIGHT },
    [CHAOS_NAVI_TIPS]           = { FAIRY_NAME " Tips",   F_TIMED, G_NONE },
    [CHAOS_BLACK_AND_WHITE]     = { "Black and White",    F_TIMED, G_MONO },
    [CHAOS_HEART_DRAIN]         = { "Heart Drain",        F_TIMED, G_HEALTH },
    [CHAOS_REGENERATION]        = { "Regeneration",       F_TIMED, G_HEALTH },
    [CHAOS_DOUBLE_DAMAGE]       = { "Double Damage",      F_TIMED, G_DAMAGE },
    [CHAOS_ONE_HEART]           = { "One Heart Wonder",   F_TIMED, G_NONE },
    [CHAOS_MAGIC_DRAIN]         = { "Magic Drain",        F_TIMED, G_NONE },
    [CHAOS_RUPEE_DRAIN]         = { "Rupee Drain",        F_TIMED, G_NONE },
    [CHAOS_JACKPOT]             = { "Jackpot",            F_SAFE,  G_NONE },
    [CHAOS_HEART_RAIN]          = { "Heart Rain",         F_SAFE,  G_NONE },
    [CHAOS_FREE_FAIRY]          = { "Free Fairy",         F_SAFE,  G_NONE },
    [CHAOS_AMMO_SPILL]          = { "Ammo Spill",         0,       G_NONE },
    [CHAOS_BOMBCHU_PANIC]       = { "Bombchu Panic",      F_SAFE,  G_NONE },
    [CHAOS_NO_SWORD]            = { "No Sword",           F_TIMED, G_NONE },
    [CHAOS_ITEM_ROULETTE]       = { "Item Roulette",      F_TIMED, G_CITEMS },
    [CHAOS_DEKU_FLASH]          = { "Deku Flash",         0,       G_NONE },
    [CHAOS_CUCCO_STORM]         = { "Cucco Storm",        F_SAFE,  G_NONE },
    [CHAOS_ARWING]              = { "Arwing Attack",      F_SAFE,  G_NONE },
    [CHAOS_GIANT_ENEMIES]       = { "Giant Enemies",      F_TIMED, G_ENEMY_SIZE },
    [CHAOS_TINY_ENEMIES]        = { "Tiny Enemies",       F_TIMED, G_ENEMY_SIZE },
    [CHAOS_IRON_ENEMIES]        = { "Iron Enemies",       F_TIMED, G_IRON },
    [CHAOS_ENEMY_HEAL]          = { "Enemy Heal",         0,       G_NONE },
    [CHAOS_FREEZE_TAG]          = { "Freeze Tag",         F_TIMED, G_NONE },
    [CHAOS_LIKE_LIKE]           = { "Like Like Hug",      F_SAFE,  G_NONE },
    [CHAOS_REDEAD]              = { "ReDead Stare",       F_SAFE,  G_NONE },
    [CHAOS_STALCHILD]           = { "Stalchild Rise",     F_SAFE,  G_NONE },
    [CHAOS_FAST_CLOCK]          = { "Fast Clock",         F_TIMED, G_CLOCK },
    [CHAOS_FROZEN_CLOCK]        = { "Frozen Clock",       F_TIMED, G_CLOCK },
    [CHAOS_DAY_NIGHT_FLIP]      = { "Day/Night Flip",     0,       G_NONE },
    [CHAOS_MOON_TREMORS]        = { "Moon Tremors",       F_TIMED, G_QUAKE },
    [CHAOS_TIME_SKIP]           = { "Time Skip",          0,       G_NONE },
    [CHAOS_FAKE_CRASH]          = { "Fake Crash",         F_TIMED, G_FAKE },
    [CHAOS_FAKE_GAME_OVER]      = { "Fake Game Over",     F_TIMED, G_FAKE },
    [CHAOS_RUDE_NAVI]           = { "Rude " FAIRY_NAME,   0,       G_NONE },
    [CHAOS_TRIPLE_TROUBLE]      = { "Triple Trouble",     F_TOP,   G_NONE },
    [CHAOS_SLOWDOWN]            = { "Chaos Slowdown",     F_TIMED, G_CHAOS_SPEED },
    [CHAOS_INSTANT_CHAOS]       = { "Instant Chaos",      0,       G_NONE },
    [CHAOS_ENCORE]              = { "Encore",             0,       G_NONE },
    [CHAOS_EXTEND]              = { "Extend",             0,       G_NONE },
    [CHAOS_CLEAN_SLATE]         = { "Clean Slate",        0,       G_NONE },
    [CHAOS_HIDDEN_CHAOS]        = { "Hidden Chaos",       F_TIMED, G_NONE },
    [CHAOS_REROLL]              = { "Reroll",             0,       G_NONE },
    [CHAOS_SUDDEN_DEATH]        = { "Sudden Death",       F_TIMED | F_TOP, G_NONE },
    [CHAOS_PACIFIST]            = { "Pacifist",           F_TIMED, G_IRON },
    [CHAOS_EXPLOSIVE_COMBAT]    = { "Explosive Combat",   F_TIMED, G_NONE },
    [CHAOS_EXPLOSIVE_ARROWS]    = { "Explosive Arrows",   F_TIMED, G_NONE },
    [CHAOS_FLAMETHROWER]        = { "Flamethrower",       F_TIMED, G_NONE },
    [CHAOS_RAPID_FIRE]          = { "Rapid Fire",         F_TIMED, G_AMMO },
    [CHAOS_ONE_BULLET]          = { "One Bullet",         F_TIMED, G_AMMO },
    [CHAOS_AUTO_AIM]            = { "Auto-Aim",           F_TIMED, G_NONE },
    [CHAOS_AIMBOT_ENEMIES]      = { "Aimbot Enemies",     F_TIMED, G_NONE },
    [CHAOS_ITCHY_TRIGGER]       = { "Itchy Trigger Finger",F_TIMED, G_NONE },
    [CHAOS_HEAVY_RECOIL]        = { "Heavy Recoil",       F_TIMED, G_NONE },
    [CHAOS_ONE_HIT_KO]          = { "One Hit KO",         F_TIMED, G_DAMAGE },
    [CHAOS_USE_THE_FORCE]       = { "Use the Force",      F_TIMED, G_NONE },
    [CHAOS_IGNITE]              = { "Ignite",             F_SAFE,  G_NONE },
    [CHAOS_SMART_BOMB]          = { "Smart Bomb",         F_SAFE,  G_NONE },
    [CHAOS_EXPLOSIVE_KILLS]     = { "Explosive Kills",    F_TIMED, G_NONE },
    [CHAOS_RAGDOLL]             = { "Ragdoll Everyone",   F_TIMED, G_NONE },
    [CHAOS_CUCCO_CANNON]        = { "Cucco Cannon",       F_TIMED, G_NONE },
    [CHAOS_RAINBOW_SWORD]       = { "Rainbow Sword",      F_TIMED, G_NONE },
    [CHAOS_MIDAS_TOUCH]         = { "Midas Touch",        F_TIMED, G_NONE },
    [CHAOS_STUCK_DIRECTION]     = { "Stuck Direction",    F_TIMED, G_NONE },
    [CHAOS_LAUNCH]              = { "Launch",             F_SAFE,  G_NONE },
    [CHAOS_U_TURN]              = { "U-Turn",             F_SAFE,  G_NONE },
    [CHAOS_AUTOPILOT]           = { "Autopilot",          F_TIMED, G_STICK },
    [CHAOS_AFK]                 = { "AFK",                F_TIMED, G_FAKE },
    [CHAOS_SO_TIRED]            = { "I'm So Tired",       F_TIMED, G_NONE },
    [CHAOS_UNTIED_SHOES]        = { "Untied Shoes",       F_TIMED, G_NONE },
    [CHAOS_CRUISE_CONTROL]      = { "Cruise Control",     F_TIMED, G_NONE },
    [CHAOS_KICKFLIP]            = { "Kickflip",           F_TIMED, G_NONE },
    [CHAOS_SENSITIVE_TOUCH]     = { "Sensitive Touch",    F_TIMED, G_KNOCK },
    [CHAOS_TELEPORTER]          = { "Teleporter Malfunction",F_TIMED, G_NONE },
    [CHAOS_LAG]                 = { "Lag",                F_TIMED, G_NONE },
    [CHAOS_HYPER_LINK]          = { "Hyper Link",         F_TIMED, G_SPEED },
    [CHAOS_RANDOM_GRAVITY]      = { "Random Gravity",     F_TIMED, G_GRAVITY },
    [CHAOS_SMOKE_TRAIL]         = { "Smoke Trail",        F_TIMED, G_NONE },
    [CHAOS_BLACK_HOLE]          = { "Black Hole",         F_TIMED, G_NONE },
    [CHAOS_SKYFALL]             = { "Skyfall",            F_SAFE,  G_NONE },
    [CHAOS_NO_OCARINA]          = { "No Ocarina",         F_TIMED, G_NONE },
    [CHAOS_NO_MASKS]            = { "No Masks",           F_TIMED, G_NONE },
    [CHAOS_GHOST_TOWN]          = { "Ghost Town",         F_TIMED, G_NPC },
    [CHAOS_RIOT]                = { "Riot",               F_TIMED, G_NONE },
    [CHAOS_SCAREDY_CATS]        = { "Scaredy Cats",       F_TIMED, G_NONE },
    [CHAOS_STOP_AND_STARE]      = { "Stop and Stare",     F_TIMED, G_NONE },
    [CHAOS_WANTED]              = { "Wanted",             F_TIMED, G_NONE },
    [CHAOS_SPINNING_ENEMIES]    = { "Spinning Enemies",   F_TIMED, G_NONE },
    [CHAOS_JUMP_JUMP]           = { "Jump! Jump!",        F_TIMED, G_NONE },
    [CHAOS_SLIDY_ENEMIES]       = { "Slidy Enemies",      F_TIMED, G_NONE },
    [CHAOS_INVISIBLE_ENEMIES]   = { "Invisible Enemies",  F_TIMED, G_ENEMY_DRAW },
    [CHAOS_PROP_HUNT]           = { "Prop Hunt",          F_TIMED, G_ENEMY_DRAW },
    [CHAOS_DOGGO]               = { "Companion Doggo",    F_TIMED, G_NONE },
    [CHAOS_DANCE_TROUPE]        = { "Dance Troupe",       F_TIMED, G_NONE },
    [CHAOS_FAMOUS]              = { "You Are Famous",     F_TIMED, G_NPC },
    [CHAOS_FISH_RAIN]           = { "Fish Rain",          F_SAFE,  G_NONE },
    [CHAOS_STORMY_WEATHER]      = { "Stormy Weather",     F_TIMED, G_LIGHT },
    [CHAOS_AIRSTRIKE]           = { "Airstrike",          F_SAFE,  G_NONE },
    [CHAOS_FIREWORKS]           = { "Fireworks",          F_TIMED, G_NONE },
    [CHAOS_BEES]                = { "Bees",               F_SAFE,  G_NONE },
    [CHAOS_SNOW]                = { "Snow",               F_TIMED, G_LIGHT },
    [CHAOS_JUMPY_POTS]          = { "Jumpy Pots",         F_TIMED, G_POTS },
    [CHAOS_FLYING_POTS]         = { "Flying Pots",        F_TIMED, G_POTS },
    [CHAOS_SIMON_SAYS]          = { "Simon Says",         F_TIMED, G_NONE },
    [CHAOS_HEAT_VISION]         = { "Heat Vision",        F_TIMED, G_LIGHT },
    [CHAOS_LOW_RENDER]          = { "Low Render Distance",F_TIMED, G_LIGHT },
    [CHAOS_FULLBRIGHT]          = { "Fullbright",         F_TIMED, G_LIGHT },
    [CHAOS_NO_SKY]              = { "No Sky",             F_TIMED, G_NONE },
    [CHAOS_SHATTERED_SCREEN]    = { "Shattered Screen",   F_TIMED, G_NONE },
    [CHAOS_TV_STATIC]           = { "Static",             F_TIMED, G_NONE },
    [CHAOS_PORTRAIT_MODE]       = { "Portrait Mode",      F_TIMED, G_NONE },
    [CHAOS_AUTO_ROTATE]         = { "Auto-Rotate",        F_TIMED, G_ROLL },
    [CHAOS_BINOCULARS]          = { "Binoculars",         F_TIMED, G_FOV },
    [CHAOS_LOCK_CAMERA]         = { "Lock Camera",        F_TIMED, G_CAMERA },
    [CHAOS_NO_MINIMAP]          = { "No Minimap",         F_TIMED, G_NONE },
    [CHAOS_NEED_GLASSES]        = { "I Need Glasses",     F_TIMED, G_NONE },
    [CHAOS_DVD_SCREENSAVER]     = { "DVD Screensaver",    F_TIMED, G_NONE },
    [CHAOS_ROLL_CREDITS]        = { "Roll Credits",       F_TIMED, G_NONE },
    [CHAOS_BULLET_TIME]         = { "Bullet Time",        F_TIMED, G_SPEED },
    [CHAOS_FAKE_TELEPORT]       = { "Fake Teleport",      F_TIMED, G_FAKE },
    [CHAOS_PAUSE]               = { "Pause",              F_SAFE,  G_NONE },
    [CHAOS_NO_CHAOS]            = { "No Chaos",           F_TIMED, G_CHAOS_SPEED },
    [CHAOS_HALF_DURATION]       = { "Half Duration",      F_TIMED, G_DURATION },
    [CHAOS_DOUBLE_DURATION]     = { "Double Duration",    F_TIMED, G_DURATION },
    [CHAOS_DOOMSDAY]            = { "Doomsday",           F_TIMED, G_LIGHT },
    [CHAOS_RE_INVOKE]           = { "Re-Invoke",          0,       G_NONE },    /* The effect pack Custom_Chaos_Fun (CHAOS_PACK_FUN) */
    [CHAOS_T_POSE]              = { "T-Pose",              F_TIMED, G_BODY },
    [CHAOS_TINY_LEGS]           = { "Tiny Legs",           F_TIMED, G_NONE },
    [CHAOS_NOODLE_ARMS]         = { "Noodle Arms",         F_TIMED, G_NONE },
    [CHAOS_BOBBLEHEAD]          = { "Bobblehead",          F_TIMED, G_HEAD },
    [CHAOS_OWL_HEAD]            = { "Owl Head",            F_TIMED, G_HEAD },
    [CHAOS_LONG_NECK]           = { "Long Neck",           F_TIMED, G_HEAD },
    [CHAOS_PANCAKE_LANDING]     = { "Pancake Landing",     F_TIMED, G_NONE },
    [CHAOS_BALLOON_LINK]        = { "Balloon Link",        F_TIMED, G_GRAVITY },
    [CHAOS_HICCUPS]             = { "Hiccups",             F_TIMED, G_NONE },
    [CHAOS_SNEEZES]             = { "Sneezes",             F_TIMED, G_NONE },
    [CHAOS_DIZZY_ROLLS]         = { "Dizzy Rolls",         F_TIMED, G_NONE },
    [CHAOS_DRAMA_QUEEN]         = { "Drama Queen",         F_TIMED, G_NONE },
    [CHAOS_VICTORY_POSE]        = { "Victory Pose",        F_TIMED, G_BODY },
    [CHAOS_BREAKDANCE]          = { "Breakdance",          F_TIMED, G_POSE },
    [CHAOS_GLITCHY_LINK]        = { "Glitchy Link",        F_TIMED, G_BODY },
    [CHAOS_CARTOON_LEDGE]       = { "Cartoon Ledge",       F_TIMED, G_NONE },
    [CHAOS_PARTY_HATS]          = { "Party Hats",          F_TIMED, G_NONE },
    [CHAOS_GOOGLY_EYES]         = { "Googly Eyes",         F_TIMED, G_NONE },
    [CHAOS_MUSTACHE_DAY]        = { "Mustache Day",        F_TIMED, G_NONE },
    [CHAOS_UPSIDE_DOWN_WORLD]   = { "Upside-Down World",   F_TIMED, G_ENEMY_DRAW },
    [CHAOS_MOONWALKING_ENEMIES] = { "Moonwalking Enemies", F_TIMED, G_ENEMY_DRAW },
    [CHAOS_FLAT_ENEMIES]        = { "Flat Enemies",        F_TIMED, G_ENEMY_SCALE },
    [CHAOS_NOODLE_ENEMIES]      = { "Noodle Enemies",      F_TIMED, G_ENEMY_SCALE },
    [CHAOS_JELLY_ENEMIES]       = { "Jelly Enemies",       F_TIMED, G_ENEMY_SCALE },
    [CHAOS_HOME_RUN]            = { "Home Run",            F_TIMED, G_NONE },
    [CHAOS_PANCAKE_ENEMIES]     = { "Pancake Enemies",     F_TIMED, G_NONE },
    [CHAOS_HUGE_NAVI]           = { "Huge " FAIRY_NAME,    F_TIMED, G_NONE },
    [CHAOS_CLINGY_FAIRY]        = { "Clingy Fairy",        F_TIMED, G_NONE },
    [CHAOS_KAMIKAZE]            = { "Kamikaze",            F_TIMED, G_NONE },
    [CHAOS_TINY_SWORD]          = { "Tiny Sword",          F_TIMED, G_SWORD },
    [CHAOS_GIANT_SWORD]         = { "Giant Sword",         F_TIMED, G_SWORD },
    [CHAOS_SWORD_BEAM]          = { "Sword Beam",          F_TIMED, G_NONE },
    [CHAOS_BALLOON_BOMBS]       = { "Balloon Bombs",       F_TIMED, G_BOMBS },
    [CHAOS_BOUNCY_BOMBS]        = { "Bouncy Bombs",        F_TIMED, G_BOMBS },
    [CHAOS_GIANT_BOMBS]         = { "Giant Bombs",         F_TIMED, G_NONE },
    [CHAOS_TICKING_HEAD]        = { "Ticking Head",        F_TIMED, G_NONE },
    [CHAOS_OCARINA_SOLO]        = { "Ocarina Solo",        F_TIMED, G_NONE },
    [CHAOS_RUPEE_SPLASH]        = { "Rupee Splash",        F_TIMED, G_NONE },
    [CHAOS_SHY_ITEMS]           = { "Shy Items",           F_TIMED, G_NONE },
    [CHAOS_CONFETTI_SWORD]      = { "Confetti Sword",      F_TIMED, G_NONE },
    [CHAOS_PARTY_POPPERS]       = { "Party Poppers",       F_TIMED, G_NONE },
    [CHAOS_EXPLOSIVE_LANDING]   = { "Explosive Landing",   F_TIMED, G_NONE },
    [CHAOS_ROCKET_JUMP]         = { "Rocket Jump",         F_TIMED, G_NONE },
    [CHAOS_EXPLODING_RUPEES]    = { "Exploding Rupees",    F_TIMED, G_NONE },
    [CHAOS_ACHIEVEMENTS]        = { "Achievement Unlocked", F_TIMED, G_NONE },
    [CHAOS_COMMENTATOR]         = { "Sports Commentator",  F_TIMED, G_NONE },
    [CHAOS_DAMAGE_NUMBERS]      = { "Damage Numbers",      F_TIMED, G_NONE },
    [CHAOS_POPUP_ADS]           = { "Pop-Up Ads",          F_TIMED, G_NONE },
    [CHAOS_FAKE_CHAT]           = { "Fake Chat",           F_TIMED, G_NONE },
    [CHAOS_MEME_TEXT]           = { "Top Text, Bottom Text", F_TIMED, G_NONE },
    [CHAOS_CENSORED]            = { "Censored",            F_TIMED, G_NONE },
    [CHAOS_RATE_ROOM]           = { "Rate This Room",      F_TIMED, G_NONE },
    [CHAOS_TRANSLATION_ERROR]   = { "Translation Error",   F_TIMED, G_TEXT },
    [CHAOS_SLOW_TALKER]         = { "Slow Talker",         F_TIMED, G_NONE },
    [CHAOS_WINGDINGS]           = { "Wingdings",           F_TIMED, G_TEXT },
    [CHAOS_LOADING_SCREEN]      = { "Loading Screen",      F_TIMED, G_FAKE },
    [CHAOS_BUFFERING]           = { "Buffering",           F_TIMED, G_FAKE },
    [CHAOS_EMOJI]               = { "Emoji Reactions",     F_TIMED, G_NONE },
    [CHAOS_CAPTCHA]             = { "Captcha",             F_TIMED, G_GAME },
    [CHAOS_SLOT_MACHINE]        = { "Slot Machine",        F_TIMED, G_GAME },
    [CHAOS_COIN_FLIP]           = { "Coin Flip",           F_TIMED, G_GAME },
    [CHAOS_ARE_YOU_SURE]        = { "Are You Sure?",       F_TIMED, G_GAME },
    [CHAOS_PINBALL]             = { "Pinball",             F_TIMED, G_NONE },
    [CHAOS_TRAMPOLINE_WALLS]    = { "Trampoline Walls",    F_TIMED, G_NONE },
    [CHAOS_HELICOPTER]          = { "Helicopter",          F_TIMED, G_NONE },
    [CHAOS_JETPACK]             = { "Jetpack",             F_TIMED, G_NONE },
    [CHAOS_TORNADO]             = { "Tornado",             F_TIMED, G_NONE },
    [CHAOS_BUBBLE_LINK]         = { "Bubble Link",         F_TIMED, G_GRAVITY },
    [CHAOS_RUBBER_LINK]         = { "Rubber Link",         F_TIMED, G_NONE },
    [CHAOS_KILL_CAM]            = { "Kill Cam",            F_TIMED, G_NONE },
    [CHAOS_HIT_STOP]            = { "Hit Stop",            F_TIMED, G_NONE },
    [CHAOS_DRAMATIC_ZOOM]       = { "Dramatic Zoom",       F_TIMED, G_CAMERA },
    [CHAOS_SPEED_LINES]         = { "Speed Lines",         F_TIMED, G_NONE },
    [CHAOS_CONFETTI_RAIN]       = { "Confetti Rain",       F_TIMED, G_NONE },
    [CHAOS_BUBBLES]             = { "Bubbles",             F_TIMED, G_NONE },
    [CHAOS_GIANT_FOOTSTEPS]     = { "Giant Footsteps",     F_TIMED, G_NONE },
    [CHAOS_SLIP_N_SLIDE]        = { "Slip 'n Slide",       F_TIMED, G_NONE },
    /* The effect pack Custom_Chaos_Plus (CHAOS_PACK_PLUS) */
    [CHAOS_FIRE_TRAIL]             = { "Fire Trail",                F_TIMED,           G_NONE },
    [CHAOS_FROST_TOUCH]            = { "Frost Touch",               F_TIMED,           G_NONE },
    [CHAOS_DINS_HICCUPS]           = { "Din's Fire Hiccups",        F_TIMED,           G_NONE },
    [CHAOS_LENS_LOCK]              = { "Lens Lock",                 F_TIMED,           G_NONE },
    [CHAOS_HOOKSHOT_YANK]          = { "Hookshot Yank",             F_TIMED,           G_NONE },
    [CHAOS_MEGATON_STEPS]          = { "Megaton Steps",             F_TIMED,           G_NONE },
    [CHAOS_SPIN_TO_WIN]            = { "Spin to Win",               F_TIMED,           G_SWING },
    [CHAOS_JUMP_ATTACK_ONLY]       = { "Jump Attack Only",          F_TIMED,           G_SWING },
    [CHAOS_LEAKY_BOMB_BAG]         = { "Leaky Bomb Bag",            F_TIMED,           G_NONE },
    [CHAOS_ARROW_RAIN]             = { "Arrow Rain",                F_TIMED,           G_NONE },
    [CHAOS_OWL_ADVICE]             = { "Owl Advice",                F_SAFE,            G_NONE },
    [CHAOS_STATUE_LINK]            = { "Statue Link",               F_TIMED,           G_NONE },
    [CHAOS_STORM_CLOUD]            = { "Personal Storm Cloud",      F_TIMED,           G_NONE },
    [CHAOS_HEAT_WAVE]              = { "Heat Wave",                 F_TIMED,           G_NONE },
    [CHAOS_QUICKSAND]              = { "Quicksand",                 F_TIMED,           G_NONE },
    [CHAOS_NORTHERN_LIGHTS]        = { "Northern Lights",           F_TIMED,           G_LIGHT },
    [CHAOS_ECLIPSE]                = { "Eclipse",                   F_TIMED,           G_LIGHT },
    [CHAOS_REWIND_HOUR]            = { "Rewind Hour",               0,                 G_NONE },
    [CHAOS_HAUNTED_ROOM]           = { "Haunted Room",              F_TIMED,           G_LIGHT },
    [CHAOS_HAILSTORM]              = { "Hailstorm",                 F_TIMED,           G_NONE },
    [CHAOS_METEOR_SHOWER]          = { "Meteor Shower",             F_TIMED,           G_NONE },
    [CHAOS_SNEAKY_BOMB]            = { "Sneaky Bomb",               0,                 G_NONE },
    [CHAOS_FALLING_CRATE]          = { "Falling Crate",             0,                 G_NONE },
    [CHAOS_SHADOW_HAND]            = { "Shadow Hand",               F_TIMED,           G_NONE },
    [CHAOS_YOU_DIED]               = { "YOU DIED",                  F_TIMED,           G_NONE },
    [CHAOS_STAMINA_BAR]            = { "Stamina Bar",               F_TIMED,           G_NONE },
    [CHAOS_DODGE_MASTER]           = { "Dodge Master",              F_TIMED,           G_DAMAGE },
    [CHAOS_GLASS_ANKLES]           = { "Glass Ankles",              F_TIMED,           G_NONE },
    [CHAOS_JUMP_BUTTON]            = { "Jump Button",               F_TIMED,           G_NONE },
    [CHAOS_GOOMBA_STOMP]           = { "Goomba Stomp",              F_TIMED,           G_NONE },
    [CHAOS_STAR_POWER]             = { "Star Power",                F_TIMED,           G_NONE },
    [CHAOS_LIGHTNING_BOLT]         = { "Lightning Bolt",            F_TIMED,           G_ENEMY_SIZE },
    [CHAOS_STORM_CIRCLE]           = { "Storm Circle",              F_TIMED,           G_NONE },
    [CHAOS_HUNGER]                 = { "Hunger",                    F_TIMED,           G_NONE },
    [CHAOS_NOTHING_PERSONAL]       = { "Nothing Personal",          F_TIMED,           G_NONE },
    [CHAOS_SWAP_PLACES]            = { "Swap Places",               F_TIMED,           G_NONE },
    [CHAOS_STOP_MOTION]            = { "Stop Motion",               F_TIMED,           G_NONE },
    [CHAOS_GRID_WALK]              = { "Grid Walk",                 F_TIMED,           G_STICK },
    [CHAOS_ORBIT]                  = { "Orbit",                     F_TIMED,           G_STICK },
    [CHAOS_ROLLING_STONE]          = { "Rolling Stone",             F_TIMED,           G_NONE },
    [CHAOS_LUNGE]                  = { "Lunge",                     F_TIMED,           G_NONE },
    [CHAOS_BELLY_FLOP]             = { "Belly Flop",                F_TIMED,           G_NONE },
    [CHAOS_SLIPPERY_GRIP]          = { "Slippery Grip",             F_TIMED,           G_NONE },
    [CHAOS_STICKY_WALLS]           = { "Sticky Walls",              F_TIMED,           G_NONE },
    [CHAOS_HUMAN_CANNONBALL]       = { "Human Cannonball",          F_TIMED,           G_NONE },
    [CHAOS_GLUED_FEET]             = { "Glued Feet",                F_TIMED,           G_NONE },
    [CHAOS_HEALTH_BARS]            = { "Health Bars",               F_TIMED,           G_NONE },
    [CHAOS_ELITE_ENEMY]            = { "Elite Enemy",               F_TIMED,           G_NONE },
    [CHAOS_BOO_RULES]              = { "Boo Rules",                 F_TIMED,           G_NONE },
    [CHAOS_SHRINKING_ENEMIES]      = { "Shrinking Enemies",         F_TIMED,           G_ENEMY_SIZE },
    [CHAOS_GROWING_ENEMIES]        = { "Growing Enemies",           F_TIMED,           G_ENEMY_SIZE },
    [CHAOS_ENEMY_PINATA]           = { "Enemy Pinata",              F_TIMED,           G_NONE },
    [CHAOS_ENEMY_SWAP]             = { "Enemy Swap",                F_TIMED,           G_NONE },
    [CHAOS_EXPLODING_POTS]         = { "Exploding Pots",            F_TIMED,           G_NONE },
    [CHAOS_GRASS_BOMBS]            = { "Grass Bombs",               F_TIMED,           G_NONE },
    [CHAOS_LIVING_BUSHES]          = { "Living Bushes",             F_TIMED,           G_NONE },
    [CHAOS_DROP_IN]                = { "Drop In",                   0,                 G_NONE },
    [CHAOS_RESPECTFUL_ENEMIES]     = { "Respectful Enemies",        F_TIMED,           G_ENEMY_DRAW },
    [CHAOS_CLUMSY_ENEMIES]         = { "Clumsy Enemies",            F_TIMED,           G_ENEMY_DRAW },
    [CHAOS_CRT_SCANLINES]          = { "CRT Scanlines",             F_TIMED,           G_NONE },
    [CHAOS_SILENT_FILM]            = { "Silent Film",               F_TIMED,           G_MONO },
    [CHAOS_ENEMY_CAM]              = { "Enemy Cam",                 F_TIMED,           G_CAMERA },
    [CHAOS_SURVIVAL_HORROR]        = { "Survival Horror",           F_TIMED,           G_CAMERA },
    [CHAOS_SELFIE_CAM]             = { "Selfie Cam",                F_TIMED,           G_CAMERA },
    [CHAOS_ANKLE_CAM]              = { "Ankle Cam",                 F_TIMED,           G_CAMERA },
    [CHAOS_SIDE_SCROLLER]          = { "Side-Scroller",             F_TIMED,           G_CAMERA },
    [CHAOS_DOLLY_ZOOM]             = { "Dolly Zoom",                F_TIMED,           G_FOV },
    [CHAOS_MOUSE_CURSOR]           = { "Mouse Cursor",              F_TIMED,           G_NONE },
    [CHAOS_INK_SPLATS]             = { "Ink Splats",                F_TIMED,           G_NONE },
    [CHAOS_RAINDROPS]              = { "Raindrops on the Lens",     F_TIMED,           G_NONE },
    [CHAOS_DEAL_WITH_IT]           = { "Deal With It",              F_TIMED,           G_NONE },
    [CHAOS_BUTTON_MASH]            = { "Button Mash",               F_TIMED,           G_GAME },
    [CHAOS_RED_LIGHT]              = { "Red Light, Green Light",    F_TIMED,           G_NONE },
    [CHAOS_SEARCHLIGHT]            = { "Searchlight",               F_TIMED,           G_NONE },
    [CHAOS_BALANCE_BEAM]           = { "Balance Beam",              F_TIMED,           G_GAME },
    [CHAOS_QUICK_DRAW]             = { "Quick Draw",                F_TIMED,           G_GAME },
    [CHAOS_BOMB_DEFUSE]            = { "Bomb Defuse",               F_TIMED,           G_GAME },
    [CHAOS_STARING_CONTEST]        = { "Staring Contest",           F_TIMED,           G_GAME },
    [CHAOS_THICK_SKIN]             = { "Thick Skin",                F_TIMED,           G_DAMAGE },
    [CHAOS_GOLDEN_HOUR]            = { "Golden Hour",               F_TIMED,           G_NONE },
    [CHAOS_AMMO_CRATE]             = { "Ammo Crate",                F_SAFE,            G_NONE },
    [CHAOS_MAGIC_REFILL]           = { "Magic Refill",              F_SAFE,            G_NONE },
    [CHAOS_SHARP_SWORD]            = { "Sharp Sword",               F_TIMED,           G_NONE },
    [CHAOS_FREE_SHOPPING]          = { "Free Shopping",             F_TIMED,           G_NONE },
    [CHAOS_BODYGUARD_FAIRY]        = { "Bodyguard Fairy",           F_TIMED,           G_NONE },
    [CHAOS_TO_BE_CONTINUED]        = { "To Be Continued",           F_TIMED,           G_NONE },
    [CHAOS_MUCH_WOW]               = { "Much Wow",                  F_TIMED,           G_NONE },
    [CHAOS_EMERGENCY_MEETING]      = { "Emergency Meeting",         0,                 G_NONE },
    [CHAOS_WIDE_LINK]              = { "Wide Link",                 F_TIMED,           G_SIZE },
    [CHAOS_STONKS]                 = { "Stonks",                    F_TIMED,           G_NONE },
    [CHAOS_THATS_ILLEGAL]          = { "Wait, That's Illegal",      F_TIMED,           G_NONE },
    [CHAOS_POWER_LEVEL]            = { "Over 9000",                 F_TIMED,           G_NONE },
    [CHAOS_DIRECTED_BY]            = { "Directed By",               0,                 G_NONE },
    [CHAOS_DEEP_FRIED]             = { "Deep Fried",                F_TIMED,           G_LIGHT },
    [CHAOS_TOUCH_GRASS]            = { "Touch Grass",               F_TIMED,           G_HEALTH },
    [CHAOS_UNSKIPPABLE]            = { "Unskippable Cutscene",      0,                 G_NONE },
    [CHAOS_BLUE_SHELL]             = { "Blue Shell",                0,                 G_NONE },
    [CHAOS_BANANA_PEELS]           = { "Banana Peels",              F_TIMED,           G_NONE },
    [CHAOS_BULLET_BILL]            = { "Bullet Bill",               F_TIMED,           G_NONE },
    [CHAOS_KATAMARI]               = { "Katamari",                  F_TIMED,           G_NONE },
    [CHAOS_FINISH_HIM]             = { "FINISH HIM!",               F_TIMED,           G_NONE },
    [CHAOS_SMASH_PERCENT]          = { "Smash Percent",             F_TIMED,           G_DAMAGE },
    [CHAOS_SPIN_DASH]              = { "Spin Dash",                 F_TIMED,           G_NONE },
    [CHAOS_CARDBOARD_BOX]          = { "Cardboard Box",             F_TIMED,           G_NONE },
    [CHAOS_WILD_ENCOUNTER]         = { "Wild Encounter",            F_TIMED,           G_NONE },
    [CHAOS_INVASION]               = { "Invasion",                  F_TIMED,           G_NONE },
    [CHAOS_HONK]                   = { "Honk",                      F_TIMED,           G_CITEMS },
    [CHAOS_HEARTBEAT]              = { "Heartbeat",                 F_TIMED,           G_FOV },
    [CHAOS_COMIC_BOOK]             = { "Comic Book",                F_TIMED,           G_NONE },
    [CHAOS_DIGITAL_RAIN]           = { "Digital Rain",              F_TIMED,           G_NONE },
    [CHAOS_CAMCORDER]              = { "Camcorder",                 F_TIMED,           G_NONE },
    [CHAOS_SHRINKING_SCREEN]       = { "Shrinking Screen",          F_TIMED,           G_NONE },
    [CHAOS_GIANT_HUD]              = { "Giant HUD",                 F_TIMED,           G_NONE },
    [CHAOS_SPEEDING_TICKET]        = { "Speeding Ticket",           F_TIMED,           G_NONE },
    [CHAOS_COMMERCIAL_BREAK]       = { "Commercial Break",          0,                 G_NONE },
    [CHAOS_MOTION_BLUR]            = { "Motion Blur",               F_TIMED,           G_NONE },
    [CHAOS_OVER_THE_SHOULDER]      = { "Over the Shoulder",         F_TIMED,           G_CAMERA },
    [CHAOS_JUMP_CUTS]              = { "Jump Cuts",                 F_TIMED,           G_CAMERA },
    [CHAOS_FLASHLIGHT]             = { "Flashlight",                F_TIMED,           G_NONE },
    [CHAOS_NEWS_TICKER]            = { "News Ticker",               F_TIMED,           G_NONE },
    [CHAOS_GAME_BOY]               = { "Game Boy",                  F_TIMED,           G_MONO },
    [CHAOS_DOUBLE_JUMP]            = { "Double Jump",               F_TIMED,           G_NONE },
    [CHAOS_BLJ]                    = { "Backwards Long Jump",       F_TIMED,           G_NONE },
    [CHAOS_MOMENTUM]               = { "Momentum",                  F_TIMED,           G_SPEED },
    [CHAOS_WIDE_TURNS]             = { "Wide Turns",                F_TIMED,           G_STICK },
    [CHAOS_CRAB_WALK]              = { "Crab Walk",                 F_TIMED,           G_STICK },
    [CHAOS_SIDEHOPS]               = { "Sidehops",                  F_TIMED,           G_STICK },
    [CHAOS_HYDRA]                  = { "Hydra",                     F_TIMED,           G_NONE },
    [CHAOS_BULLET_HELL]            = { "Bullet Hell",               F_TIMED,           G_NONE },
    [CHAOS_PICKPOCKETS]            = { "Pickpockets",               F_TIMED,           G_NONE },
    [CHAOS_PRICE_SURGE]            = { "Price Surge",               F_TIMED,           G_NONE },
    [CHAOS_PANIC_MODE]             = { "Panic Mode",                F_TIMED,           G_NPC },
    [CHAOS_TRASH_TALK]             = { "Trash Talk",                F_TIMED,           G_NONE },
    [CHAOS_TINY_ARMY]              = { "Tiny Army",                 0,                 G_NONE },
    [CHAOS_FLOATING_ENEMIES]       = { "Floating Enemies",          F_TIMED,           G_NONE },
    [CHAOS_MAGNETIC_ENEMIES]       = { "Magnetic Enemies",          F_TIMED,           G_NONE },
    [CHAOS_LOVESTRUCK]             = { "Lovestruck",                F_TIMED,           G_NONE },
    [CHAOS_GIANT_NPCS]             = { "Giant NPCs",                F_TIMED,           G_NPC },
    [CHAOS_WRONG_LINES]            = { "Wrong Lines",               F_TIMED,           G_TEXT },
    [CHAOS_SPREAD_SHOT]            = { "Spread Shot",               F_TIMED,           G_NONE },
    [CHAOS_NEGATIVE_RUPEES]        = { "Negative Rupees",           F_TIMED,           G_NONE },
    [CHAOS_SWORD_TOSS]             = { "Sword Toss",                F_TIMED,           G_SWING },
    [CHAOS_BLOOD_MAGIC]            = { "Blood Magic",               F_TIMED,           G_NONE },
    [CHAOS_RUSTY_SWORD]            = { "Rusty Sword",               F_TIMED,           G_NONE },
    [CHAOS_BOMBCHU_SWAP]           = { "Bombchu Swap",              F_TIMED,           G_BOMBS },
    [CHAOS_LONGEST_HOOKSHOT]       = { "Longest Hookshot",          F_TIMED,           G_NONE },
    [CHAOS_STUCK_MASK]             = { "Stuck Mask",                F_TIMED,           G_NONE },
    [CHAOS_HOT_POTATO]             = { "Hot Potato",                F_TIMED,           G_NONE },
    [CHAOS_ELECTRIC_WALLS]         = { "Electric Walls",            F_TIMED,           G_NONE },
    [CHAOS_DONT_STOP]              = { "Don't Stop Moving",         F_TIMED,           G_NONE },
    [CHAOS_BLOODLUST]              = { "Bloodlust",                 F_TIMED,           G_NONE },
    [CHAOS_GLASS_CANNON]           = { "Glass Cannon",              F_TIMED,           G_DAMAGE },
    [CHAOS_SNIPER_DOT]             = { "Sniper Dot",                F_TIMED,           G_NONE },
    [CHAOS_GET_OUT]                = { "Get Out",                   F_TIMED,           G_NONE },
    [CHAOS_NO_HEALING]             = { "No Healing",                F_TIMED,           G_HEALTH },
    [CHAOS_HOLD_IT]                = { "Hold It",                   F_TIMED,           G_NONE },
    [CHAOS_CURSED_TRAIL]           = { "Cursed Trail",              F_TIMED,           G_NONE },
    [CHAOS_MINE_FIELD]             = { "Mine Field",                F_TIMED,           G_NONE },
    [CHAOS_FORBIDDEN_BUTTON]       = { "Forbidden Button",          F_TIMED,           G_NONE },
    [CHAOS_MEDUSA]                 = { "Medusa",                    F_TIMED,           G_NONE },
    [CHAOS_STALKER]                = { "Stalker",                   F_TIMED,           G_NONE },
    [CHAOS_RUPEE_ARMOR]            = { "Rupee Armor",               F_TIMED,           G_DAMAGE },
    [CHAOS_BOMB_PROOF]             = { "Bomb Proof",                F_TIMED,           G_DAMAGE },
    [CHAOS_BIG_HEARTS]             = { "Big Hearts",                F_TIMED,           G_HEALTH },
    [CHAOS_THREE_HIT_SHIELD]       = { "Three-Hit Shield",          F_TIMED,           G_DAMAGE },
    [CHAOS_SLOW_ENEMIES]           = { "Slow Enemies",              F_TIMED,           G_NONE },
    [CHAOS_UNSHAKABLE]             = { "Unshakable",                F_TIMED,           G_KNOCK },
    /* The effect pack Custom_Chaos_Show (CHAOS_PACK_SHOW) */
    [CHAOS_PRESS_F]                = { "Press F",                  F_TIMED,           G_NONE },
    [CHAOS_SUS]                    = { "Sus",                      F_TIMED,           G_NONE },
    [CHAOS_HEAD_OUT]               = { "Ight Imma Head Out",       F_TIMED,           G_NONE },
    [CHAOS_UNO_REVERSE]            = { "UNO Reverse",              F_TIMED,           G_NONE },
    [CHAOS_ONLY_IN_OHIO]           = { "Only in Ohio",             F_TIMED,           G_NONE },
    [CHAOS_POV]                    = { "POV",                      F_SAFE,            G_NONE },
    [CHAOS_CLICKBAIT]              = { "Clickbait",                F_TIMED,           G_NONE },
    [CHAOS_YEET]                   = { "Yeet",                     F_TIMED,           G_NONE },
    [CHAOS_CREEPER]                = { "Creeper",                  F_TIMED,           G_NONE },
    [CHAOS_TETRIS]                 = { "Tetris Blocks",            F_TIMED,           G_NONE },
    [CHAOS_WEAPON_DURABILITY]      = { "Weapon Durability",        F_TIMED,           G_NONE },
    [CHAOS_DOOM_FACE]              = { "Doom Face",                F_TIMED,           G_NONE },
    [CHAOS_GRUNT_BIRTHDAY]         = { "Grunt Birthday Party",     F_TIMED,           G_NONE },
    [CHAOS_HOTLINE]                = { "Hotline Mode",             F_TIMED,           G_MONO },
    [CHAOS_KIRBY]                  = { "Kirby Inhale",             F_TIMED,           G_SWING },
    [CHAOS_BATTLE_SCREEN]          = { "Battle Screen",            F_TIMED,           G_NONE },
    [CHAOS_RING_LOSS]              = { "Ring Loss",                F_TIMED,           G_DAMAGE },
    [CHAOS_SMASH_BALL]             = { "Smash Ball",               F_TIMED,           G_NONE },
    [CHAOS_NOOK_LOAN]              = { "Nook Loan",                F_TIMED,           G_NONE },
    [CHAOS_GETTING_OVER_IT]        = { "Getting Over It",          F_TIMED,           G_STICK },
    [CHAOS_QWOP]                   = { "QWOP Legs",                F_TIMED,           G_STICK },
    [CHAOS_FLASHBACK]              = { "Flashback",                F_SAFE,            G_NONE },
    [CHAOS_PLOT_TWIST]             = { "Plot Twist",               0,                 G_NONE },
    [CHAOS_STUDIO_AUDIENCE]        = { "Live Studio Audience",     F_TIMED,           G_NONE },
    [CHAOS_PREVIOUSLY_ON]          = { "Previously On",            F_SAFE,            G_NONE },
    [CHAOS_DRAMATIC_DEATH]         = { "Dramatic Death",           F_TIMED,           G_NONE },
    [CHAOS_DREAM_SEQUENCE]         = { "Dream Sequence",           F_TIMED,           G_MONO },
    [CHAOS_VILLAIN_MONOLOGUE]      = { "Villain Monologue",        F_TIMED,           G_NONE },
    [CHAOS_CLIFFHANGER]            = { "Cliffhanger",              F_SAFE,            G_NONE },
    [CHAOS_BEHIND_THE_SCENES]      = { "Behind the Scenes",        F_TIMED,           G_NONE },
    [CHAOS_OPENING_CREDITS]        = { "Opening Credits",          F_TIMED,           G_NONE },
    [CHAOS_COOL_GUYS]              = { "Cool Guys Walk Away",      F_TIMED,           G_NONE },
    [CHAOS_PHOTO_FILTERS]          = { "Photo Filters",            F_TIMED,           G_MONO },
    [CHAOS_STREAMER_MODE]          = { "Streamer Mode",            F_TIMED,           G_NONE },
    [CHAOS_HELPFUL_ASSISTANT]      = { "Helpful Assistant",        F_TIMED,           G_NONE },
    [CHAOS_HELMET_CAM]             = { "Helmet Cam",               F_TIMED,           G_CAMERA },
    [CHAOS_FILM_NOIR]              = { "Film Noir",                F_TIMED,           G_MONO },
    [CHAOS_JUMPSCARE]              = { "Jumpscare",                F_TIMED,           G_NONE },
    /* The effect pack Custom_Chaos_Brawl (CHAOS_PACK_BRAWL) */
    [CHAOS_GIGACHAD]               = { "Gigachad",                 F_TIMED,           G_MONO },
    [CHAOS_ENEMY_SHIELDS]          = { "Enemy Shields",            F_TIMED,           G_NONE },
    [CHAOS_TWINS]                  = { "Twins",                    F_TIMED,           G_NONE },
    [CHAOS_HUNGRY_ENEMIES]         = { "Hungry Enemies",           F_TIMED,           G_NONE },
    [CHAOS_SORE_LOSERS]            = { "Sore Losers",              F_TIMED,           G_NONE },
    [CHAOS_HECKLERS]               = { "Hecklers",                 F_TIMED,           G_NONE },
    [CHAOS_BOUNTY_TARGET]          = { "Bounty Target",            F_TIMED,           G_NONE },
    [CHAOS_PACK_TACTICS]           = { "Pack Tactics",             F_TIMED,           G_NONE },
    [CHAOS_GRUDGE_HOLDER]          = { "Grudge Holder",            F_TIMED,           G_NONE },
    [CHAOS_HEALERS]                = { "Healers",                  F_TIMED,           G_NONE },
    [CHAOS_ADAPTIVE_ENEMIES]       = { "Adaptive Enemies",         F_TIMED,           G_NONE },
    [CHAOS_REVENGE]                = { "Revenge",                  F_TIMED,           G_NONE },
    [CHAOS_HIT_AND_RUN]            = { "Hit and Run",              F_TIMED,           G_NONE },
    [CHAOS_FRONT_ARMOR]            = { "Front Armor",              F_TIMED,           G_NONE },
    [CHAOS_ELEMENTAL_ENEMIES]      = { "Elemental Enemies",        F_TIMED,           G_NONE },
    [CHAOS_MEGA_ARROWS]            = { "Mega Arrows",              F_TIMED,           G_NONE },
    [CHAOS_STICKY_BOMBS]           = { "Sticky Bombs",             F_TIMED,           G_NONE },
    [CHAOS_HOMING_BOMBCHUS]        = { "Homing Bombchus",          F_TIMED,           G_NONE },
    [CHAOS_BOOMERANG_THROWS]       = { "Boomerang Throws",         F_TIMED,           G_NONE },
    [CHAOS_HEAVY_SWORD]            = { "Heavy Sword",              F_TIMED,           G_DAMAGE },
    [CHAOS_MYSTERY_ARROWS]         = { "Mystery Arrows",           F_TIMED,           G_NONE },
    [CHAOS_ITEM_COOLDOWN]          = { "Item Cooldown",            F_TIMED,           G_NONE },
    [CHAOS_LOOT_BOXES]             = { "Loot Boxes",               F_TIMED,           G_NONE },
    [CHAOS_PAY_TO_WIN]             = { "Pay to Win",               F_TIMED,           G_NONE },
    [CHAOS_DLC_ITEMS]              = { "DLC Items",                F_TIMED,           G_NONE },
    [CHAOS_TRIPLE_BOMBS]           = { "Triple Bombs",             F_TIMED,           G_NONE },
    [CHAOS_MIRROR_DAMAGE]          = { "Mirror Damage",            F_TIMED,           G_NONE },
    [CHAOS_EXPLODING_DOORS]        = { "Exploding Doors",          F_TIMED,           G_NONE },
    [CHAOS_LASER_GRID]             = { "Laser Grid",               F_TIMED,           G_NONE },
    [CHAOS_SQUARE_ONE]             = { "Back to Square One",       F_TIMED,           G_NONE },
    [CHAOS_VAMPIRE]                = { "Vampire",                  F_TIMED,           G_NONE },
    [CHAOS_NO_PAUSE]               = { "No Pause",                 F_TIMED,           G_NONE },
    [CHAOS_CURSED_BLADE]           = { "Cursed Blade",             F_TIMED,           G_NONE },
    [CHAOS_OVERHEAT]               = { "Overheat",                 F_TIMED,           G_NONE },
    [CHAOS_ANKLE_WEIGHTS]          = { "Ankle Weights",            F_TIMED,           G_NONE },
    [CHAOS_MUSCLE_LINK]            = { "Muscle Link",              F_TIMED,           G_NONE },
    [CHAOS_PUPPET_STRINGS]         = { "Puppet Strings",           F_TIMED,           G_BODY },
    [CHAOS_CUCCO_HEAD]             = { "Cucco Head",               F_TIMED,           G_HEAD },
    [CHAOS_ANIME_RUN]              = { "Anime Run",                F_TIMED,           G_BODY },
    [CHAOS_SWEATY_LINK]            = { "Sweaty Link",              F_TIMED,           G_NONE },
    [CHAOS_CLOWN_SHOES]            = { "Clown Shoes",              F_TIMED,           G_NONE },
    /* Built later, from the third list (also in Custom_Chaos_Brawl) */
    [CHAOS_TRIVIA_TIME]            = { "Trivia Time",              F_TIMED,           G_NONE },
};

ChaosState gChaosState;

static void Chaos_Pick(PlayState* play, int nested, u16 frames);

/*
 * Effect packs: each one is loaded, into the custom heap, only while one of
 * its effects is on (or waiting), and freed a little after the last one
 * ends. The effects from CHAOS_T_POSE on are each in one pack (kPackOf, from
 * chaos_packs.h).
 *
 * Room left for the rest of the game when a pack loads: in MM the custom heap
 * is 256 KB (the module takes about 95 of it, and the randomizer's own things
 * about 60), so a pack may leave 16 KB there; OoT's heap is 1 MB
 */
#define PACK_IDLE_FRAMES    (2 * FPS)
#if defined(GAME_MM)
# define PACK_RESERVE       0x4000
#else
# define PACK_RESERVE       0x8000
#endif

#define PACK_OF(effect, pack)   [(effect) - CHAOS_T_POSE] = (pack),
static const u8 kPackOf[CHAOS_MAX - CHAOS_T_POSE] = {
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
    ChaosLink_Fling,
    ChaosLink_SafeFall,
    ChaosScreen_Flash,
};

/* One of the module's own effects that a pack does in one game, where that
 * game has nothing of its own to do it with: Ocarina of Time has no bees and
 * Majora's Mask no Arwing (Custom_Chaos_DareGear/crossover.c builds them) */
#if defined(GAME_OOT)
# define PACK_BORROWED      CHAOS_BEES
#else
# define PACK_BORROWED      CHAOS_ARWING
#endif

static int Chaos_PackOf(int effect)
{
    if (effect == PACK_BORROWED)
        return CHAOS_PACK_DARE_GEAR;
    if (effect >= CHAOS_T_POSE && effect < CHAOS_MAX)
        return kPackOf[effect - CHAOS_T_POSE];
    return -1;
}

const ChaosPackApi* ChaosFx_Pack(int pack)
{
    return sPacks[pack].api;
}

/* The effect's pack is loaded (or it needs none) */
static int Chaos_PackLoad(int effect)
{
    ChaosPackInfo* info;
    int i;

    i = Chaos_PackOf(effect);
    if (i < 0 || sPacks[i].api)
        return 1;
    info = &gChaosPacks[i];
    if (!info->vramStart)
        return 0;
    /* Nothing is lost if there's no room: another effect is picked. It
     * leaves room for what the game itself loads there (the enemy
     * randomizer's memory, the other game's items) */
    sPacks[i].ram = mallocWithReserve(info->vramEnd - info->vramStart, PACK_RESERVE);
    if (!sPacks[i].ram)
        return 0;
    Overlay_Load(info->vromStart, info->vromEnd, info->vramStart, info->vramEnd, sPacks[i].ram);
    sPacks[i].api = (const ChaosPackApi*)((u32)sPacks[i].ram + (info->api - info->vramStart));
    sPacks[i].idle = 0;
    sPacks[i].api->init(&kChaosCore);
    return 1;
}

/* Packs none of whose effects is on go away after a while */
static void Chaos_PackIdle(void)
{
    int busy;

    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (!sPacks[i].api)
            continue;
        busy = 0;
        for (int j = 0; j < SLOTS; ++j)
        {
            ChaosSlot* s = &gChaosState.slots[j];
            if ((s->state == SLOT_TIMED || s->state == SLOT_WAIT) && Chaos_PackOf(s->effect) == i)
                busy = 1;
        }
        if (busy || sPacks[i].api->busy())
        {
            sPacks[i].idle = 0;
            continue;
        }
        if (++sPacks[i].idle < PACK_IDLE_FRAMES)
            continue;
        sPacks[i].api = NULL;
        free(sPacks[i].ram);
        sPacks[i].ram = NULL;
    }
}

/*
 * Helpers for the other files
 */
int ChaosFx_Running(int effect)
{
    return (gChaosState.running[effect >> 5] >> (effect & 31)) & 1;
}

ChaosSlot* ChaosFx_Slot(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED && s->effect == effect)
            return s;
    }
    return NULL;
}

int ChaosFx_Rand(int n)
{
    if (n <= 1)
        return 0;
    return (int)(Rand_ZeroOne() * n) % n;
}

f32 ChaosFx_RandF(f32 min, f32 max)
{
    return min + Rand_ZeroOne() * (max - min);
}

void ChaosFx_SetHealth(s16 health)
{
    if (health < 0)
        health = 0;
    if (health > gSave.info.playerData.healthCapacity)
        health = gSave.info.playerData.healthCapacity;
    gSave.info.playerData.health = health;
    gChaosState.health = health;
}

Actor* ChaosFx_Enemies(PlayState* play)
{
    return play->actorCtx.actors[ACTORCAT_ENEMY].first;
}

/* An enemy that is still there: updating, with health left */
int ChaosFx_LiveEnemy(Actor* actor)
{
    return actor->update != NULL && actor->colChkInfo.health > 0;
}

int ChaosFx_EnemyCount(PlayState* play)
{
    int count;

    count = 0;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (ChaosFx_LiveEnemy(a))
            count++;
    }
    return count;
}

/* Vanilla EnBom: the frames to its explosion */
#if defined(GAME_OOT)
# define BOMB_TIMER(a)  (*(s16*)((u8*)(a) + 0x1f8))
#else
# define BOMB_TIMER(a)  (*(s16*)((u8*)(a) + 0x1f0))
#endif

void ChaosFx_BombFuse(Actor* bomb, s16 frames)
{
    BOMB_TIMER(bomb) = frames;
}

void ChaosFx_Explode(PlayState* play, const Vec3f* pos)
{
    Actor* bomb;

    bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos->x, pos->y, pos->z, 0, 0, 0, 0);
    if (bomb)
        ChaosFx_BombFuse(bomb, 1);
}

/* EnArrow flies off on its own only in the few frames after the player
 * shoots one (ARROW_WINDOW): the player counts it down before the arrow's
 * first update, so 2 lets this frame's arrows go */
Actor* ChaosFx_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return NULL;
    if (ARROW_WINDOW(link) < 2)
        ARROW_WINDOW(link) = 2;
    return Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ARROW, pos->x, pos->y, pos->z, pitch, yaw, 0, params);
}

void ChaosFx_End(int effect)
{
    ChaosSlot* slot;

    slot = ChaosFx_Slot(effect);
    if (slot)
        slot->left = 1;
}

int ChaosFx_Npc(Actor* actor)
{
    return actor->update != NULL && actor->category == ACTORCAT_NPC;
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

    ChaosCtl_End(play, effect);
    ChaosLink_End(play, effect);
    ChaosScreen_End(play, effect);
    ChaosWorld_End(play, effect);
    ChaosCombat_End(play, effect);
    ChaosCrowd_End(play, effect);
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->end(play, effect);
    }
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

    return ChaosCtl_CanPick(play, effect)
        && ChaosLink_CanPick(play, effect)
        && ChaosScreen_CanPick(play, effect)
        && ChaosWorld_CanPick(play, effect)
        && ChaosCombat_CanPick(play, effect)
        && ChaosCrowd_CanPick(play, effect);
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
    slot = ChaosFx_Slot(effect);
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
            if (ChaosFx_Running(CHAOS_HALF_DURATION) && effect != CHAOS_HALF_DURATION && effect != CHAOS_DOUBLE_DURATION)
                frames = (frames + 1) / 2;
            else if (ChaosFx_Running(CHAOS_DOUBLE_DURATION) && effect != CHAOS_HALF_DURATION && effect != CHAOS_DOUBLE_DURATION)
                frames *= 2;
        }
        slot->state = SLOT_TIMED;
        slot->total = slot->left = frames;
        Chaos_Refresh();

        ChaosCtl_Start(play, effect);
        ChaosLink_Start(play, effect);
        ChaosScreen_Start(play, effect);
        ChaosWorld_Start(play, effect);
        ChaosCombat_Start(play, effect);
        ChaosCrowd_Start(play, effect);
        if (pack >= 0)
            sPacks[pack].api->start(play, effect);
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
    static u16 sList[CHAOS_MAX];
    int count;
    int i;

    count = 0;
    for (i = 0; i < CHAOS_MAX; ++i)
    {
        if (Chaos_CanPick(play, i, nested))
            sList[count++] = i;
    }
    while (count)
    {
        i = ChaosFx_Rand(count);
        if (Chaos_PackCanPick(play, sList[i]))
        {
            Chaos_Start(play, sList[i], frames);
            return;
        }
        sList[i] = sList[--count];
    }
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
#define TEST_Y          44
#define TEST_LINE       12

static void Chaos_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u8 r, u8 g, u8 b, u8 a);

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
    if (!Chaos_CanRun(play, effect) || !Chaos_PackCanPick(play, effect))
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
 * has L, A, B and the D-pad to itself */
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
    sTest.open = gChaosState.ctrl && (cur & L_TRIG);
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

static void Chaos_TestText(Gfx** dl, int x, int y, const char* str, u32 rgb)
{
    gDPSetPrimColor((*dl)++, 0, 0, rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff, 255);
    FontCustom_DrawStr(dl, x, y, str);
}

/* The list (numbers as on the Chaos page's order, from 1), and the note */
static void Chaos_TestDraw(Gfx** dlp)
{
    Gfx* dl;
    char line[48];
    const char* name;
    int effect;
    int y;
    int n;
    u32 color;

    dl = *dlp;
    if (sTest.open)
    {
        Draw_Init2D(&dl);
        Chaos_Rect(&dl, TEST_X - 4, TEST_Y - 4, TEST_X + 236, TEST_Y + (TEST_LINES + 2) * TEST_LINE + 2, 0, 0, 0, 190);
        Chaos_Rect(&dl, TEST_X - 4, TEST_Y + 1 + (TEST_LINES / 2 + 1) * TEST_LINE - 2, TEST_X + 236, TEST_Y + 1 + (TEST_LINES / 2 + 2) * TEST_LINE - 1, 90, 40, 140, 220);
        FontCustom_Setup(&dl);
        gDPSetTextureFilter(dl++, G_TF_POINT);
        Chaos_TestText(&dl, TEST_X, TEST_Y, "CHAOS TEST", 0xff60ff);
        for (int i = 0; i < TEST_LINES; ++i)
        {
            effect = (sTest.cursor + i - TEST_LINES / 2 + CHAOS_MAX) % CHAOS_MAX;
            Chaos_TestNumber(line, effect + 1);
            n = strlen(line);
            while (n < 4)
                line[n++] = ' ';
            name = kChaosEffects[effect].name;
            for (int k = 0; name[k] && n < 4 + 26; ++k)
                line[n++] = name[k];
            line[n] = 0;
            if (effect == sTest.cursor)
                color = 0xffff50;
            else if (Chaos_Allowed(effect))
                color = 0xffffff;
            else
                color = 0x909090;      /* Switched off on the Chaos page (A still runs it) */
            Chaos_TestText(&dl, TEST_X, TEST_Y + 1 + (i + 1) * TEST_LINE, line, color);
        }
        y = TEST_Y + 1 + (TEST_LINES + 1) * TEST_LINE;
        Chaos_TestText(&dl, TEST_X, y, "D-pad pick  A run  B stop all", 0x78dcff);
    }
    if (sTest.noteLeft)
    {
        /* What A did: started, or not here and now (see its rule on the Chaos page) */
        y = TEST_Y + (TEST_LINES + 2) * TEST_LINE + 8;
        name = kChaosEffects[sTest.noteEffect].name;
        Draw_Init2D(&dl);
        Chaos_Rect(&dl, TEST_X - 4, y - 3, TEST_X + 236, y + 2 * TEST_LINE, 0, 0, 0, 190);
        FontCustom_Setup(&dl);
        gDPSetTextureFilter(dl++, G_TF_POINT);
        Chaos_TestText(&dl, TEST_X, y, sTest.noteBad ? "Can't run here now:" : "Started:", sTest.noteBad ? 0xff5050 : 0x60ff60);
        Chaos_TestText(&dl, TEST_X, y + TEST_LINE, name, 0xffffff);
    }
    *dlp = dl;
}

/*
 * Effects about chaos itself
 */
static int Chaos_Meta(PlayState* play, int effect)
{
    int count;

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
        return 1;
    case CHAOS_ENCORE:
        if (gChaosState.lastEffect < CHAOS_MAX)
            Chaos_Start(play, gChaosState.lastEffect, 0);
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
        ret = ChaosLink_Fire(play, link, effect);
    if (ret < 0)
        ret = ChaosScreen_Fire(play, link, effect);
    if (ret < 0)
        ret = ChaosWorld_Fire(play, link, effect);
    if (ret < 0)
        ret = ChaosCombat_Fire(play, link, effect);
    if (ret < 0)
        ret = ChaosCrowd_Fire(play, link, effect);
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

    if (play->pauseCtx.state)
    {
        /* The pause menu shows the items on the buttons, and can save */
        ChaosWorld_Paused(play);
        ChaosCombat_Paused(play);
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
        ChaosCtl_NewScene();
        ChaosLink_NewScene();
        ChaosScreen_NewScene();
        ChaosWorld_NewScene();
        ChaosCombat_NewScene();
        ChaosCrowd_NewScene();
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
        if (ChaosFx_Running(CHAOS_OVERDRIVE))
            step = 2 * OVERDRIVE;
        else if (ChaosFx_Running(CHAOS_SLOWDOWN))
            step = 1;
        else if (ChaosFx_Running(CHAOS_NO_CHAOS))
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
        if (ChaosFx_Running(CHAOS_SUDDEN_DEATH))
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
    ChaosWorld_Update(play, link);
    ChaosCtl_Update(play, link);
    ChaosLink_Update(play, link);
    ChaosScreen_Update(play, link);
    ChaosCombat_Update(play, link);
    ChaosCrowd_Update(play, link);
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->update(play, link);
    }
    gChaosState.health = gSave.info.playerData.health;
    Chaos_PackIdle();
}

/*
 * On screen: a bar at the top that fills up to the next effect, and the
 * effects on the right, each with a bar of its time left
 */
static void Chaos_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u8 r, u8 g, u8 b, u8 a)
{
    if (x1 <= x0 || y1 <= y0)
        return;
    gDPPipeSync((*dl)++);
    gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor((*dl)++, 0, 0, r, g, b, a);
    gDPFillRectangle((*dl)++, x0, y0, x1, y1);
}

/* DVD Screensaver: the list's top right corner bounces off the edges (at a
 * width that fits the longest name) */
static void Chaos_Bounce(int* x, int* y)
{
    static s16 sX = 200;
    static s16 sY = 60;
    static s8 sDx = 2;
    static s8 sDy = 1;

    if (gChaosState.ctrl)
    {
        sX += sDx;
        sY += sDy;
        if (sX >= SCREEN_W - 8 || sX <= 170)
            sDx = -sDx;
        if (sY >= 240 - 8 - LIST_LINES * 18 || sY <= 10)
            sDy = -sDy;
    }
    *x = sX;
    *y = sY;
}

static void Chaos_DrawList(Gfx** dlp)
{
    Gfx* dl;
    ChaosSlot* slot;
    const char* name;
    u32 interval;
    u32 color;
    int fill;
    int width;
    int lines;
    int listX;
    int x;
    int y;

    dl = *dlp;
    Draw_Init2D(&dl);

    /* Time to the next effect */
    interval = (u32)gChaosState.config.interval * FPS * 2;
    fill = interval ? (int)(SCREEN_W * (gChaosState.timer > interval ? interval : gChaosState.timer) / interval) : 0;
    Chaos_Rect(&dl, 0, 0, SCREEN_W, 6, 0, 0, 0, 140);
    if (ChaosFx_Running(CHAOS_OVERDRIVE))
        Chaos_Rect(&dl, 0, 1, fill, 5, 255, 60, 255, 230);
    else if (ChaosFx_Running(CHAOS_SLOWDOWN))
        Chaos_Rect(&dl, 0, 1, fill, 5, 60, 120, 255, 230);
    else
        Chaos_Rect(&dl, 0, 1, fill, 5, 170, 60, 255, 230);
    if (Chaos_TestMode() && !sTest.open)
    {
        Chaos_Rect(&dl, 4, 8, 4 + 7 * 21 + 6, 22, 0, 0, 0, 140);
        FontCustom_Setup(&dl);
        gDPSetTextureFilter(dl++, G_TF_POINT);
        Chaos_TestText(&dl, 7, 10, "CHAOS TEST: hold L", 0xff60ff);
        Draw_Init2D(&dl);
    }

    /* The effects: name on a dark box, and a bar of the time left */
    listX = LIST_X;
    y = LIST_Y;
    if (ChaosFx_Running(CHAOS_DVD_SCREENSAVER))
        Chaos_Bounce(&listX, &y);
    lines = 0;
    for (int i = 0; i < SLOTS && lines < LIST_LINES; ++i)
    {
        slot = &gChaosState.slots[i];
        if (slot->state == SLOT_FREE)
            continue;
        lines++;

        name = kChaosEffects[slot->effect].name;
        width = strlen(name) * 7 + 1;
        x = listX - width;
        Draw_Init2D(&dl);
        Chaos_Rect(&dl, x - 3, y, listX + 3, y + 16, 0, 0, 0, 120);
        if (slot->state == SLOT_TIMED)
            Chaos_Rect(&dl, x, y + 13, x + (int)(width * slot->left / (slot->total ? slot->total : 1)), y + 15, 170, 60, 255, 230);

        FontCustom_Setup(&dl);
        gDPSetTextureFilter(dl++, G_TF_POINT);
        /* Yellow when new, white while it lasts, blue once it happened */
        if (slot->age < NEW_FRAMES)
            color = 0xffff50;
        else if (slot->state == SLOT_TIMED)
            color = 0xffffff;
        else
            color = 0x78dcff;
        gDPSetPrimColor(dl++, 0, 0, color >> 16, (color >> 8) & 0xff, color & 0xff, 255);
        FontCustom_DrawStr(&dl, x, y + 1, name);
        y += 18;
    }
    *dlp = dl;
}

/* Drawn into the opaque display list's buffer and called from the overlay's,
 * as the wisps' names are (multi_pos.c): the overlay buffer is small and the
 * game's HUD and text boxes need it */
static void Chaos_DrawHud(PlayState* play, int hud)
{
    Gfx* polyOpa;
    Gfx* dl;

    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    Draw_Init2D(&dl);

    ChaosScreen_PreDraw(play, &dl);
    if (hud && !Player_InCsMode(play))
    {
        if (!ChaosFx_Running(CHAOS_HIDDEN_CHAOS))
            Chaos_DrawList(&dl);
        ChaosCrowd_DrawHud(play, &dl);
        ChaosCtl_DrawHud(play, &dl);
        for (int i = 0; i < CHAOS_PACKS; ++i)
        {
            if (sPacks[i].api)
                sPacks[i].api->drawHud(play, &dl);
        }
        if (Chaos_TestMode())
            Chaos_TestDraw(&dl);
    }

    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
}

static void Chaos_ModDraw(PlayState* play, int hud)
{
    ChaosSlot* slot;

    if (play->pauseCtx.state)
        return;

    ChaosScreen_View(play);
    ChaosLink_PreDraw(play);
    ChaosWorld_PreDraw(play);
    ChaosCrowd_PreDraw(play);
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

    Chaos_DrawHud(play, hud);
}

static void Chaos_ModPostDraw(PlayState* play)
{
    /* What was changed only for the picture goes back, paused or not (the
     * packs first: they changed things after this module) */
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        if (sPacks[i].api)
            sPacks[i].api->postDraw(play);
    }
    ChaosLink_PostDraw(play);
    ChaosWorld_PostDraw(play);
    ChaosCrowd_PostDraw(play);
    if (!play->pauseCtx.state)
        ChaosScreen_PostDraw(play);
}

static const ChaosApi kChaosApi = {
    Chaos_ModUpdate,
    Chaos_ModDraw,
    Chaos_ModPostDraw,
    ChaosLink_Limb,
};

/* Type 0x11: the Chaos module for src/common/chaos.c, not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x11 }, 0, (void*)&kChaosApi };
