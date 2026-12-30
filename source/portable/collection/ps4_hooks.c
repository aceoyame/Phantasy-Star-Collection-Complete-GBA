/* ps4_hooks.c - Phantasy Star IV: DEBUG and OPTIONS in the window that L opens, the offer of New Game Plus, the end of the game, and
 * the start of what the tools have asked for.  See hooks.h.
 *
 * The window has two rows more.  The game's own program draws it and moves its cursor. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "menu_layer.h"
#include "ps4_game.h"

/* in ingame/ps4_menu.c */
u32 ps4_field_buttons(u32 pressed);
int ps4_offer(void);
int ps4_first(void);
int ps4_debug_list(const char *title, const void *old_table, int old_count, int selected);
int ps4_debug_back(const char *title, const void *old_table, int old_count, int tool);
void ps4_ending(void);
enum { OPEN_DEBUG_LIST = 4 };                 /* ps4_first() */

struct Ps4Wish ps4_wish;

/* ---- places of the original program to go on at ---- */

enum {
    WINDOW_CLOSES = 0x59302,
    WINDOW_IS_DRAWN_AGAIN = 0x592E6,
    FIELD_ROUTINE_CHANGED = 0x5600C,          /* the field stops: another routine is wanted */
    GO_TO_MAP = 0x45EC6,                      /* everything is known about the next map: the picture fades out */
    BOSS_BATTLE = 0x5A608,
    TAKE_FORMATION = 0x7EBA,                  /* D0 = number of a group of enemies */
};

/* ---- the window with SAVE ---- */

/* A0 = its rows: 67h = the box for the cursor, FB = next line, FF = end, A = 1 */
static void window_text(void)
{
    static const char *const rows[] = { "SAVE", "MESSAGE", "BTL SPD", "BUTTONS", "DEBUG", "OPTIONS" };
    enum { BOX = 0x67, NEXT_LINE = 0xFB, END = 0xFF };
    u8 *out = md.extra_ram;

    for (unsigned row = 0; row < sizeof rows / sizeof *rows; row++) {
        *out++ = BOX;
        *out++ = 0;
        for (const char *letter = rows[row]; *letter; letter++)
            *out++ = *letter == ' ' ? 0 : *letter - 'A' + 1;
        *out++ = NEXT_LINE;
        *out++ = NEXT_LINE;
    }
    out[-2] = END;
    A0 = MD_EXTRA_RAM;
}

enum { NEW_LINES = 4 };                       /* two for each of the two new rows */

/* D1 = the line of the name at the lower edge */
static void window_name(void)
{
    D1W += NEW_LINES;
}

/* D0 = number of the last row */
static void window_rows(void)
{
    D0W = 5;
}

/* The window has room for two rows more. */
void ps4_window_into_cartridge(void)
{
    enum { WINDOW_HEIGHT = 0x69401 };

    CARTRIDGE8(WINDOW_HEIGHT) = M68K_BYTE(original_cartridge(), WINDOW_HEIGHT) + NEW_LINES;
}

/* The list of tools, up to one that needs the field, or to its end */
static void debug_list(int tool)                /* -1: it opens; else it comes back after this tool */
{
    u8 before[PARTY_PLACES];
    int row = 0;

    for (int i = 0; i < PARTY_PLACES; i++)
        before[i] = PARTY(i);
    row = tool < 0 ? ps4_debug_list("DEBUG", 0, 0, 0) : ps4_debug_back("DEBUG", 0, 0, tool);
    while (row >= 0 && !ps4_run_tool(row))
        row = ps4_debug_back("DEBUG", 0, 0, row);
    if (row >= 0 && ps4_wish.kind >= WISH_BATTLE)
        ps4_wish.row = row + 1;
    for (int i = 0; i < PARTY_PLACES; i++)
        if (before[i] != PARTY(i) && ps4_wish.kind == WISH_NOTHING)
            ps4_wish_for_this_map();            /* others walk behind the leader now */
}

static void window_choice(void)
{
    enum { DEBUG = 4, OPTIONS = 5 };

    if (WINDOW_ROW == DEBUG) {
        if (ps4_first() == OPEN_DEBUG_LIST)
            debug_list(-1);
        go_on_at(WINDOW_CLOSES);
    } else if (WINDOW_ROW == OPTIONS) {
        ps4_options_page();
        go_on_at(WINDOW_IS_DRAWN_AGAIN);
    }
    ps4_page_clear();
}

/* ---- the field ---- */

static void go_to_map(const struct Ps4Wish *wish)
{
    G16(0xEC2A) = FIELD_MAP;                  /* the one before */
    FIELD_MAP = wish->number;
    START_X = wish->x;
    START_Y = wish->y;
    START_FACING = wish->facing;
    START_ALIGNMENT = 0;
    VEHICLE_NUMBER = 0;
    go_on_at(GO_TO_MAP);
}

static void begin_battle(const struct Ps4Wish *wish)
{
    enum { NO_BOSS = 0xFF, ENEMIES_OF_THE_MAP = 2 };

    ps4_wish.battle_runs = 1;
    VEHICLE_NUMBER = wish->vehicle;
    if (wish->kind == WISH_BOSS) {
        BOSS_NUMBER = wish->number;
        A7 += 4;                              /* the routine of the field does not come back */
        go_on_at(BOSS_BATTLE);
    } else {
        BOSS_NUMBER = NO_BOSS;
        BATTLE_KIND = ENEMIES_OF_THE_MAP;
        FIELD_ROUTINE = ROUTINE_BATTLE;
        go_on_at(FIELD_ROUTINE_CHANGED);
    }
}

#define BUTTONS_PRESSED G8(0xEF03)

static void field_buttons(void) { BUTTONS_PRESSED = ps4_field_buttons(BUTTONS_PRESSED); }

/* Once a frame while Chaz stands still: the game wants to know whether a button was pressed. */
static void field(void)
{
    struct Ps4Wish wish = ps4_wish;

    if (wish.kind != WISH_NOTHING) {
        ps4_wish.kind = WISH_NOTHING;
        if (wish.kind == WISH_MAP)
            go_to_map(&wish);
        else
            begin_battle(&wish);
    } else if (wish.event) {
        ps4_wish.event = 0;
        EVENT_NUMBER = wish.event - 1;
        FIELD_ROUTINE = ROUTINE_EVENT;
        go_on_at(FIELD_ROUTINE_CHANGED);
    } else if (wish.row) {
        ps4_wish.row = 0;
        debug_list(wish.row - 1);
        ps4_page_clear();
    } else if (ps4_offer()) {
        ps4_first();
        ps4_page_clear();
    }
}

/* A map is loaded.  After a battle of the tools the party may be another one, or it was in a vehicle. */
static void map_is_loaded(void)
{
    enum { AFTER_BATTLE = 1 };

    if (ps4_wish.battle_runs && MAP_LOAD_FLAGS & AFTER_BATTLE) {
        ps4_wish_for_this_map();
        START_X = ps4_wish.x;
        START_Y = ps4_wish.y;
        START_FACING = START_ALIGNMENT = 0;
        ps4_wish.kind = WISH_NOTHING;
        VEHICLE_NUMBER = 0;
        MAP_LOAD_FLAGS = 0;
    } else if (ps4_wish.battle_runs) {
        ps4_wish.row = 0;                     /* the battle was lost, and this is another game */
    }
    ps4_wish.battle_runs = 0;
    ps4_close_cut_chests();
}

/* ---- battles of the tools ---- */

/* Which group of enemies?  Some maps have none. */
static void enemies_of_map(void)
{
    enum { GROUPS_OF_MAPS = 0x8050, NONE = 0xFF, GROUPS = 3 * 128 };

    if (ps4_wish.battle_runs && P4ROM(GROUPS_OF_MAPS + FIELD_MAP) == NONE) {
        D0W = RANDOM_LINE % GROUPS;
        go_on_at(TAKE_FORMATION);
    }
}

/* FORMATION() is ready.  A battle of the tools leaves no thing behind, and perhaps they want one enemy alone, in the middle. */
static void enemies_are_known(void)
{
    enum { MIDDLE = 0x14, END = 0xFF };

    if (!ps4_wish.battle_runs)
        return;
    FORMATION(FORMATION_ITEM_CHANCE) = 0;
    if (!ps4_wish.enemy || BOSS_NUMBER != 0xFF)
        return;
    for (int i = FORMATION_ESCAPE; i < FORMATION_SIZE; i++)
        FORMATION(i) = 0;
    FORMATION(FORMATION_COUNT) = FORMATION(FORMATION_ALIVE) = 1;
    FORMATION(FORMATION_ENEMIES) = ps4_wish.enemy - 1;
    FORMATION(FORMATION_ENEMIES + 1) = MIDDLE;
    FORMATION(FORMATION_ENEMIES + 2) = END;
}

/* D0 = number of the picture behind the battle.  Maps without enemies have none. */
static void background(void)
{
    enum { PICTURES = 0x20, ZIO_FORT = 0x0B };

    if (ps4_wish.battle_runs && D0W >= PICTURES)
        D0W = ZIO_FORT;
}

const struct Hook ps4_hooks[] = {
    { PS4_WINDOW_TEXT, window_text },
    { PS4_WINDOW_NAME, window_name },
    { PS4_WINDOW_ROWS, window_rows },
    { PS4_WINDOW_CHOICE, window_choice, WAITS },
    { PS4_FIELD_BUTTONS, field_buttons },
    { PS4_VEHICLE_BUTTONS, field_buttons },
    { PS4_FIELD, field, WAITS },
    { PS4_LOAD_MAP, map_is_loaded },
    { PS4_ENEMIES_OF_MAP, enemies_of_map },
    { PS4_ENEMIES, enemies_are_known },
    { PS4_BACKGROUND, background },
    { PS4_ENDING, ps4_ending },
    { 0, 0 },
};
