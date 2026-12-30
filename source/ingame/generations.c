/* generations.c - the option Script and the packed texts.  See generations.h. */
#include "generations.h"

/* link_generations.ld finds a room for each of these */
#ifdef PORTABLE
#define IN_ROOM(name)
#else
#define IN_ROOM(name) __attribute__((section(".rodata.gen_" #name)))
#endif
enum {
    FAR_TEXT = 0x8000,                                    /* in the place of a text: the rest is its number in gen_far */
    CODE_GO_ON = 0x1F                                     /* the text goes on in another room; three bytes: how many words behind 08000000h */
};
struct People {
    u32 pairs;                                            /* where the dictionary is */
    struct { u32 key, place; } rows[];                    /* the number of the text in the game; where the words are */
};
enum { SECOND_GAME = 0x8000, LAST_KEY = 0xFFFF };
#ifdef PSC_GEN_TEXTS
#include PSC_GEN_TEXTS
#else
#include "gen_texts.h"
#endif

/* ---- the option ---- */

#define MARK(i) SAVE8(0x3FB0 + (i))
enum { BITS = 4, CHECK = 5, MARK_LENGTH = 6 };

static const u8 mark_letters[BITS] = { 'G', 'E', 'N', 1 };

static int option_bits(void)
{
    int bits = MARK(BITS);

    for (int i = 0; i < BITS; i++)
        if (MARK(i) != mark_letters[i])
            return 0;
    return (bits ^ 0xA5) == MARK(CHECK) ? bits : 0;
}

int script_is_new(int game)
{
    return option_bits() >> (game - 1) & 1;
}

/* The first letter is written last: if the power fails in between, no valid note is left. */
void script_set(int game, int is_new)
{
    int bit = 1 << (game - 1), bits = option_bits();

    bits = is_new ? bits | bit : bits & ~bit;
    MARK(0) = 0;
    for (int i = 1; i < BITS; i++)
        MARK(i) = mark_letters[i];
    MARK(BITS) = bits;
    MARK(CHECK) = bits ^ 0xA5;
    MARK(0) = mark_letters[0];
}

/* ---- the texts: a byte from 80h on stands for two others, see gen_script.py ---- */

int gen_page(int text, int page, char out[PAGE_ROOM])
{
    u8 waiting[24];
    int count = 0, here = 0, room = PAGE_ROOM;
#ifdef PORTABLE
    const u8 *next = text < FAR_TEXT ? gen_packed + text : gen_more + gen_far[text - FAR_TEXT];
#else
    const u8 *next = text < FAR_TEXT ? gen_packed + text : (const u8 *)gen_far[text - FAR_TEXT];
#endif

    for (;;) {
        int letter = count ? waiting[--count] : *next++;

#ifndef PORTABLE
        if (letter == CODE_GO_ON) {
            next = (const u8 *)(0x08000000u + 4u * (next[0] | next[1] << 8 | next[2] << 16));
            continue;
        }
#endif
        while (letter & 0x80) {
            waiting[count++] = gen_pairs[letter & 0x7F][1];
            letter = gen_pairs[letter & 0x7F][0];
        }
        if (!letter || (letter == '\f' && here == page)) {
            *out = 0;
            return letter != 0;
        }
        if (letter == '\f') {
            here++;
        } else if (here == page && room > 1) {
            *out++ = letter;
            room--;
        }
    }
}

/* ---- the people in the towns ----
 *
 * One packed text has everything that is said for one text of the game.  Its first page is a list: '?' if Yes or No follows, else '.';
 * then for each possibility the number of its first page and how many there are (both '0' + number), conditions, and ';'.  A condition is a
 * letter and two digits (hexadecimal), or S and four: one bit for each part of the story.
 *
 * These texts are packed tighter than the others, in codes of 12 bits: a letter, or from FIRST_LONG_PAIR on two other codes. */

enum { FIRST_LONG_PAIR = 0x100 };

#ifdef PORTABLE
#define PEOPLE       (&gen_people)
#define PLACE_OF(at) (gen_people_data + (at))
#else
/* written by install.py (the compiler must not take the 0 that it sees); 0: nobody */
#define PEOPLE       ((const struct People *)*(const volatile u32 *)&gen_far[gen_far_count])
#define PLACE_OF(at) ((const u8 *)(at))
#endif

#ifdef PORTABLE
struct PeopleRoom people_room;
#endif

static IN_SECTION(".people") const u8 *people_text(u32 key)
{
    const struct People *people = PEOPLE;

    if (people)
        for (int i = 0; people->rows[i].key != LAST_KEY; i++)
            if (people->rows[i].key == key)
                return PLACE_OF(people->rows[i].place);
    return 0;
}

static IN_SECTION(".people") int long_code(const u8 *data, int number)
{
    data += number / 2 * 3;
    return number & 1 ? data[1] >> 4 | data[2] << 4 : data[0] | (data[1] & 15) << 8;
}

static IN_SECTION(".people") void people_page(const u8 *text, int page, char out[PAGE_ROOM], u16 waiting[24])
{
    const u8 *pairs = PLACE_OF(PEOPLE->pairs);
    int count = 0, number = 0, here = 0, room = PAGE_ROOM;

    for (;;) {
        int code = count ? waiting[--count] : long_code(text, number++);

        while (code >= FIRST_LONG_PAIR) {
            waiting[count++] = long_code(pairs, 2 * (code - FIRST_LONG_PAIR) + 1);
            code = long_code(pairs, 2 * (code - FIRST_LONG_PAIR));
        }
        if (code == '\f')
            here++;
        if (!code || here > page) {
            *out = 0;
            return;
        }
        if (code != '\f' && here == page && room > 1) {
            *out++ = code;
            room--;
        }
    }
}

static IN_SECTION(".people") int hexadecimal(const char **at, int digits)
{
    int value = 0;

    for (; digits; digits--) {
        int letter = *(*at)++;
        value = value << 4 | (letter <= '9' ? letter - '0' : letter - 'A' + 10);
    }
    return value;
}

IN_SECTION(".people") int gen_words(int game, int number, int turn, int stage, int (*fits)(int what, int value), struct Words *words)
{
    struct PeopleRoom *room = PEOPLE_ROOM(game);
    int count = 0;

    words->game = game;
    words->text = people_text(number | (game == 2 ? SECOND_GAME : 0));
    if (!words->text)
        return 0;
    people_page(words->text, 0, room->list, room->waiting);
    words->is_question = room->list[0] == '?';
    for (const char *at = room->list + 1; *at; at++) {
        const char *first = at;
        int is_right = 1;

        for (at += 2; *at != ';';) {
            int what = *at++;
            if (what == 'S')
                is_right &= hexadecimal(&at, 4) >> stage;
            else
                is_right &= fits(what, hexadecimal(&at, 2)) != 0;
        }
        if ((is_right & 1) && count < (int)(sizeof room->found / sizeof *room->found))
            room->found[count++] = first;
    }
    if (!count)
        return 0;
    words->page = room->found[turn % count][0] - '0';
    words->pages = room->found[turn % count][1] - '0';
    return words->pages != 0;
}

IN_SECTION(".people") void gen_words_page(const struct Words *words, int page, char out[PAGE_ROOM])
{
    people_page(words->text, words->page + page, out, PEOPLE_ROOM(words->game)->waiting);
}

const struct Rule *gen_rule(int game, int talk, const struct Rule *before)
{
    for (const struct Rule *rule = before ? before + 1 : gen_rules; rule < gen_rules + RULES; rule++)
        if (rule->game == game && rule->talk == talk)
            return rule;
    return 0;
}
