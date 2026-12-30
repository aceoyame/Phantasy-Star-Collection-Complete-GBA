/* dungeon_map.h - the DUNGEON MAP of all four games: L in a dungeon shows where the party has been, and where it is.
 *
 * Only places on which the party stood are kept and shown: nothing of the dungeon itself is read, so nothing hidden is told. */
#ifndef DUNGEON_MAP_H
#define DUNGEON_MAP_H
#include "hw.h"

struct MapPos { int game, map, x, y; };                   /* game: 1 to 4; x and y in steps of the party */

int dungeon_map_enabled(int game);                        /* the option DUNGEON MAP */
void dungeon_map_toggle(int game);
int dungeon_map_is_dungeon(int game);                     /* only there L opens the map, and only there steps are kept */
struct MapPos dungeon_map_position(int game);
void dungeon_map_visit(struct MapPos p);                  /* the party stands here */
void dungeon_map_line(struct MapPos p, int x, int y, int width, char *out);        /* I: a row in letters, X = here, o = visited */
void dungeon_map_show23(int game);                        /* II and III: the window; ui_open() came before */
void dungeon_map_show4(void);                             /* IV: a page of its own */
#endif
