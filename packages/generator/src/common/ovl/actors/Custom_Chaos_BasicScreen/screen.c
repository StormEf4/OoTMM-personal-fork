/*
 * Fork: Chaos Mode's "Basic" packs (see basic_local.h): the picture and
 * the sounds: lights, the camera, tints, shakes, and what is drawn over the
 * picture.
 *
 * The camera effects change the view after the game's camera wrote it into
 * play->view and before Play_Draw builds the frame from it (BasicScreen_View).
 * What the game didn't write again by the next frame (it doesn't while
 * paused) is put back first, so nothing adds up.
 *
 * The tints are the game's own black and white filter (VisMono), which
 * Play_Draw lays over the world when its color isn't see-through: the color
 * is set just before the frame is drawn and taken away right after.
 */
#include "../Custom_Chaos_Basic/basic_local.h"
#include <combo/effect.h>
#define MESH_HUD 1
#include "../Custom_Chaos/chaos_mesh.inc"

#define SCREEN_W        320
#define SCREEN_H        240
#define LAG_CAMERA      FPS             /* Laggy Camera: a second late */
#define RAIN_DROPS      20              /* As many as the Song of Storms brings */
#define SNOW_FLAKES     90
#define CRACK_SPOTS     3               /* Shattered Screen: where the screen was hit... */
#define CRACK_LINES     7               /* ...cracks from each... */
#define CRACK_RINGS     5               /* ...with rings of cracks between them (the first: the spot itself) */
#define SCREEN_ROOM     0x5c00          /* The most this pack's screens take of the opaque list: Fake Crash */
#define NOISE_SIZE      32              /* Static: a square of noise */
#define SFX_GLASS       0x28c2          /* NA_SE_EV_GRAVE_EXPLOSION: the TV breaks */
#define SFX_WARP        SFX_LOOP(0x2826) /* NA_SE_EV_LINK_WARP */
#define TREMOR_TIME     40

typedef struct
{
    s16* ambient;
    s16* light1;
    s16* fog;
    s16* fogNear;
    s16* zFar;
}
ChaosEnv;

static struct
{
    /* Sounds */
    u8          soundLeft[2];   /* Hey! Listen!, low health alarm */
    u8          soundWord;

    /* The light effects' copy of the scene's own adjustments */
    u8          envSaved;
    s16         envBase[11];

    /* Stormy Weather and Doomsday */
    u8          rainOn;
    u8          strikeLeft;
    u8          bombLeft;

    /* No Sky: the scene's own setting */
    u8          skySet;
    u8          skyBase;

    /* Lock Camera: where the camera stays */
    u8          lockSet;
    u8          lockBlocked;        /* Frames a wall hid Link from it */
    Vec3f       lockEye;

    /* Shattered Screen: the cracks come from this seed */
    u32         crackSeed;

    /* Static: made when it starts, drawn from another corner each frame */
    u8          noise[NOISE_SIZE * NOISE_SIZE] __attribute__((aligned(8)));

    /* The view as the game left it, and as this module last set it */
    u8          viewSet;
    f32         baseFovy;
    Vec3f       baseEye;
    Vec3f       baseAt;
    Vec3f       baseUp;
    f32         setFovy;
    Vec3f       setEye;
    Vec3f       setAt;
    Vec3f       setUp;
    s16         orbit;

    /* Laggy Camera: the view of the last second */
    Vec3f       lagEye[LAG_CAMERA];
    Vec3f       lagAt[LAG_CAMERA];
    u8          lagIndex;
    u8          lagFilled;
    u32         lagFrame;
    Vec3f       lagOutEye;
    Vec3f       lagOutAt;

    /* Shakes */
    s16         quake;
    u8          quakeOn;
    u16         tremorLeft;
    u8          tremorShake;        /* Moon Tremors: frames left of the shake now */
    u8          tremorCount;
    s16         stumbleYaw;         /* Earthquake: Link is thrown this way */
    u8          stumbleLeft;

    /* Fireworks: frames to the next burst */
    u8          fireworkLeft;

    /* Over the picture */
    u8          gameOverChime;
}
sScr;

static int Chaos_SameVec(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

/*
 * Lights: the game's environment adjustments, added by the game to the
 * scene's lights and fog every frame (Environment_Update). The light effects
 * write the scene's own value plus theirs, and put the scene's value back
 */
static void Chaos_GetEnv(PlayState* play, ChaosEnv* env)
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

static void Chaos_EnvSave(PlayState* play)
{
    ChaosEnv env;

    Chaos_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        sScr.envBase[i] = env.ambient[i];
        sScr.envBase[3 + i] = env.light1[i];
        sScr.envBase[6 + i] = env.fog[i];
    }
    sScr.envBase[9] = *env.fogNear;
    sScr.envBase[10] = *env.zFar;
    sScr.envSaved = 1;
}

static void Chaos_EnvRestore(PlayState* play)
{
    ChaosEnv env;

    if (!sScr.envSaved)
        return;
    Chaos_GetEnv(play, &env);
    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sScr.envBase[i];
        env.light1[i] = sScr.envBase[3 + i];
        env.fog[i] = sScr.envBase[6 + i];
    }
    *env.fogNear = sScr.envBase[9];
    *env.zFar = sScr.envBase[10];
    sScr.envSaved = 0;
}

/* The scene's fog made to start at `near` (of 1000: 930 about where Link is,
 * 960 past him), unless it starts closer by itself, and three quarters of the
 * way to a color: as thick and as pale in every scene, whatever it has */
static void Chaos_FogTo(PlayState* play, ChaosEnv* env, s16 near, u8 r, u8 g, u8 b)
{
    const s16 want[3] = { r, g, b };

    if (play->envCtx.lightSettings.fogNear > near)
        *env->fogNear += near - play->envCtx.lightSettings.fogNear;
    for (int i = 0; i < 3; ++i)
        env->fog[i] += (want[i] - play->envCtx.lightSettings.fogColor[i]) * 3 / 4;
}

static void Chaos_EnvApply(PlayState* play)
{
    static const s16 kBloodMoon[9] = { 90, -60, -60, 90, -80, -80, 120, -50, -50 };
    ChaosEnv env;
    s16 add[3];
    s16 hue;

    if (!sScr.envSaved)
        Chaos_EnvSave(play);
    Chaos_GetEnv(play, &env);

    for (int i = 0; i < 3; ++i)
    {
        env.ambient[i] = sScr.envBase[i];
        env.light1[i] = sScr.envBase[3 + i];
        env.fog[i] = sScr.envBase[6 + i];
    }
    *env.fogNear = sScr.envBase[9];
    *env.zFar = sScr.envBase[10];

    if (ChaosFx_Running(CHAOS_STORMY_WEATHER) || ChaosFx_Running(CHAOS_DOOMSDAY))
    {
        /* Dark and gray, a little red for the end of the world */
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] -= 70;
            env.light1[i] -= 90;
        }
        if (ChaosFx_Running(CHAOS_DOOMSDAY))
        {
            env.ambient[0] += 60;
            Chaos_FogTo(play, &env, 965, 96, 22, 14);
        }
        else
            Chaos_FogTo(play, &env, 970, 44, 48, 60);
    }
    else if (ChaosFx_Running(CHAOS_SNOW))
    {
        /* Cold and white */
        env.ambient[0] += 30;
        env.ambient[1] += 40;
        env.ambient[2] += 70;
        Chaos_FogTo(play, &env, 958, 188, 200, 220);
    }
    else if (ChaosFx_Running(CHAOS_HEAT_VISION))
    {
        /* The world goes dark blue; the warm bodies glow (crowd.c) */
        env.ambient[0] -= 120;
        env.ambient[1] -= 100;
        env.ambient[2] += 30;
        env.light1[0] -= 150;
        env.light1[1] -= 130;
        env.light1[2] -= 20;
        env.fog[0] -= 120;
        env.fog[1] -= 90;
        env.fog[2] += 40;
    }
    else if (ChaosFx_Running(CHAOS_LOW_RENDER))
    {
        /* An old game's: gray fog a few steps away, and nothing drawn past it */
        Chaos_FogTo(play, &env, 945, 60, 64, 72);
        if (play->envCtx.lightSettings.zFar > 1100)
            *env.zFar += 1100 - play->envCtx.lightSettings.zFar;
    }
    else if (ChaosFx_Running(CHAOS_FULLBRIGHT))
    {
        for (int i = 0; i < 3; ++i)
            env.ambient[i] += 255;
    }

    if (ChaosFx_Running(CHAOS_DISCO))
    {
        /* Colored lights going around the rainbow, about once every 2 seconds */
        hue = (s16)(gChaosState.ticks * 0x680);
        for (int i = 0; i < 3; ++i)
            add[i] = (s16)(Math_SinS(hue + i * 0x5555) * 110.f);
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] += add[i];
            env.light1[i] += add[(i + 1) % 3];
            env.fog[i] += add[i] / 2;
        }
    }
    else if (ChaosFx_Running(CHAOS_LIGHTS_OUT))
    {
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] -= 100;
            env.light1[i] -= 100;
            env.fog[i] -= 100;
        }
    }
    else if (ChaosFx_Running(CHAOS_FOG))
    {
        /* Thick, and the color of the soup */
        Chaos_FogTo(play, &env, 925, 140, 158, 96);
    }
    else if (ChaosFx_Running(CHAOS_BLOOD_MOON))
    {
        for (int i = 0; i < 3; ++i)
        {
            env.ambient[i] += kBloodMoon[i];
            env.light1[i] += kBloodMoon[3 + i];
            env.fog[i] += kBloodMoon[6 + i];
        }
    }
}

/*
 * Sounds
 */
#if defined(GAME_OOT)
# define CHAOS_FAIRY(link)      ((link)->naviActor)
#else
# define CHAOS_FAIRY(link)      ((link)->tatlActor)
#endif

static void Chaos_Sounds(Player* link, int effect)
{
    u8* left;
    Actor* fairy;
    Vec3f pos;

    left = &sScr.soundLeft[effect == CHAOS_HEY_LISTEN ? 0 : 1];
    if (*left)
    {
        (*left)--;
        return;
    }

    if (effect == CHAOS_HEY_LISTEN)
    {
        /* From the fairy, in her color */
        fairy = CHAOS_FAIRY(link);
        pos = fairy ? fairy->world.pos : link->actor.focus.pos;
        pos.y += 14.f;
#if defined(GAME_OOT)
        Pack_FloatText(&pos, sScr.soundWord ? "Listen!" : "Hey!", 0xa0e8ffff, 0);
#else
        Pack_FloatText(&pos, "Hey!", 0xffe890ff, 0);
#endif
        Pack_Burst(&pos, PART_NOTE, 3, 1.6f, 0xc0f0ffff);
#if defined(GAME_OOT)
        /* "Hey!", "Listen!", then a pause of 2 to 4 seconds */
        PlaySound(sScr.soundWord ? SFX_LISTEN : SFX_HEY);
        sScr.soundWord ^= 1;
        *left = sScr.soundWord ? 12 : 2 * FPS + ChaosFx_Rand(2 * FPS);
#else
        PlaySound(SFX_HEY);
        *left = FPS + ChaosFx_Rand(2 * FPS);
#endif
    }
    else
    {
        PlaySound(SFX_ALARM);
        *left = 15;
    }
}

/*
 * Shakes: one request to the game's quake system at a time, renewed before
 * it runs out (a new scene clears them all)
 */
static void Chaos_QuakeKeep(PlayState* play, s16 y, s16 x, s16 speed)
{
    if (sScr.quakeOn && Quake_GetTimeLeft(sScr.quake) > 4)
        return;
    sScr.quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_1);
    Quake_SetSpeed(sScr.quake, speed);
    Quake_SetPerturbations(sScr.quake, y, x, 0, 0);
    Quake_SetDuration(sScr.quake, 30);
    sScr.quakeOn = 1;
}

__attribute__((unused)) static void Chaos_QuakeOnce(PlayState* play, s16 y, s16 duration)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, 20000);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, duration);
}

static void Chaos_QuakeStop(void)
{
    if (sScr.quakeOn)
        Quake_RemoveRequest(sScr.quake);
    sScr.quakeOn = 0;
}

/*
 * Weather: rain (the Song of Storms' own), lightning that strikes near Link,
 * bombs from the sky
 */
static void Chaos_Rain(PlayState* play, int on)
{
    if (on)
    {
        if (play->envCtx.precipitation[PRECIP_SOS_MAX] < RAIN_DROPS)
            play->envCtx.precipitation[PRECIP_SOS_MAX] = RAIN_DROPS;
        sScr.rainOn = 1;
    }
    else if (sScr.rainOn)
    {
        play->envCtx.precipitation[PRECIP_SOS_MAX] = 0;
        sScr.rainOn = 0;
    }
}

static int Chaos_SpotNear(PlayState* play, Player* link, f32 minDist, f32 maxDist, Vec3f* out)
{
    CollisionPoly* poly;
    s32 bgId;
    s16 angle;
    f32 dist;
    f32 floor;

    angle = (s16)Rand_Next();
    dist = ChaosFx_RandF(minDist, maxDist);
    out->x = link->actor.world.pos.x + dist * Math_SinS(angle);
    out->y = link->actor.world.pos.y + 150.f;
    out->z = link->actor.world.pos.z + dist * Math_CosS(angle);
    floor = BgCheck_EntityRaycastDown4(&play->colCtx, &poly, &bgId, NULL, out);
    if (floor < link->actor.world.pos.y - 300.f)
        return 0;
    out->y = floor;
    return 1;
}

static void Chaos_Storm(PlayState* play, Player* link, int doomsday)
{
    Vec3f pos;

    Chaos_Rain(play, 1);
    if (sScr.strikeLeft)
        sScr.strikeLeft--;
    else
    {
        /* Lightning: a flash, thunder, and it strikes the ground nearby */
        ChaosScreen_Flash(6);
        PlaySound(SFX_LIGHTNING);
        if (Chaos_SpotNear(play, link, 150.f, 320.f, &pos))
            ChaosFx_Explode(play, &pos);
        sScr.strikeLeft = (doomsday ? 2 : 4) * FPS + ChaosFx_Rand(3 * FPS);
    }
    if (!doomsday)
        return;
    Chaos_QuakeKeep(play, 6, 4, 22000);
    if (sScr.bombLeft)
        sScr.bombLeft--;
    else
    {
        /* Bombs fall from the sky (a short fuse, so they go off as they land) */
        if (Chaos_SpotNear(play, link, 40.f, 250.f, &pos))
        {
            Actor* bomb;

            Pack_Rise(play, &pos, 200.f);
            bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos.x, pos.y, pos.z, 0, 0, 0, 0);
            if (bomb)
                BOMB_TIMER(bomb) = 28;
        }
        sScr.bombLeft = FPS + ChaosFx_Rand(FPS);
    }
}

/*
 * The view
 */
static void Chaos_ViewCamera(PlayState* play, View* view)
{
    Player* link;
    Vec3f d;
    f32 s;
    f32 c;
    s16 yaw;
    int i;

    link = GET_PLAYER(play);
    if (!link || Player_InCsMode(play) || (link->stateFlags1 & P1_FIRST_PERSON))
        return;

    if (ChaosFx_Running(CHAOS_BIRDS_EYE))
    {
        /* Straight down from high above, the top of the screen where the camera looked */
        yaw = Math_Vec3f_Yaw(&view->eye, &view->at);
        view->at = link->actor.world.pos;
        view->at.y += 30.f;
        view->eye = view->at;
        view->eye.y += 650.f;
        view->eye.x -= Math_SinS(yaw);
        view->eye.z -= Math_CosS(yaw);
        view->up.x = Math_SinS(yaw);
        view->up.y = 0.f;
        view->up.z = Math_CosS(yaw);
        /* Under a ceiling, wider the lower it is */
        Pack_Camera(play, &view->at, &view->eye, 0);
        s = view->eye.y - view->at.y;
        if (s < 400.f)
            view->fovy += (400.f - s) * 0.13f;
    }
    else if (ChaosFx_Running(CHAOS_FAR_CAMERA))
    {
        view->eye.x = view->at.x + (view->eye.x - view->at.x) * 2.5f;
        view->eye.y = view->at.y + (view->eye.y - view->at.y) * 2.5f + 40.f;
        view->eye.z = view->at.z + (view->eye.z - view->at.z) * 2.5f;
        Pack_Camera(play, &view->at, &view->eye, 0);
    }
    else if (ChaosFx_Running(CHAOS_ORBIT_CAM))
    {
        /* Around Link, about once every 8 seconds */
        if (gChaosState.ctrl)
            sScr.orbit += 0x1a0;
        s = Math_SinS(sScr.orbit);
        c = Math_CosS(sScr.orbit);
        d.x = view->eye.x - view->at.x;
        d.z = view->eye.z - view->at.z;
        view->eye.x = view->at.x + d.x * c + d.z * s;
        view->eye.z = view->at.z - d.x * s + d.z * c;
        Pack_Camera(play, &view->at, &view->eye, 0);
    }
    else if (ChaosFx_Running(CHAOS_LOCK_CAMERA))
    {
        /* The camera stays put and only turns. Far behind, it moves again */
        if (!sScr.lockSet || Math_Vec3f_DistXYZ(&sScr.lockEye, &view->at) > 1500.f || sScr.lockBlocked > 3 * FPS)
        {
            sScr.lockEye = view->eye;
            sScr.lockSet = 1;
            sScr.lockBlocked = 0;
        }
        /* A wall between them for three seconds: it moves too */
        d = sScr.lockEye;
        Pack_Camera(play, &view->at, &d, 0);
        if (Math_Vec3f_DistXYZ(&d, &sScr.lockEye) > 30.f)
            sScr.lockBlocked++;
        else
            sScr.lockBlocked = 0;
        view->eye = sScr.lockEye;
    }
    else if (ChaosFx_Running(CHAOS_LAGGY_CAMERA))
    {
        /* The view of a second ago. After a gap (a new scene), it starts
         * over from the view as it is */
        if (!sScr.lagFilled || play->gameplayFrames - sScr.lagFrame > 1)
        {
            for (i = 0; i < LAG_CAMERA; ++i)
            {
                sScr.lagEye[i] = view->eye;
                sScr.lagAt[i] = view->at;
            }
            sScr.lagIndex = 0;
            sScr.lagFilled = 1;
            sScr.lagFrame = play->gameplayFrames - 1;
        }
        if (play->gameplayFrames != sScr.lagFrame)
        {
            i = sScr.lagIndex;
            sScr.lagOutEye = sScr.lagEye[i];
            sScr.lagOutAt = sScr.lagAt[i];
            sScr.lagEye[i] = view->eye;
            sScr.lagAt[i] = view->at;
            sScr.lagIndex = (i + 1) % LAG_CAMERA;
            sScr.lagFrame = play->gameplayFrames;
        }
        view->eye = sScr.lagOutEye;
        view->at = sScr.lagOutAt;
    }
}

static s16 Chaos_RollAngle(void)
{
    ChaosSlot* slot;
    s16 angle;
    int t;

    if (ChaosFx_Running(CHAOS_UPSIDE_DOWN))
        return 0x8000;
    if (ChaosFx_Running(CHAOS_DRUNK_CAMERA))
        return (s16)(Math_SinS((s16)(gChaosState.ticks * 0x260)) * 0x1800);
    if (ChaosFx_Running(CHAOS_DUTCH_ANGLE))
        return 0x11c7;
    slot = ChaosFx_Slot(CHAOS_AUTO_ROTATE);
    if (slot)
    {
        /* Sideways for 3 seconds out of 6, a turn of a second each way,
         * one way then the other */
        t = slot->age % (6 * FPS);
        if (t < FPS)
            angle = (s16)(0x2000 - Math_CosS((s16)(t * 0x8000 / FPS)) * 0x2000);
        else if (t < 3 * FPS)
            angle = 0x4000;
        else if (t < 4 * FPS)
            angle = (s16)(0x2000 + Math_CosS((s16)((t - 3 * FPS) * 0x8000 / FPS)) * 0x2000);
        else
            angle = 0;
        return ((slot->age / (6 * FPS)) & 1) ? -angle : angle;
    }
    slot = ChaosFx_Slot(CHAOS_BARREL_ROLL);
    if (slot)
    {
        /* A full turn in a second and a half, every 5 seconds */
        t = slot->age % (5 * FPS);
        if (t < 30)
            return (s16)((0x10000 / 2) - Math_CosS((s16)(t * 0x8000 / 30)) * (0x10000 / 2));
    }
    return 0;
}

static void Chaos_ViewRoll(View* view, s16 angle)
{
    f32 kx, ky, kz, len, dot, s, c;
    Vec3f up;
    Vec3f cross;

    /* Turn the up vector around the line of sight */
    kx = view->at.x - view->eye.x;
    ky = view->at.y - view->eye.y;
    kz = view->at.z - view->eye.z;
    len = sqrtf(kx * kx + ky * ky + kz * kz);
    if (len <= 1.f)
        return;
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

static void BasicScreen_View(PlayState* play)
{
    View* view;
    int camera;
    s16 roll;

    view = &play->view;

    /* What the game didn't write again since last frame is still ours:
     * start again from the game's own values, so nothing adds up */
    if (sScr.viewSet)
    {
        if (view->fovy == sScr.setFovy)
            view->fovy = sScr.baseFovy;
        if (Chaos_SameVec(&view->up, &sScr.setUp))
            view->up = sScr.baseUp;
        if (Chaos_SameVec(&view->eye, &sScr.setEye))
            view->eye = sScr.baseEye;
        if (Chaos_SameVec(&view->at, &sScr.setAt))
            view->at = sScr.baseAt;
        sScr.viewSet = 0;
    }

    camera = ChaosFx_Running(CHAOS_BIRDS_EYE) || ChaosFx_Running(CHAOS_FAR_CAMERA) || ChaosFx_Running(CHAOS_ORBIT_CAM) || ChaosFx_Running(CHAOS_LAGGY_CAMERA) || ChaosFx_Running(CHAOS_LOCK_CAMERA);
    roll = Chaos_RollAngle();
    if (!camera && !roll && !ChaosFx_Running(CHAOS_FISHEYE) && !ChaosFx_Running(CHAOS_TUNNEL_VISION) && !ChaosFx_Running(CHAOS_WOBBLE_VISION) && !ChaosFx_Running(CHAOS_DRUNK_CAMERA) && !ChaosFx_Running(CHAOS_BINOCULARS))
        return;

    sScr.baseFovy = view->fovy;
    sScr.baseEye = view->eye;
    sScr.baseAt = view->at;
    sScr.baseUp = view->up;

    if (camera)
        Chaos_ViewCamera(play, view);

    if (ChaosFx_Running(CHAOS_FISHEYE))
        view->fovy = view->fovy * 1.9f;
    else if (ChaosFx_Running(CHAOS_TUNNEL_VISION))
        view->fovy = view->fovy * 0.45f;
    else if (ChaosFx_Running(CHAOS_WOBBLE_VISION))
        view->fovy = view->fovy * (1.f + Math_SinS((s16)(gChaosState.ticks * 0x300)) * 0.35f);
    else if (ChaosFx_Running(CHAOS_BINOCULARS))
        view->fovy = view->fovy * 0.3f;
    if (ChaosFx_Running(CHAOS_DRUNK_CAMERA))
        view->fovy += Math_SinS((s16)(gChaosState.ticks * 0x500)) * 6.f;
    if (view->fovy > 150.f)
        view->fovy = 150.f;
    if (view->fovy < 10.f)
        view->fovy = 10.f;

    if (roll)
        Chaos_ViewRoll(view, roll);

    sScr.setFovy = view->fovy;
    sScr.setEye = view->eye;
    sScr.setAt = view->at;
    sScr.setUp = view->up;
    sScr.viewSet = 1;
}

/*
 * Drawn over the picture
 */
static void Chaos_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u8 r, u8 g, u8 b, u8 a)
{
    if (x1 <= x0 || y1 <= y0 || !a)
        return;
    gDPPipeSync((*dl)++);
    gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor((*dl)++, 0, 0, r, g, b, a);
    gDPFillRectangle((*dl)++, x0, y0, x1, y1);
}

/* The crash screen's own small square letters */
static void Chaos_PixelText(Gfx** dl, int x, int y, const char* str, u32 color)
{
    FontCustom_Setup(dl);
    gDPSetTextureFilter((*dl)++, G_TF_POINT);
    gDPSetPrimColor((*dl)++, 0, 0, color >> 16, (color >> 8) & 0xff, color & 0xff, 255);
    FontCustom_DrawStr(dl, x, y, str);
}

/* The game's letters, centered: rgba, size in pixels, ART_* style */
static void Chaos_TextCentered(Gfx** dl, f32 y, const char* str, u32 rgba, f32 size, int style)
{
    Art_Text(dl, (SCREEN_W - Art_TextWidth(str, size)) * 0.5f, y, str, rgba, size, style);
}

/* The look of the game's crash screen */
static void Chaos_DrawCrash(Gfx** dl)
{
    static const char* const kLines[] = {
        "THREAD:4  (Graph)",
        "PC:8009C4D4H   SR:2000FF03H   VA:00000014H",
        "CAUSE:TLB EXCEPTION ON LOAD",
        "AT:80160000H   V0:00000000H   V1:801F2A40H",
        "A0:801C84A0H   A1:80212020H   A2:00000003H",
        "A3:00000001H   T0:00000000H   T1:8015B9F0H",
        "T2:00000020H   T3:801DAA00H   T4:00000000H",
        "S0:80212020H   S1:801C84A0H   S2:801DAA00H",
        "S3:00000001H   S4:801F2A40H   S5:00000000H",
        "GP:00000000H   SP:801D9F28H   RA:8009C4C8H",
        "FPCSR:00000000H",
        "F00:+0.000E+00 F02:+5.000E-01 F04:+1.000E+00",
    };

    Pack_FullScreen(NULL);
    Draw_Init2D(dl);
    Chaos_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 255);
    for (int i = 0; i < ARRAY_COUNT(kLines); ++i)
        Chaos_PixelText(dl, 12, 24 + i * 15, kLines[i], 0xffffff);
}

static void Chaos_DrawGameOver(Gfx** dl, ChaosSlot* slot)
{
    int t;
    int total;
    u8 a;

    total = slot->total ? slot->total : 1;
    t = (int)slot->age * 100 / total;
    if (t >= 20 && t < 95)
        Pack_FullScreen(NULL);
    Draw_Init2D(dl);
    if (t < 45)
        a = (u8)(t * 230 / 45);
    else if (t < 90)
        a = 230;
    else
        a = (u8)((100 - t) * 230 / 10);
    /* Red like embers in the middle, black at the edges, smoke drifting over it */
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x10000200 | a);
    Art_Flow(dl, ART_CELLS, 0, 0, SCREEN_W, SCREEN_H, slot->age * 0.12f, slot->age * 0.3f, 0.13f, 0xa0141000 | (u32)(a / 3));
    Art_Flow(dl, ART_LIQUID, 0, 0, SCREEN_W, SCREEN_H, slot->age * -0.1f, slot->age * 0.17f, 0.17f, 0x70080800 | (u32)(a / 3));
    Art_Vignette(dl, 0.75f, (u32)a);
    if (t >= 25 && t < 70)
    {
        /* Big letters settling in from bigger, fading in */
        f32 k = (t < 33) ? (33 - t) / 8.f : 0.f;
        u32 fade = (t < 33) ? (u32)(255 - k * 200) : 255;

        Art_Glow(dl, SCREEN_W / 2, 119, 96, 0xff301000 | (fade / 4));
        Art_Glow(dl, SCREEN_W / 2, 119, 60, 0xff301000 | (fade / 5));
        /* A line of light above and below, fading out at its ends */
        for (int i = -1; i <= 1; i += 2)
            Art_Oval(dl, SCREEN_W / 2, 119 + i * 24, 92, 0.9f, 0xff806000 | (fade * 3 / 4));
        Chaos_TextCentered(dl, 104 - k * 10, "GAME OVER", 0xff3a2a00 | fade, 30.f + k * 14.f, ART_TITLE);
    }
    else if (t >= 70 && t < 92)
    {
        f32 bounce = (t < 76) ? (76 - t) * 2.5f : 0.f;

        Art_Glow(dl, SCREEN_W / 2, 118, 100, 0xffe04060);
        Chaos_TextCentered(dl, 106 - bounce, "Just kidding!", 0xffe040ff, 24.f, ART_TITLE);
        if (!sScr.gameOverChime)
        {
            PlaySound(SFX_CHIME);
            sScr.gameOverChime = 1;
        }
    }
}

/* Static: noise all over, a brighter band rolling down, and torn lines */
static void Chaos_DrawStatic(Gfx** dl)
{
    u32 r;
    f32 band;
    f32 y;

    Draw_Init2D(dl);
    gDPPipeSync((*dl)++);
    gDPSetTextureFilter((*dl)++, G_TF_POINT);
    gDPSetCombineLERP((*dl)++, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE);
    gDPLoadTextureBlock((*dl)++, sScr.noise, G_IM_FMT_I, G_IM_SIZ_8b, NOISE_SIZE, NOISE_SIZE, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    r = Rand_Next();
    gDPSetPrimColor((*dl)++, 0, 0, 230, 235, 245, 72);
    gSPTextureRectangle((*dl)++, 0, 0, SCREEN_W << 2, SCREEN_H << 2, G_TX_RENDERTILE, (r & 31) << 5, ((r >> 8) & 31) << 5, 1 << 9, 1 << 9);
    band = (f32)((gChaosState.ticks * 3) % (SCREEN_H + 80)) - 40.f;
    /* The noise is thicker in the band */
    y = band < 0.f ? 0.f : band;
    if (band + 34.f > y && y < SCREEN_H)
    {
        int y1 = (band + 34.f > SCREEN_H) ? SCREEN_H : (int)(band + 34.f);

        gDPPipeSync((*dl)++);
        gDPSetPrimColor((*dl)++, 0, 0, 255, 255, 255, 90);
        gSPTextureRectangle((*dl)++, 0, (int)y << 2, SCREEN_W << 2, y1 << 2, G_TX_RENDERTILE, ((r >> 16) & 31) << 5, ((r >> 21) & 31) << 5, 1 << 8, 1 << 9);
    }
    Pack_Color(dl, 0xffffffff);
    Art_Gradient(dl, 0, band - 6, SCREEN_W, band + 14, 0xffffff00, 0xffffff48);
    Art_Gradient(dl, 0, band + 14, SCREEN_W, band + 40, 0xffffff48, 0xffffff00);
    for (int i = 0; i < 3; ++i)
    {
        r = Rand_Next();
        y = r % SCREEN_H;
        Art_Fill(dl, 0, y, SCREEN_W, y + 1 + ((r >> 12) & 1), (r & 0x10000) ? 0xffffff50 : 0x00000070);
    }
}

/* Binoculars: black around two round lenses side by side that run into each
 * other, as in a film: each half of the screen is drawn for its own lens */
static void Chaos_DrawBinoculars(Gfx** dl)
{
    const int cy = SCREEN_H / 2;
    const int r = 98;
    int cx;
    int x;

    for (int i = 0; i < 2; ++i)
    {
        cx = i ? 210 : 110;
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, i ? SCREEN_W / 2 : 0, 0, i ? SCREEN_W : SCREEN_W / 2, SCREEN_H);
        /* Darker toward its rim, a colored edge as glass has, a shine */
        Art_Ring(dl, cx, cy, r + 2, 20, 0x00000038);
        Art_Ring(dl, cx, cy, r + 2, 13, 0x00000050);
        Art_Ring(dl, cx, cy, r + 2, 7, 0x000000a0);
        Art_Ring(dl, cx, cy, r - 5, 2, i ? 0x70a0ff30 : 0xffb06030);
        Art_Glow(dl, cx - 46, cy - 52, 34, 0xd0e8ff30);
        Art_Spot(dl, cx, cy, r, r, 0x000000ff);
    }
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* The scale etched into the glass */
    Art_Fill(dl, SCREEN_W / 2 - 60, cy, SCREEN_W / 2 + 60, cy + 1, 0x10181090);
    for (int i = -6; i <= 6; ++i)
    {
        x = SCREEN_W / 2 + i * 10;
        Art_Fill(dl, x, cy - ((i & 1) ? 3 : 6), x + 1, cy + ((i & 1) ? 3 : 6), 0x10181090);
    }
}

/* Roll Credits */
static const char* const kCredits[] = {
    "THE LEGEND OF CHAOS",
    "",
    "Directed by",
    "The Timer Bar",
    "",
    "Hero",
    "You, probably",
    "",
    "Damage Calculations",
    "Double Damage",
    "",
    "Camera Work",
    "A Very Drunk Lakitu",
    "",
    "Moral Support",
#if defined(GAME_OOT)
    "Navi (Hey! Listen!)",
#else
    "Tatl (reluctantly)",
#endif
    "",
    "Stunt Cuccos",
    "Every Cucco Ever",
    "",
    "Catering",
    "Deku Nuts and Fish",
    "",
    "Quality Assurance",
    "Nobody",
    "",
    "Special Thanks",
    "Everyone who kept playing",
    "",
    "THE END?",
};

static void Chaos_DrawCredits(Gfx** dl, ChaosSlot* slot)
{
    const char* line;
    int y;
    int top;

    top = SCREEN_H - (int)slot->age * 2 / 3;
    for (int i = 0; i < ARRAY_COUNT(kCredits); ++i)
    {
        line = kCredits[i];
        y = top + i * 16;
        if (!line[0] || y < 8 || y > SCREEN_H - 20)
            continue;
        if (i == 0 || i + 1 == ARRAY_COUNT(kCredits))
            Chaos_TextCentered(dl, y - 4, line, 0xffd850ff, 18.f, ART_TITLE);
        else if (!kCredits[i - 1][0] && i + 1 < ARRAY_COUNT(kCredits) && kCredits[i + 1][0])
            Chaos_TextCentered(dl, y, line, 0xa0c8ffff, 11.f, ART_SHADOW);
        else
            Chaos_TextCentered(dl, y, line, 0xffffffff, 14.f, ART_OUTLINE);
    }
}

/*
 * Shattered Screen: it is hit again and again. Each hit breaks the glass
 * into shards, each catching the light its own way, between jagged cracks
 * with a bright and a dark edge; toward the end it all turns milky.
 */
static u32 Chaos_CrackRand(u32* seed, u32 n)
{
    *seed = *seed * 1103515245u + 12345u;
    return (*seed >> 16) % n;
}

/* How far the cracks of a hit have come by now, 0 to 1 */
static f32 Chaos_CrackReach(int age)
{
    f32 k;

    if (age < 0)
        return 0.f;
    k = (f32)(age + 2) / (FPS / 4);
    if (k >= 1.f)
        return 1.f;
    return 1.f - (1.f - k) * (1.f - k);
}

static void Chaos_DrawHit(PlayState* play, Gfx** dl, u32 seed, int age)
{
    static const s16 kReach[CRACK_RINGS] = { 3, 22, 54, 104, 190 };
    f32 px[CRACK_LINES + 1][CRACK_RINGS];
    f32 py[CRACK_LINES + 1][CRACK_RINGS];
    Vtx* v;
    Vtx* p;
    Gfx* g;
    f32 cx;
    f32 cy;
    f32 k;
    f32 r;
    f32 dx;
    f32 dy;
    f32 len;
    f32 w;
    s16 angle;
    u32 light;

    k = Chaos_CrackReach(age);
    cx = 50 + Chaos_CrackRand(&seed, SCREEN_W - 100);
    cy = 45 + Chaos_CrackRand(&seed, SCREEN_H - 90);
    for (int i = 0; i < CRACK_LINES; ++i)
    {
        angle = (s16)(i * (0x10000 / CRACK_LINES) + Chaos_CrackRand(&seed, 0x1400));
        for (int j = 0; j < CRACK_RINGS; ++j)
        {
            angle += (s16)(Chaos_CrackRand(&seed, 0x900) - 0x480);
            r = kReach[j] * (0.75f + 0.5f * Chaos_CrackRand(&seed, 256) / 256.f) * k;
            px[i][j] = (cx + Math_SinS(angle) * r) * MESH_SCREEN;
            py[i][j] = (cy + Math_CosS(angle) * r) * MESH_SCREEN;
        }
    }
    for (int j = 0; j < CRACK_RINGS; ++j)
    {
        px[CRACK_LINES][j] = px[0][j];
        py[CRACK_LINES][j] = py[0][j];
    }

    g = *dl;
    /* The shards: each a corner that shines and corners that don't */
    for (int i = 0; i < CRACK_LINES; ++i)
    {
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * 4 * (CRACK_RINGS - 1));
        p = v;
        gSPVertex(g++, v, 4 * (CRACK_RINGS - 1), 0);
        for (int j = 0; j < CRACK_RINGS - 1; ++j)
        {
            light = Chaos_CrackRand(&seed, 4) ? 0xe0f0ff : 0x102038;
            w = 12.f + Chaos_CrackRand(&seed, 74) * (1.f - j * 0.15f);
            Mesh_Vtx(p++, px[i][j], py[i][j], 0.f, light, w);
            Mesh_Vtx(p++, px[i][j + 1], py[i][j + 1], 0.f, light, w * 0.25f);
            Mesh_Vtx(p++, px[i + 1][j + 1], py[i + 1][j + 1], 0.f, light, w * 0.1f);
            Mesh_Vtx(p++, px[i + 1][j], py[i + 1][j], 0.f, light, w * 0.6f);
            gSP2Triangles(g++, j * 4, j * 4 + 1, j * 4 + 2, 0, j * 4, j * 4 + 2, j * 4 + 3, 0);
        }
    }
    /* The cracks out from the spot, thinner as they go: dark, bright, gone */
    for (int i = 0; i < CRACK_LINES; ++i)
    {
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * CRACK_RINGS * 3);
        p = v;
        for (int j = 0; j < CRACK_RINGS; ++j)
        {
            dx = px[i][j] - cx * MESH_SCREEN;
            dy = py[i][j] - cy * MESH_SCREEN;
            len = sqrtf(dx * dx + dy * dy) + 0.1f;
            w = (1.7f - j * 0.3f) * MESH_SCREEN;
            dx = -dy / len * w;
            dy = (px[i][j] - cx * MESH_SCREEN) / len * w;
            Mesh_Vtx(p++, px[i][j] - dx, py[i][j] - dy, 0.f, 0x081020, 170 - j * 25);
            Mesh_Vtx(p++, px[i][j], py[i][j], 0.f, 0xf4faff, 255 - j * 30);
            Mesh_Vtx(p++, px[i][j] + dx, py[i][j] + dy, 0.f, 0xa0c0e0, 0.f);
        }
        g = Mesh_Quads(g, v, CRACK_RINGS, 3);
    }
    /* And from crack to crack, not all of them */
    for (int j = 1; j < CRACK_RINGS - 1; ++j)
    {
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * CRACK_LINES * 4);
        p = v;
        gSPVertex(g++, v, CRACK_LINES * 4, 0);
        for (int i = 0; i < CRACK_LINES; ++i)
        {
            w = Chaos_CrackRand(&seed, 5) ? 220.f - j * 35.f : 0.f;
            /* Outward from the spot, a pixel */
            dx = px[i][j] - cx * MESH_SCREEN;
            dy = py[i][j] - cy * MESH_SCREEN;
            len = 1.2f * MESH_SCREEN / (sqrtf(dx * dx + dy * dy) + 0.1f);
            Mesh_Vtx(p++, px[i][j], py[i][j], 0.f, 0xf4faff, w);
            Mesh_Vtx(p++, px[i][j] + dx * len, py[i][j] + dy * len, 0.f, 0x304050, w * 0.5f);
            dx = px[i + 1][j] - cx * MESH_SCREEN;
            dy = py[i + 1][j] - cy * MESH_SCREEN;
            len = 1.2f * MESH_SCREEN / (sqrtf(dx * dx + dy * dy) + 0.1f);
            Mesh_Vtx(p++, px[i + 1][j] + dx * len, py[i + 1][j] + dy * len, 0.f, 0x304050, w * 0.5f);
            Mesh_Vtx(p++, px[i + 1][j], py[i + 1][j], 0.f, 0xf4faff, w);
            if (w > 0.f)
            {
                gSP2Triangles(g++, i * 4, i * 4 + 1, i * 4 + 2, 0, i * 4, i * 4 + 2, i * 4 + 3, 0);
            }
        }
    }
    *dl = g;
}

static void Chaos_DrawCracks(PlayState* play, Gfx** dl, ChaosSlot* slot)
{
    static const u8 kWhen[CRACK_SPOTS] = { 0, 22, 45 };    /* Percent of its time */
    int progress;
    int total;
    int age;
    u32 milk;

    total = slot->total ? slot->total : 1;
    progress = (int)slot->age * 1000 / total;
    if (progress > 1000)
        progress = 1000;

    /* The milky glass: from 40% of the time to nearly opaque at the end */
    if (progress > 400)
    {
        milk = (u32)((progress - 400) * 225 / 600);
        Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, 0xd0d8e400 | milk, 0xa8b0c000 | milk);
    }
    Mesh_Screen(play, dl);
    for (int i = 0; i < CRACK_SPOTS; ++i)
    {
        age = slot->age - kWhen[i] * total / 100;
        if (age < 0)
            break;
        Chaos_DrawHit(play, dl, sScr.crackSeed + i * 0x51ed, age);
        /* A thud and a flash of light where it hits */
        if (i > 0 && age == 0 && gChaosState.ctrl)
            PlaySound(SFX_GLASS);
    }
    Mesh_ScreenEnd(dl);
}

/* Fake Teleport: beams of light rise around him as when he warps, all white, and he is still there */
static void Chaos_DrawWarp(Gfx** dl, ChaosSlot* slot)
{
    int t;
    f32 x;
    f32 h;
    f32 w;
    u32 a;

    t = slot->total ? (int)slot->age * 100 / slot->total : 100;
    if (t < 40)
    {
        for (int i = 0; i < 14; ++i)
        {
            u32 r = (u32)i * 2654435761u;

            x = 160.f + ((i & 1) ? 1.f : -1.f) * (4.f + (r >> 25)) * (1.f - i * 0.02f);
            w = 3.f + ((r >> 12) & 7);
            h = (t * 9.f - i * 9.f);
            if (h <= 0.f)
                continue;
            if (h > SCREEN_H)
                h = SCREEN_H;
            Art_Gradient(dl, x - w, SCREEN_H - h, x + w, SCREEN_H, 0x80b0ff00, 0xc0e0ffb0);
            Art_Gradient(dl, x - w * 0.3f, SCREEN_H - h, x + w * 0.3f, SCREEN_H, 0xffffff00, 0xffffffc0);
            Art_Icon(dl, ART_SPARK, x, SCREEN_H - h, 5 + (r >> 30), 0xe0f0ffe0);
        }
    }
    /* White in, held, then out */
    if (t < 30)
        a = t * t * 255 / 900;
    else if (t < 55)
        a = 255;
    else
        a = (t < 100) ? (100 - t) * 255 / 45 : 0;
    Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, 0xf0f8ff00 | a, 0xffffff00 | a);
}

/* Blink: two eyelids meet, with a soft edge; shut: 0 to 1 */
static void Chaos_DrawLids(PlayState* play, Gfx** dl, f32 shut)
{
    Vtx* v;
    Vtx* p;
    f32 x;
    f32 bow;
    f32 y;
    f32 side;

    Mesh_Screen(play, dl);
    for (int lid = 0; lid < 2; ++lid)
    {
        v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, sizeof(Vtx) * 10 * 3);
        p = v;
        for (int i = 0; i < 10; ++i)
        {
            x = -4.f + i * (SCREEN_W + 8.f) / 9.f;
            bow = (x - 160.f) / 160.f;
            bow = bow * bow * 60.f;
            /* The upper lid does most of the way */
            y = lid ? SCREEN_H + 70.f - bow * (1.f - shut) - shut * 130.f : -80.f + bow * (1.f - shut) + shut * 260.f;
            side = lid ? 1.f : -1.f;
            Mesh_Vtx(p++, x * MESH_SCREEN, (lid ? SCREEN_H + 90.f : -100.f) * MESH_SCREEN, 0.f, 0x000000, 255.f);
            Mesh_Vtx(p++, x * MESH_SCREEN, (y + side * 12.f) * MESH_SCREEN, 0.f, 0x0c0404, 255.f);
            Mesh_Vtx(p++, x * MESH_SCREEN, (y - side * 14.f) * MESH_SCREEN, 0.f, 0x180808, 0.f);
        }
        *dl = Mesh_Quads(*dl, v, 10, 3);
    }
    Mesh_ScreenEnd(dl);
}


/* Under the HUD and the chaos bar (Chaos_DrawHud) */
static void BasicScreen_DrawUnder(PlayState* play, Gfx** dl)
{
    ChaosSlot* slot;

    if (ChaosFx_Running(CHAOS_NO_HUD))
        Pack_HideHud(play);
    if (ChaosFx_Running(CHAOS_NO_MINIMAP))
        play->interfaceCtx.minimapAlpha = 0;

    if (ChaosFx_Running(CHAOS_LETTERBOX))
    {
        Draw_Init2D(dl);
        Chaos_Rect(dl, 0, 0, SCREEN_W, 36, 0, 0, 0, 255);
        Chaos_Rect(dl, 0, SCREEN_H - 36, SCREEN_W, SCREEN_H, 0, 0, 0, 255);
    }
    if (ChaosFx_Running(CHAOS_PORTRAIT_MODE))
    {
        Draw_Init2D(dl);
        Chaos_Rect(dl, 0, 0, 100, SCREEN_H, 0, 0, 0, 255);
        Chaos_Rect(dl, SCREEN_W - 100, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 255);
    }
    if (ChaosFx_Running(CHAOS_BINOCULARS))
        Chaos_DrawBinoculars(dl);
    if (ChaosFx_Running(CHAOS_TV_STATIC))
        Chaos_DrawStatic(dl);
    /* Low Health Alarm: the edges flash red with each beep */
    if (ChaosFx_Running(CHAOS_LOW_HEALTH_ALARM) && gChaosState.ctrl)
        Art_Vignette(dl, 0.15f, 0xd8101000 | (u32)(sScr.soundLeft[1] * 10));
    slot = ChaosFx_Slot(CHAOS_ROLL_CREDITS);
    if (slot)
        Chaos_DrawCredits(dl, slot);
}

/*
 * Heat Vision: enemies and Link glow orange (drawn tinted, the way the game
 * flashes an actor it hurts), for the picture only
 */
#define MAX_HEAT        32

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

static Lights1 sHeatLights = gdSPDefLights1(0xc0, 0x50, 0x00, 0xff, 0x90, 0x10, 0x28, 0x50, 0x28);

static struct
{
    Actor*          actor;
    ActorDrawFunc   draw;   /* Its own, called inside */
}
sHeat[MAX_HEAT];
static u8 sHeatCount;

static void Chaos_HeatDraw(Actor* actor, PlayState* play)
{
    for (int i = 0; i < sHeatCount; ++i)
    {
        if (sHeat[i].actor == actor)
        {
            K3_Tint(play, 255, 110, 0, 1300, &sHeatLights);
            sHeat[i].draw(actor, play);
            K3_TintEnd(play);
            return;
        }
    }
}

static void Chaos_Heat(Actor* a)
{
    if (!a->draw || a->draw == (void*)Chaos_HeatDraw || sHeatCount >= MAX_HEAT)
        return;
    sHeat[sHeatCount].actor = a;
    sHeat[sHeatCount].draw = (ActorDrawFunc)a->draw;
    sHeatCount++;
    a->draw = (void*)Chaos_HeatDraw;
}

/* For the picture only, put back by BasicScreen_PostDraw */
static void BasicScreen_PreDraw(PlayState* play)
{
    Player* link;

    /* The whole picture in one color */
    if (ChaosFx_Running(CHAOS_NIGHT_VISION))
        Pack_Mono(0x5aff5aff, 0x70);
    else if (ChaosFx_Running(CHAOS_SEPIA))
        Pack_Mono(0xffcd8cff, 0x30);
    else if (ChaosFx_Running(CHAOS_BLACK_AND_WHITE))
        Pack_Mono(0xffffffff, 0x30);

    sHeatCount = 0;
    link = GET_PLAYER(play);
    if (!ChaosFx_Running(CHAOS_HEAT_VISION) || !link)
        return;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (a->update)
            Chaos_Heat(a);
    }
    Chaos_Heat(&link->actor);
}

/* Over everything, HUD and text boxes included */
static void BasicScreen_PostDraw(PlayState* play)
{
    ChaosSlot* slot;
    Gfx* polyOpa;
    Gfx* dl;
    int t;

    for (int i = 0; i < sHeatCount; ++i)
        sHeat[i].actor->draw = sHeat[i].draw;
    sHeatCount = 0;

    if (play->pauseCtx.state)
        return;

    if (!ChaosFx_Running(CHAOS_FLASHBANG) && !ChaosFx_Running(CHAOS_BLINK)
        && !ChaosFx_Running(CHAOS_FAKE_CRASH) && !ChaosFx_Running(CHAOS_FAKE_GAME_OVER)
        && !ChaosFx_Running(CHAOS_SHATTERED_SCREEN) && !ChaosFx_Running(CHAOS_FAKE_TELEPORT))
        return;

    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    /* The last to draw: not without room (Custom_Chaos/room.c) */
    if ((u8*)__gfx->polyOpa.end - (u8*)polyOpa < SCREEN_ROOM)
        return;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    PackLib_HudSetup(play, &dl);

    slot = ChaosFx_Slot(CHAOS_BLINK);
    if (slot)
    {
        /* Shut for half a second, every 3 seconds */
        t = slot->age % (3 * FPS);
        if (t < 13)
            Chaos_DrawLids(play, &dl, (t < 3) ? (t + 1) / 4.f : (t < 10) ? 1.f : (13 - t) / 4.f);
    }

    slot = ChaosFx_Slot(CHAOS_SHATTERED_SCREEN);
    if (slot)
        Chaos_DrawCracks(play, &dl, slot);

    slot = ChaosFx_Slot(CHAOS_FAKE_TELEPORT);
    if (slot)
        Chaos_DrawWarp(&dl, slot);

    slot = ChaosFx_Slot(CHAOS_FLASHBANG);
    if (slot)
    {
        /* White for the first quarter, then it fades */
        t = slot->total ? (int)slot->left * 255 * 4 / (slot->total * 3) : 0;
        Chaos_Rect(&dl, 0, 0, SCREEN_W, SCREEN_H, 255, 255, 255, (t > 255) ? 255 : (u8)t);
    }

    slot = ChaosFx_Slot(CHAOS_FAKE_GAME_OVER);
    if (slot)
        Chaos_DrawGameOver(&dl, slot);
    if (ChaosFx_Running(CHAOS_FAKE_CRASH))
        Chaos_DrawCrash(&dl);

    PackLib_HudEnd(&dl);
    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
}

/*
 * Fireworks: a burst of colored sparkles in the air around Link, one or two
 * a second, with the pop of a Light Arrow
 */
#define SFX_FIREWORK    0x183c          /* NA_SE_IT_EXPLOSION_LIGHT */
#define FIREWORK_SPARKS 14

static void Chaos_Fireworks(PlayState* play, Player* link)
{
    Vec3f accel = { 0.f, -0.15f, 0.f };
    Color_RGBA8 prim;
    Color_RGBA8 env;
    Vec3f pos;
    Vec3f vel;
    CollisionPoly* poly;
    s32 bgId;
    u32 color;
    s16 angle;
    f32 dist;
    f32 lift;
    f32 ceiling;

    if (sScr.fireworkLeft)
    {
        sScr.fireworkLeft--;
        return;
    }
    sScr.fireworkLeft = FPS / 2 + ChaosFx_Rand(FPS / 2);

    /* In the air around him, under the ceiling indoors */
    angle = (s16)Rand_Next();
    dist = ChaosFx_RandF(40.f, 180.f);
    pos = link->actor.world.pos;
    lift = ChaosFx_RandF(110.f, 220.f);
    if (BgCheck_EntityCheckCeiling(&play->colCtx, &ceiling, &pos, lift + 40.f, &poly, &bgId, &link->actor))
        lift = (ceiling - pos.y - 40.f < 50.f) ? 50.f : ceiling - pos.y - 40.f;
    pos.x += dist * Math_SinS(angle);
    pos.y += lift;
    pos.z += dist * Math_CosS(angle);
    color = kPackColors[ChaosFx_Rand(7)];
    prim.r = color >> 24;
    prim.g = (color >> 16) & 0xff;
    prim.b = (color >> 8) & 0xff;
    prim.a = 255;
    env.r = prim.r / 2;
    env.g = prim.g / 2;
    env.b = prim.b / 2;
    env.a = 255;
    for (int i = 0; i < FIREWORK_SPARKS; ++i)
    {
        angle = (s16)(i * (0x10000 / FIREWORK_SPARKS));
        vel.x = 6.f * Math_SinS(angle);
        vel.y = ChaosFx_RandF(-4.f, 4.f);
        vel.z = 6.f * Math_CosS(angle);
        EffectSsKiraKira_SpawnDispersed(play, &pos, &vel, &accel, &prim, &env, 3000, 20);
    }
    PlaySound(SFX_FIREWORK);
}

/*
 * The hooks
 */
static int BasicScreen_CanPick(PlayState* play, int effect)
{
    return 1;
}

static void BasicScreen_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_FLASHBANG:
        PlaySound(SFX_DEKU_NUT);
        break;
    case CHAOS_FAKE_GAME_OVER:
        sScr.gameOverChime = 0;
        break;
    case CHAOS_MOON_TREMORS:
        sScr.tremorLeft = FPS;
        sScr.tremorShake = 0;
        break;
    case CHAOS_LAGGY_CAMERA:
        sScr.lagFilled = 0;
        break;
    case CHAOS_LOCK_CAMERA:
        sScr.lockSet = 0;
        break;
    case CHAOS_STORMY_WEATHER:
    case CHAOS_DOOMSDAY:
        sScr.strikeLeft = 2 * FPS;
        sScr.bombLeft = FPS;
        break;
    case CHAOS_SHATTERED_SCREEN:
        sScr.crackSeed = Rand_Next();
        PlaySound(SFX_GLASS);
        break;
    case CHAOS_TV_STATIC:
        for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; ++i)
            sScr.noise[i] = (u8)(Rand_Next() >> 13);
        osWritebackDCache(sScr.noise, sizeof(sScr.noise));
        break;
    }
}

static void BasicScreen_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_DISCO:
    case CHAOS_LIGHTS_OUT:
    case CHAOS_FOG:
    case CHAOS_BLOOD_MOON:
    case CHAOS_STORMY_WEATHER:
    case CHAOS_SNOW:
    case CHAOS_HEAT_VISION:
    case CHAOS_LOW_RENDER:
    case CHAOS_FULLBRIGHT:
    case CHAOS_DOOMSDAY:
        /* Another light effect may still run: it writes them again */
        Chaos_EnvRestore(play);
        break;
    case CHAOS_CAMERA_SHAKE:
    case CHAOS_EARTHQUAKE:
    case CHAOS_MOON_TREMORS:
        Chaos_QuakeStop();
        break;
    }
    switch (effect)
    {
    case CHAOS_STORMY_WEATHER:
    case CHAOS_DOOMSDAY:
        Chaos_Rain(play, 0);
        if (effect == CHAOS_DOOMSDAY)
            Chaos_QuakeStop();
        break;
    case CHAOS_NO_SKY:
        if (sScr.skySet)
            play->envCtx.skyboxDisabled = sScr.skyBase;
        sScr.skySet = 0;
        break;
    }
    /* The view is put back by BasicScreen_View once nothing changes it */
}

static int BasicScreen_Fire(PlayState* play, Player* link, int effect)
{
    return -1;
}

static void BasicScreen_NewScene(void)
{
    sScr.envSaved = 0;
    sScr.viewSet = 0;
    sScr.quakeOn = 0;
    sScr.lagFilled = 0;
    sScr.lockSet = 0;
    sScr.skySet = 0;
    sScr.rainOn = 0;
    sScr.stumbleLeft = 0;
}

/* Still putting something back: the view (once nothing changes it), a
 * quake, the rain, the scene's lights */
static int BasicScreen_Busy(void)
{
    return sScr.viewSet || sScr.quakeOn || sScr.rainOn || sScr.envSaved;
}

/* Earthquake: Link stumbles, now and then */
static void Chaos_Stumble(PlayState* play, Player* link)
{
    if (!(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & P1_NOT_FREE) || Player_InCsMode(play))
        return;
    if (sScr.stumbleLeft)
    {
        sScr.stumbleLeft--;
        Pack_Push(4.f * Math_SinS(sScr.stumbleYaw), 4.f * Math_CosS(sScr.stumbleYaw));
    }
    else if (!ChaosFx_Rand(2 * FPS))
    {
        sScr.stumbleYaw = (s16)Rand_Next();
        sScr.stumbleLeft = FPS / 2;
    }
}

static void BasicScreen_Update(PlayState* play, Player* link)
{
    if (ChaosFx_Running(CHAOS_DISCO) || ChaosFx_Running(CHAOS_LIGHTS_OUT) || ChaosFx_Running(CHAOS_FOG) || ChaosFx_Running(CHAOS_BLOOD_MOON)
        || ChaosFx_Running(CHAOS_STORMY_WEATHER) || ChaosFx_Running(CHAOS_DOOMSDAY) || ChaosFx_Running(CHAOS_SNOW)
        || ChaosFx_Running(CHAOS_HEAT_VISION) || ChaosFx_Running(CHAOS_LOW_RENDER) || ChaosFx_Running(CHAOS_FULLBRIGHT))
        Chaos_EnvApply(play);

    if (ChaosFx_Running(CHAOS_NO_SKY))
    {
        if (!sScr.skySet)
        {
            sScr.skyBase = play->envCtx.skyboxDisabled;
            sScr.skySet = 1;
        }
        play->envCtx.skyboxDisabled = 1;
    }

    if (!gChaosState.ctrl)
        return;

    /* Fake Crash, Fake Game Over and Fake Teleport: the game seems to be gone */
    if (ChaosFx_Running(CHAOS_FAKE_CRASH) || ChaosFx_Running(CHAOS_FAKE_GAME_OVER) || ChaosFx_Running(CHAOS_FAKE_TELEPORT))
    {
        Input* input = &play->state.input[0];

        bzero(&input->cur, sizeof(input->cur));
        bzero(&input->press, sizeof(input->press));
        bzero(&input->rel, sizeof(input->rel));
    }
    if (ChaosFx_Running(CHAOS_FAKE_TELEPORT))
        PlaySound(SFX_WARP);

    if (ChaosFx_Running(CHAOS_STORMY_WEATHER))
        Chaos_Storm(play, link, 0);
    else if (ChaosFx_Running(CHAOS_DOOMSDAY))
        Chaos_Storm(play, link, 1);

    if (ChaosFx_Running(CHAOS_FIREWORKS))
        Chaos_Fireworks(play, link);

    if (ChaosFx_Running(CHAOS_SNOW))
        Pack_SignAir(AIR_SNOW, SNOW_FLAKES, 0.5f, -2.6f, 0.3f, 0xffffffff);
    if (ChaosFx_Running(CHAOS_HEY_LISTEN))
        Chaos_Sounds(link, CHAOS_HEY_LISTEN);
    if (ChaosFx_Running(CHAOS_LOW_HEALTH_ALARM))
        Chaos_Sounds(link, CHAOS_LOW_HEALTH_ALARM);

    if (ChaosFx_Running(CHAOS_CAMERA_SHAKE))
        Chaos_QuakeKeep(play, 3, 2, 25000);
    else if (ChaosFx_Running(CHAOS_EARTHQUAKE))
    {
        Chaos_QuakeKeep(play, 9, 6, 20000);
        PlaySound(SFX_EARTHQUAKE);
        Chaos_Stumble(play, link);
    }
    else if (ChaosFx_Running(CHAOS_MOON_TREMORS))
    {
        /* Like the last hours: a strong shake now and then, and the moon's roar */
        if (sScr.tremorShake)
        {
            sScr.tremorShake--;
            PlaySound(SFX_EARTHQUAKE);
        }
        if (sScr.tremorLeft)
            sScr.tremorLeft--;
        else
        {
            Chaos_QuakeOnce(play, 12, TREMOR_TIME);
            sScr.tremorShake = TREMOR_TIME;
            if (sScr.tremorCount++ & 1)
                PlaySound(SFX_MOON_CRY);
            sScr.tremorLeft = 5 * FPS + ChaosFx_Rand(4 * FPS);
        }
    }
}

const ChaosPart kBasicScreen = {
    .canPick   = BasicScreen_CanPick,
    .start     = BasicScreen_Start,
    .fire      = BasicScreen_Fire,
    .busy      = BasicScreen_Busy,
    .end       = BasicScreen_End,
    .update    = BasicScreen_Update,
    .newScene  = BasicScreen_NewScene,
    .view      = BasicScreen_View,
    .preDraw   = BasicScreen_PreDraw,
    .postDraw  = BasicScreen_PostDraw,
    .drawUnder = BasicScreen_DrawUnder,
};
