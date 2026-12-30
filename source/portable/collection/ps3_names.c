/* ps3_names.c - Phantasy Star III: the option NAMES, the people as they are called in the Japanese version, and a few corrected texts.
 *
 * Nothing in the game's memory changes, so a save does not know about this option.  Before the original program writes a text, it is led to
 * another one:
 *     - a text of the story with a name in it has a second form in the ROM of the collection, with other ends of lines where the names are
 *       longer (ps3_texts.py makes the list),
 *     - a name from the memory of the game, which has four letters, is looked up here,
 *     - a few texts had a mistake in the original ("I though Lune died").  The collection always shows them as they should be,
 *     - with the option SCRIPT every text of the story has other words (ingame/ps3_improved.txt).
 * The other texts stand in the copy of the cartridge, behind the game.  A few names in lists are changed where they are. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps3_effects.h"
#ifdef GENERATIONS
#include "generations.h"
#endif

/* A text of the original program, and what is written instead: addresses in the cartridge.  The tables are in the order of the first. */
struct OtherText {
    u32 text, other_text;
};
#include "ps3_other_texts.h"                  /* japanese_texts[], corrected_texts[], improved..., letters_of_other_texts[] */

enum { END_OF_TEXT = 0xFC };

int ps3_names_are_japanese(void)
{
    return option_value(3, OPT3_NAMES) == 1;
}

/* ---- names ----
 *
 * Marlena, Searren and Shiin are longer than four letters.  For them the ROM of the collection has pictures in narrow letters, as wide as
 * four ordinary ones.  They take the place of Japanese letters in the font, which nothing in the English version uses. */

enum { NAME_LENGTH = 4, FIRST_PICTURE = 0x80, PICTURES = 3 };
#define PICTURE(number) { FIRST_PICTURE + 4 * (number), FIRST_PICTURE + 4 * (number) + 1, FIRST_PICTURE + 4 * (number) + 2, \
                          FIRST_PICTURE + 4 * (number) + 3 }

static const struct {
    char english[NAME_LENGTH + 1];
    u8 japanese[NAME_LENGTH];                 /* END_OF_TEXT if it is shorter */
} names[] = {
    { "Rhys", { 'K', 'e', 'i', 'n' } }, { "Nial", { 'L', 'a', 'n', 'e' } }, { "Laya", { 'L', 'a', 'i', 'a' } },
    { "Gwyn", { 'L', 'a', 'i', 'a' } }, { "Ryan", { 'D', 'a', 'n', END_OF_TEXT } }, { "Sari", { 'L', 'y', 'n', 'n' } },
    { "Thea", { 'L', 'a', 'n', 'n' } }, { "Adan", { 'F', 'u', 'i', 'n' } }, { "Kara", { 'L', 'u', 'n', 'a' } },
    { "Aron", { 'R', 'u', 'i', 'n' } }, { "Crys", { 'N', 'o', 'i', 'n' } },
    { "Maia", PICTURE(0) },                   /* Marlena */
    { "Wren", PICTURE(1) },                   /* Searren */
    { "Sean", PICTURE(2) },                   /* Shiin */
};
enum { NAMES = sizeof names / sizeof *names };

static u32 sum_of(const u8 *bytes, int count)                                /* FNV-1a */
{
    u32 sum = 2166136261u;

    while (count--)
        sum = (sum ^ *bytes++) * 16777619u;
    return sum;
}

/* Tiles 80h to 8Bh get the pictures as soon as the game has loaded its font.  On some screens other things stand there. */
static void put_pictures_into_font(void)
{
    enum { PICTURES_IN_ROM = 0x0905D95C, BYTES = 32 * NAME_LENGTH * PICTURES };
    const u32 sum_of_japanese_letters = 0xA1CD34BB;
    u8 *tiles = md.vdp.video_ram + 32 * FIRST_PICTURE;
    const u8 *pictures = MEM(PICTURES_IN_ROM);

    if (sum_of(tiles, BYTES) == sum_of_japanese_letters)
        for (int i = 0; i < BYTES; i++)
            tiles[i] = pictures[i] >> 4 | (pictures[i] & 15) << 4;           /* the GBA has the left dot in the lower half */
}

/* ---- the cartridge ---- */

/* Behind the game: first the names, 8 bytes for each, then the texts. */
#define NAME_PLACE(number) (PS3_OWN_ROOM + 8 * (number))
_Static_assert(NAME_PLACE(NAMES) <= PS3_OTHER_TEXTS && PS3_OTHER_TEXTS + sizeof letters_of_other_texts <= PS3_OWN_ROOM + PS3_OWN_ROOM_SIZE,
               "the texts need more room");

/* Names in lists, which keep their length */
static const struct {
    u32 place;
    const char *japanese;
} names_in_lists[] = {
    { 0x1A3EC, "Laia" },                      /* the opening: the names of Orakio and Laya echo down */
    { 0x3946D, "Laia" }, { 0x398A5, "Laia" }, /* two things: Laya's bow, Laya's pendant */
    { 0x3C328, "Lynn" }, { 0x3C332, "Luna" }, /* two enemies: Sari, Kara */
};

void ps3_names_into_cartridge(int is_japanese)
{
    for (int i = 0; i < NAMES; i++)
        for (int k = 0; k <= NAME_LENGTH; k++)
            CARTRIDGE8(NAME_PLACE(i) + k) = k < NAME_LENGTH ? names[i].japanese[k] : END_OF_TEXT;
    for (unsigned i = 0; i < sizeof letters_of_other_texts; i++)
        CARTRIDGE8(PS3_OTHER_TEXTS + i) = letters_of_other_texts[i];
    for (unsigned i = 0; i < sizeof names_in_lists / sizeof *names_in_lists; i++)
        for (int k = 0; names_in_lists[i].japanese[k]; k++)
            cartridge_byte(names_in_lists[i].place + k, is_japanese, names_in_lists[i].japanese[k]);
}

/* ---- called by the hooks ---- */

/* once a frame */
void ps3_names_tick(void)
{
    if (ps3_names_are_japanese())
        put_pictures_into_font();
}

/* What the table has for this text, or 0. */
static u32 find_text(const struct OtherText *texts, int count, u32 address)
{
    int first = 0, behind = count;

    while (first < behind) {
        int middle = (first + behind) / 2;
        if (texts[middle].text == address)
            return texts[middle].other_text;
        if (texts[middle].text < address)
            first = middle + 1;
        else
            behind = middle;
    }
    return 0;
}
#define FIND_TEXT(texts, address) find_text(texts, sizeof texts / sizeof *texts, address)

/* The other name of somebody whose name stands in the memory of the game, or 0. */
static u32 other_name(u32 address)
{
    for (int i = 0; i < NAMES; i++) {
        int k = 0;
        while (k < NAME_LENGTH && G8(address + k) == names[i].english[k])
            k++;
        if (k == NAME_LENGTH && G8(address + k) == END_OF_TEXT)
            return NAME_PLACE(i);
    }
    return 0;
}

/* A0 = a text that the game is about to write, or a name inside of it. */
static void text_begins(void)
{
    enum { MEMORY = 0xFF0000 };
    u32 address = A0 & 0xFFFFFF, other = 0;

#ifdef GENERATIONS
    if (script_is_new(3) && address < MEMORY) {
        other = ps3_names_are_japanese() ? FIND_TEXT(improved_japanese_texts, address) : 0;
        if (!other)
            other = FIND_TEXT(improved_texts, address);
    }
    if (!other)
#endif
    if (ps3_names_are_japanese())
        other = address >= MEMORY ? other_name(address) : FIND_TEXT(japanese_texts, address);
    if (!other)
        other = FIND_TEXT(corrected_texts, address);
    if (other)
        A0 = other;
}

const struct Hook ps3_name_hooks[] = {
    { PS3_TEXT, text_begins },
    { PS3_NAME_IN_TEXT, text_begins },
    { 0, 0 },
};
