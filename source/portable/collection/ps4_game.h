/* ps4_game.h - Phantasy Star IV: the variables of the original program that ps4_hooks.c, ps4_tools.c and ps4_options.c use, and what these
 * files have for each other.  People, things and saves: ingame/ps4.h. */
#ifndef PS4_GAME_H
#define PS4_GAME_H
#include "ps4.h"

/* ---- variables of the game ---- */

#define GAME_MODE        G16(0xEF00)
#define FIELD_ROUTINE    G16(0xEC20)          /* what goes on in the field */
#define FIELD_MAP        G16(0xEC28)
#define START_FACING     G16(0xEC44)          /* on the next map: 0 down, 4 up, 8 left, 12 right */
#define START_ALIGNMENT  G16(0xEC46)
#define START_X          G16(0xEC48)          /* in units of eight dots */
#define START_Y          G16(0xEC4A)
#define MAP_LOAD_FLAGS   G8(0xEC4E)
#define WINDOW_ROW       G8(0xEC9E)
#define EVENT_NUMBER     G16(0xECA8)
#define MUSIC_OF_MAP     G8(0xECEC)
#define BATTLE_KIND      G8(0xECEE)           /* 2 = with the enemies of this map */
#define BOSS_NUMBER      G8(0xECFC)           /* FF = none */
#define VEHICLE_NUMBER   G16(0xF43C)          /* 1 Landmaster, 2 Ice Digger, 3 Hydrofoil */
#define SOUND_WANTED     G8(0x500A)
#define CHAZ_X           G16(0xC030)          /* in dots: the first one of the party */
#define CHAZ_Y           G16(0xC034)
#define PARTY(place)     G8(0xF40A + (place)) /* FF = nobody */
enum { PARTY_PLACES = 5, NOBODY = 0xFF };
enum { ROUTINE_EVENT = 0x0C, ROUTINE_BATTLE = 0x14 };                                  /* FIELD_ROUTINE */

/* The enemies of a battle: a head of seven bytes, then the number of the first one and where it stands, the next one, ..., FF. */
#define FORMATION(place) G8(0x41F0 + (place))
enum { FORMATION_AGILITY, FORMATION_ESCAPE, FORMATION_ITEM_CHANCE, FORMATION_ITEM, FORMATION_COUNT, FORMATION_ALIVE, FORMATION_ENEMIES = 7, FORMATION_SIZE = 16 };

/* ---- what the tools have asked for ----
 *
 * The game does it itself, as soon as the menu is closed and Chaz stands still: field() in ps4_hooks.c. */
struct Ps4Wish {
    enum { WISH_NOTHING, WISH_MAP, WISH_BATTLE, WISH_BOSS } kind;
    int number;                               /* of the map or the boss */
    int enemy;                                /* it fights alone: its number + 1 */
    int x, y, facing;                         /* on the map, as in START_X and so on */
    int vehicle;                              /* the battle shall take place in it; 0 = on foot */
    int event;                                /* it starts on that map: its number + 1 */
    int battle_runs;                          /* a battle of the tools: afterwards the map is loaded again, ... */
    int row;                                  /* ... and the list of tools opens at this row; + 1 */
};
extern struct Ps4Wish ps4_wish;               /* a part of a stored state */

/* ---- ps4_hooks.c ---- */

void ps4_window_into_cartridge(void);

/* ---- ps4_names.c ---- */

void ps4_names_into_cartridge(int japanese);

/* ---- ps4_tools.c ---- */

int ps4_run_tool(int number);                 /* 1: the menu shall close */
void ps4_music_test(void);
void ps4_wish_for_this_map(void);             /* it is loaded again */

/* ---- ps4_options.c ---- */

void ps4_options_page(void);
void ps4_close_cut_chests(void);              /* CUT CONTENT: a map is loaded, and with it perhaps one of three chests */
#endif
