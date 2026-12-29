/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * the effects about chaos itself that change its rules. Only one of them runs
 * at a time (they are meta effects), so they share what they keep. Each is
 * one function that the module asks (ChaosPart.meta): how fast the bar goes,
 * what a full one does, what happens to the other effects.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define SLEEPERS        10
#define SWAP_WAIT       8
#define SWAP_SHOWS      FPS
#define HEAD_MIN        (4 * FPS)       /* Cut Off One Head: shorter ones don't grow back */
#define ONE_UP          (5 * FPS)
#define ONE_UP_MAX      (300 * FPS)
#define ROLL_STEP       10              /* Snowball Effect: seconds */
#define CANCEL_FRAMES   (3 * FPS)
#define RELEASE_STEP    (5 * FPS)       /* Dead Man's Switch */
#define GRACE           (4 * FPS)       /* ...and before it counts at all */
#define ASK_FRAMES      (3 * FPS)       /* Needy Bar */
#define PAIR_FRAMES     (4 * FPS)
#define SPARK_FLIES     10              /* Trigger Happy */
#define BARS            4
#define SHELLS          8
#define TRAIL           7               /* Winning Streak: fires behind him */
#define KICK_LANDS      0.8f            /* Kick Him When He's Down */
#define STREAK_BURNS    (3 * FPS / 2)
#define RENEW_FRAMES    40
#define STAMP_HITS      16
#define DAWN            0x4000          /* 6:00 */
#define DUSK            0xc000          /* 18:00 */

#if defined(GAME_OOT)
# define CLOCK          (gSave.dayTime)
# define CLOCK_EXTRA    9
#else
# define CLOCK          (gSave.time)
# define CLOCK_EXTRA    3
#endif

/* Side Effects */
enum { AIL_HICCUP, AIL_LIMP, AIL_SLIPPERY, AIL_SNEEZE, AILS };

/* Needy Bar */
enum { NEED_CALM, NEED_ASK, NEED_HAPPY, NEED_TANTRUM };

static struct
{
    u16     frames;                 /* Never put back: what moves on the screen */
    u16     age;                    /* Frames since this one began */
    s16     count;
    s16     wait;
    s16     next;
    s16     show;                   /* Something to see, for as many frames */
    f32     level;                  /* 0 to 1: how bad it is, eased */
    u8      state;
    Vec3f   spot;
    u16     lastClock;
    u16     pair[2];
    u16     sleep[SLEEPERS];        /* Sleeper Agents: frames to each one's waking */
    u32     bars[BARS];
    ZanyWalker ball;
    f32     size;
    f32     roll;
    /* Side Effects: whose they are (the slot's effect + 1), and what */
    u16     ailOf[SLOTS];
    u8      ail[SLOTS];
    u8      has[AILS];
    u8      ailWait[2];             /* To the next hiccup, the next sneeze */
    u8      slip;                   /* His sword lies on the ground, for as many frames */
    u8      slipSet;
    Vec3f   slipPos;
    s16     slipYaw;
    s16     limp;
    /* What there is to see of the others, in the world */
    Vec3f   by;                     /* One-Upper's cup, Night Owl's owl: where it is, on its way to where it belongs */
    s16     byYaw;
    u8      bySet;
    u8      wins;
    LoonyBit shells[SHELLS];
    Vec3f   trail[TRAIL];
    u8      burns[TRAIL];           /* Frames left of each */
    u8      trailAt;
}
sRules;

static int Rules_On(int effect)
{
    return gChaosState.slots[META_SLOT].state == SLOT_TIMED && gChaosState.slots[META_SLOT].effect == effect;
}

static void Rules_Level(f32 to)
{
    sRules.level += (Wild_Clamp(to, 0.f, 1.f) - sRules.level) * 0.1f;
}

/* The bar's speed: 1 at level 0, `most` at level 1 */
static void Rules_Speed(void* arg, f32 most)
{
    *(int*)arg = (int)(2.f + sRules.level * 2.f * (most - 1.f) + 0.5f);
}

/* Something of the effect's own that keeps near him: drawn toward `to` */
static void Rules_Follow(const Vec3f* to, f32 k)
{
    if (!sRules.bySet || Pack_Dist(&sRules.by, to) > 400.f)
        sRules.by = *to;
    sRules.bySet = 1;
    sRules.by.x += (to->x - sRules.by.x) * k;
    sRules.by.y += (to->y - sRules.by.y) * k;
    sRules.by.z += (to->z - sRules.by.z) * k;
}

/* One of the running main effects */
static ChaosSlot* Rules_AnySlot(void)
{
    int n;

    n = 0;
    EACH_RUNNING(s)
        n++;
    if (!n)
        return NULL;
    n = Pack_Rand(n);
    EACH_RUNNING(s)
    {
        if (n-- == 0)
            return s;
    }
    return NULL;
}

static ChaosSlot* Rules_NextToEnd(void)
{
    ChaosSlot* best;

    best = NULL;
    EACH_RUNNING(s)
    {
        if (!best || s->left < best->left)
            best = s;
    }
    return best;
}

/*
 * One-Upper: each lasts longer than the one before. A cup follows him, a
 * little bigger with every record
 */
static int Rules_OneUpper(PlayState* play, int what, void* arg)
{
    ChaosSlot* slot;
    char text[32];
    int frames;

    if (what != META_NEW)
        return 0;
    slot = arg;
    if (sRules.wins < 12)
        sRules.wins++;
    if (sRules.count)
    {
        frames = sRules.count + ONE_UP;
        if (frames > ONE_UP_MAX)
            frames = ONE_UP_MAX;
        slot->total = slot->left = frames;
        Loony_Count(text, "Beat that! ", frames / FPS, " s");
        Pack_Note(play, text, 0xffc040ff);
    }
    sRules.count = slot->total;
    sRules.show = FPS;
    if (sRules.bySet)
        Pack_Confetti(&sRules.by, 14, 5.f);
    return 0;
}

static void Rules_DrawCup(PlayState* play)
{
    MtxF f;
    Vec3f to;
    f32 up;
    f32 size;
    f32 tall;
    s16 yaw;

    if (!sRules.wins)
        return;
    yaw = Wild_Yaw(&play->view.eye, &GET_PLAYER(play)->actor.world.pos);
    to = Pack_Ahead(&GET_PLAYER(play)->actor.world.pos, yaw - 0x4000, 30.f, TALL * 0.72f);
    Rules_Follow(&to, 0.18f);
    /* A new record: it squats, leaps, turns once and lands on its foot */
    size = 0.5f + 0.05f * sRules.wins;
    up = 0.f;
    tall = 1.f + 0.03f * Math_SinS((s16)(sRules.frames * 0x700));
    if (sRules.show)
    {
        f32 k = 1.f - sRules.show / (f32)FPS;
        up = Math_SinS((s16)(k * 0x8000)) * 26.f;
        tall = 1.f + 0.35f * Math_SinS((s16)(k * 0x18000)) * (1.f - k);
        yaw += (s16)(s32)(k * 0x10000);
    }
    to = sRules.by;
    to.y += up + Math_SinS((s16)(sRules.frames * 0x500)) * 2.f;
    K3_Begin(play, 1);
    K3_Halo(&to, 60.f * size, sRules.show & 2 ? 0xfff0a0b0 : 0xffc04050);
    K3_Begin(play, 0);
    K3_Frame(&f, &to, 0, (s16)(yaw + 0x8000 + Math_SinS((s16)(sRules.frames * 0x280)) * 0x1800), 0, size);
    K3_ModelR(K3M_TROPHY, &f, 0.f, -10.f, 0.f, 0, 0, 0, 2.f - tall, tall, 2.f - tall, 0);
}

/*
 * Swing and Swap: a hit with the sword puts another effect in the place of one
 */
static int Rules_SwingAndSwap(PlayState* play, int what, void* arg)
{
    ChaosSlot* s;
    Vec3f at;
    int hit;
    int pots;

    if (what != META_TICK)
        return 0;
    pots = Pack_PotsBroken();
    hit = pots != sRules.count && ((Player*)arg)->meleeWeaponState;
    sRules.count = pots;
    at = ((Player*)arg)->bodyPartsPos[BP_L_HAND];
    for (int i = 0; i < gPackEv.enemyHits; ++i)
    {
        if (gPackEv.swordHit[i])
        {
            hit = 1;
            at = gPackEv.hitEnemy[i]->focus.pos;
        }
    }
    if (sRules.wait)
        sRules.wait--;
    if (!hit || sRules.wait)
        return 0;
    sRules.wait = SWAP_WAIT;
    s = Rules_AnySlot();
    if (!s)
        return 0;
    Chaos_End(play, s);
    Chaos_Pick(play, 0, 0);
    sRules.show = SWAP_SHOWS;
    sRules.spot = at;
    Pack_FloatText(&at, "Swap!", 0x80f0ffff, 1);
    Pack_Burst(&at, PART_STAR, 8, 5.f, 0x60e0ffff);
    Pack_Burst(&at, PART_STAR, 8, 5.f, 0xff70e0ff);
    PlaySound(SFX_BOX);
    return 0;
}

/* The old one and the new one, around each other: one shrinks to nothing, the other takes its place */
static void Rules_DrawSwap(PlayState* play)
{
    static const u32 kColors[2] = { 0x50e0ffff, 0xff60e0ff };
    Player* link;
    Vec3f p[7];
    f32 k;
    f32 size;
    s16 way;

    link = GET_PLAYER(play);
    K3_Begin(play, 1);
    if (link->meleeWeaponState > 0)
    {
        /* His blade has a color for each side */
        K3_Ray(&link->meleeWeaponInfo[0].base, &link->meleeWeaponInfo[0].tip, 9.f, 0x50e0ff90);
        K3_Halo(&link->meleeWeaponInfo[0].tip, 34.f, 0xff60e0a0);
    }
    if (!sRules.show || sRules.spot.y < -20000.f)
        return;
    k = 1.f - sRules.show / (f32)SWAP_SHOWS;
    for (int side = 0; side < 2; ++side)
    {
        for (int i = 0; i < 7; ++i)
        {
            f32 then = k - i * 0.025f;
            way = (s16)(s32)(then * then * 0x28000 + side * 0x8000);
            p[i] = Pack_Ahead(&sRules.spot, way, 26.f * Math_SinS((s16)(Wild_Clamp(then, 0.f, 1.f) * 0x7800)), 34.f * then);
        }
        size = side ? 0.3f + k : 1.15f - k;
        K3_Glow(1);
        K3_Ribbon(p, 7, 9.f * size, 0.f, (kColors[side] & 0xffffff00) | 0xb0);
        K3_Halo(&p[0], 44.f * size, (kColors[side] & 0xffffff00) | 0x90);
        K3_At(K3_BALL, &p[0], 12.f * size, kColors[side]);
        K3_At(K3_BALL, &p[0], 7.f * size, 0xffffffff);
    }
    if (sRules.show < 4)
        K3_Halo(&p[0], 90.f, 0xffc0f0c0);
}

/*
 * Trigger Happy: every swing and every item is a tenth of the bar
 */
static int Rules_TriggerHappy(PlayState* play, int what, void* arg)
{
    static const u16 kC[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
    u16 press;
    int n;

    if (what != META_TICK)
        return 0;
    n = gPackEv.swung;
    press = Wild_Input(play)->press.button;
    for (int i = 0; i < 3; ++i)
    {
        if ((press & kC[i]) && Brawl_CItem(i + 1) != ITEM_NONE)
            n++;
    }
    if (!n || gPackEv.talked)
        return 0;
    gChaosState.timer += n * Loony_FullBar() / 10;
    gChaosState.fed = FPS / 2;
    Pack_FloatText(&((Player*)arg)->actor.focus.pos, "+10%", 0xd080ffff, 0);
    PlaySound(SFX_CURSOR);
    /* An empty shell jumps out of his hand, and a spark flies up to the bar */
    Loony_Toss(sRules.shells, SHELLS, &((Player*)arg)->bodyPartsPos[BP_L_HAND], ((Player*)arg)->actor.shape.rot.y + 0x5000, 0x1800, 4.f, 9.f, 0);
    Pack_Burst(&((Player*)arg)->bodyPartsPos[BP_L_HAND], PART_SMOKE, 2, 1.5f, 0xe0d8f0a0);
    sRules.show = SPARK_FLIES;
    sRules.spot = ((Player*)arg)->bodyPartsPos[BP_L_HAND];
    return 0;
}

static void Rules_DrawShells(PlayState* play)
{
    MtxF f;

    K3_Begin(play, 0);
    for (int i = 0; i < SHELLS; ++i)
    {
        const LoonyBit* b = &sRules.shells[i];

        if (!b->left || (b->left < 12 && (b->left & 1)))
            continue;
        /* Tumbling in the air, flat on its side when it lies */
        K3_Frame(&f, &b->pos, (s16)(b->vel.y != 0.f ? b->left * 0x1a00 : 0x4000), (s16)(b->yaw + (b->vel.y != 0.f ? b->left * 0x700 : 0)), 0, 1.5f);
        K3_ModelR(K3M_SPENT_SHELL, &f, 0.f, -3.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    }
}

static void Rules_DrawSpark(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    f32 k;
    f32 to;

    if (!sRules.show || !Pack_Project(play, &sRules.spot, &x, &y, &w))
        return;
    to = 14.f + Loony_BarFill() * 292.f;
    for (int i = 4; i >= 0; --i)
    {
        k = 1.f - (sRules.show + i * 0.7f) / SPARK_FLIES;
        if (k < 0.f)
            continue;
        Art_Glow(dl, x + (to - x) * k * k, y + (7.f - y) * (1.f - (1.f - k) * (1.f - k)), 13.f - i * 2.2f, i ? 0xb060ff90 : 0xf0c0ffff);
    }
}

/*
 * Night Owl: it crawls by day and races at night, and the clock runs fast
 */
static int Rules_IsNight(void)
{
    return CLOCK < DAWN || CLOCK >= DUSK;
}

static int Rules_NightOwl(PlayState* play, int what, void* arg)
{
    Vec3f at;
    u16 now;
    u16 step;
    u16 extra;

    switch (what)
    {
    case META_TICK:
        if ((sRules.level > 0.3f) != Rules_IsNight() && (sRules.state != Rules_IsNight() || !sRules.age))
            PlaySound(NA_SE_EN_OWL_FLUTTER);
        sRules.state = Rules_IsNight();
        Rules_Level(sRules.state ? 1.f : 0.f);
        if (sRules.age % (sRules.state ? 100 : 40) == 39)
        {
            at = sRules.by;
            at.y += 18.f;
            Pack_FloatText(&at, sRules.state ? "Hoo!" : "z", sRules.state ? 0xffe080ff : 0xc0d0ffff, 0);
        }
        now = CLOCK;
        /* What the game moved it by, not a jump (songs, a new day) */
        step = now - sRules.lastClock;
        if (sRules.age && step && step <= 0x200)
        {
            extra = step * CLOCK_EXTRA;
#if defined(GAME_MM)
            /* Never over 6:00, where a new day (or the moon) starts */
            if ((u16)(DAWN - now) <= extra + 0x100)
                extra = 0;
#endif
            now += extra;
            CLOCK = now;
        }
        sRules.lastClock = now;
        break;
    case META_STEP:
        *(int*)arg = Rules_IsNight() ? 6 : (sRules.age & 1);
        break;
    }
    return 0;
}

/* An owl: asleep on his head by day; at night it flies around him, and looks at whoever plays */
static void Rules_DrawOwl(PlayState* play)
{
    Player* link;
    MtxF f;
    Vec3f to;
    Vec3f eye;
    f32 k;
    f32 flap;
    s16 way;
    s16 yaw;
    s16 look;
    s16 nod;

    link = GET_PLAYER(play);
    if (!Wild_Visible(link))
        return;
    k = sRules.level;
    way = (s16)(sRules.frames * 0x240);
    to = link->bodyPartsPos[BP_HEAD];
    to.y += GROWN ? 15.f : 13.f;
    if (k > 0.3f)
    {
        to = Pack_Ahead(&link->actor.world.pos, way, 58.f * k, TALL + 12.f + Math_SinS((s16)(sRules.frames * 0x500)) * 7.f);
        Rules_Follow(&to, 0.16f);
    }
    else
        Rules_Follow(&to, k > 0.1f ? 0.2f : 0.8f);
    yaw = k > 0.3f ? (s16)(way + 0x4000) : link->actor.shape.rot.y;
    sRules.byYaw += (s16)((s16)(yaw - sRules.byYaw) * 0.25f);
    nod = k > 0.3f ? 0 : (s16)(0x700 + Math_SinS((s16)(sRules.frames * 0x300)) * 0x500);
    /* Three beats of its wings, then it glides */
    flap = k <= 0.3f ? 0.f : (sRules.frames & 63) < 30 ? Math_SinS((s16)(sRules.frames * 0x1999)) : 0.16f;
    K3_Begin(play, 0);
    K3_Frame(&f, &sRules.by, (s16)(k > 0.3f ? 0x2400 : nod / 4), sRules.byYaw, (s16)(k > 0.3f ? -0xc00 : 0), 0.82f);
    K3_ModelR(K3M_BROWN_OWL, &f, 0.f, k > 0.3f ? -flap * 1.5f : 0.f, 0.f, 0, 0, 0, 1.f, 1.f + (k > 0.3f ? 0.f : 0.03f * Math_SinS((s16)(sRules.frames * 0x300))), 1.f, 0);
    for (int side = -1; side <= 1; side += 2)
    {
        if (k > 0.3f)
            K3_ModelR(K3M_OWL_WING, &f, side * 4.2f, 12.f - flap * 1.5f, 0.f, -0x2000, 0, (s16)(side * flap * 0x2400), side * 1.3f, 1.3f, 1.3f, 0);
        else
            K3_ModelR(K3M_OWL_FOLDED, &f, side * 4.4f, 12.6f, 0.f, 0, 0, 0, side, 1.f, 1.f, 0);
    }
    /* His head turns all the way around */
    eye = play->view.eye;
    look = k > 0.3f ? (s16)(Wild_Yaw(&sRules.by, &eye) - sRules.byYaw) : 0;
    K3_ModelR(K3M_BROWN_OWL_HEAD, &f, 0.f, 13.6f - flap * 1.5f, k > 0.3f ? 1.6f : 0.4f, (s16)(k > 0.3f ? -0x2000 : nod), look, 0, 1.f, 1.f, 1.f, 0xffd020ff);
    if (k > 0.3f)
    {
        /* His eyes light up the dark */
        K3_Begin(play, 1);
        to.x = f.xy * 17.f + f.xz * 6.f + f.xw;
        to.y = f.yy * 17.f + f.yz * 6.f + f.yw;
        to.z = f.zy * 17.f + f.zz * 6.f + f.zw;
        K3_Halo(&to, 26.f, 0xffd87058);
        K3_Begin(play, 0);
    }
    if (k <= 0.3f || (sRules.frames % 70) < 4)
        K3_ModelR(K3M_OWL_LIDS, &f, 0.f, 13.6f - flap * 1.5f, k > 0.3f ? 1.6f : 0.4f, (s16)(k > 0.3f ? -0x2000 : nod), look, 0, 1.f, 1.f, 1.f, 0);
}

/*
 * Kick Him When He's Down: the fewer hearts, the faster
 */

/* How many boots there are now, and how far each is with its kick, from 0 to 1 (`before`: a frame ago) */
static int Rules_Boots(void)
{
    return sRules.level < 0.05f ? 0 : 1 + (sRules.level > 0.45f) + (sRules.level > 0.8f);
}

static f32 Rules_Boot(int i, int before)
{
    int every;

    every = 46 - (int)(26.f * sRules.level);
    return ((sRules.frames + every - before + i * every / Rules_Boots()) % every) / (f32)every;
}

static s16 Rules_BootYaw(const Player* link, int i)
{
    /* From both sides first: one right behind him hides him */
    return (s16)(link->actor.shape.rot.y + (i < 2 ? (i ? 0x1e00 : -0x1e00) : 0));
}

static int Rules_KickHim(PlayState* play, int what, void* arg)
{
    Vec3f at;
    s16 most;

    most = gSave.info.playerData.healthCapacity;
    if (what == META_TICK)
    {
        Rules_Level(1.f - (gSave.info.playerData.health - 4) / (f32)(most > 16 ? most - 4 : 16));
        for (int i = 0; i < Rules_Boots(); ++i)
        {
            if (Rules_Boot(i, 0) < KICK_LANDS || Rules_Boot(i, 1) >= KICK_LANDS)
                continue;
            at = Pack_Ahead(&((Player*)arg)->actor.world.pos, Rules_BootYaw((Player*)arg, i) + 0x8000, 8.f, TALL * 0.42f);
            Pack_Burst(&at, PART_STAR, 3, 3.f, 0xffd060ff);
            Zany_SoundAt(play, &at, SFX_THUD);
        }
    }
    else if (what == META_STEP)
        Rules_Speed(arg, 6.f);
    return 0;
}

/* Old boots kick him from behind: the worse off he is, the more of them, the bigger and the faster */
static void Rules_DrawBoots(PlayState* play)
{
    Player* link;
    MtxF f;
    Vec3f at;
    f32 k;
    f32 swing;
    f32 size;
    s16 yaw;

    link = GET_PLAYER(play);
    if (!Wild_Visible(link))
        return;
    size = 0.5f + 0.25f * sRules.level;
    for (int i = 0; i < Rules_Boots(); ++i)
    {
        k = Rules_Boot(i, 0);
        /* Back slowly, a moment still, and in with it */
        if (k < 0.55f)
            swing = -Math_SinS((s16)(k / 0.55f * 0x4000));
        else if (k < 0.7f)
            swing = -1.f;
        else if (k < KICK_LANDS)
            swing = -1.f + (k - 0.7f) * 18.f;
        else
            swing = 0.8f * (1.f - (k - 0.8f) * 5.f);
        yaw = Rules_BootYaw(link, i);
        at = Pack_Ahead(&link->actor.world.pos, yaw + 0x8000, 20.f + (swing < 0.f ? 6.f : 0.f), TALL * 0.26f + 28.f * size);
        K3_Begin(play, 1);
        K3_Halo(&at, 40.f * size, 0xa060ff60);
        K3_Begin(play, 0);
        K3_Frame(&f, &at, (s16)(-swing * 0x2400), yaw, 0, size);
        K3_ModelR(K3M_KICK_BOOT, &f, 0.f, -28.f, 0.f, 0, 0, 0, 1.f, swing > 0.4f ? 0.92f : 1.f, swing > 0.4f ? 1.1f : 1.f, 0);
    }
}

/*
 * Cut Off One Head: two more take its place
 */
static int Rules_OneHead(PlayState* play, int what, void* arg)
{
    ChaosSlot* over;
    Vec3f at;
    int n;

    if (what != META_ENDED)
        return 0;
    over = arg;
    if (over->total < 2 * HEAD_MIN)
        return 0;
    n = 0;
    for (int i = 0; i < 2; ++i)
    {
        if (Chaos_Pick(play, 0, over->total / 2) != CHAOS_NONE)
            n++;
    }
    if (!n)
        return 0;
    at = GET_PLAYER(play)->actor.focus.pos;
    at.y += 16.f;
    Pack_FloatText(&at, "Two more!", 0x80ff70ff, 1);
    sRules.show = 2 * FPS;
    sRules.spot = GET_PLAYER(play)->actor.world.pos;
    PlaySound(NA_SE_EN_RIZA_CRY);
    return 0;
}

/* Two serpents' heads grow out of the ground behind him, and hiss */
static void Rules_DrawHeads(PlayState* play)
{
    const Vec3f* at;
    Vec3f p[8];
    Vec3f base;
    MtxF f;
    f32 up;
    f32 k;
    s16 yaw;
    s16 bend;

    at = &sRules.spot;
    up = sRules.show > 2 * FPS - 10 ? (2 * FPS - sRules.show) / 10.f : sRules.show < 10 ? sRules.show / 10.f : 1.f;
    yaw = Wild_Yaw(at, &play->view.eye);
    K3_Begin(play, 0);
    for (int side = -1; side <= 1; side += 2)
    {
        base = Pack_Ahead(at, yaw + 0x8000 + side * 0x1400, 34.f, 0.f);
        for (int i = 0; i < 8; ++i)
        {
            k = i / 7.f;
            bend = (s16)(sRules.frames * 0x500 + side * 0x2000 + i * 0x900);
            p[i] = Pack_Ahead(&base, yaw + 0x4000, side * k * k * 26.f + Math_SinS(bend) * 5.f * k, k * 62.f * up - 4.f);
            if (!i)
                continue;
            K3_Beam(&p[i - 1], &p[i], 11.f - i * 0.6f, i & 1 ? 0x3c9040ff : 0x4cb050ff);
            K3_At(K3_BALL, &p[i], 11.5f - i * 0.6f, 0x3c9040ff);
        }
        K3_Frame(&f, &p[7], (s16)(Math_SinS((s16)(sRules.frames * 0x900)) * 0x500), Wild_Yaw(&p[7], &GET_PLAYER(play)->actor.world.pos), 0, 0.95f);
        K3_Model(K3M_BAR_HEAD, &f, 0xffffffff);
        K3_ModelR(K3M_BAR_JAW, &f, 0.f, -1.5f, 1.f, 0x1200, 0, 0, 1.f, 1.f, 1.f, 0xffffffff);
    }
}

/*
 * Sleeper Agents: a full bar plants one, and it wakes up when it likes
 * (Chaos_Later: also after this has ended)
 */
static int Rules_Sleepers(PlayState* play, int what, void* arg)
{
    int delay;

    if (what == META_TICK)
    {
        for (int i = 0; i < SLEEPERS; ++i)
        {
            if (sRules.sleep[i])
                sRules.sleep[i]--;
        }
    }
    if (what != META_FULL)
        return 0;
    delay = 5 * FPS + Pack_Rand(115 * FPS);
    for (int i = 0; i < SLEEPERS; ++i)
    {
        if (!sRules.sleep[i])
        {
            sRules.sleep[i] = delay;
            break;
        }
    }
    Chaos_Later(delay);
    Pack_Note(play, "Agent planted", 0x90b0d0ff);
    PlaySound(SFX_TARGET);
    return 1;
}

static void Rules_DrawSleepers(Gfx** dl)
{
    f32 x;
    f32 y;
    f32 k;
    int n;

    /* Each in his dark glasses, asleep */
    n = 0;
    y = 116.f;
    for (int i = 0; i < SLEEPERS; ++i)
    {
        if (!sRules.sleep[i])
            continue;
        x = 306.f - (n % 5) * 19.f;
        y = 116.f + (n / 5) * 20.f;
        n++;
        Art_Circle(dl, x, y, 8.f, 0x0a0714e0);
        Art_Badge(dl, ART_BALL, x, y + 1.f, 6.8f, 0xffd0a0ff);
        Art_Oval(dl, x, y - 4.6f, 6.6f, 3.2f, 0x202028ff);
        Art_Fill(dl, x - 6.4f, y - 1.6f, x + 6.4f, y - 0.4f, 0x101014ff);
        Art_Oval(dl, x - 2.8f, y + 0.2f, 2.5f, 2.f, 0x101014ff);
        Art_Oval(dl, x + 2.8f, y + 0.2f, 2.5f, 2.f, 0x101014ff);
        k = ((sRules.frames + i * 17) % 50) / 50.f;
        Art_Text(dl, x + 3.f + k * 6.f, y - 11.f - k * 7.f, "z", 0xffffff00 | (u32)(255.f * (1.f - k)), 7.f + 4.f * k, ART_SHADOW);
    }
}

/*
 * Perfect Pairs: two at once that make each other worse
 */
static const u16 kPairs[][2] = {
    { CHAOS_ICE_FLOORS, CHAOS_GALE_FORCE },
    { CHAOS_GIANT_ENEMIES, CHAOS_TINY_LINK },
    { CHAOS_FLOOR_IS_LAVA, CHAOS_SNAIL_PACE },
    { CHAOS_UPSIDE_DOWN, CHAOS_REVERSE_CONTROLS },
    { CHAOS_LIGHTS_OUT, CHAOS_MINE_FIELD },
    { CHAOS_GLASS_LINK, CHAOS_BOMB_RAIN },
    { CHAOS_RED_LIGHT, CHAOS_SLIP_N_SLIDE },
    { CHAOS_BALANCE_BEAM, CHAOS_DRUNK_CAMERA },
    { CHAOS_LASER_GRID, CHAOS_GIANT_LINK },
    { CHAOS_STALKER, CHAOS_ANKLE_WEIGHTS },
    { CHAOS_CRUSHING_WALLS, CHAOS_WIDE_TURNS },
    { CHAOS_NO_HEALING, CHAOS_HEART_DRAIN },
    { CHAOS_GLASS_ANKLES, CHAOS_POGO },
    { CHAOS_LIBRARY_RULES, CHAOS_CLOWN_SHOES },
    { CHAOS_SPEEDING_TICKET, CHAOS_SUPER_SPEED },
    { CHAOS_COW_STAMPEDE, CHAOS_INPUT_LAG },
    { CHAOS_FOG, CHAOS_SWINGING_AXES },
    { CHAOS_THWOMPS, CHAOS_UNTIED_SHOES },
    { CHAOS_SANITY_METER, CHAOS_FLASHLIGHT },
    { CHAOS_HOT_SHOWER, CHAOS_DRUNK_CONTROLS },
    { CHAOS_ICICLES, CHAOS_EARTHQUAKE },
    { CHAOS_GOOMBA_STOMP, CHAOS_HEAVY_GRAVITY },
    { CHAOS_RUPEE_ARMOR, CHAOS_RUPEE_DRAIN },
    { CHAOS_ONE_HEART, CHAOS_HAILSTORM },
    { CHAOS_ENEMY_MAGNET, CHAOS_NO_SWORD },
    { CHAOS_AIRSTRIKE, CHAOS_ROLL_ADDICT },
    { CHAOS_TUNNEL_VISION, CHAOS_BULLET_HELL },
    { CHAOS_ROLLING_STONE, CHAOS_STICKY_STICK },
};

static int Rules_Pairs(PlayState* play, int what, void* arg)
{
    const u16* pair;
    int n;

    if (what != META_FULL)
        return 0;
    for (int tries = 0; tries < 14; ++tries)
    {
        n = Pack_Rand(ARRAY_COUNT(kPairs));
        pair = kPairs[n];
        if (n + 1 == sRules.count || !Chaos_Ready(play, pair[0]) || !Chaos_Ready(play, pair[1]))
            continue;
        for (int i = 0; i < 2; ++i)
        {
            Chaos_Start(play, pair[i], 0);
            sRules.pair[i] = pair[i];
        }
        sRules.count = n + 1;
        sRules.show = PAIR_FRAMES;
        PlaySound(SFX_FIVE);
        return 1;
    }
    return 0;
}

static void Rules_DrawPair(Gfx** dl)
{
    const char* name;
    f32 k;
    f32 w;
    f32 x;
    f32 y;

    /* The two come from both sides, and meet around a heart */
    k = sRules.show > PAIR_FRAMES - 10 ? (sRules.show - PAIR_FRAMES + 10) / 10.f : sRules.show < 10 ? 1.f - sRules.show / 10.f : 0.f;
    k = k * k * 190.f;
    y = LOW(204.f);
    for (int i = 0; i < 2; ++i)
    {
        name = Chaos_Name(sRules.pair[i]);
        w = Art_TextWidth(name, 12.f);
        x = i ? 176.f + k : 144.f - k - w;
        Art_Panel(dl, x - 7.f, y - 8.f, x + w + 7.f, y + 8.f, 0x5c2050e8, 0x240a20f0, 0xff80c0d0);
        Art_Text(dl, x, y - 6.f, name, 0xffffffff, 12.f, ART_SHADOW);
    }
    k = 9.f + Math_SinS((s16)(sRules.frames * 0x1400)) * 1.2f;
    Art_Glow(dl, 160.f, y, 20.f, 0xff60a080);
    Art_Badge(dl, ART_HEART, 160.f, y, k, 0xff5088ff);
}

/*
 * Snowball Effect: it rolls behind him, and each full bar (ten seconds) one
 * more sticks to it. They end when this does
 */
static int Rules_Snowball(PlayState* play, int what, void* arg)
{
    Player* link;
    Vec3f to;
    int step;

    link = GET_PLAYER(play);
    switch (what)
    {
    case META_STEP:
        step = gChaosState.config.interval * 2 / ROLL_STEP;
        *(int*)arg = step > 1 ? step : 1;
        break;
    case META_FULL:
        if (Chaos_Pick(play, 0, gChaosState.slots[META_SLOT].left) == CHAOS_NONE)
            return 1;
        sRules.count++;
        Pack_Burst(&sRules.ball.pos, PART_SMOKE, 8, 4.f, 0xf0f8ffd0);
        PlaySound(NA_SE_EV_LAND_DIRT);
        return 1;
    case META_TICK:
        if (!sRules.state || Pack_DistXZ(&sRules.ball.pos, &link->actor.world.pos) > 700.f)
        {
            sRules.ball.pos = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x8000, 60.f, 0.f);
            sRules.ball.pos.y = link->actor.world.pos.y;
            sRules.ball.yaw = link->actor.shape.rot.y;
            sRules.state = 1;
        }
        sRules.size += (0.5f + 0.35f * sRules.count - sRules.size) * 0.1f;
        to = link->actor.world.pos;
        Zany_Walk(play, &sRules.ball, &to, Pack_DistXZ(&sRules.ball.pos, &to) > 34.f + sRules.size * 12.f ? 8.f : 0.f, 0x800);
        sRules.roll += sRules.ball.speed / (sRules.size * 10.f) * (0x8000 / 3.1416f);
        /* It runs into him, and pushes him along */
        if (Pack_DistXZ(&sRules.ball.pos, &link->actor.world.pos) < sRules.size * 11.f)
            Brawl_Push(link, Wild_Yaw(&sRules.ball.pos, &link->actor.world.pos), 5.f);
        if (sRules.ball.speed > 0.f && !(sRules.frames & 3))
            Pack_Burst(&sRules.ball.pos, PART_SMOKE, 1, 1.f, 0xf0f8ff90);
        break;
    }
    return 0;
}

static void Rules_DrawBall(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    if (!sRules.state)
        return;
    K3_Begin(play, 1);
    Zany_Shadow(&sRules.ball.pos, sRules.size * 24.f, 0x80);
    pos = sRules.ball.pos;
    pos.y += sRules.size * 9.4f;
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, (s16)(s32)sRules.roll, sRules.ball.yaw, 0, sRules.size);
    K3_Model(K3M_SNOWBALL, &f, 0xffffffff);
}

/*
 * No Loitering: the longer in one spot, the faster
 */
#define SPOT_R      110.f

static int Rules_NoLoitering(PlayState* play, int what, void* arg)
{
    Player* link;
    u32 color;

    link = GET_PLAYER(play);
    if (what == META_TICK)
    {
        if (!sRules.age || Pack_Dist(&sRules.spot, &link->actor.world.pos) > SPOT_R)
        {
            sRules.spot = link->actor.world.pos;
            sRules.count = 0;
        }
        else if (sRules.count < 0x7000)
            sRules.count++;
        Rules_Level((sRules.count - 2 * FPS) / (12.f * FPS));
        if (sRules.count == 5 * FPS)
        {
            Pack_Note(play, "Move along!", 0xff8060ff);
            PlaySound(SFX_FOUND);
        }
        color = Loony_Mix(0x60ff80ff, 0xff3020ff, sRules.level);
        Pack_SignAt(&sRules.spot, SIGN_WAVE, SPOT_R, (s16)(sRules.frames * (0x300 + (int)(sRules.level * 0xc00))), Art_Shade(color, -0.4f), color);
    }
    else if (what == META_STEP)
        Rules_Speed(arg, 8.f);
    return 0;
}

/*
 * Auto-Renewal: they go on and on, unless he cancels them, one at a time
 */
static int Rules_Renewal(PlayState* play, int what, void* arg)
{
    ChaosSlot* s;
    Player* link;

    if (what == META_OVER)
    {
        s = arg;
        s->left = s->total;
        Pack_Note(play, "Renewed!", 0x80c0ffff);
        PlaySound(SFX_RUPEE_COUNT);
        if (!sRules.show)
            sRules.show = RENEW_FRAMES;
        return 1;
    }
    if (what != META_TICK)
        return 0;
    link = arg;
    if (sRules.show == RENEW_FRAMES - STAMP_HITS)
    {
        PlaySound(SFX_THUD);
        Pack_Burst(&sRules.by, PART_SMOKE, 4, 3.f, 0xf0e0c0a0);
    }
    s = Rules_NextToEnd();
    sRules.state = s && Pack_Standing(link) && fabsf(LINK_SPEED(link)) < 0.6f;
    if (!sRules.state || !(Wild_Input(play)->cur.button & L_TRIG))
    {
        sRules.count = 0;
        return 0;
    }
    if (++sRules.count % 10 == 0)
        PlaySound(SFX_TICK);
    if (sRules.count < CANCEL_FRAMES)
        return 0;
    sRules.count = 0;
    Chaos_End(play, s);
    sRules.show = 0;
    Wild_Shards(&link->actor.focus.pos, 14, 5.f, 0xf8e8bcff, 0xd0202aff);
    Pack_Note(play, "Cancelled", 0x80ff90ff);
    PlaySound(SFX_CHIME);
    return 0;
}

#if defined(GAME_MM)
# define CONTRACT_SIDE  -0x4000
# define CONTRACT_UP    (TALL * 0.5f)
#else
# define CONTRACT_SIDE  0x4000
# define CONTRACT_UP    (TALL + 2.f)
#endif

/* The contract unrolls beside him, a stamp comes down on it, and an arrow goes around */
static void Rules_DrawContract(PlayState* play)
{
    MtxF f;
    Vec3f to;
    Vec3f p[12];
    f32 open;
    f32 k;
    f32 far;
    f32 up;
    s16 yaw;
    int t;

    if (!sRules.show || sRules.show > RENEW_FRAMES)
        return;
    t = RENEW_FRAMES - sRules.show;
    /* Beside him, where its prompt isn't: above him are the names */
    to = GET_PLAYER(play)->actor.world.pos;
    to = Pack_Ahead(&to, (s16)(Wild_Yaw(&to, &play->view.eye) + CONTRACT_SIDE), 40.f, CONTRACT_UP);
    Rules_Follow(&to, 0.3f);
    open = t < 9 ? 0.12f + 0.88f * Math_SinS((s16)(t * 0x4000 / 9)) : sRules.show < 7 ? sRules.show / 7.f : 1.f;
    yaw = Wild_Yaw(&sRules.by, &play->view.eye);
    /* It gives a little under the stamp */
    k = t >= STAMP_HITS && t < STAMP_HITS + 6 ? (STAMP_HITS + 6 - t) / 6.f : 0.f;
    K3_Begin(play, 0);
    K3_Frame(&f, &sRules.by, (s16)(-0x300 - k * 0x900), (s16)(yaw + Math_SinS((s16)(sRules.frames * 0x500)) * 0x300), 0, 1.05f);
    K3_ModelR(K3M_CONTRACT, &f, 0.f, 0.f, -k * 5.f, 0, 0, 0, 1.f, open, 1.f, 0);
    if (t > 8 && t < STAMP_HITS + 10)
    {
        far = t < STAMP_HITS ? (STAMP_HITS - t) / 8.f : (t - STAMP_HITS) / 10.f;
        far *= far;
        up = t < STAMP_HITS ? far * 34.f : far * 24.f;
        /* Its face to the paper */
        K3_ModelR(K3M_RUBBER_STAMP, &f, -2.f + far * 18.f, -3.f + up, 2.f + far * 26.f - k * 5.f, (s16)(0x4000 - far * 0x1000), 0, (s16)(far * -0x1000), 0.85f, 0.85f * (1.f - k * 0.18f), 0.85f, 0);
    }
    if (t >= STAMP_HITS + 2)
    {
        K3_Begin(play, 1);
        K3_Glow(1);
        for (int i = 0; i < 12; ++i)
        {
            s16 a = (s16)(i * 0x1180 - sRules.frames * 0x380);
            f32 x = -2.f + Math_SinS(a) * 7.5f;
            f32 y = -3.f + Math_CosS(a) * 7.5f;
            p[i].x = f.xx * x + f.xy * y * open + f.xz * 2.4f + f.xw;
            p[i].y = f.yx * x + f.yy * y * open + f.yz * 2.4f + f.yw;
            p[i].z = f.zx * x + f.zy * y * open + f.zz * 2.4f + f.zw;
        }
        K3_Ribbon(p, 12, 0.6f, 5.f, 0xe02038f0);
        K3_Glow(0);
    }
}

static void Rules_DrawRenewal(Gfx** dl)
{
    char text[64];
    ChaosSlot* s;

    s = Rules_NextToEnd();
    if (!s)
        return;
    if (sRules.state)
    {
        Brawl_Copy(text, "Hold " ART_L ": cancel ");
        Brawl_Cat(text, Chaos_Name(s->effect));
    }
    else
        Brawl_Copy(text, "Stand still to cancel");
    Loony_Prompt(dl, LOW(200.f), text, sRules.count / (f32)CANCEL_FRAMES, 0x60a8ffff);
}

/*
 * Side Effects: every main effect comes with an ailment
 */
static void Rules_Ailments(void)
{
    ChaosSlot* s;
    int best;

    for (int i = 0; i < AILS; ++i)
        sRules.has[i] = 0;
    for (int i = 0; i < SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED && sRules.ailOf[i] == s->effect + 1)
            sRules.has[sRules.ail[i]]++;
        else
            sRules.ailOf[i] = 0;
    }
    for (int i = 0; i < SLOTS; ++i)
    {
        s = &gChaosState.slots[i];
        if (s->state != SLOT_TIMED || sRules.ailOf[i])
            continue;
        /* One that he hasn't got yet, if there is one */
        best = Pack_Rand(AILS);
        for (int j = 0; j < AILS && sRules.has[best]; ++j)
            best = (best + 1) % AILS;
        sRules.ailOf[i] = s->effect + 1;
        sRules.ail[i] = best;
        sRules.has[best]++;
    }
}

static int Rules_SideEffects(PlayState* play, int what, void* arg)
{
    Player* link;
    Input* input;

    if (what != META_TICK)
        return 0;
    link = arg;
    Rules_Ailments();
    for (int i = 0; i < 2; ++i)
    {
        if (sRules.ailWait[i])
            sRules.ailWait[i]--;
    }
    if (sRules.has[AIL_HICCUP] && !sRules.ailWait[0] && Pack_Standing(link))
    {
        link->actor.velocity.y = 5.5f;
        Pack_Voice(link, VOICE_SURPRISE);
        Pack_FloatText(&link->actor.focus.pos, "*hic*", 0xffffffff, 0);
        sRules.ailWait[0] = 2 * FPS + Pack_Rand(2 * FPS);
    }
    if (sRules.has[AIL_SNEEZE] && !sRules.ailWait[1] && Pack_Free(link))
    {
        Pack_FloatText(&link->actor.focus.pos, "CHOO!", 0xffe040ff, 1);
        Pack_Voice(link, VOICE_SNEEZE);
        Pack_Burst(&link->actor.focus.pos, PART_DROP, 6, 4.f, 0xc0e8ffc0);
        ChaosBase_Fling(link->actor.shape.rot.y + 0x8000, 9.f, 6);
        sRules.ailWait[1] = 4 * FPS + Pack_Rand(4 * FPS);
    }
    /* A limp: on every other step he slows down and sinks to one side */
    if (sRules.has[AIL_LIMP] && Pack_Standing(link) && LINK_SPEED(link) > 1.f)
    {
        sRules.limp += 0xd00;
        if (sRules.limp > 0)
            LINK_SPEED(link) *= 0.62f;
    }
    else
        sRules.limp = 0;
    /* Slippery hands: one time in three, what he takes out is on the ground */
    input = Wild_Input(play);
    if (sRules.slip)
    {
        sRules.slip--;
        Pack_Release(input, B_BUTTON);
        if (sRules.slip == FPS)
            PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
    }
    else if (sRules.has[AIL_SLIPPERY] && gPackEv.swung && !Pack_Rand(3))
    {
        sRules.slip = FPS * 3 / 2;
        sRules.slipPos = link->bodyPartsPos[BP_L_HAND];
        sRules.slipYaw = link->actor.shape.rot.y;
        Pack_FloatText(&sRules.slipPos, "Oops!", 0xffffffff, 1);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    if (sRules.has[AIL_SLIPPERY] && (input->press.button & (L_CBUTTONS | D_CBUTTONS | R_CBUTTONS)) && !Pack_Rand(3))
    {
        Pack_Release(input, L_CBUTTONS | D_CBUTTONS | R_CBUTTONS);
        Pack_FloatText(&link->bodyPartsPos[BP_L_HAND], "Slipped!", 0xffffffff, 0);
        PlaySound(SFX_ERROR);
    }
    return 0;
}

/* The sword he dropped: end over end, then it lies there */
static void Rules_DrawSlip(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    void* obj;
    u32 dl;
    f32 half;
    f32 k;
    f32 floor;

    if (!sRules.slip || !Gear_SwordModel(&obj, &dl, &half))
        return;
    k = (FPS * 3 / 2 - sRules.slip) / (f32)(FPS / 2);
    floor = GET_PLAYER(play)->actor.world.pos.y + 1.f;
    pos = Pack_Ahead(&sRules.slipPos, sRules.slipYaw, (k > 1.f ? 1.f : k) * 34.f, 0.f);
    if (k < 1.f)
        pos.y = floor + (sRules.slipPos.y - floor) * (1.f - k * k) + 26.f * k * (1.f - k);
    else
        pos.y = floor;
    K3_Frame(&f, &pos, 0, sRules.slipYaw + 0x2000, k < 1.f ? (s16)(k * 0x18000) : 0, 0.01f);
    Gear_DrawSword(play, &f, obj, dl, half);
}

static void Rules_DrawAilments(Gfx** dl)
{
    static const char* const kAils[AILS] = { "hiccups", "a limp", "slippery hands", "sneezing" };
    char text[48];
    f32 y;
    f32 w;
    f32 most;
    int n;

    /* The small print on the box */
    n = 0;
    most = 60.f;
    for (int i = 0; i < SLOTS; ++i)
    {
        if (!sRules.ailOf[i] || n >= 5)
            continue;
        w = Art_TextWidth(Chaos_Name(sRules.ailOf[i] - 1), 9.f) + Art_TextWidth(kAils[sRules.ail[i]], 9.f) + 8.f;
        if (w > most)
            most = w;
        n++;
    }
    if (!n)
        return;
    y = LOW(222.f) - n * 10.f - 12.f;
    Art_Panel(dl, 6.f, y, 16.f + most, y + 14.f + n * 10.f, 0xf4f4f0f0, 0xd8d8d4f0, 0xd03030ff);
    Art_Fill(dl, 7.f, y + 1.f, 15.f + most, y + 11.f, 0xd03030ff);
    Art_Text(dl, 10.f, y + 1.f, "Side effects", 0xffffffff, 9.5f, 0);
    y += 12.f;
    n = 0;
    for (int i = 0; i < SLOTS; ++i)
    {
        if (!sRules.ailOf[i] || n++ >= 5)
            continue;
        Brawl_Copy(text, Chaos_Name(sRules.ailOf[i] - 1));
        Brawl_Cat(text, ": ");
        Art_Text(dl, 10.f, y, text, 0x303038ff, 9.f, 0);
        Art_Text(dl, 10.f + Art_TextWidth(text, 9.f), y, kAils[sRules.ail[i]], 0xb02020ff, 9.f, 0);
        y += 10.f;
    }
}

/*
 * Winning Streak: the longer unhurt, the faster. He leaves fire where he runs
 */
static void Rules_Burn(Player* link)
{
    const Vec3f* last;

    for (int i = 0; i < TRAIL; ++i)
    {
        if (sRules.burns[i])
            sRules.burns[i]--;
    }
    last = &sRules.trail[(sRules.trailAt + TRAIL - 1) % TRAIL];
    if (sRules.level < 0.04f || !(link->actor.bgCheckFlags & 1))
        return;
    if (Pack_DistXZ(last, &link->actor.world.pos) < 26.f && sRules.burns[(sRules.trailAt + TRAIL - 1) % TRAIL])
        return;
    sRules.trail[sRules.trailAt] = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x8000, 9.f, 0.f);
    sRules.burns[sRules.trailAt] = STREAK_BURNS;
    sRules.trailAt = (sRules.trailAt + 1) % TRAIL;
}

static void Rules_DrawStreak(PlayState* play)
{
    f32 k;

    K3_Begin(play, 1);
    for (int i = 0; i < TRAIL; ++i)
    {
        if (!sRules.burns[i])
            continue;
        k = sRules.burns[i] > STREAK_BURNS - 5 ? (STREAK_BURNS - sRules.burns[i]) / 5.f : sRules.burns[i] / (STREAK_BURNS - 5.f);
        Zany_Fire(&sRules.trail[i], k * (0.1f + 0.24f * sRules.level), sRules.frames + i * 9, i * 0x2300);
    }
}

static int Rules_Streak(PlayState* play, int what, void* arg)
{
    if (what == META_TICK)
    {
        if (gPackEv.hit || gPackEv.hurt)
        {
            if (sRules.count > 10 * FPS)
            {
                Pack_Note(play, "Streak over", 0xa0a0b0ff);
                PlaySound(SFX_ERROR);
            }
            sRules.count = 0;
            sRules.level = 0.f;
            /* All of it goes out at once */
            for (int i = 0; i < TRAIL; ++i)
            {
                if (sRules.burns[i])
                    Pack_Burst(&sRules.trail[i], PART_SMOKE, 3, 2.f, 0x909098b0);
                sRules.burns[i] = 0;
            }
        }
        else if (sRules.count < 0x7000)
            sRules.count++;
        if (sRules.count && sRules.count % (15 * FPS) == 0)
        {
            PlaySound(SFX_ITEM);
            sRules.show = FPS;
        }
        Rules_Level(sRules.count / (60.f * FPS));
        Rules_Burn((Player*)arg);
    }
    else if (what == META_STEP)
        Rules_Speed(arg, 8.f);
    return 0;
}

/*
 * Four Little Bars, each at its own speed
 */
static const u32 kBarColors[BARS] = { 0xff5060ff, 0xffb030ff, 0x50d878ff, 0x50a8ffff };

static int Rules_FourBars(PlayState* play, int what, void* arg)
{
    static const u8 kSpeed[BARS] = { 6, 4, 3, 2 };       /* The normal bar's: 2 */

    if (what == META_STEP)
    {
        *(int*)arg = 0;
        return 0;
    }
    if (what == META_FULL)
        return 1;
    if (what != META_TICK || !Loony_FullBar())
        return 0;
    for (int i = 0; i < BARS; ++i)
    {
        sRules.bars[i] += kSpeed[i];
        if (sRules.bars[i] < Loony_FullBar())
            continue;
        sRules.bars[i] = 0;
        Chaos_Pick(play, 0, 10 * FPS);
    }
    return 0;
}

static void Rules_DrawFourBars(Gfx** dl)
{
    f32 x;
    f32 y;
    f32 fall;
    f32 k;

    /* The pieces fall away from each other, and find their places */
    k = sRules.age < FPS ? 1.f - sRules.age / (f32)FPS : 0.f;
    for (int i = 0; i < BARS; ++i)
    {
        fall = k * k;
        x = 12.f + i * 75.f;
        y = 4.f + fall * (i & 1 ? 26.f : 14.f);
        k = (f32)sRules.bars[i] / (Loony_FullBar() + 1);
        /* Each in a plate of its own, cut from the bar's: brass around it, a stud at either end */
        Art_Panel(dl, x - 4.f, y - 2.5f, x + 70.f, y + 8.5f, 0x3c3054ff, 0x181024ff, 0xb89048ff);
        Art_Lamp(dl, x - 0.5f, y + 3.f, 1.8f, kBarColors[i], k > 0.85f);
        x += 3.f;
        Art_Bar(dl, x, y, x + 65.f, y + 6.f, k, kBarColors[i]);
        if (k > 0.85f && (sRules.frames & 4))
            Art_Glow(dl, x + 65.f * k, y + 3.f, 9.f, kBarColors[i]);
        k = sRules.age < FPS ? 1.f - sRules.age / (f32)FPS : 0.f;
    }
}

/*
 * Dead Man's Switch: B is held, or else. The game doesn't see that button
 */
static int Rules_DeadMan(PlayState* play, int what, void* arg)
{
    Input* input;
    int held;

    if (what != META_TICK)
        return 0;
    input = Wild_Input(play);
    held = (input->cur.button & B_BUTTON) != 0;
    Pack_Release(input, B_BUTTON);
    if (held && !sRules.state)
        PlaySound(SFX_CURSOR);
    if (sRules.age < GRACE && !held && !sRules.count)
        return 0;
    if (held)
    {
        /* Let go, held and let go again: that counts too, not more than once a second */
        sRules.count = 1;
        if (sRules.wait > 0 && !sRules.state)
            sRules.wait = FPS;
        else if (sRules.wait > 0 && sRules.wait <= FPS)
            sRules.wait--;
        else
            sRules.wait = 0;
    }
    else if (sRules.wait > 0)
        sRules.wait--;
    else
    {
        Chaos_Pick(play, 0, 0);
        sRules.wait = RELEASE_STEP;
        sRules.count = 1;
        Pack_Note(play, "Let go!", 0xff5040ff);
        ChaosBase_Flash(3);
        PlaySound(SFX_EXPLOSION);
    }
    if (!held && sRules.wait && sRules.wait <= 3 * FPS && sRules.wait % FPS == 0)
        PlaySound(SFX_TICK);
    if (!held)
    {
        /* A ring closes in on him, and the wires spit */
        Pack_SignAt(&((Player*)arg)->actor.world.pos, SIGN_WAVE, 18.f + 90.f * sRules.wait / RELEASE_STEP, (s16)(sRules.frames * 0x600), 0x801008ff, 0xff5030ff);
        if (sRules.frames % 3 == 0)
            Pack_Burst(&((Player*)arg)->bodyPartsPos[BP_L_HAND], PART_STAR, 1, 3.f, 0xffc060ff);
    }
    sRules.state = held;
    return 0;
}

/* The lamp on it, and what is coming when it isn't held */
static void Rules_DrawLamp(PlayState* play)
{
    const Vec3f* at;

    at = &GET_PLAYER(play)->bodyPartsPos[BP_L_HAND];
    K3_Begin(play, 1);
    if (sRules.state)
    {
        K3_Halo(at, 34.f + 6.f * Math_SinS((s16)(sRules.frames * 0x700)), 0x40ff6080);
        return;
    }
    if (sRules.age < GRACE && !sRules.count)
    {
        K3_Halo(at, sRules.frames & 8 ? 44.f : 20.f, 0xffc04090);
        return;
    }
    K3_Halo(at, sRules.frames & 2 ? 64.f : 34.f, 0xff3020b0);
}

static void Rules_DrawDeadMan(Gfx** dl)
{
    char text[32];

    if (sRules.state)
    {
        Loony_Prompt(dl, LOW(206.f), "Don't let go of " ART_B, -1.f, 0x60e080ff);
        return;
    }
    if (sRules.age < GRACE && !sRules.count)
    {
        Loony_Count(text, "Hold " ART_B "! ", (GRACE - sRules.age) / FPS + 1, "");
        Loony_Prompt(dl, LOW(200.f), text, sRules.age / (f32)GRACE, 0xffc040ff);
        return;
    }
    Loony_Prompt(dl, LOW(200.f), "Hold " ART_B "!", 1.f - sRules.wait / (f32)RELEASE_STEP, 0xff4030ff);
}

/*
 * Needy Bar: it wants a button pressed, now
 */
static const u16 kNeeds[] = { A_BUTTON, B_BUTTON, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS, U_CBUTTONS, R_TRIG, Z_TRIG, L_TRIG };
static const char* const kNeedNames[] = { ART_A, ART_B, ART_CLEFT, ART_CDOWN, ART_CRIGHT, ART_CUP, ART_R, ART_Z, ART_L };

static int Rules_Needy(PlayState* play, int what, void* arg)
{
    u16 press;

    if (what != META_TICK)
        return 0;
    if (sRules.wait)
        sRules.wait--;
    press = Wild_Input(play)->press.button;
    switch (sRules.state)
    {
    case NEED_ASK:
        if (press & kNeeds[sRules.next])
        {
            sRules.state = NEED_HAPPY;
            sRules.wait = 2 * FPS;
            PlaySound(SFX_CHIME);
            break;
        }
        if (sRules.wait % FPS == 0)
            PlaySound(SFX_TICK);
        if (sRules.wait)
            break;
        sRules.state = NEED_TANTRUM;
        sRules.wait = 2 * FPS;
        Chaos_Pick(play, 0, 0);
        Pack_Quake(play, 4, 12);
        PlaySound(NA_SE_EN_RIZA_CRY);
        PlaySound(SFX_HAMMER);
        break;
    case NEED_CALM:
        if (sRules.wait || gPackEv.talked)
            break;
        sRules.state = NEED_ASK;
        /* (L opens Chaos Test Mode's picker there) */
        sRules.next = Pack_Rand(ARRAY_COUNT(kNeeds) - 1);
        sRules.wait = ASK_FRAMES;
        PlaySound(SFX_HEY);
        break;
    default:
        if (sRules.wait)
            break;
        sRules.state = NEED_CALM;
        sRules.wait = 3 * FPS + Pack_Rand(4 * FPS);
        break;
    }
    return 0;
}

static void Rules_DrawNeedy(Gfx** dl)
{
    char text[24];
    f32 x;
    f32 y;
    f32 k;
    f32 look;
    u32 skin;

    /* Its face hangs from it, between the hearts and the buttons, and two hands hold on to it */
    x = 138.f;
    y = 23.f;
    if (sRules.state == NEED_TANTRUM)
    {
        x += Pack_RandF(-3.f, 3.f);
        y += Pack_RandF(-1.5f, 1.5f);
    }
    else if (sRules.state == NEED_HAPPY)
        y += fabsf(Math_SinS((s16)(sRules.frames * 0x1000))) * -2.f + 1.f;
    skin = sRules.state == NEED_TANTRUM ? 0xff5040ff : sRules.state == NEED_HAPPY ? 0xff90d0ff : 0xb070ffff;
    Art_Glow(dl, x, y, 26.f, (skin & 0xffffff00) | 0x50);
    Art_BadgeWide(dl, ART_BALL, x, y, 17.4f, 12.4f, skin);
    look = sRules.state == NEED_CALM ? Math_SinS((s16)(sRules.frames * 0x240)) * 1.6f : 0.f;
    for (int i = -1; i <= 1; i += 2)
    {
        if (sRules.state == NEED_HAPPY)
        {
            Art_Oval(dl, x + i * 6.f, y - 2.f, 3.2f, 3.f, 0x301040ff);
            Art_Oval(dl, x + i * 6.f, y - 0.6f, 3.2f, 3.f, skin);
            Art_Oval(dl, x + i * 11.f, y + 2.6f, 2.4f, 1.5f, 0xff5090c0);
            continue;
        }
        Art_Oval(dl, x + i * 6.f, y - 2.f, 3.9f, sRules.state == NEED_ASK ? 5.2f : 4.4f, 0xffffffff);
        Art_Circle(dl, x + i * 6.f + look, y - 1.f, sRules.state == NEED_ASK ? 2.7f : 1.9f, 0x201030ff);
        Art_Circle(dl, x + i * 6.f + look - 0.8f, y - 2.f, 0.8f, 0xffffffff);
        if (sRules.state == NEED_TANTRUM)
            Art_Line(dl, x + i * 10.f, y - 9.f, x + i * 3.f, y - 5.4f, 2.f, 0x601010ff);
        else if (sRules.state == NEED_ASK)
            Art_Oval(dl, x + i * 8.f, y + 4.f + (sRules.frames % 12) * 0.5f, 1.2f, 1.7f, 0x90d0ffff);
    }
    if (sRules.state == NEED_TANTRUM)
    {
        Art_Oval(dl, x, y + 5.6f, 5.6f, 4.2f, 0x401018ff);
        Art_Oval(dl, x, y + 7.8f, 3.4f, 1.9f, 0xff7080ff);
    }
    else if (sRules.state == NEED_HAPPY)
    {
        Art_Oval(dl, x, y + 4.f, 4.6f, 3.6f, 0x401030ff);
        Art_Fill(dl, x - 5.f, y, x + 5.f, y + 3.f, skin);
    }
    else
        Art_Oval(dl, x, y + 5.4f, sRules.state == NEED_ASK ? 2.2f + Math_SinS((s16)(sRules.frames * 0x1800)) * 0.8f : 2.6f, sRules.state == NEED_ASK ? 1.9f : 0.8f, 0x401030ff);
    for (int i = -1; i <= 1; i += 2)
    {
        Art_Badge(dl, ART_BALL, x + i * 19.f, 8.f, 3.8f, skin);
    }
    if (sRules.state == NEED_CALM)
        return;
    Brawl_Copy(text, sRules.state == NEED_ASK ? "Press " : sRules.state == NEED_HAPPY ? "Thank you!" : "WAAAAH!");
    if (sRules.state == NEED_ASK)
    {
        Brawl_Cat(text, kNeedNames[sRules.next]);
        Brawl_Cat(text, "! Now!");
    }
    k = Art_TextWidth(text, 14.f) * 0.5f + 9.f;
    Art_Triangle(dl, x, y + 10.f, 5.f, 6.f, 0xffffffff);
    Art_Panel(dl, x - k, y + 15.f, x + k, y + 32.f, 0xffffffff, 0xe8e0f4ff, 0x603090ff);
    Art_Text(dl, x - k + 9.f, y + 16.5f, text, 0x301850ff, 14.f, 0);
    if (sRules.state == NEED_ASK)
        Art_Bar(dl, x - k + 4.f, y + 33.f, x + k - 4.f, y + 37.f, sRules.wait / (f32)ASK_FRAMES, sRules.wait < FPS ? 0xff4030ff : 0xffc040ff);
}

/*
 * False Alarms: nothing, nothing, nothing, nothing, everything
 */
static int Rules_FalseAlarms(PlayState* play, int what, void* arg)
{
    int step;

    switch (what)
    {
    case META_STEP:
        /* Twenty seconds at most, or the real one never comes */
        step = (gChaosState.config.interval * 2 + 19) / 20;
        *(int*)arg = step > 2 ? step : 2;
        break;
    case META_TICK:
        Rules_Level(Loony_BarFill() > 0.8f ? 1.f : 0.f);
        if (Loony_BarFill() > 0.8f && sRules.frames % 16 == 0)
            PlaySound(SFX_ALARM);
        break;
    case META_FULL:
        sRules.show = 3 * FPS;
        if (!sRules.next)
            sRules.next = 4 + Pack_Rand(3);
        if (++sRules.count < sRules.next)
        {
            sRules.state = 0;
            PlaySound(SFX_CANCEL);
            return 1;
        }
        sRules.count = sRules.next = 0;
        sRules.state = 1;
        for (int i = 4 + Pack_Rand(5); i > 0; --i)
            Chaos_Pick(play, 0, 0);
        ChaosBase_Flash(5);
        Pack_Quake(play, 8, 20);
        PlaySound(SFX_EXPLOSION);
        PlaySound(NA_SE_EV_LIGHTNING);
        return 1;
    }
    return 0;
}

static void Rules_DrawAlarm(Gfx** dl)
{
    f32 k;
    f32 x;

    /* Two alarm lamps on the bar, turning when it is about to fill */
    for (int i = 0; i < 2; ++i)
    {
        x = i ? 143.f : 111.f;
        k = sRules.level * (0.5f + 0.5f * Math_SinS((s16)(sRules.frames * 0x1000 + i * 0x8000)));
        if (k > 0.02f)
            Art_Glow(dl, x, 21.f, 12.f + 18.f * k, 0xff302000 | (u32)(200.f * k));
        Art_Badge(dl, ART_BALL, x, 21.f, 6.2f, Loony_Mix(0xa02018ff, 0xffb0a0ff, k));
        Art_Fill(dl, x - 6.f, 13.f, x + 6.f, 17.5f, 0x505060ff);
        Art_Fill(dl, x - 6.f, 13.f, x + 6.f, 14.f, 0xa0a0b0ff);
    }
    if (!sRules.show)
        return;
    k = sRules.show > 3 * FPS - 5 ? (3 * FPS - sRules.show) / 5.f : 1.f;
    if (sRules.state)
        Art_Center(dl, LOW(212.f), "THIS IS NOT A DRILL!", sRules.frames & 4 ? 0xff4030ff : 0xffe040ff, 24.f * k + 1.f, ART_TITLE);
    else if (sRules.show > FPS)
        Art_Center(dl, 56.f, "False alarm", 0xc8d0e0ff, 16.f * k + 1.f, ART_TITLE);
}

/*
 * All of them
 */
static int Rules_Meta(PlayState* play, int what, void* arg)
{
    static int (*const kRules[])(PlayState*, int, void*) = {
        Rules_OneUpper, Rules_SwingAndSwap, Rules_TriggerHappy, Rules_NightOwl, Rules_KickHim, Rules_OneHead,
        Rules_Sleepers, Rules_Pairs, Rules_Snowball, Rules_NoLoitering, Rules_Renewal, Rules_SideEffects,
        Rules_Streak, Rules_FourBars, Rules_DeadMan, Rules_Needy, Rules_FalseAlarms,
    };
    static const u16 kWhich[] = {
        CHAOS_ONE_UPPER, CHAOS_SWING_AND_SWAP, CHAOS_TRIGGER_HAPPY, CHAOS_NIGHT_OWL, CHAOS_KICK_HIM_WHEN_DOWN, CHAOS_CUT_OFF_ONE_HEAD,
        CHAOS_SLEEPER_AGENTS, CHAOS_PERFECT_PAIRS, CHAOS_SNOWBALL_EFFECT, CHAOS_NO_LOITERING, CHAOS_AUTO_RENEWAL, CHAOS_SIDE_EFFECTS,
        CHAOS_WINNING_STREAK, CHAOS_FOUR_LITTLE_BARS, CHAOS_DEAD_MANS_SWITCH, CHAOS_NEEDY_BAR, CHAOS_FALSE_ALARMS,
    };
    int effect;
    int ret;

    effect = gChaosState.slots[META_SLOT].effect;
    for (int i = 0; i < (int)ARRAY_COUNT(kWhich); ++i)
    {
        if (kWhich[i] != effect)
            continue;
        if (what == META_TICK && sRules.show)
            sRules.show--;
        ret = kRules[i](play, what, arg);
        if (what == META_TICK && sRules.age < 0xffff)
            sRules.age++;
        return ret;
    }
    return 0;
}

static int Rules_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SWING_AND_SWAP:
        return Brawl_SwordOnB();
    }
    return 1;
}

static void Rules_Start(PlayState* play, int effect)
{
    u16 frames;

    frames = sRules.frames;
    memset(&sRules, 0, sizeof(sRules));
    sRules.frames = frames;
    switch (effect)
    {
    case CHAOS_SWING_AND_SWAP:
        sRules.count = Pack_PotsBroken();
        break;
    case CHAOS_NEEDY_BAR:
        sRules.wait = 2 * FPS;
        break;
    case CHAOS_SIDE_EFFECTS:
        sRules.ailWait[0] = FPS;
        sRules.ailWait[1] = 3 * FPS;
        break;
    }
}

static void Rules_End(PlayState* play, int effect)
{
    if (effect == CHAOS_SNOWBALL_EFFECT && sRules.state)
    {
        /* It bursts, and what was in it is over with it */
        Wild_Shards(&sRules.ball.pos, 24, 7.f, 0xffffffff, 0xc8e0f0ff);
        PlaySound(NA_SE_EV_ICE_BROKEN);
    }
}

static void Rules_NewScene(void)
{
    /* The places are gone; what counts goes on */
    if (Rules_On(CHAOS_SNOWBALL_EFFECT))
        sRules.state = 0;
    sRules.spot.y = -30000.f;
    sRules.bySet = 0;
    memset(sRules.burns, 0, sizeof(sRules.burns));
    memset(sRules.shells, 0, sizeof(sRules.shells));
    if (Rules_On(CHAOS_CUT_OFF_ONE_HEAD))
        sRules.show = 0;
    sRules.slip = 0;
}

static void Rules_Update(PlayState* play, Player* link)
{
    sRules.frames++;
    if (Rules_On(CHAOS_TRIGGER_HAPPY))
        Loony_Bits(play, sRules.shells, SHELLS, 0.45f);
}

static void Rules_PreDraw(PlayState* play)
{
    if (Rules_On(CHAOS_FOUR_LITTLE_BARS))
        gChaosState.barHidden = 1;
    else if (Rules_On(CHAOS_NIGHT_OWL))
        gChaosState.barColor = Rules_IsNight() ? 0x5060ffff : 0xe0c060ff;
    else if (Rules_On(CHAOS_KICK_HIM_WHEN_DOWN) || Rules_On(CHAOS_NO_LOITERING))
        gChaosState.barColor = Loony_Mix(0xa850ffff, 0xff2020ff, sRules.level);
    else if (Rules_On(CHAOS_WINNING_STREAK))
        gChaosState.barColor = Loony_Mix(0xa850ffff, 0xffc020ff, sRules.level);
    else if (Rules_On(CHAOS_FALSE_ALARMS))
        gChaosState.barColor = Loony_Mix(0xa850ffff, 0xff3020ff, sRules.level);
    else if (Rules_On(CHAOS_SNOWBALL_EFFECT))
        gChaosState.barColor = 0xa0e0ffff;
}

static int Rules_WantsLink(void)
{
    return (Rules_On(CHAOS_SNOWBALL_EFFECT) && sRules.state) || (Rules_On(CHAOS_CUT_OFF_ONE_HEAD) && sRules.show)
        || Rules_On(CHAOS_SIDE_EFFECTS) || Rules_On(CHAOS_DEAD_MANS_SWITCH) || Rules_On(CHAOS_ONE_UPPER) || Rules_On(CHAOS_SWING_AND_SWAP)
        || Rules_On(CHAOS_TRIGGER_HAPPY) || Rules_On(CHAOS_NIGHT_OWL) || Rules_On(CHAOS_KICK_HIM_WHEN_DOWN) || Rules_On(CHAOS_WINNING_STREAK)
        || (Rules_On(CHAOS_AUTO_RENEWAL) && sRules.show);
}

static void Rules_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (!Rules_On(CHAOS_SIDE_EFFECTS) || !sRules.limp)
        return;
    k = Math_SinS(sRules.limp);
    if (k > 0.f)
    {
        Matrix_Translate(0.f, -280.f * k, 0.f, MTXMODE_APPLY);
        Matrix_RotateZS((s16)(k * 0xa00), MTXMODE_APPLY);
    }
}

static void Rules_Limb(PlayState* play, int limb, Gfx** dl, Vec3f* pos, Vec3s* rot)
{
    if (limb != LIMB_L_HAND)
        return;
    if (Rules_On(CHAOS_DEAD_MANS_SWITCH))
    {
        MtxF f;

        /* The thing itself, in his fist */
        Gear_EmptyHand(GET_PLAYER(play), dl);
        K3_LimbFrame(&f, pos, rot);
        K3_Begin(play, 0);
        K3_ModelR(K3M_DETONATOR, &f, 300.f, 0.f, 0.f, 0, 0, 0, 135.f, sRules.state ? 118.f : 135.f, 135.f, sRules.state ? 0x40e060ff : sRules.frames & 4 ? 0xffffffff : 0xff3020ff);
    }
    else if (Rules_On(CHAOS_SIDE_EFFECTS) && sRules.slip)
        Gear_EmptyHand(GET_PLAYER(play), dl);
}

static void Rules_DrawWorld(PlayState* play)
{
    if (Rules_On(CHAOS_SNOWBALL_EFFECT))
        Rules_DrawBall(play);
    else if (Rules_On(CHAOS_CUT_OFF_ONE_HEAD) && sRules.show)
        Rules_DrawHeads(play);
    else if (Rules_On(CHAOS_SIDE_EFFECTS))
        Rules_DrawSlip(play);
    else if (Rules_On(CHAOS_ONE_UPPER))
        Rules_DrawCup(play);
    else if (Rules_On(CHAOS_SWING_AND_SWAP))
        Rules_DrawSwap(play);
    else if (Rules_On(CHAOS_TRIGGER_HAPPY))
        Rules_DrawShells(play);
    else if (Rules_On(CHAOS_NIGHT_OWL))
        Rules_DrawOwl(play);
    else if (Rules_On(CHAOS_KICK_HIM_WHEN_DOWN))
        Rules_DrawBoots(play);
    else if (Rules_On(CHAOS_AUTO_RENEWAL))
        Rules_DrawContract(play);
    else if (Rules_On(CHAOS_WINNING_STREAK))
        Rules_DrawStreak(play);
    else if (Rules_On(CHAOS_DEAD_MANS_SWITCH))
        Rules_DrawLamp(play);
}

static void Rules_DrawHud(PlayState* play, Gfx** dl)
{
    char text[32];

    if (Rules_On(CHAOS_ONE_UPPER) && sRules.count)
    {
        Loony_Count(text, "To beat: ", sRules.count / FPS, " s");
        Loony_Plaque(dl, 116.f, GLYPH_STAR, text, sRules.show & 2 ? 0xffffffff : 0xffc040ff);
    }
    else if (Rules_On(CHAOS_TRIGGER_HAPPY))
        Rules_DrawSpark(play, dl);
    else if (Rules_On(CHAOS_NIGHT_OWL))
        Loony_Plaque(dl, 116.f, Rules_IsNight() ? GLYPH_EYE : GLYPH_SUN, Rules_IsNight() ? "Night: fast" : "Day: slow", Rules_IsNight() ? 0x8090ffff : 0xffc850ff);
    else if (Rules_On(CHAOS_KICK_HIM_WHEN_DOWN) && sRules.level > 0.05f)
    {
        Loony_Count(text, "Speed x", 1 + (int)(sRules.level * 5.f + 0.5f), "");
        Loony_Plaque(dl, 116.f, GLYPH_BOOT, text, Loony_Mix(0xa850ffff, 0xff3030ff, sRules.level));
    }
    else if (Rules_On(CHAOS_SLEEPER_AGENTS))
        Rules_DrawSleepers(dl);
    else if (Rules_On(CHAOS_PERFECT_PAIRS) && sRules.show)
        Rules_DrawPair(dl);
    else if (Rules_On(CHAOS_NO_LOITERING) && sRules.level > 0.02f)
    {
        Loony_Count(text, "Speed x", 1 + (int)(sRules.level * 7.f + 0.5f), "");
        Loony_Plaque(dl, 116.f, GLYPH_BOOT, text, Loony_Mix(0x60ff80ff, 0xff3020ff, sRules.level));
    }
    else if (Rules_On(CHAOS_AUTO_RENEWAL))
        Rules_DrawRenewal(dl);
    else if (Rules_On(CHAOS_SIDE_EFFECTS))
        Rules_DrawAilments(dl);
    else if (Rules_On(CHAOS_WINNING_STREAK))
    {
        Loony_Count(text, "Unhurt: ", sRules.count / FPS, " s");
        Loony_Plaque(dl, 116.f, GLYPH_STAR, text, sRules.show & 2 ? 0xffffffff : Loony_Mix(0xa850ffff, 0xffc020ff, sRules.level));
    }
    else if (Rules_On(CHAOS_FOUR_LITTLE_BARS))
        Rules_DrawFourBars(dl);
    else if (Rules_On(CHAOS_DEAD_MANS_SWITCH))
        Rules_DrawDeadMan(dl);
    else if (Rules_On(CHAOS_NEEDY_BAR))
        Rules_DrawNeedy(dl);
    else if (Rules_On(CHAOS_FALSE_ALARMS))
        Rules_DrawAlarm(dl);
}

const ChaosPart kLoonyMeta = {
    .canPick    = Rules_CanPick,
    .start      = Rules_Start,
    .end        = Rules_End,
    .update     = Rules_Update,
    .newScene   = Rules_NewScene,
    .preDraw    = Rules_PreDraw,
    .drawHud    = Rules_DrawHud,
    .wantsLink  = Rules_WantsLink,
    .linkMatrix = Rules_LinkMatrix,
    .limb       = Rules_Limb,
    .drawWorld  = Rules_DrawWorld,
    .meta       = Rules_Meta,
};
