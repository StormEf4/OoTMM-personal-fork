/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): places and
 * weather. A rain cloud of Link's own, heat, quicksand, lights in the sky,
 * hail, shooting stars, the storm circle of battle royale games, and hunger.
 *
 * The light effects (Northern Lights, Eclipse, Haunted Room) change the
 * game's environment adjustments as the Chaos module's own light effects do
 * (Custom_Chaos/screen.c): the scene's own values plus theirs, put back when
 * they end. Only one light effect runs at a time (G_LIGHT). What they add to
 * the world is their own shaded meshes: the sky's (aurora curtains, the dark
 * sun) are drawn around the camera at the depth buffer's far end, so that
 * all of the world hides them, however far it goes.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"
#define MESH_WORLD 1
#include "../Custom_Chaos/chaos_mesh.inc"
#if defined(GAME_OOT)
# include <combo/oot/form.h>
# include <combo/oot/environment.h>
#endif

#define SFX_THUNDER     0x282e          /* NA_SE_EV_LIGHTNING */
#define HEAT_TIME       (15 * FPS)      /* Heat Wave: the countdown */
#define SINK_MAX        40.f            /* Quicksand: up to his knees */
#define MAX_STREAKS     5
#define STREAK_TAIL     7               /* As long as it goes in this many frames */
#define MAX_STONES      16
#define STONE_LIES      14              /* How long a hailstone lies there before it is gone */
#define CIRCLE_START    600.f
#define CIRCLE_END      120.f
#define CIRCLE_LOADS    7               /* The wall: loads of vertices, columns in one */
#define CIRCLE_COLS     8
#define FOOD_MAX        1000
#define DAWN            0x4000          /* 6:00 */
#define DUSK            0xc000          /* 18:00 */
#define HOUR            0xaab
#if defined(GAME_OOT)
# define CLOCK          (gSave.dayTime)
# define SFX_TIME_BACK  0x5804          /* NA_SE_OC_SECRET_WARP_OUT */
#else
# define CLOCK          (gSave.time)
# define SFX_TIME_BACK  0x485d          /* NA_SE_SY_TIME_CONTROL_SLOW, as the Inverted Song of Time */
#endif

typedef struct
{
    s16* ambient;
    s16* light1;
    s16* fog;
    s16* fogNear;
    s16* zFar;
}
SkyEnv;

typedef struct
{
    Vec3f   at;         /* From the camera, some 2000 away */
    Vec3f   vel;
    u8      life;
    u8      total;
}
SkyStreak;

typedef struct
{
    Vec3f   pos;
    f32     vy;
    f32     floor;
    u8      life;       /* 0: none; it counts down once it lies */
    u8      hops;
}
SkyStone;

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
}
SkyPot;

#define MAX_POTS        12

/* The sky's meshes: far enough to turn with the camera only, within every scene's far plane */
#define DOME_DIST       2200.f
#define DOME_SIDES      8
#define AURORA_DIST     2000.f
#define AURORA_STEP     0x280           /* 3.5 degrees a column */
#define AURORA_COLS     8               /* Columns in one load of vertices */
#define AURORA_LOADS    5
#define DISC_SIDES      15
#define GHOSTS          5
#define GHOST_SIDES     7

static struct
{
    /* The light effects' copy of the scene's own adjustments */
    u8          envSaved;
    s16         envBase[11];
    f32         eclipse;        /* How much of the sun is gone, 0 to 1 */
    /* The sun under a drawn sky (Sky_HideSun): where it is, and where the game is told it is */
    u8          sunHidden;
    Vec3f       sun;
    Vec3f       sunAway;
    /* Haunted Room */
    u8          flickerWait;
    u8          flickerLeft;
    u8          laughWait;
    SkyPot      pots[MAX_POTS];
    u8          potCount;
    /* Personal Storm Cloud */
    Vec3f       cloud;
    u8          cloudSet;
    u8          zapWait;
    u8          zapLeft;
    /* Heat Wave */
    u16         heat;
    /* Quicksand */
    f32         sink;
    /* Hailstorm */
    u8          hailWait;
    SkyStone    stones[MAX_STONES];
    /* Meteor Shower */
    SkyStreak   streaks[MAX_STREAKS];
    u8          meteorWait;
    u8          meteorLeft;
    Vec3f       meteorPos;
    /* Storm Circle */
    Vec3f       circle;
    u8          circleSet;
    u8          stormWait;
    u8          outside;
    /* Hunger */
    s16         food;
    s16         lastHealth;
    u8          hungerWait;
}
sSky;

/*
 * Helpers
 */
static int Sky_Outdoors(PlayState* play)
{
    return play->skyboxId != 0 && !play->envCtx.skyboxDisabled;
}

/* Nothing over his head (a floor seen from high above is below him) */
static int Sky_InOpen(PlayState* play, Player* link)
{
    Vec3f top;

    top = link->actor.world.pos;
    top.y += 800.f;
    return Pack_Floor(play, &top) < link->actor.world.pos.y + 60.f;
}

/* Up to 1, the first and last two seconds of an effect a ramp */
static f32 Sky_Fade(int effect)
{
    ChaosSlot* slot;
    f32 f;

    slot = Pack_Slot(effect);
    if (!slot)
        return 0.f;
    f = 1.f;
    if (slot->age < 2 * FPS)
        f = (f32)slot->age / (2 * FPS);
    if (slot->left < 2 * FPS && (f32)slot->left / (2 * FPS) < f)
        f = (f32)slot->left / (2 * FPS);
    return f;
}

static void Sky_Burn(PlayState* play, Player* link)
{
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, 0, 0.f, 0.f, 0, 20);
    link->isBurning = 1;
    for (int i = 0; i < PLAYER_BODYPART_MAX; ++i)
        link->flameTimers[i] = Rand_S16Offset(0, 200);
    PlaySound(SFX_IGNITE);
}

/* A Goron Tunic, or a Goron, can't burn */
static int Sky_HeatSafe(Player* link)
{
#if defined(GAME_OOT)
    u8 form = OotPlayerForm();
    return form == ITEM_OOT_FORM_GORON || (form == ITEM_NONE && link->currentTunic == 1);
#else
    return Player_IsGoronOrGoronTunic(link);
#endif
}

/*
 * The lights
 */
static void Sky_GetEnv(PlayState* play, SkyEnv* env)
{
#if defined(GAME_OOT)
    env->ambient = play->envCtx.adjAmbientColor;
    env->light1 = play->envCtx.adjLight1Color;
    env->fog = play->envCtx.adjFogColor;
    env->fogNear = &play->envCtx.adjFogNear;
    env->zFar = &play->envCtx.adjZFar;
#else
    env->ambient = play->envCtx.adjLightSettings.ambientColor;
    env->light1 = play->envCtx.adjLightSettings.light1Color;
    env->fog = play->envCtx.adjLightSettings.fogColor;
    env->fogNear = &play->envCtx.adjLightSettings.fogNear;
    env->zFar = &play->envCtx.adjLightSettings.zFar;
#endif
}

static void Sky_EnvRestore(PlayState* play)
{
    SkyEnv env;

    if (!sSky.envSaved)
        return;
    Sky_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sSky.envBase[i];
        env.light1[i] = sSky.envBase[3 + i];
        env.fog[i] = sSky.envBase[6 + i];
    }
    *env.fogNear = sSky.envBase[9];
    *env.zFar = sSky.envBase[10];
    sSky.envSaved = 0;
}

static void Sky_EnvApply(PlayState* play)
{
    static const s16 kHaunt[3] = { 34, 58, 84 };     /* Haunted Room: a dark, cold fog */
    SkyEnv env;
    ChaosSlot* slot;
    s16 col[3];
    f32 f;
    f32 d;
    s16 t;

    Sky_GetEnv(play, &env);
    if (!sSky.envSaved)
    {
        for (int i = 0; i < 3; ++i)
        {
            sSky.envBase[i] = env.ambient[i];
            sSky.envBase[3 + i] = env.light1[i];
            sSky.envBase[6 + i] = env.fog[i];
        }
        sSky.envBase[9] = *env.fogNear;
        sSky.envBase[10] = *env.zFar;
        sSky.envSaved = 1;
    }
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sSky.envBase[i];
        env.light1[i] = sSky.envBase[3 + i];
        env.fog[i] = sSky.envBase[6 + i];
    }
    *env.fogNear = sSky.envBase[9];
    *env.zFar = sSky.envBase[10];

    if (Pack_Running(CHAOS_NORTHERN_LIGHTS))
    {
        /* The curtains' light on the world: green, teal, violet and back, slowly */
        f = Sky_Fade(CHAOS_NORTHERN_LIGHTS);
        t = (s16)(gChaosState.ticks * 0x90);
        col[0] = (s16)(60.f + Math_SinS(t) * 70.f);
        col[1] = (s16)(150.f + Math_SinS((s16)(t + 0x5555)) * 90.f);
        col[2] = (s16)(150.f + Math_SinS((s16)(t + 0xaaaa)) * 90.f);
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] += (s16)((col[i] - 120) * 0.35f * f);
            env.light1[i] += (s16)((col[i] - 140) * 0.35f * f);
            env.fog[i] += (s16)((col[i] - 120) * 0.3f * f);
        }
    }
    else if (Pack_Running(CHAOS_ECLIPSE))
    {
        /* Dark for most of it: in over a quarter, out over the last quarter */
        slot = Pack_Slot(CHAOS_ECLIPSE);
        d = 1.f;
        if (slot && slot->total)
        {
            if (slot->age < slot->total / 4)
                d = (f32)slot->age / (slot->total / 4 + 1);
            else if (slot->left < slot->total / 4)
                d = (f32)slot->left / (slot->total / 4 + 1);
        }
        sSky.eclipse = d;
        env.ambient[0] -= (s16)(50.f * d);
        env.ambient[1] -= (s16)(62.f * d);
        env.ambient[2] -= (s16)(65.f * d);
        env.light1[0] -= (s16)(90.f * d);
        env.light1[1] -= (s16)(105.f * d);
        env.light1[2] -= (s16)(115.f * d);
        env.fog[0] -= (s16)(60.f * d);
        env.fog[1] -= (s16)(95.f * d);
        env.fog[2] -= (s16)(110.f * d);
        *env.fogNear -= (s16)(30.f * d);
    }
    else if (Pack_Running(CHAOS_HAUNTED_ROOM))
    {
        /* A cold fog, and the lights that keep going out */
        f = Sky_Fade(CHAOS_HAUNTED_ROOM);
        env.ambient[0] -= (s16)(50.f * f);
        env.ambient[1] -= (s16)(30.f * f);
        env.ambient[2] += (s16)(10.f * f);
        for (int i = 0; i < 3; ++i)
            env.fog[i] += (s16)((kHaunt[i] - play->envCtx.lightSettings.fogColor[i]) * 0.8f * f);
        if (play->envCtx.lightSettings.fogNear > 955)
            *env.fogNear += (s16)((955 - play->envCtx.lightSettings.fogNear) * f);
        if (sSky.flickerLeft && (sSky.flickerLeft & 2))
        {
            for (int i = 0; i < 3; ++i)
            {
                env.ambient[i] -= 160;
                env.light1[i] -= 200;
            }
        }
    }
}

/*
 * The game draws the sun's glare over the whole screen, whatever covers the
 * sun in the sky: it is told that the sun is behind the camera, until the
 * next frame's update.
 */
static void Sky_HideSun(PlayState* play)
{
    Vec3f* sun;

    sun = &play->envCtx.sunPos;
    if (!sSky.sunHidden || sun->x != sSky.sunAway.x || sun->y != sSky.sunAway.y || sun->z != sSky.sunAway.z)
        sSky.sun = *sun;
    sSky.sunAway.x = (play->view.eye.x - play->view.at.x) * 20.f;
    sSky.sunAway.y = (play->view.eye.y - play->view.at.y) * 20.f;
    sSky.sunAway.z = (play->view.eye.z - play->view.at.z) * 20.f;
    *sun = sSky.sunAway;
    sSky.sunHidden = 1;
}

static void Sky_ShowSun(PlayState* play)
{
    if (sSky.sunHidden)
        play->envCtx.sunPos = sSky.sun;
    sSky.sunHidden = 0;
}

static void Sky_Haunt(PlayState* play)
{
    if (sSky.flickerLeft)
        sSky.flickerLeft--;
    else if (sSky.flickerWait)
        sSky.flickerWait--;
    else
    {
        sSky.flickerLeft = 4 + Pack_Rand(8);
        sSky.flickerWait = 2 * FPS + Pack_Rand(3 * FPS);
    }
    if (sSky.laughWait)
        sSky.laughWait--;
    else
    {
        PlaySound(Pack_Rand(2) ? SFX_GHOST : SFX_LAUGH);
        sSky.laughWait = 5 * FPS + Pack_Rand(5 * FPS);
    }
}

/*
 * Personal Storm Cloud
 */
static void Sky_CloudPos(Player* link, Vec3f* out)
{
    *out = link->actor.world.pos;
    out->y += 110.f;
}

static void Sky_StormCloud(PlayState* play, Player* link)
{
    Vec3f target;
    Vec3f pos;
    Vec3f vel;

    Sky_CloudPos(link, &target);
    if (!sSky.cloudSet)
    {
        sSky.cloud = target;
        sSky.cloudSet = 1;
    }
    sSky.cloud.x += (target.x - sSky.cloud.x) * 0.2f;
    sSky.cloud.y += (target.y - sSky.cloud.y) * 0.2f;
    sSky.cloud.z += (target.z - sSky.cloud.z) * 0.2f;

    /* Rain, on him alone */
    for (int i = 0; i < 2; ++i)
    {
        pos = sSky.cloud;
        pos.x += Pack_RandF(-28.f, 28.f);
        pos.y -= 10.f;
        pos.z += Pack_RandF(-28.f, 28.f);
        vel.x = 0.f;
        vel.y = -9.f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_DROP, 11, 0x80a0ffc0);
    }

    if (sSky.zapLeft)
        sSky.zapLeft--;
    if (sSky.zapWait)
    {
        sSky.zapWait--;
        return;
    }
    if (!Pack_Free(link))
        return;
    sSky.zapWait = 6 * FPS + Pack_Rand(4 * FPS);
    sSky.zapLeft = 6;
    PlaySound(SFX_THUNDER);
    ChaosScreen_Flash(2);
    Pack_Hurt(play, link, QUARTER_HEART, 1);
}

/*
 * Heat Wave
 */
static void Sky_HeatWave(PlayState* play, Player* link)
{
    if (Sky_HeatSafe(link) || (link->stateFlags1 & P1_WATER))
    {
        /* Safe, or cooled off: the countdown starts over */
        sSky.heat = HEAT_TIME;
        return;
    }
    if (sSky.heat > 0)
    {
        sSky.heat--;
        if (sSky.heat && sSky.heat <= 5 * FPS && (sSky.heat % FPS) == 0)
            PlaySound(SFX_TICK);
        return;
    }
    if (!Pack_Free(link))
        return;
    PlaySound(SFX_TICK_END);
    Sky_Burn(play, link);
    sSky.heat = HEAT_TIME;
}

/*
 * Quicksand
 */
static void Sky_Quicksand(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;
    Vec3f vel;
    f32 still;
    f32 slow;

    still = Plus_StickAmount(input);
    if (!Pack_Standing(link))
        sSky.sink -= 4.f;
    else if (still < 12.f)
    {
        sSky.sink += 0.3f;
        if (((gChaosState.ticks) & 15) == 0 && sSky.sink < SINK_MAX)
            PlaySound(SFX_DIRT);
    }
    else
        sSky.sink -= 0.8f;
    if (sSky.sink < 0.f)
        sSky.sink = 0.f;
    if (sSky.sink > SINK_MAX)
        sSky.sink = SINK_MAX;
    if (sSky.sink <= 0.f)
        return;

    /* Heavy legs */
    slow = 1.f - sSky.sink / (SINK_MAX * 1.4f);
    input->rel.stick_x = (s8)(input->rel.stick_x * slow);
    input->rel.stick_y = (s8)(input->rel.stick_y * slow);
    input->cur.stick_x = input->rel.stick_x;
    input->cur.stick_y = input->rel.stick_y;

    if ((gChaosState.ticks & 3) == 0)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-18.f, 18.f);
        pos.y += 2.f;
        pos.z += Pack_RandF(-18.f, 18.f);
        vel.x = 0.f;
        vel.y = 0.5f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_SMOKE, 14, 0xc0a070a0);
    }
}

/*
 * Hailstorm
 */
static void Sky_Stones(PlayState* play, Player* link)
{
    SkyStone* s;
    int made;

    made = 0;
    for (int i = 0; i < MAX_STONES; ++i)
    {
        s = &sSky.stones[i];
        if (!s->life)
        {
            /* One a frame: around him, more of them near */
            f32 out = Pack_RandF(20.f, 230.f);
            s16 yaw = (s16)Rand_Next();

            if (made)
                continue;
            made = 1;
            s->pos = link->actor.world.pos;
            s->pos.x += Math_SinS(yaw) * out;
            s->pos.z += Math_CosS(yaw) * out;
            s->pos.y += 60.f;
            s->floor = Pack_Floor(play, &s->pos);
            if (s->floor < link->actor.world.pos.y - 200.f)
                continue;
            s->pos.y += Pack_RandF(180.f, 260.f);
            s->vy = -20.f;
            s->life = STONE_LIES;
            s->hops = 0;
            continue;
        }
        if (s->hops >= 2)
        {
            s->life--;
            continue;
        }
        s->pos.y += s->vy;
        s->vy -= 1.6f;
        if (s->pos.y <= s->floor + 2.f)
        {
            s->pos.y = s->floor + 2.f;
            s->vy = s->hops ? 0.f : Pack_RandF(5.f, 9.f);
            s->hops++;
        }
    }
}

static void Sky_Hail(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;

    pos = link->actor.world.pos;
    pos.x += Pack_RandF(-260.f, 260.f);
    pos.y += Pack_RandF(180.f, 260.f);
    pos.z += Pack_RandF(-260.f, 260.f);
    vel.x = 1.f;
    vel.y = -16.f;
    vel.z = 0.5f;
    Pack_Particle(&pos, &vel, PART_DROP, 16, 0xf0f8ffe0);
    Sky_Stones(play, link);
    if (sSky.hailWait)
    {
        sSky.hailWait--;
        return;
    }
    sSky.hailWait = 2 * FPS + Pack_Rand(FPS);
    if (!Pack_Free(link) || !Sky_InOpen(play, link))
        return;
    if (link->stateFlags1 & P1_SHIELDING)
    {
        /* Off the shield */
        Actor_PlaySfx(&link->actor, SFX_BLOCK);
        return;
    }
    PlaySound(SFX_ICE_BREAK);
    Pack_Hurt(play, link, QUARTER_HEART, 0);
}

/*
 * Meteor Shower
 */
static void Sky_Meteors(PlayState* play, Player* link)
{
    SkyStreak* s;
    Vec3f pos;
    Vec3f vel;
    Vec3f floor;
    f32 angle;
    f32 dist;
    s16 yaw;
    static const u8 kDrops[] = { 0x00, 0x00, 0x01, 0x01, 0x02 };   /* Green, blue, red */

    /* Shooting stars, far away */
    for (int i = 0; i < MAX_STREAKS; ++i)
    {
        s = &sSky.streaks[i];
        if (s->life)
        {
            s->life--;
            s->at.x += s->vel.x;
            s->at.y += s->vel.y;
            s->at.z += s->vel.z;
            continue;
        }
        if (Pack_Rand(40))
            continue;
        /* Where he looks, high up, all of them the same way across */
        yaw = Plus_CamYaw(play) + (s16)Pack_RandF(-6000.f, 6000.f);
        dist = Pack_RandF(50.f, 95.f);
        s->at.x = Math_SinS(yaw) * 2000.f;
        s->at.y = Pack_RandF(700.f, 1300.f);
        s->at.z = Math_CosS(yaw) * 2000.f;
        s->vel.x = -Math_CosS(yaw) * dist;
        s->vel.y = dist * -0.45f;
        s->vel.z = Math_SinS(yaw) * dist;
        s->life = s->total = 12 + Pack_Rand(10);
    }

    /* One that comes down */
    if (sSky.meteorLeft)
    {
        sSky.meteorLeft--;
        pos = sSky.meteorPos;
        pos.y += sSky.meteorLeft * 22.f;
        pos.x += sSky.meteorLeft * 6.f;
        vel.x = Pack_RandF(-1.f, 1.f);
        vel.y = 1.f;
        vel.z = Pack_RandF(-1.f, 1.f);
        if (sSky.meteorLeft & 1)
            Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0x605048a0);
        Pack_Particle(&pos, &vel, PART_FLAME, 10, 0xffa040ff);
        if (!sSky.meteorLeft)
        {
            Pack_Blast(play, &sSky.meteorPos);
            Plus_Quake(play, 3, 8);
            for (int i = 0, n = 2 + Pack_Rand(3); i < n; ++i)
                Item_DropCollectible(play, &sSky.meteorPos, kDrops[Pack_Rand(ARRAY_COUNT(kDrops))]);
        }
        return;
    }
    if (sSky.meteorWait)
    {
        sSky.meteorWait--;
        return;
    }
    sSky.meteorWait = 4 * FPS + Pack_Rand(3 * FPS);
    angle = Pack_RandF(0.f, 65535.f);
    dist = Pack_RandF(100.f, 240.f);
    floor = link->actor.world.pos;
    floor.x += Math_SinS((s16)angle) * dist;
    floor.z += Math_CosS((s16)angle) * dist;
    floor.y += 100.f;
    floor.y = Pack_Floor(play, &floor);
    if (floor.y < link->actor.world.pos.y - 150.f || floor.y > link->actor.world.pos.y + 100.f)
        return;
    sSky.meteorPos = floor;
    sSky.meteorLeft = 18;
    PlaySound(SFX_STAR);
}

/*
 * Storm Circle
 */
static f32 Sky_CircleRadius(void)
{
    ChaosSlot* slot;
    f32 t;

    slot = Pack_Slot(CHAOS_STORM_CIRCLE);
    if (!slot || !slot->total)
        return CIRCLE_START;
    /* Still for the first fifth, then closing in */
    t = ((f32)slot->age - slot->total / 5) / (slot->total - slot->total / 5);
    if (t < 0.f)
        t = 0.f;
    if (t > 1.f)
        t = 1.f;
    return CIRCLE_START + (CIRCLE_END - CIRCLE_START) * t;
}

static void Sky_StormCircle(PlayState* play, Player* link)
{
    if (!sSky.circleSet)
    {
        sSky.circle = link->actor.world.pos;
        sSky.circleSet = 1;
    }
    sSky.outside = Math_Vec3f_DistXZ(&link->actor.world.pos, &sSky.circle) > Sky_CircleRadius();
    if (!sSky.outside)
    {
        sSky.stormWait = FPS / 2;
        return;
    }
    if (sSky.stormWait)
    {
        sSky.stormWait--;
        return;
    }
    sSky.stormWait = FPS;
    Pack_Hurt(play, NULL, QUARTER_HEART, 0);
    Pack_Voice(link, VOICE_DAMAGE);
}

/*
 * Hunger
 */
static void Sky_Hunger(PlayState* play, Player* link)
{
    s16 health;

    /* Hearts he gets: food */
    health = gSave.info.playerData.health;
    if (health > sSky.lastHealth)
    {
        sSky.food += (health - sSky.lastHealth) * 40;
        if (sSky.food > FOOD_MAX)
            sSky.food = FOOD_MAX;
    }
    sSky.lastHealth = health;

    /* About 25 seconds from full to empty */
    if ((gChaosState.ticks & 1) == 0 && sSky.food > 0)
        sSky.food -= 3;
    if (sSky.food < 0)
        sSky.food = 0;
    if (sSky.food > 0)
    {
        sSky.hungerWait = FPS;
        return;
    }
    if (sSky.hungerWait)
    {
        sSky.hungerWait--;
        return;
    }
    sSky.hungerWait = 3 * FPS;
    Pack_Hurt(play, NULL, QUARTER_HEART, 0);
    Pack_Voice(link, VOICE_GROAN);
    sSky.lastHealth = gSave.info.playerData.health;
}

static void Sky_Update(PlayState* play, Player* link)
{
    Input* input;

    Sky_ShowSun(play);

    /* The lights, whatever happens */
    if (Pack_Running(CHAOS_NORTHERN_LIGHTS) || Pack_Running(CHAOS_ECLIPSE) || Pack_Running(CHAOS_HAUNTED_ROOM))
        Sky_EnvApply(play);
    if (!gChaosState.ctrl)
        return;
    input = &play->state.input[0];

    if (Pack_Running(CHAOS_HAUNTED_ROOM))
        Sky_Haunt(play);
    if (Pack_Running(CHAOS_STORM_CLOUD))
        Sky_StormCloud(play, link);
    if (Pack_Running(CHAOS_HEAT_WAVE))
        Sky_HeatWave(play, link);
    if (Pack_Running(CHAOS_QUICKSAND))
        Sky_Quicksand(play, link, input);
    else
        sSky.sink = 0.f;
    if (Pack_Running(CHAOS_HAILSTORM))
        Sky_Hail(play, link);
    if (Pack_Running(CHAOS_METEOR_SHOWER))
        Sky_Meteors(play, link);
    if (Pack_Running(CHAOS_STORM_CIRCLE))
        Sky_StormCircle(play, link);
    if (Pack_Running(CHAOS_HUNGER))
        Sky_Hunger(play, link);
}

/*
 * Drawing
 */

/* Haunted Room: the pots shake, in the picture only */
static void Sky_PreDraw(PlayState* play)
{
    SkyPot* p;

    sSky.potCount = 0;
    if (!Pack_Running(CHAOS_HAUNTED_ROOM))
        return;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id != ACTOR_OBJ_TSUBO || !a->draw || sSky.potCount >= MAX_POTS)
            continue;
        p = &sSky.pots[sSky.potCount++];
        p->actor = a;
        p->pos = a->world.pos;
        p->rot = a->shape.rot;
        a->world.pos.x += Pack_RandF(-1.2f, 1.2f);
        a->world.pos.z += Pack_RandF(-1.2f, 1.2f);
        a->shape.rot.z += (s16)Pack_RandF(-500.f, 500.f);
        a->shape.rot.x += (s16)Pack_RandF(-500.f, 500.f);
    }
}

static void Sky_PostDraw(PlayState* play)
{
    SkyPot* p;

    for (int i = sSky.potCount - 1; i >= 0; --i)
    {
        p = &sSky.pots[i];
        p->actor->world.pos = p->pos;
        p->actor->shape.rot = p->rot;
    }
    sSky.potCount = 0;
}

/* The cloud, in the world: puffs of grey, darker below, breathing; its bolt jagged down to him */
static void Sky_WorldCloud(PlayState* play)
{
    Player* link;
    Vec3f from;
    Vec3f end;
    MtxF f;
    f32 size;

    if (!sSky.cloudSet)
        return;
    K3_Begin(play, 0);
    /* It churns: slowly turning, breathing; white all through when it strikes */
    K3_Frame(&f, &sSky.cloud, 0, (s16)(gChaosState.ticks * 0x40), 0, 1.f);
    size = 0.05f * Math_SinS((s16)(gChaosState.ticks * 0x500));
    K3_ModelR(K3M_THUNDERCLOUD, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + size, 1.f - size, 1.f + size, (sSky.zapLeft & 1) ? 0xf0f4ffff : 0x9ca0b4ff);
    link = GET_PLAYER(play);
    if (!sSky.zapLeft || !link)
        return;
    end = link->actor.world.pos;
    end.y += 30.f;
    K3_Begin(play, 1);
    from = sSky.cloud;
    from.y -= 8.f;
    K3_Bolt(&from, &end, 13.f, (sSky.zapLeft & 1) ? 0xffe880ff : 0xa0c8ffff, gChaosState.ticks);
    K3_Halo(&end, 70.f, 0xa0c8ffa0);
    K3_Halo(&from, 90.f, 0xa0c8ff80);
}

/* The storm's wall: panels all around, brighter at the foot, sparks rising in it */
static void Sky_WorldCircle(PlayState* play)
{
    static const struct { s16 y; u8 alpha; u32 rgb; } kRows[4] = {
        { -30, 235, 0xe8b0ff }, { 14, 200, 0xc868ff }, { 70, 96, 0x9838f0 }, { 170, 0, 0x5018c0 },
    };
    Gfx* dl;
    Vtx* v;
    Vtx* p;
    Vec3f pos;
    f32 radius;
    f32 ray;
    f32 out;
    s16 angle;
    s16 t;

    if (!sSky.circleSet)
        return;
    radius = Sky_CircleRadius();
    /* A curtain of light in one piece: shafts that wander along it, its top rising and falling */
    t = (s16)(gChaosState.ticks * 0x90);
    dl = Mesh_Begin(play);
    Matrix_Translate(sSky.circle.x, sSky.circle.y, sSky.circle.z, MTXMODE_NEW);
    gSPMatrix(dl++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    for (int i = 0; i < CIRCLE_LOADS; ++i)
    {
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * CIRCLE_COLS * 4);
        p = v;
        for (int j = 0; j < CIRCLE_COLS; ++j)
        {
            /* (Whole waves around it, so that it closes on itself) */
            angle = (s16)((i * (CIRCLE_COLS - 1) + j) * 0x10000 / (CIRCLE_LOADS * (CIRCLE_COLS - 1)));
            ray = 0.62f + 0.24f * Math_SinS((s16)(angle * 7 + t * 5)) + 0.20f * Math_SinS((s16)(angle * 13 - t * 7));
            out = radius + 5.f * Math_SinS((s16)(angle * 9 - t * 3));
            for (int k = 0; k < 4; ++k)
                Mesh_Vtx(p++, Math_SinS(angle) * out, kRows[k].y * (k == 3 ? 0.6f + 0.7f * ray : 1.f), Math_CosS(angle) * out, kRows[k].rgb, kRows[k].alpha * ray);
        }
        dl = Mesh_Quads(dl, v, CIRCLE_COLS, 4);
    }
    Mesh_End(play, dl);

    /* Sparks going up in it */
    K3_Begin(play, 1);
    for (int i = 0; i < 20; ++i)
    {
        angle = (s16)(i * 0xccd + gChaosState.ticks * 0x60);
        pos.x = sSky.circle.x + Math_SinS(angle) * radius;
        pos.y = sSky.circle.y - 20.f + (gChaosState.ticks * 3 + i * 53) % 150;
        pos.z = sSky.circle.z + Math_CosS(angle) * radius;
        K3_Halo(&pos, 18.f, 0xf0c8ffff);
    }
}

/*
 * The sky's meshes (chaos_mesh.inc): around the camera, at the far end of
 * the depth buffer, behind all that is drawn in the world
 */
static Gfx* Sky_MeshBegin(PlayState* play)
{
    Gfx* dl;

    dl = Mesh_Begin(play);
    gDPSetDepthSource(dl++, G_ZS_PRIM);
    gDPSetPrimDepth(dl++, 0x7fff, 0);
    Matrix_Translate(play->view.eye.x, play->view.eye.y, play->view.eye.z, MTXMODE_NEW);
    gSPMatrix(dl++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    return dl;
}

/* The sky itself darker: one color along the horizon, another overhead */
static Gfx* Sky_Dome(PlayState* play, Gfx* dl, u32 low, f32 lowAlpha, u32 high, f32 highAlpha)
{
    Vtx* v;
    Vtx* p;
    f32 x;
    f32 z;
    s16 angle;

    v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * (DOME_SIDES + 1) * 3);
    p = v;
    for (int i = 0; i <= DOME_SIDES; ++i)
    {
        angle = (s16)(i * (0x10000 / DOME_SIDES));
        x = Math_SinS(angle) * DOME_DIST;
        z = Math_CosS(angle) * DOME_DIST;
        Mesh_Vtx(p++, x, -500.f, z, low, lowAlpha);
        Mesh_Vtx(p++, x, 700.f, z, high, highAlpha);
        Mesh_Vtx(p++, 0.f, 1800.f, 0.f, high, highAlpha);
    }
    return Mesh_Quads(dl, v, DOME_SIDES + 1, 3);
}

/*
 * Northern Lights: two curtains across the sky, wherever the camera looks:
 * their columns stand at fixed angles of the world, each a ray of its own
 * brightness, and the curtains fold and drift.
 */
static void Sky_WorldAurora(PlayState* play)
{
    static const u32 kColors[2][3] = {
        { 0xb0ffc0, 0x30f090, 0x2080c0 },
        { 0xa0f0ff, 0x4090ff, 0xa030d0 },
    };
    static const s16 kHeights[2][4] = {
        { 130, 220, 640, 1300 },
        { 420, 520, 1000, 1750 },
    };
    Gfx* dl;
    Vtx* v;
    Vtx* p;
    f32 fade;
    f32 ray;
    f32 dist;
    f32 lift;
    f32 x;
    f32 z;
    s16 angle;
    s16 t;
    int first;
    int col;

    Sky_HideSun(play);
    fade = Sky_Fade(CHAOS_NORTHERN_LIGHTS);
    dl = Sky_MeshBegin(play);
    dl = Sky_Dome(play, dl, 0x182c50, 150.f * fade, 0x040818, 225.f * fade);
    first = Math_Vec3f_Yaw(&play->view.eye, &play->view.at) / AURORA_STEP - (AURORA_COLS - 1) * AURORA_LOADS / 2;
    t = (s16)(gChaosState.ticks * 0x60);
    for (int band = 1; band >= 0; --band)
    {
        for (int i = 0; i < AURORA_LOADS; ++i)
        {
            v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * AURORA_COLS * 4);
            p = v;
            for (int j = 0; j < AURORA_COLS; ++j)
            {
                col = first + i * (AURORA_COLS - 1) + j;
                angle = (s16)(col * AURORA_STEP);
                /* Whole waves around the circle, so that it closes on itself */
                dist = AURORA_DIST + 160.f * Math_SinS((s16)(angle * 9 + t)) + 80.f * Math_SinS((s16)(angle * 23 - t * 2));
                lift = 90.f * Math_SinS((s16)(angle * 3 + t + band * 0x5000)) + 40.f * Math_SinS((s16)(angle * 11 - t));
                ray = 0.62f + 0.22f * Math_SinS((s16)(angle * 37 + t * 3)) + 0.16f * Math_SinS((s16)(angle * 29 - t * 5 + band * 0x3000));
                ray *= 0.75f + 0.25f * Math_SinS((s16)(angle * 2 - t + band * 0x7000));
                ray *= 255.f * fade;
                x = Math_SinS(angle) * dist;
                z = Math_CosS(angle) * dist;
                Mesh_Vtx(p++, x, kHeights[band][0] + lift, z, kColors[band][0], 0.f);
                Mesh_Vtx(p++, x, kHeights[band][1] + lift, z, kColors[band][0], ray);
                Mesh_Vtx(p++, x, kHeights[band][2] + lift, z, kColors[band][1], ray * 0.5f);
                Mesh_Vtx(p++, x, kHeights[band][3] + lift, z, kColors[band][2], 0.f);
            }
            dl = Mesh_Quads(dl, v, AURORA_COLS, 4);
        }
    }
    Mesh_End(play, dl);
}

/*
 * Eclipse: the sky dark but for a band of dusk along the horizon, and the
 * sun (by night the moon) a black disc in its ragged crown.
 */
static void Sky_WorldEclipse(PlayState* play)
{
    static const s16 kRadius[] = { 0, 205, 222, 300, 760 };
    static const u32 kColor[] = { 0x000000, 0x080304, 0xfff0d0, 0xffa040, 0xc03010 };
    static const u8 kAlpha[] = { 255, 255, 255, 120, 0 };
    Gfx* dl;
    Vtx* v;
    Vtx* p;
    Vec3f dir;
    Vec3f side;
    Vec3f up;
    f32 len;
    f32 r;
    f32 c;
    f32 s;
    f32 d;
    s16 angle;
    s16 t;

    d = sSky.eclipse;
    Sky_HideSun(play);
    dir = sSky.sun;
    if (dir.y < 0.f)
    {
        dir.x = -dir.x;
        dir.y = -dir.y;
        dir.z = -dir.z;
    }
    len = sqrtf(dir.x * dir.x + dir.z * dir.z);
    if (len < 1.f)
    {
        dir.z = 1.f;
        len = 1.f;
    }
    /* Never so low that a hill has it, nor straight overhead */
    if (dir.y < len * 0.3f)
        dir.y = len * 0.3f;
    if (dir.y > len * 1.5f)
        dir.y = len * 1.5f;
    side.x = dir.z / len;
    side.y = 0.f;
    side.z = -dir.x / len;
    len = 1.f / sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    dir.x *= len;
    dir.y *= len;
    dir.z *= len;
    up.x = dir.y * side.z;
    up.y = dir.z * side.x - dir.x * side.z;
    up.z = -dir.y * side.x;

    dl = Sky_MeshBegin(play);
    dl = Sky_Dome(play, dl, 0xc05018, 150.f * d, 0x08040c, 215.f * d);
    v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * (DISC_SIDES + 1) * 2 * 4);
    p = v;
    t = (s16)(gChaosState.ticks * 0x100);
    for (int ring = 3; ring >= 0; --ring)
    {
        for (int i = 0; i <= DISC_SIDES; ++i)
        {
            angle = (s16)(i * 0x10000 / DISC_SIDES);
            c = Math_CosS(angle);
            s = Math_SinS(angle);
            for (int k = ring; k <= ring + 1; ++k)
            {
                r = kRadius[k];
                /* Its crown flares, unevenly */
                if (k == 4)
                    r *= 1.f + 0.28f * Math_SinS((s16)(angle * 5 + t)) + 0.14f * Math_SinS((s16)(angle * 3 - t * 2));
                Mesh_Vtx(p++, dir.x * AURORA_DIST + (side.x * c + up.x * s) * r, dir.y * AURORA_DIST + (side.y * c + up.y * s) * r, dir.z * AURORA_DIST + (side.z * c + up.z * s) * r, kColor[k], kAlpha[k] * d);
            }
        }
        dl = Mesh_Quads(dl, v + (3 - ring) * (DISC_SIDES + 1) * 2, DISC_SIDES + 1, 2);
    }
    Mesh_End(play, dl);
}

/*
 * Haunted Room: ghosts that drift around Link, coming and going: a sheet
 * that fades out toward its fluttering hem, and a hollow face.
 */
static void Sky_WorldGhosts(PlayState* play)
{
    static const s8 kRows[4][2] = { { 19, 2 }, { 13, 9 }, { 0, 11 }, { -20, 14 } };
    static const u32 kColor[4] = { 0xf0f8ff, 0xd0e4ff, 0x90b0f0, 0x5070d0 };
    static const f32 kAlpha[4] = { 1.f, 1.f, 0.7f, 0.f };
    Player* link;
    Gfx* dl;
    Vtx* v;
    Vtx* p;
    Vec3f pos[GHOSTS];
    f32 alpha[GHOSTS];
    s16 yaw[GHOSTS];
    MtxF f;
    f32 fade;
    f32 r;
    f32 flap;
    s16 angle;
    s16 t;

    link = GET_PLAYER(play);
    if (!link)
        return;
    fade = Sky_Fade(CHAOS_HAUNTED_ROOM);
    for (int i = 0; i < GHOSTS; ++i)
    {
        /* Each its own way around, its own height, and its own time to show */
        t = (s16)(gChaosState.ticks * (0x70 + i * 0x18) * ((i & 1) ? -1 : 1) + i * 0x3333);
        r = 105.f + i * 22.f + 20.f * Math_SinS((s16)(t * 3));
        pos[i].x = link->actor.world.pos.x + Math_SinS(t) * r;
        pos[i].y = link->actor.world.pos.y + 48.f + (i % 3) * 14.f + 9.f * Math_SinS((s16)(gChaosState.ticks * 0x400 + i * 0x2800));
        pos[i].z = link->actor.world.pos.z + Math_CosS(t) * r;
        yaw[i] = Math_Vec3f_Yaw(&pos[i], &link->actor.world.pos);
        alpha[i] = fade * (0.55f + 0.75f * Math_SinS((s16)(gChaosState.ticks * 0x140 + i * 0x4600)));
        /* In the dark they all show */
        if (sSky.flickerLeft & 2)
            alpha[i] = fade;
        if (alpha[i] > 1.f)
            alpha[i] = 1.f;
        /* Gone before it is in the camera's way */
        r = Math_Vec3f_DistXYZ(&pos[i], &play->view.eye);
        if (r < 160.f)
            alpha[i] *= (r < 90.f) ? 0.f : (r - 90.f) / 70.f;
    }

    dl = Mesh_Begin(play);
    gSPSetGeometryMode(dl++, G_CULL_BACK);
    for (int i = 0; i < GHOSTS; ++i)
    {
        if (alpha[i] <= 0.05f)
            continue;
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * (GHOST_SIDES + 1) * 4);
        p = v;
        for (int j = 0; j <= GHOST_SIDES; ++j)
        {
            angle = (s16)(j * 0x10000 / GHOST_SIDES);
            for (int k = 3; k >= 0; --k)
            {
                flap = (k == 3) ? 3.f * Math_SinS((s16)(angle * 3 + gChaosState.ticks * 0x900)) : 0.f;
                r = kRows[k][1] + flap;
                /* Times 16: whole numbers are too coarse for it; its hem trails behind */
                Mesh_Vtx(p++, Math_SinS(angle) * r * 16.f, (kRows[k][0] + flap) * 16.f, (Math_CosS(angle) * r - k * k * 0.9f) * 16.f, kColor[k], 200.f * alpha[i] * kAlpha[k]);
            }
        }
        K3_Frame(&f, &pos[i], 0, yaw[i], 0, 1.f / 16.f);
        Matrix_Put(&f);
        gSPMatrix(dl++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        dl = Mesh_Quads(dl, v, GHOST_SIDES + 1, 4);
    }
    Mesh_End(play, dl);

    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < GHOSTS; ++i)
    {
        u32 ink;

        if (alpha[i] <= 0.05f)
            continue;
        ink = 0x08081800 | (u32)(230.f * alpha[i]);
        K3_Frame(&f, &pos[i], 0, yaw[i], 0, 1.f);
        K3_PartR(K3_BALL, &f, -3.6f, 9.5f, 8.8f, 0, 0, 0x0c00, 3.2f, 5.6f, 2.f, ink);
        K3_PartR(K3_BALL, &f, 3.6f, 9.5f, 8.8f, 0, 0, -0x0c00, 3.2f, 5.6f, 2.f, ink);
        K3_Part(K3_BALL, &f, 0.f, 2.5f, 10.2f, 4.f, 6.f + 2.f * Math_SinS((s16)(gChaosState.ticks * 0x700 + i * 0x3000)), 2.f, ink);
    }
}

/* Quicksand: a whirl of wet sand around his legs, wider the deeper he is, lying as the ground does */
static void Sky_WorldSand(PlayState* play)
{
    Player* link;
    CollisionPoly* poly;
    MtxF f;
    Vec3f pos;
    f32 k;
    s16 pitch;
    s16 roll;

    link = GET_PLAYER(play);
    if (!link)
        return;
    k = sSky.sink / 9.f;
    k = k > 1.f ? 1.f : k;
    pitch = roll = 0;
    poly = link->actor.floorPoly;
    if (poly && poly->normal.y > 0x4000)
    {
        pitch = (s16)(poly->normal.z * 10430.f / poly->normal.y);
        roll = (s16)(-poly->normal.x * 10430.f / poly->normal.y);
    }
    pos = link->actor.world.pos;
    pos.y += 1.2f;
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, pitch, 0, roll, (0.3f + 0.7f * k) * 1.05f);
    K3_ModelR(K3M_QUICKSAND, &f, 0.f, 0.f, 0.f, 0, (s16)(gChaosState.ticks * 0x180), 0, 1.f, 1.f + 0.12f * Math_SinS((s16)(gChaosState.ticks * 0x700)), 1.f, 0);
}

static void Sky_WorldHail(PlayState* play)
{
    SkyStone* s;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < MAX_STONES; ++i)
    {
        s = &sSky.stones[i];
        if (!s->life)
            continue;
        k = 0.8f + (i & 3) * 0.16f;
        if (s->life < 6)
            k *= s->life / 6.f;
        K3_Frame(&f, &s->pos, s->hops < 2 ? (s16)(gChaosState.ticks * 0x1100) : 0, (s16)(i * 0x1d00), (s16)(i * 0x900), k);
        K3_Model(K3M_HAILSTONE, &f, 0);
    }
}

/* The far ones, and the one that comes down: a rock on fire, where it will land lit up */
static void Sky_WorldMeteors(PlayState* play)
{
    SkyStreak* s;
    MtxF f;
    Vec3f p[4];
    Vec3f pos;
    f32 k;
    u32 a;

    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < MAX_STREAKS; ++i)
    {
        s = &sSky.streaks[i];
        if (!s->life)
            continue;
        /* It lights up and burns out */
        k = Math_SinS((s16)(s->life * 0x7fff / (s->total ? s->total : 1)));
        a = (u32)(255.f * k);
        for (int j = 0; j < 2; ++j)
        {
            p[j].x = play->view.eye.x + s->at.x - (j ? s->vel.x * STREAK_TAIL : 0.f);
            p[j].y = play->view.eye.y + s->at.y - (j ? s->vel.y * STREAK_TAIL : 0.f);
            p[j].z = play->view.eye.z + s->at.z - (j ? s->vel.z * STREAK_TAIL : 0.f);
        }
        K3_Ribbon(p, 2, 70.f, 0.f, 0xff802000 | (a * 3 / 4));
        K3_Ribbon(p, 2, 28.f, 0.f, 0xfff0c000 | a);
        K3_Halo(&p[0], 190.f * k, 0xffb05000 | (a * 3 / 4));
        K3_Halo(&p[0], 70.f * k, 0xffffff00 | a);
    }
    if (!sSky.meteorLeft)
        return;
    k = 1.f - sSky.meteorLeft / 18.f;
    K3_Pool(&sSky.meteorPos, 150.f - 60.f * k, 0xff501800 | (u32)(60 + 150 * k));
    for (int j = 0; j < 4; ++j)
    {
        p[j].x = sSky.meteorPos.x + (sSky.meteorLeft + j * 1.8f) * 6.f;
        p[j].y = sSky.meteorPos.y + (sSky.meteorLeft + j * 1.8f) * 22.f + 12.f;
        p[j].z = sSky.meteorPos.z;
    }
    K3_Ribbon(p, 4, 52.f, 6.f, 0xff6018b0);
    K3_Ribbon(p, 4, 28.f, 2.f, 0xffe080e0);
    pos = p[0];
    K3_Halo(&pos, 120.f, 0xff9030a0);
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, (s16)(gChaosState.ticks * 0x1300), (s16)(gChaosState.ticks * 0x900), 0, 1.5f);
    K3_Model(K3M_LAVA_ROCK, &f, 0);
}

static void Sky_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_NORTHERN_LIGHTS) && Sky_Outdoors(play))
        Sky_WorldAurora(play);
    if (Pack_Running(CHAOS_ECLIPSE) && Sky_Outdoors(play))
        Sky_WorldEclipse(play);
    if (Pack_Running(CHAOS_HAUNTED_ROOM))
        Sky_WorldGhosts(play);
    if (Pack_Running(CHAOS_STORM_CLOUD))
        Sky_WorldCloud(play);
    if (Pack_Running(CHAOS_STORM_CIRCLE))
        Sky_WorldCircle(play);
    if (sSky.sink > 0.f)
        Sky_WorldSand(play);
    if (Pack_Running(CHAOS_HAILSTORM))
        Sky_WorldHail(play);
    if (Pack_Running(CHAOS_METEOR_SHOWER))
        Sky_WorldMeteors(play);
}

static void Sky_DrawHeat(Gfx** dl)
{
    /* A thermometer's glass; its red is drawn over it, as high as it's hot */
    static const ArtPiece kGlass[] = {
        { ART_PANEL, -6, -31, 6, 14, { 0xffffffff, 0xa8b4c8ff, 0x303848ff } },
        { ART_OVAL, 0, 18, 11, 11, { 0x303848ff } },
        { ART_OVAL, 0, 18, 10, 10, { 0xd8e0ecff } },
        { ART_FILL, -3, -27, 3, 14, { 0x605058ff } },
        { ART_SOFT + ART_GLOW, 0, 18, 15, 15, { 0xff602080 } },
        { ART_SHADED + ART_BALL, 0, 18, 8, 8, { 0xff3020ff } },
        { ART_FILL, 2, -22, 6, -21, { 0x303848ff } },
        { ART_FILL, 3, -16, 6, -15, { 0x303848c0 } },
        { ART_FILL, 2, -10, 6, -9, { 0x303848ff } },
        { ART_FILL, 3, -4, 6, -3, { 0x303848c0 } },
        { ART_FILL, 2, 2, 6, 3, { 0x303848ff } },
    };
    char buf[12];
    f32 k;
    f32 wave;
    int sec;
    int late;

    /* The hotter, the redder: a haze rising in bands, the edges burning */
    k = 1.f - (f32)sSky.heat / HEAT_TIME;
    k = k < 0.f ? 0.f : k;
    Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, 0xffc06010, 0xff601000 | (int)(0x20 + 0x38 * k));
    Art_Vignette(dl, 0.2f + 0.3f * k, 0xff500000 | (int)(60 + 130 * k));
    for (int i = 0; i < 5; ++i)
    {
        wave = (gChaosState.ticks * 1.5f + i * 48);
        wave = 240.f - (wave - (int)(wave / 240.f) * 240.f);
        Art_Gradient(dl, 0, wave - 8, SCREEN_W, wave, 0xffe0a000, 0xffe0a01c);
        Art_Gradient(dl, 0, wave, SCREEN_W, wave + 8, 0xffe0a01c, 0xffe0a000);
    }
    sec = (sSky.heat + FPS - 1) / FPS;
    late = sec <= 5;
    buf[0] = '0';
    buf[1] = ':';
    buf[2] = '0' + sec / 10;
    buf[3] = '0' + sec % 10;
    buf[4] = 0;
    Art_Panel(dl, 116, 68, 204, 98, 0x702808e8, 0x300c00e8, 0xff9040ff);
    Art_Text(dl, 144, 69, buf, (late && (gChaosState.ticks & 8)) ? 0xff4020ff : 0xffffffff, 24.f, ART_TITLE);
    Art_Pieces(dl, kGlass, ARRAY_COUNT(kGlass), 130, 84, 0.95f);
    /* Its red, a light along the glass */
    Art_Gradient(dl, 128.f, 98 - 40.f * (0.15f + 0.85f * k), 132.f, 98, 0xff7040ff, 0xe02010ff);
    Art_Fill(dl, 128.5f, 58, 129.5f, 96, 0xffffff90);
}

/* The wall itself is in the world (Sky_WorldCircle) */
static void Sky_DrawCircle(PlayState* play, Gfx** dl)
{
    if (!sSky.circleSet || !sSky.outside)
        return;
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x7010c030);
    Art_Vignette(dl, 0.6f, 0x8018e0e0);
    Art_Center(dl, 78, "Get back in the circle!", (gChaosState.ticks & 8) ? 0xffffffff : 0xe0a0ffff, 20.f, ART_TITLE);
}

static void Sky_DrawHunger(Gfx** dl)
{
    f32 x;
    f32 y;
    f32 size;
    int full;
    int bite;

    /* Ten of them, Minecraft style; the row shivers when he starves */
    full = (sSky.food * 20 + FOOD_MAX - 1) / FOOD_MAX;    /* Half drumsticks */
    for (int i = 0; i < 10; ++i)
    {
        x = 102 + i * 13;
        y = 229;
        if (sSky.food < FOOD_MAX / 5 && (gChaosState.ticks & 4))
            y += (i & 1) ? 1.f : -1.f;
        bite = full - i * 2;
        Art_Badge(dl, ART_MEAT, x, y + 1.f, 7.8f, 0x000000a0);
        Art_Badge(dl, ART_MEAT, x, y, 7.f, 0x403028d0);
        if (bite <= 0)
            continue;
        /* Roasted meat, and its bone sticks out */
        x -= (bite > 1) ? 0.f : 1.f;
        size = (bite > 1) ? 7.f : 5.f;
        Art_Badge(dl, ART_MEAT, x, y, size, 0xe08848ff);
        Art_Line(dl, x + size * 0.46f, y + size * 0.46f, x + size * 0.76f, y + size * 0.76f, size * 0.26f, 0xfff4dcff);
        Art_Circle(dl, x + size * 0.86f, y + size * 0.66f, size * 0.17f, 0xfff4dcff);
        Art_Circle(dl, x + size * 0.68f, y + size * 0.86f, size * 0.17f, 0xf0dcb8ff);
    }
}

static void Sky_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_HEAT_WAVE))
        Sky_DrawHeat(dl);
    if (Pack_Running(CHAOS_STORM_CIRCLE))
        Sky_DrawCircle(play, dl);
    if (Pack_Running(CHAOS_HUNGER))
        Sky_DrawHunger(dl);
}

static int Sky_WantsLink(void)
{
    return sSky.sink > 0.f || Pack_Running(CHAOS_STORM_CLOUD) || Pack_Running(CHAOS_STORM_CIRCLE) || Pack_Running(CHAOS_NORTHERN_LIGHTS) || Pack_Running(CHAOS_ECLIPSE) || Pack_Running(CHAOS_HAUNTED_ROOM)
        || Pack_Running(CHAOS_METEOR_SHOWER) || Pack_Running(CHAOS_HAILSTORM);
}

/* Quicksand: drawn lower, into the floor */
static void Sky_LinkMatrix(Actor* link, PlayState* play)
{
    if (sSky.sink > 0.f)
        Matrix_Translate(0.f, -sSky.sink / (link->scale.y ? link->scale.y : 0.01f), 0.f, MTXMODE_APPLY);
}

/*
 * The hooks
 */
static int Sky_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_HAILSTORM:
    case CHAOS_METEOR_SHOWER:
        return Sky_Outdoors(play);
    case CHAOS_HEAT_WAVE:
        return link && !Sky_HeatSafe(link);
    case CHAOS_QUICKSAND:
        return link && Pack_Standing(link);
    case CHAOS_REWIND_HOUR:
#if defined(GAME_OOT)
        /* Only where time goes by: not indoors or in dungeons */
        if (!gTimeSpeed)
            return 0;
#endif
        /* Never back into the day before, or over 18:00 (night would stay night) */
        return (u16)(CLOCK - DAWN) > HOUR + 0x100 && (u16)(CLOCK - DUSK) > HOUR + 0x100;
    }
    return 1;
}

static void Sky_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STORM_CLOUD:
        sSky.cloudSet = 0;
        sSky.zapWait = 3 * FPS;
        sSky.zapLeft = 0;
        break;
    case CHAOS_HEAT_WAVE:
        sSky.heat = HEAT_TIME;
        break;
    case CHAOS_HAUNTED_ROOM:
        sSky.flickerWait = FPS;
        sSky.flickerLeft = 0;
        sSky.laughWait = FPS;
        PlaySound(SFX_GHOST);
        break;
    case CHAOS_HAILSTORM:
        sSky.hailWait = 2 * FPS;
        for (int i = 0; i < MAX_STONES; ++i)
            sSky.stones[i].life = 0;
        break;
    case CHAOS_METEOR_SHOWER:
        sSky.meteorWait = 2 * FPS;
        sSky.meteorLeft = 0;
        for (int i = 0; i < MAX_STREAKS; ++i)
            sSky.streaks[i].life = 0;
        break;
    case CHAOS_STORM_CIRCLE:
        sSky.circleSet = 0;
        sSky.outside = 0;
        break;
    case CHAOS_HUNGER:
        sSky.food = FOOD_MAX;
        sSky.lastHealth = gSave.info.playerData.health;
        sSky.hungerWait = 3 * FPS;
        break;
    }
}

static void Sky_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_NORTHERN_LIGHTS:
    case CHAOS_ECLIPSE:
    case CHAOS_HAUNTED_ROOM:
        Sky_ShowSun(play);
        Sky_EnvRestore(play);
        break;
    case CHAOS_STORM_CLOUD:
        sSky.cloudSet = 0;
        break;
    case CHAOS_QUICKSAND:
        sSky.sink = 0.f;
        break;
    case CHAOS_STORM_CIRCLE:
        sSky.circleSet = 0;
        sSky.outside = 0;
        break;
    }
}

static int Sky_Fire(PlayState* play, Player* link, int effect)
{
    Vec3f pos;

    if (effect == CHAOS_REWIND_HOUR)
    {
        if ((u16)(CLOCK - DAWN) <= HOUR || (u16)(CLOCK - DUSK) <= HOUR)
            return 1;
        CLOCK -= HOUR;
#if defined(GAME_OOT)
        gSaveContext.skyboxTime = CLOCK;
#endif
        PlaySound(SFX_TIME_BACK);
        pos = link->actor.world.pos;
        pos.y += 70.f;
        Pack_FloatText(&pos, "-1 hour", 0x80c0ffff, 1);
        return 1;
    }
    return -1;
}

static void Sky_NewScene(void)
{
    /* A new scene has its own lights: the scene's values are saved again */
    sSky.envSaved = 0;
    sSky.sunHidden = 0;
    sSky.cloudSet = 0;
    sSky.sink = 0.f;
    sSky.meteorLeft = 0;
    sSky.circleSet = 0;
    sSky.outside = 0;
    sSky.potCount = 0;
}

const ChaosPart kPlusSky = {
    .canPick    = Sky_CanPick,
    .start      = Sky_Start,
    .fire       = Sky_Fire,
    .end        = Sky_End,
    .update     = Sky_Update,
    .newScene   = Sky_NewScene,
    .preDraw    = Sky_PreDraw,
    .postDraw   = Sky_PostDraw,
    .drawHud    = Sky_DrawHud,
    .wantsLink  = Sky_WantsLink,
    .linkMatrix = Sky_LinkMatrix,
    .drawWorld  = Sky_DrawWorld,
};
