/* scene_portable.c - the pictures and the light of the scenes in the portable version.  See ingame/scene.h; the text is in
 * ingame/scene.c.  The GBA has ingame/scene_screen.c instead.
 *
 * A scene has a canvas as large as the screen of the GBA.  It stands in the middle of a black picture, and the windows with the text are
 * drawn over it. */
#include <string.h>
#include "menu_layer.h"
#include "ps2.h"
#include "scene.h"
#include "ui.h"
#include "ui_layer.h"

static uint32_t canvas[MENU_HEIGHT][MENU_WIDTH];
static int is_open;

/* ---- light ---------------------------------------------------------------------------------------------------------------- */

enum { FULL_LIGHT = 16 };
static int light_now, light_is_white;

void sc_light(int from, int to, int white)
{
    light_is_white = white;
    for (light_now = from;; light_now += from < to ? 1 : -1) {
        sc_wait(2);
        if (light_now == to)
            break;
    }
}

void scene_draw_light(uint32_t *picture)
{
    if (!light_now)
        return;
    for (int i = 0; i < MD_MOST_COLUMNS * MD_VISIBLE_LINES; i++) {
        uint32_t dot = light_is_white ? ~picture[i] : picture[i], out = 0;       /* to white = the negative to black */
        for (int shift = 0; shift < 24; shift += 8)
            out |= (dot >> shift & 255) * (FULL_LIGHT - light_now) / FULL_LIGHT << shift;
        picture[i] = (light_is_white ? ~out : out) & 0xFFFFFF;
    }
}

/* ---- beginning and end -------------------------------------------------------------------------------------------------------- */

void scene_clear(void)
{
    is_open = light_now = 0;
}

void scene_draw(uint32_t *picture)
{
    if (!is_open)
        return;
    memset(picture, 0, MD_MOST_COLUMNS * MD_VISIBLE_LINES * sizeof *picture);
    for (int y = 0; y < MENU_HEIGHT; y++)
        memcpy(picture + (MENU_TOP + y) * MD_MOST_COLUMNS + MENU_LEFT, canvas[y], sizeof canvas[y]);
}

/* Clears whole letters, windows and pictures. */
void sc_clear(int column, int row, int width, int height)
{
    for (int y = row; y < row + height; y++) {
        for (int x = column; x < column + width; x++) {
            *ui_cell(x, y) = 0;
            if (x < MENU_WIDTH / 8 && y < MENU_HEIGHT / 8)
                for (int line = 0; line < 8; line++)
                    memset(&canvas[8 * y + line][8 * x], 0, 8 * sizeof **canvas);
        }
    }
}

void sc_open(void)
{
    sc_light(0, FULL_LIGHT, 0);
    ui_open(2);
    is_open = 1;
    sc_clear(0, 0, 31, 21);
    sc_light(0, 0, 0);
}

static void put_back(void)
{
    sc_clear(0, 0, 31, 21);
    ui_close();
    is_open = 0;
}

void sc_close(void)
{
    sc_light(0, FULL_LIGHT, 0);
    put_back();
    sc_light(FULL_LIGHT, 0, 0);
}

/* ---- pictures ----------------------------------------------------------------------------------------------------------------- */

/* from a colour of the GBA, five bits each for red, green and blue */
static uint32_t from_gba(unsigned colour)
{
    uint32_t out = 0;

    for (int i = 0; i < 3; i++)
        out |= (colour >> 5 * i & 31) * 255 / 31 << 8 * i;
    return out;
}

/* The packed format of the GBA's BIOS, see art/gbalz.py. */
static void unpack(u32 gba_address, u8 *out, unsigned room)
{
    const u8 *in = MEM(gba_address);
    unsigned size = in[1] | in[2] << 8 | in[3] << 16, done = 0;

    if (size > room)
        size = room;
    in += 4;
    while (done < size) {
        int kinds = *in++;
        for (int i = 0; i < 8 && done < size; i++, kinds <<= 1) {
            if (!(kinds & 0x80)) {
                out[done++] = *in++;
                continue;
            }
            unsigned length = (in[0] >> 4) + 3, back = ((in[0] & 15) << 8 | in[1]) + 1;
            in += 2;
            for (; length && done < size; length--, done++)
                out[done] = out[done - back];
        }
    }
}

/* The picture that is shown: its tiles as in the ROM, and its map with two bytes for each place. */
static const struct ArtEntry *art;
static u8 art_tiles[0x400][32], art_map[32 * 32][2];

static void load_art(int slot)
{
    art = sc_find_art(slot);
    unpack(art->tiles, art_tiles[0], sizeof art_tiles);
    if (art->more_tiles)
        unpack(art->more_tiles, art_tiles[ART_LOW_TILES], sizeof art_tiles - ART_LOW_TILES * 32);
    unpack(art->map, art_map[0], sizeof art_map);
}

/* Draws the picture with its corner at x, y.  Only the dots inside a frame are drawn. */
struct Frame {
    int left, top, right, bottom;
};

static void draw_art(int left, int top, struct Frame frame)
{
    for (int y = frame.top; y < frame.bottom; y++) {
        for (int x = frame.left; x < frame.right; x++) {
            int from_x = x - left, from_y = y - top;
            if (from_x < 0 || from_y < 0 || from_x >= 8 * art->width || from_y >= 8 * art->height)
                continue;

            /* place in the map: bits 0-9 number of the tile, 10 mirrored, 11 upside down, 12-15 palette */
            const u8 *place = art_map[from_y / 8 * art->width + from_x / 8];
            int value = place[0] | place[1] << 8;
            int column = value & 0x400 ? 7 - from_x % 8 : from_x % 8, line = value & 0x800 ? 7 - from_y % 8 : from_y % 8;
            int two_dots = art_tiles[value & 0x3FF][4 * line + column / 2], dot = column & 1 ? two_dots >> 4 : two_dots & 15;
            canvas[y][x] = dot ? from_gba(((const u16 *)MEM(art->palette))[(value >> 12) * 16 + dot]) : 0;
        }
    }
}

void sc_show(int slot, int column, int row)
{
    static const struct Frame whole_canvas = { 0, 0, MENU_WIDTH, MENU_HEIGHT };

    if (!sc_art(slot))
        return;
    load_art(slot);
    draw_art(8 * column, 8 * row, whole_canvas);
}

/* ---- the game's portraits --------------------------------------------------------------------------------------------------------- */

void sc_portrait(int side, int who)
{
    const struct Portrait *portrait = sc_find_portrait(who);
    int column = side ? 18 : 0;
    u8 tiles[PORTRAIT_TILES][32] = { { 0 } };

    sc_clear(column, 0, 12, 12);
    if (!portrait)
        return;

    u32 address = portrait->tiles;
    for (int i = 0; i < PORTRAIT_TILES && address; i++)
        address = sc_unpack_portrait_tile(address, tiles[i]);
    ui_window(column, 0, 12, 12);
    for (int y = 0; y < 8 * PORTRAIT_SIZE; y++) {
        for (int x = 0; x < 8 * PORTRAIT_SIZE; x++) {
            int tile = P2ROM(portrait->map + PORTRAIT_SIZE * (y / 8) + x / 8) - portrait->first_tile;
            int two_dots = tiles[tile][y % 8 * 4 + x % 8 / 2];               /* the left dot is in the upper half */
            canvas[8 + y][8 * (column + 1) + x] = from_gba(portrait->palette[x & 1 ? two_dots & 15 : two_dots >> 4]);
        }
    }
    for (int y = 1; y <= PORTRAIT_SIZE; y++)                                 /* the window shall not cover it */
        for (int x = 1; x <= PORTRAIT_SIZE; x++)
            *ui_cell(column + x, y) = 0;
}

/* ---- the page in the ending --------------------------------------------------------------------------------------------------------- */

void sc_page(int slot, const char *const *lines, int count)
{
    enum { PICTURE_X = 112, LETTER_BACKGROUND = 11 };
    static const struct Frame frame = { 114, 2, 238, 158 };                  /* where the picture shows */
    uint16_t *letter_background = &md.vdp.colours[LETTER_BACKGROUND], background_before;

    sc_open();
    load_art(slot);
    int hidden_lines = 8 * art->height - (frame.bottom - frame.top);
    if (hidden_lines < 0)
        hidden_lines = 0;

    background_before = *letter_background;
    *letter_background = 0;                                                  /* black in the ending, blue in the field */
    draw_art(PICTURE_X, frame.top - hidden_lines, frame);
    sc_light(FULL_LIGHT, 0, 0);

    sc_wait(40);
    for (; hidden_lines > 0; hidden_lines--) {
        draw_art(PICTURE_X, frame.top + 1 - hidden_lines, frame);
        sc_wait(2);
    }
    sc_wait(20);
    for (int i = 0; i < count; i++) {
        for (int k = 0; lines[i][k]; k++) {
            char one[2] = { lines[i][k], 0 };
            ui_text(1 + k, 5 + 2 * i, one);
            sc_wait(3);
        }
    }
    sc_wait(330);
    sc_light(0, FULL_LIGHT, 0);
    *letter_background = background_before;
    put_back();
    sc_light(0, 0, 0);
}
