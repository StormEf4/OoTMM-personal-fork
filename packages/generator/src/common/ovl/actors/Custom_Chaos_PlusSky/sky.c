/*
 * Fork: Chaos Mode's effect pack "Plus" (see plus_local.h): places and
 * weather. A rain cloud of Link's own, heat, quicksand, lights in the sky,
 * hail, shooting stars, the storm circle of battle royale games, and hunger.
 *
 * The light effects (Northern Lights, Eclipse, Haunted Room) change the
 * game's environment adjustments as the Chaos module's own light effects do
 * (Custom_Chaos/screen.c): the scene's own values plus theirs, put back when
 * they end. Only one light effect runs at a time (G_LIGHT).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"
#if defined(GAME_OOT)
# include <combo/oot/form.h>
# include <combo/oot/environment.h>
#endif

#define SFX_THUNDER     0x282e          /* NA_SE_EV_LIGHTNING */
#define HEAT_TIME       (15 * FPS)      /* Heat Wave: the countdown */
#define SINK_MAX        40.f            /* Quicksand: up to his knees */
#define MAX_STREAKS     4
#define CIRCLE_START    600.f
#define CIRCLE_END      120.f
#define CIRCLE_POSTS    32
#define FOOD_MAX        1000
#define DAWN            0x4000          /* 6:00 */
#define DUSK            0xc000          /* 18:00 */
#define HOUR            0xaab
#if defined(GAME_OOT)
# define CLOCK          (gSave.dayTime)
#else
# define CLOCK          (gSave.time)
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
    f32 x;
    f32 y;
    f32 vx;
    f32 vy;
    u8  life;
}
SkyStreak;

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
}
SkyPot;

#define MAX_POTS        12

static struct
{
    /* The light effects' copy of the scene's own adjustments */
    u8          envSaved;
    s16         envBase[11];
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
        /* Green, teal, violet and back, slowly */
        f = Sky_Fade(CHAOS_NORTHERN_LIGHTS);
        t = (s16)(gChaosState.ticks * 0x90);
        col[0] = (s16)(60.f + Math_SinS(t) * 70.f);
        col[1] = (s16)(150.f + Math_SinS((s16)(t + 0x5555)) * 90.f);
        col[2] = (s16)(150.f + Math_SinS((s16)(t + 0xaaaa)) * 90.f);
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] += (s16)((col[i] - 100) * 0.5f * f);
            env.light1[i] += (s16)((col[i] - 120) * 0.4f * f);
            env.fog[i] += (s16)((col[i] - 60) * f);
        }
        *env.fogNear -= (s16)(150.f * f);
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
        env.ambient[0] -= (s16)(40.f * d);
        env.ambient[1] -= (s16)(100.f * d);
        env.ambient[2] -= (s16)(140.f * d);
        env.light1[0] -= (s16)(60.f * d);
        env.light1[1] -= (s16)(130.f * d);
        env.light1[2] -= (s16)(180.f * d);
        env.fog[0] -= (s16)(30.f * d);
        env.fog[1] -= (s16)(110.f * d);
        env.fog[2] -= (s16)(160.f * d);
        *env.fogNear -= (s16)(100.f * d);
    }
    else if (Pack_Running(CHAOS_HAUNTED_ROOM))
    {
        /* A cold fog, and the lights that keep going out */
        f = Sky_Fade(CHAOS_HAUNTED_ROOM);
        env.ambient[0] -= (s16)(50.f * f);
        env.ambient[1] -= (s16)(30.f * f);
        env.ambient[2] += (s16)(10.f * f);
        env.fog[0] += (s16)(10.f * f);
        env.fog[1] += (s16)(40.f * f);
        env.fog[2] += (s16)(70.f * f);
        *env.fogNear -= (s16)(350.f * f);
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
static void Sky_Hail(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;

    for (int i = 0; i < 2; ++i)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-260.f, 260.f);
        pos.y += Pack_RandF(180.f, 260.f);
        pos.z += Pack_RandF(-260.f, 260.f);
        vel.x = 1.f;
        vel.y = -16.f;
        vel.z = 0.5f;
        Pack_Particle(&pos, &vel, PART_DROP, 16, 0xf0f8ffe0);
    }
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
    static const u8 kDrops[] = { 0x00, 0x00, 0x01, 0x01, 0x02 };   /* Green, blue, red */

    /* Streaks across the top of the screen */
    for (int i = 0; i < MAX_STREAKS; ++i)
    {
        s = &sSky.streaks[i];
        if (s->life)
        {
            s->life--;
            s->x += s->vx;
            s->y += s->vy;
            continue;
        }
        if (Pack_Rand(40))
            continue;
        s->x = Pack_RandF(40.f, SCREEN_W + 60.f);
        s->y = Pack_RandF(-10.f, 60.f);
        s->vx = Pack_RandF(-9.f, -5.f);
        s->vy = Pack_RandF(2.f, 4.f);
        s->life = 12 + Pack_Rand(10);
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
        Pack_Particle(&pos, &vel, PART_STAR, 12, 0xfff0a0ff);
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

static void Sky_DrawCloud(PlayState* play, Gfx** dl)
{
    Vec3f p;
    Vec3f bolt;
    f32 x;
    f32 y;
    f32 w;
    f32 lx;
    f32 ly;
    f32 lw;
    int r;
    int steps;
    Player* link;

    if (!sSky.cloudSet || !Pack_Project(play, &sSky.cloud, &x, &y, &w))
        return;
    r = Plus_Pixels(22.f, w);
    if (r < 3 || r > 90)
        return;
    Pack_Circle(dl, (int)x - r, (int)y + r / 4, r * 3 / 4, 0x606070e0);
    Pack_Circle(dl, (int)x + r, (int)y + r / 4, r * 3 / 4, 0x606070e0);
    Pack_Circle(dl, (int)x, (int)y, r, 0x707080f0);
    Pack_Circle(dl, (int)x - r / 2, (int)y - r / 3, r * 2 / 3, 0x808090f0);

    /* The bolt, a jagged line down to him */
    link = GET_PLAYER(play);
    if (!sSky.zapLeft || !link)
        return;
    bolt = link->actor.world.pos;
    bolt.y += 30.f;
    if (!Pack_Project(play, &bolt, &lx, &ly, &lw))
        return;
    steps = 8;
    for (int i = 0; i < steps; ++i)
    {
        p.x = x + (lx - x) * i / steps + ((i & 1) ? 6 : -6);
        p.y = y + (ly - y) * i / steps;
        Pack_Rect(dl, (int)p.x - 2, (int)p.y, (int)p.x + 2, (int)(p.y + (ly - y) / steps) + 1, (sSky.zapLeft & 1) ? 0xffff80ff : 0xffffffff);
    }
}

static void Sky_DrawHeat(Gfx** dl)
{
    char buf[12];
    int sec;
    u32 color;

    /* A haze, and the countdown */
    Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0xff802018);
    sec = (sSky.heat + FPS - 1) / FPS;
    buf[0] = '0';
    buf[1] = ':';
    buf[2] = '0' + sec / 10;
    buf[3] = '0' + sec % 10;
    buf[4] = 0;
    color = (sec <= 5 && (gChaosState.ticks & 8)) ? 0xff4020ff : 0xffffffff;
    Pack_Box(dl, 130, 36, 190, 56, 0x40100080, 0xff8030ff);
    Pack_TextBig(dl, 160 - 14 * 2, 38, buf, color, 2);
}

static void Sky_DrawStreaks(Gfx** dl)
{
    SkyStreak* s;
    int x;
    int y;

    for (int i = 0; i < MAX_STREAKS; ++i)
    {
        s = &sSky.streaks[i];
        if (!s->life)
            continue;
        for (int t = 0; t < 6; ++t)
        {
            x = (int)(s->x - s->vx * t * 0.6f);
            y = (int)(s->y - s->vy * t * 0.6f);
            Pack_Rect(dl, x, y, x + 2, y + 2, (0xfff8d000 | (u32)(255 - t * 40)));
        }
    }
}

static void Sky_DrawCircle(PlayState* play, Gfx** dl)
{
    Vec3f bottom;
    Vec3f top;
    f32 radius;
    f32 x0;
    f32 y0;
    f32 w0;
    f32 x1;
    f32 y1;
    f32 w1;
    int half;
    s16 angle;

    if (!sSky.circleSet)
        return;
    radius = Sky_CircleRadius();
    for (int i = 0; i < CIRCLE_POSTS; ++i)
    {
        angle = (s16)(i * (0x10000 / CIRCLE_POSTS) + gChaosState.ticks * 0x40);
        bottom = sSky.circle;
        bottom.x += Math_SinS(angle) * radius;
        bottom.z += Math_CosS(angle) * radius;
        bottom.y -= 20.f;
        top = bottom;
        top.y += 140.f;
        if (!Pack_Project(play, &bottom, &x0, &y0, &w0) || !Pack_Project(play, &top, &x1, &y1, &w1))
            continue;
        half = Plus_Pixels(5.f, w0);
        if (half < 1)
            half = 1;
        if (half > 10)
            half = 10;
        Pack_Rect(dl, (int)x0 - half, (int)y1, (int)x0 + half, (int)y0, 0xa040ff60);
    }
    if (sSky.outside)
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x8020c040);
        Plus_TextCentered(dl, 60, "Get back in the circle!", 0xe0a0ffff);
    }
}

static void Sky_DrawHunger(Gfx** dl)
{
    int full;
    int x;
    int y;
    u32 meat;

    /* Ten drumsticks, Minecraft style */
    full = (sSky.food * 20 + FOOD_MAX - 1) / FOOD_MAX;    /* Half drumsticks */
    y = 216;
    for (int i = 0; i < 10; ++i)
    {
        x = 100 + i * 12;
        meat = (full >= (i + 1) * 2) ? 0xb06030ff : (full == i * 2 + 1) ? 0x905030ff : 0x404040c0;
        if (!sSky.food && (gChaosState.ticks & 8))
            y = 216 + ((i & 1) ? 1 : -1);
        Pack_Circle(dl, x + 4, y, 4, meat);
        Pack_Rect(dl, x - 2, y + 2, x + 1, y + 5, (meat & 0xff) == 0xff ? 0xf0f0e0ff : 0x808080c0);
    }
}

static void Sky_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_STORM_CLOUD))
        Sky_DrawCloud(play, dl);
    if (Pack_Running(CHAOS_HEAT_WAVE))
        Sky_DrawHeat(dl);
    if (Pack_Running(CHAOS_METEOR_SHOWER))
        Sky_DrawStreaks(dl);
    if (Pack_Running(CHAOS_STORM_CIRCLE))
        Sky_DrawCircle(play, dl);
    if (Pack_Running(CHAOS_HUNGER))
        Sky_DrawHunger(dl);
}

static int Sky_WantsLink(void)
{
    return sSky.sink > 0.f;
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
        PlaySound(SFX_HEAVEN);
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
    sSky.cloudSet = 0;
    sSky.sink = 0.f;
    sSky.meteorLeft = 0;
    sSky.circleSet = 0;
    sSky.outside = 0;
    sSky.potCount = 0;
}

const PlusPart kPlusSky = {
    Sky_CanPick,
    Sky_Start,
    Sky_End,
    Sky_Fire,
    Sky_Update,
    Sky_NewScene,
    Sky_PreDraw,
    Sky_PostDraw,
    Sky_DrawHud,
    Sky_WantsLink,
    Sky_LinkMatrix,
    NULL,
};
