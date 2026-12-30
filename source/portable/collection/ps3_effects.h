/* ps3_effects.h - what ps3_options.c and ps3_tunnels.c share. */
#ifndef PS3_EFFECTS_H
#define PS3_EFFECTS_H
#include "ps3.h"

/* Which of the worlds behind Landen the party has seen, for TUNNELS and SNOW GEM.  This is written with every setting and is a part of the
 * saves: a mark of a treasure chest that does not exist. */
#define WORLDS_REACHED G8(0xBCFE)
enum {
    WORLD_ARIDIA = 1,
    WORLD_AQUATICA = 2,
    WORLD_DRACONIA = 4,
    WORLD_TERMINUS = 8,
    WORLD_FRIGIDIA = 16,
    WORLD_ELYSIUM = 32,
    TUNNEL_WAS_USED = 64
};

enum { SNOW_GEM = 0xA5 };                     /* a thing */
int ps3_somebody_has(int thing);

int ps3_names_are_japanese(void);
void ps3_names_into_cartridge(int is_japanese);

/* The copy of the cartridge has room behind the game, for texts of our own: names, then the other form of the texts with names. */
enum { PS3_OWN_ROOM = 0xC0000, PS3_OTHER_TEXTS = PS3_OWN_ROOM + 0x80, PS3_OWN_ROOM_SIZE = 0x28000 };
#endif
