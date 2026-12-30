/* ps2_people.c - Phantasy Star II: names, things and levels of the people. */
#include "ui.h"
#include "ps2.h"
#include "ps2_nei.h"

/* ---- names ---- */

/* from the game's own number of a letter; 0 = end of the name */
static int letter_of(int code)
{
    if (code == 0)
        return ' ';
    if (code <= 10)
        return '0' + code - 1;
    if (code <= 36)
        return 'A' + code - 11;
    if (code <= 62)
        return 'a' + code - 37;
    return code == 0x46 ? '-' : 0;
}

/* Names are filled up with blanks; those at the end are cut off. */
char *p2_name(char *out, u32 address, int length)
{
    char *end = out;

    for (int i = 0; i < length; i++) {
        int letter = letter_of(P2ROM(address + i));
        if (!letter)
            break;
        *out++ = letter;
        if (letter != ' ')
            end = out;
    }
    *end = 0;
    return end;
}

void p2_item(int item, char *out)
{
    char *end = out;

    for (int i = 0; i < ITEM_NAME_LENGTH; i++) {
        int letter = letter_of(P2T(P2_ITEM(item & ITEM_MASK) + ITEM_NAME + i));
        if (!letter)
            break;
        *out++ = letter;
        if (letter != ' ')
            end = out;
    }
    *end = 0;
}

void p2_member(int who, char *out)
{
    for (int i = 0; i < 4; i++) {
        int letter = letter_of(G8(PLAYER_NAMES + 4 * who + i));
        if (!letter || letter == ' ')
            break;
        *out++ = letter;
    }
    *out = 0;
}

/* ---- things ---- */

int p2_give(int who, int item)
{
    u32 person = PERSON(who);
    int count = G8(person + P_THING_COUNT);

    if (count >= THING_PLACES)
        return 0;
    G8(person + P_THINGS + count) = item;
    G8(person + P_THING_COUNT) = count + 1;
    return 1;
}

int p2_who(const char *question)
{
    char names[BIGGEST_PARTY][8];
    const char *lines[BIGGEST_PARTY];
    int count = PARTY_LAST + 1;

    if (count > BIGGEST_PARTY)
        count = BIGGEST_PARTY;
    for (int place = 0; place < count; place++) {
        p2_member(PARTY(place), names[place]);
        lines[place] = names[place];
    }
    ui_help(question, 0);
    int place = ui_list(20, 0, 10, lines, count, 0);
    ui_restore(20, 0, 10, 8);
    return place < 0 ? -1 : PARTY(place);
}

/* ---- levels ---- */

/* One row of the level table: experience needed (4), then what the level adds: HP, TP, five statistics, attack, defense,
 * and in one byte the techniques learned for battle and for the field.  The first row is level 1 itself. */
enum { LEVEL_ROW = 14, ROW_VALUES = 4, VALUES = 9, ROW_TECHNIQUES = 13 };
enum { VALUE_HP, VALUE_TP, VALUE_STATISTICS, VALUE_ATTACK = 7, VALUE_DEFENSE = 8 };

static u32 rom24(u32 address)
{
    return (u32)P2ROM(address) << 16 | (u32)P2ROM(address + 1) << 8 | P2ROM(address + 2);
}

static u32 level_table(int who)
{
    return rom24(P2_LEVELS + 4 * who + 1);
}

/* Puts on five new things and leaves nothing else in the bag but three kinds of medicine. */
static void replace_all_things(u32 person, const u8 *new_things)
{
    enum { TRIMATE = 0x13, STAR_MIST = 0x15, MOON_DEW = 0x16, RIGHT_HAND = 1, LEFT_HAND = 2 };
    int count = 0;

    for (int i = 0; i < THING_PLACES; i++)
        G8(person + P_THINGS + i) = 0;
    for (int place = 0; place < WORN_PLACES; place++) {
        int item = new_things[place];
        int is_second_half = place == LEFT_HAND && item == new_things[RIGHT_HAND];        /* of a two-handed weapon */
        G8(person + P_WORN + place) = item;
        if (item && !is_second_half)
            G8(person + P_THINGS + count++) = ITEM_WORN | item;
    }
    G8(person + P_THINGS + count++) = TRIMATE;
    G8(person + P_THINGS + count++) = STAR_MIST;
    G8(person + P_THINGS + count++) = MOON_DEW;
    G8(person + P_THING_COUNT) = count;
}

/* new_things: head, right hand, left hand, body, feet; 0 = the person keeps what he has. */
void p2_set_level(int who, int level, const u8 *new_things)
{
    u32 person = PERSON(who), table = level_table(who);
    int values[VALUES], battle_techniques = 0, field_techniques = 0;

    for (int k = 0; k < VALUES; k++)
        values[k] = 0;
    for (int row = 0; row < level; row++) {
        u32 at = table + LEVEL_ROW * row;
        for (int k = 0; k < VALUES; k++)
            values[k] += P2ROM(at + ROW_VALUES + k);
        battle_techniques += P2ROM(at + ROW_TECHNIQUES) >> 4;
        field_techniques += P2ROM(at + ROW_TECHNIQUES) & 15;
    }
    u32 experience = level > 1 ? rom24(table + LEVEL_ROW * (level - 1) + 1) : 0;

    if (new_things)
        replace_all_things(person, new_things);
    G16(person + P_STATUS) = 0;
    G16(person + P_HP) = G16(person + P_MAX_HP) = values[VALUE_HP];
    G16(person + P_TP) = G16(person + P_MAX_TP) = values[VALUE_TP];
    G16(person + P_LEVEL) = level;
    G16(person + P_EXPERIENCE) = experience >> 16;
    G16(person + P_EXPERIENCE + 2) = experience;
    for (int k = 0; k < 5; k++)
        G16(person + P_STATISTICS + 2 * k) = values[VALUE_STATISTICS + k];
    G16(person + P_BARE_ATTACK) = values[VALUE_ATTACK];
    G16(person + P_ATTACK) = values[VALUE_ATTACK] + sum_of_worn(who, ITEM_ATTACK);
    G16(person + P_DEFENSE) = values[VALUE_DEFENSE] + sum_of_worn(who, ITEM_DEFENSE);
    G8(person + P_TECHNIQUES) = battle_techniques;
    G8(person + P_TECHNIQUES + 1) = field_techniques;
}

#ifdef GENERATIONS
/* Somebody learns at home.  Returns the new level, or 0 if it stays the same. */
int p2_learn(int who, u32 gain)
{
    u32 person = PERSON(who), table = level_table(who);
    u32 experience = ((u32)G16(person + P_EXPERIENCE) << 16 | G16(person + P_EXPERIENCE + 2)) + gain;
    int level = G16(person + P_LEVEL), before = level;

    if (level < 1 || level >= HIGHEST_LEVEL)
        return 0;
    for (; level < HIGHEST_LEVEL && experience >= rom24(table + LEVEL_ROW * level + 1); level++) {
        u32 at = table + LEVEL_ROW * level + ROW_VALUES;
        int techniques = P2ROM(at - ROW_VALUES + ROW_TECHNIQUES);

        G16(person + P_MAX_HP) += P2ROM(at + VALUE_HP);
        G16(person + P_HP) += P2ROM(at + VALUE_HP);
        G16(person + P_MAX_TP) += P2ROM(at + VALUE_TP);
        G16(person + P_TP) += P2ROM(at + VALUE_TP);
        for (int k = 0; k < 5; k++)
            G16(person + P_STATISTICS + 2 * k) += P2ROM(at + VALUE_STATISTICS + k);
        G16(person + P_BARE_ATTACK) += P2ROM(at + VALUE_ATTACK);
        G16(person + P_ATTACK) += P2ROM(at + VALUE_ATTACK);
        G16(person + P_DEFENSE) += P2ROM(at + VALUE_DEFENSE);
        G8(person + P_TECHNIQUES) += techniques >> 4;
        G8(person + P_TECHNIQUES + 1) += techniques & 15;
    }
    G16(person + P_EXPERIENCE) = experience >> 16;
    G16(person + P_EXPERIENCE + 2) = experience;
    G16(person + P_LEVEL) = level;
    return level > before ? level : 0;
}
#endif

/* In games that were begun with the releases R9 to R11, the first attack and defense were computed without the things that everybody
 * wears at the beginning.  The game itself puts the attack right with the next change, but it only adds to the defense and subtracts
 * from it, so that stayed too low.
 *
 * Every new level adds between half and one and a half times what the table says, by chance.  Somebody with less than the smallest
 * possible sum shows that this is such a game; most people of the later story still have level 1.  Then everybody who is nearer to a
 * too low defense than to a right one gets what is missing.  This is done once in every game. */
void p2_repair_values(void)
{
    static const u8 defense_of_first_things[PEOPLE] = { 7, 10, 18, 7, 7, 18, 12, 8 };
    int is_too_low[PEOPLE], is_such_a_game = 0;

    if (ROUTE(ROUTE_FLAGS) & FLAG_VALUES_ARE_RIGHT)
        return;
    ROUTE(ROUTE_FLAGS) |= FLAG_VALUES_ARE_RIGHT;
    for (int who = 0; who < PEOPLE; who++) {
        u32 person = PERSON(who), table = level_table(who);
        int level = G16(person + P_LEVEL), attack = G16(person + P_BARE_ATTACK) + sum_of_worn(who, ITEM_ATTACK);
        int defense = G16(person + P_DEFENSE) - sum_of_worn(who, ITEM_DEFENSE), smallest = 0, middle = 0;

        for (int row = 0; row < level && row < HIGHEST_LEVEL; row++) {
            int gain = P2ROM(table + LEVEL_ROW * row + ROW_VALUES + VALUE_DEFENSE);
            smallest += row ? gain / 2 : gain;
            middle += gain;
        }
        middle -= (level - 1) / 2;                        /* the game rounds down */
        if (defense < smallest)
            is_such_a_game = 1;
        is_too_low[who] = defense < middle - defense_of_first_things[who] / 2;
        if (G16(person + P_ATTACK) < attack)
            G16(person + P_ATTACK) = attack;
    }
    for (int who = 0; who < PEOPLE && is_such_a_game; who++)
        if (is_too_low[who])
            G16(PERSON(who) + P_DEFENSE) += defense_of_first_things[who];
}
