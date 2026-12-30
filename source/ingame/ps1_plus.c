/* ps1_plus.c - Phantasy Star I: New Game Plus.
 *
 * Kept are levels, experience, equipment, everyday things and the Meseta.  Things of the story stay behind.  Myau, Odin and
 * Noah get theirs back when they join; until then what they bring along is kept in bytes of the save that the game never
 * uses (C318 to C3FF). */
#include "ps1.h"
#include "clear.h"

enum { PLUS_MARK = 0xC3C0, PLUS_CYCLE = 0xC3C1, PLUS_PEOPLE = 0xC3C4 };       /* PLUS_MARK: 'N' = a New Game Plus */
#define BROUGHT(who) (PLUS_PEOPLE + 6u * (who))           /* level, experience 2, weapon, armor, shield; level 0 = nothing */

/* ---- the saves of the game: 1 to 7, a copy of C300 to C6FF ---- */

static int save8(int slot, u32 address)
{
    return SAVE8(0x4000 + 0x400 * slot + address - 0xC300);
}

int ps1_saved_level(int slot)
{
    return slot >= PS1_FIRST_SAVE && slot <= PS1_LAST_SAVE ? save8(slot, PS1_RECORD(0) + S_LEVEL) : 0;
}

int ps1_is_used(int slot)
{
    if (slot < PS1_FIRST_SAVE || slot > PS1_LAST_SAVE)
        return 0;
    int is_marked = SAVE8(0x4200 + slot) == 1, level = ps1_saved_level(slot);

    return is_marked && level >= 1 && level <= PS1_HIGHEST_LEVEL && save8(slot, PS1_RECORD(0) + S_MAX_HP) &&
           save8(slot, 0xC4F0) < PS1_PEOPLE && save8(slot, 0xC4E2) <= PS1_BAG_PLACES;
}

/* ---- levels ---- */

/* a row of the level table: max HP, attack, defense, max MP, experience 2, magic for battle, magic for the field */
static u32 level_row(int who, int level)
{
    static const u16 tables[PS1_PEOPLE] = { 0xB8A7, 0xB997, 0xBA87, 0xBB77 };

    return tables[who] + 8u * level;
}

static int value_of_worn(u32 record, int place)
{
    return PS1_ROM(0, 0x1996 + Z8(record + S_WORN + place));
}

/* the game's own routine 1940h */
void ps1_set_statistics(int who)
{
    if (who < 0 || who >= PS1_PEOPLE)
        return;
    u32 record = PS1_RECORD(who);
    int level = Z8(record + S_LEVEL);
    if (level < 1 || level > PS1_HIGHEST_LEVEL)
        return;
    u32 row = level_row(who, level);

    Z8(record + S_STATE) = 0;
    Z8(record + S_MAX_HP) = PS1_ROM(3, row);
    Z8(record + S_MAX_MP) = PS1_ROM(3, row + 3);
    Z8(record + S_BATTLE_MAGIC) = PS1_ROM(3, row + 6);
    Z8(record + S_FIELD_MAGIC) = PS1_ROM(3, row + 7);
    Z8(record + S_ATTACK) = PS1_ROM(3, row + 1) + value_of_worn(record, 0);
    Z8(record + S_DEFENSE) = PS1_ROM(3, row + 2) + value_of_worn(record, 1) + value_of_worn(record, 2);
}

void ps1_fill_up(int who)
{
    u32 record = PS1_RECORD(who);

    Z8(record + S_HP) = Z8(record + S_MAX_HP);
    Z8(record + S_MP) = Z8(record + S_MAX_MP);
}

void ps1_set_experience(int who, int level)
{
    if (who < 0 || who >= PS1_PEOPLE || level < 1 || level > PS1_HIGHEST_LEVEL)
        return;
    u32 record = PS1_RECORD(who), row = level_row(who, level);

    Z8(record + S_EXPERIENCE) = PS1_ROM(3, row + 4);
    Z8(record + S_EXPERIENCE + 1) = PS1_ROM(3, row + 5);
}

/* ---- taking over ---- */

enum { PERSEUS_SHIELD = 0x1F, CERAM_SHIELD = 0x1C };

/* weapons, armor and shields without the one of Perseus, and everyday things */
static int can_be_kept(int thing)
{
    return (thing >= 0x01 && thing <= 0x20 && thing != PERSEUS_SHIELD) || (thing >= 0x24 && thing <= 0x2A);
}

void ps1_bring_along(int who)
{
    if (who < 0 || who >= PS1_PEOPLE)
        return;
    u32 brought = BROUGHT(who), record = PS1_RECORD(who);
    int level = Z8(brought);

    if (Z8(PLUS_MARK) != 'N' || !level || level > PS1_HIGHEST_LEVEL)
        return;
    Z8(record + S_LEVEL) = level;
    Z8(record + S_EXPERIENCE) = Z8(brought + 1);
    Z8(record + S_EXPERIENCE + 1) = Z8(brought + 2);
    for (int i = 0; i < 3; i++) {
        int thing = Z8(brought + 3 + i);
        /* Latent NG+ data can come from an earlier save, not just note_person(). */
        Z8(record + S_WORN + i) = can_be_kept(thing) ? thing : 0;
    }
}

static void note_person(int slot, int who)
{
    u32 brought = BROUGHT(who), record = PS1_RECORD(who);
    int level = who <= save8(slot, 0xC4F0) ? save8(slot, record + S_LEVEL) : 0;

    if (level < 1 || level > PS1_HIGHEST_LEVEL) {         /* not met yet in that story: what he had before that */
        int was_plus = save8(slot, PLUS_MARK) == 'N';
        for (int i = 0; i < 6; i++)
            Z8(brought + i) = was_plus ? save8(slot, brought + i) : 0;
        return;
    }
    Z8(brought) = level;
    Z8(brought + 1) = save8(slot, record + S_EXPERIENCE);
    Z8(brought + 2) = save8(slot, record + S_EXPERIENCE + 1);
    for (int i = 0; i < 3; i++) {
        int thing = save8(slot, record + S_WORN + i);
        if (thing == PERSEUS_SHIELD)
            thing = CERAM_SHIELD;
        Z8(brought + 3 + i) = can_be_kept(thing) ? thing : 0;
    }
}

void ps1_take_over(int slot)
{
    if (!ps1_is_used(slot))
        return;
    int count = save8(slot, 0xC4E2), kept = 0;

    Z8(PLUS_CYCLE) = save8(slot, PLUS_MARK) == 'N' ? save8(slot, PLUS_CYCLE) + 1 : 1;
    Z8(PLUS_MARK) = 'N';
    for (int who = 0; who < PS1_PEOPLE; who++)
        note_person(slot, who);

    for (int i = 0; i < PS1_BAG_PLACES; i++) {
        int thing = i < count ? save8(slot, 0xC4C0 + i) : 0;
        if (can_be_kept(thing))
            PS1_THING(kept++) = thing;
    }
    PS1_THINGS = kept;
    for (int i = kept; i < PS1_BAG_PLACES; i++)
        PS1_THING(i) = 0;
    Z8(PS1_MESETA) = save8(slot, PS1_MESETA);
    Z8(PS1_MESETA + 1) = save8(slot, PS1_MESETA + 1);

    ps1_bring_along(0);                                   /* Alis is there already */
    ps1_set_statistics(0);
    ps1_fill_up(0);
}

/* ---- the offer ---- */

int ps1_can_plus(void)
{
    u32 alis = PS1_RECORD(0);
    int is_new_game = Z8(PLUS_MARK) != 'N' && !PS1_PARTY_LAST && Z8(alis + S_LEVEL) == 1 && !z16(alis + S_EXPERIENCE) &&
                      !z16(PS1_MESETA);

    if (!(clear_get() & CLR_PS1) || !is_new_game)
        return 0;
    for (int slot = PS1_FIRST_SAVE; slot <= PS1_LAST_SAVE; slot++)
        if (ps1_is_used(slot))
            return 1;
    return 0;
}
