/* ps2_things.c - Phantasy Star II: the tables of the things and of the shops, and what changes in them.
 *
 * The cartridge cannot be changed for one game only, so the game reads both tables from copies in work RAM, which are written here.
 *     Nei's new things: her first claws and clothes do not fit after she has come back.  Five of their numbers become new things
 *     with other names, prices and values.
 *     BUG FIXES: the Laconian dagger gets the values it was meant to have.
 *     CUT CONTENT: two more things in a shop of Aukba. */
#include "options.h"
#include "ps2.h"
#include "ps2_nei.h"
#ifdef GENERATIONS
#include "generations.h"
#endif

#define TABLES_STATE  R32(0x0203C900)                     /* bits 16-31: TABLES_MARK, 8-15: GAME_PART, 0-7: enum Change */
enum { TABLES_MARK = 0x4E45, ITEMS = 128, SHOPS = 25, SHOP_SIZE = 6, SHELVES = 5 };

const struct NewThing new_things[NEW_THINGS] = {
    { 0x59, "ANIMALCLAW", 31000, 68, 8 },
    { 0x60, "SABER CLAW", 26000, 50, 5 },
    { 0x18, "THNDRCROWN", 27000, 0, 44 },
    { 0x2C, "LACONVEST ", 30000, 0, 72 },
    { 0x40, "WIND SHOES", 11600, 4, 14 },
};

/* What the shops sell then.  0 = the old thing is not sold any more. */
static const struct {
    u8 shop, shelf, thing;
} shop_changes[] = { { 0x01, 2, 0 }, { 0x02, 3, 0 }, { 0x03, 1, 0 }, { 0x06, 1, 0 }, { 0x15, 0, 0x60 }, { 0x14, 2, 0x2C } };

/* Old things with one of the five numbers become what she would have bought next. */
static const struct {
    u8 old, better;
} replacements[] = { { 0x59, 0x63 }, { 0x60, 0x63 }, { 0x18, 0x1F }, { 0x2C, 0x2F }, { 0x40, 0x42 } };

int letter_code(int letter)
{
    if (letter >= '0' && letter <= '9')
        return letter - '0' + 1;
    if (letter >= 'A' && letter <= 'Z')
        return letter - 'A' + 11;
    if (letter >= 'a' && letter <= 'z')
        return letter - 'a' + 37;
    switch (letter) {
    case ',': return 0x3F;
    case '.': return 0x40;
    case ';': return 0x41;
    case '"': return 0x42;
    case '?': return 0x43;
    case '!': return 0x44;
    case '\'': return 0x45;
    case '-': return 0x46;
    case '~': return 0x47;                                /* three dots */
    }
    return 0;
}

/* ---- what changes ---- */

enum Change { NEW_THINGS_OF_NEI = 1, RIGHT_DAGGER = 2, CUT_SHOP_THINGS = 4 };

int has_new_things(void)
{
    return ROUTE(ROUTE_STATE) == NEI_ALIVE || (ROUTE(ROUTE_FLAGS) & FLAG_NEW_THINGS);
}

static void write_new_items(void)
{
    for (int k = 0; k < NEW_THINGS; k++) {
        const struct NewThing *thing = &new_things[k];
        u32 item = P2_ITEM(thing->number);

        for (int i = 0; i < ITEM_NAME_LENGTH; i++)
            P2T(item + i) = letter_code(thing->name[i]);
        P2T(item + ITEM_PRICE) = thing->price >> 8;
        P2T(item + ITEM_PRICE + 1) = thing->price;
        P2T(item + ITEM_ATTACK) = thing->attack;
        P2T(item + ITEM_DEFENSE) = thing->defense;
    }
}

static void change_shops(void)
{
    for (unsigned k = 0; k < sizeof shop_changes / sizeof *shop_changes; k++) {
        u32 shop = P2_SHOPS + SHOP_SIZE * shop_changes[k].shop;
        int shelf = shop_changes[k].shelf;

        if (shop_changes[k].thing) {
            P2SHOPS(shop + shelf) = shop_changes[k].thing;
            continue;
        }
        for (int i = shelf; i < SHELVES; i++)                                 /* the others move up */
            P2SHOPS(shop + i) = P2SHOPS(shop + i + 1);
        P2SHOPS(shop + SHELVES) = 0;
    }
}

static int wanted_changes(void)
{
    u8 options[OPTION_RECORD_MAX];

    opt_load(2, options);
    return (has_new_things() ? NEW_THINGS_OF_NEI : 0) | (options[OPT_BUG_FIXES] ? RIGHT_DAGGER : 0) |
           (options[OPT_CUT_CONTENT] ? CUT_SHOP_THINGS : 0);
}

/* ---- the Laconian dagger: 4 for attack and 22 for defense are a mistake of the original ---- */

enum { LACONIAN_DAGGER = 0x69 };
static const u8 dagger_values[2][2] = { { 4, 22 }, { 45, 7 } };              /* attack, defense: original, right */

/* The attack of a person is always his own one and that of his things.  If it is not, the option was changed while he wore the dagger, or
 * the save comes from a time with the other setting. */
static void correct_dagger_wearers(int is_right)
{
    const u8 *now = dagger_values[is_right], *before = dagger_values[!is_right];

    for (int who = 0; who < PEOPLE; who++) {
        u32 person = PERSON(who);
        int daggers = 0, attack = G16(person + P_BARE_ATTACK) + sum_of_worn(who, ITEM_ATTACK);

        for (int place = 0; place < WORN_PLACES; place++)
            daggers += (G8(person + P_WORN + place) & ITEM_MASK) == LACONIAN_DAGGER;
        if (daggers && G16(person + P_ATTACK) == attack + daggers * (before[0] - now[0])) {
            G16(person + P_ATTACK) = attack;
            G16(person + P_DEFENSE) += daggers * (now[1] - before[1]);
        }
    }
}

static void write_dagger(int is_right)
{
    P2T(P2_ITEM(LACONIAN_DAGGER) + ITEM_ATTACK) = dagger_values[is_right][0];
    P2T(P2_ITEM(LACONIAN_DAGGER) + ITEM_DEFENSE) = dagger_values[is_right][1];
    correct_dagger_wearers(is_right);
}

/* ---- the tables ---- */

/* The game had two more things for this shop. */
static void add_cut_shop_things(void)
{
    enum { AUKBA_THINGS = 16, FIRST_EMPTY_SHELF = 2, THING_T = 0x7E, THING_H = 0x7F };

    P2SHOPS(P2_SHOPS + SHOP_SIZE * AUKBA_THINGS + FIRST_EMPTY_SHELF) = THING_T;
    P2SHOPS(P2_SHOPS + SHOP_SIZE * AUKBA_THINGS + FIRST_EMPTY_SHELF + 1) = THING_H;
}

/* Is another part of the game (field, building, battle) running than when the tables were written?  Another game of the collection may
 * have used this memory in between. */
int tables_are_old(void)
{
    return TABLES_STATE >> 8 != (TABLES_MARK << 8 | GAME_PART);
}

/* Writes the tables if they are old or if something has to change in them. */
void write_tables(void)
{
    int changes = wanted_changes();
    u32 wanted = (u32)TABLES_MARK << 16 | GAME_PART << 8 | changes;

    if (TABLES_STATE == wanted)
        return;
    for (u32 address = P2_ITEM(0); address < P2_ITEM(ITEMS); address++)
        P2T(address) = P2ROM(address);
    for (u32 address = P2_SHOPS; address < P2_SHOPS + SHOPS * SHOP_SIZE; address++)
        P2SHOPS(address) = P2ROM(address);
    if (changes & NEW_THINGS_OF_NEI) {
        write_new_items();
        change_shops();
    }
    if (changes & CUT_SHOP_THINGS)
        add_cut_shop_things();
    write_dagger(changes & RIGHT_DAGGER ? 1 : 0);
    TABLES_STATE = wanted;
}

/* A new game computes the first attack and defense of everybody, long before the first step in the field (hooks_ps2_ps3.s). */
void ps2_new_party(void)
{
#ifdef GENERATIONS
    gen2_forget();
#endif
    TABLES_STATE = 0;
    write_tables();
}

int sum_of_worn(int who, int field)
{
    int sum = 0;

    for (int place = 0; place < WORN_PLACES; place++) {
        int item = G8(PERSON(who) + P_WORN + place) & ITEM_MASK;
        if (item)
            sum += P2T(P2_ITEM(item) + field);
    }
    return sum;
}

static void replace(u32 address)
{
    int value = G8(address);

    for (unsigned k = 0; k < sizeof replacements / sizeof *replacements; k++)
        if ((value & ITEM_MASK) == replacements[k].old)
            G8(address) = (value & ITEM_WORN) | replacements[k].better;
}

void replace_old_things(void)
{
    for (int who = 0; who < PEOPLE; who++) {
        u32 person = PERSON(who);
        int attack = sum_of_worn(who, ITEM_ATTACK), defense = sum_of_worn(who, ITEM_DEFENSE);

        for (int i = 0; i < WORN_PLACES; i++)
            replace(person + P_WORN + i);
        for (int i = 0; i < THING_PLACES; i++)
            replace(person + P_THINGS + i);
        G16(person + P_ATTACK) += sum_of_worn(who, ITEM_ATTACK) - attack;
        G16(person + P_DEFENSE) += sum_of_worn(who, ITEM_DEFENSE) - defense;
    }
    for (int i = 0; i < BAGGAGE_PLACES; i++)
        replace(0xC628 + i);
}
