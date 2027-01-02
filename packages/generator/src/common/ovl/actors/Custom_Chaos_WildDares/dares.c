/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * dares and games. Poisoned, Toll Booth, Dance Battle, Karma, Pop Quiz,
 * Damage Dice and Bomb Juggler.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define POISON_STEP     (3 * FPS)
#define TOLL            40
#define TOLL_HEARTS     (3 * ONE_HEART)
#define TOLL_PAY        22              /* Frames until he pays... */
#define TOLL_OPEN       36              /* ...until the barrier is up... */
#define TOLL_STAY       (6 * FPS)       /* ...until the booth goes */
#define MOVES           4               /* Dance Battle */
#define BEAT            13              /* Frames of a move */
#define DANCE_RANGE     420.f
#define DANCE_THINK     (3 * FPS)       /* To make the next move */
#define WATCHED         28              /* Karma: things near him that can break */
#define KARMA_MAX       60
#define KARMA_POTS      6               /* In the air at once */
#define DANCE_ROW       204.f           /* Dance Battle: where on the screen the moves are */
#define QUIZ_HIDE       (12 * FPS)      /* Pop Quiz: this much of it nothing is asked */
#define QUIZ_SHOW       (2 * FPS)
#define DICE            4               /* Damage Dice */
#define ROLL            16
#define DIE_SHOW        46
#define BOMBS           3               /* Bomb Juggler */
#define THROW_HIGH      92.f
#define BLAST_REST      (2 * FPS)

/* Cut, for those bushes that stay and grow again */
#if defined(GAME_OOT)
# define KUSA_CUT(a)    (((a)->flags & ACTOR_FLAG_GRASS_DESTROYED) != 0)
#else
# define KUSA_CUT(a)    (*((u8*)(a) + 0x197) != 0)
#endif

enum
{
    MOVE_UP,
    MOVE_DOWN,
    MOVE_LEFT,
    MOVE_RIGHT,
    MOVE_NONE,
};

enum
{
    DANCE_NONE,
    DANCE_LOOK,                 /* For somebody to challenge him */
    DANCE_INTRO,
    DANCE_SHOW,
    DANCE_COPY,
    DANCE_WON,
    DANCE_LOST,
};

enum
{
    QUIZ_NONE,
    QUIZ_HIDDEN,
    QUIZ_ASK,
    QUIZ_RIGHT,
    QUIZ_WRONG,
};

enum
{
    ASK_HEARTS,
    ASK_RUPEES,
    ASK_AMMO,
};

typedef struct
{
    Actor*  actor;
    s16     id;
    Vec3f   pos;
    u8      cut;
    u8      seen;
}
DareProp;

typedef struct
{
    Vec3f   pos;
    f32     vy;
    u8      on;
}
DarePot;

typedef struct
{
    Actor*  enemy;              /* NULL: Link himself */
    Vec3f   pos;
    s16     spin[3];
    u8      on;
    u8      age;
    u8      roll;
}
DareDie;

static struct
{
    u16         frames;
    /* Poisoned */
    u16         poison;
    u8          skull;          /* Frames of the last one */
    Vec3f       skullAt;
    s16         colors[18];
    u8          colorSet;
    /* Toll Booth */
    u16         toll;           /* Frames since the booth came */
    Vec3f       boothAt;
    s16         boothYaw;
    u8          paid;
    /* Dance Battle */
    u8          dance;
    u8          move;           /* What is shown, or made */
    u8          made;           /* How many he got right */
    u8          stickBack;
    u16         danceAge;
    u8          moves[MOVES];
    Actor*      dancer;
    Vec3f       dancerAt;
    f32         dancerUp;
    s16         dancerYaw;
    s16         danceCam;
    WildView    view;
    /* Karma */
    DareProp    props[WATCHED];
    DarePot     pots[KARMA_POTS];
    u8          karma;
    u8          karmaWait;
    u8          falling;
    /* Pop Quiz */
    u8          quiz;
    u8          ask;
    u8          ammoSlot;
    u8          right;          /* The button with the right one */
    u16         quizAge;
    s16         answers[3];
    /* Damage Dice */
    DareDie     dice[DICE];
    /* Bomb Juggler */
    s16         flight[BOMBS];  /* Frames into its throw */
    u8          juggling;
    u8          tapped;
    u16         rest;
    u16         juggled;
}
sDare;

static int Dare_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Poisoned
 */
static void Dare_Poison(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 health;

    if (sDare.skull)
    {
        sDare.skull--;
        sDare.skullAt.y += 1.1f;
    }
    if (!gChaosState.ctrl)
        return;
    if (gPackEv.heart)
    {
        Pack_End(CHAOS_POISONED);
        PlaySound(SFX_CHIME);
        Pack_Note(play, "Cured!", 0xff80a0ff);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 10, 4.f, 0xff5070ff);
        return;
    }
    if (sDare.frames % 9 == 0)
    {
        pos = link->bodyPartsPos[Pack_Rand(16)];
        Pack_Burst(&pos, PART_BUBBLE, 1, 1.f, 0x70e040d0);
    }
    if (++sDare.poison % POISON_STEP)
        return;
    health = gSave.info.playerData.health;
    if (health <= QUARTER_HEART)
        return;
    Pack_SetHealth(health - QUARTER_HEART);
    Pack_Voice(link, VOICE_GROAN);
    PlaySound(SFX_ALARM);
    sDare.skull = 26;
    sDare.skullAt = link->actor.focus.pos;
    sDare.skullAt.y += 16.f;
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_BUBBLE, 6, 2.5f, 0x70e040ff);
}

/* The game sets its hearts' colors as it counts them: green in between */
static void Dare_GreenHearts(PlayState* play)
{
    static const u8 kGreen[4][3] = { { 90, 210, 40 }, { 60, 170, 20 }, { 10, 60, 0 }, { 30, 90, 10 } };
    InterfaceContext* ui;
    s16* list[18];
    int n;

    ui = &play->interfaceCtx;
    n = 0;
    for (int i = 0; i < 3; ++i)
        list[n++] = &ui->beatingHeartPrim[i];
    for (int i = 0; i < 3; ++i)
        list[n++] = &ui->beatingHeartEnv[i];
    for (int i = 0; i < 2; ++i)
    {
        list[n++] = &ui->heartsPrimR[i];
        list[n++] = &ui->heartsPrimG[i];
        list[n++] = &ui->heartsPrimB[i];
    }
    for (int i = 0; i < 2; ++i)
    {
        list[n++] = &ui->heartsEnvR[i];
        list[n++] = &ui->heartsEnvG[i];
        list[n++] = &ui->heartsEnvB[i];
    }
    if (sDare.colorSet)
    {
        for (int i = 0; i < 18; ++i)
            *list[i] = sDare.colors[i];
        sDare.colorSet = 0;
        return;
    }
    if (!Dare_On(CHAOS_POISONED))
        return;
    for (int i = 0; i < 18; ++i)
    {
        sDare.colors[i] = *list[i];
        /* Beating, then still, then those of Double Defense */
        *list[i] = kGreen[i < 3 ? 1 : i < 6 ? 3 : i < 12 ? 0 : 2][i % 3];
    }
    sDare.colorSet = 1;
}

static void Dare_DrawSkull(PlayState* play)
{
    MtxF f;
    f32 k;

    if (!sDare.skull)
        return;
    k = sDare.skull < 8 ? sDare.skull / 8.f : 1.f;
    K3_Frame(&f, &sDare.skullAt, 0, Pack_CamYaw(play) + 0x8000 + (s16)(Math_SinS((s16)(sDare.skull * 0x1000)) * 0x1000), 0, k);
    K3_Begin(play, 0);
    K3_Model(K3M_POISON_SKULL, &f, 0x90f050ff);
}

/*
 * Toll Booth
 */
static void Dare_Toll(PlayState* play, Player* link)
{
    Vec3f to;
    int broke;

    if (gPackEv.room)
    {
        /* On his right, its barrier across his way */
        sDare.toll = 1;
        sDare.paid = 0;
        sDare.boothYaw = link->actor.shape.rot.y;
        to = Pack_Ahead(&link->actor.world.pos, sDare.boothYaw, 62.f, 0.f);
        if (Pack_Blocked(play, &link->actor.world.pos, &to))
            to = link->actor.world.pos;
        sDare.boothAt = Pack_Ahead(&to, sDare.boothYaw - 0x4000, 78.f, 0.f);
        sDare.boothAt.y = Pack_FloorAt(play, &to, 40.f);
        if (fabsf(sDare.boothAt.y - link->actor.world.pos.y) > 60.f)
            sDare.boothAt.y = link->actor.world.pos.y;
        PlaySound(SFX_BELL);
        Pack_Burst(&sDare.boothAt, PART_SMOKE, 10, 4.f, 0xf0f0f0d0);
        return;
    }
    if (!sDare.toll)
        return;
    sDare.toll++;
    if (sDare.toll < TOLL_OPEN && gChaosState.ctrl)
    {
        /* Not before he has paid */
        Brawl_BlockInput(Wild_Input(play));
        Pack_Hold();
        LINK_SPEED(link) = 0.f;
        Wild_Safe(link);
    }
    if (sDare.toll >= TOLL_PAY && !sDare.paid && gChaosState.ctrl)
    {
        sDare.paid = 1;
        broke = gSave.info.playerData.rupees < TOLL;
        if (!broke)
        {
            Pack_AddRupees(-TOLL);
            PlaySound(NA_SE_SY_GET_RUPY);
            Pack_Note(play, "-40 rupees", 0x60ff80ff);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_RUPEE, 8, 5.f, 0x40e060ff);
        }
        else
        {
            Pack_Hurt(play, link, TOLL_HEARTS, 0);
            Pack_Voice(link, VOICE_FALL);
            Pack_Note(play, "-3 hearts", 0xff5050ff);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 8, 5.f, 0xff4060ff);
        }
    }
    if (sDare.toll == TOLL_PAY + 4)
        PlaySound(NA_SE_EV_METALDOOR_CLOSE);
    if (sDare.toll < TOLL_STAY)
        return;
    sDare.toll = 0;
    Pack_Burst(&sDare.boothAt, PART_SMOKE, 10, 4.f, 0xf0f0f0d0);
}

static void Dare_DrawBooth(PlayState* play)
{
    MtxF f;
    Vec3f hinge;
    f32 k;
    f32 up;

    k = sDare.toll < 8 ? sDare.toll / 8.f : 1.f;
    K3_Frame(&f, &sDare.boothAt, 0, sDare.boothYaw + 0x8000 + 0x1800, 0, k);
    K3_Begin(play, 0);
    K3_Model(K3M_TOLL_BOOTH, &f, 0);
    up = sDare.toll <= TOLL_PAY + 4 ? 0.f : (sDare.toll - TOLL_PAY - 4) / 12.f;
    if (up > 1.f)
        up = 1.f;
    hinge = Pack_Ahead(&sDare.boothAt, sDare.boothYaw + 0x4000, 32.f * k, 30.f * k);
    /* (Its arm goes to his left, up it turns) */
    K3_Frame(&f, &hinge, 0, sDare.boothYaw, (s16)(up * 0x3c00), k);
    K3_Model(K3M_TOLL_ARM, &f, 0);
    hinge.y -= 30.f * k;
    K3_Frame(&f, &hinge, 0, sDare.boothYaw, 0, k);
    K3_Part(K3_CUBE, &f, -4.f, 14.f, 0.f, 9.f, 28.f, 8.f, 0x606874ff);
}

/*
 * Dance Battle
 */
static int Dare_DancerOk(PlayState* play)
{
    return sDare.dancer && Pack_EnemyOk(play, sDare.dancer);
}

static void Dare_DanceOver(PlayState* play)
{
    if (Dare_DancerOk(play))
        sDare.dancer->world.pos = sDare.dancerAt;
    sDare.dancer = NULL;
    sDare.dance = DANCE_NONE;
}

static int Dare_StickMove(Input* input)
{
    int x;
    int y;

    x = input->cur.stick_x;
    y = input->cur.stick_y;
    if (ABS(x) < 38 && ABS(y) < 38)
        return MOVE_NONE;
    if (ABS(x) > ABS(y))
        return x < 0 ? MOVE_LEFT : MOVE_RIGHT;
    return y > 0 ? MOVE_UP : MOVE_DOWN;
}

/* What a move does to who makes it: up, or to a side as the camera sees it */
static void Dare_MoveAt(int move, int age, s16 cam, Vec3f* out)
{
    f32 k;

    k = age < BEAT ? Math_SinS((s16)(age * (0x8000 / BEAT))) : 0.f;
    out->x = out->y = out->z = 0.f;
    if (move == MOVE_LEFT || move == MOVE_RIGHT)
    {
        *out = Pack_Ahead(out, cam + (move == MOVE_LEFT ? 0x4000 : -0x4000), 20.f * k, 9.f * k);
        return;
    }
    if (move == MOVE_UP)
        out->y = 30.f * k;
    else if (move == MOVE_DOWN)
        out->y = -9.f * k;
}

static void Dare_Dance(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    int stick;

    if (sDare.dance == DANCE_LOOK)
    {
        /* The nearest one that can see him */
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        sDare.dancer = Brawl_NearestEnemy(play, &link->actor.world.pos, DANCE_RANGE);
        if (!sDare.dancer)
            return;
        sDare.dancerAt = sDare.dancer->world.pos;
        if (Pack_Blocked(play, &link->actor.world.pos, &sDare.dancerAt))
        {
            sDare.dancer = NULL;
            return;
        }
        sDare.dance = DANCE_INTRO;
        sDare.danceAge = 0;
        sDare.dancerYaw = Wild_Yaw(&sDare.dancerAt, &link->actor.world.pos);
        sDare.danceCam = Wild_Yaw(&link->actor.world.pos, &sDare.dancerAt);
        for (int i = 0; i < MOVES; ++i)
            sDare.moves[i] = Pack_Rand(4);
        PlaySound(SFX_FOUND);
        PlaySound(SFX_LAUGH);
        return;
    }
    if (!Dare_DancerOk(play))
    {
        Dare_DanceOver(play);
        Pack_End(CHAOS_DANCE_BATTLE);
        return;
    }
    input = Wild_Input(play);
    stick = Dare_StickMove(input);
    Brawl_BlockInput(input);
    Pack_Hold();
    Pack_FreezeAll(play, 2, 1);
    Wild_Safe(link);
    Brawl_Turn(link, sDare.danceCam);
    sDare.danceAge++;
    to.x = to.y = to.z = 0.f;
    switch (sDare.dance)
    {
    case DANCE_INTRO:
        if (sDare.danceAge % BEAT == 0)
            PlaySound(SFX_THUD);
        if (sDare.danceAge < 3 * BEAT)
            break;
        sDare.dance = DANCE_SHOW;
        sDare.danceAge = 0;
        sDare.move = 0;
        break;
    case DANCE_SHOW:
        if (sDare.danceAge % (BEAT + 5) == 1)
        {
            PlaySound(SFX_CURSOR);
            PlaySound(SFX_THUD);
        }
        Dare_MoveAt(sDare.moves[sDare.move], sDare.danceAge % (BEAT + 5), sDare.danceCam - 0x4000, &to);
        if (sDare.danceAge % (BEAT + 5) != BEAT + 4 || ++sDare.move < MOVES)
            break;
        sDare.dance = DANCE_COPY;
        sDare.danceAge = 0;
        sDare.move = MOVE_NONE;
        sDare.made = 0;
        sDare.stickBack = 0;
        PlaySound(SFX_TARGET);
        break;
    case DANCE_COPY:
        if (stick == MOVE_NONE)
        {
            sDare.stickBack = 1;
            if (sDare.danceAge < DANCE_THINK)
                break;
        }
        else if (!sDare.stickBack)
            break;
        sDare.stickBack = 0;
        sDare.danceAge = 0;
        sDare.move = stick;
        if (stick != sDare.moves[sDare.made])
        {
            /* He is out */
            sDare.dance = DANCE_LOST;
            PlaySound(SFX_ERROR);
            PlaySound(SFX_LAUGH);
            break;
        }
        PlaySound(SFX_DECIDE);
        PlaySound(SFX_THUD);
        if (++sDare.made < MOVES)
            break;
        sDare.dance = DANCE_WON;
        PlaySound(SFX_CHIME);
        break;
    case DANCE_WON:
        if (sDare.danceAge < 2 * BEAT)
            break;
        /* Out it goes */
        sDare.dancer->world.pos = sDare.dancerAt;
        sDare.dancer->freezeTimer = 0;
        Brawl_Knock(sDare.dancer, sDare.danceCam, 90.f);
        Pack_Burst(&sDare.dancer->focus.pos, PART_STAR, 16, 6.f, 0xffe060ff);
        PlaySound(SFX_HAMMER);
        Brawl_Defeat(play, sDare.dancer, ARROW_PLAIN);
        sDare.dancer = NULL;
        sDare.dance = DANCE_NONE;
        Pack_End(CHAOS_DANCE_BATTLE);
        return;
    case DANCE_LOST:
        /* It laughs, bouncing */
        to.y = fabsf(Math_SinS((s16)(sDare.danceAge * 0x1400))) * 12.f;
        if (sDare.danceAge < 2 * BEAT)
            break;
        sDare.dancer->world.pos = sDare.dancerAt;
        sDare.dancer = NULL;
        sDare.dance = DANCE_NONE;
        link->actor.freezeTimer = 0;
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Trip(play, link);
        ChaosBase_Fling(sDare.danceCam + 0x8000, 9.f, 10);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 16, 6.f, 0xffe060ff);
        PlaySound(SFX_HAMMER);
        Pack_End(CHAOS_DANCE_BATTLE);
        return;
    }
    /* It is held where it stood, but for its steps */
    sDare.dancer->world.pos.x = sDare.dancerAt.x + to.x;
    sDare.dancer->world.pos.y = sDare.dancerAt.y + to.y;
    sDare.dancer->world.pos.z = sDare.dancerAt.z + to.z;
    sDare.dancer->shape.rot.y = sDare.dancer->world.rot.y = sDare.dancerYaw;
}

static int Dare_Dancing(void)
{
    return sDare.dance > DANCE_LOOK;
}

static void Dare_DanceView(PlayState* play, Player* link)
{
    Vec3f at;
    Vec3f eye;
    f32 d;

    /* Both of them from the side, Link on the left */
    d = Pack_DistXZ(&link->actor.world.pos, &sDare.dancerAt);
    at = Pack_Ahead(&link->actor.world.pos, sDare.danceCam, d * 0.5f, 30.f);
    eye = Pack_Ahead(&at, sDare.danceCam - 0x4000, 130.f + d * 0.7f, 34.f);
    Pack_Camera(play, &at, &eye, 0);
    play->view.eye = eye;
    play->view.at = at;
    play->view.up.x = play->view.up.z = 0.f;
    play->view.up.y = 1.f;
}

static void Dare_Arrow(Gfx** dl, f32 x, f32 y, f32 r, int move, u32 rgba)
{
    f32 s;
    f32 a;
    f32 b;
    f32 side;

    s = r * 0.56f;
    Art_Circle(dl, x, y + 1.5f, r, 0x00000090);
    Art_Badge(dl, ART_KNOB, x, y, r * 1.06f, rgba);
    switch (move)
    {
    case MOVE_UP:
    case MOVE_DOWN:
        side = move == MOVE_UP ? 1.f : -1.f;
        Art_Triangle(dl, x, y - s * side, s, s * 1.2f * side, 0xffffffff);
        if (move == MOVE_UP)
            Art_Fill(dl, x - s * 0.36f, y + s * 0.2f, x + s * 0.36f, y + s, 0xffffffff);
        else
            Art_Fill(dl, x - s * 0.36f, y - s, x + s * 0.36f, y - s * 0.2f, 0xffffffff);
        break;
    default:
        side = move == MOVE_LEFT ? 1.f : -1.f;
        for (int i = 0; i < 12; ++i)
        {
            /* Its head, a slice at a time, then its shaft */
            a = x + (-s + i * s * 0.1f) * side;
            b = a + s * 0.12f * side;
            Art_Fill(dl, a < b ? a : b, y - (i + 1) * s / 12.f, a < b ? b : a, y + (i + 1) * s / 12.f, 0xffffffff);
        }
        a = x + s * 0.2f * side;
        b = x + s * side;
        Art_Fill(dl, a < b ? a : b, y - s * 0.36f, a < b ? b : a, y + s * 0.36f, 0xffffffff);
        break;
    }
}

static void Dare_DrawDance(Gfx** dl)
{
    static const u32 kMoves[4] = { 0x30d060ff, 0xf0c020ff, 0xf05080ff, 0x40a0ffff };
    f32 x;
    f32 r;
    int age;
    int beat;

    /* Lights that sweep on the beat */
    beat = sDare.danceAge / BEAT;
    for (int i = 0; i < 4; ++i)
        Art_Glow(dl, 40.f + i * 80.f, 226.f + Math_SinS((s16)(sDare.frames * 0x500 + i * 0x4000)) * 8.f, 58.f, (kMoves[(i + beat) % 4] & 0xffffff00) | 0x70);
    switch (sDare.dance)
    {
    case DANCE_INTRO:
        Art_Center(dl, 34, "DANCE BATTLE!", 0xffe040ff, 34.f + (BEAT - sDare.danceAge % BEAT) * 0.4f, ART_TITLE);
        return;
    case DANCE_SHOW:
        Art_Center(dl, 26, "Watch...", 0xffffffff, 20.f, ART_TITLE);
        break;
    case DANCE_COPY:
        Art_Center(dl, 26, "Your turn!", 0x80ff90ff, 22.f, ART_TITLE);
#if defined(GAME_OOT)
        Art_Bar(dl, 110, 228, 210, 234, 1.f - (f32)sDare.danceAge / DANCE_THINK, 0xffd040ff);
#endif
        break;
    case DANCE_WON:
        Art_Center(dl, 26, "PERFECT!", 0xffe040ff, 30.f, ART_TITLE);
        break;
    case DANCE_LOST:
        Art_Center(dl, 26, "WRONG STEP!", 0xff5040ff, 28.f, ART_TITLE);
        break;
    }
#if defined(GAME_MM)
    /* Over the clock, which stays */
    Art_Panel(dl, 56.f, DANCE_ROW - 26.f, 264.f, 237.f, 0x201838f0, 0x100c20f0, 0x8070c0ff);
    if (sDare.dance == DANCE_COPY)
        Art_Bar(dl, 110, 228, 210, 234, 1.f - (f32)sDare.danceAge / DANCE_THINK, 0xffd040ff);
#endif
    for (int i = 0; i < MOVES; ++i)
    {
        x = 85.f + i * 50.f;
        if (sDare.dance == DANCE_SHOW)
        {
            if (i > sDare.move)
                continue;
            age = i == sDare.move ? sDare.danceAge % (BEAT + 5) : BEAT;
            r = age < 6 ? 25.f - age : 18.f;
            Dare_Arrow(dl, x, DANCE_ROW, r, sDare.moves[i], kMoves[sDare.moves[i]]);
            continue;
        }
        if (i < sDare.made)
            Dare_Arrow(dl, x, DANCE_ROW, i == sDare.made - 1 && sDare.danceAge < 6 ? 25.f - sDare.danceAge : 18.f, sDare.moves[i], kMoves[sDare.moves[i]]);
        else if (sDare.dance == DANCE_LOST)
            Dare_Arrow(dl, x, DANCE_ROW, 18.f, sDare.moves[i], i == sDare.made ? 0xff3020ff : 0x606068ff);
        else
        {
            Art_Ring(dl, x, DANCE_ROW, 18.f, 2.f, i == sDare.made ? 0xffffffff : 0xffffff80);
            Art_Text(dl, x - 4.f, DANCE_ROW - 9.f, "?", 0xffffffc0, 18.f, ART_SHADOW);
        }
    }
}

/*
 * Karma
 */
static int Dare_Breakable(Actor* a)
{
    return a->id == ACTOR_OBJ_TSUBO || a->id == ACTOR_EN_KUSA || a->id == ACTOR_EN_ISHI || a->id == ACTOR_OBJ_KIBAKO;
}

static void Dare_Broke(const Vec3f* pos)
{
    Vec3f at;

    if (sDare.karma < KARMA_MAX)
        sDare.karma++;
    at = *pos;
    at.y += 34.f;
    Pack_FloatText(&at, "+1", 0xffb040ff, 1);
    PlaySound(SFX_CANCEL);
}

static void Dare_Karma(PlayState* play, Player* link)
{
    DareProp* p;
    DareProp* free;
    int known;

    if (!gChaosState.ctrl)
    {
        /* (Another room's things: not seen again until they are) */
        for (int i = 0; i < WATCHED; ++i)
            sDare.props[i].actor = NULL;
        return;
    }
    if (gPackEv.room)
        memset(sDare.props, 0, sizeof(sDare.props));
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
        Dare_Broke(&gPackEv.killPos[i]);
    for (int i = 0; i < WATCHED; ++i)
        sDare.props[i].seen = 0;
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (!a->update || !Dare_Breakable(a))
            continue;
        known = 0;
        free = NULL;
        for (int i = 0; i < WATCHED; ++i)
        {
            p = &sDare.props[i];
            if (p->actor == a && p->id == a->id)
            {
                p->seen = 1;
                p->pos = a->world.pos;
                known = 1;
                if (a->id == ACTOR_EN_KUSA)
                {
                    if (KUSA_CUT(a) && !p->cut)
                        Dare_Broke(&p->pos);
                    p->cut = KUSA_CUT(a);
                }
                if (a->xzDistToPlayer > 480.f && a != link->heldActor)
                    p->actor = NULL;
                break;
            }
            if (!p->actor && !free)
                free = p;
        }
        if (known || !free || a->xzDistToPlayer > 420.f)
            continue;
        free->actor = a;
        free->id = a->id;
        free->pos = a->world.pos;
        free->seen = 1;
        free->cut = a->id == ACTOR_EN_KUSA && KUSA_CUT(a);
    }
    for (int i = 0; i < WATCHED; ++i)
    {
        p = &sDare.props[i];
        if (!p->actor || p->seen)
            continue;
        /* It was there, and is gone */
        p->actor = NULL;
        if (!p->cut)
            Dare_Broke(&p->pos);
    }
}

/* All of it comes back */
static void Dare_KarmaFalls(PlayState* play, Player* link)
{
    DarePot* p;
    int busy;

    if (!gChaosState.ctrl)
        return;
    if (sDare.karmaWait)
        sDare.karmaWait--;
    busy = 0;
    for (int i = 0; i < KARMA_POTS; ++i)
    {
        p = &sDare.pots[i];
        if (!p->on)
        {
            if (!sDare.karma || sDare.karmaWait)
                continue;
            sDare.karma--;
            sDare.karmaWait = 9;
            p->on = 1;
            p->vy = -4.f;
            p->pos = link->actor.focus.pos;
            p->pos.y += 230.f;
            busy = 1;
            continue;
        }
        busy = 1;
        /* Wherever he runs */
        p->vy -= 1.5f;
        p->pos.y += p->vy;
        p->pos.x += (link->actor.focus.pos.x - p->pos.x) * 0.45f;
        p->pos.z += (link->actor.focus.pos.z - p->pos.z) * 0.45f;
        if (p->pos.y > link->actor.focus.pos.y + 14.f)
            continue;
        p->on = 0;
        PlaySound(NA_SE_EV_POT_BROKEN);
        Wild_Shards(&p->pos, 9, 5.f, 0xc87840ff, 0x8c4820ff);
        Pack_Burst(&p->pos, PART_STAR, 3, 4.f, 0xffe060ff);
        if (link->invincibilityTimer <= 0)
            Pack_Hurt(play, link, QUARTER_HEART, 0);
        else
            Pack_SetHealth(gSave.info.playerData.health > 2 * QUARTER_HEART ? gSave.info.playerData.health - QUARTER_HEART : gSave.info.playerData.health);
    }
    if (!busy && !sDare.karma)
        sDare.falling = 0;
}

static void Dare_DrawPots(PlayState* play)
{
    MtxF f;

    K3_Begin(play, 0);
    for (int i = 0; i < KARMA_POTS; ++i)
    {
        if (!sDare.pots[i].on)
            continue;
        K3_Frame(&f, &sDare.pots[i].pos, (s16)(sDare.frames * 0x500 + i * 0x3000), (s16)(i * 0x2700), 0, 0.9f);
        K3_ModelR(K3M_CLAY_POT, &f, 0.f, -16.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Pop Quiz
 */
static const struct
{
    u8          slot;
    const char* what;
}
kAmmo[] = {
    { ITS_NATIVE_BOMBS, "How many bombs do you have?" },
    { ITS_NATIVE_BOW, "How many arrows do you have?" },
    { ITS_NATIVE_BOMBCHU, "How many Bombchu do you have?" },
#if defined(GAME_OOT)
    { ITS_OOT_SLINGSHOT, "How many Deku Seeds do you have?" },
#endif
};

static void Dare_QuizAsk(void)
{
    int real;
    int step;
    int low;
    int n;

    /* What he has most reason to know */
    sDare.ask = Pack_Rand(3);
    if (sDare.ask == ASK_RUPEES && gSave.info.playerData.rupees < 3)
        sDare.ask = ASK_HEARTS;
    if (sDare.ask == ASK_AMMO)
    {
        n = Pack_Rand(ARRAY_COUNT(kAmmo));
        sDare.ask = ASK_HEARTS;
        for (int i = 0; i < ARRAY_COUNT(kAmmo); ++i, n = (n + 1) % ARRAY_COUNT(kAmmo))
        {
            if (gSave.info.inventory.items[kAmmo[n].slot] == ITEM_NONE || gSave.info.inventory.ammo[kAmmo[n].slot] < 2)
                continue;
            sDare.ask = ASK_AMMO;
            sDare.ammoSlot = n;
            break;
        }
    }
    switch (sDare.ask)
    {
    case ASK_RUPEES:
        real = gSave.info.playerData.rupees;
        step = real > 60 ? 10 + Pack_Rand(8) : 3 + Pack_Rand(5);
        break;
    case ASK_AMMO:
        real = gSave.info.inventory.ammo[kAmmo[sDare.ammoSlot].slot];
        step = 1 + Pack_Rand(real > 10 ? 4 : 2);
        break;
    default:
        /* In quarters */
        real = (gSave.info.playerData.health + 3) / QUARTER_HEART;
        step = 1 + Pack_Rand(3);
        break;
    }
    /* Three in a row, the real one anywhere among them */
    sDare.right = Pack_Rand(3);
    low = real - sDare.right * step;
    if (low < 1)
    {
        sDare.right = 0;
        low = real;
    }
    for (int i = 0; i < 3; ++i)
        sDare.answers[i] = (s16)(low + i * step);
    sDare.quiz = QUIZ_ASK;
    sDare.quizAge = 0;
    PlaySound(SFX_FOUND);
}

static void Dare_QuizTake(void)
{
    switch (sDare.ask)
    {
    case ASK_RUPEES:
        Pack_AddRupees(1 - gSave.info.playerData.rupees);
        break;
    case ASK_AMMO:
        gSave.info.inventory.ammo[kAmmo[sDare.ammoSlot].slot] = 1;
        break;
    default:
        if (gSave.info.playerData.health > ONE_HEART)
            Pack_SetHealth(ONE_HEART);
        break;
    }
}

static void Dare_Quiz(PlayState* play, Player* link)
{
    static const u16 kButtons[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
    ChaosSlot* slot;
    Input* input;
    u16 press;
    int late;

    sDare.quizAge++;
    slot = Pack_Slot(CHAOS_POP_QUIZ);
    if (sDare.quiz == QUIZ_HIDDEN)
    {
        /* (A short one asks at once) */
        if ((sDare.quizAge >= QUIZ_HIDE || !slot || slot->left < 10 * FPS) && gChaosState.ctrl && Pack_Free(link))
            Dare_QuizAsk();
        return;
    }
    input = Wild_Input(play);
    press = input->press.button;
    Brawl_BlockInput(input);
    Pack_Hold();
    Pack_FreezeAll(play, 2, 1);
    if (sDare.quiz == QUIZ_ASK)
    {
        late = !slot || slot->left <= QUIZ_SHOW + 2;
        for (int b = 0; b < 3 && !late; ++b)
        {
            if (!(press & kButtons[b]))
                continue;
            sDare.quiz = b == sDare.right ? QUIZ_RIGHT : QUIZ_WRONG;
            break;
        }
        if (late)
            sDare.quiz = QUIZ_WRONG;
        if (sDare.quiz == QUIZ_ASK)
            return;
        sDare.quizAge = 0;
        PlaySound(sDare.quiz == QUIZ_RIGHT ? SFX_CHIME : SFX_ERROR);
        if (sDare.quiz == QUIZ_WRONG)
            Dare_QuizTake();
        return;
    }
    if (sDare.quizAge < QUIZ_SHOW)
        return;
    sDare.quiz = QUIZ_NONE;
    Pack_End(CHAOS_POP_QUIZ);
}

/* "7 1/4" */
static void Dare_Hearts(char* buf, int quarters)
{
    static const char* const kPart[4] = { "", " 1/4", " 1/2", " 3/4" };

    if (quarters < 4)
    {
        Brawl_Copy(buf, kPart[quarters & 3] + 1);
        return;
    }
    Pack_Number(buf, quarters / 4);
    Brawl_Cat(buf, kPart[quarters & 3]);
}

static void Dare_DrawQuiz(Gfx** dl)
{
    static const u32 kAnswer[3] = { 0xe0a020ff, 0x3080e0ff, 0xc040b0ff };
    static const char* const kLabels[3] = { ART_CLEFT, ART_CDOWN, ART_CRIGHT };
    ChaosSlot* slot;
    char buf[24];
    const char* what;
    f32 y;
    int right;
    int over;

    if (sDare.quiz < QUIZ_ASK)
        return;
    /* A sheet of paper from the teacher */
    Art_Vignette(dl, 0.35f, 0x080020c0);
    Art_Panel(dl, 40, 42, 284, 206, 0x00000060, 0x00000060, 0x00000000);
    Art_Board(dl, ART_PAPER, 36, 38, 280, 202, 0xfffcf0ff, 0xe8e0ccff, 0xb0a488ff);
    for (int i = 0; i < 4; ++i)
    {
        /* Its holes */
        Art_Circle(dl, 47, 62 + i * 38, 4.f, 0xa0967cff);
        Art_Circle(dl, 47.4f, 62.8f + i * 38, 3.4f, 0x181420ff);
    }
    for (int i = 0; i < 9; ++i)
        Art_Fill(dl, 40, 66 + i * 15, 276, 67 + i * 15, 0x90b8e060);
    Art_Fill(dl, 58, 40, 59, 200, 0xe0607080);
    Art_Center(dl, 42, "POP QUIZ", 0xc02828ff, 24.f, ART_DARK_INK);
    what = sDare.ask == ASK_RUPEES ? "How many rupees do you have?" : sDare.ask == ASK_AMMO ? kAmmo[sDare.ammoSlot].what : "How many hearts do you have left?";
    Art_Center(dl, 72, what, 0x202040ff, 12.f, 0);
    over = sDare.quiz != QUIZ_ASK;
    y = 94;
    for (int b = 0; b < 3; ++b)
    {
        right = over && b == sDare.right;
        Art_Panel(dl, 92, y, 236, y + 22, right ? 0x60e070ff : Art_Shade(kAnswer[b], over ? -0.5f : 0.f), right ? 0x209030ff : Art_Shade(kAnswer[b], over ? -0.75f : -0.4f), 0xffffff80);
        Art_Button(dl, kLabels[b], 107, y + 10.5f, 8.5f, 0);
        if (sDare.ask == ASK_HEARTS)
            Dare_Hearts(buf, sDare.answers[b]);
        else
            Pack_Number(buf, sDare.answers[b]);
        Art_Text(dl, 132, y + 2, buf, 0xffffffff, 17.f, ART_OUTLINE);
        y += 26;
    }
    if (!over)
    {
        slot = Pack_Slot(CHAOS_POP_QUIZ);
        if (slot && slot->left > QUIZ_SHOW)
        {
            Pack_Number(buf, (slot->left - QUIZ_SHOW + FPS - 1) / FPS);
            Art_Center(dl, 176, buf, 0xc02828ff, 20.f, 0);
        }
        return;
    }
    if (sDare.quiz == QUIZ_RIGHT)
        Art_Center(dl, 175, "A+", 0x208030ff, 26.f, 0);
    else
        Art_Center(dl, 176, "F: all but one is gone", 0xd02020ff, 18.f, 0);
}

/*
 * Damage Dice
 */
static void Dare_Die(Actor* enemy, const Vec3f* pos)
{
    DareDie* d;

    d = &sDare.dice[0];
    for (int i = 0; i < DICE; ++i)
    {
        if (!sDare.dice[i].on)
        {
            d = &sDare.dice[i];
            break;
        }
        if (sDare.dice[i].age > d->age)
            d = &sDare.dice[i];
    }
    memset(d, 0, sizeof(*d));
    d->on = 1;
    d->enemy = enemy;
    d->pos = *pos;
    d->roll = 1 + Pack_Rand(6);
    for (int i = 0; i < 3; ++i)
        d->spin[i] = (s16)((Pack_Rand(2) ? 1 : -1) * (0x700 + Pack_Rand(0x700)));
    PlaySound(NA_SE_EV_WOOD_BOUND);
}

static void Dare_Dice(PlayState* play, Player* link)
{
    DareDie* d;
    Actor* e;
    int dead;
    int health;

    if (gPackEv.hit && gChaosState.ctrl)
    {
        /* What the hit cost him comes back; the die says what it costs */
        if (gPackEv.hurt > 0 && gSave.info.playerData.health > 0)
            Pack_SetHealth(gSave.info.playerData.health + gPackEv.hurt);
        Dare_Die(NULL, &link->actor.focus.pos);
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        e = gPackEv.hitEnemy[i];
        dead = !Pack_EnemyOk(play, e) || e->colChkInfo.health == 0;
        for (int k = 0; k < gPackEv.kills && k < PACK_HITS; ++k)
            dead |= gPackEv.killed[k] == e;
        if (dead)
            continue;
        health = e->colChkInfo.health + gPackEv.hitDamage[i];
        e->colChkInfo.health = health > 255 ? 255 : health;
        Dare_Die(e, &e->focus.pos);
    }
    for (int i = 0; i < DICE; ++i)
    {
        d = &sDare.dice[i];
        if (!d->on)
            continue;
        d->age++;
        if (d->age < ROLL && d->age % 5 == 0)
            PlaySound(NA_SE_EV_WOOD_BOUND);
        if (d->enemy && Pack_EnemyOk(play, d->enemy))
            d->pos = d->enemy->focus.pos;
        else if (!d->enemy)
            d->pos = link->actor.focus.pos;
        if (d->age >= DIE_SHOW)
            d->on = 0;
        if (d->age != ROLL)
            continue;
        /* It lies: that much, in halves of a heart for him */
        PlaySound(d->roll >= 5 ? SFX_HAMMER : SFX_DECIDE);
        if (!d->enemy)
        {
            health = gSave.info.playerData.health - d->roll * HALF_HEART;
            Pack_SetHealth(health < 0 ? 0 : health);
            if (d->roll >= 5)
                Pack_Voice(link, VOICE_FALL);
            continue;
        }
        if (!Pack_EnemyOk(play, d->enemy))
            continue;
        if (d->enemy->colChkInfo.health > d->roll)
            d->enemy->colChkInfo.health -= d->roll;
        else
            Brawl_Defeat(play, d->enemy, ARROW_PLAIN);
        Brawl_HitMark(play, HITMARK_WHITE, &d->enemy->focus.pos);
    }
}

static void Dare_DrawDice(PlayState* play)
{
    /* How each number is turned to face us */
    static const s16 kFace[6][2] = { { 0, 0 }, { 0, -0x4000 }, { 0x4000, 0 }, { -0x4000, 0 }, { 0, 0x4000 }, { 0, -0x8000 } };
    DareDie* d;
    MtxF f;
    MtxF g;
    f32 x;
    f32 y;
    f32 w;
    f32 k;
    f32 s;
    f32 up;

    K3_Begin(play, 0);
    for (int i = 0; i < DICE; ++i)
    {
        d = &sDare.dice[i];
        if (!d->on)
            continue;
        if (!Pack_Project(play, &d->pos, &x, &y, &w))
            continue;
        /* It is thrown next to who was hit, hops, and lies */
        k = d->age < ROLL ? 1.f - (f32)d->age / ROLL : 0.f;
        up = fabsf(Math_CosS((s16)(d->age * 0x1000))) * 46.f * k;
        x = Wild_Clamp(x + 36.f - k * 70.f, 40.f, 280.f);
        y = Wild_Clamp(y - 26.f, 46.f, 200.f) - up;
        s = d->age < ROLL ? 1.7f : d->age < ROLL + 5 ? 2.4f - (d->age - ROLL) * 0.1f : 1.9f;
        if (d->age > DIE_SHOW - 6)
            s *= (DIE_SHOW - d->age) / 6.f;
        Wild_Glass(play, &f, x, y, 26.f, (s16)(d->spin[2] * k * 14.f), s);
        /* First the turn of its throw, a little tilted when it lies, then the number to the front */
        Matrix_Push();
        Matrix_Put(&f);
        Matrix_RotateXS((s16)(0x0a00 + d->spin[0] * k * 16.f), MTXMODE_APPLY);
        Matrix_RotateYS((s16)(-0x0c00 + d->spin[1] * k * 16.f), MTXMODE_APPLY);
        Matrix_RotateXS(kFace[d->roll - 1][0], MTXMODE_APPLY);
        Matrix_RotateYS(kFace[d->roll - 1][1], MTXMODE_APPLY);
        Matrix_Get(&g);
        Matrix_Pop();
        K3_Model(K3M_DIE, &g, 0);
    }
}

/*
 * Bomb Juggler
 */
/* Frames of a throw: quicker the longer he keeps them up */
static int Dare_ThrowTime(void)
{
    int t;

    t = 54 - sDare.juggled / 3;
    return t < 36 ? 36 : t;
}

static int Dare_ComesDown(int i)
{
    int left;

    left = Dare_ThrowTime() - sDare.flight[i];
    return left <= 9 && left >= -3;
}

static void Dare_JuggleStart(void)
{
    /* Up one after the other */
    for (int i = 0; i < BOMBS; ++i)
        sDare.flight[i] = (s16)(-i * Dare_ThrowTime() / BOMBS);
    sDare.juggling = 1;
}

static void Dare_Juggle(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    int press;
    int time;
    int next;

    if (!gChaosState.ctrl)
        return;
    if (sDare.tapped)
        sDare.tapped--;
    if (!sDare.juggling)
    {
        if (sDare.rest)
        {
            sDare.rest--;
            return;
        }
        if (!Pack_Free(link) || (link->stateFlags1 & P1_WATER))
            return;
        sDare.juggled = 0;
        Dare_JuggleStart();
        PlaySound(SFX_IGNITE);
        return;
    }
    input = Wild_Input(play);
    press = input->press.button & A_BUTTON;
    Pack_Release(input, A_BUTTON | B_BUTTON);
    if (!Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sDare.juggling = 0;
        return;
    }
    Actor_PlaySfx(&link->actor, SFX_FUSE);
    time = Dare_ThrowTime();
    next = -1;
    for (int i = 0; i < BOMBS; ++i)
    {
        sDare.flight[i]++;
        if (Dare_ComesDown(i) && (next < 0 || sDare.flight[i] > sDare.flight[next]))
            next = i;
    }
    if (press && next >= 0)
    {
        sDare.flight[next] = 0;
        sDare.juggled++;
        sDare.tapped = 6;
        PlaySound(SFX_SWING);
        return;
    }
    if (press)
        PlaySound(SFX_CANCEL);
    for (int i = 0; i < BOMBS; ++i)
    {
        if (sDare.flight[i] <= time + 3)
            continue;
        /* In his hands */
        sDare.juggling = 0;
        sDare.rest = BLAST_REST;
        pos = link->bodyPartsPos[BP_L_HAND];
        Pack_Explode(play, &pos);
        Pack_Burst(&pos, PART_FLAME, 12, 6.f, 0xffa040ff);
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Voice(link, VOICE_FALL);
        return;
    }
}

static void Dare_DrawJuggle(PlayState* play, Player* link)
{
    Vec3f from;
    Vec3f to;
    Vec3f pos;
    MtxF f;
    f32 k;
    s16 yaw;
    int side;

    yaw = link->actor.shape.rot.y;
    K3_Begin(play, 0);
    for (int i = 0; i < BOMBS; ++i)
    {
        /* From hand to hand, over his head */
        side = (i + sDare.juggled) & 1 ? 1 : -1;
        from = Pack_Ahead(&link->actor.world.pos, yaw, 15.f, 0.f);
        to = Pack_Ahead(&from, yaw + 0x4000, 13.f * side, 0.f);
        from = Pack_Ahead(&from, yaw - 0x4000, 13.f * side, 0.f);
        k = Wild_Clamp((f32)sDare.flight[i] / Dare_ThrowTime(), 0.f, 1.f);
        pos.x = from.x + (to.x - from.x) * k;
        pos.z = from.z + (to.z - from.z) * k;
        pos.y = link->bodyPartsPos[BP_WAIST].y + 13.f + THROW_HIGH * 4.f * k * (1.f - k);
        K3_Frame(&f, &pos, 0, (s16)(sDare.flight[i] * 0x600), 0, 0.75f);
        K3_Bomb(&f, Dare_ComesDown(i) && (sDare.frames & 1));
    }
}

static void Dare_JuggleHud(Gfx** dl)
{
    int now;
    f32 r;

    if (!sDare.juggling)
        return;
    now = 0;
    for (int i = 0; i < BOMBS; ++i)
        now |= Dare_ComesDown(i);
    r = now ? 18.f : 13.f;
    if (now)
    {
        Art_Glow(dl, 160.f, LOW(196.f), 48.f, 0xffe060b0);
        Art_Ring(dl, 160.f, LOW(196.f), r + 5.f, 2.f, 0xffffffe0);
    }
    Art_Button(dl, ART_A, 160.f, LOW(196.f), r, !now && !sDare.tapped);
}

/*
 * The hooks
 */
static int Dare_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_POISONED:
        return gSave.info.playerData.health > ONE_HEART;
    case CHAOS_DANCE_BATTLE:
        return Pack_Free(link) && Brawl_NearestEnemy(play, &link->actor.world.pos, DANCE_RANGE) != NULL;
    case CHAOS_POP_QUIZ:
        return Pack_Free(link);
    case CHAOS_KARMA:
        return !sDare.falling;
    case CHAOS_BOMB_JUGGLER:
        return Pack_Free(link) && !(link->stateFlags1 & P1_WATER);
    }
    return 1;
}

static void Dare_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_POISONED:
        sDare.poison = 0;
        break;
    case CHAOS_TOLL_BOOTH:
        sDare.toll = 0;
        break;
    case CHAOS_DANCE_BATTLE:
        sDare.dance = DANCE_LOOK;
        sDare.dancer = NULL;
        break;
    case CHAOS_KARMA:
        memset(sDare.props, 0, sizeof(sDare.props));
        sDare.karma = 0;
        break;
    case CHAOS_POP_QUIZ:
        sDare.quiz = QUIZ_HIDDEN;
        sDare.quizAge = 0;
        break;
    case CHAOS_DAMAGE_DICE:
        memset(sDare.dice, 0, sizeof(sDare.dice));
        break;
    case CHAOS_BOMB_JUGGLER:
        sDare.juggling = 0;
        sDare.rest = 0;
        break;
    }
}

static int Dare_Fire(PlayState* play, Player* link, int effect)
{
    return 1;
}

static void Dare_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_DANCE_BATTLE:
        if (sDare.dance)
            Dare_DanceOver(play);
        break;
    case CHAOS_KARMA:
        if (!sDare.karma)
            break;
        sDare.falling = 1;
        sDare.karmaWait = FPS / 2;
        Brawl_Banner("KARMA", 0xffb040ff, 2 * FPS);
        PlaySound(SFX_LAUGH);
        break;
    case CHAOS_POP_QUIZ:
        sDare.quiz = QUIZ_NONE;
        break;
    }
}

static void Dare_NewScene(void)
{
    memset(sDare.props, 0, sizeof(sDare.props));
    memset(sDare.pots, 0, sizeof(sDare.pots));
    memset(sDare.dice, 0, sizeof(sDare.dice));
    if (sDare.dance)
        sDare.dance = DANCE_LOOK;
    sDare.dancer = NULL;
    sDare.toll = sDare.skull = 0;
    sDare.juggling = 0;
    sDare.view.set = 0;
    sDare.colorSet = 0;
    if (sDare.quiz > QUIZ_HIDDEN)
        sDare.quiz = QUIZ_HIDDEN;
}

static int Dare_Busy(void)
{
    return sDare.falling;
}

static void Dare_Update(PlayState* play, Player* link)
{
    sDare.frames++;
    if (Dare_On(CHAOS_POISONED))
        Dare_Poison(play, link);
    if (Dare_On(CHAOS_TOLL_BOOTH))
        Dare_Toll(play, link);
    if (Dare_On(CHAOS_DANCE_BATTLE) && sDare.dance)
        Dare_Dance(play, link);
    if (Dare_On(CHAOS_KARMA))
        Dare_Karma(play, link);
    if (sDare.falling)
        Dare_KarmaFalls(play, link);
    if (Dare_On(CHAOS_POP_QUIZ) && sDare.quiz)
        Dare_Quiz(play, link);
    if (Dare_On(CHAOS_DAMAGE_DICE))
        Dare_Dice(play, link);
    if (Dare_On(CHAOS_BOMB_JUGGLER))
        Dare_Juggle(play, link);
}

static void Dare_View(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    Wild_ViewBegin(&sDare.view, &play->view);
    if (!link || !Dare_On(CHAOS_DANCE_BATTLE) || !Dare_Dancing())
        return;
    Dare_DanceView(play, link);
    Wild_ViewEnd(&sDare.view, &play->view);
}

static void Dare_PreDraw(PlayState* play)
{
    if (Dare_On(CHAOS_POISONED))
        Dare_GreenHearts(play);
    if (Dare_On(CHAOS_POP_QUIZ))
    {
        Pack_HideHud(play);
        if (sDare.quiz >= QUIZ_ASK)
            Pack_FullScreen(play);
    }
    if (Dare_On(CHAOS_DANCE_BATTLE) && Dare_Dancing())
        Pack_HideHud(play);
}

static void Dare_PostDraw(PlayState* play)
{
    if (sDare.colorSet)
        Dare_GreenHearts(play);
}

static int Dare_LinkMove(void)
{
    if (sDare.dance != DANCE_COPY && sDare.dance != DANCE_WON)
        return MOVE_NONE;
    return sDare.move;
}

static void Dare_LinkMatrix(Actor* link, PlayState* play)
{
    Vec3f to;
    f32 s;
    f32 k;
    int move;

    if (!Dare_On(CHAOS_DANCE_BATTLE) || !Dare_Dancing())
        return;
    s = link->scale.y > 0.f ? link->scale.y : 0.01f;
    move = Dare_LinkMove();
    if (sDare.dance == DANCE_INTRO || sDare.dance == DANCE_SHOW || move == MOVE_NONE || sDare.danceAge >= BEAT)
    {
        /* He keeps the beat */
        Matrix_Translate(0.f, -fabsf(Math_SinS((s16)(sDare.frames * (0x8000 / BEAT)))) * 2.f / s, 0.f, MTXMODE_APPLY);
        return;
    }
    /* In his own frame: he faces the other one, the camera is on his right */
    Dare_MoveAt(move, sDare.danceAge, 0x4000, &to);
    k = Math_SinS((s16)(sDare.danceAge * (0x8000 / BEAT)));
    Matrix_Translate(to.x / s, to.y / s, to.z / s, MTXMODE_APPLY);
    if (move == MOVE_UP)
        Matrix_RotateYS((s16)(sDare.danceAge * (0x10000 / BEAT)), MTXMODE_APPLY);
    else if (move != MOVE_DOWN)
        Matrix_RotateXS((s16)(move == MOVE_LEFT ? -0x1000 * k : 0x1000 * k), MTXMODE_APPLY);
}

static void Dare_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    int move;
    int left;
    f32 k;

    left = limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_L_FOREARM;
    if (Dare_On(CHAOS_BOMB_JUGGLER) && sDare.juggling)
    {
        /* Both hands before him, one up after the other */
        k = Math_SinS((s16)(sDare.flight[0] * (0x10000 * BOMBS / 2 / 54) + (left ? 0x8000 : 0)));
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = 0;
            rot->z = 0x7400;
        }
        else if (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM)
        {
            rot->x = 0;
            rot->y = 0;
            rot->z = (s16)(-0x3000 - k * 0xc00);
        }
        return;
    }
    if (!Dare_On(CHAOS_DANCE_BATTLE) || !Dare_Dancing())
        return;
    move = Dare_LinkMove();
    if (move == MOVE_NONE || sDare.danceAge >= BEAT)
        return;
    switch (limbIndex)
    {
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* Up: both arms; to a side: that one's, straight out */
        rot->x = rot->y = 0;
        if (move == MOVE_UP)
            rot->z = 0x0400;
        else if (move == MOVE_DOWN)
            rot->z = 0x4000;
        else
            rot->z = move == MOVE_RIGHT ? 0x4000 : (s16)0xb000;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        if (move == MOVE_DOWN)
            rot->z = (s16)0x5800;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        if (move == MOVE_DOWN)
            rot->z = 0x5000;
        break;
    }
}

static void Dare_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Dare_On(CHAOS_POISONED))
        Dare_DrawSkull(play);
    if (Dare_On(CHAOS_TOLL_BOOTH) && sDare.toll)
        Dare_DrawBooth(play);
    if (sDare.falling)
        Dare_DrawPots(play);
    if (Dare_On(CHAOS_DAMAGE_DICE))
        Dare_DrawDice(play);
    if (Dare_On(CHAOS_BOMB_JUGGLER) && sDare.juggling)
        Dare_DrawJuggle(play, link);
}

static void Dare_DrawHud(PlayState* play, Gfx** dl)
{
    if (Dare_On(CHAOS_DANCE_BATTLE) && Dare_Dancing())
        Dare_DrawDance(dl);
    if (Dare_On(CHAOS_POP_QUIZ))
        Dare_DrawQuiz(dl);
    if (Dare_On(CHAOS_BOMB_JUGGLER))
        Dare_JuggleHud(dl);
}

const ChaosPart kWildDares = {
    .canPick    = Dare_CanPick,
    .start      = Dare_Start,
    .fire       = Dare_Fire,
    .busy       = Dare_Busy,
    .end        = Dare_End,
    .update     = Dare_Update,
    .newScene   = Dare_NewScene,
    .view       = Dare_View,
    .preDraw    = Dare_PreDraw,
    .postDraw   = Dare_PostDraw,
    .drawHud    = Dare_DrawHud,
    .linkMatrix = Dare_LinkMatrix,
    .limb       = Dare_Limb,
    .drawWorld  = Dare_DrawWorld,
};
