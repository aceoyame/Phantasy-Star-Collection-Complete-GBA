/* second_screen.c - see second_screen.h */
#include <stdio.h>
#include <string.h>
#include "second_screen.h"

#define RGB(red, green, blue) ((uint16_t)((red) >> 3 << 11 | (green) >> 2 << 5 | (blue) >> 3))

enum {
    NIGHT = RGB(8, 10, 32), PANEL = RGB(16, 22, 64), EDGE = RGB(72, 96, 176), TEXT = RGB(232, 236, 248), DIM = RGB(136, 148, 188),
    VISITED = RGB(120, 160, 232), PARTY = RGB(255, 216, 64), HEALTH = RGB(64, 200, 112), WARNING = RGB(240, 176, 48),
    DANGER = RGB(232, 72, 64), TECHNIQUE = RGB(80, 144, 240), EMPTY = RGB(36, 42, 84), BUTTON = RGB(40, 56, 128)
};

/* ---- letters: five dots wide, seven high ---- */

enum { LETTER = 6, LETTER_HEIGHT = 7 };

static const struct { char letter; uint8_t rows[LETTER_HEIGHT]; } font[] = {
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
    { ',', { 0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08 } }, { '\'', { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } },
};

static uint16_t *screen;

static void box(int x, int y, int width, int height, uint16_t colour)
{
    for (int row = y < 0 ? 0 : y; row < y + height && row < SECOND_HEIGHT; row++)
        for (int column = x < 0 ? 0 : x; column < x + width && column < SECOND_WIDTH; column++)
            screen[row * SECOND_WIDTH + column] = colour;
}

static void frame(int x, int y, int width, int height, uint16_t inside)
{
    box(x, y, width, height, EDGE);
    box(x + 1, y + 1, width - 2, height - 2, inside);
}

/* Returns where the next letter would stand. */
static int write(int x, int y, const char *text, uint16_t colour)
{
    for (; *text; text++, x += LETTER) {
        int letter = *text >= 'a' && *text <= 'z' ? *text - 'a' + 'A' : *text;
        for (unsigned i = 0; i < sizeof font / sizeof *font; i++)
            if (font[i].letter == letter)
                for (int row = 0; row < LETTER_HEIGHT; row++)
                    for (int column = 0; column < 5; column++)
                        if (font[i].rows[row] >> (4 - column) & 1)
                            box(x + column, y + row, 1, 1, colour);
    }
    return x;
}

static void write_in_middle(int x, int y, int width, const char *text, uint16_t colour)
{
    write(x + (width - LETTER * (int)strlen(text) + 1) / 2, y, text, colour);
}

/* ---- the party ---- */

static void bar(int x, int y, int width, int value, int most, uint16_t colour)
{
    int filled = most > 0 ? value * width / most : 0;

    box(x, y, width, 4, EMPTY);
    box(x, y, value > 0 && !filled ? 1 : filled, 4, colour);
}

static uint16_t colour_of_health(const struct PartyPerson *person)
{
    return person->hp * 4 <= person->most_hp ? DANGER : person->hp * 2 <= person->most_hp ? WARNING : HEALTH;
}

/* side by side below the map */
static void draw_people_small(const struct Live *live, int top)
{
    enum { WIDTH = SECOND_WIDTH / PARTY_MOST };

    for (int i = 0; i < live->party.people; i++) {
        const struct PartyPerson *person = &live->party.person[i];
        char number[16];
        int x = i * WIDTH;

        frame(x, top, WIDTH, 44, PANEL);
        write(x + 5, top + 5, person->name, person->hp ? TEXT : DANGER);
        snprintf(number, sizeof number, "%3d", person->hp);
        write(x + 5, top + 16, "HP", DIM);
        write(x + 25, top + 16, number, TEXT);
        bar(x + 5, top + 25, WIDTH - 10, person->hp, person->most_hp, colour_of_health(person));
        snprintf(number, sizeof number, "%3d", person->tp);
        write(x + 5, top + 32, live->game == 1 ? "MP" : "TP", DIM);
        write(x + 25, top + 32, number, TEXT);
    }
}

/* one below the other when there is no map */
static void draw_people(const struct Live *live, int top)
{
    enum { HEIGHT = 36, BAR = 116 };

    for (int i = 0; i < live->party.people; i++, top += HEIGHT + 2) {
        const struct PartyPerson *person = &live->party.person[i];
        char text[24];

        frame(8, top, SECOND_WIDTH - 16, HEIGHT, PANEL);
        write(16, top + 8, person->name, person->hp ? TEXT : DANGER);
        snprintf(text, sizeof text, "LV %d", person->level);
        write(16, top + 21, text, DIM);
        for (int line = 0; line < 2; line++) {
            int y = top + 7 + 14 * line, value = line ? person->tp : person->hp, most = line ? person->most_tp : person->most_hp;
            write(92, y, !line ? "HP" : live->game == 1 ? "MP" : "TP", DIM);
            snprintf(text, sizeof text, "%3d/%3d", value, most);
            write(110, y, text, TEXT);
            bar(168, y + 2, BAR, value, most, line ? TECHNIQUE : colour_of_health(person));
        }
    }
}

/* ---- the way through the dungeon ---- */

static void draw_map(const struct Live *live, int top, int height, int blink)
{
    int step = live->columns * 8 <= SECOND_WIDTH && live->rows * 8 <= height ? 8 : 4;         /* dots for each step */
    int rows = height / step < live->rows ? height / step : live->rows, first = (live->rows - rows) / 2;
    int left = (SECOND_WIDTH - live->columns * step) / 2;

    box(0, top, SECOND_WIDTH, height, NIGHT);
    top += (height - rows * step) / 2;
    if (step == 8)
        frame(left - 2, top - 2, live->columns * step + 4, rows * step + 4, NIGHT);
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < live->columns; x++) {
            char what = live->map[first + y][x];
            if (what != ' ')
                box(left + x * step, top + y * step, step == 8 ? 7 : step, step == 8 ? 7 : step, what == 'X' && blink ? PARTY : VISITED);
        }
}

/* ---- the buttons ---- */

enum { BUTTONS_TOP = 222, BUTTON_HEIGHT = 18, BUTTON_WIDTH = 102, BUTTON_STEP = 106, BUTTONS_LEFT = 3 };

static void draw_button(int number, const char *text)
{
    int x = BUTTONS_LEFT + number * BUTTON_STEP;

    frame(x, BUTTONS_TOP, BUTTON_WIDTH, BUTTON_HEIGHT, BUTTON);
    write_in_middle(x, BUTTONS_TOP + 6, BUTTON_WIDTH, text, TEXT);
}

enum { DISPLAY_X = 20, DISPLAY_Y = 36, DISPLAY_W = 280, DISPLAY_H = 30, DISPLAY_STEP = 38 };

enum Touched second_screen_touch(const struct SecondScreen *s, int x, int y)
{
    static const enum Touched buttons[] = { TOUCHED_PICTURE, TOUCHED_LIGHT, TOUCHED_QUIT };
    if (s->show_display && x >= DISPLAY_X && x < DISPLAY_X + DISPLAY_W && y >= DISPLAY_Y) {
        int option = (y - DISPLAY_Y) / DISPLAY_STEP;
        if (option < 4 && (y - DISPLAY_Y) % DISPLAY_STEP < DISPLAY_H)
            return (enum Touched)(TOUCHED_SCALE + option);
    }
    int number = (x - BUTTONS_LEFT) / BUTTON_STEP;

    if (y < BUTTONS_TOP || y >= BUTTONS_TOP + BUTTON_HEIGHT || x < BUTTONS_LEFT || number > 2 ||
        x >= BUTTONS_LEFT + number * BUTTON_STEP + BUTTON_WIDTH || (number == 2 && s->title))
        return TOUCHED_NOTHING;
    return buttons[number];
}

/* ---- the whole screen ---- */

static void draw_help(const struct SecondScreen *s)
{
    static const char *const in_game[] = { "START     MENU, WHERE THE GAME HAS ONE", "SELECT    PAUSE, AND BACK TO THE LISTS",
                                           "L         MAP IN A DUNGEON" };
    static const char *const in_lists[] = { "A         CHOOSE", "B         BACK" };
    int lines = s->title ? 3 : 2, top = 96;

    write_in_middle(0, 60, SECOND_WIDTH, s->title ? s->title : "PHANTASY STAR COLLECTION", TEXT);
    for (int i = 0; i < lines; i++)
        write(48, top + 14 * i, s->title ? in_game[i] : in_lists[i], DIM);
}

void second_screen_draw(const struct SecondScreen *s, uint16_t *pixels)
{
    enum { TITLE_HEIGHT = 14, MAP_HEIGHT = 160, PEOPLE_TOP = 176 };

    screen = pixels;
    box(0, 0, SECOND_WIDTH, SECOND_HEIGHT, NIGHT);
    if (s->show_display) {
        const char *const labels[] = {"SCALING", "FILTER", "SCANLINES", "VIEWPORT"};
        const char *const values[] = {s->picture_mode, s->filter_name, s->scanline_name, s->resolution_name};
        write_in_middle(0, 14, SECOND_WIDTH, "DISPLAY SETTINGS", TEXT);
        for (int i = 0; i < 4; i++) {
            char text[40];
            int y = DISPLAY_Y + i * DISPLAY_STEP;
            snprintf(text, sizeof text, "%s: %s", labels[i], values[i] ? values[i] : "");
            frame(DISPLAY_X, y, DISPLAY_W, DISPLAY_H, BUTTON);
            write_in_middle(DISPLAY_X, y + 11, DISPLAY_W, text, TEXT);
        }
    } else if (s->live.game && s->live.has_map) {
        draw_map(&s->live, TITLE_HEIGHT, MAP_HEIGHT, s->blink);
        box(0, 0, SECOND_WIDTH, TITLE_HEIGHT, PANEL);
        write(6, 4, "DUNGEON MAP", TEXT);
        draw_people_small(&s->live, PEOPLE_TOP);
    } else if (s->live.game) {
        box(0, 0, SECOND_WIDTH, TITLE_HEIGHT, PANEL);
        write(6, 4, s->title, TEXT);
        draw_people(&s->live, TITLE_HEIGHT + 6);
    } else {
        draw_help(s);
    }
    if (s->message)
        write_in_middle(0, 200, SECOND_WIDTH, s->message, WARNING);
    draw_button(0, s->show_display ? "BACK" : "DISPLAY");
    draw_button(1, "LIGHT OFF");
    if (!s->title)
        draw_button(2, "QUIT");
}
