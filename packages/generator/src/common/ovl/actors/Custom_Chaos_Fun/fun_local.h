#ifndef CUSTOM_CHAOS_FUN_LOCAL_H
#define CUSTOM_CHAOS_FUN_LOCAL_H

/*
 * Fork: Chaos Mode's effect pack "Fun" (CHAOS_PACK_FUN): the effects from the
 * third list, CHAOS_T_POSE to CHAOS_SLIP_N_SLIDE. The Chaos module
 * (src/common/ovl/actors/Custom_Chaos/) loads this pack only while one of
 * them is on, and frees it a little after the last one ends.
 *
 * body.c   Link's body and his own antics: limbs, poses, hiccups...
 * props.c  enemies, people, the fairy, swords, bombs and rupees
 * gags.c   what goes over the picture: pop-ups, captions, chat, text boxes,
 *          mini-games
 * moves.c  how Link moves, the camera, confetti and bubbles
 *
 * The files are split in packs small enough for MM to run a few at once (each
 * pack's list is in its entry file, named after it):
 *   Custom_Chaos_Fun: gags.c
 *   Custom_Chaos_FunBody: body.c, moves.c
 *   Custom_Chaos_FunProps: props.c
 *
 * Each file is one part of its pack: its hooks are at its end (ChaosPart in
 * Custom_Chaos/chaos_local.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos/chaos_pack.h"

extern const ChaosPart kFunBody;        /* body.c */
extern const ChaosPart kFunProps;       /* props.c */
extern const ChaosPart kFunGags;        /* gags.c */
extern const ChaosPart kFunMoves;       /* moves.c... */
extern const ChaosPart kFunMovesLink;   /* ...and how he is turned */

#endif
