/*
 * Fork: Chaos Mode's effect pack "ShowMemes" (CHAOS_PACK_SHOW_MEMES), one of
 * the Show family (see Custom_Chaos_Show/show_local.h): the effects of
 * memes.c, screen.c, with the Show family's entry points and shared helpers
 * (Custom_Chaos_Show/show.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#define SHOW_PACK      CHAOS_PACK_SHOW_MEMES
#define SHOW_PARTS     &kShowMemes, &kShowScreen
#include "../Custom_Chaos_Show/show.c"
