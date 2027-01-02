/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): Trivia Time.
 * The world stops for a question about Ocarina of Time or Majora's Mask
 * with three answers, one on each of C-left, C-down and C-right (in a new
 * order each time). Right: 50 rupees. Wrong, or the time runs out: back to
 * the file select screen, as Get Out does it (in OoTMM Majora's Mask has
 * no title screen of its own).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/brawl_local.h"
#include <combo/entrance.h>
#include <combo/save.h>

#define TRIVIA_REWARD   50
#define TRIVIA_SHOW     (FPS * 3 / 2)   /* The result, before the effect ends (or the reset) */
#define TRIVIA_COUNT    ((int)ARRAY_COUNT(kTrivia))

#if defined(GAME_OOT)
void Play_GoToFileSelect(GameState* gs);
#endif

typedef struct
{
    const char* line1;
    const char* line2;
    const char* answers[3];     /* The first one is right */
}
TriviaQuestion;

static const TriviaQuestion kTrivia[] = {
    { "How many days until", "the Moon falls?", { "Three", "Seven", "Five" } },
    { "What is the name of", "Link's horse?", { "Epona", "Malon", "Ingo" } },
    { "Whose spirit is in", "the Goron Mask?", { "Darmani", "Mikau", "Kafei" } },
    { "Whose spirit is in", "the Zora Mask?", { "Mikau", "Lulu", "Japas" } },
    { "Who wears", "Majora's Mask?", { "Skull Kid", "Tingle", "Kafei" } },
    { "What was stolen from", "the Happy Mask Salesman?", { "Majora's Mask", "His ocarina", "Keaton Mask" } },
    { "How many years does", "Link sleep in the Temple?", { "Seven", "Ten", "Three" } },
    { "Where does Link find", "the Iron Boots?", { "Ice Cavern", "Water Temple", "Fire Temple" } },
    { "Who cursed the", "Great Deku Tree?", { "Ganondorf", "Majora", "Twinrova" } },
    { "Which item lets Link", "see invisible things?", { "Lens of Truth", "Din's Fire", "Farore's Wind" } },
    { "What is Clock Town's", "festival called?", { "Carnival of Time", "Moon Festival", "Day of Giants" } },
    { "What color is", "Tingle's outfit?", { "Green", "Red", "Blue" } },
    { "Saria is the", "Sage of...", { "Forest", "Water", "Shadow" } },
    { "Princess Ruto is the", "Sage of...", { "Water", "Fire", "Light" } },
    { "What does the Hookshot", "become when upgraded?", { "Longshot", "Clawshot", "Grappler" } },
    { "Odolwa is the boss", "of which place?", { "Woodfall", "Snowhead", "Stone Tower" } },
    { "Who is the boss inside", "Lord Jabu-Jabu?", { "Barinade", "Volvagia", "Morpha" } },
    { "What kind of bird is", "Kaepora Gaebora?", { "An owl", "A crow", "A cucco" } },
    { "Who is Malon's", "father?", { "Talon", "Ingo", "Mido" } },
    { "Which song opens", "the Door of Time?", { "Song of Time", "Saria's Song", "Song of Storms" } },
    { "Which song turns", "back time in Termina?", { "Song of Time", "Song of Soaring", "Elegy of Emptiness" } },
    { "Who taught Link", "the Song of Storms?", { "A windmill man", "Sheik", "Zelda" } },
    { "Which Gerudo becomes", "the Sage of Spirit?", { "Nabooru", "Aveil", "Koume" } },
    { "Which boss lives in", "the Fire Temple?", { "Volvagia", "Gohma", "Goht" } },
    { "Which mask makes", "Link run faster?", { "Bunny Hood", "Keaton Mask", "Stone Mask" } },
};

enum
{
    TRIVIA_IDLE,
    TRIVIA_ASK,
    TRIVIA_RIGHT,
    TRIVIA_WRONG,
};

static struct
{
    u8      state;
    u8      question;
    u8      last;           /* The question asked last (TRIVIA_COUNT: none) */
    u8      order[3];       /* order[b]: the answer on button b */
    u8      frames;
}
sTrivia = { TRIVIA_IDLE, 0, 0xff };

static const u16 kTriviaButtons[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
static const char* const kTriviaLabels[3] = { ART_CLEFT, ART_CDOWN, ART_CRIGHT };

static void Trivia_Ask(void)
{
    u8 t;
    int j;

    do
    {
        sTrivia.question = (u8)Pack_Rand(TRIVIA_COUNT);
    }
    while (sTrivia.question == sTrivia.last && TRIVIA_COUNT > 1);
    sTrivia.last = sTrivia.question;
    for (int i = 0; i < 3; ++i)
        sTrivia.order[i] = (u8)i;
    for (int i = 2; i > 0; --i)
    {
        j = Pack_Rand(i + 1);
        t = sTrivia.order[i];
        sTrivia.order[i] = sTrivia.order[j];
        sTrivia.order[j] = t;
    }
    sTrivia.state = TRIVIA_ASK;
    sTrivia.frames = 0;
    PlaySound(SFX_FOUND);
}

/* Back to the file select screen (Get Out's way) */
static void Trivia_Reset(PlayState* play)
{
#if defined(GAME_OOT)
    gSaveContext.gameMode = GAMEMODE_FILE_SELECT;
    Play_GoToFileSelect(&play->state);
    play->state.running = false;
#else
    gSaveContext.fileNum = 0xff;
    comboGameSwitch(NULL, ENTR_INVALID);
#endif
}

static void Trivia_Answer(int right)
{
    sTrivia.state = right ? TRIVIA_RIGHT : TRIVIA_WRONG;
    sTrivia.frames = 0;
    if (right)
    {
        PlaySound(SFX_CHIME);
        Pack_AddRupees(TRIVIA_REWARD);
    }
    else
        PlaySound(SFX_ERROR);
}

static void Trivia_Update(PlayState* play, Player* link)
{
    ChaosSlot* slot;
    Input* input;
    u16 press;

    if (sTrivia.state == TRIVIA_IDLE)
        return;
    if (sTrivia.state == TRIVIA_ASK && !Pack_Running(CHAOS_TRIVIA_TIME))
    {
        /* Ended some other way: no question left hanging */
        sTrivia.state = TRIVIA_IDLE;
        return;
    }
    input = &play->state.input[0];
    press = input->press.button;
    Brawl_BlockInput(input);
    Pack_FreezeAll(play, 2, 1);
    Pack_Hold();
    if (sTrivia.frames < 0xff)
        sTrivia.frames++;

    switch (sTrivia.state)
    {
    case TRIVIA_ASK:
        for (int b = 0; b < 3; ++b)
        {
            if (press & kTriviaButtons[b])
            {
                Trivia_Answer(sTrivia.order[b] == 0);
                return;
            }
        }
        slot = Pack_Slot(CHAOS_TRIVIA_TIME);
        if (slot && slot->left > 2 && slot->left <= 5 * FPS && (slot->left % FPS) == 0)
            PlaySound(SFX_TICK);
        if (!slot || slot->left <= 2)
            Trivia_Answer(0);
        break;
    case TRIVIA_RIGHT:
        if (sTrivia.frames >= TRIVIA_SHOW)
        {
            sTrivia.state = TRIVIA_IDLE;
            Pack_End(CHAOS_TRIVIA_TIME);
        }
        break;
    case TRIVIA_WRONG:
        if (sTrivia.frames < TRIVIA_SHOW || play->transitionTrigger != TRANS_TRIGGER_OFF || !link || (link->stateFlags1 & P1_DEAD))
            break;
        sTrivia.state = TRIVIA_IDLE;
        Pack_End(CHAOS_TRIVIA_TIME);
        Trivia_Reset(play);
        break;
    }
}

static void Trivia_PreDraw(PlayState* play)
{
    if (sTrivia.state != TRIVIA_IDLE)
        Pack_FullScreen(play);
}

static void Trivia_DrawHud(PlayState* play, Gfx** dl)
{
    static const u32 kAnswer[3] = { 0xe0a020ff, 0x3080e0ff, 0xc040b0ff };
    const TriviaQuestion* q;
    ChaosSlot* slot;
    char buf[40];
    f32 x;
    f32 y;
    int sec;
    int right;

    if (sTrivia.state == TRIVIA_IDLE)
        return;
    q = &kTrivia[sTrivia.question];
    /* The show's board: spotlights, a gold frame with bulbs running around it */
    Art_Vignette(dl, 0.4f, 0x080020d0);
    Art_Glow(dl, 40, 40, 70, 0xffffc060);
    Art_Glow(dl, 280, 40, 70, 0xffffc060);
    Art_Panel(dl, 18, 40, 302, 214, 0xffd860ff, 0xb07018ff, 0x503008ff);
    Art_Panel(dl, 26, 48, 294, 206, 0x4838c0ff, 0x140c48ff, 0x080420ff);
    /* Print and stars drifting behind the words, a light on the title */
    Art_Flow(dl, ART_DOTS, 28, 50, 292, 204, gChaosState.ticks * 0.1f, gChaosState.ticks * -0.07f, 0.7f, 0x9080ff28);
    for (int i = 0; i < 6; ++i)
        Art_Badge(dl, ART_STAR, 40 + (i * 97) % 240, 60 + (i * 53 + gChaosState.ticks / 3) % 130, 9 + i % 3 * 3, 0x6858e060);
    Art_Glow(dl, 160, 63, 90, 0xffc06050);
    for (int i = 0; i < 44; ++i)
    {
        if (i < 28)
        {
            x = 30 + (i % 14) * 20;
            y = (i < 14) ? 44 : 210;
        }
        else
        {
            x = (i < 36) ? 22 : 298;
            y = 56 + ((i - 28) % 8) * 20;
        }
        Art_Lamp(dl, x, y, 2.8f, 0xffd860ff, (i + (gChaosState.ticks >> 2)) % 3 == 0);
    }
    Art_Center(dl, 48, "TRIVIA TIME!", 0xffe040ff, 28.f, ART_TITLE);
    Art_Center(dl, 80, q->line1, 0xffffffff, 13.f, ART_SHADOW);
    Art_Center(dl, 94, q->line2, 0xffffffff, 13.f, ART_SHADOW);
    y = 113;
    for (int b = 0; b < 3; ++b)
    {
        right = sTrivia.state != TRIVIA_ASK && sTrivia.order[b] == 0;
        x = (sTrivia.state != TRIVIA_ASK && !right) ? -0.55f : 0.f;
        Art_Panel(dl, 54, y, 266, y + 20, right ? 0x60e070ff : Art_Shade(kAnswer[b], x), right ? 0x209030ff : Art_Shade(kAnswer[b], x - 0.4f), right ? 0xffffffff : 0xffffff60);
        Art_Button(dl, kTriviaLabels[b], 68, y + 9.5f, 8.f, 0);
        Art_Text(dl, 84, y + 2, q->answers[sTrivia.order[b]], x < 0.f ? 0xa0a0a0ff : 0xffffffff, 14.f, ART_OUTLINE);
        y += 23;
    }
    switch (sTrivia.state)
    {
    case TRIVIA_ASK:
        slot = Pack_Slot(CHAOS_TRIVIA_TIME);
        if (!slot)
            break;
        sec = (slot->left + FPS - 1) / FPS;
        Pack_Number(buf, sec);
        if (sec <= 5)
            Art_Glow(dl, 160, 191, 30, 0xff3020a0);
        Art_Badge(dl, ART_KNOB, 160, 191, 15, sec <= 5 ? 0xe83028ff : 0x4848a8ff);
        Art_Center(dl, 183, buf, 0xffffffff, 18.f + (sec <= 5 ? (slot->left % FPS) * 0.3f : 0.f), ART_OUTLINE);
        break;
    case TRIVIA_RIGHT:
        Brawl_Copy(buf, "Correct! +");
        Pack_Number(buf + 10, TRIVIA_REWARD);
        Brawl_Cat(buf, " rupees");
        Art_Center(dl, 182, buf, 0x80ff80ff, 20.f, ART_TITLE);
        break;
    case TRIVIA_WRONG:
        Art_Center(dl, 180, "WRONG!", 0xff4030ff, 24.f, ART_TITLE);
        break;
    }
}

static int Trivia_CanPick(PlayState* play, int effect)
{
    Player* link;

    if (effect != CHAOS_TRIVIA_TIME)
        return 1;
    link = GET_PLAYER(play);
    return link && Pack_Free(link) && play->transitionTrigger == TRANS_TRIGGER_OFF;
}

static void Trivia_Start(PlayState* play, int effect)
{
    if (effect == CHAOS_TRIVIA_TIME)
        Trivia_Ask();
}

static void Trivia_End(PlayState* play, int effect)
{
    /* Ended before an answer (the next scene...): nothing happens */
    if (effect == CHAOS_TRIVIA_TIME && sTrivia.state == TRIVIA_ASK)
        sTrivia.state = TRIVIA_IDLE;
}

static void Trivia_NewScene(void)
{
    sTrivia.state = TRIVIA_IDLE;
}

static int Trivia_Busy(void)
{
    return sTrivia.state != TRIVIA_IDLE;
}

const ChaosPart kBrawlTrivia = {
    .canPick  = Trivia_CanPick,
    .start    = Trivia_Start,
    .busy     = Trivia_Busy,
    .end      = Trivia_End,
    .update   = Trivia_Update,
    .newScene = Trivia_NewScene,
    .preDraw  = Trivia_PreDraw,
    .drawHud  = Trivia_DrawHud,
};
