/* party.c - see party.h */
#include <string.h>
#include "party.h"
#include "ps1.h"
#include "ps3.h"
#include "ps4.h"

/* Phantasy Star II, from ps2.h, which does not go together with the others in one file */
enum { P2_PART = 0xF600, P2_FIELD = 0x0C, P2_BUILDING = 0x10, P2_BATTLE = 0x14, P2_LAST = 0xC600, P2_PARTY = 0xC608 };
enum { P2_HP = 2, P2_MOST_HP = 4, P2_TP = 6, P2_MOST_TP = 8, P2_LEVEL = 0x0A, P2_BIGGEST = 4 };
void p2_member(int who, char *out);

static struct Party *party;                               /* the one that is filled in */

/* Does nothing for somebody whose values cannot be true: there is no party on a title page. */
static struct PartyPerson *add(int level, int hp, int most_hp, int tp, int most_tp)
{
    enum { MOST = 999, HIGHEST = 99 };

    if (party->people == PARTY_MOST || level < 1 || level > HIGHEST || most_hp < 1 || most_hp > MOST || hp > most_hp || tp > most_tp ||
        most_tp > MOST)
        return 0;
    struct PartyPerson *person = &party->person[party->people++];
    *person = (struct PartyPerson){ "", level, hp, most_hp, tp, most_tp };
    return person;
}

static void people_1(void)
{
    static const char *const names[PS1_PEOPLE] = { "Alisa", "Myau", "Tylon", "Lutz" };

    for (int who = 0; who < PS1_PEOPLE && who <= PS1_PARTY_LAST; who++) {
        u32 record = PS1_RECORD(who);
        struct PartyPerson *person = add(Z8(record + S_LEVEL), Z8(record + S_HP), Z8(record + S_MAX_HP), Z8(record + S_MP), Z8(record + S_MAX_MP));
        if (person)
            strcpy(person->name, names[who]);
    }
}

static void people_2(void)
{
    int part = G8(P2_PART);

    if (part != P2_FIELD && part != P2_BUILDING && part != P2_BATTLE)
        return;
    for (int place = 0; place < P2_BIGGEST && place <= G16(P2_LAST); place++) {
        int who = G16(P2_PARTY + 2 * place) & 7;
        u32 record = 0xC000 + 64 * who;
        struct PartyPerson *person = add(G8(record + P2_LEVEL) << 8 | G8(record + P2_LEVEL + 1), G16(record + P2_HP), G16(record + P2_MOST_HP),
                                        G16(record + P2_TP), G16(record + P2_MOST_TP));
        if (person)
            p2_member(who, person->name);
    }
}

static void people_3(void)
{
    for (int place = 0; place < PARTY_MOST && place <= PARTY3_LAST; place++) {
        u32 record = PERSON3(place);
        struct PartyPerson *person = add(G8(record + Q_LEVEL), G16(record + Q_HP), G16(record + Q_MAX_HP), G16(record + Q_TP),
                                        G16(record + Q_MAX_TP));
        if (person)
            p3_member(place, person->name);
    }
}

static void people_4(void)
{
    enum { CODE_A = 1, CODE_SMALL_A = 57, LETTERS = 26 };     /* as in ps4_party.c */

    for (int place = 0; place < P4_PARTY_PLACES; place++) {
        int who = P4RAM(P4_PARTY + place);
        if (who >= P4_PEOPLE)
            continue;
        u32 record = P4_RECORD(who);
        struct PartyPerson *person = add(p4_ram16(record + F_LEVEL), p4_ram16(record + F_HP), p4_ram16(record + F_MAX_HP),
                                        p4_ram16(record + F_TP), p4_ram16(record + F_MAX_TP));
        for (int i = 0; person && i < F_LEVEL; i++) {
            int code = P4RAM(record + i);
            if (code >= CODE_A && code < CODE_A + LETTERS)
                person->name[i] = 'A' + code - CODE_A;
            else if (code >= CODE_SMALL_A && code < CODE_SMALL_A + LETTERS)
                person->name[i] = 'a' + code - CODE_SMALL_A;
            else
                break;
        }
    }
}

void party_look(int game, struct Party *out)
{
    static void (*const look[])(void) = { people_1, people_2, people_3, people_4 };

    party = out;
    party->people = 0;
    look[game - 1]();
}
