/*
 * Fork: Chaos Mode's "Show" packs (see show_local.h): the memes. Press
 * F, Sus, Ight Imma Head Out, UNO Reverse, Only in Ohio, POV, Clickbait and
 * Yeet.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Show/show_local.h"

#define MAX_LEAVERS     16
#define MAX_YEETS       4
#define MAX_BAIT        3
#define CARD_TIME       (3 * FPS / 2)
#define POV_WAIT        (2 * FPS)
#define OHIO_EVERY      (3 * FPS)
#define OHIO_TIME       (4 * FPS)
#define BAIT_EVERY      (3 * FPS)

typedef struct
{
    Actor*  actor;
    Vec3f   home;
    s16     homeYaw;
    u8      cat;
    u8      gone;           /* Out of sight: not drawn until the effect ends */
    void*   draw;
    u16     frames;
}
MemeLeaver;

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    u8      cat;
    u8      frames;
    u8      bomb;
}
MemeYeet;

enum
{
    POV_BOMB,
    POV_SLIP,
    POV_LIGHTNING,
    POV_RUPEES,
    POV_NAP,
    POV_COUNT,
};

enum
{
    OHIO_NONE,
    OHIO_POT,
    OHIO_BACKWARD,
    OHIO_FLIP,
    OHIO_GREEN,
};

static const char* const kPovText[POV_COUNT] = {
    "POV: you're about to get blown up",
    "POV: you're about to slip",
    "POV: you're about to get struck by lightning",
    "POV: you're about to lose your rupees",
    "POV: you're about to take a nap",
};

static const char* const kOhioText[] = {
    "",
    "that pot is just leaving",
    "bro is walking backwards",
    "he's upside down. normal day",
    "the air is green today",
};

static const u16 kPressButtons[] = { A_BUTTON, B_BUTTON, Z_TRIG, R_TRIG, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
static const char* const kPressNames[] = { ART_A, ART_B, ART_Z, ART_R, ART_CLEFT, ART_CDOWN, ART_CRIGHT };

static struct
{
    /* Press F */
    u8          fWait;
    u8          fButton;
    u16         fPaid;
    Vec3f       fPos;
    /* Sus */
    Actor*      sus;
    u8          susCat;
    Vec3f       susHome;
    s16         susHomeYaw;
    u8          susBack;
    u8          susWait;
    u8          susRescan;
    /* Ight Imma Head Out */
    MemeLeaver  leavers[MAX_LEAVERS];
    u8          leaverCount;
    u8          leaveScan;
    u8          leaveTalk;
    /* UNO Reverse */
    u8          card;
    /* Only in Ohio */
    u16         ohioWait;
    u8          ohio;
    u16         ohioLeft;
    Actor*      ohioActor;
    u8          ohioCat;
    Vec3f       ohioHome;
    s16         ohioYaw;
    Vec3f       ohioSavePos;
    Vec3s       ohioSaveRot;
    u8          ohioSaved;
    /* POV */
    u8          pov;
    u8          povLeft;
    u8          povNap;
    /* Clickbait */
    Actor*      bait[MAX_BAIT];
    u8          baitCat[MAX_BAIT];
    Vec3f       baitPos[MAX_BAIT];
    u8          baitCount;
    u8          baitWait;
    /* Yeet */
    Actor*      lastHeld;
    MemeYeet    yeets[MAX_YEETS];
}
sMemes;

static Input* Memes_Input(PlayState* play)
{
    return &play->state.input[0];
}

/*
 * Press F
 */
static void Memes_PressF(PlayState* play, Player* link)
{
    Input* input;

    input = Memes_Input(play);
    if (!sMemes.fWait)
    {
        if (gChaosState.ctrl && gPackEv.kills && !Pack_Taken())
        {
            sMemes.fWait = 1;
            sMemes.fButton = Pack_Rand(ARRAY_COUNT(kPressButtons));
            sMemes.fPos = gPackEv.killPos[0];
            PlaySound(NA_SE_SY_ERROR);
        }
        return;
    }
    if (input->press.button & kPressButtons[sMemes.fButton])
    {
        sMemes.fWait = 0;
        if (sMemes.fPaid < 999)
            sMemes.fPaid++;
        Pack_FloatText(&sMemes.fPos, "F", 0xffffffff, 1);
        PlaySound(SFX_DECIDE);
    }
    Show_Stop(play, input);
}

static void Memes_DrawPressF(PlayState* play, Gfx** dl)
{
    char buf[32];

    if (sMemes.fWait)
    {
        /* A somber card over a darkened screen */
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00000050);
        Art_Vignette(dl, 0.5f, 0x000000c0);
        Art_Board(dl, ART_WEAVE, 40, 78, 280, 154, 0x343440f4, 0x0c0c12f4, 0xc0c0d0ff);
        /* A gravestone's soft light, two candles */
        for (int i = -1; i <= 1; i += 2)
        {
            Art_Glow(dl, 160 + i * 104, 104, 20 + (gChaosState.ticks & 3), 0xffa04070);
            Art_Panel(dl, 157 + i * 104, 110, 163 + i * 104, 130, 0xfff8e8ff, 0xc8b898ff, 0);
            Art_Icon(dl, ART_FLAME, 160 + i * 104, 104, 7, 0xffc050ff);
        }
        Show_TextCentered(dl, 90, "An enemy has fallen.", 0xd0d0d8ff);
        Show_Copy(buf, "Press ");
        Show_Cat(buf, kPressNames[sMemes.fButton]);
        Show_Cat(buf, " to pay respects");
        Art_Text(dl, (SCREEN_W - Art_TextWidth(buf, 15.f)) * 0.5f, 118, buf, 0xffffffff, 15.f, ART_SHADOW);
    }
    if (sMemes.fPaid)
    {
        Show_Copy(buf, "Respects paid: ");
        Show_Number(buf + 15, sMemes.fPaid);
        Art_Glow(dl, 40, 230, 50, 0x00000090);
        Art_Text(dl, 8, 225, buf, 0xd0d0d8ff, 12.f, ART_SHADOW);
    }
}

/*
 * Sus
 */
static int Memes_SusOk(PlayState* play)
{
    return sMemes.sus && Show_ActorOk(play, sMemes.sus, sMemes.susCat);
}

static Actor* Memes_Pick(PlayState* play, Player* link, f32 range, u8* cat, int people)
{
    Actor* list[12];
    u8 cats[12];
    int n;

    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < 12; a = a->next)
    {
        if (Pack_LiveEnemy(a) && a->draw && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < range)
        {
            cats[n] = ACTORCAT_ENEMY;
            list[n++] = a;
        }
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; people && a && n < 12; a = a->next)
    {
        if (Pack_Person(a) && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < range)
        {
            cats[n] = ACTORCAT_NPC;
            list[n++] = a;
        }
    }
    if (!n)
        return NULL;
    n = Pack_Rand(n);
    *cat = cats[n];
    return list[n];
}

static void Memes_SusLetGo(PlayState* play)
{
    if (!Memes_SusOk(play))
        return;
    sMemes.sus->freezeTimer = 0;
    if (sMemes.susCat == ACTORCAT_NPC)
    {
        sMemes.sus->world.pos = sMemes.susHome;
        sMemes.sus->prevPos = sMemes.susHome;
        sMemes.sus->shape.rot.y = sMemes.sus->world.rot.y = sMemes.susHomeYaw;
    }
}

static void Memes_Sus(PlayState* play, Player* link)
{
    Actor* a;
    s16 toSus;
    s16 diff;
    f32 d;
    int watched;

    if (!gChaosState.ctrl)
        return;
    if (!Memes_SusOk(play))
    {
        sMemes.sus = NULL;
        if (sMemes.susRescan)
        {
            sMemes.susRescan--;
            return;
        }
        sMemes.susRescan = FPS;
        a = Memes_Pick(play, link, 1000.f, &sMemes.susCat, 1);
        if (!a)
            return;
        sMemes.sus = a;
        sMemes.susHome = a->world.pos;
        sMemes.susHomeYaw = a->shape.rot.y;
        sMemes.susBack = 0;
        sMemes.susWait = FPS;
    }
    a = sMemes.sus;
    Show_Hold(a);
    d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
    toSus = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
    diff = toSus - link->actor.shape.rot.y;
    watched = (ABS(diff) < 0x3400) && d < 1500.f;
    a->shape.rot.y = a->world.rot.y = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
    if (sMemes.susWait)
        sMemes.susWait--;

    if (sMemes.susBack)
    {
        /* Backs off after a stab */
        sMemes.susBack--;
        Vec3f away = a->world.pos;
        away.x += (a->world.pos.x - link->actor.world.pos.x);
        away.z += (a->world.pos.z - link->actor.world.pos.z);
        Show_StepToward(play, a, &away, 4.f);
        return;
    }
    if (watched)
        return;
    Show_StepToward(play, a, &link->actor.world.pos, (d < 250.f) ? 4.5f : 2.5f);
    if (d < 45.f && !sMemes.susWait)
    {
        Pack_Hurt(play, link, HALF_HEART, 0);
        Actor_PlaySfx(&link->actor, SFX_STRIKE);
        Pack_FloatText(&link->actor.focus.pos, "STAB", 0xff3030ff, 1);
        sMemes.susBack = 2 * FPS;
        sMemes.susWait = 3 * FPS;
    }
}

static void Memes_DrawSus(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    if (!Memes_SusOk(play))
        return;
    pos = sMemes.sus->focus.pos;
    pos.y += 30.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    /* A red tag pointing at it, swinging a little */
    y += Math_SinS((s16)(gChaosState.ticks * 0x600)) * 1.5f;
    Art_Glow(dl, x, y - 2, 34, 0xff202070);
    Art_Triangle(dl, x, y + 15, 7, -9, 0xffffffff);
    Art_Panel(dl, x - 21, y - 13, x + 21, y + 8, 0xff5848ff, 0x981010ff, 0xffffffff);
    Art_Triangle(dl, x, y + 13, 5, -8, 0x981010ff);
    Art_Mark(dl, x, y - 2.5f, "SUS", 0xffffffff, 16.f, ART_TITLE);
}

/*
 * Ight Imma Head Out
 */
static void Memes_LeaveAdd(PlayState* play, Player* link, Actor* a, u8 cat)
{
    MemeLeaver* l;

    for (int i = 0; i < sMemes.leaverCount; ++i)
    {
        if (sMemes.leavers[i].actor == a)
            return;
    }
    if (sMemes.leaverCount >= MAX_LEAVERS || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 1200.f)
        return;
    l = &sMemes.leavers[sMemes.leaverCount++];
    l->actor = a;
    l->cat = cat;
    l->home = a->world.pos;
    l->homeYaw = a->shape.rot.y;
    l->gone = 0;
    l->draw = (void*)a->draw;
    l->frames = 0;
}

static void Memes_LeaveRestore(PlayState* play)
{
    MemeLeaver* l;

    for (int i = 0; i < sMemes.leaverCount; ++i)
    {
        l = &sMemes.leavers[i];
        if (!Show_ActorOk(play, l->actor, l->cat))
            continue;
        if (l->gone)
            l->actor->draw = (ActorFunc)l->draw;
        l->actor->freezeTimer = 0;
        if (l->cat == ACTORCAT_NPC)
        {
            l->actor->world.pos = l->home;
            l->actor->prevPos = l->home;
            l->actor->shape.rot.y = l->actor->world.rot.y = l->homeYaw;
        }
    }
    sMemes.leaverCount = 0;
}

static void Memes_HeadOut(PlayState* play, Player* link)
{
    MemeLeaver* l;
    Vec3f to;
    Vec3f before;
    s16 yaw;
    int n;

    if (!gChaosState.ctrl)
        return;
    if (sMemes.leaveScan)
        sMemes.leaveScan--;
    else
    {
        sMemes.leaveScan = FPS;
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (Pack_LiveEnemy(a) && a->draw)
                Memes_LeaveAdd(play, link, a, ACTORCAT_ENEMY);
        }
        for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
        {
            if (Pack_Person(a))
                Memes_LeaveAdd(play, link, a, ACTORCAT_NPC);
        }
    }
    if (sMemes.leaveTalk)
        sMemes.leaveTalk--;

    n = 0;
    for (int i = 0; i < sMemes.leaverCount; ++i)
    {
        l = &sMemes.leavers[i];
        if (!Show_ActorOk(play, l->actor, l->cat))
            continue;
        if (l->frames < 0xffff)
            l->frames++;
        if (l->actor->freezeTimer < 2)
            l->actor->freezeTimer = 2;
        if (!l->gone)
        {
            /* Away from Link, or to one side when a wall is in the way */
            yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &l->actor->world.pos);
            if ((l->frames / (2 * FPS)) & 1)
                yaw += (i & 1) ? 0x4000 : -0x4000;
            to = l->actor->world.pos;
            to.x += 100.f * Math_SinS(yaw);
            to.z += 100.f * Math_CosS(yaw);
            before = l->actor->world.pos;
            Show_StepToward(play, l->actor, &to, 2.5f);
            if (before.x != l->actor->world.pos.x || before.z != l->actor->world.pos.z)
                l->actor->shape.rot.y = l->actor->world.rot.y = yaw;
            if (Show_Outside(play, &l->actor->focus.pos, 20.f) && Math_Vec3f_DistXZ(&l->actor->world.pos, &link->actor.world.pos) > 250.f)
            {
                l->gone = 1;
                l->draw = (void*)l->actor->draw;
                l->actor->draw = NULL;
            }
        }
        sMemes.leavers[n++] = *l;
    }
    sMemes.leaverCount = n;
}

static void Memes_DrawHeadOut(PlayState* play, Gfx** dl)
{
    MemeLeaver* l;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    if (!sMemes.leaveTalk)
        return;
    for (int i = 0; i < sMemes.leaverCount && i < 4; ++i)
    {
        l = &sMemes.leavers[i];
        if (l->gone || !Show_ActorOk(play, l->actor, l->cat))
            continue;
        pos = l->actor->focus.pos;
        pos.y += 20.f;
        if (Pack_Project(play, &pos, &x, &y, &w))
            Art_Bubble(dl, x, y, "ight imma head out", 0xffffffe0, 0x202020ff);
    }
}

/*
 * UNO Reverse
 */
static void Memes_Uno(PlayState* play, Player* link)
{
    Actor* attacker;
    Actor* target;

    if (!gChaosState.ctrl || !Show_HitPending(link))
        return;
    attacker = link->cylinder.base.ac;
    target = NULL;
    if (attacker && Show_EnemyOk(play, attacker) && Pack_LiveEnemy(attacker))
        target = attacker;
    else
        target = Show_NearestEnemy(play, &link->actor.world.pos, 400.f);
    Show_CancelHit(link);
    if (target)
        Show_Defeat(play, target, ARROW_LIGHT);
    sMemes.card = CARD_TIME;
    PlaySound(NA_SE_SY_TRE_BOX_APPEAR);
    Pack_End(CHAOS_UNO_REVERSE);
}

static void Memes_DrawCard(PlayState* play, Gfx** dl)
{
    int t;
    int half;
    int cx;
    int ax;

    if (!sMemes.card)
        return;
    t = CARD_TIME - sMemes.card;
    cx = SCREEN_W / 2;
    half = (int)(40.f * fabsf(Math_CosS((s16)(t * 0x500))));
    if (half < 3)
        half = 3;
    /* A white card with a red face, turning */
    Art_Glow(dl, cx, 120, 90, 0xffe02040);
    Art_Panel(dl, cx - half - 4, 56, cx + half + 4, 184, 0xffffffff, 0xd8d8e0ff, 0x505050ff);
    Art_Panel(dl, cx - half, 60, cx + half, 180, 0xff4838ff, 0xa81010ff, 0);
    if (half > 24)
    {
        /* The tilted white oval and the two arrows turning back on each other */
        Art_Oval(dl, cx + 1, 122, half - 7, 47, 0x70080880);
        Art_Oval(dl, cx, 120, half - 8, 46, 0xffffffff);
        Art_Glow(dl, cx, 150, half - 12, 0xc0a8b060);
        ax = (half - 8) * 2 / 5;
        Show_Arrow(dl, cx - ax, 148, cx - ax, 96, 5, 0xe02020ff);
        Show_Arrow(dl, cx + ax, 92, cx + ax, 144, 5, 0xe02020ff);
        Art_Text(dl, cx - half + 4, 63, "UNO", 0xffe020ff, 12.f, ART_TITLE);
        Art_Text(dl, cx + half - 4 - Art_TextWidth("UNO", 12.f), 165, "UNO", 0xffe020ff, 12.f, ART_TITLE);
    }
    /* The light slides over it as it turns */
    Art_Taper(dl, cx - half * 0.4f + (t * 5 % 60) * half / 60.f, 60, half * 0.16f, half * 0.16f, 120, -half * 0.35f, 0xffffff60, 0xffffff10);
    Show_BigCentered(dl, 190, "UNO REVERSE", 0xffe020ff, 2);
}

/*
 * Only in Ohio
 */
static int Memes_OhioOk(PlayState* play)
{
    return sMemes.ohioActor && Show_ActorOk(play, sMemes.ohioActor, sMemes.ohioCat);
}

static void Memes_OhioStop(PlayState* play)
{
    if (sMemes.ohio == OHIO_BACKWARD && Memes_OhioOk(play))
    {
        sMemes.ohioActor->world.pos = sMemes.ohioHome;
        sMemes.ohioActor->prevPos = sMemes.ohioHome;
        sMemes.ohioActor->shape.rot.y = sMemes.ohioActor->world.rot.y = sMemes.ohioYaw;
        sMemes.ohioActor->freezeTimer = 0;
    }
    if (sMemes.ohio == OHIO_POT && Memes_OhioOk(play))
        sMemes.ohioActor->gravity = -1.f;
    sMemes.ohio = OHIO_NONE;
    sMemes.ohioActor = NULL;
}

static Actor* Memes_FindPot(PlayState* play, Player* link)
{
    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id == ACTOR_OBJ_TSUBO && a->update && a != link->heldActor
            && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < 700.f)
            return a;
    }
    return NULL;
}

static void Memes_OhioStart(PlayState* play, Player* link)
{
    Actor* a;
    u8 kinds[4];
    u8 cat;
    int n;

    n = 0;
    if (Memes_FindPot(play, link))
        kinds[n++] = OHIO_POT;
    if (Pack_PeopleCount(play))
        kinds[n++] = OHIO_BACKWARD;
    if (Pack_EnemyCount(play))
        kinds[n++] = OHIO_FLIP;
    kinds[n++] = OHIO_GREEN;
    sMemes.ohio = kinds[Pack_Rand(n)];
    sMemes.ohioLeft = OHIO_TIME;
    sMemes.ohioActor = NULL;
    switch (sMemes.ohio)
    {
    case OHIO_POT:
        a = Memes_FindPot(play, link);
        sMemes.ohioActor = a;
        sMemes.ohioCat = a->category;
        break;
    case OHIO_BACKWARD:
        a = Memes_Pick(play, link, 900.f, &cat, 1);
        if (!a || cat != ACTORCAT_NPC)
        {
            sMemes.ohio = OHIO_GREEN;
            break;
        }
        sMemes.ohioActor = a;
        sMemes.ohioCat = cat;
        sMemes.ohioHome = a->world.pos;
        sMemes.ohioYaw = a->shape.rot.y;
        break;
    case OHIO_FLIP:
        a = Memes_Pick(play, link, 900.f, &cat, 0);
        if (!a)
        {
            sMemes.ohio = OHIO_GREEN;
            break;
        }
        sMemes.ohioActor = a;
        sMemes.ohioCat = cat;
        break;
    }
    PlaySound(SFX_GHOST);
}

static void Memes_Ohio(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f to;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    if (sMemes.ohio == OHIO_NONE)
    {
        if (sMemes.ohioWait)
            sMemes.ohioWait--;
        else
        {
            Memes_OhioStart(play, link);
            sMemes.ohioWait = OHIO_EVERY + Pack_Rand(2 * FPS);
        }
        return;
    }
    if (sMemes.ohioLeft)
        sMemes.ohioLeft--;
    if (!sMemes.ohioLeft || (sMemes.ohioActor && !Memes_OhioOk(play)))
    {
        Memes_OhioStop(play);
        return;
    }
    a = sMemes.ohioActor;
    switch (sMemes.ohio)
    {
    case OHIO_POT:
        /* Up and away it drifts, then it drops */
        a->gravity = 0.f;
        a->velocity.y = 0.f;
        a->world.pos.y += 1.2f;
        a->world.pos.x += 0.6f * Math_SinS((s16)(gChaosState.ticks * 0x400));
        break;
    case OHIO_BACKWARD:
        /* Back it moonwalks, facing the same way, and back again */
        Show_Hold(a);
        yaw = sMemes.ohioYaw + 0x8000;
        to = a->world.pos;
        if (sMemes.ohioLeft > OHIO_TIME / 2)
        {
            to.x += 50.f * Math_SinS(yaw);
            to.z += 50.f * Math_CosS(yaw);
        }
        else
            to = sMemes.ohioHome;
        Show_StepToward(play, a, &to, 1.5f);
        a->shape.rot.y = a->world.rot.y = sMemes.ohioYaw;
        break;
    }
}

static void Memes_OhioPreDraw(PlayState* play)
{
    Actor* a;
    f32 height;

    if (sMemes.povLeft)
        Pack_FullScreen(play);
    sMemes.ohioSaved = 0;
    if (!Pack_Running(CHAOS_ONLY_IN_OHIO))
        return;
    if (sMemes.ohio == OHIO_GREEN)
        Pack_Mono(0x5aff5a96, 0);
    if (sMemes.ohio != OHIO_FLIP || !Memes_OhioOk(play))
        return;
    a = sMemes.ohioActor;
    sMemes.ohioSavePos = a->world.pos;
    sMemes.ohioSaveRot = a->shape.rot;
    sMemes.ohioSaved = 1;
    height = a->focus.pos.y - a->world.pos.y;
    if (height < 10.f || height > 200.f)
        height = 40.f;
    a->world.pos.y += height * 1.4f;
    a->shape.rot.z += 0x8000;
}

static void Memes_OhioPostDraw(PlayState* play)
{
    if (!sMemes.ohioSaved)
        return;
    sMemes.ohioSaved = 0;
    if (!Memes_OhioOk(play))
        return;
    sMemes.ohioActor->world.pos = sMemes.ohioSavePos;
    sMemes.ohioActor->shape.rot = sMemes.ohioSaveRot;
}

static void Memes_DrawOhio(PlayState* play, Gfx** dl)
{
    f32 w;
    f32 w2;

    w = Art_TextWidth("Only in Ohio", TEXT_SIZE);
    if (sMemes.ohio != OHIO_NONE)
    {
        w2 = Art_TextWidth(kOhioText[sMemes.ohio], TEXT_SIZE);
        w = w2 > w ? w2 : w;
    }
    Art_Panel(dl, (SCREEN_W - w) * 0.5f - 10, 184, (SCREEN_W + w) * 0.5f + 10, sMemes.ohio != OHIO_NONE ? 224 : 206, 0x282830d0, 0x000000d8, 0xffffff90);
    Show_TextCentered(dl, 189, "Only in Ohio", 0xffffffff);
    if (sMemes.ohio != OHIO_NONE)
        Show_TextCentered(dl, 207, kOhioText[sMemes.ohio], 0xffff80ff);
}

/*
 * POV
 */
static int Memes_PovFire(PlayState* play, Player* link)
{
    u8 kinds[POV_COUNT];
    int n;

    n = 0;
    kinds[n++] = POV_BOMB;
    kinds[n++] = POV_LIGHTNING;
    kinds[n++] = POV_NAP;
    if (Pack_Standing(link))
        kinds[n++] = POV_SLIP;
    if (gSave.info.playerData.rupees >= 10)
        kinds[n++] = POV_RUPEES;
    sMemes.pov = kinds[Pack_Rand(n)];
    sMemes.povLeft = POV_WAIT;
    PlaySound(SFX_TARGET);
    return 1;
}

static void Memes_Pov(PlayState* play, Player* link)
{
    s16 lost;
    char buf[8];

    if (sMemes.povNap)
    {
        sMemes.povNap--;
        Show_Stop(play, Memes_Input(play));
        if ((sMemes.povNap % 20) == 0)
            Pack_FloatText(&link->actor.focus.pos, "Zzz", 0xc0c0ffff, 0);
        return;
    }
    if (!sMemes.povLeft || !gChaosState.ctrl)
        return;
    sMemes.povLeft--;
    if (sMemes.povLeft)
        return;
    switch (sMemes.pov)
    {
    case POV_BOMB:
        Pack_Explode(play, &link->actor.world.pos);
        break;
    case POV_SLIP:
        Pack_Trip(play, link);
        break;
    case POV_LIGHTNING:
        ChaosBase_Flash(6);
        PlaySound(NA_SE_EV_LIGHTNING);
        Pack_Hurt(play, link, ONE_HEART, 1);
        break;
    case POV_RUPEES:
        lost = gSave.info.playerData.rupees * 3 / 10;
        if (lost < 1)
            lost = 1;
        Pack_AddRupees(-lost);
        buf[0] = '-';
        Show_Number(buf + 1, lost);
        Pack_FloatText(&link->actor.focus.pos, buf, 0xff4040ff, 1);
        PlaySound(SFX_RUPEE_COUNT);
        break;
    case POV_NAP:
        sMemes.povNap = 3 * FPS;
        break;
    }
}

static void Memes_DrawPov(PlayState* play, Gfx** dl)
{
    const char* text;
    f32 size;

    if (!sMemes.povLeft)
        return;
    text = kPovText[sMemes.pov];
    Art_Gradient(dl, 0, 20, SCREEN_W, 48, 0x00000000, 0x000000a0);
    size = Art_TextWidth(text, 15.f);
    size = size > 304.f ? 15.f * 304.f / size : 15.f;
    Art_Text(dl, (SCREEN_W - Art_TextWidth(text, size)) * 0.5f, 27, text, 0xffffffff, size, ART_TITLE);
}

/*
 * Clickbait
 */
static void Memes_BaitPick(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_NPC, ACTORCAT_ENEMY, ACTORCAT_CHEST, ACTORCAT_MISC, ACTORCAT_BG };
    Actor* list[16];
    u8 cats[16];
    int n;
    int k;

    n = 0;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        for (Actor* a = play->actorCtx.actors[kCats[c]].first; a && n < 16; a = a->next)
        {
            if (!a->update || !a->draw || Show_Outside(play, &a->focus.pos, -20.f))
                continue;
            cats[n] = kCats[c];
            list[n++] = a;
        }
    }
    sMemes.baitCount = 0;
    for (int i = 0; i < MAX_BAIT; ++i)
    {
        if (n)
        {
            k = Pack_Rand(n);
            sMemes.bait[i] = list[k];
            sMemes.baitCat[i] = cats[k];
            list[k] = list[--n];
            cats[k] = cats[n];
        }
        else
        {
            /* Somewhere on the floor ahead */
            sMemes.bait[i] = NULL;
            sMemes.baitPos[i] = link->actor.world.pos;
            sMemes.baitPos[i].x += Pack_RandF(-200.f, 200.f) + 200.f * Math_SinS(link->actor.shape.rot.y);
            sMemes.baitPos[i].z += Pack_RandF(-200.f, 200.f) + 200.f * Math_CosS(link->actor.shape.rot.y);
        }
        sMemes.baitCount++;
    }
}

static void Memes_Clickbait(PlayState* play, Player* link)
{
    if (sMemes.baitWait)
        sMemes.baitWait--;
    if (!sMemes.baitWait)
    {
        sMemes.baitWait = BAIT_EVERY;
        Memes_BaitPick(play, link);
        PlaySound(SFX_STAR);
    }
    for (int i = 0; i < sMemes.baitCount; ++i)
    {
        if (sMemes.bait[i])
        {
            if (Show_ActorOk(play, sMemes.bait[i], sMemes.baitCat[i]))
                sMemes.baitPos[i] = sMemes.bait[i]->focus.pos;
            else
                sMemes.bait[i] = NULL;
        }
    }
}

static void Memes_DrawClickbait(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    f32 pulse;
    int r;
    int side;

    pulse = 0.5f + 0.5f * Math_SinS((s16)(gChaosState.ticks * 0xc00));
    for (int i = 0; i < sMemes.baitCount; ++i)
    {
        if (!Pack_Project(play, &sMemes.baitPos[i], &x, &y, &w))
            continue;
        r = Show_Pixels(30.f, w);
        if (r < 10)
            r = 10;
        if (r > 50)
            r = 50;
        /* The red circle, glowing, and a big arrow from up and to the side */
        Art_Glow(dl, x, y, r + 14, (0xff2020u << 8) | (u32)(40 + 50 * pulse));
        Art_Ring(dl, x + 1, y + 2, r, 4, 0x00000060);
        Art_Ring(dl, x, y, r, 4, 0xff1818ff);
        side = (i & 1) ? 1 : -1;
        Show_Arrow(dl, (int)x + side * (r + 40), (int)y - r - 34, (int)x + side * (r / 2 + 2), (int)y - r / 2 - 2, 4, 0xff1818ff);
    }
    /* The title, as thumbnails do it: big, yellow, a thick black edge; on the
     * left, clear of the buttons */
    Art_Text(dl, 12, 90, "YOU WON'T", 0xffe020ff, 22.f, ART_TITLE);
    Art_Text(dl, 12, 114, "BELIEVE THIS", 0xffe020ff, 22.f, ART_TITLE);
    /* His shocked face in the corner */
    Art_Panel(dl, 241, 147, 313, 219, 0xff5040ff, 0xc00808ff, 0xffffffff);
    Art_Gradient(dl, 246, 152, 308, 214, 0xb8e8ffff, 0x3070d8ff);
    Art_Flow(dl, ART_DOTS, 246, 152, 308, 214, 0.f, 0.f, 0.8f, 0xffffff40);
    Art_Glow(dl, 277, 186, 34, 0xfff8c0c0);
    Show_Face(dl, 277, 186, 40, FACE_SHOCK);
    Art_Text(dl, 277 - Art_TextWidth("(GONE WRONG)", 11.f) * 0.5f, 220, "(GONE WRONG)", 0xff4040ff, 11.f, ART_TITLE);
}

/*
 * Yeet
 */
static void Memes_Yeet(PlayState* play, Player* link)
{
    Actor* last;
    MemeYeet* y;

    last = sMemes.lastHeld;
    sMemes.lastHeld = link->heldActor;
    if (last && last != link->heldActor && Show_ActorOk(play, last, last->category) && last->speed > 1.f)
    {
        for (int i = 0; i < MAX_YEETS; ++i)
        {
            y = &sMemes.yeets[i];
            if (y->actor)
                continue;
            y->actor = last;
            y->cat = last->category;
            y->pos = last->world.pos;
            y->frames = 0;
            y->bomb = (last->id == ACTOR_EN_BOM);
            last->speed *= 5.f;
            if (last->speed > 45.f)
                last->speed = 45.f;
            last->velocity.y = (last->velocity.y > 4.f ? last->velocity.y : 4.f) * 1.4f;
            Pack_FloatText(&link->actor.focus.pos, "YEET!", 0xffe020ff, 1);
            Pack_Voice(link, VOICE_ATTACK);
            break;
        }
    }
    for (int i = 0; i < MAX_YEETS; ++i)
    {
        y = &sMemes.yeets[i];
        if (!y->actor)
            continue;
        if (!Show_ActorOk(play, y->actor, y->cat))
        {
            Pack_Explode(play, &y->pos);
            y->actor = NULL;
            continue;
        }
        y->pos = y->actor->world.pos;
        y->frames++;
        if ((y->frames > 4 && (y->actor->bgCheckFlags & (BGCHECKFLAG_GROUND | BGCHECKFLAG_WALL))) || y->frames > 3 * FPS)
        {
            Pack_Explode(play, &y->pos);
            if (y->bomb)
                Actor_Kill(y->actor);
            y->actor = NULL;
        }
    }
}

/*
 * The hooks
 */
static int Memes_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SUS:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    case CHAOS_HEAD_OUT:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    }
    return 1;
}

static void Memes_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_PRESS_F:
        sMemes.fWait = 0;
        sMemes.fPaid = 0;
        break;
    case CHAOS_SUS:
        sMemes.sus = NULL;
        sMemes.susRescan = 0;
        break;
    case CHAOS_HEAD_OUT:
        sMemes.leaverCount = 0;
        sMemes.leaveScan = 0;
        sMemes.leaveTalk = 2 * FPS;
        break;
    case CHAOS_ONLY_IN_OHIO:
        sMemes.ohio = OHIO_NONE;
        sMemes.ohioWait = FPS;
        break;
    case CHAOS_CLICKBAIT:
        sMemes.baitWait = 0;
        sMemes.baitCount = 0;
        break;
    case CHAOS_YEET:
        sMemes.lastHeld = NULL;
        for (int i = 0; i < MAX_YEETS; ++i)
            sMemes.yeets[i].actor = NULL;
        break;
    }
}

static void Memes_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_PRESS_F:
        sMemes.fWait = 0;
        sMemes.fPaid = 0;
        break;
    case CHAOS_SUS:
        Memes_SusLetGo(play);
        sMemes.sus = NULL;
        break;
    case CHAOS_HEAD_OUT:
        Memes_LeaveRestore(play);
        break;
    case CHAOS_ONLY_IN_OHIO:
        Memes_OhioStop(play);
        break;
    case CHAOS_CLICKBAIT:
        sMemes.baitCount = 0;
        break;
    }
}

static int Memes_Fire(PlayState* play, Player* link, int effect)
{
    if (effect == CHAOS_POV)
        return Memes_PovFire(play, link);
    return -1;
}

static void Memes_Update(PlayState* play, Player* link)
{
    if (sMemes.card)
        sMemes.card--;
    if (Pack_Running(CHAOS_PRESS_F))
        Memes_PressF(play, link);
    if (Pack_Running(CHAOS_SUS))
        Memes_Sus(play, link);
    if (Pack_Running(CHAOS_HEAD_OUT))
        Memes_HeadOut(play, link);
    if (Pack_Running(CHAOS_UNO_REVERSE))
        Memes_Uno(play, link);
    if (Pack_Running(CHAOS_ONLY_IN_OHIO))
        Memes_Ohio(play, link);
    if (sMemes.povLeft || sMemes.povNap)
        Memes_Pov(play, link);
    if (Pack_Running(CHAOS_CLICKBAIT))
        Memes_Clickbait(play, link);
    if (Pack_Running(CHAOS_YEET))
        Memes_Yeet(play, link);
}

static void Memes_NewScene(void)
{
    sMemes.fWait = 0;
    sMemes.sus = NULL;
    sMemes.leaverCount = 0;
    sMemes.ohio = OHIO_NONE;
    sMemes.ohioActor = NULL;
    sMemes.ohioSaved = 0;
    sMemes.povLeft = 0;
    sMemes.povNap = 0;
    sMemes.baitCount = 0;
    sMemes.baitWait = 0;
    sMemes.lastHeld = NULL;
    for (int i = 0; i < MAX_YEETS; ++i)
        sMemes.yeets[i].actor = NULL;
}

static void Memes_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_CLICKBAIT))
        Memes_DrawClickbait(play, dl);
    if (Pack_Running(CHAOS_SUS))
        Memes_DrawSus(play, dl);
    if (Pack_Running(CHAOS_HEAD_OUT))
        Memes_DrawHeadOut(play, dl);
    if (Pack_Running(CHAOS_ONLY_IN_OHIO))
        Memes_DrawOhio(play, dl);
    Memes_DrawPov(play, dl);
    Memes_DrawCard(play, dl);
    if (Pack_Running(CHAOS_PRESS_F))
        Memes_DrawPressF(play, dl);
}

static int Memes_Busy(void)
{
    return sMemes.card || sMemes.povLeft || sMemes.povNap;
}

const ChaosPart kShowMemes = {
    .canPick  = Memes_CanPick,
    .start    = Memes_Start,
    .fire     = Memes_Fire,
    .busy     = Memes_Busy,
    .end      = Memes_End,
    .update   = Memes_Update,
    .newScene = Memes_NewScene,
    .preDraw  = Memes_OhioPreDraw,
    .postDraw = Memes_OhioPostDraw,
    .drawHud  = Memes_DrawHud,
};
