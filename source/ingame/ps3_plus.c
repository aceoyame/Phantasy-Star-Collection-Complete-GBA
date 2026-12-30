/* ps3_plus.c - Phantasy Star III: New Game Plus.
 *
 * Kept are levels, equipment and the Meseta.  All five records of a generation exist from its first moment, so the levels can
 * be given at once.  The generations after the first get theirs when they begin: they start as strong as the old ones were,
 * whichever branch of the family the player marries into. */
#include "ui.h"
#include "plus_ui.h"
#include "clear.h"
#include "ps3.h"

/* What has to be remembered: 32 bytes before the records of the party that the game saves and never uses. */
#define PLUS(field) G8(0xC060u + (field))
enum PlusField {
    PLUS_MARK,                                            /* 'N' = this is a New Game Plus */
    PLUS_CYCLE,                                           /* how often the game was begun again */
    PLUS_ASKED,                                           /* it has been offered */
    PLUS_GENERATION,                                      /* the generation that has got its levels, + 1 */
    PLUS_LEVELS                                           /* five levels: hero, Mieu, Wren and the two others */
};

/* ---- the saves of the game: every eight bytes in reverse order ---- */

enum SaveField {
    SAVE_NAME = 0x02,                                     /* "PHANTASY STAR3" */
    SAVE_PARTY_LAST = 0x20,
    SAVE_MESETA = 0x340,
    SAVE_PLUS = 0x360,
    SAVE_PEOPLE = 0x380,                                  /* the five records */
    SAVE_BAGS = 0x640
};

static int save8(int slot, int offset)
{
    return SAVE8(0x1000 + 0x800 * slot + (offset ^ 7));
}

static int save16(int slot, int offset)
{
    return save8(slot, offset) << 8 | save8(slot, offset + 1);
}

static u32 save32(int slot, int offset)
{
    return (u32)save16(slot, offset) << 16 | save16(slot, offset + 2);
}

static int saved_level(int slot, int place)
{
    return save8(slot, SAVE_PEOPLE + 0x80 * place + Q_LEVEL);
}

static int is_used(int slot)
{
    static const char name[] = "PHANTASY STAR3";

    for (int i = 0; name[i]; i++)
        if (save8(slot, SAVE_NAME + i) != name[i])
            return 0;
    return saved_level(slot, HERO3) >= 1 && saved_level(slot, HERO3) <= 99 && save16(slot, SAVE_PARTY_LAST) < PEOPLE3;
}

/* Same checksum byte order as the portable cartridge converter. */
static int save_checksum_ok(int slot)
{
    u16 sum = 0;
    u8 mixed = 0;
    if (save8(slot, 1))
        return 0;
    for (int i = 0x14; i < 0x7FF; i++) {
        u8 byte = save8(slot, i);
        sum += byte;
        mixed ^= byte;
    }
    return save8(slot, 0x10) == (sum & 255) && save8(slot, 0x11) == (sum >> 8) &&
           save8(slot, 0x12) == mixed && !save8(slot, 0x13);
}

/* ---- taking over ---- */

/* Things of the story and the legendary weapons cannot be bought; they stay behind. */
static int can_be_bought(int item)
{
    enum { END_OF_THINGS = 0xA1, STORY_PRICE = 0xFFFF };
    u32 price = item < END_OF_THINGS ? rom3_16(P3_ITEM(item) + ITEM3_PRICE) : 0;

    return price != 0 && price != STORY_PRICE;
}

static void take_over_bag(int slot, int place)
{
    u32 person = PERSON3(place), bag = BAG3(place);
    int kind = G8(person + Q_KIND), kept = 0, count = G16(bag) >> 1;
    u16 things[BAG3_PLACES];

    for (int i = 0; i < count; i++) {                     /* what he wears in the new game */
        int word = G16(bag + 2 + 2 * i);
        if (word & BAG_WORN)
            p3_wear(person, bag_item(word), -1);
    }
    count = save16(slot, SAVE_BAGS + 0x20 * place) >> 1;
    if (count > BAG3_PLACES)
        count = BAG3_PLACES;
    for (int i = 0; i < count; i++) {
        int word = save16(slot, SAVE_BAGS + 0x20 * place + 2 + 2 * i), item = bag_item(word);
        if (!can_be_bought(item))
            continue;
        if (word & BAG_WORN) {
            if (P3ROM(P3_ITEM(item) + ITEM3_WEARERS) & kind)
                p3_wear(person, item, 1);
            else
                word &= 0x7FF0;                           /* somebody else wore it: into the bag */
        }
        things[kept++] = word;
    }
    for (int i = 0; i < BAG3_PLACES; i++)
        G16(bag + 2 + 2 * i) = i < kept ? things[i] : 0;
    G16(bag) = 2 * kept;
}

/* The people of this generation get their levels. */
static void give_levels(void)
{
    for (int place = 0; place < PEOPLE3; place++)
        if (PLUS(PLUS_LEVELS + place) > 1)
            p3_set_level(place, PLUS(PLUS_LEVELS + place), 0);
    PLUS(PLUS_GENERATION) = GENERATION + 1;
}

/* The two companions come from other families in every generation: they start with the average of the old ones. */
static int level_of_companions(int slot, int people)
{
    if (people >= 5)
        return (saved_level(slot, 3) + saved_level(slot, 4)) >> 1;
    return saved_level(slot, people >= 4 ? 3 : HERO3);
}

static void take_over(int slot)
{
    int people = save16(slot, SAVE_PARTY_LAST) + 1, was_plus = save8(slot, SAVE_PLUS + PLUS_MARK) == 'N';
    int constant_people = people < 3 ? people : 3;        /* the hero, Mieu and Wren */
    u32 meseta = save32(slot, SAVE_MESETA);

    for (int place = 0; place < 3; place++) {
        int level = place < people ? saved_level(slot, place) : 1;
        PLUS(PLUS_LEVELS + place) = level <= 99 ? level : 1;
    }
    PLUS(PLUS_LEVELS + 3) = PLUS(PLUS_LEVELS + 4) = level_of_companions(slot, people);
    PLUS(PLUS_CYCLE) = was_plus ? save8(slot, SAVE_PLUS + PLUS_CYCLE) + 1 : 1;
    PLUS(PLUS_MARK) = 'N';

    for (int place = 0; place < constant_people; place++)
        take_over_bag(slot, place);
    give_levels();
    for (int place = 0; place < constant_people; place++)
        p3_arm(place);

    if (meseta <= 9999999) {
        MESETA3_HIGH = meseta >> 16;
        MESETA3_LOW = meseta;
    }
}

/* ---- the offer ---- */

static int is_new_game(void)
{
    u32 hero = PERSON3(HERO3);

    return PLUS(PLUS_MARK) != 'N' && !GENERATION && !PARTY3_LAST && G8(hero + Q_LEVEL) == 1 && !G16(hero + Q_EXPERIENCE) &&
           !G16(hero + Q_EXPERIENCE + 2) && !MESETA3_HIGH && !MESETA3_LOW;
}

int ps3_canplus(void)
{
    return (clear_get() & CLR_PS3) && is_new_game() && (is_used(0) || is_used(1));
}

int ps3_plus(void)
{
    struct SaveLine saves[2];
    int count = 0;

    for (int slot = 0; slot < 2; slot++) {
        if (!is_used(slot) || !save_checksum_ok(slot))
            continue;
        saves[count].slot = slot;
        saves[count].level = saved_level(slot, HERO3);
        saves[count++].meseta = save32(slot, SAVE_MESETA);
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
    ui_say(UI_HELP("Your party is ready."), UI_HELP("Enjoy New Game Plus!"));
    return 1;
}

/* Once a frame in the field, when the picture stands on whole letters. */
void ps3_tick(void)
{
    if (PLUS(PLUS_MARK) == 'N') {
        if (PLUS(PLUS_GENERATION) != GENERATION + 1)
            give_levels();
        return;
    }
    if (PLUS(PLUS_ASKED) || !ps3_canplus())
        return;
    PLUS(PLUS_ASKED) = 1;
    plus_offer(3, ps3_plus);
}

/* The ending begins (hooks_ps2_ps3.s). */
void ps3_ending(void)
{
    clear_set(CLR_PS3);
}
