/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode"), in the Versus module
 * (see pranks.c next to this file).
 *
 * Made after the chaos mods of other games: GTA V's Chaos Mod (a timer bar at
 * the top of the screen, a random effect each time it fills, timed effects
 * listed on the right with their time left), Super Mario 64 Chaos Edition
 * (random codes switched on and off while playing) and Ship of Harkinian's
 * Crowd Control effects for OoT (Link's size, gravity, wind, reversed
 * controls, no HUD...).
 *
 * Every frame before Play_Main (Chaos_Update) the timer runs while the player
 * has control: not paused, no cutscene, no text box, no scene change, not
 * dying. When it fills, an effect the settings allow is picked. Timed effects
 * last their own length (gChaosConfig.length, set on the app's Chaos page) of
 * that same time; the others happen once, when it is safe. Effects that change the picture (camera, HUD) and
 * the timer on screen are done between the frame's update and its drawing
 * (Chaos_Draw, called by src/common/chaos.c).
 *
 * Nothing here touches the save beyond what the game itself can do in play
 * (health, rupees, magic, traps). Everything else is undone when the effect
 * ends, and a reset or a switch to the other game ends every effect.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include <combo.h>
#include <combo/actor.h>
#include <combo/chaos.h>
#include <combo/config.h>
#include <combo/draw.h>
#include <combo/item.h>
#include <combo/math.h>
#include <combo/message.h>
#include <combo/player.h>
#include <combo/rand.h>
#include <combo/traps.h>

#define FPS             20
#define SLOTS           8               /* Effects on screen at once */
#define FLASH_FRAMES    (3 * FPS)       /* How long an effect that happens once stays listed */
#define NEW_FRAMES      FPS             /* An effect is listed in yellow for its first second */
#define OVERDRIVE       3               /* "Chaos Overdrive": the timer runs this many times faster */

#define SCREEN_W        320
#define LIST_X          312             /* Right edge of the list of effects */
#define LIST_Y          70              /* Below the C buttons */
#define LIST_LINES      6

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

#define SCALE_NORMAL    0.01f

#define SFX_HEY         0x6843          /* NA_SE_VO_NAVY_CALL: Navi's "Hey!", Tatl's chime in MM */
#define SFX_LISTEN      0x6842          /* NA_SE_VO_NAVY_HEAR: Navi's "Listen!" (OoT) */
#define SFX_ALARM       0x481b          /* NA_SE_SY_HITPOINT_ALARM, the low health beep */
#define SFX_HEAL        0x480b          /* NA_SE_SY_HP_RECOVER */

#define ITEM00_GREEN    0x00
#define ITEM00_BLUE     0x01
#define ITEM00_RED      0x02

/* An effect's kind */
#define F_TIMED         0x01            /* Lasts gChaosConfig.length[effect] seconds */
#define F_SAFE          0x02            /* Happens once, when Link is free to get an item (like the Sabotage Shop's bombs) */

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
};

typedef struct
{
    const char* name;
    u8          flags;
    u8          group;
}
ChaosEffect;

static const ChaosEffect kEffects[CHAOS_MAX] = {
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
    [CHAOS_OVERDRIVE]           = { "Chaos Overdrive",    F_TIMED, G_NONE },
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
    [CHAOS_DOUBLE_TROUBLE]      = { "Double Trouble",     0,       G_NONE },
};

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
    u8  effect;
    u16 left;
    u16 total;
    u16 age;
}
ChaosSlot;

/* The game's environment adjustments: added by the game to the scene's
 * lights and fog every frame (Environment_Update). The light effects write
 * the scene's own value plus theirs, and put the scene's value back */
typedef struct
{
    s16* ambient;
    s16* light1;
    s16* fog;
    s16* fogNear;
}
ChaosEnv;

static struct
{
    ChaosSlot   slots[SLOTS];
    u32         timer;          /* Frames of free play since the last effect */
    u32         lastFrames;     /* play->gameplayFrames last frame: it goes back to 0 in a new scene */
    u32         ticks;          /* Frames with an effect running, for the effects that move */
    s16         windYaw;
    u8          windLeft;
    u8          soundLeft[2];   /* Hey! Listen!, low health alarm */
    u8          soundWord;
    u8          phantomLeft;

    /* Link's size as this module last set it */
    u8          sizeSet;
    Vec3f       sizeLast;

    /* The light effects' copy of the scene's own adjustments */
    u8          envSaved;
    s16         envBase[10];

    /* The view as the game left it, and as this module last set it */
    u8          viewSet;
    f32         viewBaseFovy;
    Vec3f       viewBaseUp;
    f32         viewFovy;
    Vec3f       viewUp;
}
sChaos;

static void Chaos_GetEnv(PlayState* play, ChaosEnv* env)
{
#if defined(GAME_OOT)
    env->ambient = play->envCtx.adjAmbientColor;
    env->light1 = play->envCtx.adjLight1Color;
    env->fog = play->envCtx.adjFogColor;
    env->fogNear = &play->envCtx.adjFogNear;
#else
    env->ambient = play->envCtx.adjLightSettings.ambientColor;
    env->light1 = play->envCtx.adjLightSettings.light1Color;
    env->fog = play->envCtx.adjLightSettings.fogColor;
    env->fogNear = &play->envCtx.adjLightSettings.fogNear;
#endif
}

static int Chaos_Running(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
    {
        if (sChaos.slots[i].state == SLOT_TIMED && sChaos.slots[i].effect == effect)
            return 1;
    }
    return 0;
}

static int Chaos_Listed(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
    {
        if (sChaos.slots[i].state != SLOT_FREE && sChaos.slots[i].effect == effect)
            return 1;
    }
    return 0;
}

static int Chaos_Rand(int n)
{
    return (int)(Rand_ZeroOne() * n) % n;
}

/*
 * Light effects
 */
static void Chaos_EnvSave(PlayState* play)
{
    ChaosEnv env;

    Chaos_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        sChaos.envBase[i] = env.ambient[i];
        sChaos.envBase[3 + i] = env.light1[i];
        sChaos.envBase[6 + i] = env.fog[i];
    }
    sChaos.envBase[9] = *env.fogNear;
    sChaos.envSaved = 1;
}

static void Chaos_EnvRestore(PlayState* play)
{
    ChaosEnv env;

    if (!sChaos.envSaved)
        return;
    Chaos_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sChaos.envBase[i];
        env.light1[i] = sChaos.envBase[3 + i];
        env.fog[i] = sChaos.envBase[6 + i];
    }
    *env.fogNear = sChaos.envBase[9];
    sChaos.envSaved = 0;
}

static void Chaos_EnvApply(PlayState* play, int effect)
{
    ChaosEnv env;
    s16 add[3];
    s16 hue;

    if (!sChaos.envSaved)
        Chaos_EnvSave(play);
    Chaos_GetEnv(play, &env);

    switch (effect)
    {
    case CHAOS_DISCO:
        /* Colored lights going around the rainbow, about once every 2 seconds */
        hue = (s16)(sChaos.ticks * 0x680);
        for (int i = 0; i < 3; ++i)
            add[i] = (s16)(Math_SinS(hue + i * 0x5555) * 110.f);
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] = sChaos.envBase[i] + add[i];
            env.light1[i] = sChaos.envBase[3 + i] + add[(i + 1) % 3];
            env.fog[i] = sChaos.envBase[6 + i] + add[i] / 2;
        }
        *env.fogNear = sChaos.envBase[9];
        break;
    case CHAOS_LIGHTS_OUT:
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] = sChaos.envBase[i] - 100;
            env.light1[i] = sChaos.envBase[3 + i] - 100;
            env.fog[i] = sChaos.envBase[6 + i] - 100;
        }
        *env.fogNear = sChaos.envBase[9];
        break;
    case CHAOS_FOG:
        /* The fog starts much closer and turns pale */
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] = sChaos.envBase[i];
            env.light1[i] = sChaos.envBase[3 + i];
            env.fog[i] = sChaos.envBase[6 + i] + 90;
        }
        *env.fogNear = sChaos.envBase[9] - 400;
        break;
    }
}

/*
 * Link's size
 */
static int Chaos_SameVec(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static int Chaos_NormalScale(const Vec3f* s)
{
    return s->x == SCALE_NORMAL && s->y == SCALE_NORMAL && s->z == SCALE_NORMAL;
}

/* Only a size that is the normal one or this module's: the Giant's Mask and
 * the forms set their own, and those are left alone */
static void Chaos_SetScale(Player* link, f32 x, f32 y, f32 z)
{
    Vec3f* s;

    s = &link->actor.scale;
    if (!Chaos_NormalScale(s) && !(sChaos.sizeSet && Chaos_SameVec(s, &sChaos.sizeLast)))
        return;
    s->x = x;
    s->y = y;
    s->z = z;
    sChaos.sizeLast = *s;
    sChaos.sizeSet = 1;
}

static void Chaos_SizeApply(Player* link, int effect)
{
    /* Normal size on ladders and vines, in crawlspaces and in cutscenes, as
     * Ship of Harkinian does: the game's checks there expect it */
    if ((link->stateFlags1 & (P1_CLIMBING | P1_CUTSCENE)) || (link->stateFlags2 & P2_CRAWLING))
    {
        Chaos_SetScale(link, SCALE_NORMAL, SCALE_NORMAL, SCALE_NORMAL);
        return;
    }

    switch (effect)
    {
    case CHAOS_GIANT_LINK:
        Chaos_SetScale(link, 0.02f, 0.02f, 0.02f);
        break;
    case CHAOS_TINY_LINK:
        Chaos_SetScale(link, 0.004f, 0.004f, 0.004f);
        break;
    case CHAOS_PAPER_LINK:
        Chaos_SetScale(link, 0.001f, SCALE_NORMAL, SCALE_NORMAL);
        break;
    }
}

static void Chaos_SizeRestore(Player* link)
{
    if (link && sChaos.sizeSet && Chaos_SameVec(&link->actor.scale, &sChaos.sizeLast))
        link->actor.scale.x = link->actor.scale.y = link->actor.scale.z = SCALE_NORMAL;
    sChaos.sizeSet = 0;
}

/*
 * Controls: the game reads the pad before Play_Main, so these change what
 * Link (and the camera) see this frame
 */
static void Chaos_Flip(s8* v)
{
    *v = (*v == -128) ? 127 : -*v;
}

static s8 Chaos_ClampS8(f32 v)
{
    if (v > 127.f)
        return 127;
    if (v < -128.f)
        return -128;
    return (s8)v;
}

static void Chaos_Rotate(s8* x, s8* y, s16 angle)
{
    f32 s;
    f32 c;
    f32 fx;
    f32 fy;

    s = Math_SinS(angle);
    c = Math_CosS(angle);
    fx = *x;
    fy = *y;
    *x = Chaos_ClampS8(fx * c - fy * s);
    *y = Chaos_ClampS8(fx * s + fy * c);
}

static void Chaos_Buttons(Input* input, u16 mask)
{
    input->cur.button &= ~mask;
    input->press.button &= ~mask;
    input->rel.button &= ~mask;
}

static void Chaos_Controls(PlayState* play, int effect)
{
    static const u16 kPhantom[] = { A_BUTTON, B_BUTTON, R_TRIG, Z_TRIG };
    Input* input;
    s16 angle;
    u16 button;

    input = &play->state.input[0];
    switch (effect)
    {
    case CHAOS_REVERSE_CONTROLS:
        Chaos_Flip(&input->cur.stick_x);
        Chaos_Flip(&input->cur.stick_y);
        Chaos_Flip(&input->rel.stick_x);
        Chaos_Flip(&input->rel.stick_y);
        break;
    case CHAOS_MIRROR_CONTROLS:
        Chaos_Flip(&input->cur.stick_x);
        Chaos_Flip(&input->rel.stick_x);
        break;
    case CHAOS_DRUNK_CONTROLS:
        /* The stick turns up to 55 degrees one way, then the other */
        angle = (s16)(Math_SinS((s16)(sChaos.ticks * 0x1c0)) * 0x2700);
        Chaos_Rotate(&input->cur.stick_x, &input->cur.stick_y, angle);
        Chaos_Rotate(&input->rel.stick_x, &input->rel.stick_y, angle);
        break;
    case CHAOS_NO_B:
        Chaos_Buttons(input, B_BUTTON);
        break;
    case CHAOS_NO_Z:
        Chaos_Buttons(input, Z_TRIG);
        break;
    case CHAOS_PHANTOM_BUTTONS:
        /* Every 1 to 2.5 seconds a button presses itself */
        if (sChaos.phantomLeft)
        {
            sChaos.phantomLeft--;
            break;
        }
        button = kPhantom[Chaos_Rand(ARRAY_COUNT(kPhantom))];
        input->cur.button |= button;
        input->press.button |= button;
        sChaos.phantomLeft = FPS + Chaos_Rand(FPS * 3 / 2);
        break;
    }
}

/*
 * Physics
 */
static void Chaos_Physics(Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_MOON_GRAVITY:
    case CHAOS_HEAVY_GRAVITY:
        /* In the air only: this frame's fall speed gets part of the
         * gravity the game is about to add taken back (a third of it is
         * left), or added again (2.5 times as much) */
        if ((link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || link->actor.gravity >= 0.f)
            break;
        if (link->stateFlags1 & (P1_HANGING | P1_CLIMB_LEDGE | P1_CLIMBING | P1_HORSE | P1_WATER | P1_DEAD))
            break;
        if (effect == CHAOS_MOON_GRAVITY)
            link->actor.velocity.y -= link->actor.gravity * 0.65f;
        else
            link->actor.velocity.y += link->actor.gravity * 1.5f;
        break;
    case CHAOS_GALE_FORCE:
        /* The push of water currents and conveyors, from a new direction
         * every 4 seconds */
        if (!sChaos.windLeft)
        {
            sChaos.windYaw = (s16)Rand_Next();
            sChaos.windLeft = 4 * FPS;
        }
        sChaos.windLeft--;
        link->pushedSpeed = 3.5f;
        link->pushedYaw = sChaos.windYaw;
        break;
    case CHAOS_INVINCIBLE:
        /* A negative timer stops damage without the blinking */
        if (link->invincibilityTimer <= 0)
            link->invincibilityTimer = -5;
        break;
    }
}

static void Chaos_Sounds(int effect)
{
    u8* left;

    left = &sChaos.soundLeft[effect == CHAOS_HEY_LISTEN ? 0 : 1];
    if (*left)
    {
        (*left)--;
        return;
    }

    if (effect == CHAOS_HEY_LISTEN)
    {
#if defined(GAME_OOT)
        /* "Hey!", "Listen!", then a pause of 2 to 4 seconds */
        PlaySound(sChaos.soundWord ? SFX_LISTEN : SFX_HEY);
        sChaos.soundWord ^= 1;
        *left = sChaos.soundWord ? 12 : 2 * FPS + Chaos_Rand(2 * FPS);
#else
        PlaySound(SFX_HEY);
        *left = FPS + Chaos_Rand(2 * FPS);
#endif
    }
    else
    {
        PlaySound(SFX_ALARM);
        *left = 15;
    }
}

/*
 * Effects that happen once
 */
static void Chaos_Trap(int trap, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (gSharedCustomSave.traps[trap] < 255)
            gSharedCustomSave.traps[trap]++;
    }
}

static int Chaos_SpawnAround(PlayState* play, Player* link, s16 actorId, u16 params, int count, f32 radius, f32 height)
{
    int spawned;
    s16 angle;

    spawned = 0;
    angle = link->actor.shape.rot.y;
    for (int i = 0; i < count; ++i)
    {
        if (Actor_Spawn(&play->actorCtx, play, actorId,
            link->actor.world.pos.x + radius * Math_SinS(angle),
            link->actor.world.pos.y + height,
            link->actor.world.pos.z + radius * Math_CosS(angle),
            0, angle + 0x8000, 0, params))
        {
            spawned++;
        }
        angle += 0x10000 / count;
    }
    return spawned;
}

static void Chaos_RupeeRain(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 angle;
    f32 dist;
    int type;

    for (int i = 0; i < 12; ++i)
    {
        angle = (s16)Rand_Next();
        dist = 20.f + Rand_ZeroOne() * 80.f;
        pos.x = link->actor.world.pos.x + dist * Math_SinS(angle);
        pos.y = link->actor.world.pos.y + 60.f;
        pos.z = link->actor.world.pos.z + dist * Math_CosS(angle);
        type = (i == 0) ? ITEM00_RED : (i < 4) ? ITEM00_BLUE : ITEM00_GREEN;
        Item_DropCollectible(play, &pos, type);
    }
}

static void Chaos_Pick(PlayState* play, int nested);

/* Returns 0 to try again in a later frame */
static int Chaos_Fire(PlayState* play, Player* link, int effect)
{
    s16 health;
    s16 rupees;

    if ((kEffects[effect].flags & F_SAFE) && (!Item_SafeToReceive(play) || (link->stateFlags1 & (P1_CLIMBING | P1_DEAD | P1_TALKING))))
        return 0;

    switch (effect)
    {
    case CHAOS_ICE_TRAP:
        Chaos_Trap(TRAP_ICE, 1);
        break;
    case CHAOS_SHOCK:
        Chaos_Trap(TRAP_SHOCK, 1);
        break;
    case CHAOS_FIRE:
        Chaos_Trap(TRAP_FIRE, 1);
        break;
    case CHAOS_KNOCKBACK:
        Chaos_Trap(TRAP_KNOCKBACK, 1);
        break;
    case CHAOS_ANTI_MAGIC:
        Chaos_Trap(TRAP_ANTI_MAGIC, 1);
        break;
    case CHAOS_AMBUSH:
        /* Three Keese or a Wallmaster, like the Sabotage Shop: they can't
         * appear in cleared rooms, without their soul, or in MM where their
         * models aren't loaded. Then it is a Bomb Rain */
        for (int i = 0; i < 2; ++i)
        {
            if (((play->gameplayFrames ^ i) & 1)
                ? Chaos_SpawnAround(play, link, ACTOR_EN_FIREFLY, 2, 3, 80.f, 60.f)
                : Chaos_SpawnAround(play, link, ACTOR_EN_WALLMAS, 0, 1, 0.f, 0.f))
                return 1;
        }
        /* fallthrough */
    case CHAOS_BOMB_RAIN:
        Chaos_SpawnAround(play, link, ACTOR_EN_BOM, 0, 5, 70.f, 50.f);
        break;
    case CHAOS_RUPEE_RAIN:
        Chaos_RupeeRain(play, link);
        break;
    case CHAOS_RUPEE_TAX:
        /* A quarter of the wallet */
        rupees = gSave.info.playerData.rupees / 4;
        if (rupees > 0)
            AddRupees(-rupees);
        break;
    case CHAOS_FULL_HEAL:
        gSave.info.playerData.health = gSave.info.playerData.healthCapacity;
        PlaySound(SFX_HEAL);
        break;
    case CHAOS_OUCH:
        /* One and a half hearts, never below a quarter heart */
        health = gSave.info.playerData.health - 0x18;
        gSave.info.playerData.health = (health < 4) ? 4 : health;
        Chaos_Trap(TRAP_KNOCKBACK, 1);
        break;
    case CHAOS_DOUBLE_TROUBLE:
        Chaos_Pick(play, 1);
        Chaos_Pick(play, 1);
        break;
    }
    return 1;
}

/*
 * Starting and ending effects
 */
static void Chaos_End(PlayState* play, ChaosSlot* slot)
{
    int effect;

    effect = slot->effect;
    slot->state = SLOT_FREE;

    switch (kEffects[effect].group)
    {
    case G_SIZE:
        Chaos_SizeRestore(GET_PLAYER(play));
        break;
    case G_LIGHT:
        Chaos_EnvRestore(play);
        break;
    }
    /* The view is put back by Chaos_View once nothing changes it */
}

static int Chaos_CanPick(int effect, int nested)
{
    if (!(gChaosConfig.effects[effect >> 5] & (1u << (effect & 31))))
        return 0;
    if (Chaos_Listed(effect))
        return 0;

    switch (effect)
    {
    case CHAOS_ANTI_MAGIC:
        return gSave.info.playerData.isMagicAcquired && gSave.info.playerData.magic > 0;
    case CHAOS_RUPEE_TAX:
        return gSave.info.playerData.rupees >= 4;
    case CHAOS_FULL_HEAL:
        return gSave.info.playerData.health < gSave.info.playerData.healthCapacity;
    case CHAOS_OUCH:
        return gSave.info.playerData.health > 0x10;
    case CHAOS_DOUBLE_TROUBLE:
        return !nested;
    }
    return 1;
}

static ChaosSlot* Chaos_FreeSlot(void)
{
    ChaosSlot* best;

    /* A free slot, or else the one closest to its end */
    best = NULL;
    for (int i = 0; i < SLOTS; ++i)
    {
        ChaosSlot* s = &sChaos.slots[i];
        if (s->state == SLOT_FREE)
            return s;
        if (s->state != SLOT_WAIT && (!best || s->left < best->left))
            best = s;
    }
    return best;
}

static void Chaos_Pick(PlayState* play, int nested)
{
    u8 list[CHAOS_MAX];
    int count;
    int effect;
    ChaosSlot* slot;

    count = 0;
    for (int i = 0; i < CHAOS_MAX; ++i)
    {
        if (Chaos_CanPick(i, nested))
            list[count++] = i;
    }
    if (!count)
        return;
    effect = list[Chaos_Rand(count)];

    /* One effect per group */
    if (kEffects[effect].group != G_NONE)
    {
        for (int i = 0; i < SLOTS; ++i)
        {
            ChaosSlot* s = &sChaos.slots[i];
            if (s->state == SLOT_TIMED && kEffects[s->effect].group == kEffects[effect].group)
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
    if (kEffects[effect].flags & F_TIMED)
    {
        u16 seconds = gChaosConfig.length[effect];

        /* The app allows 1 to 600 seconds (600 * FPS still fits in a u16) */
        if (seconds < 1)
            seconds = 1;
        if (seconds > 600)
            seconds = 600;
        slot->state = SLOT_TIMED;
        slot->total = slot->left = seconds * FPS;
    }
    else
    {
        slot->state = SLOT_WAIT;
        slot->total = slot->left = FLASH_FRAMES;
    }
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

void Chaos_Update(PlayState* play)
{
    Player* link;
    ChaosSlot* slot;
    int ctrl;
    int effect;
    u32 interval;

    if (play->pauseCtx.state)
        return;

    /* A new scene: its lights and Link are new */
    if (play->gameplayFrames < sChaos.lastFrames)
    {
        sChaos.envSaved = 0;
        sChaos.sizeSet = 0;
        sChaos.viewSet = 0;
    }
    sChaos.lastFrames = play->gameplayFrames;

    link = GET_PLAYER(play);
    ctrl = Chaos_Free(play, link);

    if (ctrl)
    {
        /* The timer */
        interval = gChaosConfig.interval * FPS;
        sChaos.timer += Chaos_Running(CHAOS_OVERDRIVE) ? OVERDRIVE : 1;
        if (interval && sChaos.timer >= interval)
        {
            sChaos.timer = 0;
            Chaos_Pick(play, 0);
        }

        /* The effects' time */
        for (int i = 0; i < SLOTS; ++i)
        {
            slot = &sChaos.slots[i];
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
            if (slot->left)
                slot->left--;
            if (!slot->left)
                Chaos_End(play, slot);
        }
        sChaos.ticks++;
    }

    /* The effects themselves */
    for (int i = 0; i < SLOTS; ++i)
    {
        slot = &sChaos.slots[i];
        if (slot->state != SLOT_TIMED)
            continue;
        effect = slot->effect;

        switch (kEffects[effect].group)
        {
        case G_LIGHT:
            Chaos_EnvApply(play, effect);
            continue;
        case G_SIZE:
            if (link)
                Chaos_SizeApply(link, effect);
            continue;
        case G_FOV:
        case G_ROLL:
            /* Chaos_Draw */
            continue;
        }

        if (effect == CHAOS_INVINCIBLE && link)
            Chaos_Physics(link, effect);

        if (!ctrl)
            continue;

        switch (effect)
        {
        case CHAOS_REVERSE_CONTROLS:
        case CHAOS_MIRROR_CONTROLS:
        case CHAOS_DRUNK_CONTROLS:
        case CHAOS_NO_B:
        case CHAOS_NO_Z:
        case CHAOS_PHANTOM_BUTTONS:
            Chaos_Controls(play, effect);
            break;
        case CHAOS_MOON_GRAVITY:
        case CHAOS_HEAVY_GRAVITY:
        case CHAOS_GALE_FORCE:
            Chaos_Physics(link, effect);
            break;
        case CHAOS_HEY_LISTEN:
        case CHAOS_LOW_HEALTH_ALARM:
            Chaos_Sounds(effect);
            break;
        }
    }
}

/*
 * The view: changed after Camera_Update wrote it into play->view and before
 * Play_Draw sets the perspective and the look-at matrix from it
 */
static void Chaos_View(PlayState* play)
{
    View* view;
    int fov;
    int roll;
    s16 angle;
    f32 kx, ky, kz, len, dot, s, c;
    Vec3f up;
    Vec3f cross;

    view = &play->view;
    fov = Chaos_Running(CHAOS_FISHEYE) ? CHAOS_FISHEYE : Chaos_Running(CHAOS_TUNNEL_VISION) ? CHAOS_TUNNEL_VISION : 0;
    roll = Chaos_Running(CHAOS_UPSIDE_DOWN) ? CHAOS_UPSIDE_DOWN : Chaos_Running(CHAOS_DRUNK_CAMERA) ? CHAOS_DRUNK_CAMERA : 0;

    /* What the game didn't write again since last frame is still ours:
     * start again from the game's own values, so nothing adds up */
    if (sChaos.viewSet)
    {
        if (view->fovy == sChaos.viewFovy)
            view->fovy = sChaos.viewBaseFovy;
        if (Chaos_SameVec(&view->up, &sChaos.viewUp))
            view->up = sChaos.viewBaseUp;
        sChaos.viewSet = 0;
    }
    if (!fov && !roll)
        return;

    sChaos.viewBaseFovy = view->fovy;
    sChaos.viewBaseUp = view->up;

    if (fov == CHAOS_FISHEYE)
        view->fovy = view->fovy * 1.9f;
    else if (fov == CHAOS_TUNNEL_VISION)
        view->fovy = view->fovy * 0.45f;
    if (roll == CHAOS_DRUNK_CAMERA)
        view->fovy += Math_SinS((s16)(sChaos.ticks * 0x500)) * 6.f;
    if (view->fovy > 150.f)
        view->fovy = 150.f;
    if (view->fovy < 10.f)
        view->fovy = 10.f;

    if (roll)
    {
        /* Turn the up vector around the line of sight */
        angle = (roll == CHAOS_UPSIDE_DOWN) ? 0x8000 : (s16)(Math_SinS((s16)(sChaos.ticks * 0x260)) * 0x1800);
        kx = view->at.x - view->eye.x;
        ky = view->at.y - view->eye.y;
        kz = view->at.z - view->eye.z;
        len = sqrtf(kx * kx + ky * ky + kz * kz);
        if (len > 1.f)
        {
            kx /= len;
            ky /= len;
            kz /= len;
            up = view->up;
            s = Math_SinS(angle);
            c = Math_CosS(angle);
            dot = kx * up.x + ky * up.y + kz * up.z;
            cross.x = ky * up.z - kz * up.y;
            cross.y = kz * up.x - kx * up.z;
            cross.z = kx * up.y - ky * up.x;
            view->up.x = up.x * c + cross.x * s + kx * dot * (1.f - c);
            view->up.y = up.y * c + cross.y * s + ky * dot * (1.f - c);
            view->up.z = up.z * c + cross.z * s + kz * dot * (1.f - c);
        }
    }

    sChaos.viewFovy = view->fovy;
    sChaos.viewUp = view->up;
    sChaos.viewSet = 1;
}

static void Chaos_HideHud(PlayState* play)
{
    InterfaceContext* ifc;

    /* The game raises these again by itself, a little each frame */
    ifc = &play->interfaceCtx;
    ifc->aAlpha = 0;
    ifc->bAlpha = 0;
    ifc->cLeftAlpha = 0;
    ifc->cDownAlpha = 0;
    ifc->cRightAlpha = 0;
    ifc->healthAlpha = 0;
    ifc->magicAlpha = 0;
    ifc->minimapAlpha = 0;
    ifc->startAlpha = 0;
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

/* The list is drawn into the opaque display list's buffer and called from
 * the overlay's, as the wisps' names are (multi_pos.c): the overlay buffer is
 * small and the game's HUD and text boxes need it */
static void Chaos_DrawHud(PlayState* play)
{
    Gfx* polyOpa;
    Gfx* dl;
    ChaosSlot* slot;
    const char* name;
    u32 interval;
    u32 color;
    int fill;
    int width;
    int lines;
    int x;
    int y;

    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    Draw_Init2D(&dl);

    /* Time to the next effect */
    interval = gChaosConfig.interval * FPS;
    fill = interval ? (int)(SCREEN_W * (sChaos.timer > interval ? interval : sChaos.timer) / interval) : 0;
    Chaos_Rect(&dl, 0, 0, SCREEN_W, 6, 0, 0, 0, 140);
    Chaos_Rect(&dl, 0, 1, fill, 5, Chaos_Running(CHAOS_OVERDRIVE) ? 255 : 170, 60, 255, 230);

    /* The effects: name on a dark box, and a bar of the time left */
    y = LIST_Y;
    lines = 0;
    for (int i = 0; i < SLOTS && lines < LIST_LINES; ++i)
    {
        slot = &sChaos.slots[i];
        if (slot->state == SLOT_FREE)
            continue;
        lines++;

        name = kEffects[slot->effect].name;
        width = strlen(name) * 7 + 1;
        x = LIST_X - width;
        Draw_Init2D(&dl);
        Chaos_Rect(&dl, x - 3, y, LIST_X + 3, y + 16, 0, 0, 0, 120);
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

    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
}

void Chaos_Draw(PlayState* play, int hud)
{
    ChaosSlot* slot;

    if (play->pauseCtx.state)
        return;

    Chaos_View(play);
    if (Chaos_Running(CHAOS_NO_HUD))
        Chaos_HideHud(play);

    /* Listed effects that happened once go away after a while (counted here,
     * as they also go away during text boxes) */
    for (int i = 0; i < SLOTS; ++i)
    {
        slot = &sChaos.slots[i];
        if (slot->state == SLOT_FLASH)
        {
            if (slot->left)
                slot->left--;
            if (!slot->left)
                slot->state = SLOT_FREE;
        }
    }

    if (hud && !Player_InCsMode(play))
        Chaos_DrawHud(play);
}
