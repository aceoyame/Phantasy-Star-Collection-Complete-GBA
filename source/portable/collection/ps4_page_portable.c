/* ps4_page_portable.c - ingame/ps4_page.h for the portable version: the pages of IV's menus.
 *
 * Letters, frames and colours are those of the GBA version.  A page lies over the picture of the game as long as a menu is open. */
#include <string.h>
#include "menu_layer.h"
#include "ps4_page.h"

u32 ps4_page_picture[PAGE_WIDTH * PAGE_HEIGHT / 4];       /* one byte per dot, 0 = the game is seen */
static u8 shown[PAGE_WIDTH * PAGE_HEIGHT];
#define DOTS ((u8 *)ps4_page_picture)

void ps4_page_begin(void)
{
    memset(ps4_page_picture, 0, sizeof ps4_page_picture);
}

void ps4_page_show(void)
{
    memcpy(shown, ps4_page_picture, sizeof shown);
}

void ps4_page_clear(void)
{
    ps4_page_begin();
    ps4_page_show();
}

static void put_dot(int x, int y, int colour)
{
    if (x >= 0 && x < PAGE_WIDTH && y >= 0 && y < PAGE_HEIGHT)
        DOTS[y * PAGE_WIDTH + x] = colour;
}

/* Two pictures of eight by eight dots: 4 bits each, the left one in the high half. */
static int dot_of_tile(const u8 *tile, int x, int y)
{
    int pair = tile[4 * y + x / 2];

    return x & 1 ? pair & 15 : pair >> 4;
}

/* The place of a letter in the set of pictures, or -1 */
static int picture_of(char letter)
{
    static const char others[] = "-!?:";                  /* from 48 on */
    static const char small_ones[] = ".',";               /* from 82 on */
    const char *place;

    if (letter >= 'A' && letter <= 'Z')
        return letter - 'A';
    if (letter >= '0' && letter <= '9')
        return letter - '0' + 36;
    if (letter >= 'a' && letter <= 'z')
        return letter - 'a' + 56;
    if (letter && (place = strchr(others, letter)))
        return 48 + (int)(place - others);
    if (letter && (place = strchr(small_ones, letter)))
        return 82 + (int)(place - small_ones);
    return -1;
}

void ps4_page_text(int x, int y, const char *text, int colour)
{
    enum { PICTURES = 0x08889129, LETTER = 15 };

    for (; *text; text++, x += 8) {
        int picture = picture_of(*text);
        for (int i = 0; picture >= 0 && i < 64; i++)
            if (dot_of_tile(MEM(PICTURES + 32 * picture), i % 8, i / 8) == LETTER)
                put_dot(x + i % 8, y + i / 8, colour);
    }
}

void ps4_page_cursor(int x, int y)
{
    enum { CURSOR = 0x08D49368 };

    for (int i = 0; i < 64; i++) {
        int dot = dot_of_tile(MEM(CURSOR), i % 8, i / 8);
        if (dot)
            put_dot(x + i % 8, y + i / 8, dot == 14 ? TEXT_DIM : dot == 2 ? 0x51 : TEXT_BRIGHT);
    }
}

/* ---- buttons ---- */

u32 ps4_page_held_keys(void)
{
    static const struct {
        u32 gba, key;
    } keys[] = { { K_UP, KEY_UP }, { K_DOWN, KEY_DOWN }, { K_LEFT | K_L, KEY_PAGE_BACK }, { K_RIGHT | K_R, KEY_PAGE_ON }, { K_A, 0x20 },
                 { K_B, 0x10 }, { K_START, 0x80 } };
    u32 held = 0;

    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (hw_keys() & keys[i].gba)
            held |= keys[i].key;
    return held;
}

/* Waits for the next picture.  Returns the buttons that were pressed since the last call; a direction that is held comes again and again. */
u32 ps4_page_next_keys(u8 *held)
{
    enum { FIRST_WAIT = 24, NEXT_WAIT = 4, DIRECTIONS = 15 };
    enum { SOUND = 0x500A, SOUND_OF_CURSOR = 0xF2, SOUND_OF_CHOICE = 0xF3 };              /* in the memory of the game */
    static int wait;
    u32 keys;

    do {
        hw_frame();
        u32 now = ps4_page_held_keys();
        keys = now & ~*held;
        if (keys || !(now & DIRECTIONS)) {
            wait = FIRST_WAIT;
        } else if (--wait == 0) {
            wait = NEXT_WAIT;
            keys = now & DIRECTIONS;
        }
        *held = now;
    } while (!keys);

    if (keys & DIRECTIONS)
        P4RAM(SOUND) = SOUND_OF_CURSOR;
    else if (keys & KEY_ACCEPT)
        P4RAM(SOUND) = SOUND_OF_CHOICE;
    return keys;
}

/* ---- on the screen ---- */

static u16 world_colours[16];

void ps4_page_world_colour(int number, int gba_colour)
{
    world_colours[number] = gba_colour;
}

static uint32_t rgb(int dot)
{
    static const u8 text[4][3] = { { 31, 31, 31 }, { 0, 4, 13 }, { 13, 13, 13 }, { 31, 0, 0 } };                     /* from 50h on */
    static const u8 window[16][3] = {                                                                              /* from 60h on */
        { 0, 0, 0 }, { 0, 0, 0 }, { 22, 22, 22 }, { 13, 13, 13 }, { 31, 22, 13 }, { 22, 13, 4 }, { 13, 4, 0 }, { 4, 27, 4 },
        { 4, 18, 4 }, { 4, 13, 22 }, { 9, 27, 27 }, { 31, 27, 4 }, { 31, 4, 13 }, { 27, 0, 0 }, { 0, 4, 13 }, { 31, 31, 31 },
    };
    const u8 *parts = dot < 0x60 ? text[dot & 3] : window[dot & 15];
    uint32_t colour = 0;

    if (dot >= WORLD_COLOURS) {
        int value = world_colours[dot - WORLD_COLOURS];
        for (int i = 0; i < 3; i++) {
            int part = value >> (5 * i) & 31;
            colour |= (uint32_t)(part << 3 | part >> 2) << (8 * i);
        }
        return colour;
    }
    for (int i = 0; i < 3; i++)
        colour |= (uint32_t)(parts[i] << 3 | parts[i] >> 2) << (8 * i);
    return colour;
}

void ps4_page_draw(uint32_t *picture)
{
    for (int y = 0; y < PAGE_HEIGHT; y++)
        for (int x = 0; x < PAGE_WIDTH; x++)
            if (shown[y * PAGE_WIDTH + x])
                picture[(MENU_TOP + y) * MD_MOST_COLUMNS + MENU_LEFT + x] = rgb(shown[y * PAGE_WIDTH + x]);
}
