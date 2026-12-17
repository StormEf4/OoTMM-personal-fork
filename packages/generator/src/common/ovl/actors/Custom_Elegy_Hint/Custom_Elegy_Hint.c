/*
 * Fork: Elegy Statue Hints (Custom > General, docs/custom/elegy-hints.md).
 *
 * An invisible actor that stands where the nearest Elegy statue is, so that
 * facing the statue and pressing A talks to it. The statues spawn it
 * (src/common/elegy_hints.c) and it goes away with the last one.
 *
 * The talk: a list of the items of the player's pool (left and right change
 * the group, up and down the item), a Yes/No question for 500 Rupees, then
 * the regions that hold the item. Once per save file (SAVE_FLAG_ELEGY_HINT_USED),
 * so in Co-op or Multiworld every player gets one. The list is read from the
 * table the generator wrote (lib/combo/randomizer/elegy-hints.ts).
 */
#include <combo.h>
#include <combo/actor_ovl.h>
#include <combo/config.h>
#include <combo/dma.h>
#include <combo/elegy_hints.h>
#include <combo/message.h>
#include <combo/player.h>
#include <combo/save.h>
#include <combo/text.h>

#if defined(GAME_OOT)
# define DUMMY_MSG          0xb4
# define MSG_BUFFER(play)   ((play)->msgCtx.font.msgBuf)
# define MSG_ACTOR(play)    ((play)->msgCtx.talkActor)
# define TALK_ACCEPTED(a, play) Actor_TalkOfferAccepted((a), (play))
#else
# define DUMMY_MSG          0x52
# define MSG_BUFFER(play)   ((play)->msgCtx.font.textBuffer.schar)
# define MSG_ACTOR(play)    ((play)->msgCtx.unkActor)
# define TALK_ACCEPTED(a, play) Actor_TalkOfferAccepted((a), &(play)->state)
#endif

#define TALK_RANGE          70.f
#define TALK_MIN_DISTANCE   20.f    /* Not from inside a statue that is still appearing */
#define TALK_FACING         0x2800  /* How far off the statue Link may face */
#define STICK               40
#define REPEAT_FIRST        8       /* Frames a held stick waits before it scrolls */
#define REPEAT_NEXT         3

#define SFX_CHOOSE          0x4808  /* NA_SE_SY_DECIDE */
#define SFX_HINT            0x4802  /* NA_SE_SY_CORRECT_CHIME */

enum
{
    MODE_IDLE,
    MODE_MESSAGE,   /* A text that ends the talk */
    MODE_PICK,      /* The list of items, an event box */
    MODE_CONFIRM,   /* Yes/No for 500 Rupees */
};

typedef struct
{
    Actor               base;
    ElegyHintsHeader    header;
    ElegyHintsCategory  categories[ELEGY_HINTS_CATEGORIES];
    ElegyHintsItem      item;   /* The item the list shows */
    s16                 cat;
    s16                 idx;
    u8                  mode;
    u8                  repeat;
}
ElegyHint;

/* Same order as ELEGY_HINT_GAMES and ELEGY_HINT_KINDS in packages/logic/src/elegy-hints.ts */
static const char* const kGames[] = { "Ocarina of Time", "Majora's Mask", "Shared" };
static const char* const kKinds[] = { "Items", "Songs", "Masks", "Quest Items", "Dungeon Items", "Souls" };

#if defined(GAME_OOT)
/* Upstream's Elegy shells (Custom_Torch2.c, one per form): the nearest one, or with solid set the nearest that has finished appearing */
static Actor* ElegyHint_FindShell(PlayState* play, int solid)
{
    Actor* best;
    Actor* actor;
    Actor_CustomEnTorch2* shell;

    best = NULL;
    for (actor = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; actor; actor = actor->next)
    {
        if (actor->id != ACTOR_CUSTOM_TORCH2 || !actor->update)
            continue;
        shell = (Actor_CustomEnTorch2*)actor;
        if (solid && (shell->state < TORCH2_STATE_SOLID || shell->state == TORCH2_STATE_DYING))
            continue;
        if (!best || actor->xzDistToPlayer < best->xzDistToPlayer)
            best = actor;
    }
    return best;
}
#endif

static Actor* ElegyHint_Statue(PlayState* play)
{
#if defined(GAME_OOT)
    return ElegyHint_FindShell(play, 1);
#else
    Actor* best;
    Actor* statue;
    int i;

    best = NULL;
    for (i = 0; i < ARRAY_COUNT(play->actorCtx.elegyStatues); ++i)
    {
        statue = play->actorCtx.elegyStatues[i];
        if (statue && (!best || statue->xzDistToPlayer < best->xzDistToPlayer))
            best = statue;
    }
    return best;
#endif
}

static void ElegyHint_LoadItem(ElegyHint* this)
{
    ALIGNED(16) ElegyHintsItem item;
    const ElegyHintsCategory* c;

    c = &this->categories[this->cat];
    comboDmaLoadFilePartial(&item, ELEGY_HINTS_VROM, this->header.itemsOffset + (c->first + this->idx) * sizeof(item), sizeof(item));
    memcpy(&this->item, &item, sizeof(item));
}

/* Replaces the open text with the next one (written right after) */
static void ElegyHint_Continue(PlayState* play)
{
    DisplayTextBox2(play, DUMMY_MSG);
    play->msgCtx.stateTimer = 1; /* Decoded this frame, no blank box in between */
}

static char* ElegyHint_Begin(PlayState* play)
{
    char* b;

    b = MSG_BUFFER(play);
    comboTextAppendHeader(&b);
    return b;
}

static void ElegyHint_WriteText(PlayState* play, const char* text)
{
    char* b;
    char* start;

    b = ElegyHint_Begin(play);
    start = b;
    comboTextAppendStr(&b, text);
    comboTextAppendStr(&b, TEXT_END);
    comboTextAutoLineBreaks(start);
}

/* The list shows names without "a", "an", "the" or "some" */
static void ElegyHint_StripArticle(char* name, char** end)
{
    static const char* const kArticles[] = { "a ", "an ", "the ", "some " };
    const char* article;
    int i;
    int n;

    for (i = 0; i < ARRAY_COUNT(kArticles); ++i)
    {
        article = kArticles[i];
        for (n = 0; article[n] && name[n] == article[n]; ++n) {}
        if (article[n])
            continue;
        memmove(name, name + n, *end - name - n);
        *end -= n;
        return;
    }
}

static void ElegyHint_WritePicker(ElegyHint* this, PlayState* play)
{
    const ElegyHintsCategory* c;
    char* b;
    char* name;
    int game;
    int kind;

    c = &this->categories[this->cat];
    game = c->category >> 4;
    kind = c->category & 0xf;
    if (game >= ARRAY_COUNT(kGames))
        game = ARRAY_COUNT(kGames) - 1;
    if (kind >= ARRAY_COUNT(kKinds))
        kind = 0;

    b = ElegyHint_Begin(play);
    comboTextAppendStr(&b, "< " TEXT_COLOR_YELLOW);
    comboTextAppendStr(&b, kGames[game]);
    comboTextAppendStr(&b, " ");
    comboTextAppendStr(&b, kKinds[kind]);
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, " >" TEXT_NL);
    name = b;
    comboTextAppendItemNameEx(&b, this->item.gi, TF_PROGRESSIVE, -1);
    ElegyHint_StripArticle(name, &b);
    comboTextAppendStr(&b, TEXT_NL "Item ");
    comboTextAppendNum(&b, this->idx + 1);
    comboTextAppendStr(&b, " of ");
    comboTextAppendNum(&b, c->count);
    comboTextAppendStr(&b, ", stick to choose" TEXT_NL "A: ask (" TEXT_COLOR_RED "500 Rupees");
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, ")   B: leave" TEXT_SIGNAL TEXT_END);
}

static void ElegyHint_WriteConfirm(ElegyHint* this, PlayState* play)
{
    char* b;

    b = ElegyHint_Begin(play);
    comboTextAppendStr(&b, "Ask the statue where to find" TEXT_NL);
    comboTextAppendItemNameEx(&b, this->item.gi, TF_PROGRESSIVE, -1);
    comboTextAppendStr(&b, "?" TEXT_NL TEXT_CHOICE2 TEXT_COLOR_GREEN "Yes, pay 500 Rupees" TEXT_NL "No" TEXT_END);
}

static void ElegyHint_WriteHint(ElegyHint* this, PlayState* play)
{
    char* b;
    char* start;
    int shown;
    int more;
    int i;

    for (shown = 0; shown < ELEGY_HINTS_REGIONS && shown < this->item.regionCount && this->item.region[shown]; ++shown) {}
    more = this->item.regionCount - shown;

    b = ElegyHint_Begin(play);
    start = b;
    comboTextAppendStr(&b, "You will find ");
    comboTextAppendItemNameEx(&b, this->item.gi, TF_PROGRESSIVE, -1);
    comboTextAppendStr(&b, " ");
    for (i = 0; i < shown; ++i)
    {
        if (i)
            comboTextAppendStr(&b, (i == shown - 1 && more <= 0) ? " and " : ", ");
        comboTextAppendRegionName(&b, this->item.region[i], this->item.world[i], TF_PREPOS);
    }
    if (more > 0)
    {
        comboTextAppendStr(&b, " and in ");
        comboTextAppendNum(&b, more);
        comboTextAppendStr(&b, more == 1 ? " other place" : " other places");
    }
    comboTextAppendStr(&b, "." TEXT_END);
    comboTextAutoLineBreaks(start);
}

/* The game opened the textbox for this actor: it is decoded a few frames later, after the box opened */
static void ElegyHint_TalkedTo(ElegyHint* this, PlayState* play)
{
    this->mode = MODE_MESSAGE;
    if (SaveFlag_Get(SAVE_FLAG_ELEGY_HINT_USED))
        ElegyHint_WriteText(play, "The statue has already answered you. It will not speak again.");
    else if (!this->header.categoryCount)
        ElegyHint_WriteText(play, "The statue has nothing to tell you.");
    else if (gSave.info.playerData.rupees < ELEGY_HINTS_PRICE)
        ElegyHint_WriteText(play, "Bring " TEXT_COLOR_RED "500 Rupees" TEXT_CZ " and the statue will tell you where one item of your choice is. It answers only once.");
    else
    {
        this->mode = MODE_PICK;
        this->repeat = 0;
        ElegyHint_LoadItem(this);
        ElegyHint_WritePicker(this, play);
    }
}

static int ElegyHint_Wrap(int value, int count)
{
    if (value < 0)
        return count - 1;
    if (value >= count)
        return 0;
    return value;
}

static void ElegyHint_Pick(ElegyHint* this, PlayState* play)
{
    Input* input;
    int dx;
    int dy;

    if (Message_GetState(&play->msgCtx) != TEXT_STATE_EVENT)
        return;

    input = &play->state.input[0];
    if (input->press.button & B_BUTTON)
    {
        Message_Close(play);
        this->mode = MODE_MESSAGE;
        return;
    }
    if (input->press.button & A_BUTTON)
    {
        PlaySound(SFX_CHOOSE);
        ElegyHint_Continue(play);
        ElegyHint_WriteConfirm(this, play);
        this->mode = MODE_CONFIRM;
        return;
    }

    dx = 0;
    dy = 0;
    if (input->cur.stick_x > STICK)
        dx = 1;
    else if (input->cur.stick_x < -STICK)
        dx = -1;
    if (input->cur.stick_y > STICK)
        dy = -1;
    else if (input->cur.stick_y < -STICK)
        dy = 1;
    if (!dx && !dy)
    {
        this->repeat = 0;
        return;
    }
    if (this->repeat)
    {
        if (--this->repeat)
            return;
        this->repeat = REPEAT_NEXT;
    }
    else
        this->repeat = REPEAT_FIRST;

    if (dx)
    {
        this->cat = ElegyHint_Wrap(this->cat + dx, this->header.categoryCount);
        this->idx = 0;
    }
    else
        this->idx = ElegyHint_Wrap(this->idx + dy, this->categories[this->cat].count);

    /* The text's end sound is the cursor sound */
    ElegyHint_LoadItem(this);
    ElegyHint_Continue(play);
    ElegyHint_WritePicker(this, play);
}

static void ElegyHint_Confirm(ElegyHint* this, PlayState* play)
{
    if (Message_GetState(&play->msgCtx) != TEXT_STATE_CHOICE || !Message_ShouldAdvance(play))
        return;

    ElegyHint_Continue(play);

    /* B is a "No" wherever the cursor is */
    if (play->msgCtx.choiceIndex != 0 || !(play->state.input[0].press.button & A_BUTTON))
    {
        this->mode = MODE_PICK;
        this->repeat = 0;
        ElegyHint_WritePicker(this, play);
        return;
    }

    this->mode = MODE_MESSAGE;
    if (gSave.info.playerData.rupees < ELEGY_HINTS_PRICE)
    {
        ElegyHint_WriteText(play, "You don't have enough Rupees!");
        return;
    }
    AddRupeesRaw(-ELEGY_HINTS_PRICE);
    SaveFlag_Set(SAVE_FLAG_ELEGY_HINT_USED);
    PlaySound(SFX_HINT);
    ElegyHint_WriteHint(this, play);
}

static void ElegyHint_Init(Actor* thisx, PlayState* play)
{
    ALIGNED(16) u8 table[sizeof(ElegyHintsHeader) + sizeof(ElegyHintsCategory) * ELEGY_HINTS_CATEGORIES];
    ElegyHint* this;

    this = (ElegyHint*)thisx;
    gElegyHint = thisx;
    thisx->room = -1; /* Statues stay when Link changes rooms */

    memset(table, 0, sizeof(table));
    comboDmaLoadFilePartial(table, ELEGY_HINTS_VROM, 0, sizeof(table));
    memcpy(&this->header, table, sizeof(this->header));
    memcpy(this->categories, table + sizeof(this->header), sizeof(this->categories));
    if (this->header.categoryCount > ELEGY_HINTS_CATEGORIES)
        this->header.categoryCount = ELEGY_HINTS_CATEGORIES;
}

static void ElegyHint_Destroy(Actor* thisx, PlayState* play)
{
    if (gElegyHint == thisx)
        gElegyHint = NULL;
}

static void ElegyHint_Update(Actor* thisx, PlayState* play)
{
    ElegyHint* this;
    Actor* statue;
    Player* link;

    this = (ElegyHint*)thisx;
    if (this->mode != MODE_IDLE)
    {
        if (this->mode == MODE_PICK)
            ElegyHint_Pick(this, play);
        else if (this->mode == MODE_CONFIRM)
            ElegyHint_Confirm(this, play);
        if (Message_GetState(&play->msgCtx) == TEXT_STATE_NONE)
            this->mode = MODE_IDLE;
        return;
    }

    /* Player opens the textbox when it accepts the talk, before this update (or later, once it put its item away) */
    if (Message_GetState(&play->msgCtx) != TEXT_STATE_NONE && MSG_ACTOR(play) == thisx)
    {
        ElegyHint_TalkedTo(this, play);
        return;
    }

    statue = ElegyHint_Statue(play);
    if (!statue)
    {
#if defined(GAME_MM)
        Actor_Kill(thisx);
#else
        /* OoT moves a statue when Elegy is played again: only gone for good once no statue is left */
        if (!ElegyHint_FindShell(play, 0))
            Actor_Kill(thisx);
#endif
        return;
    }

    thisx->world.pos = statue->world.pos;
    thisx->focus.pos = statue->world.pos;
    thisx->focus.pos.y += 50.f;

    if (TALK_ACCEPTED(thisx, play))
        return;

    link = GET_PLAYER(play);
    if (thisx->xzDistToPlayer < TALK_MIN_DISTANCE || ABS((s16)(link->actor.shape.rot.y - thisx->yawTowardsPlayer - 0x8000)) > TALK_FACING)
        return;
    Actor_OfferTalk(thisx, play, TALK_RANGE);
}

static ActorProfile sElegyHintProfile = {
    ACTOR_CUSTOM_ELEGY_HINT,
    ACTORCAT_PROP,
    ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED,
    OBJECT_GAMEPLAY_KEEP,
    sizeof(ElegyHint),
    ElegyHint_Init,
    ElegyHint_Destroy,
    ElegyHint_Update,
    NULL,
};

OVL_INFO_ACTOR(ACTOR_CUSTOM_ELEGY_HINT, sElegyHintProfile);
