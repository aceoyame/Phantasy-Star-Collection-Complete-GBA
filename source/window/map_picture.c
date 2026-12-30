/*
 * map_picture.c - puts the picture of the map together when a window opens.
 *
 * While somebody walks, the layers of the GBA show the map.  As soon as a menu opens, the picture is wanted in memory, one byte for each
 * dot, with windows drawn over it.  The game computed that dot by dot, which took 29 frames, half a second for each menu.  This takes
 * two or three.  The game's routine at 08852174 still does everything else.
 *
 * The map consists of chunks of 32 x 32 dots, 4 x 4 cells, in two layers, A and B.  Within a cell the layer with priority is in front;
 * if both or none have it, A is.
 */
#include "original.h"

#define PAGE   ((u8 *)0x0202A000)                       /* one byte per dot, 240 per line */
#define TILES  ((const u32 *)0x02010000)                /* as the original has them: four bytes per line, the left dot in the upper half */
#define CHUNKS ((const u16 *)0x02006000)
#define MAP_SIZE ((const u8 *)0x02024068)               /* +5 A: columns of chunks - 1, +6 rows - 1, +7 and +8 the same for B */
#define B_IS_PLAIN (*(const u8 *)0x0200EC4F)            /* then B has neither colours nor priority of its own */
#define CHUNK_AT ((u32 (*)(u32, u32, u32))0x03000160)   /* layer, column, row -> number of the chunk */

enum { LAYER_A = 0xA000, LAYER_B = 0xB000, PRIORITY = 0x8000, CHUNK = 32, CELL = 8 };
enum { MOST_COLUMNS = SCREEN_W / CELL + 1, FAST_WORDS = 280, PEOPLE_WORDS = 160 };

static void find_cells(u32 layer, u32 x, u32 y, u16 *cells, u32 count)
{
    const u8 *size = MAP_SIZE + (layer == LAYER_B ? 7 : 5);
    u32 width = (size[0] + 1) * CHUNK, height = (size[1] + 1) * CHUNK, plain = layer == LAYER_B && B_IS_PLAIN;

    if (y >= height)                                    /* the map begins again */
        y -= height;
    while (count) {
        if (x >= width)
            x -= width;
        const u16 *row = CHUNKS + CHUNK_AT(layer, x / CHUNK, y / CHUNK) * 16 + y % CHUNK / CELL * 4;
        do {
            u32 cell = row[x % CHUNK / CELL];           /* in the byte order of the 68000 */
            cell = (cell >> 8 | cell << 8) & (plain ? 0x1FFF : 0xBFFF);
            *cells++ = cell;
            x += CELL;
        } while (--count && x % CHUNK);
    }
}

struct Row {
    const u16 *a, *b;                                   /* cells */
    u32 columns, first, last;                           /* lines of the cells, 0 to 7 */
    u32 *to;                                            /* the first line; may lie one word in front of the page if the first cell is cut */
    u32 cut;                                            /* only the right half of the first cell and the left half of the last one */
};
extern const u32 row_code[], row_end[];                 /* link.ld */

#define LOW_4 0x0F0F0F0Fu
#define LOW_8 0x00FF00FFu
#define INLINE static inline __attribute__((always_inline))

/* Eight dots of a tile, the left one in the lowest 4 bits. */
INLINE u32 dots_of(u32 word, u32 cell)
{
    if (cell & MIRRORED) {
        word = (word >> 8 & LOW_8) | (word & LOW_8) << 8;
        return word >> 16 | word << 16;
    }
    return (word >> 4 & LOW_4) | (word & LOW_4) << 4;
}

/* Four dots, 4 bits each, become 8 bits each. */
INLINE u32 four_dots(u32 dots)
{
    dots = dots << 16 >> 16;
    dots = (dots | dots << 8) & LOW_8;
    return (dots | dots << 4) & LOW_4;
}

/* FFh for each of them that is not 0 */
INLINE u32 mask_of(u32 four)
{
    four = (four + LOW_4) & ~LOW_4;                     /* 10h for each */
    return (four << 4) - (four >> 4);
}

FAST("row") void draw_row_of_cells(const struct Row *row)
{
    const u16 *a = row->a, *b = row->b;
    u32 *cell_on_page = row->to;

    for (u32 column = 0; column < row->columns; column++, cell_on_page += 2) {
        u32 front = *a++, back = *b++;
        if (back & PRIORITY && !(front & PRIORITY)) {
            u32 other = front;
            front = back;
            back = other;
        }
        /* Which halves are to be drawn?  All of them, or one of the cells at the edge. */
        u32 left = !row->cut || column, right = !row->cut || column + 1 < row->columns;
        const u32 *near = TILES + (front & TILE_NUMBER) * 8, *far = TILES + (back & TILE_NUMBER) * 8;
        u32 near_colours = (front >> 9 & 0x30) * 0x01010101u, far_colours = (back >> 9 & 0x30) * 0x01010101u;
        u32 near_turn = front & UPSIDE_DOWN ? 7 : 0, far_turn = back & UPSIDE_DOWN ? 7 : 0;
        u32 *to = cell_on_page;
        for (u32 line = row->first; line <= row->last; line++, to += SCREEN_W / 4) {
            u32 dots = near[line ^ near_turn], below = far[line ^ far_turn], one, two;
            if (!dots) {                                /* nothing of the layer in front in this line */
                dots = dots_of(below, back);
                one = four_dots(dots);
                two = four_dots(dots >> 16);
                if (back & 0x6000) {                    /* dots 0 stay 0, without colours */
                    one |= far_colours & mask_of(one);
                    two |= far_colours & mask_of(two);
                }
            } else {
                dots = dots_of(dots, front);
                one = four_dots(dots);
                two = four_dots(dots >> 16);
                dots |= dots >> 1;
                dots |= dots >> 2;
                if ((~dots & 0x11111111) == 0) {        /* no hole */
                    one |= near_colours;
                    two |= near_colours;
                } else {
                    u32 mask_one = mask_of(one), mask_two = mask_of(two);
                    dots = dots_of(below, back);
                    below = four_dots(dots);
                    one = ((one | near_colours) & mask_one) | ((below | far_colours) & mask_of(below) & ~mask_one);
                    below = four_dots(dots >> 16);
                    two = ((two | near_colours) & mask_two) | ((below | far_colours) & mask_of(below) & ~mask_two);
                }
            }
            if (left)
                to[0] = one;
            if (right)
                to[1] = two;
        }
    }
}

/* x and y: which dot of the map is our upper left one.  x is a multiple of 4 (map_picture.s sees to that). */
void draw_map(u32 x, u32 y)
{
    u32 code[FAST_WORDS];
    u16 a[MOST_COLUMNS], b[MOST_COLUMNS];
    struct Row row = {a, b, SCREEN_W / CELL, 0, 0, 0, x % CELL};

    if (row.cut)
        row.columns++;
    copy_code(code, row_code, row_end - row_code);
    for (int line = -(int)(y % CELL); line < SCREEN_H; line += CELL) {
        row.first = line < 0 ? -line : 0;
        row.last = line > SCREEN_H - CELL ? SCREEN_H - 1 - line : CELL - 1;
        row.to = (u32 *)(PAGE + (line + (int)row.first) * SCREEN_W) - (row.cut ? 1 : 0);
        find_cells(LAYER_A, x & ~7, y + line, a, row.columns);
        find_cells(LAYER_B, x & ~7, y + line, b, row.columns);
        ((void (*)(const struct Row *))code)(&row);
    }
}

/* ---- people ---- */

/*
 * While walking, people, chests and so on are sprites.  Now they become a part of the picture, from the last sprite to the first one.
 * What has priority in the map, treetops for example, stays in front of them.
 */
#define SPRITES ((const u16 *)0x07000000)               /* 128 times four halfwords */
#define SPRITE_TILES ((const u8 *)0x06010000)
#define MAP_X (*(const u32 *)0x02024398)
#define MAP_Y (*(const u32 *)0x0202439C)
enum { NUMBER_OF_SPRITES = 128, NOT_SHOWN = 0x300, LOWEST_LINE = 224, LEFT_OF_SCREEN = 0x100, TURNED_ROUND = 0x1000, ON_ITS_HEAD = 0x2000,
       TEXT_COLOURS = 14 };                             /* the text window and the face in it are sprites, too, with colours 14 and 15 */

struct Person {
    const u16 *a, *b;                                   /* the cells of the map behind the lines first to last, from the column `cells_x` on */
    int cells_x, cells_y;
    int x, y, width, height;                            /* the whole sprite on the screen; may stick out */
    int left, right, first, last;                       /* what of it is to be drawn now */
    u32 turned, colours;
    const u8 *tiles;
};
extern const u32 people_code[], people_end[];           /* link.ld */

FAST("people") void draw_person(const struct Person *person)
{
    for (int y = person->first; y <= person->last; y++) {
        int row = y - person->y, map_line = y - person->cells_y;
        if (person->turned & ON_ITS_HEAD)
            row = person->height - 1 - row;
        const u8 *dots = person->tiles + (row / CELL * (person->width / CELL) * 8 + row % CELL) * 4;
        u8 *to = PAGE + y * SCREEN_W;
        u32 covered = 0;
        for (int x = person->left; x < person->right; x++) {
            u32 in_cell = (x - person->cells_x) & 7;
            if (!in_cell || x == person->left) {        /* another cell of the map: what of it is in front of him? */
                u32 a = person->a[(x - person->cells_x) >> 3], b = person->b[(x - person->cells_x) >> 3];
                covered = 0;
                if (a & PRIORITY)
                    covered = dots_of(TILES[(a & TILE_NUMBER) * 8 + (a & UPSIDE_DOWN ? 7 - map_line : map_line)], a);
                if (b & PRIORITY)
                    covered |= dots_of(TILES[(b & TILE_NUMBER) * 8 + (b & UPSIDE_DOWN ? 7 - map_line : map_line)], b);
                covered >>= 4 * in_cell;
            }
            u32 column = person->turned & TURNED_ROUND ? person->width - 1 - (x - person->x) : x - person->x;
            u32 dot = dots[(column >> 3) * 32 + (column >> 1 & 3)] >> (column & 1 ? 4 : 0) & 15;
            if (dot && !(covered & 15))
                to[x] = dot | person->colours;
            covered >>= 4;
        }
    }
}

/* Instead of the game's routine at 08C9CDA0. */
void draw_people(void)
{
    static const u8 sizes[3][4][2] = {{{8, 8}, {16, 16}, {32, 32}, {64, 64}}, {{16, 8}, {32, 8}, {32, 16}, {64, 32}},
                                      {{8, 16}, {8, 32}, {16, 32}, {32, 64}}};
    u32 code[PEOPLE_WORDS];
    u16 a[64 / CELL + 1], b[64 / CELL + 1];
    struct Person person;

    person.a = a;
    person.b = b;
    copy_code(code, people_code, people_end - people_code);
    for (int n = NUMBER_OF_SPRITES - 1; n >= 0; n--) {
        u32 first = SPRITES[4 * n], second = SPRITES[4 * n + 1], third = SPRITES[4 * n + 2], shape = first >> 14;
        if (first & NOT_SHOWN || shape == 3 || third >> 12 >= TEXT_COLOURS)
            continue;
        person.x = second & 0x1FF;
        if (person.x >= LEFT_OF_SCREEN)
            person.x -= 0x200;
        person.y = first & 0xFF;
        if (person.y >= LOWEST_LINE)
            person.y -= 0x100;
        person.width = sizes[shape][second >> 14][0];
        person.height = sizes[shape][second >> 14][1];
        person.left = person.x > 0 ? person.x : 0;
        person.right = person.x + person.width < SCREEN_W ? person.x + person.width : SCREEN_W;
        int end = person.y + person.height < SCREEN_H ? person.y + person.height : SCREEN_H;
        if (person.left >= person.right || end <= 0)
            continue;
        person.turned = second & (TURNED_ROUND | ON_ITS_HEAD);
        person.colours = third >> 8 & 0xF0;
        person.tiles = SPRITE_TILES + (third & 0x3FF) * 32;
        person.cells_x = person.left - (int)((MAP_X + person.left) % CELL);
        for (int line = person.y > 0 ? person.y : 0; line < end; line = person.last + 1) {      /* one row of cells of the map after the other */
            person.cells_y = line - (int)((MAP_Y + line) % CELL);
            person.first = line;
            person.last = person.cells_y + CELL - 1 < end - 1 ? person.cells_y + CELL - 1 : end - 1;
            u32 count = (person.right - 1 - person.cells_x) / CELL + 1;
            find_cells(LAYER_A, MAP_X + person.cells_x, MAP_Y + person.cells_y, a, count);
            find_cells(LAYER_B, MAP_X + person.cells_x, MAP_Y + person.cells_y, b, count);
            ((void (*)(const struct Person *))code)(&person);
        }
    }
}
