/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * Link's sword and items. Squeaky Hammer, Overgrown Sword, Rubber Sword, Prop
 * Sword, Frying Pan, Plunger, Leaf Blower, Backfire, Haunted Backpack and
 * Hearts for Ammo.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define PEGS            10
#define PEG_DEEP        3               /* Hits until only its head looks out */
#define PEG_FRAMES      (8 * FPS)
#define GROW            0.34f           /* Overgrown Sword: longer with each swing */
#define GROW_MOST       4.6f
#define DRAG_FRAMES     (9 * FPS)
#define BLADE_BITS      6               /* Rubber Sword */
#define SLAP_AT         12              /* Frames after the hit */
#define SLAP_END        26
#define PROPS           4
#define ROCKS           4               /* Frying Pan: knocked back */
#define PLUNGE_PULLS    3
#define LEAVES          18
#define BLOW_REACH      260.f
#define SEEN            12              /* Backfire: shots already turned around */
#define HAUNTS          3
#define HOOK_REACH      230.f

enum { PROP_BROOM, PROP_LADDER, PROP_TORCH, PROP_MEAT };
enum { HAUNT_BOW, HAUNT_BOMB, HAUNT_HOOK };

static const u8 kAmmo[] = {
    ITS_NATIVE_BOMBS,
    ITS_NATIVE_BOMBCHU,
    ITS_NATIVE_BOW,
#if defined(GAME_OOT)
    ITS_OOT_SLINGSHOT,
    ITS_OOT_NUTS,
#else
    ITS_MM_NUTS,
#endif
};

static struct
{
    u16         frames;
    MtxF        hand;
    u8          handSet;
    u8          swordOk;
    void*       swordObj;
    u32         swordDl;
    f32         swordHalf;
    /* Squeaky Hammer */
    struct
    {
        Actor*  actor;
        s16     id;
        u8      deep;
        u16     time;
        Vec3f   pos;
    }
    pegs[PEGS];
    u8          squash;         /* The hammer's head, just after a hit */
    /* Overgrown Sword */
    f32         grow;
    u16         drag;
    Actor*      hitBy[8];       /* This swing has hit them */
    u8          hitCount;
    Vec3f       tip;
    /* Rubber Sword */
    u8          bend;           /* Frames since it hit something */
    u8          wobble;
    /* Prop Sword */
    u8          prop;
    u8          propPop;
    u8          propHit;
    /* Frying Pan */
    struct
    {
        Vec3f   pos;
        Vec3f   vel;
        u8      life;
    }
    rocks[ROCKS];
    u8          ring;           /* It still rings */
    /* Plunger */
    Actor*      stuckTo;
    s16         stuckId;
    u8          stuck;          /* 1: to an enemy, 2: to a wall */
    u8          pulls;
    u8          pull;
    u8          plungeWait;
    Vec3f       stuckAt;
    /* Leaf Blower */
    u8          blow;
    struct
    {
        Vec3f   pos;
        Vec3f   vel;
        u8      life;
        s16     spin;
    }
    leaves[LEAVES];
    /* Backfire */
    Actor*      seen[SEEN];
    u8          seenAt;
    /* Haunted Backpack */
    struct
    {
        Vec3f   pos;
        s16     yaw;
        s16     pitch;
        u8      wait;
        u8      act;
    }
    haunts[HAUNTS];
    Vec3f       dropped;        /* A lit bomb */
    u8          fuse;
    f32         dropV;
    Vec3f       hook;
    u8          hooked;         /* 1: on its way, 2: it has him, 3: back */
    Actor*      shot;           /* The bow's arrow at Link */
    u8          shotLife;
    /* Hearts for Ammo */
    s8          had[ARRAY_COUNT(kAmmo)];
    u8          hadSet;
}
sGear;

static int Gear_On(int effect)
{
    return Pack_Running(effect);
}

/* Something else in his hand than his sword */
static int Gear_Swapped(void)
{
    return Gear_On(CHAOS_SQUEAKY_HAMMER) || Gear_On(CHAOS_OVERGROWN_SWORD) || Gear_On(CHAOS_RUBBER_SWORD) || Gear_On(CHAOS_PROP_SWORD) || Gear_On(CHAOS_FRYING_PAN) || Gear_On(CHAOS_PLUNGER);
}

/* A hit counts for so much of what the sword would do: 0 for none at all */
static void Gear_Soften(PlayState* play, Player* link, int half)
{
    if (!link->meleeWeaponState)
        return;
    EACH_ACTOR(e, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(e) && e->colChkInfo.damage)
            e->colChkInfo.damage = half ? (e->colChkInfo.damage + 1) / 2 : 0;
    }
}

/* A place along what he holds, `d` out from his grip */
static Vec3f Gear_Along(Player* link, f32 d)
{
    Vec3f p;
    f32 len;

    p = link->bodyPartsPos[BP_L_HAND];
    if (!sGear.handSet)
        return Wild_Ahead(&p, link->actor.shape.rot.y, d, 0.f);
    len = sqrtf(sGear.hand.xx * sGear.hand.xx + sGear.hand.yx * sGear.hand.yx + sGear.hand.zx * sGear.hand.zx);
    if (len <= 0.f)
        return p;
    p.x += sGear.hand.xx / len * d;
    p.y += sGear.hand.yx / len * d;
    p.z += sGear.hand.zx / len * d;
    return p;
}

/*
 * Squeaky Hammer
 */
static void Gear_Squeak(PlayState* play, Player* link)
{
    Actor* a;
    int n;

    if (sGear.squash)
        sGear.squash--;
    Gear_Soften(play, link, 0);
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || !gPackEv.swordHit[i] || !Brawl_EnemyOk(play, a))
            continue;
        sGear.squash = 8;
        PlaySound(NA_SE_EN_AWA_BOUND);
        PlaySound(NA_SE_EV_FROG_CRY_1);
        Pack_FloatText(&a->focus.pos, "SQUEAK!", 0xffe040ff, 1);
        Pack_Burst(&a->focus.pos, PART_STAR, 7, 5.f, 0xffe060ff);
        for (n = 0; n < PEGS && sGear.pegs[n].actor != a; ++n)
            ;
        if (n == PEGS)
        {
            for (n = 0; n < PEGS - 1 && sGear.pegs[n].actor; ++n)
                ;
            sGear.pegs[n].actor = a;
            sGear.pegs[n].id = a->id;
            sGear.pegs[n].deep = 0;
            sGear.pegs[n].pos = a->world.pos;
            sGear.pegs[n].pos.y = Brawl_FloorAt(play, &a->world.pos, 20.f);
        }
        if (sGear.pegs[n].deep < PEG_DEEP)
        {
            sGear.pegs[n].deep++;
            Brawl_Quake(play, 3, 6);
            Pack_Burst(&sGear.pegs[n].pos, PART_SMOKE, 7, 4.f, 0xa08060d0);
            PlaySound(SFX_THUD);
        }
        sGear.pegs[n].time = PEG_FRAMES;
    }
    for (n = 0; n < PEGS; ++n)
    {
        a = sGear.pegs[n].actor;
        if (!a)
            continue;
        if (!Brawl_EnemyOk(play, a) || a->id != sGear.pegs[n].id || !Pack_LiveEnemy(a))
        {
            sGear.pegs[n].actor = NULL;
            continue;
        }
        if (!--sGear.pegs[n].time)
        {
            /* Out it pops */
            sGear.pegs[n].actor = NULL;
            a->freezeTimer = 0;
            a->world.pos = sGear.pegs[n].pos;
            a->velocity.y = 8.f;
            Pack_Burst(&sGear.pegs[n].pos, PART_SMOKE, 10, 5.f, 0xa08060d0);
            PlaySound(SFX_POP);
            continue;
        }
        a->world.pos = sGear.pegs[n].pos;
        a->world.pos.y -= Wild_Middle(a) * 1.5f * sGear.pegs[n].deep / PEG_DEEP;
        if (sGear.pegs[n].time < FPS)
            a->world.pos.x += (sGear.pegs[n].time & 1) ? 1.5f : -1.5f;
        a->prevPos = a->world.pos;
        a->velocity.y = 0.f;
        Brawl_Hold(a);
    }
}

static void Gear_DrawPegs(PlayState* play)
{
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int n = 0; n < PEGS; ++n)
    {
        if (!sGear.pegs[n].actor || Brawl_Outside(play, &sGear.pegs[n].pos, 40.f))
            continue;
        k = Wild_Clamp(Wild_Middle(sGear.pegs[n].actor) / 24.f, 0.5f, 1.6f);
        K3_Frame(&f, &sGear.pegs[n].pos, 0, (s16)(n * 0x2300), 0, k);
        K3_ModelR(K3M_DIRT_MOUND, &f, 0.f, -2.f, 0.f, 0, 0, 0, 1.f, 0.35f, 1.f, 0);
    }
}

/*
 * Overgrown Sword
 */
static void Gear_Grow(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Input* input;
    Vec3f p;
    f32 len;
    int known;

    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (sGear.drag)
    {
        /* Far too heavy: behind him it goes */
        sGear.drag--;
        if (input->press.button & B_BUTTON)
        {
            Pack_Note(play, "Too heavy!", 0xffb080ff);
            PlaySound(SFX_CANCEL);
        }
        Brawl_Release(input, B_BUTTON);
        if (LINK_SPEED(link) > 2.6f)
            LINK_SPEED(link) = 2.6f;
        if (LINK_SPEED(link) > 0.5f && sGear.frames % 3 == 0)
        {
            Pack_Burst(&sGear.tip, PART_STAR, 2, 2.f, 0xffc060ff);
            if (sGear.frames % 9 == 0)
                PlaySound(NA_SE_IT_SWORD_REFLECT_MG);
        }
        if (sGear.drag)
            return;
        /* Snap: back to its size, and the whole thing again */
        sGear.grow = 1.f;
        PlaySound(SFX_POP);
        Pack_Burst(&link->bodyPartsPos[BP_L_HAND], PART_STAR, 12, 5.f, 0xd0e0ffff);
        return;
    }
    if (gPackEv.swung && Gear_Holds(link))
    {
        sGear.hitCount = 0;
        sGear.grow += GROW;
        PlaySound(NA_SE_PL_MAGIC_WIND_VANISH);
        if (sGear.grow >= GROW_MOST)
        {
            sGear.grow = GROW_MOST;
            sGear.drag = DRAG_FRAMES;
            Brawl_Quake(play, 4, 8);
            PlaySound(SFX_HAMMER);
            Pack_Note(play, "THUD.", 0xffb080ff);
            return;
        }
    }
    if (!link->meleeWeaponState || !sGear.handSet)
        return;
    /* What the game's own blade doesn't reach */
    len = sGear.swordHalf * 0.02f * sGear.grow;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (sGear.hitCount >= ARRAY_COUNT(sGear.hitBy) || (c ? !Wild_IsPot(a) : !Pack_LiveEnemy(a)))
                continue;
            known = 0;
            for (int i = 0; i < sGear.hitCount; ++i)
                known |= sGear.hitBy[i] == a;
            if (known)
                continue;
            for (f32 d = 40.f; d < len; d += 22.f)
            {
                p = Gear_Along(link, d);
                p.y = Wild_Clamp(p.y, a->world.pos.y, a->world.pos.y + 50.f);
                if (Wild_Dist(&p, &a->world.pos) > 46.f)
                    continue;
                sGear.hitBy[sGear.hitCount++] = a;
                Wild_Hit(play, a);
                PlaySound(SFX_STRIKE);
                break;
            }
        }
    }
}

static void Gear_DrawGrown(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hand;
    Vec3f to;
    f32 len;

    if (!sGear.swordOk)
        return;
    len = sGear.swordHalf * 0.02f * sGear.grow;
    if (sGear.drag)
    {
        /* From over his shoulder down to the ground behind */
        hand = link->bodyPartsPos[BP_L_HAND];
        to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x8000, len * 0.96f, 0.f);
        to.y = Brawl_FloorAt(play, &to, 60.f);
        to.y = Wild_Clamp(to.y, hand.y - len, hand.y + 40.f) + 1.f;
        sGear.tip = to;
        K3_Frame(&f, &hand, -Wild_Way(to.y - hand.y, Wild_DistXZ(&hand, &to)), Wild_Yaw(&hand, &to), 0, 0.01f);
        Matrix_Push();
        Matrix_Put(&f);
        Matrix_RotateYS(-0x4000, MTXMODE_APPLY);
        Matrix_RotateXS(0x4000, MTXMODE_APPLY);
    }
    else
    {
        Matrix_Push();
        Matrix_Put(&sGear.hand);
    }
    Matrix_Scale(sGear.grow, 1.f + (sGear.grow - 1.f) * 0.25f, 1.f + (sGear.grow - 1.f) * 0.25f, MTXMODE_APPLY);
    Matrix_Get(&f);
    Matrix_Pop();
    Gear_DrawSword(play, &f, sGear.swordObj, sGear.swordDl, 0.f);
}

/*
 * Rubber Sword
 */
static void Gear_Rubber(PlayState* play, Player* link)
{
    int hit;

    if (gPackEv.swung)
        sGear.wobble = 24;
    if (sGear.wobble)
        sGear.wobble--;
    Gear_Soften(play, link, 1);
    if (sGear.bend)
    {
        sGear.bend++;
        if (sGear.bend == SLAP_AT)
        {
            /* Back it comes */
            PlaySound(NA_SE_IT_LASH);
            PlaySound(NA_SE_PL_BODY_HIT);
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            ChaosBase_Fling(link->actor.shape.rot.y + 0x8000, 7.f, 7);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 8, 4.f, 0xffe060ff);
            Pack_FloatText(&link->bodyPartsPos[BP_HEAD], "SLAP!", 0xffb0d0ff, 1);
            sGear.wobble = 24;
        }
        if (sGear.bend >= SLAP_END)
            sGear.bend = 0;
        return;
    }
    hit = 0;
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        hit |= gPackEv.swordHit[i];
#if defined(GAME_OOT)
    if (link->meleeWeaponState && (link->actor.bgCheckFlags & BGCHECKFLAG_WALL))
        hit = 1;
#endif
    if (!hit)
        return;
    sGear.bend = 1;
    PlaySound(NA_SE_EN_AWA_BOUND);
}

static void Gear_DrawRubber(PlayState* play)
{
    MtxF f;
    s16 joint;
    f32 k;

    if (sGear.bend && sGear.bend < SLAP_AT - 3)
        joint = (s16)(0x1900 * Wild_Clamp(sGear.bend / 4.f, 0.f, 1.f));                 /* Around what it hit */
    else if (sGear.bend)
        joint = (s16)(-0x1f00 * Wild_Clamp((SLAP_END - sGear.bend) / 10.f, 0.f, 1.f));  /* Over his head, into his face */
    else
    {
        k = 0x180 + sGear.wobble * 0x38;
        joint = (s16)(Math_SinS((s16)(sGear.frames * (sGear.wobble ? 0x2c00 : 0x900))) * k);
    }
    K3_Begin(play, 0);
    K3_ModelR(K3M_RUBBER_HILT, &sGear.hand, 350.f, 350.f, 0.f, 0, 0, 0, 100.f, 100.f, 100.f, 0);
    Matrix_Push();
    Matrix_Put(&sGear.hand);
    Matrix_Translate(350.f + 420.f, 350.f, 0.f, MTXMODE_APPLY);
    Matrix_Scale(100.f, 100.f, 100.f, MTXMODE_APPLY);
    for (int i = 0; i < BLADE_BITS; ++i)
    {
        Matrix_RotateZS(joint, MTXMODE_APPLY);
        Matrix_Get(&f);
        K3_ModelR(i == BLADE_BITS - 1 ? K3M_RUBBER_TIP : K3M_RUBBER_BLADE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
        Matrix_Translate(5.f, 0.f, 0.f, MTXMODE_APPLY);
    }
    Matrix_Pop();
}

/*
 * Prop Sword
 */
static const char* const kPropNames[PROPS] = { "Broom!", "Ladder!", "Torch!", "Leg of meat!" };

static void Gear_Prop(PlayState* play, Player* link)
{
    Actor* a;
    Vec3f p;
    int n;
    s16 yaw;

    if (sGear.propPop)
        sGear.propPop--;
    if (gPackEv.swung)
    {
        do
            n = Pack_Rand(PROPS);
        while (n == sGear.prop);
        sGear.prop = n;
        sGear.propPop = 12;
        sGear.hitCount = 0;
        sGear.propHit = 0;
        PlaySound(SFX_POP);
        Pack_Burst(&link->bodyPartsPos[BP_L_HAND], PART_SMOKE, 8, 3.f, 0xf0f0ffd0);
        Pack_Note(play, kPropNames[n], 0xffe080ff);
    }
    if (sGear.prop != PROP_LADDER)
        Gear_Soften(play, link, sGear.prop == PROP_TORCH);
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || !gPackEv.swordHit[i] || !Brawl_EnemyOk(play, a))
            continue;
        yaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
        switch (sGear.prop)
        {
        case PROP_BROOM:
            /* Swept out of the room */
            Brawl_Knock(a, yaw, 380.f);
            Pack_Burst(&a->world.pos, PART_SMOKE, 14, 6.f, 0xd0c0a0c0);
            PlaySound(SFX_SWING);
            break;
        case PROP_TORCH:
            /* Set on fire */
            Brawl_ShootAt(play, a, 30.f, ARROW_FIRE);
            Pack_Burst(&a->focus.pos, PART_FLAME, 14, 5.f, 0xff8020ff);
            PlaySound(SFX_IGNITE);
            break;
        case PROP_MEAT:
            /* A good thump, and a bite for him */
            Brawl_Knock(a, yaw, 90.f);
            Wild_Stun(a, FPS);
            if (!sGear.propHit)
            {
                sGear.propHit = 1;
                Pack_Heal(HALF_HEART);
                Pack_Note(play, "Yum!", 0xff9090ff);
                PlaySound(NA_SE_SY_HP_RECOVER);
            }
            PlaySound(NA_SE_PL_BODY_HIT);
            break;
        default:
            PlaySound(SFX_HAMMER);
            break;
        }
    }
    if (sGear.prop != PROP_LADDER || !link->meleeWeaponState)
        return;
    /* Rung after rung: a long way ahead, everyone gets one on the head */
    EACH_ACTOR(e, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(e) || sGear.hitCount >= ARRAY_COUNT(sGear.hitBy))
            continue;
        n = 0;
        for (int i = 0; i < sGear.hitCount; ++i)
            n |= sGear.hitBy[i] == e;
        p = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 85.f, 0.f);
        if (n || Wild_DistXZ(&e->world.pos, &p) > 70.f || fabsf(e->world.pos.y - p.y) > 70.f || Wild_DistXZ(&e->world.pos, &link->actor.world.pos) < 45.f)
            continue;
        sGear.hitBy[sGear.hitCount++] = e;
        Wild_Hit(play, e);
        Pack_Burst(&e->focus.pos, PART_STAR, 6, 4.f, 0xffe060ff);
        PlaySound(SFX_HAMMER);
    }
}

static void Gear_DrawProp(PlayState* play)
{
    static const u16 kModels[PROPS] = { K3M_PROP_BROOM, K3M_PROP_LADDER, K3M_PROP_TORCH, K3M_PROP_MEAT };
    Vec3f p;
    f32 k;

    k = 100.f * (sGear.propPop ? 1.f + 0.4f * Math_SinS((s16)(sGear.propPop * 0x1800)) * sGear.propPop / 12.f : 1.f);
    K3_Begin(play, 0);
    K3_ModelR(kModels[sGear.prop], &sGear.hand, 350.f, 350.f, 0.f, 0, 0, 0, k, k, k, 0);
    if (sGear.prop != PROP_TORCH)
        return;
    p = Gear_Along(GET_PLAYER(play), 24.f);
    {
        Vec3f vel = { Pack_RandF(-0.4f, 0.4f), 1.6f, Pack_RandF(-0.4f, 0.4f) };

        Pack_Particle(&p, &vel, PART_FLAME, 9, 0xff9030ff);
    }
}

/*
 * Frying Pan
 */
static void Gear_Pan(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_PROP, ACTORCAT_ITEMACTION, ACTORCAT_ENEMY };
    Actor* a;
    Vec3f mid;
    int n;
    s16 yaw;

    if (sGear.ring)
        sGear.ring--;
    Gear_Soften(play, link, 1);
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!a || !gPackEv.swordHit[i] || !Brawl_EnemyOk(play, a))
            continue;
        Wild_Stun(a, 3 * FPS);
        Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 50.f);
        Pack_FloatText(&a->focus.pos, "CLANG!", 0xffffffff, 1);
        Pack_Burst(&a->focus.pos, PART_STAR, 10, 5.f, 0xffe060ff);
        PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 4, 8);
        sGear.ring = 14;
    }
    if (link->meleeWeaponState)
    {
        mid = link->bodyPartsPos[BP_WAIST];
        for (int c = 0; c < 3; ++c)
        {
            for (a = play->actorCtx.actors[kCats[c]].first; a; a = a->next)
            {
                if (!a->update || Wild_Dist(&a->world.pos, &mid) > 80.f)
                    continue;
                if (a->id == ACTOR_EN_ARROW ? (a->parent || a->speed < 1.f || (!Brawl_IsMine(a) && Math_CosS(a->world.rot.y - link->actor.shape.rot.y) > 0.f)) : !(a->id == ACTOR_EN_NUTSBALL || (a->id == ACTOR_EN_OKUTA && a->params == 0x10)))
                    continue;
                /* Right back where it came from */
                for (n = 0; n < ROCKS - 1 && sGear.rocks[n].life; ++n)
                    ;
                yaw = a->world.rot.y + 0x8000;
                sGear.rocks[n].pos = a->world.pos;
                sGear.rocks[n].vel.x = Math_SinS(yaw) * 18.f;
                sGear.rocks[n].vel.y = 1.f;
                sGear.rocks[n].vel.z = Math_CosS(yaw) * 18.f;
                sGear.rocks[n].life = 40;
                Actor_Kill(a);
                Pack_FloatText(&sGear.rocks[n].pos, "CLANG!", 0xffffffff, 1);
                Pack_Burst(&sGear.rocks[n].pos, PART_STAR, 8, 5.f, 0xffe060ff);
                PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
                sGear.ring = 14;
                break;
            }
        }
    }
    for (n = 0; n < ROCKS; ++n)
    {
        if (!sGear.rocks[n].life)
            continue;
        sGear.rocks[n].life--;
        mid = sGear.rocks[n].pos;
        mid.x += sGear.rocks[n].vel.x;
        mid.y += sGear.rocks[n].vel.y;
        mid.z += sGear.rocks[n].vel.z;
        sGear.rocks[n].vel.y -= 0.2f;
        if (Brawl_Blocked(play, &sGear.rocks[n].pos, &mid))
            sGear.rocks[n].life = 0;
        sGear.rocks[n].pos = mid;
        EACH_ACTOR(e, play, ACTORCAT_ENEMY)
        {
            if (!Pack_LiveEnemy(e) || Wild_DistXZ(&e->world.pos, &mid) > 34.f || fabsf(e->focus.pos.y - mid.y) > 60.f)
                continue;
            Wild_Hit(play, e);
            Wild_Stun(e, 2 * FPS);
            sGear.rocks[n].life = 0;
            break;
        }
        if (!sGear.rocks[n].life)
            Wild_Shards(&mid, 6, 4.f, 0xa09078ff, 0x706050ff);
    }
}

static void Gear_DrawRocks(PlayState* play)
{
    MtxF f;

    K3_Begin(play, 0);
    for (int n = 0; n < ROCKS; ++n)
    {
        if (!sGear.rocks[n].life)
            continue;
        K3_Frame(&f, &sGear.rocks[n].pos, (s16)(sGear.frames * 0x1800), 0, 0, 0.45f);
        K3_Model(K3M_BOULDER, &f, 0);
    }
}

/*
 * Plunger
 */
static void Gear_Pop(PlayState* play, Player* link)
{
    s16 yaw;

    yaw = link->actor.shape.rot.y;
    PlaySound(NA_SE_EV_BOTTLE_CAP_OPEN);
    PlaySound(NA_SE_EN_AWA_BREAK);
    Pack_Burst(&sGear.stuckAt, PART_STAR, 10, 5.f, 0xffe060ff);
    Pack_FloatText(&sGear.stuckAt, "POP!", 0xffa0a0ff, 1);
    if (sGear.stuck == 1 && Brawl_EnemyOk(play, sGear.stuckTo))
    {
        sGear.stuckTo->freezeTimer = 0;
        Brawl_Knock(sGear.stuckTo, yaw, 130.f);
        Wild_Stun(sGear.stuckTo, FPS);
    }
    ChaosBase_Fling(yaw + 0x8000, 12.f, 10);
    Pack_Trip(play, link);
    Pack_Voice(link, VOICE_FALL);
    sGear.stuck = 0;
    sGear.stuckTo = NULL;
    sGear.plungeWait = FPS;
}

static void Gear_Plunge(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Actor* a;
    s16 yaw;

    if (sGear.plungeWait)
        sGear.plungeWait--;
    if (sGear.pull)
        sGear.pull--;
    if (!sGear.stuck)
    {
        Gear_Soften(play, link, 0);
        if (!gChaosState.ctrl || sGear.plungeWait)
            return;
        for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
        {
            a = gPackEv.hitEnemy[i];
            if (!a || !gPackEv.swordHit[i] || !Pack_LiveEnemy(a))
                continue;
            sGear.stuck = 1;
            sGear.stuckTo = a;
            sGear.stuckId = a->id;
            break;
        }
        if (!sGear.stuck && link->meleeWeaponState && gPackEv.ground)
        {
            to = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 44.f, 0.f);
            if (Brawl_Blocked(play, &link->actor.world.pos, &to))
            {
                sGear.stuck = 2;
                sGear.stuckAt = Gear_Along(link, 26.f);
            }
        }
        if (!sGear.stuck)
            return;
        sGear.pulls = PLUNGE_PULLS;
        PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        PlaySound(NA_SE_EN_FALL_CATCH);
        Pack_Note(play, "SPLUTCH!", 0xffa0a0ff);
        return;
    }
    if (sGear.stuck == 1 && (!Brawl_EnemyOk(play, sGear.stuckTo) || sGear.stuckTo->id != sGear.stuckId || !Pack_LiveEnemy(sGear.stuckTo)))
    {
        sGear.stuck = 0;
        sGear.stuckTo = NULL;
        return;
    }
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        if (sGear.stuck == 1)
            sGear.stuckTo->freezeTimer = 0;
        sGear.stuck = 0;
        return;
    }
    input = Wild_Input(play);
    yaw = link->actor.shape.rot.y;
    if (input->press.button & B_BUTTON)
    {
        sGear.pull = 7;
        PlaySound(sGear.pulls & 1 ? NA_SE_EV_DIG_UP : NA_SE_EN_AWA_BOUND);
        if (!--sGear.pulls)
        {
            Gear_Pop(play, link);
            return;
        }
    }
    Brawl_Release(input, B_BUTTON | A_BUTTON);
    if (sGear.stuck == 1)
    {
        /* Wherever he goes, it comes along */
        to = Wild_Ahead(&link->actor.world.pos, yaw, 46.f + sGear.pull * -1.5f, 0.f);
        to.y = Brawl_FloorAt(play, &to, 40.f);
        if (fabsf(to.y - link->actor.world.pos.y) > 70.f)
            to.y = link->actor.world.pos.y;
        sGear.stuckTo->world.pos = sGear.stuckTo->prevPos = to;
        sGear.stuckTo->velocity.y = 0.f;
        Brawl_Hold(sGear.stuckTo);
        sGear.stuckAt = to;
        sGear.stuckAt.y += Wild_Middle(sGear.stuckTo);
        if (LINK_SPEED(link) > 3.6f)
            LINK_SPEED(link) = 3.6f;
        if (LINK_SPEED(link) > 1.f && sGear.frames % 6 == 0)
            Pack_Burst(&to, PART_SMOKE, 1, 2.f, 0xc8b8a0a0);
        return;
    }
    /* To the wall, and him with it */
    LINK_SPEED(link) = 0.f;
    if (Brawl_StickAmount(input) > 40.f && Math_CosS(Brawl_StickYaw(play, input) - yaw) < -0.5f && sGear.frames % 12 == 0)
    {
        sGear.pull = 7;
        PlaySound(NA_SE_EN_AWA_BOUND);
        if (!--sGear.pulls)
        {
            Gear_Pop(play, link);
            return;
        }
    }
    Brawl_BlockInput(input);
}

static void Gear_DrawPlunger(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hand;

    K3_Begin(play, 0);
    if (!sGear.stuck)
    {
        K3_ModelR(K3M_PLUNGER, &sGear.hand, 350.f, 350.f, 0.f, 0, 0, 0, 100.f, 100.f, 100.f, 0);
        return;
    }
    /* From his hand to what it is stuck to, stretched when he pulls */
    hand = link->bodyPartsPos[BP_L_HAND];
    K3_Frame(&f, &hand, 0, Wild_Yaw(&hand, &sGear.stuckAt) - 0x4000, Wild_Way(sGear.stuckAt.y - hand.y, Wild_DistXZ(&hand, &sGear.stuckAt)), 1.f);
    K3_ModelR(K3M_PLUNGER, &f, 0.f, 0.f, 0.f, 0, 0, 0, Wild_Clamp(Wild_Dist(&hand, &sGear.stuckAt) / 29.f, 0.6f, 2.f), 1.f - sGear.pull * 0.03f, 1.f - sGear.pull * 0.03f, 0);
}

/*
 * Leaf Blower
 */
static void Gear_Blow(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_NPC };
    Input* input;
    Vec3f from;
    Vec3f to;
    f32 d;
    s16 yaw;
    s16 way;
    int n;

    yaw = link->actor.shape.rot.y;
    for (n = 0; n < LEAVES; ++n)
    {
        if (!sGear.leaves[n].life)
            continue;
        sGear.leaves[n].life--;
        sGear.leaves[n].spin += 0x900;
        sGear.leaves[n].vel.y += Pack_RandF(-0.5f, 0.45f);
        sGear.leaves[n].vel.x *= 0.96f;
        sGear.leaves[n].vel.z *= 0.96f;
        sGear.leaves[n].pos.x += sGear.leaves[n].vel.x;
        sGear.leaves[n].pos.y += sGear.leaves[n].vel.y;
        sGear.leaves[n].pos.z += sGear.leaves[n].vel.z;
    }
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    sGear.blow = (input->cur.button & B_BUTTON) && Pack_Free(link) && !(link->stateFlags1 & P1_FIRST_PERSON);
    Brawl_Release(input, B_BUTTON);
    if (!sGear.blow)
        return;
    if (sGear.frames % 5 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_WIND_TRAP));
    from = Wild_Ahead(&link->actor.world.pos, yaw, 30.f, 24.f);
    for (int k = 0; k < 2; ++k)
    {
        for (n = 0; n < LEAVES && sGear.leaves[n].life; ++n)
            ;
        if (n == LEAVES)
            break;
        way = yaw + (s16)Pack_RandF(-0x900, 0x900);
        sGear.leaves[n].pos = from;
        sGear.leaves[n].vel.x = Math_SinS(way) * 17.f;
        sGear.leaves[n].vel.y = Pack_RandF(-0.5f, 2.f);
        sGear.leaves[n].vel.z = Math_CosS(way) * 17.f;
        sGear.leaves[n].life = 22 + Pack_Rand(12);
        sGear.leaves[n].spin = (s16)Pack_Rand(0x10000);
    }
    if (sGear.frames & 1)
        Pack_Burst(&from, PART_SMOKE, 1, 2.f, 0xffffff50);
    for (int c = 0; c < 3; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Wild_IsPot(a) || a == link->heldActor : !Pack_Person(a))
                continue;
            d = Wild_DistXZ(&a->world.pos, &link->actor.world.pos);
            way = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
            if (d > BLOW_REACH || Math_CosS(way - yaw) < 0.8f)
                continue;
            to = Wild_Ahead(&a->world.pos, way, 60.f, 0.f);
            Brawl_StepToward(play, a, &to, 16.f * (1.f - d / BLOW_REACH) + 5.f);
            a->shape.rot.y += 0x1400;
            if (c == 0)
                Wild_Stun(a, 4);
            else if (c == 1 && Brawl_Blocked(play, &a->world.pos, &to))
                Wild_Hit(play, a);
        }
    }
    /* And him the other way */
    Pack_Push(Math_SinS(yaw + 0x8000) * 5.5f, Math_CosS(yaw + 0x8000) * 5.5f);
}

static void Gear_DrawBlower(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f p;
    f32 shake;

    K3_Begin(play, 0);
    if (Wild_Visible(link))
    {
        /* On his back the motor, at his side the pipe */
        shake = sGear.blow ? Pack_RandF(-0.6f, 0.6f) : 0.f;
        p = link->bodyPartsPos[BP_WAIST];
        p.y += 7.f + shake;
        K3_Frame(&f, &p, 0, link->actor.shape.rot.y, 0, 1.f);
        K3_ModelR(K3M_LEAF_BLOWER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    }
    for (int n = 0; n < LEAVES; ++n)
    {
        if (!sGear.leaves[n].life)
            continue;
        K3_Frame(&f, &sGear.leaves[n].pos, sGear.leaves[n].spin, (s16)(sGear.leaves[n].spin * 3), (s16)(sGear.leaves[n].spin / 2), sGear.leaves[n].life < 6 ? sGear.leaves[n].life * 0.16f : 1.f);
        K3_Model(K3M_DEAD_LEAF, &f, n % 3 == 0 ? 0xd06820ff : n % 3 == 1 ? 0xe0a828ff : 0x98a038ff);
    }
}

/*
 * Backfire
 */
static int Gear_Seen(Actor* a)
{
    for (int i = 0; i < SEEN; ++i)
        if (sGear.seen[i] == a)
            return 1;
    sGear.seen[sGear.seenAt] = a;
    sGear.seenAt = (sGear.seenAt + 1) % SEEN;
    return 0;
}

static void Gear_Backfire(PlayState* play, Player* link)
{
    s16 yaw;
    int there;

    /* Those gone may leave their place in memory to the next one */
    for (int i = 0; i < SEEN; ++i)
    {
        if (!sGear.seen[i])
            continue;
        there = Brawl_ActorOk(play, sGear.seen[i], ACTORCAT_ITEMACTION) || Brawl_ActorOk(play, sGear.seen[i], ACTORCAT_EXPLOSIVE);
        if (!there)
            sGear.seen[i] = NULL;
    }
    yaw = link->actor.shape.rot.y;
    EACH_ACTOR(a, play, ACTORCAT_ITEMACTION)
    {
        if (a->id != ACTOR_EN_ARROW || a->parent || !a->update || a->speed <= 1.f || Brawl_IsMine(a) || Gear_Seen(a))
            continue;
        if (Wild_Dist(&a->world.pos, &link->bodyPartsPos[BP_WAIST]) > 200.f)
            continue;
        a->world.pos = Wild_Ahead(&link->bodyPartsPos[BP_WAIST], yaw, -24.f, 10.f);
        a->prevPos = a->world.pos;
        a->world.rot.y += 0x8000;
        a->shape.rot.y += 0x8000;
        a->velocity.x = -a->velocity.x;
        a->velocity.z = -a->velocity.z;
        Pack_Burst(&a->world.pos, PART_SMOKE, 10, 5.f, 0x505050d0);
        Pack_Burst(&a->world.pos, PART_FLAME, 5, 4.f, 0xffa040ff);
        ChaosBase_Fling(yaw, 6.f, 5);
        PlaySound(NA_SE_IT_BOMB_UNEXPLOSION);
    }
    EACH_ACTOR(a, play, ACTORCAT_EXPLOSIVE)
    {
        if (!a->update || a->parent || a == link->heldActor || Wild_Dist(&a->world.pos, &link->actor.world.pos) > 90.f || Brawl_IsMine(a) || Gear_Seen(a))
            continue;
        /* Out of the back of the hand */
        a->world.pos = Wild_Ahead(&link->actor.world.pos, yaw, -30.f, 20.f);
        a->prevPos = a->world.pos;
        a->world.rot.y = yaw + 0x8000;
        a->shape.rot.y = yaw + 0x8000;
        Pack_Burst(&a->world.pos, PART_SMOKE, 8, 4.f, 0x505050d0);
        PlaySound(SFX_SWING);
    }
}

/*
 * Haunted Backpack
 */
static void Gear_Haunt(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f at;
    Actor* foe;
    f32 d;
    s16 round;

    at = link->bodyPartsPos[BP_WAIST];
    at.y += 6.f;
    /* A slow round over his head, each one looking for its moment */
    for (int i = 0; i < HAUNTS; ++i)
    {
        round = (s16)(sGear.frames * 0x160 + i * (0x10000 / HAUNTS));
        to = Wild_Ahead(&link->actor.world.pos, round, 46.f, 58.f + 8.f * Math_SinS((s16)(sGear.frames * 0x480 + i * 0x4000)));
        sGear.haunts[i].pos.x += (to.x - sGear.haunts[i].pos.x) * 0.22f;
        sGear.haunts[i].pos.y += (to.y - sGear.haunts[i].pos.y) * 0.22f;
        sGear.haunts[i].pos.z += (to.z - sGear.haunts[i].pos.z) * 0.22f;
        if (sGear.haunts[i].act)
            sGear.haunts[i].act--;
        /* Now at him, now at somebody else */
        foe = (sGear.frames / 90 + i) & 1 ? Brawl_NearestEnemy(play, &link->actor.world.pos, 600.f) : NULL;
        to = foe ? foe->focus.pos : at;
        Math_ScaledStepToS(&sGear.haunts[i].yaw, Wild_Yaw(&sGear.haunts[i].pos, &to), 0x900);
        Math_ScaledStepToS(&sGear.haunts[i].pitch, -Wild_Way(to.y - sGear.haunts[i].pos.y, Wild_DistXZ(&sGear.haunts[i].pos, &to)), 0x900);
        if (!gChaosState.ctrl)
            continue;
        if (sGear.haunts[i].wait)
        {
            sGear.haunts[i].wait--;
            continue;
        }
        sGear.haunts[i].act = 12;
        switch (i)
        {
        case HAUNT_BOW:
            sGear.haunts[i].wait = FPS + FPS / 2 + Pack_Rand(FPS);
            foe = Brawl_Arrow(play, &sGear.haunts[i].pos, -sGear.haunts[i].pitch, sGear.haunts[i].yaw, ARROW_PLAIN);
            if (foe && gSave.info.inventory.ammo[ITS_NATIVE_BOW] > 0)
                gSave.info.inventory.ammo[ITS_NATIVE_BOW]--;
            sGear.shot = foe;
            sGear.shotLife = 30;
            PlaySound(NA_SE_IT_ARROW_SHOT);
            break;
        case HAUNT_BOMB:
            sGear.haunts[i].wait = 3 * FPS + Pack_Rand(2 * FPS);
            if (sGear.fuse)
                break;
            sGear.dropped = sGear.haunts[i].pos;
            sGear.dropV = 0.f;
            sGear.fuse = 2 * FPS;
            if (gSave.info.inventory.ammo[ITS_NATIVE_BOMBS] > 0)
                gSave.info.inventory.ammo[ITS_NATIVE_BOMBS]--;
            PlaySound(NA_SE_PL_PULL_UP_POT);
            break;
        case HAUNT_HOOK:
            sGear.haunts[i].wait = 3 * FPS + Pack_Rand(FPS);
            if (sGear.hooked)
                break;
            sGear.hooked = 1;
            sGear.hook = sGear.haunts[i].pos;
            PlaySound(SFX_LOOP(NA_SE_IT_HOOKSHOT_CHAIN));
            break;
        }
    }
    /* His own arrow, at him */
    if (sGear.shotLife)
    {
        sGear.shotLife--;
        if (!Brawl_ActorOk(play, sGear.shot, ACTORCAT_ITEMACTION) || sGear.shot->speed < 1.f)
            sGear.shotLife = 0;
        else if (Wild_Dist(&sGear.shot->world.pos, &at) < 24.f)
        {
            Actor_Kill(sGear.shot);
            sGear.shotLife = 0;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&at, PART_STAR, 7, 4.f, 0xffe060ff);
            PlaySound(SFX_STRIKE);
        }
    }
    if (sGear.fuse)
    {
        d = Brawl_FloorAt(play, &sGear.dropped, 20.f) + 10.f;
        sGear.dropV -= 1.f;
        sGear.dropped.y += sGear.dropV;
        if (sGear.dropped.y < d)
        {
            sGear.dropped.y = d;
            if (sGear.dropV < -3.f)
                PlaySound(SFX_BOUND);
            sGear.dropV = sGear.dropV < -3.f ? sGear.dropV * -0.4f : 0.f;
        }
        if (sGear.frames % 3 == 0)
            PlaySound(SFX_FUSE);
        if (!--sGear.fuse)
            Pack_Explode(play, &sGear.dropped);
    }
    switch (sGear.hooked)
    {
    case 1:
        to = Wild_Ahead(&sGear.hook, sGear.haunts[HAUNT_HOOK].yaw, 17.f, 0.f);
        to.y += (at.y - sGear.hook.y) * 0.3f;
        sGear.hook = to;
        if (gChaosState.ctrl && Wild_Dist(&sGear.hook, &at) < 28.f && Pack_Free(link))
        {
            sGear.hooked = 2;
            PlaySound(NA_SE_IT_HOOKSHOT_STICK_OBJ);
            Pack_Voice(link, VOICE_SURPRISE);
            break;
        }
        if (Wild_Dist(&sGear.hook, &sGear.haunts[HAUNT_HOOK].pos) > HOOK_REACH)
            sGear.hooked = 3;
        break;
    case 2:
        /* Hoisted a little, dropped, let go */
        sGear.hooked = 3;
        ChaosBase_Fling(Wild_Yaw(&link->actor.world.pos, &sGear.haunts[HAUNT_HOOK].pos), 13.f, 12);
        Zany_Launch(link, 9.f);
        Pack_Note(play, "Yoink!", 0xc0d0ffff);
        break;
    case 3:
        sGear.hook.x += (sGear.haunts[HAUNT_HOOK].pos.x - sGear.hook.x) * 0.35f;
        sGear.hook.y += (sGear.haunts[HAUNT_HOOK].pos.y - sGear.hook.y) * 0.35f;
        sGear.hook.z += (sGear.haunts[HAUNT_HOOK].pos.z - sGear.hook.z) * 0.35f;
        if (Wild_Dist(&sGear.hook, &sGear.haunts[HAUNT_HOOK].pos) < 16.f)
            sGear.hooked = 0;
        break;
    }
}

static void Gear_DrawHaunt(PlayState* play)
{
    MtxF f;
    Vec3f p;
    f32 back;
    f32 n;

    K3_Begin(play, 0);
    for (int i = 0; i < HAUNTS; ++i)
    {
        back = sGear.haunts[i].act ? sGear.haunts[i].act * 0.6f : 0.f;
        p = Wild_Ahead(&sGear.haunts[i].pos, sGear.haunts[i].yaw, -back, 0.f);
        K3_Frame(&f, &p, sGear.haunts[i].pitch, sGear.haunts[i].yaw, (s16)(Math_SinS((s16)(sGear.frames * 0x700 + i * 0x2000)) * 0x500), 1.f);
        if (i == HAUNT_BOMB)
            K3_Bomb(&f, 0);
        else
            K3_Model(i == HAUNT_BOW ? K3M_HAUNTED_BOW : K3M_HAUNTED_HOOK, &f, 0);
    }
    if (sGear.fuse)
    {
        K3_Frame(&f, &sGear.dropped, 0, 0, 0, 1.f);
        K3_Bomb(&f, sGear.fuse < FPS && (sGear.fuse & 2));
    }
    if (sGear.hooked)
    {
        n = Wild_Dist(&sGear.haunts[HAUNT_HOOK].pos, &sGear.hook) / 9.f;
        for (int i = 0; i < (int)n && i < 26; ++i)
        {
            p.x = sGear.haunts[HAUNT_HOOK].pos.x + (sGear.hook.x - sGear.haunts[HAUNT_HOOK].pos.x) * i / n;
            p.y = sGear.haunts[HAUNT_HOOK].pos.y + (sGear.hook.y - sGear.haunts[HAUNT_HOOK].pos.y) * i / n;
            p.z = sGear.haunts[HAUNT_HOOK].pos.z + (sGear.hook.z - sGear.haunts[HAUNT_HOOK].pos.z) * i / n;
            K3_Frame(&f, &p, 0, sGear.haunts[HAUNT_HOOK].yaw, (i & 1) ? 0x4000 : 0, 1.7f);
            K3_Model(K3M_CHAIN_LINK, &f, 0);
        }
        K3_Frame(&f, &sGear.hook, 0, sGear.haunts[HAUNT_HOOK].yaw, 0, 0.8f);
        K3_Model(K3M_GRAPNEL, &f, 0);
    }
    /* A cold light around each */
    K3_Begin(play, 1);
    for (int i = 0; i < HAUNTS; ++i)
        K3_Halo(&sGear.haunts[i].pos, 40.f + 6.f * Math_SinS((s16)(sGear.frames * 0x600 + i * 0x3000)), 0x80b0ff70);
}

/*
 * Hearts for Ammo
 */
static void Gear_Ammo(PlayState* play, Player* link)
{
    s8* ammo;
    int spent;

    spent = 0;
    for (int i = 0; i < (int)ARRAY_COUNT(kAmmo); ++i)
    {
        ammo = (s8*)&gSave.info.inventory.ammo[kAmmo[i]];
        if (sGear.hadSet && gChaosState.ctrl && *ammo < sGear.had[i] && sGear.had[i] - *ammo <= 3)
        {
            /* Back it goes into the quiver; the heart doesn't */
            *ammo = sGear.had[i];
            spent = 1;
        }
        sGear.had[i] = *ammo;
    }
    sGear.hadSet = 1;
    if (!spent)
        return;
    Pack_Hurt(play, link, ONE_HEART, 0);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 6, 5.f, 0xff4060ff);
    Pack_Note(play, "-1 heart", 0xff6080ff);
    PlaySound(NA_SE_SY_HITPOINT_ALARM);
}

/*
 * The hooks
 */
static int Gear_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SQUEAKY_HAMMER:
    case CHAOS_OVERGROWN_SWORD:
    case CHAOS_RUBBER_SWORD:
    case CHAOS_PROP_SWORD:
    case CHAOS_FRYING_PAN:
    case CHAOS_PLUNGER:
        return Brawl_SwordOnB();
    case CHAOS_HEARTS_FOR_AMMO:
    case CHAOS_BACKFIRE:
        for (int i = 0; i < (int)ARRAY_COUNT(kAmmo); ++i)
            if (gSave.info.inventory.items[kAmmo[i]] != ITEM_NONE)
                return 1;
        return 0;
    }
    return 1;
}

static void Gear_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SQUEAKY_HAMMER:
        memset(sGear.pegs, 0, sizeof(sGear.pegs));
        sGear.squash = 0;
        break;
    case CHAOS_OVERGROWN_SWORD:
        sGear.grow = 1.f;
        sGear.drag = sGear.hitCount = 0;
        break;
    case CHAOS_RUBBER_SWORD:
        sGear.bend = sGear.wobble = 0;
        break;
    case CHAOS_PROP_SWORD:
        sGear.prop = Pack_Rand(PROPS);
        sGear.propPop = 12;
        sGear.hitCount = 0;
        break;
    case CHAOS_FRYING_PAN:
        memset(sGear.rocks, 0, sizeof(sGear.rocks));
        sGear.ring = 0;
        break;
    case CHAOS_PLUNGER:
        sGear.stuck = sGear.pull = sGear.plungeWait = 0;
        sGear.stuckTo = NULL;
        break;
    case CHAOS_LEAF_BLOWER:
        memset(sGear.leaves, 0, sizeof(sGear.leaves));
        sGear.blow = 0;
        break;
    case CHAOS_BACKFIRE:
        memset(sGear.seen, 0, sizeof(sGear.seen));
        break;
    case CHAOS_HAUNTED_BACKPACK:
        for (int i = 0; i < HAUNTS; ++i)
        {
            /* Out of the bag on his back */
            sGear.haunts[i].pos = link->bodyPartsPos[BP_WAIST];
            sGear.haunts[i].wait = FPS + i * FPS * 2 / 3;
            sGear.haunts[i].act = 0;
        }
        sGear.fuse = sGear.hooked = sGear.shotLife = 0;
        PlaySound(NA_SE_EN_PO_LAUGH);
        break;
    case CHAOS_HEARTS_FOR_AMMO:
        sGear.hadSet = 0;
        break;
    }
}

static void Gear_End(PlayState* play, int effect)
{
    Actor* a;

    if (effect == CHAOS_SQUEAKY_HAMMER)
    {
        for (int n = 0; n < PEGS; ++n)
        {
            a = sGear.pegs[n].actor;
            if (!a || !Brawl_EnemyOk(play, a) || a->id != sGear.pegs[n].id)
                continue;
            a->world.pos = sGear.pegs[n].pos;
            a->freezeTimer = 0;
        }
    }
    if (effect == CHAOS_PLUNGER && sGear.stuck == 1 && Brawl_EnemyOk(play, sGear.stuckTo))
        sGear.stuckTo->freezeTimer = 0;
}

static void Gear_NewScene(void)
{
    memset(sGear.pegs, 0, sizeof(sGear.pegs));
    memset(sGear.rocks, 0, sizeof(sGear.rocks));
    memset(sGear.leaves, 0, sizeof(sGear.leaves));
    memset(sGear.seen, 0, sizeof(sGear.seen));
    sGear.hitCount = sGear.stuck = sGear.pull = sGear.blow = sGear.fuse = sGear.hooked = sGear.shotLife = sGear.hadSet = sGear.handSet = 0;
    sGear.stuckTo = sGear.shot = NULL;
}

static void Gear_Update(PlayState* play, Player* link)
{
    sGear.frames++;
    if (Gear_On(CHAOS_SQUEAKY_HAMMER))
        Gear_Squeak(play, link);
    if (Gear_On(CHAOS_OVERGROWN_SWORD))
        Gear_Grow(play, link);
    if (Gear_On(CHAOS_RUBBER_SWORD))
        Gear_Rubber(play, link);
    if (Gear_On(CHAOS_PROP_SWORD))
        Gear_Prop(play, link);
    if (Gear_On(CHAOS_FRYING_PAN))
        Gear_Pan(play, link);
    if (Gear_On(CHAOS_PLUNGER))
        Gear_Plunge(play, link);
    if (Gear_On(CHAOS_LEAF_BLOWER))
        Gear_Blow(play, link);
    if (Gear_On(CHAOS_BACKFIRE))
        Gear_Backfire(play, link);
    if (Gear_On(CHAOS_HAUNTED_BACKPACK))
        Gear_Haunt(play, link);
    if (Gear_On(CHAOS_HEARTS_FOR_AMMO))
        Gear_Ammo(play, link);
}

static void Gear_PreDraw(PlayState* play)
{
    sGear.swordOk = Gear_On(CHAOS_OVERGROWN_SWORD) && Gear_SwordModel(&sGear.swordObj, &sGear.swordDl, &sGear.swordHalf);
}

static void Gear_LinkMatrix(Actor* link, PlayState* play)
{
    sGear.handSet = 0;
}

static void Gear_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    link = GET_PLAYER(play);
    if (limbIndex == LIMB_L_HAND && *dList && Gear_Swapped())
    {
        K3_LimbFrame(&sGear.hand, pos, rot);
        sGear.handSet = Gear_Holds(link);
        if (!Gear_On(CHAOS_OVERGROWN_SWORD) || sGear.swordOk)
            Gear_EmptyHand(link, dList);
        return;
    }
    if (Gear_On(CHAOS_OVERGROWN_SWORD) && sGear.drag)
    {
        /* Both hands behind him, bent under its weight */
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = limbIndex == LIMB_L_SHOULDER ? 0x500 : -0x500;
            rot->z = -0x2c00;
        }
        else if (limbIndex == LIMB_UPPER)
            rot->z += 0x1000;
    }
    if (Gear_On(CHAOS_PLUNGER) && sGear.stuck)
    {
        if (limbIndex == LIMB_L_SHOULDER || limbIndex == LIMB_R_SHOULDER)
        {
            rot->x = 0;
            rot->y = limbIndex == LIMB_L_SHOULDER ? 0x700 : -0x700;
            rot->z = 0x4000;
        }
        else if (limbIndex == LIMB_UPPER)
            rot->z -= sGear.pull * 0x300;
    }
    if (Gear_On(CHAOS_LEAF_BLOWER) && sGear.blow && limbIndex == LIMB_L_SHOULDER)
    {
        rot->x = 0;
        rot->y = 0x300;
        rot->z = 0x2400;
    }
}

static void Gear_DrawWorld(PlayState* play)
{
    Player* link;
    int shown;
    f32 k;

    link = GET_PLAYER(play);
    if (!link)
        return;
    shown = sGear.handSet && Wild_Visible(link);
    if (Gear_On(CHAOS_SQUEAKY_HAMMER))
    {
        Gear_DrawPegs(play);
        if (shown)
        {
            K3_Begin(play, 0);
            k = sGear.squash ? 1.f - sGear.squash * 0.05f : 1.f;
            K3_ModelR(K3M_TOY_HAMMER, &sGear.hand, 350.f, 350.f, 0.f, 0, 0, 0, 100.f, 100.f * k, 100.f * (2.f - k), 0);
        }
    }
    if (Gear_On(CHAOS_OVERGROWN_SWORD) && (shown || (sGear.drag && Wild_Visible(link))))
        Gear_DrawGrown(play, link);
    if (Gear_On(CHAOS_RUBBER_SWORD) && shown)
        Gear_DrawRubber(play);
    if (Gear_On(CHAOS_PROP_SWORD) && shown)
        Gear_DrawProp(play);
    if (Gear_On(CHAOS_FRYING_PAN))
    {
        Gear_DrawRocks(play);
        if (shown)
            K3_ModelR(K3M_FRYING_PAN, &sGear.hand, 350.f, 350.f, 0.f, (s16)(sGear.ring ? Math_SinS((s16)(sGear.ring * 0x5000)) * sGear.ring * 0xa0 : 0.f), 0, 0, 100.f, 100.f, 100.f, 0);
    }
    if (Gear_On(CHAOS_PLUNGER) && (shown || sGear.stuck))
        Gear_DrawPlunger(play, link);
    if (Gear_On(CHAOS_LEAF_BLOWER))
        Gear_DrawBlower(play, link);
    if (Gear_On(CHAOS_HAUNTED_BACKPACK))
        Gear_DrawHaunt(play);
}

const ChaosPart kZanyGear = {
    .canPick    = Gear_CanPick,
    .start      = Gear_Start,
    .end        = Gear_End,
    .update     = Gear_Update,
    .newScene   = Gear_NewScene,
    .preDraw    = Gear_PreDraw,
    .linkMatrix = Gear_LinkMatrix,
    .limb       = Gear_Limb,
    .drawWorld  = Gear_DrawWorld,
};
