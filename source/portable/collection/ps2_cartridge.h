/* ps2_cartridge.h - the part of ingame/ps2.h that is different in the portable version: here the game has a cartridge image that can be
 * written, so its tables are changed where they are.  The addresses are those of the GBA version, as everywhere in ingame/. */
#ifndef PS2_CARTRIDGE_H
#define PS2_CARTRIDGE_H
#include "../megadrive/megadrive.h"
#include "megadrive_games.h"

enum { ITEMS_IN_GBA = 0x2276, ITEMS_IN_ORIGINAL = 0x12D68, SHOPS_IN_ORIGINAL = 0x1160E };
#define P2T(address)      CARTRIDGE8((address) - ITEMS_IN_GBA + ITEMS_IN_ORIGINAL)
#define P2SHOPS(address)  CARTRIDGE8((address) - P2_SHOPS + SHOPS_IN_ORIGINAL)

/* Room for a text of our own, 512 letters, and as much again for ps2_options.c (from 200h) and ps2_names.c (from 300h). */
#define OWN_TEXT2(place)  md.extra_ram[place]
#define OWN_TEXT2_ADDRESS MD_EXTRA_RAM
#endif
