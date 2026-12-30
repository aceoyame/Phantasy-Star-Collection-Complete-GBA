/* gaiden_plus.c - Phantasy Star Gaiden: New Game Plus.
 *
 * Kept are levels, equipment, techniques and the Meseta.  Things of the story stay behind, and legendary weapons become good
 * weapons of the shops.  Heroes 3, 4 and 5 join later; until then a record keeps what they will bring along.  The game's own
 * record has no free byte, so ours lies beside the saves, together with a copy for every save. */
#include "gaiden.h"
#include "clear.h"

/* ---- the saves of the game: a copy of C4F7 to C5DC ---- */

enum { SAVE_START = 0xC4F7, SAVE_LENGTH = 0xE6, SAVES = 3 };

static int save8(int slot, u32 address)
{
    return SAVE8(0x6100 + SAVE_LENGTH * slot + address - SAVE_START);
}

/* The first byte is the sum of the others.  After it stands the game's own mark, which is also in its program. */
int gaiden_is_used(int slot)
{
    if (slot < 0 || slot >= SAVES)
        return 0;
    int sum = 0, level = save8(slot, GAIDEN_RECORD(0) + G_LEVEL), who = save8(slot, GAIDEN_RECORD(0) + G_WHO);

    for (int i = 0; i < 11; i++)
        if (save8(slot, SAVE_START + 2 + i) != GAIDEN_ROM(1, 0x7AC9 + i))
            return 0;
    for (int i = 1; i < SAVE_LENGTH; i++)
        sum += save8(slot, SAVE_START + i);
    if ((sum & 255) != save8(slot, SAVE_START) || who < 1 || who > GAIDEN_HEROES ||
        level < 1 || level > GAIDEN_HIGHEST_LEVEL)
        return 0;
    /* NG+ visits every occupied record, not just the lead character. */
    unsigned seen = 0;
    for (int place = 0; place < GAIDEN_PARTY; place++) {
        int member = save8(slot, GAIDEN_RECORD(place) + G_WHO);
        int member_level = save8(slot, GAIDEN_RECORD(place) + G_LEVEL);
        if (!member)
            continue;
        if (member > GAIDEN_HEROES || member_level < 1 || member_level > GAIDEN_HIGHEST_LEVEL ||
            (seen & (1u << member)))
            return 0;
        seen |= 1u << member;
    }
    return 1;
}

int gaiden_saved_level(int slot)
{
    return slot >= 0 && slot < SAVES ? save8(slot, GAIDEN_RECORD(0) + G_LEVEL) : 0;
}

/* ---- our record: what the heroes bring along ---- */

enum RecordField {
    R_MARK,                                               /* 'N' = this is a New Game Plus */
    R_CYCLE,                                              /* how often the game was begun again */
    R_TO_COME,                                            /* one bit per hero who has not joined yet */
    R_HEROES,                                             /* nine bytes for each of the five */
    R_CHECK = 48,
    R_LENGTH
};
enum HeroField { H_LEVEL, H_EXPERIENCE, H_WORN = 3, H_TECHNIQUES = 6, H_LENGTH = 9 };
enum { OWN_THING = 0xFF };                                /* in H_WORN: he keeps what he has when he joins */

#define RECORD(field)     SAVE8(0x6F00 + (field))         /* for the game that is played */
#define COPY(slot, field) SAVE8(0x6E00 + 0x40 * (slot) + (field))             /* for every save, and then: */
enum { COPY_SUM = 56 };                                   /* four bytes that tell to which save it belongs */

static int hero_field(int who, int field)
{
    return R_HEROES + H_LENGTH * (who - 1) + field;
}

static int record_check(void)
{
    u32 sum = 0x5A;

    for (int i = 0; i < R_CHECK; i++)
        sum = sum * 31 + RECORD(i);
    return sum & 255;
}

static int record_is_valid(void)
{
    return RECORD(R_MARK) == 'N' && RECORD(R_CHECK) == record_check();
}

static void seal_record(void)
{
    RECORD(R_CHECK) = record_check();
}

static u32 sum_of_save(int slot)
{
    u32 sum = 0;

    for (int i = 0; i < SAVE_LENGTH; i++)
        sum = sum * 3 + save8(slot, SAVE_START + i);
    return sum;
}

static int copy_is_valid(int slot)
{
    u32 sum_of_game = sum_of_save(slot);
    u32 sum = 0x5A;

    for (int i = 0; i < 4; i++)
        if (COPY(slot, COPY_SUM + i) != (sum_of_game >> 8 * i & 255))
            return 0;
    for (int i = 0; i < R_CHECK; i++)
        sum = sum * 31 + COPY(slot, i);
    return COPY(slot, R_MARK) == 'N' && COPY(slot, R_CHECK) == (sum & 255);
}

/* The selected transfer must match work RAM, never another identical slot. */
static int transferred_slot(void)
{
    int end = z16(0xDFF6);
    for (int slot = 0; slot < SAVES; slot++) {
        if (end != 0x8100 + (slot + 1) * SAVE_LENGTH)
            continue;
        for (int i = 0; i < SAVE_LENGTH; i++)
            if (save8(slot, SAVE_START + i) != Z8(SAVE_START + i))
                return -1;
        return slot;
    }
    return -1;
}

/* The game has just been saved: the copy of our record goes with it. */
void gaiden_was_saved(void)
{
    int slot = transferred_slot();

    if (slot < 0)
        return;
    u32 sum = sum_of_save(slot);
    int is_valid = record_is_valid();
    for (int i = 0; i < R_LENGTH; i++)
        COPY(slot, i) = is_valid ? RECORD(i) : 0;
    for (int i = 0; i < 4; i++)
        COPY(slot, COPY_SUM + i) = sum >> 8 * i;
}

/* A save has just been loaded: its copy becomes our record. */
void gaiden_was_loaded(void)
{
    int slot = transferred_slot(), is_valid = slot >= 0 && copy_is_valid(slot);

    for (int i = 0; i < R_LENGTH; i++)
        RECORD(i) = is_valid ? COPY(slot, i) : 0;
    GAIDEN_PENDING = PENDING_NOTHING;
}

/* ---- things: bank 14, 3598h + 8 x number: name 2, kind, price 2, strength, 0, level ---- */

enum { THINGS_BANK = 14, THINGS_TABLE = 0x3598 };

int gaiden_kind(int thing)
{
    return GAIDEN_ROM(THINGS_BANK, THINGS_TABLE + 8 * thing + 2);
}

int gaiden_price(int thing)
{
    return gaiden_rom16(THINGS_BANK, THINGS_TABLE + 8 * thing + 3);
}

int gaiden_is_ordinary(int thing)
{
    int kind = gaiden_kind(thing);

    return kind == G_WEAPON || kind == G_ARMOR || kind == G_SHIELD || kind == G_MEDICINE;
}

static int can_be_kept(int thing)
{
    return thing >= FIRST_THING && thing < END_OF_THINGS && gaiden_price(thing) && gaiden_is_ordinary(thing);
}

/* The three legendary things have no price; the one before each of them is the best that shops sell. */
static int instead_of(int thing)
{
    return thing == 0x2F || thing == 0x3E || thing == 0x4C ? thing - 1 : thing;
}

/* ---- levels ---- */

int gaiden_needed(int who, int level)
{
    if (who < 1 || who > GAIDEN_HEROES || level < 1 || level > GAIDEN_HIGHEST_LEVEL)
        return 0;
    return gaiden_rom16(2, gaiden_rom16(2, 0x4680 + 2 * (who - 1)) + 2 * (level - 1));
}

/* the game's routine 2:66DA */
void gaiden_set_statistics(u32 record)
{
    int who = Z8(record + G_WHO), level = Z8(record + G_LEVEL);
    if (who < 1 || who > GAIDEN_HEROES || level < 1 || level > GAIDEN_HIGHEST_LEVEL)
        return;
    u32 row = gaiden_rom16(2, 0x47C0 + 2 * (who - 1)) + 6u * level;

    Z8(record + G_MAX_HP) = Z8(record + G_HP) = GAIDEN_ROM(2, row);
    Z8(record + G_STATISTICS + 0) = GAIDEN_ROM(2, row + 1);
    Z8(record + G_STATISTICS + 3) = GAIDEN_ROM(2, row + 2);
    Z8(record + G_MAX_TP) = Z8(record + G_TP) = GAIDEN_ROM(2, row + 3);
    Z8(record + G_STATISTICS + 2) = GAIDEN_ROM(2, row + 4);
    Z8(record + G_STATISTICS + 1) = GAIDEN_ROM(2, row + 5);
}

/* ---- taking over ---- */

/* A hero gets what our record says, unless the story has made him stronger already. */
static void give_to_hero(u32 record, int who)
{
    if (who < 1 || who > GAIDEN_HEROES)
        return;
    int level = RECORD(hero_field(who, H_LEVEL));

    if (level < 1 || level < Z8(record + G_LEVEL) || level > GAIDEN_HIGHEST_LEVEL)
        return;
    Z8(record + G_LEVEL) = level;
    Z8(record + G_EXPERIENCE) = RECORD(hero_field(who, H_EXPERIENCE));
    Z8(record + G_EXPERIENCE + 1) = RECORD(hero_field(who, H_EXPERIENCE + 1));
    for (int i = 0; i < 3; i++) {
        int thing = RECORD(hero_field(who, H_WORN + i));
        if (thing != OWN_THING)
            Z8(record + G_WORN + i) = can_be_kept(thing) ? thing : 0;
    }
    for (int i = 0; i < 3; i++)
        Z8(record + G_TECHNIQUES + i) |= RECORD(hero_field(who, H_TECHNIQUES + i));
}

static void note_hero(int slot, int who, int highest_level, int has_old_record)
{
    int place = 0;

    while (place < GAIDEN_PARTY && save8(slot, GAIDEN_RECORD(place) + G_WHO) != who)
        place++;

    if (place < GAIDEN_PARTY) {                           /* he was with them at the end */
        u32 record = GAIDEN_RECORD(place);
        for (int i = 0; i < 3; i++)                       /* level and experience */
            RECORD(hero_field(who, H_LEVEL + i)) = save8(slot, record + G_LEVEL + i);
        for (int i = 0; i < 3; i++) {
            int thing = instead_of(save8(slot, record + G_WORN + i));
            RECORD(hero_field(who, H_WORN + i)) = thing && can_be_kept(thing) ? thing : 0;
            RECORD(hero_field(who, H_TECHNIQUES + i)) = save8(slot, record + G_TECHNIQUES + i);
        }
    } else if (has_old_record && COPY(slot, hero_field(who, H_LEVEL)) >= highest_level &&
               COPY(slot, hero_field(who, H_LEVEL)) <= GAIDEN_HIGHEST_LEVEL) {
        for (int i = 0; i < H_LENGTH; i++)
            RECORD(hero_field(who, i)) = COPY(slot, hero_field(who, i));
    } else {                                              /* as strong as the strongest, with his own things */
        int experience = gaiden_needed(who, highest_level);
        RECORD(hero_field(who, H_LEVEL)) = highest_level;
        RECORD(hero_field(who, H_EXPERIENCE)) = experience;
        RECORD(hero_field(who, H_EXPERIENCE + 1)) = experience >> 8;
        for (int i = 0; i < 3; i++) {
            RECORD(hero_field(who, H_WORN + i)) = OWN_THING;
            RECORD(hero_field(who, H_TECHNIQUES + i)) = 0;
        }
    }
}

void gaiden_take_over(int slot)
{
    if (!gaiden_is_used(slot))
        return;
    int has_old_record = copy_is_valid(slot), highest_level = 1;

    for (int place = 0; place < GAIDEN_PARTY; place++) {
        int level = save8(slot, GAIDEN_RECORD(place) + G_LEVEL);
        if (save8(slot, GAIDEN_RECORD(place) + G_WHO) && level > highest_level)
            highest_level = level;
    }
    for (int who = 1; who <= GAIDEN_HEROES; who++)
        note_hero(slot, who, highest_level, has_old_record);
    RECORD(R_CYCLE) = has_old_record ? COPY(slot, R_CYCLE) + 1 : 1;
    RECORD(R_TO_COME) = 1 << 3 | 1 << 4 | 1 << 5;
    RECORD(R_MARK) = 'N';
    seal_record();

    for (int place = 0; place < 2; place++) {             /* heroes 1 and 2 are there already */
        u32 record = GAIDEN_RECORD(place);
        give_to_hero(record, Z8(record + G_WHO));
        gaiden_set_statistics(record);
    }
    for (int thing = FIRST_THING; thing < END_OF_THINGS; thing++) {
        int count = save8(slot, GAIDEN_BAG + thing - 0x1E);
        if (count && count < 100 && can_be_kept(thing) && count > COUNT_OF(thing))
            COUNT_OF(thing) = count;
    }
    int meseta = save8(slot, GAIDEN_MESETA) | save8(slot, GAIDEN_MESETA + 1) << 8;
    if (meseta > 50)
        set_z16(GAIDEN_MESETA, meseta);
}

/* ---- a new game, and heroes that join ---- */

static int is_beginner(int place, int who)
{
    u32 record = GAIDEN_RECORD(place);

    return Z8(record + G_WHO) == who && Z8(record + G_LEVEL) == 1 && !z16(record + G_EXPERIENCE);
}

int gaiden_can_plus(void)
{
    int is_new_game = is_beginner(0, 1) && is_beginner(1, 2) && !Z8(GAIDEN_RECORD(2) + G_WHO) &&
                      z16(GAIDEN_MESETA) == 50 && !record_is_valid();

    return (clear_get() & CLR_GAIDEN) && is_new_game && (gaiden_is_used(0) || gaiden_is_used(1) || gaiden_is_used(2));
}

/* The game has just set up a hero at the level of the story. */
void gaiden_hero_joined(void)
{
    if (is_beginner(0, 1) && !Z8(GAIDEN_RECORD(1) + G_WHO)) {                 /* the first hero of a new game */
        RECORD(R_MARK) = 0;
        GAIDEN_PENDING = PENDING_NEW_GAME;
        return;
    }
    if (GAIDEN_PENDING == PENDING_NEW_GAME) {                                 /* the second: both are there now */
        GAIDEN_PENDING = gaiden_can_plus() ? PENDING_OFFER : PENDING_NOTHING;
        return;
    }
    if (!record_is_valid())
        return;
    for (int place = 0; place < GAIDEN_PARTY; place++) {
        int who = Z8(GAIDEN_RECORD(place) + G_WHO);
        if (who >= 3 && who <= GAIDEN_HEROES && (RECORD(R_TO_COME) >> who & 1)) {
            give_to_hero(GAIDEN_RECORD(place), who);
            RECORD(R_TO_COME) &= ~(1 << who);
            seal_record();
        }
    }
}
