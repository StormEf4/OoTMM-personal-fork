/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * Link's weapons and items. Fish Slap, Flail, Stuck Sword, Healing Blade, Ride
 * the Arrow, Endless Pots, Bomb Garden, Shield Throw and Laser Eyes.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define FLAIL_REACH     88.f            /* How far out the sword's middle is */
#define FLAIL_STEP      0x0e00
#define FLAIL_LINKS     9
#define TUGS            9               /* Stuck Sword: how often B */
#define RIDE_SPEED      31.f
#define POT_SPEED       13.f
#define POT_WAIT        12              /* Until the next one has dropped */
#define FLOWERS         9               /* Bomb Garden */
#define FLOWER_GAP      62.f
#define RIPE            (5 * FPS / 2)
#define SHIELD_SPEED    24.f
#define SHIELD_HITS     6
#define SHIELD_RANGE    420.f
#define BEAM            620.f           /* Laser Eyes */
#define BURNS           6
#define SFX_TWANG       NA_SE_EV_KAKASHI_SWING
#define SFX_WET         NA_SE_PL_BODY_HIT
#define SFX_BEAM        SFX_LOOP(0x28b2)

#if defined(GAME_OOT)
# define A_DO_ACTION(play)  ((play)->interfaceCtx.unk_1ee)
# define LOCKED_ON(link)    ((link)->focusActor)
# define ITEM_SHOT(x)       ITEM_OOT_##x
#else
# define A_DO_ACTION(play)  ((play)->interfaceCtx.aButtonDoAction)
# define LOCKED_ON(link)    ((link)->lockOnActor)
# define ITEM_SHOT(x)       ITEM_MM_##x
#endif

typedef struct
{
    Vec3f   pos;
    u8      stage;              /* 0 none, 1 growing, 2 a real bomb lies on it, 3 withering */
    u8      age;
    s16     yaw;
    Actor*  bomb;
}
GearFlower;

static struct
{
    u16         frames;
    /* His sword's model this frame (Flail) */
    void*       swordObj;
    u32         swordDl;
    f32         swordHalf;
    u8          swordOk;
    /* His hands and his head, from the limb hook */
    MtxF        hand;
    MtxF        head;
    u8          handSet;
    u8          headSet;
    /* Fish Slap */
    u8          flop;           /* Frames it still flops harder */
    /* Flail */
    s16         whirl;
    /* Stuck Sword */
    u8          stuck;          /* 1: in an enemy, 2: in a wall */
    u8          tugs;
    u8          tug;            /* Frames since the last pull */
    u8          stuckWait;
    u16         stuckAge;
    Actor*      stuckIn;
    /* Healing Blade */
    u8          healGlow;
    /* Ride the Arrow */
    u8          ride;           /* Frames of it so far, 0: not riding */
    s16         rideKind;
    Vec3f       ridePos;
    Vec3f       rideDir;
    /* Endless Pots */
    u8          potIn;          /* Frames until it is in his hands, 0: it is */
    u8          potOut;         /* One flies */
    u8          potAge;
    Vec3f       potPos;
    Vec3f       potVel;
    /* Bomb Garden */
    GearFlower  flowers[FLOWERS];
    Vec3f       lastFlower;
    u8          flowerSet;
    /* Shield Throw */
    u8          shield;         /* 0: his, 1: on its way, 2: coming back */
    u8          shieldHits;
    u8          shieldAge;
    Vec3f       shieldPos;
    Vec3f       shieldDir;
    Actor*      shieldAt;
    Actor*      shieldLast;
    u8          shieldHid;      /* Taken off him for the drawing */
    s8          keptShield;
    u8          keptEquip;
    u8          keptSword;
    /* Laser Eyes */
    u8          laser;
    u8          burnt[BURNS];
    Actor*      burning[BURNS];
    Vec3f       laserEnd;
}
sGear;

static int Gear_On(int effect)
{
    return Pack_Running(effect);
}

static int Gear_Holds(Player* link)
{
#if defined(GAME_OOT)
    return link->leftHandType >= PLAYER_MODELTYPE_LH_SWORD && link->leftHandType <= PLAYER_MODELTYPE_LH_BGS;
#else
    return link->transformation == MM_PLAYER_FORM_HUMAN && (link->leftHandType == PLAYER_MODELTYPE_LH_ONE_HAND_SWORD || link->leftHandType == PLAYER_MODELTYPE_LH_TWO_HAND_SWORD);
#endif
}

static int Gear_LinkArrow(Actor* a)
{
    if (a->id != ACTOR_EN_ARROW || a->parent || !a->update || a->speed <= 0.f || Brawl_IsMine(a))
        return 0;
    return (a->params >= 0 && a->params <= 5) || a->params == ARROW_SEEDS;
}

/* Somebody got in the way */
static void Gear_Ow(PlayState* play, Actor* a, s16 yaw, f32 dist, const char* text)
{
    Vec3f pos;

    pos = a->focus.pos;
    pos.y += 14.f;
    Brawl_Knock(a, yaw, dist);
    Brawl_HitMark(play, HITMARK_WHITE, &a->focus.pos);
    Pack_FloatText(&pos, text, 0xffffffff, 1);
    PlaySound(NA_SE_PL_BODY_HIT);
}

/*
 * Fish Slap
 */
static void Gear_Fish(PlayState* play, Player* link)
{
    Actor* a;
    s16 yaw;

    if (sGear.flop)
        sGear.flop--;
    if (gPackEv.swung)
    {
        sGear.flop = 16;
        PlaySound(NA_SE_EN_AWA_BOUND);
    }
    if (link->meleeWeaponState)
    {
        EACH_ACTOR(e, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(e) && e->colChkInfo.damage > 1)
                e->colChkInfo.damage = (e->colChkInfo.damage + 1) / 2;
        }
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || !gPackEv.swordHit[i])
            continue;
        yaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
        Brawl_Knock(a, yaw, 560.f);
        PlaySound(SFX_WET);
        PlaySound(NA_SE_IT_LASH);
        Pack_FloatText(&a->focus.pos, "SLAP!", 0x90e0ffff, 1);
        Pack_Burst(&a->focus.pos, PART_CONFETTI, 8, 5.f, 0xa0d8ffff);
        sGear.flop = 20;
    }
}

static void Gear_DrawFish(PlayState* play)
{
    MtxF f;
    f32 k;
    s16 a;
    s16 b;

    k = sGear.flop ? 1.f + sGear.flop * 0.12f : 1.f;
    a = (s16)(Math_SinS((s16)(sGear.frames * (sGear.flop ? 0x2600 : 0xb00))) * 0x380 * k);
    b = (s16)(Math_SinS((s16)(sGear.frames * (sGear.flop ? 0x2600 : 0xb00) - 0x3000)) * 0x700 * k);
    K3_Begin(play, 0);
    K3_ModelR(K3M_FISH_TAIL, &sGear.hand, 350.f, 350.f, 0.f, 0, a, -0x300, 100.f, 100.f, 100.f, 0);
    Matrix_Push();
    Matrix_Put(&sGear.hand);
    Matrix_Translate(350.f, 350.f, 0.f, MTXMODE_APPLY);
    Matrix_RotateYS(a, MTXMODE_APPLY);
    Matrix_RotateZS(-0x300, MTXMODE_APPLY);
    Matrix_Translate(2000.f, 0.f, 0.f, MTXMODE_APPLY);
    Matrix_RotateYS(b, MTXMODE_APPLY);
    Matrix_RotateZS((s16)(-0x300 - b / 3), MTXMODE_APPLY);
    Matrix_Scale(100.f, 100.f, 100.f, MTXMODE_APPLY);
    Matrix_Get(&f);
    Matrix_Pop();
    K3_Model(K3M_FISH_FRONT, &f, 0);
}

/*
 * Flail
 */
static void Gear_Flail(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Input* input;
    f32 d;
    f32 y;
    u16 gone;
    s16 yaw;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    Brawl_Release(input, B_BUTTON);
    sGear.whirl += FLAIL_STEP;
    if ((u16)sGear.whirl < FLAIL_STEP)
        PlaySound(SFX_SWING);
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || a == link->heldActor || (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a)))
                continue;
            d = Wild_DistXZ(&a->world.pos, &link->actor.world.pos);
            y = a->world.pos.y - link->actor.world.pos.y;
            if (d > FLAIL_REACH + 32.f || y > 60.f || y < -50.f)
                continue;
            /* The blade went past it since the last frame */
            yaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
            gone = (u16)(sGear.whirl - yaw);
            if (gone >= FLAIL_STEP)
                continue;
            if (c == 2)
            {
                Gear_Ow(play, a, yaw, 45.f, "OW!");
                continue;
            }
            Wild_Hit(play, a);
            PlaySound(SFX_STRIKE);
            if (c == 0)
                Brawl_Knock(a, yaw, 60.f);
        }
    }
}

static void Gear_DrawFlail(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hand;
    Vec3f at;
    Vec3f p;
    f32 t;
    f32 high;
    s16 pitch;

    hand = link->bodyPartsPos[BP_L_HAND];
    high = 30.f + 6.f * Math_SinS((s16)(sGear.frames * 0x500));
    at = Wild_Ahead(&link->actor.world.pos, sGear.whirl, FLAIL_REACH - 20.f, high);
    pitch = -Math_Vec3f_Pitch(&hand, &at);
    K3_Begin(play, 0);
    for (int i = 0; i < FLAIL_LINKS; ++i)
    {
        t = (i + 0.5f) / FLAIL_LINKS;
        p.x = hand.x + (at.x - hand.x) * t;
        p.y = hand.y + (at.y - hand.y) * t;
        p.z = hand.z + (at.z - hand.z) * t;
        K3_Frame(&f, &p, pitch, Wild_Yaw(&hand, &at), (i & 1) ? 0x4000 : 0, Wild_Dist(&hand, &at) / FLAIL_LINKS / 4.6f);
        K3_Model(K3M_CHAIN_LINK, &f, 0);
    }
    if (sGear.swordOk)
    {
        /* Its hilt on the chain, its blade out: +x of the model is +z of the way out turned by a quarter */
        at = Wild_Ahead(&at, sGear.whirl, sGear.swordHalf * 0.01f, 0.f);
        K3_Frame(&f, &at, 0, sGear.whirl - 0x4000, (s16)(sGear.frames * 0x300), 0.01f);
        Gear_DrawSword(play, &f, sGear.swordObj, sGear.swordDl, sGear.swordHalf);
        return;
    }
    at = Wild_Ahead(&at, sGear.whirl, 10.f, 0.f);
    K3_Frame(&f, &at, pitch, sGear.whirl, 0, 1.4f);
    K3_Model(K3M_IRON_BALL, &f, 0);
}

/*
 * Stuck Sword
 */
static void Gear_Loose(PlayState* play, Player* link)
{
    Vec3f pos;

    sGear.stuck = 0;
    sGear.stuckWait = FPS;
    pos = link->bodyPartsPos[BP_L_HAND];
    PlaySound(SFX_TWANG);
    PlaySound(NA_SE_IT_SWORD_PICKOUT);
    Pack_Burst(&pos, PART_STAR, 8, 4.f, 0xffe880ff);
    ChaosBase_Fling(link->actor.shape.rot.y + 0x8000, 7.f, 6);
}

static void Gear_Stuck(PlayState* play, Player* link)
{
    Input* input;
    Vec3f from;
    Vec3f tip;
    Actor* a;
    f32 d;
    s16 yaw;

    if (sGear.stuckWait)
        sGear.stuckWait--;
    if (sGear.tug)
        sGear.tug--;
    if (!sGear.stuck)
    {
        if (!gChaosState.ctrl || sGear.stuckWait)
            return;
        for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        {
            a = gPackEv.hitEnemy[i];
            if (!a || !gPackEv.swordHit[i] || !Pack_LiveEnemy(a))
                continue;
            sGear.stuck = 1;
            sGear.stuckIn = a;
            break;
        }
        if (!sGear.stuck && link->meleeWeaponState && Gear_Holds(link))
        {
            /* A wall between his shoulder and the tip */
            from = link->actor.world.pos;
            from.y += 10.f;
            tip = Wild_Ahead(&from, link->actor.shape.rot.y, 52.f, 0.f);
            if (Brawl_Blocked(play, &from, &tip))
                sGear.stuck = 2;
        }
        if (!sGear.stuck)
            return;
        sGear.tugs = TUGS;
        sGear.stuckAge = 0;
        PlaySound(SFX_STRIKE);
        PlaySound(NA_SE_IT_SHIELD_BOUND);
        Pack_FloatText(&link->bodyPartsPos[BP_L_HAND], "STUCK!", 0xffb040ff, 1);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    /* Hit, or nothing left to be stuck in */
    if (gPackEv.hit || (sGear.stuck == 1 && !Brawl_EnemyOk(play, sGear.stuckIn)) || ++sGear.stuckAge > 8 * FPS)
    {
        Gear_Loose(play, link);
        return;
    }
    input = Wild_Input(play);
    if (input->press.button & B_BUTTON)
    {
        sGear.tug = 5;
        PlaySound(SFX_TICK);
        if (!--sGear.tugs)
        {
            Brawl_BlockInput(input);
            Gear_Loose(play, link);
            return;
        }
    }
    Brawl_BlockInput(input);
    LINK_SPEED(link) = 0.f;
    if (sGear.stuck == 2)
        return;
    /* Where it goes, he goes */
    yaw = Wild_Yaw(&link->actor.world.pos, &sGear.stuckIn->world.pos);
    Brawl_Turn(link, yaw);
    d = Wild_DistXZ(&link->actor.world.pos, &sGear.stuckIn->world.pos);
    if (d > 52.f)
        Brawl_Push(link, yaw, Wild_Clamp((d - 52.f) * 0.5f, 0.f, 16.f));
}

static void Gear_DrawStuckHud(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 s;

    pos = link->actor.focus.pos;
    pos.y += 30.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    s = (sGear.frames & 4) ? 26.f : 20.f;
    Art_Text(dl, (int)(x - s * 0.5f), (int)(y - s), ART_B, 0xffffffff, s, ART_SHADOW);
    Art_Bar(dl, (int)x - 22, (int)y + 4, 44, 6, (f32)(TUGS - sGear.tugs) / TUGS, 0xffb040ff);
}

/*
 * Healing Blade
 */
static void Gear_Heals(PlayState* play, Player* link)
{
    Vec3f pos;

    if (sGear.healGlow)
        sGear.healGlow--;
    if (!link->meleeWeaponState)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
            continue;
        a->colChkInfo.damage = 0;
        if (a->colChkInfo.health < 200)
            a->colChkInfo.health += 2;
        sGear.healGlow = FPS;
        pos = a->focus.pos;
        pos.y += 16.f;
        Pack_FloatText(&pos, "+HP", 0x70ff80ff, 1);
        Pack_Burst(&a->focus.pos, PART_HEART, 6, 3.f, 0x80ff90ff);
        Actor_SetColorFilter(a, COLOR_BLUE, 160, 0, 12);
        PlaySound(SFX_HEAL);
    }
}

static void Gear_DrawHeals(PlayState* play, Player* link)
{
    Vec3f a;
    Vec3f b;
    Vec3f p;

    if (!sGear.handSet)
        return;
    Matrix_Push();
    Matrix_Put(&sGear.hand);
    b.x = 800.f;
    b.y = 350.f;
    b.z = 0.f;
    Matrix_MultVec3f(&b, &a);
    b.x = 3000.f;
    Matrix_MultVec3f(&b, &p);
    Matrix_Pop();
    b = p;
    K3_Begin(play, 1);
    for (int i = 0; i < 4; ++i)
    {
        p.x = a.x + (b.x - a.x) * i / 3.f;
        p.y = a.y + (b.y - a.y) * i / 3.f;
        p.z = a.z + (b.z - a.z) * i / 3.f;
        K3_Halo(&p, 26.f + 5.f * Math_SinS((s16)(sGear.frames * 0x900 + i * 0x2000)), sGear.healGlow ? 0x80ffa0c0 : 0x40ff7070);
    }
    if (sGear.frames % 5 == 0)
    {
        a.x = a.z = 0.f;
        a.y = 1.f;
        Pack_Particle(&b, &a, PART_STAR, 12, 0x90ffa0ff);
    }
}

/*
 * Ride the Arrow
 */
static void Gear_Ride(PlayState* play, Player* link)
{
    Actor* next;
    Vec3f to;
    Vec3f vel;
    f32 c;
    f32 y;
    s16 yaw;

    if (!gChaosState.ctrl)
    {
        sGear.ride = 0;
        return;
    }
    if (!sGear.ride)
    {
        for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = next)
        {
            next = a->next;
            if (!Gear_LinkArrow(a) || (link->stateFlags1 & P1_WATER))
                continue;
            c = Math_CosS(a->world.rot.x);
            sGear.rideDir.x = c * Math_SinS(a->world.rot.y);
            sGear.rideDir.y = Math_SinS(a->world.rot.x);
            sGear.rideDir.z = c * Math_CosS(a->world.rot.y);
            sGear.ridePos = a->world.pos;
            sGear.rideKind = a->params == ARROW_SEEDS ? ARROW_SEEDS : a->params;
            sGear.ride = 1;
            Actor_Kill(a);
            PlaySound(SFX_SKIP);
            Pack_Voice(link, VOICE_FALL);
            Pack_Burst(&sGear.ridePos, PART_SMOKE, 8, 4.f, 0xf0f0f0c0);
            break;
        }
        if (!sGear.ride)
            return;
    }
    sGear.ride++;
    if (sGear.ride > 14)
        sGear.rideDir.y -= 0.03f;
    to.x = sGear.ridePos.x + sGear.rideDir.x * RIDE_SPEED;
    to.y = sGear.ridePos.y + sGear.rideDir.y * RIDE_SPEED;
    to.z = sGear.ridePos.z + sGear.rideDir.z * RIDE_SPEED;
    yaw = Wild_Way(sGear.rideDir.x, sGear.rideDir.z);
    y = Brawl_FloorAt(play, &to, 25.f);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || Wild_Dist(&a->focus.pos, &to) > 42.f)
            continue;
        /* Into it */
        Brawl_ShootAt(play, a, 30.f, sGear.rideKind == ARROW_SEEDS ? ARROW_PLAIN : sGear.rideKind);
        Brawl_Knock(a, yaw, 120.f);
        sGear.ride = 250;
        break;
    }
    vel = sGear.ridePos;
    vel.y -= 20.f;          /* (Brawl_Blocked looks 20 above) */
    to.y -= 20.f;
    if (sGear.ride >= 240 || to.y + 20.f < y + 6.f || Brawl_Blocked(play, &vel, &to))
    {
        /* It lands, and so does he */
        sGear.ride = 0;
        ChaosBase_SafeFall();
        ChaosBase_Fling(yaw + 0x8000, 5.f, 6);
        link->actor.velocity.y = 5.f;
        PlaySound(SFX_THUD);
        PlaySound(NA_SE_PL_BODY_HIT);
        Pack_Voice(link, VOICE_DAMAGE);
        Pack_Burst(&sGear.ridePos, PART_STAR, 10, 4.f, 0xffe880ff);
        return;
    }
    to.y += 20.f;
    sGear.ridePos = to;
    link->actor.world.pos.x = to.x - sGear.rideDir.x * 46.f;
    link->actor.world.pos.y = to.y - sGear.rideDir.y * 46.f - 8.f;
    link->actor.world.pos.z = to.z - sGear.rideDir.z * 46.f;
    if (link->actor.world.pos.y < y)
        link->actor.world.pos.y = y;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    Brawl_Turn(link, yaw);
    Brawl_BlockInput(Wild_Input(play));
    ChaosBase_SafeFall();
    if (sGear.frames & 1)
    {
        vel.x = vel.y = vel.z = 0.f;
        Pack_Particle(&link->actor.world.pos, &vel, PART_SMOKE, 12, 0xffffff70);
    }
    if (sGear.ride % 8 == 0)
        PlaySound(SFX_SWING);
}

static void Gear_DrawRide(PlayState* play)
{
    MtxF f;
    f32 flat;

    flat = sqrtf(sGear.rideDir.x * sGear.rideDir.x + sGear.rideDir.z * sGear.rideDir.z);
    K3_Frame(&f, &sGear.ridePos, Wild_Way(-sGear.rideDir.y, flat), Wild_Way(sGear.rideDir.x, sGear.rideDir.z), (s16)(sGear.frames * 0x900), 1.f);
    K3_Begin(play, 0);
    if (sGear.rideKind == ARROW_SEEDS)
        K3_ModelR(K3M_BOULDER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.45f, 0.45f, 0.45f, 0);
    else
        K3_Model(K3M_BIG_ARROW, &f, 0);
    if (sGear.rideKind < ARROW_FIRE || sGear.rideKind > ARROW_ICE + 1)
        return;
    K3_Begin(play, 1);
    K3_Halo(&sGear.ridePos, 70.f, sGear.rideKind == ARROW_FIRE ? 0xff602090 : sGear.rideKind == ARROW_ICE ? 0x60c0ff90 : 0xffff9090);
}

/*
 * Endless Pots
 */
static void Gear_PotBreaks(PlayState* play)
{
    sGear.potOut = 0;
    PlaySound(NA_SE_EV_POT_BROKEN);
    Wild_Shards(&sGear.potPos, 14, 5.f, 0xc87840ff, 0x8c4820ff);
}

static void Gear_Pots(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Input* input;
    Vec3f to;
    int act;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    Brawl_Release(input, B_BUTTON);
    if (sGear.potIn && !--sGear.potIn)
    {
        PlaySound(NA_SE_EV_WOOD_HIT);
        Pack_Voice(link, VOICE_GROAN);
    }
    if (sGear.potOut)
    {
        to.x = sGear.potPos.x + sGear.potVel.x;
        to.y = sGear.potPos.y + sGear.potVel.y;
        to.z = sGear.potPos.z + sGear.potVel.z;
        sGear.potVel.y -= 1.f;
        if (++sGear.potAge > 3 * FPS)
            sGear.potOut = 0;
        else if (Brawl_Blocked(play, &sGear.potPos, &to) || Brawl_FloorAt(play, &to, 20.f) > to.y)
            Gear_PotBreaks(play);
        else
            sGear.potPos = to;
        for (int c = 0; c < (int)ARRAY_COUNT(kCats) && sGear.potOut; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (!a->draw || (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a)))
                    continue;
                to = a->world.pos;
                to.y += Wild_Middle(a);
                if (Wild_Dist(&to, &sGear.potPos) > 44.f)
                    continue;
                if (c == 2)
                    Gear_Ow(play, a, Wild_Way(sGear.potVel.x, sGear.potVel.z), 60.f, "OW!");
                else
                    Wild_Hit(play, a);
                Gear_PotBreaks(play);
                break;
            }
        }
    }
    if (sGear.potIn || !(input->press.button & A_BUTTON) || !Pack_Free(link))
        return;
    act = A_DO_ACTION(play);
    if (act != DO_ACTION_NONE && act != DO_ACTION_ATTACK && act != DO_ACTION_PUTAWAY && act != DO_ACTION_JUMP && act != DO_ACTION_THROW)
        return;
    Brawl_Release(input, A_BUTTON);
    sGear.potPos = link->actor.focus.pos;
    sGear.potPos.y += 14.f;
    sGear.potVel.x = Math_SinS(link->actor.shape.rot.y) * POT_SPEED;
    sGear.potVel.y = 3.5f;
    sGear.potVel.z = Math_CosS(link->actor.shape.rot.y) * POT_SPEED;
    sGear.potOut = 1;
    sGear.potAge = 0;
    sGear.potIn = POT_WAIT;
    PlaySound(SFX_SWING);
}

static void Gear_DrawPots(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    K3_Begin(play, 0);
    if (Wild_Visible(link))
    {
        pos = link->actor.focus.pos;
        pos.y += 9.f + sGear.potIn * 14.f;
        K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, (s16)(Math_SinS((s16)(sGear.frames * 0xa00)) * 0x200), 0.9f);
        K3_Model(K3M_CLAY_POT, &f, 0);
    }
    if (!sGear.potOut)
        return;
    K3_Frame(&f, &sGear.potPos, (s16)(sGear.potAge * 0xa00), Wild_Way(sGear.potVel.x, sGear.potVel.z), 0, 0.9f);
    K3_ModelR(K3M_CLAY_POT, &f, 0.f, -14.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
}

/*
 * Bomb Garden
 */
static void Gear_Garden(PlayState* play, Player* link)
{
    GearFlower* w;
    GearFlower* free;
    Actor* a;

    free = NULL;
    for (int i = 0; i < FLOWERS; ++i)
    {
        w = &sGear.flowers[i];
        if (!w->stage)
        {
            free = w;
            continue;
        }
        if (w->stage == 1)
        {
            if (++w->age < RIPE)
                continue;
            a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, w->pos.x, w->pos.y + 4.f, w->pos.z, 0, w->yaw, 0, 0);
            w->bomb = a;
            w->stage = a ? 2 : 3;
            w->age = 0;
            if (a)
                Brawl_Mine(a);
            continue;
        }
        if (w->stage == 2)
        {
            /* Picked, or gone off */
            if (Brawl_ActorOk(play, w->bomb, ACTORCAT_EXPLOSIVE) && Wild_Dist(&w->bomb->world.pos, &w->pos) < 26.f)
                continue;
            w->stage = 3;
            w->age = 0;
            continue;
        }
        if (++w->age > FPS)
            w->stage = 0;
    }
    if (!gChaosState.ctrl || !gPackEv.ground)
        return;
    if (!sGear.flowerSet)
    {
        sGear.lastFlower = link->actor.world.pos;
        sGear.flowerSet = 1;
    }
    if (!free || !Pack_Standing(link) || Wild_DistXZ(&sGear.lastFlower, &link->actor.world.pos) < FLOWER_GAP)
        return;
    free->pos = sGear.lastFlower;
    free->pos.y = Brawl_FloorAt(play, &free->pos, 60.f);
    sGear.lastFlower = link->actor.world.pos;
    if (fabsf(free->pos.y - link->actor.world.pos.y) > 80.f)
        return;
    free->stage = 1;
    free->age = 0;
    free->yaw = (s16)Pack_Rand(0x10000);
    PlaySound(NA_SE_EV_DIG_UP);
    Pack_Burst(&free->pos, PART_CONFETTI, 6, 2.5f, 0x60c040ff);
}

static void Gear_DrawGarden(PlayState* play)
{
    GearFlower* w;
    MtxF f;
    Vec3f pos;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < FLOWERS; ++i)
    {
        w = &sGear.flowers[i];
        if (!w->stage || Brawl_Outside(play, &w->pos, 60.f))
            continue;
        k = w->stage == 1 ? Wild_Clamp(w->age / 12.f, 0.05f, 1.f) : w->stage == 3 ? 1.f - w->age / (f32)(FPS + 1) : 1.f;
        K3_Frame(&f, &w->pos, 0, w->yaw, 0, k);
        K3_Model(K3M_BOMB_LEAVES, &f, 0);
        if (w->stage != 1 || w->age < 8)
            continue;
        /* The bomb swells, and trembles as it gets ripe */
        k = Wild_Clamp((w->age - 8) / (f32)(RIPE - 12), 0.f, 1.f);
        pos = w->pos;
        pos.y += 2.f + 10.f * k;
        if (w->age > RIPE - 12)
            k += 0.06f * Math_SinS((s16)(w->age * 0x4000));
        K3_Frame(&f, &pos, 0, w->yaw, 0, 0.15f + 0.95f * k);
        K3_Model(K3M_BOMB, &f, 0x5860a0ff);
        K3_Begin(play, 0);
    }
}

/*
 * Shield Throw
 */
static Actor* Gear_ShieldNext(PlayState* play)
{
    Actor* best;
    f32 range;
    f32 d;

    best = NULL;
    range = SHIELD_RANGE;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || a == sGear.shieldLast)
            continue;
        d = Wild_Dist(&a->focus.pos, &sGear.shieldPos);
        if (d < range)
        {
            range = d;
            best = a;
        }
    }
    return best;
}

static void Gear_Shield(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Vec3f a;
    Vec3f b;
    f32 d;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (!sGear.shield)
    {
        if (!(input->press.button & R_TRIG) || !link->currentShield || !Pack_Free(link) || !Wild_Visible(link))
        {
            /* (No blocking from a button held down after it came back) */
            return;
        }
        sGear.shield = 1;
        sGear.shieldHits = 0;
        sGear.shieldAge = 0;
        sGear.shieldLast = NULL;
        sGear.shieldPos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 26.f, 34.f);
        sGear.shieldDir.x = Math_SinS(link->actor.shape.rot.y);
        sGear.shieldDir.y = 0.f;
        sGear.shieldDir.z = Math_CosS(link->actor.shape.rot.y);
        sGear.shieldAt = NULL;
        EACH_ACTOR(e, play, ACTORCAT_ENEMY)
        {
            /* One in front of him first */
            if (!Pack_LiveEnemy(e) || Wild_Dist(&e->focus.pos, &link->actor.world.pos) > 520.f)
                continue;
            if (ABS((s16)(Wild_Yaw(&link->actor.world.pos, &e->world.pos) - link->actor.shape.rot.y)) < 0x1800
                && (!sGear.shieldAt || e->xzDistToPlayer < sGear.shieldAt->xzDistToPlayer))
                sGear.shieldAt = e;
        }
        PlaySound(SFX_SWING);
        PlaySound(NA_SE_IT_SHIELD_BOUND);
    }
    Brawl_Release(input, R_TRIG);
    sGear.shieldAge++;
    PlaySound(SFX_LOOP(NA_SE_IT_BOOMERANG_FLY));
    if (sGear.shield == 1)
    {
        if (sGear.shieldAt && !Brawl_EnemyOk(play, sGear.shieldAt))
            sGear.shieldAt = NULL;
        if (sGear.shieldAt)
        {
            to = sGear.shieldAt->world.pos;
            to.y += Wild_Middle(sGear.shieldAt);
            d = Wild_Dist(&to, &sGear.shieldPos);
            if (d < SHIELD_SPEED + 8.f)
            {
                /* CLANG, and on to the next one */
                Brawl_ShootAt(play, sGear.shieldAt, 30.f, ARROW_PLAIN);
                Brawl_HitMark(play, HITMARK_METAL, &to);
                Brawl_Knock(sGear.shieldAt, Wild_Way(sGear.shieldDir.x, sGear.shieldDir.z), 80.f);
                PlaySound(NA_SE_IT_SHIELD_BOUND);
                sGear.shieldPos = to;
                sGear.shieldLast = sGear.shieldAt;
                sGear.shieldAge = 0;
                sGear.shieldAt = ++sGear.shieldHits < SHIELD_HITS ? Gear_ShieldNext(play) : NULL;
                if (!sGear.shieldAt)
                    sGear.shield = 2;
                return;
            }
            sGear.shieldDir.x = (to.x - sGear.shieldPos.x) / d;
            sGear.shieldDir.y = (to.y - sGear.shieldPos.y) / d;
            sGear.shieldDir.z = (to.z - sGear.shieldPos.z) / d;
        }
        to.x = sGear.shieldPos.x + sGear.shieldDir.x * SHIELD_SPEED;
        to.y = sGear.shieldPos.y + sGear.shieldDir.y * SHIELD_SPEED;
        to.z = sGear.shieldPos.z + sGear.shieldDir.z * SHIELD_SPEED;
        a = sGear.shieldPos;
        b = to;
        a.y -= 20.f;
        b.y -= 20.f;
        if (Brawl_Blocked(play, &a, &b))
        {
            /* Off the wall: to an enemy if there is one, or back */
            PlaySound(NA_SE_IT_SHIELD_BOUND);
            Pack_Burst(&sGear.shieldPos, PART_STAR, 8, 5.f, 0xffe080ff);
            sGear.shieldAt = sGear.shieldAt ? NULL : Gear_ShieldNext(play);
            if (!sGear.shieldAt)
                sGear.shield = 2;
            sGear.shieldAge = 0;
            return;
        }
        sGear.shieldPos = to;
        if (sGear.shieldAge > 16 && !sGear.shieldAt)
        {
            sGear.shield = 2;
            sGear.shieldAge = 0;
        }
        else if (sGear.shieldAge > 2 * FPS)
            sGear.shield = 2;
        return;
    }
    /* Home, through anything */
    to = link->bodyPartsPos[BP_R_HAND];
    d = Wild_Dist(&to, &sGear.shieldPos);
    if (d < SHIELD_SPEED + 6.f || sGear.shieldAge > 4 * FPS)
    {
        sGear.shield = 0;
        PlaySound(NA_SE_IT_SWORD_PICKOUT);
        return;
    }
    sGear.shieldPos.x += (to.x - sGear.shieldPos.x) * SHIELD_SPEED / d;
    sGear.shieldPos.y += (to.y - sGear.shieldPos.y) * SHIELD_SPEED / d;
    sGear.shieldPos.z += (to.z - sGear.shieldPos.z) * SHIELD_SPEED / d;
}

static void Gear_DrawFlyingShield(PlayState* play, Player* link)
{
    void* obj;
    u32 dl;
    MtxF f;

    if (link->actor.objectSlot < 0)
        return;
    K3_Frame(&f, &sGear.shieldPos, 0x400, (s16)(sGear.frames * 0x2400), 0, 0.012f);
    /* (What he wears is read with his shield given back: see Gear_PreDraw) */
    if (!Gear_ShieldModel(link, &obj, &dl))
        return;
    Gear_DrawShield(play, &f, obj, dl, OBJ_SEGMENT(play, link->actor.objectSlot));
}

/*
 * Laser Eyes
 */
static void Gear_Laser(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Actor* first;
    Vec3f eye;
    Vec3f mid;
    Vec3f to;
    Vec3f dir;
    CollisionPoly* poly;
    s32 bgId;
    f32 d;
    f32 t;
    f32 best;
    int slot;

    for (int i = 0; i < BURNS; ++i)
    {
        if (sGear.burnt[i])
            sGear.burnt[i]--;
    }
    sGear.laser = 0;
    if (!gChaosState.ctrl || !(Wild_Input(play)->cur.button & Z_TRIG) || !Wild_Visible(link) || (link->stateFlags1 & P1_WATER))
        return;
    sGear.laser = 1;
    PlaySound(SFX_BEAM);
    eye = link->actor.focus.pos;
    /* Whom he looks at, or straight ahead (from behind him, its end shows over his cap) */
    if (LOCKED_ON(link) && LOCKED_ON(link)->update)
        to = LOCKED_ON(link)->focus.pos;
    else
        to = Wild_Ahead(&eye, link->actor.shape.rot.y, BEAM, -4.f);
    d = Wild_Dist(&eye, &to);
    if (d < 1.f)
        return;
    dir.x = (to.x - eye.x) / d;
    dir.y = (to.y - eye.y) / d;
    dir.z = (to.z - eye.z) / d;
    to.x = eye.x + dir.x * BEAM;
    to.y = eye.y + dir.y * BEAM;
    to.z = eye.z + dir.z * BEAM;
    if (BgCheck_EntityLineTest1(&play->colCtx, &eye, &to, &mid, &poly, 1, 1, 1, 1, &bgId))
        to = mid;
    /* The first thing in its way */
    best = Wild_Dist(&eye, &to);
    first = NULL;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || a == link->heldActor || (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) : !Pack_Person(a)))
                continue;
            mid = a->world.pos;
            mid.y += Wild_Middle(a);
            t = (mid.x - eye.x) * dir.x + (mid.y - eye.y) * dir.y + (mid.z - eye.z) * dir.z;
            if (t < 0.f || t > best)
                continue;
            mid.x -= eye.x + dir.x * t;
            mid.y = (mid.y - eye.y - dir.y * t) * 0.6f;
            mid.z -= eye.z + dir.z * t;
            if (mid.x * mid.x + mid.y * mid.y + mid.z * mid.z > 26.f * 26.f)
                continue;
            best = t;
            first = a;
        }
    }
    if (first)
    {
        to.x = eye.x + dir.x * best;
        to.y = eye.y + dir.y * best;
        to.z = eye.z + dir.z * best;
    }
    sGear.laserEnd = to;
    dir.x = Pack_RandF(-1.f, 1.f);
    dir.y = 2.f;
    dir.z = Pack_RandF(-1.f, 1.f);
    Pack_Particle(&to, &dir, (sGear.frames & 1) ? PART_FLAME : PART_SMOKE, 12, (sGear.frames & 1) ? 0xff7020ff : 0x606060c0);
    if (!first)
        return;
    slot = 0;
    for (int i = 0; i < BURNS; ++i)
    {
        if (sGear.burning[i] == first && sGear.burnt[i])
            return;
        if (sGear.burnt[i] < sGear.burnt[slot])
            slot = i;
    }
    sGear.burning[slot] = first;
    sGear.burnt[slot] = FPS * 3 / 4;
    Pack_Burst(&to, PART_FLAME, 8, 3.f, 0xff8030ff);
    PlaySound(SFX_IGNITE);
    if (first->category == ACTORCAT_NPC)
        Gear_Ow(play, first, link->actor.shape.rot.y, 40.f, "HOT!");
    else
    {
        Brawl_ShootAt(play, first, 30.f, first->category == ACTORCAT_ENEMY ? ARROW_FIRE : ARROW_PLAIN);
        Actor_SetColorFilter(first, COLOR_RED, 220, 0, 12);
    }
}

static void Gear_DrawLaser(PlayState* play)
{
    Vec3f in;
    Vec3f eyes[2];

    if (!sGear.headSet)
        return;
    Matrix_Push();
    Matrix_Put(&sGear.head);
    for (int i = 0; i < 2; ++i)
    {
        in.x = 740.f;
        in.y = -300.f;
        in.z = i ? -150.f : 150.f;
        Matrix_MultVec3f(&in, &eyes[i]);
    }
    Matrix_Pop();
    K3_Begin(play, 1);
    for (int i = 0; i < 2; ++i)
        K3_Halo(&eyes[i], sGear.laser ? 24.f : 7.f, 0xff2010d0);
    if (!sGear.laser)
        return;
    K3_Halo(&sGear.laserEnd, 60.f + (sGear.frames & 1) * 14.f, 0xff502090);
    K3_Glow(1);
    for (int i = 0; i < 2; ++i)
    {
        K3_Beam(&eyes[i], &sGear.laserEnd, 8.f, 0xff201040);
        K3_Beam(&eyes[i], &sGear.laserEnd, 3.6f, 0xff201070);
        K3_Beam(&eyes[i], &sGear.laserEnd, 1.5f, 0xffa090ff);
    }
}

/*
 * The hooks
 */
static int Gear_CanPick(PlayState* play, int effect)
{
    Player* link;
    u8 item;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_FISH_SLAP:
    case CHAOS_FLAIL:
    case CHAOS_STUCK_SWORD:
    case CHAOS_HEALING_BLADE:
        return Brawl_SwordOnB();
    case CHAOS_SHIELD_THROW:
        return link->currentShield != 0;
    case CHAOS_RIDE_THE_ARROW:
        for (int c = 1; c <= 3; ++c)
        {
            item = Brawl_CItem(c);
            if (item == ITEM_SHOT(BOW) || item == ITEM_SHOT(SLINGSHOT) || (item >= ITEM_SHOT(BOW_ARROW_FIRE) && item <= ITEM_SHOT(BOW_ARROW_LIGHT)))
                return 1;
        }
        return 0;
    }
    return 1;
}

static void Gear_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STUCK_SWORD:
        sGear.stuck = sGear.stuckWait = 0;
        break;
    case CHAOS_RIDE_THE_ARROW:
        sGear.ride = 0;
        break;
    case CHAOS_ENDLESS_POTS:
        sGear.potIn = POT_WAIT;
        sGear.potOut = 0;
        break;
    case CHAOS_BOMB_GARDEN:
        memset(sGear.flowers, 0, sizeof(sGear.flowers));
        sGear.flowerSet = 0;
        break;
    case CHAOS_SHIELD_THROW:
        sGear.shield = 0;
        break;
    }
}

static void Gear_NewScene(void)
{
    sGear.stuck = sGear.ride = sGear.potOut = sGear.shield = sGear.flowerSet = 0;
    memset(sGear.flowers, 0, sizeof(sGear.flowers));
    memset(sGear.burnt, 0, sizeof(sGear.burnt));
}

static void Gear_Update(PlayState* play, Player* link)
{
    sGear.frames++;
    if (Gear_On(CHAOS_FISH_SLAP))
        Gear_Fish(play, link);
    if (Gear_On(CHAOS_FLAIL))
        Gear_Flail(play, link);
    if (Gear_On(CHAOS_STUCK_SWORD))
        Gear_Stuck(play, link);
    if (Gear_On(CHAOS_HEALING_BLADE))
        Gear_Heals(play, link);
    if (Gear_On(CHAOS_RIDE_THE_ARROW))
        Gear_Ride(play, link);
    if (Gear_On(CHAOS_ENDLESS_POTS))
        Gear_Pots(play, link);
    if (Gear_On(CHAOS_BOMB_GARDEN))
        Gear_Garden(play, link);
    if (Gear_On(CHAOS_SHIELD_THROW))
        Gear_Shield(play, link);
    if (Gear_On(CHAOS_LASER_EYES))
        Gear_Laser(play, link);
}

/* His shield (and on the chain, his sword) gone from his back and his arm,
 * for the drawing alone */
static void Gear_PreDraw(PlayState* play)
{
    Player* link;

    sGear.handSet = sGear.headSet = 0;
    link = GET_PLAYER(play);
    if (!link)
        return;
    sGear.swordOk = Gear_On(CHAOS_FLAIL) && Gear_SwordModel(&sGear.swordObj, &sGear.swordDl, &sGear.swordHalf);
    sGear.shieldHid = 0;
    if (Gear_On(CHAOS_SHIELD_THROW) && sGear.shield)
    {
        sGear.shieldHid |= 1;
        sGear.keptShield = link->currentShield;
        link->currentShield = 0;
#if defined(GAME_OOT)
        sGear.keptEquip = gSave.info.equips.equipment.shields;
        gSave.info.equips.equipment.shields = 0;
#endif
    }
#if defined(GAME_OOT)
    if (sGear.swordOk)
    {
        sGear.shieldHid |= 2;
        sGear.keptSword = gSave.info.equips.equipment.swords;
        gSave.info.equips.equipment.swords = 0;
    }
#endif
}

static void Gear_GiveBack(Player* link)
{
    if (sGear.shieldHid & 1)
    {
        link->currentShield = sGear.keptShield;
#if defined(GAME_OOT)
        gSave.info.equips.equipment.shields = sGear.keptEquip;
#endif
    }
#if defined(GAME_OOT)
    if (sGear.shieldHid & 2)
        gSave.info.equips.equipment.swords = sGear.keptSword;
#endif
    sGear.shieldHid = 0;
}

static void Gear_PostDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link)
        Gear_GiveBack(link);
}

static void Gear_LinkMatrix(Actor* link, PlayState* play)
{
    f32 flat;

    if (sGear.stuck && sGear.tug)
        Matrix_Translate(0.f, 0.f, -sGear.tug * 90.f, MTXMODE_APPLY);
    if (!sGear.ride)
        return;
    /* Stretched out behind it */
    flat = sqrtf(sGear.rideDir.x * sGear.rideDir.x + sGear.rideDir.z * sGear.rideDir.z);
    Matrix_RotateXS((s16)(0x4000 + Wild_Way(-sGear.rideDir.y, flat)), MTXMODE_APPLY);
}

static void Gear_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;
    int up;

    link = GET_PLAYER(play);
    if (limbIndex == LIMB_HEAD && Gear_On(CHAOS_LASER_EYES))
        sGear.headSet = Pack_HeadFrame(link, &sGear.head, pos, rot);
#if defined(GAME_MM)
    if (limbIndex == LIMB_SHEATH && sGear.swordOk)
        *dList = NULL;
#endif
    if (limbIndex == LIMB_L_HAND && *dList)
    {
        if (Gear_On(CHAOS_FISH_SLAP) || Gear_On(CHAOS_HEALING_BLADE))
        {
            K3_LimbFrame(&sGear.hand, pos, rot);
            sGear.handSet = Gear_Holds(link);
        }
        if (Gear_On(CHAOS_FISH_SLAP) || Gear_On(CHAOS_FLAIL))
            Gear_EmptyHand(link, dList);
        return;
    }
    /* Arms: both up with a pot or on the arrow, one up with the chain, one ahead with the sword that's stuck */
    up = sGear.ride || (Gear_On(CHAOS_ENDLESS_POTS) && !link->heldActor && !(link->stateFlags1 & P1_SHIELDING) && (sGear.potIn < 6 || sGear.potIn == POT_WAIT));
    switch (limbIndex)
    {
    case LIMB_L_SHOULDER:
        if (sGear.stuck)
        {
            rot->x = rot->y = 0;
            rot->z = 0x4000;
            break;
        }
        if (!up && !Gear_On(CHAOS_FLAIL))
            break;
        rot->x = up ? 0x300 : 0;
        rot->y = 0;
        rot->z = 0x0600;
        break;
    case LIMB_R_SHOULDER:
        if (!up)
            break;
        rot->x = -0x300;
        rot->y = 0;
        rot->z = 0x0600;
        break;
    case LIMB_L_FOREARM:
        if (up || sGear.stuck || Gear_On(CHAOS_FLAIL))
            rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_R_FOREARM:
        if (up)
            rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        /* His legs trail, kicking a little */
        if (!sGear.ride)
            break;
        rot->x = rot->y = 0;
        rot->z = (s16)(0x8000 + Math_SinS((s16)(sGear.frames * 0x1800 + (limbIndex == LIMB_L_THIGH ? 0x8000 : 0))) * 0x800);
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        if (sGear.ride)
            rot->z = 0x600;
        break;
    }
}

static void Gear_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    Gear_GiveBack(link);
    if (Gear_On(CHAOS_FISH_SLAP) && sGear.handSet && Wild_Visible(link))
        Gear_DrawFish(play);
    if (Gear_On(CHAOS_FLAIL) && Wild_Visible(link))
        Gear_DrawFlail(play, link);
    if (Gear_On(CHAOS_HEALING_BLADE) && Wild_Visible(link))
        Gear_DrawHeals(play, link);
    if (sGear.ride)
        Gear_DrawRide(play);
    if (Gear_On(CHAOS_ENDLESS_POTS))
        Gear_DrawPots(play, link);
    if (Gear_On(CHAOS_BOMB_GARDEN))
        Gear_DrawGarden(play);
    if (Gear_On(CHAOS_SHIELD_THROW) && sGear.shield)
        Gear_DrawFlyingShield(play, link);
    if (Gear_On(CHAOS_LASER_EYES))
        Gear_DrawLaser(play);
}

static void Gear_DrawHud(PlayState* play, Gfx** dl)
{
    if (Gear_On(CHAOS_STUCK_SWORD) && sGear.stuck && GET_PLAYER(play))
        Gear_DrawStuckHud(play, GET_PLAYER(play), dl);
}

static void Gear_End(PlayState* play, int effect)
{
    if (effect == CHAOS_RIDE_THE_ARROW)
        sGear.ride = 0;
    else if (effect == CHAOS_STUCK_SWORD)
        sGear.stuck = 0;
    else if (effect == CHAOS_SHIELD_THROW)
        sGear.shield = 0;
}

const ChaosPart kWildGear = {
    .canPick    = Gear_CanPick,
    .start      = Gear_Start,
    .end        = Gear_End,
    .update     = Gear_Update,
    .newScene   = Gear_NewScene,
    .preDraw    = Gear_PreDraw,
    .postDraw   = Gear_PostDraw,
    .drawHud    = Gear_DrawHud,
    .linkMatrix = Gear_LinkMatrix,
    .limb       = Gear_Limb,
    .drawWorld  = Gear_DrawWorld,
};
