/*
 * Fork: Chaos Mode, the picture and the sounds: lights, the camera, tints,
 * shakes, and what is drawn over the picture.
 *
 * The camera effects change the view after the game's camera wrote it into
 * play->view and before Play_Draw builds the frame from it (ChaosScreen_View).
 * What the game didn't write again by the next frame (it doesn't while
 * paused) is put back first, so nothing adds up.
 *
 * The tints are the game's own black and white filter (VisMono), which
 * Play_Draw lays over the world when its color isn't see-through: the color
 * is set just before the frame is drawn and taken away right after.
 */
#include "chaos_local.h"

#define SCREEN_W        320
#define SCREEN_H        240
#define LAG_CAMERA      FPS             /* Laggy Camera: a second late */
#define P1_FIRST_PERSON (1 << 20)

/* Vanilla: the color of the black and white filter, see-through when its alpha is 0 */
#if defined(GAME_OOT)
# define VIS_MONO_COLOR ((u8*)0x8011d160)   /* gVisMonoColor */
#else
# define VIS_MONO_COLOR ((u8*)0x801f6d30)   /* gPlayVisMonoColor */
#endif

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
    /* Sounds */
    u8          soundLeft[2];   /* Hey! Listen!, low health alarm */
    u8          soundWord;

    /* The light effects' copy of the scene's own adjustments */
    u8          envSaved;
    s16         envBase[10];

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
    u8          tremorCount;

    /* Over the picture */
    u8          flashLeft;
    u8          flashTotal;
    u8          monoSet;
    u8          mono[4];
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
#else
    env->ambient = play->envCtx.adjLightSettings.ambientColor;
    env->light1 = play->envCtx.adjLightSettings.light1Color;
    env->fog = play->envCtx.adjLightSettings.fogColor;
    env->fogNear = &play->envCtx.adjLightSettings.fogNear;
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
    sScr.envSaved = 0;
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
        /* The fog starts much closer and turns pale */
        for (int i = 0; i < 3; ++i)
            env.fog[i] += 90;
        *env.fogNear -= 400;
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
static void Chaos_Sounds(int effect)
{
    u8* left;

    left = &sScr.soundLeft[effect == CHAOS_HEY_LISTEN ? 0 : 1];
    if (*left)
    {
        (*left)--;
        return;
    }

    if (effect == CHAOS_HEY_LISTEN)
    {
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
    }
    else if (ChaosFx_Running(CHAOS_FAR_CAMERA))
    {
        view->eye.x = view->at.x + (view->eye.x - view->at.x) * 2.5f;
        view->eye.y = view->at.y + (view->eye.y - view->at.y) * 2.5f + 40.f;
        view->eye.z = view->at.z + (view->eye.z - view->at.z) * 2.5f;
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
    int t;

    if (ChaosFx_Running(CHAOS_UPSIDE_DOWN))
        return 0x8000;
    if (ChaosFx_Running(CHAOS_DRUNK_CAMERA))
        return (s16)(Math_SinS((s16)(gChaosState.ticks * 0x260)) * 0x1800);
    if (ChaosFx_Running(CHAOS_DUTCH_ANGLE))
        return 0x11c7;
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

void ChaosScreen_View(PlayState* play)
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

    camera = ChaosFx_Running(CHAOS_BIRDS_EYE) || ChaosFx_Running(CHAOS_FAR_CAMERA) || ChaosFx_Running(CHAOS_ORBIT_CAM) || ChaosFx_Running(CHAOS_LAGGY_CAMERA);
    roll = Chaos_RollAngle();
    if (!camera && !roll && !ChaosFx_Running(CHAOS_FISHEYE) && !ChaosFx_Running(CHAOS_TUNNEL_VISION) && !ChaosFx_Running(CHAOS_WOBBLE_VISION) && !ChaosFx_Running(CHAOS_DRUNK_CAMERA))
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

static void Chaos_Text(Gfx** dl, int x, int y, const char* str, u32 color)
{
    FontCustom_Setup(dl);
    gDPSetTextureFilter((*dl)++, G_TF_POINT);
    gDPSetPrimColor((*dl)++, 0, 0, color >> 16, (color >> 8) & 0xff, color & 0xff, 255);
    FontCustom_DrawStr(dl, x, y, str);
}

static void Chaos_TextCentered(Gfx** dl, int y, const char* str, u32 color)
{
    Chaos_Text(dl, (SCREEN_W - (int)strlen(str) * 7) / 2, y, str, color);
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

    Draw_Init2D(dl);
    Chaos_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 255);
    for (int i = 0; i < ARRAY_COUNT(kLines); ++i)
        Chaos_Text(dl, 12, 24 + i * 15, kLines[i], 0xffffff);
}

static void Chaos_DrawGameOver(Gfx** dl, ChaosSlot* slot)
{
    int t;
    int total;
    u8 a;

    total = slot->total ? slot->total : 1;
    t = (int)slot->age * 100 / total;
    Draw_Init2D(dl);
    if (t < 45)
        a = (u8)(t * 230 / 45);
    else if (t < 90)
        a = 230;
    else
        a = (u8)((100 - t) * 230 / 10);
    Chaos_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 40, 0, 0, a);
    if (t >= 25 && t < 70)
        Chaos_TextCentered(dl, 112, "GAME OVER", 0xffffff);
    else if (t >= 70 && t < 92)
    {
        Chaos_TextCentered(dl, 112, "Just kidding!", 0xffff50);
        if (!sScr.gameOverChime)
        {
            PlaySound(SFX_CHIME);
            sScr.gameOverChime = 1;
        }
    }
}

void ChaosScreen_Flash(u8 frames)
{
    sScr.flashLeft = sScr.flashTotal = frames;
}

/* Under the HUD and the chaos bar (Chaos_DrawHud) */
void ChaosScreen_PreDraw(PlayState* play, Gfx** dl)
{
    if (ChaosFx_Running(CHAOS_NO_HUD))
        Chaos_HideHud(play);

    /* The tint, for the frame about to be drawn */
    if (ChaosFx_Running(CHAOS_NIGHT_VISION) || ChaosFx_Running(CHAOS_SEPIA) || ChaosFx_Running(CHAOS_BLACK_AND_WHITE))
    {
        if (!sScr.monoSet)
            memcpy(sScr.mono, VIS_MONO_COLOR, 4);
        sScr.monoSet = 1;
        VIS_MONO_COLOR[3] = 255;
        if (ChaosFx_Running(CHAOS_NIGHT_VISION))
        {
            VIS_MONO_COLOR[0] = 90;
            VIS_MONO_COLOR[1] = 255;
            VIS_MONO_COLOR[2] = 90;
        }
        else if (ChaosFx_Running(CHAOS_SEPIA))
        {
            VIS_MONO_COLOR[0] = 255;
            VIS_MONO_COLOR[1] = 205;
            VIS_MONO_COLOR[2] = 140;
        }
        else
        {
            VIS_MONO_COLOR[0] = 255;
            VIS_MONO_COLOR[1] = 255;
            VIS_MONO_COLOR[2] = 255;
        }
    }

    if (ChaosFx_Running(CHAOS_LETTERBOX))
    {
        Draw_Init2D(dl);
        Chaos_Rect(dl, 0, 0, SCREEN_W, 36, 0, 0, 0, 255);
        Chaos_Rect(dl, 0, SCREEN_H - 36, SCREEN_W, SCREEN_H, 0, 0, 0, 255);
    }
}

/* Over everything, HUD and text boxes included */
void ChaosScreen_PostDraw(PlayState* play)
{
    ChaosSlot* slot;
    Gfx* polyOpa;
    Gfx* dl;
    int t;
    u8 a;

    if (sScr.monoSet)
    {
        memcpy(VIS_MONO_COLOR, sScr.mono, 4);
        sScr.monoSet = 0;
    }

    if (!sScr.flashLeft && !ChaosFx_Running(CHAOS_FLASHBANG) && !ChaosFx_Running(CHAOS_BLINK)
        && !ChaosFx_Running(CHAOS_FAKE_CRASH) && !ChaosFx_Running(CHAOS_FAKE_GAME_OVER))
        return;

    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    Draw_Init2D(&dl);

    slot = ChaosFx_Slot(CHAOS_BLINK);
    if (slot)
    {
        /* Shut for half a second, every 3 seconds */
        t = slot->age % (3 * FPS);
        a = (t < 2) ? 140 : (t < 10) ? 255 : (t < 12) ? 140 : 0;
        Chaos_Rect(&dl, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, a);
    }

    slot = ChaosFx_Slot(CHAOS_FLASHBANG);
    if (slot)
    {
        /* White for the first quarter, then it fades */
        t = slot->total ? (int)slot->left * 255 * 4 / (slot->total * 3) : 0;
        Chaos_Rect(&dl, 0, 0, SCREEN_W, SCREEN_H, 255, 255, 255, (t > 255) ? 255 : (u8)t);
    }

    if (sScr.flashLeft)
    {
        Chaos_Rect(&dl, 0, 0, SCREEN_W, SCREEN_H, 255, 255, 255, (u8)(sScr.flashLeft * 255 / (sScr.flashTotal ? sScr.flashTotal : 1)));
        if (gChaosState.ctrl)
            sScr.flashLeft--;
    }

    slot = ChaosFx_Slot(CHAOS_FAKE_GAME_OVER);
    if (slot)
        Chaos_DrawGameOver(&dl, slot);
    if (ChaosFx_Running(CHAOS_FAKE_CRASH))
        Chaos_DrawCrash(&dl);

    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
}

/*
 * The hooks
 */
int ChaosScreen_CanPick(PlayState* play, int effect)
{
    return 1;
}

void ChaosScreen_Start(PlayState* play, int effect)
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
        break;
    case CHAOS_LAGGY_CAMERA:
        sScr.lagFilled = 0;
        break;
    }
}

void ChaosScreen_End(PlayState* play, int effect)
{
    switch (kChaosEffects[effect].group)
    {
    case G_LIGHT:
        /* Another light effect may still run: it writes them again */
        Chaos_EnvRestore(play);
        break;
    case G_QUAKE:
        Chaos_QuakeStop();
        break;
    }
    /* The view is put back by ChaosScreen_View once nothing changes it */
}

int ChaosScreen_Fire(PlayState* play, Player* link, int effect)
{
    return -1;
}

void ChaosScreen_NewScene(void)
{
    sScr.envSaved = 0;
    sScr.viewSet = 0;
    sScr.quakeOn = 0;
    sScr.lagFilled = 0;
}

void ChaosScreen_Update(PlayState* play, Player* link)
{
    if (ChaosFx_Running(CHAOS_DISCO) || ChaosFx_Running(CHAOS_LIGHTS_OUT) || ChaosFx_Running(CHAOS_FOG) || ChaosFx_Running(CHAOS_BLOOD_MOON))
        Chaos_EnvApply(play);

    if (!gChaosState.ctrl)
        return;

    if (ChaosFx_Running(CHAOS_HEY_LISTEN))
        Chaos_Sounds(CHAOS_HEY_LISTEN);
    if (ChaosFx_Running(CHAOS_LOW_HEALTH_ALARM))
        Chaos_Sounds(CHAOS_LOW_HEALTH_ALARM);

    if (ChaosFx_Running(CHAOS_CAMERA_SHAKE))
        Chaos_QuakeKeep(play, 3, 2, 25000);
    else if (ChaosFx_Running(CHAOS_EARTHQUAKE))
    {
        Chaos_QuakeKeep(play, 9, 6, 20000);
        if (!(gChaosState.ticks % (2 * FPS)))
            PlaySound(SFX_EARTHQUAKE);
    }
#if defined(GAME_MM)
    else if (ChaosFx_Running(CHAOS_MOON_TREMORS))
    {
        /* Like the last hours: a strong shake now and then, and the moon's roar */
        if (sScr.tremorLeft)
            sScr.tremorLeft--;
        else
        {
            Chaos_QuakeOnce(play, 12, 40);
            PlaySound(SFX_EARTHQUAKE);
            if (sScr.tremorCount++ & 1)
                PlaySound(SFX_MOON_CRY);
            sScr.tremorLeft = 5 * FPS + ChaosFx_Rand(4 * FPS);
        }
    }
#endif
}
