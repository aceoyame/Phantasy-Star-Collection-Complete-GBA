/* ps2_nei.h - Phantasy Star II: the way to save Nei.
 *
 * The idea is that of Phantasy Star Generation 2, the text and the events are new:
 *     1. Whoever takes Nei along hears nineteen talks: she speaks up by herself, once for each arrival at a place.  At home she says
 *        what is missing.  Nothing needs a button.
 *     2. With all 19 held, the party fights Neifirst together after the answer "No".  Nei falls all the same.
 *     3. A twentieth, non-qualifying point marks the end of Climatrol. The Clone Labs keep her until she wakes.
 *     4. She joins again.  Her new things are in shops, and one is a swap with a cat. */
#ifndef PS2_NEI_H
#define PS2_NEI_H

#include "hw.h"

/* What has to be remembered: 16 bytes of the story area that the game saves and never uses. */
#define ROUTE(field) G8(0xC7E0u + (field))
enum RouteField {
    ROUTE_MARK,                                           /* 'N' = this is a New Game Plus */
    ROUTE_CYCLE,                                          /* how often the game was begun again */
    ROUTE_TALKS,                                          /* three bytes, one bit per talk */
    ROUTE_STATE = 5,                                      /* enum NeiState */
    ROUTE_SWAP,                                           /* bit 0: she has the necklace, bit 1: swapped for the claw */
    ROUTE_ASKED,                                          /* New Game Plus has been offered */
    ROUTE_FLAGS,                                          /* the flags below */
    ROUTE_CHATS,                                          /* how many of the small talks after her return have been told */
    ROUTE_SIZE = 16
};
enum RouteFlag {
    FLAG_OPEN = 1,                                        /* opened in the debug menu, before the way was always open */
    FLAG_NEW_THINGS = 2,                                  /* her new things are on sale */
    FLAG_VALUES_ARE_RIGHT = 4,                            /* see p2_repair_values(); has nothing to do with her */
    FLAG_CLIMATROL_POINT = 8,                             /* post-event point, never used for eligibility */
    FLAG_CALLED = 16                                      /* the Clone Labs have called */
};
enum NeiState { NEI_BEFORE, NEI_TOGETHER, NEI_LAB, NEI_WAKING, NEI_ALIVE };
enum { TALKS = 19, TALKS_IN_PLACES = 13, NEI_POINTS_MAX = TALKS + 1, SMALL_TALKS = 3 };

/* ps2_nei.c */
u32 ps2_text(u32 address);
int nei_lab_ready(int place);
int can_intervene(void);
int nei_wake_at(int place);
int nei_route(void);                                      /* is the way open in this game? */
int nei_is_plus(void);                                    /* is this a New Game Plus? */
int nei_talks(void);                                      /* how many talks have been held */
int nei_points(void);                                     /* includes the non-qualifying late point */
void nei_waits(void);                                     /* another scene was shown: she lets some time pass */
void nei_talk(void);                                      /* at once, without waiting: TALK or L with GENERATIONS, and a debug tool */
int nei_has_news(void);                                   /* with GENERATIONS: would that bring her way forward? */
int is_in_party(int who);
void nei_revive(void);                                    /* she is back, with new things, and joins if there is room */
void ps2_page(void);                                      /* her page in the ending */

/* ps2_nei_scenes.c */
void scene_talk(const char *text, int who);
void scene_bond(const char *text, int who, const char *status);
void scene_together(void);
void scene_waking(void);

/* ps2_things.c */
struct NewThing {
    u8 number;                                            /* takes the number of one of her first claws and clothes */
    char name[11];
    u16 price;
    u8 attack, defense;
};
enum { NEW_THINGS = 5, THING_ANIMAL_CLAW = 0x59 };
extern const struct NewThing new_things[NEW_THINGS];
int has_new_things(void);
void write_tables(void);                                  /* item and shop tables in work RAM, as this game needs them now */
int tables_are_old(void);
int sum_of_worn(int who, int field);                      /* attack or defense of everything a person wears */
void replace_old_things(void);
int letter_code(int letter);                              /* the game's own number of a letter */

/* the baggage room in the Central Tower: number of things, then the things */
#define BAGGAGE_COUNT    G8(0xC627)
#define BAGGAGE(i)       G8(0xC628 + (i))
enum { BAGGAGE_PLACES = 24 };

/* ps2_nei_tools.c */
int nei_debug(void);                                      /* NEI ROUTE in the debug menu; 1 = leave the START menu */

#endif
