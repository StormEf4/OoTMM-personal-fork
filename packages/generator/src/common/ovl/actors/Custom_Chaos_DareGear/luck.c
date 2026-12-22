/*
 * Fork: Chaos Mode's effect pack "Dare" (see dare_local.h): the lucky
 * breaks. Rupee Armor, Bomb Proof, Big Hearts, Three-Hit Shield, Slow Enemies
 * and Unshakable.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Dare/dare_local.h"

#define RUPEES_PER_QUARTER  10
#define SHIELD_HITS         3
#define PIN_TIME            12

static struct
{
    /* Big Hearts */
    s16     capacity;
    /* Three-Hit Shield */
    u8      shield;
    u8      shieldFlash;
    /* Unshakable */
    Vec3f   lastPos;
    Vec3f   pinPos;
    u8      pin;
    u8      lastSet;
}
sLuck;

static void Luck_Text(Player* link, const char* text, u32 rgba)
{
    Vec3f pos;

    pos = link->actor.world.pos;
    pos.y += 70.f;
    Pack_FloatText(&pos, text, rgba, 0);
}

/*
 * Rupee Armor: hits cost rupees instead
 */
static void Luck_RupeeArmor(Player* link)
{
    char buf[8];
    s16 hurt;
    s16 quarters;
    s16 paid;
    s16 back;

    hurt = Dare_HurtTaken();
    if (!hurt)
        return;
    quarters = (hurt + QUARTER_HEART - 1) / QUARTER_HEART;
    paid = gSave.info.playerData.rupees / RUPEES_PER_QUARTER;
    if (paid > quarters)
        paid = quarters;
    if (!paid)
        return;
    back = paid * QUARTER_HEART;
    if (back > hurt)
        back = hurt;
    Pack_SetHealth(gSave.info.playerData.health + back);
    Pack_AddRupees(-paid * RUPEES_PER_QUARTER);
    PlaySound(SFX_RUPEE_COUNT);
    Dare_Copy(buf, "-");
    Dare_Number(buf + 1, paid * RUPEES_PER_QUARTER);
    Luck_Text(link, buf, 0x60ff60ff);
}

/*
 * Bomb Proof: a hit with an explosion nearby is given back
 */
static void Luck_BombProof(PlayState* play, Player* link)
{
    if (!Dare_HurtTaken())
        return;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->update && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < 300.f)
        {
            Pack_SetHealth(gChaosState.health);
            Luck_Text(link, "Bomb proof!", 0xffffffff);
            return;
        }
    }
}

/*
 * Big Hearts: a heart picked up heals five
 */
static void Luck_BigHearts(void)
{
    s16 health;
    s16 gain;

    health = gSave.info.playerData.health;
    if (gSave.info.playerData.healthCapacity != sLuck.capacity)
    {
        sLuck.capacity = gSave.info.playerData.healthCapacity;
        return;
    }
    gain = health - gChaosState.health;
    if (!gChaosState.ctrl || gChaosState.health <= 0 || gain < HALF_HEART)
        return;
    Pack_Heal(gain * 4);
}

/*
 * Three-Hit Shield
 */
static void Luck_Shield(Player* link)
{
    if (sLuck.shieldFlash)
        sLuck.shieldFlash--;
    if (!sLuck.shield || !Dare_HurtTaken())
        return;
    Pack_SetHealth(gChaosState.health);
    sLuck.shield--;
    sLuck.shieldFlash = 8;
    PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
    if (!sLuck.shield)
    {
        Luck_Text(link, "Shield broken!", 0x80e0ffff);
        Pack_End(CHAOS_THREE_HIT_SHIELD);
    }
}

static void Luck_DrawShield(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    int r;
    u32 a;

    link = GET_PLAYER(play);
    if (!link || !sLuck.shield)
        return;
    pos = link->actor.world.pos;
    pos.y += 30.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    r = Dare_Pixels(42.f, w);
    if (r < 6)
        r = 6;
    if (r > 90)
        r = 90;
    a = sLuck.shieldFlash ? 0xff : (u32)(0x70 + 0x30 * Math_SinS((s16)(gChaosState.ticks * 0x800)));
    Pack_Ring(dl, (int)x, (int)y, r, 2, 0x60d0ff00 | a);
    for (int i = 0; i < sLuck.shield; ++i)
        Pack_Circle(dl, (int)x - 8 + i * 8, (int)y - r - 6, 3, 0x80e0ffff);
}

/*
 * Slow Enemies: they miss every other frame
 */
static void Luck_Slow(PlayState* play)
{
    if (play->state.frameCount & 1)
        return;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update || a->colChkInfo.damage || a->colChkInfo.damageEffect)
            continue;
        if (a->freezeTimer < 2)
            a->freezeTimer = 2;
    }
}

/*
 * Unshakable: no knockback, no pushing
 */
static void Luck_Unshakable(Player* link)
{
#if defined(GAME_OOT)
    link->knockbackType = 0;
    link->knockbackSpeed = 0.f;
    link->knockbackYVelocity = 0.f;
#else
    link->unk_B75 = 0;
    link->unk_B78 = 0.f;
    link->unk_B7C = 0.f;
#endif
    link->pushedSpeed = 0.f;
    if (gPackEv.hit && sLuck.lastSet && !(link->stateFlags1 & P1_NOT_FREE))
    {
        sLuck.pinPos = sLuck.lastPos;
        sLuck.pin = PIN_TIME;
    }
    if (sLuck.pin)
    {
        /* Right where the hit found him */
        sLuck.pin--;
        link->actor.world.pos.x = sLuck.pinPos.x;
        link->actor.world.pos.z = sLuck.pinPos.z;
        LINK_SPEED(link) = 0.f;
        if (link->actor.velocity.y > 0.f)
            link->actor.velocity.y = 0.f;
        return;
    }
    sLuck.lastPos = link->actor.world.pos;
    sLuck.lastSet = 1;
}

/*
 * The hooks
 */
static int Luck_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_RUPEE_ARMOR:
        return gSave.info.playerData.rupees >= RUPEES_PER_QUARTER;
    case CHAOS_SLOW_ENEMIES:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Luck_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BIG_HEARTS:
        sLuck.capacity = gSave.info.playerData.healthCapacity;
        break;
    case CHAOS_THREE_HIT_SHIELD:
        sLuck.shield = SHIELD_HITS;
        sLuck.shieldFlash = 0;
        PlaySound(SFX_ITEM);
        break;
    case CHAOS_UNSHAKABLE:
        sLuck.pin = 0;
        sLuck.lastSet = 0;
        break;
    }
}

static void Luck_End(PlayState* play, int effect)
{
    if (effect == CHAOS_THREE_HIT_SHIELD)
        sLuck.shield = 0;
}

static void Luck_Update(PlayState* play, Player* link)
{
    if (!link)
        return;
    if (Pack_Running(CHAOS_RUPEE_ARMOR))
        Luck_RupeeArmor(link);
    if (Pack_Running(CHAOS_BOMB_PROOF))
        Luck_BombProof(play, link);
    if (Pack_Running(CHAOS_BIG_HEARTS))
        Luck_BigHearts();
    if (Pack_Running(CHAOS_THREE_HIT_SHIELD))
        Luck_Shield(link);
    if (Pack_Running(CHAOS_SLOW_ENEMIES))
        Luck_Slow(play);
    if (Pack_Running(CHAOS_UNSHAKABLE))
        Luck_Unshakable(link);
}

static void Luck_NewScene(void)
{
    sLuck.pin = 0;
    sLuck.lastSet = 0;
    sLuck.capacity = gSave.info.playerData.healthCapacity;
}

static void Luck_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_THREE_HIT_SHIELD))
        Luck_DrawShield(play, dl);
}

const DarePart kDareLuck = {
    Luck_CanPick,
    Luck_Start,
    Luck_End,
    NULL,
    Luck_Update,
    Luck_NewScene,
    NULL,
    NULL,
    Luck_DrawHud,
    NULL,
    NULL,
    NULL,
};
