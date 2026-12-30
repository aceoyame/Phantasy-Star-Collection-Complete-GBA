/* picture.c - draws one line of the Mega Drive's picture: two planes of tiles that scroll, a window that does not, and sprites.
 *
 * A pixel is kept as: bits 0-3 colour of the tile, 4-5 palette, 6 "in front".  Colour 0 lets the layer behind it through. */
#include <string.h>
#include "vdp.h"

enum { COLOUR = 15, PALETTE_AND_COLOUR = 63, IN_FRONT = 64 };
enum { ROOM = 32 };                           /* on both sides of a line, so that tiles may stick out */

/* an entry of a tile map: bits 0-10 number of the tile, 11 mirrored, 12 upside down, 13-14 palette, 15 in front */
enum { MIRRORED = 0x800, UPSIDE_DOWN = 0x1000 };

static unsigned word_at(const struct Vdp *v, unsigned address)
{
    return v->video_ram[address & 0xFFFF] << 8 | v->video_ram[(address + 1) & 0xFFFF];
}

/* What is computed once: the picture is drawn 13 million pixels a second, and small computers have to do it, too. */
static struct {
    uint16_t pair[2][256];                    /* the two pixels in a byte of a tile, the left one in the lower half; [1]: mirrored */
    uint32_t rgb[3][512];                     /* for each enum Light: red in bits 0-2, green in 3-5, blue in 6-8 */
    uint8_t rank[3][128];                     /* of a pixel of plane B, plane A and a sprite: the highest one is seen */
    int are_made;
} tables;

/* Draws a row of eight pixels.  A tile has 32 bytes: eight rows of eight pixels with four bits. */
static inline void draw_row(const struct Vdp *v, unsigned entry, int row, uint8_t *out)
{
    const uint8_t *pixels = v->video_ram + (((entry & 0x7FF) * 32 + (entry & UPSIDE_DOWN ? 7 - row : row) * 4) & 0xFFFF);
    uint32_t above = (entry >> 9 & (IN_FRONT | 0x30)) * 0x01010101u, dots[2];
    const uint16_t *pair = tables.pair[entry & MIRRORED ? 1 : 0];

    if (entry & MIRRORED) {
        dots[0] = pair[pixels[3]] | (uint32_t)pair[pixels[2]] << 16;
        dots[1] = pair[pixels[1]] | (uint32_t)pair[pixels[0]] << 16;
    } else {
        dots[0] = pair[pixels[0]] | (uint32_t)pair[pixels[1]] << 16;
        dots[1] = pair[pixels[2]] | (uint32_t)pair[pixels[3]] << 16;
    }
    dots[0] |= above;
    dots[1] |= above;
    memcpy(out, dots, sizeof dots);
}

/* ---- the planes ------------------------------------------------------------------------------------------------------------ */

static int horizontal_scroll(const struct Vdp *v, int plane, int line)
{
    static const int row_of_table[4] = { 0, 7, 0xF8, 0xFF };          /* one for all; first 8 lines again; per 8 lines; per line */
    unsigned table = (v->reg[13] & 0x3F) << 10;

    return word_at(v, table + (line & row_of_table[v->reg[11] & 3]) * 4 + plane * 2) & 0x3FF;
}

static void draw_plane(const struct Vdp *v, int plane, int line, int columns, uint8_t *out)
{
    static const int sizes[4] = { 32, 64, 32, 128 };
    int width = sizes[v->reg[16] & 3], height = sizes[v->reg[16] >> 4 & 3];
    unsigned map = plane ? (v->reg[4] & 7) << 13 : (v->reg[2] & 0x38) << 10;
    int scroll_x = horizontal_scroll(v, plane, line), scrolls_in_columns = v->reg[11] & 4;

    if (!scrolls_in_columns) {                            /* the whole line comes from one row of the map */
        int y = line + (v->vertical_scroll[plane] & 0x3FF), first = (scroll_x & 15) - 16;
        unsigned row = (map + ((y >> 3) & (height - 1)) * width * 2) & 0xFFFF, at = (first - scroll_x) >> 3;
        for (int x = first; x < columns; x += 8, at++) {
            const uint8_t *entry = v->video_ram + ((row + (at & (width - 1)) * 2) & 0xFFFF);
            draw_row(v, entry[0] << 8 | entry[1], y & 7, out + x);
        }
        return;
    }
    for (int x = (scroll_x & 15) - 16; x < columns; x += 16) {        /* two tiles share one vertical scroll */
        int y = line + (v->vertical_scroll[(x < 0 ? 0 : x >> 4) * 2 + plane] & 0x3FF);
        int from_x = (x - scroll_x) >> 3;
        for (int tile = 0; tile < 2; tile++) {
            unsigned at = ((y >> 3) & (height - 1)) * width + ((from_x + tile) & (width - 1));
            draw_row(v, word_at(v, map + at * 2), y & 7, out + x + tile * 8);
        }
    }
}

/* The window replaces plane A in a part of the picture. */
static void draw_window(const struct Vdp *v, int line, int columns, uint8_t *out)
{
    int wide = columns == 320, from = 0, to = columns / 8;
    int border_x = (v->reg[17] & 31) * 2, border_y = v->reg[18] & 31, row = line >> 3;
    unsigned map = (v->reg[3] & (wide ? 0x3C : 0x3E)) << 10;

    if (!(v->reg[18] & 0x80 ? row >= border_y : row < border_y)) {     /* not a whole line of it */
        if (v->reg[17] & 0x80)
            from = border_x < to ? border_x : to;
        else
            to = border_x < to ? border_x : to;
    }
    for (int x = from; x < to; x++)
        draw_row(v, word_at(v, map + (row * (wide ? 64 : 32) + x) * 2), line & 7, out + x * 8);
}

/* ---- sprites ----------------------------------------------------------------------------------------------------------------- */

static void draw_sprite(const struct Vdp *v, const uint8_t *sprite, int line, uint8_t *out, int columns, uint8_t *flags)
{
    int y = ((sprite[0] << 8 | sprite[1]) & 0x3FF) - 128, x = ((sprite[6] << 8 | sprite[7]) & 0x1FF) - 128;
    int width = (sprite[2] >> 2 & 3) + 1, height = (sprite[2] & 3) + 1, row = line - y;
    unsigned entry = sprite[4] << 8 | sprite[5], tile = entry & 0x7FF;

    if (entry & UPSIDE_DOWN)
        row = height * 8 - 1 - row;
    for (int column = 0; column < width; column++) {
        int from = entry & MIRRORED ? width - 1 - column : column;
        uint8_t pixels[8];
        draw_row(v, (entry & 0xE800) | ((tile + from * height + (row >> 3)) & 0x7FF), row & 7, pixels);
        for (int k = 0; k < 8; k++) {
            int at = x + column * 8 + k;
            if (at < 0 || at >= columns || !(pixels[k] & COLOUR))
                continue;
            if (out[at] & COLOUR)
                *flags |= 0x20;                           /* two sprites touch */
            else
                out[at] = pixels[k];
        }
    }
}

/* Returns how many there are on this line. */
static int draw_sprites(struct Vdp *v, int line, int columns, uint8_t *out)
{
    int wide = columns == 320, most = wide ? 80 : 64, most_here = wide ? 20 : 16, here = 0, pixels = 0, number = 0, covered = 0;
    const uint8_t *table = v->video_ram + ((v->reg[5] & (wide ? 0x7E : 0x7F)) << 9);

    memset(out, 0, columns);
    for (int i = 0; i < most; i++) {
        const uint8_t *sprite = table + number * 8;
        int y = ((sprite[0] << 8 | sprite[1]) & 0x3FF) - 128, height = ((sprite[2] & 3) + 1) * 8;
        if (line >= y && line < y + height) {
            if (++here > most_here) {
                v->sprite_flags |= 0x40;                  /* too many on this line */
                break;
            }
            if (((sprite[6] << 8 | sprite[7]) & 0x1FF) == 0 && here > 1)
                covered = 1;                              /* x = 0 hides the rest of the list */
            if (!covered)
                draw_sprite(v, sprite, line, out, columns, &v->sprite_flags);
            pixels += ((sprite[2] >> 2 & 3) + 1) * 8;
            if (pixels >= columns)
                break;
        }
        number = sprite[3] & 127;
        if (number == 0 || number >= most)
            break;
    }
    return here;
}

/* ---- putting the layers together ------------------------------------------------------------------------------------------------ */

enum Light { NORMAL, SHADOW, HIGHLIGHT };

static void make_tables(void)
{
    if (tables.are_made)
        return;
    for (int byte = 0; byte < 256; byte++) {
        tables.pair[0][byte] = byte >> 4 | (byte & 15) << 8;
        tables.pair[1][byte] = (byte & 15) | byte >> 4 << 8;
    }
    for (int light = NORMAL; light <= HIGHLIGHT; light++)
        for (int colour = 0; colour < 512; colour++) {
            uint32_t out = 0;
            for (int i = 0; i < 3; i++) {                 /* red, green, blue: three bits each */
                int level = (colour >> (3 * i) & 7) * 2;
                level = light == SHADOW ? level / 2 : light == HIGHLIGHT ? level / 2 + 7 : level;
                out |= (uint32_t)(level * 255 / 14) << 8 * i;
            }
            tables.rgb[light][colour] = out;
        }
    for (int layer = 0; layer < 3; layer++)               /* those in front come first, then the sprite, plane A, plane B */
        for (int pixel = 0; pixel < 128; pixel++)
            tables.rank[layer][pixel] = pixel & COLOUR ? (pixel & IN_FRONT ? 4 : 0) + 1 + layer : 0;
    tables.are_made = 1;
}

static inline uint32_t rgb(uint16_t colour, enum Light light)
{
    return tables.rgb[light][(colour >> 1 & 7) | (colour >> 2 & 0x38) | (colour >> 3 & 0x1C0)];
}

/* With "shadow and highlight" everything behind is dark, and sprites in the last two colours of palette 3 only change the light. */
static uint32_t with_light(const struct Vdp *v, uint8_t a, uint8_t b, uint8_t sprite, uint8_t top)
{
    enum { BRIGHTER = 0x3E, DARKER = 0x3F };
    int light = (a | b) & IN_FRONT ? NORMAL : SHADOW, kind = sprite & PALETTE_AND_COLOUR;

    if (top == sprite && (sprite & COLOUR)) {
        if (kind == BRIGHTER || kind == DARKER) {
            top = (a & IN_FRONT) && (a & COLOUR) ? a : (b & IN_FRONT) && (b & COLOUR) ? b : a & COLOUR ? a : b & COLOUR ? b : 0;
            light = kind == DARKER ? SHADOW : light == SHADOW ? NORMAL : HIGHLIGHT;
        } else if ((sprite & IN_FRONT) || (kind & COLOUR) == 14)
            light = NORMAL;
    }
    return rgb(v->colours[top & COLOUR ? top & PALETTE_AND_COLOUR : v->reg[7] & 63], light);
}

/* The colours of all pixels as they are kept here: colour 0 of every palette shows the background. */
static void read_colours(const struct Vdp *v, uint32_t of_pixel[128])
{
    uint32_t background = rgb(v->colours[v->reg[7] & 63], NORMAL);

    for (int i = 0; i < 64; i++)
        of_pixel[i] = of_pixel[i + 64] = i & COLOUR ? rgb(v->colours[i], NORMAL) : background;
}

/* Four pixels at once: where "upper" is seen and not "lower", which lies behind it.  That is where it has a colour, unless only the lower
 * one is in front. */
static inline uint32_t lay_over(uint32_t lower, uint32_t upper)
{
    enum { EACH = 0x01010101 };
    uint32_t upper_has = ((upper & COLOUR * EACH) + COLOUR * EACH) >> 4, lower_has = ((lower & COLOUR * EACH) + COLOUR * EACH) >> 4;
    uint32_t is_seen = upper_has & (upper >> 6 | ~(lower_has & lower >> 6)) & EACH, mask = is_seen * 0xFF;

    return (upper & mask) | (lower & ~mask);
}

static void lay_line_over(uint8_t *lower, const uint8_t *upper, int columns)
{
    for (int x = 0; x < columns; x += 4) {
        uint32_t one, other;
        memcpy(&one, lower + x, 4);
        memcpy(&other, upper + x, 4);
        one = lay_over(one, other);
        memcpy(lower + x, &one, 4);
    }
}

void vdp_draw_line(struct Vdp *v, int line, uint32_t *out)
{
    int columns = vdp_columns(v);
    uint8_t room_a[ROOM + MD_MOST_COLUMNS + ROOM], room_b[ROOM + MD_MOST_COLUMNS + ROOM], sprites[MD_MOST_COLUMNS];
    uint8_t *a = room_a + ROOM, *b = room_b + ROOM;
    uint32_t of_pixel[128];

    make_tables();
    if (!(v->reg[1] & 0x40)) {                            /* the picture is switched off */
        uint32_t background = rgb(v->colours[v->reg[7] & 63], NORMAL);
        for (int x = 0; x < columns; x++)
            out[x] = background;
        return;
    }
    draw_plane(v, 1, line, columns, b);
    draw_plane(v, 0, line, columns, a);
    draw_window(v, line, columns, a);
    int has_sprites = draw_sprites(v, line, columns, sprites);

    if (v->reg[12] & 8) {
        for (int x = 0; x < columns; x++) {
            uint8_t top = b[x], rank = tables.rank[0][top];
            if (tables.rank[1][a[x]] > rank)
                rank = tables.rank[1][top = a[x]];
            if (tables.rank[2][sprites[x]] > rank)
                top = sprites[x];
            out[x] = with_light(v, a[x], b[x], sprites[x], top);
        }
        return;
    }
    read_colours(v, of_pixel);
    lay_line_over(b, a, columns);
    if (has_sprites)
        lay_line_over(b, sprites, columns);
    for (int x = 0; x < columns; x++)
        out[x] = of_pixel[b[x]];
}

void vdp_skip_line(struct Vdp *v, int line)
{
    uint8_t sprites[MD_MOST_COLUMNS];

    make_tables();
    if (v->reg[1] & 0x40)
        draw_sprites(v, line, vdp_columns(v), sprites);       /* whether they touch, and whether there are too many */
}

void vdp_draw_tile(const struct Vdp *v, unsigned entry, uint32_t *out, int pitch)
{
    make_tables();
    for (int row = 0; row < 8; row++, out += pitch) {
        uint8_t dots[8];
        draw_row(v, entry, row, dots);
        for (int x = 0; x < 8; x++)
            if (dots[x] & COLOUR)
                out[x] = rgb(v->colours[dots[x] & PALETTE_AND_COLOUR], NORMAL);
    }
}
