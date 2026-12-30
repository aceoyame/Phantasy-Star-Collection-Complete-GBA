/* ui_layer.c - the window layer of Phantasy Star II and III on the GBA.  See ui_layer.h. */
#include "ui.h"
#include "ui_layer.h"

/* What has to be remembered while a window is open, behind the state of ui.c */
struct Layer {
    int first_column, first_row;                          /* the cell in the upper left corner of the screen */
    u16 covered_tiles[32];                                /* the two tiles that cursor_tiles() borrows */
    u16 covered_digits[16][16];                           /* and those of ui_map_cells() */
};
#define LAYER ((struct Layer *)0x0203D920)

/* ---- the window layer ---- */

volatile u16 *ui_cell(int column, int row)
{
    int x = (LAYER->first_column + column) & 63;

    if (ui_game == 2) {                                   /* 64 x 32 cells */
        int y = (LAYER->first_row + row) & 31;
        return (volatile u16 *)0x0600C000 + 32 * y + (x & 31) + ((x & 32) << 5);
    }
    int y = (LAYER->first_row + row) & 63;                /* 64 x 64 cells */
    return (volatile u16 *)0x0600A000 + 32 * (y & 31) + (x & 31) + ((x & 32) << 5) + ((y & 32) << 6);
}

/* Where the layer stands, in dots.  These are the sums of the games' own scroll routines. */
void ui_scroll(int game, int *x, int *y)
{
    const u8 *horizontal, *vertical;                      /* scroll tables of the Mega Drive, high byte first */
    int dx, dy;

    if (game == 2) {
        horizontal = (const u8 *)0x02019FE0 + ((R8(0x0202E05D) & 63) << 10);
        vertical = (const u8 *)0x02029FE0;
        dx = R32(0x020193E0);
        dy = R32(0x02019390);
    } else {
        horizontal = (const u8 *)0x0201F720 + ((R8(0x0203379D) & 63) << 10);
        vertical = (const u8 *)0x0202F720;
        if (R32(0x0201F3B0)) {
            dx = R32(0x0201F3B8) + 0x28;
            dy = 0x20;
        } else {
            dx = R32(0x0201F3B4);
            dy = R32(0x0201F3BC);
        }
    }
    *x = dx - ((horizontal[0] & 3) << 8 | horizontal[1]);
    *y = dy + ((vertical[0] & 3) << 8 | vertical[1]);
}

/* ---- the cursor of PSII ---- */

/* PSII shows the chosen row with a red sprite over an empty box.  Here the same picture is made of two spare tiles. */
static void cursor_tiles(int on)
{
    volatile u16 *cursor = (volatile u16 *)(0x06008000 + 32 * PS2_CURSOR);
    const volatile u16 *box = (volatile u16 *)(0x06008000 + 32 * PS2_BOX), *red = box + 32;

    for (int i = 0; i < 32; i++) {
        if (!on) {
            cursor[i] = LAYER->covered_tiles[i];
            continue;
        }
        LAYER->covered_tiles[i] = cursor[i];
        u32 below = box[i], above = red[i], mixed = 0;
        for (int shift = 0; shift < 16; shift += 4) {
            u32 dot = above >> shift & 15;
            mixed |= (dot ? dot : below >> shift & 15) << shift;
        }
        cursor[i] = mixed;
    }
}

/* ---- the cells of the DUNGEON MAP ---- */

int ui_map_cell(int quarters)
{
    static const u8 ps2_tiles[2] = { 0x5C, 0x77 };        /* 100h less: signs from 15Ch on, digits from 177h on */

    if (ui_game == 3)                                     /* ! to & and 0 to 9 */
        return quarters < 6 ? '!' + quarters : '0' + quarters - 6;
    return 0x100 + (quarters < 6 ? ps2_tiles[0] + quarters : ps2_tiles[1] + quarters - 6);
}

/* where the pictures of the tiles of this layer are: its control register knows it, and is found by the place of the cells */
static volatile u16 *tile(int number)
{
    u32 cells = ui_game == 2 ? 0x0600C000 : 0x0600A000, base = 0x06008000;

    for (int i = 0; i < 4; i++) {
        int control = R16(0x04000008 + 2 * i);
        if (0x06000000u + ((control >> 8 & 31) << 11) == cells)
            base = 0x06000000u + ((control >> 2 & 3) << 14);
    }
    return (volatile u16 *)(base + 32 * number);
}

void ui_map_cells(int on)
{
    enum { LETTER_H_2 = 0x128 + 'H' - 'A', BLANK_2 = 0x127, BLANK_3 = 0x1F };
    int dark = tile(ui_game == 2 ? BLANK_2 : BLANK_3)[0] & 15, bright = dark;
    const volatile u16 *letter = tile(ui_game == 2 ? LETTER_H_2 : 'H');

    for (int i = 0; i < 64; i++) {                        /* the colour of letters is the one that is most often in an H beside the dark one */
        int dot = letter[i >> 2] >> 4 * (i & 3) & 15;
        if (dot != dark)
            bright = dot;
    }
    for (int quarters = 0; quarters < 16; quarters++) {
        volatile u16 *to = tile(ui_map_cell(quarters));
        for (int i = 0; i < 16; i++) {                    /* four dots, two of these make a line */
            if (!on) {
                to[i] = LAYER->covered_digits[quarters][i];
                continue;
            }
            LAYER->covered_digits[quarters][i] = to[i];
            to[i] = 0x1111 * (quarters >> ((i & 1) + (i >= 8 ? 2 : 0)) & 1 ? bright : dark);
        }
    }
}

/* ---- opening and closing ---- */

void ui_layer_open(void)
{
    int x, y;

    ui_scroll(ui_game, &x, &y);
    LAYER->first_column = (x + 4) >> 3 & 63;
    LAYER->first_row = (y + 4) >> 3 & 63;
    if (ui_game == 2)
        cursor_tiles(1);
}

void ui_layer_close(void)
{
    if (ui_game == 2)
        cursor_tiles(0);
}
