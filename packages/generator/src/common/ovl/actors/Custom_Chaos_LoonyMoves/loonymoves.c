/*
 * Fork: Chaos Mode's effect pack "LoonyMoves" (CHAOS_PACK_LOONY_MOVES): the effects of
 * moves.c (other ways to get around) and manager.c (Speak to the Manager), one
 * of the packs of the ninth list (see Custom_Chaos_Brawl/loony_local.h), with
 * the Brawl family's shared helpers (Custom_Chaos_Brawl/brawl.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define BRAWL_PACK      CHAOS_PACK_LOONY_MOVES
#define BRAWL_PARTS     &kLoonyMoves, &kLoonyManager
#include "../Custom_Chaos_Brawl/brawl.c"
