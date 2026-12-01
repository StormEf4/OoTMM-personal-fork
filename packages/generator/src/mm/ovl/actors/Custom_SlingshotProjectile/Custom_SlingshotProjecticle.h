#ifndef CUSTOM_SLINGSHOT_PROJECTILE_H
#define CUSTOM_SLINGSHOT_PROJECTILE_H

#include <combo.h>
#include <combo/player.h>
#include <combo/collision.h>

struct Actor_CustomSlingshotProjectile;

typedef void (*CustomSlingshotProjectileActionFunc)(
    struct Actor_CustomSlingshotProjectile*,
    PlayState*
);

typedef struct Actor_CustomSlingshotProjectile {
    /* 0x0000 */ Actor actor;
    /* 0x0144 */ ColliderQuad collider;
    /* 0x01C4 */ WeaponInfo weaponInfo;
    /* 0x01E0 */ CustomSlingshotProjectileActionFunc actionFunc;
    /* 0x01E4 */ s16 timer;
    /* 0x01E6 */ s16 activeTimer;
    /* 0x01E8 */ s32 touchedPoly;
} Actor_CustomSlingshotProjectile;

#endif