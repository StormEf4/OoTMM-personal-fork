/*
 * Fork: Chaos Mode's "Show" packs (see show_local.h): the fake
 * cutscenes. Flashback, Plot Twist, Live Studio Audience, Previously On,
 * Dramatic Death, Dream Sequence, Villain Monologue, Cliffhanger, Behind the
 * Scenes, Opening Credits and Cool Guys Walk Away.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Show/show_local.h"

#define FLASHBACK_TIME  (5 * FPS / 2)
#define TWIST_TIME      (9 * FPS / 2)
#define SIGN_TIME       (2 * FPS)
#define SIGN_COOL       (3 * FPS)
#define WHIFF_TIME      12
#define CUT_TIME        32
#define PREV_CUTS       5
#define DEATH_TIME      (5 * FPS / 2)
#define MONO_GRACE      (2 * FPS)
#define MONO_HOLD       (3 * FPS / 2)
#define MONO_USED       16
#define CLIFF_TIME      (5 * FPS)
#define CLIFF_RING      80.f
#define CLIFF_MAX       8
#define TAKE_STEPS      10      /* Where Link stood, every 3 frames: 1.5 seconds back */
#define CLAP_TIME       (3 * FPS / 2)
#define CREDIT_TIME     (4 * FPS)
#define COOL_TIME       (3 * FPS)
#define SFX_WAKE        0x2880          /* NA_SE_EV_GREAT_FAIRY_VANISH */

enum
{
    SIGN_NONE,
    SIGN_LAUGH,
    SIGN_CLAP,
};

static const char* const kTwists[] = {
    "The Deku Tree was the villain\nall along!",
    "Navi was Ganon in disguise\nthe whole time!",
    "Link was a Cucco all along.\nHe just never checked.",
    "The real Triforce was the\nfriends we made along the way.",
    "Ganon is your father, Link.\nHe's been meaning to call.",
    "This whole game was the\nMoon's dream!",
    "Epona could talk this whole\ntime. She chose not to.",
    "The pots were alive. They\nfelt every single one.",
    "Princess Zelda is three\nGorons in a trench coat!",
    "The owl was you. From the\nfuture. And very tired.",
    "Tingle was the hero of time\nall along!",
    "There is no sword. There was\nnever a sword.",
};

static const char* const kLastWords[] = {
    "Tell my wife... hello...",
    "I regret nothing!",
    "Avenge meeee!",
    "It's so... dark...",
    "Rosebud...",
    "Should've stayed in bed",
    "Not like this...",
    "Delete my history...",
    "Two days to retirement!",
    "Remember me...",
    "Worth it.",
    "Ow.",
    "Mom, come get me...",
    "I'll be back... next room",
};

static const char* const kSpeeches[] = {
    "So, hero... you finally came.\nI have waited for this moment\nsince the day I was spawned.",
    "You think you can defeat ME?\nI have trained for years. Well,\nseconds. But intense seconds.",
    "Before you strike, let me tell\nyou my tragic backstory. It\nbegan on a dark and stormy...",
    "Join me, Link, and together we\nwill rule this room! It is a\nvery nice room. Look at it.",
    "You fool! You have walked right\ninto my trap! ...Which I have\nnot set up yet. Hold on.",
    "Mwahahaha! At last, the hero\nstands before me! Prepare to\nmeet your... hang on, my line.",
    "Do you know what it is like to\nrespawn every time you leave\nthe room? Every. Single. Time.",
    "I could end you now. But no.\nFirst I will explain my entire\nplan, in great detail.",
    "The Triforce will be mine! Or\nat least a rupee. I'll take a\nrupee. Please. I'm so poor.",
    "Ah, Link. We meet again. We\nhave never met. But it sounds\ncooler when I say it like that.",
};

static const char* const kCredits[][2] = {
    { "Starring", "LINK" },
    { "Co-starring", "An Angry Cucco" },
    { "and Pot", "as Itself" },
    { "Special Guest", "The Moon" },
    { "Music by", "A Kid With an Ocarina" },
    { "Costumes by", "Green Felt Inc." },
    { "Stunts by", "Link (Uninsured)" },
    { "Catering by", "Lon Lon Ranch" },
    { "Based on a True Story", "Probably" },
    { "Executive Producer", "Ganondorf" },
    { "Rupees Provided by", "Tall Grass" },
    { "No Cuccos Were Harmed", "(That's a Lie)" },
    { "Fairy Wrangler", "A Great Fairy" },
    { "Directed by", "CHAOS MODE" },
};

static const char* const kPrevFlavor[] = {
    "A pot was broken.",
    "He rolled. A lot.",
    "Someone said \"Hey! Listen!\"",
    "Nobody saw the Cucco.",
    "Things got weird.",
    "He found a rupee. Maybe.",
};

static struct
{
    /* Flashback */
    u8          flashLeft;
    u16         flashTicks;
    /* Plot Twist */
    u8          twistLeft;
    u8          twist;
    /* Live Studio Audience */
    u8          sign;
    u8          signLeft;
    u8          signCool;
    u8          whiff;
    u16         crowdTicks;
    /* Previously On */
    u8          prevLeft;
    Vec3f       prevFocus;
    Vec3f       prevHead;
    s16         prevYaw;
    f32         prevFloor;
    char        prevText[PREV_CUTS][40];
    /* Dramatic Death */
    u8          deathLeft;
    u8          deathLine;
    Vec3f       deathPos;
    /* Dream Sequence */
    u8          dreamSaved;
    u8          dreamRoom;
    s16         dreamScene;
    Vec3f       dreamPos;
    s16         dreamYaw;
    s16         dreamHealth;
    u16         dreamTicks;
    /* Villain Monologue */
    Actor*      monoActor;
    u8          monoSpeech;
    u8          monoChars;
    u8          monoHold;
    u8          monoGrace;
    Actor*      monoUsed[MONO_USED];
    u8          monoUsedCount;
    /* Cliffhanger */
    u8          cliffLeft;
    /* Behind the Scenes */
    u8          take;
    u8          clapLeft;
    Vec3f       takePos[TAKE_STEPS];
    s16         takeYaw[TAKE_STEPS];
    u8          takeIndex;
    u8          takeCount;
    u8          takeRoom;
    u8          takeTick;
    /* Opening Credits */
    u8          credit;
    u8          creditLeft;
    /* Cool Guys Walk Away */
    u8          coolLeft;
    Vec3f       coolPos;
    s16         coolYaw;
    MtxF        head;           /* His head's frame, as last drawn */
    u8          headSet;
}
sScenes;

static Input* Scenes_Input(PlayState* play)
{
    return &play->state.input[0];
}

/* Everything, Link too, at a third of its speed this frame */
static void Scenes_SlowMotion(PlayState* play, u16 tick)
{
    if (tick % 3)
        Pack_FreezeAll(play, 2, 1);
}

static void Scenes_Letterbox(Gfx** dl, int h)
{
    Art_Fill(dl, 0, 0, SCREEN_W, h, 0x000000ff);
    Art_Fill(dl, 0, SCREEN_H - h, SCREEN_W, SCREEN_H, 0x000000ff);
    Art_Gradient(dl, 0, h, SCREEN_W, h + 8, 0x00000060, 0x00000000);
    Art_Gradient(dl, 0, SCREEN_H - h - 8, SCREEN_W, SCREEN_H - h, 0x00000000, 0x00000060);
}

/* Who is talking: a name plate on the text box's top edge */
static void Scenes_NamePlate(Gfx** dl, const char* name, u32 color)
{
    f32 w;

    w = Art_TextWidth(name, 13.f);
    Art_Panel(dl, 40, 145, 58 + w, 163, Art_Shade(color, 0.1f), Art_Shade(color, -0.5f), 0xffffffc0);
    Art_Text(dl, 49, 146, name, 0xffffffff, 13.f, ART_OUTLINE);
}

static void Scenes_Place(Player* link, const Vec3f* pos, s16 yaw)
{
    link->actor.world.pos = *pos;
    link->actor.prevPos = *pos;
    link->actor.velocity.x = link->actor.velocity.y = link->actor.velocity.z = 0.f;
    Show_Turn(link, yaw);
    LINK_SPEED(link) = 0.f;
    link->actor.speed = 0.f;
}

/* One of these has stopped everything, or another pack's has */
static int Scenes_Stops(void)
{
    return sScenes.flashLeft || sScenes.prevLeft || sScenes.cliffLeft || sScenes.monoActor || Pack_Taken();
}

/*
 * Flashback: the picture goes wavy and sepia, then Link is back where he came
 * into the area
 */
static int Scenes_FlashbackFire(PlayState* play, Player* link)
{
    sScenes.flashLeft = FLASHBACK_TIME;
    sScenes.flashTicks = 0;
    return 1;
}

static void Scenes_Flashback(PlayState* play, Player* link)
{
    sScenes.flashTicks++;
    PlaySound(SFX_HEAVEN);
    Show_Stop(play, Scenes_Input(play));
    sScenes.flashLeft--;
    if (!sScenes.flashLeft && gChaosState.ctrl)
        Show_VoidOut(play);
}

static void Scenes_FlashbackPreDraw(PlayState* play)
{
    View* view;
    f32 a;

    Pack_Mono(0xaa7846c8, 0x30);
    view = Show_View(play);
    a = Math_SinS((s16)(sScenes.flashTicks * 0x900));
    view->fovy += a * 10.f;
    view->up.x += Math_SinS((s16)(sScenes.flashTicks * 0x600)) * 0.08f;
}

static void Scenes_DrawFlashback(PlayState* play, Gfx** dl)
{
    f32 k;
    u32 a;
    f32 x;

    /* A memory: warm light, its edges glowing white, motes drifting up */
    k = (sScenes.flashTicks < 10) ? sScenes.flashTicks / 10.f : 1.f;
    a = (u32)(k * 255);
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xffc87000 | (a / 7));
    Art_Vignette(dl, 0.75f, 0xfff4d800 | a);
    for (int i = 0; i < 14; ++i)
    {
        x = (i * 83) % SCREEN_W + Math_SinS(sScenes.flashTicks * 0x180 + i * 0x1100) * 10.f;
        Art_Glow(dl, x, SCREEN_H + 8 - (sScenes.flashTicks * (1 + i % 3) + i * 47) % (SCREEN_H + 16), 3 + i % 4, 0xffffe000 | (a * 3 / 4));
    }
    x = (SCREEN_W - Art_TextWidth("Earlier that day...", 26.f)) * 0.5f;
    Art_Text(dl, x, 178, "Earlier that day...", 0xfff4c800 | a, 26.f, ART_TITLE);
    /* A line under it, drawn from the middle */
    k = (sScenes.flashTicks < 20) ? sScenes.flashTicks * 5.f : 100.f;
    Art_Fill(dl, SCREEN_W / 2 - k, 208, SCREEN_W / 2 + k, 209, 0xffffff00 | a);
    Art_Icon(dl, ART_SPARK, SCREEN_W / 2, 208.5f, 7, 0xffffff00 | a);
}

/*
 * Plot Twist: lightning, a quake, and a twist nobody asked for
 */
static int Scenes_TwistFire(PlayState* play, Player* link)
{
    sScenes.twistLeft = TWIST_TIME;
    sScenes.twist = Pack_Rand(ARRAY_COUNT(kTwists));
    ChaosBase_Flash(6);
    PlaySound(NA_SE_EV_LIGHTNING);
    Show_Quake(play, 6, 20);
    return 1;
}

static void Scenes_Twist(PlayState* play, Player* link)
{
    sScenes.twistLeft--;
    if (sScenes.twistLeft == TWIST_TIME - 30)
    {
        ChaosBase_Flash(4);
        PlaySound(NA_SE_EV_LIGHTNING);
    }
}

static void Scenes_DrawTwist(PlayState* play, Gfx** dl)
{
    int t;
    f32 k;

    t = TWIST_TIME - sScenes.twistLeft;
    /* The shock: the edges go dark red, lines rush in toward the middle */
    k = (t < 8) ? t / 8.f : 1.f;
    Art_Vignette(dl, 0.5f, 0x30000000 | (int)(k * 0xe0));
    if (t < 14)
    {
        for (int i = 0; i < 20; ++i)
        {
            s16 a = i * 0xccd + (t & 2) * 0x200;
            f32 in = 90.f + (i * 31 % 40);

            Art_Line(dl, 160 + Math_SinS(a) * in * 1.3f, 100 + Math_CosS(a) * in, 160 + Math_SinS(a) * 215.f, 100 + Math_CosS(a) * 165.f, 2.f, 0xffffff00 | (200 - t * 12));
        }
    }
    Show_TextBox(dl, kTwists[sScenes.twist], t);
    Scenes_NamePlate(dl, "PLOT TWIST", 0xc02020ff);
}

/*
 * Live Studio Audience: LAUGHTER when Link gets hit, falls hard or swings at
 * nothing, APPLAUSE when he defeats an enemy
 */
static void Scenes_Sign(u8 sign)
{
    if (sScenes.signCool && sign != SIGN_CLAP)
        return;
    sScenes.sign = sign;
    sScenes.signLeft = SIGN_TIME;
    sScenes.signCool = SIGN_COOL;
    PlaySound(sign == SIGN_LAUGH ? SFX_LAUGH : NA_SE_SY_CORRECT_CHIME);
}

static void Scenes_Audience(PlayState* play, Player* link)
{
    sScenes.crowdTicks++;
    if (sScenes.signLeft)
        sScenes.signLeft--;
    if (sScenes.signCool)
        sScenes.signCool--;
    if (!gChaosState.ctrl)
        return;
    if (gPackEv.kills)
    {
        sScenes.whiff = 0;
        Scenes_Sign(SIGN_CLAP);
        return;
    }
    if (gPackEv.hit || (gPackEv.landed && gPackEv.drop > 150.f))
    {
        Scenes_Sign(SIGN_LAUGH);
        return;
    }
    if (gPackEv.swung)
        sScenes.whiff = WHIFF_TIME;
    else if (sScenes.whiff)
    {
        if (gPackEv.enemyHits)
            sScenes.whiff = 0;
        else if (--sScenes.whiff == 0)
            Scenes_Sign(SIGN_LAUGH);
    }
}

static void Scenes_DrawAudience(PlayState* play, Gfx** dl)
{
    static const u32 kHair[4] = { 0x2a1a14ff, 0x4c2c18ff, 0x14141cff, 0x6a4a20ff };
    static const u32 kClothes[5] = { 0x24304aff, 0x4a2428ff, 0x2a3c2cff, 0x3c2c48ff, 0x3a3430ff };
    const char* word;
    f32 bob;
    f32 x;
    int on;
    int who;
    u32 hair;

    /* The sign: its bulbs chase each other while it says something */
    on = sScenes.signLeft != 0;
    word = on ? ((sScenes.sign == SIGN_CLAP) ? "APPLAUSE" : "LAUGHTER") : "ON AIR";
    if (on)
        Art_Glow(dl, 212, 82, 88, 0xff503090);
    Art_Gradient(dl, 174, 60, 176.5f, 70, 0x808898ff, 0x40444cff);
    Art_Gradient(dl, 248, 60, 250.5f, 70, 0x808898ff, 0x40444cff);
    Art_Board(dl, ART_STEEL, 156, 68, 268, 98, 0x707884ff, 0x20242cff, 0x0c0c10ff);
    Art_Panel(dl, 162, 73, 262, 93, on ? 0xff7850ff : 0x481818ff, on ? 0xd01818ff : 0x280808ff, 0x080000ff);
    if (on)
        Art_Glow(dl, 212, 83, 46, 0xffc080a0);
    Art_Text(dl, 212 - Art_TextWidth(word, 18.f) * 0.5f, 76, word, on ? 0xffffffff : 0x906060ff, 18.f, on ? ART_OUTLINE : 0);
    for (int i = 0; i < 26; ++i)
    {
        int lit = on && ((i + (sScenes.crowdTicks >> 2)) & 1);

        x = 160 + (i % 13) * 8.7f;
        Art_Lamp(dl, x, (i < 13) ? 70.5f : 95.5f, 1.8f, 0xffe880ff, lit);
    }
    /* The audience from behind: two rows, lit from the stage, bobbing when they laugh or clap */
    for (int row = 0; row < 2; ++row)
    {
        for (int i = 0; i < 12 + row; ++i)
        {
            x = 14 + i * 27 - row * 14;
            bob = on ? ((((sScenes.crowdTicks + i * 3 + row * 5) >> 2) & 1) ? 3.f : 0.f) : 0.f;
            bob += row * 13.f - 13.f;
            who = (i * 5 + row * 3) % 8;
            hair = kHair[who & 3];
            /* Each their own: shoulders in what they wear, ears, hair or a hat, a rim of light from the stage */
            Art_Oval(dl, x, SCREEN_H + 6 + bob, 17, 15, 0xffd89838);
            Art_Oval(dl, x, SCREEN_H + 7 + bob, 16.5f, 15, kClothes[(i * 3 + row) % 5]);
            Art_Fill(dl, x - 4, SCREEN_H - 8 + bob, x + 4, SCREEN_H - 3 + bob, 0x684430ff);
            if (on && sScenes.sign == SIGN_CLAP)
            {
                f32 gap = (((sScenes.crowdTicks + i) >> 1) & 1) ? 5.f : 1.5f;

                Art_Oval(dl, x - gap, SCREEN_H - 33 + bob, 3, 5, 0xc89870ff);
                Art_Oval(dl, x + gap, SCREEN_H - 33 + bob, 3, 5, 0xe0b088ff);
            }
            Art_Oval(dl, x, SCREEN_H - 13 + bob, 11.5f, 2.6f, 0x805840ff);
            Art_Circle(dl, x, SCREEN_H - 15 + bob, 10, 0xffd89868);
            Art_Badge(dl, ART_BALL, x, SCREEN_H - 14 + bob, 9.6f, Art_Shade(hair, 0.22f));
            if (who == 1)
            {
                /* A pony tail */
                Art_Oval(dl, x + 1, SCREEN_H - 6 + bob, 3.4f, 8, Art_Shade(hair, 0.12f));
                Art_Fill(dl, x - 2, SCREEN_H - 13 + bob, x + 4, SCREEN_H - 11 + bob, 0xc03050ff);
            }
            else if (who == 4)
            {
                /* Two buns */
                Art_Badge(dl, ART_BALL, x - 7, SCREEN_H - 23 + bob, 4.2f, Art_Shade(hair, 0.3f));
                Art_Badge(dl, ART_BALL, x + 7, SCREEN_H - 23 + bob, 4.2f, Art_Shade(hair, 0.3f));
            }
            else if (who == 6)
            {
                /* A straw hat, in the way of whoever is behind */
                Art_Oval(dl, x, SCREEN_H - 17 + bob, 15, 4.5f, 0x9a7838ff);
                Art_BadgeWide(dl, ART_BALL, x, SCREEN_H - 21 + bob, 8.5f, 7.f, 0xd8b060ff);
                Art_Fill(dl, x - 8, SCREEN_H - 19 + bob, x + 8, SCREEN_H - 17 + bob, 0x702020ff);
            }
            else if (who == 3)
            {
                /* A long green cap: a fan */
                Art_BadgeWide(dl, ART_BALL, x, SCREEN_H - 18 + bob, 10.5f, 8.f, 0x3c9438ff);
                Art_BadgeWide(dl, ART_BALL, x + 5, SCREEN_H - 9 + bob, 4.2f, 9.5f, 0x358432ff);
            }
            else
                Art_Oval(dl, x - 2.5f, SCREEN_H - 18 + bob, 5, 3, Art_Shade(hair, 0.14f));
        }
    }
}

/*
 * Previously On: camera cuts around Link, with captions of how things stand
 */
static void Scenes_PrevCaptions(PlayState* play, Player* link)
{
    char num[12];
    s16 health;
    s16 max;
    int n;

    health = gSave.info.playerData.health;
    max = gSave.info.playerData.healthCapacity;
    Show_Copy(sScenes.prevText[0], "Previously on The Legend of Zelda...");
    if (health >= max)
        Show_Copy(sScenes.prevText[1], "Link had full health. For now.");
    else
    {
        Show_Number(num, (health + 15) / 16);
        Show_Copy(sScenes.prevText[1], "Link was down to ");
        Show_Cat(sScenes.prevText[1], num);
        Show_Cat(sScenes.prevText[1], (health + 15) / 16 == 1 ? " heart." : " hearts.");
    }
    if (gSave.info.playerData.rupees == 0)
        Show_Copy(sScenes.prevText[2], "He was completely broke.");
    else
    {
        Show_Number(num, gSave.info.playerData.rupees);
        Show_Copy(sScenes.prevText[2], "He carried ");
        Show_Cat(sScenes.prevText[2], num);
        Show_Cat(sScenes.prevText[2], gSave.info.playerData.rupees == 1 ? " rupee." : " rupees.");
    }
    n = Pack_EnemyCount(play);
    if (n == 0)
        Show_Copy(sScenes.prevText[3], "It was quiet. Too quiet.");
    else if (n == 1)
        Show_Copy(sScenes.prevText[3], "An enemy was waiting.");
    else
    {
        Show_Number(num, n);
        Show_Copy(sScenes.prevText[3], num);
        Show_Cat(sScenes.prevText[3], " enemies were waiting.");
    }
    Show_Copy(sScenes.prevText[4], kPrevFlavor[Pack_Rand(ARRAY_COUNT(kPrevFlavor))]);
}

static int Scenes_PrevFire(PlayState* play, Player* link)
{
    sScenes.prevLeft = PREV_CUTS * CUT_TIME;
    sScenes.prevFocus = link->actor.focus.pos;
    sScenes.prevHead = link->bodyPartsPos[BP_HEAD];
    sScenes.prevYaw = link->actor.shape.rot.y;
    sScenes.prevFloor = link->actor.world.pos.y;
    Scenes_PrevCaptions(play, link);
    PlaySound(SFX_FOUND);
    return 1;
}

static void Scenes_Prev(PlayState* play, Player* link)
{
    Show_Stop(play, Scenes_Input(play));
    sScenes.prevLeft--;
}

/* A camera at `off` from where it looks, where there is room for it */
static void Scenes_PrevEye(PlayState* play, Vec3f* eye, const Vec3f* at, f32 x, f32 y, f32 z)
{
    eye->x = at->x + x;
    eye->y = at->y + y;
    eye->z = at->z + z;
    Pack_Camera(play, at, eye, 1);
}

static void Scenes_PrevPreDraw(PlayState* play)
{
    View* view;
    Vec3f at;
    Vec3f eye;
    s16 yaw;
    int cut;
    int t;
    f32 push;

    cut = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) / CUT_TIME;
    t = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) % CUT_TIME;
    if (cut >= PREV_CUTS)
        return;
    yaw = sScenes.prevYaw;
    at = sScenes.prevFocus;
    push = 1.f - t * 0.006f;
    switch (cut)
    {
    case 0:
        /* High and wide, from behind */
        yaw += 0x8000 + t * 0x60;
        Scenes_PrevEye(play, &eye, &at, 330.f * push * Math_SinS(yaw), 220.f * push, 330.f * push * Math_CosS(yaw));
        break;
    case 1:
        /* Low, from the front, looking up */
        at.y += 15.f;
        Scenes_PrevEye(play, &eye, &at, 90.f * push * Math_SinS(yaw), sScenes.prevFloor + 6.f - at.y, 90.f * push * Math_CosS(yaw));
        break;
    case 2:
        /* Straight down from above */
        Scenes_PrevEye(play, &eye, &at, 30.f * Math_SinS(yaw), 420.f * push, 30.f * Math_CosS(yaw));
        break;
    case 3:
        /* A close-up of his face, from the side */
        at = sScenes.prevHead;
        yaw += 0x3000;
        Scenes_PrevEye(play, &eye, &at, 55.f * push * Math_SinS(yaw), 4.f, 55.f * push * Math_CosS(yaw));
        break;
    default:
        /* Around him, slowly */
        yaw += 0x4000 - t * 0x200;
        Scenes_PrevEye(play, &eye, &at, 240.f * Math_SinS(yaw), 90.f, 240.f * Math_CosS(yaw));
        break;
    }
    view = Show_View(play);
    view->eye = eye;
    view->at = at;
    view->up.x = 0.f;
    view->up.y = 1.f;
    view->up.z = 0.f;
}

static void Scenes_DrawPrev(PlayState* play, Gfx** dl)
{
    const char* text;
    int cut;
    int t;
    f32 size;
    f32 x;
    u32 a;

    cut = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) / CUT_TIME;
    t = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) % CUT_TIME;
    if (cut >= PREV_CUTS)
        return;
    Scenes_Letterbox(dl, 30);
    Art_Fill(dl, 0, 30, SCREEN_W, SCREEN_H - 30, 0x3048801c);
    Art_Vignette(dl, 0.4f, 0x000010a0);
    /* Each cut comes out of a white flash */
    if (t < 5)
        Art_Fill(dl, 0, 30, SCREEN_W, SCREEN_H - 30, 0xffffff00 | (255 - t * 50));
    a = (t < 6) ? t * 40 + 15 : 255;
    text = sScenes.prevText[cut];
    size = cut ? 15.f : 19.f;
    x = Art_TextWidth(text, size);
    if (x > 300.f)
    {
        size *= 300.f / x;
        x = 300.f;
    }
    x = (SCREEN_W - x) * 0.5f;
    if (cut == 0)
        Art_Text(dl, x, 104, text, 0xffffff00 | a, size, ART_TITLE);
    else
        Art_Text(dl, x, SCREEN_H - 24, text, 0xffe8b000 | a, size, ART_SHADOW);
}

/*
 * Dramatic Death: an enemy's death in slow motion, with its last words
 */
static void Scenes_Death(PlayState* play, Player* link)
{
    if (sScenes.deathLeft)
    {
        sScenes.deathLeft--;
        PlaySound(SFX_HEAVEN);
        Scenes_SlowMotion(play, sScenes.deathLeft);
        return;
    }
    if (!gChaosState.ctrl || !gPackEv.kills)
        return;
    sScenes.deathLeft = DEATH_TIME;
    sScenes.deathLine = Pack_Rand(ARRAY_COUNT(kLastWords));
    sScenes.deathPos = gPackEv.killPos[0];
}

static void Scenes_DrawDeath(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    int t;
    int h;

    if (!sScenes.deathLeft)
        return;
    t = DEATH_TIME - sScenes.deathLeft;
    h = (t < 10) ? t * 3 : 30;
    if (sScenes.deathLeft < 10)
        h = sScenes.deathLeft * 3;
    Scenes_Letterbox(dl, h);
    pos = sScenes.deathPos;
    pos.y += 30.f;
    if (t > 4 && Pack_Project(play, &pos, &x, &y, &w))
        Art_Bubble(dl, x, y, kLastWords[sScenes.deathLine], 0xffffffe8, 0x000000ff);
}

/*
 * Dream Sequence: soft, pink and wobbly; then it was all a dream
 */
static void Scenes_DreamStart(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    sScenes.dreamTicks = 0;
    sScenes.dreamSaved = 0;
    if (!link)
        return;
    sScenes.dreamSaved = 1;
    sScenes.dreamScene = play->sceneId;
    sScenes.dreamRoom = play->roomCtx.curRoom.num;
    sScenes.dreamPos = link->actor.world.pos;
    sScenes.dreamYaw = link->actor.shape.rot.y;
    sScenes.dreamHealth = gSave.info.playerData.health;
}

static void Scenes_DreamEnd(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!sScenes.dreamSaved || !link)
        return;
    sScenes.dreamSaved = 0;
    if (gSave.info.playerData.health <= 0)
        return;
    if (play->sceneId == sScenes.dreamScene && play->roomCtx.curRoom.num == sScenes.dreamRoom && Pack_Free(link))
        Scenes_Place(link, &sScenes.dreamPos, sScenes.dreamYaw);
    Pack_SetHealth(sScenes.dreamHealth);
    ChaosBase_Flash(4);
    PlaySound(SFX_WAKE);
    Show_Banner("...it was all a dream", 0xffc0e0ff, 50);
}

static void Scenes_Dream(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;

    sScenes.dreamTicks++;
    if ((sScenes.dreamTicks % 8) == 0)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-60.f, 60.f);
        pos.y += Pack_RandF(0.f, 50.f);
        pos.z += Pack_RandF(-60.f, 60.f);
        vel.x = 0.f;
        vel.y = 0.8f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_BUBBLE, 40, 0xffb0e0c0);
    }
}

static void Scenes_DreamPreDraw(PlayState* play)
{
    View* view;

    Pack_Mono(0xff96d26e, 0);
    view = Show_View(play);
    view->fovy += Math_SinS((s16)(sScenes.dreamTicks * 0x380)) * 6.f;
    view->up.x += Math_SinS((s16)(sScenes.dreamTicks * 0x240)) * 0.07f;
}

static void Scenes_DrawDream(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;

    /* The edges lost in pink clouds, slowly rolling; sparkles come and go */
    Art_Vignette(dl, 0.7f, 0xffe0f8e0);
    for (int i = 0; i < 26; ++i)
    {
        s16 a = i * 0x9d8 + sScenes.dreamTicks * 0x18;

        x = 160 + Math_SinS(a) * (172.f + (i & 1) * 12);
        y = 120 + Math_CosS(a) * (124.f + (i & 1) * 10);
        Art_Glow(dl, x, y, 36 + Math_SinS(sScenes.dreamTicks * 0x200 + i * 0x1300) * 5.f, (i & 1) ? 0xffffffc0 : 0xffc8ecc0);
    }
    for (int i = 0; i < 10; ++i)
    {
        int t = (sScenes.dreamTicks + i * 11) % 44;
        int n = (sScenes.dreamTicks + i * 11) / 44 + i * 7;

        Art_Icon(dl, ART_SPARK, 20 + (n * 89) % 280, 20 + (n * 53) % 200, 8.f * Math_SinS(t * 0x2e8), 0xffffffff);
    }
}

/*
 * Villain Monologue: an enemy that spots Link stops everything for a speech
 */
static int Scenes_MonoUsed(Actor* a)
{
    for (int i = 0; i < sScenes.monoUsedCount; ++i)
    {
        if (sScenes.monoUsed[i] == a)
            return 1;
    }
    return 0;
}

static void Scenes_Monologue(PlayState* play, Player* link)
{
    Actor* best;
    f32 range;
    f32 d;

    if (sScenes.monoActor)
    {
        if (!Show_EnemyOk(play, sScenes.monoActor))
        {
            sScenes.monoActor = NULL;
            sScenes.monoGrace = MONO_GRACE;
            return;
        }
        Show_Stop(play, Scenes_Input(play));
        if (kSpeeches[sScenes.monoSpeech][sScenes.monoChars])
        {
            sScenes.monoChars++;
            if ((sScenes.monoChars % 6) == 0)
                PlaySound(SFX_CURSOR);
            return;
        }
        if (sScenes.monoHold)
        {
            sScenes.monoHold--;
            return;
        }
        sScenes.monoActor = NULL;
        sScenes.monoGrace = MONO_GRACE;
        return;
    }
    if (sScenes.monoGrace)
    {
        sScenes.monoGrace--;
        return;
    }
    if (!gChaosState.ctrl || sScenes.monoUsedCount >= MONO_USED || Scenes_Stops())
        return;
    best = NULL;
    range = 300.f;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || Scenes_MonoUsed(a))
            continue;
        d = a->xzDistToPlayer;
        if (d >= range || Show_Outside(play, &a->focus.pos, 0.f))
            continue;
        range = d;
        best = a;
    }
    if (!best)
        return;
    sScenes.monoActor = best;
    sScenes.monoUsed[sScenes.monoUsedCount++] = best;
    sScenes.monoSpeech = Pack_Rand(ARRAY_COUNT(kSpeeches));
    sScenes.monoChars = 0;
    sScenes.monoHold = MONO_HOLD;
    PlaySound(SFX_LAUGH);
}

static void Scenes_DrawMonologue(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    if (!sScenes.monoActor)
        return;
    Art_Vignette(dl, 0.45f, 0x200030d0);
    pos = sScenes.monoActor->focus.pos;
    pos.y += 25.f;
    if (Pack_Project(play, &pos, &x, &y, &w))
        Art_Bubble(dl, x, y, "Mwahaha!", 0x401048f0, 0xffb0ffff);
    Show_TextBox(dl, kSpeeches[sScenes.monoSpeech], sScenes.monoChars);
    Scenes_NamePlate(dl, "THE VILLAIN", 0x902090ff);
}

/*
 * Cliffhanger: "Will Link survive?" on a black screen, and when it comes back
 * the enemies around stand right next to him
 */
static int Scenes_CliffFire(PlayState* play, Player* link)
{
    sScenes.cliffLeft = CLIFF_TIME;
    PlaySound(SFX_FOUND);
    return 1;
}

static void Scenes_CliffSurround(PlayState* play, Player* link)
{
    Actor* list[CLIFF_MAX];
    Vec3f pos;
    f32 y;
    s16 yaw;
    int n;
    int done;

    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < CLIFF_MAX; a = a->next)
    {
        if (Pack_LiveEnemy(a) && a->draw && a->xyzDistToPlayerSq < 1500.f * 1500.f)
            list[n++] = a;
    }
    done = 0;
    for (int i = 0; i < n; ++i)
    {
        /* Each on its own spot of a ring around him; the next spot if this one has no floor */
        for (int k = 0; k < CLIFF_MAX; ++k)
        {
            yaw = (s16)((i + k + done) * (0x10000 / CLIFF_MAX));
            pos = link->actor.world.pos;
            pos.x += CLIFF_RING * Math_SinS(yaw);
            pos.z += CLIFF_RING * Math_CosS(yaw);
            y = Show_FloorAt(play, &pos, 60.f);
            if (y < link->actor.world.pos.y - 60.f || y > link->actor.world.pos.y + 60.f)
                continue;
            if (Show_Blocked(play, &link->actor.world.pos, &pos))
                continue;
            pos.y = (list[i]->gravity == 0.f) ? link->actor.world.pos.y + 40.f : y;
            list[i]->world.pos = pos;
            list[i]->prevPos = pos;
            list[i]->shape.rot.y = list[i]->world.rot.y = yaw + 0x8000;
            done += k;
            break;
        }
    }
}

static void Scenes_Cliff(PlayState* play, Player* link)
{
    Show_Stop(play, Scenes_Input(play));
    sScenes.cliffLeft--;
    if (!sScenes.cliffLeft)
    {
        Scenes_CliffSurround(play, link);
        PlaySound(SFX_TARGET);
    }
}

static void Scenes_DrawCliff(PlayState* play, Gfx** dl)
{
    f32 k;
    int t;

    t = CLIFF_TIME - sScenes.cliffLeft;
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
    /* A burst of light behind the question */
    k = (t < 20) ? t / 20.f : 1.f;
    Art_Gradient(dl, 0, 60, SCREEN_W, 105, 0x10204000, 0x20409000 | (int)(k * 0xa0));
    Art_Gradient(dl, 0, 105, SCREEN_W, 150, 0x20409000 | (int)(k * 0xa0), 0x10204000);
    for (int i = 0; i < 14; ++i)
        Art_Glow(dl, 160 + (i - 6.5f) * 26.f * k, 105 + Math_SinS(t * 0x300 + i * 0x2000) * 22.f, 14 + i % 4 * 5, 0x60a0ff50);
    if (t > 10)
    {
        k = (t < 18) ? 1.f + (18 - t) * 0.12f : 1.f;
        Art_Text(dl, (SCREEN_W - Art_TextWidth("Will Link survive?", 30.f * k)) * 0.5f, 104 - 15.f * k, "Will Link survive?", 0xffffffff, 30.f * k, ART_TITLE);
    }
    if (t > 40)
        Art_Text(dl, (SCREEN_W - Art_TextWidth("Find out next time!", 17.f)) * 0.5f, 134, "Find out next time!", 0xa8c8ffff, 17.f, ART_SHADOW);
    if (t > 60)
        Art_Text(dl, 306 - Art_TextWidth("TO BE CONTINUED...", 16.f), 208, "TO BE CONTINUED...", 0xffd040ff, 16.f, ART_OUTLINE);
}

/*
 * Behind the Scenes: every hit is a botched take
 */
static void Scenes_TakeReset(PlayState* play)
{
    sScenes.takeCount = 0;
    sScenes.takeIndex = 0;
    sScenes.takeTick = 0;
    sScenes.takeRoom = play->roomCtx.curRoom.num;
}

static void Scenes_Behind(PlayState* play, Player* link)
{
    int i;

    if (sScenes.clapLeft)
        sScenes.clapLeft--;
    if (!gChaosState.ctrl)
        return;
    if (play->roomCtx.curRoom.num != sScenes.takeRoom)
        Scenes_TakeReset(play);
    if (Show_HurtTaken() && !sScenes.clapLeft)
    {
        if (sScenes.take < 99)
            sScenes.take++;
        sScenes.clapLeft = CLAP_TIME;
        PlaySound(SFX_THUD);
        Pack_Voice(link, VOICE_SURPRISE);
        if (sScenes.takeCount && Pack_Free(link))
        {
            /* The oldest spot: where he stood 1.5 seconds ago */
            i = (sScenes.takeCount < TAKE_STEPS) ? 0 : sScenes.takeIndex;
            Scenes_Place(link, &sScenes.takePos[i], sScenes.takeYaw[i]);
        }
        Scenes_TakeReset(play);
        return;
    }
    if (++sScenes.takeTick < 3)
        return;
    sScenes.takeTick = 0;
    if (!Pack_Standing(link))
        return;
    sScenes.takePos[sScenes.takeIndex] = link->actor.world.pos;
    sScenes.takeYaw[sScenes.takeIndex] = link->actor.shape.rot.y;
    sScenes.takeIndex = (sScenes.takeIndex + 1) % TAKE_STEPS;
    if (sScenes.takeCount < TAKE_STEPS)
        sScenes.takeCount++;
}

static void Scenes_DrawBehind(PlayState* play, Gfx** dl)
{
    char buf[16];
    f32 y;
    f32 lift;

    /* The clapperboard: its striped stick snaps shut on a take, then the slate */
    lift = sScenes.clapLeft > CLAP_TIME - 8 ? (sScenes.clapLeft - (CLAP_TIME - 8)) * 1.2f : 0.f;
    Art_Fill(dl, 9, 103, 101, 114, 0x101014ff);
    for (int i = 0; i < 90; ++i)
    {
        /* The stick swings up around its left end; the stripes lean */
        y = 92.f - lift * i / 60.f;
        Art_Fill(dl, 10 + i, y, 11 + i, y + 10, ((i / 9) & 1) ? 0xf4f4f4ff : 0x202024ff);
    }
    for (int i = 0; i < 10; ++i)
    {
        for (int j = 0; j < 5; ++j)
        {
            if (i & 1)
                Art_Fill(dl, 10 + i * 9 + 4 - j, 104 + j * 2, 19 + i * 9 + 4 - j < 100 ? 19 + i * 9 + 4 - j : 100, 106 + j * 2, 0xf4f4f4ff);
        }
    }
    Art_Board(dl, ART_WOOD, 8, 114, 102, 164, 0x44444eff, 0x18181cff, 0xe8e8e8ff);
    Art_Screw(dl, 13, 109, 2.f);
    Art_Fill(dl, 10, 130, 100, 131, 0xffffff90);
    Art_Fill(dl, 10, 147, 100, 148, 0xffffff90);
    Art_Text(dl, 55 - Art_TextWidth("HYRULE: THE MOVIE", 8.4f) * 0.5f, 117, "HYRULE: THE MOVIE", 0xffe070ff, 8.4f, 0);
    Art_Text(dl, 14, 132, "SCENE 1", 0xffffffff, 13.f, 0);
    Show_Copy(buf, "TAKE ");
    Show_Number(buf + 5, sScenes.take);
    Art_Text(dl, 14, 149, buf, 0xffffffff, 13.f, 0);
    Art_Lamp(dl, 90, 156, 4.f, 0xff3030ff, gChaosState.ticks & 8);
    if (sScenes.clapLeft)
    {
        const char* line = sScenes.clapLeft > CLAP_TIME / 2 ? "No no no! From the top!" : "Places, everyone!";

        lift = 1.f + (sScenes.clapLeft > CLAP_TIME - 5 ? (sScenes.clapLeft - (CLAP_TIME - 5)) * 0.12f : 0.f);
        Art_Text(dl, 160 - Art_TextWidth("CUT!", 48.f * lift) * 0.5f, 88 - 24.f * lift, "CUT!", 0xff4038ff, 48.f * lift, ART_TITLE);
        Art_Text(dl, 160 - Art_TextWidth(line, 16.f) * 0.5f + 20, 118, line, 0xffffffff, 16.f, ART_OUTLINE);
    }
}

/*
 * Opening Credits: a card every few seconds
 */
static void Scenes_Credits(PlayState* play, Player* link)
{
    if (sScenes.creditLeft)
        sScenes.creditLeft--;
    if (sScenes.creditLeft)
        return;
    sScenes.credit = (sScenes.credit + 1) % ARRAY_COUNT(kCredits);
    sScenes.creditLeft = CREDIT_TIME;
}

static void Scenes_DrawCredits(PlayState* play, Gfx** dl)
{
    const char* big;
    f32 size;
    f32 w;
    f32 x;
    f32 in;
    int t;
    u32 a;

    t = CREDIT_TIME - sScenes.creditLeft;
    if (t < 10)
        a = t * 25;
    else if (sScenes.creditLeft < 10)
        a = sScenes.creditLeft * 25;
    else
        a = 255;
    big = kCredits[sScenes.credit][1];
    w = Art_TextWidth(big, 28.f);
    size = (w > 280.f) ? 28.f * 280.f / w : 28.f;
    w = (w > 280.f) ? 280.f : w;
    /* One at the left, one at the right, drifting slowly; a gold line grows between the two lines */
    x = (sScenes.credit & 1) ? 300.f - w - t * 0.12f : 20.f + t * 0.12f;
    in = (t < 20) ? t / 20.f : 1.f;
    Art_Glow(dl, x + w * 0.5f, 172, w * 0.5f + 40, a * 5 / 8);
    Art_Text(dl, x + 1, 148, kCredits[sScenes.credit][0], 0xe8e8f000 | a, 14.f, ART_SHADOW);
    Art_Gradient(dl, x, 166, x + w * in, 167.5f, 0xffe8a000 | a, 0xc0803000 | a);
    Art_Text(dl, x, 166, big, 0xffe8a800 | a, size, ART_TITLE);
}

/*
 * Cool Guys Walk Away: sunglasses on, a blast behind, in slow motion
 */
static void Scenes_Cool(PlayState* play, Player* link)
{
    Input* input;
    int t;

    if (!sScenes.coolLeft)
    {
        if (!gChaosState.ctrl || !gPackEv.kills || !Pack_Standing(link))
            return;
        sScenes.coolLeft = COOL_TIME;
        sScenes.coolPos = gPackEv.killPos[0];
        sScenes.coolYaw = Math_Vec3f_Yaw(&sScenes.coolPos, &link->actor.world.pos);
        PlaySound(SFX_STAR);
        return;
    }
    sScenes.coolLeft--;
    t = COOL_TIME - sScenes.coolLeft;
    if (t == 8 || t == 20 || t == 32)
    {
        Vec3f pos = sScenes.coolPos;
        pos.x += Pack_RandF(-30.f, 30.f);
        pos.z += Pack_RandF(-30.f, 30.f);
        Pack_Blast(play, &pos);
        Show_Quake(play, 4, 8);
    }
    /* He walks away from it, and does not look back */
    input = Scenes_Input(play);
    if (gChaosState.ctrl)
    {
        Show_BlockInput(input);
        Show_StickWorld(play, input, sScenes.coolYaw, 32.f);
    }
    Scenes_SlowMotion(play, sScenes.coolLeft);
}

static void Scenes_DrawCool(PlayState* play, Gfx** dl)
{
    if (!sScenes.coolLeft)
        return;
    Scenes_Letterbox(dl, 24);
    Show_TextCentered(dl, SCREEN_H - 18, "Cool guys don't look at explosions.", 0xffffffff);
}

/*
 * The hooks
 */
static int Scenes_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CLIFFHANGER:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_VILLAIN_MONOLOGUE:
    case CHAOS_DRAMATIC_DEATH:
    case CHAOS_COOL_GUYS:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Scenes_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STUDIO_AUDIENCE:
        sScenes.signLeft = 0;
        sScenes.signCool = 0;
        sScenes.whiff = 0;
        break;
    case CHAOS_DRAMATIC_DEATH:
        sScenes.deathLeft = 0;
        break;
    case CHAOS_DREAM_SEQUENCE:
        Scenes_DreamStart(play);
        break;
    case CHAOS_VILLAIN_MONOLOGUE:
        sScenes.monoActor = NULL;
        sScenes.monoGrace = 0;
        sScenes.monoUsedCount = 0;
        break;
    case CHAOS_BEHIND_THE_SCENES:
        sScenes.take = 1;
        sScenes.clapLeft = 0;
        Scenes_TakeReset(play);
        break;
    case CHAOS_OPENING_CREDITS:
        sScenes.credit = 0;
        sScenes.creditLeft = CREDIT_TIME;
        break;
    case CHAOS_COOL_GUYS:
        sScenes.coolLeft = 0;
        break;
    }
}

static void Scenes_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_DRAMATIC_DEATH:
        sScenes.deathLeft = 0;
        break;
    case CHAOS_DREAM_SEQUENCE:
        Scenes_DreamEnd(play);
        break;
    case CHAOS_VILLAIN_MONOLOGUE:
        sScenes.monoActor = NULL;
        break;
    case CHAOS_BEHIND_THE_SCENES:
        sScenes.clapLeft = 0;
        break;
    case CHAOS_COOL_GUYS:
        sScenes.coolLeft = 0;
        break;
    }
}

static int Scenes_Fire(PlayState* play, Player* link, int effect)
{
    /* Another has stopped everything: after that */
    if (Scenes_Stops())
        return 0;
    switch (effect)
    {
    case CHAOS_FLASHBACK:
        return Scenes_FlashbackFire(play, link);
    case CHAOS_PLOT_TWIST:
        return Scenes_TwistFire(play, link);
    case CHAOS_PREVIOUSLY_ON:
        return Scenes_PrevFire(play, link);
    case CHAOS_CLIFFHANGER:
        return Scenes_CliffFire(play, link);
    }
    return -1;
}

static void Scenes_Update(PlayState* play, Player* link)
{
    if (sScenes.flashLeft)
        Scenes_Flashback(play, link);
    if (sScenes.twistLeft)
        Scenes_Twist(play, link);
    if (sScenes.prevLeft)
        Scenes_Prev(play, link);
    if (sScenes.cliffLeft)
        Scenes_Cliff(play, link);
    if (Pack_Running(CHAOS_STUDIO_AUDIENCE))
        Scenes_Audience(play, link);
    if (Pack_Running(CHAOS_DRAMATIC_DEATH))
        Scenes_Death(play, link);
    if (Pack_Running(CHAOS_DREAM_SEQUENCE))
        Scenes_Dream(play, link);
    if (Pack_Running(CHAOS_VILLAIN_MONOLOGUE))
        Scenes_Monologue(play, link);
    if (Pack_Running(CHAOS_BEHIND_THE_SCENES))
        Scenes_Behind(play, link);
    if (Pack_Running(CHAOS_OPENING_CREDITS))
        Scenes_Credits(play, link);
    if (Pack_Running(CHAOS_COOL_GUYS))
        Scenes_Cool(play, link);
}

static void Scenes_NewScene(void)
{
    sScenes.flashLeft = 0;
    sScenes.prevLeft = 0;
    sScenes.cliffLeft = 0;
    sScenes.deathLeft = 0;
    sScenes.monoActor = NULL;
    sScenes.monoUsedCount = 0;
    sScenes.monoGrace = 0;
    sScenes.takeCount = 0;
    sScenes.coolLeft = 0;
}

static void Scenes_PreDraw(PlayState* play)
{
    if (sScenes.flashLeft || sScenes.twistLeft || sScenes.prevLeft || sScenes.cliffLeft || sScenes.deathLeft || sScenes.coolLeft)
        Pack_FullScreen(play);
    if (sScenes.flashLeft)
        Scenes_FlashbackPreDraw(play);
    if (Pack_Running(CHAOS_DREAM_SEQUENCE))
        Scenes_DreamPreDraw(play);
    if (sScenes.prevLeft)
        Scenes_PrevPreDraw(play);
}

static void Scenes_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_DREAM_SEQUENCE))
        Scenes_DrawDream(play, dl);
    if (Pack_Running(CHAOS_STUDIO_AUDIENCE))
        Scenes_DrawAudience(play, dl);
    if (Pack_Running(CHAOS_OPENING_CREDITS))
        Scenes_DrawCredits(play, dl);
    if (Pack_Running(CHAOS_BEHIND_THE_SCENES))
        Scenes_DrawBehind(play, dl);
    if (Pack_Running(CHAOS_DRAMATIC_DEATH))
        Scenes_DrawDeath(play, dl);
    if (Pack_Running(CHAOS_COOL_GUYS))
        Scenes_DrawCool(play, dl);
    if (Pack_Running(CHAOS_VILLAIN_MONOLOGUE))
        Scenes_DrawMonologue(play, dl);
    if (sScenes.flashLeft)
        Scenes_DrawFlashback(play, dl);
    if (sScenes.twistLeft)
        Scenes_DrawTwist(play, dl);
    if (sScenes.prevLeft)
        Scenes_DrawPrev(play, dl);
    if (sScenes.cliffLeft)
        Scenes_DrawCliff(play, dl);
}

static int Scenes_Busy(void)
{
    return sScenes.flashLeft || sScenes.twistLeft || sScenes.prevLeft || sScenes.cliffLeft;
}

/* Cool Guys: 3D sunglasses on his face, in his head's frame (the game's
 * own numbers for it: x the way his face looks, -y up, z across) */
static int Scenes_WantsLink(void)
{
    return sScenes.coolLeft != 0;
}

static void Scenes_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (limbIndex == LIMB_HEAD && sScenes.coolLeft && *dList && GET_PLAYER(play))
    {
        sScenes.headSet = Pack_HeadFrame(GET_PLAYER(play), &sScenes.head, pos, rot);
    }
}

static void Scenes_DrawWorld(PlayState* play)
{
    const MtxF* h;
    Player* link;

    link = GET_PLAYER(play);
    if (!sScenes.headSet || !link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    sScenes.headSet = 0;
    h = &sScenes.head;
    K3_Begin(play, 0);
    K3_Model(K3M_SHADES, h, 0);
}

const ChaosPart kShowScenes = {
    .canPick   = Scenes_CanPick,
    .start     = Scenes_Start,
    .fire      = Scenes_Fire,
    .busy      = Scenes_Busy,
    .end       = Scenes_End,
    .update    = Scenes_Update,
    .newScene  = Scenes_NewScene,
    .preDraw   = Scenes_PreDraw,
    .drawHud   = Scenes_DrawHud,
    .wantsLink = Scenes_WantsLink,
    .limb      = Scenes_Limb,
    .drawWorld = Scenes_DrawWorld,
};
