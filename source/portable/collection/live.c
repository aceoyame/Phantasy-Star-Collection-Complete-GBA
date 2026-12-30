/* live.c - see live.h */
#include "../ingame/dungeon_map.h"
#include "collection.h"
#include "eightbit.h"
#include "game.h"
#include "live.h"

static struct Live *live;                     /* the one that is filled in */

static void map(int game)
{
    enum { FLOOR_OF_I = 16 };

    if (!dungeon_map_enabled(game) || !dungeon_map_is_dungeon(game))
        return;
    struct MapPos here = dungeon_map_position(game);
    int x = game == 1 ? 0 : here.x - LIVE_COLUMNS / 2, y = game == 1 ? 0 : here.y - LIVE_ROWS / 2;

    live->has_map = 1;
    live->columns = game == 1 ? FLOOR_OF_I : LIVE_COLUMNS;
    live->rows = game == 1 ? FLOOR_OF_I : LIVE_ROWS;
    for (int row = 0; row < live->rows; row++)
        dungeon_map_line(here, x, y + row, live->columns, live->map[row]);
}

static void look(void)
{
    int game = live->game;

    party_look(game, &live->party);
    if (live->party.people)
        map(game);
    else
        live->game = 0;
}

void collection_live(struct Live *out)
{
    live = out;
    live->party.people = live->has_map = live->columns = live->rows = 0;
    live->game = collection_main_game();
    if (live->game == 1)
        eightbit_look(look);                  /* its memory is that of its machine */
    else if (live->game)
        look();
}
