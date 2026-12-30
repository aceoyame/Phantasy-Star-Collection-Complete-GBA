/* ps1_menu.c - Phantasy Star I: the lists behind Options (options, debug, New Game Plus), and Talk in the menu.
 *
 * The window loop is ps1_window.asm.  It calls ps1_call() by writing one of the numbers below to the bank register FFFFh, and finds
 * the picture of the window in work RAM afterwards. */
#include "ps1.h"
#include "dungeon_map.h"
#include "clear.h"
#include "build_kind.h"
#ifdef GENERATIONS
#include "generations.h"
#endif

/* ---- what the Z80 side and this file tell each other: C000 to DFFF is the game's work RAM, this part of it is free ---- */

enum Call {
    CALL_NEW_GAME = 0x60,                                 /* the prologue is over */
    CALL_BUILD_WINDOW = 0x61,
    CALL_KEY = 0x62,                                      /* once a frame while the window is open */
    CALL_SOMEBODY_JOINS = 0x63,
    CALL_STAFF_ROLL = 0x64,
    CALL_MORE_THAN_OPTIONS = 0x65,                        /* is there anything besides the game's own options? */
    CALL_FIELD = 0x66,
    CALL_TEXT_BEGINS = 0x67,                              /* only with Script: Generations, gen_ps1.c */
    CALL_NEXT_LETTER = 0x68,
    CALL_MENU_ROWS = 0x69,                                /* also only then: the row Talk in the game's own menu */
    CALL_TALK = 0x6A                                      /* and it was chosen */
};

#define PAGE   Z8(0xDEA0)                                 /* enum PageNumber */
#define JOINED Z8(0xDEA1)                                 /* low byte of the record of the person who joins */
#define RESULT Z8(0xDEA2)                                 /* enum Result */
#define ROW    Z8(0xDEA3)

enum Result {
    RESULT_STAY = 0,
    RESULT_BACK = 1,
    RESULT_OPTIONS = 2,                                   /* go on to the game's own options */
    RESULT_LEAVE = 3,                                     /* close the menu, too */
    RESULT_DRAW = 0xFF                                    /* draw the window again */
};

/* what the tools are set to */
#define SET_LEVEL  Z8(0xDEA4)
#define SET_PEOPLE Z8(0xDEA5)
#define SET_THING  Z8(0xDEA6)
#define SET_GATE   Z8(0xDEA7)
#define SET_ENEMY  Z8(0xDEA8)
#define HELD_TIME  Z8(0xDEA9)
#define HELD_KEYS  Z8(0xDEAA)
#define DONE       Z8(0xDEAB)                             /* row + 1 of the tool that has just worked */

/* ---- the window: 10 rows of 21 cells, as the game keeps it for its own ---- */

#define BUTTONS    Z8(0xDEAC)                             /* what ps1_hooks.asm tells the game about the buttons */
#define L_WAS_HELD Z8(0xDEAF)
#define MAP_ACTIVE Z8(0xDEB0)
#define MAP_X Z8(0xDEB1)
#define MAP_Y Z8(0xDEB2)
#ifdef GENERATIONS
#define TALK       Z8(0xDEAD)                             /* the talk in the window + 1 */
#define MENU_LAST_ROW Z8(0xC26E)                          /* the game's own: number of the last row of its menu */
enum { LAST_ROW_OF_GAME = 5 };
#define NOTHING_NEW 0xFF                                  /* instead of it: nobody has anything to say */
#define TALK_PAGE  Z8(0xDEAE)
#endif

enum { WINDOW = 0xDCF0, WINDOW_ROWS = 10, WINDOW_WIDTH = 21, TEXT_ROWS = 8, LAST_TEXT_COLUMN = 19 };
enum Tile {
    TILE_BLANK = 0x10C0,
    TILE_DIGITS = 0x10C1,
    TILE_CAPITALS = 0x10CB,
    TILE_LETTERS = 0x10E5,
    TILE_CURSOR = 0x11F0,                                 /* the left edge with the cursor in it */
    TILE_CORNER = 0x11F1,
    TILE_EDGE = 0x11F2,
    TILE_SIDE = 0x11F3,
    MIRRORED = 0x0200,
    UPSIDE_DOWN = 0x0400
};

static void set_cell(int row, int column, int tile)
{
    set_z16(WINDOW + 2 * (WINDOW_WIDTH * row + column), tile);
}

static int letter_tile(int letter)
{
    if (letter >= '0' && letter <= '9')
        return TILE_DIGITS + letter - '0';
    if (letter >= 'A' && letter <= 'Z')
        return TILE_CAPITALS + letter - 'A';
    if (letter >= 'a' && letter <= 'z')
        return TILE_LETTERS + letter - 'a';
#ifdef GENERATIONS
    switch (letter) {
    case '.': return 0x10FF;
    case ':': return 0x11F4;
    case '\'': return 0x11F7;
    case ';':                                              /* the game has no sign for it; this one is nearest */
    case ',': return 0x17F5;                              /* the first quotation mark, turned round */
    case '"': return 0x11F5;
    case '-': return 0x11FA;
    case '!': return 0x11FB;
    case '?': return 0x11F6;
    }
#endif
    return TILE_BLANK;
}

static void draw_frame(void)
{
    enum { RIGHT = WINDOW_WIDTH - 1, BOTTOM = WINDOW_ROWS - 1 };

    for (int row = 0; row < WINDOW_ROWS; row++) {
        int is_edge = row == 0 || row == BOTTOM, flip = row == BOTTOM ? UPSIDE_DOWN : 0;
        set_cell(row, 0, is_edge ? TILE_CORNER | flip : row == ROW + 1 ? TILE_CURSOR : TILE_SIDE);
        for (int column = 1; column < RIGHT; column++)
            set_cell(row, column, is_edge ? TILE_EDGE | flip : TILE_BLANK);
        set_cell(row, RIGHT, (is_edge ? TILE_CORNER | flip : TILE_SIDE) | MIRRORED);
    }
}

static void write_text(int row, int column, const char *text)
{
    while (*text && column <= LAST_TEXT_COLUMN)
        set_cell(row + 1, column++, letter_tile(*text++));
}

/* at the right end of the row */
static void write_number(int row, int value)
{
    int column = LAST_TEXT_COLUMN;

    do {
        set_cell(row + 1, column--, TILE_DIGITS + value % 10);
        value /= 10;
    } while (value);
}

/* ---- pages ---- */

enum PageNumber { PAGE_PLUS = 1, PAGE_MENU, PAGE_TOOLS };
enum MenuRow { MENU_OPTIONS, MENU_DEBUG, MENU_PLUS };
enum ToolRow { TOOL_LEVEL, TOOL_PARTY, TOOL_MESETA, TOOL_RESTORE, TOOL_ITEM, TOOL_GO, TOOL_FIGHT, TOOL_FINISHED, TOOLS };

static const char *const things[] = {
    "nothing",      "Wood Cane",    "Short Sword",   "Iron Sword",    "Psycho Wand",   "Silver Tusk",   "Iron Axe",
    "Titan Sword",  "Ceram Sword",  "Needle Gun",    "Saber Claw",    "Heat Gun",      "Light Saber",   "Laser Gun",
    "Lacon Sword",  "Lacon Axe",    "Leather",       "White Mantle",  "Light Suit",    "Iron Armor",    "Thick Fur",
    "Zircon Mail",  "Diamond Mail", "Lacon Armor",   "Frad Mantle",   "LeatherShield", "Iron Shield",   "Bronze Shield",
    "Ceram Shield", "Animal Glove", "Laser Shield",  "Perseus",       "Lacon Shield",  "Landrover",     "Hovercraft",
    "Ice Digger",   "Cola",         "Burger",        "Flute",         "Flash",         "Escaper",       "Transer",
    "Magic Hat",    "Alsulin",      "Polymeteral",   "Dungeon Key",   "Telepathy",     "Eclipse Torch", "Aeroprism",
    "Laerma",       "Hapsby",       "Roadpass",      "Passport",      "Compass",       "Cake",          "Letter",
    "Lacon Pot",    "Pendant",      "Carbunkle Eye", "Gasclear",      "Crystal",       "Master System", "Miracle Key",
    "Zillion",      "Secret",
};
enum { LAST_THING = sizeof things / sizeof *things - 1 };

/* the ways out of the towns: world, y, x */
enum { GATES = 20 };

static u32 gate_entry(int gate)
{
    return 0x7D64u + 3u * gate;
}

/* The list has more rows now, and not all of them are always there.  Returns how many; rows: what stands in each. */
enum { MENU_MAP = MENU_PLUS + 1, MENU_SCRIPT, MENU_ROWS };

static int menu_rows(u8 rows[MENU_ROWS])
{
    int count = 0;

    rows[count++] = MENU_OPTIONS;
    if (debug_is_open(CLR_PS1))
        rows[count++] = MENU_DEBUG;
    if (ps1_can_plus())
        rows[count++] = MENU_PLUS;
    rows[count++] = MENU_MAP;
#ifdef GENERATIONS
    rows[count++] = MENU_SCRIPT;
#endif
    return count;
}

static int row_count(void)
{
    int rows = 1;

    u8 list[MENU_ROWS];
    if (PAGE == PAGE_MENU)
        return menu_rows(list);
    if (PAGE == PAGE_TOOLS)
        return TOOLS;
    for (int slot = PS1_FIRST_SAVE; slot <= PS1_LAST_SAVE; slot++)
        rows += ps1_is_used(slot);
    return rows;
}

static void write_plus_page(void)
{
    int row = 1;

    write_text(0, 1, "Start at level 1");
    for (int slot = PS1_FIRST_SAVE; slot <= PS1_LAST_SAVE; slot++) {
        if (!ps1_is_used(slot))
            continue;
        write_text(row, 1, "From save    Lv");
        set_cell(row + 1, 11, TILE_DIGITS + slot);
        write_number(row, ps1_saved_level(slot));
        row++;
    }
}

static void write_menu_page(void)
{
    static const char *const names[MENU_ROWS] = { "Options", "Debug", "New Game Plus", "Dungeon Map", "Script" };
    u8 rows[MENU_ROWS];
    int count = menu_rows(rows);

    for (int row = 0; row < count; row++) {
        write_text(row, 1, names[rows[row]]);
        if (rows[row] == MENU_MAP)
            write_text(row, 15, dungeon_map_enabled(1) ? "ON" : "OFF");
    }
#ifdef GENERATIONS
    write_text(count - 1, 9, script_is_new(1) ? GEN_SCRIPT_LABEL_1 : "   Original");
#endif
}

#ifdef GENERATIONS
/* ---- a talk ---- */

/* Writes what somebody says from this row on: his name, then up to six lines.  Returns how many rows it takes; row < 0: only that. */
static int write_talk_page(int number, int row)
{
    char page[PAGE_ROOM];
    int rows = 1, column = 1;

    gen_page(gen1_text(TALK - 1), number, page);
    for (const char *letter = page; *letter; letter++) {
        if (*letter == '\n') {
            rows++;
            column = 2;
        } else if (row >= 0 && column <= LAST_TEXT_COLUMN && row + rows <= TEXT_ROWS) {
            set_cell(row + rows, column++, letter_tile(*letter));
        }
    }
    return rows;
}

/* What was said before stays above it as long as there is room. */
static void write_talk(void)
{
    if (TALK == NOTHING_NEW) {
        write_text(0, 1, "Nothing new to say.");
        return;
    }
    int first = TALK_PAGE, room = TEXT_ROWS - write_talk_page(first, -1), row = 0;

    while (first && (room -= write_talk_page(first - 1, -1)) >= 0)
        first--;
    for (; first <= TALK_PAGE; first++)
        row += write_talk_page(first, row);
}

static void begin_talk(int talk)
{
    TALK = talk + 1;
    TALK_PAGE = 0;
}

/* a button in a talk: the next page, or the end */
static void turn_talk_page(void)
{
    char page[PAGE_ROOM];

    if (TALK == NOTHING_NEW) {
        TALK = 0;
        RESULT = RESULT_BACK;
        return;
    }
    if (gen_page(gen1_text(TALK - 1), TALK_PAGE, page)) {
        TALK_PAGE += 1;
        RESULT = RESULT_DRAW;
        return;
    }
    gen1_heard(TALK - 1);
    TALK = 0;
    PS1_PENDING = 0;
    RESULT = RESULT_LEAVE;
}
#endif

static void write_tools_page(void)
{
    static const char *const worlds[4] = { "Palma", "Motavia", "Dezoris", "" };
    int just_done = DONE - 1;

    write_text(TOOL_LEVEL, 1, just_done == TOOL_LEVEL ? "Level set" : "Level");
    write_number(TOOL_LEVEL, SET_LEVEL);
    write_text(TOOL_PARTY, 1, just_done == TOOL_PARTY ? "Party set" : "Party");
    write_number(TOOL_PARTY, SET_PEOPLE);
    write_text(TOOL_MESETA, 1, "Meseta");
    write_number(TOOL_MESETA, z16(PS1_MESETA));
    write_text(TOOL_RESTORE, 1, just_done == TOOL_RESTORE ? "Party restored" : "Restore party");
    write_text(TOOL_ITEM, 1, just_done == TOOL_ITEM ? "Got" : "Item");
    write_text(TOOL_ITEM, 7, things[SET_THING <= LAST_THING ? SET_THING : 0]);
    write_text(TOOL_GO, 1, "Go to");
    write_text(TOOL_GO, 8, worlds[PS1_ROM(1, gate_entry(SET_GATE)) & 3]);
    write_number(TOOL_GO, SET_GATE + 1);
    write_text(TOOL_FIGHT, 1, "Fight");
    if (PS1_IN_DUNGEON)
        write_text(TOOL_FIGHT, 8, "outside only");
    else
        write_number(TOOL_FIGHT, SET_ENEMY);
    write_text(TOOL_FINISHED, 1, clear_get() & CLR_PS1 ? "Finished" : "Count as finished");
}

static void build_window(void)
{
    if (MAP_ACTIVE) {
        char line[17];
        struct MapPos p = dungeon_map_position(1);
        ROW = WINDOW_ROWS;
        draw_frame();
        write_text(0, 1, "DUNGEON MAP");
        for (int i = 0; i < 6; i++) {
            dungeon_map_line(p, 0, (int)MAP_Y - 3 + i, 16, line);
            write_text(i + 1, 2, line);
        }
        write_text(7, 1, "X You o Visited");
        return;
    }
#ifdef GENERATIONS
    if (TALK) {
        ROW = WINDOW_ROWS;                                /* no cursor */
        draw_frame();
        write_talk();
        return;
    }
#endif
    draw_frame();
    switch (PAGE) {
    case PAGE_PLUS: write_plus_page(); break;
    case PAGE_MENU: write_menu_page(); break;
    default: write_tools_page(); break;
    }
}

static void open_page(int page)
{
    PAGE = page;
    ROW = 0;
    DONE = 0;
}

/* ---- the tools ---- */

/* the next value up or down; behind the last comes the first */
static int turn(int value, int step, int lowest, int highest)
{
    value += step;
    return value > highest ? lowest : value < lowest ? highest : value;
}

static void set_level(int level)
{
    for (int who = 0; who <= PS1_PARTY_LAST && who < PS1_PEOPLE; who++) {
        Z8(PS1_RECORD(who) + S_LEVEL) = level;
        ps1_set_experience(who, level);
        ps1_set_statistics(who);
        ps1_fill_up(who);
    }
}

static void add_person(int who)
{
    static const u8 first_weapon[PS1_PEOPLE] = { 0x02, 0x00, 0x06, 0x01 };
    static const u8 first_armor[PS1_PEOPLE] = { 0x10, 0x00, 0x13, 0x11 };
    u32 record = PS1_RECORD(who);

    if (!Z8(record + S_LEVEL)) {                          /* he has not joined yet */
        Z8(record + S_LEVEL) = 1;
        Z8(record + S_WORN) = first_weapon[who];
        Z8(record + S_WORN + 1) = first_armor[who];
        Z8(record + S_WORN + 2) = 0;
        set_z16(record + S_EXPERIENCE, 0);
    }
    Z8(record + S_ALIVE) = 1;
    if (Z8(record + S_LEVEL) == 1)
        ps1_bring_along(who);
    ps1_set_statistics(who);
    ps1_fill_up(who);
}

static void set_party(int people)
{
    for (int who = 0; who < PS1_PEOPLE; who++) {
        if (who < people)
            add_person(who);
        else
            Z8(PS1_RECORD(who) + S_ALIVE) = 0;
    }
    PS1_PARTY_LAST = people - 1;
}

static void restore_party(void)
{
    for (int who = 0; who <= PS1_PARTY_LAST && who < PS1_PEOPLE; who++) {
        Z8(PS1_RECORD(who) + S_ALIVE) = 1;
        ps1_fill_up(who);
    }
}

/* As the game's routine 7B1Ah does it for a step through a town gate. */
static void go_to_gate(int gate)
{
    u32 entry = gate_entry(gate);
    int y = PS1_ROM(1, entry + 1) * 16, x = ((PS1_ROM(1, entry + 2) - 8) & 127) * 16;
    int line = (y & 255) - 0x60, page = y >> 8;           /* a page of the map is only C0h lines high */

    if (line < 0 || line >= 0xC0) {
        line -= 0x40;
        page--;
    }
    y = (line & 255) | (page & 7) << 8;

    PS1_PART = 8;
    PS1_WORLD = PS1_NEXT_WORLD = PS1_ROM(1, entry);
    set_z16(PS1_Y, y);
    set_z16(PS1_NEXT_Y, y);
    set_z16(PS1_X, x);
    set_z16(PS1_NEXT_X, x);
    PS1_VEHICLE = 0;
    PS1_IN_DUNGEON = 0;
}

/* The battle itself starts in the field, see CALL_START_BATTLE. */
static void ask_for_battle(int enemy)
{
    PS1_CHOSEN_ENEMY = enemy;
    PS1_PENDING = PS1_PENDING_BATTLE;
}

static void start_battle(void)
{
    PS1_PENDING = 0;
    Z8(0xC29D) = 0xFF;                                    /* as a battle that the game itself begins */
    PS1_ENEMY = PS1_CHOSEN_ENEMY;
    PS1_PART = 12;
    set_z16(PS1_Y, z16(PS1_NEXT_Y));
    set_z16(PS1_X, z16(PS1_NEXT_X));
}

/* step: -1 or 1 = left or right, 0 = the button */
static void use_tool(int tool, int step)
{
    int has_worked = !step;

    switch (tool) {
    case TOOL_LEVEL:
        if (step)
            SET_LEVEL = turn(SET_LEVEL, step, 1, PS1_HIGHEST_LEVEL);
        else
            set_level(SET_LEVEL);
        break;
    case TOOL_PARTY:
        if (step)
            SET_PEOPLE = turn(SET_PEOPLE, step, 1, PS1_PEOPLE);
        else
            set_party(SET_PEOPLE);
        break;
    case TOOL_MESETA: {
        int meseta = z16(PS1_MESETA) + (step < 0 ? -10000 : 10000);
        set_z16(PS1_MESETA, meseta < 0 ? 0 : meseta > 0xFFFF ? 0xFFFF : meseta);
        has_worked = 0;
        break;
    }
    case TOOL_RESTORE:
        if (!step)
            restore_party();
        break;
    case TOOL_ITEM:
        if (step)
            SET_THING = turn(SET_THING, step, 1, LAST_THING);
        else if (PS1_THINGS < PS1_BAG_PLACES)
            PS1_THING(PS1_THINGS++) = SET_THING;
        else
            has_worked = 0;
        break;
    case TOOL_GO:
        if (step) {
            SET_GATE = turn(SET_GATE, step, 0, GATES - 1);
        } else {
            go_to_gate(SET_GATE);
            RESULT = RESULT_LEAVE;
        }
        break;
    case TOOL_FIGHT:
        if (PS1_IN_DUNGEON)
            return;
        if (step) {
            SET_ENEMY = turn(SET_ENEMY, step, 1, PS1_ENEMIES);
        } else {
            ask_for_battle(SET_ENEMY);
            RESULT = RESULT_LEAVE;
        }
        break;
    case TOOL_FINISHED:
        if (!step)
            clear_set(CLR_PS1);
        break;
    }
    if (has_worked)
        DONE = tool + 1;
}

/* ---- the buttons ---- */

enum Buttons { B_UP = 0x01, B_DOWN = 0x02, B_LEFT = 0x04, B_RIGHT = 0x08, B_BACK = 0x10, B_OK = 0x20, B_ALL = 0x3F };
enum { B_DIRECTIONS = B_UP | B_DOWN | B_LEFT | B_RIGHT };

static void choose_menu_row(int row)
{
    u8 rows[MENU_ROWS];
    menu_rows(rows);
    row = rows[row];
    switch (row) {
#ifdef GENERATIONS
    case MENU_SCRIPT:
        script_set(1, !script_is_new(1));
        break;
#endif
    case MENU_MAP:
        dungeon_map_toggle(1);
        break;
    case MENU_OPTIONS:
        RESULT = RESULT_OPTIONS;
        return;
    case MENU_DEBUG:
        open_page(PAGE_TOOLS);
        SET_LEVEL = Z8(PS1_RECORD(0) + S_LEVEL);
        SET_PEOPLE = PS1_PARTY_LAST + 1;
        if (!SET_THING || SET_THING > LAST_THING)
            SET_THING = 1;
        if (SET_GATE >= GATES)
            SET_GATE = 0;
        if (!SET_ENEMY || SET_ENEMY > PS1_ENEMIES)
            SET_ENEMY = 1;
        break;
    case MENU_PLUS:
        open_page(PAGE_PLUS);
        break;
    }
    RESULT = RESULT_DRAW;
}

static void choose_plus_row(int row)
{
    int save_row = 1;

    for (int slot = PS1_FIRST_SAVE; slot <= PS1_LAST_SAVE; slot++) {
        if (ps1_is_used(slot) && save_row++ == row) {
            ps1_take_over(slot);
            break;
        }
    }
    PS1_PENDING = 0;
    RESULT = RESULT_LEAVE;
}

static void press(int step)
{
    if (PAGE == PAGE_TOOLS) {
        RESULT = RESULT_DRAW;
        DONE = 0;
        use_tool(ROW, step);
#ifdef GENERATIONS
    } else if (step && PAGE == PAGE_MENU && ROW == row_count() - 1) {
        choose_menu_row(ROW);                             /* left and right change Script, too */
#endif
    } else if (!step) {
        if (PAGE == PAGE_PLUS)
            choose_plus_row(ROW);
        else
            choose_menu_row(ROW);
    }
}

/* the buttons that count in this frame: new ones, and directions that are held */
static int read_buttons(void)
{
    enum { REPEAT_AFTER = 24, REPEAT_EVERY = 4 };
    int held = PS1_HELD & B_ALL, pressed = PS1_PRESSED & B_ALL;

    if (held && held == HELD_KEYS) {
        if (HELD_TIME < REPEAT_AFTER) {
            HELD_TIME += 1;
        } else {
            HELD_TIME = REPEAT_AFTER - REPEAT_EVERY;
            pressed |= held & B_DIRECTIONS;
        }
    } else {
        HELD_TIME = 0;
    }
    HELD_KEYS = held;
    return pressed;
}

static void handle_buttons(void)
{
    int pressed = read_buttons();

    RESULT = RESULT_STAY;
    if (MAP_ACTIVE) {
        int l = !!(hw_keys() & K_L);
        if ((l && !L_WAS_HELD) || pressed & B_BACK) {
            MAP_ACTIVE = 0;
            RESULT = RESULT_LEAVE;
        } else if (pressed & (B_UP | B_DOWN | B_OK)) {
            if (pressed & B_OK) MAP_Y = dungeon_map_position(1).y;
            else if ((pressed & B_UP) && MAP_Y > 0) MAP_Y--;
            else if ((pressed & B_DOWN) && MAP_Y < 15) MAP_Y++;
            RESULT = RESULT_DRAW;
        }
        L_WAS_HELD = l;
        return;
    }
#ifdef GENERATIONS
    if (TALK) {
        if (pressed & (B_OK | B_BACK))
            turn_talk_page();
        return;
    }
#endif
    if (pressed & (B_UP | B_DOWN)) {
        ROW = turn(ROW, pressed & B_UP ? -1 : 1, 0, row_count() - 1);
        RESULT = RESULT_DRAW;
    } else if (pressed & B_BACK) {
        int is_offer = PAGE == PAGE_PLUS && PS1_PENDING == PS1_PENDING_OFFER;
        if (is_offer)
            PS1_PENDING = 0;
        RESULT = is_offer ? RESULT_LEAVE : RESULT_BACK;
#ifdef GENERATIONS
        if (MENU_LAST_ROW != LAST_ROW_OF_GAME + script_is_new(1))      /* Script was changed: the menu behind it has another length now */
            RESULT = RESULT_LEAVE;
#endif
    } else if (pressed & (B_LEFT | B_RIGHT)) {
        press(pressed & B_LEFT ? -1 : 1);
    } else if (pressed & B_OK) {
        press(0);
    }
}

/* Once a frame on the map.  A scene, or a talk after L, opens the menu by itself as the offer of New Game Plus does. */
static void __attribute__((section(".text.map_extra"),noinline)) field_frame(void)
{
    int l_is_held = (hw_keys() & K_L) != 0, is_pressed = l_is_held && !L_WAS_HELD;

    L_WAS_HELD = l_is_held;
    BUTTONS = PS1_HELD;
    if (PS1_PART == 11) {
        if (dungeon_map_enabled(1)) {
            struct MapPos p = dungeon_map_position(1);
            dungeon_map_visit(p);
            if (is_pressed) {
                MAP_Y = p.y;
                MAP_ACTIVE = 1;
                BUTTONS = 0;
            }
        }
        return;
    }
    if (PS1_PENDING == PS1_PENDING_BATTLE) {
        start_battle();
        BUTTONS = 0;
    }
#ifdef GENERATIONS
    else if (!PS1_PENDING && script_is_new(1)) {
        int talk = gen1_find(TALK_AUTO);
        if (talk < 0 && is_pressed)
            talk = gen1_talk();
        if (talk >= 0) {
            begin_talk(talk);
            PS1_PENDING = PS1_PENDING_OFFER;
        }
    }
#endif
    if (PS1_PENDING == PS1_PENDING_OFFER)
        BUTTONS = B_BACK;
}

#ifdef GENERATIONS
/* ---- Talk in the game's own menu: Stats, Magic, Items, Search, Save, Options ---- */

/* RESULT = 1: there is the row, and here are the last two lines of the window, nine cells each. */
static IN_SECTION(".menu_1") void write_menu_rows(void)
{
    enum { WIDTH = 9, LOWER = UPSIDE_DOWN };
    static const u16 cells[2 * WIDTH] = {
        TILE_SIDE, TILE_CAPITALS + 'T' - 'A', TILE_LETTERS, TILE_LETTERS + 'l' - 'a', TILE_LETTERS + 'k' - 'a',
        TILE_BLANK, TILE_BLANK, TILE_BLANK, TILE_SIDE | MIRRORED,
        TILE_CORNER | LOWER, TILE_EDGE | LOWER, TILE_EDGE | LOWER, TILE_EDGE | LOWER, TILE_EDGE | LOWER,
        TILE_EDGE | LOWER, TILE_EDGE | LOWER, TILE_EDGE | LOWER, TILE_CORNER | LOWER | MIRRORED,
    };

    RESULT = script_is_new(1);
    MENU_LAST_ROW = LAST_ROW_OF_GAME + RESULT;
    for (int i = 0; i < 2 * WIDTH; i++)
        set_z16(WINDOW + 2 * i, cells[i]);
}

static IN_SECTION(".menu_1") void talk_from_menu(void)
{
    int talk = gen1_talk();

    begin_talk(talk >= 0 ? talk : NOTHING_NEW - 1);
}
#endif

/* Called by hooks_8bit.s. */
void ps1_call(int number)
{
    switch (number) {
    case CALL_NEW_GAME:
        MAP_ACTIVE = L_WAS_HELD = 0;
#ifdef GENERATIONS
        gen1_forget();
        TALK = 0;
#endif
        if (ps1_can_plus())
            PS1_PENDING = PS1_PENDING_OFFER;
        break;
    case CALL_BUILD_WINDOW: build_window(); break;
    case CALL_KEY: handle_buttons(); break;
    case CALL_SOMEBODY_JOINS: ps1_bring_along(JOINED >> 4 & 3); break;
    case CALL_STAFF_ROLL: clear_set(CLR_PS1); break;
    case CALL_MORE_THAN_OPTIONS:
        RESULT = 1;
#ifdef GENERATIONS
        TALK = 0;
#endif
        ROW = 0;
        DONE = 0;
        HELD_KEYS = B_ALL;
        break;
    case CALL_FIELD: field_frame(); break;
#ifdef GENERATIONS
    case CALL_TEXT_BEGINS: gen1_text_begins(); break;
    case CALL_NEXT_LETTER: gen1_next_letter(); break;
    case CALL_MENU_ROWS: write_menu_rows(); break;
    case CALL_TALK: talk_from_menu(); break;
#endif
    }
}
