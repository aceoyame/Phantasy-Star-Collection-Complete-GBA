/*
 * faces.c - the face of the speaker, 48 x 48 dots as in the original.
 *
 * The GBA version had the 39 faces prepared at 40 x 40 dots.  This unpacks those of the original.  A face stands above the text window
 * and consists of four sprites, because there is none of its size:
 *
 *         32 x 32 | 16 x 32
 *         --------+--------
 *         32 x 16 | 16 x 16
 *
 * Their tiles wait in memory (02038000) until the window is shown: 08826B14 copies all of it to the tiles of the sprites and sets up the
 * sprites; map_picture.s changes the four of the face.
 */
#include "original.h"

#define FACE_NOW (*(volatile u8 *)0x02028F71)           /* 0: nobody */
#define SCRATCH ((u32 *)0x0203B000)                     /* free while people talk */
#define TILES_OF_TEXT ((u32 *)0x02038000)               /* 160 tiles of the window, then those of the face and of YES/NO */
enum { FACES = 0x6A4B0, LAST_FACE = 39 };               /* a table of addresses in the original, from 0 on */
enum { ROWS = 6, COLUMNS = 6, TILE_WORDS = 8 };
enum { UPPER_LEFT = 160, UPPER_RIGHT = 176, LOWER_LEFT = 184, LOWER_RIGHT = 224 };        /* first tile of each sprite; YES/NO has 192 to 223 */

/* Instead of 0882637C. */
void load_face(u32 face)
{
    u16 codes[256];
    u32 known = face - 1 < LAST_FACE;

    FACE_NOW = face;
    if (known)
        get_tiles(long_at(FACES + 4 * face), ROWS * COLUMNS, SCRATCH, codes);
    for (u32 row = 0, n = 0; row < ROWS; row++)
        for (u32 column = 0; column < COLUMNS; column++, n++) {
            u32 place = row < 4 ? (column < 4 ? UPPER_LEFT + 4 * row + column : UPPER_RIGHT + 2 * row + column - 4)
                                : (column < 4 ? LOWER_LEFT + 4 * (row - 4) + column : LOWER_RIGHT + 2 * (row - 4) + column - 4);
            for (u32 i = 0; i < TILE_WORDS; i++)
                TILES_OF_TEXT[place * TILE_WORDS + i] = known ? SCRATCH[n * TILE_WORDS + i] : 0;
        }
}
