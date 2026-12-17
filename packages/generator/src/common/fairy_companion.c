#include <combo.h>
#include <combo/fairy_companion.h>
#include <combo/pranks.h>

/*
 * Fairy Companion cosmetic (fork): restyles Navi (OoT) and Tatl (MM).
 * The generator sets FAIRY_STYLE from Cosmetics > Fairy Companion.
 *
 * MM's payload is nearly full, so the drawing is in the Versus module
 * (src/common/ovl/actors/Custom_Pranks/fairy_companion.c): with a style, the
 * companion's spawn loads it (pranks.c) and hands it the fairy.
 * See docs/custom/fairy-cosmetics.md.
 */

u8 gFairyStyle;
EXPORT_SYMBOL(FAIRY_STYLE, gFairyStyle);

void FairyCompanion_Init(Actor_EnElf* this, PlayState* play)
{
    /* Navi is fairy type 0 in OoT, Tatl is fairy type 0 in MM */
    if (!gFairyStyle || (this->base.params & 0xf) || this->base.draw == NULL || !Pranks_Load())
        return;
    gPranks->fairyInit(this, play);
}
