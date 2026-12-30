/* cartridge_saves.h - the saves of II, III and IV, carried between their cartridges and the save memory of the collection.
 *
 * Each of these games had 8 KB on its cartridge that a battery kept.  The GBA version keeps the same saves in the one save memory of
 * the collection, shortened: no second copies, and only the first two of the four saves of II.  In the portable version the games
 * run as on their cartridges (md.battery), and the save memory has the form of the GBA version.  So one save file fits both. */
#ifndef CARTRIDGE_SAVES_H
#define CARTRIDGE_SAVES_H
#include <stdint.h>

/* game: PHANTASY_STAR_2, 3 or 4 (megadrive_games.h); cartridge: its 8 KB */
void saves_to_cartridge(int game, uint8_t *cartridge);    /* before the game starts */
void saves_from_cartridge(int game, const uint8_t *cartridge);                   /* after the game has written something */
#endif
