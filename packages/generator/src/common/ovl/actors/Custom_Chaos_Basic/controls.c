/*
 * Fork: Chaos Mode's "Basic" packs (see basic_local.h): the controls.
 * The game reads the pad before Play_Main,
 * so these change what Link (and the camera) see this frame. They only run
 * while the player has control: text boxes, menus and cutscenes get the pad
 * as it is.
 *
 * In order: Input Lag replays the pad of half a second ago, then buttons are
 * swapped, held or pressed, then taken away, then the stick is changed.
 */
#include "basic_local.h"

#define LAG_FRAMES      (FPS / 2)
#define STICKY_FRAMES   FPS
#define STICK_DEAD      8               /* A stick this close to the middle is let go */
#define STICK_RUN       50              /* A stick this far out: Link runs (Cruise Control) */

#define SCREEN_W        320

/* The item on C button 1 to 3 */
#if defined(GAME_OOT)
# define C_ITEM(c)      (gSave.info.equips.buttonItems[c])
#else
# define C_ITEM(c)      (gSave.info.itemEquips.buttonItems[0][c])
#endif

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
    u8          itchyLeft;
    u8          stuckDir;       /* Stuck Direction: 0 up, 1 down, 2 left, 3 right */
    s8          autoX;          /* Autopilot: where the stick points */
    s8          autoY;
    u8          autoLeft;
    u8          tiredLeft;      /* I'm So Tired: frames to his next stop... */
    u8          stopLeft;       /* ...frames he stays stopped... */
    u8          awakeLeft;      /* ...or awake after a roll */
    s8          cruiseX[2];     /* Cruise Control: the stick he ran with (cur, rel) */
    s8          cruiseY[2];
    u8          cruiseOn;
    u8          flipLeft;       /* Kickflip: frames to the next backflip... */
    u8          flipStep;       /* ...and how far into it (0: not doing one) */
    u8          simonButton;    /* Simon Says: the button to press (kSimon) */
    u8          simonDone;
}
sCtl;

/* Simon Says' buttons, with their name and color on screen */
typedef struct
{
    u16         button;
    const char* name;
    u32         color;
}
ChaosSimon;

static const ChaosSimon kSimon[] = {
    { A_BUTTON,     ART_A,      0x5a96ff },
    { B_BUTTON,     ART_B,      0x64ff78 },
    { Z_TRIG,       ART_Z,      0xd2d2d2 },
    { R_TRIG,       ART_R,      0xd2d2d2 },
    { L_CBUTTONS,   ART_CLEFT,  0xffff32 },
    { D_CBUTTONS,   ART_CDOWN,  0xffff32 },
    { R_CBUTTONS,   ART_CRIGHT, 0xffff32 },
};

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

static int BasicCtl_CanPick(PlayState* play, int effect)
{
    return 1;
}

static void BasicCtl_Start(PlayState* play, int effect)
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
    case CHAOS_ITCHY_TRIGGER:
        sCtl.itchyLeft = FPS;
        break;
    case CHAOS_STUCK_DIRECTION:
        sCtl.stuckDir = ChaosFx_Rand(4);
        break;
    case CHAOS_AUTOPILOT:
        sCtl.autoLeft = 0;
        break;
    case CHAOS_SO_TIRED:
        sCtl.tiredLeft = FPS;
        sCtl.stopLeft = 0;
        sCtl.awakeLeft = 0;
        break;
    case CHAOS_CRUISE_CONTROL:
        sCtl.cruiseOn = 0;
        break;
    case CHAOS_KICKFLIP:
        sCtl.flipLeft = FPS;
        sCtl.flipStep = 0;
        break;
    case CHAOS_SIMON_SAYS:
        sCtl.simonButton = ChaosFx_Rand(ARRAY_COUNT(kSimon));
        sCtl.simonDone = 0;
        PlaySound(SFX_HEY);
        break;
    }
}

static void BasicCtl_End(PlayState* play, int effect)
{
}

static void BasicCtl_NewScene(void)
{
    sCtl.lastFrame = 0;
    sCtl.stickyLeft = 0;
    sCtl.cruiseOn = 0;
    sCtl.flipStep = 0;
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

/* The stick that points Link the way he faces, turned by `turn` (Tank Controls' way) */
static void Chaos_StickToward(PlayState* play, Player* link, Input* input, s16 turn, f32 amount)
{
    Camera* camera;
    s16 angle;

    camera = Play_GetCamera(play, play->activeCamId);
    angle = link->actor.shape.rot.y + turn - (camera ? Camera_GetCamDirYaw(camera) : 0);
    input->rel.stick_x = Chaos_ClampS8(-amount * Math_SinS(angle));
    input->rel.stick_y = Chaos_ClampS8(amount * Math_CosS(angle));
    input->cur.stick_x = input->rel.stick_x;
    input->cur.stick_y = input->rel.stick_y;
}

static void Chaos_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

static void Chaos_Press(Input* input, u16 button)
{
    input->cur.button |= button;
    input->press.button |= button;
}

/* No Ocarina: the C buttons holding one do nothing */
static int Chaos_IsOcarina(u8 item)
{
#if defined(GAME_OOT)
    return item == ITEM_OOT_OCARINA_FAIRY || item == ITEM_OOT_OCARINA_TIME;
#else
    return item == ITEM_MM_OCARINA_OF_TIME || item == ITEM_MM_OCARINA_FAIRY;
#endif
}

/* The buttons that do nothing, crossed out on the HUD */
static const SignRow kSigns[] = {
    { CHAOS_NO_A,       SIGN_BUTTONS, 0, { 0 }, A_BUTTON },
    { CHAOS_NO_B,       SIGN_BUTTONS, 0, { 0 }, B_BUTTON },
    { CHAOS_NO_ITEMS,   SIGN_BUTTONS, 0, { 0 }, L_CBUTTONS | D_CBUTTONS | R_CBUTTONS | D_JPAD },
};

static void Chaos_BlockItems(Input* input)
{
    static const u16 kC[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
    u8 item;

    for (int c = 1; c <= 3; ++c)
    {
        item = C_ITEM(c);
        if (Chaos_IsOcarina(item))
        {
            Chaos_Buttons(input, kC[c - 1]);
            Pack_SignButtons(kC[c - 1]);
        }
    }
    /* The D-pad's ocarina is on down (down also turns its pages) */
    Chaos_Buttons(input, D_JPAD);
    Pack_SignButtons(D_JPAD);
}

/* Simon Says: the shown button, pressed on the pad itself, before any other
 * effect changes the buttons. Not pressed in time: Link loses all his hearts */
static void Chaos_Simon(u16 press)
{
    ChaosSlot* slot;

    slot = ChaosFx_Slot(CHAOS_SIMON_SAYS);
    if (!slot || sCtl.simonDone)
        return;
    if (press & kSimon[sCtl.simonButton].button)
    {
        sCtl.simonDone = 1;
        PlaySound(SFX_CHIME);
        ChaosFx_End(CHAOS_SIMON_SAYS);
    }
    else if (slot->left <= 1)
    {
        sCtl.simonDone = 1;
        PlaySound(SFX_ERROR);
        ChaosFx_SetHealth(0);
    }
}

static void BasicCtl_DrawHud(PlayState* play, Gfx** dl)
{
    static const char* const kSays = "Simon says: press  ";
    const ChaosSimon* simon;
    ChaosSlot* slot;
    int width;
    int x;

    slot = ChaosFx_Slot(CHAOS_SIMON_SAYS);
    if (!slot || sCtl.simonDone)
        return;
    simon = &kSimon[sCtl.simonButton];
    /* A card in the middle: "Simon says", then the button big in its color */
    width = Art_TextWidth(kSays, 14.f) + 28.f;
    x = (SCREEN_W - width) / 2;
    Art_Panel(dl, x - 14, 88, x + width + 14, 130, 0x443878f0, 0x181030f4, 0xd0c0ffff);
    Art_Flow(dl, ART_DOTS, x - 12, 90, x + width + 12, 128, 0.f, gChaosState.ticks * 0.1f, 0.8f, 0xffffff10);
    Art_Mark(dl, x + Art_TextWidth(kSays, 14.f) * 0.5f, 106, kSays, 0xffffffff, 14.f, ART_SHADOW);
    /* The button, bobbing in its light */
    Art_Glow(dl, x + width - 13, 105, 28, (simon->color << 8) | 0x80);
    Art_Button(dl, simon->name, x + width - 13, 105 - fabsf(Math_SinS((s16)(gChaosState.ticks * 0xa00))) * 2.f, 13.f, 0);
    Art_Bar(dl, x - 6, 121, x + width + 6, 126, slot->total ? (f32)slot->left / slot->total : 0.f, 0xff5050ff);
}

/* Link is on his own feet on the ground: the moves that press buttons for him */
static int Chaos_OnFeet(Player* link)
{
    return (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) && !link->heldActor;
}

/* Kickflip: Z held, then A with the stick back: a backflip */
static void Chaos_Kickflip(PlayState* play, Player* link, Input* input)
{
    if (!sCtl.flipStep)
    {
        if (sCtl.flipLeft)
        {
            sCtl.flipLeft--;
            return;
        }
        if (!Chaos_OnFeet(link))
            return;
        sCtl.flipStep = 1;
    }
    input->cur.button |= Z_TRIG;
    input->rel.button &= ~Z_TRIG;
    if (sCtl.flipStep == 1)
        input->press.button |= Z_TRIG;
    if (sCtl.flipStep >= 3)
        Chaos_StickToward(play, link, input, (s16)0x8000, 80.f);
    if (sCtl.flipStep == 3)
        Chaos_Press(input, A_BUTTON);
    if (++sCtl.flipStep > 5)
    {
        sCtl.flipStep = 0;
        sCtl.flipLeft = 3 * FPS + ChaosFx_Rand(2 * FPS);
    }
}

static void Chaos_Tired(PlayState* play, Input* input)
{
    /* A roll wakes him up for two seconds */
    if ((input->press.button & A_BUTTON) && !Chaos_StickIdle(input->rel.stick_x, input->rel.stick_y))
    {
        sCtl.awakeLeft = 2 * FPS;
        sCtl.stopLeft = 0;
    }
    if (sCtl.awakeLeft)
    {
        sCtl.awakeLeft--;
        return;
    }
    if (sCtl.stopLeft)
    {
        /* Stopped for a breather, asleep on his feet */
        if (!(sCtl.stopLeft % 7))
            Pack_Note(play, "z", (sCtl.stopLeft % 14) ? 0x90c0ffff : 0xd0e8ffff);
        sCtl.stopLeft--;
        Chaos_SetStick(input, 0, 0);
        return;
    }
    if (sCtl.tiredLeft)
        sCtl.tiredLeft--;
    else
    {
        sCtl.stopLeft = FPS;
        sCtl.tiredLeft = 2 * FPS + ChaosFx_Rand(2 * FPS);
    }
    /* Dragging his feet: a slow walk */
    Chaos_Scale(&input->cur.stick_x, &input->cur.stick_y, 0.3f);
    Chaos_Scale(&input->rel.stick_x, &input->rel.stick_y, 0.3f);
}

static void Chaos_Cruise(Player* link, Input* input)
{
    s8 x;
    s8 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    if (!Chaos_StickIdle(x, y))
    {
        /* Pointed somewhere: that is the new way, if he runs */
        sCtl.cruiseOn = (x * x + y * y >= STICK_RUN * STICK_RUN);
        sCtl.cruiseX[0] = input->cur.stick_x;
        sCtl.cruiseY[0] = input->cur.stick_y;
        sCtl.cruiseX[1] = x;
        sCtl.cruiseY[1] = y;
        return;
    }
    if (!sCtl.cruiseOn)
        return;
    if ((link->actor.bgCheckFlags & BGCHECKFLAG_WALL) || (link->stateFlags1 & P1_NOT_FREE))
    {
        sCtl.cruiseOn = 0;
        return;
    }
    input->cur.stick_x = sCtl.cruiseX[0];
    input->cur.stick_y = sCtl.cruiseY[0];
    input->rel.stick_x = sCtl.cruiseX[1];
    input->rel.stick_y = sCtl.cruiseY[1];
}

static void BasicCtl_Update(PlayState* play, Player* link)
{
    static const u16 kPhantom[] = { A_BUTTON, B_BUTTON, R_TRIG, Z_TRIG };
    static const char* const kPhantomIcon[] = { ART_A, ART_B, ART_R, ART_Z };
    static const u32 kPhantomColor[] = { 0x5a96ffff, 0x64ff78ff, 0xd2d2d2ff, 0xd2d2d2ff };
    Input* input;
    int fresh;
    int i;
    s16 angle;

    if (!gChaosState.ctrl)
        return;

    input = &play->state.input[0];
    fresh = (play->gameplayFrames != sCtl.lastFrame + 1);
    sCtl.lastFrame = play->gameplayFrames;
    if (fresh)
    {
        sCtl.zHeld = 0;
        sCtl.stickyLeft = 0;
        sCtl.cruiseOn = 0;
        sCtl.flipStep = 0;
    }

    /* Simon Says reads the pad as the player pressed it */
    Chaos_Simon(input->press.button);

    /* AFK: Link ignores it */
    if (ChaosFx_Running(CHAOS_AFK))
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
            i = ChaosFx_Rand(ARRAY_COUNT(kPhantom));
            Chaos_Press(input, kPhantom[i]);
            Pack_Note(play, kPhantomIcon[i], kPhantomColor[i]);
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
    if (ChaosFx_Running(CHAOS_ITCHY_TRIGGER))
    {
        /* C-Down, every 2 to 4 seconds */
        if (sCtl.itchyLeft)
            sCtl.itchyLeft--;
        else
        {
            Chaos_Press(input, D_CBUTTONS);
            Pack_Note(play, ART_CDOWN, 0xffe030ff);
            sCtl.itchyLeft = 2 * FPS + ChaosFx_Rand(2 * FPS);
        }
    }
    if (ChaosFx_Running(CHAOS_KICKFLIP))
        Chaos_Kickflip(play, link, input);

    /* Buttons taken away */
    if (ChaosFx_Running(CHAOS_NO_A))
        Chaos_Buttons(input, A_BUTTON);
    if (ChaosFx_Running(CHAOS_NO_B))
        Chaos_Buttons(input, B_BUTTON);
    if (ChaosFx_Running(CHAOS_NO_Z))
        Chaos_Buttons(input, Z_TRIG);
    if (ChaosFx_Running(CHAOS_NO_SHIELD))
        Chaos_Buttons(input, R_TRIG);
    if (ChaosFx_Running(CHAOS_NO_ITEMS))
        Chaos_Buttons(input, L_CBUTTONS | D_CBUTTONS | R_CBUTTONS | U_JPAD | D_JPAD | L_JPAD | R_JPAD);
    if (ChaosFx_Running(CHAOS_NO_OCARINA))
        Chaos_BlockItems(input);
    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));

    /* The stick */
    if (ChaosFx_Running(CHAOS_STUCK_DIRECTION))
    {
        /* One way of the stick (as the player holds it) does nothing */
        s8* v[2];
        int up;

        v[0] = (sCtl.stuckDir < 2) ? &input->cur.stick_y : &input->cur.stick_x;
        v[1] = (sCtl.stuckDir < 2) ? &input->rel.stick_y : &input->rel.stick_x;
        up = (sCtl.stuckDir == 0 || sCtl.stuckDir == 3);
        for (int i = 0; i < 2; ++i)
        {
            if (up ? (*v[i] > 0) : (*v[i] < 0))
                *v[i] = 0;
        }
    }
    if (ChaosFx_Running(CHAOS_AUTOPILOT))
    {
        /* A new way to walk every second and a half */
        if (sCtl.autoLeft)
            sCtl.autoLeft--;
        else
        {
            s16 angle = (s16)Rand_Next();
            sCtl.autoX = Chaos_ClampS8(Math_SinS(angle) * 70.f);
            sCtl.autoY = Chaos_ClampS8(Math_CosS(angle) * 70.f);
            sCtl.autoLeft = FPS + ChaosFx_Rand(FPS);
        }
        Chaos_SetStick(input, sCtl.autoX, sCtl.autoY);
    }
    if (ChaosFx_Running(CHAOS_CRUISE_CONTROL))
        Chaos_Cruise(link, input);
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
    if (ChaosFx_Running(CHAOS_SO_TIRED))
        Chaos_Tired(play, input);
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

const ChaosPart kBasicCtl = {
    .canPick  = BasicCtl_CanPick,
    .start    = BasicCtl_Start,
    .end      = BasicCtl_End,
    .update   = BasicCtl_Update,
    .newScene = BasicCtl_NewScene,
    .drawHud  = BasicCtl_DrawHud,
};
