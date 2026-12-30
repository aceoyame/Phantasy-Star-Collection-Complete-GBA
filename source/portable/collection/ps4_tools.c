/* ps4_tools.c - Phantasy Star IV: the tools of the DEBUG list.
 *
 * In the GBA version they are ARM code of the game itself.  These here do the same with the original program: they change its variables, or
 * leave a wish that ps4_hooks.c fulfils when the menu is closed.  The names of maps, flags, events and bosses are in the ROM of the
 * collection, those of enemies and things in the original cartridge. */
#include <string.h>
#include "../megadrive/megadrive.h"
#include "megadrive_games.h"
#include "ps4_game.h"
#include "ps4_page.h"
#include "ps4_ui.h"
#include "ui.h"

enum { TOOL_INFO, TOOL_WARP, TOOL_ENEMY, TOOL_THING, TOOL_RANDOM_BATTLE = 5, TOOL_BOSS = 7, TOOL_VEHICLE, TOOL_STORY };    /* 4 and 6: ps4_party.c */

/* Tables of 32 bit addresses of names in the ROM of the collection */
enum { NAMES_OF_MAPS = 0x0888C0C8, NAMES_OF_STORY_FLAGS = 0x0888C74C, NAMES_OF_CHESTS = 0x0888CB4C, NAMES_OF_OTHER_FLAGS = 0x0888CF4C,
       NAMES_OF_EVENTS = 0x0888B948, BOSSES = 0x0888B688 };
enum { MAPS = 417, FLAGS = 256, EVENTS = 160, BOSS_COUNT = 27, ENEMIES = 153 };
enum { LONGEST_LIST = MAPS, NAME_ROOM = 23 };             /* a row of a list has room for 22 letters */

static struct Ps4Row rows[LONGEST_LIST];
static char names[LONGEST_LIST][NAME_ROOM];
static int numbers[LONGEST_LIST];

/* ---- names ---- */

static void copy_name(char *out, const char *name)
{
    strncpy(out, name, NAME_ROOM - 1);
    out[NAME_ROOM - 1] = 0;
}

static const char *name_in_rom(u32 table, int number)
{
    return (const char *)MEM(R32(table + 4 * number));
}

/* A name of the original cartridge: name number n of a row of names that end with FE or FF. */
static void name_in_cartridge(u32 list, int number, char *out)
{
    enum { END = 0xFE, HYPHEN = 0x31 };
    int length = 0;

    while (number)
        number -= P4ROM(list++) >= END;
    for (int code; (code = P4ROM(list++)) < END && length < NAME_ROOM - 1;)
        out[length++] = code >= 1 && code <= 26 ? 'A' + code - 1 : code >= 27 && code <= 36 ? '0' + code - 27 : code == HYPHEN ? '-' : ' ';
    out[length] = 0;
}

static void name_enemy(int number, char *out)
{
    name_in_cartridge(0x280D42, number, out);
}

static void name_thing(int number, char *out)
{
    name_in_cartridge(0x2AAFB4, number - 1, out);
}

/* One more row: "41 NAME". */
static void add_row(int *count, int number, const char *name, const char *help1, const char *help2)
{
    char *end = fmt_hex(names[*count], number, 2);

    *end++ = ' ';
    strncpy(end, name, names[*count] + NAME_ROOM - 1 - end);
    names[*count][NAME_ROOM - 1] = 0;
    rows[*count] = (struct Ps4Row){ names[*count], help1, help2 };
    numbers[(*count)++] = number;
}

/* ---- maps ---- */

struct Arrival {
    int x, y, facing;
};

/* Where an event begins: map, x and y in dots, 16 bits each, and the direction. */
enum { EVENT_PLACES = 0x0888BBC8, NO_MAP = 0xFFFF };

static struct Arrival place_of_event(int event)
{
    u32 place = EVENT_PLACES + 8 * event;

    return (struct Arrival){ R16(place + 2) >> 3, R16(place + 4) >> 3, 4 * R8(place + 6) };
}

static void wish_for_map(int map, struct Arrival place, int event)
{
    ps4_wish.kind = WISH_MAP;
    ps4_wish.number = map;
    ps4_wish.x = place.x;
    ps4_wish.y = place.y;
    ps4_wish.facing = place.facing;
    ps4_wish.event = event;
}

void ps4_wish_for_this_map(void)
{
    wish_for_map(FIELD_MAP, (struct Arrival){ CHAZ_X >> 3, CHAZ_Y >> 3, 0 }, 0);
}

void ps4_go_to_map(int map, int x, int y, int facing)
{
    wish_for_map(map, (struct Arrival){ x, y, facing }, 0);
}

/* ---- battles ---- */

static int fight(int enemy, int vehicle)
{
    ps4_wish.kind = WISH_BATTLE;
    ps4_wish.enemy = enemy;
    ps4_wish.vehicle = vehicle;
    return 1;
}

static int choose_enemy(void)
{
    int count = 0;
    char name[NAME_ROOM];

    for (int enemy = 0; enemy < ENEMIES; enemy++) {
        name_enemy(enemy, name);
        add_row(&count, enemy, name, "Fights your party as it is.", 0);
    }
    return ps4_list("ALL ENEMIES", rows, count, 0);
}

static int fight_any_enemy(void)
{
    int enemy = choose_enemy();

    return enemy >= 0 && fight(enemy + 1, 0);
}

static int fight_boss(void)
{
    int count = 0;

    for (int boss = 0; boss < BOSS_COUNT; boss++)
        add_row(&count, boss, (const char *)MEM(R32(BOSSES + 12 * boss)) + 4, "Fights your party as it is.", 0);    /* "F02 NAME" */
    int row = ps4_list("ALL BOSSES", rows, count, 0);
    if (row < 0)
        return 0;
    ps4_wish.kind = WISH_BOSS;
    ps4_wish.number = row;
    ps4_wish.vehicle = 0;
    return 1;
}

static int fight_in_vehicle(void)
{
    static const struct Ps4Row vehicles[] = {
        { "LANDMASTER", "The Land Rover of the", "deserts of Motavia." },
        { "ICE DIGGER", "Digs through the snow of", "Dezolis." },
        { "HYDROFOIL", "Goes over water.", 0 },
    };
    int vehicle = ps4_list("VEHICLE", vehicles, 3, 0);

    if (vehicle < 0)
        return 0;
    int enemy = choose_enemy();
    return enemy >= 0 && fight(enemy + 1, vehicle + 1);
}

/* ---- things ---- */

static int give_thing(void)
{
    int count = 0, row = 0;
    char name[NAME_ROOM];

    for (int thing = 1; thing <= P4_LAST_THING; thing++) {
        name_thing(thing, name);
        add_row(&count, thing, name, "Puts one of them into", "your bag.");
    }
    while ((row = ps4_list("ALL ITEMS", rows, count, row)) >= 0) {
        int place = 0;
        while (place < P4_BAG_PLACES && P4RAM(P4_BAG + place))
            place++;
        if (place == P4_BAG_PLACES) {
            ps4_say("Your bag is full.", 0);
        } else {
            P4RAM(P4_BAG + place) = numbers[row];
            ps4_say("Now it is in your bag.", 0);
        }
    }
    return 0;
}

/* ---- information ---- */

static void info_line(int *y, const char *name, const char *text)
{
    DRAW_TEXT(28, *y, name, TEXT_DIM);
    DRAW_TEXT(92, *y, text, TEXT_NORMAL);
    *y += 15;
}

static int show_info(void)
{
    enum { OBJECTS = 0xC000, OBJECT = 0x40, OBJECT_COUNT = 0x40, FLOOR = 0xEC80 };
    char text[NAME_ROOM], *end;
    int y = 34, objects = 0, nearest = -1, least = 0;
    u8 held = 0;

    for (int i = PARTY_PLACES; i < OBJECT_COUNT; i++) {   /* the first ones are the party */
        u32 object = OBJECTS + OBJECT * i;
        if (!G16(object))
            continue;
        int x = (s16)(G16(object + 0x30) - CHAZ_X), down = (s16)(G16(object + 0x34) - CHAZ_Y);
        int distance = (x < 0 ? -x : x) + (down < 0 ? -down : down);
        objects++;
        if (nearest < 0 || distance < least) {
            nearest = i;
            least = distance;
        }
    }

    ps4_wait_for_release();
    PAGE_BEGIN();
    ps4_window(8, 6, 232, 154);
    DRAW_TEXT(20, 14, "FIELD INFO", TEXT_BRIGHT);
    fmt_dec(text, FIELD_MAP, 1);
    info_line(&y, "MAP", text);
    if (FIELD_MAP < MAPS)
        info_line(&y, "", name_in_rom(NAMES_OF_MAPS, FIELD_MAP));
    end = fmt_dec(fmt_str(text, "X "), CHAZ_X, 1);
    fmt_dec(fmt_str(end, "  Y "), CHAZ_Y, 1);
    info_line(&y, "PLACE", text);
    fmt_dec(text, G8(FLOOR), 1);
    info_line(&y, "FLOOR", text);
    fmt_dec(text, objects, 1);
    info_line(&y, "OBJECTS", text);
    if (nearest >= 0) {
        u32 object = OBJECTS + OBJECT * nearest;
        fmt_hex(fmt_str(text, "TYPE "), G16(object), 3);
        info_line(&y, "NEAREST", text);
        end = fmt_dec(fmt_str(text, "X "), G16(object + 0x30), 1);
        fmt_dec(fmt_str(end, "  Y "), G16(object + 0x34), 1);
        info_line(&y, "", text);
    }
    PAGE_SHOW();
    while (NEXT_KEYS(&held) < KEY_FIRST_BUTTON)
        ;
    ps4_wait_for_release();
    return 0;
}

/* ---- the story ---- */

static int show_flags(const char *title, u32 table, u32 place)
{
    int row = 0;

    do {
        int count = 0;
        for (int flag = 0; flag < FLAGS; flag++) {
            int is_set = P4RAM(place + flag / 8) >> (7 - flag % 8) & 1;
            copy_name(names[count], name_in_rom(table, flag));
            rows[count] = (struct Ps4Row){ names[count], is_set ? "It is set." : "It is not set.", is_set ? "A clears it." : "A sets it." };
            numbers[count++] = flag;
        }
        row = ps4_list(title, rows, count, row);
        if (row >= 0) {
            P4RAM(place + row / 8) ^= 0x80 >> row % 8;
            ps4_wish_for_this_map();                      /* people and chests of this map may have changed */
        }
    } while (row >= 0);
    return 0;
}

static int go_to_event(void)
{
    int count = 0;

    for (int event = 0; event < EVENTS; event++) {
        if (R16(EVENT_PLACES + 8 * event) == NO_MAP)
            continue;
        copy_name(names[count], name_in_rom(NAMES_OF_EVENTS, event));
        rows[count] = (struct Ps4Row){ names[count], "The party goes there, and", "the event begins." };
        numbers[count++] = event;
    }
    int row = ps4_list("ALL EVENTS", rows, count, 0);
    if (row < 0)
        return 0;
    int event = numbers[row];
    wish_for_map(R16(EVENT_PLACES + 8 * event), place_of_event(event), event + 1);
    return 1;
}

static int story(void)
{
    static const struct Ps4Row choices[] = {
        { "STORY FLAGS", "What has happened in the", "story." },
        { "CHESTS", "Which chests have been", "opened." },
        { "OTHER FLAGS", "They last as long as you", "stay in a place." },
        { "GO TO EVENT", "Lets you see an event of", "the story." },
    };
    enum { STORY_FLAGS = 0xF100, CHEST_FLAGS = 0xF120, OTHER_FLAGS = 0xF140 };
    int choice = 0;

    while ((choice = ps4_list("STORY", choices, 4, choice)) >= 0)
        switch (choice) {
        case 0: show_flags("STORY FLAGS", NAMES_OF_STORY_FLAGS, STORY_FLAGS); break;
        case 1: show_flags("CHESTS", NAMES_OF_CHESTS, CHEST_FLAGS); break;
        case 2: show_flags("OTHER FLAGS", NAMES_OF_OTHER_FLAGS, OTHER_FLAGS); break;
        default:
            if (go_to_event())
                return 1;
        }
    return 0;
}

/* ---- music ---- */

int ps4_music_now(void) { return MUSIC_OF_MAP; }

void ps4_play_music(int number) { SOUND_WANTED = number; }

/* ---- */

int ps4_run_tool(int number)
{
    switch (number) {
    case TOOL_INFO: return show_info();
    case TOOL_WARP: return ps4_warp();
    case TOOL_ENEMY: return fight_any_enemy();
    case TOOL_THING: return give_thing();
    case TOOL_RANDOM_BATTLE: return fight(0, 0);
    case TOOL_BOSS: return fight_boss();
    case TOOL_VEHICLE: return fight_in_vehicle();
    case TOOL_STORY: return story();
    }
    return 0;
}
