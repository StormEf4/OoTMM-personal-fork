/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h): his
 * arms, his stomach, his skin. Bubblegum, Hot Sauce, Giant Hands, Sunburn,
 * Rubber Arm, Gotta Go, Kite Link, Back to Back and Stop Hitting Yourself.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define BLOW_FRAMES     (5 * FPS)       /* Bubblegum: from nothing to big enough, */
#define LIFT_FRAMES     (3 * FPS)       /* up in the air with it, */
#define GLUE_FRAMES     (2 * FPS)       /* and stuck to the floor */
#define FIRE_REACH      130.f           /* Hot Sauce */
#define FLAT_FRAMES     (3 * FPS)       /* Giant Hands */
#define FLATS           8
#define ARM_REACH       330.f           /* Rubber Arm */
#define ARM_OUT         6
#define ARM_BACK        9
#define ARM_PARTS       9
#define GO_FRAMES       (45 * FPS)      /* Gotta Go: until he can barely walk */
#define RELIEF_FRAMES   (2 * FPS + 10)
#define KITE_HIGH       105.f           /* Kite Link */
#define KITE_BACK       120.f
#define STRING_PARTS    8
#define SLAP_EVERY      15              /* Stop Hitting Yourself */
#if defined(GAME_OOT)
# define GROWN          (gSave.age == AGE_ADULT)
#else
# define GROWN          0
#endif
#define THICK           (GROWN ? 1.45f : 1.f)

enum { ARM_NONE, ARM_GOES, ARM_COMES, ARM_PULLS };

static struct
{
    u16         frames;
    WildLimbs   limbs;
    WildSwaps   swaps;
    MtxF        head;
    u8          headSet;
    /* Bubblegum */
    u16         blow;
    u8          lift;
    u8          glue;
    f32         gumUp;
    /* Hot Sauce */
    s16         runYaw;
    /* Giant Hands */
    struct
    {
        Actor*  actor;
        u8      left;
    }
    flat[FLATS];
    /* Sunburn */
    u8          ouch;
    /* Rubber Arm */
    u8          arm;
    u8          armAge;
    f32         reach;
    f32         reachMost;
    s16         armYaw;
    Vec3f       elbow;          /* Where the drawn part begins, and the hand */
    Vec3f       hand;
    u8          handSet;
    /* Gotta Go */
    u16         need;
    u8          relief;
    /* Kite Link */
    Actor*      flyer;
    u8          flyerCat;
    s16         flyerYaw;
    f32         kiteUp;
    s16         kiteSwing;
    Vec3f       kitePos;
    /* Back to Back */
    Actor*      other;
    s16         otherYaw;
    /* Stop Hitting Yourself */
    u8          still;
    u8          slap;
    u8          slaps;
}
sLimbs;

static int Limbs_On(int effect)
{
    return Pack_Running(effect);
}

/* A place in his head's frame, in the world */
static Vec3f Limbs_AtHead(f32 x, f32 y, f32 z)
{
    Vec3f in;
    Vec3f out;

    in.x = x;
    in.y = y;
    in.z = z;
    Matrix_Push();
    Matrix_Put(&sLimbs.head);
    Matrix_MultVec3f(&in, &out);
    Matrix_Pop();
    return out;
}

/*
 * Bubblegum
 */
static void Limbs_Pop(PlayState* play, Player* link)
{
    Vec3f at;

    at = link->bodyPartsPos[BP_HEAD];
    sLimbs.blow = sLimbs.lift = 0;
    sLimbs.glue = GLUE_FRAMES;
    Pack_Burst(&at, PART_BUBBLE, 18, 6.f, 0xff80c0ff);
    Pack_Burst(&at, PART_CONFETTI, 12, 5.f, 0xff70b0ff);
    PlaySound(NA_SE_EN_AWA_BREAK);
    Pack_Note(play, "POP!", 0xff80c0ff);
}

static void Limbs_Gum(PlayState* play, Player* link)
{
    Vec3f to;
    f32 floor;

    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sLimbs.lift = 0;
        return;
    }
    if (sLimbs.glue)
    {
        /* In it up to his ankles, once he is down */
        if (!gPackEv.ground)
        {
            ChaosBase_SafeFall();
            Brawl_BlockInput(Wild_Input(play));
            return;
        }
        if (sLimbs.glue == GLUE_FRAMES)
            PlaySound(NA_SE_EN_LIKE_WALK);
        sLimbs.glue--;
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        Pack_Sign(NULL, SIGN_LIQUID, 34.f, 0, 0xc83078d0, 0xffa0d8ff);
        if (!sLimbs.glue)
            PlaySound(SFX_POP);
        return;
    }
    if (!sLimbs.lift)
    {
        sLimbs.blow++;
        if (sLimbs.blow % 24 == 0)
            PlaySound(NA_SE_EN_AWA_BOUND);
        if (sLimbs.blow < BLOW_FRAMES || !Pack_Standing(link))
            return;
        sLimbs.lift = LIFT_FRAMES;
        sLimbs.gumUp = 0.f;
        Pack_Voice(link, VOICE_SURPRISE);
        PlaySound(NA_SE_EV_FLYING_AIR);
        return;
    }
    /* Up, up and away, a little where he wants to go */
    sLimbs.lift--;
    sLimbs.gumUp = Wild_Clamp(sLimbs.gumUp + 0.14f, 0.f, 3.4f);
    to = link->actor.world.pos;
    floor = Brawl_FloorAt(play, &to, 10.f);
    to = Wild_Ahead(&to, Brawl_StickYaw(play, Wild_Input(play)), Brawl_StickAmount(Wild_Input(play)) * 0.035f, to.y < floor + 170.f ? sLimbs.gumUp : 0.f);
    Zany_Carry(play, link, &to);
    if (!sLimbs.lift)
        Limbs_Pop(play, link);
}

static void Limbs_DrawGum(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 k;
    f32 r;

    if (!sLimbs.headSet)
        return;
    if (sLimbs.glue)
    {
        K3_Begin(play, 0);
        K3_ModelR(K3M_GUM_FACE, &sLimbs.head, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0xff70b0ff);
        return;
    }
    k = (f32)sLimbs.blow / BLOW_FRAMES;
    r = 1.5f + 13.f * k * k * THICK + 0.6f * k * Math_SinS((s16)(sLimbs.frames * 0xc00));
    pos = Limbs_AtHead(800.f + r * 92.f, -30.f - r * 12.f, 0.f);
    K3_Frame(&f, &pos, 0, (s16)(sLimbs.frames * 0x80), 0, r / 20.f);
    K3_Begin(play, 1);
    K3_Model(K3M_AIR_BUBBLE, &f, 0xff70b8c8);
    pos = Limbs_AtHead(810.f, -10.f, 0.f);
    K3_Frame(&f, &pos, 0, 0, 0, 1.f);
    K3_Part(K3_BALL, &f, 0.f, 0.f, 0.f, 3.f * THICK, 2.4f * THICK, 3.f * THICK, 0xf060a0ff);
}

/*
 * Hot Sauce
 */
static void Limbs_Hot(PlayState* play, Player* link)
{
    Vec3f mouth;
    Vec3f vel;
    Vec3f ear;
    Input* input;
    s16 yaw;
    f32 v;

    if ((link->stateFlags1 & P1_WATER) || (gPackEv.ground && link->actor.depthInWater > 8.f))
    {
        /* Aaah */
        Pack_Note(play, "Tssssss... aaah.", 0x80d0ffff);
        Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_SMOKE, 24, 5.f, 0xffffffd0);
        PlaySound(NA_SE_EV_ICE_MELT);
        PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        Pack_End(CHAOS_HOT_SAUCE);
        return;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sLimbs.runYaw = link->actor.shape.rot.y;
        return;
    }
    /* On he runs; the stick only turns him */
    input = Wild_Input(play);
    if (Brawl_StickAmount(input) > 20.f)
        Math_ScaledStepToS(&sLimbs.runYaw, Brawl_StickYaw(play, input), 0x700);
    if (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)
        sLimbs.runYaw += 0x900;
    if (gPackEv.ground)
    {
        Brawl_StickWorld(play, input, sLimbs.runYaw, 60.f);
        if (!GROWN && LINK_SPEED(link) > 3.f)
            Pack_Push(Math_SinS(sLimbs.runYaw) * 2.f, Math_CosS(sLimbs.runYaw) * 2.f);
    }
    yaw = link->actor.shape.rot.y;
    mouth = sLimbs.headSet ? Limbs_AtHead(950.f, 0.f, 0.f) : link->bodyPartsPos[BP_HEAD];
    /* In gusts, one after the other */
    if ((sLimbs.frames & 31) < 21)
    {
        for (int i = 0; i < 2; ++i)
        {
            v = Pack_RandF(9.f, 13.f);
            vel.x = Math_SinS(yaw + (s16)Pack_Rand(0x1000) - 0x800) * v;
            vel.y = Pack_RandF(-0.8f, 0.8f);
            vel.z = Math_CosS(yaw + (s16)Pack_Rand(0x1000) - 0x800) * v;
            Pack_Particle(&mouth, &vel, PART_FLAME, 11, i ? 0xffc040ff : 0xff6018ff);
        }
        if (sLimbs.frames % 32 == 0)
            PlaySound(NA_SE_EV_FLAME_IGNITION);
        if (sLimbs.frames % 4 == 0)
            PlaySound(SFX_LOOP(NA_SE_IT_FLAME));
        if (sLimbs.frames % 5 == 0)
        {
            static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };

            for (int c = 0; c < 2; ++c)
            {
                EACH_ACTOR(a, play, kCats[c])
                {
                    if (c ? !Wild_IsPot(a) && a->id != ACTOR_EN_KUSA : !Pack_LiveEnemy(a))
                        continue;
                    if (Wild_Dist(&a->world.pos, &link->actor.world.pos) > FIRE_REACH || fabsf((f32)(s16)(Wild_Yaw(&link->actor.world.pos, &a->world.pos) - yaw)) > 0x1600)
                        continue;
                    Brawl_ShootAt(play, a, 30.f, ARROW_LIT);
                }
            }
        }
    }
    /* Out of his ears too */
    for (int i = -1; i <= 1 && sLimbs.headSet; i += 2)
    {
        ear = Limbs_AtHead(150.f, -350.f, i * 600.f);
        vel.x = Math_CosS(yaw) * i * 2.4f;
        vel.y = 1.4f;
        vel.z = -Math_SinS(yaw) * i * 2.4f;
        if (sLimbs.frames & 1)
            Pack_Particle(&ear, &vel, PART_SMOKE, 9, 0xffffffb0);
    }
}

/*
 * Giant Hands
 */
static void Limbs_Slap(PlayState* play, Player* link, Actor* a)
{
    int n;

    for (n = 0; n < FLATS && sLimbs.flat[n].left; ++n)
        ;
    if (n == FLATS)
        return;
    sLimbs.flat[n].actor = a;
    sLimbs.flat[n].left = FLAT_FRAMES;
    Wild_Hit(play, a);
    Pack_Burst(&a->world.pos, PART_STAR, 10, 6.f, 0xffe060ff);
    Pack_Burst(&a->world.pos, PART_SMOKE, 8, 4.f, 0xd0c8b8d0);
    PlaySound(SFX_HAMMER);
    PlaySound(NA_SE_EN_AWA_BREAK);
    Brawl_Quake(play, 4, 8);
}

static void Limbs_Hands(PlayState* play, Player* link)
{
    Input* input;
    Vec3f at;

    input = Wild_Input(play);
    if (gChaosState.ctrl)
    {
        /* No fingers for that */
        if (input->press.button & (L_CBUTTONS | D_CBUTTONS | R_CBUTTONS))
        {
            Pack_Note(play, "Too big!", 0xffb080ff);
            PlaySound(SFX_CANCEL);
        }
        Brawl_Release(input, L_CBUTTONS | D_CBUTTONS | R_CBUTTONS | D_JPAD | U_JPAD | L_JPAD | R_JPAD);
        Pack_SignButtons(L_CBUTTONS | D_CBUTTONS | R_CBUTTONS);
        if (gPackEv.swung)
            PlaySound(NA_SE_EV_HEAVY_THROW);
        if (link->meleeWeaponState)
        {
            at = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 36.f, 0.f);
            EACH_ACTOR(a, play, ACTORCAT_ENEMY)
            {
                int known = 0;

                if (!Pack_LiveEnemy(a) || Wild_Dist(&a->world.pos, &at) > 62.f)
                    continue;
                for (int i = 0; i < FLATS; ++i)
                    known |= sLimbs.flat[i].left && sLimbs.flat[i].actor == a;
                if (!known)
                    Limbs_Slap(play, link, a);
            }
        }
        /* They weigh something */
        if (Pack_Standing(link) && LINK_SPEED(link) > 4.f)
            LINK_SPEED(link) = 4.f;
        if (LINK_SPEED(link) > 1.f && gPackEv.ground && sLimbs.frames % 14 == 0)
            PlaySound(NA_SE_PL_CRAWL_DIRT);
    }
    for (int i = 0; i < FLATS; ++i)
    {
        if (!sLimbs.flat[i].left)
            continue;
        sLimbs.flat[i].left--;
        if (!Brawl_EnemyOk(play, sLimbs.flat[i].actor))
            sLimbs.flat[i].left = 0;
        else if (sLimbs.flat[i].left)
            Brawl_Hold(sLimbs.flat[i].actor);
        else
            PlaySound(SFX_POP);
    }
}

/* What was slapped: flat, until it pops up again */
static void Limbs_FlatDraw(Actor* a, PlayState* play)
{
    f32 k;

    k = 0.1f;
    for (int i = 0; i < FLATS; ++i)
    {
        if (sLimbs.flat[i].left && sLimbs.flat[i].actor == a && sLimbs.flat[i].left < 6)
            k = 1.f - sLimbs.flat[i].left * 0.14f;
    }
    Matrix_Push();
    Matrix_Scale(1.7f - 0.7f * k, k, 1.7f - 0.7f * k, MTXMODE_APPLY);
    Wild_OwnDraw(&sLimbs.swaps, a, play);
    Matrix_Pop();
}

/*
 * Sunburn
 */
static void Limbs_Burnt(PlayState* play, Player* link)
{
    static const char* const kOuch[] = { "OUCH!", "Don't touch!", "AAAH!", "It burns!" };
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_NPC, ACTORCAT_DOOR, ACTORCAT_BG, ACTORCAT_CHEST };
    Vec3f vel;
    Vec3f at;
    s16 yaw;
    int touched;

    Actor_SetColorFilter(&link->actor, COLOR_RED, 190, 0, 2);
    if (sLimbs.ouch)
        sLimbs.ouch--;
    if (sLimbs.frames % 6 == 0)
    {
        at = link->bodyPartsPos[Pack_Rand(16)];
        vel.x = vel.z = 0.f;
        vel.y = 1.6f;
        Pack_Particle(&at, &vel, PART_SMOKE, 14, 0xffe0d080);
    }
    if (!gChaosState.ctrl || sLimbs.ouch || !Pack_Standing(link))
        return;
    touched = 0;
    yaw = link->actor.shape.rot.y + 0x8000;
    if ((link->actor.bgCheckFlags & BGCHECKFLAG_WALL) && LINK_SPEED(link) > 0.5f)
    {
        touched = 1;
        yaw = link->actor.wallYaw;
    }
    for (int c = 0; c < (int)ARRAY_COUNT(kCats) && !touched; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->update || !a->draw || a == link->heldActor || fabsf(a->world.pos.y - link->actor.world.pos.y) > 50.f)
                continue;
            if (Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > (kCats[c] == ACTORCAT_PROP ? 27.f : 36.f))
                continue;
            /* (A bridge or a floor is an actor too) */
            if (kCats[c] == ACTORCAT_BG && a->world.pos.y < link->actor.world.pos.y - 5.f)
                continue;
            touched = 1;
            yaw = Wild_Yaw(&a->world.pos, &link->actor.world.pos);
            break;
        }
    }
    if (!touched)
        return;
    sLimbs.ouch = FPS;
    ChaosBase_Fling(yaw, 6.f, 9);
    Zany_Launch(link, 9.f);
    Pack_Voice(link, VOICE_DAMAGE);
    PlaySound(SFX_IGNITE);
    Pack_Note(play, kOuch[Pack_Rand(ARRAY_COUNT(kOuch))], 0xff6040ff);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 10, 4.f, 0xffe8d8d0);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 5.f, 0xffa040ff);
}

/*
 * Rubber Arm
 */
static void Limbs_Rubber(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Vec3f from;
    Vec3f to;
    f32 d;

    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sLimbs.arm = ARM_NONE;
        sLimbs.reach = 0.f;
        return;
    }
    from = link->actor.world.pos;
    from.y += 26.f * THICK;
    if (sLimbs.arm == ARM_NONE)
    {
        if (!gPackEv.swung)
            return;
        sLimbs.arm = ARM_GOES;
        sLimbs.armAge = 0;
        sLimbs.armYaw = link->actor.shape.rot.y;
        /* As far as the first wall */
        sLimbs.reachMost = ARM_REACH;
        for (d = 40.f; d < ARM_REACH; d += 30.f)
        {
            to = Wild_Ahead(&from, sLimbs.armYaw, d, 0.f);
            if (Brawl_Blocked(play, &from, &to))
            {
                sLimbs.reachMost = d - 12.f;
                break;
            }
        }
        PlaySound(NA_SE_IT_SLING_FLICK);
        PlaySound(NA_SE_EV_KAKASHI_SWING);
    }
    sLimbs.armAge++;
    if (sLimbs.arm == ARM_GOES)
    {
        sLimbs.reach = sLimbs.reachMost * sLimbs.armAge / ARM_OUT;
        to = Wild_Ahead(&from, sLimbs.armYaw, sLimbs.reach, 0.f);
        for (int c = 0; c < 2; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (c ? !Wild_IsPot(a) : !Pack_LiveEnemy(a))
                    continue;
                d = Wild_DistXZ(&a->world.pos, &from);
                if (d > sLimbs.reach + 20.f || d < sLimbs.reach - 80.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 70.f)
                    continue;
                if (fabsf(Math_SinS(Wild_Yaw(&from, &a->world.pos) - sLimbs.armYaw)) * d > 32.f || Math_CosS(Wild_Yaw(&from, &a->world.pos) - sLimbs.armYaw) < 0.f)
                    continue;
                Wild_Hit(play, a);
                if (!c)
                    Brawl_Knock(a, sLimbs.armYaw, 60.f);
                Pack_Burst(&a->world.pos, PART_STAR, 6, 4.f, 0xffe060ff);
            }
        }
        if (sLimbs.armAge < ARM_OUT)
            return;
        sLimbs.armAge = 0;
        sLimbs.arm = ARM_COMES;
        if (sLimbs.reachMost < ARM_REACH && sLimbs.reachMost > 60.f)
        {
            /* It holds on to the wall */
            sLimbs.arm = ARM_PULLS;
            Pack_Voice(link, VOICE_SURPRISE);
            PlaySound(NA_SE_IT_HOOKSHOT_STICK_OBJ);
            Pack_Burst(&to, PART_SMOKE, 6, 3.f, 0xd0c8b8d0);
        }
        return;
    }
    if (sLimbs.arm == ARM_COMES)
    {
        sLimbs.reach = sLimbs.reachMost * (1.f - (f32)sLimbs.armAge / ARM_BACK);
        if (sLimbs.armAge < ARM_BACK)
            return;
        sLimbs.arm = ARM_NONE;
        sLimbs.reach = 0.f;
        PlaySound(NA_SE_EN_AWA_BOUND);
        return;
    }
    /* Face first */
    Brawl_BlockInput(Wild_Input(play));
    Brawl_Turn(link, sLimbs.armYaw);
    d = sLimbs.armAge > 4 ? 24.f : 0.f;
    sLimbs.reach -= d;
    Pack_Push(Math_SinS(sLimbs.armYaw) * d, Math_CosS(sLimbs.armYaw) * d);
    if (d > 0.f && sLimbs.armAge == 5)
        Zany_Launch(link, 3.5f);
    if (sLimbs.reach > 14.f && sLimbs.armAge < 40)
        return;
    sLimbs.arm = ARM_NONE;
    sLimbs.reach = 0.f;
    Pack_Hurt(play, link, HALF_HEART, 0);
    ChaosBase_Fling(sLimbs.armYaw + 0x8000, 7.f, 8);
    Pack_Note(play, "BONK!", 0xffe060ff);
    PlaySound(SFX_HAMMER);
    Brawl_Quake(play, 5, 9);
    Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 12, 5.f, 0xffe060ff);
}

static void Limbs_DrawArm(PlayState* play)
{
    MtxF f;
    Vec3f a;
    Vec3f p;
    Vec3f q;
    f32 t;
    f32 d;
    f32 w;

    if (!sLimbs.handSet || sLimbs.reach < 4.f)
        return;
    a = sLimbs.elbow;
    d = Wild_Dist(&a, &sLimbs.hand);
    w = Wild_Clamp(1.25f - d * 0.0018f, 0.6f, 1.2f) * THICK;
    K3_Begin(play, 0);
    p = a;
    for (int i = 1; i <= ARM_PARTS; ++i)
    {
        t = (f32)i / ARM_PARTS;
        q.x = a.x + (sLimbs.hand.x - a.x) * t;
        q.y = a.y + (sLimbs.hand.y - a.y) * t + Math_SinS((s16)(t * 0x18000 + sLimbs.frames * 0x3000)) * 5.f * Math_SinS((s16)(t * 0x8000));
        q.z = a.z + (sLimbs.hand.z - a.z) * t;
        K3_Frame(&f, &p, -Wild_Way(q.y - p.y, Wild_DistXZ(&p, &q)), Wild_Yaw(&p, &q), 0, 1.f);
        K3_ModelR(K3M_RUBBER_ARM, &f, 0.f, 0.f, 0.f, 0, 0, 0, w, w, Wild_Dist(&p, &q) * 0.1f, 0);
        p = q;
    }
}

/*
 * Gotta Go
 */
static int Limbs_Place(PlayState* play, Player* link)
{
    if ((link->stateFlags1 & P1_WATER) || (gPackEv.ground && link->actor.depthInWater > 8.f))
        return 1;
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if ((Wild_IsPot(a) || a->id == ACTOR_EN_KUSA) && a->draw && Wild_Dist(&a->world.pos, &link->actor.world.pos) < 38.f)
            return 1;
    }
    return 0;
}

static void Limbs_Go(PlayState* play, Player* link)
{
    Vec3f at;
    Vec3f vel;
    f32 k;
    f32 most;

    if (!gChaosState.ctrl)
        return;
    if (sLimbs.relief)
    {
        sLimbs.relief--;
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        if (sLimbs.relief % 5 == 0)
            PlaySound(NA_SE_EV_WATERDROP);
        if (sLimbs.relief % 12 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 3, 2.f, 0xffffa0ff);
        if (!sLimbs.relief)
        {
            Pack_Note(play, "Much better.", 0xa0ffa0ff);
            PlaySound(SFX_FOUND);
            Pack_End(CHAOS_GOTTA_GO);
        }
        return;
    }
    if (sLimbs.need < GO_FRAMES)
        sLimbs.need++;
    k = (f32)sLimbs.need / GO_FRAMES;
    if (sLimbs.need > FPS && (Pack_Standing(link) || (link->stateFlags1 & P1_WATER)) && Limbs_Place(play, link))
    {
        sLimbs.relief = RELIEF_FRAMES;
        Pack_Note(play, "Aaaaaah...", 0xffff90ff);
        Pack_Voice(link, VOICE_GROAN);
        return;
    }
    /* The last seconds: too late */
    if (Pack_Slot(CHAOS_GOTTA_GO) && Pack_Slot(CHAOS_GOTTA_GO)->left < 3 * FPS)
    {
        if (Pack_Slot(CHAOS_GOTTA_GO)->left == 3 * FPS - 1)
        {
            Pack_Note(play, "...too late.", 0xffe060ff);
            Pack_Voice(link, VOICE_GROAN);
            PlaySound(NA_SE_EV_WATERDROP);
        }
        Pack_Sign(NULL, SIGN_LIQUID, 30.f, 0, 0xb09010c0, 0xffee80e0);
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        return;
    }
    most = GROWN ? 7.f - 5.4f * k : 6.f - 4.6f * k;
    if (Pack_Standing(link) && LINK_SPEED(link) > most)
        LINK_SPEED(link) = most;
    if (sLimbs.need % (FPS + 14) == 0)
    {
        static const char* const kHurry[] = { "Gotta go...", "Where's a bush?!", "Gotta GO!", "Can't... hold..." };

        Pack_Note(play, kHurry[(int)(k * 3.99f)], 0xffe880ff);
        Pack_Voice(link, VOICE_GROAN);
    }
    /* Sweating */
    if (sLimbs.frames % 9 == 0)
    {
        at = link->bodyPartsPos[BP_HEAD];
        at.y += 6.f;
        vel.x = Pack_RandF(-2.f, 2.f);
        vel.y = 2.5f;
        vel.z = Pack_RandF(-2.f, 2.f);
        Pack_Particle(&at, &vel, PART_BUBBLE, 12, 0xa0e0ffff);
    }
}

/* His knees together, up on one foot and then the other */
static void Limbs_GoLimb(int limb, Vec3s* rot)
{
    s16 hop;
    f32 k;
    int side;

    k = 0.35f + 0.65f * sLimbs.need / GO_FRAMES;
    if (sLimbs.relief)
    {
        if (limb == LIMB_HEAD)
            rot->z += 0x1200;
        return;
    }
    side = limb == LIMB_L_THIGH || limb == LIMB_L_SHIN || limb == LIMB_L_SHOULDER || limb == LIMB_L_FOREARM ? 1 : -1;
    hop = (s16)(Math_SinS((s16)(sLimbs.frames * 0xb00)) * side * 0x1000 * k);
    switch (limb)
    {
    case LIMB_UPPER:
        rot->z += (s16)(0xc00 * k);
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->y += (s16)(side * -0x900 * k);
        rot->z -= hop > 0 ? hop * 2 : 0;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->y += (s16)(side * 0x1000 * k);
        rot->z += hop > 0 ? hop * 3 : 0;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* Both hands where it hurts */
        rot->x = 0;
        rot->y = side * 0x500;
        rot->z = 0x7600;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = 0;
        rot->y = side * 0x1200;
        rot->z = -0xe00;
        break;
    }
}

/*
 * Kite Link
 */
static Actor* Limbs_FindFlyer(PlayState* play, Player* link, u8* cat)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Actor* best;
    f32 d;
    f32 most;

    best = NULL;
    most = 900.f;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c ? !Pack_Person(a) : !Pack_LiveEnemy(a))
                continue;
            d = Wild_DistXZ(&a->world.pos, &link->actor.world.pos);
            if (d >= most)
                continue;
            most = d;
            best = a;
            *cat = kCats[c];
        }
    }
    return best;
}

static void Limbs_Kite(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f back;
    Actor* a;
    s16 yaw;
    f32 floor;

    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sLimbs.kiteUp = 0.f;
        return;
    }
    a = sLimbs.flyer;
    if (!a || !Brawl_ActorOk(play, a, sLimbs.flyerCat) || (sLimbs.flyerCat == ACTORCAT_ENEMY && !Pack_LiveEnemy(a)))
    {
        /* Whoever is nearest picks up the string */
        sLimbs.flyer = Limbs_FindFlyer(play, link, &sLimbs.flyerCat);
        if (!sLimbs.flyer)
        {
            sLimbs.kiteUp = 0.f;
            return;
        }
        sLimbs.flyerYaw = Wild_Yaw(&link->actor.world.pos, &sLimbs.flyer->world.pos);
        sLimbs.kiteUp = 0.f;
        PlaySound(NA_SE_IT_HOOKSHOT_RECEIVE);
        a = sLimbs.flyer;
    }
    /* It runs, and turns where it can't go on */
    to = Wild_Ahead(&a->world.pos, sLimbs.flyerYaw, 50.f, 0.f);
    floor = Brawl_FloorAt(play, &to, 45.f);
    back = a->world.pos;
    Brawl_StepToward(play, a, &to, 6.5f);
    if (Wild_DistXZ(&back, &a->world.pos) < 2.f || floor < a->world.pos.y - 80.f || Brawl_Blocked(play, &a->world.pos, &to))
        sLimbs.flyerYaw += 0x1800;
    else
        sLimbs.flyerYaw += (s16)(Math_SinS((s16)(sLimbs.frames * 0x180)) * 0x200);
    a->shape.rot.y = a->world.rot.y = sLimbs.flyerYaw;
    /* Behind and above, swinging with the wind and the stick */
    sLimbs.kiteUp += (1.f - sLimbs.kiteUp) * 0.05f;
    sLimbs.kiteSwing += (s16)((Wild_Input(play)->rel.stick_x * -0x50 + Math_SinS((s16)(sLimbs.frames * 0x2c0)) * 0x1400 - sLimbs.kiteSwing) * 0.08f);
    yaw = sLimbs.flyerYaw + 0x8000 + sLimbs.kiteSwing;
    to = Wild_Ahead(&a->world.pos, yaw, KITE_BACK, KITE_HIGH * sLimbs.kiteUp + 9.f * Math_SinS((s16)(sLimbs.frames * 0x600)));
    back = link->actor.world.pos;
    to.x = back.x + Wild_Clamp((to.x - back.x) * 0.16f, -14.f, 14.f);
    to.y = back.y + Wild_Clamp((to.y - back.y) * 0.14f, -8.f, 7.f);
    to.z = back.z + Wild_Clamp((to.z - back.z) * 0.16f, -14.f, 14.f);
    floor = Brawl_FloorAt(play, &to, 30.f);
    if (to.y < floor + 4.f)
        to.y = floor + 4.f;
    Zany_Carry(play, link, &to);
    Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &a->world.pos));
    if (sLimbs.frames % 26 == 0)
        PlaySound(NA_SE_EV_FLUTTER_FLAG);
}

/* The kite is a diamond, the string goes to who runs with it */
static void Limbs_DrawKite(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    Vec3f p;
    Vec3f q;
    Vec3f end;
    f32 t;

    if (!sLimbs.flyer || !Brawl_ActorOk(play, sLimbs.flyer, sLimbs.flyerCat))
        return;
    pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -4.f * THICK, 24.f * THICK);
    K3_Frame(&f, &pos, 0x0c00, link->actor.shape.rot.y, (s16)(Math_SinS((s16)(sLimbs.frames * 0x600)) * 0x500), THICK);
    K3_Begin(play, 0);
    K3_Model(K3M_KITE, &f, 0);
    /* Its tail, bows on it */
    p = Wild_Ahead(&pos, link->actor.shape.rot.y, -10.f * THICK, -34.f * THICK);
    for (int i = 0; i < 5; ++i)
    {
        q = Wild_Ahead(&p, link->actor.shape.rot.y + 0x8000 + (s16)(Math_SinS((s16)(sLimbs.frames * 0x900 - i * 0x2200)) * 0x2800), 11.f, -6.f);
        K3_Beam(&p, &q, 0.6f, 0xf0e8d0ff);
        K3_Frame(&f, &q, 0, link->actor.shape.rot.y, (s16)(Math_SinS((s16)(sLimbs.frames * 0x900 - i * 0x2200)) * 0x2000), 1.f);
        K3_Model(K3M_KITE_BOW, &f, kPackColors[i]);
        p = q;
    }
    /* The string sags a little */
    end = sLimbs.flyer->focus.pos;
    p = link->bodyPartsPos[BP_WAIST];
    pos = p;
    for (int i = 1; i <= STRING_PARTS; ++i)
    {
        t = (f32)i / STRING_PARTS;
        q.x = pos.x + (end.x - pos.x) * t;
        q.y = pos.y + (end.y - pos.y) * t - 40.f * t * (1.f - t);
        q.z = pos.z + (end.z - pos.z) * t;
        K3_Beam(&p, &q, 0.5f, 0xfff8e8ff);
        p = q;
    }
}

/*
 * Back to Back
 */
static void Limbs_Back(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f to;
    f32 pull;

    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    a = sLimbs.other;
    if (!a || !Brawl_EnemyOk(play, a))
    {
        sLimbs.other = Brawl_NearestEnemy(play, &link->actor.world.pos, 1500.f);
        if (!sLimbs.other)
            return;
        a = sLimbs.other;
        Pack_Note(play, "Stuck!", 0xffc060ff);
        PlaySound(NA_SE_EN_AWA_BOUND);
        PlaySound(NA_SE_EN_FLOORMASTER_SM_STICK);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
    }
    /* It wants to go somewhere too, and is as strong as he is */
    if (sLimbs.frames % (2 * FPS) == 0)
        sLimbs.otherYaw = (s16)Pack_Rand(0x10000);
    pull = 3.8f + 1.6f * Math_SinS((s16)(sLimbs.frames * 0x500));
    if (gPackEv.ground)
        Pack_Push(Math_SinS(sLimbs.otherYaw) * pull, Math_CosS(sLimbs.otherYaw) * pull);
    if (LINK_SPEED(link) > 4.2f)
        LINK_SPEED(link) = 4.2f;
    to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -(12.f * THICK + Wild_Clamp(a->colChkInfo.cylRadius * 0.6f, 6.f, 30.f)), 0.f);
    a->world.pos = to;
    a->velocity.y = 0.f;
    a->shape.rot.y = a->world.rot.y = link->actor.shape.rot.y + 0x8000;
    /* It can't reach him there */
    if (Brawl_HitPending(link) && link->cylinder.base.ac == a)
        Brawl_CancelHit(link);
}

static void Limbs_DrawBack(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 deep;

    if (!sLimbs.other || !Brawl_EnemyOk(play, sLimbs.other))
        return;
    deep = 12.f * THICK + Wild_Clamp(sLimbs.other->colChkInfo.cylRadius * 0.6f, 6.f, 30.f);
    K3_Begin(play, 0);
    for (int i = 0; i < 3; ++i)
    {
        pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -deep * 0.5f, (19.f + i * 3.4f) * THICK);
        K3_Frame(&f, &pos, (s16)(0x180 - i * 0x140), link->actor.shape.rot.y, (s16)(i * 0x200 - 0x200), 1.f);
        K3_ModelR(K3M_ROPE_LOOP, &f, 0.f, 0.f, 0.f, 0, 0, 0, THICK * 0.95f, 1.f, (deep * 0.5f + 7.f * THICK) * 0.1f, 0);
    }
}

/*
 * Stop Hitting Yourself
 */
static void Limbs_SlapSelf(PlayState* play, Player* link)
{
    s16 hurt;

    if (!gChaosState.ctrl || !Pack_Standing(link) || LINK_SPEED(link) > 1.f || link->meleeWeaponState || link->heldActor || (link->stateFlags1 & P1_SHIELDING))
    {
        if (sLimbs.still)
            sLimbs.still--;
        sLimbs.slap = 0;
        if (!sLimbs.still)
            sLimbs.slaps = 0;
        return;
    }
    if (sLimbs.still < FPS)
        sLimbs.still++;
    if (sLimbs.still < FPS)
        return;
    if (++sLimbs.slap < SLAP_EVERY)
        return;
    /* Slap! */
    sLimbs.slap = 1;
    if (sLimbs.slaps < 8)
        sLimbs.slaps++;
    hurt = sLimbs.slaps < 3 ? 0 : sLimbs.slaps < 5 ? QUARTER_HEART : sLimbs.slaps < 7 ? HALF_HEART : ONE_HEART;
    if (hurt && gSave.info.playerData.health > hurt + QUARTER_HEART)
        Pack_SetHealth(gSave.info.playerData.health - hurt);
    if (sLimbs.slaps == 3)
        Pack_Note(play, "Stop that!", 0xffb080ff);
    PlaySound(NA_SE_IT_HAND_CLAP);
    PlaySound(sLimbs.slaps < 5 ? NA_SE_PL_BODY_HIT : SFX_STRIKE);
    if (sLimbs.slaps & 1)
        Pack_Voice(link, VOICE_DAMAGE);
    Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 2 + sLimbs.slaps, 3.f + sLimbs.slaps * 0.4f, 0xffe060ff);
}

static void Limbs_SlapLimb(int limb, Vec3s* rot)
{
    f32 k;
    s16 jerk;

    if (!sLimbs.slap)
        return;
    /* Far out, then across his face */
    k = Math_SinS((s16)(sLimbs.slap * (0x8000 / SLAP_EVERY)));
    jerk = sLimbs.slap < 6 ? (s16)((6 - sLimbs.slap) * (0x100 + sLimbs.slaps * 0x50)) : 0;
    switch (limb)
    {
    case LIMB_HEAD:
        rot->x += jerk;
        rot->y -= jerk;
        break;
    case LIMB_R_SHOULDER:
        rot->x = 0;
        rot->y = (s16)(0x0800 + k * -0x3000);
        rot->z = 0x3800;
        break;
    case LIMB_R_FOREARM:
        rot->x = 0;
        rot->y = (s16)(0x1800 - k * 0x2000);
        rot->z = (s16)(0x6400 - k * 0x2800);
        break;
    }
}

/*
 * The hooks
 */
static int Limbs_CanPick(PlayState* play, int effect)
{
    u8 cat;

    switch (effect)
    {
    case CHAOS_KITE_LINK:
        return Limbs_FindFlyer(play, GET_PLAYER(play), &cat) != NULL;
    case CHAOS_BACK_TO_BACK:
        return Brawl_NearestEnemy(play, &GET_PLAYER(play)->actor.world.pos, 1500.f) != NULL;
    }
    return 1;
}

static void Limbs_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BUBBLEGUM:
        sLimbs.blow = sLimbs.lift = sLimbs.glue = 0;
        break;
    case CHAOS_HOT_SAUCE:
        sLimbs.runYaw = GET_PLAYER(play)->actor.shape.rot.y;
        Pack_Voice(GET_PLAYER(play), VOICE_FALL);
        break;
    case CHAOS_GIANT_HANDS:
        memset(sLimbs.flat, 0, sizeof(sLimbs.flat));
        break;
    case CHAOS_SUNBURN:
        sLimbs.ouch = FPS;
        break;
    case CHAOS_RUBBER_ARM:
        sLimbs.arm = ARM_NONE;
        sLimbs.reach = 0.f;
        break;
    case CHAOS_GOTTA_GO:
        sLimbs.need = sLimbs.relief = 0;
        break;
    case CHAOS_KITE_LINK:
        sLimbs.flyer = NULL;
        sLimbs.kiteSwing = 0;
        break;
    case CHAOS_BACK_TO_BACK:
        sLimbs.other = NULL;
        break;
    case CHAOS_STOP_HITTING_YOURSELF:
        sLimbs.still = sLimbs.slap = sLimbs.slaps = 0;
        break;
    }
}

static void Limbs_NewScene(void)
{
    memset(sLimbs.flat, 0, sizeof(sLimbs.flat));
    sLimbs.swaps.count = 0;
    sLimbs.flyer = sLimbs.other = NULL;
    sLimbs.lift = sLimbs.arm = sLimbs.headSet = sLimbs.handSet = 0;
    sLimbs.reach = 0.f;
}

static void Limbs_Update(PlayState* play, Player* link)
{
    sLimbs.frames++;
    if (Limbs_On(CHAOS_BUBBLEGUM))
        Limbs_Gum(play, link);
    if (Limbs_On(CHAOS_HOT_SAUCE))
        Limbs_Hot(play, link);
    if (Limbs_On(CHAOS_GIANT_HANDS))
        Limbs_Hands(play, link);
    if (Limbs_On(CHAOS_SUNBURN))
        Limbs_Burnt(play, link);
    if (Limbs_On(CHAOS_RUBBER_ARM))
        Limbs_Rubber(play, link);
    if (Limbs_On(CHAOS_GOTTA_GO))
        Limbs_Go(play, link);
    if (Limbs_On(CHAOS_KITE_LINK))
        Limbs_Kite(play, link);
    if (Limbs_On(CHAOS_BACK_TO_BACK))
        Limbs_Back(play, link);
    if (Limbs_On(CHAOS_STOP_HITTING_YOURSELF))
        Limbs_SlapSelf(play, link);
}

static void Limbs_PreDraw(PlayState* play)
{
    if (!Limbs_On(CHAOS_GIANT_HANDS))
        return;
    for (int i = 0; i < FLATS; ++i)
    {
        if (sLimbs.flat[i].left && Brawl_EnemyOk(play, sLimbs.flat[i].actor))
            Wild_Swap(&sLimbs.swaps, sLimbs.flat[i].actor, Limbs_FlatDraw);
    }
}

static void Limbs_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sLimbs.swaps);
}

static void Limbs_LinkMatrix(Actor* link, PlayState* play)
{
    Wild_LimbsBegin(&sLimbs.limbs);
    sLimbs.headSet = sLimbs.handSet = 0;
    if (Limbs_On(CHAOS_GOTTA_GO) && !sLimbs.relief)
        Matrix_Translate(0.f, fabsf(Math_SinS((s16)(sLimbs.frames * 0xb00))) * 260.f * sLimbs.need / GO_FRAMES, 0.f, MTXMODE_APPLY);
    if (Limbs_On(CHAOS_KITE_LINK) && sLimbs.flyer)
    {
        Matrix_Translate(0.f, 2300.f * THICK, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(0x0c00, MTXMODE_APPLY);
        Matrix_RotateZS((s16)(Math_SinS((s16)(sLimbs.frames * 0x600)) * 0x500), MTXMODE_APPLY);
        Matrix_Translate(0.f, -2300.f * THICK, 0.f, MTXMODE_APPLY);
    }
}

static void Limbs_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    static Vec3f kNone = { 0.f, 0.f, 0.f };
    static Vec3f kWrist = { 520.f, 0.f, 0.f };
    Player* link;
    MtxF m;
    int side;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;
    link = GET_PLAYER(play);
    side = limbIndex == LIMB_L_THIGH || limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_L_FOREARM ? 1 : -1;
    Wild_LimbEnter(&sLimbs.limbs, limbIndex);
    if (limbIndex == LIMB_HEAD)
        sLimbs.headSet = Pack_HeadFrame(link, &sLimbs.head, pos, rot);
    if (Limbs_On(CHAOS_GOTTA_GO))
        Limbs_GoLimb(limbIndex, rot);
    if (Limbs_On(CHAOS_STOP_HITTING_YOURSELF))
        Limbs_SlapLimb(limbIndex, rot);
    if (Limbs_On(CHAOS_KITE_LINK) && sLimbs.flyer)
    {
        /* Tied to its cross */
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = -side * 0x3a00;
            rot->z = 0x800;
        }
        else if (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM)
            rot->x = rot->y = rot->z = 0;
        else if (limbIndex == LIMB_L_THIGH || limbIndex == LIMB_R_THIGH)
        {
            rot->x = 0;
            rot->y = side * -0x500;
            rot->z = (s16)(Math_SinS((s16)(sLimbs.frames * 0xa00 + side * 0x4000)) * 0x700);
        }
    }
    if (Limbs_On(CHAOS_GIANT_HANDS))
    {
        if (!link->meleeWeaponState && (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER))
        {
            /* Hanging, a little out so that they clear his feet */
            rot->x = 0;
            rot->y = -side * 0xc00;
            rot->z = (s16)(0x7c00 + side * Math_SinS((s16)(sLimbs.frames * 0x900)) * (LINK_SPEED(link) > 0.5f ? 0x600 : 0));
        }
        else if (!link->meleeWeaponState && (limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM))
            rot->x = rot->y = rot->z = 0;
        else if (limbIndex == LIMB_L_HAND || limbIndex == LIMB_R_HAND)
        {
            if (limbIndex == LIMB_L_HAND)
                Gear_EmptyHand(link, dList);
            else
                Gear_EmptyRightHand(link, dList);
            Wild_LimbScale(&sLimbs.limbs, limbIndex, pos, rot, 4.2f, 4.2f, 4.2f);
        }
        return;
    }
    if (Limbs_On(CHAOS_RUBBER_ARM) && sLimbs.arm)
    {
        if (limbIndex == LIMB_L_SHOULDER)
        {
            rot->x = 0;
            rot->y = 0;
            rot->z = 0x4000;
        }
        else if (limbIndex == LIMB_L_FOREARM)
        {
            rot->x = rot->y = rot->z = 0;
            K3_LimbFrame(&m, pos, rot);
            Matrix_Push();
            Matrix_Put(&m);
            Matrix_MultVec3f(&kWrist, &sLimbs.elbow);
            Matrix_Pop();
        }
        else if (limbIndex == LIMB_L_HAND)
        {
            /* His hand, that far away */
            rot->x = rot->y = rot->z = 0;
            Matrix_Get(&m);
            m.xw += Math_SinS(sLimbs.armYaw) * sLimbs.reach;
            m.zw += Math_CosS(sLimbs.armYaw) * sLimbs.reach;
            Matrix_Put(&m);
            Matrix_Push();
            Matrix_TranslateRotateZYX(pos, rot);
            Matrix_MultVec3f(&kNone, &sLimbs.hand);
            Matrix_Pop();
            sLimbs.handSet = 1;
        }
    }
}

static void Limbs_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    if (Limbs_On(CHAOS_BUBBLEGUM))
        Limbs_DrawGum(play);
    if (Limbs_On(CHAOS_HOT_SAUCE) && sLimbs.headSet)
    {
        K3_Begin(play, 0);
        K3_ModelR(K3M_HOT_TONGUE, &sLimbs.head, 0.f, 0.f, 0.f, (s16)(Math_SinS((s16)(sLimbs.frames * 0x1500)) * 0x400), 0, 0, 1.f, 1.f, 1.f, 0);
    }
    if (Limbs_On(CHAOS_RUBBER_ARM))
        Limbs_DrawArm(play);
    if (Limbs_On(CHAOS_KITE_LINK))
        Limbs_DrawKite(play, link);
    if (Limbs_On(CHAOS_BACK_TO_BACK))
        Limbs_DrawBack(play, link);
}

const ChaosPart kZanyLimbs = {
    .canPick    = Limbs_CanPick,
    .start      = Limbs_Start,
    .update     = Limbs_Update,
    .newScene   = Limbs_NewScene,
    .preDraw    = Limbs_PreDraw,
    .postDraw   = Limbs_PostDraw,
    .linkMatrix = Limbs_LinkMatrix,
    .limb       = Limbs_Limb,
    .drawWorld  = Limbs_DrawWorld,
};
