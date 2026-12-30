/* ps4_menu.c - Phantasy Star IV: the offer of New Game Plus, the DEBUG list and the descriptions of the options.  hooks_ps4.s
 * leads the game's own menus here.  The PARTY page of the list: ps4_party.c, ps4_levels.c. */
#include "ps4.h"
#include "dungeon_map.h"
#include "ps4_ui.h"
#include "ui.h"
#include "clear.h"
#include "build_kind.h"

/* ---- New Game Plus ---- */

/* Lets the player choose the finished save whose party goes on.  Returns 1 if one was taken over. */
static int new_game_plus(void)
{
    char names[P4_SAVES][30];
    struct Ps4Row rows[P4_SAVES];
    int slots[P4_SAVES], count = 0;

    for (int slot = 0; slot < P4_SAVES; slot++) {
        if (!ps4_is_used(slot))
            continue;
        char *out = fmt_str(names[count], "SAVE ");
        *out++ = '1' + slot;
        out = fmt_str(out, "  LV ");
        out = fmt_dec(out, ps4_saved_level(slot), 2);
        fmt_dec(out, ps4_saved_meseta(slot), 8);
        rows[count].name = names[count];
        rows[count].help1 = HELP("Its levels, skills, items");
        rows[count].help2 = HELP("and Meseta carry over.");
        slots[count++] = slot;
    }

    if (!count) {
        ps4_say("No valid save.", 0);
        return 0;
    }
    int choice = ps4_list("WHICH SAVE?", rows, count, 0);
    if (choice < 0 || choice >= count)
        return 0;
    if (!ps4_is_used(slots[choice])) {
        ps4_say("Save damaged.", 0);
        return 0;
    }
    ps4_take_over(slots[choice]);
    ps4_say(HELP("Your party is ready."), HELP("Enjoy New Game Plus!"));
    return 1;
}

/* Called once a frame while Chaz stands still and no scene runs: 1 = open the menu, there is something to offer. */
int ps4_offer(void)
{
    if (P4_PLUS(P4_PLUS_WANTED) == 2) return 1;
    if (P4_PLUS(P4_PLUS_MARK) == 'N' || P4_PLUS(P4_PLUS_ASKED) == 1 || !ps4_can_plus())
        return 0;
    P4_PLUS(P4_PLUS_ASKED) = 1;
    P4_PLUS(P4_PLUS_WANTED) = 1;
    return 1;
}

int ps4_want(void)
{
    return P4_PLUS(P4_PLUS_WANTED);
}

static void show_offer(void)
{
    static const struct Ps4Row answers[] = {
        { "YES", HELP("Start with the party from"), HELP("one of your saves.") },
        { "NO", HELP("Start at level 1, as in"), HELP("the original game.") },
    };

    if (ps4_list("NEW GAME PLUS?", answers, 2, 0) == 0 && new_game_plus())
        return;
    ps4_say(HELP("Later: START, then DEBUG,"), HELP("before your first battle."));
}

/* ---- the buttons on a map ---- */

/* START opens the window with SAVE, DEBUG and OPTIONS, R opens the bag, techniques and equipment, and L the DUNGEON MAP.  On the Mega
 * Drive the first two are the buttons START and A; L and R both stand for A everywhere else in the game.
 * pressed: the buttons that were not held in the frame before, in the Mega Drive's form.  Returns what the game shall see. */
u32 ps4_field_buttons(u32 pressed)
{
    enum { MD_START = 0x80, CAMP = 0x40, LETTERS = 0x70 };       /* A, B and C, in the order that the player has chosen */
    u32 keys = hw_keys() & (K_A | K_B | K_L | K_R | K_START);

    if (dungeon_map_enabled(4) && dungeon_map_is_dungeon(4)) {
        dungeon_map_visit(dungeon_map_position(4));
        if (pressed & LETTERS && keys == K_L) {
            P4_PLUS(P4_PLUS_WANTED) = 2;
            return MD_START;
        }
    } else if (pressed & LETTERS && keys == K_L) {
        return 0;
    }
    if (pressed & MD_START) return MD_START;
    if (pressed & LETTERS && keys == K_R) return CAMP;
    return pressed;
}

/* ---- the DEBUG row of the window of L ---- */

enum { CLOSE_MENU = -1, OPEN_DEBUG_LIST = 4 };

/* Called when the page behind this row opens. */
int ps4_first(void)
{
    if (P4_PLUS(P4_PLUS_WANTED)) {
        int map = P4_PLUS(P4_PLUS_WANTED) == 2;
        P4_PLUS(P4_PLUS_WANTED) = 0;
        if (map) dungeon_map_show4();
        else show_offer();
        return CLOSE_MENU;
    }
    if (debug_is_open(CLR_PS4))
        return OPEN_DEBUG_LIST;
    ps4_say(HELP("Finish the game once to"), HELP("open this menu."));
    return CLOSE_MENU;
}

/* The list is a short one with two lists behind it.  The numbers of the tools are those of the game's own table; its battle tools no
 * longer make a team of their own (install.py). */
enum { TOOL_INFO, TOOL_WARP, TOOL_ENEMY, TOOL_THING, TOOL_RANDOM_BATTLE = 5, TOOL_BOSS = 7, TOOL_VEHICLE, TOOL_STORY };
enum { ROW_PARTY, ROW_BATTLE, ROW_TRAVEL, ROW_THING, ROW_STORY, ROW_MUSIC, ROW_NEW_GAME_PLUS, ROW_FINISHED, ROW_COUNT };

static const struct Ps4Row top_rows[ROW_COUNT] = {
    { "PARTY", HELP("Who is in the party, and"), HELP("at which level.") },
    { "BATTLE", HELP("Any enemy or boss, with"), HELP("your party.") },
    { "TRAVEL", HELP("Go to any map, or see"), HELP("where you are.") },
    { "ITEMS", HELP("Put any item of the game"), HELP("into your bag.") },
    { "STORY", HELP("Story flags, chests and"), HELP("story events.") },
    { "MUSIC", HELP("Listen to all the music"), HELP("of the game.") },
    { "NEW GAME PLUS", HELP("Start with the party from"), HELP("one of your saves.") },
    { "COUNT AS FINISHED", HELP("Unlocks New Game Plus as"), HELP("if you had seen the end.") },
};

static const struct Ps4Row battle_rows[] = {
    { "ANY ENEMY", HELP("Pick one of all the"), HELP("enemies and fight it.") },
    { "BOSS", HELP("Pick a boss of the story"), HELP("and fight it again.") },
    { "VEHICLE", HELP("Fight in the Landmaster,"), HELP("Ice Digger or Hydrofoil.") },
    { "RANDOM", HELP("Any fight, chosen by"), HELP("chance.") },
};
static const u8 battle_tools[] = { TOOL_ENEMY, TOOL_BOSS, TOOL_VEHICLE, TOOL_RANDOM_BATTLE };

static const struct Ps4Row travel_rows[] = {
    { "WARP", HELP("Takes you to any town,"), HELP("dungeon or room.") },
    { "WHERE AM I", HELP("Map number, position and"), HELP("objects on this map.") },
};
static const u8 travel_tools[] = { TOOL_WARP, TOOL_INFO };

/* A second list, opened at the row of `tool`.  Returns the chosen tool, or -1. */
static int second_list(int battle, int tool)
{
    const u8 *tools = battle ? battle_tools : travel_tools;
    int count = battle ? (int)sizeof battle_tools : (int)sizeof travel_tools, row = 0;

    for (int i = 0; i < count; i++)
        if (tools[i] == tool)
            row = i;
    row = ps4_list(battle ? "BATTLE" : "TRAVEL", battle ? battle_rows : travel_rows, count, row);
    return row < 0 ? -1 : tools[row];
}

#ifndef PORTABLE
/* As the game's Telepipe does it: the map is loaded when the menu has closed.  (The game has a second flag, 02028F64, which its own WARP
 * list set as well.  With it a planet's map was entered at the free spot nearest its middle, whatever x and y said.) */
void ps4_go_to_map(int map, int x, int y, int facing)
{
    enum { MAP = 0xEC28, MAP_BEFORE = 0xEC2A, START_FACING = 0xEC44, START_ALIGNMENT = 0xEC46, START_X = 0xEC48, START_Y = 0xEC4A,
           LOAD_FLAGS = 0xEC4E, LEAVE_THE_MENU = 0x02028F67 };

    p4_set_ram16(MAP_BEFORE, p4_ram16(MAP));
    p4_set_ram16(MAP, map);
    p4_set_ram16(START_FACING, facing);
    p4_set_ram16(START_ALIGNMENT, 0);
    p4_set_ram16(P4_VEHICLE, 0);
    p4_set_ram16(START_X, x);
    p4_set_ram16(START_Y, y);
    P4RAM(LOAD_FLAGS) &= ~8;
    R8(LEAVE_THE_MENU) = 1;
}

void ps4_stop_music(void);                                /* hooks_ps4.s */
void ps4_start_music(int number);

void ps4_play_music(int number)
{
    ps4_stop_music();
    ps4_start_music(number);
}
#endif

/* Those who walk behind the leader are only made anew when a map is loaded.  After a change of the party, leaving the lists loads
 * this map again in place.  (The portable version does it in ps4_hooks.c.) */
static void load_this_map_again(const u8 *before)
{
#ifndef PORTABLE
    enum { MAP = 0xEC28, LEADER_X = 0xC030, LEADER_Y = 0xC034, START_FACING = 0xEC44 };
    int changed = 0;

    for (int i = 0; i < P4_PARTY_PLACES; i++)
        changed |= before[i] != P4RAM(P4_PARTY + i);
    if (changed)
        ps4_go_to_map(p4_ram16(MAP), p4_ram16(LEADER_X) >> 3, p4_ram16(LEADER_Y) >> 3, p4_ram16(START_FACING));
#else
    (void)before;
#endif
}

/* The first list, at row `chosen`.  Returns the tool to start, or -1. */
static int first_list(const char *title, int chosen)
{
    struct Ps4Row rows[ROW_COUNT];
    u8 number[ROW_COUNT], party[P4_PARTY_PLACES];

    for (int i = 0; i < P4_PARTY_PLACES; i++)
        party[i] = P4RAM(P4_PARTY + i);

    for (;;) {
        int count = 0, selected = 0;
        for (int row = 0; row < ROW_COUNT; row++) {
            if (row == ROW_NEW_GAME_PLUS && !ps4_can_plus())
                continue;
            if (row == ROW_FINISHED && (clear_get() & CLR_PS4))
                continue;
            if (row == chosen)
                selected = count;
            rows[count] = top_rows[row];
            number[count++] = row;
        }

        selected = ps4_list(title, rows, count, selected);
        if (selected < 0) {
            load_this_map_again(party);
            return -1;
        }
        chosen = number[selected];
        int tool = -1;
        switch (chosen) {
        case ROW_PARTY: ps4_party_page(); break;
        case ROW_BATTLE: tool = second_list(1, -1); break;
        case ROW_TRAVEL:
            while ((tool = second_list(0, tool)) == TOOL_WARP)
                if (ps4_warp())
                    return -1;
            break;
        case ROW_THING: return TOOL_THING;
        case ROW_STORY: return TOOL_STORY;
        case ROW_MUSIC: ps4_music_test(); break;
        case ROW_NEW_GAME_PLUS:
            if (new_game_plus())
                return -1;
            break;
        default:
            clear_set(CLR_PS4);
            ps4_say(HELP("The next new game offers"), HELP("New Game Plus."));
            chosen = ROW_PARTY;
        }
        if (tool >= 0)
            return tool;
    }
}

/* Replaces the game's list of tools when it opens.  The parameters are those of the game's own list: title, table and number of
 * its rows, first chosen row.  Returns the tool to start (0-9), or -1. */
int ps4_debug_list(const char *title, const void *old_table, int old_count, int selected)
{
    (void)old_table, (void)old_count, (void)selected;
    return first_list(title, ROW_PARTY);
}

/* The same when the list comes back after a tool: the last parameter is the number of that tool. */
int ps4_debug_back(const char *title, const void *old_table, int old_count, int tool)
{
    int battle = tool == TOOL_ENEMY || tool == TOOL_BOSS || tool == TOOL_VEHICLE || tool == TOOL_RANDOM_BATTLE;

    (void)old_table, (void)old_count;
    if (battle || tool == TOOL_INFO) {
        int next = second_list(battle, tool);
        if (next == TOOL_WARP) {
            if (ps4_warp())
                return -1;
            next = -1;
        }
        if (next >= 0)
            return next;
    }
    return first_list(title, tool == TOOL_THING ? ROW_THING : tool == TOOL_STORY ? ROW_STORY : battle ? ROW_BATTLE : ROW_TRAVEL);
}

/* ---- the OPTIONS page ---- */

/* Called when the options page starts to draw itself, which it does after every change; row = the chosen option. */
void ps4_option_help(int row)
{
    static const char *const help[7][2] = {
        { HELP("Fixes mistakes of the"), HELP("original game.") },
        { HELP("Experience from battles,"), HELP("times 1 to 4.") },
        { HELP("Meseta from battles,"), HELP("times 1 to 4.") },
        { HELP("Sets how strong enemies"), HELP("are: HP, attack, defense.") },
        { HELP("Puts cut items back into"), HELP("three empty chests.") },
        { HELP("RYUKA and Telepipe let"), HELP("you pick a town on a map.") },
        { HELP("English or Japanese names"), HELP("in the whole game.") },
    };

    if ((unsigned)row < 7)
        ps4_draw_help(help[row][0], help[row][1]);
}

/* the ending has been reached */
void ps4_ending(void)
{
    clear_set(CLR_PS4);
}

#ifndef PORTABLE
int __attribute__((section(".text.map_extra"))) ps4_options_map_choice(void)
{
    int selected = 0;

    for (;;) {
        struct Ps4Row rows[] = {
            { "GAME OPTIONS", "Existing game settings.", 0 },
            { dungeon_map_enabled(4) ? "DUNGEON MAP: ON" : "DUNGEON MAP: OFF", "L in a dungeon: shows", "where you have been." },
        };
        selected = ps4_list("OPTIONS", rows, 2, selected);
        if (selected <= 0) return selected == 0;
        dungeon_map_toggle(4);
    }
}
#endif
