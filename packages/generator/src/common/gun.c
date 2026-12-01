#include <combo.h>
#include <combo/gun.h>

/*
 * Fork: the Gun (Hylian Flintlock). Owning it is a save flag per game, and each game has its own pouch of 20 bullets
 * (gOotExtraAmmo.gunBullets, gMmExtraAmmo.gunBullets). Bullets are only sold, 10 for 80 Rupees: by the beggar in OoT's
 * Market and by the bank man in MM. MM's pouch empties on a 3-day reset, like the other ammo. See docs/custom/gun.md.
 */

int Gun_IsOwnedGame(int game)
{
    return SaveFlag_Get(game == GUN_GAME_OOT ? SAVE_FLAG_GUN_OOT : SAVE_FLAG_GUN_MM);
}

s8* Gun_BulletsGame(int game)
{
    return game == GUN_GAME_OOT ? &gOotExtraAmmo.gunBullets : &gMmExtraAmmo.gunBullets;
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
# define ARROW_COLLIDER_OFFSET  0x190
# define GUN_DMG_FLAGS          ((1 << 2) | (1 << 5)) /* DMG_SLINGSHOT | DMG_ARROW_NORMAL */
#else
/* MM fires the fork's own seed (Custom_SlingshotProjectile, collider right after Actor) */
# define GUN_PROJECTILE_ID      ACTOR_CUSTOM_SLINGSHOT_PROJECTILE
# define ARROW_COLLIDER_OFFSET  0x14c
# define GUN_DMG_FLAGS          ((1 << 0x10) | (1 << 5)) /* the custom seed's own flag | DMG_NORMAL_ARROW */
#endif

static ColliderQuad* Gun_ArrowCollider(Actor* arrow)
{
    return (ColliderQuad*)((u8*)arrow + ARROW_COLLIDER_OFFSET);
}

void Gun_MarkBullet(Actor* arrow)
{
    if (arrow && arrow->id == GUN_PROJECTILE_ID)
        Gun_ArrowCollider(arrow)->elem.atDmgInfo.dmgFlags = GUN_DMG_FLAGS;
}

static int Gun_IsBullet(Actor* actor)
{
    return actor && actor->id == GUN_PROJECTILE_ID && Gun_ArrowCollider(actor)->elem.atDmgInfo.dmgFlags == GUN_DMG_FLAGS;
}

/* Called for each AC collider once its damage for the frame is computed */
void Gun_ApplyHit(Collider* col)
{
    Actor* target;

    target = col->actor;
    if (!target || !(col->acFlags & AC_HIT) || !Gun_IsBullet(col->ac))
        return;
    if (target->category != ACTORCAT_ENEMY)
        return;
    if (target->id == ACTOR_EN_IK)
    {
        /* Iron Knuckles ignore gunshots */
        col->acFlags &= ~AC_HIT;
        target->colChkInfo.damage = 0;
        return;
    }
    target->colChkInfo.damage = 0xff;
    target->colChkInfo.damageEffect = 0;
}
