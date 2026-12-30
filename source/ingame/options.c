/* options.c - the option windows of Phantasy Star II and III, and the records of II, III and IV.
 *
 * The settings lie in the save memory, where all code that carries them out reads them (docs/SAVE_FORMATS.md):
 *     'P' '2' 'O' version  values...  check sum  names  names ^ A5            (PSIII: 'P' '3' 'O')
 *     'P' '4' 'O' version  values...  check sum                               (the names are one of the values) */
#include "ui.h"
#include "options.h"
#include "dungeon_map.h"
#ifdef GENERATIONS
#include "generations.h"
#endif

/* ---- the records ---- */

struct RecordPlace {
    u32 offset;                                           /* in the save memory */
    u8 version, values;                                   /* values = plain settings in front of the check sum */
    char letter;
};

static const struct RecordPlace places[3] = { { 0x3FC0, 2, 5, '2' }, { 0x3FD0, 1, 8, '3' }, { 0x3F80, 2, 8, '4' } };
enum { HEAD = 4, NAMES_CHECK = 0xA5 };

static int names_are_behind(const struct RecordPlace *place)
{
    return place->letter != '4';
}

static int record_length(const struct RecordPlace *place)
{
    return HEAD + place->values + (names_are_behind(place) ? 3 : 1);
}

static int check_sum(const struct RecordPlace *place, const u8 *record)
{
    int sum = 0x5A;

    for (int i = 0; i < HEAD + place->values; i++)
        sum = (sum * 31 + record[i]) & 255;
    return sum;
}

/* Integrity checks alone cannot establish the domain of a setting. Keep
 * valid fields, and replace an out-of-range field with its normal default. */
static void sanitize_options(int game, u8 *record)
{
    if (game == 4) {
        if (record[OPT4_BUG_FIXES] > 1) record[OPT4_BUG_FIXES] = 0;
        if (record[OPT4_EXPERIENCE] > 3) record[OPT4_EXPERIENCE] = 0;
        if (record[OPT4_MESETA] > 3) record[OPT4_MESETA] = 0;
        if (record[OPT4_ENEMIES] > 3) record[OPT4_ENEMIES] = 1;
        if (record[OPT4_CUT_CONTENT] > 1) record[OPT4_CUT_CONTENT] = 0;
        if (record[OPT4_NAMES] > 1) record[OPT4_NAMES] = 0;
        if (record[OPT4_MAP_WARP] > 1) record[OPT4_MAP_WARP] = 0;
    } else {
        if (record[OPT_EXPERIENCE] > 3) record[OPT_EXPERIENCE] = 0;
        if (record[OPT_MESETA] > 3) record[OPT_MESETA] = 0;
        if (record[OPT_ENEMIES] > 3) record[OPT_ENEMIES] = 0;
        if (record[OPT_CUT_CONTENT] > 1) record[OPT_CUT_CONTENT] = 0;
        if (record[OPT_BUG_FIXES] > 1) record[OPT_BUG_FIXES] = 0;
        if (game == 3) {
            if (record[OPT3_MAP_WARP] > 1) record[OPT3_MAP_WARP] = 0;
            if (record[OPT3_SNOW_GEM] > 1) record[OPT3_SNOW_GEM] = 0;
            if (record[OPT3_TUNNELS] > 1) record[OPT3_TUNNELS] = 0;
        }
        int names = game == 2 ? OPT2_NAMES : OPT3_NAMES;
        if (record[names] > 1) record[names] = 0;
    }
}

void opt_load(int game, u8 *record)
{
    /* The portable runtime compares the full fixed-size buffer. */
    for (int i = 0; i < OPTION_RECORD_MAX; i++)
        record[i] = 0;
    if (game < 2 || game > 4)
        return;
    const struct RecordPlace *place = &places[game - 2];
    int check = HEAD + place->values, names = check + 1;

    for (int i = 0; i < record_length(place); i++)
        record[i] = SAVE8(place->offset + i);

    int is_good = record[0] == 'P' && record[1] == place->letter && record[2] == 'O' && record[3] == place->version &&
                  record[check] == check_sum(place, record);
    if (!is_good) {
        record[0] = 'P';
        record[1] = place->letter;
        record[2] = 'O';
        record[3] = place->version;
        for (int i = 0; i < place->values; i++)
            record[HEAD + i] = 0;
        if (game == 4)
            record[OPT4_ENEMIES] = 1;                     /* normal */
    }
    if (names_are_behind(place) && ((record[names] ^ NAMES_CHECK) != record[names + 1] || record[names] > 1))
        record[names] = 0;
    sanitize_options(game, record);
}

/* The first letter is written last: if the power fails in between, no valid record is left. */
void opt_save(int game, u8 *record)
{
    if (game < 2 || game > 4)
        return;
    sanitize_options(game, record);
    const struct RecordPlace *place = &places[game - 2];
    int check = HEAD + place->values, names = check + 1;

    record[check] = check_sum(place, record);
    if (names_are_behind(place))
        record[names + 1] = record[names] ^ NAMES_CHECK;
    SAVE8(place->offset) = 0;
    for (int i = 1; i < record_length(place); i++)
        SAVE8(place->offset + i) = record[i];
    SAVE8(place->offset) = record[0];
}

/* ---- the window ---- */

#ifdef GENERATIONS
enum Kind { OFF_ON, TIMES, ENEMIES, LANGUAGE, SCRIPT, SCRIPT3 };
#else
enum Kind { OFF_ON, TIMES, ENEMIES, LANGUAGE };
#endif

static const char *const off_on[] = { "OFF", "ON" };
static const char *const times[] = { "x1", "x2", "x3", "x4" };
static const char *const enemies[] = { "NORMAL", "EASY", "HARD", "EXPERT" };
static const char *const languages[] = { "ENGLISH", "JAPANESE" };
#ifdef GENERATIONS
static const char *const scripts[] = { "ORIGINAL", GEN_SCRIPT_LABEL_2 };
static const char *const scripts3[] = { "ORIGINAL", "IMPROVED" };
static const char *const *const value_names[] = { off_on, times, enemies, languages, scripts, scripts3 };
static const u8 value_counts[] = { 2, 4, 4, 2, 2, 2 };
#else
static const char *const *const value_names[] = { off_on, times, enemies, languages };
static const u8 value_counts[] = { 2, 4, 4, 2 };
#endif
static const u8 enemy_order[] = { 1, 0, 2, 3 };           /* EASY, NORMAL, HARD, EXPERT; in the record NORMAL is 0 */

struct Option {
    const char *name;
    u8 place, kind;                                       /* place: position in the record */
    const char *help1, *help2;
};

static const struct Option ps2_options[] = {
    { "BUG FIXES", OPT_BUG_FIXES, OFF_ON, UI_HELP("Repairs mistakes of the"), UI_HELP("original game.") },
    { "EXPERIENCE", OPT_EXPERIENCE, TIMES, UI_HELP("Experience after battles"), 0 },
    { "MESETA", OPT_MESETA, TIMES, UI_HELP("Money after battles"), 0 },
    { "ENEMIES", OPT_ENEMIES, ENEMIES, UI_HELP("Strength of all enemies"), 0 },
    { "CUT CONTENT", OPT_CUT_CONTENT, OFF_ON, UI_HELP("Brings back items and"), UI_HELP("lines that were left out.") },
    { "NAMES", OPT2_NAMES, LANGUAGE, UI_HELP("Names as in the English"), UI_HELP("or the Japanese version") },
#ifdef GENERATIONS
    { "SCRIPT", OPT_SCRIPT, SCRIPT, UI_HELP("More talks and scenes."), UI_HELP("B or L: TALK") },
#endif
};

static const struct Option ps3_options[] = {
    { "BUG FIXES", OPT_BUG_FIXES, OFF_ON, UI_HELP("Repairs mistakes of the"), UI_HELP("original game.") },
    { "EXPERIENCE", OPT_EXPERIENCE, TIMES, UI_HELP("Experience after battles"), 0 },
    { "MESETA", OPT_MESETA, TIMES, UI_HELP("Money after battles"), 0 },
    { "ENEMIES", OPT_ENEMIES, ENEMIES, UI_HELP("Strength of all enemies"), 0 },
    { "CUT CONTENT", OPT_CUT_CONTENT, OFF_ON, UI_HELP("Fills shop places that were"), UI_HELP("left empty.") },
    { "MAP WARP", OPT3_MAP_WARP, OFF_ON, UI_HELP("The Escapipe works"), UI_HELP("anywhere.") },
    { "SNOW GEM", OPT3_SNOW_GEM, OFF_ON, UI_HELP("A shop sells the Snow gem"), UI_HELP("after worlds 10 and 12.") },
    { "TUNNELS", OPT3_TUNNELS, OFF_ON, UI_HELP("Opens the closed tunnels"), UI_HELP("between the worlds.") },
    { "NAMES", OPT3_NAMES, LANGUAGE, UI_HELP("Names as in the English"), UI_HELP("or the Japanese version") },
#ifdef GENERATIONS
    { "SCRIPT", OPT_SCRIPT, SCRIPT3, UI_HELP("The story, translated anew"), UI_HELP("from the Japanese") },
#endif
};

/* the value after or before this one, in the order the player sees */
static int next_value(const struct Option *option, int value, int back)
{
    int count = value_counts[option->kind], step = back ? count - 1 : 1;

    if (option->kind == ENEMIES) {
        int position = 0;
        while (enemy_order[position] != value && position < 3)
            position++;
        return enemy_order[(position + step) & 3];
    }
    value += step;
    return value >= count ? value - count : value;
}

/* PSII keeps the names of the party in the save as text; this routine of the collection writes them again. */
#ifdef PORTABLE
void ps2_write_names(void);                               /* portable/collection/ps2_hooks.c */
#define PS2_WRITE_NAMES ps2_write_names
#else
#define PS2_WRITE_NAMES ((void (*)(void))0x08265801)
#endif

void __attribute__((section(".text.map_extra"),noinline)) opt_page(int game)
{
    const struct Option *options = game == 2 ? ps2_options : ps3_options;
#ifdef GENERATIONS
    int count = game == 2 ? 7 : 10;
#else
    int count = game == 2 ? 6 : 9;
#endif
    enum { COLUMN = 3, ROW = 2, WIDTH = 24, VALUE_COLUMN = COLUMN + 14, ALL = -1 };
    u8 record[OPTION_RECORD_MAX];
    int selected = 0, changed = ALL;

    opt_load(game, record);
#ifdef GENERATIONS
    record[OPT_SCRIPT] = script_is_new(game);
#endif
    ui_window(COLUMN, ROW, WIDTH, count + 3);
    ui_text(COLUMN + 3, ROW + 1 + count, "DUNGEON MAP");
    for (int i = 0; i < count; i++)
        ui_text(COLUMN + 3, ROW + 1 + i, options[i].name);

    for (;;) {
        for (int i = 0; i < count; i++) {
            if (changed == ALL || changed == i) {
                const char *value = value_names[options[i].kind][record[options[i].place] & 3];
#ifdef GENERATIONS
                int more = options[i].kind >= SCRIPT ? 3 : 0;         /* a long word beside a short name */
                ui_clear(VALUE_COLUMN - more, ROW + 1 + i, WIDTH - 15 + more, 1);
#else
                ui_clear(VALUE_COLUMN, ROW + 1 + i, WIDTH - 15, 1);
#endif
                ui_text_right(COLUMN + WIDTH - 3, ROW + 1 + i, value);
            }
        }
        ui_clear(VALUE_COLUMN, ROW + 1 + count, WIDTH - 15, 1);
        ui_text_right(COLUMN + WIDTH - 3, ROW + 1 + count, dungeon_map_enabled(game) ? "ON" : "OFF");
        for (int i = 0; i <= count; i++)
            ui_cursor(COLUMN + 1, ROW + 1 + i, i == selected);
        if (selected == count) ui_help(UI_HELP("L in a dungeon: shows where"), UI_HELP("you have been."));
        else ui_help(options[selected].help1, options[selected].help2);
        changed = selected;

        const struct Option *option = selected < count ? &options[selected] : 0;
        u32 key = ui_next_key();
        if (key & (K_B | K_START))
            return;
        if (key & K_UP) {
            selected = selected ? selected - 1 : count;
        } else if (key & K_DOWN) {
            selected = selected < count ? selected + 1 : 0;
        } else if (key & (K_LEFT | K_RIGHT | K_A)) {
            if (!option) { dungeon_map_toggle(game); continue; }
            record[option->place] = next_value(option, record[option->place], key & K_LEFT);
#ifdef GENERATIONS
            if (option->kind >= SCRIPT)
                script_set(game, record[OPT_SCRIPT]);
            else
#endif
            opt_save(game, record);
            if (game == 2 && option->kind == LANGUAGE)
                PS2_WRITE_NAMES();
        }
        ui_beep(0);
    }
}
