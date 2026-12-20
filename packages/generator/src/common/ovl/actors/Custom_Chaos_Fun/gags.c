/*
 * Fork: Chaos Mode's effect pack "Fun" (see fun_local.h): what goes over the
 * picture (pop-ups, captions, chat, faces), the text boxes, the fake
 * loading screens and the mini-games in the middle of the screen.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "fun_local.h"

#define MAX_TOASTS      3
#define MAX_ADS         2
#define CHAT_LINES      7
#define CHAT_LEN        22
#define CAPTION_FRAMES  (FPS * 5 / 2)

/* The text box: its text, decoded, and how far it is drawn */
#if defined(GAME_OOT)
# define MSG_BUF(m)         ((m)->msgBufDecoded)
# define MSG_LEN(m)         ((m)->decodedTextLen)
# define MSG_DRAW_POS(m)    ((m)->textDrawPos)
# define MSG_DELAY(m)       ((m)->textDelay)
# define MSG_DELAY_TIMER(m) ((m)->textDelayTimer)
#else
# define MSG_BUF(m)         ((u8*)(m)->decodedBuffer.schar)
# define MSG_LEN(m)         ((m)->unk_11ff0)
# define MSG_DRAW_POS(m)    ((m)->unk_11fee)
# define MSG_DELAY(m)       ((m)->unk_12026)
# define MSG_DELAY_TIMER(m) ((m)->unk_12024)
#endif
#define MSG_MAX         200

enum
{
    GAME_PLAYING,
    GAME_RESULT,
    GAME_DONE,
};

typedef struct
{
    const char* name;
    u8          left;
}
GagToast;

typedef struct
{
    u8  ad;
    u8  left;
    s16 x;
    s16 y;
}
GagAd;

typedef struct
{
    char    text[CHAT_LEN + 1];
    u8      color;
}
GagChat;

static struct
{
    /* Achievements */
    GagToast    toasts[MAX_TOASTS];
    u8          stillFrames;
    u8          moving;
    /* Sports Commentator */
    const char* caption;
    u8          captionLeft;
    u8          captionWait;
    /* Pop-Up Ads */
    GagAd       ads[MAX_ADS];
    u8          adWait;
    /* Fake Chat */
    GagChat     chat[CHAT_LINES];
    u8          chatWait;
    /* Meme Text */
    u8          meme;
    u8          memeLeft;
    /* Rate This Room */
    u8          rateWait;
    u8          rateLeft;
    u8          rateStars;
    /* Emoji Reactions */
    u8          emoji;
    u8          emojiLeft;
    /* Text boxes */
    u16         garbled;
    u16         slowPos;
    u8          slowTick;
    /* Mini-games */
    u8          game;
    u8          gameState;
    u8          gameFrames;
    u8          gameResult;
    u8          seq[4];
    u8          seqDone;
    u8          reels[3];
    u8          sureWait;
    u8          sureOpen;
    u8          tip;
}
sGags;

/*
 * Lines
 */
static const char* const kAchievements[] = {
    "Took Damage", "Walked Forward", "Jumped", "Landed", "Did a Roll", "Swung a Sword", "Spin to Win",
    "Defeated an Enemy", "Got Rupees", "Opened a Door", "Talked to Someone", "Pressed a Button",
    "Stood Still", "Touched Grass", "Breathed", "Existed",
};

enum
{
    ACH_HURT, ACH_WALK, ACH_JUMP, ACH_LAND, ACH_ROLL, ACH_SWING, ACH_SPIN,
    ACH_KILL, ACH_RUPEES, ACH_DOOR, ACH_TALK, ACH_BUTTON, ACH_STILL, ACH_GRASS, ACH_BREATHE, ACH_EXIST,
};

static const char* const kCommentHit[] = { "Oh, that's gotta hurt!", "He felt that one!", "Ouch! Right in the tunic!", "And he's down!" };
static const char* const kCommentKill[] = { "WHAT A PLAY!", "He's on fire today!", "INCREDIBLE!", "Textbook finish!" };
static const char* const kCommentSwing[] = { "What a swing!", "Big swing, folks!", "He's going for it!", "Look at that form!" };
static const char* const kCommentLand[] = { "Sticks the landing!", "A perfect ten!", "Gravity: still undefeated." };
static const char* const kCommentRoll[] = { "A daring roll!", "Rolling, rolling...", "Tuck and roll!" };

static const char* const kAds[][2] = {
    { "Deku Sticks,", "50% OFF today!" },
    { "Local Gorons want", "to roll with you!" },
    { "Hot Cuccos in", "YOUR area!" },
    { "Lose 10 lbs with", "this one Bean!" },
    { "Bomb insurance:", "you'll need it." },
    { "Hylian Shields:", "buy 1 get 0 free" },
    { "Fairy Fountain spa", "Now open 24/7" },
    { "You are the 1000th", "visitor! Click!" },
    { "Ganon HATES this", "one weird trick" },
    { "Hot Rupees near", "you. Act now!" },
};

static const char* const kChatNames[] = { "xXSkullKidXx", "navi_main", "cucco_fan", "dekunut99", "zora_queen", "epona_rider", "gorongoron", "tingle4ever" };
static const char* const kChatIdle[] = { "first", "is this the rando?", "nice", "lol", "W", "monkaS", "chat is this real", "Kappa", "where's the sword", "hi mom", "5 head", "go left", "go right", "pog", "lmao" };
static const char* const kChatHit[] = { "LUL", "F", "rip", "KEKW", "skill issue", "ouch" };
static const char* const kChatKill[] = { "POG", "GG", "EZ", "clean", "W" };
static const char* const kChatFall[] = { "KEKW", "he fell lol", "gravity OP" };

static const char* const kMemes[][2] = {
    { "ONE DOES NOT SIMPLY", "WALK INTO HYRULE" },
    { "IT'S DANGEROUS TO GO", "ALONE. TAKE THIS MEME" },
    { "HEY! LISTEN!", "NO." },
    { "SUCH SWORD", "VERY HERO" },
    { "I USED TO BE A HERO", "THEN I TOOK A BOMB" },
    { "TOP TEXT", "BOTTOM TEXT" },
    { "WHY CAN'T I HOLD", "ALL THESE RUPEES" },
    { "YOU HAVE NO POWER", "OVER ME, GANON" },
};

static const char* const kTips[] = {
    "TIP: Swords are sharp.",
    "TIP: Falling is fast travel.",
    "TIP: Bombs explode.",
    "TIP: Hearts are good.",
    "TIP: Try not dying.",
    "TIP: Doors open things.",
};

static const char* const kButtonNames[] = { "A", "B", "C^", "Cv", "C<", "C>" };
static const u16 kButtonMasks[] = { A_BUTTON, B_BUTTON, U_CBUTTONS, D_CBUTTONS, L_CBUTTONS, R_CBUTTONS };
#define GAME_BUTTONS    (A_BUTTON | B_BUTTON | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS)

static const u32 kChatColors[] = { 0xff6060ff, 0x60c0ffff, 0x80ff80ff, 0xffc040ff, 0xd080ffff, 0xff80c0ff };

/*
 * Small helpers
 */
static const char* Gags_Pick(const char* const* list, int count)
{
    return list[Pack_Rand(count)];
}

static void Gags_Toast(int ach)
{
    for (int i = 0; i < MAX_TOASTS; ++i)
    {
        if (sGags.toasts[i].left && sGags.toasts[i].name == kAchievements[ach])
            return;
    }
    for (int i = 0; i < MAX_TOASTS; ++i)
    {
        if (!sGags.toasts[i].left)
        {
            sGags.toasts[i].name = kAchievements[ach];
            sGags.toasts[i].left = 2 * FPS + (u8)(i * FPS);
            return;
        }
    }
}

static void Gags_Caption(const char* const* list, int count)
{
    if (sGags.captionWait)
        return;
    sGags.caption = Gags_Pick(list, count);
    sGags.captionLeft = CAPTION_FRAMES;
    sGags.captionWait = FPS * 3 / 2;
}

static void Gags_ChatAdd(const char* msg)
{
    const char* name;
    int n;
    int i;

    for (i = 0; i < CHAT_LINES - 1; ++i)
        sGags.chat[i] = sGags.chat[i + 1];
    name = kChatNames[Pack_Rand(ARRAY_COUNT(kChatNames))];
    n = 0;
    for (i = 0; name[i] && n < CHAT_LEN - 2; ++i)
        sGags.chat[CHAT_LINES - 1].text[n++] = name[i];
    sGags.chat[CHAT_LINES - 1].text[n++] = ':';
    sGags.chat[CHAT_LINES - 1].text[n++] = ' ';
    for (i = 0; msg[i] && n < CHAT_LEN; ++i)
        sGags.chat[CHAT_LINES - 1].text[n++] = msg[i];
    sGags.chat[CHAT_LINES - 1].text[n] = 0;
    sGags.chat[CHAT_LINES - 1].color = Pack_Rand(ARRAY_COUNT(kChatColors));
}

static void Gags_Emoji(int face)
{
    sGags.emoji = face;
    sGags.emojiLeft = FPS + FPS / 2;
}

/* A number with commas: 12,345 */
static void Gags_Number(char* out, u32 n)
{
    char tmp[16];
    int len;
    int o;

    len = 0;
    do
    {
        if (len == 3 || len == 7 || len == 11)
            tmp[len++] = ',';
        tmp[len++] = '0' + (n % 10);
        n /= 10;
    }
    while (n && len < 14);
    o = 0;
    while (len)
        out[o++] = tmp[--len];
    out[o++] = '!';
    out[o] = 0;
}

/*
 * Text boxes: Translation Error and Wingdings garble the letters (only the
 * letters: a control code's bytes stay as they are), Slow Talker holds them
 * back
 */
static int Gags_CodeArgs(u8 c)
{
#if defined(GAME_OOT)
    switch (c)
    {
    case 0x05: case 0x06: case 0x0c: case 0x0e: case 0x13: case 0x14: case 0x1e:
        return 1;
    case 0x07: case 0x11: case 0x12:
        return 2;
    case 0x15:
        return 3;
    }
#else
    if (c == 0x14)
        return 1;
    if (c >= 0x1b && c <= 0x1f)
        return 2;
#endif
    return 0;
}

static int Gags_Letter(u8 c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static void Gags_Scramble(u8* word, int len)
{
    static const char kVowels[] = "aeiou";
    u8 t;
    int j;

    /* The inside of a word shuffled, its first and last letters kept */
    if (len >= 4)
    {
        for (int i = len - 2; i > 1; --i)
        {
            j = 1 + Pack_Rand(i);
            t = word[i];
            word[i] = word[j];
            word[j] = t;
        }
    }
    else if (len >= 2 && Pack_Rand(3) == 0)
    {
        t = word[0];
        word[0] = word[1];
        word[1] = t;
    }
    /* Now and then a vowel turns into another */
    for (int i = 0; i < len; ++i)
    {
        for (int v = 0; v < 5; ++v)
        {
            if (word[i] == kVowels[v] && Pack_Rand(5) == 0)
            {
                word[i] = kVowels[Pack_Rand(5)];
                break;
            }
        }
    }
}

static void Gags_Garble(u8* buf, int from, int to, int wingdings)
{
    static const char kSymbols[] = "#$%&*+=?@";
    int start;
    int i;

    i = from;
    while (i < to)
    {
        if (buf[i] < 0x20 || (buf[i] >= 0x7f))
        {
#if defined(GAME_MM)
            if (buf[i] == 0xbf)
                return;
#endif
            i += 1 + Gags_CodeArgs(buf[i]);
            continue;
        }
        if (!Gags_Letter(buf[i]))
        {
            i++;
            continue;
        }
        start = i;
        while (i < to && Gags_Letter(buf[i]))
            i++;
        if (wingdings)
        {
            for (int k = start; k < i; ++k)
                buf[k] = kSymbols[(buf[k] * 7) % 9];
        }
        else
            Gags_Scramble(buf + start, i - start);
    }
}

static void Gags_Text(PlayState* play)
{
    MessageContext* msg;
    int len;

    msg = &play->msgCtx;
    if (msg->msgMode != MSGMODE_TEXT_DISPLAYING)
    {
        sGags.garbled = 0;
        sGags.slowPos = 0;
        return;
    }
    len = MSG_LEN(msg);
    if (len > MSG_MAX)
        len = MSG_MAX;

    if ((Pack_Running(CHAOS_TRANSLATION_ERROR) || Pack_Running(CHAOS_WINGDINGS)) && sGags.garbled < len)
    {
        Gags_Garble(MSG_BUF(msg), sGags.garbled, len, Pack_Running(CHAOS_WINGDINGS));
        sGags.garbled = len;
    }

    if (Pack_Running(CHAOS_SLOW_TALKER))
    {
        /* One letter every few frames, and no skipping */
        if (MSG_DRAW_POS(msg) + 1 < sGags.slowPos)
            sGags.slowPos = MSG_DRAW_POS(msg);
        if (++sGags.slowTick >= 3)
        {
            sGags.slowTick = 0;
            sGags.slowPos++;
        }
        if (MSG_DRAW_POS(msg) > sGags.slowPos)
            MSG_DRAW_POS(msg) = sGags.slowPos;
        if (MSG_DELAY(msg) < 3)
            MSG_DELAY(msg) = 3;
        if (MSG_DRAW_POS(msg) < len)
        {
            play->state.input[0].press.button &= ~(A_BUTTON | B_BUTTON);
            play->state.input[0].cur.button &= ~(A_BUTTON | B_BUTTON);
        }
    }
}

/*
 * Mini-games: the world waits, Link's buttons are the game's
 */
static u16 Gags_TakeButtons(PlayState* play)
{
    Input* input;
    u16 press;

    input = &play->state.input[0];
    press = input->press.button & GAME_BUTTONS;
    input->press.button &= ~(GAME_BUTTONS | Z_TRIG | R_TRIG);
    input->cur.button &= ~(GAME_BUTTONS | Z_TRIG | R_TRIG);
    input->rel.stick_x = input->rel.stick_y = 0;
    input->cur.stick_x = input->cur.stick_y = 0;
    return press;
}

static void Gags_Captcha(PlayState* play, Player* link)
{
    u16 press;

    Pack_FreezeAll(play, 2, 1);
    press = Gags_TakeButtons(play);
    if (sGags.gameState != GAME_PLAYING)
    {
        if (++sGags.gameFrames > FPS)
            Pack_End(CHAOS_CAPTCHA);
        return;
    }
    if (!press)
        return;
    if (press == kButtonMasks[sGags.seq[sGags.seqDone]])
    {
        PlaySound(SFX_CURSOR);
        if (++sGags.seqDone >= 4)
        {
            PlaySound(SFX_CHIME);
            sGags.gameState = GAME_RESULT;
            sGags.gameResult = 1;
            sGags.gameFrames = 0;
        }
        return;
    }
    /* Wrong: a robot after all */
    PlaySound(SFX_ERROR);
    Pack_Hurt(play, link, 24, 1);
    sGags.gameState = GAME_RESULT;
    sGags.gameResult = 0;
    sGags.gameFrames = 0;
}

/* Slot Machine's reels: rupee, heart, bomb, skull, star */
enum
{
    REEL_RUPEE,
    REEL_HEART,
    REEL_BOMB,
    REEL_SKULL,
    REEL_STAR,
    REEL_MAX,
};

static void Gags_SlotSpin(void)
{
    int kind;
    int a;
    int b;

    /* The result first: a third three of a kind, a third a pair */
    kind = Pack_Rand(3);
    a = Pack_Rand(REEL_MAX);
    if (kind == 0)
        sGags.reels[0] = sGags.reels[1] = sGags.reels[2] = a;
    else if (kind == 1)
    {
        b = (a + 1 + Pack_Rand(REEL_MAX - 1)) % REEL_MAX;
        sGags.reels[0] = a;
        sGags.reels[1] = a;
        sGags.reels[2] = b;
        /* The odd one out anywhere */
        if (Pack_Rand(3) == 0)
        {
            sGags.reels[0] = b;
            sGags.reels[2] = a;
        }
        else if (Pack_Rand(2) == 0)
        {
            sGags.reels[1] = b;
            sGags.reels[2] = a;
        }
    }
    else
    {
        sGags.reels[0] = a;
        sGags.reels[1] = (a + 1 + Pack_Rand(2)) % REEL_MAX;
        sGags.reels[2] = (a + 3 + Pack_Rand(2)) % REEL_MAX;
    }
}

static void Gags_SlotPrize(PlayState* play, Player* link)
{
    if (sGags.reels[0] == sGags.reels[1] && sGags.reels[1] == sGags.reels[2])
    {
        switch (sGags.reels[0])
        {
        case REEL_RUPEE:
            AddRupees(50);
            PlaySound(SFX_FIVE);
            break;
        case REEL_HEART:
            Pack_Heal(gSave.info.playerData.healthCapacity);
            break;
        case REEL_BOMB:
            Pack_Explode(play, &link->actor.world.pos);
            break;
        case REEL_SKULL:
            Pack_Hurt(play, link, 32, 1);
            break;
        case REEL_STAR:
            AddRupees(100);
            Pack_Confetti(&link->actor.focus.pos, 40, 6.f);
            PlaySound(SFX_FIVE);
            break;
        }
        sGags.gameResult = 2;
    }
    else if (sGags.reels[0] == sGags.reels[1] || sGags.reels[1] == sGags.reels[2] || sGags.reels[0] == sGags.reels[2])
    {
        AddRupees(5);
        PlaySound(SFX_RUPEE);
        sGags.gameResult = 1;
    }
    else
    {
        PlaySound(SFX_ERROR);
        sGags.gameResult = 0;
    }
}

#define REEL_STOP(i)    (FPS * 3 / 2 + (i) * (FPS * 2 / 3))

static void Gags_SlotMachine(PlayState* play, Player* link)
{
    Pack_FreezeAll(play, 2, 1);
    Gags_TakeButtons(play);
    sGags.gameFrames++;
    for (int i = 0; i < 3; ++i)
    {
        if (sGags.gameFrames == REEL_STOP(i))
            PlaySound(SFX_DECIDE);
    }
    if (sGags.gameState == GAME_PLAYING && sGags.gameFrames >= REEL_STOP(2) + 4)
    {
        Gags_SlotPrize(play, link);
        sGags.gameState = GAME_RESULT;
    }
    if (sGags.gameFrames >= REEL_STOP(2) + 2 * FPS)
        Pack_End(CHAOS_SLOT_MACHINE);
}

static void Gags_CoinFlip(PlayState* play, Player* link)
{
    Pack_FreezeAll(play, 2, 1);
    Gags_TakeButtons(play);
    sGags.gameFrames++;
    if (sGags.gameState == GAME_PLAYING && sGags.gameFrames >= FPS * 3 / 2)
    {
        sGags.gameState = GAME_RESULT;
        if (sGags.gameResult)
            Pack_Heal(32);
        else
        {
            PlaySound(SFX_ERROR);
            Pack_Hurt(play, link, 16, 0);
        }
    }
    if (sGags.gameFrames >= FPS * 3)
        Pack_End(CHAOS_COIN_FLIP);
}

static void Gags_AreYouSure(PlayState* play, Player* link)
{
    u16 press;
    Input* input;

    if (!sGags.sureOpen)
    {
        if (sGags.sureWait)
            sGags.sureWait--;
        else if (Pack_Free(link) && !Message_GetState(&play->msgCtx))
        {
            sGags.sureOpen = 1;
            PlaySound(SFX_POP);
        }
        return;
    }
    input = &play->state.input[0];
    press = input->press.button & (A_BUTTON | B_BUTTON);
    Gags_TakeButtons(play);
    if (press)
    {
        PlaySound((press & A_BUTTON) ? SFX_DECIDE : SFX_CURSOR);
        sGags.sureOpen = 0;
        sGags.sureWait = 4 * FPS + Pack_Rand(2 * FPS);
    }
}

/*
 * Every frame
 */
static void Gags_Events(PlayState* play, Player* link)
{
    int ach;

    /* Achievement Unlocked: something for everything */
    if (Pack_Running(CHAOS_ACHIEVEMENTS))
    {
        ach = -1;
        if (gPackEv.hit)
            ach = ACH_HURT;
        else if (gPackEv.kills)
            ach = ACH_KILL;
        else if (gPackEv.spin)
            ach = ACH_SPIN;
        else if (gPackEv.swung)
            ach = ACH_SWING;
        else if (gPackEv.rolled)
            ach = ACH_ROLL;
        else if (gPackEv.jumped)
            ach = ACH_JUMP;
        else if (gPackEv.landed && gPackEv.airFrames > 4)
            ach = ACH_LAND;
        else if (gPackEv.rupees)
            ach = ACH_RUPEES;
        else if (gPackEv.room)
            ach = ACH_DOOR;
        else if (gPackEv.talked)
            ach = ACH_TALK;
        else if (gPackEv.used)
            ach = ACH_BUTTON;
        if (LINK_SPEED(link) > 2.f)
        {
            if (sGags.stillFrames > FPS && ach < 0)
                ach = ACH_WALK;
            sGags.stillFrames = 0;
            if (sGags.moving < 255)
                sGags.moving++;
            if (sGags.moving == 8 * FPS && ach < 0)
                ach = ACH_GRASS;
        }
        else
        {
            sGags.moving = 0;
            if (sGags.stillFrames < 255)
                sGags.stillFrames++;
            if (sGags.stillFrames == 3 * FPS && ach < 0)
                ach = ACH_STILL;
            if (sGags.stillFrames == 6 * FPS && ach < 0)
                ach = Pack_Rand(2) ? ACH_BREATHE : ACH_EXIST;
        }
        if (ach >= 0)
        {
            Gags_Toast(ach);
            PlaySound(SFX_DECIDE);
        }
    }

    if (Pack_Running(CHAOS_COMMENTATOR))
    {
        if (gPackEv.kills)
            Gags_Caption(kCommentKill, ARRAY_COUNT(kCommentKill));
        else if (gPackEv.hit)
            Gags_Caption(kCommentHit, ARRAY_COUNT(kCommentHit));
        else if (gPackEv.landed && gPackEv.drop > 80.f)
            Gags_Caption(kCommentLand, ARRAY_COUNT(kCommentLand));
        else if (gPackEv.rolled)
            Gags_Caption(kCommentRoll, ARRAY_COUNT(kCommentRoll));
        else if (gPackEv.swung && Pack_Rand(2))
            Gags_Caption(kCommentSwing, ARRAY_COUNT(kCommentSwing));
    }

    if (Pack_Running(CHAOS_DAMAGE_NUMBERS))
    {
        char buf[16];
        Vec3f pos;

        for (int i = 0; i < gPackEv.enemyHits; ++i)
        {
            pos = gPackEv.hitEnemy[i]->focus.pos;
            pos.y += 10.f;
            if (Pack_Rand(5) == 0)
                Pack_FloatText(&pos, "CRIT!", 0xff4040ff, 1);
            else
            {
                Gags_Number(buf, 1000 + (u32)Pack_Rand(999000));
                Pack_FloatText(&pos, buf, 0xffe040ff, 1);
            }
        }
        if (gPackEv.hit)
        {
            pos = link->actor.focus.pos;
            pos.y += 10.f;
            Gags_Number(buf, 100 + (u32)Pack_Rand(99900));
            Pack_FloatText(&pos, buf, 0xff6060ff, 1);
        }
    }

    if (Pack_Running(CHAOS_FAKE_CHAT))
    {
        if (gPackEv.kills)
            Gags_ChatAdd(Gags_Pick(kChatKill, ARRAY_COUNT(kChatKill)));
        else if (gPackEv.hit)
            Gags_ChatAdd(Gags_Pick(kChatHit, ARRAY_COUNT(kChatHit)));
        else if (gPackEv.landed && gPackEv.drop > 80.f)
            Gags_ChatAdd(Gags_Pick(kChatFall, ARRAY_COUNT(kChatFall)));
        if (sGags.chatWait)
            sGags.chatWait--;
        else
        {
            Gags_ChatAdd(Gags_Pick(kChatIdle, ARRAY_COUNT(kChatIdle)));
            sGags.chatWait = FPS / 2 + Pack_Rand(FPS * 3 / 2);
        }
    }

    if (Pack_Running(CHAOS_EMOJI))
    {
        if (gPackEv.hit)
            Gags_Emoji(0);
        else if (gPackEv.kills)
            Gags_Emoji(1);
        else if (gPackEv.landed && gPackEv.drop > 100.f)
            Gags_Emoji(2);
    }

    if (Pack_Running(CHAOS_RATE_ROOM))
    {
        if (gPackEv.room)
            sGags.rateWait = FPS;
        else if (sGags.rateWait && !--sGags.rateWait)
        {
            sGags.rateLeft = 4 * FPS;
            sGags.rateStars = 1 + Pack_Rand(5);
            PlaySound(SFX_POP);
        }
    }
}

static void Gags_Timers(void)
{
    for (int i = 0; i < MAX_TOASTS; ++i)
    {
        if (sGags.toasts[i].left)
            sGags.toasts[i].left--;
    }
    if (sGags.captionLeft)
        sGags.captionLeft--;
    if (sGags.captionWait)
        sGags.captionWait--;
    if (sGags.emojiLeft)
        sGags.emojiLeft--;
    if (sGags.rateLeft)
        sGags.rateLeft--;

    if (Pack_Running(CHAOS_POPUP_ADS))
    {
        for (int i = 0; i < MAX_ADS; ++i)
        {
            if (sGags.ads[i].left)
                sGags.ads[i].left--;
        }
        if (sGags.adWait)
            sGags.adWait--;
        else
        {
            for (int i = 0; i < MAX_ADS; ++i)
            {
                if (!sGags.ads[i].left)
                {
                    sGags.ads[i].ad = Pack_Rand(ARRAY_COUNT(kAds));
                    sGags.ads[i].left = 4 * FPS + Pack_Rand(2 * FPS);
                    sGags.ads[i].x = 20 + Pack_Rand(150);
                    sGags.ads[i].y = 30 + Pack_Rand(130);
                    PlaySound(SFX_POP);
                    break;
                }
            }
            sGags.adWait = 3 * FPS;
        }
    }

    if (Pack_Running(CHAOS_MEME_TEXT))
    {
        if (sGags.memeLeft)
            sGags.memeLeft--;
        else
        {
            sGags.meme = Pack_Rand(ARRAY_COUNT(kMemes));
            sGags.memeLeft = 5 * FPS;
        }
    }
}

void FunGags_Update(PlayState* play, Player* link)
{
    Gags_Text(play);
    if (!gChaosState.ctrl)
        return;

    Gags_Events(play, link);
    Gags_Timers();

    /* Everything waits under these */
    if (Pack_Running(CHAOS_LOADING_SCREEN) || Pack_Running(CHAOS_BUFFERING))
    {
        Pack_FreezeAll(play, 2, 1);
        Gags_TakeButtons(play);
    }
    if (Pack_Running(CHAOS_CAPTCHA))
        Gags_Captcha(play, link);
    else if (Pack_Running(CHAOS_SLOT_MACHINE))
        Gags_SlotMachine(play, link);
    else if (Pack_Running(CHAOS_COIN_FLIP))
        Gags_CoinFlip(play, link);
    else if (Pack_Running(CHAOS_ARE_YOU_SURE))
        Gags_AreYouSure(play, link);
}

/*
 * Drawing
 */
static void Gags_DrawButton(Gfx** dl, int x, int y, int b, int state)
{
    static const u32 kColors[] = { 0x4080ffff, 0x40c040ff, 0xffd030ff, 0xffd030ff, 0xffd030ff, 0xffd030ff };
    u32 color;

    color = (state == 1) ? 0x606060ff : kColors[b];
    Pack_Circle(dl, x, y, 11, (state == 2) ? 0xffffffff : 0x202020ff);
    Pack_Circle(dl, x, y, 9, color);
    Pack_TextCentered(dl, x, y - 6, kButtonNames[b], 0xffffffff);
}

static void Gags_DrawReel(Gfx** dl, int x, int y, int sym)
{
    switch (sym)
    {
    case REEL_RUPEE:
        Pack_Rect(dl, x - 5, y - 10, x + 5, y + 10, 0x30d050ff);
        Pack_Rect(dl, x - 2, y - 7, x + 2, y + 7, 0xa0ffb0ff);
        break;
    case REEL_HEART:
        Pack_Circle(dl, x - 5, y - 3, 6, 0xff3040ff);
        Pack_Circle(dl, x + 5, y - 3, 6, 0xff3040ff);
        for (int i = 0; i < 10; i += 2)
            Pack_Rect(dl, x - 10 + i, y + i - 2, x + 10 - i, y + i, 0xff3040ff);
        break;
    case REEL_BOMB:
        Pack_Circle(dl, x, y + 2, 9, 0x2030a0ff);
        Pack_Rect(dl, x - 1, y - 11, x + 1, y - 6, 0xc0a080ff);
        Pack_Circle(dl, x, y - 12, 2, 0xffc040ff);
        break;
    case REEL_SKULL:
        Pack_Circle(dl, x, y - 1, 9, 0xf0f0e0ff);
        Pack_Circle(dl, x - 4, y - 2, 2, 0x202020ff);
        Pack_Circle(dl, x + 4, y - 2, 2, 0x202020ff);
        Pack_Rect(dl, x - 4, y + 6, x + 4, y + 10, 0xf0f0e0ff);
        break;
    case REEL_STAR:
        Pack_Rect(dl, x - 10, y - 2, x + 10, y + 2, 0xffe040ff);
        Pack_Rect(dl, x - 2, y - 10, x + 2, y + 10, 0xffe040ff);
        Pack_Circle(dl, x, y, 5, 0xffe040ff);
        break;
    }
}

static void Gags_DrawGame(PlayState* play, Gfx** dl)
{
    ChaosSlot* slot;
    int x;
    int w;
    int sym;
    int spin;

    if (Pack_Running(CHAOS_CAPTCHA))
    {
        Pack_Box(dl, 60, 70, 260, 170, 0xf8f8f8f0, 0x4060c0ff);
        Pack_Rect(dl, 60, 70, 260, 86, 0x4060c0ff);
        Pack_TextCentered(dl, 160, 72, "Prove you're not a robot", 0xffffffff);
        Pack_TextCentered(dl, 160, 92, "Press, in order:", 0x202020ff);
        for (int i = 0; i < 4; ++i)
            Gags_DrawButton(dl, 106 + i * 36, 125, sGags.seq[i], (i < sGags.seqDone) ? 1 : (i == sGags.seqDone) ? 2 : 0);
        slot = Pack_Slot(CHAOS_CAPTCHA);
        if (slot && slot->total && sGags.gameState == GAME_PLAYING)
            Pack_Rect(dl, 70, 160, 70 + 180 * slot->left / slot->total, 164, 0x4060c0ff);
        if (sGags.gameState == GAME_RESULT)
            Pack_TextCentered(dl, 160, 146, sGags.gameResult ? "Verified. Welcome, human!" : "ROBOT DETECTED", sGags.gameResult ? 0x20a020ff : 0xe02020ff);
        return;
    }

    if (Pack_Running(CHAOS_SLOT_MACHINE))
    {
        Pack_Box(dl, 80, 60, 240, 170, 0x801010f0, 0xffd030ff);
        Pack_TextCentered(dl, 160, 66, "* SLOTS *", 0xffd030ff);
        for (int i = 0; i < 3; ++i)
        {
            x = 112 + i * 48;
            Pack_Box(dl, x - 20, 86, x + 20, 136, 0xf8f8f8ff, 0x202020ff);
            if (sGags.gameFrames < REEL_STOP(i))
            {
                /* Spinning: the symbols roll by */
                spin = sGags.gameFrames * 3 + i * 2;
                sym = spin % REEL_MAX;
                Gags_DrawReel(dl, x, 111 + ((spin & 1) ? 6 : -6), sym);
            }
            else
                Gags_DrawReel(dl, x, 111, sGags.reels[i]);
        }
        if (sGags.gameState == GAME_RESULT)
        {
            static const char* const kResult[] = { "No luck!", "A pair: +5", "JACKPOT!" };
            static const char* const kTriple[] = { "+50 Rupees!", "Full health!", "KABOOM!", "Cursed!", "+100 Rupees!" };
            Pack_TextCentered(dl, 160, 146, (sGags.gameResult == 2) ? kTriple[sGags.reels[0]] : kResult[sGags.gameResult], 0xffffffff);
        }
        return;
    }

    if (Pack_Running(CHAOS_COIN_FLIP))
    {
        Pack_Box(dl, 110, 70, 210, 170, 0x202040e0, 0xffffffff);
        Pack_TextCentered(dl, 160, 76, "Heads or tails?", 0xffffffff);
        if (sGags.gameState == GAME_PLAYING)
        {
            w = (int)(Math_SinS((s16)(sGags.gameFrames * 0x2800)) * 22.f);
            if (w < 0)
                w = -w;
            Pack_Rect(dl, 160 - w - 1, 102, 160 + w + 1, 148, 0xffd030ff);
        }
        else
        {
            Pack_Circle(dl, 160, 125, 22, 0xffd030ff);
            Pack_Circle(dl, 160, 125, 18, 0xe0b020ff);
            Pack_TextBig(dl, 153, 114, sGags.gameResult ? "H" : "T", 0xffffffff, 2);
            Pack_TextCentered(dl, 160, 152, sGags.gameResult ? "Heads! +2 hearts" : "Tails! Ouch.", 0xffffffff);
        }
        return;
    }

    if (Pack_Running(CHAOS_ARE_YOU_SURE) && sGags.sureOpen)
    {
        Pack_Box(dl, 90, 90, 230, 150, 0xf0f0f0f8, 0x202020ff);
        Pack_Rect(dl, 90, 90, 230, 104, 0x3050a0ff);
        Pack_Text(dl, 94, 91, "Confirm", 0xffffffff);
        Pack_TextCentered(dl, 160, 110, "Are you sure?", 0x202020ff);
        Pack_TextCentered(dl, 160, 132, "A: Yes    B: No", 0x3050a0ff);
    }
}

static void Gags_DrawFace(Gfx** dl, int x, int y, int face)
{
    Pack_Circle(dl, x, y, 14, 0x202020ff);
    Pack_Circle(dl, x, y, 13, 0xffd030ff);
    switch (face)
    {
    case 0:
        /* Shocked */
        Pack_Circle(dl, x - 5, y - 4, 2, 0x202020ff);
        Pack_Circle(dl, x + 5, y - 4, 2, 0x202020ff);
        Pack_Circle(dl, x, y + 5, 4, 0x202020ff);
        break;
    case 1:
        /* Cool: sunglasses, a grin */
        Pack_Rect(dl, x - 10, y - 6, x - 1, y - 1, 0x101010ff);
        Pack_Rect(dl, x + 1, y - 6, x + 10, y - 1, 0x101010ff);
        Pack_Rect(dl, x - 11, y - 6, x + 11, y - 4, 0x101010ff);
        Pack_Rect(dl, x - 6, y + 5, x + 6, y + 7, 0x202020ff);
        Pack_Rect(dl, x + 4, y + 3, x + 7, y + 6, 0x202020ff);
        break;
    case 2:
        /* Crying */
        Pack_Rect(dl, x - 7, y - 4, x - 2, y - 2, 0x202020ff);
        Pack_Rect(dl, x + 2, y - 4, x + 7, y - 2, 0x202020ff);
        Pack_Rect(dl, x - 6, y - 2, x - 3, y + 9, 0x60a0ffff);
        Pack_Rect(dl, x + 3, y - 2, x + 6, y + 9, 0x60a0ffff);
        Pack_Rect(dl, x - 4, y + 6, x + 4, y + 8, 0x202020ff);
        break;
    }
}

void FunGags_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    ChaosSlot* slot;
    f32 x;
    f32 y;
    f32 w;
    f32 fx;
    f32 fy;
    int h;
    int ty;
    int n;
    int sx;
    int sy;
    s16 a;

    link = GET_PLAYER(play);
    if (!link)
        return;

    /* Censored: a black bar across Link */
    if (Pack_Running(CHAOS_CENSORED) && Pack_Project(play, &link->actor.world.pos, &x, &y, &w) && Pack_Project(play, &link->actor.focus.pos, &fx, &fy, &w))
    {
        h = (int)(y - fy);
        if (h < 10)
            h = 10;
        if (h > 160)
            h = 160;
        sx = (int)x;
        sy = (int)(y - h * 0.55f);
        Pack_Rect(dl, sx - h / 2 - 8, sy - h / 5 - 2, sx + h / 2 + 8, sy + h / 5 + 2, 0x000000ff);
        if (h > 40)
            Pack_TextCentered(dl, sx, sy - 6, "CENSORED", 0xffffffff);
    }

    /* Emoji Reactions: a face over his head */
    if (Pack_Running(CHAOS_EMOJI) && sGags.emojiLeft && Pack_Project(play, &link->actor.focus.pos, &x, &y, &w))
        Gags_DrawFace(dl, (int)x, (int)y - 30 - (FPS * 3 / 2 - sGags.emojiLeft), sGags.emoji);

    /* Meme Text */
    if (Pack_Running(CHAOS_MEME_TEXT))
    {
        for (int i = 0; i < 2; ++i)
        {
            const char* line = kMemes[sGags.meme][i];
            Pack_TextBig(dl, 160 - Pack_TextWidth(line), i ? 196 : 18, line, 0xffffffff, 2);
        }
    }

    /* Sports Commentator: a caption at the bottom */
    if (Pack_Running(CHAOS_COMMENTATOR) && sGags.captionLeft && sGags.caption)
    {
        n = Pack_TextWidth(sGags.caption);
        Pack_Rect(dl, 160 - n / 2 - 6, 200, 160 + n / 2 + 6, 216, 0x000000c0);
        Pack_TextCentered(dl, 160, 202, sGags.caption, 0xffff80ff);
    }

    /* Fake Chat, down the left */
    if (Pack_Running(CHAOS_FAKE_CHAT))
    {
        Pack_Rect(dl, 4, 60, 160, 60 + CHAT_LINES * 13 + 4, 0x00000080);
        for (int i = 0; i < CHAT_LINES; ++i)
        {
            if (sGags.chat[i].text[0])
                Pack_Text(dl, 8, 62 + i * 13, sGags.chat[i].text, kChatColors[sGags.chat[i].color]);
        }
    }

    /* Pop-Up Ads */
    if (Pack_Running(CHAOS_POPUP_ADS))
    {
        for (int i = 0; i < MAX_ADS; ++i)
        {
            GagAd* ad = &sGags.ads[i];
            if (!ad->left)
                continue;
            Pack_Box(dl, ad->x, ad->y, ad->x + 140, ad->y + 50, 0xfffff0ff, 0x202020ff);
            Pack_Rect(dl, ad->x, ad->y, ad->x + 140, ad->y + 12, 0xe03030ff);
            Pack_Text(dl, ad->x + 3, ad->y, "AD", 0xffffffff);
            Pack_Text(dl, ad->x + 126, ad->y, "X", 0xffffffff);
            Pack_Text(dl, ad->x + 4, ad->y + 16, kAds[ad->ad][0], 0x202020ff);
            Pack_Text(dl, ad->x + 4, ad->y + 30, kAds[ad->ad][1], 0xd02020ff);
        }
    }

    /* Rate This Room */
    if (Pack_Running(CHAOS_RATE_ROOM) && sGags.rateLeft)
    {
        Pack_Box(dl, 90, 150, 230, 200, 0x202040e0, 0xffffffff);
        Pack_TextCentered(dl, 160, 154, "How was your stay?", 0xffffffff);
        for (int i = 0; i < 5; ++i)
        {
            sx = 120 + i * 20;
            sy = 182;
            Pack_Rect(dl, sx - 6, sy - 1, sx + 7, sy + 2, (i < sGags.rateStars) ? 0xffd030ff : 0x606060ff);
            Pack_Rect(dl, sx - 1, sy - 6, sx + 2, sy + 7, (i < sGags.rateStars) ? 0xffd030ff : 0x606060ff);
            Pack_Circle(dl, sx, sy, 3, (i < sGags.rateStars) ? 0xffd030ff : 0x606060ff);
        }
    }

    /* Achievement Unlocked: toasts at the bottom */
    if (Pack_Running(CHAOS_ACHIEVEMENTS))
    {
        ty = 186;
        for (int i = 0; i < MAX_TOASTS; ++i)
        {
            if (!sGags.toasts[i].left || sGags.toasts[i].left > 2 * FPS)
                continue;
            Pack_Box(dl, 70, ty, 250, ty + 28, 0x202020e8, 0x40c040ff);
            Pack_Circle(dl, 84, ty + 14, 9, 0x40c040ff);
            Pack_Text(dl, 81, ty + 8, "G", 0xffffffff);
            Pack_Text(dl, 98, ty + 2, "Achievement Unlocked", 0xa0ffa0ff);
            Pack_Text(dl, 98, ty + 14, sGags.toasts[i].name, 0xffffffff);
            ty -= 32;
        }
    }

    /* Mini-games */
    Gags_DrawGame(play, dl);

    /* Fake screens over everything */
    if (Pack_Running(CHAOS_BUFFERING))
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00000070);
        for (int i = 0; i < 8; ++i)
        {
            a = (s16)(i * 0x2000);
            n = ((gChaosState.ticks / 2) - i) & 7;
            Pack_Circle(dl, 160 + (int)(Math_SinS(a) * 18.f), 120 - (int)(Math_CosS(a) * 18.f), 3, 0xffffff00 | (0xff - n * 28));
        }
    }
    if (Pack_Running(CHAOS_LOADING_SCREEN))
    {
        Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
        Pack_TextBig(dl, 20, 196, "Loading...", 0xffffffff, 2);
        Pack_Text(dl, 20, 172, kTips[sGags.tip % ARRAY_COUNT(kTips)], 0xc0c0c0ff);
        a = (s16)(gChaosState.ticks * 0x1400);
        Pack_Circle(dl, 280 + (int)(Math_SinS(a) * 12.f), 206 - (int)(Math_CosS(a) * 12.f), 4, 0xffd030ff);
        slot = Pack_Slot(CHAOS_LOADING_SCREEN);
        if (slot && slot->total)
            Pack_Rect(dl, 20, 224, 20 + 280 * (slot->total - slot->left) / slot->total, 228, 0x40c0ffff);
    }
}

/*
 * The hooks
 */
int FunGags_CanPick(PlayState* play, int effect)
{
    Player* link;

    switch (effect)
    {
    case CHAOS_CAPTCHA:
    case CHAOS_SLOT_MACHINE:
    case CHAOS_COIN_FLIP:
        /* Not in the middle of a text box or a cutscene */
        link = GET_PLAYER(play);
        return link && Pack_Free(link) && !Message_GetState(&play->msgCtx);
    }
    return 1;
}

void FunGags_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ACHIEVEMENTS:
        for (int i = 0; i < MAX_TOASTS; ++i)
            sGags.toasts[i].left = 0;
        sGags.stillFrames = 0;
        sGags.moving = 0;
        break;
    case CHAOS_COMMENTATOR:
        sGags.captionLeft = 0;
        sGags.captionWait = 0;
        break;
    case CHAOS_POPUP_ADS:
        for (int i = 0; i < MAX_ADS; ++i)
            sGags.ads[i].left = 0;
        sGags.adWait = 0;
        break;
    case CHAOS_FAKE_CHAT:
        for (int i = 0; i < CHAT_LINES; ++i)
            sGags.chat[i].text[0] = 0;
        sGags.chatWait = 0;
        break;
    case CHAOS_MEME_TEXT:
        sGags.memeLeft = 0;
        break;
    case CHAOS_RATE_ROOM:
        sGags.rateWait = 0;
        sGags.rateLeft = 0;
        break;
    case CHAOS_EMOJI:
        sGags.emojiLeft = 0;
        break;
    case CHAOS_LOADING_SCREEN:
        sGags.tip = Pack_Rand(ARRAY_COUNT(kTips));
        break;
    case CHAOS_CAPTCHA:
        for (int i = 0; i < 4; ++i)
            sGags.seq[i] = Pack_Rand(ARRAY_COUNT(kButtonMasks));
        sGags.seqDone = 0;
        sGags.gameState = GAME_PLAYING;
        sGags.gameFrames = 0;
        sGags.gameResult = 0;
        PlaySound(SFX_POP);
        break;
    case CHAOS_SLOT_MACHINE:
        Gags_SlotSpin();
        sGags.gameState = GAME_PLAYING;
        sGags.gameFrames = 0;
        sGags.gameResult = 0;
        PlaySound(SFX_BOX);
        break;
    case CHAOS_COIN_FLIP:
        sGags.gameState = GAME_PLAYING;
        sGags.gameFrames = 0;
        sGags.gameResult = Pack_Rand(2);
        PlaySound(SFX_RUPEE);
        break;
    case CHAOS_ARE_YOU_SURE:
        sGags.sureOpen = 0;
        sGags.sureWait = FPS;
        break;
    }
}

void FunGags_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_CAPTCHA:
        /* Out of time: a robot */
        if (sGags.gameState == GAME_PLAYING && link)
        {
            PlaySound(SFX_ERROR);
            Pack_Hurt(play, link, 24, 1);
        }
        sGags.gameState = GAME_DONE;
        break;
    case CHAOS_SLOT_MACHINE:
        if (sGags.gameState == GAME_PLAYING && link)
            Gags_SlotPrize(play, link);
        sGags.gameState = GAME_DONE;
        break;
    case CHAOS_COIN_FLIP:
        if (sGags.gameState == GAME_PLAYING)
        {
            if (sGags.gameResult)
                Pack_Heal(32);
            else if (link)
                Pack_Hurt(play, link, 16, 0);
        }
        sGags.gameState = GAME_DONE;
        break;
    case CHAOS_ARE_YOU_SURE:
        sGags.sureOpen = 0;
        break;
    }
}

void FunGags_NewScene(void)
{
    sGags.garbled = 0;
    sGags.slowPos = 0;
    sGags.rateLeft = 0;
    sGags.emojiLeft = 0;
}
