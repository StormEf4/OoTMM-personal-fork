/*
 * Fork: Chaos Mode's effect pack "PlusArcade" (CHAOS_PACK_PLUS_ARCADE), one of
 * the Plus family (see Custom_Chaos_Plus/plus_local.h): the effects of
 * arcade.c, motion.c, trials.c, with the Plus family's entry points and shared helpers
 * (Custom_Chaos_Plus/plus.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define PLUS_PACK      CHAOS_PACK_PLUS_ARCADE
#define PLUS_PARTS     &kPlusArcade, &kPlusMotion, &kPlusTrials
#include "../Custom_Chaos_Plus/plus.c"
