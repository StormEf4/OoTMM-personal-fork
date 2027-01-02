/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): challenges and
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

static const char* const kButtonNames[] = { ART_A, ART_B, ART_CUP, ART_CDOWN, ART_CLEFT, ART_CRIGHT };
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
    Pack_Hold();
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
    Pack_Hold();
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
    PlaySound(SFX_FUSE);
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
    Pack_Hold();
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
    f32 r;

    /* The controller's own button. Pressed already: dark; the one to press:
     * bigger, in a pulsing light */
    r = 10.f;
    if (state == 2)
    {
        r = 12.f + Math_SinS((s16)(gChaosState.ticks * 0x1400));
        Art_Glow(dl, x, y, 25, 0xfff0b0a0);
        Art_Ring(dl, x, y, r + 3.f, 1.5f, 0xffffffd0);
    }
    Art_Button(dl, kButtonNames[b], x, y, r, state == 1);
}

static void Trials_DrawMash(Gfx** dl)
{
    /* A steel plate, the button's socket and its red ring */
    static const ArtPiece kSocket[] = {
        { ART_OVAL, 0, 2, 31, 29, { 0x00000070 } },
        { ART_SHADED + ART_KNOB, 0, 0, 31, 31, { 0x70747cff } },
        { ART_OVAL, 0, 0, 26, 26, { 0x100c10ff } },
        { ART_RING, 0, 0, 26, 2, { 0xe03828ff } },
    };
    ChaosSlot* slot;
    const char* text;
    int down;
    f32 r;
    s16 a;

    text = (sTrials.state == GAME_RESULT) ? (sTrials.won ? "Nice!" : "Too slow!") : "MASH IT!";
    down = !(gChaosState.ticks & 4);
    Art_Board(dl, ART_STEEL, 64, 74, 256, 170, 0x4c5488f0, 0x1c1c38f0, 0xc0c8ffff);
    for (int i = 0; i < 4; ++i)
        Art_Screw(dl, (i & 1) ? 248 : 72, (i & 2) ? 162 : 82, 2.6f);
    Art_Mark(dl, 160, 86, text, 0xffe060ff, 20.f, ART_TITLE);
    Art_Pieces(dl, kSocket, ARRAY_COUNT(kSocket), 160, 122, 0.8f);
    /* The A button hammered down and springing up, light flying off it */
    r = down ? 15.f : 18.f;
    Art_Glow(dl, 160, 121, r * 2.2f, 0x60a0ffa0);
    Art_Button(dl, ART_A, 160, down ? 123 : 119, r, 0);
    if (down)
    {
        for (int i = 0; i < 8; ++i)
        {
            a = (s16)(i * 0x2000 + 0x1000);
            Art_Line(dl, 160 + Math_SinS(a) * 29, 122 + Math_CosS(a) * 26, 160 + Math_SinS(a) * 37, 122 + Math_CosS(a) * 33, 2.f, 0xffffffd0);
        }
    }
    Art_Bar(dl, 76, 147, 244, 158, sTrials.mash / 100.f, Art_Mix(0xffb030ff, 0x40e840ff, sTrials.mash / 100.f));
    slot = Pack_Slot(CHAOS_BUTTON_MASH);
    if (slot && slot->total && sTrials.state == GAME_PLAYING)
        Art_Bar(dl, 76, 161, 244, 166, (f32)slot->left / slot->total, 0xff8040ff);
}

static void Trials_DrawBalance(Gfx** dl)
{
    /* A spirit level: brass on wood, a tube of green, two marks around its middle */
    static const ArtPiece kLevel[] = {
        { ART_PANEL, -76, 16, 76, 38, { 0xa86830ff, 0x5c3010ff, 0xe0a860ff } },
        { ART_SOFT + ART_WOOD, -74, 18, 74, 36, { 0x20080060 } },
        { ART_PANEL, -62, 18, 62, 35, { 0xf0d080ff, 0x906820ff, 0x503008ff } },
        { ART_PANEL, -57, 20, 57, 33, { 0x284808ff, 0x101c04ff } },
        { ART_RAMP, -56, 21, 56, 32, { 0xb8f050ff, 0x509018ff } },
        { ART_RAMP | ART_MIRROR, 36, 21, 56, 32, { 0xff705090, 0xc0180890 } },
    };
    /* ...over its bubble: the glass, and the marks on it */
    static const ArtPiece kGlass[] = {
        { ART_RAMP, -56, 21, 56, 25, { 0xffffffa0, 0xffffff20 } },
        { ART_FILL, -56, 31, 56, 32, { 0x00000050 } },
        { ART_FILL | ART_MIRROR, 13, 20, 14, 33, { 0x102000ff } },
        { ART_FILL | ART_MIRROR, 36, 20, 37, 33, { 0x400800c0 } },
    };
    const char* text;
    int danger;
    f32 x;

    text = sTrials.fallen ? "Whoops!" : "Push " ART_STICK " against the lean!";
    danger = sTrials.tilt > 20.f || sTrials.tilt < -20.f;
    Art_Panel(dl, 74, 176, 246, 223, 0x303038e8, 0x0c0c12e8, (danger && (gChaosState.ticks & 4)) ? 0xff4040ff : 0xc0c0c8ff);
    Art_Mark(dl, 160, 187, text, 0xffffffff, 13.f, ART_SHADOW);
    Art_Pieces(dl, kLevel, ARRAY_COUNT(kLevel), 160, 180, 1.f);
    for (int i = -1; i <= 1; i += 2)
        Art_Screw(dl, 160 + i * 69, 207, 2.4f);
    /* The bubble: a light rim, a glint */
    x = 160 + sTrials.tilt / TILT_MAX * 45.f;
    Art_Oval(dl, x, 206.5f, 10.f, 5.f, 0x407010ff);
    Art_Oval(dl, x, 206, 9.f, 4.2f, danger ? 0xffc890ff : 0xe8ffa8ff);
    Art_Oval(dl, x - 3.f, 204.8f, 3.5f, 1.2f, 0xffffffff);
    Art_Pieces(dl, kGlass, ARRAY_COUNT(kGlass), 160, 180, 1.f);
}

static void Trials_DrawCowboy(Gfx** dl, int x, int y, int drawn)
{
    /* Black against the sunset, the low sun down one side of him: hat, scarf, a long coat, spurs */
    static const ArtPiece kCowboy[] = {
        { ART_OVAL, 8, 30, 34, 3, { 0x20080070 } },
        { ART_TAPER, -4, 4, 4, 25, { 0x301408ff, 0x100402ff, ART_FOOT(3, -4) } },    /* Legs, apart */
        { ART_TAPER, 4, 4, 4, 25, { 0x301408ff, 0x100402ff, ART_FOOT(3, 5) } },
        { ART_OVAL, -10, 29, 5, 2, { 0x100402ff } },
        { ART_OVAL, 11, 29, 5, 2, { 0x100402ff } },
        { ART_SHADED + ART_BALL, -13, 26, 1, 1, { 0xffd060ff } },    /* Spur */
        { ART_TAPER, -5, -12, 5, 34, { 0x3c1c10ff, 0x180804ff, ART_FOOT(5, -8) } },    /* The coat, open, blowing */
        { ART_TAPER, 6, -12, 5, 32, { 0x3c1c10ff, 0x180804ff, ART_FOOT(6, 12) } },
        { ART_TAPER, 0, -14, 9, 18, { 0x4c2414ff, 0x241008ff, ART_FOOT(7, 0) } },    /* Vest */
        { ART_RAMP, -7, 3, 7, 7, { 0x905028ff, 0x502810ff } },      /* Belt, buckle */
        { ART_SHADED + ART_COIN, 0, 5, 3, 2, { 0xffd060ff } },
        { ART_OVAL, 0, -20, 5, 7, { 0x301408ff } },     /* Head */
        { ART_FILL, 3, -23, 5, -17, { 0xd8703cc0 } },
        { ART_TAPER, 0, -15, 7, 8, { 0xd03018ff, 0x701008ff, ART_FOOT(1, 0) } },    /* Scarf */
        { ART_OVAL, 0, -26, 15, 3, { 0x200c06ff } },    /* Hat: its brim, the crown and its band */
        { ART_OVAL, 0, -27, 14, 2, { 0x48200cff } },
        { ART_TAPER, 0, -37, 5, 10, { 0x502810ff, 0x281008ff, ART_FOOT(8, 0) } },
        { ART_OVAL | ART_MIRROR, 3, -37, 3, 2, { 0x502810ff } },
        { ART_RAMP, -8, -30, 8, -28, { 0xd04820ff, 0x802010ff } },
        { ART_FILL, 13, -10, 14, 18, { 0xff9050a0 } },    /* The sun on his side */
        { ART_FILL, 7, -36, 8, -30, { 0xff9050a0 } },
    };

    Art_Pieces(dl, kCowboy, ARRAY_COUNT(kCowboy), x, y, 1.f);
    if (drawn)
    {
        /* His arm out, the revolver's barrel and drum */
        Art_Line(dl, x - 8, y - 9, x - 22, y - 8, 5.f, 0x281008ff);
        Art_Circle(dl, x - 23, y - 8, 2.6f, 0xa06040ff);
        Art_Line(dl, x - 23, y - 9, x - 22, y - 4, 3.f, 0x704020ff);
        Art_Gradient(dl, x - 37, y - 12, x - 24, y - 9.5f, 0xb0b4c0ff, 0x40444cff);
        Art_Badge(dl, ART_BALL, x - 27, y - 9.5f, 2.6f, 0x8c909cff);
        if (gChaosState.ticks & 2)
        {
            Art_Glow(dl, x - 40, y - 11, 22, 0xffa020ff);
            Art_Icon(dl, ART_SPARK, x - 40, y - 11, 18, 0xffffd0ff);
        }
        Art_Icon(dl, ART_SMOKE, x - 42, y - 17 - (int)(gChaosState.ticks & 7), 8, 0xf0e0d080);
    }
    else
    {
        /* His hand over the holster, the fingers restless */
        Art_Line(dl, x - 8, y - 9, x - 14, y, 5.f, 0x281008ff);
        Art_Line(dl, x - 14, y, x - 12, y + 7, 4.f, 0x281008ff);
        Art_Circle(dl, x - 12 + Math_SinS((s16)(gChaosState.ticks * 0x1800)) * 0.8f, y + 8, 2.4f, 0xa06040ff);
        Art_Panel(dl, x - 11, y + 6, x - 7, y + 15, 0x704020ff, 0x381808ff, 0x200c04ff);
    }
}

static void Trials_DrawQuickDraw(Gfx** dl)
{
    /* High noon has come and gone: the sun going down behind the mesas */
    static const ArtPiece kDesert[] = {
        { ART_PANEL, -104, -64, 104, 64, { 0x8c5020ff, 0x482008ff, 0xf0b860ff } },
        { ART_SOFT + ART_WOOD, -102, -62, 102, 62, { 0x20080080 } },
        { ART_FILL, -100, -60, 100, 60, { 0x200800ff } },
        { ART_RAMP, -99, -59, 99, -10, { 0x482058ff, 0xc84850ff } },
        { ART_RAMP, -99, -10, 99, 34, { 0xc84850ff, 0xffd070ff } },
        { ART_SOFT + ART_GLOW, -30, 14, 84, 66, { 0xffd070b0 } },
        { ART_SOFT + ART_GLOW, -30, 14, 40, 38, { 0xfff0a0ff } },
        { ART_OVAL, -30, 14, 19, 19, { 0xfffce0ff } },
        { ART_SOFT + ART_SMOKE, 40, -30, 44, 6, { 0xff907090 } },    /* Clouds, lit from below */
        { ART_SOFT + ART_SMOKE, 62, -25, 30, 5, { 0xffc09080 } },
        { ART_SOFT + ART_SMOKE, -72, -40, 36, 5, { 0xe0608080 } },
        { ART_FILL, -49, 17, -11, 18, { 0xf07848a0 } },    /* Bands of haze across the sun */
        { ART_FILL, -48, 22, -12, 24, { 0xf07848c0 } },
        { ART_TAPER, 34, 20, 20, 14, { 0xc06058ff, 0xd07858ff, ART_FOOT(26, 0) } },    /* Far mesas, then near ones */
        { ART_TAPER, -4, 26, 14, 8, { 0xc06058ff, 0xd07858ff, ART_FOOT(20, 0) } },
        { ART_TAPER, -72, 4, 13, 30, { 0x984038ff, 0x6c2828ff, ART_FOOT(19, 0) } },
        { ART_TAPER, -86, 16, 10, 18, { 0x883830ff, 0x602424ff, ART_FOOT(16, 0) } },
        { ART_FILL, -61, 5, -59, 30, { 0xe8805880 } },
        { ART_TAPER, 78, 10, 14, 24, { 0x984038ff, 0x6c2828ff, ART_FOOT(20, 0) } },
        { ART_RAMP, -99, 34, 99, 59, { 0xe09850ff, 0x6c3018ff } },
        { ART_FILL, -99, 34, 99, 35, { 0xffe0a0ff } },
        { ART_SOFT + ART_GLOW, -30, 36, 60, 10, { 0xffe8a0a0 } },
        { ART_OVAL, -44, 50, 14, 2, { 0x60280ca0 } },
        { ART_OVAL, 30, 45, 9, 1, { 0x60280ca0 } },
        { ART_OVAL, -76, 47, 14, 2, { 0x40180890 } },     /* A cactus, its arms round */
        { ART_PANEL, -81, 20, -74, 47, { 0x386038ff, 0x183018ff } },
        { ART_PANEL, -88, 31, -79, 35, { 0x305430ff, 0x204020ff } },
        { ART_PANEL, -89, 24, -85, 35, { 0x386038ff, 0x284828ff } },
        { ART_PANEL, -76, 34, -67, 38, { 0x305430ff, 0x204020ff } },
        { ART_PANEL, -70, 26, -66, 38, { 0x386038ff, 0x284828ff } },
        { ART_FILL, -75, 22, -74, 44, { 0xffb06090 } },
    };
    const char* text;
    int drawn;
    f32 x;

    Art_Pieces(dl, kDesert, ARRAY_COUNT(kDesert), 160, 120, 1.f);
    /* A tumbleweed rolls through */
    x = 64 + (gChaosState.ticks * 2) % 260;
    if (x < 250.f)
    {
        f32 hop = fabsf(Math_SinS((s16)(gChaosState.ticks * 0x900))) * 6.f;

        Art_Oval(dl, x, 172, 6, 1.5f, 0x40180870);
        for (int i = 0; i < 3; ++i)
            Art_Ring(dl, x + (i - 1) * 1.5f, 166 - hop + (i & 1), 5.f - i * 0.8f, 1.f, i ? 0x704020ff : 0xb07838ff);
    }
    drawn = (sTrials.state == GAME_PLAYING && sTrials.frames >= sTrials.drawAt + DRAW_REACTION) || (sTrials.state == GAME_RESULT && !sTrials.won);
    Trials_DrawCowboy(dl, 214, 136, drawn);
    if (sTrials.state == GAME_RESULT)
        text = sTrials.won == 1 ? "Fastest hand in Hyrule!" : sTrials.won == 2 ? "Too early!" : "Too slow, partner.";
    else if (sTrials.frames >= sTrials.drawAt)
    {
        Art_Glow(dl, 160, 96, 90, 0xffffff70);
        Plus_BigCentered(dl, 78, "DRAW!", (gChaosState.ticks & 2) ? 0xff2020ff : 0xffffffff, 3);
        return;
    }
    else
        text = "Press " ART_B " when it says DRAW...";
    Art_Mark(dl, 160, 71, text, 0xffffffff, 14.f, ART_OUTLINE);
}

static void Trials_DrawDefuse(Gfx** dl)
{
    /* A steel case, warning stripes along its top, the bomb set into it with
     * its clock, four terminals */
    static const ArtPiece kCase[] = {
        { ART_PANEL, -122, -72, 122, 72, { 0x888c98ff, 0x3c3e48ff, 0xd8dce4ff } },
        { ART_SOFT + ART_STEEL, -120, -70, 120, 70, { 0x00000060 } },
        { ART_PANEL, -112, -62, 112, 22, { 0x3c4048ff, 0x1c1e24ff, 0x101014ff } },
        { ART_SOFT + ART_STEEL, -110, -60, 110, 20, { 0x00000050 } },
        { ART_FILL, -110, -60, 110, -54, { 0x18181cff } },
        { ART_OVAL, 0, -20, 42, 38, { 0x00000070 } },
        { ART_SHADED + ART_BALL, 0, -24, 35, 35, { 0x384068ff } },
        { ART_PANEL, -8, -64, 8, -55, { 0xc0c8d8ff, 0x505868ff, 0x202430ff } },
        { ART_PANEL, -25, -38, 25, -12, { 0x9098a8ff, 0x484c58ff, 0x181c24ff } },
        { ART_PANEL, -22, -35, 22, -15, { 0x100404ff, 0x280808ff, 0x080404ff } },
    };
    static const u32 kWires[] = { 0xe83028ff, 0x3878f0ff, 0xf0c828ff, 0x38b848ff };
    ChaosSlot* slot;
    char buf[4];
    const char* text;
    int sec;
    f32 x;
    f32 y;
    f32 px;
    f32 py;
    f32 k;

    Pack_FullScreen(NULL);
    Art_Pieces(dl, kCase, ARRAY_COUNT(kCase), 160, 122, 1.f);
    for (int i = 0; i < 18; ++i)
        Art_Taper(dl, 58 + i * 12, 62, 3, 3, 6, -5, 0xf0c020ff, 0xc08810ff);
    for (int i = 0; i < 4; ++i)
    {
        Art_Screw(dl, (i & 1) ? 276 : 44, (i & 2) ? 188 : 56, 3.2f);
        /* A wire from its terminal, sagging to the bomb: dark below, a light along it */
        x = (i & 1) ? 246 : 74;
        y = (i & 2) ? 122 : 84;
        Art_Badge(dl, ART_KNOB, x, y, 7, 0xd8b868ff);
        px = x;
        py = y;
        for (int j = 1; j <= 5; ++j)
        {
            f32 nx;
            f32 ny;

            k = j / 5.f;
            nx = x + ((i & 1 ? 186.f : 134.f) - x) * k;
            ny = y + (((i & 2) ? 103.f : 95.f) - y) * k + 14.f * k * (1.f - k) * 2.f;
            Art_Line(dl, px, py + 1.f, nx, ny + 1.f, 4.f, 0x00000060);
            Art_Line(dl, px, py, nx, ny, 3.2f, kWires[i]);
            Art_Line(dl, px, py - 0.8f, nx, ny - 0.8f, 0.9f, Art_Shade(kWires[i], 0.6f));
            px = nx;
            py = ny;
        }
    }
    /* The fuse burns */
    Art_Line(dl, 160, 58, 163, 51, 2.6f, 0xc8a868ff);
    Art_Glow(dl, 164, 49, 15, 0xff8020c0);
    Art_Icon(dl, ART_SPARK, 164, 49, (gChaosState.ticks & 2) ? 14 : 9, 0xffe880ff);
    /* The clock's red digits, the dark segments of an 88 behind them */
    slot = Pack_Slot(CHAOS_BOMB_DEFUSE);
    sec = slot ? (slot->left + FPS - 1) / FPS : 0;
    if (sec > 99)
        sec = 99;
    buf[0] = '0' + sec / 10;
    buf[1] = '0' + sec % 10;
    buf[2] = 0;
    Art_Glow(dl, 160, 97, 28, 0xff202080);
    Art_Mark(dl, 160, 97, buf, 0xff4030ff, 21.f, ART_SHINE);
    Art_Lamp(dl, 201, 78, 4.f, 0xff3020ff, gChaosState.ticks & 8);
    if (sTrials.state == GAME_RESULT)
    {
        Plus_BigCentered(dl, 144, sTrials.won ? "Defused!" : "BOOM", sTrials.won ? 0x50ff50ff : 0xff4040ff, 2);
        return;
    }
    text = "Enter the code:";
    Art_Mark(dl, 160, 154, text, 0xffffffff, 13.f, ART_SHADOW);
    Art_Panel(dl, 45, 161, 275, 187, 0x101014ff, 0x24262cff, 0x787c88ff);
    for (int i = 0; i < CODE_LENGTH; ++i)
        Trials_DrawButton(dl, 62 + i * 28, 174, sTrials.code[i], (i < sTrials.codeDone) ? 1 : (i == sTrials.codeDone) ? 2 : 0);
}

static void Trials_DrawStare(Gfx** dl)
{
    /* A face, staring right at him: round and shiny, its eyes wide and veined, sweat on its brow */
    static const ArtPiece kFace[] = {
        { ART_OVAL, 3, 6, 53, 52, { 0x00000060 } },
        { ART_SHADED + ART_BALL, 0, 0, 52, 52, { 0xffa81cff } },
        { ART_OVAL, -2, -3, 47, 46, { 0xffcc30a0 } },
        { ART_SOFT + ART_GLOW, -18, -28, 26, 18, { 0xffffc090 } },
        { ART_SOFT + ART_GLOW, 0, 36, 40, 20, { 0xd0681080 } },
        { ART_OVAL | ART_MIRROR, 20, -10, 16, 17, { 0x90480cff } },
        { (ART_SHADED + ART_BALL) | ART_MIRROR, 20, -12, 15, 16, { 0xffffffff } },
        { ART_OVAL | ART_MIRROR, 20, -12, 14, 14, { 0xffffffe0 } },
        { (ART_SOFT + ART_GLOW) | ART_MIRROR, 31, -8, 9, 12, { 0xff404090 } },
        { (ART_SOFT + ART_GLOW) | ART_MIRROR, 11, -6, 7, 9, { 0xff404060 } },
        { ART_OVAL, 0, 24, 21, 5, { 0x501c04ff } },     /* Its teeth clenched */
        { ART_RAMP, -18, 21, 18, 27, { 0xffffffff, 0xd0c8c0ff } },
        { ART_FILL, -18, 24, 18, 25, { 0x501c0490 } },
        { ART_FILL | ART_MIRROR, 5, 21, 6, 27, { 0x501c0490 } },
        { ART_FILL | ART_MIRROR, 11, 21, 12, 27, { 0x501c0490 } },
    };
    static const ArtPiece kPupil[] = {
        { ART_SHADED + ART_BALL, 0, 0, 7, 7, { 0x4890f0ff } },
        { ART_OVAL, 0, 0, 4, 4, { 0x000000ff } },
        { ART_OVAL, -3, -3, 2, 2, { 0xffffffff } },
    };
    const char* text;
    f32 px;
    f32 y;
    int left;

    px = (gChaosState.ticks & 32) ? 1.f : -1.f;
    if (gChaosState.ticks & 1)
        px += 0.4f;
    Art_Pieces(dl, kFace, ARRAY_COUNT(kFace), 160, 110, 1.f);
    for (int s = -1; s <= 1; s += 2)
    {
        /* Little red veins, the pupil, a brow drawn down */
        for (int i = 0; i < 3; ++i)
            Art_Line(dl, 160 + s * 33, 94 + i * 5, 160 + s * (27 - (i & 1) * 2), 95 + i * 4, 0.9f, 0xe03030c0);
        Art_Pieces(dl, kPupil, ARRAY_COUNT(kPupil), 160 + s * 20 + px, 100, 1.f);
        Art_Line(dl, 160 + s * 7, 87, 160 + s * 32, 79, 5.f, 0x703808ff);
        Art_Line(dl, 160 + s * 8, 86, 160 + s * 31, 78, 1.6f, 0xa86020ff);
    }
    y = (gChaosState.ticks % 60) * 0.6f;
    Art_Oval(dl, 194, 72 + y, 2.6f, 3.8f, 0x90d8ffe0);
    Art_Triangle(dl, 194, 66 + y, 2.2f, 5, 0x90d8ffe0);
    Art_Circle(dl, 193, 72 + y, 0.9f, 0xffffffff);
    if (sTrials.state == GAME_RESULT)
        text = sTrials.won ? "You win. I blinked." : "You moved!";
    else if (sTrials.frames <= STARE_GRACE)
        text = "Staring contest! Don't touch anything...";
    else
    {
        left = STARE_GRACE + STARE_TIME - sTrials.frames;
        Art_Bar(dl, 104, 170, 216, 180, (f32)left / STARE_TIME, 0xffe060ff);
        return;
    }
    Art_Mark(dl, 160, 175, text, 0xffffffff, 14.f, ART_OUTLINE);
}

static void Trials_DrawLight(Gfx** dl)
{
    /* A traffic light: its housing, the hoods over its lamps */
    static const ArtPiece kHousing[] = {
        { ART_PANEL, -4, 28, 4, 36, { 0x70747cff, 0x34363cff, 0x18181cff } },
        { ART_PANEL, -17, -28, 17, 30, { 0x5c6068ff, 0x1c1e24ff, 0x0c0c10ff } },
        { ART_SOFT + ART_STEEL, -15, -26, 15, 28, { 0x00000050 } },
        { ART_OVAL, 0, -13, 12, 12, { 0x08080cff } },
        { ART_OVAL, 0, 14, 12, 12, { 0x08080cff } },
    };
    u32 color;

    color = sTrials.red ? 0xff2818ff : 0x28ff48ff;
    Art_Pieces(dl, kHousing, ARRAY_COUNT(kHousing), 160, 88, 1.f);
    Art_Lamp(dl, 160, 102, 9.f, 0x28ff48ff, !sTrials.red);
    Art_Lamp(dl, 160, 76, 9.f, 0xff2818ff, sTrials.red);
    for (int i = 0; i < 2; ++i)
        Art_Taper(dl, 160, 63 + i * 26, 9, 13, 5, 0, 0x50545cff, 0x202228ff);
    if (sTrials.lightFrames < FPS)
        Plus_BigCentered(dl, 126, sTrials.red ? "RED LIGHT" : "GREEN LIGHT", color, 2);
}

/* The dark all around the spot, band by band */
static void Trials_DrawSearchlight(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    f32 rx;
    f32 ry;

    if (!sTrials.spotSet || !Pack_Project(play, &sTrials.spot, &x, &y, &w))
    {
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000010a8);
        return;
    }
    rx = Plus_Pixels(SPOT_RADIUS, w);
    if (rx > 200.f)
        rx = 200.f;
    if (rx < 4.f)
        rx = 4.f;
    ry = rx * 0.4f + 1.f;
    /* Night around the pool of light, its edge a little softer, brightest in
     * its middle; red once it has him */
    Art_Dark(dl, x, y, rx * 1.35f, ry * 1.35f, 0x000010b0);
    Art_Oval(dl, x, y, rx, ry, sTrials.spotHit ? 0xff303048 : 0xfff8c028);
    for (int i = 0; i < 2; ++i)
        Art_Glow(dl, x, y, ry * (1.f + i), sTrials.spotHit ? 0xff606050 : 0xfffce050);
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

const ChaosPart kPlusTrials = {
    .canPick    = Trials_CanPick,
    .start      = Trials_Start,
    .end        = Trials_End,
    .update     = Trials_Update,
    .newScene   = Trials_NewScene,
    .drawHud    = Trials_DrawHud,
    .wantsLink  = Trials_WantsLink,
    .linkMatrix = Trials_LinkMatrix,
};
