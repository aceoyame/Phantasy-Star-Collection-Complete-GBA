/* gaiden.h - Phantasy Star Gaiden: where its data and variables are, and the routines that several files share. */
#ifndef GAIDEN_H
#define GAIDEN_H

#include "eightbit.h"

/* ---- the cartridge: banks of 16 KB ---- */

#define GAIDEN_ROM(bank, address) R8(0x09EF2D50u + 0x4000u * (bank) + ((address) & 0x3FFFu))

static inline int gaiden_rom16(int bank, u32 address)
{
    return GAIDEN_ROM(bank, address) | GAIDEN_ROM(bank, address + 1) << 8;
}

/* ---- variables of the game ---- */

enum { GAIDEN_MESETA = 0xC58B, GAIDEN_BAG = 0xC58D };     /* the bag: how many of each thing, beginning with thing 1Eh */
#define COUNT_OF(thing) Z8(GAIDEN_BAG + (thing) - 0x1E)

/* the party: three records */
enum { GAIDEN_PARTY = 3, GAIDEN_HEROES = 5, GAIDEN_HIGHEST_LEVEL = 30 };
#define GAIDEN_RECORD(place) (0xC52Eu + 0x1Du * (place))
enum GaidenField {
    G_WHO = 0x00,                                         /* 1 to 5, 0 = nobody */
    G_STATE = 0x01,
    G_LEVEL = 0x02,
    G_EXPERIENCE = 0x03,
    G_HP = 0x05,
    G_MAX_HP = 0x06,
    G_TP = 0x07,
    G_MAX_TP = 0x08,
    G_STATISTICS = 0x09,                                  /* four of them */
    G_WORN = 0x11,                                        /* three things */
    G_TECHNIQUES = 0x14                                   /* three bytes, one bit each */
};

/* things: a table in bank 14 */
enum { FIRST_THING = 0x1F, END_OF_THINGS = 0x6E };
enum GaidenThingKind { G_WEAPON = 0x83, G_ARMOR = 0x04, G_SHIELD = 0x05, G_MEDICINE = 0xD6 };

/* ---- gaiden_plus.c: New Game Plus and what is kept beside the saves ---- */

int gaiden_kind(int thing);
int gaiden_price(int thing);                              /* 0 = belongs to the story */
int gaiden_is_ordinary(int thing);                        /* a weapon, armor, shield or medicine */
int gaiden_needed(int who, int level);                    /* experience for this level */
void gaiden_set_statistics(u32 record);                   /* from its level, as the game does it */
int gaiden_is_used(int slot);
int gaiden_saved_level(int slot);
int gaiden_can_plus(void);
void gaiden_take_over(int slot);
void gaiden_hero_joined(void);
void gaiden_was_saved(void);
void gaiden_was_loaded(void);

/* gaiden_menu.c shows New Game Plus as the first thing when this is 1 */
#define GAIDEN_PENDING Z8(0xDFF8)
enum { PENDING_NOTHING = 0, PENDING_OFFER = 1, PENDING_NEW_GAME = 2 };

#endif
