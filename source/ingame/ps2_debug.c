/* ps2_debug.c - Phantasy Star II: the debug menu.  Battles and changes of place are requested from the game, which then does
 * them in its own way. */
#include "ui.h"
#include "clear.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "ps2_places.h"
#include "ps2_sfx.h"

/* ---- places ---- */

#define HERO_X (G16(0xE40A) & 0xFFF0)                     /* where the hero stands, in dots */
#define HERO_Y (G16(0xE40E) & 0xFFF0)

static void go_to(int place, int y, int x)
{
    PLACE = place;
    PLACE_Y = y;
    PLACE_X = x;
    NEW_PLACE = 0xFFFF;
}

static void go_to_row(int row)
{
    ON_JET_SCOOTER = 0;
    go_to(ps2_places[row].number, ps2_places[row].y, ps2_places[row].x);
}

void p2_reload(void)
{
    go_to(PLACE, HERO_Y, HERO_X);
}

/* the row of a place in the list, -1 if it is not in it */
static int find_place(int number)
{
    for (int row = 0; row < PS2_PLACES; row++)
        if (ps2_places[row].number == number)
            return row;
    return -1;
}

void p2_go(int place)
{
    go_to_row(find_place(place));
}

static void write_place(int row, char *out)
{
    fmt_str(out, ps2_places[row].name);
}

static int warp(void)
{
    int here = find_place(PLACE);
    int row = ui_pick(4, 0, 22, 14, PS2_PLACES, here < 0 ? 0 : here, write_place);

    if (row < 0)
        return 0;
    go_to_row(row);
    return 1;
}

/* ---- battles ---- */

static int start_battle(int number)
{
    FIGHT_NUMBER = number;
    GAME_PART = PART_BATTLE;
    return 1;
}

/* "1F ARMADIL 2 MOSQUITO 1" */
static void write_group(int row, char *out)
{
    u32 group = P2_FORM(row + 1);

    out = fmt_hex(out, row + 1, 2);
    for (int half = 0; half < 2; half++, group += 2) {
        if (!P2ROM(group))
            break;
        *out++ = ' ';
        out = p2_name(out, P2_FOE(P2ROM(group)), 8);
        *out++ = ' ';
        *out++ = '0' + P2ROM(group + 1);
    }
    *out = 0;
}

static int fight_any_enemy(void)
{
    int row = ui_pick(1, 0, 28, 14, P2_FORMS, remembered.enemy, write_group);

    if (row < 0)
        return 0;
    remembered.enemy = row;
    return start_battle(row + 1);
}

static int fight_boss(void)
{
    static const char *const names[] = { "NEIFIRST", "ARMY EYE", "DARK FORCE", "MOTHER BRAIN" };
    int boss = ui_list(6, 3, 18, names, 4, 0);

    return boss < 0 ? 0 : start_battle(P2_STORY_FIGHT + boss);
}

/* The game counts steps up to the next battle; this is one step before it. */
static int random_battle(void)
{
    if (!LOCAL_ENEMIES1 && !LOCAL_ENEMIES2) {
        ui_say("No enemies live here.", 0);
        return 0;
    }
    STEPS = 0x7F8;
    ui_say("Take a step.", 0);
    return 1;
}

/* ---- people and things ---- */

static void write_item(int row, char *out)
{
    out = fmt_hex(out, row + 1, 2);
    *out++ = ' ';
    p2_item(row + 1, out);
}

static void give_any_item(void)
{
    char name[24];
    int row = ui_pick(2, 0, 18, 14, ITEM_MASK, remembered.thing, write_item);

    if (row < 0)
        return;
    remembered.thing = row;
    int who = p2_who("Who gets it?");
    if (who < 0)
        return;
    p2_item(row + 1, name);
    ui_say(name, p2_give(who, row + 1) ? "is in the bag now." : "does not fit: 16 things.");
}

static void restore_party(void)
{
    for (int who = 0; who < PEOPLE; who++) {
        u32 person = PERSON(who);
        G16(person + P_STATUS) = 0;
        G16(person + P_HP) = G16(person + P_MAX_HP);
        G16(person + P_TP) = G16(person + P_MAX_TP);
    }
    ui_say("Everyone is well again.", 0);
}

/* head, right hand, left hand, body, feet */
static const u8 best_things[PEOPLE][WORN_PLACES] = {
    { 0x27, 0x6C, 0x6C, 0x3C, 0x46 }, { 0x1F, 0x63, 0x63, 0x2F, 0x42 }, { 0x26, 0x7A, 0x7A, 0x3D, 0x46 },
    { 0x28, 0x73, 0x52, 0x3E, 0x44 }, { 0x26, 0x68, 0x54, 0x35, 0x46 }, { 0x1E, 0x6D, 0x55, 0x3B, 0x43 },
    { 0x27, 0x68, 0x54, 0x3D, 0x46 }, { 0x1E, 0x69, 0x55, 0x3E, 0x44 },
};

static void set_levels(void)
{
    static const char *const levels[] = { "LEVEL 10", "LEVEL 20", "LEVEL 30", "LEVEL 40", "LEVEL 50" };
    static const char *const equipment[] = { "KEEP EQUIPMENT", "BEST EQUIPMENT" };

    int level = ui_list(8, 2, 14, levels, 5, 2);
    if (level < 0)
        return;
    int best = ui_list(8, 10, 20, equipment, 2, 1);
    if (best < 0)
        return;
    for (int who = 0; who < PEOPLE; who++)
        p2_set_level(who, 10 * (level + 1), best ? best_things[who] : 0);
    ui_say("All eight are ready.", 0);
}

static void set_party(const int comes_along[PEOPLE])
{
    int count = 0;

    for (int who = 0; who < PEOPLE; who++)
        if (comes_along[who])
            PARTY(count++) = who;
    for (int place = count; place < 5; place++)
        PARTY(place) = 0;
    PARTY_LAST = count - 1;
    PARTY_CHANGED = 0;
    p2_reload();
}

static int choose_party(void)
{
    int comes_along[PEOPLE], count = 0, chosen = NEI;

    for (int who = 0; who < PEOPLE; who++)
        comes_along[who] = 0;
    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++) {
        comes_along[PARTY(place) & 7] = 1;
        count++;
    }

    ui_window(8, 1, 14, PEOPLE + 2);
    for (int who = 0; who < PEOPLE; who++) {
        char name[8];
        p2_member(who, name);
        ui_text(12, 2 + who, name);
    }
    ui_help(UI_HELP("A puts in or takes out,"), UI_HELP("START takes this party."));
    for (;;) {
        for (int who = 0; who < PEOPLE; who++) {
            ui_cursor(9, 2 + who, who == chosen);
            ui_text(17, 2 + who, comes_along[who] ? "IN" : "  ");
        }
        u32 key = ui_next_key();
        ui_beep(0);
        if (key & K_UP) {
            chosen = (chosen + PEOPLE - 1) % PEOPLE;
        } else if (key & K_DOWN) {
            chosen = (chosen + 1) % PEOPLE;
        } else if (key & K_B) {
            return 0;
        } else if (key & K_START) {
            set_party(comes_along);
            return 1;
        } else if (key & K_A && chosen != HERO) {
            if (comes_along[chosen]) {
                comes_along[chosen] = 0;
                count--;
            } else if (count < BIGGEST_PARTY) {
                comes_along[chosen] = 1;
                count++;
            }
        }
    }
}

/* ---- information ---- */

enum { INFO_NAME_COLUMN = 3, INFO_VALUE_COLUMN = 14 };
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
    char value[32], *out;
    int here = find_place(PLACE);

    ui_window(1, 0, 28, 15);
    info_row = 1;

    out = fmt_hex(value, PLACE, 2);
    *out++ = ' ';
    fmt_str(out, here < 0 ? "" : ps2_places[here].name);
    out[13] = 0;                                          /* longer names would leave the window */
    info_line("PLACE", value);
    info_numbers("X Y", HERO_X >> 4, " ", HERO_Y >> 4);
    info_numbers("MESETA", (u32)MESETA_HIGH << 16 | MESETA_LOW, 0, 0);
    fmt_hex(value, EVENT, 4);
    info_line("EVENT", value);
    info_numbers("JOINED", PEOPLE_JOINED, 0, 0);
    info_numbers("STEPS", STEPS, 0, 0);
    out = fmt_hex(value, LOCAL_ENEMIES1, 4);
    *out++ = ' ';
    fmt_hex(out, LOCAL_ENEMIES2, 4);
    info_line("GROUP", value);

    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++) {
        u32 person = PERSON(PARTY(place));
        char name[8];
        p2_member(PARTY(place), name);
        out = fmt_dec(fmt_str(value, "L"), G16(person + P_LEVEL), 2);
        out = fmt_dec(fmt_str(out, " "), G16(person + P_HP), 3);
        fmt_dec(fmt_str(out, "/"), G16(person + P_MAX_HP), 1);
        info_line(name, value);
    }
    ui_say("Press a button.", 0);
}

/* ---- story flags: C700 to C7BF ---- */

enum { FLAGS_START = 0xC700, FLAGS_COUNT = 0xC0 };

/* "C710 00" */
static void write_flag(int flag, char *out)
{
    out = fmt_hex(out, FLAGS_START + flag, 4);
    *out++ = ' ';
    fmt_hex(out, G8(FLAGS_START + flag), 2);
}

static void change_flag(int flag)
{
    char line[24];

    for (;;) {
        write_flag(flag, line);
        ui_help(line, UI_HELP("LEFT RIGHT 1, UP DOWN 16"));
        u32 key = ui_next_key();
        int value = G8(FLAGS_START + flag);
        if (key & K_RIGHT)
            value += 1;
        else if (key & K_LEFT)
            value -= 1;
        else if (key & K_UP)
            value += 16;
        else if (key & K_DOWN)
            value -= 16;
        else if (key & K_CLOSE)
            return;
        G8(FLAGS_START + flag) = value;
    }
}

static void story_flags(void)
{
    int flag = 0;

    while ((flag = ui_pick(9, 0, 14, 14, FLAGS_COUNT, flag, write_flag)) >= 0) {
        change_flag(flag);
        ui_restore(0, 16, 30, 4);
    }
}

/* ---- sound test ---- */

static const char *const songs[] = { "PHANTASY", "RESTORATION", "SILENT ZONE", "PLEASURE", "EXCITING TOWN", "SECRET WAYS",
                                     "ADVANCED", "MYSTERY", "VIOLATION", "UNDER", "STEP UP", "BRACKY NEWS", "MY HOME",
                                     "PRESSURE", "DREAM", "POWER", "EXCLAIM", "RISE OR FALL", "PLACE OF DEATH", "MOVEMENT",
                                     "OVER", "MOVEMENT VER.2", "NEVER DREAM" };
enum { SONGS = sizeof songs / sizeof *songs, FIRST_SONG = 0x81 };

static void write_sound(int row, char *out)
{
    fmt_str(out, row < SONGS ? songs[row] : ps2_effects[row - SONGS]);
}

static void sound_test(void)
{
    int row = 0, song_before = SONG_PLAYING;

    while ((row = ui_pick(3, 0, 24, 14, SONGS + PS2_EFFECTS, row, write_sound)) >= 0)
        SOUND_NUMBER = row < SONGS ? FIRST_SONG + row : PS2_FIRST_EFFECT + row - SONGS;
    if (song_before >= FIRST_SONG && song_before < FIRST_SONG + SONGS)
        SOUND_NUMBER = song_before;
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
    TOOL_FLAGS,
    TOOL_NEI,
    TOOL_SOUND,
    TOOL_FINISHED,
    TOOLS
};

static const struct UiRow tools[TOOLS] = {
    [TOOL_INFO] = { "FIELD INFO", UI_HELP("Place, position, steps and"), UI_HELP("the state of the party.") },
    [TOOL_WARP] = { "WARP ANYWHERE", UI_HELP("Takes you to any place of"), UI_HELP("the game.") },
    [TOOL_ENEMY] = { "FIGHT ANY ENEMY", UI_HELP("Pick one of 251 groups of"), UI_HELP("enemies and fight it.") },
    [TOOL_ITEM] = { "GIVE ANY ITEM", UI_HELP("Gives any item of the game"), UI_HELP("to a person you choose.") },
    [TOOL_RESTORE] = { "RESTORE PARTY", UI_HELP("Heals everybody and fills"), UI_HELP("up TP.") },
    [TOOL_RANDOM_BATTLE] = { "RANDOM BATTLE", UI_HELP("Your next step starts a"), UI_HELP("battle of this area.") },
    [TOOL_LEVELS] = { "LEVELS", UI_HELP("Everybody gets level 10 to"), UI_HELP("50 and the best things.") },
    [TOOL_PARTY] = { "CHOOSE PARTY", UI_HELP("Decide who comes along, up"), UI_HELP("to four people.") },
    [TOOL_BOSS] = { "BOSS BATTLES", UI_HELP("Neifirst, Army Eye, Dark"), UI_HELP("Force or Mother Brain.") },
    [TOOL_FLAGS] = { "STORY FLAGS", UI_HELP("See and change what the"), UI_HELP("story remembers.") },
    [TOOL_NEI] = { "NEI ROUTE", UI_HELP("Every step of the way to"), UI_HELP("save Nei.") },
    [TOOL_SOUND] = { "SOUND TEST", UI_HELP("Listen to all music and"), UI_HELP("sound effects.") },
    [TOOL_FINISHED] = { "COUNT AS FINISHED", UI_HELP("Unlocks New Game Plus as if"), UI_HELP("you had seen the end.") },
};

/* Returns 1 if the START menu has to close because the game goes on somewhere else. */
int ps2_debug(void)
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
        case TOOL_FLAGS: story_flags(); break;
        case TOOL_NEI: leave = nei_debug(); break;
        case TOOL_SOUND: sound_test(); break;
        case TOOL_FINISHED:
            clear_set(CLR_PS2);
            ui_say(UI_HELP("The next new game offers"), UI_HELP("New Game Plus."));
            break;
        }
        if (leave)
            return 1;
    }
}
