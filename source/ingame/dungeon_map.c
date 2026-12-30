/* dungeon_map.c - see dungeon_map.h.
 *
 * The places that were visited are kept in save memory, 0000 to 07FF, which no game uses (docs/SAVE_FORMATS.md):
 *     16 bytes: 'D' 'M' 'P' version, the record that is replaced next, one bit for each game whose map is off,
 *               1 if the DS program fills its upper screen (nds/collection/arm9/LowerScreen9.cpp)
 *     56 records of 36 bytes: two bytes for game and map, column and row of a square of 16 x 16 steps, one bit for each step in it
 * When all records are in use, the oldest one of another map makes room.  A region that belongs to somebody else is never written. */
#include "dungeon_map.h"
#include "ui.h"
#include "ui_layer.h"
#include "ps1.h"
#include "ps3.h"
#include "ps4.h"
#include "ps4_page.h"
#include "ps4_ui.h"

enum { VERSION = 2, NEXT = 4, OFF_BITS = 5, HEADER = 16, RECORD = 36, RECORDS = 56, REGION = 2048 };
enum { ID_HIGH, ID_LOW, SQUARE_X, SQUARE_Y, STEPS };      /* places in a record; ID_HIGH is written last, 0 = the record is free */
enum { MOST_STEPS = 4096 };

static int is_ours(void)
{
    return SAVE8(0) == 'D' && SAVE8(1) == 'M' && SAVE8(2) == 'P';
}

static int is_blank(void)
{
    u8 blank = SAVE8(0);

    if (blank != 0 && blank != 0xFF)
        return 0;
    for (int i = 1; i < REGION; i++)
        if (SAVE8(i) != blank)
            return 0;
    return 1;
}

/* May the region be used?  make: it is prepared if it is blank or of an older version. */
static int is_open(int make)
{
    if (is_ours() && SAVE8(3) == VERSION)
        return 1;
    if (!make || !(is_ours() || is_blank()))
        return 0;
    u8 off = is_ours() ? SAVE8(OFF_BITS) : 0;
    SAVE8(0) = 0;
    for (int i = 1; i < REGION; i++)
        SAVE8(i) = 0;
    SAVE8(OFF_BITS) = off;
    SAVE8(1) = 'M';
    SAVE8(2) = 'P';
    SAVE8(3) = VERSION;
    SAVE8(0) = 'D';
    return 1;
}

int dungeon_map_enabled(int game)
{
    return !is_ours() || !(SAVE8(OFF_BITS) & (1u << (game - 1)));
}

void dungeon_map_toggle(int game)
{
    if (is_open(1))
        SAVE8(OFF_BITS) ^= 1u << (game - 1);
}

struct MapPos dungeon_map_position(int game)
{
    struct MapPos p = { game, 0, 0, 0 };

    switch (game) {
    case 1:
        p.map = Z8(0xC30D);
        p.x = Z8(0xC30C) & 15;
        p.y = Z8(0xC30C) >> 4;
        break;
    case 2:
        p.map = G16(0xC640);
        p.x = G16(0xE40A) >> 4;
        p.y = G16(0xE40E) >> 4;
        break;
    case 3:                                               /* another hero comes to the same places for the first time */
        p.map = (MAP3 & 0x3FF) | (GENERATION & 7) << 10;
        p.x = G16(PERSON3(0) + Q_X) >> 4;
        p.y = G16(PERSON3(0) + Q_Y) >> 4;
        break;
    case 4:
        p.map = p4_ram16(0xEC28);
        p.x = p4_ram16(0xC030) >> 4;
        p.y = p4_ram16(0xC034) >> 4;
        break;
    }
    return p;
}

/* PSIV: first and last map of its dungeons, as in the regions of gen_ps4_places.py */
static const u16 ps4_dungeons[][2] = {
    { 0x015, 0x017 }, { 0x02B, 0x02D },                   /* under the Academy; Birth Valley */
    { 0x047, 0x04A },                                     /* under Tonoe */
    { 0x081, 0x0DB },                                     /* Passageway, Zio Fort to Nurvus */
    { 0x0EC, 0x0ED }, { 0x0F1, 0x108 },                   /* Monsen Cave, Rappy Cave; Rykros, The Edge */
    { 0x158, 0x19F }, { 0x1A0, 0x1A0 }                    /* Myst Vale to Garuberk Tower, with Zelan, Kuran and the Air Castle */
};

int dungeon_map_is_dungeon(int game)
{
    int map;

    switch (game) {
    case 1:
        return Z8(0xC202) == 11;
    case 2:                                               /* all but the open land, the towns and the sea */
        map = G16(0xC640);
        return map != 0 && !(map >= 0x03 && map <= 0x0C) && map != 0x12;
    case 3: {                                             /* where enemies are, but not under the sky; two places have none */
        enum { LAST_WORLD = 20, LANDEN_PRISON = 120, LAYAS_PALACE = 186, DAHLIA_SURFACE = 500, HAS_BATTLES = 2 };
        map = MAP3;
        return map == LANDEN_PRISON || map == LAYAS_PALACE ||
               (map > LAST_WORLD && map != DAHLIA_SURFACE && (G8(0xD004) & HAS_BATTLES));
    }
    case 4:
        map = p4_ram16(0xEC28);
        for (unsigned i = 0; i < sizeof ps4_dungeons / sizeof *ps4_dungeons; i++)
            if (map >= ps4_dungeons[i][0] && map <= ps4_dungeons[i][1])
                return 1;
        return 0;
    }
    return 0;
}

/* ---- the records ---- */

static int id_of(struct MapPos p)
{
    return 0x8000 | (p.game - 1) << 13 | (p.map & 0x1FFF);
}

/* the record of this square, or -1; make: it gets one */
static int record_of(int id, int x, int y, int make)
{
    int empty = -1, column = x >> 4, row = y >> 4;

    for (int i = 0; i < RECORDS; i++) {
        int at = HEADER + i * RECORD;
        if (SAVE8(at + ID_LOW) == (id & 255) && SAVE8(at + SQUARE_X) == column && SAVE8(at + SQUARE_Y) == row &&
            SAVE8(at + ID_HIGH) == id >> 8)
            return at;
        if (empty < 0 && !SAVE8(at + ID_HIGH))
            empty = i;
    }
    if (!make)
        return -1;
    if (empty < 0) {                                      /* the oldest one, but if possible not of the map on which the party is */
        empty = SAVE8(NEXT) % RECORDS;
        for (int i = 0; i < RECORDS; i++) {
            int other = (SAVE8(NEXT) + i) % RECORDS, at = HEADER + other * RECORD;
            if (SAVE8(at + ID_HIGH) != id >> 8 || SAVE8(at + ID_LOW) != (id & 255)) {
                empty = other;
                break;
            }
        }
        SAVE8(NEXT) = (empty + 1) % RECORDS;
    }
    int at = HEADER + empty * RECORD;
    SAVE8(at + ID_HIGH) = 0;
    for (int i = ID_LOW; i < RECORD; i++)
        SAVE8(at + i) = 0;
    SAVE8(at + ID_LOW) = id;
    SAVE8(at + SQUARE_X) = column;
    SAVE8(at + SQUARE_Y) = row;
    SAVE8(at + ID_HIGH) = id >> 8;
    return at;
}

void dungeon_map_visit(struct MapPos p)
{
    if ((unsigned)p.x >= MOST_STEPS || (unsigned)p.y >= MOST_STEPS || !dungeon_map_enabled(p.game) || !is_open(1))
        return;
    int at = record_of(id_of(p), p.x, p.y, 1) + STEPS + (p.y & 15) * 2 + ((p.x & 15) >> 3);
    u8 steps = SAVE8(at), bit = 1u << (p.x & 7);
    if (!(steps & bit))
        SAVE8(at) = steps | bit;
}

/* Asks for many steps beside each other: the record of the last one is remembered. */
struct Finder { int id, square, at; };

static int was_visited(struct Finder *finder, int x, int y)
{
    if ((unsigned)x >= MOST_STEPS || (unsigned)y >= MOST_STEPS)
        return 0;
    int square = (y >> 4) << 8 | x >> 4;
    if (square != finder->square) {
        finder->square = square;
        finder->at = is_open(0) ? record_of(finder->id, x, y, 0) : -1;
    }
    return finder->at >= 0 && SAVE8(finder->at + STEPS + (y & 15) * 2 + ((x & 15) >> 3)) >> (x & 7) & 1;
}

void dungeon_map_line(struct MapPos p, int x, int y, int width, char *out)
{
    struct Finder finder = { id_of(p), -1, -1 };

    for (int i = 0; i < width; i++)
        out[i] = x + i == p.x && y == p.y ? 'X' : was_visited(&finder, x + i, y) ? 'o' : ' ';
    out[width] = 0;
}

/* ---- the picture in II, III and IV: each step is a square of four dots, the party blinks ---- */

enum { STEPS_ACROSS = 52, STEPS_DOWN = 28, BLINK = 16, REPEAT_AFTER = 16, REPEAT_EVERY = 3 };

struct View {
    struct MapPos here;
    int x, y;                                             /* the step in the upper left corner */
    u32 held;
    int held_frames, frames;
    int shift;                                            /* steps for each press; more in IV, whose page takes longer to draw */
};

static void center(struct View *view)
{
    view->x = (view->here.x - STEPS_ACROSS / 2) & ~1;
    view->y = (view->here.y - STEPS_DOWN / 2) & ~1;
}

static void begin_view(struct View *view, int game)
{
    view->here = dungeon_map_position(game);
    view->held = hw_keys();
    view->held_frames = view->frames = 0;
    view->shift = game == 4 ? 4 : 2;
    center(view);
}

enum { WHITE4 = 0x6F6F6F6F, YELLOW4 = 0x6B6B6B6B };       /* four dots in the colours of IV's windows */

enum Wish { NOTHING, DRAW_AGAIN, CLOSE };

/* One frame has passed: what do the buttons want? */
static int read_view_keys(struct View *view)
{
    u32 keys = hw_keys(), pressed = keys & ~view->held;

    view->frames++;
    view->held_frames = keys == view->held ? view->held_frames + 1 : 0;
    view->held = keys;
    if (view->held_frames >= REPEAT_AFTER && view->held_frames % REPEAT_EVERY == 0)
        pressed |= keys & (K_LEFT | K_RIGHT | K_UP | K_DOWN);
    if (pressed & (K_B | K_L | K_START))
        return CLOSE;
    int x = view->x, y = view->y;
    if (pressed & K_A)
        center(view);
    if (pressed & K_LEFT && x > -STEPS_ACROSS / 2)
        view->x -= view->shift;
    if (pressed & K_RIGHT && x < MOST_STEPS - STEPS_ACROSS / 2)
        view->x += view->shift;
    if (pressed & K_UP && y > -STEPS_DOWN / 2)
        view->y -= view->shift;
    if (pressed & K_DOWN && y < MOST_STEPS - STEPS_DOWN / 2)
        view->y += view->shift;
    return x != view->x || y != view->y ? DRAW_AGAIN : NOTHING;
}

/* Is this step bright now? */
static int is_bright(const struct View *view, struct Finder *finder, int x, int y)
{
    if (x == view->here.x && y == view->here.y)
        return !(view->frames & BLINK);
    return was_visited(finder, x, y);
}

/* a cell of the window layer with four steps in it */
static void draw_cell(const struct View *view, struct Finder *finder, int column, int row)
{
    enum { FIRST_COLUMN = 2, FIRST_ROW = 3 };
    int x = view->x + 2 * column, y = view->y + 2 * row, quarters = 0;

    for (int i = 0; i < 4; i++)
        quarters |= is_bright(view, finder, x + (i & 1), y + (i >> 1)) << i;
    *ui_cell(FIRST_COLUMN + column, FIRST_ROW + row) = ui_map_cell(quarters);
}

void dungeon_map_show23(int game)
{
    struct View view;
    int wish = DRAW_AGAIN;

    begin_view(&view, game);
    ui_window(1, 1, 28, 18);
    ui_text(3, 2, "DUNGEON MAP");
    ui_text(3, 17, "A CENTER   B/L CLOSE");
    ui_map_cells(1);
    while (wish != CLOSE) {
        struct Finder finder = { id_of(view.here), -1, -1 };
        int column = (view.here.x - view.x) >> 1, row = (view.here.y - view.y) >> 1;

        if (wish == DRAW_AGAIN)
            for (int y = 0; y < STEPS_DOWN / 2; y++)
                for (int x = 0; x < STEPS_ACROSS / 2; x++)
                    draw_cell(&view, &finder, x, y);
        else if (view.frames % BLINK == 0 && column >= 0 && column < STEPS_ACROSS / 2 && row >= 0 && row < STEPS_DOWN / 2)
            draw_cell(&view, &finder, column, row);
        hw_frame();
        wish = read_view_keys(&view);
    }
    ui_restore(0, 0, 30, 20);
    ui_map_cells(0);
    while (hw_keys() & (K_B | K_L | K_START))
        hw_frame();
}

/* It stands beside the other menus, there is no room for it in .map (link.ld). */
#define MAP_PAGE __attribute__((section(".text.map_page")))

MAP_PAGE static void draw_step4(int x, int y, u32 colour)
{
    enum { LEFT = 16, TOP = 22, WORDS_PER_LINE = PAGE_WIDTH / 4 };

    for (int line = 0; line < 4; line++)
        PICTURE[(TOP + 4 * y + line) * WORDS_PER_LINE + LEFT / 4 + x] = colour;
}

MAP_PAGE static void draw_page4(const struct View *view)
{
    struct Finder finder = { id_of(view->here), -1, -1 };

    PAGE_BEGIN();
    ps4_window(8, 0, 232, 160);
    DRAW_TEXT(24, 9, "DUNGEON MAP", TEXT_BRIGHT);
    DRAW_TEXT(24, 144, "A CENTER   B CLOSE", TEXT_NORMAL); /* there is no / in these letters */
    for (int y = 0; y < STEPS_DOWN; y++)
        for (int x = 0; x < STEPS_ACROSS; x++)
            if (was_visited(&finder, view->x + x, view->y + y))
                draw_step4(x, y, WHITE4);
}

void MAP_PAGE dungeon_map_show4(void)
{
    struct View view;
    int wish = DRAW_AGAIN;

    begin_view(&view, 4);
    while (wish != CLOSE) {
        if (wish == DRAW_AGAIN)
            draw_page4(&view);
        if (wish == DRAW_AGAIN || view.frames % BLINK == 0) {
            int x = view.here.x - view.x, y = view.here.y - view.y;

            if (x >= 0 && x < STEPS_ACROSS && y >= 0 && y < STEPS_DOWN)
                draw_step4(x, y, view.frames & BLINK ? WINDOW_INSIDE : YELLOW4);
            PAGE_SHOW();
        }
        WAIT_FRAME();
        wish = read_view_keys(&view);
    }
    while (hw_keys() & (K_B | K_L | K_START))
        WAIT_FRAME();
}
