/*
 * Fork: Host Pranks (Custom > Versus (1v1) > "Host Pranks"): the module.
 *
 * Not an actor: it is built like an actor overlay so it stays out of the
 * payload (MM's is nearly full), and src/common/pranks.c loads it once per
 * boot and calls it through kPranksApi. Being an overlay, it can't hold asm
 * patches or exported symbols: those stay in the payload.
 *
 * The host: entering the host code (any time in normal play) sets a save flag,
 * which adds a "Host Pranks" page to the pause menu's info screens (Map page,
 * L or C-Up, after the Sabotage Shop). Picking a prank there sends it through
 * the multiplayer client as WAL item entries for PRANKS_TO.
 *
 * The target: every other player in the session gets the entries in
 * Pranks_Receive and the prank runs from Pranks_Tick, every frame before
 * Play_Main. Nothing touches the save: a prank is a timer or a text box.
 *
 * Notes: docs/custom/pranks.md.
 */
#include <combo.h>
#include <combo/actor_ovl.h>
#include <combo/config.h>
#include <combo/context.h>
#include <combo/global.h>
#include <combo/item.h>
#include <combo/menu.h>
#include <combo/message.h>
#include <combo/multi.h>
#include <combo/player.h>
#include <combo/pranks.h>
#include <combo/sabotage.h>
#include <combo/text.h>

#define FPS                 20
#define STATUS_FRAMES       40
#define TEXT_WAIT_FRAMES    (10 * FPS)  /* How long to wait for the fairy before using a plain text box */
#define SEND_QUEUE          12
#define TEXT_QUEUE          3
#define STICK               40

#define KB_COLS             13
#define KB_ROWS             6           /* Then one row of actions */
#define KB_ACTIONS          4
#define LINE_CHARS          24

#define SKYBOX_NORMAL       1

#if defined(GAME_OOT)
# define FAIRY_TEXT_LABEL   "Navi Message"
# define FAIRY_TEXT_ID      0x0140      /* A Navi text: black box at the bottom, replaced once it opens */
# define FAIRY_ACTOR(link)  ((link)->naviActor)
# define FAIRY_TEXT(link)   ((link)->naviTextId)
# define MSG_BUFFER(play)   ((play)->msgCtx.font.msgBuf)
# define MSG_TEXT_ID(play)  ((play)->msgCtx.textId)
# define MSG_ACTOR(play)    ((play)->msgCtx.talkActor)
# define SKY_CTX(play)      ((SkyboxContext*)((play)->unk_1db4 + 0x1c4)) /* PlayState.skyboxCtx, at 0x1f78 */
# define SKY_SEG(play, i)   (SKY_CTX(play)->staticSegments[i])
# define SKY_PAL(play)      ((u16*)SKY_CTX(play)->palettes)
# define SPECIAL_POS(play)  ((play)->pauseCtx.cursorSpecialPos)
# define SFX_HEY            0x6843      /* NA_SE_VO_NAVY_CALL, "Hey!" */
# define SFX_LISTEN         0x6842      /* NA_SE_VO_NAVY_HEAR, "Listen!" */
#else
# define FAIRY_TEXT_LABEL   "Tatl Message"
# define FAIRY_TEXT_ID      0x0224      /* A Tatl text: black box, replaced once it opens */
# define FAIRY_ACTOR(link)  ((link)->tatlActor)
# define FAIRY_TEXT(link)   ((link)->tatlTextId)
# define MSG_BUFFER(play)   ((play)->msgCtx.font.textBuffer.schar)
# define MSG_TEXT_ID(play)  ((play)->msgCtx.currentTextId)
# define MSG_ACTOR(play)    ((play)->msgCtx.unkActor)

/* The start of MM's SkyboxContext (PlayState.unk_046e0) */
typedef struct
{
    char    view[0x168];
    void*   staticSegments[4];
    void*   palette;
}
PrankSkyboxContext;

# define SKY_CTX(play)      ((PrankSkyboxContext*)(play)->unk_046e0)
# define SKY_SEG(play, i)   (SKY_CTX(play)->staticSegments[i])
# define SKY_PAL(play)      ((u16*)SKY_CTX(play)->palette)
# define SPECIAL_POS(play)  (*(s16*)((char*)&(play)->pauseCtx + 0x258))
# define SFX_HEY            0x6843      /* NA_SE_VO_NAVY_CALL, Tatl's chime: MM has no Navi voice */
# define SKY_PAL_VROM       0x01f0a000  /* d2_fine_pal_static, MM's own sky colors */
#endif

enum
{
    PAGE_LIST,
    PAGE_KEYBOARD,
};

enum
{
    ENTRY_VOICE,
    ENTRY_SKY,
    ENTRY_TEXT,
    ENTRY_MAX,
};

enum
{
    ACTION_SPACE,
    ACTION_DELETE,
    ACTION_SEND,
    ACTION_BACK,
};

enum
{
    STATUS_READY,
    STATUS_SENT,
    STATUS_OFFLINE,
    STATUS_BUSY,
    STATUS_EMPTY,
};

static const char* const kStatusText[] = {
    "A: Send",
    "Sent!",
    "Client not connected",
    "Busy, try again",
    "Type a message first",
};

static const char* const kEntryNames[ENTRY_MAX] = {
    "Hey! Listen! Voice",
    "Custom Sky",
    FAIRY_TEXT_LABEL,
};

static const char kKeys[KB_ROWS][KB_COLS + 1] = {
    "ABCDEFGHIJKLM",
    "NOPQRSTUVWXYZ",
    "abcdefghijklm",
    "nopqrstuvwxyz",
    "0123456789.,!",
    "?'-:;()/&+=*#",
};

/* The action row, with the column each label starts at */
static const char* const kActionNames[KB_ACTIONS] = { "Space", "Delete", "Send", "Back" };
static const u8 kActionCols[KB_ACTIONS] = { 0, 7, 15, 21 };

/*
 * The host code: the D-pad, then Start three times. It can be entered any
 * time in normal play, paused or not. Start still pauses and unpauses as it
 * is pressed: only the presses count, whatever the game does with them.
 */
#define HOST_CODE_BUTTONS   (U_JPAD | D_JPAD | L_JPAD | R_JPAD | START_BUTTON)

static const u16 kHostCode[] = {
    U_JPAD, U_JPAD, D_JPAD, D_JPAD, L_JPAD, R_JPAD, L_JPAD, R_JPAD,
    START_BUTTON, START_BUTTON, START_BUTTON,
};

typedef struct
{
    u8  op;
    u16 gi;
    u32 key;
}
PrankPacket;

static struct
{
    /* Host */
    PrankPacket sendQueue[SEND_QUEUE];
    u8          sendCount;
    u8          code;
    u8          page;
    u8          sel;
    u8          sky;
    u8          kbX;
    u8          kbY;
    u8          delay;
    u8          status;
    u8          statusTimer;
    u8          textLen;
    char        text[PRANK_TEXT_MAX + 1];

    /* Target */
    u16         voiceTimer;
    u16         skyTimer;
    u8          skyImage;
    u8          skyReload;
    u8          skyShown;
    u8          rxLen;
    u16         rxTag;
    char        rx[PRANK_TEXT_MAX + 1];
    u8          textCount;
    u16         textWait;
    char        texts[TEXT_QUEUE][PRANK_TEXT_MAX + 1];
}
sState;

/*
 * Sending
 */

/* This player's tag, in the bits of `flags` above OVF_RENEW */
static u16 Pranks_Tag(void)
{
    return (Multi_SabotageId() & 0x7fff) << 1;
}

static int Pranks_Queue(u8 op, u16 gi, u32 key, int count)
{
    PrankPacket* p;

    if (!gComboCtx.isMultiConnected || sState.sendCount + count > SEND_QUEUE)
        return 0;
    p = &sState.sendQueue[sState.sendCount++];
    p->op = op;
    p->gi = gi;
    p->key = key;
    return 1;
}

/* The game sends one entry at a time and waits for the client to take it */
static void Pranks_Flush(void)
{
    PrankPacket* p;

    if (!gComboCtx.isMultiConnected)
    {
        sState.sendCount = 0;
        return;
    }
    if (!sState.sendCount)
        return;
    p = &sState.sendQueue[0];
    if (!Multi_SendVersus(PRANKS_TO, p->op, p->gi, Pranks_Tag(), p->key))
        return;
    sState.sendCount--;
    memmove(p, p + 1, sState.sendCount * sizeof(*p));
}

/* The text goes out 6 characters per entry */
static int Pranks_SendText(void)
{
    const u8* c;
    int chunks;
    u8 op;

    chunks = (sState.textLen + PRANK_TEXT_CHUNK - 1) / PRANK_TEXT_CHUNK;
    for (int i = 0; i < chunks; ++i)
    {
        /* Zeros follow the text */
        c = (const u8*)&sState.text[i * PRANK_TEXT_CHUNK];
        op = PRANK_OP_TEXT | i;
        if (i == chunks - 1)
            op |= PRANK_OP_TEXT_LAST;
        if (!Pranks_Queue(op, (c[0] << 8) | c[1], ((u32)c[2] << 24) | (c[3] << 16) | (c[4] << 8) | c[5], chunks - i))
            return 0;
    }
    return 1;
}

/*
 * Receiving
 */

static void Pranks_Receive(u8 op, u16 gi, u16 flags, u32 key, u8 from)
{
    u16 tag;
    int seq;
    u8 c;

    /* Our own prank coming back */
    tag = flags & 0xfffe;
    if (from == Multi_WorldID() && tag == Pranks_Tag())
        return;

    if (op & PRANK_OP_TEXT)
    {
        if (!Config_Flag(CFG_CUSTOM_PRANK_NAVI))
            return;

        /* A text only counts when all of its chunks come in order from one sender */
        seq = op & 0x3f;
        if (seq == 0)
        {
            sState.rxLen = 0;
            sState.rxTag = tag;
        }
        else if (seq >= PRANK_TEXT_MAX / PRANK_TEXT_CHUNK || tag != sState.rxTag || sState.rxLen != seq * PRANK_TEXT_CHUNK)
        {
            sState.rxLen = 0xff;
            return;
        }

        for (int i = 0; i < PRANK_TEXT_CHUNK; ++i)
        {
            c = (i < 2) ? (gi >> (8 - 8 * i)) : (key >> (40 - 8 * i));
            if (!c)
                break;
            if (c < ' ' || c > '~')
                c = '?';
            sState.rx[sState.rxLen++] = c;
        }

        if (op & PRANK_OP_TEXT_LAST)
        {
            sState.rx[sState.rxLen] = 0;
            if (sState.rxLen && sState.textCount < TEXT_QUEUE)
                memcpy(sState.texts[sState.textCount++], sState.rx, sizeof(sState.rx));
            sState.rxLen = 0xff;
        }
        return;
    }

    switch (op)
    {
    case PRANK_OP_VOICE:
        if (Config_Flag(CFG_CUSTOM_PRANK_VOICE))
            sState.voiceTimer = gPranksInfo.duration * FPS;
        break;
    case PRANK_OP_SKY:
        if (Config_Flag(CFG_CUSTOM_PRANK_SKY) && gi < gPranksInfo.skyCount)
        {
            sState.skyImage = gi;
            sState.skyTimer = gPranksInfo.duration * FPS;
            sState.skyReload = 1;
        }
        break;
    }
}

/*
 * The pranks, on the target's side
 */

/* Link's voice: the hook on the game's sound function swaps it (patches/pranks.S) */
static void Pranks_UpdateVoice(PlayState* play)
{
    u16 sfx;

    sfx = 0;
    if (sState.voiceTimer)
    {
        sState.voiceTimer--;
        sfx = SFX_HEY;
#if defined(GAME_OOT)
        if (play->gameplayFrames & 8)
            sfx = SFX_LISTEN;
#endif
    }
    gPranksVoice = sfx;
}

/*
 * The sky: the image is loaded over the textures and colors of the game's
 * normal sky, in the game's own buffers. The game loads its sky again when
 * the time of day or the scene changes, which the image's markers show, so
 * the image is put back then. Never while paused: MM's pause screens can
 * reuse the sky buffer.
 */
static void Pranks_UpdateSky(PlayState* play)
{
    void* seg[2];
    u16* pal;
    u32 vrom;
    int normalSky;
    int show;

    if (sState.skyTimer)
        sState.skyTimer--;

    seg[0] = SKY_SEG(play, 0);
    seg[1] = SKY_SEG(play, 1);
    pal = SKY_PAL(play);
    normalSky = (play->skyboxId == SKYBOX_NORMAL && seg[0] && seg[1] && pal && !play->pauseCtx.state);
    show = (normalSky && sState.skyTimer);

    if (show && !play->envCtx.skyboxDmaState)
    {
        vrom = PRANK_SKY_VROM + sState.skyImage * PRANK_SKY_VROM_STEP;
        for (int i = 0; i < 2; ++i)
        {
            if (sState.skyReload || *(u32*)seg[i] != PRANK_SKY_MARK_TEX)
                LoadFile(seg[i], vrom, PRANK_SKY_TEX_SIZE);
        }
        if (sState.skyReload || pal[0] != PRANK_SKY_MARK_A || pal[1] != PRANK_SKY_MARK_B || pal[128] != PRANK_SKY_MARK_A || pal[129] != PRANK_SKY_MARK_B)
            LoadFile(pal, vrom + PRANK_SKY_TEX_SIZE, PRANK_SKY_PAL_SIZE);
        sState.skyReload = 0;
        sState.skyShown = 1;
    }
    else if (sState.skyShown && !sState.skyTimer)
    {
        /* Over: have the game load its own sky again */
        if (normalSky)
        {
#if defined(GAME_MM)
            LoadFile(pal, SKY_PAL_VROM, PRANK_SKY_PAL_SIZE);
#endif
            play->envCtx.skybox1Index = 99; /* Like a new scene */
            play->envCtx.skybox2Index = 99;
        }
        if (normalSky || play->skyboxId != SKYBOX_NORMAL)
            sState.skyShown = 0;
    }

#if defined(GAME_MM)
    gPranksSky = show;
#endif
}

static void Pranks_WriteText(PlayState* play)
{
    char* b;
    char* start;

    b = MSG_BUFFER(play);
    comboTextAppendHeader(&b);
    start = b;
    comboTextAppendStr(&b, sState.texts[0]);
    comboTextAppendStr(&b, TEXT_END);
    comboTextAutoLineBreaks(start);

    sState.textCount--;
    sState.textWait = 0;
    memmove(sState.texts[0], sState.texts[1], sizeof(sState.texts[0]) * (TEXT_QUEUE - 1));
}

/*
 * The message: the fairy is told to talk right away with one of her own
 * texts, like the game does for her forced hints, which stops Link and flies
 * her in front of him. As soon as that text box opens, its text is replaced.
 */
static void Pranks_UpdateText(PlayState* play)
{
    Player* link;
    Actor* fairy;

    if (!sState.textCount)
        return;
    link = GET_PLAYER(play);
    fairy = FAIRY_ACTOR(link);

    if (sState.textWait && fairy && Message_GetState(&play->msgCtx) && MSG_TEXT_ID(play) == FAIRY_TEXT_ID && MSG_ACTOR(play) == fairy)
    {
        Pranks_WriteText(play);
        return;
    }

    if (play->pauseCtx.state || !Item_SafeToReceive(play) || g.decoysCount)
        return;

    if (fairy && sState.textWait < TEXT_WAIT_FRAMES)
    {
        if (!sState.textWait)
            PlaySound(SFX_HEY);
        sState.textWait++;
        FAIRY_TEXT(link) = -FAIRY_TEXT_ID;
        return;
    }

    /* No fairy here, or Link couldn't talk to her: a plain text box */
    Message_StartBlocking(play);
    Pranks_WriteText(play);
}

/*
 * The host
 */

static void Pranks_UpdateHostCode(PlayState* play)
{
    u16 pressed;

    /* Other buttons are ignored. The code survives pausing and unpausing, which its Start presses cause. */
    pressed = play->state.input[0].press.button & HOST_CODE_BUTTONS;
    if (!pressed)
        return;

    /* A wrong press starts over. Up is the code's first press, so it counts as a new start (a third Up keeps "Up, Up"). */
    if (pressed == kHostCode[sState.code])
        sState.code++;
    else if (pressed != U_JPAD)
        sState.code = 0;
    else if (sState.code != 2)
        sState.code = 1;

    if (sState.code == ARRAY_COUNT(kHostCode))
    {
        sState.code = 0;
        SaveFlag_Set(SAVE_FLAG_PRANKS_HOST);
        PlaySound(0x4802);
    }
}

static void Pranks_Tick(PlayState* play)
{
    if (sState.statusTimer)
        sState.statusTimer--;

    Pranks_UpdateHostCode(play);
    Pranks_Flush();
    Pranks_UpdateVoice(play);
    Pranks_UpdateSky(play);
    Pranks_UpdateText(play);
}

/*
 * The host's page
 */

static int Pranks_Entries(u8* out)
{
    int count;

    count = 0;
    if (Config_Flag(CFG_CUSTOM_PRANK_VOICE))
        out[count++] = ENTRY_VOICE;
    if (Config_Flag(CFG_CUSTOM_PRANK_SKY) && gPranksInfo.skyCount)
        out[count++] = ENTRY_SKY;
    if (Config_Flag(CFG_CUSTOM_PRANK_NAVI))
        out[count++] = ENTRY_TEXT;
    return count;
}

static void Pranks_Status(int ok)
{
    u8 status;

    if (ok)
        status = STATUS_SENT;
    else if (!gComboCtx.isMultiConnected)
        status = STATUS_OFFLINE;
    else
        status = STATUS_BUSY;
    sState.status = status;
    sState.statusTimer = STATUS_FRAMES;
    PlaySound(ok ? 0x4808 : 0x4806);
}

/* Stick moves, one step at a time */
static int Pranks_Stick(PlayState* play, int* dx, int* dy)
{
    Input* input;

    *dx = 0;
    *dy = 0;
    if (sState.delay)
    {
        sState.delay--;
        return 0;
    }

    input = &play->state.input[0];
    if (input->cur.stick_x > STICK)
        *dx = 1;
    else if (input->cur.stick_x < -STICK)
        *dx = -1;
    if (input->cur.stick_y > STICK)
        *dy = -1;
    else if (input->cur.stick_y < -STICK)
        *dy = 1;
    if (!*dx && !*dy)
        return 0;
    sState.delay = 3;
    return 1;
}

static void Pranks_Type(char c)
{
    if (sState.textLen >= PRANK_TEXT_MAX)
    {
        PlaySound(0x4806);
        return;
    }
    sState.text[sState.textLen++] = c;
    PlaySound(0x4808);
}

static void Pranks_Delete(void)
{
    if (!sState.textLen)
        return;
    sState.text[--sState.textLen] = 0;
    PlaySound(0x4809);
}

static void Pranks_KeyboardUpdate(PlayState* play)
{
    u16 pressed;
    int dx;
    int dy;
    int x;
    int y;

    x = sState.kbX;
    y = sState.kbY;
    if (Pranks_Stick(play, &dx, &dy))
    {
        if (dy)
        {
            /* The action row has fewer, wider cells */
            if (y + dy == KB_ROWS)
                x = x * KB_ACTIONS / KB_COLS;
            else if (y == KB_ROWS && dy < 0)
                x = kActionCols[x] / 2;
            y += dy;
        }
        x += dx;
        if (y < 0)
            y = 0;
        if (y > KB_ROWS)
            y = KB_ROWS;
        if (x < 0)
            x = 0;
        if (x >= (y == KB_ROWS ? KB_ACTIONS : KB_COLS))
            x = (y == KB_ROWS ? KB_ACTIONS : KB_COLS) - 1;
        if (x != sState.kbX || y != sState.kbY)
            PlaySound(0x4809);
        sState.kbX = x;
        sState.kbY = y;
    }

    pressed = play->state.input[0].press.button;
    if (pressed & L_CBUTTONS)
        Pranks_Delete();
    if (pressed & R_CBUTTONS)
        Pranks_Type(' ');
    if (!(pressed & A_BUTTON))
        return;

    if (y < KB_ROWS)
    {
        Pranks_Type(kKeys[y][x]);
        return;
    }

    switch (x)
    {
    case ACTION_SPACE:
        Pranks_Type(' ');
        break;
    case ACTION_DELETE:
        Pranks_Delete();
        break;
    case ACTION_SEND:
        if (!sState.textLen)
        {
            sState.status = STATUS_EMPTY;
            sState.statusTimer = STATUS_FRAMES;
            PlaySound(0x4806);
            break;
        }
        if (Pranks_SendText())
        {
            memset(sState.text, 0, sizeof(sState.text));
            sState.textLen = 0;
            Pranks_Status(1);
        }
        else
            Pranks_Status(0);
        break;
    case ACTION_BACK:
        sState.page = PAGE_LIST;
        PlaySound(0x4809);
        break;
    }
}

static void Pranks_MenuUpdate(PlayState* play)
{
    u8 list[ENTRY_MAX];
    int count;
    int sel;
    int dx;
    int dy;
    int sky;

    /* The stick is ours here: off the page arrows, where it would turn the page */
    SPECIAL_POS(play) = 0;

    if (sState.page == PAGE_KEYBOARD)
    {
        Pranks_KeyboardUpdate(play);
        return;
    }

    count = Pranks_Entries(list);
    if (!count)
        return;
    sel = sState.sel;
    if (sel >= count)
        sel = count - 1;

    if (Pranks_Stick(play, &dx, &dy))
    {
        if (sel + dy >= 0 && sel + dy < count && dy)
        {
            sel += dy;
            PlaySound(0x4809);
        }
        sky = sState.sky + dx;
        if (list[sel] == ENTRY_SKY && dx && sky >= 0 && sky < gPranksInfo.skyCount)
        {
            sState.sky = sky;
            PlaySound(0x4809);
        }
    }
    sState.sel = sel;

    if (!(play->state.input[0].press.button & A_BUTTON))
        return;

    switch (list[sel])
    {
    case ENTRY_VOICE:
        Pranks_Status(Pranks_Queue(PRANK_OP_VOICE, 0, 0, 1));
        break;
    case ENTRY_SKY:
        Pranks_Status(Pranks_Queue(PRANK_OP_SKY, sState.sky, 0, 1));
        break;
    case ENTRY_TEXT:
        sState.page = PAGE_KEYBOARD;
        sState.delay = 3;
        PlaySound(0x4808);
        break;
    }
}

static void Pranks_Color(PlayState* play, int selected)
{
    OPEN_DISPS(play->state.gfxCtx);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 255, 255, selected ? 0 : 255, 255);
    CLOSE_DISPS();
}

/* Menu_PrintStr starts one character after x */
static void Pranks_PrintAt(PlayState* play, const char* str, int col, int y)
{
    Menu_PrintStr(play, str, -110 + 8 * col, y);
}

static void Pranks_DrawStatus(PlayState* play, int y)
{
    int status;

    if (sState.statusTimer)
        status = sState.status;
    else
        status = gComboCtx.isMultiConnected ? STATUS_READY : STATUS_OFFLINE;
    Pranks_Color(play, 0);
    Pranks_PrintAt(play, kStatusText[status], 0, y);
}

static void Pranks_KeyboardDraw(PlayState* play)
{
    char buf[LINE_CHARS + 2];
    int len;
    int selected;

    /* The message so far, on two lines, with a cursor */
    Pranks_Color(play, 1);
    for (int line = 0; line < 2; ++line)
    {
        len = sState.textLen - line * LINE_CHARS;
        if (len < 0)
            break;
        if (len > LINE_CHARS)
            len = LINE_CHARS;
        memcpy(buf, sState.text + line * LINE_CHARS, len);
        if (len < LINE_CHARS && sState.textLen < PRANK_TEXT_MAX && (play->state.frameCount & 8))
            buf[len++] = '_';
        buf[len] = 0;
        Pranks_PrintAt(play, buf, 0, 54 - 12 * line);
    }

    Pranks_DrawStatus(play, 30);

    buf[1] = 0;
    for (int y = 0; y < KB_ROWS; ++y)
    {
        for (int x = 0; x < KB_COLS; ++x)
        {
            selected = (x == sState.kbX && y == sState.kbY);
            if (selected || !x)
                Pranks_Color(play, selected);
            buf[0] = kKeys[y][x];
            Pranks_PrintAt(play, buf, 2 * x, 18 - 12 * y);
            if (selected)
                Pranks_Color(play, 0);
        }
    }

    for (int x = 0; x < KB_ACTIONS; ++x)
    {
        Pranks_Color(play, sState.kbY == KB_ROWS && x == sState.kbX);
        Pranks_PrintAt(play, kActionNames[x], kActionCols[x], 18 - 12 * KB_ROWS);
    }
}

static void Pranks_MenuDraw(PlayState* play)
{
    u8 list[ENTRY_MAX];
    char sky[8];
    int count;
    int y;

    if (sState.page == PAGE_KEYBOARD)
    {
        Pranks_KeyboardDraw(play);
        return;
    }

    Pranks_Color(play, 1);
    Pranks_PrintAt(play, "Host Pranks", 0, 54);

    count = Pranks_Entries(list);
    y = 42;
    for (int i = 0; i < count; ++i)
    {
        Pranks_Color(play, i == sState.sel);
        if (i == sState.sel)
            Pranks_PrintAt(play, ">", -1, y);
        Pranks_PrintAt(play, kEntryNames[list[i]], 0, y);
        if (list[i] == ENTRY_SKY)
        {
            /* Which image, picked with left and right */
            memcpy(sky, "< 1/1 >", 8);
            sky[2] += sState.sky;
            sky[4] = '0' + gPranksInfo.skyCount;
            Pranks_PrintAt(play, sky, 18, y);
        }
        y -= 12;
    }

    Pranks_DrawStatus(play, 42 - 12 * 8);
}

static const PranksApi kPranksApi = {
    Pranks_Tick,
    Pranks_Receive,
    Pranks_MenuUpdate,
    Pranks_MenuDraw,
};

/* Type 0x10: a module for src/common/pranks.c, not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x10 }, 0, (void*)&kPranksApi };
