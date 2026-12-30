/* generations.h - Script: Generations.  Party talks, scenes and changed lines for Phantasy Star I and II, in the spirit of the
 * remakes Generation:1 and Generation:2.  The words are new (generations_ps1.txt, generations_ps2.txt).
 *
 * The option is off at first: then both games are what they were.  Everything here belongs to a build with GENERATIONS defined;
 * without it (build.py --no-generations) none of it is in the ROM. */
#ifndef GENERATIONS_H
#define GENERATIONS_H

#include "hw.h"
#ifdef PSC_GEN_COUNTS
#include PSC_GEN_COUNTS
#else
#include "gen_counts.h"
#endif

/* ---- the option: six bytes at 3FB0 in the save memory, one bit for each game ---- */

int script_is_new(int game);                              /* game: 1, 2 or 3 */
void script_set(int game, int is_new);

/* ---- the texts ---- */

enum TalkFlag {
    TALK_AUTO = 1,                                        /* comes by itself */
    TALK_HINT = 2,                                        /* the next goal: may be heard again */
    TALK_GONE = 4,                                        /* II: Nei is dead */
    TALK_FIRST = 8,                                       /* II: not in a New Game Plus */
    TALK_TWO = 16,                                        /* II: somebody has to be with the hero */
    TALK_DISABLED = 64,                                  /* explicitly unmapped script-pack slot */
    TALK_EVENT = 128,                                     /* II: a scene that begins with a text of the game, see gen2_event() */
    LINE_QUESTION = 32                                    /* II: Yes or No follows the line */
};
enum { ANY_WORLD = 255, MOST_SEEN = 56, SEEN_BYTES = MOST_SEEN / 8 };
enum { MOST_SEEN_2 = 80 };                                /* II has three more bytes, see gen_ps2.c */

struct Talk1 {
    u16 text;
    u8 first, last;                                       /* part of the story */
    u8 world, party, has, lacks, flag, flags;             /* world: 0 to 2 in the open, 4 and more in this town */
};

struct Talk2 {
    u16 text;
    u8 first, last;                                       /* part of the story */
    u8 place_first, place_last, party, flags;
};

/* a line of the game itself that says more */
struct Line2 {
    u16 text, number;
    u8 flags;
};

/* Writes one page of a text.  Returns 1 if there is another one behind it. */
enum { PAGE_ROOM = 136 };
int gen_page(int text, int page, char out[PAGE_ROOM]);
extern const struct Talk1 gen1_talks[TALKS_1];
extern const struct Talk2 gen2_talks[TALKS_2];
extern const struct Line2 gen2_lines[LINES_2];

/* ---- more conditions, and what a talk gives: gen_rules[] in gen_texts.h, only for the talks that need them ---- */

enum RuleKind {
    RULE_NEED = 1,                                        /* somebody carries (I: or wears) this thing */
    RULE_ABSENT,                                          /* nobody has it */
    RULE_AFTER,                                           /* this other talk was heard */
    RULE_BEFORE,                                          /* it was not heard yet */
    RULE_FLAG,                                            /* II: this byte of the story (C700 + it) is set */
    RULE_NO_FLAG,
    RULE_TEXT,                                            /* II, events: with this text of the game */
    RULE_TAIL,                                            /* II, events: so many sentences of that text follow the scene */
    RULE_GIVES,                                           /* a thing; the talk waits until there is room for it */
    RULE_PAYS                                             /* Meseta */
};
struct Rule {
    u8 game, talk;
    u16 kind, value;
};
const struct Rule *gen_rule(int game, int talk, const struct Rule *before);   /* the next one after "before" (0: the first), or 0 */

/* The rooms of gen_ps2.c and generations.c are full: link_generations.ld puts this into others. */
#ifdef PORTABLE
#define IN_SECTION(name)
#else
#define IN_SECTION(name) __attribute__((section(name), noinline))
#endif

/* ---- the people in the towns: several things to say for one text of the game, each with conditions ---- */

/* The stack is too short for this, in II and much more so while a program for the Z80 runs: work RAM that is free at these moments
 * (docs/CODE_MAP.md; I: the page of Gaiden's menu, II: the layer of our windows, none of which is open then). */
struct PeopleRoom {
    char list[PAGE_ROOM], page[PAGE_ROOM];                /* page: for the caller */
    const char *found[12];
    u16 waiting[24];
};
#ifdef PORTABLE
extern struct PeopleRoom people_room;
#define PEOPLE_ROOM(game) (&people_room)
#else
#define PEOPLE_ROOM(game) ((struct PeopleRoom *)((game) == 2 ? 0x0203D940 : 0x0203D100))
_Static_assert(sizeof(void *) > 4 || sizeof(struct PeopleRoom) <= 0x180, "I: LINES_KEPT in hooks_generations.s stands behind it");
#endif

struct Words {
    const u8 *text;
    u8 page, pages;                                       /* the first one, and how many; 0 pages: what the game itself says */
    u8 is_question, game;
};
/* what a condition asks; the letter stands in the packed text, see people_text() in gen_script.py */
enum WordsIf { IF_WITH = 'W', IF_HAS = 'N', IF_HAS_NOT = 'A', IF_PLACE = 'T', IF_FLAG = 'F', IF_GONE = 'G' };
/* turn: how often this was asked for in a row.  Returns 0 if nobody says anything else than in the game. */
int gen_words(int game, int number, int turn, int stage, int (*fits)(int what, int value), struct Words *words);
void gen_words_page(const struct Words *words, int page, char out[PAGE_ROOM]);      /* page: 0 to pages - 1 */

/* ---- Phantasy Star I, gen_ps1.c ---- */

int gen1_find(int flags);                                 /* a talk that fits, is new and has these flags; -1 = none */
int gen1_talk(void);                                      /* the talk for the row Talk */
void gen1_heard(int talk);                                /* it is over: remembers it and gives what it promises */
int gen1_text(int talk);
void gen1_forget(void);                                   /* a new game */
void gen1_text_begins(void);                              /* the game is about to show one of its texts, see ps1_hooks.asm */
void gen1_next_letter(void);

/* ---- Phantasy Star II, gen_ps2.c ---- */

void gen2_tick(void);                                     /* once a frame, in every part of the game */
void gen2_talk(void);                                     /* TALK in the game's own menu, or L */
void gen2_home(void);                                     /* the party is put together: what the others did, and what they will do */
const struct Line2 *gen2_line(int number);                /* what this line of the game says now, 0 = what it always said */
int gen2_words(int number, struct Words *words);          /* what somebody in a town says instead of this text, or 0 */
u32 gen2_event(int number, u32 address);                  /* plays the scene that belongs to this text; where the text goes on, or 0 */
void gen2_forget(void);                                   /* a new game */

#endif
