/* ps4_plus.c - Phantasy Star IV: New Game Plus.
 *
 * Kept are the levels, techniques, skills and equipment of all eleven people, the things of the bag and the Meseta.  Things
 * of the story stay behind; whoever wore one gets the best that shops sell. */
#include "ps4.h"
#include "clear.h"

/* ---- the saves of the game: a copy of F100 to FAFF ---- */

enum { SAVE_NAME = 0x2002, SAVE_SUMS = 0x2014, SAVE_START = 0x2100, SAVE_LENGTH = 0xA00 };

static int save8(int slot, u32 address)
{
    return SAVE8(SAVE_START + SAVE_LENGTH * slot + address - 0xF100);
}

static int save16(int slot, u32 address)
{
    return save8(slot, address) << 8 | save8(slot, address + 1);
}

int ps4_saved_level(int slot)
{
    return slot >= 0 && slot < P4_SAVES ? save16(slot, P4_RECORD(0) + F_LEVEL) : 0;
}

u32 ps4_saved_meseta(int slot)
{
    if (slot < 0 || slot >= P4_SAVES)
        return 0;
    return (u32)save16(slot, P4_MESETA) << 16 | save16(slot, P4_MESETA + 2);
}

int ps4_is_used(int slot)
{
    if (slot < 0 || slot >= P4_SAVES)
        return 0;
    static const char name[] = "PHANTASY STAR 4";
    u32 sum = 0, noted = SAVE8(SAVE_SUMS + 2 * slot) << 8 | SAVE8(SAVE_SUMS + 1 + 2 * slot);
    int level = ps4_saved_level(slot);

    for (int i = 0; name[i]; i++)
        if (SAVE8(SAVE_NAME + i) != name[i])
            return 0;
    for (int i = 0; i < SAVE_LENGTH; i++)
        sum += SAVE8(SAVE_START + SAVE_LENGTH * slot + i);
    sum &= 0xFFFF;
    return sum && sum == noted && level >= 1 && level <= P4_HIGHEST_LEVEL;
}

/* ---- things ---- */

static int price(int thing)
{
    return P4ROM(P4_THING(thing) + THING_PRICE) << 8 | P4ROM(P4_THING(thing) + THING_PRICE + 1);
}

/* what somebody wears in the new game who wore this at the end */
static int instead_of(int thing)
{
    static const struct {
        u8 story, better;
    } replacements[] = { { 0x77, 0x6D }, { 0x39, 0x5E }, { 0x9B, 0x70 }, { 0x9C, 0x69 }, { 0x9D, 0x6A }, { 0x9F, 0x68 } };

    if (!thing || thing > P4_LAST_THING)
        return 0;
    for (unsigned k = 0; k < sizeof replacements / sizeof *replacements; k++)
        if (replacements[k].story == thing)
            return replacements[k].better;
    return price(thing) ? thing : 0;
}

/* ---- what follows from the things somebody wears: the game's own sums ---- */

static int added_by(int thing, int field)
{
    return (s8)P4ROM(P4_THING(thing) + field);
}

static void add_up(u32 record)
{
    int strength = P4RAM(record + F_STRENGTH), mental = P4RAM(record + F_MENTAL);
    int agility = P4RAM(record + F_AGILITY), dexterity = P4RAM(record + F_DEXTERITY);
    int attack = strength, defense = agility, magic_defense = mental;

    for (int place = 0; place < P4_WORN_PLACES; place++) {
        int thing = P4RAM(record + F_WORN + place);
        if (!thing || thing > P4_LAST_THING)
            continue;
        strength += added_by(thing, THING_STRENGTH);
        mental += added_by(thing, THING_MENTAL);
        agility += added_by(thing, THING_AGILITY);
        dexterity += added_by(thing, THING_DEXTERITY);
        attack += added_by(thing, THING_STRENGTH) + added_by(thing, THING_ATTACK);
        defense += added_by(thing, THING_AGILITY) + added_by(thing, THING_DEFENSE);
        magic_defense += added_by(thing, THING_MENTAL) + added_by(thing, THING_MAGIC_DEFENSE);
    }
    P4RAM(record + F_STRENGTH + WITH_THINGS) = strength;
    P4RAM(record + F_MENTAL + WITH_THINGS) = mental;
    P4RAM(record + F_AGILITY + WITH_THINGS) = agility;
    P4RAM(record + F_DEXTERITY + WITH_THINGS) = dexterity;
    p4_set_ram16(record + F_ATTACK, attack);
    p4_set_ram16(record + F_DEFENSE, defense);
    p4_set_ram16(record + F_MAGIC_DEFENSE, magic_defense);
}

/* The element of a weapon goes to its hand.  That of armor or a shield protects against the element. */
static void set_elements(u32 record)
{
    for (int k = 0; k < P4_ELEMENTS; k++)
        P4RAM(record + F_ELEMENTS + 2 * k) = 0;
    p4_set_ram16(record + F_WEAPON_ELEMENT, 0);

    for (int place = 0; place < P4_WORN_PLACES; place++) {
        int thing = P4RAM(record + F_WORN + place);
        if (!thing || thing > P4_LAST_THING)
            continue;
        int element = P4ROM(P4_THING(thing) + THING_ELEMENT), is_hand = place < 2;
        if (is_hand && P4ROM(P4_THING(thing) + THING_KIND) != P4_KIND_SHIELD)
            P4RAM(record + F_WEAPON_ELEMENT + place) = element;
        else if (element && element <= P4_ELEMENTS)
            P4RAM(record + F_ELEMENTS + 2 * (element - 1)) = 1;
    }
    for (int k = 0; k < P4_ELEMENTS; k++)
        if (!P4RAM(record + F_ELEMENTS + 2 * k))
            P4RAM(record + F_ELEMENTS + 2 * k) = P4RAM(record + F_ELEMENTS + 2 * k + 1);
}

void ps4_finish_person(u32 record)
{
    p4_set_ram16(record + F_STATE, 0);
    p4_set_ram16(record + F_HP, p4_ram16(record + F_MAX_HP));
    p4_set_ram16(record + F_TP, p4_ram16(record + F_MAX_TP));
    ps4_wear_things(record);
}

void ps4_wear_things(u32 record)
{
    for (int place = 0; place < P4_WORN_PLACES; place++)
        if (P4RAM(record + F_WORN + place) > P4_LAST_THING)
            P4RAM(record + F_WORN + place) = 0;
    add_up(record);
    set_elements(record);
}

/* ---- taking over ---- */

static void take_over_person(int slot, int who)
{
    u32 record = P4_RECORD(who);
    int level = save16(slot, record + F_LEVEL);

    if (level < 1 || level > P4_HIGHEST_LEVEL)
        return;
    for (int field = F_LEVEL; field < F_END; field++)
        P4RAM(record + field) = save8(slot, record + field);
    for (int place = 0; place < P4_WORN_PLACES; place++)
        P4RAM(record + F_WORN + place) = instead_of(P4RAM(record + F_WORN + place));
    ps4_finish_person(record);
}

void ps4_take_over(int slot)
{
    if (!ps4_is_used(slot))
        return;
    int was_plus = save8(slot, 0xF4E4 + P4_PLUS_MARK) == 'N', kept = 0;
    u32 meseta = ps4_saved_meseta(slot);

    P4_PLUS(P4_PLUS_CYCLE) = was_plus ? save8(slot, 0xF4E4 + P4_PLUS_CYCLE) + 1 : 1;
    P4_PLUS(P4_PLUS_MARK) = 'N';
    for (int who = 0; who < P4_PEOPLE; who++)
        take_over_person(slot, who);

    for (int i = 0; i < P4_BAG_PLACES; i++) {
        int thing = save8(slot, P4_BAG + i);
        if (thing && thing <= P4_LAST_THING && price(thing))
            P4RAM(P4_BAG + kept++) = thing;
    }
    while (kept < P4_BAG_PLACES)
        P4RAM(P4_BAG + kept++) = 0;

    if (meseta > 500 && meseta <= 9999999)
        for (int i = 0; i < 4; i++)
            P4RAM(P4_MESETA + i) = meseta >> (24 - 8 * i);
}

/* ---- is it still possible? ---- */

int ps4_can_plus(void)
{
    int is_new_game = P4_PLUS(P4_PLUS_MARK) != 'N' && p4_ram16(P4_RECORD(0) + F_LEVEL) == 1 && !p4_ram16(P4_MESETA) &&
                      p4_ram16(P4_MESETA + 2) == 500 && !P4RAM(0xF40A);

    return (clear_get() & CLR_PS4) && is_new_game && (ps4_is_used(0) || ps4_is_used(1) || ps4_is_used(2));
}
