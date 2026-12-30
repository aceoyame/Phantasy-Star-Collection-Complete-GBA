/* live.h - what the running game knows about the party, for a second screen or a window beside the picture (front/).
 *
 * Nothing here changes the game.  Only the four main games are known. */
#ifndef LIVE_H
#define LIVE_H

#include "../ingame/party.h"

enum { LIVE_COLUMNS = 80, LIVE_ROWS = 60 };

struct Live {
    int game;                                 /* 1 to 4; 0: another one, the lists, or nobody is playing yet */
    struct Party party;
    /* The steps of the party in this dungeon, if DUNGEON MAP is on: ' ' unknown, 'o' visited, 'X' the party.  A whole floor in I;
     * in the others the party stands in the middle. */
    int has_map, columns, rows;
    char map[LIVE_ROWS][LIVE_COLUMNS + 1];
};

void collection_live(struct Live *live);
#endif
