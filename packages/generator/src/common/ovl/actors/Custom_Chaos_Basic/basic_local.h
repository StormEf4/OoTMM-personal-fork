#ifndef CUSTOM_CHAOS_BASIC_LOCAL_H
#define CUSTOM_CHAOS_BASIC_LOCAL_H

/*
 * Fork: Chaos Mode's effect packs of the Basic family (CHAOS_PACK_BASIC,
 * CHAOS_PACK_BASIC_...): the effects of the first two lists. The module
 * (src/common/ovl/actors/Custom_Chaos/) loads a pack only while one of its
 * effects is on. It still does by itself the few that watch the game all
 * the time (Rewind, Enemy Heal) and Invisible Link (Custom_Chaos/base.c).
 *
 * controls.c  what the pad says
 * link.c      Link: his body, how he moves, how he is drawn
 * screen.c    the picture: lights, camera, tints, shakes, what goes over it
 * world.c     items, health, rupees, enemies, things that appear, the clock,
 *             the fairy's texts
 * combat.c    weapons: arrows, explosions, what happens when enemies are hit
 * crowd.c     how enemies, people, animals and pots behave and look
 *
 * The files are split in packs small enough for MM to run a few at once,
 * each effect's code in one of them (each pack's list is in its entry file,
 * named after it):
 *   Custom_Chaos_Basic: controls.c, link.c
 *   Custom_Chaos_BasicScreen: screen.c
 *   Custom_Chaos_BasicWorld: world.c, combat.c
 *   Custom_Chaos_BasicCrowd: crowd.c
 *
 * Each file is one part of its pack: its hooks are at its end (ChaosPart in
 * Custom_Chaos/chaos_local.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_pack.h"

extern const ChaosPart kBasicCtl;       /* controls.c */
extern const ChaosPart kBasicLink;      /* link.c */
extern const ChaosPart kBasicScreen;    /* screen.c */
extern const ChaosPart kBasicWorld;     /* world.c */
extern const ChaosPart kBasicCombat;    /* combat.c */
extern const ChaosPart kBasicCrowd;     /* crowd.c */

#endif
