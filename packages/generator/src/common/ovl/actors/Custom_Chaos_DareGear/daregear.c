/*
 * Fork: Chaos Mode's effect pack "DareGear" (CHAOS_PACK_DARE_GEAR), one of
 * the Dare family (see Custom_Chaos_Dare/dare_local.h): the effects of
 * moves.c, items.c, crossover.c, luck.c, with the Dare family's entry points and shared helpers
 * (Custom_Chaos_Dare/dare.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define DARE_PACK      CHAOS_PACK_DARE_GEAR
#define DARE_PARTS     &kDareMoves, &kDareItems, &kDareCrossover, &kDareLuck
#include "../Custom_Chaos_Dare/dare.c"
