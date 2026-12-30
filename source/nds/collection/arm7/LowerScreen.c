/* LowerScreen.c - see LowerScreen.h.  The second processor does this while the first one plays the game.
 *
 * Nothing of the game is changed.  Main memory is slow and both processors need it: only what is different from before is drawn. */
#include <string.h>
#include "../../../common/LowerScreenShared.h"
#include "dungeon_map.h"
#include "party.h"
#include "LowerScreen.h"

#define RGB(red, green, blue) ((u16)(0x8000 | (red) >> 3 | (green) >> 3 << 5 | (blue) >> 3 << 10))

enum {
    NIGHT = RGB(8, 10, 32), PANEL = RGB(16, 22, 64), EDGE = RGB(72, 96, 176), TEXT = RGB(232, 236, 248), DIM = RGB(136, 148, 188),
    VISITED = RGB(120, 160, 232), HERE = RGB(255, 216, 64), HEALTH = RGB(64, 200, 112), WARNING = RGB(240, 176, 48),
    DANGER = RGB(232, 72, 64), TECHNIQUE = RGB(80, 144, 240), EMPTY = RGB(36, 42, 84), BUTTON = RGB(40, 56, 128)
};
enum { WIDTH = LOWER_SCREEN_WIDTH, HEIGHT = LOWER_SCREEN_HEIGHT };

/* ---- dots ---- */

static void has_changed(int y, int height)
{
    for (int row = y >> 3; row <= (y + height - 1) >> 3; row++)
        gLowerScreen.changed[row] = 1;
}

static void box(int x, int y, int width, int height, u16 colour)
{
    if (width <= 0)
        return;
    for (int row = y; row < y + height; row++) {
        u16 *dot = &gLowerScreen.pixels[row * WIDTH + x], *end = dot + width;
        if ((u32)dot & 2)
            *dot++ = colour;
        for (; dot + 1 < end; dot += 2)
            *(u32 *)dot = colour << 16 | colour;
        if (dot < end)
            *dot = colour;
    }
    has_changed(y, height);
}

static void frame(int x, int y, int width, int height, u16 inside)
{
    box(x, y, width, height, EDGE);
    box(x + 1, y + 1, width - 2, height - 2, inside);
}

/* ---- letters: five dots wide, seven high ---- */

enum { LETTER = 6, LETTER_HEIGHT = 7 };

static const struct { char letter; u8 rows[LETTER_HEIGHT]; } font[] = {
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } }, { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } }, { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } }, { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } }, { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } }, { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
    { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } }, { 'N', { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } }, { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } }, { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } }, { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } }, { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } }, { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04 } }, { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } }, { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F } }, { '3', { 0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } }, { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } }, { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } }, { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { '/', { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 } }, { ':', { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04 } }, { '-', { 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00 } },
    { '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } }, { ',', { 0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08 } }, { '\'', { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } },
};

static void write(int x, int y, const char *text, u16 colour)
{
    has_changed(y, LETTER_HEIGHT);
    for (; *text; text++, x += LETTER) {
        const int letter = *text >= 'a' && *text <= 'z' ? *text - 'a' + 'A' : *text;
        for (unsigned i = 0; i < sizeof font / sizeof *font; i++) {
            if (font[i].letter != letter)
                continue;
            for (int row = 0; row < LETTER_HEIGHT; row++)
                for (int column = 0; column < 5; column++)
                    if (font[i].rows[row] >> (4 - column) & 1)
                        gLowerScreen.pixels[(y + row) * WIDTH + x + column] = colour;
            break;
        }
    }
}

static void write_in_middle(int x, int y, int width, const char *text, u16 colour)
{
    write(x + (width - LETTER * (int)strlen(text) + 1) / 2, y, text, colour);
}

/* right-aligned in "digits" places */
static char *number(char *out, int value, int digits)
{
    out[digits] = 0;
    for (int i = digits - 1; i >= 0; i--, value /= 10)
        out[i] = value || i == digits - 1 ? '0' + value % 10 : ' ';
    return out;
}

/* ---- what is known, and what is on the screen ---- */

enum Page { NOTHING, HELP, PEOPLE, MAP };

struct View {
    enum Page page;
    int game;                                   /* 1 to 4; 0: another one, or nobody is playing yet */
    int has_map, is_large;                      /* the buttons */
    struct Party party;
    struct MapPos here;
};
static struct View now, shown;
static int wants_party, wants_large, has_light = 1;         /* touched */

u8 ls_save[2048];

/* Each of the main games has an interrupt handler of its own. */
static int main_game(void)
{
    switch (gLowerScreen.interruptHandler) {
    case 0x08004C00:
        return 1;
    case 0x02017F60:
        return 2;
    case 0x0201A5B0:
        return 3;
    case 0x03005B78:
        return 4;
    }
    return 0;
}

static void look(void)
{
    memset(&now, 0, sizeof now);
    now.is_large = wants_large;
    now.page = HELP;
    now.game = main_game();
    if (!now.game)
        return;
    party_look(now.game, &now.party);
    if (!now.party.people) {
        now.game = 0;
        return;
    }
    now.page = PEOPLE;
    now.has_map = dungeon_map_enabled(now.game) && dungeon_map_is_dungeon(now.game);
    if (now.has_map && !wants_party) {
        now.page = MAP;
        now.here = dungeon_map_position(now.game);
    }
}

/* ---- the party ---- */

static void bar(int x, int y, int width, int value, int most, u16 colour)
{
    int filled = most > 0 ? value * width / most : 0;

    filled = value > 0 && !filled ? 1 : filled;
    box(x, y, filled, 3, colour);
    box(x + filled, y, width - filled, 3, EMPTY);
}

static u16 colour_of_health(const struct PartyPerson *p)
{
    return p->hp * 4 <= p->most_hp ? DANGER : p->hp * 2 <= p->most_hp ? WARNING : HEALTH;
}

static const char *name_of_tp(void)
{
    return now.game == 1 ? "MP" : "TP";
}

/* below the map, side by side */
static void draw_small(int i)
{
    enum { TOP = 156, WIDE = 51, HIGH = 36, LETTERS = 7 };
    const struct PartyPerson *p = &now.party.person[i];
    const int x = i * WIDE;
    char text[LETTERS + 1];

    if (i >= now.party.people) {
        box(x, TOP, WIDE, HIGH, NIGHT);
        return;
    }
    frame(x, TOP, WIDE, HIGH, PANEL);
    memcpy(text, p->name, LETTERS);
    text[LETTERS] = 0;
    write(x + 4, TOP + 4, text, p->hp ? TEXT : DANGER);
    write(x + 4, TOP + 14, "HP", DIM);
    write(x + 29, TOP + 14, number(text, p->hp, 3), TEXT);
    bar(x + 4, TOP + 22, WIDE - 8, p->hp, p->most_hp, colour_of_health(p));
    write(x + 4, TOP + 27, name_of_tp(), DIM);
    write(x + 29, TOP + 27, number(text, p->tp, 3), TEXT);
}

/* one below the other when there is no map */
static void draw_person(int i)
{
    enum { TOP = 3, HIGH = 32, STEP = 34, BAR = 90 };
    const struct PartyPerson *p = &now.party.person[i];
    const int y = TOP + i * STEP;
    char text[8];

    if (i >= now.party.people) {
        box(4, y, WIDTH - 8, HIGH, NIGHT);
        return;
    }
    frame(4, y, WIDTH - 8, HIGH, PANEL);
    write(12, y + 6, p->name, p->hp ? TEXT : DANGER);
    write(12, y + 18, "LV", DIM);
    write(28, y + 18, number(text, p->level, 2), TEXT);
    for (int line = 0; line < 2; line++) {
        const int value = line ? p->tp : p->hp, most = line ? p->most_tp : p->most_hp, top = y + 6 + 12 * line;
        write(84, top, line ? name_of_tp() : "HP", DIM);
        number(text, value, 3)[3] = '/';
        number(text + 4, most, 3);
        write(102, top, text, TEXT);
        bar(152, top + 2, BAR, value, most, line ? TECHNIQUE : colour_of_health(p));
    }
}

static void draw_party(int all, void (*draw_one)(int))
{
    for (int i = 0; i < PARTY_MOST; i++)
        if (all || now.party.people != shown.party.people || memcmp(&now.party.person[i], &shown.party.person[i], sizeof now.party.person[i]))
            draw_one(i);
}

/* ---- the way through the dungeon ---- */

/* I shows a whole floor of 16 x 16 steps.  In the others the map stands still until the party comes near its edge. */
enum { MAP_WIDTH = WIDTH, MAP_HEIGHT = 152, SMALL = 4, LARGE = 9, FLOOR = 16, NEAR = 5 };
static struct { int x, y, columns, rows, dot, left, top; } map;

static void draw_step(int x, int y, char what, int blink)
{
    const int gap = map.dot == LARGE;           /* the rooms of I stand apart */

    x -= map.x;
    y -= map.y;
    if ((unsigned)x < (unsigned)map.columns && (unsigned)y < (unsigned)map.rows)
        box(map.left + x * map.dot, map.top + y * map.dot, map.dot - gap, map.dot - gap,
            what == ' ' ? NIGHT : what == 'X' && !blink ? HERE : VISITED);
}

/* the steps around this place; all: the others are dark already */
static void draw_steps(int x, int y, int columns, int rows, int all)
{
    char line[MAP_WIDTH / SMALL + 1];

    for (int row = 0; row < rows; row++) {
        dungeon_map_line(now.here, x, y + row, columns, line);
        for (int i = 0; i < columns; i++)
            if (!all || line[i] != ' ')
                draw_step(x + i, y + row, line[i], 0);
    }
}

static int is_outside(int at, int first, int count)
{
    return at < first + NEAR || at >= first + count - NEAR;
}

static void draw_map(int all)
{
    const struct MapPos *here = &now.here, *before = &shown.here;

    if (now.game == 1) {
        map.x = map.y = 0;
        map.columns = map.rows = FLOOR;
        map.dot = LARGE;
        all |= here->map != before->map;
    } else if (all || here->map != before->map || is_outside(here->x, map.x, map.columns) || is_outside(here->y, map.y, map.rows)) {
        map.columns = MAP_WIDTH / SMALL;
        map.rows = MAP_HEIGHT / SMALL;
        map.dot = SMALL;
        map.x = here->x - map.columns / 2;
        map.y = here->y - map.rows / 2;
        all = 1;
    }
    map.left = (MAP_WIDTH - map.columns * map.dot) / 2;
    map.top = (MAP_HEIGHT - map.rows * map.dot) / 2;
    if (all) {
        box(0, 0, MAP_WIDTH, MAP_HEIGHT, NIGHT);
        draw_steps(map.x, map.y, map.columns, map.rows, 1);
    } else if (here->x != before->x || here->y != before->y) {
        draw_steps(before->x - 1, before->y - 1, 3, 3, 0);
        draw_steps(here->x - 1, here->y - 1, 3, 3, 0);
    }
}

/* ---- the buttons ---- */

enum { BUTTON_TOP = 175, BUTTON_WIDE = 80, BUTTON_HIGH = 15 };
static int left_of_button(int i)
{
    return 4 + 84 * i;
}

static void draw_button(int i, const char *text, int is_there)
{
    box(left_of_button(i), BUTTON_TOP, BUTTON_WIDE, BUTTON_HIGH, NIGHT);
    if (!is_there)
        return;
    frame(left_of_button(i), BUTTON_TOP, BUTTON_WIDE, BUTTON_HIGH, BUTTON);
    write_in_middle(left_of_button(i), BUTTON_TOP + 4, BUTTON_WIDE, text, TEXT);
}

static void touched(int x, int y)
{
    int button = -1;

    if (!has_light) {                           /* anywhere */
        ls_light(has_light = 1);
        return;
    }
    if (shown.page == MAP) {
        wants_party = 1;
        return;
    }
    for (int i = 0; i < 3; i++)
        if (y >= BUTTON_TOP - 4 && x >= left_of_button(i) && x < left_of_button(i) + BUTTON_WIDE)
            button = i;
    if (button == 0)
        gLowerScreen.isPictureLarge = wants_large = !wants_large;
    else if (button == 1)
        ls_light(has_light = 0);
    else if (button == 2 && shown.has_map)
        wants_party = 0;
}

/* ---- the whole screen ---- */

static void draw_help(void)
{
    static const char *const lines[][2] = {
        { "START", "MENU OF THE GAME" },
        { "SELECT", "PAUSE, BACK TO THE LISTS" },
        { "L", "MAP, IN A DUNGEON" },
    };

    write_in_middle(0, 40, WIDTH, "PHANTASY STAR COLLECTION", TEXT);
    for (int i = 0; i < 3; i++) {
        write(36, 72 + 16 * i, lines[i][0], TEXT);
        write(84, 72 + 16 * i, lines[i][1], DIM);
    }
}

static void draw(void)
{
    const int all = now.page != shown.page || now.game != shown.game;

    if (all)
        box(0, 0, WIDTH, HEIGHT, NIGHT);
    if (now.page == MAP) {
        draw_party(all, draw_small);
        draw_map(all);
    } else {
        if (now.page == PEOPLE)
            draw_party(all, draw_person);
        else if (all)
            draw_help();
        if (all || now.is_large != shown.is_large)
            draw_button(0, now.is_large ? "SHARP" : "LARGE", 1);
        if (all)
            draw_button(1, "LIGHT OFF", 1);
        if (all || now.has_map != shown.has_map)
            draw_button(2, "MAP", now.has_map);
    }
    shown = now;
}

static void draw_message(int message)
{
    static const char *const texts[][3] = {
        [LS_NO_CARD] = { "THE MEMORY CARD CANNOT BE READ.", "START THIS PROGRAM WITH A MENU", "THAT SUPPORTS DLDI." },
        [LS_NO_ROM] = { "A FILE IS MISSING ON THE CARD:", "/PHANTASY_STAR/COLLECTION.GBA", "SEE READ_ME.TXT." },
        [LS_WRONG_SIZE] = { "/PHANTASY_STAR/COLLECTION.GBA", "HAS TO BE THE WHOLE ROM: 32 MB.", "COPY IT TO THE CARD AGAIN." },
        [LS_FRAGMENTS] = { "COLLECTION.GBA IS SPREAD OVER", "TOO MANY PLACES ON THE CARD. DELETE", "IT THERE AND COPY IT AGAIN." },
    };

    box(0, 0, WIDTH, HEIGHT, NIGHT);
    write_in_middle(0, 48, WIDTH, "PHANTASY STAR COLLECTION", HERE);
    for (int i = 0; i < 3; i++)
        write_in_middle(0, 80 + 16 * i, WIDTH, texts[message][i], TEXT);
}

/* ---- from main.cpp ---- */

void ls_init(void)
{
    memset(&gLowerScreen, 0, sizeof gLowerScreen);
    ls_pen_init();
}

void ls_update(const unsigned char *saveData)
{
    enum { LOOK_EVERY = 8, BLINK_EVERY = 32 };
    static u32 picture;
    static int pictures_down, message;
    int x, y;

    if (gLowerScreen.message != message) {
        message = gLowerScreen.message;
        draw_message(message);
    }
    ls_lid(has_light);
    if (message)
        return;
    pictures_down = ls_pen() ? pictures_down + 1 : 0;
    if (pictures_down == 2 && ls_pen_place(&x, &y))         /* the first moment of a touch is not exact */
        touched(x, y);
    if (!saveData || !has_light || ++picture % LOOK_EVERY)
        return;
    memcpy(ls_save, saveData, sizeof ls_save);
    look();
    if (memcmp(&now, &shown, sizeof now))
        draw();
    if (shown.page == MAP && picture % BLINK_EVERY == 0)
        draw_step(shown.here.x, shown.here.y, 'X', picture / BLINK_EVERY & 1);
}
