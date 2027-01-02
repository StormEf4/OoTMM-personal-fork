/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): from
 * other games. Tyrant, Night Shift, Power Pellet, Cross Blast, Angry Cuccos,
 * Bonfire and Sanity Meter. (Thwomps: sky.c; Sumo Ring: foes.c.)
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include <combo/enemy_actor_layout.h>

#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
# define STICK_FIRE(l)  ((l)->unk_860)
#else
# define GROWN          0
# define STICK_FIRE(l)  ((l)->unk_B28)
#endif

#define TYRANT_SPEED    4.4f
#define TYRANT_SIZE     1.2f
#define TYRANT_KNEELS   6               /* Hits */
#define NIGHT_POWER     (17.f * FPS)    /* Night Shift: frames the shutter can stay down in all */
#define NIGHT_LATE      (FPS + FPS / 2)
#define SCARE           (FPS + 4)
#define GHOSTS          4
#define PELLET_FRAMES   (8 * FPS)
#define CROSSES         5
#define CROSS_REACH     620.f
#define CROSS_FRAMES    30
#define BIRDS           4
#define BIRD_G          0.95f
#define SLING_UP        128.f
#define REST            (3 * FPS)
#define SANE_OUT        (30.f * FPS)    /* Sanity Meter: without a fire */
#define SANE_IN         (6.f * FPS)
#define VISIONS         3

enum { TYRANT_AWAY, TYRANT_WALKS, TYRANT_PUNCHES, TYRANT_KNEELS_DOWN };
enum { BIRD_PLAIN, BIRD_BIG, BIRD_FAST, BIRD_BOMB };

static struct
{
    u16         frames;
    WildView    view;
    /* Tyrant */
    ZanyWalker  tyrant;
    u8          tyrantDoes;
    u16         tyrantTime;
    u8          tyrantHits;
    u8          tyrantSlow;
    u8          tyrantStuck;
    u8          tyrantHurt;
    u8          tyrantDoor;     /* He comes in where Link did */
    Vec3f       door;
    /* Night Shift */
    f32         power;
    f32         shut;
    u8          stage;          /* How near it is: 3, at the glass */
    u8          scare;
    u8          bangs;
    u16         stageTime;
    Vec3f       owl;
    /* Power Pellet */
    struct
    {
        Vec3f   pos;
        s16     yaw;
        u8      eyes;           /* Only its eyes are left, on their way back */
    }
    ghosts[GHOSTS];
    Vec3f       maze;           /* Where they come from */
    Vec3f       pellet;
    u8          pelletOn;
    u16         pelletWait;
    u16         mighty;         /* Frames he can eat them */
    u8          eaten;
    u16         scatter;
    /* Cross Blast */
    struct
    {
        Vec3f   pos;
        u8      age;
        u8      hit;
        f32     reach[4];
    }
    crosses[CROSSES];
    Actor*      blown[CROSSES];
    u16         bombWait;
    /* Angry Cuccos */
    Vec3f       sling;
    s16         slingYaw;
    u8          slingOn;
    u8          slingTime;
    u8          shot;
    struct
    {
        Vec3f   pos;
        Vec3f   vel;
        u8      kind;           /* + 1; 0: none */
        u8      age;
        u8      down;
        s16     spin;
    }
    birds[BIRDS];
    /* Bonfire */
    Vec3f       fire;
    u8          fireOn;
    u8          still;
    u8          rest;
    u16         restWait;
    /* Sanity Meter */
    f32         sane;           /* 1 to 0 */
    Vec3f       torch;
    u8          torchOn;
    u16         torchTime;
    u8          warm;
    u16         whisper;
    u16         scareWait;
    struct
    {
        Vec3f   pos;
        u8      kind;           /* 0: none, 1: a face, 2: himself */
        u8      time;
    }
    visions[VISIONS];
}
sGames;

static int Games_On(int effect)
{
    return Pack_Running(effect);
}

static void Games_Strike(PlayState* play, Player* link, s16 damage, s16 yaw, f32 speed)
{
    if (damage)
        Pack_Hurt(play, link, damage, 0);
    ChaosBase_Fling(yaw, speed, 9);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
}

static f32 Games_Near(Player* link, const Vec3f* at)
{
    if (fabsf(at->y - link->actor.world.pos.y) > 70.f)
        return 9999.f;
    return Pack_DistXZ(at, &link->actor.world.pos);
}

/* Fire that stands at `at`, about 40 * size tall: after K3_Begin(play, 1) */
static void Games_DrawFire(const Vec3f* at, f32 size, int seed)
{
    Zany_Fire(at, size, sGames.frames, seed);
}

/*
 * Tyrant
 */
static void Games_TyrantHides(u16 frames)
{
    sGames.tyrantDoes = TYRANT_AWAY;
    sGames.tyrantTime = frames;
    sGames.tyrantStuck = 0;
}

static void Games_TyrantComes(PlayState* play, Player* link)
{
    Vec3f at;

    if (sGames.tyrantDoor)
    {
        /* Through the same door as he, once he is out of the way */
        at = sGames.door;
        if (Pack_DistXZ(&at, &link->actor.world.pos) < 90.f && sGames.tyrantDoor++ < 60)
        {
            sGames.tyrantTime = 2;
            return;
        }
        sGames.tyrantDoor = 0;
    }
    else
    {
        /* From behind the camera, if there is room */
        for (int i = 0; ; ++i)
        {
            if (!Pack_Spot(play, &link->actor.world.pos, 230.f, 420.f, &at))
            {
                sGames.tyrantTime = FPS / 2;
                return;
            }
            if (i == 5 || Pack_Outside(play, &at, 0.f))
                break;
        }
    }
    sGames.tyrant.pos = at;
    sGames.tyrant.yaw = Wild_Yaw(&at, &link->actor.world.pos);
    sGames.tyrantDoes = TYRANT_WALKS;
    sGames.tyrantTime = 0;
    PlaySound(NA_SE_EV_IRON_DOOR_OPEN);
    PlaySound(NA_SE_EN_VALVAISA_LAND);
    Pack_Quake(play, 4, 8);
}

static void Games_Tyrant(PlayState* play, Player* link)
{
    Vec3f mid;
    f32 d;
    s16 was;

    if (!gChaosState.ctrl)
        return;
    if (sGames.tyrantDoes == TYRANT_AWAY)
    {
        if (!sGames.tyrantTime || !--sGames.tyrantTime)
            Games_TyrantComes(play, link);
        return;
    }
    if (sGames.tyrantSlow)
        sGames.tyrantSlow--;
    if (sGames.tyrantHurt)
        sGames.tyrantHurt--;
    mid = sGames.tyrant.pos;
    mid.y += 52.f;
    if (!sGames.tyrantHurt && sGames.tyrantDoes != TYRANT_KNEELS_DOWN && Zany_Struck(play, link, &mid, 62.f))
    {
        /* He hardly notices */
        sGames.tyrantHurt = 12;
        sGames.tyrantSlow = 3 * FPS;
        PlaySound(NA_SE_EN_IRONNACK_ARMOR_HIT);
        Brawl_HitMark(play, HITMARK_METAL, &link->bodyPartsPos[BP_L_HAND]);
        if (++sGames.tyrantHits >= TYRANT_KNEELS)
        {
            sGames.tyrantHits = 0;
            sGames.tyrantDoes = TYRANT_KNEELS_DOWN;
            sGames.tyrantTime = 0;
            PlaySound(NA_SE_EN_REDEAD_DAMAGE);
        }
    }
    sGames.tyrantTime++;
    d = Games_Near(link, &sGames.tyrant.pos);
    switch (sGames.tyrantDoes)
    {
    case TYRANT_KNEELS_DOWN:
        sGames.tyrant.speed = 0.f;
        if (sGames.tyrantTime == 8)
            Pack_Quake(play, 4, 8);
        if (sGames.tyrantTime > 4 * FPS)
        {
            sGames.tyrantDoes = TYRANT_WALKS;
            PlaySound(NA_SE_EN_REDEAD_CRY);
        }
        return;
    case TYRANT_PUNCHES:
        sGames.tyrant.speed = 0.f;
        if (sGames.tyrantTime == 9)
        {
            PlaySound(NA_SE_EN_IRONNACK_SWING_AXE);
            if (d < 72.f && ABS((s16)(Wild_Yaw(&sGames.tyrant.pos, &link->actor.world.pos) - sGames.tyrant.yaw)) < 0x2800)
            {
                PlaySound(NA_SE_EN_VALVAISA_LAND);
                Games_Strike(play, link, ONE_HEART + HALF_HEART, sGames.tyrant.yaw, 17.f);
                Zany_Launch(link, 9.f);
                Pack_Quake(play, 5, 8);
            }
        }
        if (sGames.tyrantTime > 26)
            sGames.tyrantDoes = TYRANT_WALKS;
        return;
    }
    was = sGames.tyrant.step;
    Zany_Walk(play, &sGames.tyrant, &link->actor.world.pos, sGames.tyrantSlow ? 1.7f : TYRANT_SPEED, 0x400);
    sGames.tyrant.step -= (s16)(sGames.tyrant.speed * 0x1c0);
    if (sGames.tyrant.speed > 0.f && (was ^ sGames.tyrant.step) < 0)
    {
        /* Those steps */
        PlaySound(d < 240.f ? NA_SE_EN_IRONNACK_WALK : NA_SE_EV_KNIGHT_WALK);
        if (d < 200.f)
            Pack_Quake(play, 2, 4);
    }
    if (d < 58.f)
    {
        sGames.tyrantDoes = TYRANT_PUNCHES;
        sGames.tyrantTime = 0;
        return;
    }
    sGames.tyrantStuck = sGames.tyrant.speed > 0.f && fabsf(sGames.tyrant.pos.y - link->actor.world.pos.y) < 120.f ? 0 : sGames.tyrantStuck + 1;
    /* A wall, or too far: he knows another way */
    if (sGames.tyrantStuck > 2 * FPS || Pack_DistXZ(&sGames.tyrant.pos, &link->actor.world.pos) > 850.f)
        Games_TyrantHides(2 * FPS);
}

static void Games_DrawTyrant(PlayState* play)
{
    MtxF f;
    MtxF g;
    s16 s;
    s16 left;
    s16 right;
    s16 bow;
    f32 t;

    if (sGames.tyrantDoes == TYRANT_AWAY)
        return;
    s = sGames.tyrant.speed > 0.f ? (s16)(Math_SinS(sGames.tyrant.step) * (sGames.tyrantSlow ? 0xc00 : 0x1500)) : 0;
    left = s;
    right = -s;
    bow = sGames.tyrantSlow ? 0x380 : 0;
    t = sGames.tyrantTime;
    if (sGames.tyrantDoes == TYRANT_PUNCHES)
    {
        /* Far back, then straight out */
        right = t < 9.f ? (s16)(t * 0x500) : (s16)(-0x4600 * Wild_Clamp((27.f - t) / 14.f, 0.f, 1.f));
        bow = t < 9.f ? -0x300 : 0x700;
    }
    K3_Begin(play, 0);
    Zany_WalkerFrame(&f, &sGames.tyrant, 2.f, TYRANT_SIZE);
    if (sGames.tyrantDoes == TYRANT_KNEELS_DOWN)
    {
        t = Wild_Clamp(t / 7.f, 0.f, 1.f) * Wild_Clamp((4 * FPS - t) / 10.f, 0.f, 1.f);
        Zany_Sub(&f, &f, 0.f, -21.f * t, 0.f, 0, 0, 0, 1.f);
        K3_ModelR(K3M_TYRANT_LEG, &f, 7.f, 40.f, 0.f, (s16)(-0x3a00 * t), 0, 0, 1.f, 1.f - 0.35f * t, 1.f, 0);
        K3_ModelR(K3M_TYRANT_LEG, &f, -7.f, 40.f, 0.f, (s16)(0x3000 * t), 0, 0, 1.f, 1.f, 1.f, 0);
        bow = (s16)(0xc00 * t);
        left = right = (s16)(-0x800 * t);
    }
    else
    {
        K3_ModelR(K3M_TYRANT_LEG, &f, 7.f, 40.f, 0.f, -s, 0, 0, 1.f, 1.f, 1.f, 0);
        K3_ModelR(K3M_TYRANT_LEG, &f, -7.f, 40.f, 0.f, s, 0, 0, 1.f, 1.f, 1.f, 0);
    }
    Zany_Sub(&g, &f, 0.f, 0.f, 0.f, bow, 0, 0, 1.f);
    K3_Model(K3M_TYRANT_BODY, &g, 0);
    K3_ModelR(K3M_TYRANT_ARM, &g, 17.f, 74.f, 0.f, left, 0, 0x300, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_TYRANT_ARM, &g, -17.f, 74.f, 0.f, right, 0, -0x300, 1.f, 1.f, 1.f, 0);
}

/* The nearer, the darker it gets */
static void Games_TyrantDark(Player* link, Gfx** dl)
{
    f32 k;

    if (sGames.tyrantDoes == TYRANT_AWAY)
        return;
    k = Wild_Clamp((330.f - Pack_DistXZ(&sGames.tyrant.pos, &link->actor.world.pos)) / 260.f, 0.f, 1.f);
    if (k > 0.f)
        Art_Vignette(dl, 0.5f + k * 0.3f, 0x18000000 | (u32)(k * (170.f + 40.f * Math_SinS((s16)(sGames.frames * 0xc00)))));
}

/*
 * Night Shift
 */
static void Games_OwlMoves(PlayState* play, Player* link)
{
    static const f32 kFar[3] = { 330.f, 205.f, 112.f };

    /* Always somewhere he looks */
    if (sGames.stage < 3)
    {
        for (int i = 0; i < 6; ++i)
        {
            sGames.owl = Pack_Ahead(&link->actor.world.pos, (s16)(Pack_CamYaw(play) + Pack_Rand(0x2400) - 0x1200), kFar[sGames.stage], 0.f);
            if (!Pack_Blocked(play, &link->actor.world.pos, &sGames.owl))
                break;
        }
        sGames.owl.y = Pack_FloorAt(play, &sGames.owl, 60.f);
        if (fabsf(sGames.owl.y - link->actor.world.pos.y) > 120.f)
            sGames.owl.y = link->actor.world.pos.y;
        sGames.stageTime = 2 * FPS + Pack_Rand(2 * FPS);
    }
    else
        sGames.stageTime = NIGHT_LATE;
    PlaySound(sGames.stage ? NA_SE_EV_WOODPLATE_BOUND : NA_SE_EN_OWL_FLUTTER);
}

static void Games_Night(PlayState* play, Player* link)
{
    Input* input;
    int down;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    down = (input->cur.button & L_TRIG) && sGames.power > 0.f && !sGames.scare;
    Pack_Release(input, L_TRIG);
    if (down && sGames.shut == 0.f)
        PlaySound(NA_SE_EV_METALDOOR_CLOSE);
    else if (!down && sGames.shut == 1.f)
        PlaySound(sGames.power > 0.f ? NA_SE_EV_METALDOOR_OPEN : NA_SE_EN_BARI_DEAD);
    Math_StepToF(&sGames.shut, down ? 1.f : 0.f, 0.22f);
    if (down)
    {
        sGames.power -= 1.f / NIGHT_POWER;
        if (sGames.power <= 0.f)
        {
            sGames.power = 0.f;
            Pack_Note(play, "The power is out!", 0xff5040ff);
        }
    }
    if (sGames.scare)
    {
        sGames.scare--;
        return;
    }
    if (sGames.stage == 3 && sGames.shut > 0.9f)
    {
        /* It is not happy about that */
        if (sGames.stageTime % 8 == 0)
        {
            PlaySound(NA_SE_EV_IRON_DOOR_CLOSE);
            Pack_Quake(play, 4, 6);
            sGames.bangs++;
        }
        if (sGames.bangs > 3)
        {
            sGames.bangs = sGames.stage = 0;
            PlaySound(NA_SE_EN_KAICHO_CRY);
            Games_OwlMoves(play, link);
            sGames.stageTime += 2 * FPS;
        }
        if (sGames.stageTime > 1)
            sGames.stageTime--;
        return;
    }
    if (sGames.stageTime && --sGames.stageTime)
        return;
    if (sGames.stage < 3)
    {
        sGames.stage++;
        sGames.bangs = 0;
        Games_OwlMoves(play, link);
        return;
    }
    /* In */
    sGames.scare = SCARE;
    sGames.stage = 0;
    PlaySound(NA_SE_EN_KAICHO_ATTACK);
    PlaySound(NA_SE_EN_REDEAD_AIM);
    Pack_Quake(play, 9, SCARE);
    Pack_Hurt(play, link, 2 * ONE_HEART, 0);
    Pack_Trip(play, link);
    Games_OwlMoves(play, link);
}

static void Games_DrawOwl(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;
    s16 yaw;

    K3_Begin(play, 0);
    if (sGames.scare)
    {
        /* Right in his face */
        k = SCARE - sGames.scare;
        k = k < 5.f ? k / 5.f : 1.f;
        Wild_Glass(play, &f, 160.f + Pack_RandF(-7.f, 7.f), LOW(150.f) + Pack_RandF(-6.f, 6.f), 16.f, (s16)(Pack_RandF(-1.f, 1.f) * 0x600), 2.f + 5.4f * k);
        K3_ModelR(K3M_OWL_HEAD, &f, 0.f, -15.f, -18.f, 0x300, 0, 0, 1.f, 1.f, 1.f, 0);
        return;
    }
    if (sGames.stage == 3)
    {
        /* Looking in from the side, slowly further */
        k = Wild_Clamp((NIGHT_LATE - sGames.stageTime) / 12.f, 0.f, 1.f);
        Wild_Glass(play, &f, 330.f - 70.f * k, LOW(140.f), 16.f, (s16)(0x700 + Math_SinS((s16)(sGames.frames * 0x500)) * 0x200), 4.4f);
        K3_ModelR(K3M_OWL_HEAD, &f, 0.f, -15.f, -18.f, 0, -0x1400, 0, 1.f, 1.f, 1.f, 0);
        return;
    }
    yaw = Wild_Yaw(&sGames.owl, &link->actor.world.pos);
    K3_Frame(&f, &sGames.owl, 0, yaw, 0, 1.2f);
    K3_Model(K3M_OWL_BODY, &f, 0);
    /* Its head stays level while it tilts, once in a while */
    K3_ModelR(K3M_OWL_HEAD, &f, 0.f, 52.f, 0.f, 0, 0, (sGames.frames / 46) & 1 ? 0xb00 : -0x400, 1.f, 1.f, 1.f, 0);
}

static void Games_NightDark(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f at;
    f32 x;
    f32 y;
    f32 w;
    f32 h;
    int out;

    if (sGames.scare)
    {
        Art_Vignette(dl, 0.8f, 0x500000c0);
        return;
    }
    at = link->actor.world.pos;
    at.y += 26.f;
    if (!Pack_Project(play, &at, &x, &y, &w))
        x = 160.f, y = 130.f;
    out = sGames.stage == 3 ? 0x90 : 0xec;
    if (sGames.stage == 3 && (sGames.frames & 3) == 0)
        out = 0xe0;
    Art_Dark(dl, x, y, 124.f, 105.f, 0x00000600 | (u32)out);
    if (sGames.stage < 3)
    {
        /* Its eyes, whatever the dark hides */
        at = sGames.owl;
        at.y += 82.f;
        if (Pack_Project(play, &at, &x, &y, &w) && w > 1.f && (sGames.frames % 70) > 4)
        {
            h = Wild_Clamp(1800.f / w, 1.2f, 13.f);
            Art_Glow(dl, x - h * 1.5f, y, h * 2.6f, 0xffc030d0);
            Art_Circle(dl, x - h * 1.5f, y, h * 0.8f, 0xffe080ff);
            Art_Oval(dl, x - h * 1.5f, y, h * 0.25f, h * 0.7f, 0x100800ff);
            Art_Glow(dl, x + h * 1.7f, y + h * 1.9f, h * 1.2f, 0xff3018c0);
        }
    }
    if (sGames.shut <= 0.f)
        return;
    /* The shutter: ribs of steel, a slot with bars in it, hazard stripes along its edge */
    h = sGames.shut * SCREEN_H;
    for (int i = 0; i < 12; ++i)
    {
        y = h - (i + 1) * 20.f;
        if (y < -20.f)
            break;
        if (i >= 5 && i < 9)
            continue;
        Art_Gradient(dl, 0.f, y, SCREEN_W, y + 20.f, 0x788088ff, 0x40464cff);
        Art_Fill(dl, 0.f, y, SCREEN_W, y + 1.6f, 0xb0b8c0ff);
        Art_Fill(dl, 0.f, y + 18.f, SCREEN_W, y + 20.f, 0x202428ff);
    }
    y = h - 180.f;
    for (int i = 0; i < 9; ++i)
    {
        x = 16.f + i * 36.f;
        Art_Gradient(dl, x - 4.f, y, x + 4.f, y + 80.f, 0x90989eff, 0x50565cff);
        Art_Fill(dl, x - 4.f, y, x - 2.4f, y + 80.f, 0xc0c8d0ff);
    }
    for (int i = -1; i < 11; ++i)
    {
        x = i * 32.f;
        for (int k = 0; k < 4; ++k)
            Art_Fill(dl, x + k * 3.f, h - 12.f + k * 3.f, x + k * 3.f + 16.f, h - 9.f + k * 3.f, 0xf0c020ff);
    }
}

static void Games_NightHud(Gfx** dl)
{
    char buf[24];

    Brawl_Copy(buf, "POWER ");
    Pack_Number(buf + 6, (int)(sGames.power * 100.f + 0.5f));
    Brawl_Cat(buf, "%");
    Art_Board(dl, ART_STEEL, 14.f, LOW(195.f), 112.f, LOW(227.f), 0x384838f0, 0x0c140cf0, 0x70c070ff);
    Art_Text(dl, 21.f, LOW(199.f), buf, sGames.power > 0.25f ? 0x80ff80ff : 0xff6050ff, 11.f, ART_SHADOW);
    Art_Lamp(dl, 103.f, LOW(204.f), 3.2f, sGames.power > 0.25f ? 0x50ff50ff : 0xff4030ff, sGames.power > 0.25f || (sGames.frames & 8));
    Art_Bar(dl, 21.f, LOW(213.f), 105.f, LOW(221.f), sGames.power, sGames.power > 0.25f ? 0x60e060ff : 0xff5040ff);
    if (sGames.stage == 3 && sGames.shut < 0.5f && (sGames.frames & 4))
        Art_Center(dl, LOW(168.f), "HOLD " ART_L " !", 0xff6050ff, 18.f, ART_TITLE);
}

/*
 * Power Pellet
 */
static const u32 kGhosts[GHOSTS] = { 0xf03838ff, 0x38c8f0ff, 0xff90c8ff, 0xffa030ff };

static void Games_Ghosts(PlayState* play, Player* link)
{
    static const s16 kPoints[GHOSTS] = { 5, 10, 20, 50 };
    char buf[12];
    Vec3f to;
    f32 d;
    f32 speed;

    if (!gChaosState.ctrl)
        return;
    if (sGames.mighty)
    {
        sGames.mighty--;
        if (sGames.frames % 10 == 0)
            PlaySound(sGames.mighty < 2 * FPS ? NA_SE_SY_WARNING_COUNT_N : NA_SE_SY_CARROT_RECOVER);
        if (!sGames.mighty)
            sGames.pelletWait = 7 * FPS;
    }
    if (sGames.scatter)
        sGames.scatter--;
    if (!sGames.pelletOn && !sGames.mighty)
    {
        if (sGames.pelletWait)
            sGames.pelletWait--;
        else if (Zany_SpotSeen(play, 190.f, 430.f, &sGames.pellet))
        {
            sGames.pelletOn = 1;
            PlaySound(SFX_BOX);
        }
    }
    if (sGames.pelletOn && Games_Near(link, &sGames.pellet) < 26.f)
    {
        sGames.pelletOn = sGames.eaten = 0;
        sGames.mighty = PELLET_FRAMES;
        PlaySound(NA_SE_EN_DODO_J_EAT);
        PlaySound(NA_SE_SY_PIECE_OF_HEART);
        Pack_Burst(&sGames.pellet, PART_STAR, 14, 5.f, 0xffffc0ff);
        Pack_Note(play, "MIGHTY!", 0xffff60ff);
    }
    for (int i = 0; i < GHOSTS; ++i)
    {
        __typeof__(&sGames.ghosts[0]) g = &sGames.ghosts[i];

        to = link->actor.world.pos;
        speed = 3.5f + i * 0.2f;
        if (g->eyes)
        {
            to = sGames.maze;
            speed = 12.f;
            if (Pack_DistXZ(&g->pos, &to) < 14.f)
                g->eyes = 0;
        }
        else if (sGames.mighty || sGames.scatter)
        {
            /* Away from him */
            to = Pack_Ahead(&g->pos, (s16)(Wild_Yaw(&link->actor.world.pos, &g->pos) + (i - 1.5f) * 0x900), 100.f, 0.f);
            to.y = link->actor.world.pos.y;
            speed = Pack_DistXZ(&g->pos, &link->actor.world.pos) > 420.f ? 0.f : 2.7f;
        }
        else if (i == 1)
            to = Pack_Ahead(&to, link->actor.shape.rot.y, 115.f, 0.f);
        else if (i == 2)
        {
            /* From the other side than the first */
            to.x += (to.x - sGames.ghosts[0].pos.x) * 0.8f;
            to.z += (to.z - sGames.ghosts[0].pos.z) * 0.8f;
        }
        else if (i == 3 && Pack_DistXZ(&g->pos, &to) < 130.f && (sGames.frames & 0x100))
            to = sGames.maze;
        d = Pack_DistXZ(&g->pos, &link->actor.world.pos);
        /* An ambush only makes sense from afar */
        if (d < 100.f && !g->eyes && !sGames.mighty && !sGames.scatter)
            to = link->actor.world.pos;
        Math_ScaledStepToS(&g->yaw, Wild_Yaw(&g->pos, &to), 0xa00);
        if (speed > 0.f)
            g->pos = Pack_Ahead(&g->pos, g->yaw, speed, 0.f);
        Math_StepToF(&g->pos.y, to.y, 4.f);
        if (g->eyes || d > 25.f || fabsf(g->pos.y - link->actor.world.pos.y) > 40.f || !Pack_Free(link))
            continue;
        if (sGames.mighty)
        {
            g->eyes = 1;
            PlaySound(NA_SE_EN_PO_DEAD);
            PlaySound(NA_SE_EN_DODO_J_EAT);
            Pack_AddRupees(kPoints[sGames.eaten]);
            Pack_Number(buf, kPoints[sGames.eaten] * 40);
            Pack_FloatText(&g->pos, buf, 0x80ffffff, 1);
            Pack_Burst(&g->pos, PART_STAR, 10, 4.f, kGhosts[i]);
            if (sGames.eaten < GHOSTS - 1)
                sGames.eaten++;
        }
        else if (!sGames.scatter && link->invincibilityTimer == 0)
        {
            sGames.scatter = 2 * FPS;
            PlaySound(NA_SE_EN_PO_LAUGH);
            Games_Strike(play, link, HALF_HEART, g->yaw, 8.f);
        }
    }
}

static void Games_DrawGhosts(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    Vec3f top;
    u32 color;
    int blink;

    blink = sGames.mighty && sGames.mighty < 2 * FPS && (sGames.frames & 4);
    K3_Begin(play, 0);
    for (int i = 0; i < GHOSTS; ++i)
    {
        pos = sGames.ghosts[i].pos;
        pos.y += 4.f + Math_SinS((s16)(sGames.frames * 0x800 + i * 0x4000)) * 3.f;
        if (Pack_Outside(play, &pos, 40.f))
            continue;
        K3_Frame(&f, &pos, 0, sGames.ghosts[i].yaw, 0, 1.2f);
        if (sGames.ghosts[i].eyes)
        {
            K3_Model(K3M_GHOST_EYES, &f, 0);
            continue;
        }
        color = sGames.mighty ? (blink ? 0xf0f0ffff : 0x2030d0ff) : kGhosts[i];
        /* Its hem turns: it glides on it */
        K3_ModelR(K3M_MAZE_GHOST, &f, 0.f, 0.f, 0.f, 0, (s16)((sGames.frames / 3) * 0x924), 0, 1.f, 1.f, 1.f, color);
        K3_Model(sGames.mighty ? K3M_GHOST_FRIGHT : K3M_GHOST_EYES, &f, 0);
    }
    if (!sGames.pelletOn)
        return;
    pos = sGames.pellet;
    pos.y += 20.f + Math_SinS((s16)(sGames.frames * 0x500)) * 3.f;
    K3_Glow(1);
    K3_At(K3_BALL, &pos, 15.f + Math_SinS((s16)(sGames.frames * 0x1400)) * 2.f, 0xffffe0ff);
    K3_Begin(play, 1);
    K3_Halo(&pos, 90.f + Math_SinS((s16)(sGames.frames * 0x1400)) * 16.f, 0xffff90c0);
    top = pos;
    top.y += 260.f;
    K3_Ray(&pos, &top, 26.f, 0xffe86090);
}

/*
 * Cross Blast
 */
static void Games_Cross(PlayState* play, Player* link)
{
    Vec3f at;
    Vec3f to;
    Actor* a;
    f32 along;
    f32 side;
    int known;

    if (!gChaosState.ctrl)
        return;
    /* A few more bombs than he has himself */
    if (sGames.bombWait)
        sGames.bombWait--;
    else if (Pack_Spot(play, &link->actor.world.pos, 70.f, 230.f, &at))
    {
        a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, at.x, at.y + 60.f, at.z, 0, 0, 0, 0);
        if (a)
            BOMB_TIMER(a) = 2 * FPS + FPS / 2;
        sGames.bombWait = 3 * FPS + Pack_Rand(2 * FPS);
    }
    /* One that blows up right now */
    for (int i = 0; i < CROSSES; ++i)
    {
        if (sGames.blown[i] && !Pack_ActorOk(play, sGames.blown[i], ACTORCAT_EXPLOSIVE))
            sGames.blown[i] = NULL;
    }
    EACH_ACTOR(b, play, ACTORCAT_EXPLOSIVE)
    {
        if (b->id != ACTOR_EN_BOM || b->params == 0)
            continue;
        known = 0;
        for (int i = 0; i < CROSSES; ++i)
            known |= sGames.blown[i] == b;
        for (int i = 0; i < CROSSES && !known; ++i)
        {
            if (sGames.blown[i])
                continue;
            sGames.blown[i] = b;
            sGames.crosses[i].pos = b->world.pos;
            sGames.crosses[i].age = 1;
            sGames.crosses[i].hit = 0;
            for (int k = 0; k < 4; ++k)
                sGames.crosses[i].reach[k] = 20.f;
            known = 1;
            Zany_SoundAt(play, &b->world.pos, NA_SE_EV_FLAME_OF_FIRE);
        }
    }
    for (int i = 0; i < CROSSES; ++i)
    {
        __typeof__(&sGames.crosses[0]) c = &sGames.crosses[i];

        if (!c->age)
            continue;
        if (++c->age > CROSS_FRAMES)
        {
            c->age = 0;
            continue;
        }
        for (int k = 0; k < 4; ++k)
        {
            at = c->pos;
            at.y += 16.f;
            if (c->age < 16 && c->reach[k] < CROSS_REACH)
            {
                to = Pack_Ahead(&at, (s16)(k * 0x4000), c->reach[k] + 46.f, 0.f);
                if (!Pack_Blocked(play, &c->pos, &to))
                    c->reach[k] += 46.f;
            }
            if (c->age > CROSS_FRAMES - 8)
                continue;
            EACH_ACTOR(b, play, ACTORCAT_EXPLOSIVE)
            {
                /* The next one, at once */
                along = (b->world.pos.x - at.x) * Math_SinS((s16)(k * 0x4000)) + (b->world.pos.z - at.z) * Math_CosS((s16)(k * 0x4000));
                side = Pack_DistXZ(&b->world.pos, &at);
                side = side * side - along * along;
                if (b->id == ACTOR_EN_BOM && b->params == 0 && along > 0.f && along < c->reach[k] && side < 500.f && BOMB_TIMER(b) > 3)
                    BOMB_TIMER(b) = 3;
            }
            EACH_ACTOR(b, play, ACTORCAT_ENEMY)
            {
                along = (b->world.pos.x - at.x) * Math_SinS((s16)(k * 0x4000)) + (b->world.pos.z - at.z) * Math_CosS((s16)(k * 0x4000));
                side = Pack_DistXZ(&b->world.pos, &at);
                side = side * side - along * along;
                if (c->age % 12 == 5 && Pack_LiveEnemy(b) && along > 0.f && along < c->reach[k] && side < 800.f && fabsf(b->world.pos.y - at.y) < 70.f)
                    Wild_Hit(play, b);
            }
            along = (link->actor.world.pos.x - at.x) * Math_SinS((s16)(k * 0x4000)) + (link->actor.world.pos.z - at.z) * Math_CosS((s16)(k * 0x4000));
            side = Pack_DistXZ(&link->actor.world.pos, &at);
            side = side * side - along * along;
            if (c->hit || along < 0.f || along > c->reach[k] || side > 480.f || Games_Near(link, &c->pos) > CROSS_REACH || link->actor.world.pos.y > at.y + 26.f)
                continue;
            c->hit = 1;
            Games_Strike(play, link, HALF_HEART, (s16)(Wild_Yaw(&at, &link->actor.world.pos)), 7.f);
            Zany_Burn(play, link, 0);
        }
    }
}

static void Games_DrawCross(PlayState* play)
{
    MtxF f;
    Vec3f at;
    f32 k;

    K3_Begin(play, 1);
    for (int i = 0; i < CROSSES; ++i)
    {
        __typeof__(&sGames.crosses[0]) c = &sGames.crosses[i];

        if (!c->age)
            continue;
        k = Wild_Clamp((CROSS_FRAMES - c->age) / 8.f, 0.f, 1.f);
        at = c->pos;
        at.y += 16.f;
        /* (Nothing right at the camera: it would fill the picture) */
        if (Pack_Dist(&at, &play->view.eye) > 170.f)
            K3_LowHalo(&at, 230.f * k, 0xffa040c0);
        for (int w = 0; w < 4; ++w)
        {
            for (f32 d = 0.f; d < c->reach[w]; d += 52.f)
            {
                at = Pack_Ahead(&c->pos, (s16)(w * 0x4000), d, 16.f);
                if (Pack_Outside(play, &at, 60.f) || Pack_Dist(&at, &play->view.eye) < 110.f)
                    continue;
                K3_LowHalo(&at, 96.f * k, 0xff701870);
                K3_Glow(1);
                /* A rolling tongue of fire, on its way out */
                K3_Frame(&f, &at, 0x4000, (s16)(w * 0x4000), 0, 1.f);
                K3_ModelR(K3M_BIG_FIRE, &f, 0.f, -10.f, 0.f, 0, (s16)(sGames.frames * 0x1500 + (int)d * 0x100), 0, 1.25f * k, 1.5f, 1.25f * k, 0);
                K3_Glow(0);
            }
        }
    }
}

/*
 * Angry Cuccos
 */
static const u32 kBirds[4] = { 0xf8f4ecff, 0xe84838ff, 0xffd030ff, 0x383440ff };

static f32 Games_Pull(void)
{
    return sGames.slingTime < 26 ? 0.f : Wild_Clamp((sGames.slingTime - 26) / 22.f, 0.f, 1.f);
}

/* Where the cucco sits in its band */
static Vec3f Games_Pouch(f32 pull)
{
    return Pack_Ahead(&sGames.sling, (s16)(sGames.slingYaw + 0x8000), pull * 74.f - 6.f, SLING_UP - pull * 34.f);
}

static void Games_Sling(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    f32 t;
    f32 floor;

    if (!gChaosState.ctrl)
        return;
    d = Pack_DistXZ(&sGames.sling, &link->actor.world.pos);
    if (!sGames.slingOn || d > 900.f)
    {
        /* At the edge of things: as far away as there is room */
        for (t = 520.f; t > 200.f; t -= 80.f)
        {
            if (Zany_SpotSeen(play, t - 80.f, t, &sGames.sling))
                break;
        }
        if (t <= 200.f)
            return;
        sGames.slingOn = 1;
        sGames.slingTime = 0;
        sGames.slingYaw = Wild_Yaw(&sGames.sling, &link->actor.world.pos);
        Pack_Burst(&sGames.sling, PART_SMOKE, 12, 5.f, 0xd8c8a8c0);
        PlaySound(NA_SE_EV_COME_UP_DEKU_JR);
        return;
    }
    Math_ScaledStepToS(&sGames.slingYaw, Wild_Yaw(&sGames.sling, &link->actor.world.pos), 0x120);
    sGames.slingTime++;
    if (sGames.slingTime == 12)
        PlaySound(NA_SE_EV_CHICKEN_CRY_N);
    if (sGames.slingTime == 26)
        PlaySound(NA_SE_IT_SLING_DRAW);
    if (sGames.slingTime >= 56)
    {
        sGames.slingTime = 0;
        for (int i = 0; i < BIRDS; ++i)
        {
            __typeof__(&sGames.birds[0]) b = &sGames.birds[i];

            if (b->kind)
                continue;
            b->kind = 1 + sGames.shot % 4;
            b->age = b->down = 0;
            b->spin = 0;
            b->pos = Games_Pouch(1.f);
            /* In a high arc, to where he is about to be */
            t = Wild_Clamp(d / 15.f, 14.f, 40.f);
            to = Pack_Ahead(&link->actor.world.pos, link->actor.world.rot.y, LINK_SPEED(link) * t * 0.6f, 10.f);
            b->vel.x = (to.x - b->pos.x) / t;
            b->vel.z = (to.z - b->pos.z) / t;
            b->vel.y = (to.y - b->pos.y) / t + BIRD_G * t * 0.5f;
            break;
        }
        sGames.shot++;
        PlaySound(NA_SE_IT_SLING_SHOT);
        PlaySound(NA_SE_EV_CHICKEN_CRY_A);
    }
    for (int i = 0; i < BIRDS; ++i)
    {
        __typeof__(&sGames.birds[0]) b = &sGames.birds[i];

        if (!b->kind)
            continue;
        b->age++;
        b->vel.y -= BIRD_G;
        if (b->kind - 1 == BIRD_FAST && !b->down && b->vel.y < 0.f && b->vel.y > -BIRD_G - 0.01f)
        {
            /* At its highest, straight at him */
            to = link->actor.world.pos;
            to.y += 20.f;
            t = Pack_Dist(&b->pos, &to) / 21.f;
            if (t > 2.f)
            {
                b->vel.x = (to.x - b->pos.x) / t;
                b->vel.y = (to.y - b->pos.y) / t + BIRD_G * t * 0.5f;
                b->vel.z = (to.z - b->pos.z) / t;
                b->age = 100;
            }
            PlaySound(NA_SE_EN_KAICHO_ATTACK);
        }
        to.x = b->pos.x + b->vel.x;
        to.y = b->pos.y + b->vel.y;
        to.z = b->pos.z + b->vel.z;
        if (Pack_Blocked(play, &b->pos, &to))
        {
            b->vel.x *= -0.5f;
            b->vel.z *= -0.5f;
            b->down = b->down ? b->down : 1;
        }
        else
            b->pos = to;
        b->spin += b->down ? 0x1100 : 0x180;
        t = b->kind - 1 == BIRD_BIG ? 34.f : 24.f;
        to = b->pos;
        to.y -= 20.f;
        if (!b->down && Pack_DistXZ(&b->pos, &link->actor.world.pos) < t && b->pos.y > link->actor.world.pos.y - 10.f && b->pos.y < link->actor.world.pos.y + 60.f)
        {
            b->down = 1;
            if (b->kind - 1 != BIRD_BOMB)
            {
                Games_Strike(play, link, b->kind - 1 == BIRD_BIG ? ONE_HEART : HALF_HEART, Wild_Way(b->vel.x, b->vel.z), 10.f);
                b->vel.x *= -0.3f;
                b->vel.z *= -0.3f;
                b->vel.y = 6.f;
            }
        }
        floor = Pack_FloorAt(play, &b->pos, 40.f);
        if (b->pos.y < floor + 6.f || b->age > 8 * FPS || b->pos.y < link->actor.world.pos.y - 600.f)
        {
            b->pos.y = floor + 6.f;
            b->vel.y = fabsf(b->vel.y) * 0.4f;
            b->vel.x *= 0.6f;
            b->vel.z *= 0.6f;
            if (!b->down || b->down == 1)
            {
                Pack_Burst(&b->pos, PART_SMOKE, 5, 3.f, 0xe0d8c8c0);
                Zany_SoundAt(play, &b->pos, NA_SE_EV_CHICKEN_CRY_A);
                b->down = 2;
            }
        }
        if (!b->down)
            continue;
        if (b->kind - 1 == BIRD_BOMB)
        {
            Pack_Explode(play, &b->pos);
            b->kind = 0;
            continue;
        }
        if (++b->down < FPS + 10)
            continue;
        Pack_Burst(&b->pos, PART_CONFETTI, 14, 4.f, kBirds[b->kind - 1]);
        PlaySound(SFX_POP);
        b->kind = 0;
    }
}

static void Games_DrawSling(PlayState* play)
{
    MtxF f;
    Vec3f pouch;
    Vec3f post;
    Vec3f next;
    f32 pull;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < BIRDS; ++i)
    {
        __typeof__(&sGames.birds[0]) b = &sGames.birds[i];

        if (!b->kind || Pack_Outside(play, &b->pos, 60.f))
            continue;
        k = b->kind - 1 == BIRD_BIG ? 1.6f : 1.1f;
        next = b->pos;
        next.y -= 12.f * k;
        K3_Frame(&f, &next, b->down ? b->spin : (s16)-Wild_Way(b->vel.y, sqrtf(b->vel.x * b->vel.x + b->vel.z * b->vel.z)), Wild_Way(b->vel.x, b->vel.z), 0, k);
        K3_Cucco(&f, (s16)(sGames.frames & 1 ? 0x2000 : -0x1000), kBirds[b->kind - 1]);
    }
    if (!sGames.slingOn)
        return;
    pull = Games_Pull();
    K3_Frame(&f, &sGames.sling, 0, sGames.slingYaw, (s16)(sGames.slingTime < 8 && sGames.shot ? Math_SinS((s16)(sGames.slingTime * 0x2800)) * 0x300 : 0), 1.4f);
    K3_Model(K3M_BIG_SLINGSHOT, &f, 0);
    pouch = Games_Pouch(pull);
    if (sGames.slingTime < 6 && sGames.shot)
        /* Still swinging from the last one */
        pouch = Games_Pouch(Math_CosS((s16)(sGames.slingTime * 0x3000)) * 0.5f);
    for (int s = -1; s <= 1; s += 2)
    {
        post.x = f.xx * s * 22.4f + f.xy * 92.f + f.xw;
        post.y = f.yx * s * 22.4f + f.yy * 92.f + f.yw;
        post.z = f.zx * s * 22.4f + f.zy * 92.f + f.zw;
        K3_Beam(&post, &pouch, 4.4f, 0xb83828ff);
    }
    if (sGames.slingTime < 10)
        return;
    pouch.y -= 14.f;
    K3_Frame(&f, &pouch, (s16)(-0x700 * pull), sGames.slingYaw, 0, (sGames.shot % 4 == BIRD_BIG ? 1.6f : 1.1f) * Wild_Clamp((sGames.slingTime - 10) / 8.f, 0.f, 1.f));
    K3_Cucco(&f, (s16)(Math_SinS((s16)(sGames.frames * 0x1000)) * 0x600), kBirds[sGames.shot % 4]);
}

/*
 * Bonfire
 */
static void Games_Bonfire(PlayState* play, Player* link)
{
    char buf[32];
    Input* input;
    int n;

    if (!sGames.fireOn)
    {
        if (!gChaosState.ctrl || !Zany_SpotSeen(play, 80.f, 170.f, &sGames.fire))
            return;
        sGames.fireOn = 1;
        Brawl_Banner("BONFIRE LIT", 0xffb040ff, 50);
        PlaySound(SFX_IGNITE);
        PlaySound(NA_SE_EV_GREAT_FAIRY_APPEAR);
        return;
    }
    if (sGames.frames % 14 == 0)
        Zany_SoundAt(play, &sGames.fire, NA_SE_EV_BURNING);
    if (!gChaosState.ctrl)
        return;
    if (sGames.restWait)
        sGames.restWait--;
    if (sGames.rest)
    {
        input = Wild_Input(play);
        Brawl_Stop(play, input);
        Brawl_BlockInput(input);
        Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &sGames.fire));
        if (++sGames.rest == REST / 2)
        {
            Pack_SetHealth(gSave.info.playerData.healthCapacity);
            PlaySound(NA_SE_SY_HP_RECOVER);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 12, 4.f, 0xff6080ff);
            n = Pack_BringBack(play);
            if (n)
            {
                Pack_Number(buf, n);
                Brawl_Cat(buf, n == 1 ? " enemy is back" : " enemies are back");
                Pack_Note(play, buf, 0xff8060ff);
                PlaySound(NA_SE_EN_PO_BIG_CRY);
            }
        }
        if (sGames.rest > REST)
        {
            sGames.rest = 0;
            sGames.restWait = 6 * FPS;
        }
        return;
    }
    if (Games_Near(link, &sGames.fire) < 16.f && link->invincibilityTimer == 0)
        /* Not that close */
        Zany_Burn(play, link, QUARTER_HEART);
    if (Games_Near(link, &sGames.fire) > 62.f || !Pack_Standing(link) || LINK_SPEED(link) > 0.4f || sGames.restWait)
        sGames.still = 0;
    else if (++sGames.still > 14)
    {
        sGames.still = 0;
        sGames.rest = 1;
        PlaySound(NA_SE_EN_GOLON_SIT_DOWN);
    }
}

static void Games_DrawBonfire(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    if (!sGames.fireOn)
        return;
    K3_Begin(play, 0);
    K3_Frame(&f, &sGames.fire, 0, 0x1200, 0, 1.1f);
    K3_Model(K3M_BONE_FIRE, &f, 0);
    K3_Begin(play, 1);
    pos = sGames.fire;
    pos.y += 6.f;
    Games_DrawFire(&pos, sGames.rest ? 1.5f : 1.1f, 0x1234);
    if (sGames.frames % 4 == 0)
        Pack_Particle(&pos, &(Vec3f){ Pack_RandF(-0.6f, 0.6f), 1.8f, Pack_RandF(-0.6f, 0.6f) }, PART_STAR, 26, 0xffa040ff);
}

/*
 * Sanity Meter
 */
/* Is there a fire he can hold on to? */
static int Games_Warm(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_BG };

    if (STICK_FIRE(link) > 0 || link->isBurning)
        return 1;
    if (sGames.torchOn && Games_Near(link, &sGames.torch) < 95.f)
        return 1;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (a->id == ACTOR_OBJ_SYOKUDAI && ((EnemyNativeTorch*)a)->litTimer && Games_Near(link, &a->world.pos) < 120.f)
                return 1;
        }
    }
#if defined(GAME_OOT)
    EACH_ACTOR(a, play, ACTORCAT_ITEMACTION)
    {
        if (a->id == ACTOR_MAGIC_FIRE)
            return 1;
    }
#endif
    return 0;
}

static void Games_Sanity(PlayState* play, Player* link)
{
    static const u16 kWhispers[] = { NA_SE_EN_FANTOM_VOICE, NA_SE_EN_PO_LAUGH, NA_SE_EN_STALKID_WALK, NA_SE_EN_REDEAD_CRY, NA_SE_EV_IRON_DOOR_OPEN, NA_SE_EN_TWINROBA_LAUGH, NA_SE_EN_WOLFOS_CRY };
    f32 bad;

    if (!gChaosState.ctrl)
        return;
    if (!sGames.torchOn)
    {
        if (Zany_SpotSeen(play, 150.f, 330.f, &sGames.torch))
        {
            sGames.torchOn = 1;
            sGames.torchTime = 5 * FPS;
            Zany_SoundAt(play, &sGames.torch, SFX_IGNITE);
        }
    }
    if (sGames.frames % 4 == 0)
        sGames.warm = Games_Warm(play, link);
    sGames.sane = Wild_Clamp(sGames.sane + (sGames.warm ? 1.f / SANE_IN : -1.f / SANE_OUT), 0.f, 1.f);
    if (sGames.torchOn && Games_Near(link, &sGames.torch) < 95.f && !--sGames.torchTime)
    {
        /* It burns down, and another one lights up */
        sGames.torchOn = 0;
        PlaySound(NA_SE_EV_BURN_OUT);
        Pack_Burst(&sGames.torch, PART_SMOKE, 10, 3.f, 0x605850c0);
    }
    if (Pack_DistXZ(&sGames.torch, &link->actor.world.pos) > 700.f)
        sGames.torchOn = 0;
    if (sGames.scare)
        sGames.scare--;
    bad = 1.f - sGames.sane;
    if (bad > 0.25f && !--sGames.whisper)
    {
        PlaySound(kWhispers[Pack_Rand(ARRAY_COUNT(kWhispers))]);
        sGames.whisper = (u16)(FPS * (6.f - 4.f * bad)) + Pack_Rand(FPS);
    }
    if (!sGames.whisper)
        sGames.whisper = 1;
    for (int i = 0; i < VISIONS; ++i)
    {
        __typeof__(&sGames.visions[0]) v = &sGames.visions[i];

        if (!v->kind)
        {
            if (bad > 0.42f + i * 0.15f && Pack_Rand(50) == 0)
            {
                v->pos = Pack_Ahead(&link->actor.world.pos, (s16)(Pack_CamYaw(play) + Pack_Rand(0x3000) - 0x1800), Pack_RandF(130.f, 260.f), 0.f);
                v->pos.y = Pack_FloorAt(play, &v->pos, 60.f);
                if (fabsf(v->pos.y - link->actor.world.pos.y) < 80.f)
                    v->kind = 1 + Pack_Rand(2);
                v->time = 0;
            }
            continue;
        }
        /* Look closer, and there is nothing */
        if (v->kind == 1 && v->time > 20)
            v->pos = Pack_Ahead(&v->pos, Wild_Yaw(&v->pos, &link->actor.world.pos), 3.f, 0.f);
        if (++v->time < 5 * FPS && Pack_DistXZ(&v->pos, &link->actor.world.pos) > 48.f)
            continue;
        Pack_Burst(&v->pos, PART_SMOKE, 8, 3.f, 0x181018d0);
        PlaySound(NA_SE_EN_PO_DISAPPEAR);
        v->kind = 0;
    }
    if (bad < 0.72f)
        sGames.scareWait = 2 * FPS;
    else if (!--sGames.scareWait)
    {
        sGames.scare = 16;
        sGames.scareWait = 5 * FPS + Pack_Rand(4 * FPS);
        PlaySound(NA_SE_EN_REDEAD_AIM);
        PlaySound(NA_SE_EN_STAL_SAKEBI);
        Pack_Quake(play, 8, 14);
        Pack_Voice(link, VOICE_FALL);
    }
    if (sGames.sane <= 0.f && sGames.frames % (2 * FPS) == 0)
        Pack_Hurt(play, link, QUARTER_HEART, 0);
}

static void Games_DrawSanity(PlayState* play, Player* link)
{
    static const Lights1 kShade = gdSPDefLights1(6, 4, 10, 26, 20, 40, 40, 90, 60);
    MtxF f;
    Vec3f pos;

    if (sGames.torchOn)
    {
        K3_Begin(play, 0);
        K3_Frame(&f, &sGames.torch, 0, 0, 0, 1.15f);
        K3_Model(K3M_TALL_TORCH, &f, 0);
        K3_Begin(play, 1);
        pos = sGames.torch;
        pos.y += 62.f;
        Games_DrawFire(&pos, 0.8f * Wild_Clamp(sGames.torchTime / 30.f, 0.35f, 1.f), 0x3456);
        K3_LowHalo(&pos, 330.f, 0xffa04048);
    }
    K3_Begin(play, 0);
    if (sGames.scare)
    {
        Wild_Glass(play, &f, 160.f + Pack_RandF(-8.f, 8.f), LOW(118.f) + Pack_RandF(-7.f, 7.f), 14.f, (s16)(Pack_RandF(-1.f, 1.f) * 0x700), sGames.scare > 13 ? 4.f + (16 - sGames.scare) * 1.4f : 8.4f);
        K3_ModelR(K3M_SCARE_FACE, &f, 0.f, 0.f, -11.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    }
    for (int i = 0; i < VISIONS; ++i)
    {
        if (sGames.visions[i].kind == 1)
        {
            /* Only a face, high above the ground */
            pos = sGames.visions[i].pos;
            pos.y += 58.f + Math_SinS((s16)(sGames.frames * 0x500)) * 3.f;
            K3_Frame(&f, &pos, 0, Wild_Yaw(&pos, &link->actor.world.pos), (s16)(Math_SinS((s16)(sGames.frames * 0x2b00)) * 0x280), 1.5f);
            K3_Model(K3M_SCARE_FACE, &f, 0);
        }
    }
    for (int i = 0; i < VISIONS; ++i)
    {
        if (sGames.visions[i].kind == 2)
            Wild_DrawLink(play, &sGames.visions[i].pos, 0, Wild_Yaw(&sGames.visions[i].pos, &link->actor.world.pos), 0, link->actor.scale.y * 100.f, &kShade, 0x10081800, NULL, NULL, NULL);
    }
}

static void Games_SanityDark(Gfx** dl)
{
    f32 bad;

    bad = 1.f - sGames.sane;
    if (sGames.scare)
        Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, (sGames.scare & 2) ? 0x40000050 : 0x00000060);
    if (bad > 0.15f)
        Art_Vignette(dl, 0.3f + bad * 0.55f, 0x10001800 | (u32)(bad * (190.f + 40.f * Math_SinS((s16)(sGames.frames * (int)(0x300 + bad * 0x900))))));
}

static void Games_SanityHud(Gfx** dl)
{
    f32 y;
    f32 dy;

    y = LOW(212.f);
    dy = sGames.sane < 0.3f ? Pack_RandF(-1.2f, 1.2f) : 0.f;
    Art_Panel(dl, 14.f, y - 10.f, 126.f, y + 10.f, 0x483460f0, 0x100818f0, 0xa888d0ff);
    Art_Flow(dl, ART_LIQUID, 16.f, y - 8.f, 124.f, y + 8.f, gChaosState.ticks * 0.05f, 0.f, 0.4f, 0xb080ff30);
    Art_Glow(dl, 25.f, y, 13.f, sGames.warm ? 0xffc06080 : sGames.sane < 0.3f ? 0xff303090 : 0x80ff8060);
    Art_Glyph(dl, GLYPH_EYE, 25.f, y + dy, 7.f, sGames.warm ? 0xffc060ff : sGames.sane < 0.3f ? 0xff5050ff : 0xc0f0a0ff);
    Art_Bar(dl, 37.f, y - 4.f, 119.f, y + 4.f, sGames.sane, sGames.warm ? 0xffb040ff : sGames.sane < 0.3f ? 0xe04048ff : 0x70d070ff);
}

/*
 * The hooks
 */
static void Games_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_TYRANT:
        Games_TyrantHides(FPS);
        sGames.tyrantDoor = sGames.tyrantHits = sGames.tyrantSlow = sGames.tyrantHurt = 0;
        break;
    case CHAOS_NIGHT_SHIFT:
        sGames.power = 1.f;
        sGames.shut = 0.f;
        sGames.stage = sGames.scare = sGames.bangs = 0;
        Games_OwlMoves(play, link);
        sGames.stageTime = 3 * FPS;
        PlaySound(NA_SE_EN_BARI_DEAD);
        break;
    case CHAOS_POWER_PELLET:
        if (!Zany_SpotSeen(play, 230.f, 380.f, &sGames.maze))
            sGames.maze = Pack_Ahead(&link->actor.world.pos, 0, 300.f, 0.f);
        for (int i = 0; i < GHOSTS; ++i)
        {
            sGames.ghosts[i].pos = Pack_Ahead(&sGames.maze, (s16)(i * 0x4000), 28.f, 0.f);
            sGames.ghosts[i].yaw = (s16)(i * 0x4000);
            sGames.ghosts[i].eyes = 0;
        }
        sGames.pelletOn = sGames.eaten = 0;
        sGames.pelletWait = FPS;
        sGames.mighty = 0;
        sGames.scatter = FPS;
        PlaySound(NA_SE_EN_PO_BIG_CRY);
        break;
    case CHAOS_CROSS_BLAST:
        sGames.bombWait = FPS;
        memset(sGames.crosses, 0, sizeof(sGames.crosses));
        memset(sGames.blown, 0, sizeof(sGames.blown));
        break;
    case CHAOS_ANGRY_CUCCOS:
        sGames.slingOn = sGames.shot = 0;
        memset(sGames.birds, 0, sizeof(sGames.birds));
        break;
    case CHAOS_BONFIRE:
        sGames.fireOn = sGames.rest = sGames.still = 0;
        sGames.restWait = 0;
        break;
    case CHAOS_SANITY_METER:
        sGames.sane = 1.f;
        sGames.torchOn = sGames.scare = sGames.warm = 0;
        sGames.whisper = 3 * FPS;
        memset(sGames.visions, 0, sizeof(sGames.visions));
        break;
    }
}

static void Games_NewScene(void)
{
    sGames.view.set = 0;
    /* He follows; the rest starts over */
    Games_TyrantHides(2 * FPS);
    sGames.tyrantDoor = 1;
    sGames.door.y = 99999.f;
    sGames.stage = sGames.scare = 0;
    sGames.pelletOn = sGames.slingOn = sGames.fireOn = sGames.rest = sGames.torchOn = 0;
    memset(sGames.crosses, 0, sizeof(sGames.crosses));
    memset(sGames.blown, 0, sizeof(sGames.blown));
    memset(sGames.birds, 0, sizeof(sGames.birds));
    memset(sGames.visions, 0, sizeof(sGames.visions));
}

static void Games_Update(PlayState* play, Player* link)
{
    sGames.frames++;
    if (gPackEv.room || sGames.door.y == 99999.f)
    {
        sGames.door = link->actor.world.pos;
        if (gPackEv.room && Games_On(CHAOS_TYRANT) && sGames.tyrantDoes != TYRANT_AWAY)
        {
            Games_TyrantHides(2 * FPS);
            sGames.tyrantDoor = 1;
        }
        for (int i = 0; i < GHOSTS && Pack_DistXZ(&sGames.maze, &link->actor.world.pos) > 900.f; ++i)
            sGames.ghosts[i].pos = Pack_Ahead(&link->actor.world.pos, (s16)(i * 0x4000), 320.f, 0.f);
        if (Pack_DistXZ(&sGames.maze, &link->actor.world.pos) > 900.f)
            sGames.maze = link->actor.world.pos;
    }
    if (Games_On(CHAOS_TYRANT))
        Games_Tyrant(play, link);
    if (Games_On(CHAOS_NIGHT_SHIFT))
        Games_Night(play, link);
    if (Games_On(CHAOS_POWER_PELLET))
        Games_Ghosts(play, link);
    if (Games_On(CHAOS_CROSS_BLAST))
        Games_Cross(play, link);
    if (Games_On(CHAOS_ANGRY_CUCCOS))
        Games_Sling(play, link);
    if (Games_On(CHAOS_BONFIRE))
        Games_Bonfire(play, link);
    if (Games_On(CHAOS_SANITY_METER))
        Games_Sanity(play, link);
}

/* The world begins to lean */
static void Games_View(PlayState* play)
{
    View* view;
    f32 bad;

    view = &play->view;
    Wild_ViewBegin(&sGames.view, view);
    if (!Games_On(CHAOS_SANITY_METER) || !gChaosState.ctrl || sGames.sane > 0.7f)
        return;
    bad = 0.7f - sGames.sane;
    Wild_ViewRoll(view, (s16)(Math_SinS((s16)(sGames.frames * 0x1a0)) * bad * 0x1c00));
    view->fovy *= 1.f + 0.16f * bad * Math_SinS((s16)(sGames.frames * 0x2f0));
    Wild_ViewEnd(&sGames.view, view);
}

static void Games_PreDraw(PlayState* play)
{
    if (Games_On(CHAOS_SANITY_METER) && gChaosState.ctrl && sGames.sane < 0.4f)
        Pack_Mono(0xd8d0c800 | (u32)((0.4f - sGames.sane) * 560.f), 0);
}

static int Games_Resting(void)
{
    return Games_On(CHAOS_BONFIRE) && sGames.rest;
}

static void Games_LinkMatrix(Actor* link, PlayState* play)
{
    if (Games_Resting())
        Matrix_Translate(0.f, GROWN ? -2500.f : -1500.f, 0.f, MTXMODE_APPLY);
}

static void Games_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (!Games_Resting())
        return;
    /* On the ground, his knees up */
    Wild_SitLimb(limbIndex, rot, 0x7000);
    if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
        rot->z = -0x6400;
}

static void Games_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Games_On(CHAOS_TYRANT))
        Games_DrawTyrant(play);
    if (Games_On(CHAOS_POWER_PELLET))
        Games_DrawGhosts(play);
    if (Games_On(CHAOS_CROSS_BLAST))
        Games_DrawCross(play);
    if (Games_On(CHAOS_ANGRY_CUCCOS))
        Games_DrawSling(play);
    if (Games_On(CHAOS_BONFIRE))
        Games_DrawBonfire(play);
    if (Games_On(CHAOS_SANITY_METER))
        Games_DrawSanity(play, link);
    if (Games_On(CHAOS_NIGHT_SHIFT) && gChaosState.ctrl)
        Games_DrawOwl(play, link);
}

static void Games_DrawUnder(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Games_On(CHAOS_TYRANT))
        Games_TyrantDark(link, dl);
    if (Games_On(CHAOS_SANITY_METER))
        Games_SanityDark(dl);
    if (Games_On(CHAOS_NIGHT_SHIFT))
        Games_NightDark(play, link, dl);
    if (Games_On(CHAOS_BONFIRE) && sGames.rest)
        Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, (u32)(Wild_Clamp(1.f - fabsf(sGames.rest - REST / 2) / 14.f, 0.f, 1.f) * 230.f));
}

static void Games_DrawHud(PlayState* play, Gfx** dl)
{
    if (!gChaosState.ctrl)
        return;
    if (Games_On(CHAOS_NIGHT_SHIFT))
        Games_NightHud(dl);
    if (Games_On(CHAOS_SANITY_METER))
        Games_SanityHud(dl);
}

const ChaosPart kZanyGames = {
    .start      = Games_Start,
    .update     = Games_Update,
    .newScene   = Games_NewScene,
    .view       = Games_View,
    .preDraw    = Games_PreDraw,
    .linkMatrix = Games_LinkMatrix,
    .limb       = Games_Limb,
    .drawWorld  = Games_DrawWorld,
    .drawUnder  = Games_DrawUnder,
    .drawHud    = Games_DrawHud,
};
