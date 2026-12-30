/* ps4.h - Phantasy Star IV: where its data and variables are, and the routines that several files share.
 *
 * Addresses in this file are those of the Mega Drive.  This game is a native port; its work RAM is in the original order. */
#ifndef PS4_H
#define PS4_H

#include "hw.h"

/* the original cartridge image.  In the GBA version it is stored upside down below 08BA815B. */
#ifdef PORTABLE
#include "megadrive_games.h"
#define P4ROM(address) M68K_BYTE(original_cartridge(), address)
#else
#define P4ROM(address) R8(0x08BA815Bu - (address))
#endif

static inline int p4_ram16(u32 address)
{
    return P4RAM(address) << 8 | P4RAM(address + 1);
}

static inline void p4_set_ram16(u32 address, int value)
{
    P4RAM(address) = value >> 8;
    P4RAM(address + 1) = value;
}

static inline u32 p4_ram32(u32 address)
{
    return (u32)p4_ram16(address) << 16 | p4_ram16(address + 2);
}

static inline void p4_set_ram32(u32 address, u32 value)
{
    p4_set_ram16(address, value >> 16);
    p4_set_ram16(address + 2, value);
}

/* ---- people: eleven records ---- */

enum { P4_PEOPLE = 11, P4_HIGHEST_LEVEL = 99 };
#define P4_RECORD(who) (0xF500u + 0x80u * (who))
enum Ps4Field {
    F_LEVEL = 0x08,                                       /* 16 bits */
    F_EXPERIENCE = 0x0A,                                  /* 32 bits */
    F_HP = 0x0E,
    F_MAX_HP = 0x10,
    F_TP = 0x12,
    F_MAX_TP = 0x14,
    F_STATE = 0x16,
    F_STRENGTH = 0x18,                                    /* these four: bare, with things, and one byte more */
    F_MENTAL = 0x1B,
    F_AGILITY = 0x1E,
    F_DEXTERITY = 0x21,
    F_ATTACK = 0x24,
    F_DEFENSE = 0x28,
    F_MAGIC_DEFENSE = 0x2C,
    F_ELEMENTS = 0x30,                                    /* 14 pairs: now, by nature */
    F_WORN = 0x4C,                                        /* right hand, left hand, head, body */
    F_WEAPON_ELEMENT = 0x50,                              /* two hands */
    F_HAS_FOUGHT = 0x7A,
    F_END = 0x80
};
enum { WITH_THINGS = 1, P4_WORN_PLACES = 4, P4_ELEMENTS = 14 };

/* ---- things ---- */

enum { P4_BAG = 0xF410, P4_BAG_PLACES = 40, P4_LAST_THING = 0xA0 };
#define P4_THING(number) (0x2A8E28u + 22u * ((number) - 1))
enum Ps4ThingField {
    THING_KIND = 10,
    THING_STRENGTH = 11,                                  /* what it adds, with a sign; the next three are the others */
    THING_MENTAL = 12,
    THING_AGILITY = 13,
    THING_DEXTERITY = 14,
    THING_ATTACK = 15,
    THING_DEFENSE = 16,
    THING_MAGIC_DEFENSE = 17,
    THING_ELEMENT = 18,
    THING_PRICE = 20
};
enum { P4_KIND_SHIELD = 5 };

enum { P4_MESETA = 0xF438 };                              /* 32 bits */
enum { P4_PARTY = 0xF40A, P4_PARTY_PLACES = 5, P4_NOBODY = 0xFF };    /* who is in the party; FF = nobody */
enum { P4_VEHICLE = 0xF43C };                             /* 16 bits; 0 = on foot */
enum { P4_STORY_FLAGS = 0xF100 };                         /* 256 bits; 80h of the first byte is number 0 */

/* What has to be remembered: four bytes that the game saves and never uses. */
#define P4_PLUS(field) P4RAM(0xF4E4 + (field))
enum Ps4PlusField { P4_PLUS_MARK, P4_PLUS_CYCLE, P4_PLUS_ASKED, P4_PLUS_WANTED };

/* ---- ps4_battle.c ---- */

int ps4_is_absent_learner(int who);
u32 ps4_battle_experience(u32 total);
int ps4_cure_restores_values(int effect, int state);
int ps4_shield_adds_element(int thing);

/* ---- ps4_plus.c ---- */

enum { P4_SAVES = 3 };
int ps4_is_used(int slot);
int ps4_saved_level(int slot);
u32 ps4_saved_meseta(int slot);
int ps4_can_plus(void);
void ps4_take_over(int slot);
void ps4_finish_person(u32 record);                       /* well and rested, and ... */
void ps4_wear_things(u32 record);                         /* ... everything that follows from the things somebody wears */

/* ---- ps4_levels.c ---- */

int ps4_first_level(int who);
int ps4_level(int who);
int ps4_is_known(int who);                                /* its record is filled in */
void ps4_new_person(int who, int level);                  /* as at the beginning, then raised */
void ps4_change_level(int who, int level);                /* keeps what is worn */
void ps4_restore_party(void);
void ps4_set_party(const u8 *people);                     /* five numbers; nobody = P4_NOBODY, moved to the end */
enum { PS4_READY_TEAMS = 7 };
void ps4_ready_team(int which);

/* ---- ps4_travel.c ---- */

int ps4_warp(void);
void ps4_music_test(void);

/* GBA: ps4_menu.c and hooks_ps4.s; portable version: collection/ps4_tools.c */
void ps4_go_to_map(int map, int x, int y, int facing);    /* as soon as the menu is closed; x and y in units of 8 dots */
int ps4_music_now(void);
void ps4_play_music(int number);

/* ---- ps4_party.c ---- */

void ps4_party_page(void);

#endif
