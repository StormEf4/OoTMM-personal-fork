/*
 * Fork: Chaos Mode's effect pack "BrawlBody" (CHAOS_PACK_BRAWL_BODY), one of the
 * Brawl family (see Custom_Chaos_Brawl/brawl_local.h): the effects of
 * body.c and dares.c, with the Brawl family's entry points and shared helpers
 * (Custom_Chaos_Brawl/brawl.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define BRAWL_PACK      CHAOS_PACK_BRAWL_BODY
#define BRAWL_PARTS     &kBrawlBody, &kBrawlDares
#include "../Custom_Chaos_Brawl/brawl.c"
