/* picture.c - draws one line of the picture: a background of 32 x 28 tiles, then up to 64 sprites.
 *
 * The video chip computes 256 x 192 pixels.  The Game Gear shows the middle of them, 160 x 144. */
#include <string.h>
#include "mastersystem.h"

enum { SPRITE_COLOURS = 16 };                 /* the second half of the 32 colours */

/* register 0 */
enum { ROWS_STAND_STILL = 0x40, COLUMNS_STAND_STILL = 0x80, HIDE_LEFT_COLUMN = 0x20, SPRITES_8_LEFT = 0x08 };
/* register 1 */
enum { PICTURE_ON = 0x40, TALL_SPRITES = 0x02, BIG_SPRITES = 0x01 };

/* a pixel of a tile: four bytes per row, one bit of the colour in each */
static int tile_pixel(const uint8_t *row, int bit)
{
    return (row[0] >> bit & 1) | (row[1] >> bit & 1) << 1 | (row[2] >> bit & 1) << 2 | (row[3] >> bit & 1) << 3;
}

/* What is computed once: the eight pixels of a row for each of its bytes, the left one lowest; [1]: mirrored. */
static struct { uint32_t dots[2][256][2]; int are_made; } tables;

static void make_tables(void)
{
    if (tables.are_made)
        return;
    for (int byte = 0; byte < 256; byte++)
        for (int x = 0; x < 8; x++) {
            tables.dots[0][byte][x >> 2] |= (uint32_t)(byte >> (7 - x) & 1) << 8 * (x & 3);
            tables.dots[1][byte][x >> 2] |= (uint32_t)(byte >> x & 1) << 8 * (x & 3);
        }
    tables.are_made = 1;
}

/* The pixels from "first" to "last" - 1, which all have the same vertical scroll. */
static void draw_tiles(const struct MasterSystem *m, int from_y, int scroll_x, int first, int last, uint8_t *pixel, uint8_t *in_front)
{
    const uint8_t *vram = m->video_ram;
    unsigned map = (m->video_register[2] & 0x0E) << 10;

    from_y %= 224;
    for (int x = first; x < last;) {
        int from_x = (x - scroll_x) & 255, skip = from_x & 7, count = 8 - skip < last - x ? 8 - skip : last - x;
        unsigned at = map + (from_y >> 3) * 64 + (from_x >> 3) * 2;
        unsigned entry = vram[at & 0x3FFF] | vram[(at + 1) & 0x3FFF] << 8;
        const uint8_t *row = vram + (((entry & 0x1FF) * 32 + (entry & 0x400 ? 7 - (from_y & 7) : from_y & 7) * 4) & 0x3FFF);
        const uint32_t (*dots)[2] = tables.dots[entry & 0x200 ? 1 : 0];
        uint32_t palette = entry & 0x800 ? SPRITE_COLOURS * 0x01010101u : 0, colours[2], kept[2], front[2];

        for (int half = 0; half < 2; half++) {
            colours[half] = dots[row[0]][half] | dots[row[1]][half] << 1 | dots[row[2]][half] << 2 | dots[row[3]][half] << 3;
            kept[half] = colours[half] | palette;
            front[half] = entry & 0x1000 ? colours[half] : 0;
        }
        if (count == 8) {
            memcpy(pixel + x, kept, 8);
            memcpy(in_front + x, front, 8);
        } else {
            memcpy(pixel + x, (const uint8_t *)kept + skip, count);
            memcpy(in_front + x, (const uint8_t *)front + skip, count);
        }
        x += count;
    }
}

static void draw_background(const struct MasterSystem *m, int line, uint8_t *pixel, uint8_t *in_front)
{
    enum { LAST_COLUMNS = 192 };              /* eight columns on the right can stand still */
    const uint8_t *reg = m->video_register;
    int scroll_x = (reg[0] & ROWS_STAND_STILL) && line < 16 ? 0 : reg[8];             /* the first two rows, too */

    draw_tiles(m, line + reg[9], scroll_x, 0, LAST_COLUMNS, pixel, in_front);
    draw_tiles(m, line + (reg[0] & COLUMNS_STAND_STILL ? 0 : reg[9]), scroll_x, LAST_COLUMNS, SMS_WIDTH, pixel, in_front);
}

static void draw_sprites(const struct MasterSystem *m, int line, uint8_t *pixel, const uint8_t *in_front)
{
    const uint8_t *reg = m->video_register, *vram = m->video_ram, *table = vram + ((reg[5] & 0x7E) << 7);
    int zoom = reg[1] & BIG_SPRITES, tall = reg[1] & TALL_SPRITES, height = (tall ? 16 : 8) << zoom, on_this_line = 0;
    uint8_t taken[SMS_WIDTH];                 /* the first sprite wins */

    memset(taken, 0, sizeof taken);
    for (int i = 0; i < 64; i++) {
        int y = table[i];
        if (y == 0xD0)                        /* end of the list */
            break;
        y = y + 1 > 240 ? y + 1 - 256 : y + 1;
        if (line < y || line >= y + height)
            continue;
        if (++on_this_line > 8)
            break;
        int left = table[128 + i * 2] - (reg[0] & SPRITES_8_LEFT ? 8 : 0);
        unsigned tile = table[129 + i * 2] | (reg[6] & 4 ? 256 : 0);
        if (tall)
            tile &= ~1u;
        const uint8_t *row = vram + ((tile * 32 + ((line - y) >> zoom) * 4) & 0x3FFF);
        for (int k = 0; k < 8 << zoom; k++) {
            int x = left + k, colour = tile_pixel(row, 7 - (k >> zoom));
            if (x < 0 || x >= SMS_WIDTH || taken[x] || !colour)
                continue;
            taken[x] = 1;
            if (!in_front[x])
                pixel[x] = SPRITE_COLOURS | colour;
        }
    }
}

static uint32_t rgb(const struct MasterSystem *m, int number)
{
    if (m->is_gamegear) {
        unsigned colour = m->colours[number * 2] | m->colours[number * 2 + 1] << 8;
        return (colour & 15) * 17 | (colour >> 4 & 15) * 17 << 8 | (colour >> 8 & 15) * 17 << 16;
    }
    unsigned colour = m->colours[number];
    return (colour & 3) * 85 | (colour >> 2 & 3) * 85 << 8 | (colour >> 4 & 3) * 85 << 16;
}

void sms_draw_line(const struct MasterSystem *m, int y, uint32_t *out)
{
    const uint8_t *reg = m->video_register;
    int first = m->is_gamegear ? GG_LEFT : 0, width = m->is_gamegear ? GG_WIDTH : SMS_WIDTH, border = SPRITE_COLOURS | (reg[7] & 15);
    uint8_t pixel[SMS_WIDTH], in_front[SMS_WIDTH];
    uint32_t colours[2 * SPRITE_COLOURS];

    make_tables();
    for (int i = 0; i < 2 * SPRITE_COLOURS; i++)
        colours[i] = rgb(m, i);
    if (m->is_gamegear)
        y += GG_TOP;
    memset(pixel, border, sizeof pixel);
    if (reg[1] & PICTURE_ON) {
        draw_background(m, y, pixel, in_front);
        draw_sprites(m, y, pixel, in_front);
        if (reg[0] & HIDE_LEFT_COLUMN)
            memset(pixel, border, 8);
    }
    for (int x = 0; x < width; x++)
        out[x] = colours[pixel[first + x]];
}
