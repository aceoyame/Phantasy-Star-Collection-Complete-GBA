/* ps4_ui.c - lists and messages in the style of Phantasy Star IV's own tool windows.
 *
 * The game builds these pages in a picture of 240 x 160 bytes in work RAM and copies it to the screen when it is finished.
 * Letters and the cursor are drawn by the game's own routines.  The windows are drawn here, from the game's own frame tiles:
 * the game's routine sets every dot by itself and needs several frames for a window as wide as the screen.
 * There is no room for static variables while PSIV runs: everything lives on the stack. */
#include "ps4_page.h"
#include "ps4_ui.h"
#include "ui.h"                                /* fmt_dec(), fmt_str() */

/* ---- layout, in dots ---- */
enum {
    LIST_LEFT = 16,
    LIST_TOP = 2,
    LIST_RIGHT = 224,
    TITLE_Y = LIST_TOP + 8,
    FIRST_ROW_Y = TITLE_Y + 17,
    ROW_STEP = 14,
    ROWS_VISIBLE = 6,
    CURSOR_X = 26,
    ROW_X = 40,
    HELP_LEFT = 8,
    HELP_TOP = 116,
    HELP_RIGHT = 232,
    HELP_BOTTOM = 159,
    HELP_X = 20,
    HELP_LINE1_Y = 125,
    HELP_LINE2_Y = 141
};

/* ---- windows ---- */

enum { WORDS_PER_LINE = PAGE_WIDTH / 4 };

enum { TILE_CORNER = 1, TILE_EDGE = 2, TILE_SIDE = 3 };

/* Four dots of one line of a tile, the first dot in the lowest byte.  mirrored = for the right side of the window. */
static u32 four_dots(int tile, int line, int half, int mirrored)
{
    const u8 *dots = FRAME_TILES + 32 * tile + 4 * line;
    u32 word = 0;

    for (int i = 0; i < 4; i++) {
        int dot = 4 * half + i;
        if (mirrored)
            dot = 7 - dot;
        u32 value = dot & 1 ? dots[dot >> 1] & 15 : dots[dot >> 1] >> 4;
        word |= value << (8 * i);
    }
    return word | WINDOW_COLOURS;
}

/* One line of a window: the left side, eight dots that repeat, the right side. */
struct WindowLine {
    u32 left[2], inner[2], right[2];
};

static void make_line(struct WindowLine *out, int side_tile, int line)
{
    for (int half = 0; half < 2; half++) {
        out->left[half] = four_dots(side_tile, line, half, 0);
        out->right[half] = four_dots(side_tile, line, half, 1);
        out->inner[half] = side_tile == TILE_CORNER ? four_dots(TILE_EDGE, line, half, 0) : WINDOW_INSIDE;
    }
}

static void draw_line(const struct WindowLine *line, volatile u32 *out, int inner_tiles)
{
    u32 inner0 = line->inner[0], inner1 = line->inner[1];

    *out++ = line->left[0];
    *out++ = line->left[1];
    for (; inner_tiles; inner_tiles--) {
        out[0] = inner0;
        out[1] = inner1;
        out += 2;
    }
    *out++ = line->right[0];
    *out = line->right[1];
}

void ps4_window(int left, int top, int right, int bottom)
{
    volatile u32 *upper = PICTURE + WORDS_PER_LINE * top + left / 4;
    volatile u32 *lower = PICTURE + WORDS_PER_LINE * (bottom - 1) + left / 4;
    int inner_tiles = (right - left) / 8 - 2;
    struct WindowLine line;

    for (int i = 0; i < 8; i++) { /* the lower edge is the upper one upside down */
        make_line(&line, TILE_CORNER, i);
        draw_line(&line, upper + WORDS_PER_LINE * i, inner_tiles);
        draw_line(&line, lower - WORDS_PER_LINE * i, inner_tiles);
    }
    for (int i = 0; i < 8; i++) { /* the sides repeat every eight lines */
        make_line(&line, TILE_SIDE, i);
        for (int y = 8 + i; y < bottom - top - 8; y += 8)
            draw_line(&line, upper + WORDS_PER_LINE * y, inner_tiles);
    }
}

/* ---- small helpers ---- */

static int text_length(const char *text)
{
    int length = 0;
    while (text[length])
        length++;
    return length;
}

void ps4_wait_for_release(void)
{
    do
        WAIT_FRAME();
    while (HELD_KEYS() >= KEY_FIRST_BUTTON);
}

void ps4_draw_help(const char *line1, const char *line2)
{
    ps4_window(HELP_LEFT, HELP_TOP, HELP_RIGHT, HELP_BOTTOM);
    if (line1)
        DRAW_TEXT(HELP_X, line2 ? HELP_LINE1_Y : (HELP_LINE1_Y + HELP_LINE2_Y) / 2, line1, TEXT_NORMAL);
    if (line2)
        DRAW_TEXT(HELP_X, HELP_LINE2_Y, line2, TEXT_NORMAL);
}

/* "3 OF 13" at the right end of the title, so that one sees that the list goes on */
static void draw_position(int row, int count)
{
    char text[12], *out = fmt_dec(text, row + 1, 1);

    out = fmt_str(out, " OF ");
    fmt_dec(out, count, 1);
    DRAW_TEXT(LIST_RIGHT - 12 - 8 * text_length(text), TITLE_Y, text, TEXT_NORMAL);
}

static void draw_list(const char *title, const struct Ps4Row *rows, int count, int first, int selected)
{
    int visible = count < ROWS_VISIBLE ? count : ROWS_VISIBLE;

    ps4_window(LIST_LEFT, LIST_TOP, LIST_RIGHT, FIRST_ROW_Y + ROW_STEP * visible + 4);
    DRAW_TEXT(LIST_LEFT + 12, TITLE_Y, title, TEXT_BRIGHT);
    if (count > ROWS_VISIBLE)
        draw_position(selected, count);
    for (int i = 0; i < visible; i++) {
        int y = FIRST_ROW_Y + ROW_STEP * i;
        if (first + i == selected)
            DRAW_CURSOR(CURSOR_X, y);
        DRAW_TEXT(ROW_X, y, rows[first + i].name, TEXT_NORMAL);
    }
    ps4_draw_help(rows[selected].help1, rows[selected].help2);
    PAGE_SHOW();
}

int ps4_list(const char *title, const struct Ps4Row *rows, int count, int selected)
{
    if (!rows || count <= 0)
        return -1;
    if (selected < 0 || selected >= count)
        selected = 0;
    int first = 0;
    u8 held = 0;

    ps4_wait_for_release();
    PAGE_BEGIN();
    for (;;) {
        if (selected < first)
            first = selected;
        if (selected >= first + ROWS_VISIBLE)
            first = selected - ROWS_VISIBLE + 1;
        draw_list(title, rows, count, first, selected);

        u32 keys;
        do
            keys = NEXT_KEYS(&held);
        while (!keys);

        if (keys & KEY_UP)
            selected = selected ? selected - 1 : count - 1;
        else if (keys & KEY_DOWN)
            selected = selected + 1 < count ? selected + 1 : 0;
        else if (keys & KEY_PAGE_BACK)
            selected = selected > ROWS_VISIBLE ? selected - ROWS_VISIBLE : 0;
        else if (keys & KEY_PAGE_ON)
            selected = selected + ROWS_VISIBLE < count ? selected + ROWS_VISIBLE : count - 1;
        else {
            ps4_wait_for_release();
            return keys & KEY_ACCEPT ? selected : -1;
        }
    }
}

void ps4_say(const char *line1, const char *line2)
{
    u8 held = 0;

    ps4_wait_for_release();
    PAGE_BEGIN();
    ps4_draw_help(line1, line2);
    PAGE_SHOW();
    while (NEXT_KEYS(&held) < KEY_FIRST_BUTTON)
        ;
    ps4_wait_for_release();
}
