/*
 * Fork: Elegy Statue Hints (Custom > General, docs/custom/elegy-hints.md).
 *
 * The statues of both games call ElegyHints_Spawn (include/combo/elegy_hints.h)
 * every frame, which spawns, once, the overlay actor that the player talks to
 * (src/common/ovl/actors/Custom_Elegy_Hint). The overlay does the rest.
 */
#include <combo/elegy_hints.h>

Actor* gElegyHint;
