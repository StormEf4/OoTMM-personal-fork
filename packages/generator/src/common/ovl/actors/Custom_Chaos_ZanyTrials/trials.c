/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): a
 * bad end is certain. Two Buttons, Order in the Court and Wheel of
 * Misfortune. What the buttons and the wheel do to him is one list of awful
 * things, which go on after the effect that brought them.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif

#define NO_SWORD        (30 * FPS)
#define BACKWARDS       (20 * FPS)
#define PIANO_FROM      430.f
#define BOMB_RAIN       12
#define CHOICE_TIME     (5 * FPS)
#define SLIDE           10              /* Frames the desk or the wheel takes onto the screen */
#define PIXELS          1.65f           /* A unit of theirs there */
#define SPIN_WAIT       (4 * FPS)       /* The wheel: then it spins without him */
#define SPIN_TIME       (5 * FPS)
#define JURORS          5
#define VOTE_TIME       15
#define PLEA_TIME       (10 * FPS)
#define JAIL_TIME       (15 * FPS)
#define JAIL_ROOM       26.f

/* The awful things; the first four are the wheel's */
enum { BAD_RUPEES, BAD_HEARTS, BAD_SWORD, BAD_FIRE, BAD_ICE, BAD_SPACE, BAD_ENTRANCE, BAD_PIANO, BAD_BOMBS, BAD_BACKWARDS, BADS };

static const char* const kBadNames[BADS][2] = {
    { "LOSE HALF", "YOUR RUPEES" },
    { "LOSE", "2 HEARTS" },
    { "NO SWORD", "FOR 30 SECONDS" },
    { "CATCH", "FIRE" },
    { "FREEZE", "SOLID" },
    { "GO TO", "SPACE" },
    { "BACK TO", "THE ENTRANCE" },
    { "PIANO ON", "YOUR HEAD" },
    { "IT RAINS", "BOMBS" },
    { "WALK", "BACKWARDS" },
};

enum { SHOW_NONE, SHOW_IN, SHOW_WAIT, SHOW_GOES, SHOW_DONE, SHOW_OUT };
enum { COURT_NONE, COURT_OPENS, COURT_CHARGE, COURT_PLEA, COURT_PAYS, COURT_JURY, COURT_VERDICT, COURT_JAIL };

static struct
{
    u16         frames;
    WildView    view;
    /* The awful things */
    u8          next[2];        /* + 1: about to happen */
    u8          nextWait;
    u16         noSword;
    u16         backwards;
    u8          bombs;
    u8          pianoOn;
    f32         piano;          /* How high above him */
    Vec3f       pianoAt;
    u8          swordFlies;
    Vec3f       swordAt;
    void*       swordObj;
    u32         swordDl;
    f32         swordHalf;
    /* Two Buttons */
    u8          desk;
    u16         deskTime;
    u8          choice[2];
    f32         hand;           /* Over which one: 0 to 1 */
    u8          side;
    u8          both;
    /* Wheel of Misfortune */
    u8          wheel;
    u16         wheelTime;
    f32         angle;          /* Of a full turn 65536 */
    f32         from;
    f32         to;
    int         peg;
    u8          bad;
    u8          bump;
    /* Order in the Court */
    u8          court;
    u16         courtTime;
    Vec3f       at;
    s16         yaw;
    u16         pots;
    s16         fine;
    u8          votes;          /* A bit each: guilty */
    u8          guilty;
    u8          silent;         /* He said nothing */
    u8          slam;           /* Frames since the gavel came down */
    f32         cage;           /* Jail: how high it still is */
    u8          closed;         /* He left the area: no second trial */
}
sTrials;

static int Trials_On(int effect)
{
    return Pack_Running(effect);
}

/* Everything stops, him too */
static void Trials_Stop(PlayState* play)
{
    Pack_FreezeAll(play, 3, 1);
    Brawl_BlockInput(Wild_Input(play));
    Pack_Hold();
}

/*
 * The awful things
 */
static int Trials_CanBad(int k)
{
    switch (k)
    {
    case BAD_RUPEES:
        return gSave.info.playerData.rupees >= 10;
    case BAD_SWORD:
        return Brawl_SwordOnB() && !sTrials.noSword;
    }
    return 1;
}

static void Trials_Bad(PlayState* play, Player* link, int k)
{
    Vec3f mid;

    mid = link->bodyPartsPos[BP_WAIST];
    switch (k)
    {
    case BAD_RUPEES:
        Pack_AddRupees(-(gSave.info.playerData.rupees / 2));
        Pack_Burst(&mid, PART_RUPEE, 24, 8.f, 0x60ff80ff);
        PlaySound(SFX_FIVE);
        break;
    case BAD_HEARTS:
        Pack_Hurt(play, link, 2 * ONE_HEART, 0);
        Pack_Burst(&mid, PART_HEART, 14, 7.f, 0xff4060ff);
        break;
    case BAD_SWORD:
        sTrials.noSword = NO_SWORD;
        sTrials.swordFlies = Gear_SwordModel(&sTrials.swordObj, &sTrials.swordDl, &sTrials.swordHalf) ? 40 : 0;
        sTrials.swordAt = link->bodyPartsPos[BP_L_HAND];
        PlaySound(NA_SE_IT_SWORD_PUTAWAY);
        PlaySound(NA_SE_EV_TRE_BOX_FLASH);
        Pack_Voice(link, VOICE_SURPRISE);
        break;
    case BAD_FIRE:
        if (!Zany_Burn(play, link, HALF_HEART))
        {
            Pack_Note(play, "FIREPROOF.", 0xffc060ff);
            break;
        }
        Pack_Burst(&mid, PART_FLAME, 20, 6.f, 0xff8020ff);
        break;
    case BAD_ICE:
        Zany_Ice(play, link, ONE_HEART);
        break;
    case BAD_SPACE:
        Zany_Launch(link, 36.f);
        Pack_Blast(play, &link->actor.world.pos);
        Pack_Voice(link, VOICE_FALL);
        Pack_Quake(play, 5, 10);
        break;
    case BAD_ENTRANCE:
        Brawl_VoidOut(play);
        break;
    case BAD_PIANO:
        sTrials.pianoOn = 1;
        sTrials.piano = PIANO_FROM;
        PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        break;
    case BAD_BOMBS:
        sTrials.bombs = BOMB_RAIN;
        break;
    case BAD_BACKWARDS:
        sTrials.backwards = BACKWARDS;
        PlaySound(NA_SE_EN_PO_DISAPPEAR);
        break;
    }
}

static void Trials_Later(int first, int second)
{
    sTrials.next[0] = first + 1;
    sTrials.next[1] = second + 1;
    sTrials.nextWait = 2;
}

static void Trials_Piano(PlayState* play, Player* link)
{
    sTrials.piano -= 26.f;
    sTrials.pianoAt = link->actor.world.pos;
    if (sTrials.piano > 34.f)
        return;
    sTrials.pianoOn = 0;
    Pack_Hurt(play, link, ONE_HEART + HALF_HEART, 0);
    Pack_Trip(play, link);
    Pack_Quake(play, 9, 14);
    PlaySound(NA_SE_EV_WOODBOX_BREAK);
    PlaySound(NA_SE_EV_BOX_BREAK);
    PlaySound(SFX_BELL);
    Wild_Shards(&link->bodyPartsPos[BP_HEAD], 22, 8.f, 0x181418ff, 0xf8f4e8ff);
    Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_NOTE, 12, 6.f, 0xffffffff);
}

/* What goes on after the button or the slice */
static void Trials_After(PlayState* play, Player* link)
{
    Input* input;
    Actor* a;
    Vec3f at;

    if (sTrials.nextWait && !--sTrials.nextWait)
    {
        Trials_Bad(play, link, sTrials.next[0] - 1);
        sTrials.next[0] = sTrials.next[1];
        sTrials.next[1] = 0;
        if (sTrials.next[0])
            sTrials.nextWait = 2 * FPS;
    }
    if (sTrials.pianoOn)
        Trials_Piano(play, link);
    if (sTrials.bombs && sTrials.frames % 8 == 0)
    {
        at = Pack_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), sTrials.bombs == BOMB_RAIN ? 20.f : Pack_RandF(20.f, 130.f), 0.f);
        Pack_Rise(play, &at, 190.f);
        a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, at.x, at.y, at.z, 0, 0, 0, 0);
        if (a)
        {
            SHOT_FLAGS(a) = SHOT_MADE;
            BOMB_TIMER(a) = 26 + Pack_Rand(16);
        }
        sTrials.bombs--;
    }
    input = Wild_Input(play);
    if (sTrials.backwards)
    {
        sTrials.backwards--;
        Brawl_SetStick(input, (s8)-Wild_Clamp(input->cur.stick_x, -127.f, 127.f), (s8)-Wild_Clamp(input->cur.stick_y, -127.f, 127.f));
        if (!sTrials.backwards)
            PlaySound(SFX_CANCEL);
    }
    if (sTrials.noSword)
    {
        sTrials.noSword--;
        Pack_Release(input, B_BUTTON);
        Pack_SignButtons(B_BUTTON);
        if (!sTrials.noSword)
        {
            Pack_Burst(&link->bodyPartsPos[BP_L_HAND], PART_STAR, 14, 5.f, 0xc0e0ffff);
            PlaySound(SFX_FOUND);
        }
    }
    if (sTrials.swordFlies)
    {
        /* Off it goes, spinning */
        sTrials.swordFlies--;
        sTrials.swordAt.y += 5.f + (40 - sTrials.swordFlies) * 0.6f;
    }
}

static void Trials_DrawAfter(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    if (sTrials.swordFlies)
    {
        K3_Frame(&f, &sTrials.swordAt, 0x4000, (s16)(sTrials.frames * 0x500), (s16)(sTrials.frames * 0x1c00), 0.01f);
        Gear_DrawSword(play, &f, sTrials.swordObj, sTrials.swordDl, sTrials.swordHalf);
        K3_Begin(play, 1);
        K3_Halo(&sTrials.swordAt, 70.f, 0xa0d0ff90);
    }
    if (!sTrials.pianoOn)
        return;
    pos = sTrials.pianoAt;
    pos.y += sTrials.piano;
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, (s16)(Math_SinS((s16)(sTrials.frames * 0x900)) * 0x500), (s16)(sTrials.frames * 0x180), 0x400, 1.25f);
    K3_Model(K3M_GRAND_PIANO, &f, 0);
    K3_Begin(play, 1);
    pos.y = Pack_FloorAt(play, &sTrials.pianoAt, 40.f);
    Zany_Shadow(&pos, 40.f + 60.f * (1.f - sTrials.piano / PIANO_FROM), 0xa0);
}

/*
 * Two Buttons
 */
static void Trials_DeskOut(int first, int second)
{
    sTrials.desk = SHOW_OUT;
    sTrials.deskTime = 0;
    Trials_Later(first, second);
    sTrials.nextWait = SLIDE + 2;
}

static void Trials_Desk(PlayState* play)
{
    Input* input;
    int left;
    s8 x;

    input = Wild_Input(play);
    x = input->cur.stick_x;
    sTrials.deskTime++;
    switch (sTrials.desk)
    {
    case SHOW_IN:
        if (sTrials.deskTime < SLIDE)
            break;
        sTrials.desk = SHOW_WAIT;
        sTrials.deskTime = 0;
        PlaySound(NA_SE_EV_METAL_BOX_BOUND);
        break;
    case SHOW_WAIT:
        if (ABS(x) > 30 && sTrials.side != (x > 0))
        {
            sTrials.side = x > 0;
            PlaySound(SFX_CURSOR);
        }
        left = CHOICE_TIME - sTrials.deskTime;
        if (left % FPS == 0)
            PlaySound(NA_SE_SY_WARNING_COUNT_E);
        sTrials.both = left <= 0;
        if ((input->press.button & A_BUTTON) || left <= 0)
        {
            sTrials.desk = SHOW_GOES;
            sTrials.deskTime = 0;
        }
        break;
    case SHOW_GOES:
        if (sTrials.deskTime == 4)
        {
            PlaySound(NA_SE_EV_FOOT_SWITCH);
            PlaySound(sTrials.both ? NA_SE_EN_LAST_DAMAGE : NA_SE_SY_WARNING_COUNT_E);
            if (sTrials.both)
                Brawl_Banner("TOO LATE! BOTH!", 0xff4030ff, 40);
        }
        if (sTrials.deskTime < 18)
            break;
        if (sTrials.both)
            Trials_DeskOut(sTrials.choice[0], sTrials.choice[1]);
        else
            Trials_DeskOut(sTrials.choice[sTrials.side], -1);
        break;
    case SHOW_OUT:
        if (sTrials.deskTime < SLIDE)
            break;
        sTrials.desk = SHOW_NONE;
        Pack_End(CHAOS_TWO_BUTTONS);
        return;
    }
    sTrials.hand += (sTrials.side - sTrials.hand) * 0.35f;
    Trials_Stop(play);
}

/* How far it is off the screen, 0 to 1 */
static f32 Trials_Slide(int state, int time)
{
    f32 k;

    if (state != SHOW_IN && state != SHOW_OUT)
        return 0.f;
    k = Wild_Clamp((f32)time / SLIDE, 0.f, 1.f);
    if (state == SHOW_IN)
        k = 1.f - k;
    return k * k;
}

/* What is behind it, darker */
static void Trials_Dim(PlayState* play, f32 k)
{
    MtxF f;

    Wild_Glass(play, &f, 160.f, 120.f, -40.f, 0, 1.f);
    K3_Begin(play, 1);
    K3_Glow(1);
    K3_Part(K3_CUBE, &f, 0.f, 0.f, 0.f, 420.f, 320.f, 1.f, (u32)(150.f * k));
    K3_Glow(0);
}

static void Trials_DrawDesk(PlayState* play)
{
    MtxF glass;
    MtxF f;
    f32 out;
    f32 down;
    f32 shake;
    f32 x;
    int pressed;

    out = Trials_Slide(sTrials.desk, sTrials.deskTime);
    Trials_Dim(play, 1.f - out);
    K3_Begin(play, 0);
    Wild_Glass(play, &glass, 160.f, 152.f + 150.f * out, 0.f, 0, PIXELS);
    Zany_Sub(&f, &glass, 0.f, 0.f, 0.f, 0x2600, 0, 0, 1.f);
    K3_Model(K3M_CHOICE_DESK, &f, 0);
    pressed = (sTrials.desk == SHOW_GOES && sTrials.deskTime >= 4) || sTrials.desk == SHOW_OUT;
    for (int i = 0; i < 2; ++i)
    {
        x = i ? 42.f : -42.f;
        down = pressed && (sTrials.both || i == sTrials.side) ? 5.4f : 0.f;
        K3_ModelR(K3M_RED_BUTTON, &f, x, 0.f, 0.f, 0, 0, 0, 0.92f, 0.92f, 0.92f, 0);
        K3_ModelR(K3M_BUTTON_CAP, &f, x, 12.6f - down, 0.f, 0, 0, 0, 0.92f, 0.92f, 0.92f, down > 0.f && (sTrials.deskTime & 4) ? 0xff9080ff : 0xe02020ff);
    }
    /* His hand can't decide */
    shake = sTrials.desk == SHOW_WAIT ? (f32)sTrials.deskTime / CHOICE_TIME : 0.f;
    down = sTrials.desk == SHOW_GOES && !sTrials.both ? Wild_Clamp(sTrials.deskTime / 4.f, 0.f, 1.f) * 15.f : 0.f;
    if (sTrials.desk == SHOW_OUT)
        down = -90.f * out;
    x = -42.f + 84.f * sTrials.hand + Math_SinS((s16)(sTrials.frames * 0x3400)) * 1.8f * shake;
    K3_ModelR(K3M_POINT_HAND, &glass, x, 38.f - down + Math_SinS((s16)(sTrials.frames * 0x600)) * 1.5f, 34.f, -0x500, 0, sTrials.hand < 0.5f ? 0x200 : -0x200, 1.f, 1.f, 1.f, 0);
}

static void Trials_DeskHud(Gfx** dl)
{
    char buf[4];
    f32 out;
    f32 x;
    f32 y;
    int left;

    out = Trials_Slide(sTrials.desk, sTrials.deskTime);
    y = 182.f + 170.f * out;
    for (int i = 0; i < 2; ++i)
    {
        x = i ? 229.f : 91.f;
        if (i == sTrials.side && !sTrials.both)
            Art_Glow(dl, x, y + 16.f, 74.f, 0xff303060);
        Art_Board(dl, ART_PAPER, x - 58.f, y, x + 58.f, y + 32.f, 0xfffaeaff, 0xe8dcb8ff, i == sTrials.side && !sTrials.both ? 0xe02020ff : 0x403020ff);
        for (int k = 0; k < 2; ++k)
            Art_Text(dl, x - Art_TextWidth(kBadNames[sTrials.choice[i]][k], 12.f) / 2.f, y + 4.f + 12.f * k, kBadNames[sTrials.choice[i]][k], 0x301810ff, 12.f, 0);
    }
    if (sTrials.desk != SHOW_WAIT)
        return;
    left = (CHOICE_TIME - sTrials.deskTime + FPS - 1) / FPS;
    Pack_Number(buf, left);
    Art_Center(dl, 26.f, buf, left <= 2 ? 0xff5040ff : 0xffe060ff, 34.f, ART_TITLE);
    Art_Center(dl, 62.f, ART_STICK " choose   " ART_A " press", 0xffffffff, 12.f, ART_SHADOW);
}

/*
 * Wheel of Misfortune
 */
static void Trials_Spin(void)
{
    int k;

    do
        k = Pack_Rand(BAD_FIRE + 1);
    while (!Trials_CanBad(k));
    sTrials.bad = k;
    sTrials.wheel = SHOW_GOES;
    sTrials.wheelTime = 0;
    sTrials.from = sTrials.angle;
    /* Four turns or so, and that slice at the top (each is there twice) */
    sTrials.to = 65536.f * (4 + (int)(sTrials.angle / 65536.f) + 1) + (k + (Pack_Rand(2) ? 4 : 0)) * 8192.f + Pack_RandF(-3200.f, 3200.f);
    PlaySound(NA_SE_IT_SWORD_SWING_HARD);
}

static void Trials_Wheel(PlayState* play)
{
    f32 k;
    int peg;

    sTrials.wheelTime++;
    switch (sTrials.wheel)
    {
    case SHOW_IN:
        if (sTrials.wheelTime < SLIDE)
            break;
        sTrials.wheel = SHOW_WAIT;
        sTrials.wheelTime = 0;
        PlaySound(NA_SE_EV_WOOD_BOUND);
        break;
    case SHOW_WAIT:
        sTrials.angle += 160.f;
        if ((Wild_Input(play)->press.button & A_BUTTON) || sTrials.wheelTime > SPIN_WAIT)
            Trials_Spin();
        break;
    case SHOW_GOES:
        k = 1.f - (f32)sTrials.wheelTime / SPIN_TIME;
        sTrials.angle = sTrials.to + (sTrials.from - sTrials.to) * k * k * k;
        if (sTrials.wheelTime < SPIN_TIME)
            break;
        sTrials.wheel = SHOW_DONE;
        sTrials.wheelTime = 0;
        PlaySound(NA_SE_EN_LAST_DAMAGE);
        break;
    case SHOW_DONE:
        if (sTrials.wheelTime < 36)
            break;
        sTrials.wheel = SHOW_OUT;
        sTrials.wheelTime = 0;
        Trials_Later(sTrials.bad, -1);
        sTrials.nextWait = SLIDE + 2;
        break;
    case SHOW_OUT:
        if (sTrials.wheelTime < SLIDE)
            break;
        sTrials.wheel = SHOW_NONE;
        Pack_End(CHAOS_WHEEL_OF_MISFORTUNE);
        return;
    }
    if (sTrials.bump)
        sTrials.bump--;
    peg = (int)((sTrials.angle + 4096.f) / 8192.f);
    if (peg != sTrials.peg)
    {
        sTrials.peg = peg;
        sTrials.bump = 2;
        PlaySound(NA_SE_IT_REFLECTION_WOOD);
    }
    Trials_Stop(play);
}

static void Trials_DrawWheel(PlayState* play)
{
    MtxF f;
    f32 y;
    s16 roll;

    y = 118.f - 260.f * Trials_Slide(sTrials.wheel, sTrials.wheelTime);
    Trials_Dim(play, 1.f - Trials_Slide(sTrials.wheel, sTrials.wheelTime));
    roll = (s16)(int)sTrials.angle;
    K3_Begin(play, 0);
    Wild_Glass(play, &f, 160.f, y, 0.f, sTrials.bump ? 0x80 : 0, PIXELS);
    K3_Model(K3M_WHEEL_STAND, &f, 0);
    Wild_Glass(play, &f, 160.f, y, 0.f, roll, PIXELS);
    K3_Model(K3M_FORTUNE_WHEEL, &f, 0);
    K3_Model(K3M_WHEEL_PICTURES, &f, 0);
    Wild_Glass(play, &f, 160.f, y, 0.f, (s16)(roll + 0x8000), PIXELS);
    K3_Model(K3M_WHEEL_PICTURES, &f, 0);
}

static void Trials_WheelHud(Gfx** dl)
{
    if (sTrials.wheel == SHOW_WAIT)
        Art_Center(dl, LOW(196.f), ART_A " Spin it", (sTrials.wheelTime & 8) ? 0xffffffff : 0xffe060ff, 18.f, ART_TITLE);
    if (sTrials.wheel != SHOW_DONE)
        return;
    Art_Center(dl, 88.f, kBadNames[sTrials.bad][0], 0xff5040ff, 24.f, ART_TITLE);
    Art_Center(dl, 114.f, kBadNames[sTrials.bad][1], 0xffe060ff, 24.f, ART_TITLE);
}

/*
 * Order in the Court
 */
/* A place in it: x to his left, z ahead of him */
static Vec3f Trials_At(f32 x, f32 y, f32 z)
{
    Vec3f at;

    at = Pack_Ahead(&sTrials.at, sTrials.yaw, z, y);
    return Pack_Ahead(&at, (s16)(sTrials.yaw + 0x4000), x, 0.f);
}

static void Trials_Goes(int state)
{
    sTrials.court = state;
    sTrials.courtTime = 0;
}

static void Trials_Slam(void)
{
    sTrials.slam = 8;
    PlaySound(NA_SE_EV_WOOD_HIT);
    PlaySound(NA_SE_EV_WOODPLATE_BOUND);
}

static void Trials_CourtOpens(PlayState* play, Player* link)
{
    Vec3f to;
    f32 best;
    f32 d;

    /* The judge where there is the most room, straight ahead of him if there is enough */
    sTrials.at = link->actor.world.pos;
    best = -1.f;
    for (int i = 0; i < 8 && best < 200.f; ++i)
    {
        to = Pack_Ahead(&sTrials.at, (s16)(link->actor.shape.rot.y + i * 0x2000), 0.f, 0.f);
        for (d = 40.f; d < 210.f; d += 40.f)
        {
            to = Pack_Ahead(&sTrials.at, (s16)(link->actor.shape.rot.y + i * 0x2000), d, 30.f);
            if (Pack_Blocked(play, &sTrials.at, &to))
                break;
        }
        if (d > best)
        {
            best = d;
            sTrials.yaw = (s16)(link->actor.shape.rot.y + i * 0x2000);
        }
    }
    link->actor.shape.rot.y = link->actor.world.rot.y = sTrials.yaw;
    LINK_SPEED(link) = 0.f;
    sTrials.pots = Pack_PotsBroken();
    sTrials.fine = (s16)Wild_Clamp(sTrials.pots * 5.f, 10.f, 100.f);
    sTrials.votes = sTrials.silent = 0;
    sTrials.slam = 0;
    Trials_Goes(COURT_OPENS);
    to = Trials_At(0.f, 20.f, 120.f);
    Pack_Burst(&to, PART_SMOKE, 16, 7.f, 0xe0d8d0c0);
    to = Trials_At(95.f, 10.f, 62.f);
    Pack_Burst(&to, PART_SMOKE, 12, 6.f, 0xe0d8d0c0);
    PlaySound(NA_SE_EV_STONE_STATUE_OPEN);
}

/* The court is gone, with or without him */
static void Trials_CourtOver(PlayState* play)
{
    Vec3f to;

    to = Trials_At(0.f, 20.f, 120.f);
    Pack_Burst(&to, PART_SMOKE, 16, 7.f, 0xe0d8d0c0);
    PlaySound(NA_SE_EN_PO_DISAPPEAR);
    if (!sTrials.guilty)
    {
        Trials_Goes(COURT_NONE);
        Pack_End(CHAOS_ORDER_IN_THE_COURT);
        return;
    }
    sTrials.cage = 260.f;
    Trials_Goes(COURT_JAIL);
}

static void Trials_Pay(PlayState* play, Player* link)
{
    s16 owed;
    s16 paid;
    s16 heart;

    owed = sTrials.fine;
    paid = gSave.info.playerData.rupees;
    if (paid > owed)
        paid = owed;
    Pack_AddRupees(-paid);
    owed -= paid;
    if (paid)
    {
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_RUPEE, 8 + paid / 6, 7.f, 0x60ff80ff);
        PlaySound(SFX_FIVE);
    }
    if (!owed)
        return;
    /* The rest in hearts: half of one for every 20 */
    heart = (s16)((owed + 19) / 20 * HALF_HEART);
    Pack_SetHealth(gSave.info.playerData.health > heart + QUARTER_HEART ? gSave.info.playerData.health - heart : QUARTER_HEART);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 6, 5.f, 0xff4060ff);
    PlaySound(NA_SE_SY_WARNING_COUNT_E);
}

static void Trials_Jail(PlayState* play, Player* link)
{
    f32 d;

    if (sTrials.cage > 0.f)
    {
        sTrials.cage -= 44.f;
        if (sTrials.cage <= 0.f)
        {
            sTrials.cage = 0.f;
            PlaySound(NA_SE_EV_METAL_BOX_BOUND);
            Pack_Quake(play, 6, 8);
        }
    }
    d = Pack_DistXZ(&sTrials.at, &link->actor.world.pos);
    if (d > 260.f || sTrials.courtTime > JAIL_TIME)
    {
        PlaySound(NA_SE_EV_CHAIN_KEY_UNLOCK_B);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 12, 5.f, 0xd0d0d8d0);
        Trials_Goes(COURT_NONE);
        Pack_End(CHAOS_ORDER_IN_THE_COURT);
        return;
    }
    if (d <= JAIL_ROOM)
        return;
    Brawl_Push(link, Wild_Yaw(&link->actor.world.pos, &sTrials.at), Wild_Clamp((d - JAIL_ROOM) * 0.8f, 0.f, 14.f));
    if (LINK_SPEED(link) > 5.f && sTrials.frames % 14 == 0)
        PlaySound(NA_SE_IT_SHIELD_BOUND);
}

static void Trials_Court(PlayState* play, Player* link)
{
    Vec3f pos;
    int press;
    int n;

    if (sTrials.court == COURT_NONE)
    {
        /* As soon as he stands somewhere */
        if (sTrials.closed)
            Pack_End(CHAOS_ORDER_IN_THE_COURT);
        else if (Pack_Free(link) && Pack_Standing(link) && sTrials.desk == SHOW_NONE && sTrials.wheel == SHOW_NONE)
            Trials_CourtOpens(play, link);
        return;
    }
    sTrials.courtTime++;
    if (sTrials.slam)
        sTrials.slam--;
    if (sTrials.court == COURT_JAIL)
    {
        Trials_Jail(play, link);
        return;
    }
    press = sTrials.courtTime > 12 ? Wild_Input(play)->press.button : 0;
    Trials_Stop(play);
    switch (sTrials.court)
    {
    case COURT_OPENS:
        if (sTrials.courtTime == 16 || sTrials.courtTime == 26 || sTrials.courtTime == 34)
            Trials_Slam();
        if (sTrials.courtTime > 60 || (press & A_BUTTON))
            Trials_Goes(COURT_CHARGE);
        break;
    case COURT_CHARGE:
        if (sTrials.courtTime > 100 || (press & A_BUTTON))
            Trials_Goes(COURT_PLEA);
        break;
    case COURT_PLEA:
        if (press & B_BUTTON)
        {
            PlaySound(SFX_DECIDE);
            Trials_Goes(COURT_JURY);
            break;
        }
        sTrials.silent = sTrials.courtTime >= PLEA_TIME;
        if (!(press & A_BUTTON) && !sTrials.silent)
            break;
        PlaySound(SFX_DECIDE);
        Trials_Goes(COURT_PAYS);
        break;
    case COURT_PAYS:
        if (sTrials.courtTime == 14)
        {
            Trials_Slam();
            Trials_Pay(play, link);
        }
        if (sTrials.courtTime < 56)
            break;
        sTrials.guilty = 0;
        Trials_CourtOver(play);
        break;
    case COURT_JURY:
        /* One after the other shows what it thinks of him: the more pots, the worse */
        n = sTrials.courtTime / VOTE_TIME - 1;
        if (sTrials.courtTime % VOTE_TIME == 0 && n >= 0 && n < JURORS)
        {
            if (Pack_Rand(100) < (int)Wild_Clamp(42.f + sTrials.pots, 0.f, 75.f))
                sTrials.votes |= 1 << n;
            PlaySound(sTrials.votes & (1 << n) ? NA_SE_SY_WARNING_COUNT_E : NA_SE_SY_GET_ITEM);
        }
        if (n < JURORS + 1)
            break;
        n = 0;
        for (int i = 0; i < JURORS; ++i)
            n += (sTrials.votes >> i) & 1;
        sTrials.guilty = n * 2 > JURORS;
        Trials_Goes(COURT_VERDICT);
        break;
    case COURT_VERDICT:
        if (sTrials.courtTime == 10)
        {
            Trials_Slam();
            if (sTrials.guilty)
                Pack_Voice(link, VOICE_GROAN);
            else
            {
                pos = link->bodyPartsPos[BP_HEAD];
                pos.y += 30.f;
                Pack_Confetti(&pos, 40, 6.f);
                PlaySound(SFX_FOUND);
            }
        }
        if (sTrials.courtTime > 58)
            Trials_CourtOver(play);
        break;
    }
}

/* Who is in the picture */
static void Trials_CourtView(PlayState* play)
{
    View* view;
    Vec3f eye;

    view = &play->view;
    switch (sTrials.court)
    {
    case COURT_OPENS:
        eye = Trials_At(-60.f, 86.f, -120.f + sTrials.courtTime * 0.4f);
        view->at = Trials_At(20.f, 36.f, 70.f);
        break;
    case COURT_CHARGE:
    case COURT_PAYS:
        eye = Trials_At(-12.f, 66.f, 28.f);
        view->at = Trials_At(0.f, 58.f, 134.f);
        break;
    case COURT_PLEA:
        eye = Trials_At(26.f, GROWN ? 56.f : 42.f, 88.f);
        view->at = Trials_At(0.f, GROWN ? 42.f : 30.f, 0.f);
        break;
    case COURT_JURY:
        eye = Trials_At(0.f, 50.f, 66.f);
        view->at = Trials_At(95.f, 26.f, 62.f);
        break;
    case COURT_VERDICT:
        if (sTrials.courtTime < 28)
        {
            eye = Trials_At(-12.f, 66.f, 28.f);
            view->at = Trials_At(0.f, 58.f, 134.f);
            break;
        }
        eye = Trials_At(26.f, GROWN ? 56.f : 42.f, 88.f);
        view->at = Trials_At(0.f, GROWN ? 42.f : 30.f, 0.f);
        break;
    default:
        return;
    }
    Pack_Camera(play, &view->at, &eye, 0);
    view->eye = eye;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 60.f;
#if defined(GAME_MM)
    view->unk164 = 0;
#else
    view->unk_124 = 0;
#endif
}

static void Trials_DrawCourt(PlayState* play)
{
    static const u32 kClays[JURORS] = { 0xc87848ff, 0x8898a8ff, 0xd8a860ff, 0x9c5838ff, 0x70a080ff };
    MtxF f;
    MtxF g;
    Vec3f pos;
    f32 up;
    int n;

    K3_Begin(play, 0);
    if (sTrials.court == COURT_JAIL)
    {
        pos = sTrials.at;
        pos.y += sTrials.cage;
        K3_Frame(&f, &pos, 0, (s16)(sTrials.yaw + 0x800), 0, 1.f);
        K3_Model(K3M_CAGE, &f, 0);
        return;
    }
    K3_Frame(&f, &sTrials.at, 0, sTrials.yaw, 0, GROWN ? 1.15f : 1.f);
    K3_Model(K3M_DOCK, &f, 0);
    pos = Trials_At(0.f, 0.f, 118.f);
    K3_Frame(&f, &pos, 0, (s16)(sTrials.yaw + 0x8000), 0, 1.f);
    K3_Model(K3M_JUDGE_BENCH, &f, 0);
    /* The judge, nodding as he speaks; his gavel */
    n = sTrials.court == COURT_CHARGE || sTrials.court == COURT_PAYS;
    pos = Trials_At(0.f, 26.f, 136.f);
    K3_Frame(&f, &pos, (s16)(n && sTrials.courtTime < 60 ? Math_SinS((s16)(sTrials.courtTime * 0x1800)) * 0x280 : 0), (s16)(sTrials.yaw + 0x8000), 0, 1.1f);
    K3_Model(K3M_JUDGE_POT, &f, 0);
    pos = Trials_At(-30.f, 52.f, 124.f);
    K3_Frame(&f, &pos, 0, (s16)(sTrials.yaw + 0x4000), (s16)(sTrials.slam ? -0x700 : 0x1a00), 1.3f);
    K3_Model(K3M_GAVEL, &f, 0);
    /* The jury */
    pos = Trials_At(95.f, 0.f, 62.f);
    K3_Frame(&f, &pos, 0, (s16)(sTrials.yaw - 0x4000), 0, 1.f);
    K3_Model(K3M_JURY_BOX, &f, 0);
    n = sTrials.court == COURT_JURY ? sTrials.courtTime / VOTE_TIME - 1 : sTrials.court == COURT_VERDICT ? JURORS : -1;
    for (int i = 0; i < JURORS; ++i)
    {
        up = 0.f;
        if (i == n)
            up = Math_SinS((s16)((sTrials.courtTime % VOTE_TIME) * (0x8000 / VOTE_TIME))) * 9.f;
        Zany_Sub(&g, &f, -34.f + 17.f * i, 16.f + up, -3.f, 0, (s16)(Math_SinS((s16)(sTrials.frames * 0x200 + i * 0x3300)) * 0x700), 0, 1.f);
        K3_Model(K3M_POT_JUROR, &g, kClays[i]);
        if (i <= n)
            K3_ModelR((sTrials.votes & (1 << i)) ? K3M_VOTE_GUILTY : K3M_VOTE_FREE, &g, 6.4f, 9.f, 5.f, 0, 0, -0x300, 1.f, 1.f, 1.f, 0);
    }
}

/* What is said, as it is said */
static void Trials_Say(Gfx** dl, const char* who, const char* one, const char* two)
{
    char buf[64];
    const char* lines[2] = { one, two };
    int left;
    int k;

    /* The bench: dark wood, a brass plate with the name */
    Art_Board(dl, ART_WOOD, 34.f, LOW(166.f), 286.f, LOW(224.f), 0x683c20f0, 0x24100cf4, 0xe8b850ff);
    Art_Panel(dl, 41.f, LOW(169.f), 49.f + Art_TextWidth(who, 11.f), LOW(182.f), 0xffe490ff, 0xa87020ff, 0x503008ff);
    Art_Text(dl, 45.f, LOW(170.f), who, 0x402008ff, 11.f, ART_DARK_INK);
    left = sTrials.courtTime * 2;
    for (int i = 0; i < 2; ++i)
    {
        if (!lines[i])
            continue;
        for (k = 0; lines[i][k] && left > 0 && k < (int)sizeof(buf) - 1; ++k, --left)
            buf[k] = lines[i][k];
        buf[k] = 0;
        Art_Text(dl, 44.f, LOW(184.f) + 16.f * i, buf, 0xffffffff, 13.f, ART_SHADOW);
    }
}

static void Trials_CourtHud(Gfx** dl)
{
    static const char kJudge[] = "JUDGE POTTS";
    char buf[48];

    switch (sTrials.court)
    {
    case COURT_OPENS:
        if (sTrials.courtTime > 14)
            Trials_Say(dl, kJudge, "ORDER!", "Order in the court!");
        break;
    case COURT_CHARGE:
        if (!sTrials.pots)
        {
            Trials_Say(dl, kJudge, "Link! You are accused of", "looking at a pot funny.");
            break;
        }
        Brawl_Copy(buf, "breaking ");
        Pack_Number(buf + 9, sTrials.pots);
        Brawl_Cat(buf, sTrials.pots == 1 ? " innocent pot." : " innocent pots.");
        Trials_Say(dl, kJudge, "Link! You are accused of", buf);
        break;
    case COURT_PLEA:
        Brawl_Copy(buf, ART_A " Guilty: pay ");
        Pack_Number(buf + 14, sTrials.fine);
        Trials_Say(dl, kJudge, "How do you plead?", NULL);
        Art_Text(dl, 44.f, LOW(203.f), buf, 0x90ff90ff, 13.f, ART_SHADOW);
        Art_Text(dl, 170.f, LOW(203.f), ART_B " Fight it", 0xff9080ff, 13.f, ART_SHADOW);
        Art_Bar(dl, 196.f, LOW(172.f), 276.f, LOW(178.f), 1.f - (f32)sTrials.courtTime / PLEA_TIME, 0xffd040ff);
        break;
    case COURT_PAYS:
        Trials_Say(dl, kJudge, sTrials.silent ? "Silence! That means guilty." : "Guilty, then.", gSave.info.playerData.rupees || sTrials.courtTime < 14 ? "Pay up." : "What you lack, you pay in hearts.");
        break;
    case COURT_JURY:
        Trials_Say(dl, "THE JURY", "What say the pots?", NULL);
        break;
    case COURT_VERDICT:
        if (sTrials.courtTime < 10)
            break;
        if (sTrials.guilty)
            Trials_Say(dl, kJudge, "GUILTY!", "15 seconds in jail!");
        else
            Trials_Say(dl, kJudge, "Not guilty. This time.", "Case closed.");
        break;
    }
}

/*
 * The hooks
 */
static void Trials_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_TWO_BUTTONS:
        for (int i = 0; i < 2; ++i)
        {
            do
                sTrials.choice[i] = Pack_Rand(BADS);
            while (!Trials_CanBad(sTrials.choice[i]) || (i && sTrials.choice[0] == sTrials.choice[1]));
        }
        sTrials.desk = SHOW_IN;
        sTrials.deskTime = 0;
        sTrials.side = Pack_Rand(2);
        sTrials.hand = 0.5f;
        sTrials.both = 0;
        PlaySound(NA_SE_EV_STONE_STATUE_OPEN);
        break;
    case CHAOS_WHEEL_OF_MISFORTUNE:
        sTrials.wheel = SHOW_IN;
        sTrials.wheelTime = 0;
        sTrials.angle = Pack_RandF(0.f, 65535.f);
        sTrials.peg = -1;
        PlaySound(NA_SE_EV_WOODDOOR_OPEN);
        break;
    case CHAOS_ORDER_IN_THE_COURT:
        Trials_Goes(COURT_NONE);
        sTrials.guilty = sTrials.closed = 0;
        break;
    }
}

/* Its time over before it was: the worst of it */
static void Trials_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_TWO_BUTTONS:
        if (sTrials.desk && sTrials.desk != SHOW_OUT)
            Trials_Later(sTrials.choice[0], sTrials.choice[1]);
        sTrials.desk = SHOW_NONE;
        break;
    case CHAOS_WHEEL_OF_MISFORTUNE:
        if (sTrials.wheel && sTrials.wheel != SHOW_OUT)
            Trials_Later(sTrials.wheel >= SHOW_GOES ? sTrials.bad : BAD_HEARTS, -1);
        sTrials.wheel = SHOW_NONE;
        break;
    case CHAOS_ORDER_IN_THE_COURT:
        sTrials.court = COURT_NONE;
        break;
    }
}

static void Trials_NewScene(void)
{
    sTrials.view.set = 0;
    sTrials.pianoOn = sTrials.bombs = sTrials.swordFlies = 0;
    if (sTrials.court)
    {
        sTrials.court = COURT_NONE;
        sTrials.closed = 1;
    }
}

static int Trials_Busy(void)
{
    return sTrials.nextWait || sTrials.noSword || sTrials.backwards || sTrials.bombs || sTrials.pianoOn || sTrials.swordFlies;
}

static void Trials_Update(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;
    sTrials.frames++;
    if (Trials_On(CHAOS_TWO_BUTTONS) && sTrials.desk)
        Trials_Desk(play);
    if (Trials_On(CHAOS_WHEEL_OF_MISFORTUNE) && sTrials.wheel && !sTrials.desk)
        Trials_Wheel(play);
    if (Trials_On(CHAOS_ORDER_IN_THE_COURT))
        Trials_Court(play, link);
    if (!sTrials.desk && !sTrials.wheel && (sTrials.court == COURT_NONE || sTrials.court == COURT_JAIL))
        Trials_After(play, link);
}

static int Trials_InCourt(void)
{
    return gChaosState.ctrl && Trials_On(CHAOS_ORDER_IN_THE_COURT) && sTrials.court != COURT_NONE && sTrials.court != COURT_JAIL;
}

static void Trials_View(PlayState* play)
{
    Wild_ViewBegin(&sTrials.view, &play->view);
    if (!Trials_InCourt())
        return;
    Trials_CourtView(play);
    Wild_ViewEnd(&sTrials.view, &play->view);
}

static void Trials_PreDraw(PlayState* play)
{
    if (gChaosState.ctrl && (sTrials.desk || sTrials.wheel || Trials_InCourt()))
        Pack_HideHud(play);
}

static void Trials_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (sTrials.noSword && limbIndex == LIMB_L_HAND && *dList)
        Gear_EmptyHand(GET_PLAYER(play), dList);
}

static void Trials_DrawWorld(PlayState* play)
{
    if (!gChaosState.ctrl)
        return;
    if (Trials_On(CHAOS_ORDER_IN_THE_COURT) && sTrials.court)
        Trials_DrawCourt(play);
    Trials_DrawAfter(play);
    if (sTrials.desk)
        Trials_DrawDesk(play);
    else if (sTrials.wheel)
        Trials_DrawWheel(play);
}

static void Trials_DrawHud(PlayState* play, Gfx** dl)
{
    if (!gChaosState.ctrl)
        return;
    if (Trials_InCourt())
        Trials_CourtHud(dl);
    if (sTrials.desk)
        Trials_DeskHud(dl);
    else if (sTrials.wheel)
        Trials_WheelHud(dl);
}

const ChaosPart kZanyTrials = {
    .start      = Trials_Start,
    .end        = Trials_End,
    .busy       = Trials_Busy,
    .update     = Trials_Update,
    .newScene   = Trials_NewScene,
    .view       = Trials_View,
    .preDraw    = Trials_PreDraw,
    .limb       = Trials_Limb,
    .drawWorld  = Trials_DrawWorld,
    .drawHud    = Trials_DrawHud,
};
