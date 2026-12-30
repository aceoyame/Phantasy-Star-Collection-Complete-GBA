/* ui_layer_portable.c - ingame/ui_layer.h for the portable version.
 *
 * On the GBA the menus of II and III write into the layer of the game's own windows.  Here they have a layer of their own, which is drawn
 * over the finished picture with the tiles and colours that the game has in its video memory. */
#include <string.h>
#include "menu_layer.h"
#include "ui.h"
#include "ui_layer.h"

enum { COLUMNS = 32, ROWS = 32 };             /* ui.c uses 31 and 21 */

static u16 cells[ROWS][COLUMNS];              /* 0 = nothing: the game is seen */

volatile u16 *ui_cell(int column, int row)
{
    return &cells[row & (ROWS - 1)][column & (COLUMNS - 1)];
}

/* This layer always stands on whole cells. */
void ui_scroll(int game, int *x, int *y)
{
    (void)game;
    *x = *y = 0;
}

void ui_layer_open(void)
{
    ui_layer_clear();
}

void ui_layer_close(void)
{
}

void ui_layer_clear(void)
{
    memset(cells, 0, sizeof cells);
}

/* The GBA version of II keeps its letters and frames in the same order as the original, but at another place of the video memory. */
enum { TILES_OF_2 = 0x3FF, GBA_MIRRORED = 0x400, GBA_UPSIDE_DOWN = 0x800, MIRRORED = 0x800, UPSIDE_DOWN = 0x1000 };

enum { MAP_CELL = 0x4000 };                   /* the lowest four bits: which quarters are bright */

void ui_map_cells(int on)
{
    (void)on;
}

int ui_map_cell(int quarters)
{
    return MAP_CELL | quarters;
}

/* An empty tile, and on it squares in the colour of the letter H. */
static void draw_map_cell(int quarters, uint32_t *out)
{
    enum { BLANK_2 = 0x127, LETTER_H_2 = 0x128 + 'H' - 'A', BLANK_3 = 0x1F, SIZE = 8 };
    uint32_t letter[SIZE * SIZE] = { 0 }, bright = 0;
    int is_second = ui_game == 2;

    vdp_draw_tile(&md.vdp, is_second ? BLANK_2 + TILES_OF_2 : BLANK_3, out, MD_MOST_COLUMNS);
    vdp_draw_tile(&md.vdp, is_second ? BLANK_2 + TILES_OF_2 : BLANK_3, letter, SIZE);
    uint32_t dark = letter[0];
    vdp_draw_tile(&md.vdp, is_second ? LETTER_H_2 + TILES_OF_2 : 'H', letter, SIZE);
    for (int i = 0; i < SIZE * SIZE; i++)
        if (letter[i] != dark)
            bright = letter[i];
    for (int i = 0; i < SIZE * SIZE; i++)
        if (quarters >> ((i % SIZE >= SIZE / 2) + (i / SIZE >= SIZE / 2 ? 2 : 0)) & 1)
            out[i / SIZE * MD_MOST_COLUMNS + i % SIZE] = bright;
}

static void draw_cell(int cell, uint32_t *out)
{
    int tile = cell & 0x3FF, turned = (cell & GBA_MIRRORED ? MIRRORED : 0) | (cell & GBA_UPSIDE_DOWN ? UPSIDE_DOWN : 0);

    if (cell & MAP_CELL) {
        draw_map_cell(cell & 15, out);
    } else if (ui_game == 3) {
        vdp_draw_tile(&md.vdp, tile | turned, out, MD_MOST_COLUMNS);
    } else if (tile == PS2_CURSOR || tile == PS2_CURSOR + 1) {               /* the empty box, on it the red one */
        tile += TILES_OF_2 + PS2_BOX - PS2_CURSOR;
        vdp_draw_tile(&md.vdp, tile, out, MD_MOST_COLUMNS);
        vdp_draw_tile(&md.vdp, tile + 2, out, MD_MOST_COLUMNS);
    } else {
        vdp_draw_tile(&md.vdp, (tile + TILES_OF_2) | turned, out, MD_MOST_COLUMNS);
    }
}

void ui_layer_draw(uint32_t *picture)
{
    for (int row = 0; row < MENU_HEIGHT / 8; row++)
        for (int column = 0; column < MENU_WIDTH / 8; column++)
            if (cells[row][column])
                draw_cell(cells[row][column], picture + (MENU_TOP + 8 * row) * MD_MOST_COLUMNS + MENU_LEFT + 8 * column);
}
