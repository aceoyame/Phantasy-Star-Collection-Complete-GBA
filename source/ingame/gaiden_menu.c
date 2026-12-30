/* gaiden_menu.c - Phantasy Star Gaiden: the lists behind START (options, debug, New Game Plus).
 *
 * gaiden/lists.asm draws them and reads the buttons; the contents come from here.  It calls gaiden_call() by writing one of the
 * numbers below to the bank register FFFFh, and finds a page of text in memory afterwards. */
#include "gaiden.h"
#include "clear.h"
#include "build_kind.h"

/* ---- what the Z80 side and this file tell each other ---- */

#define PRESSED Z8(0xDFF9)                                /* the buttons as the game reads them: 0 = pressed */
#define RESULT  Z8(0xDFFA)
#define ROW     Z8(0xDFFB)                                /* the chosen row; the wanted page when a list opens */

enum Call {
    CALL_KEY = 0x62,                                      /* a button was pressed */
    CALL_HERO_JOINED = 0x67,
    CALL_BUILD_PAGE = 0x68,
    CALL_MORE_THAN_OPTIONS = 0x6A,                        /* is there anything besides the options? */
    CALL_SAVED = 0x6B,
    CALL_LOADED = 0x6C,
    CALL_ENDING = 0x6D,
    CALL_OPEN_PAGE = 0x6E
};

enum Result {
    RESULT_DRAW = 0,                                      /* draw the page again */
    RESULT_BACK = 1,
    RESULT_OPTIONS = 2,                                   /* go on to the options window */
    RESULT_LEAVE = 3,                                     /* close everything */
    RESULT_NEW_PAGE = 0xFF                                /* another page, with another window */
};

enum Buttons { B_UP = 0x01, B_DOWN = 0x02, B_LEFT = 0x04, B_RIGHT = 0x08, B_BACK = 0x90, B_OK = 0x20, B_ALL = 0xBF };

/* The page as the Z80 side wants it: number of rows, number of letters, 48 letters, then for every place the number of its
 * letter.  Gaiden has room for only so many different letters in its video memory. */
enum { PAGE_WIDTH = 18, PAGE_ROWS = 8, MOST_LETTERS = 48 };
#define PAGE_ADDRESS 0x0203D100u                          /* 0203D040 to 0203DEFF is free while the 8-bit engine runs */
struct Page {
    u8 rows, letter_count, letters[MOST_LETTERS], cells[PAGE_ROWS][PAGE_WIDTH];
};
#define PAGE ((struct Page *)MEM(PAGE_ADDRESS))

/* what this file remembers between two calls */
struct MenuState {
    char text[PAGE_ROWS][PAGE_WIDTH];
    u8 page, level, thing, done;                          /* done = row + 1 of the tool that has just worked */
};
#define MENU ((struct MenuState *)MEM(0x0203D200u))

/* ---- pages ---- */

enum PageNumber { PAGE_PLUS = 1, PAGE_MENU, PAGE_TOOLS };
enum MenuRow { MENU_OPTIONS, MENU_DEBUG, MENU_PLUS };
enum ToolRow { TOOL_LEVEL, TOOL_MESETA, TOOL_RESTORE, TOOL_ITEM, TOOL_FINISHED, TOOLS };
enum PlusRow { PLUS_TITLE, PLUS_FROM_START, PLUS_FIRST_SAVE };

static void write_text(int row, int column, const char *text)
{
    while (*text && column < PAGE_WIDTH)
        MENU->text[row][column++] = *text++;
}

/* at the right end of the row */
static void write_number(int row, int value)
{
    int column = PAGE_WIDTH - 1;

    do {
        MENU->text[row][column--] = '0' + value % 10;
        value /= 10;
    } while (value);
}

static int row_count(void)
{
    switch (MENU->page) {
    case PAGE_PLUS: return PLUS_FIRST_SAVE + gaiden_is_used(0) + gaiden_is_used(1) + gaiden_is_used(2);
    case PAGE_MENU: return gaiden_can_plus() ? 3 : 2;
    }
    return TOOLS;
}

/* the title of the New Game Plus page cannot be chosen */
static int first_row(void)
{
    return MENU->page == PAGE_PLUS ? PLUS_FROM_START : 0;
}

static void write_plus_page(void)
{
    int row = PLUS_FIRST_SAVE;

    write_text(PLUS_TITLE, 0, "New Game Plus");
    write_text(PLUS_FROM_START, 1, "Start at level 1");
    for (int slot = 0; slot < 3; slot++) {
        if (!gaiden_is_used(slot))
            continue;
        write_text(row, 1, "Save   Level");
        MENU->text[row][6] = '1' + slot;
        write_number(row, gaiden_saved_level(slot));
        row++;
    }
}

static void write_menu_page(void)
{
    write_text(MENU_OPTIONS, 1, "Options");
    write_text(MENU_DEBUG, 1, "Debug");
    if (gaiden_can_plus())
        write_text(MENU_PLUS, 1, "New Game Plus");
}

static void write_tools_page(void)
{
    int thing = MENU->thing, just_done = MENU->done - 1;

    write_text(TOOL_LEVEL, 0, just_done == TOOL_LEVEL ? "Level set" : "Level");
    write_number(TOOL_LEVEL, MENU->level);
    write_text(TOOL_MESETA, 0, "Meseta");
    write_number(TOOL_MESETA, z16(GAIDEN_MESETA));
    write_text(TOOL_RESTORE, 0, just_done == TOOL_RESTORE ? "Party restored" : "Restore party");
    write_text(TOOL_ITEM, 0, just_done == TOOL_ITEM ? "Got" : "Item");
    switch (gaiden_kind(thing)) {                         /* the names are pictures in this game, so things have numbers */
    case G_WEAPON:
        write_text(TOOL_ITEM, 5, "Weapon");
        write_number(TOOL_ITEM, thing - 0x1E);
        break;
    case G_ARMOR:
        write_text(TOOL_ITEM, 5, "Armor");
        write_number(TOOL_ITEM, thing - 0x32);
        break;
    case G_SHIELD:
        write_text(TOOL_ITEM, 5, "Shield");
        write_number(TOOL_ITEM, thing - 0x46);
        break;
    default:
        write_text(TOOL_ITEM, 5, "Thing");
        write_number(TOOL_ITEM, thing - 0x50);
    }
    write_text(TOOL_FINISHED, 0, clear_get() & CLR_GAIDEN ? "Finished" : "Count as finished");
}

/* number of a letter in the page's own alphabet; new letters are added */
static int letter_number(int letter)
{
    int count = PAGE->letter_count;

    for (int i = 0; i < count; i++)
        if (PAGE->letters[i] == letter)
            return i;
    if (count == MOST_LETTERS)
        return 0;
    PAGE->letters[count] = letter;
    PAGE->letter_count = count + 1;
    return count;
}

static void build_page(void)
{
    int rows = row_count();

    for (int row = 0; row < PAGE_ROWS; row++)
        for (int column = 0; column < PAGE_WIDTH; column++)
            MENU->text[row][column] = ' ';
    switch (MENU->page) {
    case PAGE_PLUS: write_plus_page(); break;
    case PAGE_MENU: write_menu_page(); break;
    default: write_tools_page(); break;
    }

    PAGE->rows = rows;
    PAGE->letter_count = 0;
    for (int row = 0; row < rows; row++)
        for (int column = 0; column < PAGE_WIDTH; column++)
            PAGE->cells[row][column] = letter_number(MENU->text[row][column]);
}

static void open_page(int page)
{
    MENU->page = page;
    MENU->done = 0;
    ROW = first_row();
}

/* ---- the tools ---- */

/* May this thing be given away?  All ordinary things, and the three legendary ones, which have no price. */
static int can_be_given(int thing)
{
    return thing >= FIRST_THING && thing < END_OF_THINGS && gaiden_is_ordinary(thing) &&
           (gaiden_price(thing) || thing == 0x2F || thing == 0x3E || thing == 0x4C);
}

/* step: -1 or 1 = left or right, 0 = the button */
static void use_level(int step)
{
    static const u8 lowest[GAIDEN_HEROES] = { 1, 1, 9, 15, 20 };              /* the level at which a hero joins */

    if (step) {
        int level = MENU->level + step;
        MENU->level = level < 1 ? GAIDEN_HIGHEST_LEVEL : level > GAIDEN_HIGHEST_LEVEL ? 1 : level;
        return;
    }
    for (int place = 0; place < GAIDEN_PARTY; place++) {
        u32 record = GAIDEN_RECORD(place);
        int who = Z8(record + G_WHO), level = MENU->level;
        if (who < 1 || who > GAIDEN_HEROES)
            continue;
        if (level < lowest[who - 1])
            level = lowest[who - 1];
        Z8(record + G_LEVEL) = level;
        set_z16(record + G_EXPERIENCE, gaiden_needed(who, level));
        gaiden_set_statistics(record);
    }
    MENU->done = TOOL_LEVEL + 1;
}

static void use_meseta(int step)
{
    int meseta = z16(GAIDEN_MESETA) + (step < 0 ? -10000 : 10000);

    set_z16(GAIDEN_MESETA, meseta < 0 ? 0 : meseta > 65000 ? 65000 : meseta);
}

static void use_restore(int step)
{
    if (step)
        return;
    for (int place = 0; place < GAIDEN_PARTY; place++) {
        u32 record = GAIDEN_RECORD(place);
        if (!Z8(record + G_WHO))
            continue;
        Z8(record + G_STATE) = 0;
        Z8(record + G_HP) = Z8(record + G_MAX_HP);
        Z8(record + G_TP) = Z8(record + G_MAX_TP);
    }
    MENU->done = TOOL_RESTORE + 1;
}

static void use_item(int step)
{
    int thing = MENU->thing;

    if (!step) {
        if (COUNT_OF(thing) < 99)
            COUNT_OF(thing) += 1;
        MENU->done = TOOL_ITEM + 1;
        return;
    }
    do {
        thing += step;
        if (thing < FIRST_THING)
            thing = END_OF_THINGS - 1;
        if (thing >= END_OF_THINGS)
            thing = FIRST_THING;
    } while (!can_be_given(thing));
    MENU->thing = thing;
}

static void use_tool(int tool, int step)
{
    MENU->done = 0;
    switch (tool) {
    case TOOL_LEVEL: use_level(step); break;
    case TOOL_MESETA: use_meseta(step); break;
    case TOOL_RESTORE: use_restore(step); break;
    case TOOL_ITEM: use_item(step); break;
    case TOOL_FINISHED:
        if (!step)
            clear_set(CLR_GAIDEN);
        break;
    }
}

/* ---- the buttons ---- */

static void choose_menu_row(int row)
{
    switch (row) {
    case MENU_OPTIONS:
        RESULT = RESULT_OPTIONS;
        return;
    case MENU_DEBUG:
        open_page(PAGE_TOOLS);
        MENU->level = Z8(GAIDEN_RECORD(0) + G_LEVEL);
        if (!can_be_given(MENU->thing))
            MENU->thing = FIRST_THING;
        break;
    case MENU_PLUS:
        open_page(PAGE_PLUS);
        break;
    }
    RESULT = RESULT_NEW_PAGE;
}

static void choose_plus_row(int row)
{
    int save_row = PLUS_FIRST_SAVE;

    for (int slot = 0; slot < 3; slot++) {
        if (gaiden_is_used(slot) && save_row++ == row) {
            gaiden_take_over(slot);
            break;
        }
    }
    RESULT = RESULT_LEAVE;
}

static void press(int step)
{
    switch (MENU->page) {
    case PAGE_PLUS:
        if (!step)
            choose_plus_row(ROW);
        break;
    case PAGE_MENU:
        if (!step)
            choose_menu_row(ROW);
        break;
    default:
        use_tool(ROW, step);
    }
}

static void handle_buttons(void)
{
    int pressed = ~PRESSED & B_ALL, rows = row_count(), first = first_row();

    RESULT = RESULT_DRAW;
    if (pressed & (B_UP | B_DOWN)) {
        int row = ROW + (pressed & B_UP ? -1 : 1);
        ROW = row < first ? rows - 1 : row >= rows ? first : row;
    } else if (pressed & B_BACK) {
        RESULT = RESULT_BACK;
    } else if (pressed & (B_LEFT | B_RIGHT)) {
        press(pressed & B_LEFT ? -1 : 1);
    } else if (pressed & B_OK) {
        press(0);
    }
}

/* Called by hooks_8bit.s.  Returns where the page is; the Z80 side sees it in slot 2 while 69h is in the bank register. */
u32 gaiden_call(int number)
{
    switch (number) {
    case CALL_KEY: handle_buttons(); break;
    case CALL_HERO_JOINED: gaiden_hero_joined(); break;
    case CALL_BUILD_PAGE: build_page(); break;
    case CALL_MORE_THAN_OPTIONS: RESULT = debug_is_open(CLR_GAIDEN) || gaiden_can_plus(); break;
    case CALL_SAVED: gaiden_was_saved(); break;
    case CALL_LOADED: gaiden_was_loaded(); break;
    case CALL_ENDING: clear_set(CLR_GAIDEN); break;
    case CALL_OPEN_PAGE: open_page(ROW); break;
    }
    return PAGE_ADDRESS;
}
