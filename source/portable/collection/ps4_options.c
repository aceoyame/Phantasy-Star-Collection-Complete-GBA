/* ps4_options.c - Phantasy Star IV: the page with the options, and what they do in the game. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps4_game.h"
#include "ps4_page.h"
#include "ps4_ui.h"
#include "dungeon_map.h"

/* ---- the page ---- */

void ps4_option_help(int row);                /* ingame/ps4_menu.c */

static const char *const off_on[] = { "OFF", "ON" };
static const char *const factors[] = { "X1", "X2", "X3", "X4" };
static const char *const strengths[] = { "EASY", "NORMAL", "HARD", "EXPERT" };
static const char *const languages[] = { "ENGLISH", "JAPANESE" };

static const struct {
    const char *name;
    int place, count;                         /* in the record; how many values there are */
    const char *const *values;
} options[] = {                               /* in the order of ps4_option_help() */
    { "BUG FIXES", OPT4_BUG_FIXES, 2, off_on },     { "BATTLE EXP", OPT4_EXPERIENCE, 4, factors },
    { "MESETA", OPT4_MESETA, 4, factors },            { "ENEMIES", OPT4_ENEMIES, 4, strengths },
    { "CUT CONTENT", OPT4_CUT_CONTENT, 2, off_on }, { "MAP WARP", OPT4_MAP_WARP, 2, off_on },
    { "NAMES", OPT4_NAMES, 2, languages },
};
enum { OPTIONS = sizeof options / sizeof *options };

static void draw_options(const u8 *record, int selected)
{
    enum { LEFT = 16, TOP = 2, RIGHT = 224, BOTTOM = 115, TITLE_LINE = 9, FIRST_LINE = 23, STEP = 11, CURSOR_X = 26, NAME_X = 40, VALUE_X = 144 };

    PAGE_BEGIN();
    ps4_window(LEFT, TOP, RIGHT, BOTTOM);
    DRAW_TEXT(LEFT + 12, TITLE_LINE, "OPTIONS", TEXT_BRIGHT);
    for (int i = 0; i <= OPTIONS; i++) {
        int y = FIRST_LINE + STEP * i;
        if (i == selected)
            DRAW_CURSOR(CURSOR_X, y);
        if (i == OPTIONS) {
            DRAW_TEXT(NAME_X, y, "DUNGEON MAP", TEXT_NORMAL);
            DRAW_TEXT(VALUE_X, y, dungeon_map_enabled(4) ? "ON" : "OFF", TEXT_NORMAL);
            continue;
        }
        DRAW_TEXT(NAME_X, y, options[i].name, TEXT_NORMAL);
        DRAW_TEXT(VALUE_X, y, options[i].values[record[options[i].place]], TEXT_NORMAL);
    }
    if (selected == OPTIONS) ps4_draw_help("L shows visited paths.", "Separate from World Map.");
    else ps4_option_help(selected);
    PAGE_SHOW();
}

static int is_place_of_cut_chest(int map);

void ps4_options_page(void)
{
    enum { NEXT = KEY_PAGE_ON | KEY_ACCEPT, BACK = KEY_PAGE_BACK };
    u8 record[OPTION_RECORD_MAX], held = 0;
    int selected = 0;

    opt_load(4, record);
    int cut_content = record[OPT4_CUT_CONTENT];
    ps4_wait_for_release();
    for (;;) {
        draw_options(record, selected);
        u32 keys = NEXT_KEYS(&held);
        if (keys & KEY_CANCEL)
            break;
        if (keys & KEY_UP) {
            selected = selected ? selected - 1 : OPTIONS;
        } else if (keys & KEY_DOWN) {
            selected = selected < OPTIONS ? selected + 1 : 0;
        } else if (keys & (NEXT | BACK)) {
            if (selected == OPTIONS) { dungeon_map_toggle(4); continue; }
            u8 *value = &record[options[selected].place];
            int count = options[selected].count;
            *value = (*value + (keys & BACK ? count - 1 : 1)) % count;
            opt_save(4, record);
        }
    }
    ps4_wait_for_release();
    if (record[OPT4_CUT_CONTENT] != cut_content && is_place_of_cut_chest(FIELD_MAP))
        ps4_wish_for_this_map();
}

/* ---- in the cartridge ---- */

static void change_byte(u32 place, int is_changed, int old_byte, int new_byte)
{
    if (P4ROM(place) == old_byte)                         /* a wrong place would be a mistake in this file */
        cartridge_byte(place, is_changed, new_byte);
}

/* Three things are complete in the original, but their names are only NOTHING.  Two lists: A = 1, the hyphen is different. */
static void name_cut_things(void)
{
    static const struct {
        u32 places[2];
        char name[8];
    } things[] = { { { 0x2AB0BD, 0x2ABB79 }, "BLD-AXE" }, { { 0x2AB4AA, 0x2ABF66 }, "SPIRAL " }, { { 0x2AB54A, 0x2AC006 }, "MAP    " } };
    static const u8 hyphens[2] = { 0x31, 0x3C };

    for (int thing = 0; thing < 3; thing++)
        for (int list = 0; list < 2; list++)
            for (int i = 0; i < 7; i++) {
                int letter = things[thing].name[i];
                int code = letter == '-' ? hyphens[list] : letter == ' ' ? 0 : letter - 'A' + 1;
                change_byte(things[thing].places[list] + i, 1, "NOTHING"[i] - 'A' + 1, code);
            }
}

static void change_cartridge(const u8 *record)
{
    int fixes = record[OPT4_BUG_FIXES];

    ps4_window_into_cartridge();
    name_cut_things();
    ps4_names_into_cartridge(record[OPT4_NAMES] == 1);
    /* Hahn's Vision adds a value of his to the dexterity of everybody.  It took the first letter of his name; now it is his mental strength. */
    change_byte(0x2A9E99, fixes, 0, 2);
    /* The Psyco Wand is needed later in the story.  Raja could take it away with him. */
    change_byte(0x2A9300, fixes, 1, 0);
    /* Wren can use one of his skills 18 times at level 90, 8 times at level 91, and 19 times at level 92. */
    change_byte(0x289478, fixes, 8, 18);
    correct_checksum();
}

/* ---- three chests ----
 *
 * They stand in the original, open and empty from the beginning, with things that are complete. */

static const struct {
    int map, flag, thing;
    u32 place;                                            /* of the thing in the original cartridge */
} chests[] = { { 88, 0x34, 0x8C, 0x148EC1 }, { 74, 0xA7, 0x1B, 0x143C23 }, { 208, 0x50, 0x7B, 0x17E5C1 } };
enum { CUT_CHESTS = sizeof chests / sizeof *chests, CHEST_FLAGS = 0xF120 };

/* One bit for each of these chests: the player has taken the thing.  The game saves this byte and never uses it. */
#define TAKEN P4RAM(0xF269)

static int is_place_of_cut_chest(int map)
{
    return map == chests[0].map || map == chests[1].map || map == chests[2].map;
}

static int chest_bit(int i)
{
    return 0x80 >> chests[i].flag % 8;
}

/* Closed if CUT CONTENT is on and the thing is still there, otherwise open. */
void ps4_close_cut_chests(void)
{
    int is_on = option_value(4, OPT4_CUT_CONTENT);

    for (int i = 0; i < CUT_CHESTS; i++) {
        u32 flags = CHEST_FLAGS + chests[i].flag / 8;
        if (is_on && !(TAKEN & 1 << i))
            P4RAM(flags) &= ~chest_bit(i);
        else
            P4RAM(flags) |= chest_bit(i);
        cartridge_byte(chests[i].place, is_on, chests[i].thing);
    }
}

/* In the field: has the player opened one? */
static void look_at_cut_chests(const u8 *record)
{
    enum { IN_THE_FIELD = 0x0C };

    if (!record[OPT4_CUT_CONTENT] || GAME_MODE != IN_THE_FIELD)
        return;
    for (int i = 0; i < CUT_CHESTS; i++)
        if (P4RAM(CHEST_FLAGS + chests[i].flag / 8) & chest_bit(i))
            TAKEN |= 1 << i;
}

/* ---- called by the hooks ---- */

/* D1 = the experience for everybody who is alive, D2 = how many these are.  A battle of the tools pays nothing. */
static void experience(void)
{
    enum { OF_THE_BATTLE = 0x41CE };

    D1 = ps4_wish.battle_runs ? 0 : ps4_battle_experience(G16(OF_THE_BATTLE)) / D2W;
}

/* D1 = the Meseta */
static void meseta(void)
{
    D1 *= ps4_wish.battle_runs ? 0 : option_value(4, OPT4_MESETA) + 1;
}

/* A value times quarters / 4, but at least 1 if there was something. */
static int changed_value(int value, int quarters, int most)
{
    int changed = (value * quarters + 2) >> 2;

    if (value && changed < 1)
        changed = 1;
    return changed < most ? changed : most;
}

/* A1 = the record of an enemy.  Every value stands there twice: as it was, and now. */
static void enemy_is_ready(void)
{
    enum { NORMAL = 1 };
    enum { E_HP = 0x0E, E_ATTACK = 0x24, E_DEFENSE = 0x28, E_MAGIC_DEFENSE = 0x2C };
    static const struct {
        u8 field, is_hp;
        u16 most;
    } values[] = { { E_HP, 1, 0x7FFF }, { E_ATTACK, 0, 0xFFFF }, { E_DEFENSE, 0, 0xFF }, { E_MAGIC_DEFENSE, 0, 0xFF } };
    int strength = option_value(4, OPT4_ENEMIES);

    if (strength == NORMAL)
        return;
    for (unsigned i = 0; i < sizeof values / sizeof *values; i++) {
        u32 place = A1 + values[i].field;
        int quarters = values[i].is_hp ? 2 + 2 * strength : 3 + strength;        /* x 1/2, 1, 1 1/2, 2, and x 3/4, 1, 1 1/4, 1 1/2 */
        G16(place) = G16(place + 2) = changed_value(G16(place + 2), quarters, values[i].most);
    }
}

/* CUT CONTENT: the ROM of the collection has another table of the groups of enemies, with those that the English version leaves out.  It is
 * packed: 16 bits for up to 128 equal numbers. */
static void enemy_groups(void)
{
    enum { PACKED = 0x09045CD8, SIZE = 0x1100 };

    if (!option_value(4, OPT4_CUT_CONTENT))
        return;
    for (u32 place = 0, from = PACKED; place < SIZE; from += 2)
        for (int count = (R16(from) & 127) + 1; count; count--, place += 2)
            G16(place) = R16(from) >> 7;
}

/* D2 = the effect, A4 = whom it cures */
static void cure(void)
{
    enum { WITHOUT_VALUES = 0x640C };

    if (!ps4_cure_restores_values(D2W, G8(A4 + F_STATE)))
        go_on_at(WITHOUT_VALUES);
}

/* D0 = a thing in somebody's hand: how strong is its element against the other one? */
static void element_of_thing(void)
{
    enum { DONE = 0x27D2 };

    if (P4ROM(P4_THING(D0W) + THING_KIND) == P4_KIND_SHIELD && !ps4_shield_adds_element(D0W)) {
        D0 = 0;
        go_on_at(DONE);
    }
}

/* BUG FIXES: what follows from the values and from the things somebody wears was only added up when the player changed something. */
static void new_level(void)
{
    enum { WHO = 0x4194 };                    /* 32 bits: the record */

    if (option_value(4, OPT4_BUG_FIXES))
        ps4_wear_things(G16(WHO + 2));
}

static void elsydeon(void)
{
    if (option_value(4, OPT4_BUG_FIXES))
        ps4_wear_things(P4_RECORD(0));
}

/* BUG FIXES: people outside of the party reach one level at most after a battle, and if one has level 99, the others behind him grow by the
 * wrong tables.  A0 = the record that is finished, A3 = behind his entry in the list of tables, D7 = how many others there are. */
static void next_absent_one(void)
{
    enum { FIRST_RECORD = 0xF500, TABLES = 0x4074, ENTRY = 6, AGAIN = 0x3F4C };
    u32 record = A0 & 0xFFFF;
    int who = (record - FIRST_RECORD) / F_END, level = p4_ram16(record + F_LEVEL);

    if (!option_value(4, OPT4_BUG_FIXES))
        return;
    A3 = TABLES + ENTRY * (who + 1);
    if (level < P4_HIGHEST_LEVEL) {
        u32 row = CARTRIDGE32(A3 - 4) + 22 * (level - CARTRIDGE16(A3 - 6)), has = p4_ram32(record + F_EXPERIENCE);
        if (has >= CARTRIDGE32(row)) {        /* the experience that the next level needs */
            A3 -= ENTRY;
            go_on_at(AGAIN);
            return;
        }
    }
    if (ps4_is_absent_learner(who))
        ps4_wear_things(record);
}

void ps4_options_tick(void)
{
    u8 record[OPTION_RECORD_MAX] = { 0 };

    opt_load(4, record);
    if (options_are_new(record)) {
        change_cartridge(record);
        ps4_close_cut_chests();
    }
    look_at_cut_chests(record);
    ps4_names_tick();
    ps4_world_tick();
}

const struct Hook ps4_option_hooks[] = {
    { PS4_ENEMY, enemy_is_ready },
    { PS4_EXPERIENCE, experience },
    { PS4_MESETA, meseta },
    { PS4_ENEMY_GROUPS, enemy_groups },
    { PS4_CURE, cure },
    { PS4_ELEMENT, element_of_thing },
    { PS4_NEW_LEVEL, new_level },
    { PS4_ABSENT_LEVEL, next_absent_one },
    { PS4_ELSYDEON, elsydeon },
    { 0, 0 },
};
