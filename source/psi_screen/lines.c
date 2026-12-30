/*
 * lines.c - Phantasy Star I: which lines of the Master System's picture the GBA shows.
 *
 * The Master System has 192 lines, the GBA 160.  The engine left out every sixth line of the screen.  While a map scrolls, that is
 * another line of the map in every frame, so everything seemed to tremble, and letters lost a line wherever it happened to fall: an 8
 * became a 0.  Now there are two ways:
 *
 *   On a map       nothing is left out.  The screen shows lines 16 to 175; the party stands in the middle, as before.
 *   Everywhere     the whole height.  Each row of tiles, 8 lines, loses its last one, so nothing moves against anything else, and
 *   else           letters are drawn so that this line is empty (font.txt).  That makes 168 lines.  The other eight are missing
 *                  in the first and in the last row, where the frames of windows have nothing but black.
 *
 * The engine gives the picture chip two scroll values for each line, from a table that it copies during the horizontal pauses.
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

enum { GBA_LINES = 160, SMS_LINES = 192, ROWS = 24, TILE = 8, KEPT = 7 };       /* KEPT: lines that a row of tiles keeps */

/* C202 in the memory of the Z80: the part of the program that runs.  Even numbers load something, while the picture of the part before
 * them still fades out; the odd number behind them is the part itself. */
#define PART_OF_GAME (*(const volatile u8 *)(0x02015ADC + 0x202))
enum { ON_A_MAP = 9 };
#define TILE_OF_PICTURE(row, column) (((const volatile u16 *)(0x02000004 + 0x3800))[32 * (row) + (column)] & 0x1FF)

enum Way { NOTHING_LEFT_OUT, WHOLE_HEIGHT, WHOLE_TITLE };
enum { ABOVE = 8 };                                                  /* sprites may begin above the picture */
struct Screen {                                                      /* entry.s reads it, too */
    u8 on_map;
    u8 unused[3];
    u8 line_of[ABOVE + SMS_LINES];                                   /* where a line of the Master System is on the GBA */
};
#define SCREEN ((struct Screen *)0x0203F618)                         /* free, between the two tables of the engine */

enum { MAP_FIRST = (SMS_LINES - GBA_LINES) / 2 };                    /* the first line of a map that is shown */

/* The lines of a row that are kept, bit 0 is the first one. */
enum { MOST = 0x7F, UPPER_FRAME = 0x0E, LOWER_FRAME = 0x70, ONE_LESS = 0x77 };
static const u8 rows_of_picture[ROWS] = {
    UPPER_FRAME, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST,
    MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, LOWER_FRAME
};
static const u8 rows_of_title[ROWS] = {                              /* has text in the last row, but none between the lists */
    UPPER_FRAME, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, ONE_LESS, ONE_LESS,
    ONE_LESS, ONE_LESS, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST, MOST
};

static int title_is_shown(void)
{
    enum { UPPER_TEXT = 0x153, LOWER_TEXT = 0x189 };                 /* "Original version" and "by SMS Power", tiles in a row */

    return TILE_OF_PICTURE(20, 2) == UPPER_TEXT && TILE_OF_PICTURE(20, 3) == UPPER_TEXT + 1
        && TILE_OF_PICTURE(23, 2) == LOWER_TEXT && TILE_OF_PICTURE(23, 3) == LOWER_TEXT + 1;
}

/* If a picture scrolls, what is in the middle stays there: 80 lines above it and 80 below.  Returns the first line. */
static u32 first_line_when_scrolling(u32 scroll)
{
    u32 middle = scroll + SMS_LINES / 2, before = middle / TILE * KEPT + middle % TILE - GBA_LINES / 2;

    return before / KEPT * TILE + before % KEPT - scroll;
}

/* Called in every frame.  scroll: the scroll register, 0 to 223, of which the engine has already done whole tiles; control: the control
 * registers of both layers; table: the one that is not shown now; x: the scroll value to the side. */
void set_lines(u32 scroll, u32 control, u32 *table, u32 x)
{
    enum { WAY = 1 + 2 * (GBA_LINES + 1) };                          /* behind the lines */
    u32 part = PART_OF_GAME, line = 0;

    if (part & 1)
        SCREEN->on_map = part == ON_A_MAP;
    u32 way = SCREEN->on_map ? NOTHING_LEFT_OUT : title_is_shown() ? WHOLE_TITLE : WHOLE_HEIGHT;
    u32 value = x | scroll % TILE << 16;
    if (way == NOTHING_LEFT_OUT)
        value += MAP_FIRST << 16;
    way |= value << 8;
    if (table[0] == control && table[WAY] == way)
        return;
    table[0] = control;
    table[WAY] = way;

    u32 *to = table + 1, *end = table + WAY;
    if (SCREEN->on_map) {
        while (to < end) {
            *to++ = value;                                           /* both layers have the same place */
            *to++ = value;
        }
        return;
    }
    const u8 *rows = (way & 0xFF) == WHOLE_TITLE ? rows_of_title : rows_of_picture;
    scroll %= TILE;
    u32 first = scroll ? first_line_when_scrolling(scroll) : 1;
    for (u32 above = 0; above < ABOVE + first; above++)
        SCREEN->line_of[above] = above - ABOVE - first;
    for (line = first, value += first << 16; line < SMS_LINES; line++) {
        SCREEN->line_of[ABOVE + line] = (to - table) / 2;
        int kept = scroll ? (scroll + line) % TILE != TILE - 1 : rows[line / TILE] >> line % TILE & 1;
        if (!kept) {
            value += 1 << 16;
        } else if (to < end) {
            *to++ = value;
            *to++ = value;
        }
    }
}
