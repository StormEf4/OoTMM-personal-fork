/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * Speak to the Manager. A meme like those of Custom_Chaos_LoonyMemes/memes.c,
 * in this pack because that one is full.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_folk.h"
#include "../Custom_Chaos_Brawl/loony_local.h"

#define COMPLAINTS      3
#define BUBBLE          (FPS * 5 / 2)
#define MANAGER_HP      7
#define AXE_FRAMES      26
#define AXE_LANDS       10

static struct
{
    u16         frames;
    ZanyWalker  boss;
    u8          bossOn;
    u8          complaints;
    u8          bubble;
    u8          calm;
    u8          running;
    const char* says;
    ZanyWalker  iron;
    u8          ironOn;
    u8          ironHp;
    u8          ironHurt;
    u8          axe;
    u16         ironWait;
    int         pots;
}
sBoss;

static const FolkLook kBoss = { K3M_FOLK_BOSS, 0xf8f0f4ff, 0x3a4c84ff, FOLK_SKIN };

static void Boss_Complain(const char* says)
{
    if (sBoss.calm || !sBoss.bossOn || sBoss.complaints >= COMPLAINTS)
        return;
    sBoss.says = says;
    sBoss.bubble = BUBBLE;
    sBoss.calm = BUBBLE + FPS;
    sBoss.complaints++;
    Pack_Tone(NA_SE_EN_STALTU_LAUGH, 11);
    PlaySound(SFX_CANCEL);
    if (sBoss.complaints == COMPLAINTS)
        sBoss.ironWait = BUBBLE + FPS * 2;
}

static void Boss_Iron(PlayState* play, Player* link)
{
    Vec3f mid;
    f32 d;
    s16 yaw;
    s16 step;

    d = Pack_DistXZ(&sBoss.iron.pos, &link->actor.world.pos);
    yaw = Wild_Yaw(&sBoss.iron.pos, &link->actor.world.pos);
    mid = sBoss.iron.pos;
    mid.y += 46.f;
    if (sBoss.ironHurt)
        sBoss.ironHurt--;
    else if (Zany_Struck(play, link, &mid, 62.f))
    {
        sBoss.ironHurt = 14;
        PlaySound(NA_SE_EN_IRONNACK_ARMOR_HIT);
        Brawl_HitMark(play, HITMARK_METAL, &mid);
        if (--sBoss.ironHp == 0)
        {
            sBoss.ironOn = 0;
            Pack_Burst(&mid, PART_SMOKE, 20, 7.f, 0x8890a0d0);
            Pack_Burst(&mid, PART_CONFETTI, 14, 8.f, 0x687898ff);
            Pack_FloatText(&mid, "I'm on my break!", 0xc0d0ffff, 1);
            PlaySound(SFX_THUD);
            sBoss.says = "I'll write a BAD review!";
            sBoss.bubble = BUBBLE;
            sBoss.calm = 4 * FPS;
            sBoss.complaints = 0;
            return;
        }
    }
    if (sBoss.axe)
    {
        sBoss.iron.speed = 0.f;
        if (--sBoss.axe > AXE_LANDS)
            Math_ScaledStepToS(&sBoss.iron.yaw, yaw, 0x300);
        if (sBoss.axe == AXE_LANDS + 4)
            PlaySound(NA_SE_EN_IRONNACK_SWING_AXE);
        if (sBoss.axe != AXE_LANDS)
            return;
        PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
        Pack_Quake(play, 6, 10);
        mid = Pack_Ahead(&sBoss.iron.pos, sBoss.iron.yaw, 56.f, 0.f);
        Pack_Burst(&mid, PART_SMOKE, 12, 6.f, 0xc0b8a8d0);
        if (d > 92.f || ABS((s16)(yaw - sBoss.iron.yaw)) > 0x2400 || Pack_Rolling(link))
            return;
        Pack_Hurt(play, link, 2 * ONE_HEART, 0);
        ChaosBase_Fling(sBoss.iron.yaw, 16.f, 12);
        Zany_Launch(link, 8.f);
        Pack_Voice(link, VOICE_FALL);
        Pack_Note(play, "YOU'RE BANNED!", 0xff6060ff);
        return;
    }
    step = sBoss.iron.step;
    Zany_Walk(play, &sBoss.iron, &link->actor.world.pos, d < 60.f ? 0.f : 2.8f, 0x500);
    if ((step ^ sBoss.iron.step) & 0x8000)
        Zany_SoundAt(play, &mid, NA_SE_EN_IRONNACK_WALK);
    if (d < 72.f && ABS((s16)(yaw - sBoss.iron.yaw)) < 0x1800 && fabsf(link->actor.world.pos.y - sBoss.iron.pos.y) < 60.f)
        sBoss.axe = AXE_FRAMES;
}

static void Boss_Follow(PlayState* play, Player* link)
{
    Vec3f at;
    f32 d;
    s16 yaw;
    int pots;

    if (!sBoss.bossOn)
    {
        if (!gChaosState.ctrl || !gPackEv.ground || !Zany_SpotSeen(play, 70.f, 130.f, &at))
            return;
        memset(&sBoss.boss, 0, sizeof(sBoss.boss));
        sBoss.boss.pos = at;
        sBoss.bossOn = 1;
        sBoss.calm = 2 * FPS;
        sBoss.says = "Excuse me!";
        sBoss.bubble = FPS * 3 / 2;
        sBoss.pots = Pack_PotsBroken();
        Pack_Burst(&at, PART_SMOKE, 8, 3.f, 0xffffffb0);
        PlaySound(SFX_FOUND);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    if (sBoss.bubble)
        sBoss.bubble--;
    if (sBoss.calm)
        sBoss.calm--;
    d = Pack_DistXZ(&sBoss.boss.pos, &link->actor.world.pos);
    if (d > 520.f)
    {
        sBoss.bossOn = 0;
        return;
    }
    /* Beside him, where we see her too */
    yaw = Wild_Yaw(&play->view.eye, &link->actor.world.pos);
    at = Pack_Ahead(&link->actor.world.pos, (s16)(yaw - 0x3000), 62.f, 0.f);
    d = Pack_DistXZ(&sBoss.boss.pos, &at);
    if (d > 16.f)
        Zany_Walk(play, &sBoss.boss, &at, Wild_Clamp(d * 0.2f, 2.f, 8.f), 0x1000);
    else
        Zany_Walk(play, &sBoss.boss, &link->actor.world.pos, 0.f, 0x1000);
    if (sBoss.ironOn)
    {
        Boss_Iron(play, link);
        if (sBoss.ironOn && !sBoss.bubble && sBoss.frames % (5 * FPS) == 0)
        {
            sBoss.says = Pack_Rand(2) ? "That's him! FIRE HIM!" : "This is going online!";
            sBoss.bubble = BUBBLE;
        }
        return;
    }
    if (sBoss.ironWait)
    {
        if (--sBoss.ironWait == FPS)
        {
            sBoss.says = "GET ME THE MANAGER!";
            sBoss.bubble = BUBBLE;
            Pack_Tone(NA_SE_EN_STALTU_LAUGH, 12);
            Pack_Quake(play, 3, 8);
        }
        if (sBoss.ironWait)
            return;
        if (!Zany_SpotSeen(play, 150.f, 220.f, &at))
        {
            sBoss.ironWait = 5;
            return;
        }
        memset(&sBoss.iron, 0, sizeof(sBoss.iron));
        sBoss.iron.pos = at;
        sBoss.iron.yaw = Wild_Yaw(&at, &link->actor.world.pos);
        sBoss.ironOn = 1;
        sBoss.ironHp = MANAGER_HP;
        sBoss.axe = sBoss.ironHurt = 0;
        Pack_Burst(&at, PART_SMOKE, 24, 8.f, 0xc0b8a8e0);
        PlaySound(NA_SE_EN_IRONNACK_HIT_GND);
        Pack_Quake(play, 6, 12);
        Brawl_Banner("THE MANAGER", 0xc8d4ffff, 40);
        return;
    }
    /* Whatever he does */
    at = sBoss.boss.pos;
    at.y += 26.f;
    pots = Pack_PotsBroken();
    if (link->meleeWeaponState && Pack_Dist(&at, &link->bodyPartsPos[BP_L_HAND]) < 36.f)
        Boss_Complain("He TOUCHED me!");
    else if (pots != sBoss.pots)
        Boss_Complain("That was an ANTIQUE!");
    else if (gPackEv.kills)
        Boss_Complain("That one had MANNERS!");
    else if (gPackEv.swung)
        Boss_Complain("Is that thing LEGAL?!");
    else if (gPackEv.rolled)
        Boss_Complain("Get UP off the floor!");
    else if (gPackEv.jumped)
        Boss_Complain("No JUMPING in here!");
    else if (gPackEv.rupees > 0)
        Boss_Complain("That's MY change!");
    else if (gPackEv.talked)
        Boss_Complain("I was here FIRST!");
    else if (Wild_Input(play)->press.button & (L_CBUTTONS | D_CBUTTONS | R_CBUTTONS))
        Boss_Complain("Put that AWAY!");
    else if (sBoss.running > 3 * FPS)
        Boss_Complain("Don't you walk AWAY!");
    sBoss.pots = pots;
    if (LINK_SPEED(link) < 3.f || sBoss.calm)
        sBoss.running = 0;
    else if (sBoss.running < 0xff)
        sBoss.running++;
}

static void Boss_Draw(PlayState* play)
{
    MtxF f;
    MtxF g;
    s16 s;
    s16 arm;
    s16 lean;

    K3_Begin(play, 0);
    if (sBoss.bossOn && !Pack_Outside(play, &sBoss.boss.pos, 80.f))
    {
        if (sBoss.bubble)
        {
            /* A finger in his face */
            s = sBoss.boss.speed > 0.f ? (s16)(Math_SinS(sBoss.boss.step) * 0x1c00) : 0;
            K3_Frame(&f, &sBoss.boss.pos, 0x500, sBoss.boss.yaw, (s16)(Math_SinS((s16)(sBoss.frames * 0x1100)) * 0x200), GROWN ? 1.25f : 1.f);
            Folk_Pose(&f, &kBoss, s, (s16)(-0x2000 + Math_SinS((s16)(sBoss.frames * 0x1300)) * 0x800), (s16)(-0x5000 + Math_SinS((s16)(sBoss.frames * 0x2200)) * 0xb00));
        }
        else if (sBoss.boss.speed > 0.f)
            Folk_Walk(&f, &sBoss.boss, &kBoss, GROWN ? 1.25f : 1.f);
        else
        {
            /* Waiting, not patiently: arms crossed before the chest, a foot that taps, a shake of the head with all of the body */
            s = (sBoss.frames & 7) < 4 ? -0x700 : 0;
            K3_Frame(&f, &sBoss.boss.pos, -0x280, (s16)(sBoss.boss.yaw + ((sBoss.frames & 63) > 44 ? Math_SinS((s16)(sBoss.frames * 0x1800)) * 0x700 : 0)), (s16)(Math_SinS((s16)(sBoss.frames * 0x400)) * 0x180), GROWN ? 1.25f : 1.f);
            Folk_Pose(&f, &kBoss, s, -0x2a00, (s16)(-0x2a00 + ((sBoss.frames & 127) > 96 ? Math_SinS((s16)(sBoss.frames * 0x1000)) * 0x600 - 0x1800 : 0)));
        }
    }
    if (!sBoss.ironOn || Pack_Outside(play, &sBoss.iron.pos, 130.f))
        return;
    s = sBoss.iron.speed > 0.f ? (s16)(Math_SinS(sBoss.iron.step) * 0x1400) : 0;
    arm = -0x2c00;
    lean = 0;
    if (sBoss.axe > AXE_LANDS + 3)
    {
        arm = (s16)0x8c00;
        lean = -0x600;
    }
    else if (sBoss.axe)
    {
        arm = -0x2000;
        lean = 0xe00;
    }
    Zany_WalkerFrame(&f, &sBoss.iron, 2.f, GROWN ? 1.25f : 1.f);
    if (lean)
        K3_Frame(&f, &sBoss.iron.pos, lean, sBoss.iron.yaw, 0, GROWN ? 1.25f : 1.f);
    arm += (s16)(s / 3);
    K3_Model(K3M_IRON_BODY, &f, 0);
    for (int side = -1; side <= 1; side += 2)
        K3_ModelR(K3M_FOLK_LEG, &f, side * 7.f, 28.f, 0.f, (s16)(side * s), 0, 0, 2.f, 1.65f, 1.8f, 0x586884ff);
    K3_ModelR(K3M_IRON_ARM, &f, -17.f, 60.f, 0.f, arm, 0, -0x500, 1.f, 1.f, 1.f, 0);
    Zany_Sub(&g, &f, 17.f, 60.f, 0.f, sBoss.axe ? -0x3400 : (s16)-s, 0, 0x700, 1.f);
    K3_ModelR(K3M_FOLK_ARM, &g, 0.f, 0.f, 0.f, 0, 0, 0, 2.f, 2.f, 2.f, 0x7888a8ff);
    K3_ModelR(K3M_FOLK_HAND, &g, 0.f, -26.f, 0.f, 0, 0, 0, 2.2f, 2.2f, 2.2f, 0x586884ff);
}

static void Boss_Hud(PlayState* play, Gfx** dl)
{
    static const char* const kCount[] = { "0 of 3", "1 of 3", "2 of 3", "3 of 3" };
    Vec3f at;

    if (!sBoss.bossOn)
        return;
    if (sBoss.bubble)
    {
        at = sBoss.boss.pos;
        at.y += GROWN ? 68.f : 56.f;
        Folk_Say(play, dl, &at, sBoss.says, 0xffffffff, 0x201020ff);
    }
    if (!sBoss.ironOn)
        Loony_Plaque(dl, 116.f, GLYPH_TALK, kCount[sBoss.complaints], sBoss.complaints == COMPLAINTS ? 0xff5040ff : 0xf0b040ff);
}

/*
 * The hooks
 */
static void Boss_Start(PlayState* play, int effect)
{
    if (effect != CHAOS_SPEAK_TO_THE_MANAGER)
        return;
    memset(&sBoss, 0, sizeof(sBoss));
}

static void Boss_End(PlayState* play, int effect)
{
    Vec3f at;

    if (effect != CHAOS_SPEAK_TO_THE_MANAGER)
        return;
    if (sBoss.bossOn)
    {
        at = sBoss.boss.pos;
        at.y += 24.f;
        Pack_Burst(&at, PART_SMOKE, 10, 4.f, 0xffffffb0);
    }
    if (sBoss.ironOn)
    {
        at = sBoss.iron.pos;
        at.y += 40.f;
        Pack_Burst(&at, PART_SMOKE, 16, 6.f, 0xc0b8a8d0);
    }
    sBoss.bossOn = sBoss.ironOn = 0;
}

static void Boss_NewScene(void)
{
    sBoss.bossOn = sBoss.ironOn = 0;
}

static void Boss_Update(PlayState* play, Player* link)
{
    sBoss.frames++;
    if (Pack_Running(CHAOS_SPEAK_TO_THE_MANAGER))
        Boss_Follow(play, link);
}

static void Boss_DrawHud(PlayState* play, Gfx** dl)
{
    if (gChaosState.ctrl && Pack_Running(CHAOS_SPEAK_TO_THE_MANAGER))
        Boss_Hud(play, dl);
}

static void Boss_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_SPEAK_TO_THE_MANAGER))
        Boss_Draw(play);
}

const ChaosPart kLoonyManager = {
    .start      = Boss_Start,
    .end        = Boss_End,
    .update     = Boss_Update,
    .newScene   = Boss_NewScene,
    .drawHud    = Boss_DrawHud,
    .drawWorld  = Boss_DrawWorld,
};
