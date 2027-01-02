/* scene_screen.c - the pictures and the light of the scenes on the GBA.  See scene.h; the text is in scene.c.  The portable version has
 * portable/collection/scene_portable.c instead.
 *
 * Everything is drawn on the window layer, whose position and letters belong to the game.  Its tiles 1 to 125h are free in
 * the field and in the ending.  The tiles from 280h on are the maps of the three other layers, which are switched off during
 * a scene.  sc_open() keeps what is covered and sc_close() puts it back. */
#include "ui.h"
#include "ui_layer.h"
#include "scene.h"
#include "ps2.h"

/* ---- video memory and what is kept of it ---- */

#define TILES(n)     ((volatile u16 *)(0x06008000 + 32 * (n)))        /* the tiles of the window layer */
#define PALETTE      ((volatile u16 *)0x05000000)
#define OTHER_MAPS   ((volatile u16 *)0x0600D000)                     /* maps of the other layers = tiles 280h-2FFh */
#define PAGE_MAP     ((volatile u16 *)0x0600E000)                     /* map of the picture in sc_page() */

#define KEPT_TILES   ((u16 *)0x02036000)
#define KEPT_TILES_TAIL ((u16 *)0x02038004) /* leave the live 32-bit PSII interrupt-work flag at 02038000 */
#define KEPT_MAPS    ((u16 *)0x02038500)
#define UNPACKED_MAP ((u16 *)0x02039E00)                              /* map of the picture that is shown */

enum { WORDS_PER_TILE = 16, HIGH_TILE = 0x280, OTHER_MAPS_WORDS = 3072,
       KEPT_HEAD_WORDS = (0x02038000 - 0x02036000) / 2,
       KEPT_TAIL_WORDS = WORDS_PER_TILE * ART_LOW_TILES - KEPT_HEAD_WORDS };
typedef char scene_backup_fits[(KEPT_TAIL_WORDS > 0 &&
    0x02038004 + 2 * KEPT_TAIL_WORDS <= 0x02038500) ? 1 : -1];

/* the registers of the GBA that are used here */
#define DISPLAY_CONTROL R16(0x04000000)
#define LAYER3_CONTROL  R16(0x0400000E)
#define LAYER3_X        R16(0x0400001C)
#define LAYER3_Y        R16(0x0400001E)
#define WINDOW0_X       R16(0x04000040)
#define WINDOW0_Y       R16(0x04000044)
#define WINDOW_INSIDE   R16(0x04000048)
#define WINDOW_OUTSIDE  R16(0x0400004A)
#define BLEND_CONTROL   R16(0x04000050)
#define BLEND_LIGHT     R16(0x04000054)
enum { DISPLAY_MODE_BITS = 0xFF, DISPLAY_WINDOW_LAYER = 0x100, DISPLAY_LAYER3 = 0x800, DISPLAY_WINDOW0 = 0x2000 };

static u16 display_before;                                            /* DISPLAY_CONTROL when the scene began */

/* number k of the free tiles */
static int free_tile(int k)
{
    return k < ART_LOW_TILES ? 1 + k : HIGH_TILE + k - ART_LOW_TILES;
}

static void copy16(volatile u16 *to, const volatile u16 *from, int count)
{
    while (count-- > 0)
        *to++ = *from++;
}

/* the BIOS routine for packed data */
static void unpack(u32 from, volatile void *to)
{
    __asm__ volatile("movs r0,%0\n movs r1,%1\n swi 0x12" : : "l"(from), "l"(to) : "r0", "r1", "r2", "r3", "memory");
}

/* ---- light ---- */

void sc_light(int from, int to, int white)
{
    BLEND_CONTROL = white ? 0x00BF : 0x00FF;
    for (int light = from;; light += from < to ? 1 : -1) {
        BLEND_LIGHT = light;
        hw_frame();
        hw_frame();
        if (light == to)
            break;
    }
    if (!to)
        BLEND_CONTROL = 0;
}

/* ---- beginning and end ---- */

void sc_clear(int column, int row, int width, int height)
{
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            *ui_cell(column + x, row + y) = 0;
}

void sc_open(void)
{
    sc_light(0, 16, 0);
    ui_open(2);
    display_before = DISPLAY_CONTROL;
    copy16(KEPT_TILES, TILES(1), KEPT_HEAD_WORDS);
    copy16(KEPT_TILES_TAIL, TILES(1) + KEPT_HEAD_WORDS, KEPT_TAIL_WORDS);
    copy16(KEPT_MAPS, OTHER_MAPS, OTHER_MAPS_WORDS);
    sc_clear(0, 0, 31, 21);
    DISPLAY_CONTROL = (display_before & DISPLAY_MODE_BITS) | DISPLAY_WINDOW_LAYER;
    sc_light(0, 0, 0);
}

static void put_back(void)
{
    copy16(TILES(1), KEPT_TILES, KEPT_HEAD_WORDS);
    copy16(TILES(1) + KEPT_HEAD_WORDS, KEPT_TILES_TAIL, KEPT_TAIL_WORDS);
    copy16(OTHER_MAPS, KEPT_MAPS, OTHER_MAPS_WORDS);
    ui_close();
    DISPLAY_CONTROL = display_before;
}

void sc_close(void)
{
    sc_light(0, 16, 0);
    sc_clear(0, 0, 31, 21);
    put_back();
    sc_light(16, 0, 0);
}

/* ---- the pictures ---- */

enum { FIRST_ART_BANK = 8 };

/* Loads tiles, colours and map of a picture. */
static const struct ArtEntry *load_art(int slot)
{
    const struct ArtEntry *art = sc_find_art(slot);

    unpack(art->tiles, TILES(1));
    if (art->more_tiles)
        unpack(art->more_tiles, TILES(HIGH_TILE));
    copy16(PALETTE + 16 * FIRST_ART_BANK, (const u16 *)art->palette, 16 * art->banks);
    unpack(art->map, UNPACKED_MAP);
    return art;
}

/* from the picture's own numbers (tile, mirrored, bank) to a cell of the GBA */
static int art_cell(int value)
{
    return free_tile(value & 1023) | (value & 0xC00) | ((value >> 12) + FIRST_ART_BANK) << 12;
}

void sc_show(int slot, int column, int row)
{
    if (!sc_art(slot))
        return;

    const struct ArtEntry *art = load_art(slot);
    const u16 *map = UNPACKED_MAP;
    for (int y = 0; y < art->height; y++) {
        for (int x = 0; x < art->width; x++) {
            int value = *map++;
            if ((unsigned)(column + x) < 31 && (unsigned)(row + y) < 21)
                *ui_cell(column + x, row + y) = art_cell(value);
        }
    }
}

/* ---- the game's portraits, 10 x 10 tiles ---- */

/* The Mega Drive has the left dot in the upper half of a byte, the GBA in the lower half. */
static int swap_dots(int byte)
{
    return byte >> 4 | (byte & 15) << 4;
}

void sc_portrait(int side, int who)
{
    enum { TILES_PER_SIDE = 110 };
    int column = side ? 18 : 0, first_tile = side ? TILES_PER_SIDE : 0, bank = 14 + side;
    const struct Portrait *portrait = sc_find_portrait(who);

    sc_clear(column, 0, 12, 12);
    if (!portrait)
        return;

    u32 address = portrait->tiles;
    for (int k = 0; k < PORTRAIT_TILES; k++) {
        u8 bytes[32];
        address = sc_unpack_portrait_tile(address, bytes);
        if (!address)
            break;
        volatile u16 *tile = TILES(free_tile(first_tile + k));
        for (int i = 0; i < 16; i++)
            tile[i] = swap_dots(bytes[2 * i]) | swap_dots(bytes[2 * i + 1]) << 8;
    }
    copy16(PALETTE + 16 * bank, portrait->palette, 16);
    ui_window(column, 0, 12, 12);
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 10; x++) {
            int tile = first_tile + P2ROM(portrait->map + 10 * y + x) - portrait->first_tile;
            *ui_cell(column + 1 + x, 1 + y) = free_tile(tile) | bank << 12;
        }
    }
}

/* ---- the page in the ending ---- */

/* The game's interrupt sets the position of layer 3 at the start of every picture from these bytes, high byte first. */
#define LAYER_X_BYTES ((u8 *)0x02019FE2 + ((R8(0x0202E05D) & 63) << 10))
#define LAYER_Y_BYTES ((u8 *)0x02029FE2)
#define LAYER_X_BASE  R32(0x020193E0)
#define LAYER_Y_BASE  R32(0x02019390)

static void move_layer3(int x, int y)
{
    int across = LAYER_X_BASE - x, down = y - LAYER_Y_BASE;

    LAYER_X_BYTES[0] = across >> 8 & 3;
    LAYER_X_BYTES[1] = across;
    LAYER_Y_BYTES[0] = down >> 8 & 3;
    LAYER_Y_BYTES[1] = down;
    /* While a window is open in the field the interrupt leaves these two alone, so they are set here as well. */
    LAYER3_X = x & 0x1FF;
    LAYER3_Y = y & 0x1FF;
}

void sc_page(int slot, const char *const *lines, int count)
{
    enum { PICTURE_X = 112, VISIBLE_LINES = 156, LETTER_BACKGROUND = 11 };

    sc_open();
    const struct ArtEntry *art = load_art(slot);
    int hidden_lines = 8 * art->height - VISIBLE_LINES;
    if (hidden_lines < 0)
        hidden_lines = 0;

    u16 layer3_before = LAYER3_CONTROL, background_before = PALETTE[LETTER_BACKGROUND];
    u8 position_before[4] = { LAYER_X_BYTES[0], LAYER_X_BYTES[1], LAYER_Y_BYTES[0], LAYER_Y_BYTES[1] };

    for (int i = 0; i < 1024; i++)
        PAGE_MAP[i] = 0;
    for (int y = 0; y < art->height; y++)
        for (int x = 0; x < art->width; x++)
            PAGE_MAP[32 * y + x] = art_cell(UNPACKED_MAP[art->width * y + x]);

    PALETTE[LETTER_BACKGROUND] = 0;                                   /* black in the ending, blue in the field */
    LAYER3_CONTROL = 1 | 2 << 2 | 28 << 8;                            /* tiles at 06008000, map at 0600E000 */
    WINDOW0_X = 114 << 8 | 238;                                       /* the picture shows only in this part */
    WINDOW0_Y = 2 << 8 | 158;
    WINDOW_INSIDE = 0x3F;
    WINDOW_OUTSIDE = 0x21;
    move_layer3(-PICTURE_X, hidden_lines - 2);
    hw_frame();
    DISPLAY_CONTROL = (display_before & DISPLAY_MODE_BITS) | DISPLAY_WINDOW_LAYER | DISPLAY_LAYER3 | DISPLAY_WINDOW0;
    sc_light(16, 0, 0);

    sc_wait(40);
    for (; hidden_lines > 0; hidden_lines--) {
        move_layer3(-PICTURE_X, hidden_lines - 3);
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
    sc_light(0, 16, 0);

    DISPLAY_CONTROL = (display_before & DISPLAY_MODE_BITS) | DISPLAY_WINDOW_LAYER;
    LAYER3_CONTROL = layer3_before;
    LAYER_X_BYTES[0] = position_before[0];
    LAYER_X_BYTES[1] = position_before[1];
    LAYER_Y_BYTES[0] = position_before[2];
    LAYER_Y_BYTES[1] = position_before[3];
    LAYER3_X = (LAYER_X_BASE - (position_before[0] << 8 | position_before[1])) & 0x1FF;
    LAYER3_Y = (LAYER_Y_BASE + (position_before[2] << 8 | position_before[3])) & 0x1FF;
    PALETTE[LETTER_BACKGROUND] = background_before;
    sc_clear(0, 0, 31, 21);
    put_back();
    sc_light(0, 0, 0);
}
