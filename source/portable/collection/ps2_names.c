/* ps2_names.c - Phantasy Star II: the option NAMES, the people as they are called in the Japanese version.
 *
 * Texts and windows have room for four letters.  Amy, Hugh and Anna are Anne, Huey and Amia, so these names are simply exchanged in
 * the game's memory.  The names of the others are longer: the ROM of the collection has pictures of them in narrow letters, each as wide as four
 * ordinary ones.  They are loaded into the video memory and used like letters.
 *
 * The texts in which they introduce themselves are in ps2_options.c. */
#include <string.h>
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "option_effects.h"
#include "ps2.h"
#include "ps2_nei.h"

enum { AMY = 3, HUGH, ANNA, KAIN, SHIR };
enum { ENGLISH, JAPANESE };

static int language(void)
{
    return option_value(2, OPT2_NAMES);
}

/* ---- names ---- */

enum { NAME_LENGTH = 4, END_OF_NAME = 0xC4 };
#define NAME(who) (PLAYER_NAMES + NAME_LENGTH * (who))

static const struct {
    u8 who;
    char names[2][NAME_LENGTH + 1];
} short_names[] = { { AMY, { "AMY", "ANNE" } }, { HUGH, { "HUGH", "HUEY" } }, { ANNA, { "ANNA", "AMIA" } } };

/* Those with a picture, in the order of the ROM: EUSIS, RUDGER, KINDS, SHILKA */
static const struct {
    u8 who;
    char name[NAME_LENGTH + 1];
} long_names[] = { { HERO, "ROLF" }, { RUDO, "RUDO" }, { KAIN, "KAIN" }, { SHIR, "SHIR" } };
enum { LONG_NAMES = 4 };

static int name_code(const char *name, int i)
{
    return i < (int)strlen(name) ? letter_code(name[i]) : END_OF_NAME;
}

/* Is somebody called like this?  The player can choose other names. */
static int is_called(int who, const char *name)
{
    for (int i = 0; i < NAME_LENGTH && i <= (int)strlen(name); i++)
        if (G8(NAME(who) + i) != name_code(name, i))
            return 0;
    return 1;
}

static void exchange_short_names(int to)
{
    for (unsigned k = 0; k < sizeof short_names / sizeof *short_names; k++)
        if (is_called(short_names[k].who, short_names[k].names[!to]))
            for (int i = 0; i < NAME_LENGTH; i++)
                G8(NAME(short_names[k].who) + i) = name_code(short_names[k].names[to], i);
}

/* ---- pictures of names ---- */

/* They stand in the place of Japanese letters that nothing in the English version uses.  (Tiles that only look empty are no good place:
 * behind the letters is the table of the sprites, and most of it is empty until a battle begins.) */
enum { PICTURES = 0x095CCCD8, FIRST_TILE = 0x581, TILES = 4 * LONG_NAMES, BYTES_PER_TILE = 32 };

/* number of somebody's picture, or -1 */
static int picture_of(int who)
{
    for (int k = 0; k < LONG_NAMES; k++)
        if (long_names[k].who == who && is_called(who, long_names[k].name))
            return k;
    return -1;
}

static void load_pictures(void)
{
    const u8 *pictures = MEM(PICTURES);
    u8 *tiles = md.vdp.video_ram + BYTES_PER_TILE * FIRST_TILE;

    for (int i = 0; i < BYTES_PER_TILE * TILES; i++)
        tiles[i] = pictures[i] >> 4 | (pictures[i] & 15) << 4;               /* the GBA has the left dot in the lower half */
}

/* ---- names in windows ---- */

/* A letter of somebody's name in English, whatever the names are at the moment. */
static int english_letter(int who, int i)
{
    for (unsigned k = 0; k < sizeof short_names / sizeof *short_names; k++)
        if (short_names[k].who == who && is_called(who, short_names[k].names[JAPANESE]))
            return name_code(short_names[k].names[ENGLISH], i);
    return G8(NAME(who) + i);
}

/* What the windows show of a name stands in the record of the person: four signs above the letters (the Japanese version needs them),
 * then the letters, as numbers of tiles counted from 500h. */
static void write_window_names(int to)
{
    enum { SIGNS = 0x38, LETTERS = 0x3C, FIRST_WINDOW_TILE = 0x500, LETTER_TABLE = 0x12BC8, BLANK = 0 };

    for (int who = 0; who < PEOPLE; who++) {
        int picture = to == JAPANESE ? picture_of(who) : -1, is_over = 0;

        for (int i = 0; i < NAME_LENGTH; i++) {
            int code = to == JAPANESE ? G8(NAME(who) + i) : english_letter(who, i);
            is_over |= code == END_OF_NAME;
            if (is_over)
                code = BLANK;
            G8(PERSON(who) + SIGNS + i) = RB(LETTER_TABLE + 2 * code);
            G8(PERSON(who) + LETTERS + i) = picture < 0 ? RB(LETTER_TABLE + 2 * code + 1) :
                                            (u32)(FIRST_TILE - FIRST_WINDOW_TILE + NAME_LENGTH * picture + i);
        }
    }
}

/* ---- called by the hooks ---- */

/* once a frame */
void ps2_names_tick(void)
{
    int is_japanese = language() == JAPANESE;

    exchange_short_names(is_japanese);
    if (is_japanese)
        load_pictures();
    if (is_japanese || hook_memory.windows_show_japanese)
        write_window_names(is_japanese);
    hook_memory.windows_show_japanese = is_japanese;
}

/* A text needs the name of somebody, A3 = where it is. */
static void name_in_text(void)
{
    enum { FIRST_TEXT_TILE = 0x51C, ROOM = 0x300 };                           /* tile of the letter with code 0; place in OWN_TEXT2 */
    u32 place = (A3 & 0xFFFF) - PLAYER_NAMES;
    int picture = place < PEOPLE * NAME_LENGTH && !(place % NAME_LENGTH) ? picture_of(place / NAME_LENGTH) : -1;

    if (picture < 0 || language() != JAPANESE)
        return;
    for (int i = 0; i < NAME_LENGTH; i++)
        OWN_TEXT2(ROOM + i) = FIRST_TILE - FIRST_TEXT_TILE + NAME_LENGTH * picture + i;
    A3 = OWN_TEXT2_ADDRESS + ROOM;
}

/* A save has the English letters for the windows, as those of the GBA version. */
static void save_begins(void)
{
    if (hook_memory.windows_show_japanese)
        write_window_names(ENGLISH);
}

const struct Hook ps2_name_hooks[] = {
    { PS2_NAME_IN_TEXT, name_in_text },
    { PS2_SAVE_BEGINS, save_begins },
    { 0, 0 },
};
