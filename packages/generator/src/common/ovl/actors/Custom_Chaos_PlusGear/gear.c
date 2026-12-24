/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): Zelda's items
 * and magic, and the lucky breaks.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"
#include <combo/common/actors/En_GirlA.h>

#define MAX_FLAMES      12
#define FLAME_LIFE      (2 * FPS)
#define MAX_SHOPS       16

#if defined(GAME_OOT)
# define DUMMY_MSG              0xb4
# define MSG_BUFFER_PTR(play)   ((play)->msgCtx.font.msgBuf)
#else
# define DUMMY_MSG              0x52
# define MSG_BUFFER_PTR(play)   ((play)->msgCtx.font.textBuffer.schar)
#endif

typedef struct
{
    Vec3f   pos;
    u8      life;
}
GearFlame;

typedef struct
{
    Actor*  actor;
    s16     price;
}
GearShop;

static struct
{
    /* Fire Trail */
    GearFlame   flames[MAX_FLAMES];
    u8          flameNext;
    u8          flameWait;
    /* Din's Fire Hiccups, Hookshot Yank, Leaky Bomb Bag, Arrow Rain */
    u8          hiccupWait;
    u8          domeLeft;       /* Majora's Mask: the fire dome of its own */
    Vec3f       domePos;
    u8          yankWait;
    u8          yankLeft;
    Vec3f       yankPos;
    u8          leakWait;
    u8          rainWait;
    /* Megaton Steps */
    f32         walked;
    Vec3f       lastPos;
    /* Spin to Win and Jump Attack Only: frames into what B was turned into */
    u8          spinStep;
    s16         spinBase;
    u8          jumpStep;
    /* Owl Advice */
    u8          owlOn;
    u8          owlText;
    /* Golden Hour */
    u8          goldQuiet;
    /* Free Shopping */
    GearShop    shops[MAX_SHOPS];
    u8          shopCount;
    /* Bodyguard Fairy */
    s16         fairyAngle;
    u8          fairyWait;
    u8          zapLeft;
    Vec3f       zapFrom;
    Vec3f       zapTo;
    /* Statue Link */
    u8          statue;
}
sGear;

static const char* const kOwl[] = {
    "Hoo hoo! Did you know? If you walk forward, you will go forward!",
    "Hoo! A sword is sharp on the pointy end. Remember that, young one.",
    "The sky is up, and the ground is down. Do not mix them up! Hoo hoo!",
    "Hoot! When your hearts run out, you will probably feel bad.",
    "Doors are for walking through. Walls are not. Hoo hoo!",
    "Rupees are money. Spend them on things. Or don't! Hoo!",
    "If you can see an enemy, it can probably see you too. Hoo!",
    "Water is wet, and lava is hot. Try not to confuse the two!",
    "Hoo hoo! I have been watching you. You walk funny.",
    "Bombs explode. That is their whole thing. Hoo!",
};

/*
 * Helpers
 */
#if defined(GAME_OOT)
static int Gear_MagicNear(PlayState* play)
{
    return Plus_FindActor(play, ACTORCAT_ITEMACTION, ACTOR_MAGIC_FIRE) || Plus_FindActor(play, ACTORCAT_ITEMACTION, ACTOR_MAGIC_WIND)
        || Plus_FindActor(play, ACTORCAT_ITEMACTION, ACTOR_MAGIC_DARK);
}
#endif

static void Gear_SpawnBomb(PlayState* play, const Vec3f* pos, s16 fuse)
{
    Actor* bomb;

    bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos->x, pos->y, pos->z, 0, 0, 0, 0);
    if (bomb && fuse)
        BOMB_TIMER(bomb) = fuse;
}

/* The ammo Ammo Crate fills: its slot and its most */
typedef struct
{
    u8  slot;
    u8  max;
}
GearAmmo;

static int Gear_AmmoList(GearAmmo* out)
{
    int n;

    n = 0;
    out[n].slot = ITS_NATIVE_BOMBS;
    out[n++].max = kMaxBombs[gSave.info.inventory.upgrades.bombBag];
    out[n].slot = ITS_NATIVE_BOMBCHU;
    out[n++].max = gMaxBombchu;
    out[n].slot = ITS_NATIVE_BOW;
    out[n++].max = kMaxArrows[gSave.info.inventory.upgrades.quiver];
    out[n].slot = ITS_NATIVE_NUTS;
    out[n++].max = kMaxNuts[gSave.info.inventory.upgrades.dekuNut];
#if defined(GAME_OOT)
    out[n].slot = ITS_OOT_SLINGSHOT;
    out[n++].max = kMaxSeeds[gSave.info.inventory.upgrades.bulletBag];
#endif
    return n;
}

/* fill 0: only says whether any can be filled */
static int Gear_AmmoCrate(int fill)
{
    GearAmmo list[5];
    int n;
    int any;

    n = Gear_AmmoList(list);
    any = 0;
    for (int i = 0; i < n; ++i)
    {
        if (gSave.info.inventory.items[list[i].slot] == ITEM_NONE || !list[i].max)
            continue;
        if ((u8)gSave.info.inventory.ammo[list[i].slot] >= list[i].max)
            continue;
        any = 1;
        if (fill)
            gSave.info.inventory.ammo[list[i].slot] = list[i].max;
    }
    return any;
}

static int Gear_MagicMissing(void)
{
    return gSave.info.playerData.isMagicAcquired && gSaveContext.magicCapacity > 0 && gSave.info.playerData.magic < gSaveContext.magicCapacity;
}

/*
 * Owl Advice: a text box, then the owl's famous question
 */
static void Gear_OwlWrite(PlayState* play)
{
    char* b;
    char* start;

    b = MSG_BUFFER_PTR(play);
    comboTextAppendHeader(&b);
    start = b;
    comboTextAppendStr(&b, kOwl[sGear.owlText]);
    /* (One line: with the empty one, Yes and No, that is all a box holds) */
    comboTextAppendStr(&b, TEXT_BB "Want to hear what I said again?" TEXT_NL TEXT_NL TEXT_CHOICE2 "Yes" TEXT_NL "No" TEXT_END);
    comboTextAutoLineBreaks(start);
}

static void Gear_Owl(PlayState* play)
{
    int state;

    state = Message_GetState(&play->msgCtx);
    if (state == 0)
    {
        sGear.owlOn = 0;
        return;
    }
    if (state != TEXT_STATE_CHOICE || !Message_ShouldAdvance(play))
        return;
    if (play->msgCtx.choiceIndex == 0 && (play->state.input[0].press.button & A_BUTTON))
    {
        /* Yes: all of it again */
        DisplayTextBox2(play, DUMMY_MSG);
        play->msgCtx.stateTimer = 1;
        Gear_OwlWrite(play);
        PlaySound(SFX_OWL);
        return;
    }
    Message_CloseTextbox(play);
    sGear.owlOn = 0;
}

/*
 * Every frame
 */
static void Gear_FireTrail(PlayState* play, Player* link)
{
    GearFlame* f;
    Vec3f pos;
    Vec3f vel;
    u8* wait;

    if (sGear.flameWait)
        sGear.flameWait--;
    else if (Pack_Standing(link) && LINK_SPEED(link) > 1.f)
    {
        f = &sGear.flames[sGear.flameNext];
        sGear.flameNext = (sGear.flameNext + 1) % MAX_FLAMES;
        f->pos = link->actor.world.pos;
        f->life = FLAME_LIFE;
        sGear.flameWait = 4;
    }

    for (int i = 0; i < MAX_FLAMES; ++i)
    {
        f = &sGear.flames[i];
        if (!f->life)
            continue;
        f->life--;
        if (((gChaosState.ticks + i) & 3) == 0)
        {
            pos = f->pos;
            pos.x += Pack_RandF(-6.f, 6.f);
            pos.y += 4.f;
            pos.z += Pack_RandF(-6.f, 6.f);
            vel.x = 0.f;
            vel.y = 1.2f;
            vel.z = 0.f;
            Pack_Particle(&pos, &vel, PART_FLAME, 12, 0xff6020ff);
        }
        /* It burns the enemies that walk into it */
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || !a->draw)
                continue;
            if (Math_Vec3f_DistXZ(&a->world.pos, &f->pos) > 30.f + a->colChkInfo.cylRadius * 0.5f || fabsf(a->world.pos.y - f->pos.y) > 50.f)
                continue;
            wait = Plus_ActorByte(a, BYTE_FIRE, 1);
            if (!wait || *wait)
                continue;
            *wait = FPS;
            Plus_ShootAt(play, a, 30.f, ARROW_LIT);
        }
    }
}

static void Gear_FrostTouch(PlayState* play)
{
    Actor* a;
    Vec3f pos;
    Vec3f vel;

    for (int i = 0; i < gPackEv.enemyHits; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (!gPackEv.swordHit[i] || !Pack_LiveEnemy(a))
            continue;
        Plus_Stun(a, 3 * FPS, COLOR_BLUE, 1);
        Actor_PlaySfx(a, SFX_FREEZE);
        for (int k = 0; k < 6; ++k)
        {
            pos = a->focus.pos;
            vel.x = Pack_RandF(-2.f, 2.f);
            vel.y = Pack_RandF(0.5f, 2.5f);
            vel.z = Pack_RandF(-2.f, 2.f);
            Pack_Particle(&pos, &vel, PART_STAR, 15, 0xc0f0ffff);
        }
    }
}

/* Majora's Mask has no Din's Fire: a dome of fire of its own, growing out
 * of Link and fading, that burns the enemies it reaches (a fire arrow each) */
#define DOME_TIME       26
#define DOME_GROW       12
#define DOME_RADIUS     160.f

static f32 Gear_DomeRadius(void)
{
    f32 t;

    t = (f32)(DOME_TIME - sGear.domeLeft) / DOME_GROW;
    return DOME_RADIUS * (t > 1.f ? 1.f : t);
}

static void Gear_Dome(PlayState* play)
{
    Vec3f pos;
    Vec3f vel;
    f32 r;
    s16 yaw;
    s16 pitch;
    u8* wait;

    sGear.domeLeft--;
    PlaySound(SFX_PILLAR);
    r = Gear_DomeRadius();
    /* Flames on its edge */
    for (int i = 0; i < 3; ++i)
    {
        yaw = (s16)Pack_Rand(0x10000);
        pitch = (s16)Pack_Rand(0x3800);
        pos.x = sGear.domePos.x + r * Math_CosS(pitch) * Math_SinS(yaw);
        pos.y = sGear.domePos.y + r * Math_SinS(pitch);
        pos.z = sGear.domePos.z + r * Math_CosS(pitch) * Math_CosS(yaw);
        vel.x = 0.f;
        vel.y = 1.5f;
        vel.z = 0.f;
        Pack_Particle(&pos, &vel, PART_FLAME, 14, 0xff6020ff);
    }
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (Math_Vec3f_DistXYZ(&a->world.pos, &sGear.domePos) > r + a->colChkInfo.cylRadius * 0.5f)
            continue;
        wait = Plus_ActorByte(a, BYTE_FIRE, 1);
        if (!wait || *wait)
            continue;
        *wait = DOME_TIME;
        Plus_ShootAt(play, a, 30.f, ARROW_LIT);
    }
}

static void Gear_DrawDome(PlayState* play)
{
    f32 r;
    u32 a;

    r = Gear_DomeRadius();
    a = (sGear.domeLeft > DOME_TIME - DOME_GROW) ? 170 : 170 * sGear.domeLeft / (DOME_TIME - DOME_GROW);
    K3_Begin(play, 1);
    K3_Glow(1);
    K3_At(K3_BALL, &sGear.domePos, r * 2.f, 0xff601000 | (a * 2 / 3));
    K3_At(K3_BALL, &sGear.domePos, r * 1.8f, 0xffd04000 | (a / 2));
}

static void Gear_Hiccups(PlayState* play, Player* link)
{
    Vec3f pos;

    if (sGear.hiccupWait)
    {
        sGear.hiccupWait--;
        return;
    }
#if defined(GAME_OOT)
    if (!Pack_Free(link) || (link->stateFlags1 & P1_WATER) || Gear_MagicNear(play))
        return;
#else
    if (!Pack_Free(link) || (link->stateFlags1 & P1_WATER) || sGear.domeLeft)
        return;
#endif
    sGear.hiccupWait = 4 * FPS + Pack_Rand(2 * FPS);
#if defined(GAME_OOT)
    Actor_Spawn(&play->actorCtx, play, ACTOR_MAGIC_FIRE, link->actor.world.pos.x, link->actor.world.pos.y, link->actor.world.pos.z, 0, 0, 0, 0);
#else
    sGear.domeLeft = DOME_TIME;
    sGear.domePos = link->actor.world.pos;
#endif
    Pack_Voice(link, VOICE_SURPRISE);
    pos = link->actor.focus.pos;
    pos.y += 20.f;
    Pack_FloatText(&pos, "*hic*", 0xffa040ff, 0);
}

static void Gear_Lens(PlayState* play)
{
    play->actorCtx.lensActive = 1;
    /* Turned "off" with the item, it would start using magic: it uses none */
    if (gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS)
        gSaveContext.magicState = MAGIC_STATE_IDLE;
}

static void Gear_Yank(PlayState* play, Player* link)
{
    Vec3f from;
    Vec3f to;
    Vec3f hit;
    Vec3f best;
    CollisionPoly* poly;
    s32 bgId;
    f32 bestDist;
    f32 d;
    s16 yaw;
    s16 bestYaw;

    if (sGear.yankLeft)
    {
        sGear.yankLeft--;
        Player_PlaySfx(link, SFX_HOOKSHOT);
        ChaosLink_SafeFall();
        return;
    }
    if (sGear.yankWait)
    {
        sGear.yankWait--;
        return;
    }
    if (!Pack_Standing(link))
        return;
    sGear.yankWait = 5 * FPS + Pack_Rand(2 * FPS);

    /* The nearest wall, looking eight ways */
    from = link->actor.world.pos;
    from.y += 30.f;
    bestDist = 400.f;
    bestYaw = 0;
    for (int i = 0; i < 8; ++i)
    {
        yaw = (s16)(link->actor.shape.rot.y + i * 0x2000);
        to.x = from.x + Math_SinS(yaw) * 400.f;
        to.y = from.y;
        to.z = from.z + Math_CosS(yaw) * 400.f;
        if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, 1, 0, 0, 1, &bgId))
            continue;
        d = Math_Vec3f_DistXZ(&from, &hit);
        if (d > 70.f && d < bestDist)
        {
            bestDist = d;
            best = hit;
            bestYaw = yaw;
        }
    }
    if (bestDist >= 400.f)
        return;
    sGear.yankPos = best;
    sGear.yankLeft = (u8)(bestDist / 20.f) + 2;
    if (sGear.yankLeft > 22)
        sGear.yankLeft = 22;
    ChaosLink_Fling(bestYaw, 20.f, sGear.yankLeft);
    link->actor.velocity.y = 4.f;
    ChaosLink_SafeFall();
    Player_PlaySfx(link, SFX_HOOKSHOT);
}

static void Gear_Megaton(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f zero = { 0.f, 0.f, 0.f };
    f32 d;

    if (!Pack_Standing(link))
    {
        sGear.lastPos = link->actor.world.pos;
        return;
    }
    d = Math_Vec3f_DistXZ(&link->actor.world.pos, &sGear.lastPos);
    sGear.lastPos = link->actor.world.pos;
    if (d > 30.f)
        return;
    sGear.walked += d;
    if (sGear.walked < 160.f)
        return;
    sGear.walked = 0.f;

    /* The pound: a shake, a shockwave, and the enemies close by stunned */
    pos = link->actor.world.pos;
    Plus_Quake(play, 6, 8);
    Player_PlaySfx(link, SFX_HAMMER);
    EffectSsBlast_SpawnWhiteShockwave(play, &pos, &zero, &zero);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || !(a->bgCheckFlags & BGCHECKFLAG_GROUND))
            continue;
        if (Math_Vec3f_DistXZ(&a->world.pos, &pos) < 170.f && fabsf(a->world.pos.y - pos.y) < 60.f)
            Plus_Stun(a, 2 * FPS, COLOR_GRAY, 0);
    }
}

/* Spin to Win: the stick goes round once in four frames, then B: the game's own quick spin */
static void Gear_Spin(PlayState* play, Player* link, Input* input)
{
    s16 angle;

    if (!sGear.spinStep)
    {
        if (!(input->press.button & B_BUTTON) || !Plus_SwordOnB() || !Pack_Standing(link) || link->meleeWeaponState
            || (link->stateFlags1 & (P1_CARRYING | P1_SHIELDING)))
            return;
        sGear.spinBase = (s16)Rand_Next();
    }
    angle = (s16)(sGear.spinBase + sGear.spinStep * 0x4000);
    Plus_SetStick(input, (s8)(-80.f * Math_SinS(angle)), (s8)(80.f * Math_CosS(angle)));
    Plus_Release(input, B_BUTTON);
    if (sGear.spinStep == 3)
    {
        Plus_Press(input, B_BUTTON);
        sGear.spinStep = 0;
        return;
    }
    sGear.spinStep++;
}

/* Jump Attack Only: Z, then A with Z held: the game's own jump attack */
static void Gear_JumpAttack(PlayState* play, Player* link, Input* input)
{
    if (!sGear.jumpStep)
    {
        if (!(input->press.button & B_BUTTON) || !SWORD_IN_HAND(link) || !Pack_Standing(link) || link->meleeWeaponState
            || play->roomCtx.curRoom.behaviorType1 == 2)
            return;
        Plus_Release(input, B_BUTTON);
        Plus_Press(input, Z_TRIG);
        Plus_SetStick(input, 0, 0);
        sGear.jumpStep = 1;
        return;
    }
    Plus_Release(input, B_BUTTON | A_BUTTON);
    input->cur.button |= Z_TRIG;
    input->rel.button &= ~Z_TRIG;
    if (sGear.jumpStep == 1)
    {
        Plus_SetStick(input, 0, 0);
        Plus_Press(input, A_BUTTON);
    }
    if (++sGear.jumpStep > 6)
        sGear.jumpStep = 0;
}

static void Gear_LeakyBag(PlayState* play, Player* link)
{
    Vec3f pos;

    if (sGear.leakWait)
    {
        sGear.leakWait--;
        return;
    }
    if (!Pack_Standing(link))
        return;
    sGear.leakWait = 4 * FPS + Pack_Rand(2 * FPS);
    pos = link->actor.world.pos;
    pos.x -= Math_SinS(link->actor.shape.rot.y) * 15.f;
    pos.z -= Math_CosS(link->actor.shape.rot.y) * 15.f;
    Gear_SpawnBomb(play, &pos, 0);
    PlaySound(SFX_BOUND);
    pos.y += 40.f;
    Pack_FloatText(&pos, "oops", 0xffffffff, 0);
}

static void Gear_ArrowRain(PlayState* play, Player* link)
{
    Actor* target;
    Vec3f from;
    Vec3f to;
    int n;
    int pick;

    if (sGear.rainWait)
    {
        sGear.rainWait--;
        return;
    }
    sGear.rainWait = 5;

    /* Half of them at an enemy close by, the rest anywhere around */
    target = NULL;
    if (Pack_Rand(2))
    {
        n = 0;
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (Pack_LiveEnemy(a) && a->draw && a->xzDistToPlayer < 450.f)
                n++;
        }
        if (n)
        {
            pick = Pack_Rand(n);
            for (Actor* a = Pack_Enemies(play); a; a = a->next)
            {
                if (!Pack_LiveEnemy(a) || !a->draw || a->xzDistToPlayer >= 450.f)
                    continue;
                if (!pick--)
                {
                    target = a;
                    break;
                }
            }
        }
    }
    if (target)
        to = target->focus.pos;
    else
    {
        to = link->actor.world.pos;
        to.x += Pack_RandF(-300.f, 300.f);
        to.z += Pack_RandF(-300.f, 300.f);
    }
    from = to;
    from.x += Pack_RandF(-50.f, 50.f);
    from.y += 220.f;
    from.z += Pack_RandF(-50.f, 50.f);
    Pack_Arrow(play, &from, -Math_Vec3f_Pitch(&from, &to), Math_Vec3f_Yaw(&from, &to), ARROW_PLAIN);
    if (!Pack_Rand(3))
        PlaySound(SFX_ARROW);
}

static void Gear_Statue(Player* link)
{
    if (!sGear.statue)
        return;
    if (link->actor.freezeTimer < 2)
        link->actor.freezeTimer = 2;
    if (link->invincibilityTimer <= 0)
        link->invincibilityTimer = -5;
    Actor_SetColorFilter(&link->actor, COLOR_GRAY, 255, 0, 3);
}

static void Gear_GoldenHour(Player* link)
{
    Vec3f pos;

    if (sGear.goldQuiet)
        sGear.goldQuiet--;
    if (gPackEv.rupees <= 0)
        return;
    Plus_AddRupees(gPackEv.rupees);
    if (!sGear.goldQuiet)
    {
        pos = link->actor.focus.pos;
        pos.y += 25.f;
        Pack_FloatText(&pos, "x2!", 0xffd030ff, 1);
    }
    sGear.goldQuiet = FPS / 2;
}

static void Gear_SharpSword(PlayState* play, Player* link)
{
    u16 damage;

    if (!link->meleeWeaponState)
        return;
    /* A hit the enemy hasn't taken yet: twice as much */
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
            continue;
        damage = a->colChkInfo.damage * 2;
        a->colChkInfo.damage = (damage > 255) ? 255 : (u8)damage;
        Pack_Burst(&a->focus.pos, PART_STAR, 6, 5.f, 0xd0f4ffff);
        Pack_FloatText(&a->focus.pos, "x2!", 0xd0f4ffff, 0);
    }
}

static void Gear_ShopFree(PlayState* play)
{
    Actor_EnGirlA* g;
    int i;

    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_GIRLA || !a->update)
                continue;
            g = (Actor_EnGirlA*)a;
            for (i = 0; i < sGear.shopCount; ++i)
            {
                if (sGear.shops[i].actor == a)
                    break;
            }
            if (i == sGear.shopCount)
            {
                if (sGear.shopCount >= MAX_SHOPS || !g->price)
                    continue;
                sGear.shops[sGear.shopCount].actor = a;
                sGear.shops[sGear.shopCount].price = g->price;
                sGear.shopCount++;
            }
            else if (g->price)
                sGear.shops[i].price = g->price;
            g->price = 0;
        }
    }
}

static void Gear_ShopRestore(PlayState* play)
{
    Actor_EnGirlA* g;

    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_GIRLA)
                continue;
            g = (Actor_EnGirlA*)a;
            for (int i = 0; i < sGear.shopCount; ++i)
            {
                if (sGear.shops[i].actor == a && !g->price)
                    g->price = sGear.shops[i].price;
            }
        }
    }
    sGear.shopCount = 0;
}

static void Gear_Fairy(PlayState* play, Player* link)
{
    Actor* best;
    Vec3f fairy;
    Vec3f vel;
    f32 d;
    f32 bestDist;

    sGear.fairyAngle += 0x600;
    fairy = link->actor.world.pos;
    fairy.x += Math_SinS(sGear.fairyAngle) * 45.f;
    fairy.y += 45.f + Math_SinS((s16)(sGear.fairyAngle * 3)) * 6.f;
    fairy.z += Math_CosS(sGear.fairyAngle) * 45.f;
    if ((gChaosState.ticks & 3) == 0)
    {
        vel.x = Pack_RandF(-0.4f, 0.4f);
        vel.y = -0.6f;
        vel.z = Pack_RandF(-0.4f, 0.4f);
        Pack_Particle(&fairy, &vel, PART_STAR, 10, 0xffc0f0ff);
    }
    /* Her light, and what it lights around a zap */
    Pack_SignAt(&fairy, SIGN_LIGHT, 24.f, 0, 0xff80d0b0, 0xffffffff);
    if (sGear.zapLeft)
        Pack_SignAt(&sGear.zapTo, SIGN_LIGHT, 8.f + 7.f * sGear.zapLeft, 0, 0xff80d0c0, 0xffffc0ff);
    if (sGear.zapLeft)
        sGear.zapLeft--;
    if (sGear.fairyWait)
    {
        sGear.fairyWait--;
        return;
    }

    /* The closest enemy within reach: zapped */
    best = NULL;
    bestDist = 170.f;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        d = Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos);
        if (d < bestDist)
        {
            bestDist = d;
            best = a;
        }
    }
    if (!best)
        return;
    sGear.fairyWait = FPS + FPS / 4;
    sGear.zapLeft = 5;
    sGear.zapFrom = fairy;
    sGear.zapTo = best->focus.pos;
    Pack_Arrow(play, &fairy, -Math_Vec3f_Pitch(&fairy, &best->focus.pos), Math_Vec3f_Yaw(&fairy, &best->focus.pos), ARROW_LIGHT);
    Actor_PlaySfx(best, SFX_LIGHT_HIT);
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_GOLDEN_HOUR, SIGN_AIR + ART_TEXTURES + ART_RUPEE, 7, { 0, -6, 0 }, 0, 0xffd838ff },
    { CHAOS_GOLDEN_HOUR, SIGN_AIR + ART_SPARK, 6, { 0, 3, 0 }, 0, 0xffe870ff },
    { CHAOS_SHARP_SWORD, SIGN_GLOW, 46, { 0 }, 0x081828ff, 0xa0e0ff80 },
    { CHAOS_SHARP_SWORD, SIGN_AIR + ART_SPARK, 6, { 0, 6, 0 }, 0, 0xe0f8ffff },
    { CHAOS_FROST_TOUCH, SIGN_AIR + ART_SPARK, 10, { 2, -5, 1 }, 0, 0xb0e8ffff },
    { CHAOS_STATUE_LINK, SIGN_POOL, 30, { 0 }, 0x504c48ff, 0xc8c0b8c0 },
    { CHAOS_FREE_SHOPPING, SIGN_AIR + ART_TEXTURES + ART_STAR, 6, { 0, 5, 0 }, 0, 0xffe060ff },
};

static void Gear_Update(PlayState* play, Player* link)
{
    Input* input;
    u8* wait;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    if (sGear.owlOn)
        Gear_Owl(play);
    if (Pack_Running(CHAOS_LENS_LOCK))
        Gear_Lens(play);
    if (!gChaosState.ctrl)
        return;
    input = &play->state.input[0];

    /* Fire Trail's waits between burns */
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        wait = Plus_ActorByte(a, BYTE_FIRE, 0);
        if (wait && *wait)
            (*wait)--;
    }

    if (Pack_Running(CHAOS_FIRE_TRAIL))
        Gear_FireTrail(play, link);
    if (Pack_Running(CHAOS_FROST_TOUCH))
        Gear_FrostTouch(play);
    if (Pack_Running(CHAOS_DINS_HICCUPS))
        Gear_Hiccups(play, link);
    if (sGear.domeLeft)
        Gear_Dome(play);
    if (Pack_Running(CHAOS_HOOKSHOT_YANK))
        Gear_Yank(play, link);
    if (Pack_Running(CHAOS_MEGATON_STEPS))
        Gear_Megaton(play, link);
    if (Pack_Running(CHAOS_SPIN_TO_WIN))
        Gear_Spin(play, link, input);
    else
        sGear.spinStep = 0;
    if (Pack_Running(CHAOS_JUMP_ATTACK_ONLY))
        Gear_JumpAttack(play, link, input);
    else
        sGear.jumpStep = 0;
    if (Pack_Running(CHAOS_LEAKY_BOMB_BAG))
        Gear_LeakyBag(play, link);
    if (Pack_Running(CHAOS_ARROW_RAIN))
        Gear_ArrowRain(play, link);
    if (Pack_Running(CHAOS_STATUE_LINK))
        Gear_Statue(link);
    if (Pack_Running(CHAOS_GOLDEN_HOUR))
        Gear_GoldenHour(link);
    if (Pack_Running(CHAOS_SHARP_SWORD))
        Gear_SharpSword(play, link);
    if (Pack_Running(CHAOS_FREE_SHOPPING))
        Gear_ShopFree(play);
    if (Pack_Running(CHAOS_BODYGUARD_FAIRY))
        Gear_Fairy(play, link);
}

/*
 * Drawing
 */


/* Hookshot Yank: the chain to the wall, its links turned one way then the other */
static void Gear_WorldChain(PlayState* play, Player* link)
{
    Vec3f hand;
    Vec3f pos;
    MtxF f;
    f32 d;
    s16 yaw;
    s16 pitch;
    int links;

    hand = link->actor.world.pos;
    hand.y += 30.f;
    d = Math_Vec3f_DistXYZ(&hand, &sGear.yankPos);
    yaw = Math_Vec3f_Yaw(&hand, &sGear.yankPos);
    pitch = -Math_Vec3f_Pitch(&hand, &sGear.yankPos);
    links = (int)(d / 9.f);
    links = links < 1 ? 1 : links > 40 ? 40 : links;
    K3_Begin(play, 0);
    for (int i = 0; i < links; ++i)
    {
        pos.x = hand.x + (sGear.yankPos.x - hand.x) * i / links;
        pos.y = hand.y + (sGear.yankPos.y - hand.y) * i / links;
        pos.z = hand.z + (sGear.yankPos.z - hand.z) * i / links;
        K3_Frame(&f, &pos, pitch, yaw, (s16)((i & 1) ? 0x4000 : 0), 1.f);
        K3_ModelR(K3M_CHAIN_LINK, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.5f, 1.5f, 1.6f, 0);
    }
    /* The hook in the wall */
    K3_Frame(&f, &sGear.yankPos, pitch, yaw, 0, 1.f);
    K3_Model(K3M_GRAPNEL, &f, 0);
}

/* Bodyguard Fairy: her light, her four wings beating, and her zaps */
static void Gear_WorldFairy(PlayState* play, Player* link)
{
    Vec3f fairy;
    Vec3f from;
    Vec3f to;
    MtxF f;
    s16 flap;

    fairy = link->actor.world.pos;
    fairy.x += Math_SinS(sGear.fairyAngle) * 45.f;
    fairy.y += 45.f + Math_SinS((s16)(sGear.fairyAngle * 3)) * 6.f;
    fairy.z += Math_CosS(sGear.fairyAngle) * 45.f;
    flap = (s16)(Math_SinS((s16)(gChaosState.ticks * 0x3800)) * 0x1800);
    K3_Begin(play, 1);
    K3_Glow(1);
    K3_Frame(&f, &fairy, 0, (s16)(sGear.fairyAngle + 0x4000), 0, 1.f);
    for (int side = -1; side <= 1; side += 2)
    {
        K3_ModelR(K3M_FAIRY_WING, &f, side * 1.2f, 0.f, -1.f, 0, (s16)(side * (0x1200 + flap)), (s16)(side * 0x0300), side * 0.85f, 0.85f, 0.85f, 0xffb8f4d0);
    }
    K3_Halo(&fairy, 46.f, 0xff90f0a0);
    K3_Halo(&fairy, 20.f, 0xffffffff);
    K3_At(K3_BALL, &fairy, 4.f, 0xffffffff);
    if (!sGear.zapLeft)
        return;
    from = sGear.zapFrom;
    for (int i = 1; i <= 6; ++i)
    {
        to.x = sGear.zapFrom.x + (sGear.zapTo.x - sGear.zapFrom.x) * i / 6.f + (i < 6 ? Pack_RandF(-6.f, 6.f) : 0.f);
        to.y = sGear.zapFrom.y + (sGear.zapTo.y - sGear.zapFrom.y) * i / 6.f + (i < 6 ? Pack_RandF(-6.f, 6.f) : 0.f);
        to.z = sGear.zapFrom.z + (sGear.zapTo.z - sGear.zapFrom.z) * i / 6.f + (i < 6 ? Pack_RandF(-6.f, 6.f) : 0.f);
        K3_Beam(&from, &to, 4.5f, 0xff80d060);
        K3_Beam(&from, &to, 1.5f, (sGear.zapLeft & 1) ? 0xffffa0ff : 0xffffffff);
        from = to;
    }
}

/*
 * The hooks
 */
static int Gear_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_LENS_LOCK:
        return !play->actorCtx.lensActive;
    case CHAOS_SPIN_TO_WIN:
        return Plus_SwordOnB();
    case CHAOS_FROST_TOUCH:
    case CHAOS_ARROW_RAIN:
    case CHAOS_BODYGUARD_FAIRY:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_STATUE_LINK:
        return link && Pack_Standing(link);
    case CHAOS_AMMO_CRATE:
        return Gear_AmmoCrate(0);
    case CHAOS_MAGIC_REFILL:
        return Gear_MagicMissing();
    case CHAOS_FREE_SHOPPING:
        for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
        {
            if (Plus_FindActor(play, cat, ACTOR_EN_GIRLA))
                return 1;
        }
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
    case CHAOS_FIRE_TRAIL:
        for (int i = 0; i < MAX_FLAMES; ++i)
            sGear.flames[i].life = 0;
        break;
    case CHAOS_DINS_HICCUPS:
        sGear.hiccupWait = 2 * FPS;
        break;
    case CHAOS_HOOKSHOT_YANK:
        sGear.yankWait = 2 * FPS;
        sGear.yankLeft = 0;
        break;
    case CHAOS_MEGATON_STEPS:
        sGear.walked = 0.f;
        if (link)
            sGear.lastPos = link->actor.world.pos;
        break;
    case CHAOS_LEAKY_BOMB_BAG:
        sGear.leakWait = 2 * FPS;
        break;
    case CHAOS_STATUE_LINK:
        sGear.statue = 1;
        PlaySound(SFX_STONE);
        break;
    case CHAOS_FREE_SHOPPING:
        sGear.shopCount = 0;
        PlaySound(SFX_FOUND);
        break;
    case CHAOS_BODYGUARD_FAIRY:
        sGear.fairyWait = FPS;
        sGear.zapLeft = 0;
        break;
    }
}

static void Gear_End(PlayState* play, int effect)
{
    Player* link;
    Vec3f pos;
    Vec3f vel;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_LENS_LOCK:
        play->actorCtx.lensActive = 0;
        break;
    case CHAOS_SPIN_TO_WIN:
        sGear.spinStep = 0;
        break;
    case CHAOS_JUMP_ATTACK_ONLY:
        sGear.jumpStep = 0;
        break;
    case CHAOS_STATUE_LINK:
        sGear.statue = 0;
        if (link)
        {
            PlaySound(SFX_ROCK);
            for (int i = 0; i < 8; ++i)
            {
                pos = link->actor.world.pos;
                pos.y += Pack_RandF(5.f, 50.f);
                vel.x = Pack_RandF(-2.f, 2.f);
                vel.y = Pack_RandF(0.f, 2.f);
                vel.z = Pack_RandF(-2.f, 2.f);
                Pack_Particle(&pos, &vel, PART_SMOKE, 20, 0xa0a0a0c0);
            }
        }
        break;
    case CHAOS_FREE_SHOPPING:
        Gear_ShopRestore(play);
        break;
    }
}

static int Gear_Fire(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_OWL_ADVICE:
        if (!Item_SafeToReceive(play) || g.decoysCount)
            return 0;
        sGear.owlText = (u8)Pack_Rand(ARRAY_COUNT(kOwl));
        Message_StartBlocking(play);
        Gear_OwlWrite(play);
        sGear.owlOn = 1;
        PlaySound(SFX_OWL);
        return 1;
    case CHAOS_AMMO_CRATE:
        Gear_AmmoCrate(1);
        PlaySound(SFX_ITEM);
        return 1;
    case CHAOS_MAGIC_REFILL:
        if (gSaveContext.magicState != MAGIC_STATE_IDLE)
            return 0;
        if (Gear_MagicMissing())
            gSave.info.playerData.magic = gSaveContext.magicCapacity;
        PlaySound(SFX_HEAL);
        return 1;
    }
    return -1;
}

static void Gear_NewScene(void)
{
    for (int i = 0; i < MAX_FLAMES; ++i)
        sGear.flames[i].life = 0;
    sGear.yankLeft = 0;
    sGear.domeLeft = 0;
    sGear.spinStep = 0;
    sGear.jumpStep = 0;
    sGear.shopCount = 0;
    sGear.zapLeft = 0;
    sGear.walked = 0.f;
    sGear.lastPos.x = sGear.lastPos.y = sGear.lastPos.z = 0.f;
}

static int Gear_WantsLink(void)
{
    return sGear.domeLeft || sGear.yankLeft || Pack_Running(CHAOS_BODYGUARD_FAIRY);
}

static void Gear_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link && Pack_Running(CHAOS_HOOKSHOT_YANK) && sGear.yankLeft)
        Gear_WorldChain(play, link);
    if (link && Pack_Running(CHAOS_BODYGUARD_FAIRY))
        Gear_WorldFairy(play, link);
    if (sGear.domeLeft)
        Gear_DrawDome(play);
}

static int Gear_Busy(void)
{
    return sGear.owlOn;
}

const ChaosPart kPlusGear = {
    .canPick   = Gear_CanPick,
    .start     = Gear_Start,
    .fire      = Gear_Fire,
    .busy      = Gear_Busy,
    .end       = Gear_End,
    .update    = Gear_Update,
    .newScene  = Gear_NewScene,
    .wantsLink = Gear_WantsLink,
    .drawWorld = Gear_DrawWorld,
};
