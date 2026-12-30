/* gen_ps1.c - Phantasy Star I, Script: Generations: which talk fits the moment.  The window is in ps1_menu.c.
 *
 * Generation:1 lets the party talk whenever the player asks for it, and has more scenes when somebody joins or something great
 * is done.  What was heard is kept in bytes of the save that the game never uses. */
#include "ps1.h"
#include "generations.h"

/* C3E0: the mark, then one bit for each talk */
#define NOTE     Z8(0xC3E0)
#define SEEN(i)  Z8(0xC3E1 + (i))
enum { NOTE_MARK = 0xA7 };

/* the story */
#define LUVENO        Z8(0xC504)                          /* 1 free, 7 his ship flies */
#define STORY_FLAG(n) Z8(0xC500 + (n))
enum { FLAG_LASHIEC_IS_DEAD = 0x16, THING_LETTER = 0x37 };

/* A new game has no notes, and gets none as long as the option is off. */
void gen1_forget(void)
{
    NOTE = 0;
    for (int i = 0; i < SEEN_BYTES; i++)
        SEEN(i) = 0;
}

static int is_seen(int talk)
{
    if (NOTE != NOTE_MARK) {
        gen1_forget();
        NOTE = NOTE_MARK;
    }
    return SEEN(talk >> 3) >> (talk & 7) & 1;
}

static void pay(u32 meseta)
{
    u32 all = Z8(PS1_MESETA) + 256u * Z8(PS1_MESETA + 1) + meseta;

    if (all > 0xFFFF)
        all = 0xFFFF;
    Z8(PS1_MESETA) = all;
    Z8(PS1_MESETA + 1) = all >> 8;
}

void gen1_heard(int talk)
{
    if ((gen1_talks[talk].flags & TALK_HINT) || is_seen(talk))
        return;
    SEEN(talk >> 3) |= 1 << (talk & 7);
    for (const struct Rule *rule = 0; (rule = gen_rule(1, talk, rule)) != 0;) {
        if (rule->kind == RULE_PAYS) {
            pay(rule->value);
        } else if (rule->kind == RULE_GIVES && PS1_THINGS < PS1_BAG_PLACES) {
            PS1_THING(PS1_THINGS) = rule->value;
            PS1_THINGS += 1;
        }
    }
}

int gen1_text(int talk)
{
    return gen1_talks[talk].text;
}

static int has_joined(int who)
{
    return Z8(PS1_RECORD(who) + S_LEVEL) != 0;
}

/* somebody carries or wears it */
static int is_there(int thing)
{
    for (int i = 0; i < PS1_THINGS && i < PS1_BAG_PLACES; i++)
        if (PS1_THING(i) == thing)
            return 1;
    for (int who = 0; who < PS1_PEOPLE; who++)
        for (int place = 0; place < 3; place++)
            if (has_joined(who) && Z8(PS1_RECORD(who) + S_WORN + place) == thing)
                return 1;
    return 0;
}

/* how far the story is */
static int gen1_stage(void)
{
    if (STORY_FLAG(FLAG_LASHIEC_IS_DEAD))
        return 13;
    if (LUVENO >= 7)                                      /* from here on the order is free: count the great things */
        return 6 + 2 * is_there(0x1F) + is_there(0x18) + is_there(0x0F) + is_there(0x30) + is_there(0x3C);
    if (LUVENO)
        return 5;
    if (has_joined(3))
        return 4;
    if (is_there(THING_LETTER))
        return 3;
    return has_joined(2) ? 2 : has_joined(1);
}

static int rules_fit(int talk)
{
    for (const struct Rule *rule = 0; (rule = gen_rule(1, talk, rule)) != 0;) {
        int is_wrong = 0;

        switch (rule->kind) {
        case RULE_NEED: is_wrong = !is_there(rule->value); break;
        case RULE_ABSENT: is_wrong = is_there(rule->value); break;
        case RULE_AFTER: is_wrong = !is_seen(rule->value); break;
        case RULE_BEFORE: is_wrong = is_seen(rule->value); break;
        case RULE_GIVES: is_wrong = PS1_THINGS >= PS1_BAG_PLACES; break;
        }
        if (is_wrong)
            return 0;
    }
    return 1;
}

/* Towns have the number of their picture in PS1_WORLD, several share one; their own number is in PS1_NEXT_WORLD. */
static int fits(const struct Talk1 *talk, int stage)
{
    if (stage < talk->first || stage > talk->last || (talk->world != ANY_WORLD && talk->world != PS1_NEXT_WORLD))
        return 0;
    for (int who = 0; who < PS1_PEOPLE; who++)            /* the dead do not talk */
        if (talk->party >> who & 1 && !(has_joined(who) && Z8(PS1_RECORD(who) + S_ALIVE) & 1))
            return 0;
    return (!talk->has || is_there(talk->has)) && (!talk->lacks || !is_there(talk->lacks)) &&
           (!talk->flag || STORY_FLAG(talk->flag));
}

/* ---- the people in the towns ----
 *
 * The game takes its texts letter by letter from a packed script.  When it begins with one for which there are other words, it gets those,
 * line by line: the first letter comes from here, the others stand where the game keeps a word of its dictionary. */

#define WANTED_ENTRY  (Z8(0xDEB5) | Z8(0xDEB6) << 8)      /* of the table of texts at 8000h; ps1_hooks.asm writes it */
#define OWN_LETTERS   Z8(0xDEB3)                          /* the bank for the game's own letters, 0: they come from here */
#define NEXT_LETTER   Z8(0xDEB4)
#define SAID_PAGE     Z8(0xDEB7)
#define SAID_LINE     Z8(0xDEB8)
#define SAID_STEP     Z8(0xDEB9)                          /* enum Step */
#define ASKED_AGAIN   Z8(0xDEBA)                          /* how often the same person was asked in a row */
#define LAST_ENTRY(i) Z8(0xDEBB + (i))
#define WORD_LETTER(i) Z8(0xDFB0 + (i))
#define WORD_NEXT(i)  Z8(0xDFD0 + (i))
#define WORD_LENGTH   Z8(0xDFD2)
enum { TABLE = 0x8000, OWN_BANK = 0x1A, WORDS_BEGIN = 0xDFB0, LINE_MOST = 29 };
enum Step { STEP_LINE, STEP_BEHIND_LINE };
enum { CODE_NEW_LINE = 0x64, CODE_WAIT = 0x65, CODE_END = 0x66, CODE_WAIT_AND_END = 0x68 };

static int is_so(int what, int value)
{
    switch (what) {
    case IF_WITH:
        for (int who = 0; who < PS1_PEOPLE; who++)
            if (value >> who & 1 && !(has_joined(who) && Z8(PS1_RECORD(who) + S_ALIVE) & 1))
                return 0;
        return 1;
    case IF_HAS: return is_there(value);
    case IF_HAS_NOT: return !is_there(value);
    case IF_PLACE: return PS1_NEXT_WORLD == value;
    case IF_FLAG: return STORY_FLAG(value);
    }
    return 0;
}

static int find_words(struct Words *words)
{
    return gen_words(1, (WANTED_ENTRY - TABLE) / 3, ASKED_AGAIN, gen1_stage(), is_so, words);
}

void gen1_text_begins(void)
{
    struct Words words;
    int entry = WANTED_ENTRY;

    OWN_LETTERS = OWN_BANK;
    if (!script_is_new(1))
        return;
    ASKED_AGAIN = entry == (LAST_ENTRY(0) | LAST_ENTRY(1) << 8) ? ASKED_AGAIN + 1 : 0;
    LAST_ENTRY(0) = entry;
    LAST_ENTRY(1) = entry >> 8;
    if (!find_words(&words))
        return;
    OWN_LETTERS = 0;
    SAID_PAGE = SAID_LINE = 0;
    SAID_STEP = STEP_LINE;
}

static int letter_code(int letter)
{
    static const char signs[] = ".:`',-!?()";               /* from 3Fh on */

    if (letter >= '0' && letter <= '9')
        return 1 + letter - '0';
    if (letter >= 'A' && letter <= 'Z')
        return 11 + letter - 'A';
    if (letter >= 'a' && letter <= 'z')
        return 37 + letter - 'a';
    if (letter == ';')
        letter = ',';
    for (int i = 0; signs[i]; i++)
        if (letter == signs[i])
            return 0x3F + i;
    return 0;
}

/* One line; returns 1 if another one is behind it. */
static int give_line(const char *letter)
{
    for (int line = SAID_LINE; line; letter++)
        if (*letter == '\n')
            line--;
    NEXT_LETTER = letter_code(*letter++);
    int length = 0;
    for (; *letter && *letter != '\n' && length < LINE_MOST; letter++)
        WORD_LETTER(length++) = letter_code(*letter);
    WORD_NEXT(0) = WORDS_BEGIN & 255;
    WORD_NEXT(1) = WORDS_BEGIN >> 8;
    WORD_LENGTH = length;
    return *letter == '\n';
}

void gen1_next_letter(void)
{
    char *page = PEOPLE_ROOM(1)->page;
    struct Words words;

    if (!find_words(&words) || SAID_PAGE >= words.pages) {   /* everything is said */
        OWN_LETTERS = OWN_BANK;
        NEXT_LETTER = words.text && !words.is_question ? CODE_WAIT_AND_END : CODE_END;
        return;
    }
    if (SAID_STEP == STEP_LINE) {
        gen_words_page(&words, SAID_PAGE, page);
        if (give_line(page)) {
            SAID_LINE += 1;
            SAID_STEP = STEP_BEHIND_LINE;
        } else {
            SAID_LINE = 0;
            SAID_PAGE += 1;
            SAID_STEP = SAID_PAGE < words.pages ? STEP_BEHIND_LINE : STEP_LINE;
        }
        return;
    }
    NEXT_LETTER = SAID_LINE ? CODE_NEW_LINE : CODE_WAIT;
    SAID_STEP = STEP_LINE;
}

int gen1_find(int flags)
{
    int stage = gen1_stage();

    for (int talk = 0; talk < TALKS_1; talk++)
        if (gen1_talks[talk].flags == flags && !(flags == TALK_HINT ? 0 : is_seen(talk)) && fits(&gen1_talks[talk], stage) &&
            rules_fit(talk))
            return talk;
    return -1;
}

/* First what the player has missed, then what is new here, then the next goal. */
int gen1_talk(void)
{
    int talk = gen1_find(TALK_AUTO);

    if (talk < 0)
        talk = gen1_find(0);
    return talk < 0 ? gen1_find(TALK_HINT) : talk;
}
