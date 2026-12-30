/* ps3_improved.c - Phantasy Star III, SCRIPT: IMPROVED: another text when the game begins to tell one (hooks_ps2_ps3.s).
 *
 * The words are those of ExcalZ's retranslation (ps3_improved.txt says more).  ps3_improved.py puts them into the ROM: 128 pairs of
 * letters, how many texts there are, their places, and the distance of each text of the game from the first one, in rising order.
 * The text that begins is written to work RAM in the game's own form: upside down, four bytes for the program, letters, FCh. */
#include "ps3.h"
#include "generations.h"

/* ps3_improved.py writes it; the address is that of .improved in link_generations.ld */
struct Improved {
    u8 pairs[128][2];
    u32 count, places[];                                  /* behind the places: u16 distances[count] */
};
extern const struct Improved improved;

enum { STORY = 0x080F8185, HEADER = 4 };
enum { SPACE = 0x1F, NEXT_LINE = 0xF8, NEXT_PAGE = 0xEC, INSERT_NAME = 0xE8, INSERT_NUMBER = 0xE4, END = 0xFC };
enum { CAPITALS = 0x1E, INSERTED_NAME = 0x1C, INSERTED_NUMBER = 0x1D, NAME_WIDTH = 6, NUMBER_WIDTH = 3 };
enum { LINE = 24, WORD_ROOM = 40 };

/* Free work RAM in III (II has its things there).  Its address is odd, as those of all texts are. */
enum { FIRST_LETTER = 0x0203C5FF, ROOM = 1200 };
#define OUT(place) R8(FIRST_LETTER - (place))

/* English, then as the option NAMES has them */
static const char names[][2][8] = {
    { "Rhys", "Kein" }, { "Maia", "Marlena" }, { "Wren", "Searren" }, { "Thea", "Lann" }, { "Sari", "Lynn" }, { "Nial", "Lane" },
    { "Laya", "Laia" }, { "Gwyn", "Laia" }, { "Alair", "Luise" }, { "Ryan", "Dan" }, { "Sean", "Shiin" }, { "Crys", "Noin" },
    { "Adan", "Fuin" }, { "Aron", "Ruin" }, { "Kara", "Luna" }, { "Layan", "Laian" }, { "Layans", "Laians" },
};

static const u8 *find(u32 text)
{
    const u16 *distances = (const u16 *)&improved.places[improved.count];
    int first = 0, last = improved.count - 1;
    u32 distance = STORY - text;

    while (first <= last) {
        int middle = (first + last) / 2;
        if (distances[middle] == distance)
            return (const u8 *)improved.places[middle];
        if (distances[middle] < distance)
            first = middle + 1;
        else
            last = middle - 1;
    }
    return 0;
}

/* the option NAMES, as the text routines of the collection ask for it */
static int names_are_japanese(void)
{
    return SAVE8(0x3FDD) == 1 && SAVE8(0x3FDE) == 0xA4;
}

/* One letter after the other; 0 at the end. */
struct Reader {
    const u8 *next;
    u8 waiting[24];
    int count;
};

static int read_letter(struct Reader *reader)
{
    int letter = reader->count ? reader->waiting[--reader->count] : *reader->next++;

    while (letter & 0x80) {
        reader->waiting[reader->count++] = improved.pairs[letter & 0x7F][1];
        letter = improved.pairs[letter & 0x7F][0];
    }
    return letter;
}

/* text: address of a text of the game.  Returns the address of the better one, 0 = keep it. */
u32 ps3_text(u32 text)
{
    const u8 *packed = script_is_new(3) ? find(text) : 0;
    struct Reader reader;
    u8 word[WORD_ROOM];
    int place = HEADER, column = 0, breaks = 0, japanese = names_are_japanese();

    if (!packed)
        return 0;
    reader.next = packed;
    reader.count = 0;
    for (int i = 0; i < HEADER; i++)                      /* which flag of the story leads to another text */
        OUT(i) = R8(text - i);

    for (int letter = ' '; letter && place < ROOM - WORD_ROOM - 2;) {
        int length = 0, width = 0, capitals = 0;

        for (letter = read_letter(&reader); letter && letter != ' ' && length < WORD_ROOM - 10; letter = read_letter(&reader)) {
            if (letter == CAPITALS) {
                capitals = 1;
            } else if (letter == INSERTED_NAME || letter == INSERTED_NUMBER) {
                word[length++] = letter == INSERTED_NAME ? INSERT_NAME : INSERT_NUMBER;
                word[length++] = read_letter(&reader) - '0';
                width += letter == INSERTED_NAME ? NAME_WIDTH : NUMBER_WIDTH;
            } else if (letter < ' ') {
                for (const char *name = names[letter - 1][japanese]; *name; name++, width++)
                    word[length++] = capitals && *name >= 'a' ? *name - 'a' + 'A' : *name;
                capitals = 0;
            } else {
                word[length++] = letter;
                width++;
            }
        }
        if (column && column + 1 + width > LINE) {
            OUT(place++) = breaks++ ? NEXT_PAGE : NEXT_LINE;
            column = 0;
        } else if (column) {
            OUT(place++) = SPACE;
            column++;
        }
        for (int i = 0; i < length; i++)
            OUT(place++) = word[i];
        column += width;
    }
    OUT(place) = END;
    return FIRST_LETTER;
}
