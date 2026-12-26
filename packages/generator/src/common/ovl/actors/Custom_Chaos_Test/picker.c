/*
 * Fork: Chaos Test Mode ("Chaos Test Mode" next to Chaos Mode in the app): the
 * timer never picks an effect on its own, and holding L opens a list of every
 * effect, to run any one of them (even one switched off on the Chaos page) and
 * end them.
 *
 * A pack like the effects' (chaos_pack.h), in the ROM and in memory only when
 * the mode is on. The module (chaos.c) calls its hooks itself: update before
 * the game and the effects read the pad, drawUnder under the list on the
 * screen, drawHud over it.
 */
#include "../Custom_Chaos/chaos_pack.h"

#define PICKER_BUTTONS  (L_TRIG | A_BUTTON | B_BUTTON | PICKER_PAD)
#define PICKER_PAD      (U_JPAD | D_JPAD | L_JPAD | R_JPAD)
#define PICKER_NOTE     (2 * FPS)       /* How long "Started" / "Can't run here now" shows */
#define PICKER_FIRST    8               /* A D-pad direction held: frames to the first repeat... */
#define PICKER_AGAIN    2               /* ...and between the next ones */
#define PICKER_LINES    7               /* Effects shown, the chosen one in the middle */
#define PICKER_X        16
#define PICKER_Y        42
#define PICKER_LINE     14
#define PICKER_W        236
#define PICKER_HINT     (10 * FPS)      /* "hold L" shown this long in each new place */
#if defined(GAME_OOT)
# define PICKER_NOTE_Y  222             /* The note: at the bottom, clear of the rupees and the minimap */
# define PICKER_HINT_Y  223.f
#else
# define PICKER_NOTE_Y  224             /* ...and of the clock */
# define PICKER_HINT_Y  154.f
#endif

static void Picker_Note(int effect, int bad)
{
    ChaosPicker* p;

    p = &gChaosState.picker;
    p->noteEffect = effect;
    p->noteBad = bad;
    p->noteLeft = PICKER_NOTE;
}

/* Chaos_Start took it (it may not: no room for its pack) */
static int Picker_Started(int effect)
{
    ChaosSlot* s;

    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if ((s->state == SLOT_TIMED || s->state == SLOT_WAIT) && s->effect == effect && s->age == 0)
            return 1;
    }
    return 0;
}

static void Picker_Run(PlayState* play)
{
    int effect;

    effect = gChaosState.picker.cursor;
    if (!gChaosState.ctrl || !Chaos_CanRun(play, effect) || !Chaos_PackCanPick(play, effect))
    {
        Picker_Note(effect, 1);
        PlaySound(0x4806);     /* NA_SE_SY_ERROR */
        return;
    }
    Chaos_Start(play, effect, 0);
    Picker_Note(effect, !Picker_Started(effect));
    PlaySound(0x4808);         /* NA_SE_SY_DECIDE */
}

/* Every effect in play ends (one waiting to happen never does) */
static void Picker_Stop(PlayState* play)
{
    ChaosSlot* s;

    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED)
            Chaos_End(play, s);
        else
            s->state = SLOT_FREE;
    }
    PlaySound(0x480a);         /* NA_SE_SY_CANCEL */
}

/* While L is held the picker has L, A, B and the D-pad to itself. It opens
 * even while Link isn't free (knocked down, shocked, dead, in a text box), so
 * B can always end what's running; A only starts an effect while he is free */
static void Picker_Update(PlayState* play, Player* link)
{
    ChaosPicker* p;
    Input* input;
    u16 cur;
    u16 press;
    int step;

    p = &gChaosState.picker;
    if (p->noteLeft)
        p->noteLeft--;
    input = &play->state.input[0];
    cur = input->cur.button;
    press = input->press.button;
    /* (Bribe's offers need L to themselves) */
    p->open = (cur & L_TRIG) && !play->transitionTrigger && !play->transitionMode && !gChaosState.offerLeft;
    if (!p->open)
    {
        p->held = 0;
        return;
    }
    input->cur.button &= ~PICKER_BUTTONS;
    input->press.button &= ~PICKER_BUTTONS;
    input->rel.button &= ~PICKER_BUTTONS;

    /* Up and down: one effect; left and right: ten. Held, it repeats */
    step = 0;
    if (cur & PICKER_PAD)
    {
        if (press & PICKER_PAD)
            p->held = PICKER_FIRST;
        else if (p->held)
            p->held--;
        if ((press & PICKER_PAD) || !p->held)
        {
            if (!p->held)
                p->held = PICKER_AGAIN;
            step = (cur & U_JPAD) ? -1 : (cur & D_JPAD) ? 1 : (cur & L_JPAD) ? -10 : 10;
        }
    }
    else
        p->held = 0;
    if (step)
    {
        p->cursor = (u16)((p->cursor + step + CHAOS_MAX) % CHAOS_MAX);
        PlaySound(0x4809);     /* NA_SE_SY_CURSOR */
    }
    if (press & A_BUTTON)
        Picker_Run(play);
    else if (press & B_BUTTON)
        Picker_Stop(play);
}

/* What to do, for a while in each new place, at the bottom (above MM's
 * clock), then it fades away */
static void Picker_DrawUnder(PlayState* play, Gfx** dl)
{
    static const char kHold[] = "CHAOS TEST: hold " ART_L;
    u32 left;
    u32 a;

    if (gChaosState.picker.open || gChaosState.picker.noteLeft || play->gameplayFrames >= PICKER_HINT)
        return;
    left = PICKER_HINT - play->gameplayFrames;
    a = (left < 40) ? left * 6 : 240;
    Art_Panel(dl, 108.f, PICKER_HINT_Y, 118.f + Art_TextWidth(kHold, 11.f), PICKER_HINT_Y + 14.f, 0x20183800 | (a * 13 / 16), 0x08060f00 | (a * 14 / 16), 0x9060ff00 | (a * 10 / 16));
    Art_Text(dl, 113.f, PICKER_HINT_Y, kHold, 0xff90ff00 | a, 11.f, ART_SHADOW);
}

static void Picker_Number(char* buf, int n)
{
    char tmp[6];
    int len;

    len = 0;
    do
    {
        tmp[len++] = '0' + n % 10;
        n /= 10;
    }
    while (n && len < 5);
    while (len)
        *buf++ = tmp[--len];
    *buf = 0;
}

/* A scroll bar standing at x, its handle `at` (0 to 1) of the way down */
static void Picker_Rail(Gfx** dl, f32 x, f32 y0, f32 y1, f32 at, u32 rgba)
{
    Art_Panel(dl, x - 1.5f, y0, x + 1.5f, y1, 0x000000b0, 0x18142490, 0);
    y0 += (y1 - y0 - 16.f) * at;
    Art_Panel(dl, x - 2.f, y0, x + 2.f, y0 + 16.f, Art_Shade(rgba, 0.4f), Art_Shade(rgba, -0.3f), 0);
}

/* The list (numbers as on the Chaos page's order, from 1) */
static void Picker_DrawList(Gfx** dl, int cursor)
{
    char line[16];
    const char* name;
    int effect;
    f32 x;
    f32 y;
    u32 color;

    Art_Panel(dl, PICKER_X - 6.f, PICKER_Y - 6.f, PICKER_X + PICKER_W + 6.f, PICKER_Y + (PICKER_LINES + 2) * PICKER_LINE + 24.f, 0x2c2048f0, 0x0c0816f8, 0xa070ffff);
    /* Its title, and how far down the list this is */
    Art_Glyph(dl, GLYPH_SWIRL, PICKER_X + 10.f, PICKER_Y + 6.f, 6.5f, 0xd0a0ffff);
    Art_Text(dl, PICKER_X + 21.f, PICKER_Y - 2.f, "CHAOS TEST", 0xff90ffff, 15.f, ART_TITLE);
    Picker_Number(line, cursor + 1);
    Art_Text(dl, PICKER_X + PICKER_W - 42.f - Art_TextWidth(line, 11.f), PICKER_Y + 1.f, line, 0xffff80ff, 11.f, ART_SHADOW);
    Picker_Number(line, CHAOS_MAX);
    Art_Text(dl, PICKER_X + PICKER_W - 38.f, PICKER_Y + 1.f, "/", 0xa090c0ff, 11.f, ART_SHADOW);
    Art_Text(dl, PICKER_X + PICKER_W - 31.f, PICKER_Y + 1.f, line, 0xa090c0ff, 11.f, ART_SHADOW);
    Art_Gradient(dl, PICKER_X, PICKER_Y + 14.f, PICKER_X + PICKER_W, PICKER_Y + 15.f, 0xa070ff90, 0xa070ff90);
    /* The chosen one's row */
    y = PICKER_Y + 3.f + (PICKER_LINES / 2 + 1) * PICKER_LINE;
    Art_Panel(dl, PICKER_X - 1.f, y - 1.f, PICKER_X + PICKER_W - 8.f, y + PICKER_LINE, 0x9458ffe8, 0x4a2098f0, 0xe0c0ffd0);
    for (int i = 0; i < PICKER_LINES; ++i)
    {
        effect = (cursor + i - PICKER_LINES / 2 + CHAOS_MAX) % CHAOS_MAX;
        Picker_Number(line, effect + 1);
        name = Chaos_Name(effect);
        if (effect == cursor)
            color = 0xffff80ff;
        else if (Chaos_Allowed(effect))
            color = 0xf0ecffff;
        else
            color = 0x908ca0ff;     /* Switched off on the Chaos page (A still runs it) */
        y = PICKER_Y + 3.f + (i + 1) * PICKER_LINE;
        Art_Text(dl, PICKER_X + 22.f - Art_TextWidth(line, 10.f), y + 1.f, line, (color & 0xffffff00) | 0x98, 10.f, ART_SHADOW);
        Chaos_Coin(dl, name, PICKER_X + 32.f, y + 6.5f, 6.4f, effect == cursor ? 0xffe080ff : 0x7060a0ff);
        Art_Text(dl, PICKER_X + 43.f, y + 0.5f, name, color, 11.5f, ART_SHADOW);
    }
    /* Where in the list, at its side */
    y = PICKER_Y + 3.f + PICKER_LINE;
    Picker_Rail(dl, PICKER_X + PICKER_W - 4.f, y, y + PICKER_LINES * PICKER_LINE - 1.f, (f32)cursor / (CHAOS_MAX - 1), 0xb080ffff);
    /* What the chosen one asks for */
    y += PICKER_LINES * PICKER_LINE + 2.f;
    name = Chaos_Name(cursor);
    x = PICKER_X + 4.f;
    if (!Chaos_Allowed(cursor))
        Art_Text(dl, x, y, "Off on the Chaos page", 0xff9080ff, 11.f, ART_SHADOW);
    else if (name[CHAOS_NAME_SIZE])
    {
        Art_Text(dl, x, y, "Hint: ", 0xa090c0ff, 11.f, ART_SHADOW);
        Chaos_Hint(dl, x + Art_TextWidth("Hint: ", 11.f), y + 5.5f, name + CHAOS_NAME_SIZE, 0xe8e0ffff);
    }
    y += PICKER_LINE;
    Art_Gradient(dl, PICKER_X, y - 1.f, PICKER_X + PICKER_W, y, 0xa070ff60, 0xa070ff60);
    Art_Text(dl, x, y + 1.f, "D-pad: choose    " ART_A " run    " ART_B " stop all", 0xb0e4ffff, 11.f, ART_SHADOW);
}

/* What A did: started, or not here and now (see its rule on the Chaos page). A
 * small one that slides up from the bottom and back */
static void Picker_DrawNote(Gfx** dl, const ChaosPicker* p)
{
    const char* name;
    const char* note;
    f32 x;
    f32 y;
    f32 w;
    f32 slide;
    u32 color;

    name = Chaos_Name(p->noteEffect);
    note = p->noteBad ? "Can't run here now: " : "Started: ";
    slide = (p->noteLeft > PICKER_NOTE - 5) ? p->noteLeft - (PICKER_NOTE - 5) : (p->noteLeft < 5) ? 5 - p->noteLeft : 0;
    y = PICKER_NOTE_Y + slide * slide * 0.8f;
    w = Art_TextWidth(note, 11.f);
    color = p->noteBad ? 0xff6060ff : 0x60f080ff;
    x = 14.f;
    Art_Panel(dl, x, y, x + 20.f + w + Art_TextWidth(name, 11.f), y + 14.f, 0x201c30e8, 0x08060ff0, (color & 0xffffff00) | 0xa0);
    Art_Circle(dl, x, y + 7.f, 8.f, Art_Shade(color, -0.6f));
    Art_Ring(dl, x, y + 7.f, 8.f, 1.3f, color);
    Art_Glyph(dl, p->noteBad ? GLYPH_SKULL : GLYPH_CHECK, x, y + 7.f, 5.f, Art_Shade(color, 0.3f));
    Art_Text(dl, x + 12.f, y + 1.f, note, Art_Shade(color, 0.15f), 11.f, ART_SHADOW);
    Art_Text(dl, x + 12.f + w, y + 1.f, name, 0xffffffff, 11.f, ART_SHADOW);
}

static void Picker_DrawHud(PlayState* play, Gfx** dl)
{
    const ChaosPicker* p;

    p = &gChaosState.picker;
    if (p->open)
        Picker_DrawList(dl, p->cursor);
    if (p->noteLeft)
        Picker_DrawNote(dl, p);
}

static const ChaosPart kPicker = {
    .update = Picker_Update,
    .drawUnder = Picker_DrawUnder,
    .drawHud = Picker_DrawHud,
};

CHAOS_PACK(CHAOS_PACK_TEST, &kPicker);
