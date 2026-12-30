/* ps3.h - Phantasy Star III: where its data and variables are, and the routines that several files share.
 *
 * Addresses in this file are those of the Mega Drive.  RAM is read with G8 and G16 (hw.h). */
#ifndef PS3_H
#define PS3_H

#include "hw.h"

/* ---- the cartridge: stored upside down below 08134A57 ---- */

#define P3ROM(address) R8(0x08134A57u - (address))

/* The game's work RAM holds places of tables, too.  In the portable version these are places in the original cartridge, where the tables
 * stand further on. */
#ifdef PORTABLE
enum { P3_MOVED = 0x1E000 };
#else
enum { P3_MOVED = 0 };
#endif

#define P3_ITEM(number)        (0x3B794u + 16u * (number))
#define P3_SMALL_ENEMY(number) (0x366F0u + 30u * (number))        /* 54 of them, the place of the name is at +8 */
#define P3_LARGE_ENEMY(number) (0x36D80u + 36u * (number))        /* 117, the last seven are bosses */
enum { P3_ITEM_NAMES = 0x3C264, P3_ENEMY_NAMES = 0x37F14, P3_SMALL_ENEMIES = 54, P3_LARGE_ENEMIES = 117 };

enum Ps3ItemField {
    ITEM3_NAME = 0,                                       /* 32 bits, counted from P3_ITEM_NAMES */
    ITEM3_PRICE = 4,                                      /* FFFFh = belongs to the story */
    ITEM3_ATTACK = 8,
    ITEM3_DEFENSE = 9,
    ITEM3_SPEED = 10,
    ITEM3_WEARERS = 13,                                   /* one bit per kind of person */
    ITEM3_KIND = 14
};
enum Ps3ItemKind {
    KIND_MEDICINE = 0x00,
    KIND_HEAD = 0x04,
    KIND_ONE_HAND = 0x08,
    KIND_TWO_HANDS = 0x0C,
    KIND_BODY = 0x10,
    KIND_FEET = 0x14,
    KIND_OTHER = 0x18
};

/* ---- variables of the game ---- */

#define STEPS3           G8(0xC03F)
#define MESETA3_HIGH     G16(0xC040)
#define MESETA3_LOW      G16(0xC042)
#define REQUESTS_FIELD   G8(0xD005)                       /* bits that ask the game to do something: */
#define REQUESTS_STORY   G8(0xD007)
#define REQUESTS_BATTLE  G8(0xD00A)
enum { REQUEST_BATTLE = 0x02, REQUEST_MAP = 0x10 };       /* in REQUESTS_FIELD */
enum { REQUEST_VEHICLE = 0x02, REQUEST_GENERATION = 0x08 };                   /* in REQUESTS_STORY */
enum { REQUEST_STORY_BATTLE = 0x01 };                     /* in REQUESTS_BATTLE */
#define GENERATION       G16(0xD01E)                      /* 0 Rhys, 1 Ayn, 2 Nial, 3 Sean, 4 Crys, 5 Adan, 6 Aron */
#define MAP3             G16(0xD022)
#define NEXT_MAP         G16(0xD024)
#define PARTY3_LAST      G16(0xD026)                      /* number of people - 1 */
#define NEXT_X           G16(0xD04A)
#define NEXT_Y           G16(0xD04C)
#define NEXT_VIEW_X      G8(0xD04E)
#define NEXT_VIEW_Y      G8(0xD04F)
#define NEXT_GENERATION  G16(0xD136)
#define VEHICLE          G16(0xD138)
#define ENEMY_GROUP(i)   G8(0xD2E0 + (i))                 /* four pairs: enemy, how many; two small, then two large */
#define STORY_BATTLE     G16(0xD31C)
#define STORY_FLAG(i)    G8(0xBF00 + (i))

/* The battle that the debug menu asks for: CHOSEN_MARK, bit 15 = a large enemy, bits 4-11 its number, bits 0-3 how many.
 * Read once by ps3_enemies(). */
#define CHOSEN_ENEMY     R32(0x0203D3F8)
enum { CHOSEN_MARK = 0x46540000, CHOSEN_LARGE = 0x8000 };

/* plays a song or a sound */
#ifdef PORTABLE
#define PLAY3(number)    ps3_play(number)
void ps3_play(int number);                                /* portable/collection/ps3_hooks.c */
#else
#define PLAY3(number)    (R32(0x0201F3C4) = (number))     /* the sound that the game plays next */
#endif

/* ---- people: five records, the hero first ---- */

enum { PEOPLE3 = 5, HERO3 = 0 };
#define PERSON3(place) (0xC080u + 0x80u * (place))
enum Ps3PersonField {
    Q_STATE = 0x01,                                       /* bit 6 = poisoned */
    Q_X = 0x08,                                           /* where he stands, in dots */
    Q_Y = 0x0A,
    Q_SCREEN_X = 0x1A,                                    /* the same on the screen */
    Q_SCREEN_Y = 0x1C,
    Q_SPEED = 0x24,
    Q_NAME = 0x27,
    Q_LEVEL = 0x2D,
    Q_MAX_HP = 0x2E,
    Q_MAX_TP = 0x30,
    Q_HP = 0x32,
    Q_TP = 0x34,
    Q_ATTACK = 0x36,
    Q_DEFENSE = 0x38,
    Q_EXPERIENCE = 0x3A,                                  /* 32 bits */
    Q_KIND = 0x3E,                                        /* one bit, see ITEM3_WEARERS */
    Q_LUCK = 0x52,
    Q_SKILL = 0x53,
    Q_LEVEL_TABLE = 0x54,                                 /* 32 bits, address in the cartridge */
    Q_TECHNIQUE_TABLE = 0x58,
    Q_TECHNIQUES = 0x70
};
enum { STATE_POISONED = 0x40 };

/* A bag: twice the number of things, then for each a word: BAG_WORN, item << 4, and where it is worn. */
#define BAG3(place) (0xDE80u + 0x20u * (place))
enum { BAG3_PLACES = 15, BAG_WORN = 0x8000 };
enum WornPlace {
    WORN_HEAD = 0x0,
    WORN_RIGHT = 0x2,
    WORN_LEFT = 0x4,
    WORN_BODY = 0x6,
    WORN_FEET = 0x8,
    WORN_BUCKLE = 0xA,
    WORN_BOTH_HANDS = 0xC
};
static inline int bag_item(int word)
{
    return word >> 4 & 255;
}

#define TECHNIQUES3(place) (0xDF20u + 0x20u * (place))

/* ---- shared routines ---- */

u32 rom3_16(u32 address);
u32 rom3_32(u32 address);

void p3_item(int item, char *out);
void p3_member(int place, char *out);
char *p3_enemy(int row, char *out);                       /* small enemies first, then the large ones */
int p3_give(int place, int item);                         /* 0 = the bag is full */
void p3_set_level(int place, int level, int best_things); /* levels only go up */
void p3_wear(u32 person, int item, int sign);             /* the statistics of a thing that is put on (1) or off (-1) */
void p3_arm(int place);                                   /* gives a weapon to somebody who holds none */

void ps3_tick(void);                                      /* ps3_plus.c: once a frame in the field */
int ps3_canplus(void);                                    /* is New Game Plus possible in this game? */
int ps3_plus(void);                                       /* asks which save; 1 = taken over */
int ps3_debug(void);                                      /* the debug menu; 1 = leave the START menu */

#endif
