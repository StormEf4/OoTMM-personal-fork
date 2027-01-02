/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * what is on Link, or wrong with him. Beehive Hat, Lobster Hands, Fleas, Mole
 * Rolls, Two Left Feet, Hungry Hat, Buried to the Neck and Knotted Arms.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include "../Custom_Chaos_Brawl/zany_imp.h"
#include "../Custom_Chaos/chaos_gear.h"

#define SFX_BUZZ        SFX_LOOP(0x3984)        /* NA_SE_EN_PIHAT_SM_FLY */
#define BEES            7
#define BEE_TIME        (7 * FPS)
#define CLAW_REACH      74.f                    /* Lobster Hands */
#define CLAW_HOLD       (9 * FPS)
#define FLEAS           6
#define VICTIMS         5
#define ITCH_FRAMES     (FPS * 5 / 4)
#define RELIEF          (7 * FPS)
#define DIG_FRAMES      (3 * FPS)               /* Mole Rolls */
#define MOLE_SPEED      11.f
#define HUNGER          (9 * FPS)               /* Hungry Hat: how long it waits for something to eat */
#define CHEW_FRAMES     (FPS * 3 / 2)
#define KICKERS         2                       /* Buried to the Neck, where there's nobody to kick */
#define UNTIE           9                       /* Knotted Arms: wiggles */

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    Actor*  foe;            /* After an enemy, or NULL: after Link */
    u16     left;           /* 0: at home, around the hive */
    u8      sting;
}
Bee;

typedef struct
{
    Actor*  actor;
    u8      cat;
    u8      wait;           /* To the next time it has to scratch... */
    u8      itch;           /* ...and for how long */
    s16     yaw;
}
Itchy;

static struct
{
    u16         frames;
    MtxF        chest;
    MtxF        head;
    MtxF        hand[2];                /* His left, his right */
    u8          chestSet;
    u8          headSet;
    u8          handSet;
    /* Beehive Hat */
    Bee         bees[BEES];
    f32         angry;
    /* Lobster Hands */
    u8          snap;
    Actor*      held;
    u8          heldCat;
    u8          heldFor;
    Vec3f       heldHome;
    /* Fleas */
    Itchy       itchy[VICTIMS];
    u8          itch;
    u8          itchWait;
    u8          relief;
    u8          hop;                    /* Frames of their jump to someone, */
    Vec3f       hopTo;                  /* there */
    /* Mole Rolls */
    u8          dig;
    u8          aWait;
    s16         digYaw;
    Vec3f       rock;
    Vec3f       rockV;
    u8          rockOn;
    /* Two Left Feet */
    u8          tripped;
    /* Hungry Hat */
    u16         hunger;
    u8          chew;
    u8          bite;
    /* Buried to the Neck */
    u8          kicked;
    ZanyImp     kicker[KICKERS];
    /* Knotted Arms */
    u8          knots;
    s8          side;
}
sLimbs;

static int Limbs_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Beehive Hat
 */
static void Limbs_BeesOut(PlayState* play, Player* link, int count, Actor* foe)
{
    Bee* b;

    for (int i = 0; i < BEES && count; ++i)
    {
        b = &sLimbs.bees[i];
        if (b->left)
            continue;
        b->pos = link->bodyPartsPos[BP_HEAD];
        b->pos.y += 14.f;
        b->vel.x = Pack_RandF(-6.f, 6.f);
        b->vel.y = Pack_RandF(3.f, 7.f);
        b->vel.z = Pack_RandF(-6.f, 6.f);
        b->left = BEE_TIME;
        b->foe = foe;
        b->sting = 0;
        count--;
    }
    sLimbs.angry = 1.f;
}

static void Limbs_Bees(PlayState* play, Player* link)
{
    Bee* b;
    Actor* foe;
    Vec3f to;
    f32 d;
    f32 k;
    int out;

    if (!gChaosState.ctrl)
        return;
    sLimbs.angry *= 0.985f;
    if (gPackEv.rolled || (gPackEv.landed && gPackEv.drop > 90.f))
    {
        Limbs_BeesOut(play, link, 3, NULL);
        Pack_Note(play, "BzzzZZZ!", 0xffd040ff);
    }
    if (gPackEv.hit)
    {
        /* Whoever did it is near */
        foe = Brawl_NearestEnemy(play, &link->actor.world.pos, 260.f);
        Limbs_BeesOut(play, link, 4, foe);
        Pack_Note(play, foe ? "Get them!" : "BzzzZZZ!", 0xffd040ff);
    }
    out = 0;
    for (int i = 0; i < BEES; ++i)
    {
        b = &sLimbs.bees[i];
        if (!b->left)
            continue;
        out = 1;
        b->left--;
        if (b->sting)
            b->sting--;
        if (b->foe && !Pack_EnemyOk(play, b->foe))
        {
            b->foe = NULL;
            b->left = b->left > FPS ? FPS : b->left;
        }
        if (b->left < FPS)
        {
            /* Home again */
            to = link->bodyPartsPos[BP_HEAD];
            to.y += 16.f;
        }
        else if (b->foe)
        {
            to = b->foe->world.pos;
            to.y += Wild_Middle(b->foe);
        }
        else
        {
            to = link->bodyPartsPos[BP_WAIST];
            to.y += 8.f;
        }
        to.x += Math_SinS((s16)(sLimbs.frames * 0x900 + i * 0x3000)) * 16.f;
        to.y += Math_CosS((s16)(sLimbs.frames * 0xb00 + i * 0x2000)) * 9.f;
        to.z += Math_CosS((s16)(sLimbs.frames * 0x700 + i * 0x4000)) * 16.f;
        d = Pack_Dist(&b->pos, &to) + 1.f;
        k = b->left < FPS ? 1.6f : 0.85f;
        b->vel.x = (b->vel.x + (to.x - b->pos.x) / d * k) * 0.92f;
        b->vel.y = (b->vel.y + (to.y - b->pos.y) / d * k) * 0.92f;
        b->vel.z = (b->vel.z + (to.z - b->pos.z) / d * k) * 0.92f;
        b->pos.x += b->vel.x;
        b->pos.y += b->vel.y;
        b->pos.z += b->vel.z;
        if (b->left < FPS || b->sting || d > 26.f)
            continue;
        b->sting = FPS * 3 / 2;
        PlaySound(NA_SE_EN_BUBLE_BITE);
        Pack_Burst(&b->pos, PART_STAR, 3, 3.f, 0xffe040ff);
        if (b->foe)
            Wild_Hit(play, b->foe);
        else if (link->invincibilityTimer <= 0)
        {
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            if (gPackEv.ground)
                Zany_Launch(link, 5.f);
        }
    }
    if (out && sLimbs.frames % 3 == 0)
        PlaySound(SFX_BUZZ);
}

static void Limbs_DrawBee(const Vec3f* at, s16 yaw)
{
    MtxF f;

    K3_Frame(&f, at, 0, yaw, 0, 0.42f);
    K3_Model(K3M_BEE, &f, 0);
    for (int w = -1; w <= 1; w += 2)
        K3_ModelR(K3M_BEE_WING, &f, w * 3.f, 6.f, 0.f, 0, 0, (s16)(w * (sLimbs.frames & 1 ? 0x1000 : -0x600)), w * 1.f, 1.f, 1.f, 0);
}

static void Limbs_DrawHive(PlayState* play, Player* link)
{
    Bee* b;
    Vec3f at;
    f32 k;
    s16 a;

    K3_Begin(play, 0);
    if (sLimbs.headSet)
    {
        k = 1.f + sLimbs.angry * 0.06f * Math_SinS((s16)(sLimbs.frames * 0x3000));
        Loony_OnHead(K3M_BEEHIVE, &sLimbs.head, 330.f, 560.f, 0.f, 0.78f * k, 0.78f / k, 0.78f * k, 0);
    }
    for (int i = 0; i < BEES; ++i)
    {
        b = &sLimbs.bees[i];
        if (b->left)
        {
            Limbs_DrawBee(&b->pos, Wild_Way(b->vel.x, b->vel.z));
            continue;
        }
        if (i > 2 || !sLimbs.headSet)
            continue;
        /* Those at home keep an eye on things */
        a = (s16)(sLimbs.frames * 0x600 + i * 0x5555);
        at = Pack_Ahead(&link->bodyPartsPos[BP_HEAD], a, 17.f * THICK, 15.f * THICK + 5.f * Math_SinS((s16)(sLimbs.frames * 0x480 + i * 0x4000)));
        Limbs_DrawBee(&at, (s16)(a + 0x4000));
    }
}

/*
 * Lobster Hands
 */
static void Limbs_LetGo(PlayState* play)
{
    if (sLimbs.held && Pack_ActorOk(play, sLimbs.held, sLimbs.heldCat))
    {
        Pack_Burst(&sLimbs.held->world.pos, PART_SMOKE, 5, 3.f, 0xd0c8c0b0);
        if (sLimbs.heldCat == ACTORCAT_NPC)
            sLimbs.held->world.pos = sLimbs.heldHome;
        else if (sLimbs.heldCat == ACTORCAT_PROP)
            Wild_Hit(play, sLimbs.held);
    }
    sLimbs.held = NULL;
}

static void Limbs_Claws(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Input* input;
    Vec3f at;
    Actor* best;
    f32 near;
    f32 d;

    input = Wild_Input(play);
    if (sLimbs.snap)
        sLimbs.snap--;
    if (!gChaosState.ctrl)
        return;
    at = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 30.f, 0.f);
    if (sLimbs.held)
    {
        if (!Pack_ActorOk(play, sLimbs.held, sLimbs.heldCat) || !Pack_Free(link))
        {
            Limbs_LetGo(play);
            return;
        }
        /* Wherever he goes, it goes */
        sLimbs.heldFor--;
        if (sLimbs.heldCat == ACTORCAT_ENEMY)
            Brawl_Hold(sLimbs.held);
        if (!Pack_Blocked(play, &link->actor.world.pos, &at))
        {
            sLimbs.held->world.pos.x += (at.x - sLimbs.held->world.pos.x) * 0.6f;
            sLimbs.held->world.pos.z += (at.z - sLimbs.held->world.pos.z) * 0.6f;
            sLimbs.held->world.pos.y = link->actor.world.pos.y + 2.f + fabsf(Math_SinS((s16)(sLimbs.frames * 0x1400))) * 3.f;
        }
        sLimbs.held->shape.rot.y += (s16)(Math_SinS((s16)(sLimbs.frames * 0x2c00)) * 0x900);
        if (sLimbs.heldFor % (FPS * 3 / 2) == 0)
        {
            sLimbs.snap = 8;
            PlaySound(NA_SE_EN_BUBLE_BITE);
            if (sLimbs.heldCat == ACTORCAT_ENEMY)
                Wild_Hit(play, sLimbs.held);
        }
        if ((input->press.button & B_BUTTON) && sLimbs.heldFor < CLAW_HOLD - FPS)
            Pack_Note(play, "It won't let go!", 0xff9060ff);
        if (!sLimbs.heldFor)
        {
            Limbs_LetGo(play);
            Pack_Note(play, "...finally.", 0xffffffff);
        }
    }
    else if ((input->press.button & B_BUTTON) && !(link->stateFlags1 & P1_WATER) && Pack_Free(link))
    {
        sLimbs.snap = 10;
        PlaySound(NA_SE_EN_IRONNACK_ARMOR_HIT);
        best = NULL;
        near = CLAW_REACH;
        for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (kCats[c] == ACTORCAT_ENEMY ? !Pack_LiveEnemy(a) : kCats[c] == ACTORCAT_PROP ? !Wild_IsPot(a) : !Pack_Person(a))
                    continue;
                d = Pack_Dist(&a->world.pos, &at);
                if (d < near)
                {
                    near = d;
                    best = a;
                    sLimbs.heldCat = kCats[c];
                }
            }
        }
        if (best)
        {
            sLimbs.held = best;
            sLimbs.heldFor = CLAW_HOLD;
            sLimbs.heldHome = best->world.pos;
            Pack_Note(play, "PINCH!", 0xff6040ff);
            PlaySound(SFX_STRIKE);
            Pack_Burst(&at, PART_STAR, 6, 4.f, 0xffd060ff);
        }
    }
    /* Nothing stays in them: no sword, no items */
    Pack_Release(input, B_BUTTON | L_CBUTTONS | D_CBUTTONS | R_CBUTTONS | R_TRIG);
    Pack_SignButtons(L_CBUTTONS | D_CBUTTONS | R_CBUTTONS);
}

static void Limbs_DrawClaws(PlayState* play)
{
    MtxF g;
    f32 k;
    s16 open;
    int t;

    if (sLimbs.handSet != 3)
        return;
    k = 78.f * THICK;
    K3_Begin(play, 0);
    for (int i = 0; i < 2; ++i)
    {
        /* They open slowly, and clack shut twice */
        t = (sLimbs.frames + i * 23) % 52;
        open = (s16)(t < 34 ? 0x700 + t * 0x48 : t < 37 || (t > 40 && t < 43) ? 0x40 : 0xd00);
        if (i == 0 && (sLimbs.held || sLimbs.snap))
            open = sLimbs.snap > 5 ? 0x2200 : sLimbs.held ? 0x900 : 0;
        Zany_Sub(&g, &sLimbs.hand[i], 40.f, 0.f, 0.f, i ? 0x4000 : -0x4000, 0, 0, 1.f);
        K3_ModelR(K3M_CLAW_BASE, &g, 0.f, 0.f, 0.f, 0, 0, 0, k, k, k, 0);
        K3_ModelR(K3M_CLAW_THUMB, &g, 6.f * k, 3.f * k, 0.f, 0, 0, open, k, k, k, 0);
    }
}

/*
 * Fleas
 */
static void Limbs_PassOn(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Itchy* v;

    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!(kCats[c] == ACTORCAT_ENEMY ? Pack_LiveEnemy(a) : Pack_Person(a)) || Pack_Dist(&a->world.pos, &link->actor.world.pos) > 74.f)
                continue;
            v = NULL;
            for (int i = 0; i < VICTIMS; ++i)
            {
                if (sLimbs.itchy[i].actor == a)
                    break;
                if (!sLimbs.itchy[i].actor)
                    v = &sLimbs.itchy[i];
                if (i < VICTIMS - 1 || !v)
                    continue;
                v->actor = a;
                v->cat = kCats[c];
                v->wait = 0;
                v->itch = ITCH_FRAMES * 2;
                v->yaw = a->shape.rot.y;
                sLimbs.hop = 12;
                sLimbs.hopTo = a->world.pos;
                sLimbs.hopTo.y += 24.f;
                sLimbs.relief = RELIEF;
                sLimbs.itch = 0;
                Pack_Note(play, "Your turn!", 0xa0ff90ff);
                PlaySound(NA_SE_EV_FROG_JUMP);
                return;
            }
        }
    }
}

static void Limbs_Fleas(PlayState* play, Player* link)
{
    Itchy* v;

    if (sLimbs.hop)
        sLimbs.hop--;
    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < VICTIMS; ++i)
    {
        v = &sLimbs.itchy[i];
        if (!v->actor)
            continue;
        if (!Pack_ActorOk(play, v->actor, v->cat))
        {
            v->actor = NULL;
            continue;
        }
        if (v->itch)
        {
            /* All else has to wait */
            v->itch--;
            if (v->cat == ACTORCAT_ENEMY)
                Brawl_Hold(v->actor);
            v->actor->shape.rot.y = v->yaw + (s16)(Math_SinS((s16)(sLimbs.frames * 0x4000)) * 0x900);
            if (!v->itch)
            {
                v->actor->shape.rot.y = v->yaw;
                v->wait = 2 * FPS + Pack_Rand(FPS);
            }
        }
        else if (v->wait && !--v->wait)
        {
            v->itch = ITCH_FRAMES;
            v->yaw = v->actor->shape.rot.y;
        }
    }
    if (sLimbs.relief)
    {
        sLimbs.relief--;
        if (!sLimbs.relief)
        {
            Pack_Note(play, "They're back...", 0xffc060ff);
            sLimbs.itchWait = 1;
        }
        return;
    }
    if (!sLimbs.hop && sLimbs.frames % 5 == 0)
        Limbs_PassOn(play, link);
    if (sLimbs.itch)
    {
        sLimbs.itch--;
        if (!Pack_Standing(link))
        {
            sLimbs.itch = 0;
            return;
        }
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        if (sLimbs.itch % 5 == 0)
            PlaySound(NA_SE_PL_WALK_SAND);
        if (sLimbs.itch % 11 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 1, 2.f, 0xc09050ff);
        return;
    }
    if (sLimbs.itchWait)
        sLimbs.itchWait--;
    else if (Pack_Standing(link))
    {
        sLimbs.itch = ITCH_FRAMES;
        sLimbs.itchWait = 2 * FPS + Pack_Rand(FPS * 3 / 2);
        Pack_Voice(link, VOICE_GROAN);
    }
}

static void Limbs_ItchLimb(int limb, Vec3s* rot)
{
    s16 rub;
    f32 k;

    k = Wild_Clamp((sLimbs.itch < ITCH_FRAMES / 2 ? sLimbs.itch : ITCH_FRAMES - sLimbs.itch) / 4.f, 0.f, 1.f);
    rub = (s16)(Math_SinS((s16)(sLimbs.frames * 0x3800)) * 0xa00);
    switch (limb)
    {
    case LIMB_UPPER:
        rot->y -= (s16)(0xc00 * k);
        rot->z += (s16)(0x700 * k) + rub / 4;
        break;
    case LIMB_HEAD:
        rot->x += (s16)(0xc00 * k);
        break;
    case LIMB_L_SHOULDER:
        Loony_Bend(rot, 0, -0x2800, 0x1800, k);
        break;
    case LIMB_L_FOREARM:
        Loony_Bend(rot, 0, 0x5000 + rub, 0x1000 + rub, k);
        break;
    case LIMB_R_SHOULDER:
        Loony_Bend(rot, 0, 0x800, 0x7000, k);
        break;
    case LIMB_R_FOREARM:
        Loony_Bend(rot, 0, -0x2800 + rub, -0x3000 - rub, k);
        break;
    }
}

static void Limbs_DrawFleas(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    Vec3f from;
    const Vec3f* on;
    f32 t;
    s16 a;
    int n;

    K3_Begin(play, 0);
    for (int i = 0; i < FLEAS; ++i)
    {
        /* From one place of him to the next, in little arcs */
        n = (sLimbs.frames + i * 7) / 16;
        t = (f32)((sLimbs.frames + i * 7) % 16) / 15.f;
        on = &link->bodyPartsPos[(n * 5 + i * 3) % 16];
        from = *on;
        on = &link->bodyPartsPos[(n * 5 + 5 + i * 3) % 16];
        if (sLimbs.hop)
        {
            t = 1.f - sLimbs.hop / 12.f;
            on = &sLimbs.hopTo;
        }
        else if (sLimbs.relief)
        {
            /* On the others */
            const Itchy* v = &sLimbs.itchy[i % VICTIMS];

            if (!v->actor || !Pack_ActorOk(play, v->actor, v->cat))
                continue;
            from = v->actor->world.pos;
            a = (s16)(n * 0x5a00 + i * 0x2800);
            from = Pack_Ahead(&from, a, 9.f, 14.f + (n * 7 + i * 5) % 18);
            at = from;
            on = &at;
        }
        a = (s16)(n * 0x4a00 + i * 0x3000);
        at.x = from.x + (on->x - from.x) * t + Math_SinS(a) * 5.f;
        at.y = from.y + (on->y - from.y) * t + 15.f * t * (1.f - t) * 4.f * (sLimbs.hop ? 2.f : 1.f) + 3.f;
        at.z = from.z + (on->z - from.z) * t + Math_CosS(a) * 5.f;
        K3_Frame(&f, &at, (s16)((t - 0.5f) * 0x5000), a, 0, 0.62f);
        K3_Model(K3M_FLEA, &f, 0);
    }
}

/*
 * Mole Rolls
 */
static void Limbs_DigIn(PlayState* play, Player* link)
{
    sLimbs.dig = DIG_FRAMES;
    sLimbs.digYaw = link->actor.shape.rot.y;
    Pack_Burst(&link->actor.world.pos, PART_SMOKE, 12, 4.f, 0x907050d0);
    Wild_Shards(&link->actor.world.pos, 8, 5.f, 0x806040ff, 0x605030ff);
    PlaySound(NA_SE_EV_DIG_UP);
    PlaySound(NA_SE_EN_DODO_M_DOWN);
}

static void Limbs_PopUp(PlayState* play, Player* link, int foe)
{
    sLimbs.dig = 0;
    Zany_Launch(link, 13.f);
    Wild_Shards(&link->actor.world.pos, 14, 7.f, 0x806040ff, 0x605030ff);
    Pack_Burst(&link->actor.world.pos, PART_SMOKE, 12, 5.f, 0x907050d0);
    PlaySound(NA_SE_EV_DIG_UP);
    PlaySound(NA_SE_EN_DODO_M_UP);
    Pack_Voice(link, VOICE_SURPRISE);
    if (foe)
    {
        Pack_Note(play, "Oh no.", 0xff8060ff);
        return;
    }
    /* Nobody here he would hate to meet: right under a rock then */
    sLimbs.rock = link->actor.world.pos;
    sLimbs.rock.y += 50.f;
    sLimbs.rockV.x = Pack_RandF(-4.f, 4.f);
    sLimbs.rockV.z = Pack_RandF(-4.f, 4.f);
    sLimbs.rockV.y = 14.f;
    sLimbs.rockOn = 60;
    Pack_Hurt(play, link, QUARTER_HEART, 0);
    PlaySound(SFX_HAMMER);
    Pack_Note(play, "BONK!", 0xff8060ff);
}

static void Limbs_Mole(PlayState* play, Player* link)
{
    Input* input;
    Actor* foe;
    f32 d;

    input = Wild_Input(play);
    if (sLimbs.rockOn)
    {
        sLimbs.rockOn--;
        sLimbs.rockV.y -= 1.2f;
        sLimbs.rock.x += sLimbs.rockV.x;
        sLimbs.rock.y += sLimbs.rockV.y;
        sLimbs.rock.z += sLimbs.rockV.z;
    }
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sLimbs.dig = sLimbs.aWait = 0;
        return;
    }
    if (!sLimbs.dig)
    {
        /* A roll, or A where it does nothing else: no talk, no door, nothing picked up */
        if (sLimbs.aWait && !--sLimbs.aWait && Pack_Standing(link) && !(link->stateFlags1 & P1_CARRYING))
            Limbs_DigIn(play, link);
        else if (gPackEv.rolled)
            Limbs_DigIn(play, link);
        else if ((input->press.button & A_BUTTON) && Pack_Standing(link) && Brawl_StickAmount(input) < 10.f && !(link->stateFlags1 & P1_CARRYING))
            sLimbs.aWait = 5;
        return;
    }
    sLimbs.dig--;
    foe = Brawl_NearestEnemy(play, &link->actor.world.pos, 600.f);
    if (sLimbs.dig < DIG_FRAMES / 2 && foe)
        /* His nose knows exactly where not to go */
        Math_ScaledStepToS(&sLimbs.digYaw, Wild_Yaw(&link->actor.world.pos, &foe->world.pos), 0xa00);
    else if (Brawl_StickAmount(input) > 15.f)
        Math_ScaledStepToS(&sLimbs.digYaw, Brawl_StickYaw(play, input), 0x600);
    else
        sLimbs.digYaw += (s16)(Math_SinS((s16)(sLimbs.frames * 0x700)) * 0x300);
    if (link->actor.bgCheckFlags & BGCHECKFLAG_WALL)
        sLimbs.digYaw += 0x2800;
    Brawl_BlockInput(input);
    Pack_Hold();
    LINK_SPEED(link) = 0.f;
    Wild_Safe(link);
    Brawl_Turn(link, sLimbs.digYaw);
    Pack_Push(Math_SinS(sLimbs.digYaw) * MOLE_SPEED, Math_CosS(sLimbs.digYaw) * MOLE_SPEED);
    Pack_Sign(NULL, SIGN_STRIP, 17.f, 0, 0x583c20c0, 0x907048ff);
    if (sLimbs.frames % 3 == 0)
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 1, 2.5f, 0x806848c0);
    if (sLimbs.frames % 7 == 0)
        PlaySound(NA_SE_EN_DODO_M_MOVE);
    d = foe ? Pack_DistXZ(&foe->world.pos, &link->actor.world.pos) : 999.f;
    if (sLimbs.dig && !(sLimbs.dig < DIG_FRAMES / 2 && d < 30.f))
        return;
    Limbs_PopUp(play, link, d < 140.f);
}

static void Limbs_DrawMole(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    if (sLimbs.dig)
    {
        k = Wild_Clamp((DIG_FRAMES - sLimbs.dig) / 6.f, 0.2f, 1.f) * THICK;
        if (Zany_FlatFrame(play, &f, &link->actor.world.pos, link->actor.shape.rot.y, 0.f, 1.f))
            K3_ModelR(K3M_DIRT_MOUND, &f, 0.f, -1.f, 0.f, 0, (s16)(sLimbs.frames / 3 * 0x2000), 0, 0.95f * k, (1.1f + 0.2f * Math_SinS((s16)(sLimbs.frames * 0x1a00))) * k, 0.95f * k, 0);
    }
    if (sLimbs.rockOn)
    {
        K3_Frame(&f, &sLimbs.rock, (s16)(sLimbs.frames * 0x900), 0, (s16)(sLimbs.frames * 0x500), 1.2f);
        K3_Model(K3M_BOULDER, &f, 0);
    }
}

/*
 * Two Left Feet
 */
static void Limbs_Feet(PlayState* play, Player* link)
{
    Input* input;
    s16 turn;

    if (sLimbs.tripped)
        sLimbs.tripped--;
    if (!gChaosState.ctrl || !Pack_Standing(link))
        return;
    input = Wild_Input(play);
    if (Brawl_StickAmount(input) < 20.f || LINK_SPEED(link) < 2.f)
        return;
    turn = Brawl_StickYaw(play, input) - LINK_YAW(link);
    if (turn < -0x1500 && !sLimbs.tripped && LINK_SPEED(link) > 3.f)
    {
        /* The one on the right doesn't know how */
        sLimbs.tripped = 2 * FPS;
        Pack_Trip(play, link);
        Pack_Note(play, "Wrong foot!", 0xffc060ff);
        PlaySound(SFX_THUD);
        return;
    }
    /* Always a bit to the left */
    LINK_YAW(link) += 0x170;
    link->actor.shape.rot.y += 0x170;
    if (sLimbs.frames % 10 == 0)
        Pack_Tone(SFX_SKIP, sLimbs.frames % 20 ? -5 : 0);
}

/*
 * Hungry Hat
 */
/* Only a drop: never an item placed in the room (a check) */
static int Limbs_Food(Actor* a)
{
    Actor_EnItem00* item;
    int type;

    if (a->id != ACTOR_EN_ITEM00 || !a->update)
        return 0;
    item = (Actor_EnItem00*)a;
    if (item->collectibleFlag || item->isExtended)
        return 0;
    type = a->params & 0xff;
    return type == ITEM00_RUPEE_GREEN || type == ITEM00_RUPEE_BLUE || type == ITEM00_RUPEE_RED
        || type == ITEM00_RECOVERY_HEART || type == ITEM00_RUPEE_PURPLE || type == ITEM00_RUPEE_ORANGE;
}

static void Limbs_Hat(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;

    if (sLimbs.bite)
        sLimbs.bite--;
    if (!gChaosState.ctrl)
        return;
    to = link->bodyPartsPos[BP_HEAD];
    to.y += 14.f;
    EACH_ACTOR(a, play, ACTORCAT_MISC)
    {
        if (!Limbs_Food(a))
            continue;
        d = Pack_Dist(&a->world.pos, &to);
        if (d > 150.f)
            continue;
        if (d > 34.f)
        {
            /* Sucked up, over his head */
            a->world.pos.x += (to.x - a->world.pos.x) / d * 17.f;
            a->world.pos.y += (to.y + 12.f - a->world.pos.y) / d * 17.f;
            a->world.pos.z += (to.z - a->world.pos.z) / d * 17.f;
            a->velocity.y = 0.f;
            continue;
        }
        Actor_Kill(a);
        sLimbs.bite = 9;
        sLimbs.hunger = HUNGER;
        sLimbs.chew = 0;
        PlaySound(NA_SE_EN_DODO_J_EAT);
        Pack_Note(play, "CHOMP!", 0xffd040ff);
        break;
    }
    if (sLimbs.chew)
    {
        /* Then it's his head */
        sLimbs.chew--;
        if (sLimbs.chew % 15 == 7)
        {
            sLimbs.bite = 7;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            PlaySound(NA_SE_EN_BUBLE_BITE);
            Pack_Burst(&to, PART_STAR, 3, 3.f, 0xffe060ff);
        }
        if (!sLimbs.chew)
            sLimbs.hunger = HUNGER * 2 / 3;
        return;
    }
    if (sLimbs.hunger)
    {
        sLimbs.hunger--;
        if (sLimbs.hunger == 2 * FPS)
        {
            Pack_Note(play, "*growl*", 0xc0ff80ff);
            PlaySound(NA_SE_EV_JABJAB_GROAN);
        }
        return;
    }
    sLimbs.chew = CHEW_FRAMES;
    Pack_Voice(link, VOICE_DAMAGE);
    Pack_Note(play, "It's chewing on me!", 0xff7050ff);
}

static void Limbs_DrawHat(PlayState* play, Player* link)
{
    MtxF g;
    u32 cloth;
    f32 down;
    s16 open;

    if (!sLimbs.headSet)
        return;
    cloth = Wild_TunicColor(link);
    down = sLimbs.chew ? 260.f + 60.f * Math_SinS((s16)(sLimbs.frames * 0x1a00)) : 0.f;
    if (sLimbs.bite)
        open = sLimbs.bite > 5 ? 0x2400 : 0;
    else if (sLimbs.chew)
        open = (s16)(0xc00 + Math_SinS((s16)(sLimbs.frames * 0x1100)) * 0xc00);
    else
        open = (s16)(0x700 + Math_SinS((s16)(sLimbs.frames * 0x380)) * 0x500 + (sLimbs.hunger < 2 * FPS ? 0x800 : 0));
    /* Its lower half sits where the brim was, the upper one opens over it */
    Zany_Sub(&g, &sLimbs.head, 100.f, -(700.f - down), 0.f, 0, 0, 0, 1.f);
    K3_Begin(play, 0);
    Loony_Hair(&sLimbs.head);
    Loony_OnHead(K3M_HUNGRY_JAW, &g, 0.f, 0.f, 0.f, 1.02f, 1.f, 1.02f, cloth);
    Matrix_Push();
    Matrix_Put(&g);
    Matrix_RotateZS((s16)-open, MTXMODE_APPLY);
    Matrix_Get(&g);
    Matrix_Pop();
    Loony_OnHead(K3M_HUNGRY_HAT, &g, 0.f, 0.f, 0.f, 1.02f, 1.f, 1.02f, cloth);
}

/*
 * Buried to the Neck
 */
static void Limbs_Kick(PlayState* play, Player* link, const Vec3f* from)
{
    s16 yaw;

    yaw = Wild_Yaw(from, &link->actor.world.pos);
    sLimbs.kicked = FPS * 5 / 4;
    ChaosBase_Fling(yaw, 17.f, 12);
    Pack_Hurt(play, link, QUARTER_HEART, 0);
    Pack_Note(play, Pack_Rand(3) ? "KICK!" : "GOOOAL!", 0xffe060ff);
    PlaySound(SFX_STRIKE);
    PlaySound(NA_SE_IT_HAMMER_SWING);
    Pack_Burst(&link->actor.world.pos, PART_STAR, 9, 5.f, 0xffe060ff);
    Wild_Shards(&link->actor.world.pos, 7, 4.f, 0x806040ff, 0x605030ff);
}

static void Limbs_Buried(PlayState* play, Player* link)
{
    ZanyImp* m;
    Vec3f mid;
    Input* input;
    f32 d;
    int foes;

    if (sLimbs.kicked)
        sLimbs.kicked--;
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    Pack_Release(input, A_BUTTON | B_BUTTON | R_TRIG | L_CBUTTONS | D_CBUTTONS | R_CBUTTONS);
    if (gPackEv.ground && LINK_SPEED(link) > 4.2f)
        LINK_SPEED(link) = 4.2f;
    if (LINK_SPEED(link) > 1.f || sLimbs.kicked > FPS)
    {
        Pack_Sign(NULL, SIGN_STRIP, 13.f, 0, 0x583c20c0, 0x907048ff);
        if (sLimbs.frames % 5 == 0)
            Pack_Burst(&link->actor.world.pos, PART_SMOKE, 1, 2.f, 0x806848b0);
        if (sLimbs.frames % 9 == 0)
            PlaySound(NA_SE_PL_WALK_DIRT);
    }
    foes = 0;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a))
            continue;
        d = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d > 420.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 90.f)
            continue;
        foes++;
        a->shape.rot.y = a->world.rot.y = Wild_Yaw(&a->world.pos, &link->actor.world.pos);
        if (d > 40.f)
            Pack_StepToward(play, a, &link->actor.world.pos, 4.4f);
        else if (!sLimbs.kicked)
            Limbs_Kick(play, link, &a->world.pos);
    }
    for (int i = 0; i < KICKERS; ++i)
    {
        m = &sLimbs.kicker[i];
        if (!m->on)
        {
            /* Nobody around? They have heard about it */
            if (!foes && sLimbs.frames % (2 * FPS) == i * FPS && Pack_Spot(play, &link->actor.world.pos, 160.f, 300.f, &mid))
            {
                Imp_Set(m, &mid, Wild_Yaw(&mid, &link->actor.world.pos), 1.f, 2);
                Pack_Burst(&mid, PART_SMOKE, 7, 3.f, 0xc0a0e0c0);
            }
            continue;
        }
        Imp_Fall(m);
        if (m->swing)
            m->swing--;
        d = Zany_Walk(play, &m->w, &link->actor.world.pos, m->swing || sLimbs.kicked > FPS ? 0.f : 5.4f, 0xa00);
        if (d > 700.f)
            m->on = 0;
        else if (d < 34.f && !sLimbs.kicked)
        {
            m->swing = 12;
            m->rise = 4.f;
            Limbs_Kick(play, link, &m->w.pos);
        }
    }
}

static void Limbs_DrawBuried(PlayState* play, Player* link)
{
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    k = 0.72f * THICK;
    if (Zany_FlatFrame(play, &f, &link->actor.world.pos, link->actor.shape.rot.y, 0.f, 1.f))
        K3_ModelR(K3M_DIRT_MOUND, &f, 0.f, -2.f, 0.f, 0, 0, 0, k, k * (0.62f + (LINK_SPEED(link) > 1.f ? 0.08f * Math_SinS((s16)(sLimbs.frames * 0x1a00)) : 0.f)), k, 0);
    for (int i = 0; i < KICKERS; ++i)
    {
        const ZanyImp* m = &sLimbs.kicker[i];
        Vec3f pos;
        s16 step;

        if (!m->on || Pack_Outside(play, &m->w.pos, 60.f))
            continue;
        pos = m->w.pos;
        pos.y += m->up;
        step = m->w.speed > 0.f ? Math_SinS(m->w.step) * 0x2400 : 0;
        K3_Frame(&f, &pos, m->swing ? -0xa00 : 0, m->w.yaw, step / 6, 1.f);
        Imp_Pose(&f, m->swing > 3 ? -0x4400 : step, m->swing ? -0x6000 : -step, m->swing ? -0x6000 : step, m->color, 0);
    }
}

/*
 * Knotted Arms
 */
static void Limbs_Knot(PlayState* play, Player* link)
{
    Input* input;
    int side;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (!sLimbs.knots)
    {
        if (!gPackEv.swung)
            return;
        sLimbs.knots = UNTIE;
        sLimbs.side = 0;
        Pack_Note(play, "TWIST!", 0xffb060ff);
        PlaySound(NA_SE_IT_LASH);
        PlaySound(NA_SE_PL_PULL_UP_PLANT);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    /* Left, right, left, right */
    side = input->rel.stick_x > 35 ? 1 : input->rel.stick_x < -35 ? -1 : 0;
    if (side && side != sLimbs.side)
    {
        sLimbs.side = side;
        sLimbs.knots--;
        Pack_Tone(NA_SE_PL_CHANGE_ARMS, (UNTIE - sLimbs.knots) - 4);
        if (!sLimbs.knots)
        {
            Pack_Note(play, "Free!", 0xa0ff90ff);
            PlaySound(SFX_BOX);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 9, 4.f, 0xa0ff90ff);
        }
    }
    Pack_Release(input, B_BUTTON | R_TRIG | L_CBUTTONS | D_CBUTTONS | R_CBUTTONS);
    if (LINK_SPEED(link) > 3.6f)
        LINK_SPEED(link) = 3.6f;
}

static void Limbs_DrawKnot(PlayState* play, Player* link)
{
    f32 k;
    f32 wobble;

    if (!sLimbs.knots || !sLimbs.chestSet)
        return;
    k = 0.78f + 0.024f * sLimbs.knots;
    wobble = 60.f * sLimbs.side + 30.f * Math_SinS((s16)(sLimbs.frames * 0x1c00));
    K3_Begin(play, 0);
    Loony_OnChest(K3M_ARM_KNOT, &sLimbs.chest, 560.f, 420.f, wobble, k, k, k, Wild_TunicColor(link));
}

static void Limbs_KnotHud(PlayState* play, Gfx** dl)
{
    if (sLimbs.knots)
        Loony_Prompt(dl, LOW(196.f), "Wiggle " ART_STICK "!", 1.f - (f32)sLimbs.knots / UNTIE, 0xffb060ff);
}

/*
 * The hooks
 */
static int Limbs_CanPick(PlayState* play, int effect)
{
    if (effect == CHAOS_KNOTTED_ARMS && !Brawl_SwordOnB())
        return 0;
    if (effect == CHAOS_MOLE_ROLLS)
        return 1;
    return Loony_OwnBody(play);
}

static void Limbs_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BEEHIVE_HAT:
        memset(sLimbs.bees, 0, sizeof(sLimbs.bees));
        sLimbs.angry = 0.f;
        break;
    case CHAOS_LOBSTER_HANDS:
        sLimbs.held = NULL;
        sLimbs.snap = 0;
        break;
    case CHAOS_FLEAS:
        memset(sLimbs.itchy, 0, sizeof(sLimbs.itchy));
        sLimbs.itch = sLimbs.relief = sLimbs.hop = 0;
        sLimbs.itchWait = FPS;
        break;
    case CHAOS_MOLE_ROLLS:
        sLimbs.dig = sLimbs.aWait = sLimbs.rockOn = 0;
        break;
    case CHAOS_HUNGRY_HAT:
        sLimbs.hunger = HUNGER * 2 / 3;
        sLimbs.chew = sLimbs.bite = 0;
        break;
    case CHAOS_BURIED_TO_THE_NECK:
        memset(sLimbs.kicker, 0, sizeof(sLimbs.kicker));
        sLimbs.kicked = FPS;
        break;
    case CHAOS_KNOTTED_ARMS:
        sLimbs.knots = 0;
        break;
    }
}

static void Limbs_End(PlayState* play, int effect)
{
    if (effect == CHAOS_LOBSTER_HANDS)
        Limbs_LetGo(play);
}

static void Limbs_NewScene(void)
{
    sLimbs.held = NULL;
    sLimbs.dig = sLimbs.hop = sLimbs.aWait = 0;
    sLimbs.chestSet = sLimbs.headSet = sLimbs.handSet = 0;
    memset(sLimbs.itchy, 0, sizeof(sLimbs.itchy));
    memset(sLimbs.bees, 0, sizeof(sLimbs.bees));
    memset(sLimbs.kicker, 0, sizeof(sLimbs.kicker));
}

static void Limbs_Update(PlayState* play, Player* link)
{
    sLimbs.frames++;
    if (Limbs_On(CHAOS_BEEHIVE_HAT))
        Limbs_Bees(play, link);
    if (Limbs_On(CHAOS_LOBSTER_HANDS))
        Limbs_Claws(play, link);
    if (Limbs_On(CHAOS_FLEAS))
        Limbs_Fleas(play, link);
    if (Limbs_On(CHAOS_MOLE_ROLLS))
        Limbs_Mole(play, link);
    if (Limbs_On(CHAOS_TWO_LEFT_FEET))
        Limbs_Feet(play, link);
    if (Limbs_On(CHAOS_HUNGRY_HAT))
        Limbs_Hat(play, link);
    if (Limbs_On(CHAOS_BURIED_TO_THE_NECK))
        Limbs_Buried(play, link);
    if (Limbs_On(CHAOS_KNOTTED_ARMS))
        Limbs_Knot(play, link);
}

static void Limbs_PreDraw(PlayState* play)
{
    if (Limbs_On(CHAOS_MOLE_ROLLS) && sLimbs.dig)
        ChaosBase_HideLink();
}

static void Limbs_LinkMatrix(Actor* link, PlayState* play)
{
    sLimbs.chestSet = sLimbs.headSet = sLimbs.handSet = 0;
    if (Limbs_On(CHAOS_BURIED_TO_THE_NECK))
    {
        Matrix_Translate(0.f, -2720.f * HIPS / 2300.f, 0.f, MTXMODE_APPLY);
        if (sLimbs.kicked > FPS / 2)
            Matrix_RotateYS((s16)((sLimbs.kicked - FPS / 2) * 0x1000), MTXMODE_APPLY);
    }
}

static void Limbs_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Limbs_On(CHAOS_FLEAS) && sLimbs.itch)
        Limbs_ItchLimb(limbIndex, rot);
    if (Limbs_On(CHAOS_TWO_LEFT_FEET) && limbIndex == LIMB_R_FOOT)
        rot->y -= 0x2600;
    switch (limbIndex)
    {
    case LIMB_UPPER:
        K3_LimbFrame(&sLimbs.chest, pos, rot);
        sLimbs.chestSet = 1;
        break;
    case LIMB_HEAD:
        sLimbs.headSet = Pack_HeadFrame(link, &sLimbs.head, pos, rot);
        break;
    case LIMB_HAT:
        if (Limbs_On(CHAOS_HUNGRY_HAT) || Limbs_On(CHAOS_BEEHIVE_HAT))
            *dList = NULL;
        break;
    case LIMB_L_HAND:
    case LIMB_R_HAND:
        if (!Limbs_On(CHAOS_LOBSTER_HANDS))
            break;
        K3_LimbFrame(&sLimbs.hand[limbIndex == LIMB_R_HAND], pos, rot);
        sLimbs.handSet |= limbIndex == LIMB_R_HAND ? 2 : 1;
        *dList = NULL;
        break;
    }
    if (Limbs_On(CHAOS_KNOTTED_ARMS) && sLimbs.knots && limbIndex >= LIMB_L_SHOULDER && limbIndex <= LIMB_R_HAND)
        *dList = NULL;
    if (Limbs_On(CHAOS_BURIED_TO_THE_NECK))
        Wild_Only(limbIndex, 1 << LIMB_HEAD | 1 << LIMB_HAT, dList);
}

static void Limbs_DrawHud(PlayState* play, Gfx** dl)
{
    if (Limbs_On(CHAOS_KNOTTED_ARMS))
        Limbs_KnotHud(play, dl);
}

static void Limbs_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Limbs_On(CHAOS_MOLE_ROLLS))
        Limbs_DrawMole(play, link);
    if (Limbs_On(CHAOS_BURIED_TO_THE_NECK))
        Limbs_DrawBuried(play, link);
    if (link->stateFlags1 & P1_FIRST_PERSON)
        return;
    if (Limbs_On(CHAOS_BEEHIVE_HAT))
        Limbs_DrawHive(play, link);
    if (Limbs_On(CHAOS_LOBSTER_HANDS))
        Limbs_DrawClaws(play);
    if (Limbs_On(CHAOS_FLEAS))
        Limbs_DrawFleas(play, link);
    if (Limbs_On(CHAOS_HUNGRY_HAT))
        Limbs_DrawHat(play, link);
    if (Limbs_On(CHAOS_KNOTTED_ARMS))
        Limbs_DrawKnot(play, link);
}

const ChaosPart kLoonyLimbs = {
    .canPick    = Limbs_CanPick,
    .start      = Limbs_Start,
    .end        = Limbs_End,
    .update     = Limbs_Update,
    .newScene   = Limbs_NewScene,
    .preDraw    = Limbs_PreDraw,
    .linkMatrix = Limbs_LinkMatrix,
    .limb       = Limbs_Limb,
    .drawHud    = Limbs_DrawHud,
    .drawWorld  = Limbs_DrawWorld,
};
