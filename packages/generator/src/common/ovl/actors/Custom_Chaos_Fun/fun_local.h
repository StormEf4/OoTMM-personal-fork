#ifndef CUSTOM_CHAOS_FUN_LOCAL_H
#define CUSTOM_CHAOS_FUN_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Fun" (CHAOS_PACK_FUN): the effects from the
 * third list, CHAOS_T_POSE to CHAOS_SLIP_N_SLIDE. The Chaos module
 * (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one of
 * them is on, and frees it a little after the last one ends.
 *
 * fun.c    the pack's entry points (kFunApi), and the helpers every pack
 *          shares (in the module: Custom_Chaos/chaos_lib.h): what happened this frame
 *          (hits, jumps, landings, kills...), drawing on the screen, confetti
 *          and the like, numbers that fly
 * body.c   Link's body and his own antics: limbs, poses, hiccups...
 * props.c  enemies, people, the fairy, swords, bombs and rupees
 * gags.c   what goes over the picture: pop-ups, captions, chat, text boxes,
 *          mini-games
 * moves.c  how Link moves, the camera, confetti and bubbles
 *
 * The files are split in packs small enough to load in MM's heap, each with
 * its own copy of fun.c (which says at its top which files it calls):
 *   Custom_Chaos_Fun: gags.c, moves.c
 *   Custom_Chaos_FunBody: body.c, props.c
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_pack.h"

/* body.c */
int  FunBody_CanPick(PlayState* play, int effect);
void FunBody_Start(PlayState* play, int effect);
void FunBody_End(PlayState* play, int effect);
void FunBody_Update(PlayState* play, Player* link);
void FunBody_NewScene(void);
void FunBody_DrawHud(PlayState* play, Gfx** dl);
int  FunBody_WantsLink(void);
void FunBody_LinkMatrix(Actor* link, PlayState* play);
void FunBody_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);

/* props.c */
int  FunProps_CanPick(PlayState* play, int effect);
void FunProps_Start(PlayState* play, int effect);
void FunProps_End(PlayState* play, int effect);
void FunProps_Update(PlayState* play, Player* link);
void FunProps_NewScene(void);
void FunProps_PreDraw(PlayState* play);
void FunProps_PostDraw(PlayState* play);
void FunProps_DrawHud(PlayState* play, Gfx** dl);
int  FunProps_WantsLink(void);
void FunProps_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);
void FunProps_DrawWorld(PlayState* play);
void FunProps_Paused(PlayState* play);

/* gags.c */
int  FunGags_CanPick(PlayState* play, int effect);
void FunGags_Start(PlayState* play, int effect);
void FunGags_End(PlayState* play, int effect);
void FunGags_Update(PlayState* play, Player* link);
void FunGags_NewScene(void);
void FunGags_DrawHud(PlayState* play, Gfx** dl);

/* moves.c */
int  FunMoves_CanPick(PlayState* play, int effect);
void FunMoves_Start(PlayState* play, int effect);
void FunMoves_End(PlayState* play, int effect);
void FunMoves_Update(PlayState* play, Player* link);
void FunMoves_NewScene(void);
void FunMoves_PreDraw(PlayState* play);
void FunMoves_PostDraw(PlayState* play);
void FunMoves_DrawHud(PlayState* play, Gfx** dl);
int  FunMoves_WantsLink(void);
void FunMoves_LinkMatrix(Actor* link, PlayState* play);

#endif
