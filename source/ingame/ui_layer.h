/* ui_layer.h - what ui.c needs from the machine: the layer on which the running game shows its windows, in cells of 8 x 8 dots.
 *
 * A cell holds the number of a tile; bit 10 mirrors it from left to right, bit 11 upside down.  ui_layer.c is for the GBA.  The portable
 * version has portable/collection/ui_layer_portable.c, where the same numbers mean the same pictures. */
#ifndef UI_LAYER_H
#define UI_LAYER_H

#include "hw.h"

enum { PS2_BOX = 0x1B5, PS2_CURSOR = 0x1FE };             /* the empty and the red box in front of a row of PSII, two tiles each */

volatile u16 *ui_cell(int column, int row);
void ui_layer_open(void);                                 /* ui_game says which game runs */
void ui_layer_close(void);

/* For the DUNGEON MAP: cells whose quarters are bright or dark.  quarters: 1 upper left, 2 upper right, 4 lower left, 8 lower right.  The
 * tiles for it are borrowed from digits and some signs, which must not be written between ui_map_cells(1) and ui_map_cells(0). */
void ui_map_cells(int on);
int ui_map_cell(int quarters);

/* Where the layer stands, in dots: a window can only open when that is on whole cells. */
void ui_scroll(int game, int *x, int *y);

#endif
