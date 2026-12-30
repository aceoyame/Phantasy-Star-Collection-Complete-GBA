/* ps4_battle.c - Phantasy Star IV: what a battle pays, and what BUG FIXES decides in a battle.
 *
 * Both versions use these functions.  Their callers: hooks_ps4.s (GBA), collection/ps4_options.c (portable). */
#include "options.h"
#include "ps4.h"

enum { MOST = 9999999 };                      /* experience that somebody can have */

static int option(int place)
{
    u8 record[OPTION_RECORD_MAX];

    opt_load(4, record);
    return record[place];
}

/* Somebody who has fought with the others and is away now: he learns, too. */
int ps4_is_absent_learner(int who)
{
    for (int place = 0; place < P4_PARTY_PLACES; place++)
        if (P4RAM(P4_PARTY + place) == who)
            return 0;
    return P4RAM(P4_RECORD(who) + F_HAS_FOUGHT);
}

/* The experience of a whole battle, before it is divided among those who are alive. */
u32 ps4_battle_experience(u32 total)
{
    total *= option(OPT4_EXPERIENCE) + 1;
    if (total > MOST)
        total = MOST;
    return p4_ram16(P4_VEHICLE) ? total / 2 : total;      /* the original pays half in a vehicle */
}

/* A cure also gives back agility and dexterity.  In the original it does so even if there was nothing to cure, and ends what a technique
 * had added.  BUG FIXES: only if there was.  Effects: 13h poison, 14h paralysis, 15h death, 16h death, also of an android. */
int ps4_cure_restores_values(int effect, int state)
{
    enum { FIRST = 0x13 };
    static const u8 what_it_cures[4] = { 0x01, 0x02, 0x04, 0x44 };

    if (effect < FIRST || effect >= FIRST + 4 || state & what_it_cures[effect - FIRST])
        return 1;
    return !option(OPT4_BUG_FIXES);
}

/* A shield in one hand: does its element, against which it protects, also count for the weapon in the other hand?  In the original it does.
 * Most shields have none. */
int ps4_shield_adds_element(int thing)
{
    return P4ROM(P4_THING(thing) + THING_ELEMENT) && !option(OPT4_BUG_FIXES);
}

#ifndef PORTABLE

/* ---- what the GBA version had forgotten ---- */

struct Fighter {                              /* somebody in a battle of the GBA version */
    u8 values[62];
};
#define LOAD_FIGHTER ((void (*)(int who, struct Fighter *fighter))0x08836AA4)
#define PAY_AND_SHOW ((int (*)(void *enemies, struct Fighter *party, int count))0x088362D8)
#define TEST_BATTLE R8(0x02028F78)            /* a battle of the tools pays nothing */

/* They get as much as everybody in the party, until all meet again in the story. */
static void teach_absent_people(u32 experience)
{
    enum { REUNION = 0xDA };

    if (P4RAM(P4_STORY_FLAGS + REUNION / 8) & 0x80 >> REUNION % 8)
        return;
    for (int who = 0; who < P4_PEOPLE; who++) {
        u32 place = P4_RECORD(who) + F_EXPERIENCE, sum = p4_ram32(place) + experience;
        if (ps4_is_absent_learner(who))
            p4_set_ram32(place, sum < MOST ? sum : MOST);
    }
}

/* living = how many of the party share the experience */
u32 ps4_pay_experience(u32 total, int living)
{
    total = ps4_battle_experience(total);
    if (living)
        teach_absent_people(total / living);
    return total;
}

/* The battle has been won.  In a vehicle only the vehicle has fought, and so it got the experience, not the people in it. */
int ps4_battle_results(void *enemies, struct Fighter *party, int count)
{
    struct Fighter people[P4_PARTY_PLACES];

    if (p4_ram16(P4_VEHICLE) && !TEST_BATTLE) {
        party = people;
        for (count = 0; count < P4_PARTY_PLACES && P4RAM(P4_PARTY + count) < P4_PEOPLE; count++)
            LOAD_FIGHTER(P4RAM(P4_PARTY + count), &people[count]);
    }
    int result = PAY_AND_SHOW(enemies, party, count);

    /* what follows from new levels; for the party the game does it */
    if (option(OPT4_BUG_FIXES))
        for (int who = 0; who < P4_PEOPLE; who++)
            if (ps4_is_absent_learner(who))
                ps4_wear_things(P4_RECORD(who));
    return result;
}

#endif
