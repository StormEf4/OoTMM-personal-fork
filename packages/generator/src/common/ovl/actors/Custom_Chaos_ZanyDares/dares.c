/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * dares and punishments. Library Rules, Soul Chain, Cursed Idol, Pay per
 * Step, Hold Your Fire and Hot Shower.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_folk.h"
#include "../Custom_Chaos/chaos_gear.h"

#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif

#define NOISE           (3 * ONE_HEART) /* Library Rules: what one costs */
#define SHUSH           44              /* Frames she is there */
#define CHAIN_PARTS     12
#define IDOL_BITES      (4 * FPS)
#define IDOL_REACH      46.f            /* From the pedestal */
#define STEP            36.f
#define FIRE_SWINGS     2
#define FIRE_FUSE       8               /* Frames from the last swing until it goes */
#define FIRE_FLIES      26
#define FIRE_NEXT       (5 * FPS)
#define SHOWER_R        26.f
#define SHOWER_NICE     (3 * FPS)
#define SHOWER_WARNS    30
#define SHOWER_BLAST    28
#define ALL_C           (L_CBUTTONS | D_CBUTTONS | R_CBUTTONS)
#define HEAD_UP         84.f            /* The shower's head, above its tray */

enum { SHOWER_AWAY, SHOWER_WARM, SHOWER_TURNS, SHOWER_BLASTS };

static struct
{
    u16         frames;
    /* Library Rules */
    u8          signOn;
    Vec3f       sign;
    s16         signYaw;
    u8          shush;
    u16         pots;
    /* Soul Chain */
    Actor*      soul;
    u8          soulHealth;
    u8          soulWait;       /* Until the next one is found */
    u8          soulOurs;       /* Frames in which his hurts are the chain's */
    u8          soulFlash;
    /* Cursed Idol */
    u8          idol;           /* 0: none, 1: in his hands, 2: on its pedestal */
    u8          idolGlow;
    u16         idolTime;
    u8          goalOn;
    Vec3f       goal;
    /* Pay per Step */
    f32         walked;
    u16         steps;
    MtxF        shin;
    u8          shinSet;
    /* Hold Your Fire */
    u8          fuse;           /* Swings it has had */
    u8          fuseIn;         /* Frames until it goes */
    u8          flies;
    u16         fuseWait;       /* Until there is another */
    f32         blade;          /* How far his sword reaches from his hand, in his own units */
    Vec3f       rocket;
    MtxF        hand;
    u8          handSet;
    /* Hot Shower */
    u8          shower;
    u8          hot;
    u8          soaked;         /* This blast got him */
    u16         showerTime;
    Vec3f       showerAt;
    s16         showerYaw;
}
sDares;

static int Dares_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Library Rules
 */
static void Dares_Library(PlayState* play, Player* link)
{
    int noise;
    int pots;

    if (!sDares.signOn && gChaosState.ctrl && Zany_SpotSeen(play, 60.f, 130.f, &sDares.sign))
    {
        sDares.signOn = 1;
        sDares.signYaw = Wild_Yaw(&sDares.sign, &link->actor.world.pos);
        Pack_Burst(&sDares.sign, PART_SMOKE, 10, 3.f, 0xe0e0e0c0);
        PlaySound(NA_SE_EV_WOODPLATE_BOUND);
    }
    if (sDares.shush)
        sDares.shush--;
    pots = Pack_PotsBroken();
    noise = gPackEv.rolled || gPackEv.jumped || gPackEv.swung || gPackEv.hammer || pots != sDares.pots;
    sDares.pots = pots;
    if (!noise || sDares.shush > SHUSH - 12)
        return;
    sDares.shush = SHUSH;
    Pack_Hurt(play, link, NOISE, 0);
    Pack_Note(play, "-3 HEARTS", 0xff6070ff);
    PlaySound(NA_SE_EN_FREEZAD_BREATH);
}

static const FolkLook kLibrarian = { K3M_FOLK_GRAN, 0x4c4468ff, 0, FOLK_SKIN };

static void Dares_DrawLibrary(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 k;

    K3_Begin(play, 0);
    if (sDares.signOn)
    {
        K3_Frame(&f, &sDares.sign, 0, sDares.signYaw, 0x100, 1.4f);
        K3_Model(K3M_SILENCE_SIGN, &f, 0);
        /* She keeps an eye on him */
        pos = Wild_Ahead(&sDares.sign, sDares.signYaw + 0x4000, 36.f, 0.f);
        pos.y = Brawl_FloorAt(play, &pos, 40.f);
        if (fabsf(pos.y - sDares.sign.y) < 30.f)
        {
            K3_Frame(&f, &pos, sDares.shush ? 0x500 : 0, Wild_Yaw(&pos, &link->actor.world.pos), 0, 1.f);
            Folk_Pose(&f, &kLibrarian, 0, sDares.shush ? -0x5800 : -0x600, -0x600);
        }
    }
    if (!sDares.shush)
        return;
    /* In his face, a finger at her lips */
    k = Wild_Clamp(sDares.shush > SHUSH / 2 ? (SHUSH - sDares.shush) / 6.f : sDares.shush / 8.f, 0.f, 1.f);
    k = k * (2.f - k);
    Wild_Glass(play, &f, 356.f - 104.f * k, 352.f, 30.f, 0x180, 4.2f);
    K3_ModelR(K3M_FOLK_GRAN, &f, 0.f, 0.f, 0.f, 0x200, -0x900, 0, 1.f, 1.f, 1.f, kLibrarian.shirt);
    K3_ModelR(K3M_POINT_HAND, &f, 0.6f, 40.6f, 10.f, (s16)0x8000, 0x4000, 0x300, 0.42f, 0.42f, 0.42f, 0);
}

static void Dares_LibraryHud(Gfx** dl)
{
    if (!sDares.shush || sDares.shush > SHUSH - 6)
        return;
    Art_Bubble(dl, 196.f, LOW(150.f) + (sDares.shush & 1), "SHHH!", 0xfffff0ff, 0x301010ff);
}

/*
 * Soul Chain
 */
static void Dares_Soul(PlayState* play, Player* link)
{
    Actor* a;
    s16 lost;
    int health;

    if (sDares.soulOurs)
        sDares.soulOurs--;
    if (sDares.soulFlash)
        sDares.soulFlash--;
    a = sDares.soul;
    if (!a)
    {
        if (sDares.soulWait)
        {
            sDares.soulWait--;
            return;
        }
        a = Brawl_NearestEnemy(play, &link->actor.world.pos, 1200.f);
        if (!a)
            return;
        sDares.soul = a;
        sDares.soulHealth = a->colChkInfo.health;
        sDares.soulFlash = FPS;
        PlaySound(NA_SE_EV_TRE_BOX_FLASH);
        return;
    }
    lost = 0;
    if (!Brawl_EnemyOk(play, a))
    {
        /* Gone: what it had left was his too. Unless it only stayed behind */
        for (int i = 0; i < gPackEv.kills; ++i)
        {
            if (gPackEv.killed[i] == a)
                lost = sDares.soulHealth ? sDares.soulHealth : 1;
        }
        sDares.soul = NULL;
        sDares.soulWait = FPS;
    }
    else
    {
        health = a->colChkInfo.health;
        if (health < sDares.soulHealth)
            lost = sDares.soulHealth - health;
        else if (gPackEv.hurt && !sDares.soulOurs && health > 1)
        {
            /* It feels his, too */
            a->colChkInfo.health = --health;
            Actor_SetColorFilter(a, COLOR_RED, 200, 0, 10);
            sDares.soulFlash = 10;
        }
        sDares.soulHealth = health;
    }
    if (!lost)
        return;
    Pack_Hurt(play, link, (s16)Wild_Clamp(lost * HALF_HEART, HALF_HEART, 3 * ONE_HEART), 0);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 6, 5.f, 0xff4070ff);
    PlaySound(NA_SE_EN_PO_DAMAGE);
    sDares.soulOurs = 6;
    sDares.soulFlash = 10;
}

static void Dares_DrawSoul(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f from;
    Vec3f to;
    Vec3f b;
    Vec3f line[CHAIN_PARTS + 1];
    f32 t;
    f32 k;
    f32 sag;
    u32 rgb;

    if (!sDares.soul || !Brawl_EnemyOk(play, sDares.soul))
        return;
    from = link->bodyPartsPos[BP_WAIST];
    from.y += 9.f;
    to = sDares.soul->world.pos;
    to.y += Wild_Middle(sDares.soul);
    sag = Wild_Clamp(Wild_Dist(&from, &to) * 0.12f, 4.f, 40.f);
    k = 1.f + 0.16f * Math_SinS((s16)(sDares.frames * 0x1800)) + sDares.soulFlash * 0.03f;
    rgb = sDares.soulFlash ? 0xff306000 : 0xff80c000;
    K3_Begin(play, 1);
    line[0] = from;
    for (int i = 1; i <= CHAIN_PARTS; ++i)
    {
        t = (f32)i / CHAIN_PARTS;
        b.x = from.x + (to.x - from.x) * t;
        b.y = from.y + (to.y - from.y) * t - sag * 4.f * t * (1.f - t) + Math_SinS((s16)(sDares.frames * 0x900 + i * 0x2800)) * 2.f;
        b.z = from.z + (to.z - from.z) * t;
        line[i] = b;
        /* Two heartbeats on their way, one each way */
        if (i == (sDares.frames >> 1) % CHAIN_PARTS + 1 || CHAIN_PARTS + 1 - i == (sDares.frames >> 1) % CHAIN_PARTS + 1)
            K3_Halo(&b, 34.f, rgb | 0xd0);
    }
    K3_Ribbon(line, CHAIN_PARTS + 1, 11.f * k, 11.f * k, rgb | 0xe0);
    K3_Glow(0);
    K3_Halo(&to, 60.f * k, rgb | 0x70);
    K3_Begin(play, 0);
    to.y += Wild_Middle(sDares.soul) + 22.f;
    K3_Frame(&f, &to, 0, (s16)(sDares.frames * 0x300), 0, 1.7f * k);
    K3_Model(K3M_SOUL_HEART, &f, 0xff3868ff);
    from = link->bodyPartsPos[BP_HEAD];
    from.y += 30.f;
    K3_Frame(&f, &from, 0, (s16)(sDares.frames * 0x300), 0, 1.1f * k);
    K3_Model(K3M_SOUL_HEART, &f, 0xff3868ff);
}

/*
 * Cursed Idol
 */
static void Dares_IdolGoal(PlayState* play, Player* link)
{
    static const f32 kFar[][2] = { { 520.f, 820.f }, { 340.f, 560.f }, { 180.f, 340.f }, { 110.f, 200.f } };

    for (int i = 0; i < 4; ++i)
    {
        if (!Wild_Spot(play, &link->actor.world.pos, kFar[i][0], kFar[i][1], &sDares.goal))
            continue;
        sDares.goalOn = 1;
        Pack_Burst(&sDares.goal, PART_SMOKE, 12, 5.f, 0xd0c8b0c0);
        return;
    }
}

static void Dares_Idol(PlayState* play, Player* link)
{
    Input* input;

    if (!gChaosState.ctrl)
        return;
    if (sDares.idolGlow)
        sDares.idolGlow--;
    if (!sDares.idol)
    {
        if (!Pack_Free(link))
            return;
        sDares.idol = 1;
        sDares.idolTime = 0;
        sDares.idolGlow = 16;
        PlaySound(NA_SE_EV_TRE_BOX_FLASH);
        PlaySound(NA_SE_EN_STALTU_LAUGH);
        Pack_Voice(link, VOICE_SURPRISE);
    }
    sDares.idolTime++;
    if (sDares.idol == 2)
    {
        if (sDares.idolTime > 2 * FPS + FPS / 2)
            Pack_End(CHAOS_CURSED_IDOL);
        return;
    }
    if (!sDares.goalOn)
        Dares_IdolGoal(play, link);
    /* His hands are full */
    input = Wild_Input(play);
    Brawl_Release(input, B_BUTTON | ALL_C);
    Pack_SignButtons(B_BUTTON | ALL_C);
    if (sDares.idolTime % IDOL_BITES == 0)
    {
        Pack_Hurt(play, link, ONE_HEART, 0);
        sDares.idolGlow = 16;
        PlaySound(NA_SE_EN_STALTU_LAUGH);
    }
    if (!sDares.goalOn || Wild_DistXZ(&sDares.goal, &link->actor.world.pos) > IDOL_REACH || fabsf(sDares.goal.y - link->actor.world.pos.y) > 60.f)
        return;
    sDares.idol = 2;
    sDares.idolTime = 0;
    Pack_Confetti(&sDares.goal, 26, 6.f);
    PlaySound(NA_SE_EV_STONE_STATUE_OPEN);
    PlaySound(SFX_FOUND);
}

/* Before his chest, in both hands */
static Vec3f Dares_IdolHeld(Player* link)
{
    Vec3f pos;
    const Vec3f* l;
    const Vec3f* r;

    l = &link->bodyPartsPos[BP_L_HAND];
    r = &link->bodyPartsPos[BP_R_HAND];
    pos.x = (l->x + r->x) * 0.5f;
    pos.y = (l->y + r->y) * 0.5f - 8.f;
    pos.z = (l->z + r->z) * 0.5f;
    return Wild_Ahead(&pos, link->actor.shape.rot.y, 7.f, 0.f);
}

static void Dares_DrawIdol(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    Vec3f top;
    f32 k;
    f32 size;

    if (!sDares.idol)
        return;
    size = GROWN ? 1.05f : 0.85f;
    pos = Dares_IdolHeld(link);
    K3_Begin(play, 0);
    if (sDares.goalOn)
    {
        K3_Frame(&f, &sDares.goal, 0, 0, 0, 1.2f);
        K3_Model(K3M_PEDESTAL, &f, 0);
        top = sDares.goal;
        top.y += 35.f;
        if (sDares.idol == 2)
        {
            /* From his hands onto it, turning, settling */
            k = Wild_Clamp(sDares.idolTime / 12.f, 0.f, 1.f);
            pos.x += (top.x - pos.x) * k;
            pos.z += (top.z - pos.z) * k;
            pos.y += (top.y - pos.y) * k + Math_SinS((s16)(k * 0x8000)) * 34.f;
        }
    }
    K3_Frame(&f, &pos, 0, sDares.idol == 2 ? (s16)(sDares.idolTime * 0x700) : link->actor.shape.rot.y, (s16)(sDares.idolGlow ? Math_SinS((s16)(sDares.frames * 0x4000)) * 0x600 : 0), size);
    K3_Model(K3M_IDOL, &f, 0);
    if (sDares.idol == 1 && sDares.goalOn)
    {
        /* That way */
        top = link->bodyPartsPos[BP_HEAD];
        top.y += 36.f + 3.f * Math_SinS((s16)(sDares.frames * 0xa00));
        K3_Frame(&f, &top, 0, Wild_Yaw(&top, &sDares.goal), (s16)(sDares.frames * 0x500), 0.62f);
        K3_Model(K3M_BIG_ARROW, &f, 0);
    }
    K3_Begin(play, 1);
    pos.y += 14.f * size;
    K3_Halo(&pos, 60.f + sDares.idolGlow * 6.f, sDares.idolGlow ? 0xff3020c0 : 0xffd04060);
    if (!sDares.goalOn)
        return;
    /* A light over it, to be seen from afar */
    pos = sDares.goal;
    pos.y += 36.f;
    top = pos;
    top.y += 420.f;
    K3_Ray(&pos, &top, 60.f, 0xffe08060);
    K3_Ray(&pos, &top, 22.f, 0xffe890a0);
    K3_Halo(&pos, 90.f + 10.f * Math_SinS((s16)(sDares.frames * 0xc00)), 0xffe08090);
}

/*
 * Pay per Step
 */
static int Dares_Broke(void)
{
    return Dares_On(CHAOS_PAY_PER_STEP) && !gSave.info.playerData.rupees && gChaosState.ctrl;
}

static void Dares_Pay(PlayState* play, Player* link)
{
    Vec3f vel;
    Vec3f at;

    if (!gChaosState.ctrl || !Pack_Standing(link))
        return;
    if (Dares_Broke() && LINK_SPEED(link) > 2.f)
        LINK_SPEED(link) = 2.f;
    sDares.walked += LINK_SPEED(link);
    if (sDares.walked < (Dares_Broke() ? STEP * 0.6f : STEP))
        return;
    sDares.walked = 0.f;
    sDares.steps++;
    if (Dares_Broke())
    {
        if (sDares.steps % 8 == 0)
            Pack_Voice(link, VOICE_GROAN);
        return;
    }
    Pack_AddRupees(-1);
    at = link->bodyPartsPos[BP_L_FOOT];
    vel.x = Pack_RandF(-1.5f, 1.5f);
    vel.y = 6.f;
    vel.z = Pack_RandF(-1.5f, 1.5f);
    Pack_Particle(&at, &vel, PART_RUPEE, 18, 0x50e070ff);
    PlaySound(SFX_RUPEE_COUNT);
    if (gSave.info.playerData.rupees)
        return;
    Pack_Note(play, "BROKE!", 0xff6050ff);
    PlaySound(SFX_CANCEL);
}

/* One leg stiff, his weight thrown over it at every second step */
static void Dares_LimpLimb(Player* link, int limbIndex, Vec3s* rot)
{
    f32 k;

    if (LINK_SPEED(link) < 0.5f)
        return;
    k = Math_SinS((s16)((sDares.walked / (STEP * 0.6f) + (sDares.steps & 1)) * 0x8000));
    switch (limbIndex)
    {
    case LIMB_L_SHIN:
        rot->z = 0;
        break;
    case LIMB_L_THIGH:
        rot->z = (s16)(0x8000 - k * 0x900);
        break;
    case LIMB_UPPER:
        rot->x += (s16)(k * 0x700);
        rot->z += (s16)(0x700 - k * 0x300);
        break;
    }
}

static void Dares_DrawMeter(PlayState* play)
{
    if (!sDares.shinSet)
        return;
    /* On the outside of his left shin, upright */
    K3_Begin(play, 0);
    K3_ModelR(K3M_STEP_METER, &sDares.shin, 520.f, 0.f, 300.f, 0, 0, 0x4000, 90.f, 90.f, 90.f, 0);
}

/*
 * Hold Your Fire
 */
static void Dares_Fire(PlayState* play, Player* link)
{
    static const u32 kColors[] = { 0xff4050ff, 0x50a0ffff, 0xffe060ff, 0x60ff90ff };
    Vec3f vel;

    if (!gChaosState.ctrl)
        return;
    if (sDares.fuseWait)
    {
        if (!--sDares.fuseWait)
        {
            sDares.fuse = 0;
            PlaySound(SFX_IGNITE);
            Pack_Burst(&link->bodyPartsPos[BP_L_HAND], PART_STAR, 8, 3.f, 0xffd060ff);
        }
        return;
    }
    if (sDares.flies)
    {
        /* Up with it, and him */
        sDares.flies--;
        link->actor.velocity.y = 15.f;
        ChaosBase_SafeFall();
        Brawl_BlockInput(Wild_Input(play));
        for (int i = 0; i < 2; ++i)
        {
            vel.x = Pack_RandF(-1.5f, 1.5f);
            vel.y = -5.f;
            vel.z = Pack_RandF(-1.5f, 1.5f);
            Pack_Particle(&sDares.rocket, &vel, i ? PART_SMOKE : PART_STAR, 14, i ? 0xd8d0c8c0 : 0xffc040ff);
        }
        if (sDares.flies)
            return;
        for (int i = 0; i < 4; ++i)
            Pack_Burst(&sDares.rocket, PART_STAR, 18, 6.f + 3.f * i, kColors[i]);
        Pack_Blast(play, &sDares.rocket);
        Pack_Hurt(play, link, ONE_HEART, 0);
        Pack_Voice(link, VOICE_FALL);
        sDares.fuseWait = FIRE_NEXT;
        return;
    }
    if (sDares.fuseIn)
    {
        if (!--sDares.fuseIn)
        {
            sDares.flies = FIRE_FLIES;
            Zany_Launch(link, 15.f);
            PlaySound(NA_SE_IT_BOMB_UNEXPLOSION);
            PlaySound(NA_SE_IT_SLING_REFLECT);
            Pack_Voice(link, VOICE_SURPRISE);
            Brawl_Quake(play, 4, 8);
        }
        return;
    }
    if (sDares.frames % (sDares.fuse ? 6 : 14) == 0)
        PlaySound(NA_SE_EV_FLAME_IGNITION);
    vel.x = Pack_RandF(-1.f, 1.f);
    vel.y = 1.5f;
    vel.z = Pack_RandF(-1.f, 1.f);
    if (sDares.frames % (sDares.fuse ? 1 : 3) == 0)
        Pack_Particle(&sDares.rocket, &vel, PART_STAR, 8, sDares.fuse ? 0xff6030ff : 0xffd060ff);
    if (!gPackEv.swung)
        return;
    sDares.fuse++;
    Pack_Burst(&sDares.rocket, PART_FLAME, 6 + 6 * sDares.fuse, 3.f, 0xff9030ff);
    PlaySound(NA_SE_IT_FLAME);
    if (sDares.fuse < FIRE_SWINGS)
    {
        Pack_Note(play, "ONE MORE...", 0xffc040ff);
        return;
    }
    sDares.fuseIn = FIRE_FUSE;
    Pack_Note(play, "UH-OH.", 0xff6040ff);
}

static void Dares_DrawRocket(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f back;

    if (sDares.fuseWait)
        return;
    K3_Begin(play, 0);
    if (sDares.flies)
    {
        /* Straight up, his hand on its stick */
        back = link->bodyPartsPos[BP_L_HAND];
        back.y += 14.f;
        K3_Frame(&f, &back, 0, (s16)(sDares.frames * 0xc00), 0x4000, 1.1f);
        K3_Model(K3M_FIREWORK, &f, 0);
    }
    else if (sDares.handSet)
    {
        /* Tied to the end of the blade */
        K3_ModelR(K3M_FIREWORK, &sDares.hand, sDares.blade - 500.f, 420.f, 0.f, 0, 0, 0, 100.f, 100.f, 100.f, 0);
        Matrix_Push();
        Matrix_Put(&sDares.hand);
        back.x = sDares.blade - 560.f;
        back.y = 420.f;
        back.z = 0.f;
        Matrix_MultVec3f(&back, &sDares.rocket);
        Matrix_Pop();
        back = sDares.rocket;
    }
    else
    {
        /* The sword on his back: out of the top of its hilt */
        back = Wild_Ahead(&link->bodyPartsPos[BP_HEAD], link->actor.shape.rot.y + 0x8000, 13.f, -4.f);
        back = Wild_Ahead(&back, link->actor.shape.rot.y + 0x4000, 9.f, 0.f);
        K3_Frame(&f, &back, 0, link->actor.shape.rot.y, 0x3000, 1.f);
        K3_Model(K3M_FIREWORK, &f, 0);
    }
    if (!sDares.handSet)
        sDares.rocket = back;
    K3_Begin(play, 1);
    K3_Halo(&back, (sDares.flies || sDares.fuseIn ? 90.f : 34.f + 22.f * sDares.fuse) + (sDares.frames & 3) * 5.f, 0xffa030d0);
}

/*
 * Hot Shower
 */
static void Dares_ShowerTo(int state)
{
    sDares.shower = state;
    sDares.showerTime = 0;
}

static void Dares_Shower(PlayState* play, Player* link)
{
    Vec3f vel;
    Vec3f at;
    f32 d;
    f32 y;

    if (!gChaosState.ctrl)
        return;
    d = Wild_DistXZ(&sDares.showerAt, &link->actor.world.pos);
    if (sDares.shower == SHOWER_AWAY || d > 700.f)
    {
        if (!Pack_Standing(link))
            return;
        sDares.showerAt = link->actor.world.pos;
        sDares.showerYaw = Brawl_CamYaw(play) + 0x8000;
        sDares.hot = Pack_Rand(2);
        Dares_ShowerTo(SHOWER_WARM);
        PlaySound(NA_SE_EV_METAL_BOX_BOUND);
        return;
    }
    sDares.showerTime++;
    if (sDares.showerTime % 6 == 0)
        Zany_SoundAt(play, &sDares.showerAt, NA_SE_EV_WATERDROP);
    /* After him, not as fast as he runs. While it burns or freezes it stands still */
    if (sDares.shower == SHOWER_WARM || (sDares.shower == SHOWER_TURNS && sDares.showerTime < SHOWER_WARNS - 16))
    {
        vel = sDares.showerAt;
        if (d > 1.f)
            vel = Wild_Ahead(&sDares.showerAt, Wild_Yaw(&sDares.showerAt, &link->actor.world.pos), Wild_Clamp(d * 0.25f, 0.f, 4.6f), 0.f);
        y = Brawl_FloorAt(play, &vel, 50.f);
        if (fabsf(y - sDares.showerAt.y) < 60.f)
        {
            vel.y = sDares.showerAt.y + Wild_Clamp(y - sDares.showerAt.y, -8.f, 8.f);
            sDares.showerAt = vel;
        }
    }
    at = Wild_Ahead(&sDares.showerAt, (s16)Pack_Rand(0x10000), Pack_RandF(0.f, 18.f), 5.f);
    vel.x = Pack_RandF(-2.f, 2.f);
    vel.y = 2.5f;
    vel.z = Pack_RandF(-2.f, 2.f);
    Pack_Particle(&at, &vel, PART_DROP, 9, 0xb0e0ffc0);
    switch (sDares.shower)
    {
    case SHOWER_WARM:
        if (sDares.showerTime < SHOWER_NICE)
            break;
        Dares_ShowerTo(SHOWER_TURNS);
        PlaySound(SFX_TICK);
        break;
    case SHOWER_TURNS:
        /* The pipes complain */
        if (sDares.showerTime % 5 == 0)
            Zany_SoundAt(play, &sDares.showerAt, NA_SE_IT_SHIELD_BOUND);
        if (sDares.showerTime < SHOWER_WARNS)
            break;
        sDares.soaked = 0;
        Dares_ShowerTo(SHOWER_BLASTS);
        PlaySound(sDares.hot ? NA_SE_EV_FIRE_PLATE : NA_SE_EN_FREEZAD_BREATH);
        break;
    case SHOWER_BLASTS:
        if (!sDares.soaked && d < SHOWER_R && fabsf(link->actor.world.pos.y - sDares.showerAt.y) < 60.f)
        {
            sDares.soaked = 1;
            if (!sDares.hot)
                Zany_Ice(play, link, ONE_HEART);
            else if (!Zany_Burn(play, link, ONE_HEART))
                Pack_Note(play, "JUST RIGHT.", 0xffc060ff);
        }
        if (sDares.showerTime < SHOWER_BLAST)
            break;
        sDares.hot = !sDares.hot;
        Dares_ShowerTo(SHOWER_WARM);
        break;
    }
}

static void Dares_DrawShower(PlayState* play)
{
    MtxF f;
    MtxF g;
    Vec3f from;
    Vec3f head;
    f32 k;
    f32 r;
    f32 t;
    s16 rattle;
    u32 water;

    if (sDares.shower == SHOWER_AWAY)
        return;
    k = sDares.shower == SHOWER_TURNS ? (f32)sDares.showerTime / SHOWER_WARNS : sDares.shower == SHOWER_BLASTS ? 1.f : 0.f;
    rattle = (s16)(Math_SinS((s16)(sDares.frames * 0x5800)) * 0x180 * k);
    K3_Begin(play, 0);
    K3_Frame(&f, &sDares.showerAt, rattle, sDares.showerYaw, (s16)-rattle, 1.f);
    K3_Model(K3M_SHOWER_STALL, &f, 0);
    Zany_Sub(&g, &f, 0.f, 92.f, -2.f, 0, 0, (s16)(rattle * 3), 1.f);
    K3_Model(K3M_SHOWER_HEAD, &g, 0);
    /* What comes out of it */
    water = !sDares.hot ? 0xc8f4ff00 : 0xffb0a000;
    if (k < 0.4f)
        water = 0xa0d8ff00;
    head = Wild_Ahead(&sDares.showerAt, sDares.showerYaw, -2.f, HEAD_UP);
    K3_Begin(play, 1);
    for (int i = 0; i < 16; ++i)
    {
        Vec3f jet[2];
        s16 yaw = (s16)(i * 0x2711 + (sDares.frames >> 2) * 0x1300);

        r = (i % 4) * 0.33f;
        t = (f32)((sDares.frames * 9 + i * 23) % 48);
        jet[0] = Wild_Ahead(&head, yaw, 7.f * r + 12.f * r * (t / HEAD_UP), -t);
        jet[1] = Wild_Ahead(&head, yaw, 7.f * r + 12.f * r * ((t + 40.f) / HEAD_UP), -Wild_Clamp(t + 40.f, 0.f, HEAD_UP - 2.f));
        K3_Ribbon(jet, 2, 2.4f, 3.4f, water | 0xc0);
    }
    /* It splashes on the tray */
    for (int i = 0; i < 6; ++i)
    {
        t = (f32)((sDares.frames * 3 + i * 5) % 12) / 12.f;
        from = Wild_Ahead(&sDares.showerAt, (s16)(i * 0x2aab + ((sDares.frames * 3 + i * 5) / 12) * 0x1d00), 5.f + 3.f * (i % 4), 5.5f);
        K3_Pool(&from, 5.f + 12.f * t, 0xe8f8ff00 | (u32)(0xc0 * (1.f - t)));
    }
    K3_Glow(0);
    if (k <= 0.f)
        return;
    if (sDares.hot)
    {
        /* Steam rolls up out of the tray */
        K3_Frame(&g, &sDares.showerAt, 0, (s16)(sDares.frames * 0x500), 0, 1.f);
        K3_ModelR(K3M_STEAM_PLUME, &g, 0.f, 2.f, 0.f, 0, 0, 0, 0.9f, 0.5f + 0.5f * k, 0.9f, 0xffe0d800 | (u32)(0x90 * k));
        K3_ModelR(K3M_STEAM_PLUME, &g, 0.f, 0.f, 0.f, 0, (s16)(sDares.frames * -0x900), 0, 1.3f, 0.35f + 0.45f * k, 1.3f, 0xffffff00 | (u32)(0x60 * k));
        K3_Halo(&head, 60.f, 0xff502000 | (u32)(0xb0 * k));
        return;
    }
    /* Frost creeps over it all, icicles from the head */
    K3_Halo(&head, 60.f, 0x60c0ff00 | (u32)(0xb0 * k));
    from = sDares.showerAt;
    from.y += 10.f;
    K3_Halo(&from, 110.f, 0xb0e8ff00 | (u32)(0x90 * k));
    K3_Begin(play, 0);
    for (int i = 0; i < 6; ++i)
    {
        from = Wild_Ahead(&head, (s16)(i * 0x2aaa), 6.4f, 1.f);
        K3_Frame(&g, &from, 0, (s16)(i * 0x2aaa), 0, 1.f);
        K3_ModelR(K3M_ICICLE, &g, 0.f, 0.f, 0.f, 0, 0, 0, 0.22f, (0.10f + 0.04f * (i % 3)) * k, 0.22f, 0);
    }
}

/*
 * The hooks
 */
static int Dares_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SOUL_CHAIN:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_PAY_PER_STEP:
        return gSave.info.playerData.rupees >= 10;
    case CHAOS_HOLD_YOUR_FIRE:
        return Brawl_SwordOnB();
    }
    return 1;
}

static void Dares_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_LIBRARY_RULES:
        sDares.signOn = sDares.shush = 0;
        sDares.pots = Pack_PotsBroken();
        break;
    case CHAOS_SOUL_CHAIN:
        sDares.soul = NULL;
        sDares.soulWait = sDares.soulOurs = 0;
        break;
    case CHAOS_CURSED_IDOL:
        sDares.idol = sDares.goalOn = 0;
        break;
    case CHAOS_PAY_PER_STEP:
        sDares.walked = 0.f;
        sDares.steps = 0;
        break;
    case CHAOS_HOLD_YOUR_FIRE:
        sDares.fuse = sDares.fuseIn = sDares.flies = 0;
        sDares.fuseWait = 0;
        PlaySound(SFX_IGNITE);
        break;
    case CHAOS_HOT_SHOWER:
        Dares_ShowerTo(SHOWER_AWAY);
        break;
    }
}

static void Dares_End(PlayState* play, int effect)
{
    if (effect == CHAOS_CURSED_IDOL && sDares.idol == 1)
    {
        /* It has had enough of him */
        Vec3f pos = Dares_IdolHeld(GET_PLAYER(play));

        Wild_Shards(&pos, 14, 5.f, 0xf0c040ff, 0xa07018ff);
        PlaySound(NA_SE_EV_POT_BROKEN);
    }
    if (effect == CHAOS_HOT_SHOWER && sDares.shower)
        Pack_Burst(&sDares.showerAt, PART_SMOKE, 12, 5.f, 0xe0f0ffc0);
}

static void Dares_NewScene(void)
{
    sDares.signOn = sDares.goalOn = 0;
    sDares.soul = NULL;
    sDares.soulWait = FPS;
    sDares.flies = sDares.fuseIn = 0;
    Dares_ShowerTo(SHOWER_AWAY);
    if (sDares.idol == 2)
        sDares.idol = 1;
}

static void Dares_Update(PlayState* play, Player* link)
{
    sDares.frames++;
    if (Dares_On(CHAOS_LIBRARY_RULES))
        Dares_Library(play, link);
    if (Dares_On(CHAOS_SOUL_CHAIN))
        Dares_Soul(play, link);
    if (Dares_On(CHAOS_CURSED_IDOL))
        Dares_Idol(play, link);
    if (Dares_On(CHAOS_PAY_PER_STEP))
        Dares_Pay(play, link);
    if (Dares_On(CHAOS_HOLD_YOUR_FIRE))
        Dares_Fire(play, link);
    if (Dares_On(CHAOS_HOT_SHOWER))
        Dares_Shower(play, link);
}

static void Dares_PreDraw(PlayState* play)
{
    void* obj;
    u32 dl;
    f32 half;

    if (Dares_On(CHAOS_HOLD_YOUR_FIRE))
        sDares.blade = Gear_SwordModel(&obj, &dl, &half) ? half * 2.f : 3000.f;
}

static void Dares_LinkMatrix(Actor* link, PlayState* play)
{
    sDares.handSet = sDares.shinSet = 0;
}

static void Dares_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Dares_On(CHAOS_CURSED_IDOL) && sDares.idol == 1)
    {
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
            rot->z = -0x3400;
        }
    }
    if (Dares_On(CHAOS_HOLD_YOUR_FIRE))
    {
        if (sDares.flies && limbIndex == LIMB_L_SHOULDER)
        {
            /* Up after it */
            rot->x = 0;
            rot->y = 0;
            rot->z = 0x400;
        }
        if (limbIndex == LIMB_L_HAND && *dList && Gear_Holds(link))
        {
            K3_LimbFrame(&sDares.hand, pos, rot);
            sDares.handSet = !sDares.flies;
        }
    }
    if (!Dares_On(CHAOS_PAY_PER_STEP))
        return;
    if (Dares_Broke())
        Dares_LimpLimb(link, limbIndex, rot);
    if (limbIndex == LIMB_L_SHIN)
    {
        K3_LimbFrame(&sDares.shin, pos, rot);
        sDares.shinSet = 1;
    }
}

static void Dares_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !gChaosState.ctrl)
        return;
    if (Dares_On(CHAOS_LIBRARY_RULES))
        Dares_DrawLibrary(play, link);
    if (Dares_On(CHAOS_SOUL_CHAIN))
        Dares_DrawSoul(play, link);
    if (Dares_On(CHAOS_CURSED_IDOL))
        Dares_DrawIdol(play, link);
    if (Dares_On(CHAOS_PAY_PER_STEP))
        Dares_DrawMeter(play);
    if (Dares_On(CHAOS_HOLD_YOUR_FIRE))
        Dares_DrawRocket(play, link);
    if (Dares_On(CHAOS_HOT_SHOWER))
        Dares_DrawShower(play);
}

static void Dares_DrawHud(PlayState* play, Gfx** dl)
{
    if (gChaosState.ctrl && Dares_On(CHAOS_LIBRARY_RULES))
        Dares_LibraryHud(dl);
}

const ChaosPart kZanyDares = {
    .canPick    = Dares_CanPick,
    .start      = Dares_Start,
    .end        = Dares_End,
    .update     = Dares_Update,
    .newScene   = Dares_NewScene,
    .preDraw    = Dares_PreDraw,
    .linkMatrix = Dares_LinkMatrix,
    .limb       = Dares_Limb,
    .drawWorld  = Dares_DrawWorld,
    .drawHud    = Dares_DrawHud,
};
