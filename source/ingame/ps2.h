/* ps2.h - Phantasy Star II: where its data and variables are, and the routines that several files share.
 *
 * Addresses in this file are those of the Mega Drive.  RAM is read with G8 and G16 (hw.h). */
#ifndef PS2_H
#define PS2_H

#include "hw.h"

/* ---- the cartridge: stored upside down below 08477BD7 ---- */

#define P2ROM(address) R8(0x08477BD7u - (address))

#define P2_ITEM(number)  (0x2276u + 16u * (number))       /* see enum ItemField */
#define P2_FOE(number)   (0x66DAu + 10u * ((number) - 1)) /* name of an enemy, 8 letters */
#define P2_FORM(number)  (0x9F66Eu + 5u * ((number) - 1)) /* group of enemies: enemy, count, enemy, count, arrangement */
#define P2_LEVELS        0x50D0u                          /* per person the address of the level table */
enum { P2_FORMS = 251, P2_STORY_FIGHT = 0x100 };          /* the fights of the story are 100h to 103h */

enum ItemField { ITEM_NAME = 0, ITEM_PRICE = 10, ITEM_TYPE = 12, ITEM_WEARERS = 13, ITEM_ATTACK = 14, ITEM_DEFENSE = 15 };
enum { ITEM_NAME_LENGTH = 10, ITEM_MASK = 0x7F, ITEM_WORN = 0x80 };

/* The game reads its items and the shops from copies in work RAM, because Nei's new things change them (ps2_things.c).  Same addresses
 * as in the cartridge.  In the portable version the program has a cartridge image of its own that can be written. */
enum { P2_SHOPS = 0xA450A };                              /* 25 shops, five shelves and a 0 */
#ifdef PORTABLE
#include "ps2_cartridge.h"
#else
#define P2T(address)     R8(0x0203EA75u - (address))      /* items */
#define P2SHOPS(address) R8(0x0203C8FFu + P2_SHOPS - (address))
/* Room for one text of our own, 512 letters.  Like everything in the cartridge, the game reads it downwards. */
#define OWN_TEXT2(place)  R8(OWN_TEXT2_ADDRESS - (place))
#define OWN_TEXT2_ADDRESS 0x0203CBFFu
#endif

/* ---- variables of the game ---- */

#define PARTY_LAST       G16(0xC600)                      /* number of people - 1 */
#define PARTY(place)     G16(0xC608 + 2 * (place))        /* who walks in this place */
#define PEOPLE_JOINED    G16(0xC604)
#define PARTY_CHANGED    G16(0xC602)
#define MESETA_HIGH      G16(0xC620)
#define MESETA_LOW       G16(0xC622)
#define PLACE            G16(0xC640)                      /* number of the map */
#define PLACE_Y          G16(0xC642)
#define PLACE_X          G16(0xC644)
#define ON_JET_SCOOTER   G16(0xC652)
#define PLAYER_NAMES     0xC660                           /* four letters each */
#define EVENT            G16(0xC710)                      /* the event of the story that runs */
#define CLIMATROL_OVER   G8(0xC737)
#define SOUND_NUMBER     G8(0xD204)                       /* a number written here is played */
#define SONG_PLAYING     G8(0xF640)
#define GAME_PART        G8(0xF600)                       /* the part of the game that runs, see below */
#define NEW_PLACE        G16(0xF734)                      /* FFFFh = go to PLACE */
#define BUILDING_CHAIN   G16(0xF750)                      /* the story leads from building to building */
#define FIGHT_NUMBER     G16(0xCB00)                      /* the group of enemies for the next battle */
#define STEPS            G16(0xCB0C)                      /* counts up to the next random battle */
#define LOCAL_ENEMIES1   G16(0xCB06)                      /* enemies that live here; both 0 = none */
#define LOCAL_ENEMIES2   G16(0xCB08)

enum { PART_SEGA = 0x04, PART_FIELD = 0x0C, PART_BUILDING = 0x10, PART_BATTLE = 0x14, PART_OPENING = 0x18 };
enum { PLACE_SKURE_B2 = 1, PLACE_SKURE_B1 = 2, PLACE_PASEO = 4, PLACE_OPUTA = 6, PLACE_CLIMATROL_8F = 0x3D };

/* ---- people: 0 the hero, 1 Nei, 2 Rudo, 3 Amy, 4 Hugh, 5 Anna, 6 Kain, 7 Shir ---- */

enum { PEOPLE = 8, HERO = 0, NEI = 1, RUDO = 2, BIGGEST_PARTY = 4, HIGHEST_LEVEL = 50 };
#define PERSON(who) (0xC000u + 64u * (who))
enum PersonField {
    P_STATUS = 0x00,
    P_HP = 0x02,
    P_MAX_HP = 0x04,
    P_TP = 0x06,
    P_MAX_TP = 0x08,
    P_LEVEL = 0x0A,
    P_EXPERIENCE = 0x0C,                                  /* 32 bits */
    P_STATISTICS = 0x10,                                  /* five numbers */
    P_BARE_ATTACK = 0x1A,
    P_ATTACK = 0x1C,
    P_DEFENSE = 0x1E,
    P_WORN = 0x20,                                        /* head, right hand, left hand, body, feet */
    P_TECHNIQUES = 0x25,                                  /* how many for battle, how many for the field */
    P_THING_COUNT = 0x27,
    P_THINGS = 0x28
};
enum { WORN_PLACES = 5, THING_PLACES = 16 };

/* ---- shared routines ---- */

char *p2_name(char *out, u32 address, int length);        /* a name from the cartridge; returns its end */
void p2_item(int item, char *out);
void p2_member(int who, char *out);
void p2_reload(void);                                     /* loads the place again, the hero stays where he is */
void p2_go(int place);                                    /* goes to a place of the list in ps2_maps.h */
int p2_give(int who, int item);                           /* 0 = his hands are full */
int p2_who(const char *question);                         /* asks for a person of the party, -1 = nobody */
void p2_set_level(int who, int level, const u8 *new_things);
int p2_learn(int who, u32 gain);                          /* with GENERATIONS: somebody trains; the new level, 0 = none */
void p2_repair_values(void);                              /* of games that were begun with R9 to R11 */

int ps2_idle(void);                                       /* start.c: may a window open now? */
void ps2_tick(void);                                      /* ps2_nei.c: once a frame */
int ps2_debug(void);                                      /* the debug menu; 1 = leave the START menu */
int ps2_canplus(void);                                    /* is New Game Plus possible in this game? */
int ps2_plus(void);                                       /* asks which save; 1 = taken over */
void ps2_offer_plus(void);                                /* offers it once in every new game */

#endif
