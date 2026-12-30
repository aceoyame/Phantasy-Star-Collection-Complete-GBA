/* ps1.h - Phantasy Star I: where its data and variables are, and the routines that several files share.
 * The program is the English retranslation 2.6.1. */
#ifndef PS1_H
#define PS1_H

#include "eightbit.h"

/* the cartridge: banks of 16 KB */
#define PS1_ROM(bank, address) R8(0x082D3B80u + 0x4000u * (bank) + ((address) & 0x3FFFu))

/* ---- variables of the game ---- */

#define PS1_PART       Z8(0xC202)                         /* the part of the game that runs: 8 field starts, 12 battle starts */
#define PS1_HELD       Z8(0xC204)                         /* buttons: 1 up, 2 down, 4 left, 8 right, 10h button 1, 20h button 2 */
#define PS1_PRESSED    Z8(0xC205)
#define PS1_ENEMY      Z8(0xC2E6)                         /* the enemy of the next battle */
#define PS1_IN_DUNGEON Z8(0xC2E9)
enum { PS1_X = 0xC301, PS1_Y = 0xC305, PS1_NEXT_Y = 0xC311, PS1_NEXT_X = 0xC313, PS1_MESETA = 0xC4E0 };
#define PS1_WORLD      Z8(0xC308)                         /* 0 Palma, 1 Motavia, 2 Dezoris */
#define PS1_NEXT_WORLD Z8(0xC309)
#define PS1_VEHICLE    Z8(0xC30E)
#define PS1_THINGS     Z8(0xC4E2)                         /* how many things are in the bag */
#define PS1_THING(i)   Z8(0xC4C0 + (i))
#define PS1_PARTY_LAST Z8(0xC4F0)                         /* number of people - 1 */
enum { PS1_BAG_PLACES = 24, PS1_HIGHEST_LEVEL = 30, PS1_ENEMIES = 0x49 };

/* the people: 0 Alis, 1 Myau, 2 Odin, 3 Noah */
enum { PS1_PEOPLE = 4 };
#define PS1_RECORD(who) (0xC400u + 16u * (who))
enum Ps1Field {
    S_ALIVE = 0x0,
    S_HP = 0x1,
    S_MP = 0x2,
    S_EXPERIENCE = 0x3,
    S_LEVEL = 0x5,                                        /* 0 = has not joined yet */
    S_MAX_HP = 0x6,
    S_MAX_MP = 0x7,
    S_ATTACK = 0x8,
    S_DEFENSE = 0x9,
    S_WORN = 0xA,                                         /* weapon, armor, shield */
    S_STATE = 0xD,
    S_BATTLE_MAGIC = 0xE,
    S_FIELD_MAGIC = 0xF
};

/* ---- ps1_plus.c: New Game Plus, levels ---- */

/* 0 = nothing, 1 = New Game Plus waits to be offered, 3 = the battle of the debug menu begins (ps1_hooks.asm reads it) */
#define PS1_PENDING    Z8(0xC3C3)
enum { PS1_PENDING_OFFER = 1, PS1_PENDING_BATTLE = 3 };
#define PS1_CHOSEN_ENEMY Z8(0xC3C2)

enum { PS1_FIRST_SAVE = 1, PS1_LAST_SAVE = 7 };
int ps1_is_used(int slot);
int ps1_saved_level(int slot);
int ps1_can_plus(void);
void ps1_take_over(int slot);
void ps1_bring_along(int who);                            /* somebody joins: gets what he had in the old game */
void ps1_set_statistics(int who);                         /* from level and things, as the game does it */
void ps1_fill_up(int who);                                /* full HP and MP */
void ps1_set_experience(int who, int level);

#endif
