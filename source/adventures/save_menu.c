/* save_menu.c - saving and loading in the eight text adventures.
 *
 * START while the game waits for a command opens a small window; the first HOW TO PLAY screen of a session shows the same
 * window with CONTINUE, if there is a save.
 *
 * Portable: whatever depends on the machine is in save_machine.h and save_machine.c. */
#include "save_menu.h"
#include "save_records.h"

/* ---- drawing -------------------------------------------------------------------------------------------------------- */

/* ' ' to 'Z', 5 columns per letter, bit 0 on top */
static const u8 font[59 * 5] = {
    0,    0,    0,    0,    0,    0,    0,    0x5F, 0,    0,    0,    0,    0,    0,    0,       /* space ! " */
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,       /* # $ % */
    0,    0,    0,    0,    0,    0,    5,    3,    0,    0,    0,    0x1C, 0x22, 0x41, 0,       /* & ' ( */
    0,    0x41, 0x22, 0x1C, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,       /* ) * + */
    0,    0x50, 0x30, 0,    0,    8,    8,    8,    8,    8,    0,    0x60, 0x60, 0,    0,       /* , - . */
    0x20, 0x10, 8,    4,    2,    0x3E, 0x51, 0x49, 0x45, 0x3E, 0,    0x42, 0x7F, 0x40, 0,       /* / 0 1 */
    0x42, 0x61, 0x51, 0x49, 0x46, 0x21, 0x41, 0x45, 0x4B, 0x31, 0x18, 0x14, 0x12, 0x7F, 0x10,    /* 2 3 4 */
    0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x30, 1,    0x71, 9,    5,    3,       /* 5 6 7 */
    0x36, 0x49, 0x49, 0x49, 0x36, 6,    0x49, 0x49, 0x29, 0x1E, 0,    0x36, 0x36, 0,    0,       /* 8 9 : */
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,       /* ; < = */
    0,    0,    0,    0,    0,    2,    1,    0x51, 9,    6,    0,    0,    0,    0,    0,       /* > ? @ */
    0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,    /* A B C */
    0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 9,    9,    9,    1,       /* D E F */
    0x3E, 0x41, 0x49, 0x49, 0x7A, 0x7F, 8,    8,    8,    0x7F, 0,    0x41, 0x7F, 0x41, 0,       /* G H I */
    0x20, 0x40, 0x41, 0x3F, 1,    0x7F, 8,    0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40,    /* J K L */
    0x7F, 2,    0xC,  2,    0x7F, 0x7F, 4,    8,    0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,    /* M N O */
    0x7F, 9,    9,    9,    6,    0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 9,    0x19, 0x29, 0x46,    /* P Q R */
    0x46, 0x49, 0x49, 0x49, 0x31, 1,    1,    0x7F, 1,    1,    0x3F, 0x40, 0x40, 0x40, 0x3F,    /* S T U */
    0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 8,    0x14, 0x63,    /* V W X */
    7,    8,    0x70, 8,    7,    0x61, 0x51, 0x49, 0x45, 0x43,                                  /* Y Z */
};

static void draw_text(u32 x, u32 y, const char *text, u32 colour)
{
    for (; *text && x < 152; text++, x += 6) {
        u32 letter = (u8)*text, i, j;
        if (letter >= 'a' && letter <= 'z')
            letter -= 32;
        if (letter == '|')                    /* the games' sign for a new line */
            letter = ' ';
        letter -= 32;
        if (letter > 58)
            continue;
        for (i = 0; i < 5; i++) {
            u32 bits = font[letter * 5 + i];
            for (j = 0; bits; j++, bits >>= 1)
                if (bits & 1)
                    set_pixel(x + i, y + j, colour);
        }
    }
}

/* Rows before the first one that can be chosen are text. */
static void draw_row(const struct Window *w, u32 row)
{
    const char *text = w->rows[row];
    u32 y = 8 + 10 * row, chosen = row == w->chosen;

    if (!text)
        return;
    if (row < w->first)
        draw_text(9, y, text, row ? DIM : FRAME);
    else {
        draw_text(9, y, "-", chosen ? YELLOW : BACK);
        draw_text(19, y, text, chosen ? YELLOW : WHITE);
    }
}

static void draw_frame(void)
{
    u32 i;

    for (i = 2; i < WINDOW_WIDTH - 2; i++) {
        set_pixel(i, 2, FRAME);
        set_pixel(i, WINDOW_HEIGHT - 3, FRAME);
    }
    for (i = 3; i < WINDOW_HEIGHT - 3; i++) {
        set_pixel(2, i, FRAME);
        set_pixel(WINDOW_WIDTH - 3, i, FRAME);
    }
}

static char *put_number(char *out, u32 value)
{
    u32 unit = 10000, started = 0;

    for (; unit; unit = unit == 10000 ? 1000 : unit == 1000 ? 100 : unit == 100 ? 10 : unit == 10 ? 1 : 0) {
        u32 digit = 0;
        while (value >= unit) {
            value -= unit;
            digit++;
        }
        if (digit || started || unit == 1) {
            *out++ = '0' + digit;
            started = 1;
        }
    }
    return out;
}

/* What a record is about: "HP 50  MST 20" and the English name of the room. */
static void describe(u32 id, const u8 *record, char *room, char *info)
{
    *info++ = 'H';
    *info++ = 'P';
    *info++ = ' ';
    info = put_number(info, record[2] << 8 | record[3]);
    *info++ = ' ';
    *info++ = ' ';
    *info++ = 'M';
    *info++ = 'S';
    *info++ = 'T';
    *info++ = ' ';
    info = put_number(info, record[4] << 8 | record[5]);
    *info = 0;

    struct Unpacker u;
    u16 object[FIELDS];
    u32 number = record[0] << 8 | record[1], name = 0, at = 0x2F000, i = 0;

    first_object(&u, &games[id]);
    while (next_object(&u, object))
        if (object[NUMBER] == number) {
            name = object[NAME];
            break;
        }
    /* The translation has a list at 2F000: Japanese text, English text (both in the same 64 KB). */
    for (; at < 0x30000; at += 4) {
        u32 japanese = GAME_ROM8(at) << 8 | GAME_ROM8(at + 1);
        if (japanese == 0xFFFF)
            break;
        if (japanese == name) {
            at = 0x30000 | GAME_ROM8(at + 2) << 8 | GAME_ROM8(at + 3);
            for (; i < 23 && (room[i] = GAME_ROM8(at + i)) != 0; i++)
                ;
            break;
        }
    }
    room[i] = 0;
}

/* ---- loading ------------------------------------------------------------------------------------------------------ */

/* Puts a record into the game and lets the game itself announce the room, choose the music and draw the picture: the 68000
 * is set up as if its main loop had called that routine. */
static int load_game(u32 id, const u8 *record, u32 in_the_game)
{
    u32 at, sp;

    if (!is_valid(record, id) || !decode_game(id, record + HEADER, record[LENGTH]))
        return 0;
    RAM16(0xBF50) = 0;                        /* the queue of messages is empty */
    RAM16(0xC012) = 0;                        /* C012, C014: the game leaves the command line for its step 10 */
    RAM16(0xC014) = 0;
    RAM16(0xC024) = 0;                        /* purpose unknown; 0 in all eight games when they wait for a command */
    /* The script of the room ran before the save was made.  Without it here, and back again when the room is announced. */
    at = OBJECT(RAM16(0xBF94)) + 8;
    RAM16(at) = 0;
    STATE->load_again = 1;
    sp = STACK_POINTER - 4;
    STACK_POINTER = sp;
    RAM16(sp) = 0x00FF;
    RAM16(sp + 2) = games[id].enter_room;
    if (in_the_game)
        RAM16(0xFFC2) = 2;
    return 1;
}

/* Announcing the room has marked it as seen, and its script is still missing: write the record once more. */
static void __attribute__((noinline)) load_again(u32 id)
{
    int state, spare;

    if (find_save(id, save_buffer, &state, &spare) >= 0)
        decode_game(id, save_buffer + HEADER, save_buffer[LENGTH]);
}

/* ---- the pages of the window ------------------------------------------------------------------------------------------ */

/* Shows up to five rows.  The player can choose one from `first` on. */
static void show(struct Window *w, u32 page, u32 first, const char *const *rows)
{
    u32 i;

    w->page = page;
    w->first = w->chosen = first;
    clear_window();
    draw_frame();
    for (i = 0; i < ROWS; i++) {
        w->rows[i] = rows[i];
        if (rows[i])
            w->count = i + 1;
        draw_row(w, i);
    }
}

static void say(struct Window *w, const char *text, u32 closes)
{
    const char *rows[ROWS] = { 0, text, 0, 0, "OK" };

    w->closes = closes;
    show(w, MESSAGE, 4, rows);
}

static void ask(struct Window *w, u32 page, const char *question)
{
    const char *rows[ROWS] = { question, 0, 0, "NO", "YES" };

    if (w->save == SAVE_OK) {
        rows[1] = room_name;
        rows[2] = short_info;
    }
    show(w, page, 3, rows);
}

static void close_window(struct Window *w)
{
    w->page = WAIT_FOR_RELEASE;
}

/* The page with which the window opens, and to which it comes back.  Afterwards save_buffer holds the save. */
static void show_main_page(struct Window *w)
{
    const char *title = "NO SAVE YET";
    int save, spare;

    find_save(w->game, save_buffer, &save, &spare);
    w->save = save;
    if (save == SAVE_DAMAGED)
        title = "YOUR SAVE IS DAMAGED";
    else if (save == SAVE_OK) {
        describe(w->game, save_buffer + HEADER, room_name, short_info);
        title = room_name;
    }
    if (!w->at_the_start) {
        const char *rows[ROWS] = { title, "SAVE GAME", "LOAD GAME", "DELETE SAVE", "HOW TO PLAY" };
        show(w, IN_THE_GAME, 1, rows);
    } else if (save == SAVE_OK) {
        const char *rows[ROWS] = { title, short_info, "CONTINUE", "NEW GAME", "DELETE SAVE" };
        show(w, AT_THE_START, 2, rows);
    } else if (save == SAVE_DAMAGED) {
        const char *rows[ROWS] = { title, 0, "NEW GAME", "DELETE SAVE", 0 };
        show(w, DAMAGED_AT_THE_START, 2, rows);
    } else
        close_window(w);
}

static void save_game(struct Window *w)
{
    say(w, store_game(w->game, save_buffer) ? "GAME SAVED" : "COULD NOT SAVE", 1);
}

/* START leaves HOW TO PLAY, and in the game it has always opened that page. */
static void let_the_game_see_start(struct Window *w)
{
    STATE->press_start = 3;
    close_window(w);
}

static void go_back(struct Window *w)
{
    if (w->page < ASK_REPLACE || (w->page == MESSAGE && w->closes))
        close_window(w);
    else
        show_main_page(w);
}

/* The player has chosen a row. */
static void choose(struct Window *w, u32 row)
{
    enum { YES = 4 };

    switch (w->page) {
    case AT_THE_START:                        /* 2 CONTINUE, 3 NEW GAME, 4 DELETE SAVE */
        if (row == 4) {
            ask(w, ASK_DELETE, "DELETE YOUR SAVE?");
            break;
        }
        if (row == 2 && !load_game(w->game, save_buffer, 0)) {
            say(w, "SAVE DAMAGED", 0);
            break;
        }
        let_the_game_see_start(w);
        break;
    case DAMAGED_AT_THE_START:                /* 2 NEW GAME, 3 DELETE SAVE */
        if (row == 2)
            let_the_game_see_start(w);
        else
            ask(w, ASK_DELETE, "DELETE YOUR SAVE?");
        break;
    case IN_THE_GAME:                         /* 1 SAVE GAME, 2 LOAD GAME, 3 DELETE SAVE, 4 HOW TO PLAY */
        if (row == 4)
            let_the_game_see_start(w);
        else if (row == 1 && w->save == SAVE_OK)
            ask(w, ASK_REPLACE, "REPLACE YOUR SAVE?");
        else if (row == 1)
            save_game(w);
        else if (w->save == SAVE_OK || (row == 3 && w->save == SAVE_DAMAGED))
            ask(w, row == 2 ? ASK_LOAD : ASK_DELETE, row == 2 ? "LOAD YOUR SAVE?" : "DELETE YOUR SAVE?");
        else
            say(w, w->rows[0], 0);            /* there is none, or it is damaged */
        break;
    case ASK_REPLACE:
        if (row == YES)
            save_game(w);
        else
            go_back(w);
        break;
    case ASK_LOAD:
        if (row == YES) {
            if (load_game(w->game, save_buffer, 1))
                close_window(w);
            else
                say(w, "SAVE DAMAGED", 0);
        } else
            go_back(w);
        break;
    case ASK_DELETE:
        if (row == YES) {
            say(w, erase_saves(w->game, save_buffer) ? "SAVE DELETED" : "COULD NOT DELETE", 0);
        } else
            go_back(w);
        break;
    default:
        go_back(w);
    }
}

void window_begin(struct Window *w, u32 game, u32 at_the_start)
{
    w->game = game;
    w->at_the_start = at_the_start;
    w->keys = K_ALL;                          /* what is held now does not count */
    show_main_page(w);
}

void window_step(struct Window *w, u32 keys)
{
    u32 pressed = keys & ~w->keys, before = w->chosen, last = w->count - 1;

    w->keys = keys;
    if (w->page == WAIT_FOR_RELEASE) {
        if (!keys)
            w->page = CLOSED;
    } else if (pressed & K_A)
        choose(w, before);
    else if (pressed & (K_B | K_START))
        go_back(w);
    else if (pressed & (K_UP | K_DOWN)) {
        if (pressed & K_UP)
            w->chosen = before > w->first ? before - 1 : last;
        else
            w->chosen = before < last ? before + 1 : w->first;
        draw_row(w, before);
        draw_row(w, w->chosen);
    }
}

/* ---- when it opens ------------------------------------------------------------------------------------------------------- */

u32 menu_input(u32 keys)
{
    u32 id = RUNNING_GAME, pressed, step;

    if (id > 7)
        return keys;
    pressed = keys & ~STATE->last_keys;
    STATE->last_keys = keys;
    if (STATE->load_again && GAME_WAITS) {
        load_again(id);
        STATE->load_again = 0;
    }
    if (RAM16(0xFFC0) != 12) {                /* 12: the game itself, not the title */
        STATE->rounds_shown = 0;
        return keys;
    }
    step = RAM16(0xFFC2);                     /* 1 = HOW TO PLAY, 3 = playing */
    if (GAME_WAITS && !STATE->load_again) {
        /* FFAC counts up to 40h while a screen fades in */
        if (step == 1 && RAM16(0xFFAC) >= 0x40 && STATE->rounds_shown < 12) {
            if (++STATE->rounds_shown == 12) {
                open_window(id, 1);
                keys = 0;
            }
        /* no message in the queue, no step 10 ahead, HP left, no text is being written (its address is 0) */
        } else if ((pressed & K_START) && step == 3 && RAM16(0xFFAC) == 0x40 && !RAM16(0xBF50) && !RAM16(0xC014) &&
                   RAM16(0xC00C) && !RAM16(0xFFB2) && !(RAM16(0xFFB0) & 255)) {
            open_window(id, 0);
            keys = 0;
        }
        if (!keys)
            STATE->last_keys = 0;
    }
    if (STATE->press_start) {
        STATE->press_start--;
        keys |= K_START;
    }
    return keys;
}
