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
    f32 size;

    /* The game's own button. Pressed already: dim; the one to press: bigger,
     * in a pulsing light */
    size = 22.f;
    if (state == 2)
    {
        size = 26.f + Math_SinS((s16)(gChaosState.ticks * 0x1400)) * 2.f;
        Art_Glow(dl, x, y, 24, 0xffffff90);
        Art_Ring(dl, x, y, 15, 2, 0xffffffc0);
    }
    Art_Text(dl, x - Art_TextWidth(kButtonNames[b], size) * 0.5f, y - size * 0.5f, kButtonNames[b], state == 1 ? 0xffffff48 : 0xffffffff, size, state == 1 ? 0 : ART_SHADOW);
}

static void Trials_DrawMash(Gfx** dl)
{
    ChaosSlot* slot;
    const char* text;
    f32 size;

    text = (sTrials.state == GAME_RESULT) ? (sTrials.won ? "Nice!" : "Too slow!") : "MASH IT!";
    Art_Panel(dl, 64, 74, 256, 166, 0x3a3a70f0, 0x14142cf0, 0xb0b8ffff);
    Art_Text(dl, 160 - Art_TextWidth(text, 18.f) * 0.5f, 78, text, 0xffe060ff, 18.f, ART_TITLE);
    /* The A button, jumping, light flying off it */
    size = (gChaosState.ticks & 4) ? 40.f : 33.f;
    Art_Glow(dl, 160, 118, size, 0x60a0ff90);
    if (gChaosState.ticks & 4)
        Art_Ring(dl, 160, 118, 26, 2, 0xffffff80);
    Art_Text(dl, 160 - Art_TextWidth(ART_A, size) * 0.5f, 118 - size * 0.5f, ART_A, 0xffffffff, size, ART_SHADOW);
    Art_Bar(dl, 76, 141, 244, 153, sTrials.mash / 100.f, 0x40e040ff);
    slot = Pack_Slot(CHAOS_BUTTON_MASH);
    if (slot && slot->total && sTrials.state == GAME_PLAYING)
        Art_Bar(dl, 76, 156, 244, 161, (f32)slot->left / slot->total, 0xff8040ff);
}

static void Trials_DrawBalance(Gfx** dl)
{
    /* A dial: red at its ends, green in the middle */
    static const ArtPiece kDial[] = {
        { ART_PANEL, -72, 18, 72, 32, { 0x101014ff, 0x303038ff, 0x808088ff } },
        { ART_RAMP | ART_MIRROR, 50, 20, 70, 30, { 0xff6050ff, 0xb01810ff } },
        { ART_RAMP | ART_MIRROR, 22, 20, 50, 30, { 0xffd848ff, 0xc08010ff } },
        { ART_RAMP, -22, 20, 22, 30, { 0x70f070ff, 0x189028ff } },
        { ART_FILL, -1, 20, 1, 30, { 0xffffffc0 } },
        { ART_FILL | ART_MIRROR, 21, 20, 22, 30, { 0x00000060 } },
        { ART_FILL | ART_MIRROR, 49, 20, 50, 30, { 0x00000060 } },
    };
    const char* text;
    int danger;
    f32 x;

    text = sTrials.fallen ? "Whoops!" : "Push " ART_STICK " against the lean!";
    danger = sTrials.tilt > 20.f || sTrials.tilt < -20.f;
    Art_Panel(dl, 74, 176, 246, 222, 0x303038e8, 0x0c0c12e8, (danger && (gChaosState.ticks & 4)) ? 0xff4040ff : 0xc0c0c8ff);
    Art_Text(dl, 160 - Art_TextWidth(text, 13.f) * 0.5f, 179, text, 0xffffffff, 13.f, ART_SHADOW);
    Art_Pieces(dl, kDial, ARRAY_COUNT(kDial), 160, 180, 1.f);
    /* The needle */
    x = 160 + sTrials.tilt / TILT_MAX * 68.f;
    Art_Fill(dl, x - 1.5f, 197, x + 2.5f, 214, 0x00000080);
    Art_Triangle(dl, x, 205, 6, -10, 0xffffffff);
    Art_Fill(dl, x - 1, 200, x + 1, 212, 0xffffffff);
}

static void Trials_DrawCowboy(Gfx** dl, int x, int y, int drawn)
{
    /* Black against the sunset, a red light down his side */
    static const ArtPiece kCowboy[] = {
        { ART_OVAL, 0, 29, 22, 3, { 0x20080080 } },
        { ART_OVAL, 0, -28, 14, 3, { 0x180804ff } },    /* Hat */
        { ART_PANEL, -7, -39, 7, -28, { 0x281008ff, 0x180804ff } },
        { ART_FILL, -7, -31, 7, -29, { 0x902810ff } },
        { ART_OVAL, 0, -21, 6, 7, { 0x180804ff } },     /* Head, scarf */
        { ART_TRIANGLE, 0, -8, 7, -7, { 0xa02010ff } },
        { ART_TRIANGLE, 0, -22, 14, 34, { 0x180804ff } },   /* The coat, flaring */
        { ART_PANEL, -10, -14, 10, 4, { 0x201008ff, 0x180804ff } },
        { ART_FILL, -9, 4, 9, 7, { 0x603018ff } },      /* Belt, buckle */
        { ART_FILL, -2, 4, 2, 7, { 0xffd060ff } },
        { ART_FILL, -8, 10, -3, 28, { 0x180804ff } },   /* Legs, boots */
        { ART_FILL, 3, 10, 8, 28, { 0x180804ff } },
        { ART_FILL, -11, 26, -3, 29, { 0x100402ff } },
        { ART_FILL, 1, 26, 9, 29, { 0x100402ff } },
        { ART_FILL, 8, -12, 10, 3, { 0xff704080 } },
    };

    Art_Pieces(dl, kCowboy, ARRAY_COUNT(kCowboy), x, y, 1.f);
    if (drawn)
    {
        Art_Line(dl, x - 8, y - 10, x - 22, y - 9, 5.f, 0x180804ff);
        Art_Fill(dl, x - 34, y - 13, x - 22, y - 9, 0x404048ff);
        Art_Fill(dl, x - 25, y - 10, x - 21, y - 4, 0x603018ff);
        if (gChaosState.ticks & 2)
        {
            Art_Glow(dl, x - 38, y - 11, 16, 0xffa020ff);
            Art_Icon(dl, ART_SPARK, x - 38, y - 11, 14, 0xffffc0ff);
        }
    }
    else
        Art_Line(dl, x - 9, y - 10, x - 13, y + 5, 5.f, 0x180804ff);
}

static void Trials_DrawQuickDraw(Gfx** dl)
{
    /* High noon has come and gone: the sun going down behind the mesas */
    static const ArtPiece kDesert[] = {
        { ART_PANEL, -104, -64, 104, 64, { 0x301008ff, 0x301008ff, 0xe0a050ff } },
        { ART_RAMP, -101, -61, 101, 0, { 0x702860ff, 0xf06030ff } },
        { ART_RAMP, -101, 0, 101, 34, { 0xf06030ff, 0xffc860ff } },
        { ART_SOFT + ART_GLOW, -30, 18, 62, 56, { 0xffe080c0 } },
        { ART_OVAL, -30, 16, 19, 19, { 0xfff0a0ff } },
        { ART_RAMP, -86, 6, -58, 34, { 0xa84038ff, 0x803028ff } },
        { ART_RAMP, -92, 18, -50, 34, { 0xa84038ff, 0x803028ff } },
        { ART_RAMP, 66, 14, 90, 34, { 0xa84038ff, 0x803028ff } },
        { ART_RAMP, -101, 34, 101, 61, { 0xd88848ff, 0x7c3c20ff } },
        { ART_FILL, -101, 34, 101, 35, { 0xffd890ff } },
        { ART_FILL, -72, 26, -69, 46, { 0x204020ff } },     /* A cactus */
        { ART_FILL, -78, 34, -72, 36, { 0x204020ff } },
        { ART_FILL, -78, 29, -76, 36, { 0x204020ff } },
        { ART_FILL, -69, 37, -63, 39, { 0x204020ff } },
        { ART_FILL, -65, 31, -63, 39, { 0x204020ff } },
    };
    const char* text;
    int drawn;

    Art_Pieces(dl, kDesert, ARRAY_COUNT(kDesert), 160, 120, 1.f);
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
    Art_Text(dl, 160 - Art_TextWidth(text, 14.f) * 0.5f, 64, text, 0xffffffff, 14.f, ART_OUTLINE);
}

static void Trials_DrawDefuse(Gfx** dl)
{
    /* A steel case with its screws and warning stripes, the bomb set into it,
     * wires to its clock */
    static const ArtPiece kCase[] = {
        { ART_PANEL, -122, -72, 122, 72, { 0x70747cff, 0x34363cff, 0xc0c4ccff } },
        { ART_PANEL, -116, -66, 116, 66, { 0x4c5058ff, 0x26282eff } },
        { ART_OVAL | ART_MIRROR, 110, -60, 3, 3, { 0xb0b4bcff } },
        { ART_OVAL | ART_MIRROR, 110, 60, 3, 3, { 0xb0b4bcff } },
        { ART_FILL | ART_MIRROR, 108, -61, 113, -60, { 0x202228ff } },
        { ART_FILL | ART_MIRROR, 108, 59, 113, 60, { 0x202228ff } },
        { ART_OVAL, 0, -24, 40, 36, { 0x00000060 } },
        { ART_OVAL, 0, -26, 33, 33, { 0x0c1020ff } },
        { ART_OVAL, -2, -28, 30, 30, { 0x242c4cff } },
        { ART_SOFT + ART_GLOW, -12, -40, 18, 16, { 0xa0b0ffb0 } },
        { ART_PANEL, -7, -64, 7, -56, { 0xa0a8b8ff, 0x505868ff } },
        { ART_FILL, -1, -70, 2, -62, { 0xc8a868ff } },
        { ART_PANEL, -22, -36, 22, -14, { 0x080404ff, 0x180808ff, 0x707480ff } },
    };
    ChaosSlot* slot;
    char buf[4];
    const char* text;
    int sec;

    Pack_FullScreen(NULL);
    Art_Pieces(dl, kCase, ARRAY_COUNT(kCase), 160, 122, 1.f);
    for (int i = 0; i < 4; ++i)
    {
        Art_Circle(dl, (i & 1) ? 240 : 80, (i & 2) ? 105 : 80, 6, 0x14161cff);
        Art_Circle(dl, (i & 1) ? 240 : 80, (i & 2) ? 105 : 80, 4, 0xd0b060ff);
    }
    Art_Line(dl, 138, 96, 80, 80, 3.f, 0xd02020ff);
    Art_Line(dl, 138, 100, 80, 105, 3.f, 0x2060d0ff);
    Art_Line(dl, 182, 96, 240, 80, 3.f, 0xe0c020ff);
    Art_Line(dl, 182, 100, 240, 105, 3.f, 0x30a040ff);
    Art_Glow(dl, 161, 50, 12, 0xff8020c0);
    Art_Icon(dl, ART_SPARK, 161, 50, (gChaosState.ticks & 2) ? 13 : 9, 0xffe880ff);
    /* The clock's red digits */
    slot = Pack_Slot(CHAOS_BOMB_DEFUSE);
    sec = slot ? (slot->left + FPS - 1) / FPS : 0;
    if (sec > 99)
        sec = 99;
    buf[0] = '0' + sec / 10;
    buf[1] = '0' + sec % 10;
    buf[2] = 0;
    Art_Glow(dl, 160, 97, 26, 0xff202070);
    Art_Text(dl, 160 - Art_TextWidth(buf, 20.f) * 0.5f, 87, buf, 0xff3828ff, 20.f, ART_SHINE);
    if (sTrials.state == GAME_RESULT)
    {
        Plus_BigCentered(dl, 144, sTrials.won ? "Defused!" : "BOOM", sTrials.won ? 0x50ff50ff : 0xff4040ff, 2);
        return;
    }
    text = "Enter the code:";
    Art_Text(dl, 160 - Art_TextWidth(text, 13.f) * 0.5f, 132, text, 0xffffffff, 13.f, ART_SHADOW);
    Art_Panel(dl, 45, 149, 275, 181, 0x141418ff, 0x24262cff, 0x60646cff);
    for (int i = 0; i < CODE_LENGTH; ++i)
        Trials_DrawButton(dl, 62 + i * 28, 165, sTrials.code[i], (i < sTrials.codeDone) ? 1 : (i == sTrials.codeDone) ? 2 : 0);
}

static void Trials_DrawStare(Gfx** dl)
{
    /* A face, staring right at him: shiny, its eyes wide and veined */
    static const ArtPiece kFace[] = {
        { ART_OVAL, 3, 5, 52, 52, { 0x00000060 } },
        { ART_OVAL, 0, 0, 52, 52, { 0xb06c10ff } },
        { ART_OVAL, 0, -1, 50, 50, { 0xf0b028ff } },
        { ART_OVAL, 0, -4, 46, 45, { 0xffd850ff } },
        { ART_SOFT + ART_GLOW, -14, -28, 34, 24, { 0xffffd0c0 } },
        { ART_SOFT + ART_GLOW, 0, 40, 44, 22, { 0xc06010a0 } },
        { ART_OVAL | ART_MIRROR, 20, -11, 15, 16, { 0x905010ff } },
        { ART_OVAL | ART_MIRROR, 20, -12, 14, 15, { 0xffffffff } },
        { ART_SOFT + ART_GLOW, -31, -8, 7, 9, { 0xff404070 } },
        { ART_SOFT + ART_GLOW, 31, -8, 7, 9, { 0xff404070 } },
        { ART_PANEL, -20, 21, 20, 26, { 0x602008ff, 0x803010ff } },
        { ART_FILL | ART_MIRROR, 20, 19, 22, 23, { 0x602008ff } },
    };
    static const ArtPiece kPupil[] = {
        { ART_OVAL, 0, 0, 7, 7, { 0x3870c0ff } },
        { ART_OVAL, 0, 0, 4, 4, { 0x000000ff } },
        { ART_OVAL, -3, -3, 2, 2, { 0xffffffff } },
    };
    const char* text;
    int px;
    int left;

    px = (gChaosState.ticks & 32) ? 1 : -1;
    Art_Pieces(dl, kFace, ARRAY_COUNT(kFace), 160, 110, 1.f);
    for (int s = -1; s <= 1; s += 2)
    {
        Art_Pieces(dl, kPupil, ARRAY_COUNT(kPupil), 160 + s * 20 + px, 100, 1.f);
        Art_Line(dl, 160 + s * 8, 86, 160 + s * 32, 80, 4.f, 0x804008ff);
    }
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
    Art_Text(dl, 160 - Art_TextWidth(text, 14.f) * 0.5f, 168, text, 0xffffffff, 14.f, ART_OUTLINE);
}

static void Trials_DrawLight(Gfx** dl)
{
    /* A traffic light: its housing, a hood over each lamp */
    static const ArtPiece kHousing[] = {
        { ART_PANEL, -15, -26, 15, 28, { 0x484c54ff, 0x181a20ff, 0x08080cff } },
        { ART_OVAL, 0, -12, 11, 11, { 0x08080cff } },
        { ART_OVAL, 0, 13, 11, 11, { 0x08080cff } },
    };
    u32 color;
    int y;

    color = sTrials.red ? 0xff2818ff : 0x28ff48ff;
    y = sTrials.red ? 76 : 101;
    Art_Pieces(dl, kHousing, ARRAY_COUNT(kHousing), 160, 88, 1.f);
    Art_Circle(dl, 160, 76, 9, 0x481010ff);
    Art_Circle(dl, 160, 101, 9, 0x104818ff);
    Art_Glow(dl, 160, y, 34, (color & 0xffffff00) | 0x90);
    Art_Circle(dl, 160, y, 9, color);
    Art_Glow(dl, 157, y - 3, 8, 0xffffffd0);
    if (sTrials.lightFrames < FPS)
        Plus_BigCentered(dl, 122, sTrials.red ? "RED LIGHT" : "GREEN LIGHT", color, 2);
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
    Art_Spot(dl, x, y, rx * 1.08f, ry * 1.08f, 0x00001080);
    Art_Spot(dl, x, y, rx, ry, 0x00001060);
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
