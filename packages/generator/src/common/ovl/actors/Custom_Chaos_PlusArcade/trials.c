/*
 * Fork: Chaos Mode's effect pack "Plus" (see plus_local.h): challenges and
 * mini-games.
 *
 * The mini-games (G_GAME: Button Mash, Balance Beam, Quick Draw, Bomb
 * Defuse, Staring Contest) are played in the middle of the screen while the
 * world waits, as the Fun pack's are: Link's buttons are the game's, and the
 * effect ends once the game is won or lost. Its time is the effect's own
 * (Custom > Chaos sets it).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"

#define GAME_BUTTONS    (A_BUTTON | B_BUTTON | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS)
#define CODE_LENGTH     8
#define STARE_GRACE     (FPS * 3 / 2)
#define STARE_TIME      (5 * FPS)
#define DRAW_REACTION   15              /* Quick Draw: the other one draws this many frames after "DRAW!" */
#define SPOT_RADIUS     70.f
#define TILT_MAX        30.f

enum
{
    GAME_PLAYING,
    GAME_RESULT,
};

static const char* const kButtonNames[] = { "A", "B", "C^", "Cv", "C<", "C>" };
static const u16 kButtonMasks[] = { A_BUTTON, B_BUTTON, U_CBUTTONS, D_CBUTTONS, L_CBUTTONS, R_CBUTTONS };

static struct
{
    /* The mini-game on now */
    u8      state;
    u8      won;
    u16     frames;     /* Frames into the game, or into its result */
    /* Button Mash */
    f32     mash;
    /* Balance Beam */
    f32     tilt;
    f32     tiltSpeed;
    u8      fallen;
    /* Quick Draw */
    u16     drawAt;
    /* Bomb Defuse */
    u8      code[CODE_LENGTH];
    u8      codeDone;
    /* Red Light, Green Light */
    u8      red;
    u16     lightLeft;
    u8      redCaught;
    u16     lightFrames;
    /* Searchlight */
    Vec3f   spot;
    Vec3f   spotTo;
    u8      spotSet;
    u8      spotWait;
    u8      spotHit;
}
sTrials;

/*
 * Helpers
 */

/* The buttons pressed this frame, then none for the game */
static u16 Trials_TakeButtons(PlayState* play)
{
    Input* input;
    u16 press;

    input = &play->state.input[0];
    press = input->press.button & GAME_BUTTONS;
    Plus_Release(input, GAME_BUTTONS | Z_TRIG | R_TRIG);
    return press;
}

static void Trials_Result(int won)
{
    sTrials.state = GAME_RESULT;
    sTrials.won = (u8)won;
    sTrials.frames = 0;
    PlaySound(won ? SFX_CHIME : SFX_ERROR);
}

/* The time is up on this frame or the next */
static int Trials_TimeUp(int effect)
{
    ChaosSlot* slot;

    slot = Pack_Slot(effect);
    return slot && slot->left <= 2;
}

/* After the result is shown a second, the effect ends */
static int Trials_Over(int effect)
{
    if (sTrials.state != GAME_RESULT)
        return 0;
    if (++sTrials.frames > FPS)
        Pack_End(effect);
    return 1;
}

/*
 * Button Mash
 */
static void Trials_Mash(PlayState* play, Player* link)
{
    u16 press;

    Pack_FreezeAll(play, 2, 1);
    press = Trials_TakeButtons(play);
    if (Trials_Over(CHAOS_BUTTON_MASH))
        return;
    if (press & A_BUTTON)
    {
        sTrials.mash += 7.f;
        PlaySound(SFX_CURSOR);
    }
    sTrials.mash -= 0.45f;
    if (sTrials.mash < 0.f)
        sTrials.mash = 0.f;
    if (sTrials.mash >= 100.f)
    {
        sTrials.mash = 100.f;
        Trials_Result(1);
        return;
    }
    if (Trials_TimeUp(CHAOS_BUTTON_MASH))
    {
        Trials_Result(0);
        Pack_Hurt(play, link, ONE_HEART, 1);
    }
}

/*
 * Balance Beam: the world waits, Link wobbles
 */
static void Trials_Balance(PlayState* play, Player* link)
{
    Input* input;
    f32 stick;

    Pack_FreezeAll(play, 2, 0);
    input = &play->state.input[0];
    stick = input->rel.stick_x;
    Plus_SetStick(input, 0, 0);
    Plus_Release(input, GAME_BUTTONS | Z_TRIG | R_TRIG);
    if (Trials_Over(CHAOS_BALANCE_BEAM))
        return;

    if (sTrials.fallen)
    {
        /* Back up after a second */
        if (++sTrials.frames > FPS)
        {
            sTrials.fallen = 0;
            sTrials.tilt = Pack_RandF(-3.f, 3.f);
            sTrials.tiltSpeed = 0.f;
        }
        if (Trials_TimeUp(CHAOS_BALANCE_BEAM))
            Trials_Result(0);
        return;
    }

    /* It tips over more the further it leans, and the wind pushes too */
    sTrials.tiltSpeed += sTrials.tilt * 0.012f + Pack_RandF(-0.12f, 0.12f);
    sTrials.tiltSpeed -= stick * 0.0035f;
    sTrials.tiltSpeed *= 0.96f;
    sTrials.tilt += sTrials.tiltSpeed;
    if (sTrials.tilt > TILT_MAX || sTrials.tilt < -TILT_MAX)
    {
        sTrials.fallen = 1;
        sTrials.frames = 0;
        Pack_Hurt(play, NULL, ONE_HEART, 0);
        Pack_Trip(play, link);
        Pack_Voice(link, VOICE_FALL);
        return;
    }
    if (Trials_TimeUp(CHAOS_BALANCE_BEAM))
        Trials_Result(1);
}

/*
 * Quick Draw
 */
static void Trials_QuickDraw(PlayState* play, Player* link)
{
    u16 press;

    Pack_FreezeAll(play, 2, 1);
    press = Trials_TakeButtons(play);
    if (Trials_Over(CHAOS_QUICK_DRAW))
        return;
    sTrials.frames++;
    if (sTrials.frames == sTrials.drawAt)
        PlaySound(SFX_TICK_END);
    if (press & B_BUTTON)
    {
        if (sTrials.frames < sTrials.drawAt)
        {
            /* Too soon */
            Trials_Result(0);
            sTrials.won = 2;
            Pack_Hurt(play, link, ONE_HEART, 0);
        }
        else
        {
            Trials_Result(1);
            PlaySound(SFX_ARROW);
        }
        return;
    }
    if (sTrials.frames >= sTrials.drawAt + DRAW_REACTION || Trials_TimeUp(CHAOS_QUICK_DRAW))
    {
        Trials_Result(0);
        PlaySound(SFX_ARROW);
        Pack_Hurt(play, link, ONE_HEART, 0);
    }
}

/*
 * Bomb Defuse
 */
static void Trials_Defuse(PlayState* play, Player* link)
{
    ChaosSlot* slot;
    u16 press;

    Pack_FreezeAll(play, 2, 1);
    press = Trials_TakeButtons(play);
    if (Trials_Over(CHAOS_BOMB_DEFUSE))
        return;
    slot = Pack_Slot(CHAOS_BOMB_DEFUSE);
    if (slot && slot->left > 2 && (slot->left % FPS) == 0)
        PlaySound(slot->left <= 3 * FPS ? SFX_TICK_END : SFX_TICK);
    if (press)
    {
        if (press == kButtonMasks[sTrials.code[sTrials.codeDone]])
        {
            PlaySound(SFX_CURSOR);
            if (++sTrials.codeDone >= CODE_LENGTH)
            {
                Trials_Result(1);
                return;
            }
        }
        else
        {
            /* Wrong: from the start */
            PlaySound(SFX_ERROR);
            sTrials.codeDone = 0;
        }
    }
    if (Trials_TimeUp(CHAOS_BOMB_DEFUSE))
    {
        Trials_Result(0);
        Pack_Explode(play, &link->actor.world.pos);
    }
}

/*
 * Staring Contest
 */
static void Trials_Stare(PlayState* play, Player* link)
{
    Input* input;
    int moved;

    Pack_FreezeAll(play, 2, 1);
    input = &play->state.input[0];
    moved = (input->cur.button & (GAME_BUTTONS | Z_TRIG | R_TRIG | L_TRIG)) != 0 || Plus_StickAmount(input) > 15.f;
    Plus_SetStick(input, 0, 0);
    Plus_Release(input, GAME_BUTTONS | Z_TRIG | R_TRIG);
    if (Trials_Over(CHAOS_STARING_CONTEST))
        return;
    sTrials.frames++;
    if (sTrials.frames <= STARE_GRACE)
        return;
    if (moved)
    {
        Trials_Result(0);
        PlaySound(SFX_LAUGH);
        Plus_VoidOut(play);
        return;
    }
    if (sTrials.frames >= STARE_GRACE + STARE_TIME || Trials_TimeUp(CHAOS_STARING_CONTEST))
        Trials_Result(1);
}

/*
 * Red Light, Green Light
 */
static void Trials_RedLight(PlayState* play, Player* link)
{
    Input* input;
    int moving;

    input = &play->state.input[0];
    if (sTrials.lightLeft)
        sTrials.lightLeft--;
    if (!sTrials.lightLeft)
    {
        sTrials.red = !sTrials.red;
        sTrials.redCaught = 0;
        sTrials.lightLeft = sTrials.red ? (2 * FPS + Pack_Rand(FPS)) : (3 * FPS + Pack_Rand(2 * FPS));
        PlaySound(sTrials.red ? SFX_TICK_END : SFX_DECIDE);
        sTrials.lightFrames = 0;
    }
    if (!sTrials.red || sTrials.redCaught)
        return;
    /* A moment to stop */
    if (++sTrials.lightFrames < 12)
        return;
    moving = LINK_SPEED(link) > 1.f || LINK_SPEED(link) < -1.f || gPackEv.swung || gPackEv.rolled || gPackEv.jumped
        || Plus_StickAmount(input) > 25.f;
    if (!moving)
        return;
    sTrials.redCaught = 1;
    PlaySound(SFX_ERROR);
    Pack_Hurt(play, link, ONE_HEART, 0);
}

/*
 * Searchlight
 */
static void Trials_Searchlight(PlayState* play, Player* link)
{
    f32 dx;
    f32 dz;
    f32 d;

    if (!sTrials.spotSet)
    {
        sTrials.spot = link->actor.world.pos;
        sTrials.spot.x += 250.f;
        sTrials.spotTo = link->actor.world.pos;
        sTrials.spotSet = 1;
    }
    /* It wanders around him, slowly closing in on where he is */
    dx = sTrials.spotTo.x - sTrials.spot.x;
    dz = sTrials.spotTo.z - sTrials.spot.z;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 10.f)
    {
        sTrials.spotTo = link->actor.world.pos;
        sTrials.spotTo.x += Pack_RandF(-250.f, 250.f);
        sTrials.spotTo.z += Pack_RandF(-250.f, 250.f);
    }
    else
    {
        sTrials.spot.x += dx / d * 3.5f;
        sTrials.spot.z += dz / d * 3.5f;
    }
    sTrials.spot.y = link->actor.world.pos.y;

    if (sTrials.spotHit)
        sTrials.spotHit--;
    if (sTrials.spotWait)
    {
        sTrials.spotWait--;
        return;
    }
    if (Math_Vec3f_DistXZ(&sTrials.spot, &link->actor.world.pos) > SPOT_RADIUS)
        return;
    sTrials.spotWait = FPS * 5 / 2;
    sTrials.spotHit = FPS / 2;
    PlaySound(SFX_FOUND);
    Pack_Hurt(play, link, ONE_HEART, 0);
}

static void Trials_Update(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;
    if (Pack_Running(CHAOS_BUTTON_MASH))
        Trials_Mash(play, link);
    else if (Pack_Running(CHAOS_BALANCE_BEAM))
        Trials_Balance(play, link);
    else if (Pack_Running(CHAOS_QUICK_DRAW))
        Trials_QuickDraw(play, link);
    else if (Pack_Running(CHAOS_BOMB_DEFUSE))
        Trials_Defuse(play, link);
    else if (Pack_Running(CHAOS_STARING_CONTEST))
        Trials_Stare(play, link);
    if (Pack_Running(CHAOS_RED_LIGHT))
        Trials_RedLight(play, link);
    if (Pack_Running(CHAOS_SEARCHLIGHT))
        Trials_Searchlight(play, link);
}

/*
 * Drawing
 */
static void Trials_DrawButton(Gfx** dl, int x, int y, int b, int state)
{
    static const u32 kColors[] = { 0x4080ffff, 0x40c040ff, 0xffd030ff, 0xffd030ff, 0xffd030ff, 0xffd030ff };
    u32 color;

    color = (state == 1) ? 0x606060ff : kColors[b];
    Pack_Circle(dl, x, y, 11, (state == 2) ? 0xffffffff : 0x202020ff);
    Pack_Circle(dl, x, y, 9, color);
    Pack_TextCentered(dl, x, y - 6, kButtonNames[b], 0xffffffff);
}

static void Trials_DrawMash(Gfx** dl)
{
    ChaosSlot* slot;

    Pack_Box(dl, 70, 80, 250, 160, 0x202040e8, 0xffffffff);
    Pack_TextCentered(dl, 160, 86, sTrials.state == GAME_RESULT ? (sTrials.won ? "Nice!" : "Too slow!") : "MASH A!", 0xffffffff);
    Trials_DrawButton(dl, 160, 116, 0, (gChaosState.ticks & 4) ? 2 : 0);
    Pack_Rect(dl, 80, 136, 240, 146, 0x000000ff);
    Pack_Rect(dl, 81, 137, 81 + (int)(158.f * sTrials.mash / 100.f), 145, 0x40e040ff);
    slot = Pack_Slot(CHAOS_BUTTON_MASH);
    if (slot && slot->total && sTrials.state == GAME_PLAYING)
        Pack_Rect(dl, 80, 151, 80 + 160 * slot->left / slot->total, 154, 0xff8040ff);
}

static void Trials_DrawBalance(Gfx** dl)
{
    int x;

    Pack_Box(dl, 80, 180, 240, 222, 0x202020d0, 0xffffffff);
    Pack_TextCentered(dl, 160, 183, sTrials.fallen ? "Whoops!" : "Push the stick against the lean!", 0xffffffff);
    Pack_Rect(dl, 90, 204, 230, 208, 0x808080ff);
    Pack_Rect(dl, 152, 202, 168, 210, 0x40c040ff);
    x = 160 + (int)(sTrials.tilt / TILT_MAX * 70.f);
    Pack_Rect(dl, x - 2, 198, x + 2, 214, (sTrials.tilt > 20.f || sTrials.tilt < -20.f) ? 0xff4040ff : 0xffffffff);
}

static void Trials_DrawCowboy(Gfx** dl, int x, int y, u32 color, int drawn)
{
    Pack_Rect(dl, x - 12, y - 30, x + 12, y - 26, color);    /* Hat brim */
    Pack_Rect(dl, x - 6, y - 40, x + 6, y - 30, color);      /* Hat */
    Pack_Circle(dl, x, y - 20, 6, color);                    /* Head */
    Pack_Rect(dl, x - 7, y - 14, x + 7, y + 10, color);      /* Body */
    Pack_Rect(dl, x - 6, y + 10, x - 2, y + 28, color);      /* Legs */
    Pack_Rect(dl, x + 2, y + 10, x + 6, y + 28, color);
    if (drawn)
        Pack_Rect(dl, x - 22, y - 10, x - 7, y - 6, color);  /* Arm out, the gun */
    else
        Pack_Rect(dl, x - 10, y - 12, x - 7, y + 6, color);
}

static void Trials_DrawQuickDraw(Gfx** dl)
{
    int drawn;

    Pack_Box(dl, 60, 60, 260, 180, 0xc08040e8, 0x402010ff);
    drawn = (sTrials.state == GAME_PLAYING && sTrials.frames >= sTrials.drawAt + DRAW_REACTION) || (sTrials.state == GAME_RESULT && !sTrials.won);
    Trials_DrawCowboy(dl, 210, 130, 0x201008ff, drawn);
    if (sTrials.state == GAME_RESULT)
    {
        Pack_TextCentered(dl, 160, 66, sTrials.won == 1 ? "Fastest hand in Hyrule!" : sTrials.won == 2 ? "Too early!" : "Too slow, partner.", 0xffffffff);
        return;
    }
    if (sTrials.frames >= sTrials.drawAt)
        Plus_BigCentered(dl, 80, "DRAW!", (gChaosState.ticks & 2) ? 0xff2020ff : 0xffffffff, 3);
    else
        Pack_TextCentered(dl, 160, 66, "Press B when it says DRAW...", 0xffffffff);
}

static void Trials_DrawDefuse(Gfx** dl)
{
    ChaosSlot* slot;
    char buf[4];
    int sec;

    Pack_Box(dl, 40, 50, 280, 190, 0x303030f0, 0xc0c0c0ff);
    Pack_Circle(dl, 160, 96, 30, 0x101018ff);
    Pack_Rect(dl, 158, 58, 163, 68, 0xa08050ff);
    if (gChaosState.ticks & 2)
        Pack_Circle(dl, 161, 56, 4, 0xffd040ff);
    slot = Pack_Slot(CHAOS_BOMB_DEFUSE);
    sec = slot ? (slot->left + FPS - 1) / FPS : 0;
    if (sec > 99)
        sec = 99;
    buf[0] = '0' + sec / 10;
    buf[1] = '0' + sec % 10;
    buf[2] = 0;
    Pack_Box(dl, 144, 88, 176, 106, 0x000000ff, 0x404040ff);
    Pack_TextCentered(dl, 160, 91, buf, 0xff3030ff);
    if (sTrials.state == GAME_RESULT)
    {
        Pack_TextCentered(dl, 160, 150, sTrials.won ? "Defused!" : "BOOM", sTrials.won ? 0x40ff40ff : 0xff4040ff);
        return;
    }
    Pack_TextCentered(dl, 160, 130, "Enter the code:", 0xffffffff);
    for (int i = 0; i < CODE_LENGTH; ++i)
        Trials_DrawButton(dl, 62 + i * 28, 165, sTrials.code[i], (i < sTrials.codeDone) ? 1 : (i == sTrials.codeDone) ? 2 : 0);
}

static void Trials_DrawStare(Gfx** dl)
{
    int px;
    int py;
    int left;

    /* A face, staring right at him */
    Pack_Circle(dl, 160, 110, 50, 0xffd860ff);
    Pack_Circle(dl, 140, 98, 13, 0xffffffff);
    Pack_Circle(dl, 180, 98, 13, 0xffffffff);
    px = (gChaosState.ticks & 32) ? 1 : -1;
    py = 0;
    Pack_Circle(dl, 140 + px, 100 + py, 6, 0x000000ff);
    Pack_Circle(dl, 180 + px, 100 + py, 6, 0x000000ff);
    Pack_Rect(dl, 142, 132, 178, 136, 0x603010ff);
    if (sTrials.state == GAME_RESULT)
    {
        Pack_TextCentered(dl, 160, 168, sTrials.won ? "You win. I blinked." : "You moved!", 0xffffffff);
        return;
    }
    if (sTrials.frames <= STARE_GRACE)
    {
        Pack_TextCentered(dl, 160, 168, "Staring contest! Don't touch anything...", 0xffffffff);
        return;
    }
    left = STARE_GRACE + STARE_TIME - sTrials.frames;
    Pack_Rect(dl, 110, 172, 110 + 100 * left / STARE_TIME, 176, 0xffffffff);
}

static void Trials_DrawLight(Gfx** dl)
{
    Pack_Box(dl, 148, 22, 172, 70, 0x202020e0, 0x000000ff);
    Pack_Circle(dl, 160, 34, 8, sTrials.red ? 0xff2020ff : 0x401010ff);
    Pack_Circle(dl, 160, 56, 8, sTrials.red ? 0x104010ff : 0x20ff40ff);
    if (sTrials.lightFrames < FPS)
        Plus_BigCentered(dl, 76, sTrials.red ? "RED LIGHT" : "GREEN LIGHT", sTrials.red ? 0xff3030ff : 0x40ff40ff, 2);
}

/* The dark all around the spot, band by band */
static void Trials_DrawSearchlight(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    int rx;
    int ry;
    int half;
    f32 t;
    u32 dark;
    u32 light;

    dark = 0x000010a0;
    light = sTrials.spotHit ? 0xff404050 : 0xfff8c040;
    if (!sTrials.spotSet || !Pack_Project(play, &sTrials.spot, &x, &y, &w))
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, dark);
        return;
    }
    rx = Plus_Pixels(SPOT_RADIUS, w);
    if (rx > 200)
        rx = 200;
    if (rx < 4)
        rx = 4;
    ry = rx * 2 / 5 + 1;
    for (int by = 0; by < SCREEN_H; by += 2)
    {
        t = ((f32)by + 1.f - y) / ry;
        t = 1.f - t * t;
        if (t <= 0.f)
        {
            Pack_Rect(dl, 0, by, SCREEN_W, by + 2, dark);
            continue;
        }
        half = (int)(rx * sqrtf(t));
        Pack_Rect(dl, 0, by, (int)x - half, by + 2, dark);
        Pack_Rect(dl, (int)x + half + 1, by, SCREEN_W, by + 2, dark);
        Pack_Rect(dl, (int)x - half, by, (int)x + half + 1, by + 2, light);
    }
}

static void Trials_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_SEARCHLIGHT))
        Trials_DrawSearchlight(play, dl);
    if (Pack_Running(CHAOS_RED_LIGHT))
        Trials_DrawLight(dl);
    if (Pack_Running(CHAOS_BUTTON_MASH))
        Trials_DrawMash(dl);
    else if (Pack_Running(CHAOS_BALANCE_BEAM))
        Trials_DrawBalance(dl);
    else if (Pack_Running(CHAOS_QUICK_DRAW))
        Trials_DrawQuickDraw(dl);
    else if (Pack_Running(CHAOS_BOMB_DEFUSE))
        Trials_DrawDefuse(dl);
    else if (Pack_Running(CHAOS_STARING_CONTEST))
        Trials_DrawStare(dl);
}

static int Trials_WantsLink(void)
{
    return Pack_Running(CHAOS_BALANCE_BEAM) && !sTrials.fallen && sTrials.state == GAME_PLAYING;
}

/* Balance Beam: he leans */
static void Trials_LinkMatrix(Actor* link, PlayState* play)
{
    Matrix_RotateZF(sTrials.tilt * (M_PI / 180.f), MTXMODE_APPLY);
}

/*
 * The hooks
 */
static int Trials_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_BALANCE_BEAM:
    case CHAOS_STARING_CONTEST:
        return link && Pack_Standing(link);
    }
    return 1;
}

static void Trials_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BUTTON_MASH:
    case CHAOS_BALANCE_BEAM:
    case CHAOS_QUICK_DRAW:
    case CHAOS_BOMB_DEFUSE:
    case CHAOS_STARING_CONTEST:
        sTrials.state = GAME_PLAYING;
        sTrials.won = 0;
        sTrials.frames = 0;
        break;
    }
    switch (effect)
    {
    case CHAOS_BUTTON_MASH:
        sTrials.mash = 0.f;
        break;
    case CHAOS_BALANCE_BEAM:
        sTrials.tilt = Pack_Rand(2) ? 4.f : -4.f;
        sTrials.tiltSpeed = 0.f;
        sTrials.fallen = 0;
        break;
    case CHAOS_QUICK_DRAW:
        sTrials.drawAt = FPS + FPS / 2 + Pack_Rand(5 * FPS / 2);
        break;
    case CHAOS_BOMB_DEFUSE:
        for (int i = 0; i < CODE_LENGTH; ++i)
            sTrials.code[i] = (u8)Pack_Rand(ARRAY_COUNT(kButtonMasks));
        sTrials.codeDone = 0;
        PlaySound(SFX_FUSE);
        break;
    case CHAOS_STARING_CONTEST:
        PlaySound(SFX_FOUND);
        break;
    case CHAOS_RED_LIGHT:
        sTrials.red = 0;
        sTrials.lightLeft = 3 * FPS;
        sTrials.lightFrames = 0;
        PlaySound(SFX_DECIDE);
        break;
    case CHAOS_SEARCHLIGHT:
        sTrials.spotSet = 0;
        sTrials.spotWait = FPS;
        sTrials.spotHit = 0;
        break;
    }
}

static void Trials_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BALANCE_BEAM:
        sTrials.tilt = 0.f;
        sTrials.fallen = 0;
        break;
    case CHAOS_SEARCHLIGHT:
        sTrials.spotSet = 0;
        break;
    }
}

static void Trials_NewScene(void)
{
    sTrials.spotSet = 0;
}

const PlusPart kPlusTrials = {
    Trials_CanPick,
    Trials_Start,
    Trials_End,
    NULL,
    Trials_Update,
    Trials_NewScene,
    NULL,
    NULL,
    Trials_DrawHud,
    Trials_WantsLink,
    Trials_LinkMatrix,
    NULL,
};
