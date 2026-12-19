/*
 * Fork: Chaos Mode, the controls. The game reads the pad before Play_Main,
 * so these change what Link (and the camera) see this frame. They only run
 * while the player has control: text boxes, menus and cutscenes get the pad
 * as it is.
 *
 * In order: Input Lag replays the pad of half a second ago, then buttons are
 * swapped, held or pressed, then taken away, then the stick is changed.
 */
#include "chaos_local.h"

#define LAG_FRAMES      (FPS / 2)
#define STICKY_FRAMES   FPS
#define STICK_DEAD      8               /* A stick this close to the middle is let go */

/* The four buttons Button Shuffle and A/B Swap move around */
static const u16 kButtons[4] = { A_BUTTON, B_BUTTON, R_TRIG, Z_TRIG };
static const u8 kSwapAB[4] = { 1, 0, 2, 3 };

typedef struct
{
    u16 button;
    s8  curX;
    s8  curY;
    s8  relX;
    s8  relY;
}
ChaosPad;

static struct
{
    u32         lastFrame;      /* play->gameplayFrames when the controls last ran */
    u8          shuffle[4];     /* Button Shuffle: kButtons[i] does what kButtons[shuffle[i]] did */
    ChaosPad    lag[LAG_FRAMES];
    u8          lagIndex;
    u16         lagPrev;        /* The buttons Input Lag gave last frame */
    u8          zHeld;          /* Forced Z pressed Z already */
    s8          stickyX[2];     /* Sticky Stick: the stick before it was let go (cur, rel) */
    s8          stickyY[2];
    u8          stickyLeft;
    u8          phantomLeft;
    u8          rollLeft;
}
sCtl;

static void Chaos_Buttons(Input* input, u16 mask)
{
    input->cur.button &= ~mask;
    input->press.button &= ~mask;
    input->rel.button &= ~mask;
}

static u16 Chaos_Remap(u16 b, const u8* map)
{
    u16 out;

    out = b & ~(A_BUTTON | B_BUTTON | R_TRIG | Z_TRIG);
    for (int i = 0; i < 4; ++i)
    {
        if (b & kButtons[i])
            out |= kButtons[map[i]];
    }
    return out;
}

static void Chaos_RemapAll(Input* input, const u8* map)
{
    input->cur.button = Chaos_Remap(input->cur.button, map);
    input->press.button = Chaos_Remap(input->press.button, map);
    input->rel.button = Chaos_Remap(input->rel.button, map);
}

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

static void Chaos_Scale(s8* x, s8* y, f32 scale)
{
    *x = Chaos_ClampS8(*x * scale);
    *y = Chaos_ClampS8(*y * scale);
}

static int Chaos_StickIdle(s8 x, s8 y)
{
    return x > -STICK_DEAD && x < STICK_DEAD && y > -STICK_DEAD && y < STICK_DEAD;
}

int ChaosCtl_CanPick(PlayState* play, int effect)
{
    return 1;
}

void ChaosCtl_Start(PlayState* play, int effect)
{
    int j;
    u8 t;

    switch (effect)
    {
    case CHAOS_BUTTON_SHUFFLE:
        /* A shuffle that moves every button */
        for (;;)
        {
            for (int i = 0; i < 4; ++i)
                sCtl.shuffle[i] = i;
            for (int i = 3; i > 0; --i)
            {
                j = ChaosFx_Rand(i + 1);
                t = sCtl.shuffle[i];
                sCtl.shuffle[i] = sCtl.shuffle[j];
                sCtl.shuffle[j] = t;
            }
            if (sCtl.shuffle[0] != 0 && sCtl.shuffle[1] != 1 && sCtl.shuffle[2] != 2 && sCtl.shuffle[3] != 3)
                break;
        }
        break;
    case CHAOS_INPUT_LAG:
        sCtl.lastFrame = 0;
        break;
    case CHAOS_FORCED_Z:
        sCtl.zHeld = 0;
        break;
    }
}

void ChaosCtl_End(PlayState* play, int effect)
{
}

void ChaosCtl_NewScene(void)
{
    sCtl.lastFrame = 0;
    sCtl.stickyLeft = 0;
}

static void Chaos_Lag(Input* input, int fresh)
{
    ChaosPad now;
    ChaosPad out;

    now.button = input->cur.button;
    now.curX = input->cur.stick_x;
    now.curY = input->cur.stick_y;
    now.relX = input->rel.stick_x;
    now.relY = input->rel.stick_y;

    /* After a text box or a new scene, start from the pad as it is: the
     * press that opened the text box must not come back */
    if (fresh)
    {
        for (int i = 0; i < LAG_FRAMES; ++i)
            sCtl.lag[i] = now;
        sCtl.lagIndex = 0;
        sCtl.lagPrev = now.button;
    }

    out = sCtl.lag[sCtl.lagIndex];
    sCtl.lag[sCtl.lagIndex] = now;
    sCtl.lagIndex = (sCtl.lagIndex + 1) % LAG_FRAMES;

    input->cur.button = out.button;
    input->cur.stick_x = out.curX;
    input->cur.stick_y = out.curY;
    input->rel.stick_x = out.relX;
    input->rel.stick_y = out.relY;
    input->press.button = (out.button ^ sCtl.lagPrev) & out.button;
    input->rel.button = (out.button ^ sCtl.lagPrev) & sCtl.lagPrev;
    sCtl.lagPrev = out.button;
}

/* Tank Controls: up walks the way Link faces, left and right turn him */
static void Chaos_Tank(PlayState* play, Player* link, Input* input)
{
    Camera* camera;
    s16 turn;
    s16 angle;
    f32 forward;

    if (link->stateFlags1 & (P1_NOT_FREE | P1_WATER))
        return;

    turn = -input->rel.stick_x * 24;
    if (input->rel.stick_x > -STICK_DEAD && input->rel.stick_x < STICK_DEAD)
        turn = 0;
    if (turn)
    {
        link->actor.shape.rot.y += turn;
        link->actor.world.rot.y += turn;
        LINK_YAW(link) += turn;
    }

    /* The stick is read the camera's way: point it where Link faces */
    forward = (input->rel.stick_y > STICK_DEAD) ? input->rel.stick_y : 0.f;
    camera = Play_GetCamera(play, play->activeCamId);
    angle = link->actor.shape.rot.y - (camera ? Camera_GetCamDirYaw(camera) : 0);
    input->rel.stick_x = Chaos_ClampS8(-forward * Math_SinS(angle));
    input->rel.stick_y = Chaos_ClampS8(forward * Math_CosS(angle));
    input->cur.stick_x = input->rel.stick_x;
    input->cur.stick_y = input->rel.stick_y;
}

void ChaosCtl_Update(PlayState* play, Player* link)
{
    static const u16 kPhantom[] = { A_BUTTON, B_BUTTON, R_TRIG, Z_TRIG };
    Input* input;
    int fresh;
    s16 angle;
    u16 button;

    if (!gChaosState.ctrl)
        return;

    input = &play->state.input[0];
    fresh = (play->gameplayFrames != sCtl.lastFrame + 1);
    sCtl.lastFrame = play->gameplayFrames;
    if (fresh)
    {
        sCtl.zHeld = 0;
        sCtl.stickyLeft = 0;
    }

    /* Fake Crash and Fake Game Over: the game seems to be gone */
    if (ChaosFx_Running(CHAOS_FAKE_CRASH) || ChaosFx_Running(CHAOS_FAKE_GAME_OVER))
    {
        bzero(&input->cur, sizeof(input->cur));
        bzero(&input->press, sizeof(input->press));
        bzero(&input->rel, sizeof(input->rel));
        return;
    }

    if (ChaosFx_Running(CHAOS_INPUT_LAG))
        Chaos_Lag(input, fresh);

    /* Buttons that move */
    if (ChaosFx_Running(CHAOS_AB_SWAP))
        Chaos_RemapAll(input, kSwapAB);
    else if (ChaosFx_Running(CHAOS_BUTTON_SHUFFLE))
        Chaos_RemapAll(input, sCtl.shuffle);

    /* Buttons that press themselves */
    if (ChaosFx_Running(CHAOS_FORCED_Z))
    {
        input->cur.button |= Z_TRIG;
        input->rel.button &= ~Z_TRIG;
        if (!sCtl.zHeld)
            input->press.button |= Z_TRIG;
        sCtl.zHeld = 1;
    }
    if (ChaosFx_Running(CHAOS_PHANTOM_BUTTONS))
    {
        /* Every 1 to 2.5 seconds a button presses itself */
        if (sCtl.phantomLeft)
            sCtl.phantomLeft--;
        else
        {
            button = kPhantom[ChaosFx_Rand(ARRAY_COUNT(kPhantom))];
            input->cur.button |= button;
            input->press.button |= button;
            sCtl.phantomLeft = FPS + ChaosFx_Rand(FPS * 3 / 2);
        }
    }
    if (ChaosFx_Running(CHAOS_ROLL_ADDICT))
    {
        /* A, about every two thirds of a second, while Link runs: a roll */
        if (sCtl.rollLeft)
            sCtl.rollLeft--;
        else if (!Chaos_StickIdle(input->rel.stick_x, input->rel.stick_y) && (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        {
            input->cur.button |= A_BUTTON;
            input->press.button |= A_BUTTON;
            sCtl.rollLeft = 13;
        }
    }

    /* Buttons taken away */
    if (ChaosFx_Running(CHAOS_NO_A))
        Chaos_Buttons(input, A_BUTTON);
    if (ChaosFx_Running(CHAOS_NO_B) || (ChaosFx_Running(CHAOS_NO_SWORD) && ChaosWorld_SwordHidden()))
        Chaos_Buttons(input, B_BUTTON);
    if (ChaosFx_Running(CHAOS_NO_Z))
        Chaos_Buttons(input, Z_TRIG);
    if (ChaosFx_Running(CHAOS_NO_SHIELD))
        Chaos_Buttons(input, R_TRIG);
    if (ChaosFx_Running(CHAOS_NO_ITEMS))
        Chaos_Buttons(input, L_CBUTTONS | D_CBUTTONS | R_CBUTTONS | U_JPAD | D_JPAD | L_JPAD | R_JPAD);

    /* The stick */
    if (ChaosFx_Running(CHAOS_STICKY_STICK))
    {
        /* Let go, it keeps going for a second */
        if (!Chaos_StickIdle(input->rel.stick_x, input->rel.stick_y))
        {
            sCtl.stickyX[0] = input->cur.stick_x;
            sCtl.stickyY[0] = input->cur.stick_y;
            sCtl.stickyX[1] = input->rel.stick_x;
            sCtl.stickyY[1] = input->rel.stick_y;
            sCtl.stickyLeft = STICKY_FRAMES;
        }
        else if (sCtl.stickyLeft)
        {
            sCtl.stickyLeft--;
            input->cur.stick_x = sCtl.stickyX[0];
            input->cur.stick_y = sCtl.stickyY[0];
            input->rel.stick_x = sCtl.stickyX[1];
            input->rel.stick_y = sCtl.stickyY[1];
        }
    }
    if (ChaosFx_Running(CHAOS_TANK_CONTROLS))
        Chaos_Tank(play, link, input);
    if (ChaosFx_Running(CHAOS_SNAIL_PACE))
    {
        /* Never more than about a third of the way: a walk */
        Chaos_Scale(&input->cur.stick_x, &input->cur.stick_y, 0.4f);
        Chaos_Scale(&input->rel.stick_x, &input->rel.stick_y, 0.4f);
    }
    if (ChaosFx_Running(CHAOS_REVERSE_CONTROLS))
    {
        Chaos_Flip(&input->cur.stick_x);
        Chaos_Flip(&input->cur.stick_y);
        Chaos_Flip(&input->rel.stick_x);
        Chaos_Flip(&input->rel.stick_y);
    }
    if (ChaosFx_Running(CHAOS_MIRROR_CONTROLS))
    {
        Chaos_Flip(&input->cur.stick_x);
        Chaos_Flip(&input->rel.stick_x);
    }
    if (ChaosFx_Running(CHAOS_DRUNK_CONTROLS))
    {
        /* The stick turns up to 55 degrees one way, then the other */
        angle = (s16)(Math_SinS((s16)(gChaosState.ticks * 0x1c0)) * 0x2700);
        Chaos_Rotate(&input->cur.stick_x, &input->cur.stick_y, angle);
        Chaos_Rotate(&input->rel.stick_x, &input->rel.stick_y, angle);
    }
}
