#ifndef CUSTOM_CHAOS_BASIC_LOCAL_H
#define CUSTOM_CHAOS_BASIC_LOCAL_H

/*
 * Fork: Chaos Mode's effect packs of the Basic family (CHAOS_PACK_BASIC,
 * CHAOS_PACK_BASIC_...): the effects of the first two lists. The module
 * (src/common/ovl/actors/Custom_Chaos/) loads a pack only while one of its
 * effects is on. It still does by itself the few that watch the game all
 * the time (Rewind, Enemy Heal) and Invisible Link (Custom_Chaos/base.c).
 *
 * basic.c     the packs' entry points (kBasicApi)
 * controls.c  what the pad says
 * link.c      Link: his body, how he moves, how he is drawn
 * screen.c    the picture: lights, camera, tints, shakes, what goes over it
 * world.c     items, health, rupees, enemies, things that appear, the clock,
 *             the fairy's texts
 * combat.c    weapons: arrows, explosions, what happens when enemies are hit
 * crowd.c     how enemies, people, animals and pots behave and look
 *
 * The files are split in packs small enough for MM to run a few at once,
 * each effect's code in one of them, each pack with its own copy of basic.c
 * (which says at its top which files it calls):
 *   Custom_Chaos_Basic: controls.c, link.c
 *   Custom_Chaos_BasicScreen: screen.c
 *   Custom_Chaos_BasicWorld: world.c, combat.c
 *   Custom_Chaos_BasicCrowd: crowd.c
 *
 * Each file has the same hooks: CanPick (whether an effect can be picked
 * now), Start and End (a timed effect begins and ends), Fire (an effect that
 * happens once: 1 done, 0 try again next frame, -1 not mine), Update (every
 * frame, for the running effects) and NewScene.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_pack.h"

/* controls.c */
int  BasicCtl_CanPick(PlayState* play, int effect);
void BasicCtl_Start(PlayState* play, int effect);
void BasicCtl_End(PlayState* play, int effect);
void BasicCtl_Update(PlayState* play, Player* link);
void BasicCtl_NewScene(void);
void BasicCtl_DrawHud(PlayState* play, Gfx** dl);      /* Simon Says' button */

/* link.c */
int  BasicLink_CanPick(PlayState* play, int effect);
void BasicLink_Start(PlayState* play, int effect);
void BasicLink_End(PlayState* play, int effect);
int  BasicLink_Fire(PlayState* play, Player* link, int effect);
void BasicLink_Update(PlayState* play, Player* link);
void BasicLink_NewScene(void);
void BasicLink_PreDraw(PlayState* play);
void BasicLink_PostDraw(PlayState* play);
int  BasicLink_WantsLink(void);
void BasicLink_LinkMatrix(Actor* actor, PlayState* play);
void BasicLink_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
void BasicLink_DrawWorld(PlayState* play);
int  BasicLink_Busy(void);

/* screen.c */
int  BasicScreen_CanPick(PlayState* play, int effect);
void BasicScreen_Start(PlayState* play, int effect);
void BasicScreen_End(PlayState* play, int effect);
int  BasicScreen_Fire(PlayState* play, Player* link, int effect);
void BasicScreen_Update(PlayState* play, Player* link);
void BasicScreen_NewScene(void);
void BasicScreen_View(PlayState* play);
void BasicScreen_DrawUnder(PlayState* play, Gfx** dl);  /* Under the HUD, before the bar */
void BasicScreen_PreDraw(PlayState* play);
void BasicScreen_PostDraw(PlayState* play);
int  BasicScreen_Busy(void);

/* world.c */
int  BasicWorld_CanPick(PlayState* play, int effect);
void BasicWorld_Start(PlayState* play, int effect);
void BasicWorld_End(PlayState* play, int effect);
int  BasicWorld_Fire(PlayState* play, Player* link, int effect);
void BasicWorld_Update(PlayState* play, Player* link);
void BasicWorld_Paused(PlayState* play);
void BasicWorld_NewScene(void);
void BasicWorld_PreDraw(PlayState* play);
void BasicWorld_PostDraw(PlayState* play);
int  BasicWorld_Busy(void);
void BasicWorld_DrawHud(PlayState* play, Gfx** dl);    /* The clock of the clock effects */

/* combat.c */
int  BasicCombat_CanPick(PlayState* play, int effect);
void BasicCombat_Start(PlayState* play, int effect);
void BasicCombat_End(PlayState* play, int effect);
int  BasicCombat_Fire(PlayState* play, Player* link, int effect);
void BasicCombat_Update(PlayState* play, Player* link);
void BasicCombat_Paused(PlayState* play);
void BasicCombat_NewScene(void);
void BasicCombat_PreDraw(PlayState* play);
void BasicCombat_PostDraw(PlayState* play);
int  BasicCombat_Busy(void);
void BasicCombat_DrawHud(PlayState* play, Gfx** dl);   /* Auto-Aim's mark */

/* crowd.c */
int  BasicCrowd_CanPick(PlayState* play, int effect);
void BasicCrowd_Start(PlayState* play, int effect);
void BasicCrowd_End(PlayState* play, int effect);
int  BasicCrowd_Fire(PlayState* play, Player* link, int effect);
void BasicCrowd_Update(PlayState* play, Player* link);
void BasicCrowd_NewScene(void);
void BasicCrowd_PreDraw(PlayState* play);
void BasicCrowd_PostDraw(PlayState* play);
void BasicCrowd_DrawHud(PlayState* play, Gfx** dl);
void BasicCrowd_DrawWorld(PlayState* play);

#endif
