/* ui.c - windows, lists and text inside Phantasy Star II and III.  See ui.h. */
#include "ui.h"
#include "ui_layer.h"

enum { COLUMNS = 31, ROWS = 21 };                         /* one more than the screen: it may stand between two letters */

/* What has to be remembered while a window is open.  The place is free work RAM in both games. */
struct State {
    u16 covered[ROWS][COLUMNS];                           /* the cells of the window layer before */
    u32 held;                                             /* buttons in the last frame */
    int held_frames;
};
#define STATE ((struct State *)MEM(0x0203D400))

struct Remembered remembered;

/* ---- tiles ---- */

static u16 letter_tile(int letter)
{
    if (ui_game == 3)
        return letter > ' ' && letter < 127 ? letter : 0x1F;

    if (letter >= 'A' && letter <= 'Z')
        return 0x128 + letter - 'A';
    if (letter >= 'a' && letter <= 'z')
        return 0x142 + letter - 'a';
    if (letter >= '0' && letter <= '9')
        return 0x177 + letter - '0';
    switch (letter) {
    case ',': return 0x15C;
    case '.': return 0x15D;
    case ';': return 0x15E;
    case '"': return 0x15F;
    case '?': return 0x160;
    case '!': return 0x161;
    case '\'': return 0x162;
    case '-': return 0x163;
    case '/': return 0x165;
    case ':': return 0x181;
    }
    return 0x127;
}

/* ---- opening and closing ---- */

void ui_open(int game)
{
    ui_game = game;
    ui_layer_open();
    STATE->held = hw_keys();
    STATE->held_frames = -1000000;                        /* a direction still held from walking must not move the cursor */
    for (int row = 0; row < ROWS; row++)
        for (int column = 0; column < COLUMNS; column++)
            STATE->covered[row][column] = *ui_cell(column, row);
}

void ui_restore(int column, int row, int width, int height)
{
    for (int y = row; y < row + height && y < ROWS; y++)
        for (int x = column; x < column + width && x < COLUMNS; x++)
            *ui_cell(x, y) = STATE->covered[y][x];
}

void ui_close(void)
{
    ui_restore(0, 0, COLUMNS, ROWS);
    ui_layer_close();
    while (hw_keys() & (K_CLOSE | K_SELECT))
        hw_frame();
}

/* ---- drawing ---- */

void ui_clear(int column, int row, int width, int height)
{
    u16 blank = letter_tile(' ');

    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            *ui_cell(column + x, row + y) = blank;
}

/* the frame of a window: upper left corner, upper edge, upper right corner, left, right, lower left, lower edge, lower right */
static const u16 ps2_frame_tiles[8] = { 0x1B9, 0x1BA, 0x1BB, 0x1BC, 0x1BD, 0x1BE, 0x1BF, 0x1C0 };
static const u16 ps3_frame_tiles[8] = { 0x0899, 0x089A, 0x0C99, 0x0098, 0x0498, 0x0099, 0x009A, 0x0499 };

void ui_window(int column, int row, int width, int height)
{
    const u16 *tiles = ui_game == 2 ? ps2_frame_tiles : ps3_frame_tiles;
    int right = column + width - 1, bottom = row + height - 1;

    for (int x = column + 1; x < right; x++) {
        *ui_cell(x, row) = tiles[1];
        *ui_cell(x, bottom) = tiles[6];
    }
    for (int y = row + 1; y < bottom; y++) {
        *ui_cell(column, y) = tiles[3];
        *ui_cell(right, y) = tiles[4];
    }
    *ui_cell(column, row) = tiles[0];
    *ui_cell(right, row) = tiles[2];
    *ui_cell(column, bottom) = tiles[5];
    *ui_cell(right, bottom) = tiles[7];
    ui_clear(column + 1, row + 1, width - 2, height - 2);
}

void ui_text(int column, int row, const char *text)
{
    while (*text)
        *ui_cell(column++, row) = letter_tile((u8)*text++);
}

void ui_text_right(int last_column, int row, const char *text)
{
    int length = 0;

    while (text[length])
        length++;
    ui_text(last_column - length + 1, row, text);
}

void ui_cursor(int column, int row, int on)
{
    if (ui_game == 2) {
        u16 tile = on ? PS2_CURSOR : PS2_BOX;
        *ui_cell(column, row) = tile;
        *ui_cell(column + 1, row) = tile + 1;
    } else {
        *ui_cell(column, row) = letter_tile(on ? '>' : ' ');
    }
}

void ui_help(const char *line1, const char *line2)
{
    ui_window(0, 16, 30, 4);
    if (line1)
        ui_text(2, 17, line1);
    if (line2)
        ui_text(2, 18, line2);
}

/* ---- waiting for the player ---- */

enum { REPEAT_AFTER = 22, REPEAT_EVERY = 4 };             /* frames; the second must be a power of two */

u32 ui_next_key(void)
{
    for (;;) {
        hw_frame();
        u32 held = hw_keys(), pressed = held & ~STATE->held;

        if (held && held == STATE->held) {
            if (++STATE->held_frames >= REPEAT_AFTER && !((STATE->held_frames - REPEAT_AFTER) & (REPEAT_EVERY - 1)))
                pressed |= held & (K_DIRECTIONS | K_L | K_R);
        } else {
            STATE->held_frames = 0;
        }
        STATE->held = held;
        if (pressed)
            return pressed;
    }
}

void ui_beep(int sound)
{
    if (ui_game == 2)
        G8(0xD204) = sound ? sound : 0xA0;                /* PSII plays the number it finds here */
}

void ui_say(const char *line1, const char *line2)
{
    ui_help(line1, line2);
    while (!(ui_next_key() & K_CLOSE))
        ;
    ui_beep(0);
}

int ui_ask(const char *line1, const char *line2)
{
    static const char *const answers[] = { "No", "Yes" };

    ui_help(line1, line2);
    int answer = ui_list(21, 11, 8, answers, 2, 0);
    ui_restore(21, 11, 8, 4);
    return answer == 1;
}

/* ---- lists ---- */

/* The rows are drawn already.  Moves the cursor until one is chosen; rows = the descriptions, or 0. */
static int choose_row(int column, int first_row, const struct UiRow *rows, int count, int selected)
{
    if (selected < 0 || selected >= count)
        selected = 0;
    for (;;) {
        for (int i = 0; i < count; i++)
            ui_cursor(column, first_row + i, i == selected);
        if (rows)
            ui_help(rows[selected].help1, rows[selected].help2);

        u32 key = ui_next_key();
        if (key & K_UP) {
            selected = selected ? selected - 1 : count - 1;
            ui_beep(0);
        } else if (key & K_DOWN) {
            selected = selected + 1 < count ? selected + 1 : 0;
            ui_beep(0);
        } else if (key & (K_A | K_START)) {
            ui_beep(0);
            return selected;
        } else if (key & K_B) {
            return -1;
        }
    }
}

int ui_list(int column, int row, int width, const char *const *names, int count, int selected)
{
    if (!names || count <= 0)
        return -1;
    ui_window(column, row, width, count + 2);
    for (int i = 0; i < count; i++)
        ui_text(column + 3, row + 1 + i, names[i]);
    return choose_row(column + 1, row + 1, 0, count, selected);
}

int ui_menu(int column, int row, int width, const struct UiRow *rows, int count, int selected)
{
    if (!rows || count <= 0)
        return -1;
    ui_window(column, row, width, count + 2);
    for (int i = 0; i < count; i++)
        ui_text(column + 3, row + 1 + i, rows[i].name);
    return choose_row(column + 1, row + 1, rows, count, selected);
}

int ui_pick(int column, int row, int width, int visible, int count, int selected, void (*write_line)(int, char *))
{
    if (!write_line || count <= 0 || visible <= 0 || width < 5 || width > 36)
        return -1;
    char line[32];
    int first = 0;

    if (selected < 0 || selected >= count)                /* remembered from another game */
        selected = 0;
    ui_window(column, row, width, visible + 2);
    for (;;) {
        if (selected < first)
            first = selected;
        if (selected >= first + visible)
            first = selected - visible + 1;
        for (int i = 0; i < visible; i++) {
            ui_clear(column + 1, row + 1 + i, width - 2, 1);
            if (first + i >= count)
                continue;
            write_line(first + i, line);
            line[width - 5] = 0;
            ui_text(column + 3, row + 1 + i, line);
            ui_cursor(column + 1, row + 1 + i, first + i == selected);
        }

        u32 key = ui_next_key();
        if (key & K_UP) {
            selected = selected ? selected - 1 : count - 1;
        } else if (key & K_DOWN) {
            selected = selected + 1 < count ? selected + 1 : 0;
        } else if (key & (K_LEFT | K_L)) {
            selected = selected > visible ? selected - visible : 0;
        } else if (key & (K_RIGHT | K_R)) {
            selected = selected + visible < count ? selected + visible : count - 1;
        } else if (key & (K_A | K_START)) {
            ui_beep(0);
            return selected;
        } else if (key & K_B) {
            return -1;
        }
        ui_beep(0);
    }
}

/* ---- numbers and text ---- */

char *fmt_str(char *out, const char *text)
{
    while (*text)
        *out++ = *text++;
    *out = 0;
    return out;
}

/* without a division: the processor has none, and the library routine would cost more room than this table */
char *fmt_dec(char *out, u32 value, int width)
{
    static const u32 powers[10] = { 1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1 };
    int started = 0;

    for (int i = 0; i < 10; i++) {
        int digit = 0, last = i == 9;
        while (value >= powers[i]) {
            value -= powers[i];
            digit++;
        }
        if (digit)
            started = 1;
        if (started || last)
            *out++ = '0' + digit;
        else if (10 - i <= width)
            *out++ = ' ';
    }
    *out = 0;
    return out;
}

char *fmt_hex(char *out, u32 value, int digits)
{
    for (int i = digits - 1; i >= 0; i--) {
        int digit = value >> (4 * i) & 15;
        *out++ = digit < 10 ? '0' + digit : 'A' + digit - 10;
    }
    *out = 0;
    return out;
}
