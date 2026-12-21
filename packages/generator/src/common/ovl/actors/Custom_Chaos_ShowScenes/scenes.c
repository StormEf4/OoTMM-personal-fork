/*
 * Fork: Chaos Mode's effect pack "Show" (see show_local.h): the fake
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
    Pack_Rect(dl, 0, 0, SCREEN_W, h, 0x000000ff);
    Pack_Rect(dl, 0, SCREEN_H - h, SCREEN_W, SCREEN_H, 0x000000ff);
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

/*
 * Flashback: the picture goes wavy and sepia, then Link is back where he came
 * into the area
 */
static int Scenes_FlashbackFire(PlayState* play, Player* link)
{
    sScenes.flashLeft = FLASHBACK_TIME;
    sScenes.flashTicks = 0;
    PlaySound(SFX_HEAVEN);
    return 1;
}

static void Scenes_Flashback(PlayState* play, Player* link)
{
    sScenes.flashTicks++;
    Show_Stop(play, Scenes_Input(play));
    sScenes.flashLeft--;
    if (!sScenes.flashLeft && gChaosState.ctrl)
        Show_VoidOut(play);
}

static void Scenes_FlashbackPreDraw(PlayState* play)
{
    View* view;
    f32 a;

    Show_Mono(170, 120, 70, 200);
    view = Show_View(play);
    a = Math_SinS((s16)(sScenes.flashTicks * 0x900));
    view->fovy += a * 10.f;
    view->up.x += Math_SinS((s16)(sScenes.flashTicks * 0x600)) * 0.08f;
}

static void Scenes_DrawFlashback(PlayState* play, Gfx** dl)
{
    u32 a;

    a = (sScenes.flashTicks < 10) ? sScenes.flashTicks * 25 : 250;
    for (int i = 0; i < 4; ++i)
    {
        Pack_Rect(dl, 0, i * 6, SCREEN_W, i * 6 + 6, 0xffffff00 | (a * (4 - i) / 12));
        Pack_Rect(dl, 0, SCREEN_H - i * 6 - 6, SCREEN_W, SCREEN_H - i * 6, 0xffffff00 | (a * (4 - i) / 12));
    }
    Show_BigCentered(dl, 190, "Earlier that day...", 0xfff0d000 | a, 2);
}

/*
 * Plot Twist: lightning, a quake, and a twist nobody asked for
 */
static int Scenes_TwistFire(PlayState* play, Player* link)
{
    sScenes.twistLeft = TWIST_TIME;
    sScenes.twist = Pack_Rand(ARRAY_COUNT(kTwists));
    gPackCore->flash(6);
    PlaySound(NA_SE_EV_LIGHTNING);
    Show_Quake(play, 6, 20);
    return 1;
}

static void Scenes_Twist(PlayState* play, Player* link)
{
    sScenes.twistLeft--;
    if (sScenes.twistLeft == TWIST_TIME - 30)
    {
        gPackCore->flash(4);
        PlaySound(NA_SE_EV_LIGHTNING);
    }
}

static void Scenes_DrawTwist(PlayState* play, Gfx** dl)
{
    int t;

    t = TWIST_TIME - sScenes.twistLeft;
    Pack_Box(dl, 34, 140, 130, 156, 0x800000e0, 0xffffffff);
    Pack_Text(dl, 42, 142, "PLOT TWIST", 0xffff60ff);
    Show_TextBox(dl, kTwists[sScenes.twist], t);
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
    const char* word;
    u32 lit;
    int bob;
    int x;

    /* The sign: lit while it says something */
    word = (sScenes.sign == SIGN_CLAP) ? "APPLAUSE" : "LAUGHTER";
    if (sScenes.signLeft)
        lit = ((sScenes.signLeft >> 2) & 1) ? 0xff2020ff : 0xff6040ff;
    else
        lit = 0x401010ff;
    Pack_Box(dl, 112, 30, 208, 52, 0x100000e0, lit);
    Pack_TextCentered(dl, SCREEN_W / 2, 36, sScenes.signLeft ? word : "ON AIR", sScenes.signLeft ? 0xffffffff : 0x806060ff);
    /* The audience: heads along the bottom, bobbing when they laugh or clap */
    for (int i = 0; i < 12; ++i)
    {
        x = 14 + i * 27;
        bob = 0;
        if (sScenes.signLeft)
            bob = ((sScenes.crowdTicks + i * 3) >> 2) & 1 ? 3 : 0;
        Show_Ellipse(dl, x, SCREEN_H - 6 - bob, 11, 10, 0x101018e0);
        Pack_Rect(dl, x - 15, SCREEN_H - 4, x + 15, SCREEN_H, 0x101018e0);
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

/* A camera at `off` from where it looks, brought closer if a wall is in the way */
static void Scenes_PrevEye(PlayState* play, Vec3f* eye, const Vec3f* at, f32 x, f32 y, f32 z)
{
    static const f32 kTry[] = { 1.f, 0.6f, 0.35f, 0.2f };
    Vec3f e;

    for (int i = 0; i < (int)ARRAY_COUNT(kTry); ++i)
    {
        e.x = at->x + x * kTry[i];
        e.y = at->y + y * kTry[i];
        e.z = at->z + z * kTry[i];
        if (!Show_Blocked(play, at, &e))
            break;
    }
    *eye = e;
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
    int cut;
    int t;
    u32 a;

    cut = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) / CUT_TIME;
    t = (PREV_CUTS * CUT_TIME - sScenes.prevLeft) % CUT_TIME;
    if (cut >= PREV_CUTS)
        return;
    Scenes_Letterbox(dl, 30);
    /* Each cut comes out of black */
    if (t < 5)
        Pack_Rect(dl, 0, 30, SCREEN_W, SCREEN_H - 30, 0x00000000 | (255 - t * 50));
    a = (t < 6) ? t * 40 + 15 : 255;
    if (cut == 0)
        Show_TextCentered(dl, 9, sScenes.prevText[0], 0xffffff00 | a);
    else
        Show_TextCentered(dl, SCREEN_H - 21, sScenes.prevText[cut], 0xffffff00 | a);
}

/*
 * Dramatic Death: an enemy's death in slow motion, with its last words
 */
static void Scenes_Death(PlayState* play, Player* link)
{
    if (sScenes.deathLeft)
    {
        sScenes.deathLeft--;
        Scenes_SlowMotion(play, sScenes.deathLeft);
        return;
    }
    if (!gChaosState.ctrl || !gPackEv.kills)
        return;
    sScenes.deathLeft = DEATH_TIME;
    sScenes.deathLine = Pack_Rand(ARRAY_COUNT(kLastWords));
    sScenes.deathPos = gPackEv.killPos[0];
    PlaySound(SFX_HEAVEN);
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
        Show_Bubble(dl, (int)x, (int)y, kLastWords[sScenes.deathLine], 0xffffffe8, 0x000000ff);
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
    gPackCore->flash(4);
    PlaySound(SFX_HEAVEN);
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

    Show_Mono(255, 150, 210, 110);
    view = Show_View(play);
    view->fovy += Math_SinS((s16)(sScenes.dreamTicks * 0x380)) * 6.f;
    view->up.x += Math_SinS((s16)(sScenes.dreamTicks * 0x240)) * 0.07f;
}

static void Scenes_DrawDream(PlayState* play, Gfx** dl)
{
    for (int i = 0; i < 4; ++i)
    {
        Pack_Rect(dl, 0, i * 8, SCREEN_W, i * 8 + 8, 0xffe0f000 | (0x50 - i * 0x14));
        Pack_Rect(dl, 0, SCREEN_H - i * 8 - 8, SCREEN_W, SCREEN_H - i * 8, 0xffe0f000 | (0x50 - i * 0x14));
        Pack_Rect(dl, i * 8, 32, i * 8 + 8, SCREEN_H - 32, 0xffe0f000 | (0x50 - i * 0x14));
        Pack_Rect(dl, SCREEN_W - i * 8 - 8, 32, SCREEN_W - i * 8, SCREEN_H - 32, 0xffe0f000 | (0x50 - i * 0x14));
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
    if (!gChaosState.ctrl || sScenes.monoUsedCount >= MONO_USED)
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
    pos = sScenes.monoActor->focus.pos;
    pos.y += 25.f;
    if (Pack_Project(play, &pos, &x, &y, &w))
        Show_Bubble(dl, (int)x, (int)y, "Mwahaha!", 0x300030e8, 0xff80ffff);
    Pack_Box(dl, 34, 140, 140, 156, 0x300030e0, 0xffffffff);
    Pack_Text(dl, 42, 142, "THE VILLAIN", 0xff80ffff);
    Show_TextBox(dl, kSpeeches[sScenes.monoSpeech], sScenes.monoChars);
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
    int t;

    t = CLIFF_TIME - sScenes.cliffLeft;
    Pack_Rect(dl, 0, 0, SCREEN_W, SCREEN_H, 0x000000ff);
    if (t > 10)
        Show_BigCentered(dl, 90, "Will Link survive?", 0xffffffff, 2);
    if (t > 40)
        Show_TextCentered(dl, 130, "Find out next time!", 0xc0c0c0ff);
    if (t > 60)
        Show_TextCentered(dl, 200, "TO BE CONTINUED...", 0xffd040ff);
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

    /* The clapperboard: its striped top, then the board */
    for (int i = 0; i < 6; ++i)
        Pack_Rect(dl, 8 + i * 14, 50, 22 + i * 14, 58, (i & 1) ? 0xffffffff : 0x202020ff);
    Pack_Box(dl, 8, 58, 92, 88, 0x202020f0, 0xffffffff);
    Pack_Text(dl, 13, 61, "SCENE 1", 0xffffffff);
    Show_Copy(buf, "TAKE ");
    Show_Number(buf + 5, sScenes.take);
    Pack_Text(dl, 13, 74, buf, 0xffffffff);
    if (sScenes.clapLeft)
    {
        Show_BigCentered(dl, 80, "CUT!", 0xff3030ff, 3);
        Show_TextCentered(dl, 124, sScenes.clapLeft > CLAP_TIME / 2 ? "No no no! From the top!" : "Places, everyone!", 0xffffffff);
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
    int t;
    u32 a;
    int scale;

    t = CREDIT_TIME - sScenes.creditLeft;
    if (t < 10)
        a = t * 25;
    else if (sScenes.creditLeft < 10)
        a = sScenes.creditLeft * 25;
    else
        a = 250;
    big = kCredits[sScenes.credit][1];
    scale = (Pack_TextWidth(big) * 2 <= 300) ? 2 : 1;
    Show_TextCentered(dl, 150, kCredits[sScenes.credit][0], 0xd0d0d000 | a);
    Show_BigCentered(dl, 166, big, 0xffe09000 | a, scale);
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
    for (int side = -1; side <= 1; side += 2)
    {
        K3_Part(K3_CUBE, h, 1000.f, -720.f, side * 330.f, 60.f, 300.f, 420.f, 0x101014ff);
        K3_Part(K3_CUBE, h, 620.f, -800.f, side * 560.f, 760.f, 60.f, 60.f, 0x18181cff);
        K3_Part(K3_CUBE, h, 1035.f, -800.f, side * 240.f, 10.f, 70.f, 90.f, 0xe0e0e8ff);
    }
    K3_Part(K3_CUBE, h, 1010.f, -880.f, 0.f, 80.f, 70.f, 1140.f, 0x18181cff);
}

const ShowPart kShowScenes = {
    Scenes_CanPick,
    Scenes_Start,
    Scenes_End,
    Scenes_Fire,
    Scenes_Update,
    Scenes_NewScene,
    Scenes_PreDraw,
    NULL,
    Scenes_DrawHud,
    Scenes_Busy,
    Scenes_WantsLink,
    Scenes_Limb,
    Scenes_DrawWorld,
};
