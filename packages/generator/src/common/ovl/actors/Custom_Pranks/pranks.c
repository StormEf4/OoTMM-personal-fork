/*
 * Fork: Host Pranks (Custom > Versus > "Host Pranks"), and the entry points of
 * the Versus module.
 *
 * The module is not an actor: it is built like an actor overlay so it stays
 * out of the payload (MM's is nearly full), and src/common/pranks.c loads it
 * once per boot and calls it through kPranksApi, at the end of this file.
 * Being an overlay, it can't hold asm patches or exported symbols: those stay
 * in the payload. It also holds the Rupee Sabotage Shop (sabotage.c) and the
 * Fairy Companion cosmetic (fairy_companion.c), so every seed has it, and it
 * is loaded when any of the three is on: everything here checks its own
 * setting.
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
#include <combo/fairy_companion.h>
#include <combo/global.h>
#include <combo/item.h>
#include <combo/menu.h>
#include <combo/message.h>
#include <combo/multi.h>
#include <combo/player.h>
#include <combo/pranks.h>
#include <combo/sabotage.h>
#include <combo/text.h>
#include "page.h"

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
#define SKYBOX_OWN          0x3d        /* Not a kind of sky of the games: a sky this module gave a scene that had none (Pranks_OwnSkyStart). The games draw it like their fixed skies: no loading, no change with the time of day */

/* Vanilla: waits until every display list sent so far has been drawn. MM's pause menu calls it on unpausing, before it loads the sky back into these buffers, and both games' Play_Draw call it before they work on the frame saved behind the pause menu */
void Sched_FlushTaskQueue(void);

/* Vanilla: builds the sky's display lists and vertices (5 faces: no bottom), with the addresses of the sky's textures in them */
void Skybox_Calculate128(void* skyboxCtx, s32 faces);

/* Vanilla: lays the fog's color over the sky the game just drew, by how thick the fog is. All of it in a scene without a sky. */
void Environment_DrawSkyboxFilters(PlayState* play);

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
# define SKY_PAL_SET(play, p) (SKY_CTX(play)->palettes = (void*)(p))
# define PAGE_TURN_TIMER(play) ((play)->pauseCtx.pageSwitchInputTimer)
# define SKY_FILES          8           /* The normal sky's textures in gNormalSkyFiles, the game's table of sky files (its ninth entry is a bigger one for another kind of sky). envCtx.skybox1Index and skybox2Index are 99 until the game loaded one */
# define SKY_FILE_SUNSET    6           /* The one of them that SKYBOX_SUNSET shows */
# define SKYBOX_SUNSET      3           /* Around Ganon's Castle: one texture of the normal sky, loaded once, in buffers like the normal sky's */
# define SKYBOX_EMPTY       0x1d        /* No sky: the game fills the screen with the fog's color and draws the scene over it */
# define OWN_SKY_RESERVE    0x20000     /* What the fork's heap must still have in one piece once a sky was taken from it, for the item models it loads */
# define SFX_HEY            0x6843      /* NA_SE_VO_NAVY_CALL, "Hey!" */
# define SFX_LISTEN         0x6873      /* NA_SE_VO_NA_LISTEN, "Listen!" (NA_SE_VO_NAVY_HEAR, 0x6842, is silent) */
# define VOICE_GAP(word)    ((word) ? 14 : 9) /* Frames from the start of "Hey!" (0) or "Listen!" (1) to the next sound: a little more than they last */
#else
# define FAIRY_TEXT_LABEL   "Tatl Message"
# define FAIRY_TEXT_ID      0x0224      /* A Tatl text: black box, replaced once it opens */
# define FAIRY_ACTOR(link)  ((link)->tatlActor)
# define FAIRY_TEXT(link)   ((link)->tatlTextId)
# define MSG_BUFFER(play)   ((play)->msgCtx.font.textBuffer.schar)
# define MSG_TEXT_ID(play)  ((play)->msgCtx.currentTextId)
# define MSG_ACTOR(play)    ((play)->msgCtx.unkActor)

/* MM's SkyboxContext (PlayState.unk_046e0) */
typedef struct
{
    char    view[0x168];
    void*   staticSegments[4];
    void*   palette;
    char    unk_17c[0xa6];
    u8      prim[3];            /* The two colors the sky is tinted between */
    u8      env[3];
}
PrankSkyboxContext;

# define SKY_CTX(play)      ((PrankSkyboxContext*)(play)->unk_046e0)
# define SKY_SEG(play, i)   (SKY_CTX(play)->staticSegments[i])
# define SKY_PAL(play)      ((u16*)SKY_CTX(play)->palette)
# define SKY_PAL_SET(play, p) (SKY_CTX(play)->palette = (void*)(p))
# define SKY_BUFFER         ((u8*)0x80025d00) /* gLoBuffer.skyboxBuffer: where the game keeps the normal sky's textures and colors, in every scene. Scenes without that sky leave it unused. */
# define SKYBOX_EMPTY       2           /* No sky: the game fills the screen with the fog's color and draws the scene over it. Twinmold's sandstorm is this too, in a scene that has the normal sky. */
# define PAGE_TURN_TIMER(play) (*(s16*)((char*)&(play)->pauseCtx + 0x25a)) /* PauseContext.pageSwitchInputTimer */
# define SKY_FILES          2           /* The game's two sky textures (clear and cloudy). envCtx.skybox1Index and skybox2Index are 99 until the game loaded one */
# define SKYBOX_STORM       3           /* The Ikana storm: drawn from the normal sky's buffers */
# define PAUSE_UNPAUSE      0x1b        /* PauseContext.state for the frame in which the game loads its sky back */
# define SFX_HEY            0x6843      /* NA_SE_VO_NAVY_CALL, Tatl's chime: MM has no Navi voice */
# define SFX_LISTEN         SFX_HEY
# define VOICE_GAP(word)    10          /* Frames from the start of a chime to the next sound */

/* Vanilla: loads both textures of the normal sky (the ones envCtx.skybox1Index and skybox2Index name) and its colors, and waits for them. Does nothing for another skyboxId. */
void Skybox_Reload(PlayState* play, void* skyboxCtx, s16 skyboxId);

/* Vanilla: draws the sky around a point, the first texture only when blend is 0 */
void Skybox_Draw(void* skyboxCtx, GraphicsContext* gfxCtx, s16 skyboxId, s16 blend, f32 x, f32 y, f32 z);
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
    "Hey! Listen! Sounds",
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

/* The action row, with the column each label starts at, then where the last one ends */
static const char* const kActionNames[KB_ACTIONS] = { "Space", "Delete", "Send", "Back" };
static const u8 kActionCols[KB_ACTIONS + 1] = { 0, 7, 15, 21, 26 };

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
    u8          textId;
    char        text[PRANK_TEXT_MAX + 1];

    /* Target */
    u8          resumed;
    u8          voiceWord;
    u8          voiceGap;
    u16         voiceTimer;
    u16         skyTimer;
    u8          skyImage;
    u8          skyReload;
    u8          skyShown;
#if defined(GAME_OOT)
    void*       skyOwn;     /* The buffer of a sky of ours, from the fork's heap */
#endif
    u8          rxMask;
    u8          rxCount;
    u16         rxId;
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

/*
 * 6 check bits made from a whole text. Characters are 7 bits, so every chunk
 * carries them in the top bits of its 6 characters.
 */
static int Pranks_TextSum(const char* text)
{
    u32 sum;

    sum = 0;
    while (*text)
        sum = sum * 31 + (u8)*text++;
    return (sum ^ (sum >> 6) ^ (sum >> 12) ^ (sum >> 18) ^ (sum >> 24) ^ (sum >> 30)) & 0x3f;
}

/* The text goes out 6 characters per entry, each with the text's number, its check bits and its own number */
static int Pranks_SendText(void)
{
    const u8* c;
    u8 b[PRANK_TEXT_CHUNK];
    int chunks;
    int sum;
    u8 id;
    u8 op;

    chunks = (sState.textLen + PRANK_TEXT_CHUNK - 1) / PRANK_TEXT_CHUNK;
    id = (sState.textId << 3) & PRANK_OP_TEXT_ID;
    sum = Pranks_TextSum(sState.text);
    for (int i = 0; i < chunks; ++i)
    {
        /* Zeros follow the text */
        c = (const u8*)&sState.text[i * PRANK_TEXT_CHUNK];
        for (int j = 0; j < PRANK_TEXT_CHUNK; ++j)
            b[j] = c[j] | (((sum >> j) & 1) << 7);
        op = PRANK_OP_TEXT | id | i;
        if (i == chunks - 1)
            op |= PRANK_OP_TEXT_LAST;

        /* All of the text's chunks or none: the first call fails if they don't all fit */
        if (!Pranks_Queue(op, (b[0] << 8) | b[1], ((u32)b[2] << 24) | (b[3] << 16) | (b[4] << 8) | b[5], chunks - i))
            return 0;
    }
    sState.textId++;
    return 1;
}

/*
 * Receiving
 */

/*
 * A chunk of a text. The chunks of one text can come in any order (the client
 * sends what it kept while its link to the server was down in no order at
 * all), so each one goes to its own place and the text is shown once they
 * are all there. A chunk of another text, or from another sender, starts
 * over: texts whose chunks are mixed on the way are lost, not spliced. Two
 * texts of one sender are told apart by their number, which repeats after 8
 * texts, and by their check bits, which the finished text must match as well.
 */
static void Pranks_ReceiveText(u8 op, u16 gi, u32 key, u16 tag)
{
    char b[PRANK_TEXT_CHUNK];
    int seq;
    int sum;
    int id;
    int all;
    u8 c;

    /* The characters, and the text's check bits from their top bits */
    sum = 0;
    for (int i = 0; i < PRANK_TEXT_CHUNK; ++i)
    {
        c = (i < 2) ? (gi >> (8 - 8 * i)) : (key >> (40 - 8 * i));
        sum |= (c >> 7) << i;
        c &= 0x7f;
        if (c && (c < ' ' || c > '~'))
            c = '?';
        b[i] = c;
    }

    seq = op & PRANK_OP_TEXT_SEQ;
    id = ((op & PRANK_OP_TEXT_ID) << 3) | sum;
    if (!sState.rxMask || tag != sState.rxTag || id != sState.rxId)
    {
        sState.rxTag = tag;
        sState.rxId = id;
        sState.rxMask = 0;
        sState.rxCount = 0;
        memset(sState.rx, 0, sizeof(sState.rx));
    }

    memcpy(&sState.rx[seq * PRANK_TEXT_CHUNK], b, sizeof(b));
    sState.rxMask |= 1 << seq;
    if (op & PRANK_OP_TEXT_LAST)
        sState.rxCount = seq + 1;

    /* Not before the last chunk said how many there are */
    all = (1 << sState.rxCount) - 1;
    if (!sState.rxCount || (sState.rxMask & all) != all)
        return;
    sState.rx[sState.rxCount * PRANK_TEXT_CHUNK] = 0;
    if (sState.rx[0] && Pranks_TextSum(sState.rx) == sum && sState.textCount < TEXT_QUEUE)
        memcpy(sState.texts[sState.textCount++], sState.rx, sizeof(sState.rx));
    sState.rxMask = 0;
}

static void Pranks_Keep(void);

static void Pranks_Receive(u8 op, u16 gi, u16 flags, u32 key, u8 from)
{
    u16 tag;

    /* Our own prank coming back */
    tag = flags & 0xfffe;
    if (from == Multi_WorldID() && tag == Pranks_Tag())
        return;

    if (op & PRANK_OP_TEXT)
    {
        if (Config_Flag(CFG_CUSTOM_PRANK_NAVI))
            Pranks_ReceiveText(op, gi, key, tag);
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

    /* Entries come in after this frame's Pranks_Tick, and the game can go to the other one before the next */
    if (sState.resumed)
        Pranks_Keep();
}

/*
 * The pranks, on the target's side
 */

/*
 * Every sound: the hook on the game's sound function swaps them
 * (patches/pranks.S). It plays one sound as gPranksVoice.sfx and drops the
 * others until this clears gPranksVoice.used, once that sound is over. Each
 * one starting where the last one stopped keeps the words whole, whatever
 * the game plays: steps become "Hey! Listen! Hey!", not "He-He-He-".
 */
static void Pranks_UpdateVoice(void)
{
    if (!sState.voiceTimer)
    {
        gPranksVoice.sfx = 0;
        return;
    }
    sState.voiceTimer--;

    if (!gPranksVoice.sfx)
    {
        /* Starting, or back in normal play */
        sState.voiceWord = 0;
        sState.voiceGap = 0;
        gPranksVoice.used = 0;
    }
    else if (gPranksVoice.used && ++sState.voiceGap >= VOICE_GAP(sState.voiceWord))
    {
        /* The other word next */
        sState.voiceWord ^= 1;
        sState.voiceGap = 0;
        gPranksVoice.used = 0;
    }
    gPranksVoice.sfx = sState.voiceWord ? SFX_LISTEN : SFX_HEY;
}

/* The image's colors are in the game's sky colors */
static int Pranks_SkyMarked(const u16* pal)
{
    return pal[0] == PRANK_SKY_MARK_A && pal[1] == PRANK_SKY_MARK_B && pal[128] == PRANK_SKY_MARK_A && pal[129] == PRANK_SKY_MARK_B;
}

/* Something of the image is still in the game's sky buffers */
static int Pranks_SkyLeft(void** seg, const u16* pal)
{
    if (*(u32*)seg[0] == PRANK_SKY_MARK_TEX || *(u32*)seg[1] == PRANK_SKY_MARK_TEX)
        return 1;
    if (pal[0] == PRANK_SKY_MARK_A && pal[1] == PRANK_SKY_MARK_B)
        return 1;
    return pal[128] == PRANK_SKY_MARK_A && pal[129] == PRANK_SKY_MARK_B;
}

/*
 * The image is over: the game's own sky goes back into its buffers, both
 * textures and the colors at once (the caller had the frame already sent
 * drawn first), so that no frame is drawn with half of each. The image is
 * only ever loaded over two files the game named (Pranks_UpdateSky), and
 * those go back.
 */
static void Pranks_RestoreSky(PlayState* play, void** seg, u16* pal)
{
#if defined(GAME_MM)
    /* What the game does on unpausing. Its number is the normal sky's, so that it also runs under the Ikana storm. */
    Skybox_Reload(play, SKY_CTX(play), SKYBOX_NORMAL);
#else
    const SkyboxFile* file1;
    const SkyboxFile* file2;
    u32 vrom;
    u32 size;
    u32 half;
    int index1;
    int index2;

    index1 = play->envCtx.skybox1Index;
    index2 = play->envCtx.skybox2Index;
    if (play->skyboxId == SKYBOX_SUNSET)
    {
        /* The game loaded this one into both, and never changes it */
        index1 = SKY_FILE_SUNSET;
        index2 = SKY_FILE_SUNSET;
    }
    if (index1 >= SKY_FILES || index2 >= SKY_FILES)
    {
        /* Can't be. If it ever is, have the game load both again, like after a new scene */
        play->envCtx.skybox1Index = 99;
        play->envCtx.skybox2Index = 99;
        return;
    }

    /* The two textures the game's numbers name */
    file1 = &gNormalSkyFiles[index1];
    file2 = &gNormalSkyFiles[index2];
    vrom = (u32)file1->file.vromStart;
    LoadFile(seg[0], vrom, (u32)file1->file.vromEnd - vrom);
    vrom = (u32)file2->file.vromStart;
    LoadFile(seg[1], vrom, (u32)file2->file.vromEnd - vrom);

    /*
     * The colors. Each texture uses one half of them, and its number says
     * which. The second texture's colors go to its half and the first's to
     * the other half. For the pairs in the game's sky tables (one texture
     * twice, or two that use different halves), those are the loads of the
     * game's Skybox_Setup for a new scene. When two different textures use
     * the same half (a jump in time during a weather change), the second's
     * are in it, as the game's own loads leave them.
     */
    vrom = (u32)file2->palette.vromStart;
    size = (u32)file2->palette.vromEnd - vrom;
    half = ((index2 ^ (index2 >> 2)) & 1) ? 0 : size;
    LoadFile((u8*)pal + half, vrom, size);
    LoadFile((u8*)pal + (size - half), (u32)file1->palette.vromStart, size);
#endif
}

/*
 * Open places where the game draws no sky (SKYBOX_EMPTY): it fills the screen
 * with the fog's color. The other scenes without a sky are indoors, their
 * backdrop is a painting (OoT's Market), or a sandstorm hides everything
 * (OoT's Haunted Wasteland): the image waits there.
 */
static const u8 kOpenScenes[] = {
#if defined(GAME_OOT)
    SCE_OOT_KOKIRI_FOREST,
    SCE_OOT_SACRED_FOREST_MEADOW,
    SCE_OOT_LOST_WOODS,
    SCE_OOT_ZORA_FOUNTAIN,
#else
    /* The mountains before spring */
    SCE_MM_PATH_MOUNTAIN_VILLAGE,
    SCE_MM_MOUNTAIN_VILLAGE_WINTER,
    SCE_MM_TWIN_ISLANDS_WINTER,
    SCE_MM_GORON_VILLAGE_WINTER,
    SCE_MM_GORON_RACETRACK,
    SCE_MM_PATH_SNOWHEAD,
    SCE_MM_SNOWHEAD,
#endif
};

/* The player is in one of them, and it has no sky right now (three of MM's have the normal sky in spring) */
static int Pranks_NoSky(PlayState* play)
{
    if (play->skyboxId != SKYBOX_EMPTY || play->envCtx.skyboxDisabled)
        return 0;
#if defined(GAME_MM)
    /* Twinmold's sandstorm */
    if (SKY_SEG(play, 0))
        return 0;
#endif
    for (int i = 0; i < ARRAY_COUNT(kOpenScenes); ++i)
    {
        if (play->sceneId == kOpenScenes[i])
            return 1;
    }
    return 0;
}

/*
 * A sky for a scene without one, for as long as an image is shown. Both
 * games set up the sky's display lists in these scenes like in any other,
 * only with no textures behind them: they get a buffer for the image, and
 * the scene's kind of sky becomes SKYBOX_OWN, which the game draws. Being
 * set by every scene as it loads, that number also says whose sky it is.
 */
static void Pranks_OwnSkyStart(PlayState* play)
{
    u8* buf;

#if defined(GAME_OOT)
    /* From the fork's heap (1 MB in OoT), not from the scene's memory, which the actors need. If it is ever that full: no sky, and the image waits. */
    buf = mallocWithReserve(PRANK_SKY_TEX_SIZE + PRANK_SKY_PAL_SIZE, OWN_SKY_RESERVE);
    if (!buf)
        return;
    sState.skyOwn = buf;
#else
    buf = SKY_BUFFER;
#endif

    /* MM draws its empty sky under the fog's color: the frame already sent reads the display lists */
    Sched_FlushTaskQueue();

    /* One texture for both of the sky's: only the first one is seen */
    SKY_SEG(play, 0) = buf;
    SKY_SEG(play, 1) = buf;
    SKY_PAL_SET(play, buf + PRANK_SKY_TEX_SIZE);
    Skybox_Calculate128(SKY_CTX(play), 5);
    play->skyboxId = SKYBOX_OWN;
    sState.skyReload = 1;
}

/*
 * The scene is as the game made it again. The caller had the frame already
 * sent drawn first. The display lists keep the buffer's address: OoT doesn't
 * draw them now, and MM goes on drawing them under the fog's color, from
 * its sky buffer, which the scene makes no use of.
 */
static void Pranks_OwnSkyEnd(PlayState* play)
{
    play->skyboxId = SKYBOX_EMPTY;
    SKY_SEG(play, 0) = NULL;
    SKY_SEG(play, 1) = NULL;
    SKY_PAL_SET(play, NULL);
#if defined(GAME_OOT)
    free(sState.skyOwn);
    sState.skyOwn = NULL;
#endif
}

/*
 * Both games call this in place of Environment_DrawSkyboxFilters, right
 * after they drew the sky (patches/pranks.S). In a scene with a sky of ours,
 * the fog's color goes everywhere first, as the scene was made, and the sky
 * is drawn again over it. The sky has no bottom: below the horizon, where
 * these scenes show nothing but that color, it stays.
 */
static void Pranks_SkyFilters(PlayState* play)
{
    if (play->skyboxId != SKYBOX_OWN)
    {
        Environment_DrawSkyboxFilters(play);
        return;
    }

    play->skyboxId = SKYBOX_EMPTY;
    Environment_DrawSkyboxFilters(play);
    play->skyboxId = SKYBOX_OWN;

    /* Like the game: not in a room that turns the sky off */
    if (!play->envCtx.skyboxDisabled)
        Skybox_Draw((void*)SKY_CTX(play), play->state.gfxCtx, SKYBOX_OWN, 0, play->view.eye.x, play->view.eye.y, play->view.eye.z);
}

/*
 * The sky: the image is loaded over the textures and colors of the game's
 * normal sky, in the game's own buffers. The game loads its sky again when
 * the time of day or the scene changes, which the image's markers show, so
 * the image is put back then. Never while paused: MM's pause screens can
 * reuse the sky buffer.
 *
 * Open places without a sky get one for the image (Pranks_OwnSkyStart).
 * Everywhere else (indoors, or where the sky is covered or turned off) the
 * image waits: its time only runs while it is in a sky that the game draws.
 */
static void Pranks_UpdateSky(PlayState* play)
{
    void* seg[2];
    u16* pal;
    u32 vrom;
    int buffers;
    int fixed;
    int ready;
    int live;
    int load;
    int own;
    int unpausing;

#if defined(GAME_OOT)
    /* A new scene since a sky of ours: its buffer isn't the scene's, so it is still there */
    if (sState.skyOwn && play->skyboxId != SKYBOX_OWN)
    {
        free(sState.skyOwn);
        sState.skyOwn = NULL;
    }
#endif

    if (sState.skyTimer && !play->pauseCtx.state && Pranks_NoSky(play))
        Pranks_OwnSkyStart(play);
    own = (play->skyboxId == SKYBOX_OWN);

    seg[0] = SKY_SEG(play, 0);
    seg[1] = SKY_SEG(play, 1);
    pal = SKY_PAL(play);

    /*
     * buffers: the scene has the normal sky's buffers.
     * live: the game is drawing its sky from them.
     * fixed: and never loads into them.
     */
#if defined(GAME_OOT)
    /* Other kinds of sky use the same pointers for other things, and scenes without a sky leave old ones in them */
    fixed = (own || play->skyboxId == SKYBOX_SUNSET);
    buffers = ((fixed || play->skyboxId == SKYBOX_NORMAL) && seg[0] && seg[1] && pal);
    live = buffers;
#else
    /*
     * MM only sets them for the normal sky, and a scene can then change its
     * kind of sky while playing. The Ikana storm (3) is the normal sky under
     * a filter. Twinmold's sandstorm (2) draws from the buffers but never
     * loads into them, so nothing is done while it is on.
     */
    fixed = own;
    buffers = (seg[0] && seg[1] && pal);
    live = (buffers && (own || play->skyboxId == SKYBOX_NORMAL || play->skyboxId == SKYBOX_STORM));
#endif
    if (play->pauseCtx.state)
        live = 0;

    /*
     * MM's pause menu uses the sky's buffer and loads the normal sky back as
     * it closes, but not a sky of ours: the image goes back now, before the
     * frame in which the game draws the world again (or the sky goes, if the
     * image's time ran out in the frame the game was paused).
     */
    unpausing = 0;
#if defined(GAME_MM)
    if (own && buffers && play->pauseCtx.state == PAUSE_UNPAUSE)
    {
        unpausing = 1;
        live = 1;
        sState.skyReload = 1;
    }
#endif

    if (sState.skyTimer)
    {
        /*
         * Not while the game is loading sky files itself, and not before it
         * loaded both textures once in this scene: its loads would go over
         * the image, and the two numbers say what to put back when the image
         * is over. It normally does in the scene's first frames. In MM it
         * does later, or never, where the sky is covered or not drawn (the
         * Ikana storm at full strength, rooms without sky).
         */
        ready = live;
        if (!fixed && (play->envCtx.skyboxDmaState || play->envCtx.skybox1Index >= SKY_FILES || play->envCtx.skybox2Index >= SKY_FILES))
            ready = 0;
        if (ready)
        {
            /* What to load: bits 0 and 1 the textures, bit 2 the colors */
            load = sState.skyReload ? 7 : 0;
            for (int i = 0; i < 2; ++i)
            {
                if (*(u32*)seg[i] != PRANK_SKY_MARK_TEX)
                    load |= 1 << i;
            }
            if (!Pranks_SkyMarked(pal))
                load |= 4;
            if (seg[1] == seg[0])
                load &= ~2;
            if (load)
            {
                /* The frame already sent still reads these buffers when it is drawn: it goes first */
                Sched_FlushTaskQueue();
                vrom = PRANK_SKY_VROM + sState.skyImage * PRANK_SKY_VROM_STEP;
                for (int i = 0; i < 2; ++i)
                {
                    if (load & (1 << i))
                        LoadFile(seg[i], vrom, PRANK_SKY_TEX_SIZE);
                }
                if (load & 4)
                    LoadFile(pal, vrom + PRANK_SKY_TEX_SIZE, PRANK_SKY_PAL_SIZE);
            }
            sState.skyReload = 0;
            sState.skyShown = 1;

#if defined(GAME_MM)
            /* The game only sets the sky's two colors for its normal sky (see gPranksSky below) */
            if (own)
            {
                memset(SKY_CTX(play)->prim, 0xff, 3);
                memset(SKY_CTX(play)->env, 0x00, 3);
            }
#endif

            /* Its time runs while the game draws it */
            if (!play->pauseCtx.state && !play->envCtx.skyboxDisabled)
                sState.skyTimer--;
        }
    }
    else if (sState.skyShown)
    {
        /* Over */
        if (own)
        {
            /* The scene has no sky again */
            if (!play->pauseCtx.state || unpausing)
            {
                Sched_FlushTaskQueue(); /* As above */
                Pranks_OwnSkyEnd(play);
                sState.skyShown = 0;
            }
        }
        else if (!buffers)
        {
            /* A scene without the sky: nothing is left of the image */
            sState.skyShown = 0;
        }
        else if (live)
        {
            /* Unless a new scene or the game's own reload on unpausing already left nothing of it */
            if (Pranks_SkyLeft(seg, pal))
            {
                Sched_FlushTaskQueue(); /* As above */
                Pranks_RestoreSky(play, seg, pal);
            }
            sState.skyShown = 0;
        }
        /* Else later: the game is paused, or MM is in Twinmold's sandstorm, which is left alone (see above) */
    }

#if defined(GAME_MM)
    /*
     * MM tints its sky: plain colors for as long as the image's colors are
     * the ones in use, whatever the timer or the pause menu say. The world is
     * still drawn while the pause menu opens, and that frame stays behind it.
     */
    gPranksSky = (buffers && Pranks_SkyMarked(pal) && play->pauseCtx.state != PAUSE_UNPAUSE);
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

/*
 * Going between OoT and MM boots the other game, which loads its own copy of
 * the module. What is left of the voice and the sky travels in the context
 * the two games share (ComboContext.prank, 22 spare bits: 10 bits of seconds
 * for the voice, 10 for the sky, 2 for the sky's image), so they go on in the
 * other game. Nothing else does: texts that were waiting are dropped.
 */
static void Pranks_Resume(void)
{
    u32 left;
    int sky;
    int image;

    sState.resumed = 1;
    gPranksSkyFilters = Pranks_SkyFilters;
    sState.textId = Rand_Next() >> 8; /* So a text can't carry on one that an earlier copy left half sent */

    left = gComboCtx.prank;
    sky = (left >> 2) & 0x3ff;
    image = left & 3;
    if (Config_Flag(CFG_CUSTOM_PRANK_VOICE))
        sState.voiceTimer = (left >> 12) * FPS;
    if (Config_Flag(CFG_CUSTOM_PRANK_SKY) && sky && image < gPranksInfo.skyCount)
    {
        sState.skyTimer = sky * FPS;
        sState.skyImage = image;
        sState.skyReload = 1;
    }
}

static void Pranks_Keep(void)
{
    u32 left;

    left = ((sState.voiceTimer + FPS - 1) / FPS) << 12;
    left |= ((sState.skyTimer + FPS - 1) / FPS) << 2;
    left |= sState.skyImage & 3;
    gComboCtx.prank = left;
}

static void Pranks_Tick(PlayState* play)
{
    if (!sState.resumed)
        Pranks_Resume();

    if (sState.statusTimer)
        sState.statusTimer--;

    /* The page is for hosts: another save file may have been loaded since it was opened */
    if (g.menuScreen == MENU_PRANKS && !SaveFlag_Get(SAVE_FLAG_PRANKS_HOST))
        g.menuScreen = MENU_NONE;

    Pranks_UpdateHostCode(play);
    Pranks_Flush();
    Pranks_UpdateVoice();
    Pranks_UpdateSky(play);
    Pranks_UpdateText(play);

    /* For the other game, see Pranks_Resume */
    Pranks_Keep();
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

    /*
     * The stick is ours here. With the cursor on a page arrow, the game turns
     * the page once the stick has been held toward it for 10 frames, or right
     * away when its count is at -1: hold the count low. The cursor itself
     * stays where it is, so the map is as it was after this page.
     */
    PAGE_TURN_TIMER(play) = 1;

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

#define PRANKS_ACCENT   0x3868b8ff
#define KB_LEFT         (PAGE_LEFT + 4)
#define KB_STEP         16
#define KB_TOP          16

static int Pranks_StatusNow(void)
{
    if (sState.statusTimer)
        return sState.status;
    return gComboCtx.isMultiConnected ? STATUS_READY : STATUS_OFFLINE;
}

static void Pranks_KeyboardDraw(PlayState* play)
{
    char buf[LINE_CHARS + 2];
    char keys[KB_COLS * 2];
    int len;
    int selected;
    int status;
    int y;

    /* No room for a status line here: the title says it */
    status = Pranks_StatusNow();
    Page_Begin(play, status == STATUS_READY ? "Your message" : kStatusText[status], PAGE_ICON_LETTER, PRANKS_ACCENT);

    /* The message so far, on two lines, with a cursor */
    Page_Box(play, PAGE_LEFT + 4, 42, PAGE_W - 8, 25, 0x00000090, 0x00000060);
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
        Page_Str(play, buf, PAGE_LEFT + 9, 42 - PAGE_ROW * line, PAGE_GOLD);
    }

    /* A cap for each key */
    for (int i = 0; i < KB_ROWS * KB_COLS; ++i)
        Page_Row(play, KB_LEFT + KB_STEP * (i % KB_COLS), KB_TOP - PAGE_ROW * (i / KB_COLS), KB_STEP - 1,
            i % KB_COLS == sState.kbX && i / KB_COLS == sState.kbY, PRANKS_ACCENT);
    y = KB_TOP - PAGE_ROW * KB_ROWS;
    for (int i = 0; i < KB_ACTIONS; ++i)
        Page_Row(play, KB_LEFT + 8 * kActionCols[i], y, 8 * (kActionCols[i + 1] - kActionCols[i]) - 1,
            sState.kbY == KB_ROWS && i == sState.kbX, PRANKS_ACCENT);

    /* Their letters: two columns of text each (KB_STEP), so a row is one line */
    memset(keys, ' ', sizeof(keys));
    for (int row = 0; row < KB_ROWS; ++row)
    {
        for (int col = 0; col < KB_COLS; ++col)
            keys[col * 2] = (col == sState.kbX && row == sState.kbY) ? ' ' : kKeys[row][col];
        keys[KB_COLS * 2 - 1] = 0;
        Page_Str(play, keys, KB_LEFT + 4, KB_TOP - PAGE_ROW * row, PAGE_WHITE);
    }
    if (sState.kbY < KB_ROWS)
    {
        buf[0] = kKeys[sState.kbY][sState.kbX];
        buf[1] = 0;
        Page_StrBand(play, buf, KB_LEFT + 4 + KB_STEP * sState.kbX, KB_TOP - PAGE_ROW * sState.kbY, PAGE_GOLD);
    }
    for (int i = 0; i < KB_ACTIONS; ++i)
    {
        selected = (sState.kbY == KB_ROWS && i == sState.kbX);
        Page_Str(play, kActionNames[i], KB_LEFT + 4 + 8 * kActionCols[i], y, selected ? PAGE_GOLD : (i == ACTION_SEND) ? PAGE_GREEN : PAGE_WHITE);
    }
    Page_End(play);
}

static void Pranks_MenuDraw(PlayState* play)
{
    static const u32 kStatusColor[] = { PAGE_WHITE, PAGE_GREEN, PAGE_RED, PAGE_GOLD, PAGE_GOLD };
    static const u8 kIcons[ENTRY_MAX] = { PAGE_ICON_VOICE, PAGE_ICON_SKY, PAGE_ICON_LETTER };
    void (*print)(PlayState* play, const char* str, int x, int y, u32 rgba);
    u8 list[ENTRY_MAX];
    char sky[8];
    int count;
    int y;
    int selected;
    int status;

    if (sState.page == PAGE_KEYBOARD)
    {
        Pranks_KeyboardDraw(play);
        return;
    }

    Page_Begin(play, "Host Pranks", PAGE_ICON_VOICE, PRANKS_ACCENT);

    count = Pranks_Entries(list);
    y = 38;
    for (int i = 0; i < count; ++i)
    {
        selected = i == sState.sel;
        Page_Row(play, PAGE_LEFT + 4, y, PAGE_W - 8, selected, PRANKS_ACCENT);
        Page_Icon(play, kIcons[list[i]], PAGE_LEFT + 9, y, PAGE_WHITE);
        print = selected ? Page_StrBand : Page_Str;
        print(play, kEntryNames[list[i]], PAGE_LEFT + 25, y, selected ? PAGE_GOLD : PAGE_WHITE);
        if (list[i] == ENTRY_SKY)
        {
            /* Which image, picked with left and right */
            memcpy(sky, "< 1/1 >", 8);
            sky[2] += sState.sky;
            sky[4] = '0' + gPranksInfo.skyCount;
            print(play, sky, PAGE_RIGHT - 66, y, selected ? PAGE_GOLD : PAGE_WHITE);
        }
        y -= PAGE_ROW + 4;
    }

    status = Pranks_StatusNow();
    Page_Status(play, kStatusText[status], 42 - PAGE_ROW * 8 - 1, kStatusColor[status]);
    Page_End(play);
}

/*
 * Entry points of the module (include/combo/pranks.h)
 */

static void Versus_Update(PlayState* play)
{
    if (Config_Flag(CFG_CUSTOM_PRANKS))
        Pranks_Tick(play);
    Sabotage_Update(play);
}

static int Versus_Receive(u8 to, u8 op, u16 gi, u16 flags, u32 key, u8 from, const u8* name)
{
    if (to == SABOTAGE_TO)
        return Sabotage_Receive(gPlay, gi, key, from, name);

    /* A prank never holds the WAL up */
    if (Config_Flag(CFG_CUSTOM_PRANKS))
        Pranks_Receive(op, gi, flags, key, from);
    return 1;
}

static void Versus_MenuUpdate(PlayState* play)
{
    if (g.menuScreen == MENU_SABOTAGE)
        Sabotage_MenuUpdate(play);
    else
        Pranks_MenuUpdate(play);
}

static void Versus_MenuDraw(PlayState* play)
{
    if (g.menuScreen == MENU_SABOTAGE)
        Sabotage_MenuDraw(play);
    else
        Pranks_MenuDraw(play);
}

static const PranksApi kPranksApi = {
    Versus_Update,
    Versus_Receive,
    Versus_MenuUpdate,
    Versus_MenuDraw,
    FairyCompanion_Attach,
};

/* Type 0x10: the Versus module for src/common/pranks.c, not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x10 }, 0, (void*)&kPranksApi };
