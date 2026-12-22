/*
 * Fork: Chaos Mode's "Show" packs (see show_local.h): the picture and
 * the camera. Photo Filters, Streamer Mode, Helpful Assistant, Helmet Cam,
 * Film Noir and Jumpscare.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Show/show_local.h"

#define FILTER_TIME     (4 * FPS)
#define CHAT_LINES      7
#define CHAT_CHARS      24
#define DONATE_TIME     (3 * FPS)
#define MOOD_TIME       (3 * FPS / 2)
#define NOIR_TIME       (6 * FPS)
#define SCARE_TIME      (FPS / 2)

typedef struct
{
    const char* name;
    u8          mono[4];        /* The black and white filter's color, see-through with alpha 0 */
    u32         tint;           /* Over the whole picture */
    u8          vignette;       /* How dark the corners get */
}
ScreenFilter;

static const ScreenFilter kFilters[] = {
    { "Valencia",   { 255, 200, 150, 70 },  0xffd0a020, 0x30 },
    { "Clarendon",  { 120, 200, 255, 60 },  0x60a0ff18, 0x40 },
    { "Juno",       { 255, 230, 120, 80 },  0xfff08020, 0x20 },
    { "Inkwell",    { 255, 255, 255, 255 }, 0x00000000, 0x50 },
    { "Nashville",  { 255, 170, 200, 90 },  0xffa0c028, 0x30 },
    { "X-Pro II",   { 255, 160, 60, 120 },  0x40200020, 0x90 },
    { "Lo-Fi",      { 255, 90, 90, 90 },    0x00000020, 0x70 },
    { "Gingham",    { 210, 210, 230, 140 }, 0xffffff30, 0x10 },
    { "Lark",       { 220, 255, 220, 70 },  0xe0ffe018, 0x20 },
    { "Moon",       { 200, 200, 255, 230 }, 0x20204020, 0x60 },
};

static const char* const kChatNames[] = {
    "Ganon99", "NaviFan", "Tingle", "DekuNut", "Epona", "MidoH8r", "CuccoKng", "Saria4E", "ZoraBoi", "Goron",
};

static const char* const kChatIdle[] = {
    "first", "hi chat", "go left", "go right", "Kappa", "monkaS", "copium", "chill", "?????",
    "use hookshot", "is this rando", "no way", "sheesh", "he's lost", "5Head", "lurking",
};

static const char* const kChatHurt[] = {
    "LUL", "F", "skill issue", "he's so bad", "L", "unlucky", "throw", "OMEGALUL", "rip",
};

static const char* const kChatKill[] = {
    "POG", "W", "LETS GOOO", "clip it", "GG", "EZ", "cracked", "nice",
};

static const char* const kDonors[] = {
    "Ganon", "Tingle", "Mido", "Ruto", "Skull Kid", "Ingo", "Beedle", "The Moon",
};

static const char* const kDonations[] = {
    "get good", "do a flip", "hi mom", "go left", "say my name", "rip", "nice hat", "touch grass",
};

static const char* const kClipGeneric[] = {
    "It looks like you're trying\nto save the world. Would you\nlike to see a tutorial?",
    "It looks like you're walking.\nTip: tilt the stick to walk.\nYou're welcome!",
    "It looks like you're lost.\nHave you tried going\nsomewhere else?",
    "It looks like you're holding\na sword. Swords are sharp.\nPlease be careful.",
    "It looks like you're reading\nthis. Press A to stop\nreading this.",
    "It looks like you're wearing\na hat. Would you like to\nformat it as a table?",
};

static const char* const kNoir[] = {
    "The rain fell like bad news.",
    "She walked in. Trouble followed.",
    "This town had more pots than answers.",
    "Every rupee here has a story.",
    "I needed a drink. Milk. Neat.",
    "A face only a Deku Scrub could love.",
    "I had a sword, a hat, and no leads.",
    "Here, even the Cuccos had secrets.",
    "The night was dark. My tunic was green.",
    "Somebody was lying. Probably the owl.",
};

static struct
{
    /* Photo Filters */
    u8          filter;
    u8          filterLeft;
    /* Streamer Mode */
    u16         viewers;
    u16         followers;
    char        chat[CHAT_LINES][CHAT_CHARS];
    u8          chatName[CHAT_LINES];
    u8          chatWait;
    u8          mood;
    u8          moodLeft;
    u8          donor;
    u8          donation;
    u8          donateAmount;
    u8          donateLeft;
    u16         donateWait;
    u16         streamTicks;
    /* Helpful Assistant */
    u8          clipShown;
    u8          clipWait;
    const char* clipText;
    u8          clipAge;
    /* Helmet Cam */
    u16         bob;
    /* Film Noir */
    u8          noirLine;
    u8          noirLeft;
    u16         noirTicks;
    /* Jumpscare */
    u16         scareWait;
    u8          scareLeft;
}
sScreen;

static Input* Screen_Input(PlayState* play)
{
    return &play->state.input[0];
}

/* Darker toward the edges of the screen */
static void Screen_Vignette(Gfx** dl, u8 alpha)
{
    Art_Vignette(dl, 0.35f, alpha);
}

/*
 * Photo Filters
 */
static void Screen_Filters(PlayState* play, Player* link)
{
    if (sScreen.filterLeft)
        sScreen.filterLeft--;
    if (sScreen.filterLeft)
        return;
    sScreen.filter = (sScreen.filter + 1) % ARRAY_COUNT(kFilters);
    sScreen.filterLeft = FILTER_TIME;
    PlaySound(SFX_CURSOR);
}

static void Screen_FiltersPreDraw(PlayState* play)
{
    const ScreenFilter* f;

    f = &kFilters[sScreen.filter];
    Show_Mono(f->mono[0], f->mono[1], f->mono[2], f->mono[3]);
}

static void Screen_DrawFilters(PlayState* play, Gfx** dl)
{
    const ScreenFilter* f;
    int t;
    f32 w;
    u32 a;

    f = &kFilters[sScreen.filter];
    if (f->tint & 0xff)
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, f->tint);
    Screen_Vignette(dl, f->vignette);
    /* Its name, on a chip like a photo app's */
    t = FILTER_TIME - sScreen.filterLeft;
    a = (t < 30) ? 0xff : (t < 40 ? 0xff - (t - 30) * 25 : 0);
    if (!a)
        return;
    w = Art_TextWidth(f->name, 13.f) + 20.f;
    Art_Panel(dl, (SCREEN_W - w) * 0.5f, 185, (SCREEN_W + w) * 0.5f, 205, 0xffffff00 | (a * 15 / 16), 0xe8e8f000 | (a * 15 / 16), 0);
    Art_Text(dl, (SCREEN_W - w) * 0.5f + 10.f, 188, f->name, 0x20202800 | a, 13.f, 0);
}

/*
 * Streamer Mode
 */
static void Screen_Chat(u8 kind)
{
    const char* text;
    u8 name;

    for (int i = 0; i < CHAT_LINES - 1; ++i)
    {
        Show_Copy(sScreen.chat[i], sScreen.chat[i + 1]);
        sScreen.chatName[i] = sScreen.chatName[i + 1];
    }
    if (kind == 1)
        text = kChatHurt[Pack_Rand(ARRAY_COUNT(kChatHurt))];
    else if (kind == 2)
        text = kChatKill[Pack_Rand(ARRAY_COUNT(kChatKill))];
    else
        text = kChatIdle[Pack_Rand(ARRAY_COUNT(kChatIdle))];
    name = Pack_Rand(ARRAY_COUNT(kChatNames));
    sScreen.chatName[CHAT_LINES - 1] = name;
    Show_Copy(sScreen.chat[CHAT_LINES - 1], text);
}

static void Screen_Mood(u8 mood)
{
    sScreen.mood = mood;
    sScreen.moodLeft = MOOD_TIME;
}

static void Screen_StreamStart(void)
{
    sScreen.viewers = 1000 + Pack_Rand(4000);
    sScreen.followers = 10000 + Pack_Rand(40000);
    for (int i = 0; i < CHAT_LINES; ++i)
    {
        sScreen.chat[i][0] = 0;
        sScreen.chatName[i] = 0;
    }
    sScreen.chatWait = FPS;
    sScreen.moodLeft = 0;
    sScreen.donateLeft = 0;
    sScreen.donateWait = 6 * FPS;
    sScreen.streamTicks = 0;
}

static void Screen_Stream(PlayState* play, Player* link)
{
    int n;

    sScreen.streamTicks++;
    if (sScreen.moodLeft)
        sScreen.moodLeft--;
    if (sScreen.donateLeft)
        sScreen.donateLeft--;
    if (gChaosState.ctrl && gPackEv.hit)
    {
        Screen_Mood(FACE_HURT);
        Screen_Chat(1);
        Screen_Chat(1);
        n = Pack_Rand(150);
        sScreen.viewers = (sScreen.viewers > n + 100) ? sScreen.viewers - n : 100;
    }
    if (gChaosState.ctrl && gPackEv.kills)
    {
        Screen_Mood(FACE_GRIN);
        Screen_Chat(2);
        Screen_Chat(2);
        sScreen.viewers += 50 + Pack_Rand(300);
        sScreen.followers += 1 + Pack_Rand(20);
    }
    if (sScreen.chatWait)
        sScreen.chatWait--;
    else
    {
        Screen_Chat(0);
        sScreen.chatWait = FPS / 2 + Pack_Rand(FPS * 3 / 2);
        if (sScreen.viewers < 60000)
            sScreen.viewers += Pack_Rand(40) - 15;
        if (Pack_Rand(3) == 0)
            sScreen.followers++;
    }
    if (sScreen.donateWait)
        sScreen.donateWait--;
    else
    {
        sScreen.donor = Pack_Rand(ARRAY_COUNT(kDonors));
        sScreen.donation = Pack_Rand(ARRAY_COUNT(kDonations));
        sScreen.donateAmount = 1 + Pack_Rand(100);
        sScreen.donateLeft = DONATE_TIME;
        sScreen.donateWait = 8 * FPS + Pack_Rand(4 * FPS);
        PlaySound(NA_SE_SY_GET_RUPY);
    }
}

static void Screen_DrawStream(PlayState* play, Gfx** dl)
{
    char buf[48];
    int mood;
    int y;
    f32 x;
    f32 w;

    /* LIVE, pulsing, and the viewers, over the chat */
    Art_Panel(dl, 4, 94, 40, 109, 0xf03030ff, 0xb81818ff, 0);
    if ((sScreen.streamTicks >> 4) & 1)
        Art_Glow(dl, 22, 101, 22, 0xff202050);
    Art_Text(dl, 22 - Art_TextWidth("LIVE", 11.f) * 0.5f, 96, "LIVE", 0xffffffff, 11.f, ART_TITLE);
    Show_Number(buf, sScreen.viewers);
    Show_Cat(buf, " watching");
    w = Art_TextWidth(buf, 11.f);
    Art_Panel(dl, 43, 94, 58 + w, 109, 0x202028c0, 0x000000c0, 0);
    Art_Circle(dl, 49, 101.5f, 2.5f, 0xff4040ff);
    Art_Text(dl, 55, 96, buf, 0xffffffff, 11.f, ART_SHADOW);
    /* Chat, each name in its color */
    Art_Panel(dl, 4, 112, 180, 118 + CHAT_LINES * 12, 0x1c1430d0, 0x0a0614d8, 0x9050ff90);
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 5, 0, 178, SCREEN_H);
    for (int i = 0; i < CHAT_LINES; ++i)
    {
        if (!sScreen.chat[i][0])
            continue;
        y = 115 + i * 12;
        Art_Text(dl, 9, y, kChatNames[sScreen.chatName[i]], Art_Shade(kPackColors[sScreen.chatName[i] & 7], 0.25f), 11.f, ART_SHADOW);
        x = 9 + Art_TextWidth(kChatNames[sScreen.chatName[i]], 11.f);
        Show_Copy(buf, ": ");
        Show_Cat(buf, sScreen.chat[i]);
        Art_Text(dl, x, y, buf, 0xf0f0f8ff, 11.f, ART_SHADOW);
    }
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* The facecam, its name plate, and the followers under it */
    mood = sScreen.moodLeft ? sScreen.mood : (gSave.info.playerData.health <= 0x10 ? FACE_SHOCK : FACE_CALM);
    Art_Panel(dl, 198, 76, 266, 152, 0x485870ff, 0x202838ff, 0x9050ffff);
    Art_Glow(dl, 232, 104, 30, 0xffe0c040);
    Show_Face(dl, 232, 110, 34, mood);
    Art_Gradient(dl, 199, 140, 265, 151, 0xa060ffff, 0x6030c0ff);
    Art_Text(dl, 232 - Art_TextWidth("LinkTV", 11.f) * 0.5f, 140, "LinkTV", 0xffffffff, 11.f, ART_TITLE);
    Show_Number(buf, sScreen.followers);
    Show_Cat(buf, " followers");
    w = Art_TextWidth(buf, 11.f);
    Art_Panel(dl, 260 - w, 154, 266, 168, 0x202028c0, 0x000000c0, 0);
    Art_Text(dl, 263 - w, 155, buf, 0xc8a8ffff, 11.f, ART_SHADOW);
    /* A donation: it pops in with a glowing rupee */
    if (sScreen.donateLeft)
    {
        Art_Glow(dl, 160, 180, 110, 0xffd04030);
        Art_Panel(dl, 56, 162, 264, 198, 0x44207af0, 0x1c0a3cf0, 0xffd040ff);
        Art_Glow(dl, 72, 180, 14, 0x40ff60a0);
        Art_Badge(dl, ART_RUPEE, 72, 180, 9, 0x40e060ff);
        Show_Copy(buf, kDonors[sScreen.donor]);
        Show_Cat(buf, " donated ");
        Show_Number(buf + strlen(buf), sScreen.donateAmount);
        Show_Cat(buf, sScreen.donateAmount == 1 ? " rupee:" : " rupees:");
        Art_Text(dl, 168 - Art_TextWidth(buf, 12.f) * 0.5f, 166, buf, 0xffd040ff, 12.f, ART_SHADOW);
        Show_Copy(buf, "\"");
        Show_Cat(buf, kDonations[sScreen.donation]);
        Show_Cat(buf, "\"");
        Art_Text(dl, 168 - Art_TextWidth(buf, 12.f) * 0.5f, 181, buf, 0xffffffff, 12.f, ART_SHADOW);
    }
}

/*
 * Helpful Assistant
 */
static const char* Screen_ClipText(PlayState* play, Player* link)
{
    if (Show_NearestEnemy(play, &link->actor.world.pos, 400.f))
        return "It looks like you're trying\nto fight an enemy. Would\nyou like help with that?";
    if (gSave.info.playerData.health <= 0x20)
        return "It looks like you're about\nto die. Have you tried\nnot dying?";
    if (gSave.info.playerData.rupees == 0)
        return "It looks like you're broke.\nWould you like me to open\na budget spreadsheet?";
    if (link->stateFlags1 & P1_CARRYING)
        return "It looks like you're holding\nsomething. Would you like\nto drop it? Or not. Ok.";
    return kClipGeneric[Pack_Rand(ARRAY_COUNT(kClipGeneric))];
}

static void Screen_Clip(PlayState* play, Player* link)
{
    Input* input;

    input = Screen_Input(play);
    if (!sScreen.clipShown)
    {
        if (sScreen.clipWait)
            sScreen.clipWait--;
        if (sScreen.clipWait || !gChaosState.ctrl)
            return;
        sScreen.clipShown = 1;
        sScreen.clipAge = 0;
        sScreen.clipText = Screen_ClipText(play, link);
        PlaySound(SFX_POP);
        return;
    }
    if (sScreen.clipAge < 255)
        sScreen.clipAge++;
    /* A closes it, and does nothing else that frame */
    if (gChaosState.ctrl && sScreen.clipAge > 4 && (input->press.button & A_BUTTON))
    {
        Show_Release(input, A_BUTTON);
        sScreen.clipShown = 0;
        sScreen.clipWait = 2 * FPS + Pack_Rand(2 * FPS);
        PlaySound(SFX_CANCEL);
    }
}

/* The paperclip's wire, t thick: straight runs, and half rings for its bends
 * (the scissor keeps the half that shows) */
static void Screen_Wire(Gfx** dl, f32 t, u32 rgba)
{
    static const s16 kRuns[4][3] = { { 84, 136, 162 }, { 76, 136, 172 }, { 88, 128, 172 }, { 72, 128, 184 } };
    static const s16 kBends[3][4] = { { 80, 136, 4, 0 }, { 82, 172, 6, 1 }, { 80, 128, 8, 0 } };

    for (int i = 0; i < 4; ++i)
        Art_Fill(dl, kRuns[i][0] - t * 0.5f, kRuns[i][1], kRuns[i][0] + t * 0.5f, kRuns[i][2], rgba);
    Art_Circle(dl, 84, 162, t * 0.5f, rgba);
    Art_Circle(dl, 72, 184, t * 0.5f, rgba);
    for (int i = 0; i < 3; ++i)
    {
        gDPPipeSync((*dl)++);
        gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, kBends[i][3] ? kBends[i][1] : 0, SCREEN_W, kBends[i][3] ? SCREEN_H : kBends[i][1]);
        Art_Ring(dl, kBends[i][0], kBends[i][1], kBends[i][2] + t * 0.5f, t, rgba);
    }
    gDPPipeSync((*dl)++);
    gDPSetScissor((*dl)++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
}

static void Screen_DrawClip(PlayState* play, Gfx** dl)
{
    char line[32];
    const char* s;
    int row;
    int n;
    int blink;

    if (!sScreen.clipShown)
        return;
    /* The paperclip: its wire with a dark edge and a shine */
    Screen_Wire(dl, 5.f, 0x383848ff);
    Screen_Wire(dl, 3.f, 0xb4b8c8ff);
    Screen_Wire(dl, 1.f, 0xf4f6ffff);
    /* His eyes and brows */
    blink = (sScreen.clipAge % 60) < 4;
    for (int i = 0; i < 2; ++i)
    {
        int ex = i ? 86 : 74;

        Art_Oval(dl, ex, 140, 5.5f, blink ? 1.5f : 6.5f, 0x303030ff);
        Art_Oval(dl, ex, 140, 4.5f, blink ? 1.f : 5.5f, 0xffffffff);
        if (!blink)
        {
            Art_Circle(dl, ex + 1, 141, 2.2f, 0x101010ff);
            Art_Circle(dl, ex + 0.5f, 140, 0.8f, 0xffffffff);
        }
        Show_Line(dl, ex - 5, i ? 130 : 132, ex + 4, i ? 132 : 130, 2, 0x303030ff);
    }
    /* The bubble, its tail pointing at him */
    Art_Panel(dl, 98, 110, 316, 202, 0xfffff0f8, 0xfff2c4f8, 0x303030ff);
    for (int i = 0; i < 6; ++i)
    {
        Art_Fill(dl, 92 + i, 149 + i / 2, 100, 160 - i / 2, 0x303030ff);
        Art_Fill(dl, 93 + i, 150 + i / 2, 100, 159 - i / 2, 0xfff8dcf8);
    }
    s = sScreen.clipText;
    row = 0;
    n = 0;
    while (row < 3)
    {
        if (*s == '\n' || *s == 0 || n >= (int)sizeof(line) - 1)
        {
            line[n] = 0;
            Art_Text(dl, 106, 117 + row * 14, line, 0x202020ff, 13.f, 0);
            row++;
            n = 0;
            if (*s == 0)
                break;
            s++;
            continue;
        }
        line[n++] = *s++;
    }
    Art_Panel(dl, 106, 168, 164, 188, 0xfafafaff, 0xc8c8ccff, 0x404040ff);
    Art_Text(dl, 135 - Art_TextWidth(ART_A " OK", 13.f) * 0.5f, 171, ART_A " OK", 0x202020ff, 13.f, 0);
    Art_Panel(dl, 174, 173, 184, 183, 0xffffffff, 0xe0e0e0ff, 0x606060ff);
    Art_Text(dl, 189, 172, "Don't show again", 0x606060ff, 11.f, 0);
}

/*
 * Helmet Cam: the camera on Link's head, bobbing with each step
 */
static int Screen_HelmetOk(Player* link)
{
    return link && gChaosState.ctrl && !(link->stateFlags1 & P1_FIRST_PERSON);
}

static void Screen_Helmet(PlayState* play, Player* link)
{
    f32 speed;

    speed = LINK_SPEED(link);
    if (speed < 0.f)
        speed = -speed;
    sScreen.bob += (u16)(speed * 0x180);
}

static void Screen_HelmetPreDraw(PlayState* play)
{
    Player* link;
    View* view;
    Vec3f head;
    s16 yaw;
    f32 bob;
    f32 sway;

    link = GET_PLAYER(play);
    if (!Screen_HelmetOk(link))
        return;
    yaw = link->actor.shape.rot.y;
    head = link->bodyPartsPos[BP_HEAD];
    bob = Math_SinS((s16)(sScreen.bob * 2)) * 2.5f;
    sway = Math_SinS((s16)sScreen.bob) * 2.f;
    view = Show_View(play);
    view->eye.x = head.x + 10.f * Math_SinS(yaw) + sway * Math_CosS(yaw);
    view->eye.y = head.y + 4.f + bob;
    view->eye.z = head.z + 10.f * Math_CosS(yaw) - sway * Math_SinS(yaw);
    view->at.x = view->eye.x + 200.f * Math_SinS(yaw);
    view->at.y = view->eye.y - 20.f;
    view->at.z = view->eye.z + 200.f * Math_CosS(yaw);
    view->up.x = Math_CosS(yaw) * sway * 0.01f;
    view->up.y = 1.f;
    view->up.z = -Math_SinS(yaw) * sway * 0.01f;
    view->fovy = 75.f;
}

static void Screen_DrawHelmet(PlayState* play, Gfx** dl)
{
    if (!Screen_HelmetOk(GET_PLAYER(play)))
        return;
    Screen_Vignette(dl, 0x70);
    if ((gChaosState.ticks / 12) & 1)
    {
        Art_Glow(dl, 18, 231, 9, 0xff202080);
        Art_Circle(dl, 18, 231, 4, 0xff3030ff);
    }
    Art_Text(dl, 27, 225, "REC  HELMET CAM", 0xffffffff, 12.f, ART_SHADOW);
}

/*
 * Film Noir
 */
static void Screen_Noir(PlayState* play, Player* link)
{
    sScreen.noirTicks++;
    if (sScreen.noirLeft)
        sScreen.noirLeft--;
    if (sScreen.noirLeft)
        return;
    sScreen.noirLine = (sScreen.noirLine + 1 + Pack_Rand(3)) % ARRAY_COUNT(kNoir);
    sScreen.noirLeft = NOIR_TIME;
}

static void Screen_NoirPreDraw(PlayState* play)
{
    Show_Mono(230, 230, 230, 255);
}

static void Screen_DrawNoir(PlayState* play, Gfx** dl)
{
    char buf[48];
    const char* line;
    int shift;
    int x;
    int y;
    int n;
    int i;

    /* Light through window blinds, drifting slowly */
    shift = (sScreen.noirTicks / 4) % 40;
    for (y = -40 + shift; y < SCREEN_H; y += 40)
    {
        Art_Gradient(dl, 0, y, SCREEN_W, y + 6, 0x00000000, 0x00000068);
        Art_Fill(dl, 0, y + 6, SCREEN_W, y + 12, 0x00000068);
        Art_Gradient(dl, 0, y + 12, SCREEN_W, y + 18, 0x00000068, 0x00000000);
    }
    Screen_Vignette(dl, 0xa0);
    /* Film grain */
    for (i = 0; i < 24; ++i)
    {
        x = Pack_Rand(SCREEN_W);
        y = Pack_Rand(SCREEN_H);
        Art_Fill(dl, x, y, x + 1 + Pack_Rand(2), y + 1, Pack_Rand(2) ? 0xffffff50 : 0x00000060);
    }
    /* The narration, typed out */
    line = kNoir[sScreen.noirLine];
    n = (NOIR_TIME - sScreen.noirLeft);
    for (i = 0; line[i] && i < n && i < (int)sizeof(buf) - 1; ++i)
        buf[i] = line[i];
    buf[i] = 0;
    Art_Gradient(dl, 0, 188, SCREEN_W, 196, 0x00000000, 0x000000d0);
    Art_Fill(dl, 0, 196, SCREEN_W, 214, 0x000000d0);
    Art_Gradient(dl, 0, 214, SCREEN_W, 222, 0x000000d0, 0x00000000);
    Art_Text(dl, (SCREEN_W - Art_TextWidth(buf, 13.f)) * 0.5f, 198, buf, 0xf0f0f0ff, 13.f, ART_SHADOW);
}

/*
 * Jumpscare
 */
static void Screen_Scare(PlayState* play, Player* link)
{
    if (sScreen.scareLeft)
    {
        sScreen.scareLeft--;
        return;
    }
    if (sScreen.scareWait)
    {
        sScreen.scareWait--;
        return;
    }
    if (!gChaosState.ctrl)
        return;
    sScreen.scareLeft = SCARE_TIME;
    sScreen.scareWait = 8 * FPS + Pack_Rand(12 * FPS);
    PlaySound(NA_SE_EN_REDEAD_CRY);
    Show_Quake(play, 8, SCARE_TIME);
}

/* A tooth: a white point, narrowing toward its tip (down from the top jaw: dir 1) */
static void Screen_Tooth(Gfx** dl, int x, int y, int w, int h, int dir)
{
    /* Three overlapping ovals, narrower toward the tip, a dirty yellow */
    for (int i = 0; i < 3; ++i)
        Art_Oval(dl, x, y + dir * h * (0.2f + i * 0.3f), w * (3 - i) / 6.f + 0.5f, h * 0.24f, i ? 0xe8e0c8ff : 0xc8bc98ff);
}

#define SC(v)   ((v) * s / 100)

static void Screen_DrawScare(PlayState* play, Gfx** dl)
{
    int cx;
    int cy;
    int s;
    int t;
    int shake;
    int y;
    u32 eye;

    if (!sScreen.scareLeft)
        return;
    Pack_FullScreen(NULL);
    t = SCARE_TIME - sScreen.scareLeft;
    /* A white flash, then it lunges at the screen, shaking, until it is
     * bigger than the screen */
    if (t == 0)
    {
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xffffffff);
        return;
    }
    s = (t < 6) ? 55 + t * 14 : 125 + (t - 6) * 3;
    shake = 4 + t;
    cx = SCREEN_W / 2 + Pack_Rand(shake * 2 + 1) - shake;
    cy = SCREEN_H / 2 + 10 + Pack_Rand(shake * 2 + 1) - shake;
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, (t & 1) ? 0x200000ff : 0x050000ff);
    Art_Glow(dl, cx, cy, 160, 0x60201060);

    /* A ReDead's face: dead gray-green skin over a skull, sunken cheeks, a
     * brow of deep wrinkles */
    Show_Ellipse(dl, cx, cy, SC(118), SC(138), 0x6e6c58ff);
    Show_Ellipse(dl, cx, cy - SC(48), SC(104), SC(70), 0x807c66ff);
    Show_Ellipse(dl, cx - SC(74), cy + SC(30), SC(26), SC(48), 0x3c382cff);
    Show_Ellipse(dl, cx + SC(74), cy + SC(30), SC(26), SC(48), 0x3c382cff);
    for (int i = 0; i < 3; ++i)
        Show_Line(dl, cx - SC(70 - i * 6), cy - SC(96 - i * 12), cx + SC(70 - i * 6), cy - SC(92 - i * 12), 2, 0x3a3428ff);

    /* Huge hollow eyes, a red point glowing deep in each, and bloody tears */
    Show_Ellipse(dl, cx - SC(46), cy - SC(26), SC(36), SC(32), 0x000000ff);
    Show_Ellipse(dl, cx + SC(46), cy - SC(26), SC(36), SC(32), 0x000000ff);
    eye = (t & 2) ? 0xff2010ff : 0xff8040ff;
    for (int i = -1; i <= 1; i += 2)
    {
        Art_Glow(dl, cx + i * SC(46), cy - SC(22), 6 + SC(14), (eye & 0xffffff00) | 0xa0);
        Art_Circle(dl, cx + i * SC(46), cy - SC(22), 2 + SC(5), eye);
        Art_Circle(dl, cx + i * SC(46) - 1, cy - SC(23), 1 + SC(2), 0xffe0c0ff);
    }
    Show_Line(dl, cx - SC(56), cy + SC(4), cx - SC(60), cy + SC(70), 3, 0x8a0808ff);
    Show_Line(dl, cx - SC(38), cy + SC(4), cx - SC(36), cy + SC(46), 2, 0x8a0808ff);
    Show_Line(dl, cx + SC(52), cy + SC(4), cx + SC(56), cy + SC(80), 3, 0x8a0808ff);

    /* No nose, two slits */
    Show_Line(dl, cx - SC(10), cy + SC(6), cx - SC(4), cy + SC(28), 3, 0x14100cff);
    Show_Line(dl, cx + SC(10), cy + SC(6), cx + SC(4), cy + SC(28), 3, 0x14100cff);

    /* A mouth gaping wider every frame, full of crooked teeth */
    Show_Ellipse(dl, cx, cy + SC(80), SC(56), SC(30 + t * 3), 0x000000ff);
    Show_Ellipse(dl, cx, cy + SC(84), SC(40), SC(18 + t * 2), 0x3a0404ff);
    y = cy + SC(80) - SC(30 + t * 3);
    for (int i = -3; i <= 3; ++i)
        Screen_Tooth(dl, cx + SC(i * 15), y + SC(2 + (i & 1) * 3), SC(12), SC(18 + (i & 1) * 8), 1);
    y = cy + SC(80) + SC(30 + t * 3);
    for (int i = -2; i <= 2; ++i)
        Screen_Tooth(dl, cx + SC(i * 17 + 8), y - SC(2), SC(11), SC(16 + ((i + 2) & 1) * 6), -1);

    /* The picture tears */
    for (int i = 0; i < 3; ++i)
    {
        int ty = Pack_Rand(SCREEN_H - 8);

        Art_Fill(dl, 0, ty, SCREEN_W, ty + 2 + Pack_Rand(5), (i & 1) ? 0x60000080 : 0xffffff30);
    }
}

#undef SC

/*
 * The hooks
 */
static void Screen_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_PHOTO_FILTERS:
        sScreen.filter = Pack_Rand(ARRAY_COUNT(kFilters));
        sScreen.filterLeft = FILTER_TIME;
        break;
    case CHAOS_STREAMER_MODE:
        Screen_StreamStart();
        break;
    case CHAOS_HELPFUL_ASSISTANT:
        sScreen.clipShown = 0;
        sScreen.clipWait = FPS;
        break;
    case CHAOS_HELMET_CAM:
        sScreen.bob = 0;
        break;
    case CHAOS_FILM_NOIR:
        sScreen.noirLine = Pack_Rand(ARRAY_COUNT(kNoir));
        sScreen.noirLeft = NOIR_TIME;
        sScreen.noirTicks = 0;
        break;
    case CHAOS_JUMPSCARE:
        sScreen.scareLeft = 0;
        sScreen.scareWait = 3 * FPS + Pack_Rand(8 * FPS);
        break;
    }
}

static void Screen_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_HELPFUL_ASSISTANT:
        sScreen.clipShown = 0;
        break;
    case CHAOS_JUMPSCARE:
        sScreen.scareLeft = 0;
        break;
    }
}

static void Screen_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_PHOTO_FILTERS))
        Screen_Filters(play, link);
    if (Pack_Running(CHAOS_STREAMER_MODE))
        Screen_Stream(play, link);
    if (Pack_Running(CHAOS_HELPFUL_ASSISTANT))
        Screen_Clip(play, link);
    if (Pack_Running(CHAOS_HELMET_CAM))
        Screen_Helmet(play, link);
    if (Pack_Running(CHAOS_FILM_NOIR))
        Screen_Noir(play, link);
    if (Pack_Running(CHAOS_JUMPSCARE))
        Screen_Scare(play, link);
}

static void Screen_NewScene(void)
{
    sScreen.scareLeft = 0;
}

static void Screen_PreDraw(PlayState* play)
{
    if (Pack_Running(CHAOS_PHOTO_FILTERS))
        Screen_FiltersPreDraw(play);
    if (Pack_Running(CHAOS_FILM_NOIR))
        Screen_NoirPreDraw(play);
    if (Pack_Running(CHAOS_HELMET_CAM))
        Screen_HelmetPreDraw(play);
}

static void Screen_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_FILM_NOIR))
        Screen_DrawNoir(play, dl);
    if (Pack_Running(CHAOS_PHOTO_FILTERS))
        Screen_DrawFilters(play, dl);
    if (Pack_Running(CHAOS_HELMET_CAM))
        Screen_DrawHelmet(play, dl);
    if (Pack_Running(CHAOS_STREAMER_MODE))
        Screen_DrawStream(play, dl);
    if (Pack_Running(CHAOS_HELPFUL_ASSISTANT))
        Screen_DrawClip(play, dl);
    if (Pack_Running(CHAOS_JUMPSCARE))
        Screen_DrawScare(play, dl);
}

const ShowPart kShowScreen = {
    NULL,
    Screen_Start,
    Screen_End,
    NULL,
    Screen_Update,
    Screen_NewScene,
    Screen_PreDraw,
    NULL,
    Screen_DrawHud,
    NULL,
};
