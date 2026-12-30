/* ps2_plus.c - Phantasy Star II: New Game Plus.
 *
 * Kept are levels, equipment, bags, the baggage room and the Meseta.  Things of the story stay behind, and the legendary
 * weapons and armor become the best that shops sell. */
#include "ui.h"
#include "plus_ui.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "clear.h"

/* ---- the saves of the game ---- */

/* A save holds C000-C1FF, then C700-C7FF, then C600-C6FF, every eight bytes in reverse order. */
static int save8(int slot, u32 address)
{
    int offset;

    if (address < 0xC200)
        offset = address - 0xC000;
    else if (address < 0xC700)
        offset = address - 0xC600 + 0x300;
    else
        offset = address - 0xC700 + 0x200;
    return SAVE8(0x800 + 0x400 * slot + (offset ^ 7));
}

static int save16(int slot, u32 address)
{
    return save8(slot, address) << 8 | save8(slot, address + 1);
}

static u32 save32(int slot, u32 address)
{
    return (u32)save16(slot, address) << 16 | save16(slot, address + 2);
}

/* a real save has the game's own mark, and the level that the game shows in its list of saves (0 = unused) */
static int is_used(int slot)
{
    int level = save16(slot, PERSON(HERO) + P_LEVEL);

    for (int i = 0; i < 16; i++)
        if (save8(slot, 0xC6A0 + i) != G8(0xC6A0 + i))
            return 0;
    return level >= 1 && level <= HIGHEST_LEVEL && save16(slot, 0xC684) == level;
}

/* The slot sum covers the serialized bytes before the stored checksum.
 * Do this at selection time, not in the per-frame availability probe. */
static int save_checksum_ok(int slot)
{
    u32 base = 0x800 + 0x400 * slot;
    u16 sum = 0;
    for (u32 i = 0; i < 0x39E; i++)
        sum += SAVE8(base + (i ^ 7));
    return sum == ((u16)SAVE8(base + (0x39E ^ 7)) << 8 | SAVE8(base + (0x39F ^ 7)));
}

/* ---- what stays behind ---- */

enum { ANYBODY = 0xFF, BAGGAGE_ROOM = PEOPLE };

/* the legendary set, and what its owner gets for it */
static const struct {
    u8 legendary, who, instead;
} instead_of[] = {
    { 0x27, ANYBODY, 0x1D }, { 0x28, ANYBODY, 0x1E }, { 0x3D, ANYBODY, 0x3A }, { 0x3E, ANYBODY, 0x38 },
    { 0x54, ANYBODY, 0x53 }, { 0x55, 5, 0x52 },       { 0x55, 7, 0x51 },       { 0x6C, ANYBODY, 0x6B },
    { 0x6D, ANYBODY, 0x6A }, { 0x7A, ANYBODY, 0x79 },
};

/* What becomes of a thing (its number, and ITEM_WORN if it is worn) in the new game; 0 = it stays behind. */
static int kept_thing(int who, int value)
{
    int item = value & ITEM_MASK;
    u32 price = P2_ITEM(item) + ITEM_PRICE;

    if (!item)
        return 0;
    for (unsigned k = 0; k < sizeof instead_of / sizeof *instead_of; k++)
        if (instead_of[k].legendary == item && (instead_of[k].who == ANYBODY || instead_of[k].who == who))
            return (value & ITEM_WORN) | instead_of[k].instead;
    /* 01h-0Dh, 7Bh, 7Dh and things without a price belong to the story */
    if (item < 0x0E || item == 0x7B || item == 0x7D || !(P2ROM(price) | P2ROM(price + 1)))
        return 0;
    return value;
}

/* ---- taking over ---- */

static void take_over_person(int slot, int who)
{
    u32 person = PERSON(who);
    int level = save16(slot, person + P_LEVEL), count = save8(slot, person + P_THING_COUNT), kept = 0;

    if (level < 1 || level > HIGHEST_LEVEL)
        return;
    for (int i = 0; i < WORN_PLACES; i++)
        G8(person + P_WORN + i) = kept_thing(who, save8(slot, person + P_WORN + i)) & ITEM_MASK;
    if (count > THING_PLACES)
        count = THING_PLACES;
    for (int i = 0; i < count; i++) {
        int value = kept_thing(who, save8(slot, person + P_THINGS + i));
        if (value)
            G8(person + P_THINGS + kept++) = value;
    }
    for (int i = kept; i < THING_PLACES; i++)
        G8(person + P_THINGS + i) = 0;
    G8(person + P_THING_COUNT) = kept;

    p2_set_level(who, level, 0);
    G16(person + P_EXPERIENCE) = save16(slot, person + P_EXPERIENCE);
    G16(person + P_EXPERIENCE + 2) = save16(slot, person + P_EXPERIENCE + 2);
}

static void take_over(int slot)
{
    enum { OLD_ROUTE = 0xC7E0, BAGGAGE_ROOM_COUNT = 0xC627, BAGGAGE_ROOM_THINGS = 0xC628 };
    int was_plus = save8(slot, OLD_ROUTE + ROUTE_MARK) == 'N';
    int count = save8(slot, BAGGAGE_ROOM_COUNT), kept = 0;
    u32 meseta = save32(slot, 0xC620);

    ROUTE(ROUTE_CYCLE) = was_plus ? save8(slot, OLD_ROUTE + ROUTE_CYCLE) + 1 : 1;
    ROUTE(ROUTE_MARK) = 'N';
    ROUTE(ROUTE_FLAGS) = save8(slot, OLD_ROUTE + ROUTE_FLAGS) & FLAG_NEW_THINGS;
    write_tables();

    for (int who = 0; who < PEOPLE; who++)
        take_over_person(slot, who);

    if (count > BAGGAGE_PLACES)
        count = BAGGAGE_PLACES;
    for (int i = 0; i < count; i++) {
        int value = kept_thing(BAGGAGE_ROOM, save8(slot, BAGGAGE_ROOM_THINGS + i) & ITEM_MASK);
        if (value)
            BAGGAGE(kept++) = value;
    }
    BAGGAGE_COUNT = kept;

    if (meseta > 200 && meseta <= 9999999) {
        MESETA_HIGH = meseta >> 16;
        MESETA_LOW = meseta;
    }
}

/* ---- the offer ---- */

/* The first moment of a new game that belongs to the player: Nei has just joined, in front of the house. */
static int is_new_game(void)
{
    u32 hero = PERSON(HERO);

    return PARTY_LAST == 1 && PARTY(1) == NEI && PLACE == PLACE_PASEO && !EVENT && G16(hero + P_LEVEL) == 1 &&
           !G16(hero + P_EXPERIENCE) && !G16(hero + P_EXPERIENCE + 2) && !MESETA_HIGH && MESETA_LOW == 200 &&
           ROUTE(ROUTE_MARK) != 'N';
}

int ps2_canplus(void)
{
    return (clear_get() & CLR_PS2) && is_new_game() && (is_used(0) || is_used(1));
}

int ps2_plus(void)
{
    struct SaveLine saves[2];
    int count = 0;

    for (int slot = 0; slot < 2; slot++) {
        if (!is_used(slot) || !save_checksum_ok(slot))
            continue;
        saves[count].slot = slot;
        saves[count].level = save16(slot, PERSON(HERO) + P_LEVEL);
        saves[count++].meseta = save32(slot, 0xC620);
    }
    if (!count) {
        ui_say("No valid save.", 0);
        return 0;
    }
    int slot = plus_choose_save(saves, count);
    if (slot < 0)
        return 0;
    if (slot >= 2 || !is_used(slot) || !save_checksum_ok(slot)) {
        ui_say("Save damaged.", 0);
        return 0;
    }
    take_over(slot);
    ui_restore(0, 0, 31, 21);
    ui_say(UI_HELP("Take Nei to every place and"), UI_HELP("with everybody: 19 talks."));
    return 1;
}

void ps2_offer_plus(void)
{
    if (ROUTE(ROUTE_ASKED) || !ps2_canplus() || !ps2_idle())
        return;
    ROUTE(ROUTE_ASKED) = 1;
    plus_offer(2, ps2_plus);
}

/* The ending begins (hooks_ps2_ps3.s). */
void ps2_ending(void)
{
    clear_set(CLR_PS2);
}
