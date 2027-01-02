/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * dares and punishments. Jump Rope, Manual Breathing, Detention, Tower of
 * Plates and Color Call.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include "../Custom_Chaos_Brawl/zany_folk.h"

/* Jump Rope */
#define ROPE_BITS       16
#define ROPE_HALF       94.f            /* From the middle to a ghost's hand */
#define ROPE_SLOW       34              /* Frames a turn, at first and at the fastest */
#define ROPE_FAST       21
#define ROPE_COUNT      (3 * FPS)       /* Counting in, and untangling it */
/* Manual Breathing */
#define BREATH_IN       (2 * FPS)
#define BREATH_OUT      (FPS * 5 / 2)
#define BREATH_LATE     9               /* Frames he may be late */
#if defined(GAME_OOT)
# define LUNGS_X        108.f
# define LUNGS_Y        208.f
#else
# define LUNGS_X        34.f            /* Beside him: under him is the clock */
# define LUNGS_Y        150.f
#endif
#define FAINTS          (3 * FPS)
#define VOICE_BREATH    0x6809          /* (a tired breath) */
/* Detention */
enum { DESK_NONE, DESK_FALLS, DESK_SITS, DESK_UP };
#define SEAT            17.f
#define DESK_SIZE       (GROWN ? 1.3f : 1.f)
#if defined(GAME_OOT)
# define SIGN_Y         190.f
#else
# define SIGN_Y         94.f            /* (The clock is at the bottom, and he sits right over it) */
#endif
#define DETENTION_MORE  (5 * FPS)
#define DETENTION_MOST  (45 * FPS)
/* Tower of Plates */
#define PLATES          12
#define PLATE_HIGH      3.1f
#define FALLING         5
/* Color Call */
#define PADS            7
#define PAD_SIZE        1.6f
#define PAD_REACH       39.f
#define COLORS          5
enum { CALL_WAIT, CALL_CALLED, CALL_ZAP };
#define CALL_TIME       (3 * FPS)
#define CALL_ZAPS       (FPS * 3 / 2)

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     yaw;
    s16     tilt;
    u8      left;
}
LoonyPlate;

typedef struct
{
    Vec3f   at;
    s16     pitch;
    s16     roll;
    u8      there;
    u8      color;
}
LoonyPad;

static struct
{
    u16         frames;
    /* Jump Rope */
    u8          rope;               /* It is there */
    u8          ropeWait;           /* Frames until it turns */
    u8          ropeTurn;           /* Frames a turn takes */
    u8          jumps;
    Vec3f       ropeMid;
    s16         ropeYaw;            /* Along it */
    s16         ropeAngle;          /* 0: at the bottom, 0x8000 over him */
    /* Manual Breathing */
    u8          held;
    u16         breath;             /* Frames in the pace, in and out */
    f32         lungs;              /* 0 empty to 1 full */
    f32         air;                /* 1: fine, 0: he faints */
    u8          faint;
    WildLimbs   limbs;
    WildSwaps   swaps;
    /* Detention */
    u8          desk;
    u8          calm;               /* Frames in which moving doesn't count yet */
    u16         deskTime;
    Vec3f       seat;
    s16         seatYaw;
    /* Tower of Plates */
    u8          plates;
    u8          steady;             /* Frames until the next one can go */
    f32         leanX;
    f32         leanZ;
    f32         swayX;
    f32         swayZ;
    f32         wasX;
    f32         wasZ;
    f32         wentX;              /* How far he went the frame before */
    f32         wentZ;
    s16         step;
    LoonyPlate  falling[FALLING];
    /* Color Call */
    u8          call;
    u8          color;
    u8          zapped;
    u16         callTime;
    LoonyPad    pad[PADS];
    Vec3f       padMid;
}
sDares;

static int Dares_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Jump Rope
 */
static Vec3f Dares_Ghost(int side, f32 more)
{
    return Pack_Ahead(&sDares.ropeMid, (s16)(sDares.ropeYaw + (side < 0 ? 0x8000 : 0)), ROPE_HALF + more, 0.f);
}

static f32 Dares_RopeHigh(void)
{
    return TALL + 10.f;
}

static void Dares_Rope(PlayState* play, Player* link)
{
    Input* input;
    Vec3f at;
    f32 k;
    s16 was;

    if (!sDares.rope)
    {
        if (!Pack_Standing(link))
            return;
        sDares.rope = 1;
        sDares.ropeWait = ROPE_COUNT;
        sDares.ropeTurn = ROPE_SLOW;
        sDares.ropeAngle = 0x4000;
        sDares.ropeMid = link->actor.world.pos;
        sDares.ropeYaw = (s16)(Pack_CamYaw(play) + 0x4000);
        for (int s = -1; s <= 1; s += 2)
        {
            at = Dares_Ghost(s, 30.f);
            at.y += 40.f;
            Pack_Burst(&at, PART_SMOKE, 10, 5.f, 0xb0a8e0c0);
        }
        PlaySound(SFX_LAUGH);
        return;
    }
    /* They keep him between them, wherever he goes */
    at = link->actor.world.pos;
    sDares.ropeMid.x += (at.x - sDares.ropeMid.x) * 0.24f;
    sDares.ropeMid.z += (at.z - sDares.ropeMid.z) * 0.24f;
    if (gPackEv.ground)
        sDares.ropeMid.y += (at.y - sDares.ropeMid.y) * 0.3f;
    input = Wild_Input(play);
    if (Pack_Free(link))
    {
        if ((input->press.button & A_BUTTON) && gPackEv.ground)
        {
            Zany_Launch(link, 8.4f);
            Pack_Voice(link, NA_SE_VO_LI_AUTO_JUMP);
            PlaySound(SFX_SKIP);
        }
        Pack_Release(input, A_BUTTON);
    }
    if (sDares.ropeWait)
    {
        /* It hangs, then: one, two, three */
        sDares.ropeAngle = (s16)(Math_SinS((s16)(sDares.frames * 0x700)) * 0x600);
        if (sDares.ropeWait % FPS == 0)
            Pack_Tone(SFX_TICK, 4 - 2 * (sDares.ropeWait / FPS));
        if (--sDares.ropeWait == 0)
        {
            Brawl_Banner("JUMP!", 0xffe060ff, 20);
            sDares.ropeAngle = 0x1000;
        }
        return;
    }
    if (gPackEv.airFrames > 2 * FPS)
    {
        /* In the water, or falling: they wait for him */
        sDares.ropeWait = ROPE_COUNT;
        return;
    }
    was = sDares.ropeAngle;
    sDares.ropeAngle += (s16)(0x10000 / sDares.ropeTurn);
    if (was < 0 && was > -0x6000 && (s16)(was + 0x1800) >= 0 && (s16)(was + 0x1800 - 0x10000 / sDares.ropeTurn) < 0)
        PlaySound(SFX_SWING);
    if (!(was < 0 && sDares.ropeAngle >= 0))
        return;
    /* It sweeps the ground under him */
    Zany_SoundAt(play, &sDares.ropeMid, SFX_THUD);
    k = link->actor.world.pos.y - sDares.ropeMid.y;
    if (k > 5.f || !Pack_Free(link))
    {
        if (k <= 5.f)
            return;
        sDares.jumps++;
        Pack_Tone(SFX_DECIDE, sDares.jumps < 12 ? sDares.jumps - 1 : 11);
        if (sDares.ropeTurn > ROPE_FAST)
            sDares.ropeTurn--;
        return;
    }
    sDares.ropeWait = ROPE_COUNT;
    sDares.ropeTurn = sDares.ropeTurn + 6 > ROPE_SLOW ? ROPE_SLOW : sDares.ropeTurn + 6;
    sDares.jumps = 0;
    at.y += 12.f;
    Pack_Hurt(play, link, HALF_HEART, 0);
    Pack_Trip(play, link);
    ChaosBase_Fling((s16)(sDares.ropeYaw + 0x4000), 7.f, 8);
    Pack_Voice(link, VOICE_DAMAGE);
    Pack_Note(play, "WHIPPED!", 0xff7050ff);
    Pack_Burst(&at, PART_STAR, 8, 6.f, 0xffe060ff);
    PlaySound(SFX_STRIKE);
    PlaySound(SFX_LAUGH);
}

static void Dares_DrawRope(PlayState* play)
{
    MtxF f;
    Vec3f p[ROPE_BITS + 1];
    Vec3f at;
    f32 high;
    f32 r;
    f32 t;
    f32 bob;
    s16 yaw;

    high = Dares_RopeHigh();
    K3_Begin(play, 0);
    for (int s = -1; s <= 1; s += 2)
    {
        /* The hands go round with it */
        at = Dares_Ghost(s, 30.f);
        bob = 4.f * Math_SinS((s16)(sDares.frames * 0x500 + s * 0x3000));
        at.y = Pack_FloorAt(play, &at, 60.f);
        if (at.y < sDares.ropeMid.y - 60.f)
            at.y = sDares.ropeMid.y;
        at.y += high - 14.f + bob;
        yaw = (s16)(sDares.ropeYaw + (s < 0 ? 0 : 0x8000));
        K3_Frame(&f, &at, 0x200, yaw, (s16)(Math_SinS(sDares.ropeAngle) * 0x400 * s), 0.92f);
        K3_Model(K3M_WRAITH, &f, 0);
        for (int side = -1; side <= 1; side += 2)
        {
            K3_ModelR(K3M_WRAITH_ARM, &f, side * 13.f, 8.f, 5.f, (s16)(-0x200 + Math_CosS(sDares.ropeAngle) * 0x900), (s16)(side * -0x1500 - s * Math_SinS(sDares.ropeAngle) * 0x700), 0, side, 1.f, 0.9f, 0);
        }
    }
    /* A rope of wooden beads, a loop from hand to hand */
    for (int i = 0; i <= ROPE_BITS; ++i)
    {
        t = i * 2.f / ROPE_BITS - 1.f;
        r = (high - 1.5f) * (1.f - t * t);
        p[i] = Pack_Ahead(&sDares.ropeMid, sDares.ropeYaw, t * ROPE_HALF, high - r * Math_CosS(sDares.ropeAngle));
        p[i] = Pack_Ahead(&p[i], (s16)(sDares.ropeYaw + 0x4000), r * Math_SinS(sDares.ropeAngle) * (sDares.ropeWait ? 0.5f : 1.f), 0.f);
    }
    for (int i = 0; i < ROPE_BITS; ++i)
        K3_Beam(&p[i], &p[i + 1], 3.4f, i & 1 ? 0xf8f0e0ff : i & 2 ? 0xf04878ff : 0x30a0e8ff);
    K3_Begin(play, 1);
    /* Its shadow tells when it comes */
    for (int i = 3; i <= ROPE_BITS - 3; i += 2)
    {
        at = p[i];
        r = at.y - sDares.ropeMid.y;
        at.y = sDares.ropeMid.y + 0.8f;
        K3_Shadow(&at, 22.f, (u8)Wild_Clamp(170.f - r, 40.f, 170.f));
    }
}

/*
 * Manual Breathing
 */
static int Dares_BreatheIn(void)
{
    return sDares.breath < BREATH_IN;
}

static void Dares_Breathe(PlayState* play, Player* link)
{
    Input* input;
    int in;
    int late;

    input = Wild_Input(play);
    sDares.held = (input->cur.button & L_TRIG) != 0;
    Pack_Release(input, L_TRIG);
    if (sDares.faint)
    {
        Zany_Carry(play, link, &link->actor.world.pos);
        if (--sDares.faint)
            return;
        /* And he comes round */
        sDares.air = 1.f;
        sDares.lungs = 0.f;
        sDares.breath = 0;
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    in = Dares_BreatheIn();
    late = in ? sDares.breath : sDares.breath - BREATH_IN;
    if (++sDares.breath >= BREATH_IN + BREATH_OUT)
        sDares.breath = 0;
    if (late == 0)
    {
        Pack_Tone(SFX_TICK, in ? 5 : -2);
        Pack_Voice(link, VOICE_BREATH);
    }
    sDares.lungs = Wild_Clamp(sDares.lungs + (sDares.held ? 1.15f / BREATH_IN : -1.15f / BREATH_OUT), 0.f, 1.f);
    if (late < BREATH_LATE)
        return;
    if (sDares.held == in)
    {
        sDares.air = Wild_Clamp(sDares.air + 0.1f / FPS, 0.f, 1.f);
        return;
    }
    sDares.air -= 0.42f / FPS;
    if (sDares.frames % (2 * FPS) == 0)
        Pack_Voice(link, VOICE_GROAN);
    if (sDares.air > 0.f || !Pack_Standing(link))
    {
        if (sDares.air < 0.f)
            sDares.air = 0.f;
        return;
    }
    sDares.faint = FAINTS;
    Pack_Hurt(play, link, ONE_HEART, 0);
    Pack_Voice(link, VOICE_FALL);
    Pack_Note(play, "Out of breath!", 0x80b0ffff);
    PlaySound(SFX_THUD);
}

static Lights1 sBlueLights = gdSPDefLights1(0x38, 0x50, 0xa8, 0x90, 0xa8, 0xff, 0x28, 0x50, 0x28);

static void Dares_DrawBlue(Actor* link, PlayState* play)
{
    K3_Tint(play, 0x40, 0x68, 0xe0, (s16)(1500.f + 5000.f * sDares.air), &sBlueLights);
    Wild_OwnDraw(&sDares.swaps, link, play);
    K3_TintEnd(play);
}

/* His lungs, as full as they are, in the ring that shows how full they should be */
static void Dares_LungsHud(Gfx** dl)
{
    f32 x;
    f32 y;
    f32 k;
    f32 r;
    f32 s;
    u32 ring;
    u32 flesh;
    int in;
    int right;

    if (sDares.faint)
        return;
    in = Dares_BreatheIn();
    right = sDares.held == in;
    x = LUNGS_X;
    y = LUNGS_Y;
    k = in ? (f32)sDares.breath / BREATH_IN : 1.f - (f32)(sDares.breath - BREATH_IN) / BREATH_OUT;
    Art_Panel(dl, x - 26.f, y - 23.f, x + 112.f, y + 23.f, 0x403468f0, 0x0c0818f4, right ? 0x80f090ff : 0xff6050ff);
    ring = right ? 0x80f090ff : 0xff7060ff;
    r = 9.f + 11.f * k;
    Art_Glow(dl, x, y, r * 1.3f, (ring & 0xffffff00) | 0x40);
    Art_Ring(dl, x, y, r, 1.8f, ring);
    flesh = Loony_Mix(0x5070e0ff, 0xf07888ff, sDares.air);
    s = 0.74f + 0.56f * sDares.lungs;
    /* The windpipe with its rings, and its two branches */
    Art_Oval(dl, x, y - 9.f, 2.2f, 8.5f, Art_Shade(flesh, 0.1f));
    for (int i = 0; i < 5; ++i)
        Art_Fill(dl, x - 2.f, y - 16.f + i * 2.4f, x + 2.f, y - 15.2f + i * 2.4f, Art_Shade(flesh, 0.6f));
    for (int i = -1; i <= 1; i += 2)
        Art_Line(dl, x, y - 4.f, x + i * 5.f * s, y - 1.f, 2.f, Art_Shade(flesh, 0.1f));
    for (int i = -1; i <= 1; i += 2)
    {
        Art_Oval(dl, x + i * 7.2f * s, y + 1.f, 6.2f * s, 11.f * s, Art_Shade(flesh, -0.45f));
        Art_BadgeWide(dl, ART_BALL, x + i * 7.2f * s, y + 0.4f, 5.8f * s, 10.6f * s, Art_Shade(flesh, 0.15f));
        Art_Line(dl, x + i * 5.f * s, y - 1.f, x + i * 8.4f * s, y + 4.f * s, 0.9f, Art_Shade(flesh, 0.55f));
        Art_Line(dl, x + i * 6.4f * s, y + 1.4f * s, x + i * 6.f * s, y + 6.f * s, 0.8f, Art_Shade(flesh, 0.55f));
    }
    Art_Text(dl, x + 28.f, y - 17.f, in ? "Hold " ART_L : "Let go " ART_L, 0xffffffff, 15.f, ART_SHADOW);
    Art_Text(dl, x + 28.f, y - 1.f, in ? "breathe in" : "breathe out", 0xc8c0e0ff, 10.f, ART_SHADOW);
    Art_Bar(dl, x + 28.f, y + 11.f, x + 104.f, y + 16.f, sDares.air, sDares.air < 0.35f ? 0xff5040ff : 0x60b0ffff);
}

/*
 * Detention
 */
static void Dares_Detention(PlayState* play, Player* link)
{
    ChaosSlot* slot;
    Input* input;
    Vec3f at;

    slot = Pack_Slot(CHAOS_DETENTION);
    if (!slot)
        return;
    sDares.deskTime++;
    if (sDares.desk < DESK_SITS)
    {
        /* His ten seconds begin when he sits */
        if (slot->left < slot->total)
            slot->left++;
    }
    switch (sDares.desk)
    {
    case DESK_NONE:
        if (!Pack_Standing(link))
            return;
        sDares.desk = DESK_FALLS;
        sDares.deskTime = 0;
        sDares.seat = link->actor.world.pos;
        sDares.seatYaw = LINK_YAW(link);
        Pack_Voice(link, VOICE_SURPRISE);
        PlaySound(SFX_FOUND);
        return;
    case DESK_FALLS:
        Zany_Carry(play, link, &sDares.seat);
        Brawl_Turn(link, sDares.seatYaw);
        if (sDares.deskTime < 14)
            return;
        sDares.desk = DESK_SITS;
        sDares.deskTime = 0;
        sDares.calm = FPS;
        at = sDares.seat;
        Pack_Burst(&at, PART_SMOKE, 14, 6.f, 0xe0d8c8c0);
        PlaySound(SFX_HAMMER);
        PlaySound(SFX_THUD);
        Pack_Quake(play, 5, 9);
        Brawl_Banner("DETENTION!", 0xffc850ff, 34);
        return;
    case DESK_SITS:
        input = Wild_Input(play);
        if (sDares.calm)
            sDares.calm--;
        else if (Brawl_StickAmount(input) > 20.f || (input->press.button & (A_BUTTON | B_BUTTON | R_TRIG | L_CBUTTONS | D_CBUTTONS | R_CBUTTONS)))
        {
            sDares.desk = DESK_UP;
            sDares.deskTime = 0;
            sDares.calm = 0;
            Pack_Voice(link, VOICE_SURPRISE);
        }
        Zany_Carry(play, link, &sDares.seat);
        Brawl_Turn(link, sDares.seatYaw);
        if (sDares.deskTime % FPS == 0)
            Pack_Tone(SFX_TICK, (sDares.deskTime / FPS) & 1 ? -4 : 0);
        return;
    case DESK_UP:
        Zany_Carry(play, link, &sDares.seat);
        Brawl_Turn(link, sDares.seatYaw);
        if (sDares.deskTime == 13)
        {
            /* On his knuckles */
            at = link->bodyPartsPos[BP_R_HAND];
            PlaySound(NA_SE_IT_HAND_CLAP);
            PlaySound(SFX_STRIKE);
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&at, PART_STAR, 8, 5.f, 0xffe060ff);
            Pack_FloatText(&at, "WHACK!", 0xffd040ff, 1);
            Pack_Note(play, "+5 seconds", 0xff8060ff);
            slot->left = slot->left + DETENTION_MORE > DETENTION_MOST ? DETENTION_MOST : slot->left + DETENTION_MORE;
            if (slot->total < slot->left)
                slot->total = slot->left;
        }
        if (sDares.deskTime < 24)
            return;
        sDares.desk = DESK_SITS;
        sDares.deskTime = 0;
        sDares.calm = FPS;
        return;
    }
}

static void Dares_DeskEnd(void)
{
    Vec3f at;

    if (!sDares.desk)
        return;
    at = sDares.seat;
    at.y += 14.f;
    Pack_Burst(&at, PART_SMOKE, 12, 5.f, 0xe0d8c8c0);
    PlaySound(SFX_BOX);
    sDares.desk = DESK_NONE;
}

/* Seen in her chair or on his feet beside it */
static int Dares_Seated(void)
{
    return sDares.desk == DESK_SITS || (sDares.desk == DESK_UP && sDares.deskTime > 9);
}

static void Dares_DrawDesk(PlayState* play)
{
    static const FolkLook kTeacher = { K3M_FOLK_GRAN, 0x385848ff, 0, FOLK_SKIN };
    MtxF f;
    MtxF g;
    Vec3f at;
    f32 k;
    s16 arm;

    if (!sDares.desk)
        return;
    k = DESK_SIZE;
    K3_Begin(play, 0);
    at = sDares.seat;
    if (sDares.desk == DESK_FALLS)
        at.y += (14 - sDares.deskTime) * 22.f;
    K3_Frame(&f, &at, 0, sDares.seatYaw, 0, k);
    K3_Model(K3M_SCHOOL_DESK, &f, 0);
    if (sDares.desk == DESK_FALLS)
        return;
    /* The teacher, at his right hand, and her ruler */
    at = Pack_Ahead(&sDares.seat, (s16)(sDares.seatYaw - 0x2300), 47.f * k, 0.f);
    at.y = Pack_FloorAt(play, &at, 50.f);
    if (fabsf(at.y - sDares.seat.y) > 40.f)
        at.y = sDares.seat.y;
    K3_Frame(&f, &at, 0, (s16)(sDares.seatYaw + 0x6400), (s16)(Math_SinS((s16)(sDares.frames * 0x300)) * 0x100), k);
    arm = (s16)(-0x1800 + Math_SinS((s16)(sDares.frames * 0x1000)) * 0x500);
    if (sDares.desk == DESK_UP)
        arm = sDares.deskTime < 9 ? (s16)(-0x1800 - sDares.deskTime * 0xa00) : sDares.deskTime < 13 ? (s16)(-0x7000 + (sDares.deskTime - 8) * 0xf00) : -0x3400;
    Folk_Pose(&f, &kTeacher, 0, arm, -0x800);
    Zany_Sub(&g, &f, 7.6f, 30.f, 0.f, arm, 0, 0x600, 1.f);
    K3_ModelR(K3M_RULER, &g, 0.f, -14.f, 1.f, 0x800, 0, 0x4000, 1.2f, 1.2f, 1.f, 0);
}

/*
 * Tower of Plates
 */
static Vec3f Dares_PlateAt(Player* link, int n)
{
    Vec3f at;
    f32 k;

    at.x = (link->bodyPartsPos[BP_L_HAND].x + link->bodyPartsPos[BP_R_HAND].x) * 0.5f;
    at.y = (link->bodyPartsPos[BP_L_HAND].y + link->bodyPartsPos[BP_R_HAND].y) * 0.5f + 2.f;
    at.z = (link->bodyPartsPos[BP_L_HAND].z + link->bodyPartsPos[BP_R_HAND].z) * 0.5f;
    at = Pack_Ahead(&at, link->actor.shape.rot.y, 3.f, 0.f);
    k = (f32)n / PLATES;
    /* Bent more and more toward its top */
    at.x += sDares.leanX * k * (0.4f + k) * 13.f;
    at.z += sDares.leanZ * k * (0.4f + k) * 13.f;
    at.y += n * PLATE_HIGH - k * k * 2.4f * (sDares.leanX * sDares.leanX + sDares.leanZ * sDares.leanZ);
    return at;
}

static void Dares_DropPlate(PlayState* play, Player* link)
{
    LoonyPlate* p;
    s16 yaw;

    p = NULL;
    for (int i = 0; i < FALLING; ++i)
    {
        if (!sDares.falling[i].left)
            p = &sDares.falling[i];
    }
    if (!p || !sDares.plates)
        return;
    yaw = Wild_Way(sDares.leanX, sDares.leanZ);
    p->pos = Dares_PlateAt(link, sDares.plates - 1);
    p->vel.x = Math_SinS(yaw) * 3.6f;
    p->vel.y = 2.6f;
    p->vel.z = Math_CosS(yaw) * 3.6f;
    p->yaw = yaw;
    p->tilt = 0;
    p->left = 3 * FPS;
    sDares.plates--;
    sDares.steady = FPS;
    sDares.leanX *= 0.5f;
    sDares.leanZ *= 0.5f;
    Pack_Voice(link, VOICE_SURPRISE);
    PlaySound(SFX_CANCEL);
}

static void Dares_Plates(PlayState* play, Player* link)
{
    LoonyPlate* p;
    f32 vx;
    f32 vz;
    f32 speed;
    f32 k;
    f32 floor;
    int all;

    if (sDares.steady)
        sDares.steady--;
    all = !sDares.plates;
    for (p = sDares.falling; p < sDares.falling + FALLING; ++p)
    {
        if (!p->left)
            continue;
        all = 0;
        p->left--;
        p->vel.y -= 1.1f;
        p->pos.x += p->vel.x;
        p->pos.y += p->vel.y;
        p->pos.z += p->vel.z;
        p->tilt += 0x900;
        floor = Pack_FloorAt(play, &p->pos, 30.f);
        if (p->left && p->pos.y > floor + 1.f)
            continue;
        p->left = 0;
        p->pos.y += 3.f;
        Wild_Shards(&p->pos, 14, 6.f, 0xf8f8ffff, 0x4070d0ff);
        PlaySound(NA_SE_EV_POT_BROKEN);
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Note(play, "CRASH!", 0xff7050ff);
    }
    if (all)
    {
        Brawl_Banner("YOU'RE FIRED!", 0xff7050ff, 40);
        Pack_End(CHAOS_TOWER_OF_PLATES);
        return;
    }
    vx = link->actor.world.pos.x - sDares.wasX;
    vz = link->actor.world.pos.z - sDares.wasZ;
    sDares.wasX = link->actor.world.pos.x;
    sDares.wasZ = link->actor.world.pos.z;
    speed = sqrtf(vx * vx + vz * vz);
    if (speed > 40.f || !sDares.plates)
        return;
    /* It hangs back when he starts, goes on when he stops, and rocks with his steps */
    k = speed * speed * 0.0011f * Math_SinS(sDares.step);
    sDares.step += 0x7a0;
    sDares.swayX += k * Math_CosS(link->actor.shape.rot.y) - (vx - sDares.wentX) * 0.042f;
    sDares.swayZ -= k * Math_SinS(link->actor.shape.rot.y) + (vz - sDares.wentZ) * 0.042f;
    sDares.wentX = vx;
    sDares.wentZ = vz;
    if (gPackEv.hit || gPackEv.rolled || gPackEv.swung || (gPackEv.landed && gPackEv.airFrames > 4))
    {
        k = 0.34f;
        sDares.swayX += k * Math_SinS(link->actor.shape.rot.y);
        sDares.swayZ += k * Math_CosS(link->actor.shape.rot.y);
    }
    sDares.swayX = sDares.swayX * 0.92f - sDares.leanX * 0.036f;
    sDares.swayZ = sDares.swayZ * 0.92f - sDares.leanZ * 0.036f;
    sDares.leanX += sDares.swayX;
    sDares.leanZ += sDares.swayZ;
    k = sqrtf(sDares.leanX * sDares.leanX + sDares.leanZ * sDares.leanZ);
    if (k > 0.6f && sDares.frames % 6 == 0)
        PlaySound(NA_SE_PL_WALK_GLASS);
    if (k <= 1.f)
        return;
    if (!sDares.steady)
        Dares_DropPlate(play, link);
    k = 1.f / k;
    if (k > 1.f)
        return;
    sDares.leanX *= k;
    sDares.leanZ *= k;
}

static void Dares_DrawPlates(PlayState* play, Player* link)
{
    const LoonyPlate* p;
    MtxF f;
    Vec3f at;
    Vec3f next;
    s16 yaw;
    f32 k;

    K3_Begin(play, 0);
    yaw = Wild_Way(sDares.leanX, sDares.leanZ);
    k = sqrtf(sDares.leanX * sDares.leanX + sDares.leanZ * sDares.leanZ);
    if (Wild_Visible(link))
    {
        for (int i = 0; i < sDares.plates; ++i)
        {
            at = Dares_PlateAt(link, i);
            K3_Frame(&f, &at, (s16)(k * i * 0x1c0), yaw, 0, GROWN ? 1.2f : 1.f);
            K3_Model(K3M_DISH, &f, 0);
        }
    }
    for (p = sDares.falling; p < sDares.falling + FALLING; ++p)
    {
        if (!p->left)
            continue;
        next = p->pos;
        K3_Frame(&f, &next, p->tilt, p->yaw, 0, GROWN ? 1.2f : 1.f);
        K3_Model(K3M_DISH, &f, 0);
    }
}

/*
 * Color Call
 */
static const char* const kColorNames[COLORS] = { "RED!", "BLUE!", "GREEN!", "YELLOW!", "PURPLE!" };
static const u32 kColors[COLORS] = { 0xf03038ff, 0x3070ffff, 0x30c850ff, 0xffd020ff, 0xa040e0ff };

static const LoonyPad* Dares_PadUnder(Player* link)
{
    const LoonyPad* p;

    for (p = sDares.pad; p < sDares.pad + PADS; ++p)
    {
        if (p->there && Pack_DistXZ(&p->at, &link->actor.world.pos) < PAD_REACH && fabsf(p->at.y - link->actor.world.pos.y) < 50.f)
            return p;
    }
    return NULL;
}

/* Laid out around him, each in its own direction */
static void Dares_LayPads(PlayState* play, Player* link)
{
    LoonyPad* p;
    s16 yaw;
    int first;

    sDares.padMid = link->actor.world.pos;
    first = Pack_Rand(0x10000);
    for (int i = 0; i < PADS; ++i)
    {
        p = &sDares.pad[i];
        p->there = 0;
        for (int t = 0; t < 6 && !p->there; ++t)
        {
            yaw = (s16)(first + i * (0x10000 / PADS) + Pack_Rand(0x1000));
            p->at = Pack_Ahead(&sDares.padMid, yaw, Pack_RandF(i & 1 ? 150.f : 88.f, i & 1 ? 210.f : 130.f) - t * 8.f, 0.f);
            if (Pack_Blocked(play, &sDares.padMid, &p->at) || !Zany_Lie(play, &p->at, &p->pitch, &p->roll) || fabsf(p->at.y - sDares.padMid.y) > 60.f)
                continue;
            p->there = 1;
            for (int j = 0; j < i; ++j)
            {
                if (sDares.pad[j].there && Pack_DistXZ(&sDares.pad[j].at, &p->at) < 80.f)
                    p->there = 0;
            }
        }
        if (p->there)
            Pack_Burst(&p->at, PART_SMOKE, 5, 3.f, 0xffffffa0);
    }
}

static void Dares_Call(PlayState* play, Player* link)
{
    const LoonyPad* under;
    LoonyPad* called;
    int first;
    int count;

    sDares.callTime++;
    under = Dares_PadUnder(link);
    switch (sDares.call)
    {
    case CALL_WAIT:
        if (sDares.callTime < FPS || !Pack_Free(link))
            return;
        if (Pack_DistXZ(&sDares.padMid, &link->actor.world.pos) > 130.f || !sDares.pad[0].there)
        {
            Dares_LayPads(play, link);
            under = Dares_PadUnder(link);
        }
        /* New colors, and one to go to: not the one he stands on */
        called = NULL;
        first = Pack_Rand(COLORS);
        count = 0;
        for (int i = 0; i < PADS; ++i)
        {
            sDares.pad[i].color = (u8)((i * 2 + first) % COLORS);
            if (sDares.pad[i].there && &sDares.pad[i] != under && Pack_Rand(++count) == 0)
                called = &sDares.pad[i];
        }
        if (!called)
        {
            sDares.callTime = 0;
            sDares.padMid.x += 1000.f;
            return;
        }
        sDares.color = called->color;
        if (under && under->color == sDares.color)
            sDares.pad[under - sDares.pad].color = (u8)((under->color + 1) % COLORS);
        sDares.call = CALL_CALLED;
        sDares.callTime = 0;
        sDares.zapped = 0;
        Brawl_Banner(kColorNames[sDares.color], kColors[sDares.color], 2 * FPS);
        PlaySound(SFX_FOUND);
        return;
    case CALL_CALLED:
        if (sDares.callTime % FPS == 0)
            Pack_Tone(SFX_TICK, sDares.callTime / FPS * 3);
        if (sDares.callTime < CALL_TIME)
            return;
        sDares.call = CALL_ZAP;
        sDares.callTime = 0;
        PlaySound(NA_SE_EV_ELECTRIC_EXPLOSION);
        return;
    case CALL_ZAP:
        if (sDares.callTime % 5 == 0)
            PlaySound(NA_SE_EN_BIRI_SPARK);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_DistXZ(&a->world.pos, &sDares.padMid) < 420.f && Pack_LiveEnemy(a))
                Wild_Stun(a, 5);
        }
        if (!sDares.zapped && gPackEv.ground && Pack_Free(link) && (!under || under->color != sDares.color))
        {
            sDares.zapped = 1;
            Pack_Hurt(play, link, ONE_HEART, 1);
            Pack_Voice(link, VOICE_FALL);
            Pack_Note(play, "ZAP!", 0xffff60ff);
        }
        if (sDares.callTime < CALL_ZAPS)
            return;
        if (!sDares.zapped)
        {
            Pack_Confetti(&link->bodyPartsPos[BP_HEAD], 14, 6.f);
            PlaySound(SFX_DECIDE);
        }
        sDares.call = CALL_WAIT;
        sDares.callTime = 0;
        return;
    }
}

static void Dares_DrawCall(PlayState* play)
{
    const LoonyPad* p;
    MtxF f;
    Vec3f a;
    Vec3f b;
    int right;
    int zaps;
    u32 rgba;

    zaps = sDares.call == CALL_ZAP;
    K3_Begin(play, 0);
    for (int i = 0; i < PADS; ++i)
    {
        p = &sDares.pad[i];
        if (!p->there || Pack_Outside(play, &p->at, 70.f))
            continue;
        rgba = kColors[p->color];
        right = sDares.call != CALL_WAIT && p->color == sDares.color;
        if (sDares.call == CALL_WAIT)
            rgba = Art_Shade(rgba, -0.55f);
        else if (zaps && !right)
            rgba = Art_Shade(rgba, sDares.frames & 2 ? 0.7f : -0.4f);
        K3_Frame(&f, &p->at, p->pitch, 0, p->roll, PAD_SIZE);
        K3_ModelR(K3M_BOARD_SPACE, &f, 0.f, right ? 1.2f : 0.f, 0.f, 0, (s16)(right ? sDares.frames * 0x300 : i * 0x1a00), 0, 1.f, 1.f, 1.f, rgba);
    }
    if (!zaps)
        return;
    /* It crackles all over the ground */
    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = 0; i < 9; ++i)
    {
        u32 h = Wild_Hash(i, sDares.frames / 2, 843);

        a = Pack_Ahead(&sDares.padMid, (s16)(h & 0xffff), 40.f + (h >> 16) % 200, 0.f);
        b = Pack_Ahead(&a, (s16)(h >> 9), 90.f, 0.f);
        a.y = Pack_FloorAt(play, &a, 60.f) + 3.f;
        b.y = Pack_FloorAt(play, &b, 60.f) + 3.f + (h >> 27);
        if (fabsf(a.y - sDares.padMid.y) > 90.f || fabsf(b.y - a.y) > 60.f)
            continue;
        K3_Bolt(&a, &b, 5.f, i & 1 ? 0xffff90ff : 0x90e0ffff, h);
    }
    K3_Glow(0);
}

/*
 * The hooks
 */
static int Dares_CanPick(PlayState* play, int effect)
{
    Vec3f at;

    if (effect == CHAOS_COLOR_CALL)
        return Zany_SpotSeen(play, 80.f, 140.f, &at);
    /* Two that keep him in his place, or in the air */
    if (effect == CHAOS_DETENTION)
        return !Dares_On(CHAOS_JUMP_ROPE) && !Dares_On(CHAOS_COLOR_CALL);
    return 1;
}

static void Dares_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_JUMP_ROPE:
        sDares.rope = 0;
        sDares.jumps = 0;
        break;
    case CHAOS_MANUAL_BREATHING:
        sDares.breath = 0;
        sDares.lungs = 0.f;
        sDares.air = 1.f;
        sDares.faint = 0;
        break;
    case CHAOS_DETENTION:
        sDares.desk = DESK_NONE;
        break;
    case CHAOS_TOWER_OF_PLATES:
        sDares.plates = PLATES;
        sDares.steady = 2 * FPS;
        sDares.leanX = sDares.leanZ = sDares.swayX = sDares.swayZ = 0.f;
        sDares.wasX = link->actor.world.pos.x;
        sDares.wasZ = link->actor.world.pos.z;
        sDares.wentX = sDares.wentZ = 0.f;
        memset(sDares.falling, 0, sizeof(sDares.falling));
        break;
    case CHAOS_COLOR_CALL:
        sDares.call = CALL_WAIT;
        sDares.callTime = 0;
        memset(sDares.pad, 0, sizeof(sDares.pad));
        break;
    }
}

static void Dares_End(PlayState* play, int effect)
{
    Vec3f at;

    if (effect == CHAOS_DETENTION)
        Dares_DeskEnd();
    if (effect == CHAOS_JUMP_ROPE && sDares.rope)
    {
        for (int s = -1; s <= 1; s += 2)
        {
            at = Dares_Ghost(s, 30.f);
            at.y += 50.f;
            Pack_Burst(&at, PART_SMOKE, 10, 5.f, 0xb0a8e0c0);
        }
        sDares.rope = 0;
    }
    if (effect == CHAOS_COLOR_CALL)
    {
        for (int i = 0; i < PADS; ++i)
        {
            if (sDares.pad[i].there)
                Pack_Burst(&sDares.pad[i].at, PART_CONFETTI, 5, 4.f, kColors[sDares.pad[i].color]);
        }
    }
}

static void Dares_NewScene(void)
{
    /* The plates that are left and the air in his lungs come along */
    sDares.rope = 0;
    sDares.desk = DESK_NONE;
    sDares.faint = 0;
    sDares.swaps.count = 0;
    sDares.steady = 2 * FPS;
    sDares.call = CALL_WAIT;
    sDares.callTime = 0;
    memset(sDares.pad, 0, sizeof(sDares.pad));
    memset(sDares.falling, 0, sizeof(sDares.falling));
}

static void Dares_Update(PlayState* play, Player* link)
{
    sDares.frames++;
    if (!gChaosState.ctrl)
        return;
    if (Dares_On(CHAOS_MANUAL_BREATHING))
        Dares_Breathe(play, link);
    if (Dares_On(CHAOS_JUMP_ROPE))
        Dares_Rope(play, link);
    if (Dares_On(CHAOS_TOWER_OF_PLATES))
        Dares_Plates(play, link);
    if (Dares_On(CHAOS_COLOR_CALL))
    {
        Dares_Call(play, link);
        if (sDares.call == CALL_ZAP)
            Pack_SignAt(&sDares.padMid, SIGN_POOL, 260.f, 0, 0x18307080, sDares.frames & 2 ? 0xffffa0ff : 0x90d8ffff);
    }
    if (Dares_On(CHAOS_DETENTION))
        Dares_Detention(play, link);
}

static void Dares_PreDraw(PlayState* play)
{
    if (Dares_On(CHAOS_MANUAL_BREATHING) && sDares.air < 0.85f)
        Wild_Swap(&sDares.swaps, &GET_PLAYER(play)->actor, Dares_DrawBlue);
}

static void Dares_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sDares.swaps);
}

static int Dares_Fainted(void)
{
    return Dares_On(CHAOS_MANUAL_BREATHING) && sDares.faint;
}

static void Dares_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    Wild_LimbsBegin(&sDares.limbs);
    if (Dares_Fainted())
    {
        /* Over backwards, and up again */
        k = Wild_Clamp((FAINTS - sDares.faint) / 7.f, 0.f, 1.f);
        if (sDares.faint < 6)
            k = sDares.faint / 6.f;
        Loony_Lay(620.f * k, 2200.f * k, (s16)(-0x4000 * k));
    }
    else if (sDares.desk && Dares_Seated())
        Matrix_Translate(0.f, SEAT * 100.f * DESK_SIZE + 350.f - HIPS, 0.f, MTXMODE_APPLY);
}

static void Dares_SeatedLimb(int limb, Vec3s* rot)
{
    int side;

    side = Loony_Side(limb);
    Wild_SitLimb(limb, rot, 0x4400);
    if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
        Loony_Rot(rot, 0, (s16)(side * 0x500), 0x6800);
    else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
        Loony_Rot(rot, 0, (s16)(side * 0xc00), -0x1800);
    else if (limb == LIMB_HEAD)
        /* Bored; then he sees it come */
        rot->z += sDares.desk == DESK_UP ? -0x600 : (s16)(0x700 + Math_SinS((s16)(sDares.frames * 0x180)) * 0x500);
}

static void Dares_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    int side;
    f32 k;
    s16 z;

    if (!Loony_OwnBody(play))
        return;
    side = Loony_Side(limb);
    if (sDares.desk && Dares_Seated())
    {
        if (limb == LIMB_ROOT)
            pos->y = HIPS;
        Dares_SeatedLimb(limb, rot);
    }
    else if (Dares_On(CHAOS_TOWER_OF_PLATES) && sDares.plates && !GET_PLAYER(play)->meleeWeaponState)
    {
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, (s16)(side * 0x200), 0x6800);
        else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, (s16)(side * 0x600), -0x3000);
        else if (limb == LIMB_UPPER)
        {
            /* He leans against it */
            z = LINK_YAW(GET_PLAYER(play));
            rot->y += (s16)((sDares.leanX * Math_SinS(z) + sDares.leanZ * Math_CosS(z)) * 0xb00);
        }
    }
    if (!Dares_On(CHAOS_MANUAL_BREATHING))
        return;
    if (limb == LIMB_ROOT && Dares_Fainted())
        pos->y = HIPS;
    /* His chest, as full as his lungs */
    Wild_LimbEnter(&sDares.limbs, limb);
    if (limb == LIMB_UPPER)
    {
        k = 0.92f + 0.42f * sDares.lungs;
        Wild_LimbScale(&sDares.limbs, limb, pos, rot, 1.f + 0.06f * sDares.lungs, k, k);
    }
}

static void Dares_DrawHud(PlayState* play, Gfx** dl)
{
    char text[24];
    ChaosSlot* slot;

    if (!gChaosState.ctrl)
        return;
    if (Dares_On(CHAOS_MANUAL_BREATHING))
        Dares_LungsHud(dl);
    else if (Dares_On(CHAOS_COLOR_CALL) && sDares.call == CALL_CALLED)
    {
        Brawl_Copy(text, "Stand on ");
        Brawl_Cat(text, kColorNames[sDares.color]);
        Loony_Prompt(dl, LOW(200.f), text, 1.f - (f32)sDares.callTime / CALL_TIME, kColors[sDares.color]);
    }
    if (Dares_On(CHAOS_DETENTION) && sDares.desk >= DESK_SITS)
    {
        slot = Pack_Slot(CHAOS_DETENTION);
        Loony_Count(text, "Sit still: ", slot ? (slot->left + FPS - 1) / FPS : 0, " s");
        Loony_Prompt(dl, SIGN_Y, text, -1.f, 0xffc850ff);
    }
    if (Dares_On(CHAOS_TOWER_OF_PLATES) && sDares.plates)
    {
        Loony_Count(text, "", sDares.plates, " plates");
        Loony_Plaque(dl, 118.f, GLYPH_HEART, text, 0xff6078ff);
    }
    if (Dares_On(CHAOS_JUMP_ROPE) && sDares.jumps)
    {
        Loony_Count(text, "", sDares.jumps, " in a row");
        Loony_Plaque(dl, 136.f, GLYPH_STAR, text, 0xffc040ff);
    }
}

static void Dares_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Dares_On(CHAOS_COLOR_CALL))
        Dares_DrawCall(play);
    if (Dares_On(CHAOS_DETENTION))
        Dares_DrawDesk(play);
    if (Dares_On(CHAOS_TOWER_OF_PLATES))
        Dares_DrawPlates(play, link);
    if (Dares_On(CHAOS_JUMP_ROPE) && sDares.rope)
        Dares_DrawRope(play);
}

const ChaosPart kLoonyDares = {
    .canPick    = Dares_CanPick,
    .start      = Dares_Start,
    .end        = Dares_End,
    .update     = Dares_Update,
    .newScene   = Dares_NewScene,
    .preDraw    = Dares_PreDraw,
    .postDraw   = Dares_PostDraw,
    .linkMatrix = Dares_LinkMatrix,
    .limb       = Dares_Limb,
    .drawHud    = Dares_DrawHud,
    .drawWorld  = Dares_DrawWorld,
};
