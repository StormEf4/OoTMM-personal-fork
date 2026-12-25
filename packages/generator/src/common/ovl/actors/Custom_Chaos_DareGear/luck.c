/*
 * Fork: Chaos Mode's "Dare" packs (see dare_local.h): the lucky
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
    f32 r;
    u32 a;
    s16 t;

    link = GET_PLAYER(play);
    if (!link || !sLuck.shield)
        return;
    pos = link->actor.world.pos;
    pos.y += 30.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    r = 42.f * 208.f / (w < 1.f ? 1.f : w);
    r = r < 6.f ? 6.f : r > 90.f ? 90.f : r;
    t = (s16)(gChaosState.ticks * 0x500);
    a = sLuck.shieldFlash ? 0xff : (u32)(0x80 + 0x30 * Math_SinS((s16)(t * 2)));
    /* A glass sphere: its shade toward the rim, the rim, a shine at the top left */
    Art_Circle(dl, x, y, r, 0x60c8ff00 | (a / 6));
    Art_Ring(dl, x, y, r, r * 0.3f, 0x50b8ff00 | (a / 3));
    Art_Ring(dl, x, y, r, 1.5f, 0xb0ecff00 | a);
    Art_Glow(dl, x - r * 0.42f, y - r * 0.48f, r * 0.34f, 0xffffff00 | a);
    Art_Icon(dl, ART_SPARK, x + r * Math_SinS(t), y + r * Math_CosS(t), 6, 0xffffff00 | a);
    /* What is left of it: orbs going around */
    for (int i = 0; i < sLuck.shield; ++i)
    {
        s16 o = (s16)(t + i * 0x5555);
        f32 ox = x + Math_SinS(o) * (r + 5.f);
        f32 oy = y + Math_CosS(o) * (r + 5.f) * 0.35f;

        Art_Glow(dl, ox, oy, 9, 0x60d0ffc0);
        Art_Circle(dl, ox, oy, 3.5f, 0xe0f8ffff);
    }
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

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_RUPEE_ARMOR, SIGN_AIR + ART_TEXTURES + ART_RUPEE, 9, { 0, 2, 0 }, 0, 0x50f070ff },
    { CHAOS_BOMB_PROOF, SIGN_GLOW, 50, { 0 }, 0x281000ff, 0xffa850a0 },
    { CHAOS_BIG_HEARTS, SIGN_AIR + ART_TEXTURES + ART_HEART, 7, { 0, 4, 0 }, 0, 0xff6078ff },
    { CHAOS_SLOW_ENEMIES, SIGN_ENEMIES | SIGN_WAVE, 0, { 0 }, 0, 0x90b0ffd0 },
    { CHAOS_UNSHAKABLE, SIGN_POOL, 30, { 0 }, 0x40382cff, 0xb8a888c8 },
    { CHAOS_UNSHAKABLE, SIGN_GLOW, 46, { 0 }, 0x181008ff, 0xc8b08c80 },
};

static void Luck_Update(PlayState* play, Player* link)
{
    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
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

const ChaosPart kDareLuck = {
    .canPick  = Luck_CanPick,
    .start    = Luck_Start,
    .end      = Luck_End,
    .update   = Luck_Update,
    .newScene = Luck_NewScene,
    .drawHud  = Luck_DrawHud,
};
