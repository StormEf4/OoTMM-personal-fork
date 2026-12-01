#ifndef COMBO_GUN_H
#define COMBO_GUN_H

/* Fork: the Gun (Hylian Flintlock). See docs/custom/gun.md */

#define GUN_BULLETS_MAX     20
#define GUN_BULLETS_SHOP    10
#define GUN_BULLETS_PRICE   80

#define GUN_GAME_OOT        0
#define GUN_GAME_MM         1

#if defined(GAME_OOT)
# define ITEM_GUN           ITEM_OOT_GUN
# define GUN_GAME           GUN_GAME_OOT
#else
# define ITEM_GUN           ITEM_MM_GUN
# define GUN_GAME           GUN_GAME_MM
#endif

int     Gun_IsOwnedGame(int game);
s8*     Gun_BulletsGame(int game);
void    Gun_AddBulletsGame(int game, int count);

struct Actor;
struct Collider;
void    Gun_MarkBullet(struct Actor* arrow);
void    Gun_ApplyHit(struct Collider* col);
struct Player;
int     Gun_InHand(struct Player* link);

/* The game this code runs in */
#define Gun_IsOwned()       Gun_IsOwnedGame(GUN_GAME)
#define Gun_Bullets()       (*Gun_BulletsGame(GUN_GAME))
#define Gun_AddBullets(n)   Gun_AddBulletsGame(GUN_GAME, (n))

#endif
