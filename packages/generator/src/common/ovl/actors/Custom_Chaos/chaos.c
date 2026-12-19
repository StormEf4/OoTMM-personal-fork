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
    [CHAOS_ARWING]              = { "Arwing Attack",      F_SAFE | F_OOT, G_NONE },
    [CHAOS_GIANT_ENEMIES]       = { "Giant Enemies",      F_TIMED, G_ENEMY_SIZE },
    [CHAOS_TINY_ENEMIES]        = { "Tiny Enemies",       F_TIMED, G_ENEMY_SIZE },
    [CHAOS_IRON_ENEMIES]        = { "Iron Enemies",       F_TIMED, G_IRON },
    [CHAOS_ENEMY_HEAL]          = { "Enemy Heal",         0,       G_NONE },
    [CHAOS_FREEZE_TAG]          = { "Freeze Tag",         F_TIMED, G_NONE },
    [CHAOS_LIKE_LIKE]           = { "Like Like Hug",      F_SAFE,  G_NONE },
    [CHAOS_REDEAD]              = { "ReDead Stare",       F_SAFE,  G_NONE },
    [CHAOS_STALCHILD]           = { "Stalchild Rise",     F_SAFE | F_OOT, G_NONE },
    [CHAOS_FAST_CLOCK]          = { "Fast Clock",         F_TIMED, G_CLOCK },
    [CHAOS_FROZEN_CLOCK]        = { "Frozen Clock",       F_TIMED, G_CLOCK },
    [CHAOS_DAY_NIGHT_FLIP]      = { "Day/Night Flip",     F_OOT,   G_NONE },
    [CHAOS_MOON_TREMORS]        = { "Moon Tremors",       F_TIMED | F_MM, G_QUAKE },
    [CHAOS_TIME_SKIP]           = { "Time Skip",          F_MM,    G_NONE },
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
    [CHAOS_BEES]                = { "Bees",               F_SAFE | F_MM, G_NONE },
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
    [CHAOS_NEED_GLASSES]        = { "I Need Glasses",     F_TIMED | F_MM, G_NONE },
    [CHAOS_DVD_SCREENSAVER]     = { "DVD Screensaver",    F_TIMED, G_NONE },
    [CHAOS_ROLL_CREDITS]        = { "Roll Credits",       F_TIMED, G_NONE },
    [CHAOS_BULLET_TIME]         = { "Bullet Time",        F_TIMED, G_SPEED },
    [CHAOS_FAKE_TELEPORT]       = { "Fake Teleport",      F_TIMED, G_FAKE },
    [CHAOS_PAUSE]               = { "Pause",              F_SAFE,  G_NONE },
    [CHAOS_NO_CHAOS]            = { "No Chaos",           F_TIMED, G_CHAOS_SPEED },
    [CHAOS_HALF_DURATION]       = { "Half Duration",      F_TIMED, G_DURATION },
    [CHAOS_DOUBLE_DURATION]     = { "Double Duration",    F_TIMED, G_DURATION },
    [CHAOS_DOOMSDAY]            = { "Doomsday",           F_TIMED, G_LIGHT },
    [CHAOS_RE_INVOKE]           = { "Re-Invoke",          0,       G_NONE },
};

ChaosState gChaosState;

static void Chaos_Pick(PlayState* play, int nested, u16 frames);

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
}

static int Chaos_Allowed(int effect)
{
    return (gChaosState.config.effects[effect >> 5] >> (effect & 31)) & 1;
}

static int Chaos_CanPick(PlayState* play, int effect, int nested)
{
    u8 flags;

    if (!Chaos_Allowed(effect) || Chaos_Listed(effect))
        return 0;
    flags = kChaosEffects[effect].flags;
#if defined(GAME_OOT)
    if (flags & F_MM)
        return 0;
#else
    if (flags & F_OOT)
        return 0;
#endif
    if (nested && (flags & F_TOP))
        return 0;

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
    }
    else
    {
        slot->state = SLOT_WAIT;
        slot->total = slot->left = FLASH_FRAMES;
    }
}

static void Chaos_Pick(PlayState* play, int nested, u16 frames)
{
    u8 list[CHAOS_MAX];
    int count;

    count = 0;
    for (int i = 0; i < CHAOS_MAX; ++i)
    {
        if (Chaos_CanPick(play, i, nested))
            list[count++] = i;
    }
    if (count)
        Chaos_Start(play, list[ChaosFx_Rand(count)], frames);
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
        u8 again[3];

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
    gChaosState.lastEffect = 0xff;
    for (int i = 0; i < 3; ++i)
        gChaosState.history[i] = 0xff;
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
    }
    gChaosState.lastFrames = play->gameplayFrames;

    link = GET_PLAYER(play);
    gChaosState.ctrl = Chaos_Free(play, link);
    if (!link)
        return;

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
    gChaosState.health = gSave.info.playerData.health;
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
    /* What was changed only for the picture goes back, paused or not */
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
};

/* Type 0x11: the Chaos module for src/common/chaos.c, not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x11 }, 0, (void*)&kChaosApi };
