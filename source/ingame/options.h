/* options.h - the options of Phantasy Star II and III: windows and records; the record of IV, whose window is part of that game. */
#ifndef OPTIONS_H
#define OPTIONS_H

#include "hw.h"

void opt_page(int game);                                  /* the window; game: 2 or 3 */

/* The record of a game in the save memory.  opt_load() gives the original settings if it is missing or damaged. */
enum { OPTION_RECORD_MAX = 16 };
void opt_load(int game, u8 *record);
void opt_save(int game, u8 *record);

/* the positions of the values in a record */
enum {
    OPT_EXPERIENCE = 4,                                   /* 0 to 3: x1 to x4 */
    OPT_MESETA = 5,
    OPT_ENEMIES = 6,                                      /* 0 normal, 1 easy, 2 hard, 3 expert */
    OPT_CUT_CONTENT = 7,
    OPT_BUG_FIXES = 8,
    OPT2_NAMES = 10,                                      /* 0 English, 1 Japanese */
    OPT3_MAP_WARP = 9,
    OPT3_SNOW_GEM = 10,
    OPT3_TUNNELS = 11,
    OPT3_NAMES = 13,
    OPT_SCRIPT = OPTION_RECORD_MAX - 1,                   /* not in the record: script_is_new() */

    OPT4_BUG_FIXES = 4,
    OPT4_EXPERIENCE = 5,
    OPT4_MESETA = 6,
    OPT4_ENEMIES = 7,                                     /* 0 easy, 1 normal, 2 hard, 3 expert */
    OPT4_CUT_CONTENT = 8,
    OPT4_NAMES = 9,
    OPT4_MAP_WARP = 11
};

#endif
