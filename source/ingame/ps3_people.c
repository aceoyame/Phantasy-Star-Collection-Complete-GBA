/* ps3_people.c - Phantasy Star III: names, things and levels of the people. */
#include "ui.h"
#include "ps3.h"

u32 rom3_16(u32 address)
{
    return (u32)P3ROM(address) << 8 | P3ROM(address + 1);
}

u32 rom3_32(u32 address)
{
    return rom3_16(address) << 16 | rom3_16(address + 2);
}

static u32 ram32(u32 address)
{
    return (u32)G16(address) << 16 | G16(address + 2);
}

/* ---- names ---- */

enum { NAME_END = 0xFC, NAME_BLANK = 0x1F };

static char *copy_name(char *out, u32 address, int length)
{
    for (int i = 0; i < length; i++) {
        int letter = P3ROM(address + i);
        if (letter == NAME_END)
            break;
        *out++ = letter == NAME_BLANK ? ' ' : letter;
    }
    *out = 0;
    return out;
}

void p3_item(int item, char *out)
{
    copy_name(out, P3_ITEM_NAMES + rom3_32(P3_ITEM(item) + ITEM3_NAME), 10);
}

char *p3_enemy(int row, char *out)
{
    u32 enemy = row < P3_SMALL_ENEMIES ? P3_SMALL_ENEMY(row) : P3_LARGE_ENEMY(row - P3_SMALL_ENEMIES);

    return copy_name(out, P3_ENEMY_NAMES + rom3_16(enemy + 8), 10);
}

void p3_member(int place, char *out)
{
    for (int i = 0; i < 6; i++) {
        int letter = G8(PERSON3(place) + Q_NAME + i);
        if (letter == NAME_END || letter <= ' ')
            break;
        *out++ = letter;
    }
    *out = 0;
}

/* ---- things ---- */

int p3_give(int place, int item)
{
    u32 bag = BAG3(place);
    int used = G16(bag);                                  /* bytes: two for each thing */

    if (used >= 2 * BAG3_PLACES)
        return 0;
    G16(bag) = used + 2;
    G16(bag + 2 + used) = item << 4;
    return 1;
}

void p3_wear(u32 person, int item, int sign)
{
    u32 thing = P3_ITEM(item);

    G16(person + Q_ATTACK) += sign * P3ROM(thing + ITEM3_ATTACK);
    G16(person + Q_DEFENSE) += sign * P3ROM(thing + ITEM3_DEFENSE);
    G8(person + Q_SPEED) += sign * P3ROM(thing + ITEM3_SPEED);
}

/* The best thing of a kind that this person can wear, by attack or by defense; -1 = none.  Things of the story do not count,
 * and neither does a weapon as a shield. */
static int best_thing(int person_kind, int item_kind, int by)
{
    enum { FIRST = 0x08, END = 0xA1 };
    int best = -1, best_value = 0;

    for (int item = FIRST; item < END; item++) {
        u32 thing = P3_ITEM(item);
        int value = P3ROM(thing + by);
        if (P3ROM(thing + ITEM3_KIND) != item_kind || !(P3ROM(thing + ITEM3_WEARERS) & person_kind))
            continue;
        if (rom3_16(thing + ITEM3_PRICE) == 0xFFFF || (by == ITEM3_DEFENSE && P3ROM(thing + ITEM3_ATTACK)))
            continue;
        if (value > best_value) {
            best_value = value;
            best = item;
        }
    }
    return best;
}

static int attack_of(int item)
{
    return item < 0 ? 0 : P3ROM(P3_ITEM(item) + ITEM3_ATTACK);
}

/* A new bag while it is put together. */
struct NewBag {
    u32 person;
    int count;
    u16 things[BAG3_PLACES];
};

static void put_on(struct NewBag *bag, int item, int place)
{
    if (item < 0 || bag->count >= BAG3_PLACES)
        return;
    bag->things[bag->count++] = BAG_WORN | item << 4 | place;
    p3_wear(bag->person, item, 1);
}

/* Takes off and throws away all weapons and armor, then puts on the best that can be bought. */
static void dress(int place)
{
    struct NewBag new_bag;
    u32 person = PERSON3(place), bag = BAG3(place);
    int kind = G8(person + Q_KIND), count = G16(bag) >> 1;

    new_bag.person = person;
    new_bag.count = 0;
    for (int i = 0; i < count; i++) {
        int word = G16(bag + 2 + 2 * i), item = bag_item(word);
        int item_kind = P3ROM(P3_ITEM(item) + ITEM3_KIND);
        if (item_kind == KIND_MEDICINE || item_kind == KIND_OTHER)
            new_bag.things[new_bag.count++] = word;
        else if (word & BAG_WORN)
            p3_wear(person, item, -1);
    }
    if (new_bag.count > BAG3_PLACES - 6)
        new_bag.count = BAG3_PLACES - 6;

    put_on(&new_bag, best_thing(kind, KIND_HEAD, ITEM3_DEFENSE), WORN_HEAD);
    put_on(&new_bag, best_thing(kind, KIND_BODY, ITEM3_DEFENSE), WORN_BODY);
    put_on(&new_bag, best_thing(kind, KIND_FEET, ITEM3_DEFENSE), WORN_FEET);

    int two_handed = best_thing(kind, KIND_TWO_HANDS, ITEM3_ATTACK);
    int one_handed = best_thing(kind, KIND_ONE_HAND, ITEM3_ATTACK);
    int shield = best_thing(kind, KIND_ONE_HAND, ITEM3_DEFENSE);
    int weapons_at_once = shield < 0 ? 2 : 1;             /* who has no shield takes the weapon in both hands */
    if (two_handed >= 0 && attack_of(two_handed) >= attack_of(one_handed) * weapons_at_once) {
        put_on(&new_bag, two_handed, WORN_BOTH_HANDS);
    } else {
        put_on(&new_bag, one_handed, WORN_RIGHT);
        put_on(&new_bag, shield >= 0 ? shield : one_handed, WORN_LEFT);
    }

    for (int i = 0; i < BAG3_PLACES; i++)
        G16(bag + 2 + 2 * i) = i < new_bag.count ? new_bag.things[i] : 0;
    G16(bag) = 2 * new_bag.count;
}

void p3_arm(int place)
{
    u32 person = PERSON3(place), bag = BAG3(place);
    int kind = G8(person + Q_KIND), count = G16(bag) >> 1;

    for (int i = 0; i < count; i++) {
        int word = G16(bag + 2 + 2 * i);
        if ((word & BAG_WORN) && attack_of(bag_item(word)))
            return;                                       /* he holds a weapon already */
    }
    for (int i = 0; i < count; i++) {                     /* both hands have to be free */
        int word = G16(bag + 2 + 2 * i), where = word & 15;
        if ((word & BAG_WORN) && (where == WORN_RIGHT || where == WORN_LEFT || where == WORN_BOTH_HANDS)) {
            p3_wear(person, bag_item(word), -1);
            G16(bag + 2 + 2 * i) = word & 0x7FF0;
        }
    }

    int two_handed = best_thing(kind, KIND_TWO_HANDS, ITEM3_ATTACK);
    int one_handed = best_thing(kind, KIND_ONE_HAND, ITEM3_ATTACK);
    int use_two_handed = two_handed >= 0 && attack_of(two_handed) >= attack_of(one_handed);
    int weapon = use_two_handed ? two_handed : one_handed;
    if (count > BAG3_PLACES - 2)
        return;
    if (weapon >= 0) {
        G16(bag + 2 + 2 * count++) = BAG_WORN | weapon << 4 | (use_two_handed ? WORN_BOTH_HANDS : WORN_RIGHT);
        p3_wear(person, weapon, 1);
    }
    G16(bag) = 2 * count;
}

/* ---- levels ---- */

/* The game's own rule: with every level a statistic grows by a value from a small table.  The person's level table says in
 * which row of it, read downwards; three random bits choose the place in the row. */
enum { GAIN_TABLE = 0x4E4 };

static int next_gain(u32 *random, u32 *table)
{
    int row = P3ROM(--*table), place = *random & 7;

    *random >>= 3;
    return P3ROM(GAIN_TABLE + row + place);
}

static void add_to_byte(u32 address, int value)
{
    value += G8(address);
    G8(address) = value > 255 ? 255 : value;
}

/* Some levels bring a new technique.  It joins one of four groups, and in each group one more can be chosen. */
static void learn_technique(int place)
{
    enum { TECHNIQUE_ORDER = 0x604C };
    u32 person = PERSON3(place), group = TECHNIQUES3(place);
    int known = G8(person + Q_TECHNIQUES);
    int up = P3ROM(TECHNIQUE_ORDER + 2 * (known & 3)), from = P3ROM(TECHNIQUE_ORDER + 1 + 2 * (known & 3));

    G8(person + Q_TECHNIQUES) = known + 1;
    for (int i = 0; i < 4; i++, group += 8) {
        if (G8(group + from)) {
            G8(group + from)++;
            G8(group + up)++;
        }
    }
}

static void level_up(int place)
{
    u32 person = PERSON3(place), table = ram32(person + Q_LEVEL_TABLE) - P3_MOVED;
    int level = ++G8(person + Q_LEVEL);

    remembered.dice = remembered.dice * 1664525u + 1013904223u + RANDOM_LINE;
    u32 random = remembered.dice >> 9;
    add_to_byte(person + Q_SKILL, next_gain(&random, &table));
    add_to_byte(person + Q_LUCK, next_gain(&random, &table));
    add_to_byte(person + Q_SPEED, next_gain(&random, &table));
    G16(person + Q_DEFENSE) += next_gain(&random, &table);
    G16(person + Q_ATTACK) += next_gain(&random, &table);
    G16(person + Q_MAX_TP) += next_gain(&random, &table);
    G16(person + Q_MAX_HP) += next_gain(&random, &table);

    int technique_bits = P3ROM(ram32(person + Q_TECHNIQUE_TABLE) - P3_MOVED + (level >> 3));
    if (technique_bits >> (-level & 7) & 1)
        learn_technique(place);
}

void p3_set_level(int place, int level, int best_things)
{
    u32 person = PERSON3(place), table = ram32(person + Q_LEVEL_TABLE) - P3_MOVED;
    int highest = rom3_32(table);

    if (level > highest)
        level = highest;
    while (G8(person + Q_LEVEL) < level)
        level_up(place);
    u32 needed = level > 1 ? rom3_32(table + 4 * (level - 1)) : 0;
    if (ram32(person + Q_EXPERIENCE) < needed) {
        G16(person + Q_EXPERIENCE) = needed >> 16;
        G16(person + Q_EXPERIENCE + 2) = needed;
    }
    if (best_things)
        dress(place);
    G16(person + Q_HP) = G16(person + Q_MAX_HP);
    G16(person + Q_TP) = G16(person + Q_MAX_TP);
    G8(person + Q_STATE) &= ~STATE_POISONED;
}
