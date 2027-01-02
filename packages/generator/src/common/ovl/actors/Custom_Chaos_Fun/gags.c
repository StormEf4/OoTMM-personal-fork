/*
 * Fork: Chaos Mode's "Fun" packs (see fun_local.h): what goes over the
 * picture (pop-ups, captions, chat, faces), the text boxes, the fake
 * loading screens and the mini-games in the middle of the screen.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "fun_local.h"

#define MAX_TOASTS      3
#define MAX_ADS         2
#define CHAT_Y          (186 - CHAT_LINES * 13)     /* Its foot just above the rupees */
#define CHAT_LINES      7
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
    const char* name;       /* With its colon (NULL: no line yet) */
    const char* text;
    u32         color;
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

static const char* const kChatNames[] = { "xXSkullKidXx:", "navi_main:", "cucco_fan:", "dekunut99:", "zora_queen:", "epona_rider:", "gorongoron:", "tingle4ever:" };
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
    "Swords are sharp.",
    "Falling is fast travel.",
    "Bombs explode.",
    "Hearts are good.",
    "Try not dying.",
    "Doors open things.",
};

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
    GagChat* line;

    for (int i = 0; i < CHAT_LINES - 1; ++i)
        sGags.chat[i] = sGags.chat[i + 1];
    line = &sGags.chat[CHAT_LINES - 1];
    line->name = Gags_Pick(kChatNames, ARRAY_COUNT(kChatNames));
    line->text = msg;
    line->color = kChatColors[Pack_Rand(ARRAY_COUNT(kChatColors))];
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
    Pack_Hold();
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

static void FunGags_Update(PlayState* play, Player* link)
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

static void Gags_DrawReel(Gfx** dl, int x, int y, int sym, u32 alpha)
{
    static const u8 kBadge[REEL_MAX] = {
        [REEL_RUPEE] = ART_RUPEE, [REEL_HEART] = ART_HEART, [REEL_BOMB] = ART_BOMB, [REEL_SKULL] = ART_SKULL, [REEL_STAR] = ART_STAR,
    };
    static const u32 kColor[REEL_MAX] = {
        [REEL_RUPEE] = 0x40e868ff, [REEL_HEART] = 0xff3c54ff, [REEL_BOMB] = 0x4458b0ff, [REEL_SKULL] = 0xf4f0e4ff, [REEL_STAR] = 0xffd030ff,
    };

    /* (Its shadow on the drum) */
    Art_Glow(dl, x + 1, y + 3, 16, alpha * 3 / 8);
    Art_Badge(dl, kBadge[sym], x, y, 14, kColor[sym] & (0xffffff00 | alpha));
}

/* The one-armed bandit: its cabinet, the arm, the drums behind glass, a tray for what never comes */
static void Gags_DrawSlots(Gfx** dl)
{
    static const u32 kLights[2] = { 0xffd850ff, 0xff5038ff };
    const char* str;
    f32 pull;
    int x;
    int sym;
    int spin;
    int off;

    /* The arm: its socket, a steel rod down to where it is pulled, a red knob */
    pull = sGags.gameFrames < REEL_STOP(0) ? 34.f : 0.f;
    Art_Panel(dl, 244, 96, 256, 126, 0xb0b4c0ff, 0x50545eff, 0x303238ff);
    Art_Line(dl, 251, 111, 258, 72 + pull, 5, 0x50545eff);
    Art_Line(dl, 250.4f, 111, 257.4f, 72 + pull, 2.4f, 0xe0e4f0ff);
    Art_Badge(dl, ART_BALL, 258, 68 + pull, 8, 0xf02828ff);
    Art_Panel(dl, 74, 46, 246, 180, 0xe03038ff, 0x500810ff, 0xffd040ff);
    Art_Gradient(dl, 77, 49, 243, 82, 0xffe06038, 0xffe06000);
    /* Its lights run round the sign */
    for (int i = 0; i < 9; ++i)
        Art_Lamp(dl, 86 + i * 18.5f, 53, 2.6f, kLights[(i + gChaosState.ticks / 4) & 1], (i + gChaosState.ticks / 4) & 1);
    Art_Glow(dl, 160, 70, 50, 0xffb03060);
    Art_Mark(dl, 160, 70, "SLOTS", 0xffd040ff, 21.f, ART_TITLE);
    for (int i = -1; i <= 1; i += 2)
        Art_Badge(dl, ART_STAR, 160 + i * 46, 69, 8, 0xffd040ff);
    /* The window, framed in gold */
    Art_Panel(dl, 84, 82, 236, 144, 0xffe080ff, 0x986010ff, 0x583808ff);
    Art_Panel(dl, 88, 86, 232, 140, 0x181818ff, 0x080808ff, 0x000000ff);
    for (int i = 0; i < 3; ++i)
    {
        x = 112 + i * 48;
        Art_Gradient(dl, x - 21, 88, x + 21, 113, 0x9a9488ff, 0xfffdf4ff);
        Art_Gradient(dl, x - 21, 113, x + 21, 138, 0xfffdf4ff, 0x8c8678ff);
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, x - 21, 88, x + 21, 138);
        if (sGags.gameFrames < REEL_STOP(i))
        {
            /* Spinning: the symbols roll down through the window */
            spin = sGags.gameFrames * 3 + i * 2;
            off = (spin * 9) % 26;
            sym = spin / 3;
            for (int k = -1; k <= 1; ++k)
                Gags_DrawReel(dl, x, 113 + off + k * 26, (sym - k + REEL_MAX * 4) % REEL_MAX, 0xb0);
        }
        else
            Gags_DrawReel(dl, x, 113, sGags.reels[i], 0xff);
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
        /* A drum: in the dark at its top and bottom */
        Art_Gradient(dl, x - 21, 88, x + 21, 100, 0x201808b0, 0x20180800);
        Art_Gradient(dl, x - 21, 126, x + 21, 138, 0x20180800, 0x201808b0);
    }
    /* The glass; the line that pays, between two arrows */
    Art_Gradient(dl, 90, 88, 230, 108, 0xffffff48, 0xffffff08);
    Art_Fill(dl, 90, 112.5f, 230, 113.5f, 0xff202870);
    for (int i = -1; i <= 1; i += 2)
        Art_Lamp(dl, 160 + i * 74, 113, 2.6f, 0xff3030ff, 1);
    if (sGags.gameState != GAME_RESULT)
    {
        Art_Panel(dl, 112, 154, 208, 172, 0x181014ff, 0x40383cff, 0xc0a050ff);
        Art_Gradient(dl, 114, 156, 206, 162, 0x000000c0, 0x00000000);
        return;
    }
    {
        static const char* const kResult[] = { "No luck!", "A pair: +5", "JACKPOT!" };
        static const char* const kTriple[] = { "+50 Rupees!", "Full health!", "KABOOM!", "Cursed!", "+100 Rupees!" };

        str = (sGags.gameResult == 2) ? kTriple[sGags.reels[0]] : kResult[sGags.gameResult];
        if (sGags.gameResult == 2)
        {
            Art_Glow(dl, 160, 162, 80, 0xffd04080);
            for (int i = 0; i < 8; ++i)
            {
                s16 a = (s16)(gChaosState.ticks * 0x600 + i * 0x2000);
                Art_Icon(dl, ART_SPARK, 160 + Math_SinS(a) * 74, 161 + Math_CosS(a) * 14, 8, 0xfff080ff);
            }
        }
        Art_Mark(dl, 160, 162, str, (sGags.gameResult == 2) ? 0xffe040ff : 0xffffffff, 17.f, ART_TITLE);
    }
}

/* A gold coin, w its half width as it turns: its rim's thickness, then its face */
static void Gags_Coin(Gfx** dl, f32 x, f32 y, f32 w, const char* face)
{
    Art_BadgeWide(dl, ART_COIN, x + (24.f - w) * 0.12f, y + 0.6f, w + 1.f, 24, 0xb07818ff);
    Art_BadgeWide(dl, ART_COIN, x, y, w < 2.f ? 2.f : w, 24, 0xffcc3cff);
    if (!face)
        return;
    /* Struck in it: a dark side, a light side */
    Art_Mark(dl, x + 0.9f, y + 1.2f, face, 0xfff4b0ff, 27.f, 0);
    Art_Mark(dl, x - 0.6f, y - 0.8f, face, 0x4c2c04ff, 27.f, 0);
    Art_Mark(dl, x, y, face, 0x9c5c0cff, 27.f, 0);
}

/*
 * Drawing
 */
static void Gags_DrawButton(Gfx** dl, int x, int y, int b, int state)
{
    static const char* const kIcons[] = { ART_A, ART_B, ART_CUP, ART_CDOWN, ART_CLEFT, ART_CRIGHT };

    /* A slot for each; the one to press now glows and bobs, pressed ones are down, with a check */
    Art_Panel(dl, x - 14, y - 14, x + 14, y + 14, 0xc4cad8ff, 0xf4f6fcff, 0x98a0b4ff);
    if (state == 2)
    {
        Art_Glow(dl, x, y, 19.f + Math_SinS((s16)(gChaosState.ticks * 0x1800)) * 2.f, 0xffb020c0);
        y -= 1 + ((gChaosState.ticks >> 2) & 1);
    }
    Art_Button(dl, kIcons[b], x, y, 10.f, state == 1);
    if (state == 1)
    {
        Art_Glyph(dl, GLYPH_CHECK, x + 6, y + 7, 7, 0x0c5018ff);
        Art_Glyph(dl, GLYPH_CHECK, x + 5, y + 6, 7, 0x40e860ff);
    }
}

/* A window like a computer's: a title bar, a close box */
static void Gags_Window(Gfx** dl, int x0, int y0, int x1, int y1, u32 bar, const char* title)
{
    Art_Panel(dl, x0, y0, x1, y1, 0xfcfdfff8, 0xdce2eef8, 0x283040ff);
    Art_Panel(dl, x0 + 2, y0 + 2, x1 - 2, y0 + 17, Art_Shade(bar, 0.3f), Art_Shade(bar, -0.35f), 0);
    Art_Fill(dl, x0 + 2, y0 + 17, x1 - 2, y0 + 18, Art_Shade(bar, -0.6f));
    Art_Gradient(dl, x0 + 2, y0 + 18, x1 - 2, y0 + 22, 0x00000038, 0x00000000);
    Art_Text(dl, x0 + 7, y0 + 4, title, 0xffffffff, 12.f, ART_SHADOW);
    Art_Panel(dl, x1 - 17, y0 + 4, x1 - 5, y0 + 15, 0xff7868ff, 0xb81c20ff, 0x701018ff);
    for (int i = 0; i < 2; ++i)
        Art_Line(dl, x1 - 13, y0 + (i ? 12 : 7), x1 - 9, y0 + (i ? 7 : 12), 1.4f, 0xffffffff);
}

static void Gags_DrawGame(PlayState* play, Gfx** dl)
{
    ChaosSlot* slot;
    const char* str;
    f32 w;
    f32 off;

    if (Pack_Running(CHAOS_CAPTCHA))
    {
        Gags_Window(dl, 60, 66, 260, 176, 0x4a72e8ff, "Prove you're not a robot");
        Art_Mark(dl, 160, 96, "Press, in order:", 0x303848ff, 12.f, ART_SHADOW | ART_DARK_INK);
        for (int i = 0; i < 4; ++i)
            Gags_DrawButton(dl, 106 + i * 36, 123, sGags.seq[i], (i < sGags.seqDone) ? 1 : (i == sGags.seqDone) ? 2 : 0);
        slot = Pack_Slot(CHAOS_CAPTCHA);
        if (slot && slot->total && sGags.gameState == GAME_PLAYING)
            Art_Bar(dl, 72, 157, 248, 165, (f32)slot->left / slot->total, 0x4a72e8ff);
        if (sGags.gameState == GAME_RESULT)
        {
            str = sGags.gameResult ? "Verified. Welcome, human!" : "ROBOT DETECTED";
            off = Art_TextWidth(str, 13.f) / 2;
            Art_Panel(dl, 142 - off, 147, 170 + off, 169, sGags.gameResult ? 0xd8ffe0ff : 0xffe0dcff, sGags.gameResult ? 0xa8ecb8ff : 0xf8b8b0ff, sGags.gameResult ? 0x30a048ff : 0xc02828ff);
            Art_Badge(dl, sGags.gameResult ? ART_STAR : ART_SKULL, 154 - off, 158, 8, sGags.gameResult ? 0x40d050ff : 0xe8e8e8ff);
            Art_Mark(dl, 165, 158, str, sGags.gameResult ? 0x187028ff : 0xc01818ff, 13.f, ART_SHADOW | ART_DARK_INK);
        }
        return;
    }

    if (Pack_Running(CHAOS_SLOT_MACHINE))
    {
        Gags_DrawSlots(dl);
        return;
    }

    if (Pack_Running(CHAOS_COIN_FLIP))
    {
        Art_Board(dl, ART_WEAVE, 100, 64, 220, 178, 0x2c3c80f0, 0x101838f0, 0xffd060ff);
        Art_Mark(dl, 160, 78, "Heads or tails?", 0xffffffff, 13.f, ART_SHADOW);
        Art_Glow(dl, 160, 122, 44, 0xffe06050);
        if (sGags.gameState == GAME_PLAYING)
        {
            /* Turning over and over in the air, its shadow under it */
            w = fabsf(Math_SinS((s16)(sGags.gameFrames * 0x2800)) * 24.f);
            off = Math_SinS((s16)(sGags.gameFrames * 0x0e00)) * 8.f;
            Art_Glow(dl, 160, 164, 20, 0x00000060);
            Gags_Coin(dl, 160, 122 - off, w, NULL);
        }
        else
        {
            Gags_Coin(dl, 160, 121, 24, sGags.gameResult ? "H" : "T");
            for (int i = 0; sGags.gameResult && i < 5; ++i)
            {
                s16 a = (s16)(gChaosState.ticks * 0x300 + i * 0x3333);
                Art_Icon(dl, ART_SPARK, 160 + Math_SinS(a) * 32, 121 + Math_CosS(a) * 30, 7, 0xfff0a0ff);
            }
            Art_Mark(dl, 160, 162, sGags.gameResult ? "Heads! +2 hearts" : "Tails! Ouch.", sGags.gameResult ? 0x80ff80ff : 0xff8080ff, 13.f, ART_SHADOW);
        }
        return;
    }

    if (Pack_Running(CHAOS_ARE_YOU_SURE) && sGags.sureOpen)
    {
        Gags_Window(dl, 88, 84, 232, 158, 0x3c64c8ff, "Confirm");
        Art_Badge(dl, ART_BALL, 108, 117, 10, 0xffc020ff);
        Art_Mark(dl, 108, 117, "?", 0x503000ff, 17.f, 0);
        Art_Mark(dl, 170, 117, "Are you sure?", 0x202838ff, 14.f, ART_SHADOW | ART_DARK_INK);
        for (int i = 0; i < 2; ++i)
        {
            int x = i ? 166 : 104;

            Art_Panel(dl, x, 132, x + 50, 151, 0xffffffff, 0xc0c8dcff, 0x506080ff);
            Art_Button(dl, i ? ART_B : ART_A, x + 12, 141, 7, 0);
            Art_Text(dl, x + 23, 135, i ? "No" : "Yes", 0x202838ff, 12.f, 0);
        }
    }
}

/* A round yellow face with the light on it */
static void Gags_DrawFace(Gfx** dl, int x, int y, int face)
{
    Art_Glow(dl, x + 1, y + 5, 21, 0x00000070);
    /* Round, its shade orange, not brown: a deep ball, light laid over it */
    Art_Badge(dl, ART_BALL, x, y, 16, 0xffa018ff);
    Art_Oval(dl, x - 0.6f, y - 0.8f, 14.4f, 14.2f, 0xffcc28b0);
    Art_Glow(dl, x - 5, y - 7, 9, 0xffffc0a0);
    /* Its cheeks */
    for (int i = -1; i <= 1; i += 2)
        Art_Glow(dl, x + i * 9, y + 4, 5, 0xff602860);
    switch (face)
    {
    case 0:
        /* Shocked: wide eyes under raised brows, an open mouth */
        for (int i = -1; i <= 1; i += 2)
        {
            Art_Oval(dl, x + i * 5, y - 3, 3.4f, 4.2f, 0xffffffff);
            Art_Circle(dl, x + i * 5, y - 2.6f, 1.9f, 0x302010ff);
            Art_Circle(dl, x + i * 5 - 0.6f, y - 3.4f, 0.7f, 0xffffffff);
            Art_Line(dl, x + i * 3, y - 10, x + i * 7, y - 9, 1.3f, 0x704810ff);
        }
        Art_Oval(dl, x, y + 7, 4, 5, 0x401808ff);
        Art_Oval(dl, x, y + 9.4f, 2.8f, 2.2f, 0xe85058ff);
        break;
    case 1:
        /* Cool: dark glasses, the sky in them, a smirk */
        Art_Fill(dl, x - 14, y - 6, x + 14, y - 4.4f, 0x101010ff);
        for (int i = -1; i <= 1; i += 2)
        {
            Art_Panel(dl, x + i * 6 - 5, y - 6, x + i * 6 + 5, y + 1, 0x384468ff, 0x08080cff, 0x101010ff);
            Art_Line(dl, x + i * 6 - 3, y - 1.5f, x + i * 6 - 0.6f, y - 4.4f, 1.2f, 0xffffffa0);
        }
        Art_Line(dl, x - 4, y + 7.4f, x + 3, y + 7.6f, 1.6f, 0x401808ff);
        Art_Line(dl, x + 3, y + 7.6f, x + 7, y + 4.6f, 1.6f, 0x401808ff);
        break;
    case 2:
        /* Crying: shut eyes, streams of tears, a wobbly mouth */
        for (int i = -1; i <= 1; i += 2)
        {
            Art_Gradient(dl, x + i * 6 - 2, y - 2, x + i * 6 + 2, y + 12, 0x90d8ffc0, 0x4098f0e0);
            Art_Badge(dl, ART_BALL, x + i * 6, y + 13, 3, 0x68b8ffff);
            Art_Line(dl, x + i * 3, y - 1.4f, x + i * 6, y - 3.4f, 1.4f, 0x302010ff);
            Art_Line(dl, x + i * 6, y - 3.4f, x + i * 9, y - 1.4f, 1.4f, 0x302010ff);
        }
        Art_Oval(dl, x, y + 7, 4.4f, 3, 0x401808ff);
        Art_Oval(dl, x, y + 8.4f, 3, 1.4f, 0xe85058ff);
        break;
    }
}

static void FunGags_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    ChaosSlot* slot;
    const char* line;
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
        Art_Panel(dl, sx - h / 2 - 8, sy - h / 5 - 2, sx + h / 2 + 8, sy + h / 5 + 2, 0x0a0a0aff, 0x000000ff, 0);
        if (h > 40)
            Art_Mark(dl, sx, sy, "CENSORED", 0xffffffff, h > 90 ? 16.f : 12.f, 0);
    }

    /* Emoji Reactions: a face over his head */
    if (Pack_Running(CHAOS_EMOJI) && sGags.emojiLeft && Pack_Project(play, &link->actor.focus.pos, &x, &y, &w))
        Gags_DrawFace(dl, (int)x, (int)y - 30 - (FPS * 3 / 2 - sGags.emojiLeft), sGags.emoji);

    /* Meme Text: big white letters with a black edge, top and bottom */
    if (Pack_Running(CHAOS_MEME_TEXT))
    {
        for (int i = 0; i < 2; ++i)
        {
            line = kMemes[sGags.meme][i];
            Art_Text(dl, 160 - Art_TextWidth(line, 22.f) / 2, i ? 192 : 14, line, 0xffffffff, 22.f, ART_OUTLINE);
        }
    }

    /* Sports Commentator: a TV caption at the bottom */
    if (Pack_Running(CHAOS_COMMENTATOR) && sGags.captionLeft && sGags.caption)
    {
        n = (int)Art_TextWidth(sGags.caption, 13.f);
        Art_Board(dl, ART_STEEL, 160 - n / 2 - 10, 195, 160 + n / 2 + 10, 217, 0x2c58c8f8, 0x0a1848f8, 0xc0d0ffff);
        Art_Gradient(dl, 160 - n / 2 - 7, 213, 160 + n / 2 + 7, 215, 0xffe070ff, 0xd08010ff);
        Art_Panel(dl, 160 - n / 2 - 12, 182, 160 - n / 2 + 30, 196, 0xff4840ff, 0x980c10ff, 0xffffffff);
        Art_Lamp(dl, 160 - n / 2 - 5, 189, 2.6f, 0xffffffff, (gChaosState.ticks >> 3) & 1);
        Art_Mark(dl, 160 - n / 2 + 13, 189, "LIVE", 0xffffffff, 12.f, 0);
        Art_Text(dl, 160 - n / 2, 199, sGags.caption, 0xffffffff, 13.f, ART_SHADOW);
    }

    /* Fake Chat, down the left: the names in their colors */
    if (Pack_Running(CHAOS_FAKE_CHAT))
    {
        Art_Panel(dl, 4, CHAT_Y, 190, CHAT_Y + 18 + CHAT_LINES * 13, 0x18142ad0, 0x0a0814d8, 0x9060ff90);
        Art_Text(dl, 10, CHAT_Y + 4, "STREAM CHAT", 0xb090ffff, 11.f, 0);
        Art_Gradient(dl, 6, CHAT_Y + 14, 188, CHAT_Y + 16, 0x9060ff80, 0x9060ff00);
        Art_Lamp(dl, 181, CHAT_Y + 8, 3, 0xff3030ff, (gChaosState.ticks >> 3) & 1);
        for (int i = 0; i < CHAT_LINES; ++i)
        {
            GagChat* c = &sGags.chat[i];
            if (!c->name)
                continue;
            Art_Text(dl, 9, CHAT_Y + 16 + i * 13, c->name, c->color, 11.f, ART_SHADOW);
            Art_Text(dl, 12 + Art_TextWidth(c->name, 11.f), CHAT_Y + 16 + i * 13, c->text, 0xe8e8f0ff, 11.f, ART_SHADOW);
        }
    }

    /* Pop-Up Ads */
    if (Pack_Running(CHAOS_POPUP_ADS))
    {
        static const u8 kAdBadge[4] = { ART_RUPEE, ART_HEART, ART_STAR, ART_SKULL };
        static const u32 kAdColor[4] = { 0x50f070ff, 0xff5060ff, 0xffe050ff, 0xf0f0e0ff };

        for (int i = 0; i < MAX_ADS; ++i)
        {
            GagAd* ad = &sGags.ads[i];
            if (!ad->left)
                continue;
            Gags_Window(dl, ad->x, ad->y, ad->x + 150, ad->y + 56, 0xe03838ff, "AD");
            Art_Glow(dl, ad->x + 17, ad->y + 37, 17, 0xffc020a0);
            Art_Badge(dl, kAdBadge[ad->ad & 3], ad->x + 17, ad->y + 37, 13 + ((gChaosState.ticks >> 3) & 1), kAdColor[ad->ad & 3]);
            Art_Text(dl, ad->x + 31, ad->y + 20, kAds[ad->ad][0], 0x202838ff, 11.f, ART_DARK_INK);
            Art_Text(dl, ad->x + 31, ad->y + 34, kAds[ad->ad][1], ((gChaosState.ticks >> 2) & 1) ? 0xe02020ff : 0xff7020ff, 11.f, ART_DARK_INK);
        }
    }

    /* Rate This Room: five stars */
    if (Pack_Running(CHAOS_RATE_ROOM) && sGags.rateLeft)
    {
        Art_Board(dl, ART_WEAVE, 88, 148, 232, 202, 0x343c80f4, 0x141838f4, 0xffd060ff);
        Art_Text(dl, 160 - Art_TextWidth("How was your stay?", 13.f) / 2, 152, "How was your stay?", 0xffffffff, 13.f, ART_SHADOW);
        for (int i = 0; i < 5; ++i)
        {
            sx = 120 + i * 20;
            sy = 182;
            if (i < sGags.rateStars)
            {
                Art_Glow(dl, sx, sy, 15, 0xffd04070);
                Art_Badge(dl, ART_STAR, sx, sy, 11, 0xffd840ff);
            }
            else
                Art_Badge(dl, ART_STAR, sx, sy, 9, 0x50506cff);
        }
    }

    /* Achievement Unlocked: toasts at the bottom */
    if (Pack_Running(CHAOS_ACHIEVEMENTS))
    {
        ty = 184;
        for (int i = 0; i < MAX_TOASTS; ++i)
        {
            GagToast* t = &sGags.toasts[i];
            if (!t->left || t->left > 2 * FPS)
                continue;
            /* Slides up in, slides down out */
            n = (t->left > 2 * FPS - 4) ? (t->left - (2 * FPS - 4)) * 8 : (t->left < 4) ? (4 - t->left) * 8 : 0;
            Art_Board(dl, ART_STEEL, 64, ty + n, 256, ty + 30 + n, 0x3c404cf8, 0x121418f8, 0x50e060ff);
            Art_Glow(dl, 80, ty + 15 + n, 20, 0x50ff6070);
            Art_Badge(dl, ART_COIN, 80, ty + 15 + n, 13, 0xffcc40ff);
            Art_Badge(dl, ART_CROWN, 80, ty + 14.5f + n, 7.5f, 0xffe060ff);
            Art_Text(dl, 96, ty + 3 + n, "Achievement Unlocked", 0xa0ffa0ff, 11.f, ART_SHADOW);
            Art_Text(dl, 96, ty + 15 + n, t->name, 0xffffffff, 12.f, ART_SHADOW);
            ty -= 34;
        }
    }

    /* Mini-games */
    Gags_DrawGame(play, dl);

    /* Fake screens over everything */
    if (Pack_Running(CHAOS_BUFFERING))
    {
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00000060);
        Art_Vignette(dl, 0.4f, 0x000000a0);
        for (int i = 0; i < 8; ++i)
        {
            a = (s16)(i * 0x2000);
            n = ((gChaosState.ticks / 2) - i) & 7;
            Art_Badge(dl, ART_BALL, 160 + Math_SinS(a) * 20.f, 120 - Math_CosS(a) * 20.f, 4.6f - n * 0.35f, 0xffffff00 | (0xff - n * 28));
        }
    }
    if (Pack_Running(CHAOS_LOADING_SCREEN))
    {
        Pack_FullScreen(NULL);
        /* A far place in the fog */
        Art_Gradient(dl, 0, 0, SCREEN_W, 140, 0x04060cff, 0x1c2c48ff);
        Art_Gradient(dl, 0, 140, SCREEN_W, SCREEN_H, 0x1c2c48ff, 0x020204ff);
        Art_Glow(dl, 160, 84, 90, 0x80a8e040);
        Art_Badge(dl, ART_STAR, 160, 84, 30.f + Math_SinS((s16)(gChaosState.ticks * 0x400)), 0xffd040ff);
        Art_Text(dl, 20, 190, "Loading...", 0xffffffff, 24.f, ART_TITLE);
        Art_Board(dl, ART_STEEL, 16, 150, 304, 182, 0x303850f8, 0x101018f8, 0x6078a8ff);
        Art_Text(dl, 24, 153.5f, "TIP", 0xffd040ff, 11.f, 0);
        Art_Text(dl, 24, 164, kTips[sGags.tip % ARRAY_COUNT(kTips)], 0xd0d0e0ff, 12.f, 0);
        /* Three dots bouncing in turn */
        for (int i = 0; i < 3; ++i)
        {
            a = (s16)(gChaosState.ticks * 0x1400 - i * 0x2000);
            Art_Badge(dl, ART_BALL, 264 + i * 14, 206 - (Math_SinS(a) > 0 ? Math_SinS(a) * 8.f : 0.f), 4.6f, 0xffc830ff);
        }
        slot = Pack_Slot(CHAOS_LOADING_SCREEN);
        if (slot && slot->total)
            Art_Bar(dl, 20, 222, 300, 228, (f32)(slot->total - slot->left) / slot->total, 0x40c0ffff);
    }
}

/*
 * The hooks
 */
static int FunGags_CanPick(PlayState* play, int effect)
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

static void FunGags_Start(PlayState* play, int effect)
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
            sGags.chat[i].name = NULL;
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

static void FunGags_End(PlayState* play, int effect)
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

static void FunGags_NewScene(void)
{
    sGags.garbled = 0;
    sGags.slowPos = 0;
    sGags.rateLeft = 0;
    sGags.emojiLeft = 0;
}

const ChaosPart kFunGags = {
    .canPick  = FunGags_CanPick,
    .start    = FunGags_Start,
    .end      = FunGags_End,
    .update   = FunGags_Update,
    .newScene = FunGags_NewScene,
    .drawHud  = FunGags_DrawHud,
};
