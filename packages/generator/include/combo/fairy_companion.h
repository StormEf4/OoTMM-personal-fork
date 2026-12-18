#ifndef COMBO_FAIRY_COMPANION_H
#define COMBO_FAIRY_COMPANION_H

/*
 * Fork: Fairy Companion cosmetic (Cosmetics > Fairy Companion).
 * See src/common/fairy_companion.c, src/common/ovl/actors/Custom_Pranks/fairy_companion.c
 * and docs/custom/fairy-cosmetics.md.
 */

#include <ultra64.h>

typedef struct PlayState PlayState;
typedef struct Actor_EnElf Actor_EnElf;

#define FAIRY_STYLE_FURBY   (1 << 0) /* Draw a Furby sprite instead of the wings */
#define FAIRY_STYLE_RGB     (1 << 1) /* Glow cycles through every color */

extern u8 gFairyStyle;  /* Set by the generator (FAIRY_STYLE) */

/* fairy_companion.c, in the payload: called by En_Elf's init */
void FairyCompanion_Init(Actor_EnElf* this, PlayState* play);

/* ovl/actors/Custom_Pranks/fairy_companion.c, in the Versus module (pranks.h) */
void FairyCompanion_Attach(Actor_EnElf* this, PlayState* play);

#endif
