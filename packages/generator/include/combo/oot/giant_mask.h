#ifndef COMBO_OOT_GIANT_MASK_H
#define COMBO_OOT_GIANT_MASK_H

#include <combo/types.h>
#include "play.h"
#include "player.h"

/* Giant's Mask (OoT) */
s32  GiantMaskOot_IsGiant(void);
s32  GiantMaskOot_IsTransforming(void);
void GiantMaskOot_UseMask(PlayState* play, Player* player);
void GiantMaskOot_Reset(PlayState* play, Player* player);
void GiantMaskOot_BeforePlayerUpdate(Player* player, PlayState* play);
void GiantMaskOot_AfterPlayerUpdate(Player* player, PlayState* play);
f32  GiantMaskOot_ScaleHeight(Player* player, f32 height);
void GiantMaskOot_PlayerUpdatePos(Actor* actor);
void GiantMaskOot_PlayerUpdateBgCheckInfo(PlayState* play, Actor* actor, float wallCheckHeight, float wallCheckRadius, float ceilingCheckHeight, u32 flags);

#endif
