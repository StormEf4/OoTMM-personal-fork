/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * the effects about chaos itself that are things in the world: a bar that ran
 * off, a switch, chairs, balls from the sky, a flag, a machine that makes
 * chaos, wires, and a machine that sells its end. One at a time (they are
 * meta effects), so they share what they keep.
 *
 * What starts and ends other effects is done when the module asks
 * (META_TICK...), not in update: a pack may be loaded for it.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"

#define CHAIRS          5
#define CHAIRS_R        92.f
#define BALLS           6
#define BALL_HIGH       520.f
#define BALL_NEAR       46.f
#define WIRES           9
#define WIRE_UP         9.f
#define GEN_HITS        5
#define GEN_STEP        (3 * FPS)
#define PRICE           40
#define LINK_NEAR       34.f

/* Musical Chairs */
enum { CHAIRS_NONE, CHAIRS_SET, CHAIRS_PLAY, CHAIRS_STOP };

/* Vending Machine */
enum { VEND_READY, VEND_STUCK, VEND_FALL };

typedef struct
{
    Vec3f   a;
    Vec3f   b;
    u8      set;
    u8      cut;            /* Frames since he walked into it, counted down */
    s8      side;           /* Which side of it he was on */
}
Wire;

static struct
{
    u16         frames;
    u16         age;
    u8          set;        /* There is a place for it */
    u8          state;
    s16         wait;
    s16         count;
    u8          hit;        /* Frames since it was hit, counted down */
    Vec3f       pos;
    s16         yaw;
    f32         up;         /* Over the ground */
    f32         rise;
    ZanyWalker  w;
    s16         tired;
    Vec3f       goal;
    f32         pull;       /* Kill Switch: its arm, 0 to 1 */
    u32         lastTimer;
    /* Musical Chairs */
    u16         chair[CHAIRS];
    u8          chairs;
    u8          pick;
    s16         turn;
    LoonyTune   tune;
    /* Raining Chaos */
    struct
    {
        Vec3f   pos;        /* Where it comes down */
        f32     up;
        f32     speed;
        u32     color;
        u8      on;
    }
    balls[BALLS];
    Wire        wires[WIRES];
    /* Vending Machine: the can that rolls out */
    u8          can;
    u8          near;
}
sThings;

static int Things_On(int effect)
{
    return gChaosState.slots[META_SLOT].state == SLOT_TIMED && gChaosState.slots[META_SLOT].effect == effect;
}

/* What stands there needs a place: near him, in view. 0: not now */
static int Things_Place(PlayState* play, Player* link, f32 r0, f32 r1)
{
    if (sThings.set && Pack_DistXZ(&sThings.pos, &link->actor.world.pos) < r1 + 700.f)
        return 1;
    if (!Pack_Standing(link) || !Zany_SpotSeen(play, r0, r1, &sThings.pos))
        return 0;
    sThings.yaw = Wild_Yaw(&sThings.pos, &link->actor.world.pos);
    sThings.set = 1;
    sThings.up = sThings.rise = 0.f;
    return 1;
}

static int Things_Struck(PlayState* play, Player* link, f32 high, f32 reach)
{
    Vec3f at;

    if (sThings.hit)
    {
        sThings.hit--;
        return 0;
    }
    at = sThings.pos;
    at.y += high;
    if (!Zany_Struck(play, link, &at, reach))
        return 0;
    sThings.hit = 12;
    Brawl_HitMark(play, HITMARK_METAL, &at);
    return 1;
}

/*
 * Runaway Bar: off the screen, on two legs, twice as fast
 */
static int Things_Bar(PlayState* play, int what, void* arg)
{
    Player* link;
    f32 d;
    f32 speed;

    if (what == META_STEP)
        *(int*)arg = 4;
    if (what != META_TICK)
        return 0;
    link = arg;
    if (!sThings.set || Pack_DistXZ(&sThings.w.pos, &link->actor.world.pos) > 900.f)
    {
        if (!Pack_Standing(link) || !Zany_SpotSeen(play, 110.f, 220.f, &sThings.w.pos))
            return 0;
        sThings.set = 1;
        sThings.up = 260.f;
        sThings.rise = 0.f;
        sThings.w.yaw = Wild_Yaw(&link->actor.world.pos, &sThings.w.pos);
        sThings.goal = sThings.w.pos;
        sThings.tired = 0;
        Pack_Voice(link, VOICE_SURPRISE);
        PlaySound(NA_SE_EV_FALL_DOWN_DIRT);
    }
    if (sThings.up > 0.f)
    {
        sThings.rise -= 1.8f;
        sThings.up += sThings.rise;
        if (sThings.up > 0.f)
            return 0;
        sThings.up = 0.f;
        Pack_Burst(&sThings.w.pos, PART_SMOKE, 8, 4.f, 0xc8c0b0c0);
        PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
    }
    d = Pack_DistXZ(&sThings.w.pos, &link->actor.world.pos);
    if (d < LINK_NEAR && fabsf(link->actor.world.pos.y - sThings.w.pos.y) < 60.f)
    {
        /* Got it: back up where it belongs */
        Pack_FloatText(&link->actor.focus.pos, "Gotcha!", 0xffe060ff, 1);
        Pack_Burst(&sThings.w.pos, PART_STAR, 18, 7.f, 0xc070ffff);
        PlaySound(SFX_CHIME);
        sThings.set = 0;
        Pack_End(CHAOS_RUNAWAY_BAR);
        return 0;
    }
    /* Runs for a while, stops to pant for a moment */
    if (++sThings.tired > 5 * FPS)
        sThings.tired = -FPS - 6;
    if (sThings.tired < 0)
    {
        sThings.w.speed = 0.f;
        if (sThings.tired % 10 == 0)
            Pack_Burst(&sThings.w.pos, PART_DROP, 2, 3.f, 0xc0e8ffd0);
        return 0;
    }
    speed = 5.4f;
    if (d < 170.f)
    {
        /* Away from him, a little to one side */
        speed = 7.4f;
        sThings.goal = Pack_Ahead(&sThings.w.pos, Wild_Yaw(&link->actor.world.pos, &sThings.w.pos) + (s16)(Math_SinS((s16)(sThings.frames * 0x1c0)) * 0x2800), 90.f, 0.f);
    }
    else if (Pack_DistXZ(&sThings.w.pos, &sThings.goal) < 20.f || sThings.frames % 50 == 0)
        Pack_Spot(play, &sThings.w.pos, 90.f, 220.f, &sThings.goal);
    Zany_Walk(play, &sThings.w, &sThings.goal, speed, 0x1000);
    if (sThings.w.speed < 0.5f)
        sThings.goal = Pack_Ahead(&sThings.w.pos, (s16)Pack_Rand(0x10000), 120.f, 0.f);
    if (sThings.frames % 5 == 0)
        Zany_SoundAt(play, &sThings.w.pos, NA_SE_EN_STALKID_WALK);
    return 0;
}

static void Things_DrawBar(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 fill;
    f32 hop;
    f32 x;
    f32 mid;
    s16 step;
    s16 lean;
    u32 color;

    step = sThings.w.speed > 0.f ? sThings.w.step * 2 : 0;
    hop = sThings.w.speed > 0.f ? fabsf(Math_SinS(step)) * 4.f : sThings.tired < 0 ? Math_SinS((s16)(sThings.frames * 0x1400)) * 1.2f : 0.f;
    lean = sThings.up > 0.f ? (s16)(sThings.up * 0x180) : (s16)(Math_SinS(step) * 0x600);
    K3_Begin(play, 1);
    Zany_Shadow(&sThings.w.pos, 52.f, 0x70);
    pos = sThings.w.pos;
    pos.y += 22.f + hop + sThings.up;
    K3_Frame(&f, &pos, sThings.w.speed > 0.f ? 0x700 : 0, sThings.w.yaw, lean, 1.f);
    K3_Begin(play, 0);
    /* The bar itself: seven pieces side by side, as full as it is, between two caps */
    fill = Loony_BarFill() * 7.f;
    for (int i = 0; i < 7; ++i)
    {
        x = (3 - i) * 11.5f;
        mid = Wild_Clamp(fill - i, 0.f, 1.f);
        color = Loony_Mix(0x2c2440ff, sThings.frames & 2 ? 0xc070ffff : 0xa850ffff, mid);
        K3_ModelR(K3M_BAR_PIECE, &f, x + 5.75f, 0.f, 0.f, 0, -0x4000, 0, 1.25f, 1.25f, 1.f, color);
    }
    K3_ModelR(K3M_BAR_CAP, &f, 40.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0xffffffff);
    K3_ModelR(K3M_BAR_CAP, &f, -40.f, 0.f, 0.f, 0, 0, 0, -1.f, 1.f, 1.f, 0xffffffff);
    for (int i = -1; i <= 1; i += 2)
    {
        lean = sThings.up > 0.f ? (s16)(Math_SinS((s16)(sThings.frames * 0x2800)) * 0x2000 * i) : (s16)(Math_SinS(step) * 0x3400 * i);
        K3_ModelR(K3M_BAR_LEG, &f, i * 9.f, -5.f, 0.f, lean, 0, 0, i, 1.f, 1.f, 0xffffffff);
        /* Arms, thrown up as it runs */
        K3_ModelR(K3M_FOLK_ARM, &f, i * 43.f, 1.f, 0.f, sThings.tired < 0 ? 0x400 : (s16)(-0x6800 + Math_SinS(step + i * 0x4000) * 0x1800), 0, i * 0x1000, i, 0.9f, 1.f, 0xa850ffff);
        /* Its eyes look back over its shoulder at him */
        K3_ModelR(K3M_GOOGLY_EYE, &f, i * 6.f, 5.f, 5.f, 0, (s16)(Math_SinS((s16)(sThings.frames * 0x600)) * 0x1000), (s16)(sThings.frames * 0x900), 0.95f, 0.95f, 0.95f, 0xffffffff);
    }
    K3_Begin(play, 1);
    K3_Halo(&pos, 90.f, 0xa850ff50);
}

/*
 * Kill Switch: everything off, but the bar gets faster, and it moves
 */
static int Things_Switch(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f at;
    int n;

    if (what == META_STEP)
        *(int*)arg = 2 + sThings.count * 2;
    if (what != META_TICK)
        return 0;
    link = arg;
    if (sThings.state)
    {
        /* Off: it sinks into the ground, and comes up somewhere else */
        sThings.pull += (1.f - sThings.pull) * 0.4f;
        if (sThings.wait-- > 0)
            return 0;
        sThings.up -= 5.f;
        if (sThings.up < -80.f)
            sThings.set = sThings.state = 0;
        return 0;
    }
    n = sThings.set;
    if (!Things_Place(play, link, 140.f, 330.f))
        return 0;
    if (!n)
    {
        sThings.up = -80.f;
        sThings.pull = 0.f;
        PlaySound(NA_SE_EV_BLOCK_RISING);
    }
    sThings.up += (0.f - sThings.up) * 0.25f;
    Loony_Solid(link, &sThings.pos, 24.f);
    if (!Things_Struck(play, link, 40.f, 56.f))
        return 0;
    n = 0;
    EACH_RUNNING(s)
    {
        Chaos_End(play, s);
        n++;
    }
    if (sThings.count < 8)
        sThings.count++;
    sThings.state = 1;
    sThings.wait = FPS;
    at = sThings.pos;
    at.y += 46.f;
    Pack_FloatText(&at, n ? "All off!" : "Nothing on", 0xffffffff, 1);
    Pack_Burst(&at, PART_STAR, 20, 7.f, 0xffe060ff);
    ChaosBase_Flash(4);
    PlaySound(NA_SE_EV_HAMMER_SWITCH);
    PlaySound(NA_SE_EV_ELECTRIC_EXPLOSION);
    return 0;
}

static void Things_DrawSwitch(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    pos = sThings.pos;
    pos.y += sThings.up;
    K3_Frame(&f, &pos, 0, sThings.yaw, 0, 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_KILL_SWITCH, &f, 0xffffffff);
    K3_ModelR(K3M_KILL_LEVER, &f, 0.f, 42.f, 9.f, (s16)(-0x2400 + sThings.pull * 0x6800), 0, 0, 1.f, 1.f, 1.f, 0xffffffff);
    K3_Begin(play, 1);
    if (!sThings.state)
        Loony_Beacon(&sThings.pos, 260.f, 0xff303058);
    pos.y += 62.f;
    K3_Halo(&pos, 26.f, sThings.state ? 0x60ff60a0 : sThings.frames & 8 ? 0xff3020c0 : 0xff302060);
}

/*
 * Musical Chairs: five effects go around while the music plays. "Pop Goes
 * the Weasel": the music stops where everybody knows it will
 */
static const LoonyNote kWeasel[] = {
    { 0, 2 }, { 0, 1 }, { 2, 2 }, { 2, 1 }, { 4, 1 }, { 7, 1 }, { 4, 1 }, { 0, 2 }, { -5, 1 },
    { 0, 2 }, { 0, 1 }, { 2, 2 }, { 2, 1 }, { 4, 3 }, { 0, 2 }, { -5, 1 },
    { 0, 2 }, { 0, 1 }, { 2, 2 }, { 2, 1 }, { 4, 1 }, { 7, 1 }, { 4, 1 }, { 0, 3 },
    { 9, 3 },
};

static Vec3f Things_ChairAt(int i)
{
    Vec3f at;

    at = Pack_Ahead(&sThings.pos, sThings.turn + i * (0x10000 / CHAIRS), CHAIRS_R, 0.f);
    return at;
}

static int Things_Nearest(Player* link)
{
    Vec3f at;
    f32 best;
    f32 d;
    int n;

    n = 0;
    best = 1.0e8f;
    for (int i = 0; i < sThings.chairs; ++i)
    {
        at = Things_ChairAt(i);
        d = Pack_DistXZ(&at, &link->actor.world.pos);
        if (d < best)
        {
            best = d;
            n = i;
        }
    }
    return n;
}

static int Things_Chairs(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f at;
    u16 effect;
    int ret;

    if (what == META_FULL)
    {
        if (sThings.state == CHAIRS_NONE)
            sThings.state = CHAIRS_SET;
        return 1;
    }
    if (what != META_TICK)
        return 0;
    link = arg;
    switch (sThings.state)
    {
    case CHAIRS_NONE:
        return 0;
    case CHAIRS_SET:
        /* One more chair every few frames: each may load a pack */
        if (!sThings.chairs && sThings.wait == 0)
        {
            sThings.pos = link->actor.world.pos;
            sThings.turn = link->actor.shape.rot.y;
        }
        if (sThings.wait++ % 5)
            break;
        effect = Chaos_Choose(play, 0);
        for (int i = 0; i < sThings.chairs; ++i)
        {
            if (sThings.chair[i] == effect)
                effect = CHAOS_NONE;
        }
        if (effect != CHAOS_NONE)
        {
            sThings.chair[sThings.chairs++] = effect;
            at = Things_ChairAt(sThings.chairs - 1);
            Pack_Burst(&at, PART_SMOKE, 6, 3.f, 0xe0d8ffc0);
            PlaySound(NA_SE_EV_WOOD_BOUND);
        }
        if (sThings.chairs < CHAIRS && sThings.wait < 80)
            break;
        sThings.state = sThings.chairs ? CHAIRS_PLAY : CHAIRS_NONE;
        sThings.wait = 0;
        sThings.tune.at = 0;
        sThings.tune.left = 6;
        break;
    case CHAIRS_PLAY:
        sThings.turn += 0x240;
        /* The ring comes along, but slowly: he can walk up to a chair */
        sThings.pos.x += (link->actor.world.pos.x - sThings.pos.x) * 0.02f;
        sThings.pos.z += (link->actor.world.pos.z - sThings.pos.z) * 0.02f;
        sThings.pos.y = link->actor.world.pos.y;
        ret = Loony_Play(&sThings.tune, kWeasel, ARRAY_COUNT(kWeasel), 4, SFX_CURSOR);
        if (ret == 1)
        {
            at = Things_ChairAt(Pack_Rand(sThings.chairs));
            at.y += 60.f;
            Pack_Burst(&at, PART_NOTE, 1, 1.5f, kPackColors[Pack_Rand(8)]);
        }
        if (sThings.tune.at < ARRAY_COUNT(kWeasel))
            break;
        /* Pop! */
        sThings.pick = Things_Nearest(link);
        sThings.state = CHAIRS_STOP;
        sThings.wait = FPS * 3 / 2;
        at = Things_ChairAt(sThings.pick);
        at.y += 40.f;
        Pack_FloatText(&at, "Pop!", 0xffe060ff, 1);
        Pack_Confetti(&at, 24, 6.f);
        PlaySound(NA_SE_IT_SLING_SHOT);
        break;
    case CHAIRS_STOP:
        if (--sThings.wait)
            break;
        effect = sThings.chair[sThings.pick];
        if (Chaos_Ready(play, effect))
            Chaos_Start(play, effect, 0);
        else
            Chaos_Pick(play, 0, 0);
        for (int i = 0; i < sThings.chairs; ++i)
        {
            at = Things_ChairAt(i);
            Pack_Burst(&at, PART_SMOKE, 5, 3.f, 0xe0d8ffc0);
        }
        sThings.state = CHAIRS_NONE;
        sThings.chairs = 0;
        break;
    }
    return 0;
}

static void Things_DrawChairs(PlayState* play)
{
    MtxF f;
    Vec3f at;
    f32 hop;
    int near;

    near = sThings.state == CHAIRS_STOP ? sThings.pick : Things_Nearest(GET_PLAYER(play));
    K3_Begin(play, 0);
    for (int i = 0; i < sThings.chairs; ++i)
    {
        at = Things_ChairAt(i);
        if (Zany_InTheWay(play, &at, 26.f))
            continue;
        hop = sThings.state == CHAIRS_PLAY ? fabsf(Math_SinS((s16)(sThings.frames * 0xaaa + i * 0x3000))) * 6.f : 0.f;
        at.y += hop;
        K3_Frame(&f, &at, 0, Wild_Yaw(&at, &sThings.pos), (s16)(hop * 0x50), 1.35f);
        K3_Model(K3M_TEA_CHAIR, &f, 0xffffffff);
    }
    K3_Begin(play, 1);
    if (sThings.chairs)
    {
        at = Things_ChairAt(near);
        K3_Pool(&at, 70.f, sThings.state == CHAIRS_STOP && (sThings.frames & 2) ? 0xffffffff : 0xffd04090);
    }
}

static void Things_HudChairs(PlayState* play, Gfx** dl)
{
    const char* name;
    Vec3f at;
    f32 x;
    f32 y;
    f32 w;
    int near;

    if (!sThings.chairs)
        return;
    near = sThings.state == CHAIRS_STOP ? sThings.pick : Things_Nearest(GET_PLAYER(play));
    for (int i = 0; i < sThings.chairs; ++i)
    {
        at = Things_ChairAt(i);
        at.y += 40.f + Math_SinS((s16)(sThings.frames * 0x700 + i * 0x3000)) * 2.f;
        if (!Pack_Project(play, &at, &x, &y, &w) || x < 10.f || x > 310.f || y < 24.f || y > 226.f)
            continue;
        Chaos_Coin(dl, Chaos_Name(sThings.chair[i]), x, y, i == near ? 10.f : 7.f, i == near ? 0xffd040ff : 0x8070a0ff);
    }
    /* Whose turn it would be, if it stopped now */
    name = Chaos_Name(sThings.chair[near]);
    Loony_Prompt(dl, LOW(206.f), name, -1.f, sThings.state == CHAIRS_STOP ? 0xffd040ff : 0x9080c0ff);
}

/*
 * Raining Chaos: what lands beside him, starts
 */
static int Things_Rain(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f at;
    int free;

    if (what != META_TICK)
        return 0;
    link = arg;
    free = -1;
    for (int i = 0; i < BALLS; ++i)
    {
        if (!sThings.balls[i].on)
        {
            free = i;
            continue;
        }
        sThings.balls[i].speed += 0.75f;
        sThings.balls[i].up -= sThings.balls[i].speed;
        if (sThings.balls[i].up > 0.f)
            continue;
        sThings.balls[i].on = 0;
        at = sThings.balls[i].pos;
        Wild_Shards(&at, 16, 7.f, sThings.balls[i].color, 0xffffffff);
        Zany_SoundAt(play, &at, NA_SE_EV_ICE_BROKEN);
        if (Pack_Dist(&at, &link->actor.world.pos) > BALL_NEAR + 10.f)
            continue;
        Chaos_Pick(play, 0, 0);
        Pack_Note(play, "Splash!", sThings.balls[i].color);
        Pack_Burst(&link->actor.focus.pos, PART_STAR, 16, 6.f, sThings.balls[i].color);
        PlaySound(NA_SE_SY_FSEL_DECIDE_L);
    }
    if (sThings.wait)
        sThings.wait--;
    else if (free >= 0 && Pack_Standing(link))
    {
        /* At him one time in two, or where he runs to */
        at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, LINK_SPEED(link) * 24.f, 0.f);
        if (Pack_Rand(2))
            at = Pack_Ahead(&at, (s16)Pack_Rand(0x10000), Pack_RandF(20.f, 150.f), 0.f);
        at.y = Pack_FloorAt(play, &at, 70.f);
        if (fabsf(at.y - link->actor.world.pos.y) > 120.f)
            return 0;
        sThings.balls[free].pos = at;
        sThings.balls[free].up = BALL_HIGH;
        sThings.balls[free].speed = 3.f;
        sThings.balls[free].color = kPackColors[Pack_Rand(8)];
        sThings.balls[free].on = 1;
        sThings.wait = FPS + Pack_Rand(FPS);
        PlaySound(SFX_ZOOM);
    }
    return 0;
}

static void Things_DrawRain(PlayState* play)
{
    MtxF f;
    Vec3f at;
    Vec3f top;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < BALLS; ++i)
    {
        if (!sThings.balls[i].on)
            continue;
        at = sThings.balls[i].pos;
        at.y += sThings.balls[i].up + 14.f;
        K3_Frame(&f, &at, (s16)(sThings.frames * 0x700), (s16)(sThings.frames * 0x900 + i * 0x2000), 0, 1.3f);
        K3_Model(K3M_RIFT_ORB, &f, sThings.balls[i].color);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < BALLS; ++i)
    {
        if (!sThings.balls[i].on)
            continue;
        /* Where it comes down: a ring of light that closes */
        k = 1.f - sThings.balls[i].up / BALL_HIGH;
        at = sThings.balls[i].pos;
        K3_Pool(&at, BALL_NEAR * (3.4f - 1.4f * k), (sThings.balls[i].color & 0xffffff00) | (u32)(60.f + 150.f * k));
        Zany_Shadow(&at, 16.f + 20.f * k, (u8)(200.f * k));
        at.y += sThings.balls[i].up + 14.f;
        K3_Halo(&at, 80.f, (sThings.balls[i].color & 0xffffff00) | 0xa0);
        top = at;
        top.y += 40.f + sThings.balls[i].speed * 8.f;
        K3_Ray(&at, &top, 26.f, (sThings.balls[i].color & 0xffffff00) | 0x90);
    }
}

/*
 * Deadline: touch the flag, or it's two of them
 */
static int Things_Deadline(PlayState* play, int what, void* arg)
{
    Player* link;

    if (what == META_FULL)
    {
        if (sThings.state == 0 && sThings.set)
        {
            Chaos_Pick(play, 0, 0);
            Pack_Note(play, "Too late!", 0xff5040ff);
            PlaySound(SFX_ERROR);
        }
        sThings.set = sThings.state = 0;
        return 0;
    }
    if (what != META_TICK)
        return 0;
    link = arg;
    if (sThings.state)
    {
        sThings.up += (-120.f - sThings.up) * 0.06f;
        return 0;
    }
    if (!sThings.set)
    {
        if (!Things_Place(play, link, 220.f, 460.f))
            return 0;
        sThings.up = -110.f;
        PlaySound(NA_SE_EV_FLUTTER_FLAG);
        return 0;
    }
    sThings.up += (0.f - sThings.up) * 0.2f;
    if (Pack_DistXZ(&sThings.pos, &link->actor.world.pos) > LINK_NEAR || fabsf(sThings.pos.y - link->actor.world.pos.y) > 90.f)
        return 0;
    sThings.state = 1;
    Pack_Note(play, "In time!", 0x80ff90ff);
    Pack_Confetti(&link->actor.focus.pos, 26, 6.f);
    PlaySound(SFX_CHIME);
    return 0;
}

static void Things_DrawFlag(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    pos = sThings.pos;
    pos.y += sThings.up;
    if (sThings.up < -105.f)
        return;
    K3_Frame(&f, &pos, 0, sThings.yaw + (s16)(Math_SinS((s16)(sThings.frames * 0x300)) * 0x800), (s16)(Math_SinS((s16)(sThings.frames * 0x500)) * 0x180), 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_RACE_FLAG, &f, 0xffffffff);
    K3_Begin(play, 1);
    if (!sThings.state)
        Loony_Beacon(&sThings.pos, 300.f, Loony_BarFill() > 0.7f && (sThings.frames & 4) ? 0xff402090 : 0xffe06060);
}

/* Something to walk to: how far, and an arrow at the edge if it is out of view */
static void Things_HudWay(PlayState* play, Gfx** dl, const char* what)
{
    char text[40];
    Vec3f at;
    f32 x;
    f32 y;
    f32 w;

    Loony_Count(text, what, (int)(Pack_DistXZ(&sThings.pos, &GET_PLAYER(play)->actor.world.pos) / 30.f), " m");
    Loony_Plaque(dl, 116.f, GLYPH_BOOT, text, 0xffd040ff);
    at = sThings.pos;
    at.y += 70.f;
    if (Pack_Project(play, &at, &x, &y, &w) && x > 14.f && x < 306.f)
        return;
    /* On which side of what the camera sees */
    x = (s16)(Wild_Yaw(&play->view.eye, &sThings.pos) - Wild_Yaw(&play->view.eye, &play->view.at)) > 0 ? 14.f : 306.f;
    y = Math_SinS((s16)(sThings.frames * 0x1000)) * 3.f;
    Art_Glow(dl, x, 150.f, 20.f, 0xffd04060);
    Art_Badge(dl, ART_KNOB, x, 150.f, 11.f, 0x584880ff);
    for (int i = 0; i < 6; ++i)
        Art_Fill(dl, x < 160.f ? x - 6.f + i * 1.8f + y * 0.4f : x + 4.2f - i * 1.8f + y * 0.4f, 150.f - i * 1.1f, x < 160.f ? x - 4.2f + i * 1.8f + y * 0.4f : x + 6.f - i * 1.8f + y * 0.4f, 150.f + i * 1.1f, 0xffd040ff);
}

/*
 * Chaos Generator: it lands, and pumps them out until it is scrap
 */
static int Things_Generator(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f at;

    if (what != META_TICK)
        return 0;
    link = arg;
    if (!sThings.set)
    {
        if (!Things_Place(play, link, 130.f, 220.f))
            return 0;
        sThings.up = 420.f;
        PlaySound(NA_SE_EV_FALL_DOWN_DIRT);
    }
    Things_Place(play, link, 130.f, 220.f);
    if (sThings.up > 0.f)
    {
        sThings.rise -= 2.f;
        sThings.up += sThings.rise;
        if (sThings.up > 0.f)
            return 0;
        sThings.up = 0.f;
        sThings.wait = FPS;
        for (int i = 0; i < 4; ++i)
        {
            at = Pack_Ahead(&sThings.pos, i * 0x4000 + 0x2000, 30.f, 4.f);
            Pack_Burst(&at, PART_SMOKE, 5, 5.f, 0xc8c0b0d0);
        }
        Pack_Quake(play, 9, 14);
        PlaySound(SFX_EXPLOSION);
        return 0;
    }
    Loony_Solid(link, &sThings.pos, 38.f);
    Zany_SoundAt(play, &sThings.pos, SFX_LOOP(NA_SE_EV_WOOD_GEAR));
    if (sThings.frames % 6 == 0)
    {
        at = Pack_Ahead(&sThings.pos, sThings.yaw + 0x5000, 20.f, 78.f);
        Pack_Burst(&at, PART_SMOKE, 1, 2.f, sThings.count ? 0x404048d0 : 0x907098c0);
    }
    if (sThings.wait)
        sThings.wait--;
    else
    {
        sThings.wait = GEN_STEP;
        if (Chaos_Pick(play, 0, 0) != CHAOS_NONE)
        {
            at = sThings.pos;
            at.y += 84.f;
            Pack_Burst(&at, PART_STAR, 14, 6.f, kPackColors[Pack_Rand(8)]);
            PlaySound(NA_SE_IT_BOMB_UNEXPLOSION);
        }
    }
    if (!Things_Struck(play, link, 34.f, 62.f))
        return 0;
    at = sThings.pos;
    at.y += 40.f;
    sThings.count++;
    PlaySound(SFX_HAMMER);
    Wild_Shards(&at, 10, 6.f, 0xc08040ff, 0x808890ff);
    if (sThings.count < GEN_HITS)
        return 0;
    Pack_Blast(play, &at);
    Wild_Shards(&at, 30, 9.f, 0xc08040ff, 0xa850ffff);
    Pack_FloatText(&at, "Scrap!", 0xffe060ff, 1);
    sThings.set = 0;
    Pack_End(CHAOS_CHAOS_GENERATOR);
    return 0;
}

static void Things_DrawGenerator(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 k;
    f32 puff;

    pos = sThings.pos;
    pos.y += sThings.up;
    k = sThings.up > 0.f ? 0.f : 1.f;
    /* It swells just before it pumps one out, and rattles all the time */
    puff = sThings.wait < 8 && !sThings.up ? 1.f + (8 - sThings.wait) * 0.015f : 1.f;
    pos.x += Math_SinS((s16)(sThings.frames * 0x5000)) * 0.7f * k;
    K3_Begin(play, 1);
    Zany_Shadow(&sThings.pos, 90.f - sThings.up * 0.1f, 0x80);
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, sThings.count * 0x140, sThings.yaw, (s16)((Math_SinS((s16)(sThings.frames * 0x3000)) * 0x120 + sThings.count * 0x180) * k), puff);
    K3_Model(K3M_GENERATOR, &f, sThings.hit > 8 ? 0xffffffff : Loony_Mix(0x5030a0ff, 0xd070ffff, 1.f - sThings.wait / (f32)GEN_STEP));
    K3_ModelR(K3M_FLY_WHEEL, &f, 34.f, 34.f, 0.f, (s16)(sThings.frames * 0x1400), 0, 0, 1.f, 1.f, 1.f, 0xffffffff);
    K3_Begin(play, 1);
    pos.y += 48.f;
    K3_Halo(&pos, 90.f, 0xa850ff00 | (u32)(0x90 - sThings.wait));
}

/*
 * Tripwires: thin ones, all over the area
 */
static f32 Things_Side(const Wire* w, const Vec3f* p)
{
    return (w->b.x - w->a.x) * (p->z - w->a.z) - (w->b.z - w->a.z) * (p->x - w->a.x);
}

static int Things_Wires(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f mid;
    Wire* w;
    f32 along;
    f32 len;
    s16 yaw;
    s8 side;

    if (what != META_TICK)
        return 0;
    link = arg;
    for (int i = 0; i < WIRES; ++i)
    {
        w = &sThings.wires[i];
        if (w->cut)
        {
            if (--w->cut == 0)
                w->set = 0;
            continue;
        }
        if (!w->set || Pack_DistXZ(&w->a, &link->actor.world.pos) > 620.f)
        {
            /* One new wire a frame, not right in front of his feet */
            if (sThings.frames % WIRES != i || !Pack_Standing(link))
                continue;
            w->set = 0;
            if (!Pack_Spot(play, &link->actor.world.pos, sThings.age < 2 * FPS ? 70.f : 160.f, 400.f, &mid))
                continue;
            yaw = (s16)Pack_Rand(0x10000);
            len = Pack_RandF(36.f, 60.f);
            w->a = Pack_Ahead(&mid, yaw, len, 0.f);
            w->b = Pack_Ahead(&mid, yaw + 0x8000, len, 0.f);
            w->a.y = Pack_FloorAt(play, &w->a, 40.f);
            w->b.y = Pack_FloorAt(play, &w->b, 40.f);
            if (fabsf(w->a.y - w->b.y) > 26.f || Pack_Blocked(play, &w->a, &w->b))
                continue;
            w->set = 1;
            w->side = Things_Side(w, &link->actor.world.pos) > 0.f ? 1 : -1;
            continue;
        }
        side = Things_Side(w, &link->actor.world.pos) > 0.f ? 1 : -1;
        if (side == w->side)
            continue;
        w->side = side;
        /* Over it? Between its ends, and not above it */
        mid.x = w->b.x - w->a.x;
        mid.z = w->b.z - w->a.z;
        along = ((link->actor.world.pos.x - w->a.x) * mid.x + (link->actor.world.pos.z - w->a.z) * mid.z) / (mid.x * mid.x + mid.z * mid.z + 1.f);
        if (along < 0.f || along > 1.f || link->actor.world.pos.y > w->a.y + (w->b.y - w->a.y) * along + WIRE_UP + 4.f || link->actor.world.pos.y < w->a.y - 40.f)
            continue;
        w->cut = FPS;
        mid = link->actor.world.pos;
        mid.y += 14.f;
        Pack_Burst(&mid, PART_STAR, 14, 6.f, 0xff6040ff);
        Pack_FloatText(&link->actor.focus.pos, "*click*", 0xff8060ff, 1);
        PlaySound(NA_SE_IT_BOW_FLICK);
        PlaySound(SFX_FOUND);
        Chaos_Pick(play, 0, 0);
    }
    return 0;
}

static void Things_DrawWires(PlayState* play)
{
    MtxF f;
    Wire* w;
    Vec3f a;
    Vec3f b;
    Vec3f m;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < WIRES; ++i)
    {
        w = &sThings.wires[i];
        if (!w->set || (Pack_Outside(play, &w->a, 60.f) && Pack_Outside(play, &w->b, 60.f)))
            continue;
        for (int j = 0; j < 2; ++j)
        {
            K3_Frame(&f, j ? &w->b : &w->a, 0, Wild_Yaw(j ? &w->b : &w->a, j ? &w->a : &w->b), 0, 1.f);
            K3_Model(K3M_WIRE_POST, &f, w->cut ? 0xffffffff : 0xff3020ff);
        }
        a = w->a;
        b = w->b;
        a.y += WIRE_UP;
        b.y += WIRE_UP;
        if (!w->cut)
        {
            K3_Beam(&a, &b, 0.7f, 0xd0d8e0ff);
            continue;
        }
        /* Torn: both halves curl back */
        k = w->cut / (f32)FPS;
        for (int j = 0; j < 2; ++j)
        {
            m = j ? b : a;
            m.x += ((j ? a : b).x - m.x) * 0.5f * k;
            m.z += ((j ? a : b).z - m.z) * 0.5f * k;
            m.y += 14.f * (1.f - k);
            K3_Beam(j ? &b : &a, &m, 0.7f, 0xffc0a0ff);
        }
    }
    K3_Begin(play, 1);
    for (int i = 0; i < WIRES; ++i)
    {
        w = &sThings.wires[i];
        if (!w->set || w->cut || Pack_Outside(play, &w->a, 60.f))
            continue;
        /* A glint runs along it */
        k = ((sThings.frames * 2 + i * 23) % 100) / 100.f;
        a.x = w->a.x + (w->b.x - w->a.x) * k;
        a.y = w->a.y + (w->b.y - w->a.y) * k + WIRE_UP;
        a.z = w->a.z + (w->b.z - w->a.z) * k;
        K3_LowHalo(&a, 20.f, 0xffffffb0);
    }
}

/*
 * Vending Machine: it sells the end of an effect, the oldest first
 */
static ChaosSlot* Things_Oldest(void)
{
    ChaosSlot* best;

    best = NULL;
    EACH_RUNNING(s)
    {
        if (!best || s->age > best->age)
            best = s;
    }
    return best;
}

static int Things_Vending(PlayState* play, int what, void* arg)
{
    Player* link;
    ChaosSlot* s;
    Input* input;
    Vec3f at;

    if (what == META_HOLD)
        return 1;
    if (what != META_TICK)
        return 0;
    link = arg;
    if (!sThings.set)
        sThings.can = 0;
    if (!Things_Place(play, link, 120.f, 230.f))
        return 0;
    sThings.near = 0;
    Loony_Solid(link, &sThings.pos, 34.f);
    if (sThings.can)
        sThings.can--;
    if (sThings.pull > 0.f)
        sThings.pull -= 0.1f;
    s = Things_Oldest();
    at = Pack_Ahead(&sThings.pos, sThings.yaw, 24.f, 12.f);
    if (sThings.state == VEND_STUCK)
    {
        if (sThings.frames % 14 == 0)
            Zany_SoundAt(play, &sThings.pos, NA_SE_EV_BLOCK_SHAKE);
        sThings.near = Pack_DistXZ(&sThings.pos, &link->actor.world.pos) < 110.f;
        /* A sword will do for a kick, and so does running into it in a roll */
        if (!Things_Struck(play, link, 40.f, 60.f) && !(Pack_Rolling(link) && Pack_DistXZ(&sThings.pos, &link->actor.world.pos) < 46.f))
            return 0;
        sThings.pull = 1.f;
        PlaySound(SFX_HAMMER);
        if (Pack_Rand(3) == 0)
            return 0;
        sThings.state = VEND_READY;
    }
    else
    {
        if (Pack_DistXZ(&sThings.pos, &link->actor.world.pos) > 62.f || !Pack_Standing(link))
            return 0;
        sThings.near = 1;
        input = Wild_Input(play);
        if (!(input->press.button & A_BUTTON))
            return 0;
        Pack_Release(input, A_BUTTON);
        if (!s || gSave.info.playerData.rupees < PRICE)
        {
            Pack_Note(play, s ? "40 rupees!" : "Sold out", 0xff8060ff);
            PlaySound(SFX_ERROR);
            return 0;
        }
        Pack_AddRupees(-PRICE);
        PlaySound(SFX_RUPEE_COUNT);
        Pack_Burst(&at, PART_RUPEE, 5, 4.f, 0x40e860ff);
        if (Pack_Rand(3) == 0)
        {
            sThings.state = VEND_STUCK;
            Pack_Note(play, "It's stuck!", 0xffa040ff);
            PlaySound(NA_SE_EV_CHINETRAP_DOWN);
            return 0;
        }
    }
    if (!s)
        return 0;
    Pack_FloatText(&at, Chaos_Name(s->effect), 0x80ff90ff, 0);
    Chaos_End(play, s);
    sThings.can = 2 * FPS;
    Pack_Burst(&at, PART_STAR, 12, 5.f, 0x80ff90ff);
    PlaySound(NA_SE_EV_BOMB_BOUND);
    PlaySound(SFX_CHIME);
    return 0;
}

static void Things_DrawVending(PlayState* play)
{
    MtxF f;
    Vec3f at;
    f32 k;
    f32 shake;

    shake = sThings.state == VEND_STUCK && sThings.frames % 14 < 6 ? Math_SinS((s16)(sThings.frames * 0x5000)) * 0x160 : 0.f;
    K3_Begin(play, 1);
    Zany_Shadow(&sThings.pos, 90.f, 0x80);
    K3_Begin(play, 0);
    K3_Frame(&f, &sThings.pos, (s16)(sThings.pull * -0x500), sThings.yaw, (s16)shake, 1.f);
    K3_Model(K3M_VENDING, &f, sThings.state == VEND_STUCK && (sThings.frames & 8) ? 0xff6040ff : 0xfff0b0ff);
    if (sThings.can)
    {
        /* The can rolls out to him */
        k = 1.f - sThings.can / (2.f * FPS);
        at = Pack_Ahead(&sThings.pos, sThings.yaw, 24.f + 46.f * k * (2.f - k), 4.f);
        K3_Frame(&f, &at, (s16)(k * (2.f - k) * 0x20000), sThings.yaw, 0, 1.f);
        K3_Model(K3M_POP_CAN, &f, 0xe03060ff);
    }
    K3_Begin(play, 1);
    at = Pack_Ahead(&sThings.pos, sThings.yaw, 30.f, 52.f);
    K3_Halo(&at, 110.f, 0xffe0a048);
}

static void Things_HudVending(PlayState* play, Gfx** dl)
{
    char text[64];
    ChaosSlot* s;

    if (!sThings.near)
    {
        Things_HudWay(play, dl, "Vending: ");
        return;
    }
    s = Things_Oldest();
    if (sThings.state == VEND_STUCK)
        Brawl_Copy(text, "Stuck! Give it a kick");
    else if (s)
    {
        Brawl_Copy(text, ART_A " End ");
        Brawl_Cat(text, Chaos_Name(s->effect));
        Brawl_Cat(text, ": 40 rupees");
    }
    else
        Brawl_Copy(text, "Nothing to end");
    Loony_Prompt(dl, LOW(206.f), text, -1.f, 0x60e080ff);
}

/*
 * All of them
 */
static int Things_Meta(PlayState* play, int what, void* arg)
{
    int ret;

    switch (gChaosState.slots[META_SLOT].effect)
    {
    case CHAOS_RUNAWAY_BAR: ret = Things_Bar(play, what, arg); break;
    case CHAOS_KILL_SWITCH: ret = Things_Switch(play, what, arg); break;
    case CHAOS_MUSICAL_CHAIRS: ret = Things_Chairs(play, what, arg); break;
    case CHAOS_RAINING_CHAOS: ret = Things_Rain(play, what, arg); break;
    case CHAOS_DEADLINE: ret = Things_Deadline(play, what, arg); break;
    case CHAOS_CHAOS_GENERATOR: ret = Things_Generator(play, what, arg); break;
    case CHAOS_TRIPWIRES: ret = Things_Wires(play, what, arg); break;
    case CHAOS_VENDING_MACHINE: ret = Things_Vending(play, what, arg); break;
    default: return 0;
    }
    if (what == META_TICK && sThings.age < 0xffff)
        sThings.age++;
    return ret;
}

static void Things_Start(PlayState* play, int effect)
{
    u16 frames;

    frames = sThings.frames;
    memset(&sThings, 0, sizeof(sThings));
    sThings.frames = frames;
    if (effect == CHAOS_MUSICAL_CHAIRS)
        sThings.state = CHAIRS_SET;
    else if (effect == CHAOS_DEADLINE)
        gChaosState.timer = 0;
}

static void Things_End(PlayState* play, int effect)
{
    Vec3f at;

    if (!sThings.set)
        return;
    at = effect == CHAOS_RUNAWAY_BAR ? sThings.w.pos : sThings.pos;
    switch (effect)
    {
    case CHAOS_RUNAWAY_BAR:
    case CHAOS_KILL_SWITCH:
    case CHAOS_DEADLINE:
    case CHAOS_CHAOS_GENERATOR:
    case CHAOS_VENDING_MACHINE:
        at.y += 24.f;
        Pack_Burst(&at, PART_SMOKE, 14, 5.f, 0xd8d0e8d0);
        sThings.set = 0;
        break;
    }
}

static void Things_NewScene(void)
{
    /* Another area: everything finds another place */
    sThings.set = 0;
    sThings.chairs = 0;
    sThings.near = 0;
    sThings.hit = 0;
    if (Things_On(CHAOS_MUSICAL_CHAIRS))
        sThings.state = CHAIRS_NONE;
    else if (Things_On(CHAOS_DEADLINE) || Things_On(CHAOS_KILL_SWITCH) || Things_On(CHAOS_VENDING_MACHINE))
        sThings.state = 0;
    for (int i = 0; i < BALLS; ++i)
        sThings.balls[i].on = 0;
    for (int i = 0; i < WIRES; ++i)
        sThings.wires[i].set = sThings.wires[i].cut = 0;
}

static void Things_Update(PlayState* play, Player* link)
{
    sThings.frames++;
}

static void Things_PreDraw(PlayState* play)
{
    if (Things_On(CHAOS_RUNAWAY_BAR) && sThings.set)
        gChaosState.barHidden = 1;
    else if (Things_On(CHAOS_KILL_SWITCH) && sThings.count)
        gChaosState.barColor = Loony_Mix(0xa850ffff, 0xff2020ff, sThings.count / 8.f);
}

static void Things_DrawWorld(PlayState* play)
{
    if (Things_On(CHAOS_MUSICAL_CHAIRS))
        Things_DrawChairs(play);
    else if (Things_On(CHAOS_RAINING_CHAOS))
        Things_DrawRain(play);
    else if (Things_On(CHAOS_TRIPWIRES))
        Things_DrawWires(play);
    if (!sThings.set)
        return;
    if (Things_On(CHAOS_RUNAWAY_BAR))
        Things_DrawBar(play);
    else if (Things_On(CHAOS_KILL_SWITCH))
        Things_DrawSwitch(play);
    else if (Things_On(CHAOS_DEADLINE))
        Things_DrawFlag(play);
    else if (Things_On(CHAOS_CHAOS_GENERATOR))
        Things_DrawGenerator(play);
    else if (Things_On(CHAOS_VENDING_MACHINE))
        Things_DrawVending(play);
}

static void Things_DrawHud(PlayState* play, Gfx** dl)
{
    if (Things_On(CHAOS_MUSICAL_CHAIRS))
        Things_HudChairs(play, dl);
    if (!sThings.set)
        return;
    if (Things_On(CHAOS_DEADLINE) && !sThings.state)
        Things_HudWay(play, dl, "Flag: ");
    else if (Things_On(CHAOS_KILL_SWITCH) && !sThings.state)
        Things_HudWay(play, dl, "Switch: ");
    else if (Things_On(CHAOS_VENDING_MACHINE))
        Things_HudVending(play, dl);
}

const ChaosPart kLoonyThings = {
    .start      = Things_Start,
    .end        = Things_End,
    .update     = Things_Update,
    .newScene   = Things_NewScene,
    .preDraw    = Things_PreDraw,
    .drawHud    = Things_DrawHud,
    .drawWorld  = Things_DrawWorld,
    .meta       = Things_Meta,
};
