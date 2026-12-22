#include <combo.h>
#include <combo/gun.h>
#include <combo/effect.h>
#include <combo/math.h>
#include <combo/player.h>
#if defined(GAME_MM)
# include <combo/mm/asm_defs.h>
void EffectSsDust_Spawn(PlayState* play, u16 drawFlags, Vec3f* pos, Vec3f* velocity, Vec3f* accel, Color_RGBA8* primColor, Color_RGBA8* envColor, s16 scale, s16 scaleStep, s16 life, u8 updateMode);
#endif

/*
 * Fork: the Gun (Hylian Flintlock). Owning it is a save flag per game, and each game has its own pouch of 20 bullets
 * (gSharedCustomSave.gunBulletsOot, gMmExtraAmmo.gunBullets). Bullets are only sold, 10 for 80 Rupees: by the beggar in OoT's
 * Market and by the bank man in MM. MM's pouch empties on a 3-day reset, like the other ammo. See docs/custom/gun.md.
 */

int Gun_IsOwnedGame(int game)
{
    return SaveFlag_Get(game == GUN_GAME_OOT ? SAVE_FLAG_GUN_OOT : SAVE_FLAG_GUN_MM);
}

s8* Gun_BulletsGame(int game)
{
    return game == GUN_GAME_OOT ? &gSharedCustomSave.gunBulletsOot : &gMmExtraAmmo.gunBullets;
}

void Gun_AddBulletsGame(int game, int count)
{
    s8* bullets = Gun_BulletsGame(game);
    int n = *bullets + count;

    if (n > GUN_BULLETS_MAX)
        n = GUN_BULLETS_MAX;
    if (n < 0)
        n = 0;
    *bullets = n;
}

/*
 * Shots: the Gun fires the slingshot's projectile (En_Arrow in OoT, the fork's custom seed in MM), retagged so it hits everything a bow arrow or a
 * slingshot seed can (switches, targets, eyes). The tag is also how a hit is recognized as a gunshot. A gunshot
 * kills any enemy in one hit, except bosses (their own actor category) and Iron Knuckles, which ignore it.
 */
#if defined(GAME_OOT)
/* OoT fires a vanilla En_Arrow (params ARROW_SEED) */
# define GUN_PROJECTILE_ID      ACTOR_EN_ARROW
# define ARROW_COLLIDER_OFFSET  0x180 /* OoT 1.0 layout (Actor is 0x13c), checked in EnArrow_Init */
# define GUN_DMG_FLAGS          ((1 << 2) | (1 << 5)) /* DMG_SLINGSHOT | DMG_ARROW_NORMAL */
#else
/* MM fires the fork's own seed (Custom_SlingshotProjectile, collider right after Actor) */
# define GUN_PROJECTILE_ID      ACTOR_CUSTOM_SLINGSHOT_PROJECTILE
# define ARROW_COLLIDER_OFFSET  0x144 /* MM Actor is 0x144 */
# define GUN_DMG_FLAGS          ((1 << 0x10) | (1 << 5)) /* the custom seed's own flag | DMG_NORMAL_ARROW */
#endif

static ColliderQuad* Gun_ArrowCollider(Actor* arrow)
{
    return (ColliderQuad*)((u8*)arrow + ARROW_COLLIDER_OFFSET);
}

/* The shot's flash at the muzzle, then its smoke, blown forward and drifting up */
static void Gun_Smoke(Actor* arrow)
{
    static Vec3f accel = { 0.f, 0.15f, 0.f };
    static Color_RGBA8 colors[] = { { 255, 240, 160, 255 }, { 255, 110, 0, 0 }, { 225, 225, 220, 210 }, { 110, 110, 110, 0 } };
    Color_RGBA8* c;
    Vec3f pos;
    Vec3f vel;
    f32 speed;

    for (int i = 0; i < 5; ++i)
    {
        c = &colors[i ? 2 : 0];
        speed = 0.5f + i * 0.9f;
        vel.y = -Math_SinS(arrow->world.rot.x);
        vel.x = Math_CosS(arrow->world.rot.x);
        vel.z = vel.x * Math_CosS(arrow->world.rot.y);
        vel.x *= Math_SinS(arrow->world.rot.y);
        pos.x = arrow->world.pos.x + vel.x * 16.f;
        pos.y = arrow->world.pos.y + vel.y * 16.f;
        pos.z = arrow->world.pos.z + vel.z * 16.f;
        vel.x *= speed;
        vel.y *= speed;
        vel.z *= speed;
        EffectSsDust_Spawn(gPlay, 0, &pos, &vel, &accel, c, c + 1, i ? 40 + i * 12 : 160, i ? 14 : 30, i ? 12 + i * 2 : 4, 0);
    }
}

/* At the moment of firing */
void Gun_MarkBullet(Actor* arrow)
{
    if (!arrow || arrow->id != GUN_PROJECTILE_ID)
        return;
    Gun_ArrowCollider(arrow)->elem.atDmgInfo.dmgFlags = GUN_DMG_FLAGS;
    Gun_Smoke(arrow);
}

static int Gun_IsBullet(Actor* actor)
{
    return actor && actor->id == GUN_PROJECTILE_ID && Gun_ArrowCollider(actor)->elem.atDmgInfo.dmgFlags == GUN_DMG_FLAGS;
}

/* Called for each AC collider once its damage for the frame is computed */
void Gun_ApplyHit(Collider* col)
{
    Actor* target;
    u8 health;

    target = col->actor;
    if (!target || !(col->acFlags & AC_HIT) || !Gun_IsBullet(col->ac))
        return;
    if (target->category != ACTORCAT_ENEMY)
        return;
#if defined(GAME_MM)
    /* Majora's Remains are moved to the enemy category during the fight: keep their normal damage */
    if (target->id == ACTOR_BOSS_07)
        return;
#endif
    if (target->id == ACTOR_EN_IK)
    {
        /* Iron Knuckles ignore gunshots */
        col->acFlags &= ~AC_HIT;
        target->colChkInfo.damage = 0;
        return;
    }

    /*
     * Exactly the health left, so enemies that subtract it themselves land on 0 instead of wrapping around, and the
     * reaction the enemy has to a sword hit (index 9 is the sword in both games), which every enemy treats as a
     * normal hit (a reaction of 0 means "no effect" for some of them).
     */
    health = target->colChkInfo.health;
    target->colChkInfo.damage = health ? health : 1;
    if (target->colChkInfo.damageTable)
        target->colChkInfo.damageEffect = target->colChkInfo.damageTable->attack[9] >> 4;
}

/*
 * Whether Link's hand shows the Gun. heldItemId switches to the next item at the start of the put-away animation,
 * while the item action only changes at the swap frame, so remember the last answer until the action changes.
 * Called every frame by the hand drawing code.
 */
#if defined(GAME_OOT)
# define GUN_ITEM_ACTION    15
# define GUN_SLINGSHOT_ITEM ITEM_OOT_SLINGSHOT
#else
# define GUN_ITEM_ACTION    PLAYER_CUSTOM_IA_SLINGSHOT
# define GUN_SLINGSHOT_ITEM ITEM_MM_SLINGSHOT
#endif

static u8 sGunInHand;

int Gun_InHand(Player* link)
{
    if (link->heldItemAction != GUN_ITEM_ACTION)
        sGunInHand = 0;
    else if (link->heldItemId == ITEM_GUN)
        sGunInHand = 1;
    else if (link->heldItemId == GUN_SLINGSHOT_ITEM)
        sGunInHand = 0;
    return sGunInHand;
}
