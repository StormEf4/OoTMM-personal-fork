/*
 * Fork: Chaos Mode's effect pack "BrawlGear" (CHAOS_PACK_BRAWL_GEAR), one of
 * the Brawl family (see Custom_Chaos_Brawl/brawl_local.h): the effects of
 * gear.c, body.c, dares.c, with the Brawl family's entry points and shared helpers
 * (Custom_Chaos_Brawl/brawl.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define BRAWL_PACK      CHAOS_PACK_BRAWL_GEAR
#define BRAWL_PARTS     &kBrawlGear, &kBrawlBody, &kBrawlDares
#include "../Custom_Chaos_Brawl/brawl.c"
