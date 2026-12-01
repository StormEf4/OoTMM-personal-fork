#ifndef INCLUDED_COMBO_SAVE_FLAGS
#define INCLUDED_COMBO_SAVE_FLAGS

#include <combo/util.h>

enum {
    SAVE_FLAG_CLOCK_OOT,
    SAVE_FLAG_SHOVEL_OOT,
    SAVE_FLAG_SHOVEL_MM,
    SAVE_FLAG_HOOKSHOT_MAGIC_OOT,
    SAVE_FLAG_HOOKSHOT_MAGIC_MM,
    SAVE_FLAG_HOOKSHOT_MAGIC_OFF_OOT,
    SAVE_FLAG_HOOKSHOT_MAGIC_OFF_MM,
    SAVE_FLAG_MAGIC_INFINITE_OOT,
    SAVE_FLAG_MAGIC_INFINITE_MM,
    SAVE_FLAG_POT_GOD_DEFEATED,
    SAVE_FLAG_PRANKS_HOST,          /* Fork: this file's player entered the host code (Host Pranks) */
    SAVE_FLAG_GUN_OOT,              /* Fork: the Gun */
    SAVE_FLAG_GUN_MM,
    SAVE_FLAG_ELEGY_HINT_USED,      /* Fork: this file asked an Elegy statue for its hint (Elegy Statue Hints) */
    SAVE_FLAG_MAX,
};

#endif
