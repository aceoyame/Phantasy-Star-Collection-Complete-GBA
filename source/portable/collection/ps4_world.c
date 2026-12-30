/* ps4_world.c - Phantasy Star IV: the option MAP WARP.  RYUKA and the Telepipe let the player choose the town on a map of the planet.
 *
 * The map shows where the party has been: 30 x 20 parts, one bit for each, in 75 bytes for each planet that the game saves and never uses.
 * The GBA version keeps them at the same place.  The pictures and the places of the towns are in the ROM of the collection.
 *
 * The thing MAP of CUT CONTENT shows the same map, with the party on it.
 *
 * The original makes a list of the towns, and its window goes on with the chosen row.  When the window wants to look at the buttons for the
 * first time, the map takes its place; afterwards the program goes on as if the player had chosen that row, or had pressed B. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps4_game.h"
#include "ps4_page.h"

enum { PLANETS = 3, COLUMNS = 30, ROWS = 20, PART = 8, EXPLORED = 0xF180, EXPLORED_SIZE = COLUMNS * ROWS / 8 };

/* The data of the collection.  It stands at another address in each of the two ROMs: pictures (16 colours, 600 tiles), then the towns. */
enum { IN_MAINLINE = 0x09238000, IN_STAGE26 = 0x09260000, PICTURE_SIZE = 32 + 32 * COLUMNS * ROWS, TOWNS = 0xE200, TOWN_ROOM = 16, TOWN_SIZE = 8 };

/* From dots of the world to dots of the picture: from this corner on, times factor / 10000h, and there */
static const struct Planet { int left, top, factor, x, y, width, height; } planets[PLANETS] = {
    { 0, 0, 0xA00, 40, 0, 0x1000, 0x1000 }, { 0, 0, 0xF00, 0, 20, 0x1000, 0x800 }, { 0x100, 0x100, 0x1A1F, 40, 0, 0x800, 0x800 },
};

static u32 find_data(void)
{
    static const u8 first_town[] = { 0x00, 0x2E, 0x00, 0x8E, 0x00, 0x00 };           /* Piata */
    static const u32 places[] = { IN_MAINLINE, IN_STAGE26 };

    for (int i = 0; i < 2; i++) {
        unsigned k = 0;
        while (k < sizeof first_town && R8(places[i] + TOWNS + k) == first_town[k])
            k++;
        if (k == sizeof first_town)
            return places[i];
    }
    return 0;
}

static int on_picture_x(const struct Planet *planet, int x) { return planet->x + ((x - planet->left) * planet->factor >> 16); }
static int on_picture_y(const struct Planet *planet, int y) { return planet->y + ((y - planet->top) * planet->factor >> 16); }

/* ---- where the party has been ---- */

static void explore(int planet, int x, int y, int around)
{
    for (int row = y / PART - around; row <= y / PART + around; row++)
        for (int column = x / PART - around; column <= x / PART + around; column++)
            if (row >= 0 && row < ROWS && column >= 0 && column < COLUMNS) {
                int part = row * COLUMNS + column;
                P4RAM(EXPLORED + EXPLORED_SIZE * planet + part / 8) |= 1 << part % 8;
            }
}

static int is_explored(int planet, int x, int y)
{
    int part = y / PART * COLUMNS + x / PART;

    return P4RAM(EXPLORED + EXPLORED_SIZE * planet + part / 8) >> part % 8 & 1;
}

/* Once a frame */
void ps4_world_tick(void)
{
    enum { IN_THE_FIELD = 0x0C, RYKROS = 2 };
    int map = FIELD_MAP;

    if (GAME_MODE != IN_THE_FIELD || map >= PLANETS)
        return;
    const struct Planet *planet = &planets[map];
    explore(map, on_picture_x(planet, CHAZ_X & (planet->width - 1)), on_picture_y(planet, CHAZ_Y & (planet->height - 1)), map == RYKROS ? 2 : 1);
}

/* ---- the map ---- */

/* what the original has prepared for its list */
enum { WORLD = 0xF400, TOWN_COUNT = 0xE250, LIST_PAGE = 0xE256, LIST = 0xE260, NAMES_OF_LIST = 0xE270, LIST_ROW = 0xECA1 };
enum { BLACK = 0x61, NOT_SHOWN = -2, CANCELLED = -1 };
#define DOT(x, y) ((u8 *)PICTURE)[(y) * PAGE_WIDTH + (x)]

struct Town { int x, y; };

static int find_town(u32 data, int planet, int number, struct Town *town)
{
    u32 place = data + TOWNS + (planet * TOWN_ROOM + number) * TOWN_SIZE;        /* planet, x and y of the map in units of 16 dots, two bytes each */

    if (number >= TOWN_ROOM || R8(place) != planet)
        return 0;
    town->x = on_picture_x(&planets[planet], 16 * (R8(place + 1) | R8(place + 2) << 8) + 8);
    town->y = on_picture_y(&planets[planet], 16 * (R8(place + 3) | R8(place + 4) << 8) + 8);
    return 1;
}

static void draw_town(const struct Town *town, int is_chosen)
{
    static const char *const picture[7] = { " ooooo ", "ooxxxoo", "oxxxxxo", "oxxxxxo", "oxxxxxo", "ooxxxoo", " ooooo " };

    for (int y = 0; y < 7; y++)
        for (int x = 0; x < 7; x++) {
            int at_x = town->x + x - 3, at_y = town->y + y - 3;
            if (picture[y][x] != ' ' && at_x >= 0 && at_x < PAGE_WIDTH && at_y >= 0 && at_y < PAGE_HEIGHT)
                DOT(at_x, at_y) = picture[y][x] == 'o' ? BLACK : is_chosen ? TEXT_BRIGHT : TEXT_NORMAL;
        }
}

static void draw_name(int number)
{
    enum { NAMES = 0x2AB8A2, END = 0xFE, LONGEST = 12 };
    u32 place = NAMES;
    char name[LONGEST + 1];
    int length = 0;

    while (number)
        number -= P4ROM(place++) >= END;
    for (int code; (code = P4ROM(place++)) < END && length < LONGEST;)
        name[length++] = code >= 1 && code <= 26 ? 'A' + code - 1 : ' ';
    name[length] = 0;
    DRAW_TEXT(8, 148, name, TEXT_NORMAL);
}

/* The colours of a planet's map, and its parts where the party has been */
static void colours_of(u32 data, int planet)
{
    u32 picture = data + PICTURE_SIZE * planet;

    for (int i = 0; i < 16; i++)
        ps4_page_world_colour(i, i ? R16(picture + 2 * i) : 0);
}

static void draw_world(u32 data, int planet)
{
    u32 picture = data + PICTURE_SIZE * planet;

    PAGE_BEGIN();
    for (int y = 0; y < PAGE_HEIGHT; y++)
        for (int x = 0; x < PAGE_WIDTH; x++) {
            int pair = R8(picture + 32 + 32 * (y / PART * COLUMNS + x / PART) + 4 * (y % PART) + x % PART / 2);
            DOT(x, y) = is_explored(planet, x, y) ? WORLD_COLOURS + (x & 1 ? pair >> 4 : pair & 15) : BLACK;
        }
}

/* Returns the row of the list, CANCELLED, or NOT_SHOWN if this list cannot stand on the map. */
static int choose_on_map(void)
{
    u32 data = find_data();
    int planet = P4RAM(WORLD), count = G16(TOWN_COUNT), chosen = 0;
    struct Town towns[TOWN_ROOM];
    u8 held = 0;

    if (!data || planet >= PLANETS || count < 1 || count > TOWN_ROOM)
        return NOT_SHOWN;
    for (int i = 0; i < count; i++) {
        if (!find_town(data, planet, P4RAM(LIST + i), &towns[i]))
            return NOT_SHOWN;
        explore(planet, towns[i].x, towns[i].y, 1);       /* a town that is known is on the map, too */
    }

    colours_of(data, planet);
    held = ps4_page_held_keys();
    for (;;) {
        draw_world(data, planet);
        for (int i = 0; i < count; i++)
            draw_town(&towns[i], i == chosen);
        draw_name(P4RAM(NAMES_OF_LIST + chosen));
        PAGE_SHOW();

        u32 keys = NEXT_KEYS(&held);
        if (keys & (KEY_DOWN | KEY_PAGE_BACK))              /* the same way round as in the GBA version */
            chosen = chosen ? chosen - 1 : count - 1;
        else if (keys & (KEY_UP | KEY_PAGE_ON))
            chosen = chosen + 1 < count ? chosen + 1 : 0;
        else
            return keys & KEY_ACCEPT ? chosen : CANCELLED;
    }
}

/* ---- called by the hooks ---- */

static void instead_of_list(u32 row_is_chosen, u32 list_is_left)
{
    if (!option_value(4, OPT4_MAP_WARP))
        return;
    int row = choose_on_map();
    ps4_page_clear();
    if (row == NOT_SHOWN)
        return;
    G16(LIST_PAGE) = 0;
    P4RAM(LIST_ROW) = row == CANCELLED ? 0 : row;
    go_on_at(row == CANCELLED ? list_is_left : row_is_chosen);
}

/* A thing is used that is neither Telepipe nor Escapipe.  MAP: the planet on which the party walks, with a dot where it stands;
 * A, B and START close it.  Then the window USE / LOOK / DSCD closes, as after B. */
static void thing_is_used(void)
{
    enum { CHOSEN_THING = 0xE287, THE_MAP = 0x8C, CLOSE_WINDOW = 0x5B838, BLINK = 16 };
    int planet = FIELD_MAP;
    u32 data = find_data();

    if (P4RAM(CHOSEN_THING) != THE_MAP || planet >= PLANETS || !data)
        return;
    const struct Planet *of = &planets[planet];
    struct Town here = { on_picture_x(of, CHAZ_X & (of->width - 1)), on_picture_y(of, CHAZ_Y & (of->height - 1)) };
    u32 held = ps4_page_held_keys(), now = held;

    colours_of(data, planet);
    for (int frame = 0; !(now & ~held & (KEY_ACCEPT | KEY_CANCEL)); frame++) {
        held = now;
        draw_world(data, planet);
        if (!(frame & BLINK))
            draw_town(&here, 1);
        PAGE_SHOW();
        hw_frame();
        now = ps4_page_held_keys();
    }
    ps4_page_clear();
    go_on_at(CLOSE_WINDOW);
}

static void telepipe(void) { instead_of_list(0x5CA18, 0x5CAA2); }
static void ryuka(void) { instead_of_list(0x609B0, 0x60A62); }

const struct Hook ps4_world_hooks[] = {
    { PS4_TELEPIPE_LIST, telepipe, WAITS },
    { PS4_RYUKA_LIST, ryuka, WAITS },
    { PS4_THING_IS_USED, thing_is_used, WAITS },
    { 0, 0 },
};
