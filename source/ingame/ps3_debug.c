/* ps3_debug.c - Phantasy Star III: the debug menu.  Everything goes through the game's own requests (change of map, battle,
 * vehicle, next generation), so the game does the loading itself. */
#include "ui.h"
#include "clear.h"
#include "ps3.h"
#include "ps3_places.h"

/* ---- places ---- */

static void go_to(int map, int x, int y, int view_x, int view_y)
{
    NEXT_MAP = map;
    NEXT_X = x;
    NEXT_Y = y;
    NEXT_VIEW_X = view_x;
    NEXT_VIEW_Y = view_y;
    REQUESTS_FIELD |= REQUEST_MAP;
}

/* Loads the map again.  The hero stays, and so does the part of it that is on the screen. */
static void reload_map(void)
{
    u32 hero = PERSON3(HERO3);
    int x = G16(hero + Q_X), y = G16(hero + Q_Y);
    int view_x = (x - (s16)G16(hero + Q_SCREEN_X)) >> 5, view_y = (y - (s16)G16(hero + Q_SCREEN_Y)) >> 5;

    go_to(MAP3, x, y, view_x < 0 ? 0 : view_x, view_y < 0 ? 0 : view_y);
}

/* the row of a map in the list, -1 if it is not in it */
static int find_place(int map)
{
    for (int row = 0; row < PS3_PLACES; row++)
        if (ps3_places[row].map == map)
            return row;
    return -1;
}

static void write_place(int row, char *out)
{
    fmt_str(out, ps3_places[row].name);
}

static int warp(void)
{
    int here = find_place(MAP3);
    int row = ui_pick(3, 0, 22, 14, PS3_PLACES, here < 0 ? remembered.place : here, write_place);

    if (row < 0)
        return 0;
    remembered.place = row;
    const struct Ps3Place *place = &ps3_places[row];
    go_to(place->map, place->x, place->y, place->view_x, place->view_y);
    return 1;
}

/* ---- battles ---- */

static int random_battle(void)
{
    REQUESTS_FIELD |= REQUEST_BATTLE;
    return 1;
}

static void write_enemy(int row, char *out)
{
    p3_enemy(row, out);
}

static int fight_any_enemy(void)
{
    static const char *const counts[] = { "ONE", "TWO", "THREE" };
    int row = ui_pick(3, 0, 18, 14, P3_SMALL_ENEMIES + P3_LARGE_ENEMIES, remembered.enemy, write_enemy);

    if (row < 0)
        return 0;
    remembered.enemy = row;
    int is_large = row >= P3_SMALL_ENEMIES, number = is_large ? row - P3_SMALL_ENEMIES : row;
    int count = ui_list(21, 0, 9, counts, is_large ? 2 : 3, 0);
    if (count < 0) {
        ui_restore(21, 0, 9, 6);
        return 0;
    }
    CHOSEN_ENEMY = CHOSEN_MARK | (is_large ? CHOSEN_LARGE : 0) | (u32)number << 4 | (u32)(count + 1);
    return random_battle();
}

/* hooks_ps2_ps3.s: PSIII has filled in the enemies of a battle.  If the debug menu asked for others, they take their place. */
void ps3_enemies(void)
{
    u32 chosen = CHOSEN_ENEMY;

    if ((chosen & 0xFFFF0000u) != CHOSEN_MARK)
        return;
    CHOSEN_ENEMY = 0;
    int number = chosen >> 4 & 255, count = chosen & 15, first = chosen & CHOSEN_LARGE ? 4 : 0;
    for (int i = 0; i < 8; i++)
        ENEMY_GROUP(i) = 0;
    ENEMY_GROUP(first) = number;
    ENEMY_GROUP(first + 1) = count == 2 ? 1 : count;
    if (count == 2) {                                     /* two of a kind stand as two groups of one */
        ENEMY_GROUP(first + 2) = number;
        ENEMY_GROUP(first + 3) = 1;
    }
    REGISTER_D0 = count;                                  /* the game counts them there */
}

/* the fixed battles of the story */
static int fight_boss(void)
{
    static const char *const names[] = { "LYLE", "KING OF CILLE", "SARI", "SIREN", "LUNE", "RULAKIR" };

    ui_help(UI_HELP("Rulakir leads to the"), UI_HELP("last battle of the game."));
    int boss = ui_list(5, 3, 18, names, 6, 0);
    if (boss < 0)
        return 0;
    STORY_BATTLE = 16 * boss;
    REQUESTS_BATTLE |= REQUEST_STORY_BATTLE;
    return random_battle();
}

/* ---- people and things ---- */

static int choose_person(const char *question)
{
    char names[PEOPLE3][8];
    const char *lines[PEOPLE3];
    int count = PARTY3_LAST + 1;

    if (count > PEOPLE3)
        count = PEOPLE3;
    for (int place = 0; place < count; place++) {
        p3_member(place, names[place]);
        lines[place] = names[place];
    }
    ui_help(question, 0);
    int place = ui_list(20, 0, 10, lines, count, 0);
    ui_restore(20, 0, 10, 8);
    return place;
}

static void give_any_item(void)
{
    enum { ITEMS3 = 173 };
    char name[16];
    int item = ui_pick(2, 0, 17, 14, ITEMS3, remembered.thing, p3_item);

    if (item < 0)
        return;
    remembered.thing = item;
    int place = choose_person("Who gets it?");
    if (place < 0)
        return;
    p3_item(item, name);
    ui_say(name, p3_give(place, item) ? "is in the bag now." : "does not fit: 15 things.");
}

static void restore_party(void)
{
    for (int place = 0; place < PEOPLE3; place++) {
        u32 person = PERSON3(place);
        G8(person + Q_STATE) &= ~STATE_POISONED;
        G16(person + Q_HP) = G16(person + Q_MAX_HP);
        G16(person + Q_TP) = G16(person + Q_MAX_TP);
    }
    ui_say("Everyone is well again.", 0);
}

static void set_levels(void)
{
    static const char *const levels[] = { "LEVEL 10", "LEVEL 20", "LEVEL 30", "LEVEL 40" };
    static const char *const equipment[] = { "KEEP EQUIPMENT", "BEST EQUIPMENT" };

    int level = ui_list(8, 2, 14, levels, 4, 1);
    if (level < 0)
        return;
    int best = ui_list(8, 9, 20, equipment, 2, 1);
    if (best < 0)
        return;
    for (int place = 0; place < PEOPLE3; place++)
        p3_set_level(place, 10 * (level + 1), best);
    ui_say("All five are ready.", "Levels only go up.");
}

/* The five people of a generation have fixed places, so the party is "everybody up to this one". */
static int choose_party(void)
{
    char names[PEOPLE3][8];
    const char *lines[PEOPLE3];

    for (int place = 0; place < PEOPLE3; place++) {
        p3_member(place, names[place]);
        lines[place] = names[place];
    }
    ui_help(UI_HELP("Choose the last one who"), UI_HELP("comes along."));
    int last = ui_list(9, 3, 11, lines, PEOPLE3, PARTY3_LAST >= PEOPLE3 ? PEOPLE3 - 1 : PARTY3_LAST);
    if (last < 0)
        return 0;
    PARTY3_LAST = last;
    reload_map();
    return 1;
}

static int change_vehicle(void)
{
    static const char *const names[] = { "AQUASKIMMER", "SUBMERSIBLE", "AEROJET", "BACK TO WREN" };
    int vehicle = ui_list(6, 3, 18, names, 4, 0);

    if (vehicle < 0)
        return 0;
    VEHICLE = 2 * vehicle;
    REQUESTS_STORY |= REQUEST_VEHICLE;
    return 1;
}

/* ---- story ---- */

enum { STORY_FLAGS = 256 };

/* "BF10 00" */
static void write_flag(int flag, char *out)
{
    out = fmt_hex(out, 0xBF00 + flag, 4);
    *out++ = ' ';
    fmt_hex(out, STORY_FLAG(flag), 2);
}

static void change_flag(int flag)
{
    char line[24];

    for (;;) {
        write_flag(flag, line);
        ui_help(line, UI_HELP("LEFT RIGHT 1, A 00 or FF"));
        u32 key = ui_next_key();
        if (key & K_RIGHT)
            STORY_FLAG(flag) += 1;
        else if (key & K_LEFT)
            STORY_FLAG(flag) -= 1;
        else if (key & K_A)
            STORY_FLAG(flag) = STORY_FLAG(flag) ? 0 : 0xFF;
        else if (key & (K_B | K_START))
            return;
    }
}

static void story_flags(void)
{
    int flag = 0;

    while ((flag = ui_pick(9, 0, 14, 14, STORY_FLAGS, flag, write_flag)) >= 0) {
        change_flag(flag);
        ui_restore(0, 16, 30, 4);
    }
}

static int story_controls(void)
{
    static const char *const names[] = { "STORY OF AYN", "STORY OF NIAL", "STORY OF SEAN", "STORY OF CRYS",
                                         "STORY OF ADAN", "STORY OF ARON", "STORY FLAGS" };
    enum { FLAGS_ROW = 6 };
    int row = ui_list(5, 3, 19, names, 7, 0);

    if (row < 0)
        return 0;
    if (row == FLAGS_ROW) {
        ui_restore(0, 0, 30, 20);
        story_flags();
        return 0;
    }
    if (!ui_ask(UI_HELP("Leave this story and"), UI_HELP("start the chosen one?")))
        return 0;
    NEXT_GENERATION = row + 1;
    REQUESTS_STORY |= REQUEST_GENERATION;
    return 1;
}

/* ---- information ---- */

enum { INFO_NAME_COLUMN = 3, INFO_VALUE_COLUMN = 13 };
static int info_row;

static void info_line(const char *name, const char *value)
{
    ui_text(INFO_NAME_COLUMN, info_row, name);
    ui_text(INFO_VALUE_COLUMN, info_row++, value);
}

static void info_numbers(const char *name, u32 first, const char *between, u32 second)
{
    char value[24], *out = fmt_dec(value, first, 1);

    if (between)
        fmt_dec(fmt_str(out, between), second, 1);
    info_line(name, value);
}

static void field_info(void)
{
    static const char *const heroes[] = { "RHYS", "AYN", "NIAL", "SEAN", "CRYS", "ADAN", "ARON" };
    char value[40], *out;
    int here = find_place(MAP3);

    ui_window(1, 0, 28, 15);
    info_row = 1;

    out = fmt_dec(value, MAP3, 1);
    if (here >= 0) {
        *out++ = ' ';
        fmt_str(out, ps3_places[here].name);
        out[12] = 0;                                      /* longer names would leave the window */
    }
    info_line("PLACE", value);
    info_numbers("X Y", G16(PERSON3(HERO3) + Q_X), " ", G16(PERSON3(HERO3) + Q_Y));
    info_numbers("MESETA", (u32)MESETA3_HIGH << 16 | MESETA3_LOW, 0, 0);
    info_line("STORY", GENERATION < 7 ? heroes[GENERATION] : "?");
    info_numbers("STEPS", STEPS3, 0, 0);

    for (int place = 0; place <= PARTY3_LAST && place < PEOPLE3; place++) {
        u32 person = PERSON3(place);
        char name[8];
        p3_member(place, name);
        out = fmt_dec(fmt_str(value, "L"), G8(person + Q_LEVEL), 2);
        out = fmt_dec(fmt_str(out, " "), G16(person + Q_HP), 3);
        fmt_dec(fmt_str(out, "/"), G16(person + Q_MAX_HP), 1);
        info_line(name, value);
    }
    ui_say("Press a button.", 0);
}

/* ---- sound test ---- */

static void write_song(int row, char *out)
{
    fmt_dec(fmt_str(out, "SONG "), row + 1, 2);
}

/* The map is loaded again afterwards, because that brings its own music back. */
static int sound_test(void)
{
    enum { SONGS = 42, FIRST_SONG = 0x81 };
    int row = 0, has_played = 0;

    while ((row = ui_pick(8, 0, 14, 14, SONGS, row, write_song)) >= 0) {
        PLAY3(FIRST_SONG + row);
        has_played = 1;
    }
    if (has_played)
        reload_map();
    return has_played;
}

/* ---- the menu ---- */

enum Tool {
    TOOL_INFO,
    TOOL_WARP,
    TOOL_ENEMY,
    TOOL_ITEM,
    TOOL_RESTORE,
    TOOL_RANDOM_BATTLE,
    TOOL_LEVELS,
    TOOL_PARTY,
    TOOL_BOSS,
    TOOL_VEHICLE,
    TOOL_STORY,
    TOOL_SOUND,
    TOOL_FINISHED,
    TOOLS
};

static const struct UiRow tools[TOOLS] = {
    [TOOL_INFO] = { "FIELD INFO", UI_HELP("Place, position, steps and"), UI_HELP("the state of the party.") },
    [TOOL_WARP] = { "WARP ANYWHERE", UI_HELP("Takes you to any place of"), UI_HELP("the game.") },
    [TOOL_ENEMY] = { "FIGHT ANY ENEMY", UI_HELP("Pick one of 171 enemies"), UI_HELP("and fight it right here.") },
    [TOOL_ITEM] = { "GIVE ANY ITEM", UI_HELP("Gives any item of the game"), UI_HELP("to a person you choose.") },
    [TOOL_RESTORE] = { "RESTORE PARTY", UI_HELP("Heals everybody and fills"), UI_HELP("up TP.") },
    [TOOL_RANDOM_BATTLE] = { "RANDOM BATTLE", UI_HELP("Starts a battle of this"), UI_HELP("area right now.") },
    [TOOL_LEVELS] = { "LEVELS", UI_HELP("Everybody gets level 10 to"), UI_HELP("40 and the best things.") },
    [TOOL_PARTY] = { "CHOOSE PARTY", UI_HELP("Decide how many of the five"), UI_HELP("come along.") },
    [TOOL_BOSS] = { "BOSS BATTLES", UI_HELP("Fight one of six bosses of"), UI_HELP("the story.") },
    [TOOL_VEHICLE] = { "WREN'S VEHICLES", UI_HELP("Wren turns into a ship, a"), UI_HELP("submarine or a plane.") },
    [TOOL_STORY] = { "STORY CONTROLS", UI_HELP("Start the story of another"), UI_HELP("hero, or change its flags.") },
    [TOOL_SOUND] = { "SOUND TEST", UI_HELP("Listen to all music of the"), UI_HELP("game.") },
    [TOOL_FINISHED] = { "COUNT AS FINISHED", UI_HELP("Unlocks New Game Plus as if"), UI_HELP("you had seen the end.") },
};

/* Returns 1 if the START menu has to close because the game goes on somewhere else. */
int ps3_debug(void)
{
    int tool = 0;

    for (;;) {
        ui_restore(0, 0, 30, 20);
        tool = ui_menu(1, 1, 22, tools, TOOLS, tool);
        if (tool < 0)
            return 0;
        ui_restore(0, 0, 30, 20);

        int leave = 0;
        switch (tool) {
        case TOOL_INFO: field_info(); break;
        case TOOL_WARP: leave = warp(); break;
        case TOOL_ENEMY: leave = fight_any_enemy(); break;
        case TOOL_ITEM: give_any_item(); break;
        case TOOL_RESTORE: restore_party(); break;
        case TOOL_RANDOM_BATTLE: leave = random_battle(); break;
        case TOOL_LEVELS: set_levels(); break;
        case TOOL_PARTY: leave = choose_party(); break;
        case TOOL_BOSS: leave = fight_boss(); break;
        case TOOL_VEHICLE: leave = change_vehicle(); break;
        case TOOL_STORY: leave = story_controls(); break;
        case TOOL_SOUND: leave = sound_test(); break;
        case TOOL_FINISHED:
            clear_set(CLR_PS3);
            ui_say(UI_HELP("The next new game offers"), UI_HELP("New Game Plus."));
            break;
        }
        if (leave)
            return 1;
    }
}
