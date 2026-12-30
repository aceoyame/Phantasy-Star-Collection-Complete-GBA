/*
 * story_pictures.c - the pictures of PSIV's story, dot for dot as large as in the original.
 *
 * The original draws a picture from three packed pieces: tiles (packed as "Nemesis"), one or two maps of tiles ("Enigma")
 * and one or two lines of 16 colours.  Earlier builds had 166 of the 310 pictures prepared at three quarters of their size
 * and scaled the others while the game was running, which took up to 47 frames for one picture.  This file unpacks and
 * draws the original data directly.  That takes one to four frames, needs no prepared pictures and loses no dot.
 *
 * The screen of the original has 320x224 dots, ours 240x160.  Where a picture goes is therefore written down in
 * story_places.h; how these places were found is explained in docs/parts/PS4_WINDOW.md.
 *
 * ps4_draw_story_picture() replaces the routine of the game at 0882538C.  The rest of the game's picture code is unchanged:
 * it keeps the list of open pictures, calls this function for each of them and then copies the page to the screen.
 */
#include "original.h"
#include "story_places.h"                               /* STORY_PLACES[]: x and y for every picture */

enum { NO_LAYER = 0xFFFF };

/* Work memory that the game keeps for its picture pages. */
#define PAGE        ((u8 *)0x0202A000)                  /* the page: one byte per dot, 240 per line */
#define PAGE_COLOUR ((u16 *)0x02023400)                 /* four lines of 16 colours */
#define TILES       ((u32 *)0x0203B000)                 /* unpacked tiles: eight words, the left dot in the lowest 4 bits */
#define CELLS       ((u16 *)0x02022000)                 /* unpacked maps of both layers */
enum { MOST_TILES = 0x5000 / 32, MOST_CELLS = 1008 };

/* The record of a picture in the original, 30 bytes. */
enum {
    PICTURE_LISTS = 0x6B2B6,                            /* seven addresses of 64 records each */
    FIRST_TILE = 0, TILE_DATA = 2, WIDTH = 6, HEIGHT = 7, LAYER_A = 10, LAYER_B = 20, RECORD_SIZE = 30,
    BASE_CELL = 0, COLOURS = 2, MAP_DATA = 6            /* within a layer */
};

/* ---- the fast part ---- */

enum { DRAW_CODE_WORDS = 176 };
extern const u32 draw_code[];                           /* link.ld */

/*
 * Draws a layer; colour 0 lets the layer below show through.  Four dots are drawn at a time, therefore x has to be a multiple
 * of four.  Tiles may stick out at the left and at the right by four dots, but not at the top and at the bottom.
 */
struct Layer { const u16 *cells; u32 first_tile, tiles; int columns, rows, x, y; };

FAST("draw") void draw_layer(const struct Layer *layer)
{
    const u32 low_4 = 0x0F0F0F0F, low_8 = 0x00FF00FF, all = 0x10101010;
    const u16 *cell = layer->cells;
    int row, column;
    for (row = 0; row < layer->rows; row++)
        for (column = 0; column < layer->columns; column++, cell++) {
            int x = layer->x + column * 8, y = layer->y + row * 8;
            u32 number = (*cell & 0x7FF) - layer->first_tile;
            if (number >= layer->tiles || x < -4 || x > SCREEN_W - 4 || (u32)y > SCREEN_H - 8)
                continue;
            const u32 *tile = TILES + number * 8;
            u32 *to = (u32 *)(PAGE + y * SCREEN_W + x), *last = to + 8 * SCREEN_W / 4;
            u32 colours = (*cell >> 13 & 3) << 4;
            int step = 1, cut_left = x < 0, cut_right = x > SCREEN_W - 8;
            colours |= colours << 8;
            colours |= colours << 16;
            if (*cell & UPSIDE_DOWN) {
                tile += 7;
                step = -1;
            }
            for (; to != last; to += SCREEN_W / 4 - 2, tile += step) {
                u32 dots = *tile, part, solid, mask;
                if (!dots) {
                    to += 2;
                    continue;
                }
                if (*cell & MIRRORED) {                 /* turn the order of the eight dots round */
                    dots = (dots >> 4 & low_4) | (dots & low_4) << 4;
                    dots = (dots >> 8 & low_8) | (dots & low_8) << 8;
                    dots = dots >> 16 | dots << 16;
                }
                for (int half = 0; half < 2; half++, dots >>= 16, to++) {
                    if ((half ? cut_right : cut_left))
                        continue;
                    part = dots << 16 >> 16;            /* four dots: 4 bits each ... */
                    part = (part | part << 8) & low_8;
                    part = (part | part << 4) & low_4;  /* ... become 8 bits each */
                    solid = (part + low_4) & all;       /* 10h for each dot that is not 0 */
                    if (solid == all) {
                        *to = part | colours;
                    } else if (solid) {
                        mask = solid - (solid >> 4);
                        mask |= mask << 4;
                        *to = (*to & ~mask) | ((part | colours) & mask);
                    }
                }
            }
        }
}

static __attribute__((noinline)) void put_layer(const struct Layer *layer)
{
    u32 code[DRAW_CODE_WORDS];
    copy_code(code, draw_code, DRAW_CODE_WORDS);
    ((void (*)(const struct Layer *))code)(layer);
}

/* ---- pictures ---- */

__attribute__((section(".text.first"))) void ps4_draw_story_picture(u32 id)
{
    struct Layer layers[2];                             /* the lower one first */
    u16 codes[256];
    u32 record, cells, wanted = 0, tiles, i, k;

    id &= 0xFFFF;
    if (id >= STORY_PICTURES || !STORY_PLACES[id].exists)
        return;
    record = long_at(PICTURE_LISTS + 4 * (id >> 6)) + RECORD_SIZE * (id & 63);

    /* the maps first: they tell how many of the tiles this picture needs (some share their tiles with others) */
    for (i = 0; i < 2; i++) {
        u32 data = record + (i ? LAYER_A : LAYER_B), base = half_at(data + BASE_CELL), first_tile = half_at(record + FIRST_TILE);
        u16 *map = CELLS + i * MOST_CELLS;
        int columns = byte_at(record + WIDTH), rows = byte_at(record + HEIGHT);
        layers[i] = (struct Layer){map, first_tile, 0, columns, rows, STORY_PLACES[id].x, STORY_PLACES[id].y};
        if (base == NO_LAYER) {
            layers[i].rows = 0;
            continue;
        }
        cells = get_map(long_at(data + MAP_DATA), base, map, MOST_CELLS);
        for (k = cells; k < (u32)(columns * rows); k++)
            map[k] = 0;                                 /* a map may end early (picture 334) */
        for (k = 0; k < cells; k++) {
            u32 number = (map[k] & 0x7FF) - first_tile + 1;
            if (number <= MOST_TILES && number > wanted)
                wanted = number;
        }
        for (k = 0; k < 16; k++)
            PAGE_COLOUR[(base >> 13 & 3) * 16 + k] = gba_colour(half_at(long_at(data + COLOURS) + 2 * k));
    }

    tiles = half_at(long_at(record + TILE_DATA)) & 0x7FFF;
    if (wanted > tiles)
        wanted = tiles;
    if (!wanted)
        return;
    get_tiles(long_at(record + TILE_DATA), wanted, TILES, codes);
    for (i = 0; i < 2; i++) {
        layers[i].tiles = wanted;
        put_layer(&layers[i]);
    }
}
